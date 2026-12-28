//
//  PocketOS Labs - YUANA - tests of the app rules A1..A6
//
//  The real PocketOS Core with launcher, a virtual screen, fingers and keys.
//

// Includes
#include "check.h"
#include "routes.h"
#include "../../src/apps/yuana/levels.h"
#include "../../src/apps/yuana/sound.h"
#include "../../src/apps/yuana/view.h"
#include "../../src/apps/yuana/yuana.h"
#include "../../src/yuana_host/host.h"
#include "pocketos/contracts/Audio.h"
#include "pocketos/contracts/Gamepad.h"
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

using namespace yuana;

namespace {

constexpr int W = 960, H = 540;
uint32_t now = 0;
double exact = 0;
bool may_write = true;
int written = 0;

void tick( int pictures = 1 ) {
    for ( int i = 0; i < pictures; ++i ) {
        exact += 1000.0 / 60;
        now = uint32_t( exact );
        yuana_host::step( now );
    }
}

// Pictures of 16 ms are shorter than a step of the game, so none of them holds two.
void short_tick() {
    now += 16;
    exact = now;
    yuana_host::step( now );
}

void press( int key, int pictures = 2 ) {
    yuana_host::key( uint16_t( key ), true );
    tick( pictures );
    yuana_host::key( uint16_t( key ), false );
    tick( 2 );
}

void picture( const char* name ) {
    FILE* out = std::fopen( ( std::string( "build/yuana/" ) + name + ".ppm" ).c_str(), "wb" );
    CHECK( out );
    std::fprintf( out, "P6\n%d %d\n255\n", yuana_host::width(), yuana_host::height() );
    for ( int i = 0; i < yuana_host::width() * yuana_host::height(); ++i ) {
        const uint16_t v = yuana_host::pixels()[i];
        const uint8_t rgb[]{ uint8_t( ( v >> 11 ) * 255 / 31 ), uint8_t( ( v >> 5 & 63 ) * 255 / 63 ), uint8_t( ( v & 31 ) * 255 / 31 ) };
        std::fwrite( rgb, 1, 3, out );
    }
    std::fclose( out );
}

// How often a colour is on the screen, given as 0xrrggbb.
int count( uint32_t colour ) {
    const uint16_t wanted = rgb565( hex( colour ) );
    return int( std::count( yuana_host::pixels(), yuana_host::pixels() + W * H, wanted ) );
}

int loudest( int blocks ) {
    int most = 0;
    for ( int n = 0; n < blocks; ++n ) {
        const int16_t* data = yuana_host::pull();
        for ( size_t i = 0; i < yuana_host::BLOCK * Audio::CHANNELS; ++i ) most = std::max( most, std::abs( int( data[i] ) ) );
    }
    return most;
}

constexpr int SPACE = 44, ENTER = 40, ESCAPE = 41, RIGHT = 79, KEY_M = 16;

// Plays the recorded route through the real keyboard, one step per picture.
void play_route( int number ) {
    int held = 0;
    for ( const char* sign = ROUTES[number]; *sign && screen() == Screen::Play; ++sign ) {
        for ( int i = 0; i < 6 && screen() == Screen::Play; ++i ) {
            const int next = *sign - 'a';
            for ( int bit = 0; bit < 3; ++bit )
                if ( ( next ^ held ) >> bit & 1 ) yuana_host::key( uint16_t( bit == 0 ? 80 : bit == 1 ? RIGHT : SPACE ), next >> bit & 1 );
            held = next;
            // Wait for exactly one step.
            const uint32_t before = game().steps;
            for ( int guard = 0; game().steps == before && screen() == Screen::Play; ++guard ) {
                CHECK( guard < 5 );
                short_tick();
            }
            CHECK( game().steps <= before + 1 );
        }
    }
    for ( const int key : { 80, RIGHT, SPACE } ) yuana_host::key( uint16_t( key ), false );
    tick( 30 );
}

} // namespace


int main( int argc, char** argv ) {
    if ( argc > 2 ) {
        // Only the pictures of another screen size: app_test 1280 720.
        const int w = std::atoi( argv[1] ), h = std::atoi( argv[2] );
        CHECK( yuana_host::start( w, h ) );
        for ( int i = 0; i < 900 && screen() != Screen::Title && screen() != Screen::WrongSize; ++i ) tick();
        const bool good = w >= 480 && w <= 1280 && h >= 270 && h <= 960 && h * 4 <= w * 3;
        CHECK( ( screen() == Screen::Title ) == good );
        tick( 60 );
        picture( ( "size-" + std::string( argv[1] ) + "x" + argv[2] + "-title" ).c_str() );
        if ( good ) {
            press( SPACE );
            picture( ( "size-" + std::string( argv[1] ) + "x" + argv[2] + "-map" ).c_str() );
            press( SPACE );
            tick( 40 );
            CHECK( screen() == Screen::Play );
            yuana_host::finger( 1, w / 3, h - 20, true );
            tick( 30 );
            picture( ( "size-" + std::string( argv[1] ) + "x" + argv[2] + "-play" ).c_str() );
        }
        pass( "before: the screen size" );
        return 0;
    }

    if ( argc == 2 ) {
        // A new start with a file: "kept" is a good one, "long" has a byte too many,
        // "old" is from version 1.0 with its four levels.
        const bool good = argv[1][0] == 'k', old = argv[1][0] == 'o';
        const size_t size = old ? 8 : SAVE_BYTES;
        uint8_t bytes[SAVE_BYTES + 1]{ 'Y', 'U', uint8_t( old ? 1 : 2 ), 128 | 5, 128 | 7 | 8, 0, 0 };
        if ( old ) bytes[5] = 128 | 2, bytes[6] = 128 | 1;
        uint8_t sum = 0;
        for ( size_t i = 0; i + 1 < size; ++i ) sum = uint8_t( sum * 31 + bytes[i] );
        bytes[size - 1] = sum;
        CHECK( yuana_host::set_file( bytes, size + ( argv[1][0] == 'l' ) ) );
        CHECK( yuana_host::start( W, H ) );
        for ( int i = 0; i < 900 && screen() != Screen::Title; ++i ) tick();
        if ( old ) {
            // Palm Beach, Arikok, Fontein and Alto Vista are what they were. After each of them the next is open.
            const int places[]{ 0, 3, 6, 11 };
            const unsigned flowers[]{ 5, 7, 2, 1 };
            int done = 0;
            for ( int i = 0; i < 4; ++i ) CHECK( finished( places[i] ) && saved_flowers( places[i] ) == flowers[i] );
            for ( int n = 0; n < LEVELS; ++n ) {
                done += finished( n );
                CHECK( !saved_gold( n ) );
            }
            CHECK( done == 4 );
            for ( const int n : { 0, 1, 3, 4, 6, 7, 11 } ) CHECK( open_level( n ) );
            for ( const int n : { 2, 5, 8, 9, 10, 12 } ) CHECK( !open_level( n ) );
            pass( "A3: progress of version 1.0 is kept" );
            return 0;
        }
        CHECK( saved_gold( 1 ) == good && !saved_gold( 0 ) );
        CHECK( finished( 0 ) == good && finished( 1 ) == good && !finished( 2 ) );
        CHECK( saved_flowers( 0 ) == ( good ? 5u : 0u ) && saved_flowers( 1 ) == ( good ? 7u : 0u ) );
        pass( good ? "A3: a new start reads what was kept" : "A3: a file of another size is a new start" );
        return 0;
    }

    yuana_host::set_store( []( const void*, size_t ) { written += may_write; return may_write; } );
    CHECK( yuana_host::start( W, H ) );
    CHECK( screen() == Screen::Loading );

    {
        // A damaged file is a new start.
        const uint8_t damaged[]{ 'Y', 'U', 1, 0x87, 0x87, 0x87, 0x87, 0x01 };
        CHECK( yuana_host::set_file( damaged, sizeof( damaged ) ) );
        for ( int i = 0; i < 900 && screen() != Screen::Title; ++i ) tick();
        CHECK( screen() == Screen::Title );
        for ( int n = 0; n < LEVELS; ++n ) CHECK( !finished( n ) && saved_flowers( n ) == 0 && open_level( n ) == ( n == 0 ) );
        tick( 60 );
        picture( "title" );
        press( SPACE );
        CHECK( screen() == Screen::Map );
        tick( 20 );
        picture( "map" );

        // The second level is still closed.
        press( RIGHT );
        press( SPACE );
        CHECK( screen() == Screen::Map );
        press( 80 );
        press( ENTER );
        CHECK( screen() == Screen::Play && level_number() == 0 );
        pass( "A3: a damaged file is a new start" );
    }

    {
        tick( 30 );
        const int32_t x = game().x;
        yuana_host::finger( 7, 200, 480, true ); // To the right.
        tick( 20 );
        CHECK( game().x > x && game().on_ground );
        picture( "fingers" );
        yuana_host::finger( 9, 860, 460, true ); // And jump.
        tick( 6 );
        CHECK( !game().on_ground && game().vy < 0 && game().vx > 0 );
        yuana_host::finger( 9, 860, 460, false );
        const int32_t before = game().x;
        tick( 10 );
        CHECK( game().x > before && game().vx > 0 );
        // The same finger slides to the other button.
        yuana_host::finger( 7, 60, 480, true );
        tick( 30 );
        CHECK( game().vx < 0 );
        yuana_host::finger( 7, 60, 480, false );
        tick( 60 );
        CHECK( game().vx == 0 && game().on_ground );

        // A very short tap, between two pictures, is still a jump.
        yuana_host::finger( 12, 860, 460, true );
        yuana_host::finger( 12, 860, 460, false );
        tick( 4 );
        CHECK( game().vy < 0 );
        tick( 80 );
        // Twice on the same number, as browsers do.
        yuana_host::finger( 12, 860, 460, true );
        tick( 3 );
        yuana_host::finger( 12, 860, 460, false );
        tick( 80 );
        CHECK( game().on_ground );

        // A gamepad does the same.
        yuana_host::pad( true, Gamepad::Right, 0 );
        tick( 20 );
        CHECK( game().vx > 0 );
        yuana_host::pad( true, Gamepad::A, -30000 );
        tick( 20 );
        CHECK( game().vx < 0 && !game().on_ground );
        yuana_host::pad( true, 0, 0 );
        tick( 80 );
        CHECK( game().vx == 0 && game().on_ground );
        yuana_host::pad( true, Gamepad::Start, 0 );
        tick( 3 );
        CHECK( screen() == Screen::Paused );
        yuana_host::pad( true, 0, 0 );
        tick( 3 );
        yuana_host::pad( true, Gamepad::A, 0 );
        tick( 3 );
        CHECK( screen() == Screen::Play );
        yuana_host::pad( false, 0, 0 );
        tick( 10 );
        pass( "A1: two fingers at the same time" );
    }

    {
        // PULSE, pulled down from the upper edge. The finger is not a game button on its way.
        tick( 60 );
        const auto pull = [&]( int from, int to ) {
            yuana_host::finger( 3, 700, from, true );
            tick( 3 );
            for ( int i = 1; i <= 8; ++i ) yuana_host::finger( 3, 700, from + ( to - from ) * i / 8, true ), tick();
            yuana_host::finger( 3, 700, to, false );
            tick( 60 );
        };
        const int32_t stood = game().x, height = game().y;
        pull( 2, 400 );
        CHECK( screen() == Screen::Paused && game().x == stood && game().y == height );
        const uint32_t under = game().steps;
        picture( "pulse" );
        // Everywhere where the menu of the game has a button.
        for ( const int x : { 350, 600, 920 } )
            for ( const int y : { 392, 40 } ) {
                yuana_host::finger( 4, x, y, true );
                tick( 4 );
                yuana_host::finger( 4, x, y, false );
                tick( 4 );
                CHECK( screen() == Screen::Paused && game().steps == under );
            }
        press( ENTER );
        CHECK( screen() == Screen::Paused && game().steps == under );
        pull( 538, 100 );
        CHECK( screen() == Screen::Paused );
        // Back with the jump button: she does not jump before it is pressed again.
        yuana_host::key( SPACE, true );
        tick( 12 );
        CHECK( screen() == Screen::Play && game().on_ground && game().steps > under );
        yuana_host::key( SPACE, false );
        tick( 2 );
        yuana_host::key( SPACE, true );
        tick( 4 );
        CHECK( !game().on_ground );
        yuana_host::key( SPACE, false );
        tick( 80 );

        // Losing the window.
        yuana_host::key( RIGHT, true );
        tick( 5 );
        CHECK( game().vx > 0 );
        CHECK( loudest( 200 ) > 500 );
        yuana_host::let_go();
        tick( 2 );
        CHECK( screen() == Screen::Paused );
        const uint32_t steps = game().steps;
        const int32_t x = game().x;
        loudest( 4 );
        CHECK( loudest( 40 ) == 0 );
        tick( 120 );
        CHECK( game().steps == steps && game().x == x );
        picture( "pause" );
        press( ESCAPE );
        CHECK( screen() == Screen::Play );
        tick( 60 );
        CHECK( game().steps > steps && game().vx == 0 ); // No key stays down.

        // Swipe up from the lower edge while paused: the launcher.
        press( ESCAPE );
        CHECK( screen() == Screen::Paused );
        const auto swipe = [&]( int from, int to ) {
            yuana_host::finger( 3, 480, from, true );
            tick( 3 );
            for ( int i = 1; i <= 8; ++i ) yuana_host::finger( 3, 480, from + ( to - from ) * i / 8, true ), tick();
            yuana_host::finger( 3, 480, to, false );
            tick( 60 );
        };
        const uint32_t at_home = game().steps;
        swipe( 538, 200 );
        CHECK( screen() == Screen::Paused && game().steps == at_home );
        CHECK( loudest( 20 ) == 0 );
        picture( "home" );
        // The launcher has the picture now, and the keys do nothing in the game.
        press( ESCAPE );
        CHECK( screen() == Screen::Paused && game().steps == at_home );
        pass( "A2: leaving pauses, nothing stays pressed" );
    }

    {
        // Back from the launcher: a tap on the second tile.
        for ( int y = 100; y < H - 40 && screen() == Screen::Paused; y += 60 )
            for ( int x = 60; x < W && screen() == Screen::Paused; x += 80 ) {
                yuana_host::finger( 4, x, y, true );
                tick( 5 );
                yuana_host::finger( 4, x, y, false );
                tick( 60 );
                press( ESCAPE );
            }
        CHECK( screen() == Screen::Play );
    }

    {
        // The buttons of version 2. A test may move Yuana; the app itself only shows the game.
        Game& moved = const_cast<Game&>( game() );
        const auto stand = [&] {
            moved.x = moved.rooms[0].in_column * TILE * ONE + 8 * ONE;
            moved.y = ( ( moved.rooms[0].in_row + 1 ) * TILE - BODY_H ) * ONE;
            moved.vx = moved.vy = 0;
            tick( 6 );
            CHECK( moved.at_burrow() && moved.room == -1 );
        };
        stand();
        picture( "burrow" );
        press( 81 );
        CHECK( moved.room == 0 );
        tick( 40 );
        picture( "secret" );
        press( 22 ); // The S key.
        CHECK( moved.room == -1 );
        // The same with a finger. The round button is only there on a burrow.
        const auto tap = [&]( int x, int y ) {
            yuana_host::finger( 6, x, y, true );
            tick( 3 );
            yuana_host::finger( 6, x, y, false );
            tick( 3 );
        };
        stand();
        tap( 142, 368 );
        CHECK( moved.room == 0 );
        tick( 40 );
        tap( 142, 368 );
        CHECK( moved.room == -1 );
        yuana_host::pad( true, 0, 0 );
        tick( 3 );
        stand();
        yuana_host::pad( true, Gamepad::Down, 0 );
        tick( 3 );
        yuana_host::pad( true, 0, 0 );
        CHECK( moved.room == 0 );
        tick( 40 );
        // The stick: up does nothing, down goes back.
        yuana_host::pad( true, 0, 0, 32767 );
        tick( 3 );
        CHECK( moved.room == 0 );
        yuana_host::pad( true, 0, 0, -32767 );
        tick( 3 );
        yuana_host::pad( true, 0, 0 );
        CHECK( moved.room == -1 );
        // A finger that was running already does not dive, and one that was jumping does not lick.
        moved.power = LongTongue;
        yuana_host::finger( 6, 150, 480, true );
        yuana_host::finger( 8, 860, 460, true );
        tick( 3 );
        stand();
        yuana_host::finger( 6, 150, 400, true );
        yuana_host::finger( 8, 754, 478, true );
        tick( 1 );
        CHECK( moved.room == -1 && moved.tongue_length() == 0 );
        yuana_host::finger( 6, 150, 400, false );
        yuana_host::finger( 8, 754, 478, false );
        tick( 80 );
        moved.power = Small;
        stand();
        press( 81 );
        CHECK( moved.room == 0 );
        tick( 40 );

        // The tongue: nothing without it, and with it by key, finger and gamepad.
        const auto out = [&] {
            int32_t most = 0;
            for ( int i = 0; i < 30; ++i ) tick(), most = std::max( most, moved.tongue_length() );
            CHECK( moved.tongue_length() == 0 );
            return most > 0;
        };
        for ( const bool have : { false, true } ) {
            moved.power = have ? LongTongue : Small;
            for ( const int key : { 27, 6, 225, 229 } ) {
                yuana_host::key( uint16_t( key ), true );
                yuana_host::key( uint16_t( key ), false );
                CHECK( out() == have );
            }
            yuana_host::pad( true, Gamepad::X, 0 );
            CHECK( out() == have );
            yuana_host::pad( true, 0, 0 );
            tick( 2 );
        }
        tick( 60 );
        CHECK( moved.on_ground );
        yuana_host::finger( 6, 754, 478, true );
        tick( 8 );
        CHECK( moved.tongue_length() > 0 && moved.on_ground ); // Not a jump.
        picture( "tongue" );
        yuana_host::finger( 6, 754, 478, false );
        yuana_host::pad( false, 0, 0 );
        tick( 60 );
        moved.power = Small;
        tap( 754, 478 );
        CHECK( !moved.on_ground && moved.tongue_length() == 0 ); // Without the tongue that place jumps.
        tick( 80 );
        pass( "A1: down and the tongue by key, finger and gamepad" );
    }

    {
        // Start again from the map, so that the route fits.
        press( ESCAPE );
        CHECK( screen() == Screen::Paused );
        yuana_host::finger( 5, 350, 392, true );
        tick( 4 );
        yuana_host::finger( 5, 350, 392, false );
        tick( 4 );
        CHECK( screen() == Screen::Map );

        may_write = false;
        // A route starts at the very first step, so nothing may happen in between.
        const auto open = []( int number ) {
            yuana_host::key( ENTER, true );
            for ( int i = 0; i < 5 && screen() == Screen::Map; ++i ) short_tick();
            CHECK( screen() == Screen::Play && level_number() == number && game().steps == 0 );
            yuana_host::key( ENTER, false );
        };
        open( 0 );
        play_route( 0 );
        CHECK( screen() == Screen::Won );
        CHECK( save_failed() && written == 0 );
        CHECK( count( 0xff9f8a ) > 50 && count( 0xa8f08a ) == 0 ); // "Bewaren lukte niet", not "Bewaard".
        picture( "won-not-saved" );
        // It can be played again and is kept in memory until the app closes.
        CHECK( finished( 0 ) && saved_flowers( 0 ) == 7 );
        pass( "A4: a failed save is told" );

        may_write = true;
        press( ENTER );
        CHECK( screen() == Screen::Map );
        press( ESCAPE );
        press( SPACE );
        bool carried = false;
        for ( int n = 1; n < LEVELS; ++n ) {
            open( n );
            if ( n == 1 ) const_cast<Game&>( game() ).gold = 1; // The routes do not visit the rooms.
            play_route( n );
            CHECK( screen() == Screen::Won && !save_failed() && written == n );
            CHECK( saved_gold( n ) == ( n == 1 ) && ( yuana_host::file_data()[3 + n] & 8 ) == ( n == 1 ? 8 : 0 ) );
            CHECK( finished( n ) && saved_flowers( n ) == 7 );
            CHECK( count( 0xa8f08a ) > 30 ); // "Bewaard" in green; the orange also is in the sky of the coast.
            const int power = game().power;
            press( ENTER );
            if ( n + 1 == LEVELS ) break;
            CHECK( screen() == Screen::Map );
            if ( power && !carried ) {
                // What she is goes along to the next level.
                open( n + 1 );
                CHECK( game().power == power );
                carried = true;
                press( ESCAPE );
                yuana_host::finger( 5, 350, 392, true );
                tick( 4 );
                yuana_host::finger( 5, 350, 392, false );
                tick( 4 );
                CHECK( screen() == Screen::Map );
            }
            // By the title, because the routes begin with a small Yuana.
            press( ESCAPE );
            CHECK( screen() == Screen::Title );
            press( SPACE );
        }
        CHECK( carried );
        CHECK( screen() == Screen::Ending );
        tick( 100 );
        picture( "ending" );
        press( ENTER );
        CHECK( screen() == Screen::Map );
        tick( 5 );
        picture( "map-done" );
        CHECK( yuana_host::file_size() == SAVE_BYTES );

        // Without hearts, and once more: a big Yuana begins small.
        press( ENTER );
        CHECK( screen() == Screen::Play );
        const_cast<Game&>( game() ).power = LongTongue;
        const_cast<Game&>( game() ).hearts = 0;
        tick( 40 );
        CHECK( screen() == Screen::Lost );
        press( ENTER );
        CHECK( screen() == Screen::Play && game().power == Small && game().hearts == MAX_HEARTS );
        press( ESCAPE );
        yuana_host::finger( 5, 350, 392, true );
        tick( 4 );
        yuana_host::finger( 5, 350, 392, false );
        tick( 4 );
        CHECK( screen() == Screen::Map );

        // Again without the golden mango: it is not lost.
        for ( int i = 0; i < 2; ++i ) press( 82 );
        press( 80 );
        for ( int i = 0; i < LEVELS; ++i ) press( 80 );
        press( ESCAPE );
        press( SPACE );
        press( RIGHT );
        open( 1 );
        play_route( 1 );
        CHECK( screen() == Screen::Won && game().gold == 0 && saved_gold( 1 ) && ( yuana_host::file_data()[4] & 8 ) );

        // The kept file is good: leaving and coming back reads it again.
        const auto* bytes = yuana_host::file_data();
        for ( int n = 0; n < LEVELS; ++n ) CHECK( ( bytes[3 + n] & ~8 ) == ( 128 | 7 ) );
        pass( "A3: finished levels and flowers are kept" );
    }

    {
        static_assert( Audio::SAMPLE_RATE == 44100 && Audio::CHANNELS == 2 );
        Sound sound;
        std::vector<int16_t> block( 512 );
        const auto peak = [&]( int blocks, uint32_t events ) {
            int most = 0;
            for ( int n = 0; n < blocks; ++n ) {
                if ( events ) sound.notice( events );
                sound.fill( block.data(), 256 );
                for ( const auto value : block ) most = std::max( most, std::abs( int( value ) ) );
            }
            return most;
        };
        CHECK( peak( 50, 0 ) == 0 ); // Silent until the game says so.
        sound.pause( false );
        for ( int n = 0; n <= THEMES; ++n ) {
            sound.tune( n );
            CHECK( peak( 1500, 0 ) > 2000 );
            // Everything at once, all the time: loud, but it never reaches the limit of 32000.
            CHECK( peak( 200, 0x3fffff ) < 32000 );
            // Two sides that are both there and not the same.
            int left = 0, right = 0, other = 0;
            for ( int i = 0; i < 400; ++i ) {
                sound.fill( block.data(), 256 );
                for ( size_t f = 0; f < 512; f += 2 ) {
                    left = std::max( left, std::abs( int( block[f] ) ) );
                    right = std::max( right, std::abs( int( block[f + 1] ) ) );
                    other = std::max( other, std::abs( block[f] - block[f + 1] ) );
                }
            }
            CHECK( left > 1000 && right > 1000 && other > 100 );
        }
        sound.mute( true );
        peak( 3, 0 );
        CHECK( peak( 100, 0x3fffff ) == 0 );
        sound.mute( false );
        CHECK( peak( 300, 0 ) > 1000 );
        sound.pause( true );
        peak( 3, 0 );
        CHECK( peak( 100, 0 ) == 0 );

        // And through PocketOS, with the M key.
        CHECK( loudest( 200 ) > 500 );
        press( KEY_M );
        loudest( 4 );
        CHECK( loudest( 100 ) == 0 );
        press( KEY_M );
        CHECK( loudest( 200 ) > 500 );
        pass( "A5: sound format, no clipping, silence" );
    }

    {
        static Art art;
        paint_figures( art, drawing_scale( H ) );
        std::vector<uint16_t> pixels( size_t( W ) * size_t( H ) + 2 * W, 0x1234 ), again;
        for ( int n = 0; n < LEVELS; ++n ) {
            paint_world( art.world[0], art.scale, level( n ).theme, W, H );
            static Game drawn, alone;
            CHECK( drawn.start( level( n ) ) && alone.start( level( n ) ) );
            View view;
            view.open( drawn, W, H );
            int step = 0;
            for ( const char* sign = ROUTES[n]; *sign; ++sign )
                for ( int i = 0; i < 6; ++i ) {
                    const int held = *sign - 'a';
                    const Buttons buttons{ ( held & 1 ) != 0, ( held & 2 ) != 0, ( held & 4 ) != 0 };
                    drawn.step( buttons );
                    alone.step( buttons );
                    view.step( drawn );
                    if ( ++step % 40 ) continue;
                    view.draw( { pixels.data() + W, W, H }, art, drawn );
                    if ( step % 400 == 0 ) {
                        again = pixels;
                        view.draw( { pixels.data() + W, W, H }, art, drawn );
                        CHECK( pixels == again );
                    }
                }
            CHECK( drawn.x == alone.x && drawn.y == alone.y && drawn.mangoes == alone.mangoes && drawn.steps == alone.steps );
            CHECK( drawn.state == State::Won && alone.state == State::Won );

            // And the secret rooms: in, a walk to both sides, and out.
            if ( !level( n ).room_count ) continue;
            CHECK( drawn.start( level( n ), LongTongue ) );
            view.open( drawn, W, H );
            paint_world( art.world[1], art.scale, drawn.rooms[0].theme, W, H );
            drawn.x = drawn.rooms[0].in_column * TILE * ONE + 8 * ONE;
            drawn.y = ( ( drawn.rooms[0].in_row + 1 ) * TILE - BODY_H ) * ONE;
            for ( int i = 0; i < 400; ++i ) {
                drawn.step( { i > 150 && i < 200, i > 200, i % 90 > 60, i == 10, i % 50 < 9 } );
                view.step( drawn );
                CHECK( i != 12 || drawn.room == 0 );
                if ( i % 7 == 0 ) view.draw( { pixels.data() + W, W, H }, art, drawn );
            }
        }
        for ( int i = 0; i < W; ++i ) CHECK( pixels[size_t( i )] == 0x1234 && pixels[pixels.size() - 1 - size_t( i )] == 0x1234 );
        pass( "A6: drawing changes nothing and stays inside the picture" );
    }

    return 0;
}
