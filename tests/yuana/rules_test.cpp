//
//  PocketOS Labs - YUANA - tests of the rules G1..G9 and the levels L2
//

// Includes
#include "check.h"
#include "../../src/apps/yuana/game.h"
#include "../../src/apps/yuana/levels.h"
#include <cstring>
#include <string>
#include <vector>

using namespace yuana;

namespace {

constexpr Buttons NONE{}, LEFT{ true, false, false }, RIGHT{ false, true, false }, JUMP{ false, false, true };

// A level out of one drawing.
struct Drawing {
    std::vector<std::string> text;
    std::vector<const char*> rows;
    Part part{};
    Level level{};

    explicit Drawing( std::vector<std::string> lines ) : text( std::move( lines ) ) {
        for ( const auto& line : text ) rows.push_back( line.c_str() );
        part = { rows.data(), int( rows.size() ) };
        level = { "test", Theme::Beach, &part, 1 };
    }
};

int32_t units( int tiles ) { return tiles * TILE * ONE; }

void run( Game& game, Buttons buttons, int steps ) {
    for ( int i = 0; i < steps; ++i ) game.step( buttons );
}

bool in_ground( const Game& game ) {
    const int left = game.x / ( TILE * ONE ), right = ( game.x + BODY_W * ONE - 1 ) / ( TILE * ONE );
    const int top = game.y / ( TILE * ONE ), bottom = ( game.y + BODY_H * ONE - 1 ) / ( TILE * ONE );

    for ( int row = top; row <= bottom; ++row )
        for ( int column = left; column <= right; ++column )
            if ( game.solid( column, row ) ) return true;

    return false;
}

struct Chance {
    uint32_t value;
    uint32_t next() { return value = value * 1664525u + 1013904223u, value >> 16; }
};

Buttons any( Chance& chance ) {
    const auto n = chance.next();
    return { ( n & 7 ) == 0, ( n & 7 ) > 2, ( n & 24 ) != 0 };
}

uint64_t fold( uint64_t sum, int64_t value ) { return ( sum ^ uint64_t( value ) ) * 1099511628211ull; }

} // namespace


int main() {
    {
        Game game;
        Drawing good( { "@..G", "####" } );
        CHECK( game.start( good.level ) );
        run( game, RIGHT, 5 );
        const int32_t x = game.x;

        for ( const auto& bad : std::vector<std::vector<std::string>>{ { "...G", "####" }, { "@...", "####" },
                  { "@@.G", "####" }, { "@..G", "###" }, { "@?.G", "####" }, { "@.GG", "####" }, {},
                  std::vector<std::string>( 20, "@..G" ), { "@.G" + std::string( 97, 'c' ), std::string( 100, '#' ) },
                  { "@.G" + std::string( 300, '.' ), std::string( 303, '#' ) },
                  { "@.G" + std::string( 25, '-' ), std::string( 28, '#' ) }, { "@.G" + std::string( 33, 'h' ), std::string( 36, '#' ) } } )
            CHECK( !game.start( Drawing( bad ).level ) );

        CHECK( !game.start( Level{ "none", Theme::Beach, nullptr, 0 } ) );
        CHECK( game.x == x && game.columns == 4 && game.state == State::Playing );
        pass( "before: a wrong level is refused and changes nothing" );
    }

    {
        // The number is the outcome on the first machine. Another machine or compiler must find it too.
        uint64_t sum = 1469598103934665603ull;
        for ( int n = 0; n < LEVELS; ++n ) {
            Game a, b;
            Chance one{ 7u + unsigned( n ) }, two = one;
            CHECK( a.start( level( n ) ) && b.start( level( n ) ) );

            Buttons first{}, second{};
            for ( int i = 0; i < 20000; ++i ) {
                if ( i % 14 == 0 ) first = any( one ), second = any( two );
                a.step( first );
                b.step( second );
                if ( i % 500 == 0 ) a.hearts = b.hearts = MAX_HEARTS; // Come far.
                CHECK( a.x == b.x && a.y == b.y && a.hearts == b.hearts && a.events == b.events );
                sum = fold( fold( fold( sum, a.x ), a.y ), a.events );
            }
        }
        std::printf( "outcome %llu\n", static_cast<unsigned long long>( sum ) );
#include "outcome.h"
        CHECK( sum == OUTCOME );
        pass( "G1: same buttons, same game, on every device" );
    }

    {
        for ( int n = 0; n < LEVELS; ++n ) {
            for ( unsigned seed = 1; seed <= 60; ++seed ) {
                Game game;
                Chance chance{ seed * 77u };
                CHECK( game.start( level( n ) ) );
                CHECK( !in_ground( game ) );
                Buttons buttons{};
                for ( int i = 0; i < 6000 && game.state == State::Playing; ++i ) {
                    if ( i % ( 1 + int( seed ) % 23 ) == 0 ) buttons = any( chance );
                    game.step( buttons );
                    game.hearts = MAX_HEARTS; // Go on as long as possible.
                    CHECK( !in_ground( game ) );
                    CHECK( game.x >= 0 && game.x + BODY_W * ONE <= units( game.columns ) && game.y >= 0 );
                }
            }
        }
        pass( "G2: never inside the ground, edges hold" );
    }

    {
        Drawing room( { "...........", "...........", "...........", "...........", "...........", "...........", "@.........G",
            "###########" } );
        Game game;
        const auto height = [&]( int hold ) {
            CHECK( game.start( room.level ) );
            run( game, NONE, 10 );
            CHECK( game.on_ground );
            const int32_t ground = game.y;
            int32_t top = ground;
            for ( int i = 0; i < 80; ++i ) {
                game.step( i < hold ? JUMP : NONE );
                if ( game.y < top ) top = game.y;
            }
            CHECK( game.y == ground );
            return ground - top;
        };
        CHECK( height( 80 ) >= units( 3 ) && height( 80 ) < units( 4 ) );
        CHECK( height( 2 ) < height( 80 ) / 2 );
        CHECK( height( 0 ) == 0 );
        pass( "G3: jump height, short press is lower" );
    }

    {
        Drawing cliff( { "@.......", "####....", "........", "........", ".......G", "########" } );
        for ( int late = 0; late <= 12; ++late ) {
            Game game;
            CHECK( game.start( cliff.level ) );
            run( game, NONE, 10 );
            int guard = 0;
            while ( game.on_ground && ++guard < 200 ) game.step( RIGHT );
            CHECK( guard < 200 );
            // The step that left the edge was the first one in the air.
            for ( int i = 1; i < late; ++i ) game.step( RIGHT );
            game.step( { false, true, true } );
            CHECK( ( ( game.events & Jumped ) != 0 ) == ( late <= 6 ) );
        }

        Drawing flat( { "...", "...", "...", "...", "@.G", "###" } );
        Game first;
        CHECK( first.start( flat.level ) );
        run( first, NONE, 10 );
        int fall = 0;
        Game probe = first;
        run( probe, JUMP, 3 );
        while ( !probe.on_ground ) probe.step( NONE ), ++fall;

        for ( int early = 1; early <= 12; ++early ) {
            Game game = first;
            run( game, JUMP, 3 );
            run( game, NONE, fall - early );
            CHECK( !game.on_ground );
            bool jumped = false;
            for ( int i = 0; i < early + 2; ++i ) {
                game.step( JUMP );
                jumped = jumped || ( game.events & Jumped );
            }
            CHECK( jumped == ( early <= 6 ) );
        }

        // Holding the button is one jump, not many.
        Game held = first;
        int jumps = 0;
        for ( int i = 0; i < 200; ++i ) {
            held.step( JUMP );
            if ( held.events & Jumped ) ++jumps;
        }
        CHECK( jumps == 1 );
        pass( "G4: a little late and a little early still jumps" );
    }

    {
        // An animal can end under the feet after the first hit, a cactus cannot.
        for ( const char* row : { "@.^.G", "@.c.G", "@.s.G" } ) {
            const int wanted = row[2] == '^' ? 2 : 1;
            Drawing field( { ".....", row, "#####" } );
            Game game;
            CHECK( game.start( field.level ) );
            int hit_at = -1, hits = 0;
            for ( int i = 0; i < 400 && hits < wanted; ++i ) {
                // Stay in the middle, where it hurts.
                game.step( game.x < units( 2 ) ? RIGHT : LEFT );
                if ( game.events & Hurt ) {
                    ++hits;
                    CHECK( game.hearts == MAX_HEARTS - hits );
                    if ( hits == 2 ) CHECK( i - hit_at > 90 );
                    hit_at = i;
                }
                CHECK( game.hearts == MAX_HEARTS - hits );
            }
            CHECK( hits == wanted );
        }

        // Under a low ceiling she cannot get on top, so the same animal hits again: after 90 steps, not before.
        for ( const char* row : { "@.c.G", "@.s.G" } ) {
            Drawing low( { "BBBBB", row, "#####" } );
            Game game;
            CHECK( game.start( low.level ) );
            int hit_at = -1, hits = 0;
            for ( int i = 0; i < 1500 && hits < 2; ++i ) {
                game.step( game.x < game.things[0].x ? RIGHT : LEFT );
                if ( !( game.events & Hurt ) ) continue;
                if ( ++hits == 2 ) CHECK( i - hit_at > 90 );
                hit_at = i;
            }
            CHECK( hits == 2 && game.hearts == MAX_HEARTS - 2 );
        }
        pass( "G5: one hit is one heart, then 90 safe steps" );
    }

    {
        for ( const char animal : { 'c', 's', 'p', 'b' } ) {
            bool stomped = false;
            // Try every moment: at least one of them lands on top.
            for ( int wait = 0; wait < 200 && !stomped; ++wait ) {
                Drawing field( { "@...", "=...", "....", "....", "....", std::string( 1, animal ) + "..G", "####" } );
                Game game;
                CHECK( game.start( field.level ) );
                run( game, NONE, wait );
                game.y += units( 1 ) + ONE; // Through the plank, straight down.
                for ( int i = 0; i < 60 && game.thing_count && game.things[0].alive; ++i ) {
                    game.step( NONE );
                    if ( game.events & Stomped ) {
                        CHECK( !game.things[0].alive && game.vy < 0 );
                        CHECK( game.hearts == MAX_HEARTS && !( game.events & Hurt ) );
                        stomped = true;
                    }
                }
            }
            CHECK( stomped );
        }

        // Two animals in one place: landing on them costs nothing.
        int both = 0;
        for ( int wait = 0; wait < 400; ++wait ) {
            Drawing field( { "...@....", "...=....", "........", "........", "........", "Bs...sBG", "########" } );
            Game game;
            CHECK( game.start( field.level ) );
            run( game, NONE, wait );
            game.y += units( 1 ) + ONE;
            for ( int i = 0; i < 60 && !( game.events & ( Stomped | Hurt ) ); ++i ) game.step( NONE );
            if ( game.events & Stomped ) {
                CHECK( game.hearts == MAX_HEARTS && !( game.events & Hurt ) );
                both += !game.things[0].alive && !game.things[1].alive;
            }
        }
        CHECK( both > 0 );
        pass( "G6: on top of an animal: gone, bounce, no heart" );
    }

    {
        Drawing gap( { "@.F....G", "####..##" } );
        Drawing no_flag( { "@......G", "####..##" } );
        for ( int with_flag = 0; with_flag < 2; ++with_flag ) {
            Game game;
            CHECK( game.start( with_flag ? gap.level : no_flag.level ) );
            const int32_t start_x = game.x;
            int guard = 0;
            while ( !( game.events & Fell ) && ++guard < 600 ) game.step( game.x < units( 4 ) ? RIGHT : NONE );
            CHECK( guard < 600 && game.hearts == MAX_HEARTS - 1 && !( game.events & Hurt ) );
            if ( with_flag ) CHECK( game.x / ( TILE * ONE ) == 2 );
            else CHECK( game.x == start_x );
            run( game, NONE, 30 );
            CHECK( game.on_ground && game.hearts == MAX_HEARTS - 1 );
        }

        // The last flag counts, also after she walked back.
        Drawing flags( { "@.F...F....F..G", "########..#####" } );
        Game game;
        CHECK( game.start( flags.level ) );
        while ( game.x < units( 7 ) ) game.step( RIGHT );
        while ( game.x > units( 1 ) ) game.step( LEFT );
        int guard = 0;
        while ( !( game.events & Fell ) && ++guard < 900 ) game.step( RIGHT );
        CHECK( guard < 900 && game.x / ( TILE * ONE ) == 6 );
        pass( "G7: falling costs one heart, back to the flag" );
    }

    {
        Drawing row( { "@" + std::string( 60, 'o' ) + "G", std::string( 62, '#' ) } );
        for ( int hearts = 1; hearts <= MAX_HEARTS; ++hearts ) {
            Game game;
            CHECK( game.start( row.level ) );
            game.hearts = hearts;
            int counted = 0;
            for ( int i = 0; i < 2000 && game.state == State::Playing; ++i ) {
                const int before = game.mangoes, had = game.hearts;
                // Walk to and fro: an eaten mango must not count again.
                game.step( i % 40 < 30 ? RIGHT : LEFT );
                counted += game.mangoes - before;
                if ( game.hearts != had ) CHECK( game.mangoes / 25 > before / 25 && game.hearts == had + 1 );
            }
            CHECK( game.state == State::Won && counted == 60 && game.mangoes == 60 );
            CHECK( game.hearts == ( hearts + 2 > MAX_HEARTS ? MAX_HEARTS : hearts + 2 ) );
        }
        pass( "G8: a mango counts once, 25 give a heart" );
    }

    {
        Drawing won( { "@..G", "####" } );
        Drawing lost( { "@.....G", "#....##" } );
        for ( int lose = 0; lose < 2; ++lose ) {
            Game game;
            CHECK( game.start( lose ? lost.level : won.level ) );
            for ( int i = 0; i < 3000 && game.state == State::Playing; ++i ) game.step( RIGHT );
            CHECK( game.state == ( lose ? State::Lost : State::Won ) );
            CHECK( game.events & ( lose ? LostLevel : WonLevel ) );
            CHECK( ( game.hearts == 0 ) == ( lose == 1 ) );
            const int32_t x = game.x;
            const int hearts = game.hearts;
            Chance chance{ 5 };
            for ( int i = 0; i < 500; ++i ) game.step( any( chance ) );
            CHECK( game.x == x && game.hearts == hearts && game.state == ( lose ? State::Lost : State::Won ) );
            CHECK( game.events == 0 );
        }

        // The last heart is gone in the same step as the goal or the 25th mango: lost is lost.
        int close = 0;
        for ( const char last : { 'o', 'G' } ) {
            for ( int wait = 0; wait < 300; ++wait ) {
                Drawing field( { std::string( "@..c" ) + last + ( last == 'G' ? "." : "G" ), "######" } );
                Game game;
                CHECK( game.start( field.level ) );
                game.hearts = 1;
                game.mangoes = 24;
                run( game, NONE, wait % 60 );
                for ( int i = 0; i < 300 && game.state == State::Playing; ++i ) {
                    game.step( i % 60 < wait / 60 * 12 ? NONE : RIGHT );
                    if ( game.events & Hurt ) CHECK( game.state == State::Lost && game.hearts == 0 && !( game.events & ( WonLevel | GotHeart ) ) );
                    close += ( game.events & LostLevel ) != 0;
                }
            }
        }
        CHECK( close > 0 );
        pass( "G9: won at the goal, lost without hearts, and it stays so" );
    }

    {
        for ( int n = 0; n < LEVELS; ++n ) {
            Game game;
            CHECK( game.start( level( n ) ) );
            int flowers = 0, mangoes = 0;
            for ( int row = 0; row < ROWS; ++row )
                for ( int column = 0; column < game.columns; ++column ) {
                    flowers += game.at( column, row ) == 'h';
                    mangoes += game.at( column, row ) == 'o';
                }
            CHECK( flowers == FLOWERS && mangoes >= 25 );
            std::printf( "level %d: %d columns, %d mangoes, %d things\n", n + 1, game.columns, mangoes, game.thing_count );
        }
        pass( "L2: three flowers and enough mangoes" );
    }

    return 0;
}
