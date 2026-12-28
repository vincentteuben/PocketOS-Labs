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

constexpr int SPACE = 44, ENTER = 40, ESCAPE = 41, KEY_M = 16, RIGHT = 79;

void to_title() {
    for ( int i = 0; i < 900 && ( yuana3d_host::home_state() != 0 || ( screen() != Screen::Title && screen() != Screen::WrongSize ) ); ++i ) tick();
    tick( 60 ); // The launcher first slides away; until then the app is hidden and takes no presses.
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
    press( SPACE );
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

void pictures() {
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
            tick( 130 );
            CHECK( screen() == Screen::Play );
            picture( ( name + "-play" ).c_str() );
            press( ESCAPE );
            picture( ( name + "-pause" ).c_str() );
        }
        pass( "before: the screen size" );
        return 0;
    }

    if ( argc == 2 ) {
        // A new start with a file: a good one, one byte too many, or a wrong sum.
        const bool good = !std::strcmp( argv[1], "kept" );
        uint8_t bytes[SAVE_BYTES + 1]{ 'Y', '3', 1, 0x39, 5, 0, 0, 77, 0, 0, 0, 9, 0, 0, 0 };
        uint8_t sum = 0;
        for ( size_t i = 0; i + 1 < SAVE_BYTES; ++i ) sum = uint8_t( sum * 31 + bytes[i] );
        bytes[SAVE_BYTES - 1] = uint8_t( sum + !std::strcmp( argv[1], "broken" ) );
        CHECK( yuana3d_host::set_file( bytes, SAVE_BYTES + !std::strcmp( argv[1], "long" ) ) );
        CHECK( yuana3d_host::start( W, H ) );
        to_title();
        CHECK( screen() == Screen::Title );
        CHECK( record().metres == ( good ? 1337u : 0u ) && record().mangoes == ( good ? 77u : 0u ) && record().runs == ( good ? 9u : 0u ) );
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
    pictures();
    return 0;
}
