//
//  PocketOS Labs - YUANA - test of rule L3: every mango can be reached
//
//  The recorded route takes most of them. For each other mango this searches a
//  way that starts somewhere on the route and takes it without a scratch.
//

// Includes
#include "check.h"
#include "routes.h"
#include "../../src/apps/yuana/levels.h"
#include <algorithm>
#include <cstdlib>
#include <functional>
#include <memory>
#include <queue>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace yuana;

namespace {

constexpr int HOLD = 6, CELL = TILE * ONE;
constexpr size_t MOST = 400000;

// Moments that are nearly the same are one moment.
uint64_t key( const Game& game ) {
    const auto part = []( int32_t value, int size ) { return uint64_t( uint32_t( value + 100000000 ) / uint32_t( size ) ) & 0xffff; };
    uint64_t sum = part( game.x, 12 * ONE );
    sum = sum * 4099 + part( game.y, 12 * ONE );
    sum = sum * 31 + part( game.vx, 700 );
    sum = sum * 61 + part( game.vy, 900 );
    return ( sum * 17 + game.steps / 32 % 16 ) * 2 + game.on_ground;
}

// Holds the buttons for six steps. False when it hurts or the level ends.
bool hold( Game& game, int buttons ) {
    for ( int i = 0; i < HOLD; ++i ) {
        game.step( { ( buttons & 1 ) != 0, ( buttons & 2 ) != 0, ( buttons & 4 ) != 0 } );
        if ( game.state != State::Playing || ( game.events & ( Hurt | Fell ) ) ) return false;
    }
    return true;
}

bool reach( const std::vector<Game>& route, int column, int row ) {
    using Open = std::pair<int64_t, size_t>;
    std::priority_queue<Open, std::vector<Open>, std::greater<Open>> open;
    std::unordered_set<uint64_t> seen;
    std::vector<std::unique_ptr<Game>> moments;

    const auto add = [&]( const Game& game ) {
        if ( !seen.insert( key( game ) ).second ) return;
        const int64_t side = std::abs( game.x + BODY_W * ONE / 2 - ( column * CELL + CELL / 2 ) );
        const int64_t high = std::abs( game.y + BODY_H * ONE / 2 - ( row * CELL + CELL / 2 ) );
        open.push( { int64_t( game.steps / 4 ) + ( side + high / 2 ) / 665, moments.size() } );
        moments.push_back( std::make_unique<Game>( game ) );
    };
    for ( const auto& game : route )
        if ( std::abs( game.x / CELL - column ) < 22 ) add( game );

    while ( !open.empty() && moments.size() < MOST ) {
        const auto from = std::move( moments[open.top().second] );
        open.pop();
        for ( const int buttons : { 2, 6, 0, 4, 1, 5 } ) {
            Game next = *from;
            const bool good = hold( next, buttons );
            if ( good && next.at( column, row ) == '.' ) return true;
            if ( good ) add( next );
        }
    }
    return false;
}

} // namespace


int main() {
    // A mango that nobody can take must be seen.
    {
        static constexpr const char* HIGH[] = { "....o....", ".........", ".........", ".........", ".........", ".........", "@...o...G", "#########" };
        static constexpr Part PART{ HIGH, 8 };
        Game game;
        CHECK( game.start( { "high", Theme::Beach, &PART, 1 } ) );
        std::vector<Game> start{ game };
        CHECK( reach( start, 4, 10 ) && !reach( start, 4, 4 ) );
    }

    for ( int n = 0; n < LEVELS; ++n ) {
        Game game;
        CHECK( game.start( level( n ) ) );
        const Game first = game;
        std::vector<Game> route{ game };
        for ( const char* sign = ROUTES[n]; *sign && hold( game, *sign - 'a' ); ++sign ) route.push_back( game );

        int taken = 0, searched = 0;
        for ( int column = 0; column < first.columns; ++column )
            for ( int row = 0; row < ROWS; ++row ) {
                if ( first.at( column, row ) != 'o' ) continue;
                if ( game.at( column, row ) == '.' ) {
                    ++taken;
                    continue;
                }
                ++searched;
                if ( !reach( route, column, row ) ) {
                    std::printf( "%s: no way to the mango in column %d, row %d\n", level( n ).name, column, row );
                    CHECK( false );
                }
            }
        std::printf( "%s: %d mangoes on the route, %d with a way of their own\n", level( n ).name, taken, searched );
    }
    pass( "L3: every mango can be reached" );
    return 0;
}
