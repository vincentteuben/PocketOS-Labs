//
//  PocketOS Labs - CASIBARI solver
//
//  Finds a walk through every field with the real rules and writes them down as
//  tests/casibari/solutions.h. It looks for the nearest gold, again and again,
//  and starts over with another order when it gets stuck. A walk it finds is a
//  proof; not finding one proves nothing. A walk that still works is kept.
//

// Includes
#include "../../src/apps/casibari/levels.h"
#include "../../src/apps/casibari/rules.h"
#include "solutions.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <queue>
#include <random>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

using namespace casibari;

namespace {

constexpr char LETTERS[] = "-URDLB";
constexpr std::size_t MAX_SEEN = 120000, QUICK = 25000;

struct Trace { int parent; char letter; };
struct Node { Game game; int trace; };

Input input_of( char letter ) {
    Input in;
    if ( letter == 'B' ) in.bomb = true;
    for ( int i = 1; i < 5; ++i ) if ( letter == LETTERS[i] ) in.dir = Dir( i );
    return in;
}

using Map = std::vector<int>;

// Rough walking distance to anything worth having, or to an open exit.
Map distances( const Game& g, bool switches ) {
    Map map( std::size_t( MAX_W * MAX_H ), 9999 );
    std::queue<std::pair<int, int>> open;

    const auto reach = [&]( int x, int y, int d ) {
        auto& best = map[std::size_t( y * MAX_W + x )];
        if ( d < best ) { best = d; open.push( { x, y } ); }
    };
    const auto cost = [&]( int x, int y ) {
        const Kind k = g.at( x, y ).kind;
        return k == Kind::Steel || ( k == Kind::Door && !g.keys() ) ? 9999 : k == Kind::Brick ? 9 : k == Kind::Rock || k == Kind::Barrel ? 4 : 1;
    };

    for ( int y = 0; y < g.height(); ++y )
        for ( int x = 0; x < g.width(); ++x ) {
            const Kind k = g.at( x, y ).kind;
            const bool turns = ( k >= Kind::CompassUp && k <= Kind::Boots ) || k == Kind::Key;
            if ( switches && turns ) reach( x, y, 0 );
            else if ( g.exit_open() ? k == Kind::Exit : k == Kind::Gold || k == Kind::Dynamite || k == Kind::Glow ) reach( x, y, 0 );
        }

    while ( !open.empty() ) {
        const auto [x, y] = open.front();
        open.pop();
        const int d = map[std::size_t( y * MAX_W + x )];
        for ( int n = 1; n < 5; ++n ) {
            const auto s = step_of( Dir( n ) );
            const int tx = x + s.x, ty = y + s.y;
            if ( tx > 0 && ty > 0 && tx < g.width() - 1 && ty < g.height() - 1 && cost( tx, ty ) < 9999 )
                reach( tx, ty, d + cost( tx, ty ) );
        }
    }

    return map;
}

bool beside_brick( const Game& g ) {
    for ( int n = 1; n < 5; ++n ) {
        const auto s = step_of( Dir( n ) );
        if ( g.at( g.player_x() + s.x, g.player_y() + s.y ).kind == Kind::Brick ) return true;
    }
    return false;
}

bool burning( const Game& g ) {
    for ( int y = 0; y < g.height(); ++y )
        for ( int x = 0; x < g.width(); ++x )
            if ( g.at( x, y ).kind == Kind::Bomb || g.at( x, y ).kind == Kind::Blast ) return true;
    return g.fuse() != 0;
}

// Gold that is not walled in, seen from the player. Rocks do not count as walls.
int reachable( const Game& g ) {
    std::vector<char> seen( std::size_t( MAX_W * MAX_H ) );
    std::vector<std::pair<int, int>> open{ { g.player_x(), g.player_y() } };
    int gold = 0;

    while ( !open.empty() ) {
        const auto [x, y] = open.back();
        open.pop_back();
        const Kind k = g.at( x, y ).kind;
        auto& mark = seen[std::size_t( y * MAX_W + x )];
        if ( mark || k == Kind::Steel || k == Kind::Brick || k == Kind::Door ) continue;
        mark = 1;
        gold += k == Kind::Gold;
        for ( int n = 1; n < 5; ++n ) open.push_back( { x + step_of( Dir( n ) ).x, y + step_of( Dir( n ) ).y } );
    }

    return gold;
}

// Walks to the next piece of gold or dynamite, or to the exit once that is open.
// With switches also to a compass stone, boots or a key.
bool advance( Game& game, std::string& walk, std::mt19937& random, bool switches, std::size_t limit ) {
    std::vector<Trace> traces{ { -1, 0 } };
    std::unordered_set<uint64_t> seen{ game.signature() };
    const Map map = distances( game, switches );
    const int in_reach = reachable( game );
    const int gold = game.gold(), dynamite = game.dynamite();
    std::string letters = LETTERS;

    // Lowest walked + twice the distance first; games live on the heap.
    struct Entry { int score, steps; std::shared_ptr<const Node> node; };
    const auto later = []( const Entry& a, const Entry& b ) { return a.score > b.score; };
    std::priority_queue<Entry, std::vector<Entry>, decltype( later )> open( later );
    open.push( { 0, 0, std::make_shared<const Node>( Node{ game, 0 } ) } );

    while ( !open.empty() && seen.size() < limit ) {
        const Entry entry = open.top();
        open.pop();
        std::shuffle( letters.begin(), letters.end(), random );

        for ( const char letter : letters ) {
            const Game& from = entry.node->game;
            if ( letter == 'B' && ( !from.dynamite() || burning( from ) || !beside_brick( from ) ) ) continue;

            Game g = from;
            g.tick( input_of( letter ) );
            if ( g.status() == Status::Dead || !g.possible() ) continue;
            if ( !seen.insert( g.signature() ).second ) continue;

            traces.push_back( { entry.node->trace, letter } );
            const int here = int( traces.size() ) - 1;

            // A blast that opens a vault is progress as well.
            const bool opened = dynamite && g.dynamite() < dynamite && !burning( g ) && reachable( g ) > in_reach;

            const bool turned = switches && ( g.events() & ( Turn | Weight ) || g.keys() > game.keys() );

            if ( g.status() == Status::Won || opened || turned || ( !game.exit_open() && ( g.gold() > gold || g.dynamite() > dynamite ) && !g.fuse() ) ) {
                std::string part;
                for ( int t = here; t > 0; t = traces[std::size_t( t )].parent ) part += traces[std::size_t( t )].letter;
                std::reverse( part.begin(), part.end() );
                walk += part;
                game = g;
                return true;
            }

            const int left = map[std::size_t( g.player_y() * MAX_W + g.player_x() )];
            open.push( { entry.steps + 1 + 2 * left, entry.steps + 1, std::make_shared<const Node>( Node{ g, here } ) } );
        }
    }

    return false;
}

bool wins( const Level& level, const char* walk ) {
    Game game;
    if ( !game.load( level.field, level.rows, level.needed ) ) return false;
    for ( ; *walk; ++walk ) game.tick( input_of( *walk ) );
    return game.status() == Status::Won;
}

// Zero tries is a quick look, for choosing among many new fields.
std::string solve( const Level& level, int tries ) {
    const bool look = !tries;
    tries = std::max( tries, 1 );
    Game start;
    if ( !start.load( level.field, level.rows, level.needed ) ) return "!";

    int best = 0;

    for ( int seed = 1; seed <= tries; ++seed ) {
        std::mt19937 random( static_cast<unsigned>( seed ) );
        std::vector<Game> games{ start };
        std::vector<std::string> walks{ "" };

        for ( int stuck = 0; stuck < 3; ) {
            Game game = games.back();
            std::string walk = walks.back();

            // Mostly the gold first; now and then a switch early.
            const bool early = random() % 4 == 0;
            if ( advance( game, walk, random, early, QUICK ) || advance( game, walk, random, !early, QUICK ) ||
                ( !look && advance( game, walk, random, true, MAX_SEEN ) ) ) {
                if ( game.status() == Status::Won ) return walk;
                games.push_back( game );
                walks.push_back( walk );
                best = std::max( best, game.gold() );
                continue;
            }

            // Back a few pieces of gold, further each time.
            ++stuck;
            for ( int n = 0; n < stuck * 2 && games.size() > 1; ++n ) { games.pop_back(); walks.pop_back(); }
        }
    }

    std::fprintf( stderr, "  stuck at %d of %d gold: %s\n", best, level.needed, level.name );
    return "";
}

} // namespace

int main( int argc, char** argv ) {
    const int tries = argc > 2 ? std::atoi( argv[2] ) : 3;
    std::vector<std::string> walks( static_cast<std::size_t>( LEVEL_COUNT ) );
    std::atomic<int> job{ 0 };
    std::vector<std::thread> pool;

    for ( unsigned i = 0; i < std::max( 1u, std::thread::hardware_concurrency() ); ++i )
        pool.emplace_back( [&] {
            for ( int n; ( n = job++ ) < LEVEL_COUNT; ) {
                constexpr int KNOWN = int( sizeof( CASIBARI_WALKS ) / sizeof( CASIBARI_WALKS[0] ) );
                auto& walk = walks[std::size_t( n )];
                for ( int k = 0; k < KNOWN && walk.empty(); ++k ) if ( wins( LEVELS[n], CASIBARI_WALKS[k] ) ) walk = CASIBARI_WALKS[k];
                if ( walk.empty() ) walk = solve( LEVELS[n], tries );
            }
        } );
    for ( auto& t : pool ) t.join();

    bool complete = true;
    for ( int n = 0; n < LEVEL_COUNT; ++n ) {
        const auto& walk = walks[std::size_t( n )];
        std::printf( "%2d %-18s %s (%zu ticks)\n", n + 1, LEVELS[n].name, walk.size() > 1 ? "solved" : "NOT SOLVED", walk.size() );
        complete &= walk.size() > 1;
    }

    if ( !complete || argc < 2 ) return complete ? 0 : 1;

    std::FILE* out = std::fopen( argv[1], "w" );
    if ( !out ) return 1;
    std::fprintf( out, "//\n//  PocketOS Labs - CASIBARI proven walks, made by tests/casibari/solver.cpp\n"
        "//  One letter per tick: Up, Right, Down, Left, Bomb, - waits.\n//\n\n#pragma once\n\n"
        "constexpr const char* CASIBARI_WALKS[] = {\n" );
    for ( const auto& walk : walks ) {
        for ( std::size_t i = 0; i < walk.size(); i += 100 )
            std::fprintf( out, "    \"%s\"%s\n", walk.substr( i, 100 ).c_str(), i + 100 >= walk.size() ? "," : "" );
    }
    std::fprintf( out, "};\n" );
    std::fclose( out );
    return 0;
}
