//
//  PocketOS Labs - HELLYARD - the rules of the fight, the arena and the computer
//

// Includes
#include "../../src/apps/hellyard/arena.h"
#include "../../src/apps/hellyard/rival.h"
#include "check.h"
#include "outcome.h"
#include <algorithm>
#include <cstring>
#include <random>
#include <vector>

using namespace hellyard;

namespace {

// An empty floor with whatever a test needs on it.
struct Ground {
    std::vector<Solid> solids{ { { -60000, -1000, -60000 }, { 60000, 0, 60000 }, Look::Floor } };
    std::vector<Spot> barrels;
    std::vector<Store> stores;
    std::vector<Pad> pads;
    Arena arena{};
    Fight fight;
    Hands hands[2];

    void open( Spot a = {}, Spot b = { 0, 0, 30000 } ) {
        arena = { solids.data(), int( solids.size() ), barrels.data(), int( barrels.size() ), stores.data(), int( stores.size() ), pads.data(), int( pads.size() ),
            { { a, 0 }, { b, 32768 }, { { -40000, 0, 0 }, 0 }, { { 40000, 0, 0 }, 0 } } };
        fight.start( arena, 3 );
        fight.fighters[0].safe = fight.fighters[1].safe = 0;
        hands[0] = {}, hands[1] = {};
        hands[1].yaw = 32768;
    }
    void run( int steps ) { for ( int i = 0; i < steps; ++i ) fight.step( arena, hands ); }
    Fighter& a() { return fight.fighters[0]; }
    Fighter& b() { return fight.fighters[1]; }
    int count( What what ) const { return int( std::count_if( fight.events.begin(), fight.events.begin() + fight.event_count, [&]( const Event& e ) { return e.what == what; } ) ); }
};

bool in_wall( const Arena& arena, const Fighter& f ) {
    for ( int i = 0; i < arena.solid_count; ++i ) {
        const Solid& s = arena.solids[i];
        if ( f.at.x + BODY > s.low.x && f.at.x - BODY < s.high.x && f.at.z + BODY > s.low.z && f.at.z - BODY < s.high.z && f.at.y + TALL > s.low.y && f.at.y < s.high.y ) return true;
    }
    return false;
}

Hands wild( std::mt19937& dice, Hands h ) {
    if ( dice() % 25 == 0 ) h.side = int8_t( dice() ), h.ahead = int8_t( dice() );
    if ( dice() % 15 == 0 ) h.yaw = uint16_t( dice() ), h.pitch = int16_t( dice() );
    if ( dice() % 60 == 0 ) h.weapon = uint8_t( dice() % 6 ); // Also weapons that do not exist.
    h.buttons = uint8_t( dice() & dice() );
    return h;
}

void fight_rules() {
    const Arena& arena = refinery();
    {
        // A long wild fight. outcome.h holds how it ends, for every compiler and processor.
        uint32_t ends[2];
        for ( uint32_t& end : ends ) {
            std::mt19937 dice( 77 );
            Fight fight;
            fight.start( arena, 42 );
            Hands hands[2];
            uint32_t sum = 0;
            for ( int i = 0; i < 40000; ++i ) {
                for ( Hands& h : hands ) h = wild( dice, h );
                const Fighter before[2]{ fight.fighters[0], fight.fighters[1] };
                fight.step( arena, hands );
                sum = sum * 31 + fight.sum();
                for ( int who = 0; who < 2; ++who ) {
                    const Fighter& f = fight.fighters[size_t( who )];
                    CHECK( !in_wall( arena, f ) );
                    CHECK( std::abs( f.at.x ) < ARENA_HALF && std::abs( f.at.z ) < ARENA_HALF && f.at.y >= 0 );
                    CHECK( f.health >= 0 && f.health <= FULL && f.armour >= 0 && f.armour <= FULL && f.dynamite >= 0 && f.dynamite <= MOST_DYNAMITE );
                    for ( int w = 1; w < WEAPONS; ++w ) CHECK( f.ammo[w] >= 0 && f.ammo[w] <= MOST_AMMO[w] );
                    if ( fight.rounds == 0 && fight.winner < 0 ) CHECK( f.points - before[who].points <= 1 && f.points >= before[who].points );
                }
                CHECK( fight.event_count <= MOST_EVENTS );
            }
            end = sum;
        }
        CHECK( ends[0] == ends[1] );
        if ( ends[0] != LONG_FIGHT ) std::printf( "The long fight ends with 0x%08xu\n", ends[0] );
        CHECK( ends[0] == LONG_FIGHT );
    }
    pass( "R1: a long wild fight ends the same on every device" );

    {
        Ground g;
        for ( const auto& way : { std::make_pair( 100, 0 ), std::make_pair( 0, 100 ), std::make_pair( 100, 100 ), std::make_pair( -100, 100 ), std::make_pair( -128, -128 ), std::make_pair( 30, -100 ) } )
            for ( const uint16_t yaw : { 0, 5000, 20000, 41000 } ) {
                g.open( {}, { 0, 0, 50000 } );
                g.hands[0].side = int8_t( way.first ), g.hands[0].ahead = int8_t( way.second ), g.hands[0].yaw = yaw;
                g.run( 60 );
                const Spot from = g.a().at;
                g.run( 60 );
                const int32_t far = distance( from, g.a().at );
                CHECK( far <= WALK * 60 && far > WALK * 60 * 95 / 100 );
            }
    }
    {
        // Running into each other, or thrown on top of each other: never inside each other for long.
        Ground g;
        g.open( {}, { 0, 0, 3000 } );
        g.hands[0].ahead = g.hands[1].ahead = 100;
        g.run( 120 );
        CHECK( std::abs( g.a().at.z - g.b().at.z ) >= APART - WALK * 2 );
        g.hands[0].ahead = g.hands[1].ahead = 0;
        g.b().at = g.a().at;
        g.run( 10 );
        CHECK( std::max( std::abs( g.a().at.x - g.b().at.x ), std::abs( g.a().at.z - g.b().at.z ) ) >= APART - 2 );
    }
    pass( "R2: equally fast in every direction, and never inside a wall" );

    for ( const int high : { 300, 450, 500, 1000, 1500 } ) {
        for ( const bool jumps : { false, true } ) {
            Ground g;
            g.solids.push_back( { { -3000, 0, 4000 }, { 3000, high, 50000 }, Look::Crate } );
            g.open( {}, { 40000, 0, 0 } );
            g.hands[0].ahead = 100;
            for ( int i = 0; i < 200; ++i ) g.hands[0].buttons = jumps && i % 2 ? Jump : 0, g.run( 1 );
            const bool up = g.a().at.z > 5000 && g.a().at.y >= high;
            if ( up != ( jumps ? high <= 1000 : high <= 450 ) ) std::printf( "%d high, %s: %d %d\n", high, jumps ? "jumping" : "on foot", g.a().at.y, g.a().at.z );
            CHECK( up == ( jumps ? high <= 1000 : high <= 450 ) );
        }
    }
    pass( "R3: steps of 450 on foot, crates of 1000 with a jump, 1500 never" );

    {
        Ground g;
        g.open( {}, { 0, 0, 10000 } );
        g.b().armour = 50;
        g.hands[0].weapon = Bolt, g.hands[0].pitch = -500;
        g.run( 16 );
        g.hands[0].buttons = Fire;
        g.run( 1 );
        CHECK( g.b().armour == 13 && g.b().health == 100 - 38 );
        g.run( 100 );
        CHECK( g.b().out && g.a().points == 1 );
        g.run( 60 );
        CHECK( g.a().points == 1 );
    }
    pass( "R4: armour takes half, and being out gives one point once" );

    {
        Ground g;
        g.open();
        g.a().ammo[Rocket] = 9;
        g.hands[0].weapon = Rocket, g.hands[0].pitch = -16000, g.hands[0].buttons = Fire;
        int first = 0;
        for ( int i = 0; i < 400 && !g.a().out; ++i ) {
            g.run( 1 );
            if ( !first && g.a().health < FULL ) first = FULL - g.a().health;
        }
        CHECK( g.a().out && g.b().points == 1 && g.a().points == 0 );
        CHECK( first >= 45 && first <= BLAST_POWER / 2 );
    }
    pass( "R5: blowing yourself up gives the other one the point, at half the harm" );

    {
        Ground g;
        g.open( {}, { 0, 0, 10000 } );
        g.b().health = 1;
        g.hands[0].weapon = Bolt, g.hands[0].pitch = -500;
        g.run( 16 );
        g.hands[0].buttons = Fire;
        g.run( 1 );
        CHECK( g.b().out == OUT_STEPS );
        g.hands[0].buttons = 0;
        g.run( OUT_STEPS - 1 );
        CHECK( g.b().out == 1 );
        g.run( 1 );
        CHECK( !g.b().out && g.b().health == FULL && std::abs( g.b().at.x ) == 40000 && g.b().safe == SAFE_STEPS );
        // Right in front of him, and nothing happens for a second.
        g.a().at = { g.b().at.x, 0, g.b().at.z - 2000 };
        g.hands[0].weapon = Hailstorm, g.hands[0].buttons = Fire;
        g.run( SAFE_STEPS - 1 );
        CHECK( g.b().health == FULL );
        g.run( 60 );
        CHECK( g.b().health < FULL || g.b().out );
        for ( int start = 0; start < STARTS; ++start ) {
            // In the real arena: the furthest start.
            Fight f;
            f.start( arena, 1 );
            f.fighters[0].at = arena.starts[start].at;
            f.fighters[1].out = 1;
            const Hands none[2]{};
            f.step( arena, none );
            for ( const Start& s : arena.starts ) CHECK( distance( s.at, f.fighters[0].at ) <= distance( f.fighters[1].at, f.fighters[0].at ) );
        }
    }
    pass( "R6: back after 120 steps, far away, and safe for a second" );

    {
        Ground g;
        g.open( {}, { 0, 0, 10000 } );
        for ( Fighter& f : g.fight.fighters ) f.health = 10;
        for ( Hands& h : g.hands ) h.weapon = Bolt, h.pitch = -500;
        g.run( 16 );
        for ( Hands& h : g.hands ) h.buttons = Fire;
        g.run( 1 );
        CHECK( g.a().out && g.b().out && g.a().points == 1 && g.b().points == 1 );
    }
    pass( "R7: two hits in the same step both count" );

    {
        Ground g;
        g.open( {}, { 0, 0, 10000 } );
        g.a().points = 9, g.b().health = 1;
        g.hands[0].weapon = Bolt, g.hands[0].pitch = -500;
        g.run( 16 );
        g.hands[0].buttons = Fire;
        g.run( 1 );
        CHECK( g.fight.winner == 0 && g.count( What::Won ) == 1 && g.a().points == POINTS_TO_WIN );
        g.run( 500 );
        CHECK( g.a().points == POINTS_TO_WIN && g.b().points == 0 && g.fight.winner == 0 );
        g.hands[0].buttons = Again;
        g.run( 5 );
        CHECK( g.fight.winner == 0 );
        g.hands[0].buttons = 0, g.hands[1].buttons = Again;
        g.run( 1 );
        CHECK( g.fight.winner == -1 && !g.a().points && g.fight.rounds == 1 && g.count( What::Started ) == 1 );
    }
    pass( "R8: ten points win, and a new fight needs both" );

    {
        Ground g;
        for ( int i = 0; i < 6; ++i ) g.stores.push_back( { { 0, 0, 0 }, Supply( i ) } );
        g.open();
        g.run( 1 );
        CHECK( g.a().armour == 50 && g.a().ammo[Rattler] == 160 && g.a().ammo[Rocket] == 10 && g.a().ammo[Bolt] == 6 && g.a().dynamite == 4 && g.count( What::Took ) == 5 );
        CHECK( !g.fight.stores[0] ); // Healthy: the plaster stays.
        g.run( SUPPLY_STEPS );
        CHECK( g.a().armour == 50 );
        g.run( 1 );
        CHECK( g.a().armour == 100 && g.a().ammo[Rattler] == 200 && g.a().dynamite == MOST_DYNAMITE );
        g.run( SUPPLY_STEPS * 5 );
        CHECK( g.a().armour == FULL && g.a().ammo[Rattler] == 200 && g.a().ammo[Rocket] == 20 && g.a().ammo[Bolt] == 10 );
        g.a().health = 80;
        g.run( 1 );
        CHECK( g.a().health == FULL );
    }
    pass( "R9: supplies come back after 900 steps and never go over the maximum" );
}

void weapon_rules() {
    const auto harm_at = []( int metres ) {
        Ground g;
        g.open( {}, { 0, 0, metres * 1000 } );
        g.hands[0].pitch = int16_t( angle_to( -600, metres * 1000 ) );
        g.hands[0].buttons = Fire;
        g.run( 1 );
        return FULL - g.b().health;
    };
    CHECK( harm_at( 2 ) >= 80 && harm_at( 25 ) <= 36 && harm_at( 2 ) > harm_at( 9 ) );
    {
        Ground g;
        g.open();
        g.hands[0].buttons = Fire;
        int shots = 0;
        for ( int i = 0; i < 3000; ++i ) g.run( 1 ), shots += g.count( What::Shot );
        CHECK( shots == ( 3000 + 51 ) / 52 );
    }
    pass( "W1: the shotgun is deadly up close, weak far away and never empty" );

    {
        Ground g;
        g.open();
        g.hands[0].weapon = Rattler;
        g.run( 16 );
        g.hands[0].buttons = Fire;
        int shots = 0;
        for ( int i = 0; i < 60; ++i ) g.run( 1 ), shots += g.count( What::Shot );
        CHECK( shots == 15 );
        for ( int i = 0; i < 1000; ++i ) g.run( 1 ), shots += g.count( What::Shot );
        CHECK( shots == 100 && !g.a().ammo[Rattler] );
    }
    pass( "W2: 15 bullets per second until they are gone" );

    {
        int last = 1000;
        for ( int beside = 500; beside <= 5500; beside += 250 ) {
            // Against a wall behind him, ever further to the side.
            Ground g;
            g.solids.push_back( { { -20000, 0, 10000 }, { 20000, 5000, 11000 }, Look::Wall } );
            g.open( {}, { beside + 400, 0, 9500 } );
            g.hands[0].weapon = Rocket, g.hands[0].pitch = -400;
            g.run( 16 );
            g.hands[0].buttons = Fire;
            g.run( 1 );
            g.hands[0].buttons = 0;
            g.run( 40 );
            const int harm = g.b().out ? 100 : FULL - g.b().health;
            CHECK( harm <= last );
            if ( beside <= 1000 ) CHECK( harm > 60 );
            if ( beside >= BLAST ) CHECK( harm == 0 );
            last = harm;
        }
    }
    pass( "W3: a rocket does less with the distance and nothing at 4500 mm" );

    {
        Ground g;
        g.barrels = { { 0, 0, 7000 } };
        g.solids.push_back( { { -5000, 0, 14000 }, { 5000, 5000, 15000 }, Look::Wall } );
        g.open( {}, { 0, 0, 12500 } );
        g.hands[0].weapon = Bolt, g.hands[0].pitch = -900;
        g.run( 16 );
        g.hands[0].buttons = Fire;
        g.run( 1 );
        CHECK( g.b().health == 25 && g.fight.barrels[0].health <= 0 );
        for ( int i = 0; i < g.fight.event_count; ++i )
            if ( g.fight.events[size_t( i )].what == What::Trail ) CHECK( std::abs( g.fight.events[size_t( i )].to.z - 14000 ) < 60 );
        g.open( {}, { 0, 0, 17000 } );
        g.hands[0].weapon = Bolt;
        g.run( 16 );
        g.hands[0].buttons = Fire;
        g.run( 1 );
        CHECK( g.b().health == FULL );
    }
    pass( "W4: the rail gun goes through everything but a wall" );

    {
        Ground g;
        g.open();
        g.hands[0].buttons = Throw;
        int bang = 0, bounced = 0;
        for ( int i = 1; i <= 120; ++i ) {
            g.run( 1 );
            for ( const Flying& one : g.fight.flying ) if ( one.kind == Flies::Stick ) bounced += one.speed.y > 0 && i > 30;
            if ( g.count( What::Blast ) ) bang = i;
        }
        CHECK( bang == FUSE && bounced && g.a().dynamite == 1 ); // Holding the button throws once.
    }
    pass( "W5: dynamite bounces and goes off after 90 steps" );

    for ( const int thick : { 300, 1000 } ) {
        Ground g;
        g.solids.push_back( { { -5000, 0, 8000 }, { 5000, 3000, 8000 + thick }, Look::Wall } );
        g.open( {}, { 0, 0, 8000 + thick + BODY + 50 } );
        g.a().ammo[Rocket] = 9;
        g.hands[0].weapon = Rocket, g.hands[0].buttons = Fire;
        g.run( 300 );
        CHECK( g.b().health == FULL );
    }
    pass( "W6: a wall protects completely" );

    {
        Ground g;
        g.barrels = { { 0, 0, 9000 }, { 0, 0, 11000 }, { 0, 0, 13000 }, { 0, 0, 25000 } };
        g.open( {}, { 30000, 0, 0 } );
        g.hands[0].weapon = Rattler, g.hands[0].pitch = -1300;
        int at[3]{};
        for ( int i = 1; i < 90; ++i ) {
            g.hands[0].buttons = i > 16 && !at[0] ? Fire : 0;
            g.run( 1 );
            for ( int k = 0; k < 3; ++k ) if ( !at[k] && g.fight.barrels[size_t( k )].gone ) at[k] = i;
        }
        CHECK( at[0] && at[1] > at[0] && at[2] > at[1] && !g.fight.barrels[3].gone );
        g.run( BARREL_STEPS );
        CHECK( !g.fight.barrels[0].gone );
    }
    pass( "W7: barrels set each other off, one after the other" );

    {
        Ground g;
        g.open();
        g.a().ammo[Rocket] = 9;
        g.hands[0].weapon = Rocket, g.hands[0].pitch = -16000;
        g.run( 16 );
        g.hands[0].buttons = Fire;
        int32_t high = 0;
        for ( int i = 0; i < 40; ++i ) g.run( 1 ), high = std::max( high, g.a().at.y );
        CHECK( high > 500 );
    }
    pass( "W8: an explosion throws you away from it" );
}

void arena_rules( const Arena& arena, int number ) {
    const auto turned = []( Spot s ) { return Spot{ -s.x, s.y, -s.z }; };
    const auto same = []( Spot a, Spot b ) { return a.x == b.x && a.y == b.y && a.z == b.z; };
    for ( int i = 0; i < arena.solid_count; ++i ) {
        const Spot low = turned( arena.solids[i].high ), high = turned( arena.solids[i].low );
        CHECK( std::any_of( arena.solids, arena.solids + arena.solid_count, [&]( const Solid& s ) { return same( s.low, { low.x, arena.solids[i].low.y, low.z } ) && same( s.high, { high.x, arena.solids[i].high.y, high.z } ); } ) );
    }
    for ( int i = 0; i < arena.barrel_count; ++i ) CHECK( std::any_of( arena.barrels, arena.barrels + arena.barrel_count, [&]( const Spot& s ) { return same( s, turned( arena.barrels[i] ) ); } ) );
    for ( int i = 0; i < arena.store_count; ++i ) CHECK( std::any_of( arena.stores, arena.stores + arena.store_count, [&]( const Store& s ) { return same( s.at, turned( arena.stores[i].at ) ) && s.kind == arena.stores[i].kind; } ) );
    for ( int i = 0; i < arena.pad_count; ++i ) CHECK( std::any_of( arena.pads, arena.pads + arena.pad_count, [&]( const Pad& s ) { return same( s.at, turned( arena.pads[i].at ) ) && s.up == arena.pads[i].up; } ) );
    for ( const Start& start : arena.starts ) CHECK( std::any_of( arena.starts, arena.starts + STARTS, [&]( const Start& s ) { return same( s.at, turned( start.at ) ) && uint16_t( s.yaw + 32768 ) == start.yaw; } ) );
    CHECK( arena.barrel_count <= MOST_BARRELS && arena.store_count <= MOST_STORES );
    pass( "A1: turned half around the arena is itself" );

    const Ways ways( arena );
    std::vector<Spot> goals;
    for ( const Start& s : arena.starts ) goals.push_back( s.at );
    for ( int i = 0; i < arena.store_count; ++i ) goals.push_back( arena.stores[i].at );
    // And the upper floors.
    static const std::vector<Spot> UPPER[FIELDS]{ { { 0, 3000, 0 }, { -14000, 5200, -10000 } }, { { 0, 3000, 2000 }, { 12000, 3500, -1000 }, { 3000, 4000, 3000 } },
        { { 0, 4200, 3000 }, { 0, 5100, 7000 }, { 15000, 2600, -12000 } }, { { 13000, 3000, 0 }, { 13000, 3900, -5000 } }, { { 0, 3000, 0 }, { 0, 3900, 12000 }, { 13000, 4400, -14000 } } };
    goals.insert( goals.end(), UPPER[number].begin(), UPPER[number].end() );
    for ( const Spot& goal : goals ) {
        const int place = ways.nearest( goal );
        CHECK( distance( ways.places()[size_t( place )].at, goal ) < 1100 );
        const std::vector<int> far = ways.toward( place );
        for ( const Start& s : arena.starts ) {
            const int steps = far[size_t( ways.nearest( s.at ) )];
            if ( steps < 0 ) std::printf( "No way from %d %d to %d %d %d\n", s.at.x, s.at.z, goal.x, goal.y, goal.z );
            CHECK( steps >= 0 );
        }
    }
    pass( "A2: every start, every supply and the upper floors can be reached" );

    for ( int i = 0; i < STARTS; ++i )
        for ( int k = 0; k < STARTS; ++k ) {
            if ( i == k ) continue;
            const Spot a = arena.starts[i].at, b = arena.starts[k].at;
            for ( const int high : { 200, 1000, 1700 } ) {
                if ( first_solid( arena, { a.x, EYES, a.z }, { b.x, high, b.z } ) == CLEAR ) std::printf( "Start %d sees start %d\n", i, k );
                CHECK( first_solid( arena, { a.x, EYES, a.z }, { b.x, high, b.z } ) != CLEAR );
            }
        }
    pass( "A3: no start sees another start" );
}

// Two computers against each other; returns the points of number 0 and 1.
std::pair<int, int> duel( const Arena& arena, const Ways& ways, Skill one, Skill two, uint32_t seed, int rounds ) {
    std::pair<int, int> points;
    for ( int round = 0; round < rounds; ++round ) {
        Fight fight;
        fight.start( arena, seed + uint32_t( round ) );
        Rival rival[2];
        rival[0].start( arena, ways, 0, one, seed * 3 + uint32_t( round ) ), rival[1].start( arena, ways, 1, two, seed * 5 + uint32_t( round ) );
        int still[2]{}, longest = 0;
        Spot last[2]{};
        for ( int i = 0; i < 36000 && fight.winner < 0; ++i ) {
            const Hands hands[2]{ rival[0].think( fight ), rival[1].think( fight ) };
            fight.step( arena, hands );
            for ( int who = 0; who < 2; ++who ) {
                const Fighter& f = fight.fighters[size_t( who )];
                still[who] = f.out || distance( last[who], f.at ) > 1500 ? 0 : still[who] + 1;
                if ( !still[who] ) last[who] = f.at;
                longest = std::max( longest, still[who] );
            }
        }
        if ( longest >= 600 ) std::printf( "Stood still for %d steps in round %d\n", longest, round );
        CHECK( longest < 600 );
        points.first += fight.fighters[0].points, points.second += fight.fighters[1].points;
        std::printf( "     Round %d: %d-%d after %u seconds\n", round, fight.fighters[0].points, fight.fighters[1].points, fight.steps / 60 );
    }
    return points;
}

// Alone it walks the whole arena.
void walk_around( const Arena& arena, const Ways& ways ) {
    Fight fight;
    fight.start( arena, 5 );
    Rival rival;
    rival.start( arena, ways, 1, SKILLS[1], 4 );
    std::vector<bool> been( 64 );
    bool high = false;
    for ( int i = 0; i < 60 * 240; ++i ) {
        fight.fighters[0].out = 100;
        const Hands hands[2]{ {}, rival.think( fight ) };
        fight.step( arena, hands );
        const Spot at = fight.fighters[1].at;
        been[size_t( ( at.x + ARENA_HALF ) * 4 / ( 2 * ARENA_HALF ) * 4 + ( at.z + ARENA_HALF ) * 4 / ( 2 * ARENA_HALF ) )] = true;
        high = high || at.y >= 2900;
    }
    std::printf( "     It walked through %d of 16 parts%s\n", int( std::count( been.begin(), been.end(), true ) ), high ? ", also high" : "" );
    CHECK( std::count( been.begin(), been.end(), true ) >= 13 && high );
}

// The same promises for every field.
void field_rules( int number ) {
    const Arena& arena = field( number );
    CHECK( arena.field == number && &field( FIELDS ) == &refinery() && &field( -1 ) == &refinery() );
    arena_rules( arena, number );

    // Nothing stands in something else, or on nothing.
    const auto stands = [&]( Spot at, int half, int high, const char* what ) {
        bool on = false;
        for ( int i = 0; i < arena.solid_count; ++i ) {
            const Solid& s = arena.solids[i];
            const bool in = at.x + half > s.low.x && at.x - half < s.high.x && at.z + half > s.low.z && at.z - half < s.high.z && at.y + high > s.low.y && at.y < s.high.y;
            if ( in ) std::printf( "%s at %d %d %d stands in solid %d\n", what, at.x, at.y, at.z, i );
            CHECK( !in );
            on = on || ( at.x > s.low.x && at.x < s.high.x && at.z > s.low.z && at.z < s.high.z && at.y == s.high.y );
        }
        if ( !on ) std::printf( "%s at %d %d %d floats\n", what, at.x, at.y, at.z );
        CHECK( on );
    };
    for ( int i = 0; i < arena.barrel_count; ++i ) stands( arena.barrels[i], 320, 1000, "A barrel" );
    for ( int i = 0; i < arena.store_count; ++i ) stands( arena.stores[i].at, 300, 1200, "A supply" );
    for ( int i = 0; i < arena.pad_count; ++i ) stands( arena.pads[i].at, 400, 400, "A pad" ); // Its rim may lie under something.
    for ( const Start& s : arena.starts ) stands( s.at, BODY, TALL, "A start" );
    const auto apart = []( Spot a, Spot b, int least ) { return std::abs( a.x - b.x ) >= least || std::abs( a.z - b.z ) >= least || a.y != b.y; };
    for ( int i = 0; i < arena.barrel_count; ++i ) {
        for ( int k = 0; k < i; ++k ) CHECK( apart( arena.barrels[i], arena.barrels[k], 640 ) );
        for ( int k = 0; k < arena.store_count; ++k ) CHECK( apart( arena.barrels[i], arena.stores[k].at, 720 ) );
    }
    pass( "A4: nothing stands in something else, and nothing floats" );

    const Ways ways( arena );
    CHECK( ways.places().size() > 1000 );
    if ( number ) {
        std::mt19937 dice( 78 );
        Fight fight;
        fight.start( arena, 42 );
        Hands hands[2];
        for ( int i = 0; i < 12000; ++i ) {
            for ( Hands& h : hands ) h = wild( dice, h );
            fight.step( arena, hands );
            for ( const Fighter& f : fight.fighters ) CHECK( !in_wall( arena, f ) && std::abs( f.at.x ) < ARENA_HALF && std::abs( f.at.z ) < ARENA_HALF && f.at.y >= ground_under( arena, f.at.x, f.at.z ) );
        }
        pass( "R2: never inside a wall, in every field" );
        const auto even = duel( arena, ways, SKILLS[1], SKILLS[1], 21, 2 );
        CHECK( even.first > 0 && even.second > 0 );
        walk_around( arena, ways );
        pass( "C2: it finds its way in every field" );
    }
}

void rival_rules() {
    const Arena& arena = refinery();
    const Ways ways( arena );
    {
        // Two fights that differ only behind a wall look the same to it.
        Fight fight;
        fight.start( arena, 5 );
        Rival one, two;
        one.start( arena, ways, 1, SKILLS[2], 8 ), two.start( arena, ways, 1, SKILLS[2], 8 );
        Fight other = fight;
        other.fighters[0].health = 10, other.fighters[0].at.x -= 900, other.fighters[0].weapon = Rattler, other.stores[2] = 500;
        for ( int i = 0; i < 60; ++i ) {
            CHECK( !one.sees() && !two.sees() );
            const Hands a = one.think( fight ), b = two.think( other );
            CHECK( a == b );
            Hands both[2]{ {}, a };
            fight.step( arena, both ), other.step( arena, both );
        }
    }
    pass( "C1: what it cannot see does not change what it does" );
    const auto even = duel( arena, ways, SKILLS[1], SKILLS[1], 21, 3 );
    CHECK( even.first > 0 && even.second > 0 );
    walk_around( arena, ways );
    pass( "C2: it finds its way and never stands still for long" );
    const Skill simple{ 25, 800, 1400, 30, 100, 10 };
    const auto easy = duel( arena, ways, SKILLS[0], simple, 31, 4 ), hard = duel( arena, ways, SKILLS[2], simple, 41, 4 );
    CHECK( easy.first < easy.second && hard.first > hard.second );
    pass( "C3: on easy it loses from a simple player, on brutal it wins" );
}

} // namespace


// rules_test 0 to 4: one field. Without a number: everything else.
int main( int count, char** given ) {
    if ( count == 2 ) {
        field_rules( std::atoi( given[1] ) );
        return 0;
    }
    fight_rules();
    weapon_rules();
    rival_rules();
    return 0;
}
