//
//  PocketOS Labs - YUANA - tests of the rules G1..G14 and the levels L2, L6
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
    return { ( n & 7 ) == 0, ( n & 7 ) > 2, ( n & 24 ) != 0, ( n & 224 ) == 0, ( n & 768 ) == 0 };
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
                  { "@.G" + std::string( 33, '-' ), std::string( 36, '#' ) }, { "@.G" + std::string( 33, 'h' ), std::string( 36, '#' ) } } )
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
                if ( i % 500 == 0 ) a.hearts = b.hearts = MAX_HEARTS, a.power = b.power = i / 500 % 3; // Come far.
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
                    if ( i % 300 == 0 ) game.power = i / 300 % 3;
                    CHECK( !in_ground( game ) );
                    CHECK( game.x >= 0 && game.x + BODY_W * ONE <= units( game.all_columns ) && game.y >= 0 );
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
        for ( int n = 0; n < 6; ++n ) {
            const int with_flag = n % 2, power = n / 2;
            Game game;
            CHECK( game.start( with_flag ? gap.level : no_flag.level, power ) );
            const int32_t start_x = game.x;
            int guard = 0;
            while ( !( game.events & Fell ) && ++guard < 600 ) game.step( game.x < units( 4 ) ? RIGHT : NONE );
            CHECK( guard < 600 && game.hearts == MAX_HEARTS - 1 && !( game.events & Hurt ) );
            CHECK( game.power == Small && ( ( game.events & Shrunk ) != 0 ) == ( power > 0 ) ); // She begins again as a small one.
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
        Game game;
        // Papaya, papaya, cactus fruit, cactus fruit.
        Drawing meal( { "@.P.P.C.C.G", "###########" } );
        CHECK( game.start( meal.level ) );
        const int wanted[]{ Big, Big, LongTongue, LongTongue };
        for ( int i = 0; i < 4; ++i ) {
            while ( game.x + BODY_W * ONE <= units( 2 + i * 2 ) ) game.step( RIGHT );
            CHECK( game.power == wanted[i] && game.mangoes == ( i + 1 ) / 2 );
        }
        CHECK( game.height() == BIG_H );

        // A cactus fruit also makes a small Yuana big, not more.
        Drawing fruit( { "@.C..^..G", "#########" } );
        CHECK( game.start( fruit.level ) );
        while ( game.x < units( 3 ) ) game.step( RIGHT );
        CHECK( game.power == Big );

        // Hits take the tongue, the size, and only then a heart.
        for ( int power = LongTongue; power >= Small; --power ) {
            CHECK( game.start( fruit.level, power ) );
            game.power = power;
            game.x = units( 5 );
            game.step( NONE );
            CHECK( ( game.events & Hurt ) && game.power == ( power ? power - 1 : 0 ) );
            CHECK( game.hearts == ( power ? MAX_HEARTS : MAX_HEARTS - 1 ) && ( ( game.events & Shrunk ) != 0 ) == ( power > 0 ) );
            const int hearts = game.hearts, left = game.power;
            for ( int i = 0; i < 89; ++i ) game.step( game.x < units( 5 ) ? RIGHT : LEFT );
            CHECK( game.hearts == hearts && game.power == left );
        }

        // Big does not mean stuck: she ducks under a low ceiling, and she still can not be in the ground.
        Drawing low( { "BBBBBBBBB", "@.......G", "#########" } );
        CHECK( game.start( low.level, Big ) && game.height() == BODY_H );
        run( game, RIGHT, 300 );
        CHECK( game.state == State::Won );
        CHECK( !game.start( low.level, 3 ) && !game.start( low.level, -1 ) );
        pass( "G10: papaya and cactus fruit, a hit takes them first" );
    }

    {
        constexpr Buttons TONGUE_OUT{ false, false, false, false, true };
        const auto lick = [&]( const char* row, int power, bool left = false ) {
            Drawing field( { std::string( std::strlen( row ), '.' ), row, std::string( std::strlen( row ), '#' ) } );
            Game game;
            CHECK( game.start( field.level, power ) );
            if ( left ) game.step( LEFT ), game.step( NONE );
            int32_t most = 0;
            for ( int i = 0; i < 40; ++i ) {
                game.step( i < 20 ? TONGUE_OUT : NONE );
                most = game.tongue_length() > most ? game.tongue_length() : most;
            }
            CHECK( game.tongue_length() == 0 && most <= TONGUE * ONE );
            return game;
        };
        // Within three tiles from her nose: taken, from both sides. Further away: not.
        CHECK( lick( "@..o.G", LongTongue ).mangoes == 1 );
        CHECK( lick( "G.o..@", LongTongue, true ).mangoes == 1 );
        CHECK( lick( "@..h.G", LongTongue ).flowers == 1 );
        CHECK( !lick( "@..c.G", LongTongue ).things[0].alive );
        CHECK( !lick( "@..s.G", LongTongue ).things[0].alive );
        CHECK( lick( "@....oG", LongTongue ).mangoes == 0 );
        // Not through a wall, not on the other side, and not without the long tongue.
        CHECK( lick( "@.Bo.G", LongTongue ).mangoes == 0 );
        CHECK( lick( "@.Xo.G", LongTongue ).mangoes == 0 );
        CHECK( lick( "Go..@.", LongTongue ).mangoes == 0 );
        for ( const int power : { Small, Big } ) CHECK( lick( "@..o.G", power ).mangoes == 0 && lick( "@...cG", power ).things[0].alive );
        pass( "G11: the long tongue" );
    }

    {
        for ( int power = Small; power <= LongTongue; ++power ) {
            Drawing wall( { "...", "...", "XXX", "...", "@.G", "###" } );
            Game game;
            CHECK( game.start( wall.level, power ) );
            run( game, NONE, 5 );
            bool broke = false;
            for ( int i = 0; i < 40; ++i ) {
                game.step( JUMP );
                broke = broke || ( game.events & Broke );
            }
            const int row = 10 - 2;
            CHECK( broke == ( power > Small ) && game.mangoes == broke );
            CHECK( ( game.at( 0, row ) == 'X' ) != broke && game.at( 1, row ) == 'X' && game.at( 2, row ) == 'X' );
        }
        pass( "G12: only a big Yuana breaks a cracked block" );
    }

    {
        constexpr Buttons DOWN{ false, false, false, true, false };
        static constexpr const char* CAVE_ROOM[] = { ".u.g", "###." };
        static constexpr const char* SKY_ROOM[] = { "u..g", "#..#" };
        static constexpr Room ROOMS[]{ { Theme::Cave, { CAVE_ROOM, 2 } }, { Theme::Sky, { SKY_ROOM, 2 } } };
        Drawing field( { "@.u..q.G", "########" } );
        field.level.rooms = ROOMS;
        field.level.room_count = 2;
        Game game;
        CHECK( game.start( field.level, Big ) );
        run( game, DOWN, 5 );
        CHECK( game.room == -1 && !game.at_burrow() );
        for ( int i = 0; i < 2; ++i ) {
            const int door = i ? 5 : 2;
            const auto go = [&] {
                while ( game.x / ONE < door * TILE + 6 ) game.step( RIGHT );
                run( game, NONE, 20 );
                CHECK( game.at_burrow() );
                game.step( DOWN );
                CHECK( ( game.events & Burrowed ) && game.room == i );
            };
            // In, and holding the button is not back at once. Then back.
            go();
            run( game, DOWN, 30 );
            CHECK( game.room == i && !in_ground( game ) );
            game.step( NONE );
            game.step( DOWN );
            CHECK( game.room == -1 && game.x / ( TILE * ONE ) == door );
            // In again, and fall out of it.
            game.step( NONE );
            go();
            int guard = 0;
            while ( game.room >= 0 && ++guard < 400 ) {
                game.step( RIGHT );
                CHECK( !in_ground( game ) );
            }
            CHECK( guard < 400 && game.hearts == MAX_HEARTS && game.power == Big && !( game.events & Fell ) );
            CHECK( game.x / ( TILE * ONE ) == door );
        }
        // A crab beside the burrow does not hurt who comes back, not even when she stands in it.
        Drawing near_crab( { "@.uc...G", "########" } );
        near_crab.level.rooms = ROOMS;
        near_crab.level.room_count = 1;
        for ( int wait = 3; wait < 63; ++wait ) {
            CHECK( game.start( near_crab.level ) );
            game.x = units( 2 ) + 8 * ONE;
            game.safe_steps = 1000;
            run( game, NONE, wait );
            game.safe_steps = 0;
            game.step( DOWN );
            game.step( NONE );
            game.step( DOWN );
            CHECK( game.room == -1 );
            run( game, NONE, 55 );
            CHECK( game.hearts == MAX_HEARTS );
        }
        // The first burrow from the left goes to the first room, also when another one is higher.
        Drawing two( { ".....u..", ".....==.", "@.u....G", "########" } );
        two.level.rooms = ROOMS;
        two.level.room_count = 2;
        CHECK( game.start( two.level ) && game.rooms[0].in_column == 2 && game.rooms[1].in_column == 5 );
        // Each level burrow has a room, each room one burrow and one golden mango.
        field.level.room_count = 1;
        CHECK( !game.start( field.level ) );
        for ( const auto& wrong : { std::vector<std::string>{ "u...", "####" }, { "...g", "####" }, { "ug.G", "####" }, { "ugug", "####" }, { "ugh.", "####" } } ) {
            Drawing room( wrong );
            const Room rooms[]{ { Theme::Cave, room.part } };
            Drawing one( { "@.u..G", "######" } );
            one.level.rooms = rooms;
            one.level.room_count = 1;
            CHECK( !game.start( one.level ) );
        }
        pass( "G13: burrows go to a room and back, falling out is free" );
    }

    {
        Drawing arena( { "...........", "...........", "...........", "...........", "@....K....G", "###########" } );
        Game game;
        CHECK( game.start( arena.level, LongTongue ) );
        // The tongue does not help.
        for ( int i = 0; i < 200; ++i ) {
            game.hearts = MAX_HEARTS;
            game.step( { false, false, false, false, i % 30 < 5 } );
        }
        CHECK( game.king() && game.king()->lives == 3 );
        // While he lives, the goal is only a door.
        CHECK( game.start( arena.level ) );
        for ( int i = 0; i < 200; ++i ) {
            game.x = units( 10 ) + 10 * ONE;
            game.hearts = MAX_HEARTS;
            game.step( NONE );
            CHECK( game.state == State::Playing );
        }

        CHECK( game.start( arena.level ) );
        int landings = 0;
        for ( int i = 0; i < 4000 && game.king(); ++i ) {
            // Fall on him from above whenever he is not dizzy.
            const Thing king = *game.king();
            if ( !king.phase ) {
                game.x = king.x + 40 * ONE;
                game.y = king.y - ( BODY_H + 2 ) * ONE;
                game.vy = 1500;
            } else game.x = king.x < units( 5 ) ? units( 9 ) : units( 1 );
            game.step( NONE );
            if ( game.events & HitKing ) {
                ++landings;
                CHECK( game.hearts == MAX_HEARTS && ( ( game.events & KingGone ) != 0 ) == ( landings == 3 ) );
            }
        }
        CHECK( landings == 3 && !game.king() );
        run( game, NONE, 30 );
        game.x = units( 9 );
        run( game, RIGHT, 60 );
        CHECK( game.state == State::Won );
        // Dizzy: he stands still, does not hurt, and a landing does not count.
        CHECK( game.start( arena.level ) );
        const auto drop = [&] {
            game.x = game.king()->x + 40 * ONE;
            game.y = game.king()->y - ( BODY_H + 2 ) * ONE;
            game.vy = 1500;
            uint32_t events = 0;
            for ( int i = 0; i < 6; ++i ) game.step( NONE ), events |= game.events;
            return events;
        };
        CHECK( ( drop() & HitKing ) && game.king()->phase > 0 );
        const int32_t stands = game.king()->x;
        CHECK( !( drop() & ( HitKing | Hurt ) ) && game.king()->lives == 2 );
        game.y = ( game.king()->y / ONE + 72 - BODY_H ) * ONE;
        game.x = game.king()->x + 40 * ONE;
        run( game, NONE, 20 );
        CHECK( game.king()->x == stands && game.king()->phase > 0 && game.hearts == MAX_HEARTS );
        // From the side he hurts.
        CHECK( game.start( arena.level ) );
        for ( int i = 0; i < 400 && !( game.events & Hurt ); ++i ) game.step( RIGHT );
        CHECK( game.events & Hurt );
        pass( "G14: the king crab guards the goal" );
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

    {
        for ( int n = 0; n < LEVELS; ++n ) {
            Game game;
            CHECK( game.start( level( n ) ) );
            const auto ground = [&]( int column, int row ) {
                const char here = game.sign( column, row ), below = game.sign( column, row + 1 );
                return std::strchr( "#BX=", below ) && !std::strchr( "#BX^", here );
            };
            for ( int i = 0; i < game.thing_count; ++i ) {
                const Thing& thing = game.things[size_t( i )];
                if ( thing.kind != Kind::Crab && thing.kind != Kind::Snake && thing.kind != Kind::King ) continue;
                const int column = ( thing.x + thing.w * ONE / 2 ) / ( TILE * ONE ), row = ( thing.y + thing.h * ONE - 1 ) / ( TILE * ONE );
                int first = column, last = column;
                while ( first > 0 && ground( first - 1, row ) ) --first;
                while ( last + 1 < game.all_columns && ground( last + 1, row ) ) ++last;
                if ( !ground( column, row ) || last - first < 2 ) std::printf( "%s: the animal in column %d can not walk\n", level( n ).name, column );
                CHECK( ground( column, row ) && last - first >= 2 );
            }
        }
        pass( "L6: animals stand on the ground and have room to walk" );
    }

    return 0;
}
