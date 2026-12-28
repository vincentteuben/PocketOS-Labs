//
//  PocketOS Labs - YUANA - tests of the rules L3, L4 and L5: mangoes, rooms, regions
//
//  The recorded route takes most of them. For each other mango this searches a
//  way that starts somewhere on the route and takes it without a scratch. In the
//  same way it looks for the burrow, the golden mango in the room, and the way back.
//  With a number it only tests that level.
//

// Includes
#include "check.h"
#include "routes.h"
#include "../../src/apps/yuana/levels.h"
#include <algorithm>
#include <cstdlib>
#include <functional>
#include <memory>
#include <queue>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace yuana;

namespace {

constexpr int HOLD = 6, CELL = TILE * ONE;
constexpr size_t MOST = 400000;

// Moments that are nearly the same are one moment.
uint64_t key( const Game& game ) {
    const auto part = []( int32_t value, int size ) { return uint64_t( uint32_t( value + 100000000 ) / uint32_t( size ) ) & 0xffff; };
    uint64_t sum = part( game.x, 12 * ONE );
    sum = sum * 4099 + part( game.y, 12 * ONE );
    sum = sum * 31 + part( game.vx, 700 );
    sum = sum * 61 + part( game.vy, 900 );
    sum = sum * 3 + unsigned( game.power );
    return ( sum * 17 + game.steps / 32 % 16 ) * 2 + game.on_ground;
}

// Holds the buttons for six steps. False when it hurts or the level ends.
bool hold( Game& game, int buttons ) {
    for ( int i = 0; i < HOLD; ++i ) {
        game.step( { ( buttons & 1 ) != 0, ( buttons & 2 ) != 0, ( buttons & 4 ) != 0 } );
        if ( game.state != State::Playing || ( game.events & ( Hurt | Fell ) ) ) return false;
    }
    return true;
}

using Done = std::function<bool( const Game& )>;

// The first moment where it is done, from any of the starts. Null when there is no way.
std::unique_ptr<Game> reach( const std::vector<Game>& starts, int column, int row, const Done& done ) {
    using Open = std::pair<int64_t, size_t>;
    std::priority_queue<Open, std::vector<Open>, std::greater<Open>> open;
    std::unordered_set<uint64_t> seen;
    std::vector<std::unique_ptr<Game>> moments;

    const auto add = [&]( const Game& game ) {
        if ( !seen.insert( key( game ) ).second ) return;
        const int64_t side = std::abs( game.x + BODY_W * ONE / 2 - ( column * CELL + CELL / 2 ) );
        const int64_t high = std::abs( game.y + BODY_H * ONE / 2 - ( row * CELL + CELL / 2 ) );
        open.push( { int64_t( game.steps / 4 ) + ( side + high / 2 ) / 665, moments.size() } );
        moments.push_back( std::make_unique<Game>( game ) );
    };
    for ( const auto& game : starts )
        if ( std::abs( game.x / CELL - column ) < 22 || starts.size() == 1 ) add( game );

    while ( !open.empty() && moments.size() < MOST ) {
        const auto from = std::move( moments[open.top().second] );
        open.pop();
        for ( const int buttons : { 2, 6, 0, 4, 1, 5 } ) {
            auto next = std::make_unique<Game>( *from );
            if ( !hold( *next, buttons ) ) continue;
            if ( done( *next ) ) return next;
            if ( next->room == from->room ) add( *next );
        }
    }
    return nullptr;
}

std::unique_ptr<Game> take( const std::vector<Game>& starts, int column, int row ) {
    return reach( starts, column, row, [&]( const Game& game ) { return game.sign( column, row ) == '.'; } );
}

// Goes to a burrow and down.
std::unique_ptr<Game> dive( const std::vector<Game>& starts, int column, int row ) {
    auto game = reach( starts, column, row, [&]( const Game& g ) { return g.at_burrow() && ( g.x + BODY_W * ONE / 2 ) / CELL == column; } );
    if ( game ) game->step( { false, false, false, true, false } );
    return game;
}

void test_level( int n ) {
    Game game;
    CHECK( game.start( level( n ) ) );
    const Game first = game;
    std::vector<Game> route{ game };
    for ( const char* sign = ROUTES[n]; *sign && hold( game, *sign - 'a' ); ++sign ) route.push_back( game );

    // Into the rooms.
    std::vector<std::vector<Game>> inside;
    for ( int i = 0; i < first.room_count; ++i ) {
        const auto& room = first.rooms[size_t( i )];
        const auto in = dive( route, room.in_column, room.in_row );
        if ( !in ) std::printf( "%s: no way to the burrow in column %d\n", level( n ).name, room.in_column );
        CHECK( in && in->room == i );
        inside.push_back( { *in } );
    }

    int taken = 0, searched = 0, gold = 0;
    for ( int column = 0; column < first.all_columns; ++column )
        for ( int row = 0; row < ROWS; ++row ) {
            const char sign = first.sign( column, row );
            if ( sign != 'o' && sign != 'g' ) continue;
            if ( game.sign( column, row ) == '.' ) {
                ++taken;
                continue;
            }
            ++searched;
            int room = -1;
            for ( int i = 0; i < first.room_count; ++i )
                if ( column >= first.rooms[size_t( i )].first && column <= first.rooms[size_t( i )].last ) room = i;
            const auto at = take( room < 0 ? route : inside[size_t( room )], column, row );
            if ( !at ) std::printf( "%s: no way to the %s in column %d, row %d\n", level( n ).name, sign == 'g' ? "golden mango" : "mango",
                room < 0 ? column : column - first.rooms[size_t( room )].first, row );
            CHECK( at );
            if ( sign == 'o' ) continue;

            // And back to where she came from: through the burrow, or by falling out of the clouds.
            ++gold;
            const auto& way = first.rooms[size_t( room )];
            CHECK( at->gold == 1u << room && at->hearts == MAX_HEARTS );
            auto back = reach( { *at }, way.out_column, way.out_row, [&]( const Game& g ) { return g.room < 0 || g.at_burrow(); } );
            if ( back && back->room >= 0 ) back->step( { false, false, false, true, false } );
            if ( !back ) std::printf( "%s: no way back from the room\n", level( n ).name );
            CHECK( back && back->room == -1 && back->x / CELL == way.in_column && back->hearts == MAX_HEARTS );
        }
    CHECK( gold == first.room_count && gold == ( n + 1 < LEVELS ? 1 : 0 ) );
    std::printf( "%s: %d mangoes on the route, %d with a way of their own\n", level( n ).name, taken, searched );
}

// What can hurt, per hundred columns: animals, sharp things and holes.
double danger( int n ) {
    Game game;
    CHECK( game.start( level( n ) ) );
    int sum = 0;
    for ( int column = 0; column < game.columns; ++column ) {
        sum += !game.solid( column, ROWS - 1 );
        for ( int row = 0; row < ROWS; ++row ) sum += game.at( column, row ) == '^';
    }
    for ( int i = 0; i < game.thing_count; ++i ) {
        const Kind kind = game.things[size_t( i )].kind;
        if ( kind != Kind::SidePlank && kind != Kind::LiftPlank && game.things[size_t( i )].from_x / CELL < game.columns ) sum += 3;
    }
    return 100.0 * sum / game.columns;
}

} // namespace


int main( int argc, char** argv ) {
    // A mango that nobody can take must be seen.
    {
        static constexpr const char* HIGH[] = { "....o....", ".........", ".........", ".........", ".........", ".........", "@...o...G", "#########" };
        static constexpr Part PART{ HIGH, 8 };
        Game game;
        CHECK( game.start( { "high", Theme::Beach, &PART, 1 } ) );
        CHECK( take( { game }, 4, 10 ) && !take( { game }, 4, 4 ) );
    }

    const int only = argc > 1 ? std::atoi( argv[1] ) : -1;
    for ( int n = 0; n < LEVELS; ++n )
        if ( only < 0 || only == n ) test_level( n );
    pass( "L3: every mango can be reached" );
    pass( "L4: every room, its golden mango and the way back" );

    static_assert( LEVELS == REGIONS * 3 + 1 );
    double before = 0;
    for ( int region = 0; region < REGIONS; ++region ) {
        double sum = 0;
        for ( int i = 0; i < 3; ++i ) {
            Game game;
            CHECK( level( region * 3 + i ).theme == level( region * 3 ).theme && game.start( level( region * 3 + i ) ) && !game.king() );
            sum += danger( region * 3 + i ) / 3;
        }
        if ( only <= 0 ) std::printf( "region %d: danger %.1f\n", region + 1, sum );
        CHECK( sum > before );
        before = sum;
    }
    Game last;
    CHECK( last.start( level( LEVELS - 1 ) ) && last.king() );
    pass( "L5: four regions of three, each harder, and the king at the end" );
    return 0;
}
