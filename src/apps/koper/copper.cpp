//
//  PocketOS Labs - RIZZISTA - copper of a board
//

// Includes
#include "copper.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <numeric>

namespace pocketos::koper {

namespace {

constexpr float SAME = 0.0008f;   // Millimetres; things this close touch.
constexpr float LESS = 0.0006f;   // Short of a distance by less than this is rounding; KiCad forgives 0.0005.
constexpr float LEAST = 0.0001f;  // The same for new copper, which has no reason to be close.
constexpr float ROUND = 0.005f;   // The same for a curve, which is made of short lines here.
constexpr size_t MAX_SQUARES = 400000;
constexpr size_t MAX_LOOKS = 300000000;
constexpr size_t MAX_CONTACTS = 2000000;
constexpr int MAX_FAULTS = 2000;  // Of errors, and of warnings.
constexpr size_t MAX_ENDS = 6000; // Of one net, for the shortest way between its groups.
constexpr size_t AREA_ENDS = 48;  // Points on the side of an area where a connection can begin.

float cross( Point a, Point b, Point c ) { return ( b.x - a.x ) * ( c.y - a.y ) - ( b.y - a.y ) * ( c.x - a.x ); }

// The nearest point to (p) on a line.
Point nearest( Point a, Point b, Point p ) {
    const float dx = b.x - a.x, dy = b.y - a.y, length = dx * dx + dy * dy;
    const float t = length > 0 ? std::clamp( ( ( p.x - a.x ) * dx + ( p.y - a.y ) * dy ) / length, 0.0f, 1.0f ) : 0;
    return { a.x + t * dx, a.y + t * dy };
}

float far( Point a, Point b ) { return std::hypot( a.x - b.x, a.y - b.y ); }

// Two lengths of which the first is too small. More digits when they look the same.
std::string against( float value, float least ) {
    char text[2][32];
    for ( int digits = 2; digits <= 4; ++digits ) {
        for ( const int i : { 0, 1 } ) std::snprintf( text[i], sizeof( text[i] ), "%.*f", digits, double( std::max( i ? least : value, 0.0f ) ) );
        if ( std::string( text[0] ) != text[1] ) break;
    }
    return std::string( text[0] ) + ", at least " + text[1] + " mm";
}

bool inside( const std::vector<Point>& outline, Point p ) {
    bool in = false;
    for ( size_t i = 0, k = outline.size() - 1; i < outline.size(); k = i++ ) {
        const Point a = outline[k], b = outline[i];
        if ( ( a.y > p.y ) != ( b.y > p.y ) && p.x < a.x + ( p.y - a.y ) * ( b.x - a.x ) / ( b.y - a.y ) ) in = !in;
    }
    return in;
}

int root( std::vector<int>& of, int i ) {
    while ( of[size_t( i )] != i ) i = of[size_t( i )] = of[size_t( of[size_t( i )] )];
    return i;
}

} // namespace


const char* describe( BoardRule rule ) {
    switch ( rule ) {
    case BoardRule::Short: return "Two nets touch each other";
    case BoardRule::Near: return "Copper is too close";
    case BoardRule::HoleNear: return "A hole is too close to copper";
    case BoardRule::HolesNear: return "Two holes are too close";
    case BoardRule::EdgeNear: return "Copper is too close to the edge";
    case BoardRule::Thin: return "This track is too thin";
    case BoardRule::ViaSmall: return "This via is too small";
    case BoardRule::RingThin: return "Too little copper around a hole";
    case BoardRule::HoleSmall: return "This hole is too small";
    case BoardRule::PartsOverlap: return "Two parts are in each other's way";
    case BoardRule::NoEdge: return "The board has no closed edge";
    case BoardRule::Open: return "Not connected yet";
    case BoardRule::LooseEnd: return "This track ends on nothing";
    case BoardRule::Barred: return "This place has to stay free";
    case BoardRule::Outside: return "A part is beside the board";
    case BoardRule::OldArea: return "A copper area must be filled again";
    case BoardRule::PinInPart: return "A pin comes up in another part";
    case BoardRule::HoleInPart: return "A hole is below another part";
    }
    return "";
}


Copper::Copper( const Board& board, const Rules& rules ) : board_( board ), rules_( rules ) {
    int copper = 0;
    for ( const auto& layer : board.layers ) {
        bits_.push_back( layer.kind == LayerKind::Copper && copper < 64 ? copper++ : -1 );
        if ( bits_.back() >= 0 ) all_ |= uint64_t( 1 ) << bits_.back();
    }
    for ( const auto& name : board.net_names ) classes.push_back( rules.of( name ) );
    std::map<std::string, int> numbers;
    for ( size_t i = 0; i < board.net_names.size(); ++i ) numbers.insert( { board.net_names[i], int( i ) } );
    for ( const auto& name : board.net_names ) {
        const auto other = numbers.find( Rules::partner( name ) );
        partners_.push_back( other == numbers.end() || other->first.empty() ? NO_NET : other->second );
    }

    // The squares fit the board, however large it is.
    Box box = board.extent.empty() ? Box{ 0, 0, 1, 1 } : board.extent.grown( 1 );
    corner_ = { box.x0, box.y0 };
    square_ = std::max( 1.0f, std::sqrt( box.width() * box.height() / float( MAX_SQUARES ) ) );
    columns_ = int( box.width() / square_ ) + 1;
    rows_ = int( box.height() / square_ ) + 1;
    squares_.resize( size_t( columns_ ) * size_t( rows_ ) );

    std::map<size_t, int> known; // Items by their place in the file.
    const auto add = [&]( Kind kind, size_t index, int net, int part, uint64_t layers, size_t source, Point at ) {
        Item item;
        item.kind = kind;
        item.index = int( index );
        item.net = net;
        item.part = part;
        item.layers = layers;
        item.clearance = classes[size_t( net )].clearance;
        item.source = source;
        item.at = at;
        items.push_back( item );
        return int( items.size() ) - 1;
    };
    for ( size_t i = 0; i < board.pads.size(); ++i ) {
        const auto& pad = board.pads[i];
        uint64_t layers = 0;
        for ( const auto* list : { &pad.fills, &pad.strokes } )
            for ( const auto& [layer, at] : *list ) layers |= layer < 0 ? all_ : bit( layer );
        // The copper can be beside the place of the pad.
        Box box;
        for ( const auto& [layer, at] : pad.fills ) box.add( ( layer < 0 ? board.through : board.layers[size_t( layer )] ).fills[at].box );
        for ( const auto& [layer, at] : pad.strokes ) {
            const auto& s = ( layer < 0 ? board.through : board.layers[size_t( layer )] ).strokes[at];
            Box line;
            line.add( s.a ), line.add( s.b );
            box.add( line.grown( s.width / 2 ) );
        }
        const int item = known[pad.source] = add( Kind::Pad, i, pad.net, pad.part, layers, pad.source, box.empty() || box.contains( pad.at ) ? pad.at : box.center() );
        if ( pad.cut >= 0 ) cuts_.push_back( { pad.at, std::max( pad.cut - SAME, SAME ) } );
        items[size_t( item )].at_edge = pad.at_edge;
        if ( pad.clearance > 0 ) items[size_t( item )].clearance = std::max( pad.clearance, rules.clearance ), items[size_t( item )].own_clearance = true;
    }
    for ( size_t i = 0; i < board.tracks.size(); ++i ) {
        const auto& t = board.tracks[i];
        known[t.source] = add( Kind::Track, i, t.net, NO_OWNER, bit( t.layer ), t.source, { ( t.a.x + t.b.x ) / 2, ( t.a.y + t.b.y ) / 2 } );
    }
    for ( size_t i = 0; i < board.vias.size(); ++i ) {
        const auto& v = board.vias[i];
        uint64_t layers = 0;
        for ( int l = v.first; l <= v.last; ++l ) layers |= bit( l );
        known[v.source] = add( Kind::Via, i, v.net, NO_OWNER, layers, v.source, v.at );
    }

    const auto take = [&]( const BoardLayer& layer, uint64_t layers ) {
        std::set<size_t> areas;
        for ( const auto& f : layer.fills ) {
            int item;
            if ( f.zone ) {
                item = add( Kind::Area, areas_.size(), f.net, NO_OWNER, layers, f.source, board.points[f.begin] );
                items.back().clearance = std::max( f.clearance, classes[size_t( f.net )].clearance );
                areas.insert( f.source );
            } else if ( const auto found = known.find( f.source ); found != known.end() ) item = found->second;
            else item = known[f.source] = add( Kind::Figure, 0, f.net, f.part, layers, f.source, board.points[f.begin] );
            items[size_t( item )].layers |= layers;
            areas_.push_back( { item, &f } );
            for ( size_t i = 0, k = f.count - 1; i < f.count; k = i++ ) put( { board.points[f.begin + k], board.points[f.begin + i], 0, item, layers } );
        }
        for ( const auto& s : layer.strokes ) {
            if ( areas.count( s.source ) ) continue; // The round edge of an area in older files.
            const auto found = known.find( s.source );
            const int item = found != known.end() ? found->second : ( known[s.source] = add( Kind::Figure, 0, s.net, s.part, layers, s.source, s.a ) );
            items[size_t( item )].layers |= layers;
            put( { s.a, s.b, s.width / 2, item, layers } );
        }
    };
    for ( size_t i = 0; i < board.layers.size(); ++i )
        if ( bits_[i] >= 0 ) take( board.layers[i], bit( int( i ) ) );
    take( board.through, all_ );

    for ( size_t i = 0; i < board.holes.size(); ++i ) {
        const auto& h = board.holes[i];
        const auto owner = known.find( h.source );
        const uint64_t layers = h.via && owner != known.end() ? items[size_t( owner->second )].layers : all_;
        const int item = add( Kind::Hole, i, h.drill.net, h.drill.part, layers, h.source, { ( h.drill.a.x + h.drill.b.x ) / 2, ( h.drill.a.y + h.drill.b.y ) / 2 } );
        if ( !h.plated && owner != known.end() && items[size_t( owner->second )].own_clearance ) items[size_t( item )].clearance = items[size_t( owner->second )].clearance, items[size_t( item )].own_clearance = true;
        put( { h.drill.a, h.drill.b, h.drill.width / 2, item, layers } );
    }
    for ( const auto& layer : board.layers )
        if ( layer.kind == LayerKind::Edge )
            for ( const auto& s : layer.strokes ) put( { s.a, s.b, 0, add( Kind::Edge, 0, NO_NET, s.part, all_, s.source, s.a ), all_ } );
    first_barred_ = items.size();
    for ( size_t i = 0; i < board.barred.size(); ++i ) {
        const auto& b = board.barred[i];
        uint64_t layers = 0;
        for ( const int l : b.layers ) layers |= bit( l );
        const int item = add( Kind::Barred, i, NO_NET, NO_OWNER, layers, b.source, b.outline[0] );
        for ( size_t k = 0; k < b.outline.size(); ++k ) put( { b.outline[k], b.outline[( k + 1 ) % b.outline.size()], 0, item, layers } );
    }
    seen_.assign( pieces.size(), 0 );
    widest_ = rules.clearance;
    for ( const auto& item : items ) widest_ = std::max( widest_, item.clearance );
}

uint64_t Copper::bit( int layer ) const {
    return layer < 0 || bits_[size_t( layer )] < 0 ? 0 : uint64_t( 1 ) << bits_[size_t( layer )];
}

// Goes along the rows of squares that a line crosses.
template <typename F>
static void squares( const Copper::Piece& p, float grow, Point corner, float square, int columns, int rows, F found ) {
    const float reach = p.radius + grow;
    const float y0 = std::min( p.a.y, p.b.y ) - reach, y1 = std::max( p.a.y, p.b.y ) + reach;
    const int first = std::clamp( int( std::floor( ( y0 - corner.y ) / square ) ), 0, rows - 1 ), last = std::clamp( int( std::floor( ( y1 - corner.y ) / square ) ), 0, rows - 1 );
    const float dy = p.b.y - p.a.y;
    for ( int row = first; row <= last; ++row ) {
        // The part of the line that can reach this row.
        float t0 = 0, t1 = 1;
        if ( std::fabs( dy ) > 1e-6f ) {
            const float low = corner.y + float( row ) * square - reach, high = corner.y + float( row + 1 ) * square + reach;
            t0 = ( low - p.a.y ) / dy, t1 = ( high - p.a.y ) / dy;
            if ( t0 > t1 ) std::swap( t0, t1 );
            t0 = std::clamp( t0, 0.0f, 1.0f ), t1 = std::clamp( t1, 0.0f, 1.0f );
        }
        const float xa = p.a.x + t0 * ( p.b.x - p.a.x ), xb = p.a.x + t1 * ( p.b.x - p.a.x );
        const int left = std::clamp( int( std::floor( ( std::min( xa, xb ) - reach - corner.x ) / square ) ), 0, columns - 1 );
        const int right = std::clamp( int( std::floor( ( std::max( xa, xb ) + reach - corner.x ) / square ) ), 0, columns - 1 );
        for ( int column = left; column <= right; ++column ) found( size_t( row ) * size_t( columns ) + size_t( column ) );
    }
}

void Copper::put( const Piece& piece ) {
    if ( pieces.size() >= 0xfffffff0u ) return;
    const auto index = uint32_t( pieces.size() );
    pieces.push_back( piece );
    squares( piece, 0, corner_, square_, columns_, rows_, [&]( size_t s ) { squares_[s].push_back( index ); } );
}

template <typename F>
void Copper::visit( const Piece& piece, float reach, uint32_t first, F found ) const {
    ++look_;
    squares( piece, reach, corner_, square_, columns_, rows_, [&]( size_t s ) {
        // The numbers in a square go up.
        const auto& all = squares_[s];
        const auto begin = first ? std::lower_bound( all.begin(), all.end(), first ) : all.begin();
        visits_ += size_t( all.end() - begin );
        for ( auto i = begin; i != all.end(); ++i )
            if ( seen_[*i] != look_ ) seen_[*i] = look_, found( int( *i ) );
    } );
}

void Copper::around( const Piece& piece, float reach, const std::function<void( int )>& found ) const {
    visit( piece, reach, 0, found );
}

float Copper::distance( const Piece& p, const Piece& q, Point* where ) {
    const float d1 = cross( p.a, p.b, q.a ), d2 = cross( p.a, p.b, q.b ), d3 = cross( q.a, q.b, p.a ), d4 = cross( q.a, q.b, p.b );
    if ( ( ( d1 > 0 && d2 < 0 ) || ( d1 < 0 && d2 > 0 ) ) && ( ( d3 > 0 && d4 < 0 ) || ( d3 < 0 && d4 > 0 ) ) ) {
        if ( where ) {
            const float t = d3 / ( d3 - d4 );
            *where = { p.a.x + t * ( p.b.x - p.a.x ), p.a.y + t * ( p.b.y - p.a.y ) };
        }
        // Also a side without any width goes through the other one, by this much.
        const float deep = std::min( { far( nearest( q.a, q.b, p.a ), p.a ), far( nearest( q.a, q.b, p.b ), p.b ), far( nearest( p.a, p.b, q.a ), q.a ), far( nearest( p.a, p.b, q.b ), q.b ) } );
        return -p.radius - q.radius - deep;
    }
    float best = 1e9f;
    const auto look = [&]( Point on, Point from, Point to ) {
        const Point n = nearest( from, to, on );
        const float d = far( n, on );
        if ( d < best ) {
            best = d;
            if ( where ) *where = { ( n.x + on.x ) / 2, ( n.y + on.y ) / 2 };
        }
    };
    look( p.a, q.a, q.b ), look( p.b, q.a, q.b ), look( q.a, p.a, p.b ), look( q.b, p.a, p.b );
    return best - p.radius - q.radius;
}

float Copper::between( const Item& a, const Item& b ) const {
    if ( a.own_clearance || b.own_clearance ) return std::max( a.own_clearance ? a.clearance : 0, b.own_clearance ? b.clearance : 0 );
    const float usual = std::max( a.clearance, b.clearance );
    // The two nets of a pair can be closer together.
    const bool pair = a.net != NO_NET && b.net != NO_NET && partners_[size_t( a.net )] == b.net && a.kind != Kind::Area && b.kind != Kind::Area;
    return std::max( pair ? std::min( usual, classes[size_t( a.net )].gap ) : usual, rules_.clearance );
}

float Copper::hole_room( const Item& a, const Item& b ) const {
    float room = rules_.hole_to_copper;
    for ( const auto* i : { &a, &b } )
        if ( i->kind == Kind::Hole && i->own_clearance ) room = std::max( room, i->clearance );
    return room;
}

// Whether a track, a via or a pad may not be there.
bool Copper::bars( const Item& item, Kind kind ) const {
    const auto& b = board_.barred[size_t( item.index )];
    return kind == Kind::Via ? b.vias : kind == Kind::Track ? b.tracks : b.pads;
}

// A track that comes from the middle of a castellated pad goes through the edge there.
bool Copper::through_cut( const Piece& track, const Piece& edge ) const {
    if ( cuts_.empty() ) return false;
    Point at;
    const float away = distance( track, edge, &at );
    for ( const auto& cut : cuts_ ) {
        const bool first = far( track.a, cut.at ) <= cut.reach, last = far( track.b, cut.at ) <= cut.reach;
        // Only where the edge goes through the pad, not further on.
        if ( ( !first && !last ) || far( at, cut.at ) > cut.reach ) continue;
        if ( first && last ) return true;
        const Point other = first ? track.b : track.a;
        // One that stays along the edge is still too close to it.
        const float room = far( nearest( edge.a, edge.b, other ), other ) - track.radius;
        if ( room >= rules_.edge || ( room > 0 && away <= 0 ) ) return true;
    }
    return false;
}

Point Copper::inward( const Fresh& fresh, Point to, const std::set<size_t>& ignored ) const {
    const Point from = fresh.piece.a;
    const auto cut = [&]( Point p ) { return std::any_of( cuts_.begin(), cuts_.end(), [&]( const Cut& c ) { return far( c.at, p ) <= c.reach; } ); };
    if ( !cut( from ) ) return from;
    Point best = from;
    float least = 1e9f;
    for ( int d = 0; d < 8; ++d )
        for ( float length = 0.25f; length < 4; length += 0.25f ) {
            const float turn = float( d ) * 0.785398163f;
            const Point end{ from.x + length * std::cos( turn ), from.y + length * std::sin( turn ) };
            if ( length + far( end, to ) >= least || cut( end ) ) continue;
            auto way = fresh, stay = fresh;
            way.piece.b = stay.piece.a = stay.piece.b = end;
            if ( obstacle( stay, ignored ) >= 0 || obstacle( way, ignored ) >= 0 ) continue;
            least = length + far( end, to ), best = end;
        }
    return best;
}

// The figures of parts that tie nets together, by the first group that they touch.
std::map<int, Copper::Tie> Copper::tie_figures() const {
    std::map<int, Tie> figures;
    for ( const auto& c : contacts_ )
        for ( const auto& [one, other] : { std::pair( c.one, c.other ), std::pair( c.other, c.one ) } ) {
            const auto &figure = items[size_t( one )], &pad = items[size_t( other )];
            if ( figure.kind != Kind::Figure || pad.kind != Kind::Pad || figure.part == NO_OWNER || figure.part != pad.part || c.distance > SAME ) continue;
            const auto& number = board_.pads[size_t( pad.index )].number;
            for ( const auto& group : board_.parts[size_t( figure.part )].ties ) {
                if ( std::find( group.begin(), group.end(), number ) == group.end() ) continue;
                auto& known = figures[one].pads;
                if ( !known || &group < known ) known = &group;
                break;
            }
        }
    if ( figures.empty() ) return figures;
    std::map<std::pair<int, std::string>, std::set<int>> nets;
    for ( const auto& p : board_.pads )
        if ( p.part != NO_OWNER && !board_.parts[size_t( p.part )].ties.empty() ) nets[{ p.part, p.number }].insert( p.net );
    for ( auto& [item, tie] : figures )
        for ( const auto& number : *tie.pads )
            if ( const auto found = nets.find( { items[size_t( item )].part, number } ); found != nets.end() ) tie.nets.insert( found->second.begin(), found->second.end() );
    return figures;
}

// Copper that is one connection on purpose.
bool Copper::excused( int one, int other, const std::map<int, Tie>& figures ) const {
    const auto &a = items[size_t( one )], &b = items[size_t( other )];
    const auto in = [&]( const std::vector<std::string>& group, const Item& pad ) { return std::find( group.begin(), group.end(), board_.pads[size_t( pad.index )].number ) != group.end(); };
    if ( a.kind == Kind::Pad && b.kind == Kind::Pad && a.part == b.part && a.part != NO_OWNER ) {
        const auto& ties = board_.parts[size_t( a.part )].ties;
        return std::any_of( ties.begin(), ties.end(), [&]( const auto& group ) { return in( group, a ) && in( group, b ); } );
    }
    for ( const bool turned : { false, true } ) {
        const auto found = figures.find( turned ? other : one );
        if ( found == figures.end() ) continue;
        const auto &figure = turned ? b : a, &thing = turned ? a : b;
        const auto& tie = found->second;
        if ( thing.kind == Kind::Pad && thing.part == figure.part ) return in( *tie.pads, thing );
        // The hole of a via still needs its room.
        if ( thing.kind == Kind::Hole && thing.part != figure.part ) return false;
        return tie.nets.count( thing.net ) > 0;
    }
    return false;
}

std::string Copper::name( int index ) const {
    const auto& item = items[size_t( index )];
    const auto net = [&] { return item.net == NO_NET ? std::string() : " of " + board_.nets[size_t( item.net )]; };
    const auto part = [&] { return item.part == NO_OWNER ? std::string() : " of " + board_.parts[size_t( item.part )].reference; };
    switch ( item.kind ) {
    case Kind::Pad: return ( board_.pads[size_t( item.index )].number.empty() ? "a pad" : "pad " + board_.pads[size_t( item.index )].number ) + part();
    case Kind::Track: return "a track" + net();
    case Kind::Via: return "a via" + net();
    case Kind::Area: return "a copper area" + net();
    case Kind::Hole: if ( item.index < 0 ) return "a via" + net();
        return board_.holes[size_t( item.index )].via ? "the hole of a via" + net() : "a hole" + part();
    case Kind::Edge: return "the edge";
    case Kind::Barred: return board_.barred[size_t( item.index )].text ? "letters in copper" : "a place where the board wants none";
    case Kind::Figure: break;
    }
    return "copper" + part();
}


// Finds every two things that are too close, or that touch and are one net.
void Copper::find_contacts() const {
    if ( known_ ) return;
    known_ = true;
    visits_ = 0;
    float widest = std::max( { rules_.clearance, rules_.edge, rules_.hole_to_copper, rules_.hole_to_hole } );
    for ( const auto& item : items ) widest = std::max( widest, item.clearance );

    std::map<std::pair<int, int>, size_t> known;
    size_t looks = 0;
    const auto note = [&]( int one, int other, float distance, Point at, bool joined ) {
        const auto [found, fresh] = known.insert( { { std::min( one, other ), std::max( one, other ) }, contacts_.size() } );
        if ( fresh ) {
            if ( contacts_.size() >= MAX_CONTACTS ) complete_ = false;
            else contacts_.push_back( { one, other, distance, at, joined } );
        } else if ( found->second < contacts_.size() ) {
            auto& c = contacts_[found->second];
            c.joined = c.joined || joined;
            if ( distance < c.distance ) c.distance = distance, c.at = at;
        }
    };
    // Below zero: these two never matter to each other.
    const auto one_net = []( const Item& a, const Item& b ) { return a.net != NO_NET && a.net == b.net && a.kind != Kind::Edge && b.kind != Kind::Edge; };
    const auto needed = [&]( const Item& a, const Item& b ) {
        if ( a.kind == Kind::Barred || b.kind == Kind::Barred ) return -1.0f; // Has a look of its own.
        const bool holes = a.kind == Kind::Hole || b.kind == Kind::Hole, edge = a.kind == Kind::Edge || b.kind == Kind::Edge;
        if ( holes && edge ) return -1.0f;
        if ( edge ) return a.kind == b.kind || a.at_edge || b.at_edge ? -1.0f : rules_.edge;
        if ( a.kind == Kind::Hole && b.kind == Kind::Hole ) return rules_.hole_to_hole;
        if ( holes ) return a.net != NO_NET && a.net == b.net ? -1.0f : hole_room( a, b );
        // Drawings without a net can touch each other, together they are one figure.
        if ( a.kind == Kind::Figure && b.kind == Kind::Figure && a.net == b.net && a.net == NO_NET ) return -1.0f;
        return a.net != NO_NET && a.net == b.net ? 0.0f : between( a, b );
    };

    for ( size_t i = 0; i < pieces.size() && complete_; ++i ) {
        const auto& p = pieces[i];
        const auto& a = items[size_t( p.item )];
        visit( p, widest, uint32_t( i + 1 ), [&]( int k ) {
            ++looks;
            const auto& q = pieces[size_t( k )];
            if ( q.item == p.item || !( p.layers & q.layers ) ) return;
            const auto& b = items[size_t( q.item )];
            if ( a.source == b.source ) return;
            const float room = needed( a, b );
            if ( room < 0 ) return;
            Point at;
            const float d = distance( p, q, &at );
            if ( a.kind == Kind::Edge || b.kind == Kind::Edge ) {
                const auto &edge = a.kind == Kind::Edge ? p : q, &other = a.kind == Kind::Edge ? q : p;
                if ( d < room && items[size_t( other.item )].kind == Kind::Track && through_cut( other, edge ) ) return;
            }
            if ( one_net( a, b ) && !( a.kind == Kind::Hole && b.kind == Kind::Hole ) ) {
                if ( d <= SAME ) note( p.item, q.item, d, at, true );
            } else if ( d < room - LESS || d < -SAME ) note( p.item, q.item, d, at, false );
        } );
        if ( looks + visits_ > MAX_LOOKS ) complete_ = false;
    }

    // Something can also be in the middle of an area, away from its sides.
    struct Spot {
        Point at;
        int item;
        uint64_t layers;
        float radius;
    };
    std::vector<Spot> spots;
    if ( !areas_.empty() ) {
        for ( const auto& p : pieces ) {
            const auto kind = items[size_t( p.item )].kind;
            if ( kind == Kind::Hole || kind == Kind::Edge || kind == Kind::Barred ) continue;
            for ( const Point at : { p.a, p.b } ) spots.push_back( { at, p.item, p.layers, p.radius } );
        }
    }
    std::sort( spots.begin(), spots.end(), []( const Spot& a, const Spot& b ) { return a.at.y < b.at.y; } );
    const auto below = []( const Spot& s, float y ) { return s.at.y < y; };
    for ( const auto& area : areas_ ) {
        const auto& f = *area.fill;
        const auto& own = items[size_t( area.item )];
        std::vector<Spot> near;
        for ( auto it = std::lower_bound( spots.begin(), spots.end(), f.box.y0, below ); it != spots.end() && it->at.y <= f.box.y1; ++it ) {
            if ( it->item != area.item && ( it->layers & own.layers ) && f.box.contains( it->at ) && items[size_t( it->item )].source != own.source ) near.push_back( *it );
        }
        looks += spots.size() / 8;
        std::vector<bool> in( near.size() );
        for ( size_t i = 0, k = f.count - 1; i < f.count; k = i++ ) {
            const Point a = board_.points[f.begin + k], b = board_.points[f.begin + i];
            if ( a.y == b.y ) continue;
            const float low = std::min( a.y, b.y ), high = std::max( a.y, b.y );
            for ( auto it = std::lower_bound( near.begin(), near.end(), low, below ); it != near.end() && it->at.y < high; ++it, ++looks )
                if ( it->at.x < a.x + ( it->at.y - a.y ) * ( b.x - a.x ) / ( b.y - a.y ) ) in[size_t( it - near.begin() )] = !in[size_t( it - near.begin() )];
        }
        for ( size_t i = 0; i < near.size(); ++i )
            if ( in[i] ) {
                const float room = needed( own, items[size_t( near[i].item )] );
                // Two that only touch are not in each other.
                if ( room == 0 && near[i].radius < SAME && !one_net( own, items[size_t( near[i].item )] ) ) {
                    float deep = 1e9f;
                    for ( size_t n = 0, k = f.count - 1; n < f.count; k = n++ ) deep = std::min( deep, far( nearest( board_.points[f.begin + k], board_.points[f.begin + n], near[i].at ), near[i].at ) );
                    looks += f.count;
                    if ( deep <= SAME ) continue;
                }
                if ( room >= 0 ) note( area.item, near[i].item, -near[i].radius, near[i].at, one_net( own, items[size_t( near[i].item )] ) );
            }
        if ( looks > MAX_LOOKS ) {
            complete_ = false;
            break;
        }
    }

    groups_.resize( items.size() );
    std::iota( groups_.begin(), groups_.end(), 0 );
    for ( const auto& c : contacts_ )
        if ( c.joined ) groups_[size_t( root( groups_, c.one ) )] = root( groups_, c.other );
    for ( size_t i = 0; i < groups_.size(); ++i ) groups_[i] = root( groups_, int( i ) );
}

const std::vector<int>& Copper::groups() const {
    find_contacts();
    return groups_;
}


std::vector<Airwire> Copper::airwires() const {
    find_contacts();
    struct End {
        Point at;
        int item;
    };
    std::map<int, std::vector<End>> nets;
    for ( size_t i = 0; i < items.size(); ++i ) {
        const auto& item = items[i];
        if ( item.net == NO_NET || item.kind == Kind::Hole || item.kind == Kind::Edge || item.kind == Kind::Barred || !item.layers ) continue;
        auto& ends = nets[item.net];
        if ( item.kind == Kind::Track ) {
            const auto& t = board_.tracks[size_t( item.index )];
            ends.push_back( { t.a, int( i ) } ), ends.push_back( { t.b, int( i ) } );
        } else if ( item.kind == Kind::Area ) {
            const auto& f = *areas_[size_t( item.index )].fill;
            for ( size_t k = 0; k < f.count; k += std::max<size_t>( 1, f.count / AREA_ENDS ) ) ends.push_back( { board_.points[f.begin + k], int( i ) } );
        } else ends.push_back( { item.at, int( i ) } );
    }

    std::vector<Airwire> result;
    for ( auto& entry : nets ) {
        const int net = entry.first;
        auto& ends = entry.second;
        std::set<int> wanted;
        for ( const auto& e : ends ) {
            if ( items[size_t( e.item )].kind != Kind::Area && ( items[size_t( e.item )].kind != Kind::Figure || items[size_t( e.item )].part == NO_OWNER ) ) wanted.insert( groups_[size_t( e.item )] );
        }
        // An area, or a figure of a part, does not need a connection on its own.
        if ( wanted.size() < 2 ) continue;
        ends.erase( std::remove_if( ends.begin(), ends.end(), [&]( const End& e ) { return !wanted.count( groups_[size_t( e.item )] ); } ), ends.end() );
        if ( ends.size() > MAX_ENDS )
            ends.erase( std::remove_if( ends.begin(), ends.end(), [&]( const End& e ) { return items[size_t( e.item )].kind != Kind::Pad; } ), ends.end() );

        // Grows one group until it has all, each time by the nearest end.
        std::vector<float> away( ends.size(), 1e9f );
        std::vector<size_t> from( ends.size() );
        std::vector<bool> done( ends.size() );
        const auto take = [&]( int group ) {
            for ( size_t i = 0; i < ends.size(); ++i ) {
                if ( groups_[size_t( ends[i].item )] != group ) continue;
                done[i] = true;
                for ( size_t k = 0; k < ends.size(); ++k )
                    if ( !done[k] )
                        if ( const float d = far( ends[i].at, ends[k].at ); d < away[k] ) away[k] = d, from[k] = i;
            }
        };
        take( groups_[size_t( ends[0].item )] );
        for ( size_t left = wanted.size() - 1; left; --left ) {
            size_t best = ends.size();
            for ( size_t k = 0; k < ends.size(); ++k )
                if ( !done[k] && ( best == ends.size() || away[k] < away[best] ) ) best = k;
            if ( best == ends.size() ) break;
            const auto &a = ends[from[best]], &b = ends[best];
            result.push_back( { a.at, b.at, net, items[size_t( a.item )].source, items[size_t( b.item )].source, items[size_t( a.item )].layers, items[size_t( b.item )].layers } );
            take( groups_[size_t( b.item )] );
        }
    }
    return result;
}


int Copper::obstacle( const Fresh& fresh, const std::set<size_t>& ignored ) const {
    int worst = -1;
    float least = 0;
    obstacles( fresh, ignored, [&]( int item, float missing ) {
        // The copper around a hole says more than the hole itself.
        const bool hole = items[size_t( item )].kind == Kind::Hole, before = worst >= 0 && items[size_t( worst )].kind == Kind::Hole;
        if ( worst < 0 || ( hole == before ? missing > least : before ) ) least = missing, worst = item;
    } );
    return worst;
}

void Copper::obstacles( const Fresh& fresh, const std::set<size_t>& ignored, const std::function<void( int, float )>& found ) const {
    const auto& p = fresh.piece;
    const float own = fresh.clearance >= 0 ? fresh.clearance : classes[size_t( fresh.net )].clearance;
    const float widest = std::max( { own, widest_, rules_.edge, rules_.hole_to_copper, rules_.hole_to_hole } );
    Item a;
    a.kind = fresh.drill > 0 ? Kind::Via : Kind::Track;
    a.net = fresh.net;
    a.clearance = std::max( own, rules_.clearance );
    a.own_clearance = fresh.clearance >= 0;

    around( p, widest, [&]( int k ) {
        const auto& q = pieces[size_t( k )];
        const auto& b = items[size_t( q.item )];
        if ( b.kind == Kind::Area || !( p.layers & q.layers ) || ignored.count( b.source ) ) return;
        if ( b.kind == Kind::Barred && !bars( b, fresh.drill > 0 ? Kind::Via : Kind::Track ) ) return;
        const bool same = a.net != NO_NET && a.net == b.net;
        const float d = distance( p, q );
        float room = b.kind == Kind::Edge ? rules_.edge : b.kind == Kind::Hole ? hole_room( a, b ) : b.kind == Kind::Barred && !board_.barred[size_t( b.index )].text ? 0 : between( a, b );
        // The short lines of a curve are a little inside the real one.
        if ( b.kind == Kind::Track && b.index >= 0 && board_.tracks[size_t( b.index )].curved ) room += ROUND;
        if ( same && b.kind != Kind::Edge ) room = -1e9f;
        float missing = room - d;
        if ( fresh.drill > 0 ) {
            const float bare = d + p.radius - fresh.drill / 2; // From the hole itself.
            if ( b.kind == Kind::Hole ) missing = std::max( missing, rules_.hole_to_hole - bare );
            else if ( !same && b.kind != Kind::Edge && b.kind != Kind::Barred ) missing = std::max( missing, rules_.hole_to_copper - bare );
        }
        if ( missing <= LEAST || ( b.kind == Kind::Edge && !fresh.drill && through_cut( p, q ) ) ) return;
        found( q.item, missing );
    } );
}

void Copper::lay( const Fresh& fresh, int number ) {
    const auto place = [&]( Kind kind, float radius ) {
        Item item;
        item.kind = kind;
        item.net = fresh.net;
        item.layers = fresh.piece.layers;
        item.clearance = fresh.clearance >= 0 ? fresh.clearance : classes[size_t( fresh.net )].clearance;
        item.source = size_t( -1 ) - size_t( number );
        item.at = fresh.piece.a;
        items.push_back( item );
        Piece piece = fresh.piece;
        piece.radius = radius;
        piece.item = int( items.size() ) - 1;
        widest_ = std::max( widest_, item.clearance );
        laid_.push_back( pieces.size() );
        put( piece );
        seen_.push_back( 0 );
    };
    place( fresh.drill > 0 ? Kind::Via : Kind::Track, fresh.piece.radius );
    if ( fresh.drill > 0 ) place( Kind::Hole, fresh.drill / 2 );
}

void Copper::lift( int number ) {
    for ( const size_t i : laid_ )
        if ( laid( items[size_t( pieces[i].item )] ) == number ) pieces[i].layers = 0;
    laid_.erase( std::remove_if( laid_.begin(), laid_.end(), [&]( size_t i ) { return !pieces[i].layers; } ), laid_.end() );
}

std::string Copper::blocked( const Fresh& fresh, const std::set<size_t>& ignored ) const {
    int item = obstacle( fresh, ignored );
    if ( item < 0 ) item = covering( fresh, ignored );
    return item < 0 ? std::string() : name( item );
}

// In the middle of a figure there is no side nearby.
int Copper::covering( const Fresh& fresh, const std::set<size_t>& ignored ) const {
    const auto& p = fresh.piece;
    for ( const auto& area : areas_ ) {
        const auto& b = items[size_t( area.item )];
        if ( b.kind == Kind::Area || !( b.layers & p.layers ) || ( fresh.net != NO_NET && fresh.net == b.net ) || ignored.count( b.source ) ) continue;
        if ( board_.inside( *area.fill, p.a ) || board_.inside( *area.fill, p.b ) ) return area.item;
    }
    for ( size_t i = first_barred_; i < first_barred_ + board_.barred.size(); ++i ) {
        const auto& b = items[i];
        if ( !( b.layers & p.layers ) || !bars( b, fresh.drill > 0 ? Kind::Via : Kind::Track ) ) continue;
        const auto& outline = board_.barred[size_t( b.index )].outline;
        if ( inside( outline, p.a ) || inside( outline, p.b ) ) return int( i );
    }
    return -1;
}


// The room that parts keep for themselves.
void Copper::courtyards( const std::function<void( BoardFault )>& add ) const {
    struct Yard {
        std::vector<Piece> sides;
        Box box;
    };
    size_t looks = 0;
    const auto crosses = []( const Piece& p, const Piece& q ) {
        const float d1 = cross( p.a, p.b, q.a ), d2 = cross( p.a, p.b, q.b ), d3 = cross( q.a, q.b, p.a ), d4 = cross( q.a, q.b, p.b );
        const float least = 0.01f * far( p.a, p.b ), small = 0.01f * far( q.a, q.b );
        return ( ( d1 > least && d2 < -least ) || ( d1 < -least && d2 > least ) ) && ( ( d3 > small && d4 < -small ) || ( d3 < -small && d4 > small ) );
    };
    std::set<std::pair<size_t, int>> told; // A part can have room on both sides.
    for ( const bool back : { false, true } ) {
        const int number = board_.layer( back ? "B.CrtYd" : "F.CrtYd" );
        if ( number < 0 ) continue;
        const auto& layer = board_.layers[size_t( number )];
        std::map<int, Yard> yards;
        const auto side = [&]( int part, Point a, Point b ) {
            if ( part == NO_OWNER || ( a.x == b.x && a.y == b.y ) ) return;
            auto& yard = yards[part];
            yard.sides.push_back( { a, b, 0, 0, 1 } );
            yard.box.add( a ), yard.box.add( b );
        };
        for ( const auto& s : layer.strokes ) side( s.part, s.a, s.b );
        std::set<size_t> outlined;
        for ( const auto& s : layer.strokes ) outlined.insert( s.source );
        for ( const auto& f : layer.fills )
            if ( !outlined.count( f.source ) )
                for ( size_t i = 0, k = f.count - 1; i < f.count; k = i++ ) side( f.part, board_.points[f.begin + k], board_.points[f.begin + i] );

        const auto inside = []( const Yard& yard, Point p ) {
            bool in = false;
            for ( const auto& s : yard.sides )
                if ( ( s.a.y > p.y ) != ( s.b.y > p.y ) && p.x < s.a.x + ( p.y - s.a.y ) * ( s.b.x - s.a.x ) / ( s.b.y - s.a.y ) ) in = !in;
            return in;
        };
        // From left to right, so that only those beside each other are compared.
        std::vector<std::map<int, Yard>::const_iterator> order;
        for ( auto it = yards.cbegin(); it != yards.cend(); ++it ) order.push_back( it );
        std::stable_sort( order.begin(), order.end(), []( const auto& a, const auto& b ) { return a->second.box.x0 < b->second.box.x0; } );
        for ( size_t i = 0; i < order.size(); ++i )
            for ( size_t k = i + 1; k < order.size() && order[k]->second.box.x0 < order[i]->second.box.x1; ++k ) {
                const auto one = order[i]->first < order[k]->first ? order[i] : order[k], other = one == order[i] ? order[k] : order[i];
                const Box room = one->second.box.grown( -0.01f ); // Side by side is no overlap.
                if ( ( looks += 16 ) > MAX_LOOKS ) {
                    complete_ = false;
                    return;
                }
                if ( room.empty() || !room.overlaps( other->second.box ) ) continue;
                if ( ( looks += one->second.sides.size() * other->second.sides.size() ) > MAX_LOOKS ) {
                    complete_ = false;
                    return;
                }
                Point at;
                bool hit = false;
                for ( const auto& p : one->second.sides ) {
                    for ( const auto& q : other->second.sides ) {
                        hit = crosses( p, q );
                        if ( hit ) {
                            distance( p, q, &at );
                            break;
                        }
                    }
                    if ( hit ) break;
                }
                // Round ones cross where their sides hardly turn; then look at the corners.
                for ( const auto& [in, around] : { std::pair( &one->second, &other->second ), std::pair( &other->second, &one->second ) } )
                    for ( size_t i = 0; i < 2 * in->sides.size() && !hit; ++i ) {
                        // Parts in one row overlap with their corners on a side, so the middles count too.
                        const auto& side = in->sides[i / 2];
                        const Point p = i % 2 ? Point{ ( side.a.x + side.b.x ) / 2, ( side.a.y + side.b.y ) / 2 } : side.a;
                        if ( !inside( *around, p ) ) continue;
                        float deep = 1e9f;
                        for ( const auto& s : around->sides ) deep = std::min( deep, far( nearest( s.a, s.b, p ), p ) );
                        if ( deep > 0.01f ) hit = true, at = p;
                    }
                // One inside the other, or exactly on it.
                for ( const auto& [in, around] : { std::pair( &one->second, &other->second ), std::pair( &other->second, &one->second ) } )
                    if ( !hit && inside( *around, in->box.center() ) && inside( *in, in->box.center() ) ) hit = true, at = in->box.center();
                const auto &a = board_.parts[size_t( one->first )], &b = board_.parts[size_t( other->first )];
                if ( hit ) add( { BoardRule::PartsOverlap, true, at, a.reference + " and " + b.reference, a.source, b.source } );
            }

        // What comes through the board from another part, and places where no part may be.
        const auto touches = [&]( const Yard& yard, const Piece& p ) {
            looks += yard.sides.size();
            if ( inside( yard, p.a ) || inside( yard, p.b ) ) return true;
            return std::any_of( yard.sides.begin(), yard.sides.end(), [&]( const Piece& s ) { return distance( s, p ) < -LESS; } );
        };
        for ( const auto& [part, yard] : yards ) {
            looks += board_.holes.size() + board_.barred.size();
            for ( const auto& h : board_.holes ) {
                if ( h.via || h.drill.part == part || h.drill.part == NO_OWNER ) continue;
                Box box;
                box.add( h.drill.a ), box.add( h.drill.b );
                if ( !box.grown( h.drill.width / 2 ).overlaps( yard.box ) || !touches( yard, { h.drill.a, h.drill.b, h.drill.width / 2, 0, 1 } ) || !told.insert( { h.source, part } ).second ) continue;
                const auto &a = board_.parts[size_t( h.drill.part )], &b = board_.parts[size_t( part )];
                add( { h.plated ? BoardRule::PinInPart : BoardRule::HoleInPart, true, h.drill.a, a.reference + " and " + b.reference, h.source, b.source } );
            }
            const uint64_t side = bit( board_.layer( back ? "B.Cu" : "F.Cu" ) );
            for ( size_t i = 0; i < board_.barred.size(); ++i ) {
                const auto& area = board_.barred[i];
                if ( !area.parts || area.part == part || !( items[first_barred_ + i].layers & side ) ) continue;
                Box box;
                for ( const auto& p : area.outline ) box.add( p );
                if ( !box.overlaps( yard.box ) ) continue;
                looks += 2 * yard.sides.size() * area.outline.size();
                Yard place;
                for ( size_t k = 0; k < area.outline.size(); ++k ) place.sides.push_back( { area.outline[k], area.outline[( k + 1 ) % area.outline.size()], 0, 0, 1 } );
                const Yard &own = yard, &other = place;
                bool hit = false;
                for ( const auto& p : yard.sides )
                    for ( const auto& q : place.sides ) hit = hit || crosses( p, q );
                // A corner has to be in it, not only on its side.
                for ( const auto& [in, around] : { std::pair( &own, &other ), std::pair( &other, &own ) } )
                    for ( size_t k = 0; k < 2 * in->sides.size() && !hit; ++k ) {
                        const auto& side = in->sides[k / 2];
                        const Point p = k % 2 ? Point{ ( side.a.x + side.b.x ) / 2, ( side.a.y + side.b.y ) / 2 } : side.a;
                        hit = inside( *around, p ) && std::none_of( around->sides.begin(), around->sides.end(), [&]( const Piece& s ) { return far( nearest( s.a, s.b, p ), p ) < 0.01f; } );
                    }
                const auto& b = board_.parts[size_t( part )];
                if ( hit && told.insert( { area.source, part } ).second ) add( { BoardRule::Barred, true, yard.box.center(), b.reference, b.source, area.source } );
            }
            if ( looks > MAX_LOOKS ) {
                complete_ = false;
                return;
            }
        }
    }
}

// The name of a rule in the project file of KiCad.
static const char* key( const BoardFault& fault ) {
    switch ( fault.rule ) {
    case BoardRule::Short: return "shorting_items";
    case BoardRule::Near: return "clearance";
    case BoardRule::HoleNear: return "hole_clearance";
    case BoardRule::HolesNear: return "hole_to_hole";
    case BoardRule::EdgeNear: return "copper_edge_clearance";
    case BoardRule::Thin: return "track_width";
    case BoardRule::ViaSmall: return "via_diameter";
    case BoardRule::RingThin: return "annular_width";
    case BoardRule::HoleSmall: return "drill_out_of_range";
    case BoardRule::PartsOverlap: return "courtyards_overlap";
    case BoardRule::NoEdge: return "invalid_outline";
    case BoardRule::Open: return "unconnected_items";
    case BoardRule::LooseEnd: return "track_dangling";
    case BoardRule::Barred: return "items_not_allowed";
    case BoardRule::PinInPart: return "pth_inside_courtyard";
    case BoardRule::HoleInPart: return "npth_inside_courtyard";
    case BoardRule::Outside:
    case BoardRule::OldArea: break;
    }
    return "";
}

Copper::Result Copper::check() const {
    find_contacts();
    Result result;
    int counts[2] = {};
    const auto add = [&]( BoardFault fault ) {
        const auto level = rules_.level( key( fault ) );
        if ( level == Rules::Level::Ignore ) return;
        if ( level != Rules::Level::Usual ) fault.error = level == Rules::Level::Error;
        ++( fault.error ? result.errors : result.warnings );
        result.all.push_back( { size_t( fault.rule ), fault.one, fault.other } );
        if ( ++counts[fault.error] > MAX_FAULTS ) ++result.left_out;
        else result.faults.push_back( std::move( fault ) );
    };

    std::set<size_t> old;
    const auto figures = tie_figures();
    for ( const auto& c : contacts_ ) {
        const auto &a = items[size_t( c.one )], &b = items[size_t( c.other )];
        if ( c.joined ) continue;
        const bool holes = a.kind == Kind::Hole || b.kind == Kind::Hole, edge = a.kind == Kind::Edge || b.kind == Kind::Edge;
        if ( a.kind == Kind::Area || b.kind == Kind::Area ) {
            // A fill makes room for everything, so this one is older than the rest.
            const auto& area = a.kind == Kind::Area ? a : b;
            if ( !( a.kind == Kind::Area && b.kind == Kind::Area ) && old.insert( area.source ).second )
                add( { BoardRule::OldArea, false, c.at, "KiCad does that with the key B", area.source, area.source == a.source ? b.source : a.source } );
            continue;
        }
        if ( !edge && excused( c.one, c.other, figures ) ) continue;
        const BoardRule rule = a.kind == Kind::Hole && b.kind == Kind::Hole ? BoardRule::HolesNear : holes ? BoardRule::HoleNear : edge ? BoardRule::EdgeNear
            : c.distance <= 0 ? BoardRule::Short : BoardRule::Near;
        const float room = rule == BoardRule::HolesNear ? rules_.hole_to_hole : holes ? hole_room( a, b ) : edge ? rules_.edge : between( a, b );
        std::string detail = name( a.kind == Kind::Edge ? c.other : c.one );
        if ( !edge ) detail += " and " + name( c.other );
        if ( edge && c.distance < -SAME && room <= 0 ) detail += " crosses it";
        else if ( rule != BoardRule::Short ) detail += ": " + against( c.distance, room );
        add( { rule, true, c.at, detail, a.source, b.source } );
    }

    const auto of_net = [&]( int net ) { return net == NO_NET ? std::string() : "Net " + board_.nets[size_t( net )] + ": "; };
    for ( const auto& t : board_.tracks )
        if ( t.width < rules_.track - LESS ) add( { BoardRule::Thin, true, { ( t.a.x + t.b.x ) / 2, ( t.a.y + t.b.y ) / 2 }, of_net( t.net ) + against( t.width, rules_.track ), t.source, 0 } );
    for ( const auto& v : board_.vias ) {
        if ( v.size < rules_.via - LESS ) add( { BoardRule::ViaSmall, true, v.at, of_net( v.net ) + against( v.size, rules_.via ), v.source, 0 } );
        if ( ( v.size - v.drill ) / 2 < rules_.ring - LESS ) add( { BoardRule::RingThin, true, v.at, of_net( v.net ) + against( ( v.size - v.drill ) / 2, rules_.ring ), v.source, 0 } );
    }
    for ( const auto& h : board_.holes )
        if ( h.drill.width < rules_.hole - LESS ) add( { BoardRule::HoleSmall, true, h.drill.a, against( h.drill.width, rules_.hole ), h.source, 0 } );

    // Copper where the board wants none.
    std::vector<bool> barred( items.size() );
    std::set<size_t> bored;
    for ( const auto& i : items )
        if ( i.kind == Kind::Pad && i.layers ) bored.insert( i.source );
    size_t looks = 0;
    visits_ = 0;
    const auto bar = [&]( int item, Point at, size_t by ) {
        if ( barred[size_t( item )] ) return;
        barred[size_t( item )] = true;
        // Copper around a hole is one thing with it.
        if ( items[size_t( item )].kind == Kind::Hole && !bored.insert( items[size_t( item )].source ).second ) return;
        add( { BoardRule::Barred, true, at, name( item ), items[size_t( item )].source, by } );
    };
    for ( const auto& p : pieces ) {
        const auto& a = items[size_t( p.item )];
        if ( board_.barred.empty() ) break;
        if ( looks + visits_ > MAX_LOOKS ) {
            complete_ = false;
            break;
        }
        if ( a.kind != Kind::Track && a.kind != Kind::Via && a.kind != Kind::Pad && ( a.kind != Kind::Hole || a.index < 0 || board_.holes[size_t( a.index )].via ) ) continue;
        for ( size_t i = first_barred_; i < first_barred_ + board_.barred.size(); ++i ) {
            const auto& b = items[i];
            const auto& area = board_.barred[size_t( b.index )];
            looks += 1 + area.outline.size();
            if ( area.text || !( p.layers & b.layers ) || !bars( b, a.kind ) ) continue;
            if ( inside( area.outline, p.a ) || inside( area.outline, p.b ) ) bar( p.item, p.a, b.source );
        }
        around( p, 0, [&]( int k ) {
            const auto& q = pieces[size_t( k )];
            const auto& b = items[size_t( q.item )];
            if ( b.kind != Kind::Barred || !( p.layers & q.layers ) || board_.barred[size_t( b.index )].text || !bars( b, a.kind ) ) return;
            Point at;
            if ( distance( p, q, &at ) < -LESS ) bar( p.item, at, b.source );
        } );
    }

    // A part that nobody put on the board yet, or only in part.
    if ( !board_.outline.empty() ) {
        std::vector<Box> room( board_.parts.size() );
        std::vector<bool> beside( board_.parts.size() );
        const Box edge = board_.size.grown( 0.01f );
        for ( const auto& p : board_.pads )
            if ( p.part != NO_OWNER ) room[size_t( p.part )].add( p.at ), beside[size_t( p.part )] = beside[size_t( p.part )] || !edge.contains( p.at );
        for ( size_t i = 0; i < room.size(); ++i )
            if ( beside[i] ) add( { BoardRule::Outside, false, room[i].center(), board_.parts[i].reference, board_.parts[i].source, 0 } );
    }

    courtyards( add );
    if ( board_.outline.empty() ) add( { BoardRule::NoEdge, true, board_.extent.empty() ? Point{} : board_.extent.center(), "Its lines on Edge.Cuts do not close", 0, 0 } );

    std::map<size_t, int> by_source;
    for ( size_t i = 0; i < items.size(); ++i )
        if ( items[i].kind != Kind::Hole ) by_source.insert( { items[i].source, int( i ) } );
    const auto words = [&]( size_t source ) {
        const auto found = by_source.find( source );
        if ( found == by_source.end() ) return std::string( "copper" );
        const auto& item = items[size_t( found->second )];
        return item.kind == Kind::Track ? "a track" : item.kind == Kind::Via ? "a via" : item.kind == Kind::Area ? "a copper area" : name( found->second );
    };
    for ( const auto& w : airwires() )
        add( { BoardRule::Open, true, w.a, words( w.one ) + " to " + words( w.other ) + ", net " + board_.nets[size_t( w.net )], w.one, w.other, w.b } );

    // An end needs something of its own net below it.
    visits_ = 0;
    for ( size_t i = 0; i < items.size() && complete_; ++i ) {
        if ( items[i].kind != Kind::Track ) continue;
        if ( visits_ > MAX_LOOKS ) complete_ = false;
        const auto& t = board_.tracks[size_t( items[i].index )];
        for ( const Point end : { t.a, t.b } ) {
            bool held = false;
            around( { end, end, t.width / 2, int( i ), items[i].layers }, 0, [&]( int k ) {
                const auto& q = pieces[size_t( k )];
                const auto& b = items[size_t( q.item )];
                if ( held || q.item == int( i ) || b.net != t.net || b.kind == Kind::Hole || b.kind == Kind::Edge || b.kind == Kind::Barred || !( q.layers & items[i].layers ) ) return;
                held = distance( { end, end, t.width / 2, 0, 0 }, q ) <= SAME;
            } );
            for ( size_t k = 0; k < areas_.size() && !held; ++k ) {
                const auto& b = items[size_t( areas_[k].item )];
                held = b.net == t.net && ( b.layers & items[i].layers ) && board_.inside( *areas_[k].fill, end );
            }
            if ( held ) continue;
            add( { BoardRule::LooseEnd, false, end, t.net == NO_NET ? "" : board_.nets[size_t( t.net )], t.source, 0 } );
            break;
        }
    }
    result.complete = complete_;
    std::stable_sort( result.faults.begin(), result.faults.end(), []( const BoardFault& a, const BoardFault& b ) { return a.error > b.error; } );
    return result;
}

} // namespace pocketos::koper
