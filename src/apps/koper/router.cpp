//
//  PocketOS Labs - RIZZISTA - way for a track
//

// Includes
#include "router.h"

#include <algorithm>
#include <cmath>
#include <queue>

namespace pocketos::koper {

namespace {

constexpr size_t MAX_CELLS = 400000;
constexpr float PITCHES[] = { 0.1f, 0.125f, 0.2f, 0.25f, 0.5f, 1.0f };
constexpr float AROUND = 12;     // Millimetres that a way can go beyond its ends at first.
constexpr float CORNER = 0.4f;   // What a corner costs, in millimetres.
constexpr int WAYS[8][2] = { { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 } };

float distance( Point a, Point b ) { return std::hypot( a.x - b.x, a.y - b.y ); }

bool same( Point a, Point b ) { return distance( a, b ) < 1e-4f; }

// How sharp the corner at (b) is: 1 is straight on, -1 is back.
float ahead( Point a, Point b, Point c ) {
    const float length = distance( a, b ) * distance( b, c );
    return length > 0 ? ( ( b.x - a.x ) * ( c.x - b.x ) + ( b.y - a.y ) * ( c.y - b.y ) ) / length : 1;
}

// The corner of a way with one straight and one slanting part.
Point corner( Point a, Point b, bool slanting_first ) {
    const float dx = b.x - a.x, dy = b.y - a.y, d = std::min( std::fabs( dx ), std::fabs( dy ) );
    const Point step{ std::copysign( d, dx ), std::copysign( d, dy ) };
    return slanting_first ? Point{ a.x + step.x, a.y + step.y } : Point{ b.x - step.x, b.y - step.y };
}

} // namespace


// (everywhere) looks on the whole board, with larger steps when that is large.
static Way search( const Copper& copper, const Trip& trip, const std::set<size_t>& ignored, bool everywhere ) {
    Way way;
    const uint64_t layer = copper.bit( trip.layer );
    const auto fresh = [&]( Point a, Point b, float grow ) { return Copper::Fresh{ { a, b, trip.width / 2 + grow, 0, layer }, trip.net, 0, -1 }; };
    const auto clear = [&]( Point a, Point b ) { return copper.obstacle( fresh( a, b, 0 ), ignored ) < 0; };

    for ( const Point end : { trip.from, trip.to } )
        if ( auto name = copper.blocked( fresh( end, end, 0 ), ignored ); !name.empty() ) {
            way.problem = name;
            return way;
        }
    if ( same( trip.from, trip.to ) ) return way;

    // With one corner. (before) is where the way comes from, for the smoothest turn.
    const auto plain = [&]( Point a, Point b, const Point* before, Point& turn ) {
        float best = -2;
        for ( const bool slanting : { false, true } ) {
            const Point c = corner( a, b, slanting );
            const Point next = same( a, c ) ? b : c;
            const float smooth = before ? ahead( *before, a, next ) : slanting ? 0 : 1;
            if ( smooth <= best || smooth < -0.1f ) continue;
            if ( ( !same( a, c ) && !clear( a, c ) ) || ( !same( c, b ) && !clear( c, b ) ) ) continue;
            best = smooth;
            turn = c;
        }
        return best > -2;
    };
    const auto add = [&]( Point p ) {
        if ( !same( way.points.back(), p ) ) way.points.push_back( p );
    };
    way.points = { trip.from };
    Point turn;
    if ( plain( trip.from, trip.to, nullptr, turn ) ) {
        add( turn ), add( trip.to );
        return way;
    }
    const int in_the_way = copper.obstacle( fresh( corner( trip.from, trip.to, false ), trip.to, 0 ), ignored );
    const int other = in_the_way >= 0 ? in_the_way : copper.obstacle( fresh( trip.from, corner( trip.from, trip.to, false ), 0 ), ignored );
    way.points.clear();
    way.problem = other >= 0 ? copper.name( other ) : "";

    // The search. Its grid begins at (from), so the first step is a straight one.
    const float room = std::max( AROUND, distance( trip.from, trip.to ) / 2 );
    Box box;
    box.add( trip.from ), box.add( trip.to );
    box = everywhere ? copper.board().extent : box.grown( room );
    const Box& edge = copper.board().size;
    if ( edge.contains( trip.from ) && edge.contains( trip.to ) ) box = { std::max( box.x0, edge.x0 ), std::max( box.y0, edge.y0 ), std::min( box.x1, edge.x1 ), std::min( box.y1, edge.y1 ) };
    box.add( trip.from ), box.add( trip.to );
    float pitch = 0;
    for ( const float p : PITCHES )
        if ( box.width() / p * box.height() / p <= float( MAX_CELLS ) ) {
            pitch = p;
            break;
        }
    if ( pitch == 0 ) {
        way.problem = "the distance; go there in smaller steps";
        return way;
    }
    const int left = int( ( trip.from.x - box.x0 ) / pitch ), up = int( ( trip.from.y - box.y0 ) / pitch );
    const int columns = left + int( ( box.x1 - trip.from.x ) / pitch ) + 1, rows = up + int( ( box.y1 - trip.from.y ) / pitch ) + 1;
    const auto place = [&]( int cell ) { return Point{ trip.from.x + float( cell % columns - left ) * pitch, trip.from.y + float( cell / columns - up ) * pitch }; };

    // Between two free places the track is a little closer to a round corner.
    const float radius = trip.width / 2 + copper.classes[size_t( trip.net )].clearance, half = pitch * 0.7072f;
    const float grow = radius > half ? radius - std::sqrt( radius * radius - half * half ) : 0;

    struct Open {
        float total;
        int cell;
        bool operator<( const Open& o ) const { return total > o.total; }
    };
    const size_t cells = size_t( columns ) * size_t( rows );
    std::vector<float> cost( cells, 1e9f );
    std::vector<int8_t> from( cells, -1 ), state( cells, 0 ); // 1 is free, 2 is taken, 3 is done.
    std::priority_queue<Open> open;
    const auto rest = [&]( Point p ) {
        const float dx = std::fabs( trip.to.x - p.x ), dy = std::fabs( trip.to.y - p.y );
        return std::max( dx, dy ) + 0.4142f * std::min( dx, dy );
    };
    const int start = up * columns + left;
    cost[size_t( start )] = 0;
    state[size_t( start )] = 1;
    open.push( { rest( trip.from ), start } );
    int last = -1;
    while ( !open.empty() ) {
        const int cell = open.top().cell;
        open.pop();
        if ( state[size_t( cell )] == 3 ) continue;
        state[size_t( cell )] = 3;
        const Point here = place( cell );
        if ( rest( here ) < 2 * pitch && plain( here, trip.to, nullptr, turn ) ) {
            last = cell;
            break;
        }
        const int x = cell % columns, y = cell / columns;
        for ( int d = 0; d < 8; ++d ) {
            const int nx = x + WAYS[d][0], ny = y + WAYS[d][1];
            if ( nx < 0 || ny < 0 || nx >= columns || ny >= rows ) continue;
            const int next = ny * columns + nx;
            const int came = from[size_t( cell )];
            int bend = came < 0 ? 0 : std::abs( d - came );
            bend = std::min( bend, 8 - bend );
            if ( bend > 2 || state[size_t( next )] >= 2 ) continue;
            const float c = cost[size_t( cell )] + pitch * ( d % 2 ? 1.4142f : 1 ) + CORNER * float( bend );
            if ( c >= cost[size_t( next )] ) continue;
            if ( !state[size_t( next )] ) {
                const Point p = place( next );
                // Close to the end a pad can leave less room than the search likes.
                const bool near = distance( p, trip.from ) < 1 || distance( p, trip.to ) < 1;
                state[size_t( next )] = copper.obstacle( fresh( p, p, near ? 0 : grow ), ignored ) < 0 ? 1 : 2;
                if ( state[size_t( next )] == 2 ) continue;
            }
            cost[size_t( next )] = c;
            from[size_t( next )] = int8_t( d );
            open.push( { c + rest( place( next ) ), next } );
        }
    }
    if ( last < 0 ) return way;

    // Only the corners, and then as few of them as possible.
    std::vector<Point> path{ trip.to };
    for ( int cell = last, before = -1; ; ) {
        const int d = from[size_t( cell )];
        if ( d != before || cell == start ) path.push_back( place( cell ) );
        if ( cell == start || d < 0 ) break;
        before = d;
        cell -= WAYS[d][1] * columns + WAYS[d][0];
    }
    std::reverse( path.begin(), path.end() );
    way.points = { trip.from };
    for ( size_t i = 0; i + 1 < path.size(); ) {
        size_t next = path.size() - 1;
        for ( ; next > i; --next ) {
            const Point here = way.points.back(), before = way.points.size() > 1 ? way.points[way.points.size() - 2] : here;
            if ( plain( here, path[next], way.points.size() > 1 ? &before : nullptr, turn ) ) break;
        }
        if ( next == i ) {
            way.points.clear();
            return way;
        }
        add( turn ), add( path[next] );
        i = next;
    }
    // Two parts in one line are one.
    for ( size_t i = 1; i + 1 < way.points.size(); )
        if ( ahead( way.points[i - 1], way.points[i], way.points[i + 1] ) > 0.99999f ) way.points.erase( way.points.begin() + long( i ) );
        else ++i;
    way.problem.clear();
    return way;
}

Way find_way( const Copper& copper, const Trip& trip, const std::set<size_t>& ignored ) {
    auto way = search( copper, trip, ignored, false );
    if ( !way.points.empty() || way.problem.empty() ) return way;
    // From a pad on the edge the first step is straight into the board.
    const auto inward = [&]( Point from, Point to ) { return copper.inward( { { from, from, trip.width / 2, 0, copper.bit( trip.layer ) }, trip.net, 0, -1 }, to, ignored ); };
    Trip inner = trip;
    inner.from = inward( trip.from, trip.to ), inner.to = inward( trip.to, trip.from );
    if ( !same( inner.from, trip.from ) || !same( inner.to, trip.to ) ) {
        way = find_way( copper, inner, ignored );
        if ( way.points.empty() && !same( inner.from, inner.to ) ) return way;
        if ( way.points.empty() ) way.points = { inner.from };
        if ( !same( inner.from, trip.from ) ) way.points.insert( way.points.begin(), trip.from );
        if ( !same( inner.to, trip.to ) ) way.points.push_back( trip.to );
        return way;
    }
    const auto wider = search( copper, trip, ignored, true );
    return wider.points.empty() ? way : wider;
}

} // namespace pocketos::koper
