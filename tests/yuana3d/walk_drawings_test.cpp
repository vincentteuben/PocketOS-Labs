//
//  PocketOS Labs - YUANA 3D - test of rule G2
//
//  Plays every drawing of the free levels with the real rules.
//

// Includes
#include "check.h"
#include "walk_cards.h"
#include "../../src/apps/yuana3d/walk.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace yuana3d;

int main() {
    bool good = true;
    for ( const auto& card : yuana3d_cards::WALK_CARDS ) {
        // The drawn ground, three rows wide, or nine when seen from above.
        const int rows = card.above ? 9 : 3, middle = rows / 2;
        const std::string empty( std::strlen( card.ground ), ' ' );
        std::string things = card.things;
        CHECK( things.size() == empty.size() );
        const int column = card.frames[0].x / 20;
        CHECK( things[size_t( column )] == ' ' );
        things[size_t( column )] = 'Y';
        Level level{ card.title, "", int( empty.size() ), rows, card.needed, 0, 0, {}, {}, {}, 0, 0 };
        for ( int row = 0; row < rows; ++row ) level.ground[row] = card.ground, level.things[row] = row == middle ? things.c_str() : empty.c_str();
        if ( card.slide[2] ) {
            level.slide[0] = { card.slide[0], middle, card.slide[1] };
            level.slide[1] = { card.slide[2], middle, card.slide[3] };
            level.bends = 2;
        }
        Walk walk;
        CHECK( walk.load( level ) );
        const int far = walk.at.z;

        for ( const auto& frame : card.frames ) {
            if ( !frame.moves ) break;
            for ( const char* move = frame.moves; *move; ++move ) {
                CHECK( std::strchr( "><-/Jj", *move ) );
                Hold hold;
                hold.x = *move == '>' || *move == 'J' || *move == '/' ? 100 : *move == '<' ? -100 : 0;
                hold.z = *move == '/' ? 100 : 0;
                for ( int i = 0; i < 10; ++i ) {
                    hold.jump = i == 0 && ( *move == 'J' || *move == 'j' );
                    walk.step( hold );
                }
            }
            const char mood = walk.ready ? 'w' : walk.safe ? 'x' : walk.slide >= 0 ? 's' : walk.liana >= 0 ? 'h' : walk.ground ? '@' : 'j';
            const int x = walk.at.x, y = card.above ? walk.at.z - far : walk.at.y;
            if ( std::abs( x - frame.x * 100 ) <= 800 && std::abs( y - frame.y * 100 ) <= 800 && mood == frame.mood && walk.hearts == frame.hearts && walk.mangoes == frame.mangoes ) continue;
            std::printf( "%s, %s: drawn %d,%d %c %d %d, played %.1f,%.1f %c %d %d\n", card.title, frame.caption, frame.x, frame.y, frame.mood, frame.hearts, frame.mangoes,
                x / 100.0, y / 100.0, mood, walk.hearts, walk.mangoes );
            good = false;
        }
    }
    CHECK( good );
    pass( "G2: every drawing of the free levels happens so in the game" );
    return 0;
}
