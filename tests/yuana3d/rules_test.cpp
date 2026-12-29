//
//  PocketOS Labs - YUANA 3D - tests of the rules R1..R10 and T1..T5
//

// Includes
#include "check.h"
#include "runner.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <utility>
#include <vector>

using namespace yuana3d;

namespace {

constexpr Press NOTHING{}, LEFT{ true, false, false, false }, RIGHT{ false, true, false, false };
constexpr Press JUMP{ false, false, true, false }, DUCK{ false, false, false, true };

// A track with nothing on it for the next 25 metres or so.
Game empty( uint32_t seed = 1 ) {
    Game game;
    game.start( seed );
    return game;
}

void put( Game& game, Kind kind, int lane, int far, int high = 0 ) {
    for ( Thing& t : game.things )
        if ( t.kind == Kind::None ) {
            t = { kind, int8_t( lane ), int16_t( high ), game.way + far };
            return;
        }
    CHECK( false );
}

void clear( Game& game ) { game.things.fill( Thing{} ); }

void run( Game& game, int steps ) {
    for ( int i = 0; i < steps; ++i ) game.step( NOTHING );
}

uint32_t print_of( const Game& game ) {
    uint32_t sum = 2166136261u;
    const auto add = [&]( uint32_t value ) { sum = ( sum ^ value ) * 16777619u; };
    for ( const int value : { int( game.way ), game.x, game.y, game.rise, game.lane, game.duck, game.safe, game.hearts, game.mangoes, game.crabs, game.rows } )
        add( uint32_t( value ) );
    for ( const Thing& t : game.things ) add( uint32_t( t.kind ) ), add( uint32_t( t.at ) ), add( uint32_t( t.lane ) ), add( uint32_t( t.high ) );
    return sum;
}

uint32_t wild_run( uint32_t seed ) {
    Game game;
    uint32_t sum = 0, noise = 7;
    for ( int life = 0; life < 20; ++life ) {
        game.start( seed + uint32_t( life ) );
        for ( int i = 0; i < 4000; ++i ) {
            noise = noise * 1664525u + 1013904223u;
            const uint32_t n = noise >> 20;
            game.step( { n % 41 == 0, n % 43 == 0, n % 37 == 0, n % 53 == 0 } );
            sum = sum * 31 + print_of( game );
        }
    }
    return sum;
}

void same_run() {
    CHECK( wild_run( 5 ) == wild_run( 5 ) );
    CHECK( wild_run( 5 ) != wild_run( 6 ) );
    std::printf( "Outcome %u\n", wild_run( 5 ) );
#include "outcome.h"
    CHECK( wild_run( 5 ) == OUTCOME );
    pass( "R1: the same seed and presses give the same run" );
}

void lanes() {
    Game game = empty();
    game.step( RIGHT );
    CHECK( game.lane == 1 && game.x == LANE / 10 );
    run( game, 8 );
    CHECK( game.x < LANE );
    run( game, 1 );
    CHECK( game.x == LANE );
    game.step( RIGHT );
    run( game, 20 );
    CHECK( game.lane == 1 && game.x == LANE );
    game.step( LEFT );
    game.step( LEFT );
    game.step( LEFT );
    run( game, 20 );
    CHECK( game.lane == -1 && game.x == -LANE );
    Game wild = empty( 9 );
    for ( int i = 0; i < 3000; ++i ) {
        wild.step( { i % 3 == 0, i % 7 == 0, i % 50 == 0, false } );
        CHECK( std::abs( wild.x ) <= LANE && std::abs( wild.lane ) <= 1 && wild.y >= 0 );
    }
    pass( "R2: one press is one lane in 10 steps, and three lanes are all" );
}

// Does this hurt when she jumps so that the top is above it?
bool jump_hurts( Kind kind ) {
    Game game = empty();
    clear( game );
    put( game, kind, 0, 21 * FIRST_SPEED );
    game.step( JUMP );
    for ( int i = 0; i < 60; ++i ) {
        game.step( NOTHING );
        if ( game.events & Hurt ) return true;
    }
    return false;
}

void jumping() {
    Game game = empty();
    int top = 0;
    game.step( JUMP );
    CHECK( game.events & Jumped );
    for ( int i = 0; i < 60; ++i ) game.step( NOTHING ), top = std::max( top, game.y );
    CHECK( top > 1700 && top < 2000 && game.y == 0 );
    CHECK( !jump_hurts( Kind::Crab ) && !jump_hurts( Kind::Log ) && jump_hurts( Kind::Rock ) && jump_hurts( Kind::Net ) );
    pass( "R3: a jump goes over a crab and a log, never over a rock" );

    // Count how long a jump takes, then press again just before the end.
    game = empty();
    game.step( JUMP );
    int length = 1;
    while ( game.in_air() ) game.step( NOTHING ), ++length;
    for ( const int before : { 8, 9 } ) {
        game = empty();
        game.step( JUMP );
        run( game, length - 1 - before );
        game.step( JUMP );
        bool again = false;
        for ( int i = 0; i < 12; ++i ) game.step( NOTHING ), again = again || ( game.events & Jumped );
        CHECK( again == ( before == 8 ) );
    }
    game = empty();
    game.step( JUMP );
    run( game, 15 );
    const int high = game.y;
    game.step( DUCK );
    int down = 1;
    while ( game.in_air() ) game.step( NOTHING ), ++down;
    CHECK( high > 1500 && down < 12 && game.duck >= DUCK_STEPS - 1 );
    pass( "R4: an early jump works, and down in the air dives into a duck" );
}

void ducking() {
    Game game = empty();
    clear( game );
    game.step( DUCK );
    int steps = 0;
    while ( game.duck ) game.step( NOTHING ), ++steps;
    CHECK( steps == DUCK_STEPS );
    for ( const bool ducks : { true, false } ) {
        game = empty();
        clear( game );
        put( game, Kind::Net, 0, 15 * FIRST_SPEED );
        game.step( ducks ? DUCK : NOTHING );
        run( game, 40 );
        CHECK( game.hearts == ( ducks ? 3 : 2 ) );
    }
    game.step( DUCK );
    game.step( JUMP );
    CHECK( game.duck == 0 && game.y > 0 );
    pass( "R5: ducking takes 36 steps and fits under a net" );
}

void hearts() {
    Game game = empty();
    clear( game );
    put( game, Kind::Rock, 0, 2000 );
    while ( !( game.events & Hurt ) ) game.step( NOTHING );
    CHECK( game.hearts == 2 );
    clear( game );
    int safe = 0;
    // Always a rock on her toes: the next hit comes when she is no longer safe.
    do {
        clear( game );
        put( game, Kind::Rock, 0, 0 );
        game.step( NOTHING );
        ++safe;
    } while ( !( game.events & Hurt ) );
    CHECK( safe == SAFE_STEPS && game.hearts == 1 );
    pass( "R6: a hit costs one heart, then 90 steps nothing hurts" );

    game = empty();
    clear( game );
    game.step( JUMP );
    while ( game.rise > -120 ) game.step( NOTHING );
    put( game, Kind::Crab, 0, 900 );
    bool bounced = false;
    for ( int i = 0; i < 12 && !bounced; ++i ) game.step( NOTHING ), bounced = ( game.events & Stomped ) != 0;
    CHECK( bounced && game.rise > 0 && game.hearts == 3 && game.crabs == 1 );
    CHECK( std::none_of( game.things.begin(), game.things.end(), [&]( const Thing& t ) { return t.kind == Kind::Crab && t.at < game.way + 5000; } ) );
    pass( "R7: landing on a crab chases it away" );

    game = empty();
    clear( game );
    game.hearts = 1;
    for ( int i = 1; i <= 100; ++i ) {
        clear( game );
        put( game, Kind::Mango, 0, 300, 550 );
        game.step( NOTHING );
        CHECK( game.mangoes == i );
        game.step( NOTHING );
        CHECK( game.mangoes == i && game.hearts == std::min( 3, 1 + i / 25 ) );
    }
    pass( "R8: a mango counts once and 25 give a heart" );

    game = empty();
    game.hearts = 1;
    clear( game );
    put( game, Kind::Rock, 0, 300 );
    game.step( NOTHING );
    CHECK( game.over && ( game.events & Over ) );
    const uint32_t before = print_of( game );
    for ( const Press& press : { LEFT, RIGHT, JUMP, DUCK } ) game.step( press );
    CHECK( print_of( game ) == before && game.hearts == 0 );
    pass( "R9: without hearts nothing changes any more" );
}

void speed() {
    Game game = empty();
    int last = 0;
    for ( int i = 0; i < 20000; ++i ) {
        const int before = game.way;
        clear( game );
        game.step( { false, false, i % 70 == 0, i % 90 == 0 } );
        const int now = game.way - before;
        CHECK( now >= last && now >= 150 && now <= 290 );
        last = now;
    }
    CHECK( last == 290 && speed_at( 0 ) == 150 );
    pass( "R10: from 9 to 17.4 metres per second and never slower" );
}

void tracks() {
    constexpr int SEEDS = 200, FAR = 3000000;
    int all = 0;
    for ( uint32_t seed = 0; seed < SEEDS; ++seed ) {
        for ( int favourite = -1; favourite <= 1; ++favourite ) {
            const Runner runner{ favourite, false };
            Game game;
            game.start( seed );
            while ( game.way < FAR ) {
                game.step( runner.look( game ) );
                if ( game.events & Hurt ) std::printf( "seed %u lane %d at %d m\n", seed, favourite, game.metres() );
                CHECK( !( game.events & Hurt ) );
            }
        }

        // One runner that wants every mango.
        const Runner greedy{ 0, true };
        Game game;
        game.start( seed );
        std::set<std::pair<int, int>> seen;
        while ( game.way < FAR ) {
            for ( const Thing& t : game.things )
                if ( t.kind == Kind::Mango && t.at < FAR - 1000 ) seen.insert( { t.at, t.lane } );
            game.step( greedy.look( game ) );
            CHECK( !( game.events & Hurt ) );
        }
        if ( game.mangoes < int( seen.size() ) ) std::printf( "seed %u: %d of %d\n", seed, game.mangoes, int( seen.size() ) );
        CHECK( game.mangoes >= int( seen.size() ) && seen.size() > 100 );
        all += game.mangoes;
    }
    std::printf( "%d tracks of 3 km, %d mangoes on average\n", SEEDS, all / SEEDS );
    int slowest = 0;
    for ( uint32_t seed = 0; seed < 20; ++seed ) {
        Game game;
        game.start( seed );
        int finished = 0;
        while ( game.way < 2 * FINISH ) {
            game.step( Runner{}.look( game ) );
            if ( !( game.events & Finished ) ) continue;
            ++finished;
            CHECK( game.way >= FINISH && game.way < FINISH + 300 && !game.over );
            slowest = std::max( slowest, int( game.steps ) / STEPS_PER_SECOND );
        }
        CHECK( finished == 1 );
    }
    std::printf( "%d seconds to the lighthouse\n", slowest );
    pass( "R11: the lighthouse finishes the run once, and she may run on" );
    pass( "T1: every track can be run without losing a heart" );
    pass( "T3: every mango can be taken" );

    int most = 0;
    for ( uint32_t seed = 0; seed < SEEDS; ++seed ) {
        Game game;
        game.start( seed );
        std::vector<int32_t> rows;
        std::vector<Kind> kinds;
        std::set<std::pair<int, int>> known;
        const auto look = [&]( bool first ) {
            int count = 0;
            for ( const Thing& t : game.things ) {
                if ( t.kind == Kind::None ) continue;
                ++count;
                if ( !known.insert( { t.at, t.lane * 10000 + t.high } ).second ) continue;
                CHECK( first || t.at >= game.way + NEAREST_NEW );
                if ( t.kind != Kind::Mango ) rows.push_back( t.at ), kinds.push_back( t.kind );
            }
            most = std::max( most, count );
        };
        look( true );
        CHECK( kinds.size() > 4 && kinds[0] != kinds[1] );
        std::vector<std::pair<int32_t, Kind>> first;
        for ( size_t i = 0; i < rows.size(); ++i ) first.push_back( { rows[i], kinds[i] } );
        std::sort( first.begin(), first.end() );
        constexpr Kind LESSONS[]{ Kind::Crab, Kind::Rock, Kind::Log, Kind::Net };
        for ( int i = 0; i < 4; ++i ) CHECK( first[size_t( i )].second == LESSONS[i] && ( i == 0 || first[size_t( i )].first > first[size_t( i - 1 )].first ) );

        while ( game.way < FAR ) {
            game.hearts = 3;
            game.step( NOTHING );
            look( false );
        }
        std::sort( rows.begin(), rows.end() );
        rows.erase( std::unique( rows.begin(), rows.end() ), rows.end() );
        for ( size_t i = 1; i < rows.size(); ++i ) {
            int steps = 0;
            for ( int32_t way = rows[i - 1]; way < rows[i]; way += speed_at( way ) ) ++steps;
            CHECK( steps >= LEAST_GAP );
        }
    }
    std::printf( "At most %d things\n", most );
    CHECK( most < MOST_THINGS ); // Never full, so nothing was left out.
    pass( "T2: at least 64 steps between two rows" );
    pass( "T4: a run begins with a crab, a rock, a log and a net" );
    pass( "T5: at most 320 things, and nothing new nearby" );
}

} // namespace


int main() {
    same_run();
    lanes();
    jumping();
    ducking();
    hearts();
    speed();
    tracks();
    return 0;
}
