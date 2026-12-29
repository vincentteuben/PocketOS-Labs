//
//  PocketOS Labs - HELLYARD - two devices with a bad line between them
//

// Includes
#include "../../src/apps/hellyard/arena.h"
#include "../../src/apps/hellyard/heroes.h"
#include "../../src/apps/hellyard/link.h"
#include "check.h"
#include <algorithm>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <vector>

using namespace hellyard;

namespace {

struct Line { int late = 0, wobble = 0, lost = 0, twice = 0, broken = 0; };

// Somebody who runs, jumps, turns and shoots at the other one.
struct Player {
    std::mt19937 dice;
    Hands hands;
    explicit Player( uint32_t seed ) : dice( seed ) {}
    Hands next( const Fight& fight, int me ) {
        const Fighter &own = fight.fighters[size_t( me )], &other = fight.fighters[size_t( 1 - me )];
        if ( dice() % 20 == 0 ) hands.side = int8_t( int( dice() % 201 ) - 100 ), hands.ahead = int8_t( int( dice() % 201 ) - 100 );
        if ( dice() % 90 == 0 ) hands.weapon = uint8_t( dice() % WEAPONS );
        if ( dice() % 6 == 0 ) hands.yaw = uint16_t( angle_to( other.at.x - own.at.x, other.at.z - own.at.z ) + int( dice() % 1200 ) - 600 ), hands.pitch = int16_t( int( dice() % 1500 ) - 1000 );
        hands.buttons = uint8_t( ( dice() % 3 ? Fire : 0 ) | ( dice() % 30 == 0 ? Jump : 0 ) | ( dice() % 100 == 0 ? Throw : 0 ) | Again );
        return hands;
    }
};

struct Pair {
    Link link[2];
    std::multimap<int, std::vector<uint8_t>> way[2]; // To number 0 and 1.
    Player player[2]{ Player( 11 ), Player( 22 ) };
    std::mt19937 dice{ 5 };
    int time = 0, waits[2]{}, worst = 0;
    std::vector<Event> seen[2];
    std::vector<int> when[2];
    std::map<uint32_t, uint32_t> sums[2];

    Pair() {
        link[0].open( refinery(), 0, 1234 );
        link[1].open( refinery(), 1, 0 );
    }

    void tick( const Line& line, bool cut = false ) {
        ++time;
        for ( int who = 0; who < 2; ++who ) {
            while ( !way[who].empty() && way[who].begin()->first <= time ) {
                const auto packet = way[who].begin()->second;
                way[who].erase( way[who].begin() );
                link[who].receive( packet.data(), packet.size() );
            }
            const bool was = link[who].state() == Link::State::Fighting;
            if ( !link[who].step( player[who].next( link[who].fight(), who ) ) && was ) ++waits[who];
            for ( const Event& e : link[who].fresh() ) seen[who].push_back( e ), when[who].push_back( time );
            uint8_t packet[MOST_PACKET];
            const size_t size = link[who].send( packet, sizeof( packet ) );
            CHECK( size <= MOST_PACKET );
            if ( !size || cut ) continue;
            for ( int copy = 0; copy < ( int( dice() % 100 ) < line.twice ? 2 : 1 ); ++copy ) {
                if ( int( dice() % 100 ) < line.lost ) continue;
                std::vector<uint8_t> bytes( packet, packet + size );
                if ( int( dice() % 100 ) < line.broken ) {
                    if ( dice() % 2 ) bytes[dice() % size] ^= uint8_t( 1 + dice() % 255 );
                    else bytes.resize( dice() % size );
                }
                way[1 - who].emplace( time + line.late + ( line.wobble ? int( dice() % uint32_t( line.wobble + 1 ) ) : 0 ), bytes );
            }
        }
    }
};

// Plays the sure part of both fights and compares everything.
void same_end( Pair& pair ) {
    // Without new hands to guess both arrive at the same step.
    const Line good{};
    for ( int i = 0; i < 400; ++i ) pair.tick( good );
    CHECK( pair.link[0].state() == Link::State::Fighting && pair.link[1].state() == Link::State::Fighting );
}

} // namespace


int main() {
    // The states compare their own sums every 32 steps, so a difference ends in Differs.
    static constexpr Line LINES[]{ { 0, 0, 0, 0, 0 }, { 5, 1, 5, 0, 0 }, { 9, 6, 20, 10, 0 }, { 3, 12, 40, 30, 0 }, { 6, 3, 5, 5, 0 } };
    for ( const Line& line : LINES ) {
        auto pair = std::make_unique<Pair>();
        for ( int i = 0; i < 6000; ++i ) pair->tick( line );
        same_end( *pair );
        CHECK( pair->link[0].sure() > 3000 );
        CHECK( pair->link[0].fight().fighters[0].points + pair->link[0].fight().fighters[1].points + pair->link[0].fight().rounds > 0 );
    }
    {   // And compared from the outside: the same hands, played once without any line.
        auto pair = std::make_unique<Pair>();
        const Line line{ 5, 2, 10, 10, 0 };
        for ( int i = 0; i < 4000; ++i ) pair->tick( line );
        // Then nobody presses anything: every guess is right, and both can be laid side by side.
        std::map<uint32_t, uint32_t> sums;
        int compared = 0;
        for ( int i = 0; i < 600; ++i ) {
            for ( int who = 0; who < 2; ++who ) {
                pair->player[who].dice.seed( 1 );
                pair->player[who].hands = {};
            }
            ++pair->time;
            for ( int who = 0; who < 2; ++who ) {
                Link& link = pair->link[who];
                for ( auto& packet : pair->way[who] ) link.receive( packet.second.data(), packet.second.size() );
                pair->way[who].clear();
                link.step( Hands{} );
                uint8_t packet[MOST_PACKET];
                const size_t size = link.send( packet, sizeof( packet ) );
                pair->way[1 - who].emplace( 0, std::vector<uint8_t>( packet, packet + size ) );
                if ( i < 200 ) continue;
                const uint32_t step = link.fight().steps, sum = link.fight().sum();
                const auto found = sums.emplace( step, sum );
                if ( found.second ) continue;
                CHECK( found.first->second == sum );
                ++compared;
            }
        }
        CHECK( compared > 300 );
    }
    pass( "N1: both devices end with the same fight, over five kinds of line" );

    {
        auto pair = std::make_unique<Pair>();
        for ( int i = 0; i < 300; ++i ) pair->tick( { 5, 0, 0, 0, 0 } );
        // Turn around: it has to be in the picture HAND_DELAY steps later.
        Hands hands;
        hands.yaw = 12345;
        int until = 0;
        while ( pair->link[0].fight().fighters[0].yaw != 12345 && until < 50 )
            if ( pair->link[0].step( hands ) ) ++until;
        CHECK( until == HAND_DELAY + 1 );
    }
    pass( "N2: your own hands work after two steps with an ocean in between" );

    {   // 150 ms there and back is 4 to 5 steps each way.
        auto pair = std::make_unique<Pair>();
        const Line ocean{ 4, 1, 5, 0, 0 };
        for ( int i = 0; i < 300; ++i ) pair->tick( ocean );
        pair->waits[0] = pair->waits[1] = 0;
        const uint32_t from = pair->link[0].fight().steps, again = pair->link[0].again();
        for ( int i = 0; i < 6000; ++i ) pair->tick( ocean );
        const uint32_t done = pair->link[0].fight().steps - from;
        std::printf( "     Over the ocean: %u of 6000 steps, %d and %d waits, %.1f steps again per step, trip %d\n", done, pair->waits[0], pair->waits[1],
            double( pair->link[0].again() - again ) / 6000, pair->link[0].trip() );
        CHECK( done > 5880 );
    }
    pass( "N3: over the ocean the fight runs at full speed" );

    {
        auto pair = std::make_unique<Pair>();
        for ( int i = 0; i < 300; ++i ) pair->tick( { 2, 0, 0, 0, 0 } );
        const uint32_t at = pair->link[0].fight().steps;
        for ( int i = 0; i < 200; ++i ) pair->tick( { 2, 0, 0, 0, 0 }, true );
        CHECK( pair->link[0].state() == Link::State::Fighting );
        CHECK( pair->link[0].fight().steps <= at + MOST_GUESSED + 5 );
        // It comes back when the line does.
        for ( int i = 0; i < 100; ++i ) pair->tick( { 2, 0, 0, 0, 0 } );
        CHECK( pair->link[0].fight().steps > at + MOST_GUESSED + 40 );
        for ( int i = 0; i < 320; ++i ) pair->tick( { 2, 0, 0, 0, 0 }, true );
        CHECK( pair->link[0].state() == Link::State::Lost && pair->link[1].state() == Link::State::Lost );
    }
    pass( "N4: silence makes the fight wait, and after five seconds the game knows" );

    {
        auto pair = std::make_unique<Pair>();
        for ( int i = 0; i < 6000; ++i ) pair->tick( { 3, 2, 3, 5, 30 } );
        same_end( *pair );
        // Pure noise, and a real packet with every length.
        std::mt19937 dice( 9 );
        uint8_t packet[MOST_PACKET + 100];
        for ( int i = 0; i < 200000; ++i ) {
            const size_t size = dice() % sizeof( packet );
            for ( size_t k = 0; k < size; ++k ) packet[k] = uint8_t( dice() );
            if ( i % 2 && size > 4 ) packet[0] = 'B', packet[1] = 'D', packet[2] = VERSION, packet[3] = 1;
            pair->link[0].receive( packet, size );
        }
        const size_t size = pair->link[1].send( packet, sizeof( packet ) );
        for ( size_t cut = 0; cut < size; ++cut ) pair->link[0].receive( packet, cut );
        pair->link[0].receive( nullptr, 60 );
        same_end( *pair );
    }
    pass( "N5: damaged packets, noise and pieces change nothing" );

    {
        auto pair = std::make_unique<Pair>();
        for ( int i = 0; i < 100; ++i ) pair->tick( {} );
        const_cast<Fight&>( pair->link[0].fight() ).fighters[0].health -= 1; // A fault that should never happen.
        for ( int i = 0; i < 200; ++i ) pair->tick( {} );
        CHECK( pair->link[0].state() == Link::State::Differs && pair->link[1].state() == Link::State::Differs );

        Link one, two;
        one.open( refinery(), 0, 1 ), two.open( refinery(), 1, 0 );
        uint8_t packet[MOST_PACKET];
        size_t size = one.send( packet, sizeof( packet ) );
        packet[2] = VERSION + 1;
        uint32_t h = 2166136261u;
        for ( size_t i = 0; i < size - 4; ++i ) h = ( h ^ packet[i] ) * 16777619u;
        h ^= h >> 15;
        for ( int i = 0; i < 4; ++i ) packet[size - 4 + size_t( i )] = uint8_t( h >> ( i * 8 ) );
        two.receive( packet, size );
        CHECK( two.state() == Link::State::OtherVersion );
        size = two.send( packet, sizeof( packet ) );
        CHECK( size );
        one.receive( packet, size );
        CHECK( one.state() == Link::State::OtherVersion );
    }
    pass( "N6: a difference or another version is told to both" );

    {
        // The same dice and the same line, with other heroes: the same fight.
        std::set<uint32_t> sums;
        for ( int one = 0; one < HEROES; ++one )
            for ( int two = 0; two < HEROES; ++two ) {
                auto pair = std::make_unique<Pair>();
                pair->link[0].open( refinery(), 0, 1234, one ), pair->link[1].open( refinery(), 1, 0, two );
                for ( int i = 0; i < 400; ++i ) {
                    pair->tick( { 8 } );
                    for ( int who = 0; who < 2; ++who )
                        if ( pair->link[who].fight().steps ) CHECK( pair->link[who].other_hero() == ( who ? one : two ) );
                }
                CHECK( pair->link[0].state() == Link::State::Fighting && pair->link[0].fight().steps > 300 );
                sums.insert( pair->link[0].fight().sum() );
            }
        CHECK( sums.size() == 1 );
    }
    pass( "H1: the same hands give the same fight, whoever fights" );
    pass( "H3: each knows who the other one is, from the first step on" );

    {
        // Number 1 stood ready for another field, and may think long before it goes on.
        for ( int one = 0; one < FIELDS; ++one ) {
            auto pair = std::make_unique<Pair>();
            pair->link[0].open( field( one ), 0, 1234, 0, one, &field ), pair->link[1].open( field( ( one + 2 ) % FIELDS ), 1, 0, 0, ( one + 2 ) % FIELDS, &field );
            uint8_t packet[MOST_PACKET];
            for ( int i = 0; i < 600; ++i ) {
                if ( size_t size = pair->link[0].send( packet, sizeof( packet ) ) ) pair->link[1].receive( packet, size );
                if ( i ) CHECK( pair->link[1].field() == one && &pair->link[1].arena() == &field( one ) && !pair->link[1].fight().steps );
                if ( size_t size = pair->link[1].send( packet, sizeof( packet ) ) ) pair->link[0].receive( packet, size );
                pair->link[0].step( {} );
                CHECK( pair->link[0].fight().steps <= MOST_GUESSED + 2 );
            }
            for ( int i = 0; i < 1500; ++i ) pair->tick( { 4, 1, 2 } );
            for ( int who = 0; who < 2; ++who ) CHECK( pair->link[who].state() == Link::State::Fighting && pair->link[who].fight().steps > 1300 && pair->link[who].fight().fighters[0].at.y >= -1500 );
        }
    }
    pass( "N8: the one who invites chooses the field, and waits until the other one is there" );

    {
        auto pair = std::make_unique<Pair>();
        for ( int i = 0; i < 9000; ++i ) pair->tick( { 5, 2, 5, 0, 0 } );
        int blasts[2]{}, outs[2]{};
        for ( int who = 0; who < 2; ++who )
            for ( const Event& e : pair->seen[who] ) blasts[who] += e.what == What::Blast, outs[who] += e.what == What::Out;
        // The real number, from a fight without a line and with the same hands, is what both should be close to.
        const Fight& f = pair->link[0].fight();
        std::printf( "     Explosions seen: %d and %d; out: %d and %d; score now %d-%d after %d rounds\n", blasts[0], blasts[1], outs[0], outs[1], f.fighters[0].points, f.fighters[1].points, f.rounds );
        CHECK( blasts[0] > 20 && std::abs( blasts[0] - blasts[1] ) <= std::max( 6, blasts[0] / 8 ) );
        // A barrel stays away for twenty seconds, so it can never go off twice within ten.
        int barrels = 0;
        for ( int who = 0; who < 2; ++who )
            for ( size_t i = 0; i < pair->seen[who].size(); ++i ) {
                const Event& e = pair->seen[who][i];
                if ( e.what != What::Blast || e.kind != 1 ) continue;
                ++barrels;
                for ( size_t k = 0; k < i; ++k ) {
                    const Event& o = pair->seen[who][k];
                    if ( o.what != What::Blast || o.kind != 1 || o.at.x != e.at.x || o.at.z != e.at.z ) continue;
                    if ( pair->when[who][i] - pair->when[who][k] < 600 ) std::printf( "Barrel %d %d twice on %d: %d and %d\n", e.at.x, e.at.z, who, pair->when[who][k], pair->when[who][i] );
                    CHECK( pair->when[who][i] - pair->when[who][k] >= 600 );
                }
            }
        std::printf( "     %d barrels went off, none of them twice\n", barrels );
        CHECK( barrels > 10 );
    }
    {
        // A row of barrels goes off one after the other, close together in place and time. Every one is shown.
        const Solid floor[]{ { { -60000, -1000, -60000 }, { 60000, 0, 60000 }, Look::Floor } };
        const Spot row[]{ { 0, 0, 7000 }, { 1300, 0, 7000 }, { 2600, 0, 7000 }, { 3900, 0, 7000 } };
        const Arena yard{ floor, 1, row, 4, nullptr, 0, nullptr, 0, { { {}, 0 }, { { 0, 0, -30000 }, 0 }, { { -40000, 0, 0 }, 0 }, { { 40000, 0, 0 }, 0 } } };
        Link pair[2];
        pair[0].open( yard, 0, 1234 ), pair[1].open( yard, 1, 99 );
        uint8_t packet[MOST_PACKET];
        int real = 0, shown[2]{};
        for ( int n = 0; n < 500; ++n ) {
            Hands hands[2]{};
            hands[0].weapon = Rattler, hands[0].pitch = -1500;
            if ( n > 70 && n < 200 ) hands[0].buttons = Fire;
            for ( int who = 0; who < 2; ++who ) pair[who].step( hands[who] );
            for ( int i = 0; i < pair[0].fight().event_count; ++i ) real += pair[0].fight().events[size_t( i )].what == What::Blast;
            for ( int who = 0; who < 2; ++who )
                for ( const Event& e : pair[who].fresh() ) shown[who] += e.what == What::Blast;
            for ( int who = 0; who < 2; ++who ) {
                const size_t size = pair[who].send( packet, sizeof( packet ) );
                if ( size ) pair[1 - who].receive( packet, size );
            }
        }
        std::printf( "     In a row went off: %d; shown: %d and %d\n", real, shown[0], shown[1] );
        CHECK( real == 4 && shown[0] == real && shown[1] == real );
    }
    pass( "N7: every explosion is shown once: never twice after a corrected guess, and each barrel of a row" );
    return 0;
}
