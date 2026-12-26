//
//  PocketOS Labs - RIZZISTA - all tracks at once
//

// Includes
#include "auto_route.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <queue>
#include <random>
#include <set>

namespace pocketos::koper {

namespace {

constexpr size_t MAX_CELLS = 250000;   // Of one layer.
constexpr float STEPS[] = { 0.25f, 0.5f, 1.0f, 2.0f };
constexpr float FINE_STEPS[] = { 0.1f, 0.125f, 0.2f, 0.25f, 0.5f, 1.0f };
constexpr float AROUND = 10;           // Millimetres that a way can go beyond its ends at first.
constexpr float CORNER = 0.4f;         // What a corner costs, in millimetres.
constexpr float DROP = 5;              // The same for a via.
constexpr float THROUGH = 6;           // For each millimetre through something that then has to go.
constexpr float MARGIN = 0.2f;         // More room than the rules ask, where it is there.
constexpr float TIGHT = 0.6f;          // What it costs to go without, for each millimetre.
constexpr float SIDE = 0.4f;           // More for the side that a variant does not prefer,
constexpr float ACROSS = 0.6f;         // and for a direction that belongs to the other side.
constexpr int MOST_TRIES = 14;         // Of one connection.
constexpr size_t MAX_LINKS = 3000;
constexpr int WAYS[8][2] = { { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 } };
constexpr int8_t VIA = 8;

float distance( Point a, Point b ) { return std::hypot( a.x - b.x, a.y - b.y ); }
bool same( Point a, Point b ) { return distance( a, b ) < 1e-4f; }

} // namespace


AutoRoute::AutoRoute( DeskPointer desk, float width, float thin, int variant ) : desk_( std::move( desk ) ), copper_( std::make_unique<Copper>( desk_->board(), desk_->rules() ) ) {
    const auto& board = desk_->board();
    layers_[0] = board.layer( "F.Cu" ), layers_[1] = board.layer( "B.Cu" );
    const uint64_t both = copper_->bit( layers_[0] ) | copper_->bit( layers_[1] );
    for ( const auto& wire : desk_->copper().airwires() ) {
        Link link;
        link.wire = wire;
        link.from = wire.from & both, link.to = wire.to & both;
        link.length = distance( wire.a, wire.b );
        const auto& own = copper_->classes[size_t( wire.net )];
        link.thin = std::max( thin, own.track );
        link.width = std::max( width, link.thin );
        if ( !link.from || !link.to || links_.size() == MAX_LINKS ) ++skipped_;
        else links_.push_back( std::move( link ) );
    }
    std::stable_sort( links_.begin(), links_.end(), []( const Link& a, const Link& b ) { return a.length < b.length; } );
    if ( variant ) {
        // The short ones still go first, but not as strictly.
        std::mt19937 dice( uint32_t( variant ) * 7919u );
        std::vector<std::pair<float, Link>> mixed;
        for ( auto& l : links_ ) {
            const float turn = l.length * ( 0.4f + 1.2f * float( dice() % 1000 ) / 1000 );
            mixed.push_back( { turn, std::move( l ) } );
        }
        std::stable_sort( mixed.begin(), mixed.end(), []( const auto& a, const auto& b ) { return a.first < b.first; } );
        for ( size_t i = 0; i < mixed.size(); ++i ) links_[i] = std::move( mixed[i].second );
        // One side is preferred, or each side has its own direction.
        for ( const int side : { 0, 1 } )
            for ( int d = 0; d < 4; ++d )
                switch ( variant % 4 ) {
                case 1: lean_[side][d] = side == 0 ? SIDE : 0; break;
                case 2: lean_[side][d] = d % 2 ? ACROSS / 2 : ( d == 0 ) == ( side == 0 ) ? 0 : ACROSS; break;
                case 3: lean_[side][d] = side == 1 ? SIDE : 0; break;
                default: lean_[side][d] = d % 2 ? ACROSS / 2 : ( d == 0 ) == ( side == 1 ) ? 0 : ACROSS; break;
                }
    }
    for ( size_t i = 0; i < links_.size(); ++i ) queue_.push_back( int( i ) );
}

std::vector<NewTrack> AutoRoute::tracks() const {
    std::vector<NewTrack> result;
    for ( const auto& l : links_ ) result.insert( result.end(), l.route.tracks.begin(), l.route.tracks.end() );
    return result;
}

std::vector<NewVia> AutoRoute::vias() const {
    std::vector<NewVia> result;
    for ( const auto& l : links_ ) result.insert( result.end(), l.route.vias.begin(), l.route.vias.end() );
    return result;
}

// Everything of one connection has its number, so that it can go again. Zero is for others.
void AutoRoute::lay( int link ) {
    const auto& route = links_[size_t( link )].route;
    for ( const auto& t : route.tracks ) copper_->lay( { { t.a, t.b, t.width / 2, 0, copper_->bit( t.layer ) }, t.net, 0, -1 }, link + 1 );
    for ( const auto& v : route.vias ) copper_->lay( { { v.at, v.at, v.size / 2, 0, copper_->all_layers() }, v.net, v.drill, -1 }, link + 1 );
    made_ += !route.empty();
}

void AutoRoute::lift( int link ) {
    made_ -= !links_[size_t( link )].route.empty();
    copper_->lift( link + 1 );
}

void AutoRoute::keep_best() {
    if ( made_ <= best_made_ ) return;
    best_made_ = made_;
    best_.clear();
    for ( const auto& l : links_ ) best_.push_back( l.route );
}

bool AutoRoute::go_on( float seconds ) {
    using Clock = std::chrono::steady_clock;
    const auto begin = Clock::now();
    while ( !done_ ) {
        done_ = !next();
        if ( std::chrono::duration<float>( Clock::now() - begin ).count() > seconds ) break;
    }
    spent_ += std::chrono::duration<float>( Clock::now() - begin ).count();
    return !done_;
}

void AutoRoute::stop() {
    if ( made_ >= best_made_ ) return;
    for ( size_t i = 0; i < links_.size(); ++i ) lift( int( i ) ), links_[i].route = {};
    for ( size_t i = 0; i < links_.size(); ++i ) links_[i].route = best_[i], lay( int( i ) );
}

// One connection further. False when nothing is left to try.
bool AutoRoute::next() {
    if ( !queue_.empty() && turns_ < int( links_.size() ) * 10 + 50 ) {
        ++turns_;
        const int number = queue_.front();
        queue_.erase( queue_.begin() );
        auto& link = links_[size_t( number )];
        const int tries = link.tries++;
        std::vector<int> crossed;
        // First only free ways, then through others, then with thin tracks and small steps.
        link.route = find( number, tries < 2 ? link.width : link.thin, { tries > 0, tries > 1, tries > 2 }, crossed );
        for ( const int other : crossed ) {
            lift( other );
            auto& l = links_[size_t( other )];
            l.route = {};
            ++l.moved;
            if ( l.tries < MOST_TRIES ) queue_.push_back( other );
        }
        if ( link.route.empty() ) {
            if ( link.tries < MOST_TRIES && ( link.tries < 5 || !crossed.empty() ) ) queue_.push_back( number );
        } else lay( number );
        keep_best();
        return true;
    }
    queue_.clear();
    if ( polish_ == 0 ) stop();
    // Now that all are there, each once more: some no longer need their detour.
    while ( polish_ < 2 * links_.size() ) {
        const int number = int( polish_++ % links_.size() );
        auto& link = links_[size_t( number )];
        std::vector<int> crossed;
        const auto old = link.route;
        lift( number );
        link.route = {};
        // Thin ones may have room to be wide now.
        auto better = find( number, link.width, { false, true, false }, crossed );
        if ( better.empty() && link.thin < link.width ) better = find( number, link.thin, { false, true, true }, crossed );
        const bool wider = !better.empty() && !old.empty() && better.tracks[0].width > old.tracks[0].width;
        link.route = better.empty() || ( !old.empty() && !wider && better.cost >= old.cost ) ? old : better;
        lay( number );
        return true;
    }
    return false;
}


AutoRoute::Route AutoRoute::find( int number, float width, const Look& look, std::vector<int>& crossed ) {
    const auto& link = links_[size_t( number )];
    const int net = link.wire.net;
    const auto& copper = *copper_;
    const auto& own = copper.classes[size_t( net )];
    const uint64_t bits[2] = { copper.bit( layers_[0] ), copper.bit( layers_[1] ) };
    // From a pad on the edge the first step is straight into the board.
    const auto inward = [&]( Point at, Point other, uint64_t layers ) { return copper.inward( { { at, at, width / 2, 0, layers }, net, 0, -1 }, other ); };
    const Point from = inward( link.wire.a, link.wire.b, link.from ), to = inward( link.wire.b, link.wire.a, link.to );
    static const std::set<size_t> NONE;

    const auto track = [&]( Point a, Point b, int layer, float grow ) { return Copper::Fresh{ { a, b, width / 2 + grow, 0, bits[layer] }, net, 0, -1 }; };
    bool through = look.through;
    // What it costs to be there: below zero is impossible. (margin) is a part of the width of (fresh).
    const auto judge = [&]( const Copper::Fresh& fresh, float margin, std::set<int>* found ) {
        float result = 0;
        bool tight = false;
        copper.obstacles( fresh, NONE, [&]( int item, float missing ) {
            if ( missing <= margin + 1e-4f ) {
                tight = true;
                return;
            }
            const int other = Copper::laid( copper.items[size_t( item )] ) - 1;
            if ( other < 0 || !through ) result = -1;
            else if ( result >= 0 ) result = std::max( result, THROUGH * float( 1 + links_[size_t( other )].moved ) );
            if ( other >= 0 && found ) found->insert( other );
        } );
        return result < 0 ? -1.0f : result + ( tight ? TIGHT : 0 );
    };
    const auto corner = []( Point a, Point b, bool slanting_first ) {
        const float dx = b.x - a.x, dy = b.y - a.y, d = std::min( std::fabs( dx ), std::fabs( dy ) );
        const Point step{ std::copysign( d, dx ), std::copysign( d, dy ) };
        return slanting_first ? Point{ a.x + step.x, a.y + step.y } : Point{ b.x - step.x, b.y - step.y };
    };
    const auto ahead = []( Point a, Point b, Point c ) {
        const float length = distance( a, b ) * distance( b, c );
        return length > 0 ? ( ( b.x - a.x ) * ( c.x - b.x ) + ( b.y - a.y ) * ( c.y - b.y ) ) / length : 1;
    };
    // From (a) to (b) with one corner, as smooth as possible behind (before) and in front of (after).
    const auto plain = [&]( Point a, Point b, int layer, const Point* before, const Point* after, float margin, Point& turn ) {
        float best = -9;
        for ( const bool slanting : { false, true } ) {
            const Point c = corner( a, b, slanting );
            const Point next = same( a, c ) ? b : c, last = same( c, b ) ? a : c;
            const float in = before ? ahead( *before, a, next ) : 1, out = after ? ahead( last, b, *after ) : 1;
            if ( in < -0.1f || out < -0.1f || in + out <= best ) continue;
            if ( !same( a, c ) && judge( track( a, c, layer, margin ), 0, nullptr ) < 0 ) continue;
            if ( !same( c, b ) && judge( track( c, b, layer, margin ), 0, nullptr ) < 0 ) continue;
            best = in + out;
            turn = c;
        }
        return best > -9;
    };

    // The cells begin at (from), so that the first step is a straight one.
    Box box;
    box.add( from ), box.add( to );
    box = box.grown( std::max( AROUND, link.length / 2 ) );
    if ( look.everywhere ) box = desk_->board().size.empty() ? desk_->board().extent.grown( 5 ) : desk_->board().size;
    const Box& edge = desk_->board().size;
    if ( edge.contains( from ) && edge.contains( to ) ) box = { std::max( box.x0, edge.x0 ), std::max( box.y0, edge.y0 ), std::min( box.x1, edge.x1 ), std::min( box.y1, edge.y1 ) };
    box.add( from ), box.add( to );
    float pitch = 0;
    const auto fits = [&]( float p ) { return !pitch && box.width() / p * box.height() / p <= float( MAX_CELLS ); };
    if ( look.fine ) {
        for ( const float p : FINE_STEPS ) if ( fits( p ) ) pitch = p;
    } else for ( const float p : STEPS ) if ( fits( p ) ) pitch = p;
    if ( !pitch ) return {};
    const int left = int( ( from.x - box.x0 ) / pitch ), up = int( ( from.y - box.y0 ) / pitch );
    const int columns = left + int( ( box.x1 - from.x ) / pitch ) + 1, rows = up + int( ( box.y1 - from.y ) / pitch ) + 1;
    const int cells = columns * rows;
    const auto place = [&]( int cell ) { return Point{ from.x + float( cell % columns - left ) * pitch, from.y + float( cell / columns - up ) * pitch }; };
    const float radius = width / 2 + own.clearance, half = pitch * 0.7072f;
    const float grow = radius > half ? radius - std::sqrt( radius * radius - half * half ) : 0;

    const size_t all = size_t( cells ) * 2;
    cost_.assign( all, 1e9f ), extra_.assign( all, 0 ), via_extra_.assign( size_t( cells ), 0 );
    from_.assign( all, -1 ), state_.assign( all, 0 ), via_state_.assign( size_t( cells ), 0 ); // 1 is free, 2 is taken, 3 is done.

    const auto grown = [&]( Point p ) { return distance( p, from ) < 1 || distance( p, to ) < 1 ? 0 : grow; }; // A pad can leave less room.
    const auto free = [&]( int node ) {
        auto& state = state_[size_t( node )];
        if ( !state ) {
            const Point p = place( node % cells );
            const float value = judge( track( p, p, node / cells, grown( p ) + MARGIN ), MARGIN, nullptr );
            state = value < 0 ? 2 : 1;
            extra_[size_t( node )] = value;
        }
        return state != 2;
    };
    const auto via = [&]( Point p ) { return Copper::Fresh{ { p, p, own.via / 2, 0, copper.all_layers() }, net, own.drill, -1 }; };
    const auto via_free = [&]( int cell ) {
        auto& state = via_state_[size_t( cell )];
        if ( !state ) {
            const Point p = place( cell );
            float value = judge( via( p ), 0, nullptr );
            if ( value >= 0 && copper.covering( via( p ) ) >= 0 ) value = -1;
            // Solder would run away through a hole in a flat pad.
            if ( value >= 0 ) copper.around( { p, p, own.via / 2, 0, copper.all_layers() }, 0, [&]( int k ) {
                const auto& q = copper.pieces[size_t( k )];
                const auto& item = copper.items[size_t( q.item )];
                if ( q.layers && item.net == net && item.kind != Copper::Kind::Track && item.kind != Copper::Kind::Area && Copper::distance( { p, p, own.via / 2, 0, 0 }, q ) < 0 ) value = -1;
            } );
            state = value < 0 ? 2 : 1;
            via_extra_[size_t( cell )] = value;
        }
        return state != 2;
    };

    struct Open {
        float total;
        int node;
        bool operator<( const Open& o ) const { return total > o.total; }
    };
    std::priority_queue<Open> open;
    const auto rest = [&]( Point p ) {
        const float dx = std::fabs( to.x - p.x ), dy = std::fabs( to.y - p.y );
        return std::max( dx, dy ) + 0.4142f * std::min( dx, dy );
    };
    const int start = up * columns + left;
    for ( const int layer : { 0, 1 } )
        if ( ( bits[layer] & link.from ) && judge( track( from, from, layer, 0 ), 0, nullptr ) >= 0 && judge( track( to, to, ( link.to & bits[layer] ) ? layer : 1 - layer, 0 ), 0, nullptr ) >= 0 ) {
            const int node = layer * cells + start;
            cost_[size_t( node )] = 0, state_[size_t( node )] = 1;
            open.push( { rest( from ), node } );
        }
    const bool drops = desk_->board().copper > 1 && layers_[0] >= 0 && layers_[1] >= 0;
    int last = -1;
    Point turn;
    while ( !open.empty() ) {
        const int node = open.top().node;
        open.pop();
        if ( state_[size_t( node )] == 3 ) continue;
        state_[size_t( node )] = 3;
        const int layer = node / cells, cell = node % cells, x = cell % columns, y = cell / columns;
        const Point here = place( cell );
        if ( ( bits[layer] & link.to ) && rest( here ) < 2 * pitch && plain( here, to, layer, nullptr, nullptr, 0, turn ) ) {
            last = node;
            break;
        }
        const int came = from_[size_t( node )];
        const float base = cost_[size_t( node )];
        const auto offer = [&]( int next, float c, int8_t way ) {
            if ( c >= cost_[size_t( next )] ) return;
            cost_[size_t( next )] = c;
            from_[size_t( next )] = way;
            open.push( { c + rest( place( next % cells ) ), next } );
        };
        for ( int d = 0; d < 8; ++d ) {
            const int nx = x + WAYS[d][0], ny = y + WAYS[d][1];
            if ( nx < 0 || ny < 0 || nx >= columns || ny >= rows ) continue;
            const int next = layer * cells + ny * columns + nx;
            int bend = came < 0 || came == VIA ? 0 : std::abs( d - came );
            bend = std::min( bend, 8 - bend );
            if ( bend > 2 || state_[size_t( next )] >= 2 || !free( next ) ) continue;
            const float length = pitch * ( d % 2 ? 1.4142f : 1 );
            offer( next, base + length * ( 1 + extra_[size_t( next )] + lean_[layer][d % 4] ) + CORNER * float( bend ), int8_t( d ) );
        }
        const int other = ( 1 - layer ) * cells + cell;
        if ( drops && came != VIA && state_[size_t( other )] < 2 && via_free( cell ) && free( other ) ) offer( other, base + DROP + 2 * via_extra_[size_t( cell )] + pitch * extra_[size_t( other )], VIA );
    }
    if ( last < 0 ) return {};

    // Back along the way: the places where it turns, on each layer.
    struct Leg {
        int layer;
        std::vector<Point> points;
    };
    std::vector<Leg> legs{ { last / cells, { to } } };
    std::set<int> found;
    judge( track( place( last % cells ), turn, last / cells, 0 ), 0, &found ), judge( track( turn, to, last / cells, 0 ), 0, &found );
    for ( int node = last, before = -1; ; ) {
        const int d = from_[size_t( node )];
        const Point p = place( node % cells );
        if ( look.through ) judge( track( p, p, node / cells, grown( p ) ), 0, &found );
        if ( d != before || d < 0 ) legs.back().points.push_back( p );
        if ( d < 0 ) break;
        before = d;
        if ( d == VIA ) {
            judge( via( p ), 0, &found );
            node = ( 1 - node / cells ) * cells + node % cells;
            legs.push_back( { node / cells, { p } } );
        } else node -= WAYS[d][1] * columns + WAYS[d][0];
    }
    // What is in the way goes, so from here on everything has to be free.
    crossed.assign( found.begin(), found.end() );
    for ( const int other : crossed ) copper_->lift( other + 1 );
    through = false;
    const auto back = [&] { // Then they stay after all.
        for ( const int other : crossed ) {
            const int before = made_;
            lay( other );
            made_ = before;
        }
        crossed.clear();
        return Route{};
    };

    Route route;
    std::reverse( legs.begin(), legs.end() );
    for ( auto& leg : legs ) {
        auto& path = leg.points;
        std::reverse( path.begin(), path.end() );
        std::vector<Point> points{ path[0] };
        const auto add = [&]( Point p ) {
            if ( !same( points.back(), p ) ) points.push_back( p );
        };
        for ( size_t i = 0; i + 1 < path.size(); ) {
            size_t next = 0;
            for ( const float margin : { MARGIN, 0.0f } ) {
                for ( next = path.size() - 1; next > i; --next ) {
                    const Point here = points.back(), before = points.size() > 1 ? points[points.size() - 2] : here;
                    const Point after = next + 1 < path.size() ? path[next + 1] : path[next];
                    if ( plain( here, path[next], leg.layer, points.size() > 1 ? &before : nullptr, next + 1 < path.size() ? &after : nullptr, margin, turn ) ) break;
                }
                if ( next > i ) break;
            }
            if ( next == i ) return back();
            add( turn ), add( path[next] );
            i = next;
        }
        for ( size_t i = 1; i + 1 < points.size(); )
            if ( ahead( points[i - 1], points[i], points[i + 1] ) > 0.99999f ) points.erase( points.begin() + long( i ) );
            else ++i;
        for ( size_t i = 1; i < points.size(); ++i ) {
            route.tracks.push_back( { points[i - 1], points[i], layers_[leg.layer], net, width } );
            route.cost += distance( points[i - 1], points[i] ) + CORNER;
        }
        if ( &leg != &legs.back() ) route.vias.push_back( { path.back(), net, own.via, own.drill } ), route.cost += DROP;
    }
    if ( route.tracks.empty() ) return back();
    if ( !same( from, link.wire.a ) ) route.tracks.insert( route.tracks.begin(), { link.wire.a, from, route.tracks.front().layer, net, width } );
    if ( !same( to, link.wire.b ) ) route.tracks.push_back( { to, link.wire.b, route.tracks.back().layer, net, width } );
    return route;
}

} // namespace pocketos::koper
