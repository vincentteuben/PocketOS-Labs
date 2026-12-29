//
//  PocketOS Labs - YUANA 3D - tests of the rules W1..W9, L1 and L2
//

// Includes
#include "check.h"
#include "walker.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace yuana3d;

namespace {

// A small level: every row has the same ground, the things lie in the middle.
struct Small {
    std::string ground, things, empty;
    Level level{ "test", "", 0, 7, 0, 0, 0, {}, {}, {}, 0, 0 };
    Walk walk;
    Small( const char* g, const char* t, int needed = 0 ) : ground( g ), things( t ), empty( ground.size(), ' ' ) {
        CHECK( ground.size() == things.size() );
        level.columns = int( ground.size() );
        level.needed = needed;
        for ( int i = 0; i < 7; ++i ) level.ground[i] = ground.c_str(), level.things[i] = i == 3 ? things.c_str() : empty.c_str();
    }
    Walk& load() { CHECK( walk.load( level ) ); return walk; }
};

void run( Walk& walk, Hold hold, int steps ) {
    for ( int i = 0; i < steps; ++i ) walk.step( hold ), hold.jump = false;
}

uint32_t wild( uint32_t seed ) {
    uint32_t sum = 2166136261u, noise = seed;
    for ( const Level& level : LEVELS ) {
        Walk walk;
        CHECK( walk.load( level ) );
        Hold hold;
        for ( int i = 0; i < 20000; ++i ) {
            noise = noise * 1664525u + 1013904223u;
            const uint32_t n = noise >> 16;
            if ( n % 23 == 0 ) hold.x = int( n / 23 % 201 ) - 100, hold.z = int( noise % 201 ) - 100;
            hold.jump = n % 31 == 0;
            walk.step( hold );
            for ( const int v : { walk.at.x, walk.at.y, walk.at.z, walk.vx, walk.vz, walk.hearts, walk.mangoes } ) sum = ( sum ^ uint32_t( v ) ) * 16777619u;
            // Whatever the hands do, she stays on the map and above the water's bottom.
            CHECK( walk.at.x >= 0 && walk.at.z >= 0 && walk.at.x <= level.columns * CELL && walk.at.z <= level.rows * CELL && walk.at.y > -1500 && walk.at.y < 20000 );
            if ( walk.over || walk.ready ) CHECK( walk.load( level ) );
        }
    }
    return sum;
}

void same() {
    CHECK( wild( 3 ) == wild( 3 ) && wild( 3 ) != wild( 4 ) );
#include "walk_outcome.h"
    std::printf( "Walk outcome %u\n", wild( 3 ) );
    CHECK( wild( 3 ) == WALK_OUTCOME );
    pass( "W1: the same level and hands give the same walk" );
}

void ways() {
    int least = 1000000, most = 0;
    for ( const auto way : { Hold{ 100, 0 }, Hold{ -100, 0 }, Hold{ 0, 100 }, Hold{ 0, -100 }, Hold{ 100, 100 }, Hold{ -100, 100 }, Hold{ 100, -100 }, Hold{ 60, 80 } } ) {
        Small small( "0000000", "   Y   " );
        Walk& walk = small.load();
        const Point from = walk.at;
        run( walk, way, 40 );
        const int far = root( int64_t( walk.at.x - from.x ) * ( walk.at.x - from.x ) + int64_t( walk.at.z - from.z ) * ( walk.at.z - from.z ) );
        least = std::min( least, far ), most = std::max( most, far );
        CHECK( ( walk.at.x - from.x ) * way.x >= 0 && ( walk.at.z - from.z ) * way.z >= 0 );
        CHECK( root( int64_t( walk.vx ) * walk.vx + int64_t( walk.vz ) * walk.vz ) <= WALK_SPEED );
        run( walk, {}, 15 );
        CHECK( !walk.vx && !walk.vz );
    }
    CHECK( least > 4000 && most <= 4800 && most - least < 200 );
    pass( "W2: equally fast in every direction" );
}

void walls() {
    for ( int high = 1; high <= 5; ++high )
        for ( const bool jump : { false, true } ) {
            const std::string ground = std::string( "0000" ) + std::string( 4, char( '0' + high ) );
            Small small( ground.c_str(), "Y       " );
            Walk& walk = small.load();
            run( walk, { 100, 0 }, 40 );
            for ( int i = 0; i < 4; ++i ) run( walk, { 100, 0, jump }, 60 );
            CHECK( ( walk.at.y == high * HEIGHT ) == ( high == 1 || ( jump && high <= 3 ) ) );
        }
    pass( "W3: a small step up is walked, 1500 mm is jumped, more is a wall" );
}

void water() {
    Small small( "0000~~~~", "Y  C    " );
    Walk& walk = small.load();
    const Point first = walk.start;
    run( walk, { 100, 0 }, 30 );
    CHECK( walk.start.x == first.x );
    uint32_t events = 0;
    for ( int i = 0; i < 200 && walk.hearts == MAX_HEARTS; ++i ) walk.step( { 100, 0 } ), events |= walk.events;
    CHECK( ( events & Splashed ) && ( events & Hurt ) && ( events & NewParasol ) );
    CHECK( walk.hearts == MAX_HEARTS - 1 && walk.at.x == 3 * CELL + CELL / 2 && walk.at.y == 0 && walk.ground );
    // Also while nothing can hurt her: water never lets her go on.
    for ( int i = 0; i < 400 && !walk.over; ++i ) walk.step( { 100, 0 } );
    CHECK( walk.over && walk.hearts == 0 );
    pass( "W4: water costs a heart and brings her back to the parasol" );
}

void crabs() {
    Small small( "00000000", "Y   k   " );
    Walk& walk = small.load();
    int hurts = 0, last = -1000;
    for ( int i = 0; i < 700 && !walk.over; ++i ) {
        walk.at.x = walk.items[0].at.x;
        walk.step( {} );
        if ( !( walk.events & Hurt ) ) continue;
        CHECK( i - last >= SAFE_STEPS );
        last = i, ++hurts;
    }
    CHECK( hurts == MAX_HEARTS && walk.over );

    walk = small.load();
    walk.at = { walk.items[0].at.x, 1500, walk.items[0].at.z };
    walk.ground = false;
    uint32_t events = 0;
    for ( int i = 0; i < 40 && walk.items[0].kind; ++i ) walk.at.x = walk.items[0].at.x, walk.step( {} ), events |= walk.events;
    CHECK( ( events & Stomped ) && !( events & Hurt ) && walk.rise == BOUNCE_SPEED && walk.hearts == MAX_HEARTS );
    pass( "W5: a crab costs a heart, landing on it chases it away" );
}

void slides() {
    Walk walk;
    for ( int side : { -1, 0, 1 } ) {
        CHECK( walk.load( LEVELS[1] ) );
        walk.at = walk.slide_at( 0, 0 );
        walk.step( {} );
        CHECK( walk.slide >= 0 && ( walk.events & SlideOn ) );
        int fastest = 0, slowest = 1000, last = 0, hops = 0;
        for ( int i = 0; i < 2000 && walk.slide >= 0; ++i ) {
            // Pushing hard to a side and hopping all the time does not throw her off.
            int x = 0, z = 0;
            walk.slide_at( walk.slide, 0, &x, &z );
            walk.step( { z * side / 10, -x * side / 10, i % 40 == 5 } );
            hops += ( walk.events & Jumped ) != 0;
            CHECK( walk.hearts == MAX_HEARTS && std::abs( walk.side ) <= 600 );
            if ( side ) CHECK( walk.side * side >= 0 );
            fastest = std::max( fastest, walk.speed ), slowest = std::min( slowest, walk.speed ), last = walk.speed;
        }
        CHECK( slowest < WALK_SPEED && fastest > 2 * WALK_SPEED && fastest <= SLIDE_SPEED && last > 2 * WALK_SPEED && hops > 2 );
        CHECK( ( walk.events & SlideOff ) && walk.in_air() && root( int64_t( walk.vx ) * walk.vx + int64_t( walk.vz ) * walk.vz ) > last - 5 );
    }
    pass( "W6: the slide gets faster, steers, and never drops her" );
}

void lianas() {
    Small small( "22~~~~~222", "Y   L     " );
    // Too far for a jump alone.
    Walk& walk = small.load();
    walk.items[0].kind = 0;
    run( walk, { 100, 0 }, 22 );
    for ( int i = 0; i < 80; ++i ) walk.step( { 100, 0, i == 0 } );
    CHECK( walk.hearts < MAX_HEARTS );
    // She hangs as long as she likes, and the hands make the swing wider.
    small.load();
    walk.at = { walk.items[0].at.x - 300, ROPE_END - HAND, walk.items[0].at.z };
    walk.ground = false;
    walk.step( {} );
    CHECK( walk.liana == 0 && ( walk.events & Grabbed ) );
    int calm = 0, wide = 0;
    for ( int i = 0; i < 400; ++i ) walk.step( {} ), calm = std::max( calm, std::abs( walk.swing_x ) );
    for ( int i = 0; i < 900; ++i ) walk.step( { walk.vx >= 0 ? 100 : -100, 0 } ), wide = std::max( wide, std::abs( walk.swing_x ) );
    CHECK( walk.liana == 0 );
    CHECK( calm < 900 && wide > 2500 && wide <= WIDEST_SWING + 200 );
    while ( walk.vx < 60 ) walk.step( { 100, 0 } );
    const int speed = walk.vx;
    walk.step( { 100, 0, true } );
    CHECK( walk.liana < 0 && ( walk.events & LetGo ) && walk.vx >= speed && walk.rise > 0 );
    // In the air the stick never makes her faster than she already was.
    const int kept = walk.vx;
    for ( int i = 0; i < 20; ++i ) {
        walk.step( { 100, 0 } );
        CHECK( walk.vx <= std::max( kept, WALK_SPEED ) );
    }
    pass( "W7: a liana is grabbed, swings wider with the hands, and keeps her speed" );
}

void doors() {
    Small small( "0000000000", "Y m m   F ", 2 );
    Walk& walk = small.load();
    int took = 0, opened = 0;
    for ( int i = 0; i < 80; ++i ) walk.step( { 100, 0 } ), took += ( walk.events & TookMango ) != 0, opened += ( walk.events & DoorOpen ) != 0;
    for ( int i = 0; i < 50; ++i ) walk.step( { -100, 0 } ), took += ( walk.events & TookMango ) != 0;
    CHECK( took == 2 && opened == 1 && walk.mangoes == 2 && walk.open() );
    pass( "W8: a mango counts once, and enough of them open the door" );

    for ( int i = 0; i < 400 && !walk.ready; ++i ) walk.step( { 100, 0 } );
    CHECK( walk.ready && ( walk.events & Ready ) );
    const uint32_t steps = walk.steps;
    walk.step( { 100, 0 } );
    CHECK( walk.steps == steps );
    Small shut( "0000000000", "Y m m   F ", 3 );
    Walk& other = shut.load();
    run( other, { 100, 0 }, 400 );
    CHECK( !other.ready && !other.over && !other.open() );
    pass( "W9: only the open lighthouse ends a level" );
}

void whole_levels() {
    for ( const Level& level : LEVELS ) {
        Walk walk;
        CHECK( walk.load( level ) );
        const int all = int( std::count_if( walk.items.begin(), walk.items.end(), []( const Item& i ) { return i.kind == 'm'; } ) );
        Walker walker;
        const bool found = walker.finish( walk );
        std::printf( "%s: %d of %d mangoes, %d needed, %d seconds\n", level.name, walk.mangoes, all, level.needed, int( walk.steps / STEPS_PER_SECOND ) );
        CHECK( found && walk.mangoes == all && all >= level.needed );
        // The same hands once more, from the start.
        Walk again;
        CHECK( again.load( level ) );
        for ( const Hold& hold : walker.hands ) again.step( hold );
        CHECK( again.ready && again.hearts == MAX_HEARTS && again.steps == walk.steps );
    }
    pass( "L1: every level can be finished with all its mangoes and hearts" );
}

void maps() {
    for ( const Level& level : LEVELS ) {
        int starts = 0, towers = 0;
        for ( int row = 0; row < level.rows; ++row ) {
            CHECK( int( std::strlen( level.ground[row] ) ) == level.columns && int( std::strlen( level.things[row] ) ) == level.columns );
            for ( int column = 0; column < level.columns; ++column ) {
                const char ground = level.ground[row][column], thing = level.things[row][column];
                CHECK( std::strchr( "~0123456789abcdef", ground ) && std::strchr( " YFCmkLpcdrbh", thing ) );
                if ( !row || !column || row == level.rows - 1 || column == level.columns - 1 ) CHECK( ground == '~' );
                if ( thing != ' ' && thing != 'L' ) CHECK( ground != '~' );
                starts += thing == 'Y', towers += thing == 'F';
            }
        }
        CHECK( starts == 1 && towers == 1 );
        CHECK( level.rows <= 18 && level.bends <= 8 && level.bends != 1 );
    }
    pass( "L2: every map is closed and its things stand on dry land" );
}

} // namespace


int main() {
    maps();
    ways();
    walls();
    water();
    crabs();
    slides();
    lianas();
    doors();
    whole_levels();
    same();
    return 0;
}
