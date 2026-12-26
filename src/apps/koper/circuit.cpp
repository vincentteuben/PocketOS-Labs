//
//  PocketOS Labs - RIZZISTA - lines that find their way
//

// Includes
#include "circuit.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <queue>

namespace pocketos::koper {

namespace {


// Ways to go: right, down, left, up.
constexpr int DX[] = { 1, 0, -1, 0 };
constexpr int DY[] = { 0, 1, 0, -1 };

int way( Knot a, Knot b ) {
    if ( a.y == b.y ) return b.x > a.x ? 0 : 2;
    return b.y > a.y ? 1 : 3;
}

bool straight( Knot a, Knot b ) {
    return a.x == b.x || a.y == b.y;
}

int64_t cross( Knot a, Knot b, Knot c ) {
    return int64_t( b.x - a.x ) * ( c.y - a.y ) - int64_t( b.y - a.y ) * ( c.x - a.x );
}

// On the line a-b, but not at its ends.
bool between( Knot a, Knot b, Knot k ) {
    if ( k == a || k == b || k.x < std::min( a.x, b.x ) || k.x > std::max( a.x, b.x ) || k.y < std::min( a.y, b.y ) ||
        k.y > std::max( a.y, b.y ) )
        return false;
    return cross( a, b, k ) == 0;
}

// Two lines that share more than one point.
bool overlap( Knot a, Knot b, Knot c, Knot d ) {
    if ( cross( a, b, c ) || cross( a, b, d ) ) return false;
    if ( a.x != b.x ) return std::max( std::min( a.x, b.x ), std::min( c.x, d.x ) ) < std::min( std::max( a.x, b.x ), std::max( c.x, d.x ) );
    return std::max( std::min( a.y, b.y ), std::min( c.y, d.y ) ) < std::min( std::max( a.y, b.y ), std::max( c.y, d.y ) );
}

Box around( Knot a, Knot b ) {
    Box box;
    box.add( point( a ) );
    box.add( point( b ) );
    return box;
}

// KiCad's own numbers are multiples of 0.0254 mm. A float of a large sheet can
// be off by one step, so such a number goes back to the exact multiple.
int units( float value ) {
    value = std::clamp( value, -100000.0f, 100000.0f ); // Far off any sheet, and still a whole number.
    const double mils = std::round( double( value ) / 0.0254 );
    if ( std::fabs( double( value ) - mils * 0.0254 ) < 6e-5 * ( 1 + std::fabs( double( value ) ) / 512 ) ) return int( mils ) * 254;
    return int( std::lround( double( value ) * 10000 ) );
}

int distance( Knot a, Knot b ) {
    return std::abs( a.x - b.x ) + std::abs( a.y - b.y );
}

// Leaves out points in the middle of a straight piece, and pieces without length.
std::vector<Knot> simple( const std::vector<Knot>& path ) {
    std::vector<Knot> result;
    for ( const Knot k : path ) {
        if ( !result.empty() && result.back() == k ) continue;
        if ( result.size() > 1 && between( result[result.size() - 2], k, result.back() ) ) result.pop_back();
        result.push_back( k );
    }
    return result;
}

constexpr const char* NO_WAY = "There is no neat way for the lines there";

} // namespace


Knot knot( Point p ) { return { units( p.x ), units( p.y ) }; }
Point point( Knot k ) { return { float( double( k.x ) / 10000 ), float( double( k.y ) / 10000 ) }; }

Knot on_grid( Point p ) {
    return { int( std::lround( double( p.x ) * 10000 / GRID ) ) * GRID, int( std::lround( double( p.y ) * 10000 / GRID ) ) * GRID };
}

std::string millimetres( int units ) {
    const int size = std::abs( units );
    std::string result = ( units < 0 ? "-" : "" ) + std::to_string( size / 10000 );
    std::string rest = std::to_string( 10000 + size % 10000 ).substr( 1 );
    while ( !rest.empty() && rest.back() == '0' ) rest.pop_back();
    return rest.empty() ? result : result + "." + rest;
}


Circuit::Circuit( const Schematic& sheet ) : page_( sheet.page ) {
    for ( const auto& w : sheet.wires ) lines.push_back( { knot( w.a ), knot( w.b ), w.bus, w.plain, w.source } );
    for ( const auto& j : sheet.junctions ) joints.push_back( { knot( j ), j.source } );
    for ( const auto& s : sheet.sheets ) sheets_.push_back( s.box );
    for ( const auto& t : sheet.texts )
        if ( t.role != Role::PinName && t.role != Role::PinNumber ) texts_.push_back( t.box() );

    for ( size_t i = 0; i < sheet.symbols.size(); ++i ) {
        const auto& symbol = sheet.symbols[i];
        solids_.push_back( { symbol.body, symbol.box, int( i ), symbol.power } );
        for ( const auto& pin : symbol.pins ) {
            Knot in{ int( std::lround( pin.inward.x ) ), int( std::lround( pin.inward.y ) ) };
            // A pin without length, as in a power sign, says nothing about its
            // direction. There the line leaves on the other side of the drawing.
            if ( pin.length < 0.01f && !symbol.body.empty() ) {
                const Point c = symbol.body.center();
                const float dx = c.x - pin.end.x, dy = c.y - pin.end.y;
                in = std::fabs( dx ) > std::fabs( dy ) ? Knot{ dx > 0 ? 1 : -1, 0 } : std::fabs( dy ) > 0.1f ? Knot{ 0, dy > 0 ? 1 : -1 } : Knot{};
            }
            terminals.push_back( { Kind::Pin, knot( pin.end ), in, int( i ), pin.length, symbol.source } );
        }
    }

    for ( const auto& p : sheet.sheet_pins ) {
        // The nearest edge tells from which side the line comes.
        Terminal pin{ Kind::SheetPin, knot( p ), {} };
        for ( const auto& s : sheet.sheets ) {
            if ( std::fabs( p.x - s.box.x0 ) < 0.01f && p.y >= s.box.y0 && p.y <= s.box.y1 ) pin.in = { 1, 0 };
            else if ( std::fabs( p.x - s.box.x1 ) < 0.01f && p.y >= s.box.y0 && p.y <= s.box.y1 ) pin.in = { -1, 0 };
            else if ( std::fabs( p.y - s.box.y0 ) < 0.01f && p.x >= s.box.x0 && p.x <= s.box.x1 ) pin.in = { 0, 1 };
            else if ( std::fabs( p.y - s.box.y1 ) < 0.01f && p.x >= s.box.x0 && p.x <= s.box.x1 ) pin.in = { 0, -1 };
        }
        terminals.push_back( pin );
    }
    for ( const auto& p : sheet.bus_entries ) terminals.push_back( { Kind::BusEntry, knot( p ), {} } );
    for ( const auto& l : sheet.labels ) terminals.push_back( { Kind::Label, knot( l ), {}, NO_OWNER, 0, l.source } );
    for ( const auto& f : sheet.flags ) terminals.push_back( { Kind::Flag, knot( f ), {}, NO_OWNER, 0, f.source } );
    for ( const auto& n : sheet.no_connects ) terminals.push_back( { Kind::NoConnect, knot( n ), {}, NO_OWNER, 0, n.source } );
}


int Circuit::ends_at( Knot k ) const {
    int number = 0;
    for ( const auto& l : lines ) number += !l.gone && ( l.a == k ) + ( l.b == k );
    return number;
}

int Circuit::joint_at( Knot k ) const {
    for ( size_t i = 0; i < joints.size(); ++i )
        if ( !joints[i].gone && joints[i].at == k ) return int( i );
    return -1;
}

bool Circuit::terminal_at( Knot k ) const {
    return std::any_of( terminals.begin(), terminals.end(), [&]( const Terminal& t ) { return t.at == k; } );
}

// The way out of a pin.
int Circuit::leave( const Terminal& pin ) const {
    for ( int d = 0; d < 4; ++d )
        if ( DX[d] == -pin.in.x && DY[d] == -pin.in.y ) return d;
    return -1;
}

void Circuit::split( int line, Knot at ) {
    Line rest = lines[size_t( line )];
    rest.a = at;
    rest.source = FRESH;
    rest.changed = true;
    lines[size_t( line )].b = at;
    lines[size_t( line )].changed = true;
    lines.push_back( rest );
}

bool Circuit::through( const Line& line, const Box& body ) const {
    // Slanted lines are rare; their middle decides.
    if ( !straight( line.a, line.b ) ) {
        const Point a = point( line.a ), b = point( line.b );
        return body.contains( { ( a.x + b.x ) / 2, ( a.y + b.y ) / 2 } );
    }
    const Box box = around( line.a, line.b );
    const float w = std::min( box.x1, body.x1 ) - std::max( box.x0, body.x0 );
    const float h = std::min( box.y1, body.y1 ) - std::max( box.y0, body.y0 );
    return w >= 0 && h >= 0 && w + h > 0.3f;
}


// The cheapest way over a grid. The grid has the usual lines of KiCad, plus the
// lines through both ends, so an end beside the grid is reached exactly.
bool Circuit::route( const Goal& from, const Goal& to, float room, bool strict, std::vector<Knot>& path ) const {
    constexpr int STEP = 10;     // Cost of one grid step.
    constexpr int BEND = 60;
    constexpr int EARLY = 15;    // A bend right at a pin.
    constexpr int SIDEWAYS = 130; // A pin that is left sideways: better than a zigzag, worse than two bends.
    constexpr int CROSSING = 40;
    constexpr int TEXT = 50;
    constexpr int CLOSE = 6;     // Along a part.
    constexpr int BESIDE = 4;    // Along another line.
    constexpr int USED_PIN = 40; // A second line on a pin; joining the first line reads better.
    constexpr int NEAR = 15;     // A dot right beside a pin or another dot.
    constexpr int FOURTH = 50;   // Four lines on one dot.
    constexpr size_t MAX_PLACES = 400000;

    if ( from.at == to.at ) return false;

    Box region = around( from.at, to.at ).grown( room );
    const Point p = point( from.at ), q = point( to.at );
    if ( page_.contains( p ) && page_.contains( q ) )
        region = { std::max( region.x0, page_.x0 ), std::max( region.y0, page_.y0 ), std::min( region.x1, page_.x1 ), std::min( region.y1, page_.y1 ) };

    const auto axis = [&]( float low, float high, int a, int b, int Knot::*side ) {
        std::vector<int> values{ a, b };
        for ( const auto* net : { &from.net, &to.net } )
            for ( const int i : *net )
                for ( const Knot k : { lines[size_t( i )].a, lines[size_t( i )].b } )
                    if ( k.*side >= low * 10000 && k.*side <= high * 10000 ) values.push_back( k.*side );
        for ( int v = int( std::ceil( low / 1.27f ) ); v <= int( std::floor( high / 1.27f ) ); ++v ) values.push_back( v * GRID );
        std::sort( values.begin(), values.end() );
        values.erase( std::unique( values.begin(), values.end() ), values.end() );
        return values;
    };
    const auto xs = axis( region.x0, region.x1, from.at.x, to.at.x, &Knot::x ), ys = axis( region.y0, region.y1, from.at.y, to.at.y, &Knot::y );
    const int nx = int( xs.size() ), ny = int( ys.size() );
    if ( size_t( nx ) * size_t( ny ) > MAX_PLACES ) return false;

    const auto index = []( const std::vector<int>& values, int v ) {
        const auto found = std::lower_bound( values.begin(), values.end(), v );
        return found != values.end() && *found == v ? int( found - values.begin() ) : -1;
    };
    // The grid lines from (low) up to (high).
    const auto range = []( const std::vector<int>& values, double low, double high ) {
        return std::pair<int, int>( int( std::lower_bound( values.begin(), values.end(), low ) - values.begin() ),
            int( std::upper_bound( values.begin(), values.end(), high ) - values.begin() ) );
    };

    enum : uint8_t { BLOCKED = 1, NO_BEND = 2, TAKEN_X = 4, TAKEN_Y = 8 }; // TAKEN: the step to the right, or down.
    std::vector<uint8_t> flags( size_t( nx * ny ), 0 );
    std::vector<uint16_t> extra( size_t( nx * ny ), 0 ), beside_x( size_t( nx * ny ), 0 ), beside_y( size_t( nx * ny ), 0 );
    const auto place = [&]( int i, int k ) { return size_t( k * nx + i ); };
    const auto each = [&]( const Box& box, auto use ) {
        const auto [i0, i1] = range( xs, double( box.x0 ) * 10000 + 1, double( box.x1 ) * 10000 - 1 );
        const auto [k0, k1] = range( ys, double( box.y0 ) * 10000 + 1, double( box.y1 ) * 10000 - 1 );
        for ( int k = k0; k < k1; ++k )
            for ( int i = i0; i < i1; ++i ) use( place( i, k ) );
    };
    const auto block = [&]( Knot k ) {
        const int i = index( xs, k.x ), j = index( ys, k.y );
        if ( i >= 0 && j >= 0 ) flags[place( i, j )] |= BLOCKED;
    };

    for ( const auto& s : solids_ ) {
        if ( s.body.empty() ) continue;
        // Some symbols have a pin that ends inside their own drawing.
        const Box inner = s.body.grown( -0.01f );
        if ( inner.contains( p ) || inner.contains( q ) ) continue;
        each( s.body.grown( 1.9f ), [&]( size_t at ) { extra[at] += CLOSE; } );
        each( s.body.grown( strict ? 0.64f : 0 ), [&]( size_t at ) { flags[at] |= BLOCKED; } );
    }
    for ( const auto& s : sheets_ ) each( s.grown( 0.64f ), [&]( size_t at ) { flags[at] |= BLOCKED; } );
    for ( const auto& t : texts_ )
        // KiCad's letters are wider than ours.
        each( Box{ t.x0 - t.width() * 0.1f, t.y0, t.x1 + t.width() * 0.1f, t.y1 }.grown( 0.3f ), [&]( size_t at ) { extra[at] = uint16_t( std::min( 1000, extra[at] + TEXT ) ); } );

    // Pins with their legs, and everything else that would connect.
    for ( const auto& t : terminals ) {
        block( t.at );
        if ( t.kind != Kind::Pin || t.length <= 0 ) continue;
        const Point end = point( t.at );
        const Box leg = around( t.at, knot( { end.x + float( t.in.x ) * t.length, end.y + float( t.in.y ) * t.length } ) );
        each( leg.grown( 0.3f ), [&]( size_t at ) { flags[at] |= BLOCKED; } );
    }
    for ( const auto& j : joints )
        if ( !j.gone ) block( j.at );

    for ( const auto& l : lines ) {
        if ( l.gone ) continue;
        block( l.a );
        block( l.b );
        const int x0 = std::min( l.a.x, l.b.x ), x1 = std::max( l.a.x, l.b.x );
        const int y0 = std::min( l.a.y, l.b.y ), y1 = std::max( l.a.y, l.b.y );
        const auto [i0, i1] = range( xs, x0, x1 );
        const auto [k0, k1] = range( ys, y0, y1 );

        if ( !straight( l.a, l.b ) ) {
            for ( int k = k0; k < k1; ++k )
                for ( int i = i0; i < i1; ++i )
                    if ( cross( l.a, l.b, { xs[size_t( i )], ys[size_t( k )] } ) == 0 ) flags[place( i, k )] |= NO_BEND, extra[place( i, k )] += CROSSING;
            continue;
        }

        for ( int k = k0; k < k1; ++k )
            for ( int i = i0; i < i1; ++i ) flags[place( i, k )] |= NO_BEND, extra[place( i, k )] += CROSSING;
        if ( y0 == y1 ) {
            const auto [near0, near1] = range( ys, y0 - GRID, y0 + GRID );
            for ( int k = near0; k < near1; ++k )
                for ( int i = std::max( 0, i0 - 1 ); i < std::min( i1, nx - 1 ); ++i ) {
                    if ( xs[size_t( i )] >= x1 || xs[size_t( i ) + 1] <= x0 ) continue;
                    if ( ys[size_t( k )] == y0 ) flags[place( i, k )] |= TAKEN_X;
                    else beside_x[place( i, k )] = BESIDE;
                }
        } else {
            const auto [near0, near1] = range( xs, x0 - GRID, x0 + GRID );
            for ( int i = near0; i < near1; ++i )
                for ( int k = std::max( 0, k0 - 1 ); k < std::min( k1, ny - 1 ); ++k ) {
                    if ( ys[size_t( k )] >= y1 || ys[size_t( k ) + 1] <= y0 ) continue;
                    if ( xs[size_t( i )] == x0 ) flags[place( i, k )] |= TAKEN_Y;
                    else beside_y[place( i, k )] = BESIDE;
                }
        }
    }

    // Where the line may begin and end, and what that costs extra.
    constexpr int NOWHERE = -1;
    const auto places = [&]( const Goal& goal ) {
        std::vector<int> result( flags.size(), NOWHERE );
        for ( const int number : goal.net ) {
            const auto& l = lines[size_t( number )];
            const auto [i0, i1] = range( xs, std::min( l.a.x, l.b.x ), std::max( l.a.x, l.b.x ) );
            const auto [k0, k1] = range( ys, std::min( l.a.y, l.b.y ), std::max( l.a.y, l.b.y ) );
            for ( int k = k0; k < k1; ++k )
                for ( int i = i0; i < i1; ++i ) {
                    // Only where nothing else is: a dot here must join this net alone.
                    const Knot at{ xs[size_t( i )], ys[size_t( k )] };
                    if ( terminal_at( at ) ) continue;
                    if ( std::any_of( solids_.begin(), solids_.end(), [&]( const Solid& s ) { return !s.body.empty() && s.body.contains( point( at ) ); } ) ) continue;
                    const bool dot = joint_at( at ) >= 0;
                    int over = 0, ends = 0;
                    for ( const auto& o : lines )
                        if ( !o.gone ) over += between( o.a, o.b, at ), ends += ( o.a == at ) + ( o.b == at );
                    if ( ends ? over || ends != ( dot ? 3 : 2 ) : over != 1 || dot ) continue;
                    const bool near = std::any_of( terminals.begin(), terminals.end(), [&]( const Terminal& t ) { return distance( t.at, at ) <= GRID; } ) ||
                        std::any_of( joints.begin(), joints.end(), [&]( const Joint& j ) { return !j.gone && j.at != at && distance( j.at, at ) <= GRID; } );
                    result[place( i, k )] = ( near ? NEAR : 0 ) + ( dot ? FOURTH : 0 );
                    flags[place( i, k )] = uint8_t( flags[place( i, k )] & ~BLOCKED );
                }
        }
        const size_t exact = place( index( xs, goal.at.x ), index( ys, goal.at.y ) );
        result[exact] = goal.net.empty() ? 0 : USED_PIN;
        flags[exact] = uint8_t( flags[exact] & ~BLOCKED );
        return result;
    };
    const auto begins = places( from ), ends = places( to );

    // Dijkstra. A state is a place and the way it was reached.
    constexpr uint32_t FAR = 0xffffffffu;
    std::vector<uint32_t> cost( flags.size() * 4, FAR );
    std::vector<uint8_t> before( flags.size() * 4, 0 );
    using Entry = std::pair<uint32_t, uint32_t>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    for ( size_t start = 0; start < begins.size(); ++start )
        for ( int d = 0; d < 4; ++d )
            if ( begins[start] != NOWHERE && ( from.way < 0 || ( from.way + 2 ) % 4 != d ) ) {
                const auto price = uint32_t( begins[start] + ( from.way < 0 || from.way == d ? 0 : SIDEWAYS ) );
                cost[start * 4 + size_t( d )] = price;
                open.push( { price, uint32_t( start * 4 + size_t( d ) ) } );
            }

    size_t last = FAR;
    while ( !open.empty() ) {
        const auto [now, state] = open.top();
        open.pop();
        if ( now != cost[state] ) continue;
        const size_t at = state / 4;
        const int d = int( state % 4 );
        if ( ends[at] != NOWHERE ) {
            if ( to.way >= 0 && ( to.way + 2 ) % 4 == d ) continue;
            last = state;
            break;
        }

        const int i = int( at ) % nx, k = int( at ) / nx;
        const Knot here{ xs[size_t( i )], ys[size_t( k )] };
        for ( int turn = 0; turn < 4; ++turn ) {
            if ( turn == ( d + 2 ) % 4 || ( turn != d && ( begins[at] != NOWHERE || ( flags[at] & NO_BEND ) ) ) ) continue;
            const int i2 = i + DX[turn], k2 = k + DY[turn];
            if ( i2 < 0 || k2 < 0 || i2 >= nx || k2 >= ny ) continue;
            const size_t next = place( i2, k2 );
            const size_t step = turn < 2 ? at : next; // The step belongs to its left or upper end.
            const bool level = turn % 2 == 0;
            if ( begins[next] != NOWHERE ) continue; // Not back over its own beginning.
            if ( flags[next] & BLOCKED || flags[step] & ( level ? TAKEN_X : TAKEN_Y ) ) continue;

            const int length = std::abs( xs[size_t( i2 )] - here.x ) + std::abs( ys[size_t( k2 )] - here.y );
            uint32_t price = now + uint32_t( STEP * length / GRID + 1 ) + ( level ? beside_x : beside_y )[step];
            price += uint32_t( ends[next] != NOWHERE ? ends[next] : extra[next] );
            if ( ends[next] != NOWHERE && to.way >= 0 && turn != to.way ) price += SIDEWAYS;
            if ( turn != d ) {
                price += BEND;
                if ( from.way >= 0 && distance( here, from.at ) < 2 * GRID ) price += EARLY;
                if ( to.way >= 0 && distance( here, to.at ) < 2 * GRID ) price += EARLY;
            }
            const size_t target = next * 4 + size_t( turn );
            if ( price >= cost[target] ) continue;
            cost[target] = price;
            before[target] = uint8_t( d );
            open.push( { price, uint32_t( target ) } );
        }
    }
    if ( last == FAR ) return false;

    path.clear();
    for ( size_t state = last;; ) {
        const size_t at = state / 4;
        const int i = int( at ) % nx, k = int( at ) / nx, d = int( state % 4 );
        path.push_back( { xs[size_t( i )], ys[size_t( k )] } );
        if ( begins[at] != NOWHERE ) break;
        state = place( i - DX[d], k - DY[d] ) * 4 + before[state];
    }
    std::reverse( path.begin(), path.end() );
    path = simple( path );
    return true;
}

// First looks nearby, then further around. In a tight corner a line may pass
// close to a part, but never through one.
bool Circuit::lead( const Goal& from, const Goal& to, std::vector<Knot>& path ) const {
    return route( from, to, 20, true, path ) || route( from, to, 80, true, path ) || route( from, to, 30, false, path );
}

// Whether a line as drawn by hand is neat enough to stay.
bool Circuit::legal( const std::vector<Knot>& path, const Goal& from, const Goal& to ) const {
    if ( path.size() < 2 ) return false;
    for ( size_t i = 1; i < path.size(); ++i ) {
        if ( !straight( path[i - 1], path[i] ) ) return false;
        if ( i > 1 && way( path[i - 1], path[i] ) % 2 == way( path[i - 2], path[i - 1] ) % 2 ) return false;
    }
    // The path does not meet itself.
    for ( size_t i = 1; i < path.size(); ++i )
        for ( size_t k = i + 2; k < path.size(); ++k )
            if ( around( path[i - 1], path[i] ).grown( 0.001f ).overlaps( around( path[k - 1], path[k] ).grown( 0.001f ) ) ) return false;
    if ( from.way >= 0 && way( path[0], path[1] ) != from.way ) return false;
    if ( to.way >= 0 && way( path[path.size() - 2], path.back() ) != to.way ) return false;

    // Everything that would connect or lie on top.
    const auto touches = [&]( Knot k ) {
        if ( k == path.front() || k == path.back() ) return false;
        for ( size_t i = 1; i < path.size(); ++i )
            if ( k == path[i] || between( path[i - 1], path[i], k ) ) return true;
        return false;
    };
    for ( const auto& t : terminals )
        if ( touches( t.at ) ) return false;
    for ( const auto& j : joints )
        if ( !j.gone && touches( j.at ) ) return false;
    for ( const auto& l : lines ) {
        if ( l.gone ) continue;
        if ( touches( l.a ) || touches( l.b ) ) return false;
        for ( size_t i = 1; i < path.size(); ++i ) {
            if ( overlap( path[i - 1], path[i], l.a, l.b ) ) return false;
            if ( i + 1 < path.size() && between( l.a, l.b, path[i] ) ) return false;
        }
    }

    const Point p = point( path.front() ), q = point( path.back() );
    const auto crosses = [&]( const Box& box ) {
        for ( size_t i = 1; i < path.size(); ++i )
            if ( around( path[i - 1], path[i] ).grown( 0.001f ).overlaps( box ) ) return true;
        return false;
    };
    for ( const auto& s : solids_ )
        if ( !s.body.empty() && !s.body.grown( -0.01f ).contains( p ) && !s.body.grown( -0.01f ).contains( q ) &&
            crosses( s.power ? s.body.grown( -0.01f ) : s.body.grown( 0.3f ) ) )
            return false;
    for ( const auto& s : sheets_ )
        if ( crosses( s.grown( -0.01f ) ) ) return false;
    for ( const auto& t : texts_ )
        if ( crosses( t ) ) return false;
    for ( const auto& t : terminals ) {
        if ( t.kind != Kind::Pin || t.at == path.front() || t.at == path.back() || t.length <= 0 ) continue;
        const Point e = point( t.at );
        if ( crosses( around( t.at, knot( { e.x + float( t.in.x ) * t.length, e.y + float( t.in.y ) * t.length } ) ).grown( 0.1f ) ) ) return false;
    }
    return true;
}

void Circuit::add( const std::vector<Knot>& path, const std::vector<int>& reuse, std::set<Knot>& touched ) {
    for ( size_t i = 1; i < path.size(); ++i ) {
        touched.insert( path[i - 1] );
        touched.insert( path[i] );
        if ( i <= reuse.size() ) {
            auto& line = lines[size_t( reuse[i - 1] )];
            line.a = path[i - 1];
            line.b = path[i];
            line.gone = false;
            line.changed = true;
        } else {
            Line line;
            line.a = path[i - 1];
            line.b = path[i];
            lines.push_back( line );
        }
    }
}


// All plain lines that hang together with a place.
std::vector<int> Circuit::net_at( Knot k ) const {
    std::vector<int> result;
    std::vector<uint8_t> known( lines.size(), 0 );
    std::vector<Knot> open{ k };
    while ( !open.empty() ) {
        const Knot at = open.back();
        open.pop_back();
        for ( size_t i = 0; i < lines.size(); ++i ) {
            const auto& l = lines[i];
            if ( known[i] || l.gone || l.bus || !l.plain || !straight( l.a, l.b ) || ( l.a != at && l.b != at ) ) continue;
            known[i] = 1;
            result.push_back( int( i ) );
            open.push_back( l.a == at ? l.b : l.a );
        }
    }
    return result;
}


std::string Circuit::connect( Knot from, Knot to ) {
    if ( from == to ) return "A line needs two different ends";
    const auto goal = [&]( Knot k, bool arrive ) {
        Goal result{ k, -1, {} };
        const bool pin = std::any_of( terminals.begin(), terminals.end(), [&]( const Terminal& t ) { return t.at == k && t.kind == Kind::Pin; } );
        if ( ends_at( k ) ) {
            if ( pin ) result.net = net_at( k );
            return result;
        }
        for ( const auto& t : terminals )
            if ( t.at == k && ( t.kind == Kind::Pin || t.kind == Kind::SheetPin ) ) {
                const int out = leave( t );
                result.way = out < 0 || !arrive ? out : ( out + 2 ) % 4;
                break;
            }
        return result;
    };

    for ( const auto& l : lines )
        if ( l.bus && ( on_line( l, from ) || on_line( l, to ) ) ) return "A line cannot join a bus here, use KiCad for that";

    for ( const int i : net_at( from ) )
        if ( on_line( lines[size_t( i )], to ) ) return "These two are already connected";
    const auto now = nets();
    for ( size_t i = 0; i < terminals.size(); ++i )
        for ( size_t k = 0; terminals[i].at == from && k < terminals.size(); ++k )
            if ( terminals[k].at == to && now[i] >= 0 && now[i] == now[k] ) return "These two are already connected";

    std::vector<Knot> path;
    if ( !lead( goal( from, false ), goal( to, true ), path ) ) return NO_WAY;
    std::set<Knot> touched;
    add( path, {}, touched );
    tidy( touched );
    return {};
}


std::string Circuit::follow( int symbol, const std::vector<Knot>& old, const Box& before ) {
    struct Task {
        std::vector<Knot> shape; // As it was, from the pin to its other end.
        std::vector<int> used;
        Goal from, to;
    };

    std::vector<size_t> mine;
    for ( size_t i = 0; i < terminals.size(); ++i )
        if ( terminals[i].kind == Kind::Pin && terminals[i].symbol == symbol ) mine.push_back( i );
    const bool fresh = old.empty(); // A new part: nothing follows it, it only lands.
    if ( !fresh && mine.size() != old.size() ) return "The part has other pins now";

    const auto own = [&]( const Terminal& t ) { return t.kind == Kind::Pin && t.symbol == symbol; };
    const auto was_mine = [&]( Knot k ) {
        for ( size_t i = 0; i < old.size(); ++i )
            if ( old[i] == k ) return int( i );
        return -1;
    };

    // Everything that was fixed at a place, without the pins of this part.
    const auto others = [&]( Knot k, bool soft ) {
        int number = 0;
        for ( const auto& t : terminals )
            number += !own( t ) && t.at == k && ( t.kind == Kind::Label || t.kind == Kind::Flag || t.kind == Kind::NoConnect ) == soft;
        return number;
    };
    const auto crossed = [&]( Knot k ) {
        return std::any_of( lines.begin(), lines.end(), [&]( const Line& l ) { return !l.gone && between( l.a, l.b, k ); } );
    };
    // The first thing that hangs on the middle of a line, seen from (k).
    const auto open_up = [&]( int line, Knot k ) {
        const Line l = lines[size_t( line )];
        Knot nearest = l.a == k ? l.b : l.a;
        const auto look = [&]( Knot at ) {
            if ( between( l.a, l.b, at ) && distance( k, at ) < distance( k, nearest ) ) nearest = at;
        };
        for ( const auto& t : terminals )
            if ( !own( t ) ) look( t.at );
        for ( const Knot at : old ) look( at );
        for ( const auto& j : joints )
            if ( !j.gone ) look( j.at );
        for ( const auto& o : lines )
            if ( !o.gone ) look( o.a ), look( o.b );
        if ( nearest == l.a || nearest == l.b ) return;
        if ( l.a != k ) std::swap( lines[size_t( line )].a, lines[size_t( line )].b );
        split( line, nearest );
    };

    std::vector<Task> tasks;
    std::set<Knot> touched;
    std::set<std::pair<Knot, Knot>> done;
    bool attached = false;

    if ( fresh )
        for ( const size_t m : mine ) touched.insert( terminals[m].at );
    for ( size_t m = 0; m < old.size(); ++m ) {
        const Knot from = old[m], at = terminals[mine[m]].at;
        if ( !done.insert( { from, at } ).second ) continue; // Pins on top of each other.
        touched.insert( from );
        touched.insert( at );

        std::vector<int> ends;
        for ( size_t i = 0; i < lines.size(); ++i )
            if ( !lines[i].gone && ( lines[i].a == from || lines[i].b == from ) ) ends.push_back( int( i ) );
        if ( crossed( from ) && joint_at( from ) >= 0 ) return "KiCad does not connect the dot there, draw that line again first";
        const int hard = others( from, false ), soft = others( from, true );
        if ( ends.empty() && !hard ) {
            for ( auto& t : terminals )
                if ( !own( t ) && t.at == from && !t.moved ) t.at = at, t.moved = true, attached = true;
            continue;
        }
        attached = true;

        const Goal leaving{ at, leave( terminals[mine[m]] ), {} };
        const bool plain = ends.size() == 1 && lines[size_t( ends[0] )].plain && !lines[size_t( ends[0] )].bus;
        Task task;
        task.from = leaving;

        if ( plain && !hard && !soft ) {
            Knot here = from;
            int line = ends[0];
            task.shape.push_back( from );
            for ( ;; ) {
                open_up( line, here );
                const auto& l = lines[size_t( line )];
                here = l.a == here ? l.b : l.a;
                task.used.push_back( line );
                task.shape.push_back( here );
                if ( others( here, true ) || others( here, false ) || was_mine( here ) >= 0 || joint_at( here ) >= 0 ||
                    ends_at( here ) != 2 || crossed( here ) )
                    break;
                int next = -1;
                for ( size_t i = 0; i < lines.size(); ++i )
                    if ( !lines[i].gone && ( lines[i].a == here || lines[i].b == here ) &&
                        std::find( task.used.begin(), task.used.end(), int( i ) ) == task.used.end() )
                        next = int( i );
                if ( next < 0 || !lines[size_t( next )].plain || lines[size_t( next )].bus ) break;
                line = next;
            }

            // The other end can be a pin of this same part, which moved too.
            task.to.at = here;
            const int back = was_mine( here );
            if ( back >= 0 ) {
                const auto& pin = terminals[mine[size_t( back )]];
                if ( here == from ) return "This part has a line in a circle, remove that first";
                task.to = { pin.at, leave( pin ) < 0 ? -1 : ( leave( pin ) + 2 ) % 4, {} };
                if ( ends_at( here ) > 1 ) task.to = { here, -1, {} }; // More lines meet there, so that place stays.
                else done.insert( { here, pin.at } ), touched.insert( here ), touched.insert( pin.at );
            } else if ( ends_at( here ) == 1 ) {
                for ( const auto& t : terminals )
                    if ( !own( t ) && t.at == here && leave( t ) >= 0 ) task.to.way = ( leave( t ) + 2 ) % 4;
            }
        } else {
            if ( from == at ) continue;
            task.to.at = from;
            if ( ends.empty() )
                for ( const auto& t : terminals )
                    if ( !own( t ) && t.at == from && leave( t ) >= 0 ) task.to.way = ( leave( t ) + 2 ) % 4;
        }
        tasks.push_back( std::move( task ) );
    }

    for ( const auto& task : tasks )
        for ( const int line : task.used ) lines[size_t( line )].gone = true;

    // A loose part with both pins on one line comes to stand in that line.
    if ( !attached )
        for ( size_t i = 0; i < lines.size() && !cut; ++i ) {
            const Line l = lines[i];
            if ( l.gone || l.bus || !l.plain || !straight( l.a, l.b ) ) continue;
            std::set<Knot> on;
            for ( const size_t m : mine ) {
                const Knot k = terminals[m].at;
                if ( k == l.a || k == l.b || between( l.a, l.b, k ) ) on.insert( k );
            }
            if ( on.size() != 2 ) continue;
            Knot first = *on.begin(), second = *on.rbegin();
            if ( distance( l.a, second ) < distance( l.a, first ) ) std::swap( first, second );
            // Something else on that piece keeps its line.
            const bool busy = std::any_of( terminals.begin(), terminals.end(), [&]( const Terminal& t ) { return !own( t ) && between( first, second, t.at ); } ) ||
                std::any_of( joints.begin(), joints.end(), [&]( const Joint& j ) { return !j.gone && between( first, second, j.at ); } );
            if ( busy ) continue;
            Line rest = l;
            rest.a = second;
            rest.source = FRESH;
            rest.changed = true;
            lines[i].b = first;
            lines[i].changed = true;
            if ( lines[i].a == lines[i].b ) lines[i].gone = true;
            if ( rest.a != rest.b ) lines.push_back( rest );
            touched.insert( l.a );
            touched.insert( l.b );
            cut = true;
        }

    // Good drawings have one thing in one place.
    const Solid self = solids_[size_t( symbol )];
    const Box body = self.body.grown( -0.3f ), inside = self.body.empty() ? Box{} : self.body.grown( -0.01f );
    // No pin ends inside another part, unless it did already.
    for ( const auto& s : solids_ ) {
        if ( s.symbol == symbol || s.power || s.body.empty() ) continue;
        const Box inner = s.body.grown( -0.01f );
        for ( size_t m = 0; m < mine.size(); ++m )
            if ( inner.contains( point( terminals[mine[m]].at ) ) && ( fresh || !inner.contains( point( old[m] ) ) ) ) return "Another part stands there";
    }
    for ( const size_t m : mine ) {
        const auto& pin = terminals[m];
        if ( pin.length <= 0 || pin.in == Knot{} ) continue;
        const Point end = point( pin.at );
        const Knot root = knot( { end.x + float( pin.in.x ) * pin.length, end.y + float( pin.in.y ) * pin.length } );
        for ( const auto& l : lines )
            if ( !l.gone && overlap( l.a, l.b, pin.at, root ) ) return "A line runs through that place";
    }
    for ( const auto& t : terminals )
        if ( t.kind == Kind::Pin && !own( t ) && !self.power && !inside.empty() && inside.contains( point( t.at ) ) &&
            ( before.empty() || !before.grown( -0.01f ).contains( point( t.at ) ) ) )
            return "Another part stands there";
    if ( !self.power && !body.empty() ) {
        const auto overlaps = [&]( const Box& other, const Box& mine_now ) {
            return !other.empty() && !mine_now.empty() && mine_now.overlaps( other );
        };
        for ( const auto& s : solids_ )
            if ( s.symbol != symbol && !s.power && overlaps( s.body.grown( -0.3f ), body ) && !overlaps( s.body.grown( -0.3f ), before.grown( -0.3f ) ) )
                return "Another part stands there";
        for ( const auto& s : sheets_ )
            if ( overlaps( s, body ) && !overlaps( s, before.grown( -0.3f ) ) ) return "A sheet stands there";
        for ( const auto& l : lines ) {
            if ( l.gone || !through( l, self.body.grown( -0.05f ) ) || through( l, before.grown( -0.05f ) ) ) continue;
            const bool to_pin = std::any_of( mine.begin(), mine.end(), [&]( size_t m ) {
                return body.contains( point( terminals[m].at ) ) && ( terminals[m].at == l.a || terminals[m].at == l.b );
            } );
            if ( !to_pin ) return "A line runs through that place";
        }
    }

    // A place where its own lines end can be under the part now.
    for ( const auto& task : tasks ) {
        const Point end = point( task.to.at );
        const bool pin = std::any_of( mine.begin(), mine.end(), [&]( size_t m ) { return terminals[m].at == task.to.at; } );
        if ( !pin && !self.power && !inside.empty() && inside.contains( end ) &&
            ( before.empty() || !before.grown( -0.01f ).contains( end ) ) )
            return "A line runs through that place";
    }

    std::stable_sort( tasks.begin(), tasks.end(), []( const Task& a, const Task& b ) {
        return distance( a.from.at, a.to.at ) < distance( b.from.at, b.to.at );
    } );
    for ( const auto& task : tasks ) {
        if ( task.from.at == task.to.at ) continue; // The pin itself stands on the other end now.
        std::vector<Knot> path;

        // The same shape with a longer or shorter first piece reads best.
        bool good = false;
        if ( task.shape.size() > 1 && ( task.to.at == task.shape.back() ) ) {
            auto shape = simple( task.shape );
            if ( shape.size() > 2 ) ( shape[0].y == shape[1].y ? shape[1].y : shape[1].x ) = shape[0].y == shape[1].y ? task.from.at.y : task.from.at.x;
            shape[0] = task.from.at;
            path = simple( shape );
            good = legal( path, task.from, task.to );
        }
        if ( !good && !lead( task.from, task.to, path ) ) return NO_WAY;
        add( path, task.used, touched );
    }

    tidy( touched );
    return {};
}


std::vector<int> Circuit::run( int line ) const {
    std::vector<int> result{ line };
    const auto extend = [&]( Knot at ) {
        for ( ;; ) {
            if ( ends_at( at ) != 2 || terminal_at( at ) || joint_at( at ) >= 0 ) return;
            int next = -1;
            for ( size_t i = 0; i < lines.size(); ++i ) {
                const auto& l = lines[i];
                if ( l.gone || l.bus ) continue;
                if ( between( l.a, l.b, at ) ) return;
                if ( ( l.a == at || l.b == at ) && std::find( result.begin(), result.end(), int( i ) ) == result.end() ) next = int( i );
            }
            if ( next < 0 ) return;
            result.push_back( next );
            const auto& l = lines[size_t( next )];
            at = l.a == at ? l.b : l.a;
        }
    };
    extend( lines[size_t( line )].a );
    extend( lines[size_t( line )].b );
    return result;
}

void Circuit::remove( int line ) {
    std::set<Knot> places;
    for ( const int i : run( line ) ) {
        auto& l = lines[size_t( i )];
        l.gone = true;
        places.insert( l.a );
        places.insert( l.b );
    }
    tidy( places );
}

void Circuit::tidy( const std::set<Knot>& places ) {
    for ( const Knot k : places ) {
        int joint = joint_at( k );
        const bool something = joint >= 0 || ends_at( k ) || std::any_of( terminals.begin(), terminals.end(), [&]( const Terminal& t ) {
            return t.at == k && t.kind != Kind::NoConnect && t.kind != Kind::Label && t.kind != Kind::Flag;
        } );
        if ( something )
            for ( size_t i = 0; i < lines.size(); ++i )
                if ( !lines[i].gone && !lines[i].bus && lines[i].plain && between( lines[i].a, lines[i].b, k ) ) split( int( i ), k );

        // A dot where three or more meet, and only there.
        std::vector<size_t> ends;
        for ( size_t i = 0; i < lines.size(); ++i )
            if ( !lines[i].gone && ( lines[i].a == k || lines[i].b == k ) ) ends.push_back( i );
        int pins = 0;
        for ( const auto& t : terminals ) pins += t.at == k && ( t.kind == Kind::Pin || t.kind == Kind::SheetPin );
        const bool bus = std::any_of( ends.begin(), ends.end(), [&]( size_t i ) { return lines[i].bus || !lines[i].plain; } );
        if ( bus ) continue;
        const bool needed = !ends.empty() && ends.size() + size_t( pins ) >= 3;
        if ( needed && joint < 0 ) joints.push_back( { k, FRESH, false } );
        if ( !needed && joint >= 0 ) joints[size_t( joint )].gone = true, joint = -1;

        // Two pieces in one direction are one line again.
        if ( ends.size() != 2 || terminal_at( k ) || joint >= 0 || needed ) continue;
        auto &one = lines[ends[0]], &two = lines[ends[1]];
        const Knot a = one.a == k ? one.b : one.a, b = two.a == k ? two.b : two.a;
        if ( !between( a, b, k ) ) continue;
        one.a = a;
        one.b = b;
        one.changed = true;
        two.gone = true;
    }
}

bool Circuit::unclear( Knot at ) const {
    int through = 0, more = 0;
    for ( const auto& l : lines )
        if ( !l.gone ) through += between( l.a, l.b, at ), more += l.a == at || l.b == at;
    for ( const auto& t : terminals ) more += t.at == at && ( t.kind == Kind::Pin || t.kind == Kind::SheetPin || t.kind == Kind::BusEntry );
    return through > 1 || ( through && more );
}

bool Circuit::differs( Knot at, bool dot ) const {
    int through = 0, more = 0;
    for ( const auto& l : lines )
        if ( !l.gone && !l.bus ) through += between( l.a, l.b, at ), more += l.a == at || l.b == at;
    for ( const auto& t : terminals ) more += dot && t.at == at && t.kind == Kind::Pin;
    return through > 1 || ( dot && through && more );
}

bool Circuit::lands( Knot at, const std::vector<int>& group ) const {
    return std::any_of( lines.begin(), lines.end(), [&]( const Line& l ) { return !l.bus && on_line( l, at ); } ) ||
        std::any_of( terminals.begin(), terminals.end(), [&]( const Terminal& t ) {
            return t.at == at && t.kind != Kind::NoConnect && ( t.symbol == NO_OWNER || std::find( group.begin(), group.end(), t.symbol ) == group.end() );
        } );
}

bool Circuit::on_line( const Line& line, Knot at ) {
    return !line.gone && ( line.a == at || line.b == at || between( line.a, line.b, at ) );
}

int Circuit::line_at( Point p, float reach, Knot& at ) const {
    int best = -1;
    float nearest = reach;
    for ( size_t i = 0; i < lines.size(); ++i ) {
        const auto& l = lines[i];
        if ( l.gone || l.bus || !l.plain || l.a == l.b ) continue;
        const Point a = point( l.a ), b = point( l.b );
        const float dx = b.x - a.x, dy = b.y - a.y;
        const float t = std::clamp( ( ( p.x - a.x ) * dx + ( p.y - a.y ) * dy ) / ( dx * dx + dy * dy ), 0.0f, 1.0f );
        const float away = std::hypot( a.x + dx * t - p.x, a.y + dy * t - p.y );
        if ( away >= nearest ) continue;
        nearest = away;
        best = int( i );

        // On the grid along the line; its ends count as well.
        const Knot grid = on_grid( p );
        at = l.a;
        const auto offer = [&]( Knot k ) {
            const Point now = point( at ), next = point( k );
            if ( std::hypot( next.x - p.x, next.y - p.y ) < std::hypot( now.x - p.x, now.y - p.y ) ) at = k;
        };
        offer( l.b );
        const Knot foot = l.a.x == l.b.x ? Knot{ l.a.x, grid.y } : l.a.y == l.b.y ? Knot{ grid.x, l.a.y } : grid;
        if ( between( l.a, l.b, foot ) ) offer( foot );
    }
    return best;
}


std::vector<int> Circuit::nets( Reading reading, std::vector<int>* of_lines ) const {
    // A bus and a line can share a place without a connection.
    std::map<std::pair<Knot, bool>, int> numbers;
    std::vector<int> parent;
    const auto number = [&]( Knot k, bool bus ) {
        const auto [found, fresh] = numbers.insert( { { k, bus }, int( parent.size() ) } );
        if ( fresh ) parent.push_back( int( parent.size() ) );
        return found->second;
    };
    const auto root = [&]( int n ) {
        while ( parent[size_t( n )] != n ) n = parent[size_t( n )] = parent[size_t( parent[size_t( n )] )];
        return n;
    };

    std::vector<const Line*> buses;
    for ( const auto& l : lines )
        if ( !l.gone && l.bus ) buses.push_back( &l );
    const auto on_bus = [&]( const Terminal& t ) {
        return t.kind != Kind::Pin && std::any_of( buses.begin(), buses.end(), [&]( const Line* l ) { return on_line( *l, t.at ); } );
    };

    // Only a name connects to the middle of a line; to a bus an entry does too. A
    // dot does not: KiCad ends all lines at a dot. Sorted by row and by column, so
    // each line looks at its own.
    std::vector<Knot> rows, columns;
    for ( const auto& t : terminals )
        if ( ( t.kind == Kind::Label && ( reading == Reading::KiCad10 || !unclear( t.at ) ) ) || ( t.kind == Kind::BusEntry && on_bus( t ) ) ) rows.push_back( t.at );
    if ( reading == Reading::KiCad10 )
        for ( const auto& j : joints )
            if ( !j.gone ) rows.push_back( j.at );
    std::sort( rows.begin(), rows.end() );
    rows.erase( std::unique( rows.begin(), rows.end() ), rows.end() );
    columns = rows;
    const auto by_column = []( Knot a, Knot b ) { return a.x != b.x ? a.x < b.x : a.y < b.y; };
    std::sort( columns.begin(), columns.end(), by_column );

    for ( const auto& l : lines ) {
        if ( l.gone ) continue;
        const int n = number( l.a, l.bus );
        const auto join = [&]( Knot k ) { parent[size_t( root( number( k, l.bus ) ) )] = root( n ); };
        join( l.b );
        if ( l.a.y == l.b.y ) {
            const Knot low{ std::min( l.a.x, l.b.x ), l.a.y }, high{ std::max( l.a.x, l.b.x ), l.a.y };
            for ( auto it = std::lower_bound( rows.begin(), rows.end(), low ); it != rows.end() && !( high < *it ); ++it ) join( *it );
        } else if ( l.a.x == l.b.x ) {
            const Knot low{ l.a.x, std::min( l.a.y, l.b.y ) }, high{ l.a.x, std::max( l.a.y, l.b.y ) };
            for ( auto it = std::lower_bound( columns.begin(), columns.end(), low, by_column ); it != columns.end() && !by_column( high, *it ); ++it ) join( *it );
        } else {
            for ( const Knot k : rows )
                if ( between( l.a, l.b, k ) ) join( k );
        }
    }

    std::vector<int> result;
    for ( const auto& t : terminals ) {
        int n = t.kind == Kind::NoConnect ? -1 : root( number( t.at, on_bus( t ) ) );
        // A class sign hangs on a line without connecting anything to it.
        for ( const auto& l : lines )
            if ( t.kind == Kind::Flag && !l.gone && between( l.a, l.b, t.at ) ) n = root( number( l.a, l.bus ) );
        result.push_back( n );
    }
    if ( of_lines )
        for ( const auto& l : lines ) of_lines->push_back( l.gone ? -1 : root( number( l.a, l.bus ) ) );
    return result;
}

void Circuit::compare( const std::vector<int>& before, const std::vector<int>& after, int& broken, int& joined ) {
    std::map<int, std::set<int>> apart, together;
    for ( size_t i = 0; i < std::min( before.size(), after.size() ); ++i ) {
        if ( before[i] < 0 || after[i] < 0 ) continue;
        apart[before[i]].insert( after[i] );
        together[after[i]].insert( before[i] );
    }
    broken = joined = 0;
    for ( const auto& [net, parts] : apart ) broken += int( parts.size() ) - 1;
    for ( const auto& [net, parts] : together ) joined += int( parts.size() ) - 1;
}

} // namespace pocketos::koper
