//
//  PocketOS Labs - YUANA 3D - test of rule G1
//
//  Plays every drawing of the graphic contract with the real rules.
//

// Includes
#include "cards.h"
#include "check.h"
#include "../../src/apps/yuana3d/game.h"
#include <cstdio>
#include <cstring>

using namespace yuana3d;

namespace {

constexpr int COLUMN = 1500, AIR = 1000;

struct Picture { char rows[3][16]; };

Kind kind_of( char letter ) {
    switch ( letter ) {
    case 'k': return Kind::Crab;
    case 'r': return Kind::Rock;
    case 'l': return Kind::Log;
    case 'n': return Kind::Net;
    case 'm': return Kind::Mango;
    default: return Kind::None;
    }
}

int count_rows( const yuana3d_cards::Frame& frame ) { return frame.rows[2] ? 3 : 2; }

// Puts the things of the first drawing on an empty track.
Game begin( const yuana3d_cards::Frame& frame ) {
    Game game;
    game.start( 1 );
    game.things.fill( Thing{} );
    game.hearts = frame.hearts;
    game.mangoes = frame.mangoes;
    const bool above = count_rows( frame ) == 3;
    size_t used = 0;
    for ( int row = 0; row < count_rows( frame ); ++row )
        for ( int column = 0; frame.rows[row][column]; ++column ) {
            const char letter = frame.rows[row][column];
            const int32_t at = column * COLUMN + COLUMN / 2;
            if ( std::strchr( "@jdxo", letter ) ) {
                CHECK( letter == '@' );
                game.way = at;
                game.lane = above ? row - 1 : 0;
                game.x = game.lane * LANE;
                continue;
            }
            const Kind kind = kind_of( letter );
            CHECK( kind != Kind::None || letter == ' ' );
            // A rock from the side stands in both rows and is one rock.
            if ( kind == Kind::None || ( kind == Kind::Rock && !above && row == 0 ) ) continue;
            game.things[used++] = { kind, int8_t( above ? row - 1 : 0 ), int16_t( kind == Kind::Mango ? 550 : 0 ), at };
        }
    return game;
}

// The same letters, but from the game.
Picture draw( const Game& game, bool above, int columns ) {
    Picture picture{};
    const int rows = above ? 3 : 2;
    for ( int row = 0; row < rows; ++row ) std::memset( picture.rows[row], ' ', size_t( columns ) );
    const auto put = [&]( int row, int32_t at, char letter ) {
        if ( at >= 0 && at / COLUMN < columns ) picture.rows[row][at / COLUMN] = letter;
    };
    for ( const Thing& t : game.things ) {
        if ( t.kind == Kind::None ) continue;
        const char letter = " mkrln"[int( t.kind )];
        put( above ? t.lane + 1 : t.kind == Kind::Net ? 0 : 1, t.at, letter );
        if ( !above && t.kind == Kind::Rock ) put( 0, t.at, letter );
    }
    const char her = game.over ? 'o' : game.safe ? 'x' : game.duck ? 'd' : game.in_air() ? 'j' : '@';
    put( above ? ( game.x + LANE * 3 / 2 ) / LANE : game.y > AIR ? 0 : 1, game.way, her );
    return picture;
}

void play( Game& game, const char* moves ) {
    for ( ; *moves; ++moves ) {
        CHECK( std::strchr( "-LRJD", *moves ) );
        game.step( { *moves == 'L', *moves == 'R', *moves == 'J', *moves == 'D' } );
        for ( int i = 1; i < 10; ++i ) game.step( {} );
    }
}

} // namespace


int main() {
    for ( const auto& card : yuana3d_cards::CARDS ) {
        Game game = begin( card.frames[0] );
        for ( const auto& frame : card.frames ) {
            if ( !frame.moves ) break;
            play( game, frame.moves );
            const int columns = int( std::strlen( frame.rows[0] ) ), rows = count_rows( frame );
            const Picture seen = draw( game, rows == 3, columns );
            bool same = game.hearts == frame.hearts && game.mangoes == frame.mangoes;
            for ( int row = 0; row < rows; ++row ) same = same && !std::strcmp( seen.rows[row], frame.rows[row] );
            if ( same ) continue;
            std::printf( "%s, %s\n", card.title, frame.caption );
            for ( int row = 0; row < rows; ++row ) std::printf( "  drawn [%s]  played [%s]\n", frame.rows[row], seen.rows[row] );
            std::printf( "  hearts %d and %d, mangoes %d and %d\n", frame.hearts, game.hearts, frame.mangoes, game.mangoes );
            CHECK( same );
        }
    }
    pass( "G1: every drawing of the graphic contract happens so in the game" );
    return 0;
}
