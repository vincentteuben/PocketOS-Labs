//
//  PocketOS Labs - YUANA 3D - tests of the app rules A1..A6
//
//  The real PocketOS Core with launcher, a virtual screen, fingers and keys.
//

// Includes
#include "check.h"
#include "runner.h"
#include "../../src/apps/yuana3d/view.h"
#include "../../src/apps/yuana3d/yuana3d.h"
#include "../../src/yuana3d_host/host.h"
#include "pocketos/contracts/Audio.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace yuana3d;

namespace {

int W = 960, H = 540;
double exact = 0;
bool may_write = true;
int written = 0;

void tick( int pictures = 1 ) {
    for ( int i = 0; i < pictures; ++i ) {
        exact += 1000.0 / 60;
        yuana3d_host::step( uint32_t( exact ) );
    }
}

void press( int key ) {
    yuana3d_host::key( uint16_t( key ), true );
    tick( 2 );
    yuana3d_host::key( uint16_t( key ), false );
    tick( 2 );
}

constexpr int UP = 82, DOWN = 81, LEFT = 80;
constexpr int SPACE = 44, ENTER = 40, ESCAPE = 41, KEY_M = 16, RIGHT = 79;

void to_title() {
    for ( int i = 0; i < 900 && ( yuana3d_host::home_state() != 0 || ( screen() != Screen::Title && screen() != Screen::WrongSize ) ); ++i ) tick();
    tick( 60 ); // The launcher first slides away; until then the app is hidden and takes no presses.
}

// From the title to one of the choices; the last one is the run.
void choose( int number ) {
    if ( screen() == Screen::Title ) press( SPACE );
    CHECK( screen() == Screen::Choose );
    press( UP ), press( LEFT );
    if ( number > 1 ) press( DOWN );
    if ( number % 2 ) press( RIGHT );
    press( ENTER );
}

// An empty track, so that only the hands matter.
void sweep() { game().things.fill( Thing{} ); }

void picture( const char* name ) {
    FILE* out = std::fopen( ( std::string( "build/yuana3d/" ) + name + ".ppm" ).c_str(), "wb" );
    CHECK( out );
    std::fprintf( out, "P6\n%d %d\n255\n", W, H );
    for ( int i = 0; i < W * H; ++i ) {
        const uint16_t v = yuana3d_host::pixels()[i];
        const uint8_t bytes[]{ uint8_t( ( v >> 11 ) * 255 / 31 ), uint8_t( ( v >> 5 & 63 ) * 255 / 63 ), uint8_t( ( v & 31 ) * 255 / 31 ) };
        std::fwrite( bytes, 1, 3, out );
    }
    std::fclose( out );
}

int loudest( int blocks ) {
    int most = 0;
    for ( int n = 0; n < blocks; ++n ) {
        const int16_t* data = yuana3d_host::pull();
        for ( size_t i = 0; i < yuana3d_host::BLOCK * Audio::CHANNELS; ++i ) most = std::max( most, std::abs( int( data[i] ) ) );
    }
    return most;
}

// The song that plays after a third of a second of pictures and sound.
int song() {
    for ( int i = 0; i < 20; ++i ) tick(), loudest( 3 );
    return sounding_song();
}

// Moves a finger that is down, in six pictures.
void slide( uint32_t id, int x0, int y0, int x1, int y1 ) {
    for ( int i = 1; i <= 6; ++i ) {
        sweep();
        yuana3d_host::finger( id, x0 + ( x1 - x0 ) * i / 6, y0 + ( y1 - y0 ) * i / 6, true );
        tick();
    }
}

void wait( int steps ) {
    for ( int i = 0; i < steps; ++i ) sweep(), tick();
}

void swipes() {
    choose( LEVEL_COUNT );
    CHECK( screen() == Screen::Play );
    const int x = W / 2, y = H / 2;

    yuana3d_host::finger( 1, x, y, true );
    tick();
    slide( 1, x, y, x + W / 3, y ); // Long, and still one lane.
    CHECK( game().lane == 1 && !game().in_air() ); // While the finger is still down.
    wait( 12 );
    slide( 1, x + W / 3, y, x, y ); // The other way, without letting go.
    CHECK( game().lane == 0 );
    wait( 12 );
    slide( 1, x, y, x - W / 6, y ); // A second time the same way, after a rest.
    CHECK( game().lane == -1 );
    wait( 12 );
    slide( 1, x - W / 6, y, x - W / 6, y - H / 5 );
    CHECK( game().in_air() );
    yuana3d_host::finger( 1, x - W / 6, y - H / 5, false );
    wait( 60 );
    CHECK( !game().in_air() && game().lane == -1 );

    yuana3d_host::finger( 2, x, y, true );
    tick();
    slide( 2, x, y, x, y + H / 5 );
    CHECK( game().duck > 0 );
    yuana3d_host::finger( 2, x, y + H / 5, false );
    wait( 60 );
    CHECK( !game().duck && !game().in_air() );

    yuana3d_host::finger( 3, x, y, true );
    wait( 3 );
    CHECK( !game().in_air() );
    yuana3d_host::finger( 3, x, y, false );
    wait( 3 );
    CHECK( game().in_air() );
    wait( 60 );
    yuana3d_host::key( RIGHT, true ); // A key that stays down is one press.
    wait( 30 );
    yuana3d_host::key( RIGHT, false );
    CHECK( game().lane == 0 );
    CHECK( yuana3d_host::home_state() == 0 && screen() == Screen::Play );
    pass( "A1: swipes steer, jump and duck while the finger moves, and a tap jumps" );
}

void pausing() {
    const auto stands_still = [] {
        tick( 2 );
        const uint32_t steps = game().steps;
        tick( 30 );
        return screen() == Screen::Paused && game().steps == steps;
    };
    CHECK( screen() == Screen::Play );
    yuana3d_host::let_go(); // The window is lost.
    CHECK( stands_still() );
    press( ENTER );
    sweep();
    CHECK( screen() == Screen::Play );

    CHECK( yuana3d_host::toggle_home() );
    tick( 30 );
    CHECK( yuana3d_host::home_state() == 1 && stands_still() );
    CHECK( yuana3d_host::toggle_home() );
    tick( 60 );
    CHECK( yuana3d_host::home_state() == 0 && stands_still() );
    press( ENTER );
    sweep();
    CHECK( screen() == Screen::Play );

    // PULSE, pulled down from the upper edge.
    for ( int i = 0; i <= 12; ++i ) yuana3d_host::finger( 7, W / 2, 4 + i * H / 20, true ), sweep(), tick();
    yuana3d_host::finger( 7, W / 2, H * 13 / 20, false );
    tick( 40 );
    CHECK( stands_still() );
    pass( "A2: leaving, a lost window and PULSE pause the game" );
    // Away with PULSE again.
    CHECK( yuana3d_host::toggle_home() );
    tick( 60 );
    CHECK( yuana3d_host::toggle_home() );
    tick( 60 );
    press( ENTER );
    CHECK( screen() == Screen::Play );
}

void lose() {
    for ( int i = 0; i < 2000 && screen() == Screen::Play; ++i ) {
        sweep();
        game().things[0] = { Kind::Rock, int8_t( game().lane ), 0, game().way + 200 };
        tick();
    }
    CHECK( screen() == Screen::Over );
}

void records() {
    game().mangoes = 31;
    lose();
    CHECK( !save_failed() && written == 1 && record().metres == uint32_t( game().metres() ) && record().mangoes == 31 );
    CHECK( yuana3d_host::file_size() == SAVE_BYTES );
    const Record first = record();
    tick( 40 );
    picture( "over" );
    press( SPACE );
    CHECK( screen() == Screen::Play && game().steps < 10 );
    lose();
    CHECK( record().metres == first.metres && record().mangoes == first.mangoes && record().runs == first.runs + 1 );

    may_write = false;
    tick( 40 );
    press( SPACE );
    lose();
    CHECK( save_failed() );
    may_write = true;
    tick( 40 );
    press( SPACE );
    lose();
    CHECK( !save_failed() );
    pass( "A4: the app says when saving fails, and when it worked again" );
}

void sounds() {
    tick( 40 );
    press( SPACE );
    CHECK( loudest( 200 ) > 1000 );
    press( ESCAPE );
    loudest( 20 );
    CHECK( screen() == Screen::Paused && loudest( 100 ) == 0 );
    press( ENTER );
    CHECK( loudest( 200 ) > 1000 );
    press( KEY_M );
    loudest( 20 );
    CHECK( loudest( 100 ) == 0 );
    press( KEY_M );
    pass( "A5: silent when paused or switched off" );
}

int far( Point a, Point b ) { return root( int64_t( a.x - b.x ) * ( a.x - b.x ) + int64_t( a.z - b.z ) * ( a.z - b.z ) ); }

void sticks() {
    press( ESCAPE );
    CHECK( screen() == Screen::Paused );
    tick( 5 );
    press( DOWN );
    yuana3d_host::finger( 90, W / 2 - H / 5, H / 2 + H / 4, true ); // "Stoppen"
    tick( 2 );
    yuana3d_host::finger( 90, W / 2 - H / 5, H / 2 + H / 4, false );
    tick( 4 );
    choose( 0 );
    CHECK( screen() == Screen::Walk && roaming() && level() == 0 );

    // The start looks away to the right. Forward goes there, right goes to the near side.
    const int x = W / 5, y = H * 2 / 3;
    Point from = walk().at;
    yuana3d_host::finger( 1, x, y, true );
    tick( 2 );
    CHECK( far( from, walk().at ) == 0 && walk().ground );
    yuana3d_host::finger( 1, x, y - H / 6, true );
    tick( 20 );
    CHECK( walk().at.x > from.x + 800 && walk().at.z > from.z + 800 );
    // The other hand jumps while the first keeps walking.
    from = walk().at;
    const int u = std::min( W, H ), jump_x = W - 76 * u / 540, jump_y = H - 98 * u / 540; // The middle of the button.
    yuana3d_host::finger( 2, jump_x, jump_y, true );
    tick( 3 );
    CHECK( walk().in_air() );
    tick( 10 );
    CHECK( far( from, walk().at ) > 1000 );
    yuana3d_host::finger( 2, jump_x, jump_y, false );
    yuana3d_host::finger( 1, x, y - H / 6, false );
    tick( 50 );
    from = walk().at;
    tick( 20 );
    CHECK( walk().ground && far( from, walk().at ) == 0 );
    // Keys. Two together go no faster than one.
    yuana3d_host::key( DOWN, true );
    tick( 30 );
    const int one = far( from, walk().at );
    yuana3d_host::key( RIGHT, true );
    tick( 30 );
    from = walk().at;
    tick( 10 );
    CHECK( one > 2000 && far( from, walk().at ) <= 11 * WALK_SPEED );
    yuana3d_host::key( DOWN, false );
    yuana3d_host::key( RIGHT, false );
    tick( 30 );
    press( SPACE );
    CHECK( walk().in_air() );
    tick( 60 );
    // A gamepad, half way: she strolls.
    from = walk().at;
    yuana3d_host::pad( true, 0, 0, 16000 );
    tick( 30 );
    const int half = far( from, walk().at );
    CHECK( half > 800 && half < 2300 );
    yuana3d_host::pad( true, 0, 0, 0 );
    tick( 20 );
    CHECK( screen() == Screen::Walk && yuana3d_host::home_state() == 0 );
    CHECK( walk().load( LEVELS[0] ) );
    yuana3d_host::pad( false, 0, 0, 0 );
    tick( 620 ); // The keys are long ago: the left side is a stick again.
    // Elsewhere on the right a drag turns the camera and does not jump; a tap jumps.
    const int side = W * 3 / 4, up = H * 2 / 5;
    float looks = view_turned();
    const float tilts = view_tilted();
    yuana3d_host::finger( 3, side, up, true );
    tick( 2 );
    yuana3d_host::finger( 3, side - u / 5, up + u / 5, true );
    tick( 3 );
    CHECK( view_turned() > looks + 0.4f && view_tilted() > tilts + 0.3f && walk().ground );
    yuana3d_host::finger( 3, side - u / 5, up + u / 5, false );
    tick( 3 );
    CHECK( walk().ground );
    yuana3d_host::finger( 4, side, up, true );
    tick( 3 );
    yuana3d_host::finger( 4, side, up, false );
    tick( 3 );
    CHECK( walk().in_air() );
    tick( 60 );
    // Forward is where the camera looks now.
    looks = view_turned();
    from = walk().at;
    yuana3d_host::pad( true, 0, 0, 32000 );
    tick( 30 );
    yuana3d_host::pad( true, 0, 0, 0 );
    CHECK( std::fabs( std::remainder( std::atan2( float( walk().at.x - from.x ), float( walk().at.z - from.z ) ) - looks, 6.2831853f ) ) < 0.2f );
    // The right stick and the keys turn it too.
    yuana3d_host::pad( true, 0, 0, 0, -32000, 0 );
    tick( 20 );
    yuana3d_host::pad( true, 0, 0, 0, 0, 0 );
    CHECK( std::remainder( view_turned() - looks, 6.2831853f ) < -0.5f );
    looks = view_turned();
    yuana3d_host::key( 8, true ); // E
    tick( 20 );
    yuana3d_host::key( 8, false );
    CHECK( std::remainder( view_turned() - looks, 6.2831853f ) > 0.5f );
    yuana3d_host::pad( false, 0, 0, 0 );
    tick( 30 );
    // While keys walk, a mouse turns the camera on the left side as well.
    press( DOWN );
    tick( 30 );
    looks = view_turned();
    yuana3d_host::finger( 5, W / 4, up, true );
    tick( 2 );
    yuana3d_host::finger( 5, W / 4 + u / 5, up, true );
    tick( 3 );
    yuana3d_host::finger( 5, W / 4 + u / 5, up, false );
    tick( 3 );
    CHECK( view_turned() < looks - 0.4f && walk().ground );
    pass( "A8: a stick for one thumb, a jump for the other, and keys and a gamepad" );
    yuana3d_host::pad( false, 0, 0, 0 );
}

// Puts her before the open lighthouse, after this many steps.
void finish_level( int seconds, int mangoes ) {
    walk().steps = uint32_t( seconds * STEPS_PER_SECOND );
    walk().mangoes = mangoes;
    for ( const Item& item : walk().items )
        if ( item.kind == 'F' ) walk().at = { item.at.x, item.at.y, item.at.z - DOOR + 100 };
    walk().ground = true;
    tick( 3 );
    CHECK( screen() == Screen::Ready );
    tick( 40 );
}

void choices() {
    // Pausing works here as well.
    yuana3d_host::let_go();
    tick( 2 );
    const uint32_t steps = walk().steps;
    tick( 30 );
    CHECK( screen() == Screen::Paused && walk().steps == steps );
    press( ENTER );
    CHECK( screen() == Screen::Walk );

    finish_level( 80, 10 );
    CHECK( !save_failed() && record().levels[0].seconds == 80 && record().levels[0].mangoes == 10 );
    picture( "ready" );
    press( ESCAPE ); // To the choice, and the first level again.
    picture( "choose" );
    choose( 0 );
    finish_level( 95, 12 );
    CHECK( record().levels[0].seconds == 80 && record().levels[0].mangoes == 12 );
    CHECK( yuana3d_host::file_size() == SAVE_BYTES );
    pass( "A9: the most mangoes and the least time of a level are kept" );

    press( ENTER );
    CHECK( screen() == Screen::Walk && level() == 1 );
    finish_level( 60, 11 );
    press( ENTER );
    CHECK( screen() == Screen::Walk && level() == 2 );
    finish_level( 60, 11 );
    press( ENTER );
    CHECK( screen() == Screen::Play && !roaming() ); // The run is the fourth level.
    game().steps = 100 * STEPS_PER_SECOND;
    game().way = FINISH - 300;
    game().things.fill( Thing{} );
    tick( 4 );
    CHECK( screen() == Screen::Ready && record().levels[LEVEL_COUNT].seconds == 100 && record().metres >= FINISH / 1000 );
    tick( 40 );
    picture( "finish" );
    press( ENTER );
    CHECK( screen() == Screen::Play && game().way > FINISH );
    wait( 30 );
    CHECK( screen() == Screen::Play );
    press( ESCAPE );
    CHECK( screen() == Screen::Paused );
    yuana3d_host::finger( 91, W / 2 - H / 5, H / 2 + H / 4, true ); // "Stoppen"
    tick( 2 );
    yuana3d_host::finger( 91, W / 2 - H / 5, H / 2 + H / 4, false );
    tick( 4 );
    CHECK( screen() == Screen::Choose );
    CHECK( song() == -1 );
    for ( int i = 0; i < LEVEL_COUNT; ++i ) {
        choose( i );
        CHECK( screen() == Screen::Walk && level() == i && song() == i );
        // Without hearts: once more, or back to the choice.
        walk().hearts = 1;
        walk().at = { 1000, -290, 1000 }; // In the sea.
        walk().rise = -20;
        walk().ground = false;
        tick( 3 );
        CHECK( screen() == Screen::Over && roaming() );
        tick( 40 );
        press( ENTER );
        CHECK( screen() == Screen::Walk && level() == i && walk().hearts == MAX_HEARTS );
        walk().hearts = 1;
        walk().at = { 1000, -290, 1000 }; // In the sea.
        walk().rise = -20;
        walk().ground = false;
        tick( 43 );
        press( ESCAPE );
    }
    choose( LEVEL_COUNT );
    CHECK( screen() == Screen::Play && !roaming() && song() == LEVEL_COUNT );
    pass( "M1: the game plays the song of the chosen level" );
    pass( "A7: every level and the run can be chosen, and the next level follows" );
}

void pictures() {
    for ( const Level& level : LEVELS ) {
        View view;
        view.open( W, H );
        std::vector<uint16_t> one( size_t( W * H ) ), two( one );
        Walk seen, blind;
        CHECK( seen.load( level ) && blind.load( level ) );
        view.open_level( seen );
        for ( int i = 0; i < 1500; ++i ) {
            const Hold hold{ i / 90 % 3 * 100 - 100, i / 70 % 2 * 100, i % 50 == 0 };
            seen.step( hold );
            blind.step( hold );
            view.step( seen );
            if ( i % 97 ) continue;
            view.draw( one.data(), seen );
            view.draw( two.data(), seen );
            CHECK( one == two );
        }
        CHECK( seen.at.x == blind.at.x && seen.at.y == blind.at.y && seen.at.z == blind.at.z && seen.mangoes == blind.mangoes );
    }
    // The same run with and without a picture of every step, and twice the same picture.
    View view;
    view.open( W, H );
    std::vector<uint16_t> one( size_t( W * H ) ), two( one );
    Game seen, blind;
    seen.start( 4 );
    blind.start( 4 );
    const Runner runner{ 0, true };
    for ( int i = 0; i < 6000; ++i ) {
        const Press press = runner.look( seen );
        seen.step( press );
        blind.step( press );
        view.step( seen );
        if ( i % 97 ) continue;
        view.draw( one.data(), seen );
        view.draw( two.data(), seen );
        CHECK( one == two );
    }
    CHECK( seen.way == blind.way && seen.mangoes == blind.mangoes && seen.rows == blind.rows && seen.steps == blind.steps );
    pass( "A6: drawing does not change the game" );
}

} // namespace


int main( int argc, char** argv ) {
    if ( argc > 2 ) {
        // Another screen size: app_test 1280 720.
        W = std::atoi( argv[1] ), H = std::atoi( argv[2] );
        const std::string name = "size-" + std::string( argv[1] ) + "x" + argv[2];
        CHECK( yuana3d_host::start( W, H ) );
        to_title();
        const bool good = W >= 320 && H >= 270 && W * 5 <= H * 12 && H * 5 <= W * 12;
        CHECK( ( screen() == Screen::Title ) == good );
        tick( 60 );
        picture( ( name + "-title" ).c_str() );
        if ( good ) {
            press( SPACE );
            picture( ( name + "-choose" ).c_str() );
            yuana3d_host::finger( 1, W / 4, ( H > W ? H / 3 : H * 5 / 12 ), true ); // The first card.
            tick( 2 );
            yuana3d_host::finger( 1, W / 4, ( H > W ? H / 3 : H * 5 / 12 ), false );
            tick( 30 );
            CHECK( screen() == Screen::Walk && level() == 0 );
            yuana3d_host::finger( 2, W / 5, H * 2 / 3, true );
            tick( 2 );
            yuana3d_host::finger( 2, W / 5 + 20, H * 2 / 3 - 20, true );
            tick( 50 );
            picture( ( name + "-walk" ).c_str() );
            yuana3d_host::finger( 2, W / 5 + 20, H * 2 / 3 - 20, false );
            press( ESCAPE );
            CHECK( screen() == Screen::Paused );
            picture( ( name + "-pause" ).c_str() );
        }
        pass( "before: the screen size" );
        return 0;
    }

    if ( argc == 2 ) {
        // A new start with a file: a good one, one byte too many, or a wrong sum.
        const bool first = !std::strcmp( argv[1], "first" ), second = !std::strcmp( argv[1], "second" ), good = first || second || !std::strcmp( argv[1], "kept" );
        const size_t size = first ? OLD_SAVE_BYTES[0] : second ? OLD_SAVE_BYTES[1] : SAVE_BYTES;
        uint8_t bytes[SAVE_BYTES + 1]{ 'Y', '3', uint8_t( first ? 1 : second ? 2 : 3 ), 0x39, 5, 0, 0, 77, 0, 0, 0, 9, 0, 0, 0 };
        if ( !first ) bytes[18] = 11, bytes[19] = 0x2c, bytes[20] = 1; // The second level, 300 seconds.
        uint8_t sum = 0;
        for ( size_t i = 0; i + 1 < size; ++i ) sum = uint8_t( sum * 31 + bytes[i] );
        bytes[size - 1] = uint8_t( sum + !std::strcmp( argv[1], "broken" ) );
        CHECK( yuana3d_host::set_file( bytes, size + !std::strcmp( argv[1], "long" ) ) );
        CHECK( yuana3d_host::start( W, H ) );
        to_title();
        CHECK( screen() == Screen::Title );
        CHECK( record().metres == ( good ? 1337u : 0u ) && record().mangoes == ( good ? 77u : 0u ) && record().runs == ( good ? 9u : 0u ) );
        CHECK( record().levels[1].seconds == ( good && !first ? 300 : 0 ) && record().levels[1].mangoes == ( good && !first ? 11 : 0 ) && !record().levels[0].seconds );
        pass( "A3: the record is kept, and a damaged file is a new start" );
        return 0;
    }

    yuana3d_host::set_store( []( const void*, size_t ) { return may_write && ++written; } );
    CHECK( yuana3d_host::start( W, H ) );
    to_title();
    CHECK( screen() == Screen::Title );
    swipes();
    pausing();
    records();
    sounds();
    sticks();
    choices();
    pictures();
    return 0;
}
