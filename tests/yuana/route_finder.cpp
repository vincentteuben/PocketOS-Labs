//
//  PocketOS Labs - YUANA - finds a route through every level (rule L1)
//
//  A search over real copies of the game: from every moment it tries six ways
//  to hold the buttons for a few steps, nearest to the next flower first. The
//  first way that takes all flowers and reaches the goal without a scratch is
//  written to routes.h. route_test.cpp only plays that back.
//

// Includes
#include "../../src/apps/yuana/game.h"
#include "../../src/apps/yuana/levels.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <queue>
#include <string>
#include <unordered_set>
#include <vector>

using namespace yuana;

namespace {

constexpr int HOLD = 6;
constexpr size_t MOST = 400000;
constexpr int UNIT_TILE = TILE * ONE;

struct Place { int column, row; };
struct Node {
    int parent;
    uint8_t buttons;
    std::unique_ptr<Game> game;
};

uint64_t key( const Game& game, int target ) {
    const auto part = []( int32_t value, int size ) { return uint64_t( uint32_t( value + 100000000 ) / uint32_t( size ) ) & 0xffff; };
    uint64_t sum = part( game.x, 12 * ONE );
    sum = sum * 4099 + part( game.y, 12 * ONE );
    sum = sum * 31 + part( game.vx, 700 );
    sum = sum * 61 + part( game.vy, 900 );
    sum = sum * 17 + ( game.steps / 32 ) % 16;
    const Thing* king = game.king();
    if ( king ) sum = sum * 31 + part( king->x, 24 * ONE ) + uint64_t( king->lives * 2 + ( king->phase > 0 ) ) * 7919;
    return ( sum * 2 + game.on_ground ) * 4 + unsigned( target );
}

bool find( const Level& level, int target, const std::vector<Place>& places, Game& game, std::string& route ) {
    using Open = std::pair<int64_t, int>;
    std::priority_queue<Open, std::vector<Open>, std::greater<Open>> open;
    std::unordered_set<uint64_t> seen;
    std::vector<Node> nodes;
    const Place goal = places[size_t( target )];
    const uint32_t began = game.steps;

    const auto worth = [&]( const Game& g ) {
        // First the king, from above.
        if ( const Thing* king = target < FLOWERS ? nullptr : g.king() ) {
            const int64_t far = std::abs( g.x + BODY_W * ONE / 2 - king->x - king->w * ONE / 2 );
            return int64_t( g.steps - began ) + far * 2 / 1330 + 200 * king->lives;
        }
        const int64_t side = std::abs( g.x + BODY_W * ONE / 2 - ( goal.column * UNIT_TILE + UNIT_TILE / 2 ) );
        const int64_t high = std::abs( g.y + BODY_H * ONE / 2 - ( goal.row * UNIT_TILE + UNIT_TILE / 2 ) );
        return int64_t( g.steps - began ) + ( side + high / 2 ) * 2 / 1330;
    };
    nodes.push_back( { -1, 0, std::make_unique<Game>( game ) } );
    open.push( { worth( game ), 0 } );

    while ( !open.empty() && nodes.size() < MOST ) {
        const int here = open.top().second;
        open.pop();
        const auto from = std::move( nodes[size_t( here )].game );

        for ( const uint8_t buttons : { 2, 6, 0, 4, 1, 5 } ) {
            auto next = std::make_unique<Game>( *from );
            bool good = true, there = false;
            for ( int i = 0; i < HOLD && good && !there; ++i ) {
                next->step( { ( buttons & 1 ) != 0, ( buttons & 2 ) != 0, ( buttons & 4 ) != 0 } );
                good = next->hearts == MAX_HEARTS && !( next->events & ( Hurt | Fell ) );
                there = target < FLOWERS ? ( next->flowers >> target & 1 ) != 0 : next->state == State::Won;
                if ( next->state == State::Won && !there ) good = false;
            }
            if ( !good || ( !there && !seen.insert( key( *next, target ) ).second ) ) continue;

            nodes.push_back( { here, buttons, nullptr } );
            if ( there ) {
                std::string tail;
                for ( int n = int( nodes.size() ) - 1; n > 0; n = nodes[size_t( n )].parent )
                    tail.insert( tail.begin(), char( 'a' + nodes[size_t( n )].buttons ) );
                // Play it again, so that the next target starts from a whole number of holds.
                for ( const char sign : tail )
                    for ( int i = 0; i < HOLD; ++i ) {
                        const int held = sign - 'a';
                        game.step( { ( held & 1 ) != 0, ( held & 2 ) != 0, ( held & 4 ) != 0 } );
                    }
                route += tail;
                return game.hearts == MAX_HEARTS;
            }
            open.push( { worth( *next ), int( nodes.size() ) - 1 } );
            nodes.back().game = std::move( next );
        }
    }

    int32_t best = 0;
    for ( const auto& node : nodes ) if ( node.game ) best = std::max( best, node.game->x );
    std::fprintf( stderr, "%s: no way to %s, column %d row %d; came to column %d with %zu moments\n", level.name,
        target < FLOWERS ? "flower" : "goal", goal.column, goal.row, best / UNIT_TILE, nodes.size() );
    return false;
}

} // namespace


int main( int argc, char** argv ) {
    // With a number: only that level.
    const int only = argc > 1 ? std::atoi( argv[1] ) : -1;

    for ( int n = 0; n < LEVELS; ++n ) {
        if ( only >= 0 && only != n ) continue;
        Game game;
        if ( !game.start( level( n ) ) ) return std::fprintf( stderr, "Level %d is wrong\n", n ), 1;

        std::vector<Place> places;
        Place goal{};
        for ( int column = 0; column < game.columns; ++column )
            for ( int row = 0; row < ROWS; ++row ) {
                if ( game.at( column, row ) == 'h' ) places.push_back( { column, row } );
                if ( game.at( column, row ) == 'G' ) goal = { column, row };
            }
        places.push_back( goal );

        std::string route;
        for ( int target = 0; target < int( places.size() ); ++target )
            if ( !find( level( n ), target, places, game, route ) ) return 1;

        std::printf( "    \"" );
        for ( size_t i = 0; i < route.size(); ++i ) {
            if ( i && i % 100 == 0 ) std::printf( "\"\n    \"" );
            std::putchar( route[i] );
        }
        std::printf( "\",\n" );
        std::fprintf( stderr, "%s: %.1f seconds\n", level( n ).name, double( route.size() * HOLD ) / STEPS_PER_SECOND );
    }
    return 0;
}
