//
//  PocketOS Labs - YUANA - test of rule L1: every level can be finished
//

// Includes
#include "check.h"
#include "routes.h"
#include "../../src/apps/yuana/levels.h"

using namespace yuana;

int main() {
    static_assert( sizeof( ROUTES ) / sizeof( ROUTES[0] ) == LEVELS );

    for ( int n = 0; n < LEVELS; ++n ) {
        Game game;
        CHECK( game.start( level( n ) ) );
        // One letter is a way to hold the buttons for six steps.
        for ( const char* sign = ROUTES[n]; *sign; ++sign ) {
            const int held = *sign - 'a';
            for ( int i = 0; i < 6; ++i ) {
                game.step( { ( held & 1 ) != 0, ( held & 2 ) != 0, ( held & 4 ) != 0 } );
                CHECK( !( game.events & ( Hurt | Fell | LostLevel ) ) );
            }
        }
        CHECK( game.state == State::Won && game.hearts == MAX_HEARTS && game.flowers == ( 1u << FLOWERS ) - 1 );
        std::printf( "%s: %u.%u seconds, %d mangoes\n", level( n ).name, game.steps / 60, game.steps % 60 / 6, game.mangoes );
    }
    pass( "L1: every level, all flowers, no heart lost" );
    return 0;
}
