//
//  PocketOS Labs - CASIBARI inside the real PocketOS, without a window
//  Plays with keys and fingers and writes a picture of each screen.
//

// Includes
#include "../src/apps/casibari/casibari.h"
#include "../src/casibari_host/host.h"
#include "casibari/solutions.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace casibari_host;

namespace {

uint32_t now = 0;
int checks = 0, failures = 0;
std::string folder;

void check( bool good, const char* what ) {
    ++checks;
    if ( good ) return;
    ++failures;
    std::printf( "FAIL: %s\n", what );
}

int loudest = 0;

void run( int ms ) {
    for ( int t = 0; t < ms; t += 16 ) {
        step( now += 16 );
        const auto* pcm = pull();
        for ( std::size_t i = 0; i < BLOCK * 2; ++i ) loudest = std::max( loudest, std::abs( int( pcm[i] ) ) );
    }
}

void picture( const char* name ) {
    std::FILE* out = std::fopen( ( folder + "/" + name + ".ppm" ).c_str(), "wb" );
    if ( !out ) return;
    std::fprintf( out, "P6 %d %d 255\n", WIDTH, HEIGHT );
    for ( int i = 0; i < WIDTH * HEIGHT; ++i ) {
        const int p = pixels()[i];
        const unsigned char rgb[3] = { uint8_t( ( p >> 11 ) * 255 / 31 ), uint8_t( ( p >> 5 & 63 ) * 255 / 63 ), uint8_t( ( p & 31 ) * 255 / 31 ) };
        std::fwrite( rgb, 1, 3, out );
    }
    std::fclose( out );
}

void tap( int x, int y ) { touch( x, y, true ); run( 80 ); touch( x, y, false ); run( 120 ); }

// Steers through a proven walk by watching the tick counter of the game.
void walk( const char* path, int stop = 0 ) {
    int last = casibari::game().now();
    for ( const char* p = path; *p && ( !stop || last < stop ); ++p ) {
        axes( *p == 'R' ? 1.f : *p == 'L' ? -1.f : 0.f, *p == 'D' ? 1.f : *p == 'U' ? -1.f : 0.f, 0, 0 );
        if ( *p == 'B' ) press( Key::Primary );
        for ( int i = 0; i < 40 && casibari::game().now() == last && casibari::game().status() == casibari::Status::Playing; ++i ) run( 16 );
        last = casibari::game().now();
    }
    axes( 0, 0, 0, 0 );
}

} // namespace

int main( int argc, char** argv ) {
    using casibari::View;
    using casibari::Status;
    folder = argc > 1 ? argv[1] : ".";

    check( start(), "PocketOS starts" );
    run( 9000 );
    check( ready() && casibari::view() == View::Menu, "the game opens by itself with the menu" );
    picture( "menu" );

    press( Key::Primary );
    run( 100 );
    check( casibari::view() == View::Play && casibari::level() == 0, "Enter opens the first field" );

    walk( CASIBARI_WALKS[0], 6 );
    picture( "play" );
    walk( CASIBARI_WALKS[0] + casibari::game().now() );
    check( casibari::game().status() == Status::Won, "keys play the first field to the end" );
    check( loudest > 3000, "there is sound" );
    run( 900 );
    picture( "won" );
    check( save_size() == 484 && casibari::best_ticks( 0 ) > 0, "the best time is saved" );

    press( Key::Primary );
    run( 100 );
    check( casibari::level() == 1, "Enter goes on to the next field" );

    // A finger: put it down anywhere, drag to the right and keep it there.
    const int x = casibari::game().player_x();
    touch( 600, 400, true ); run( 60 ); touch( 660, 404, true ); run( 500 );
    check( casibari::game().player_x() > x + 1, "dragging walks" );
    touch( 660, 404, false );
    run( 200 );
    const int rest = casibari::game().player_x();
    run( 400 );
    check( casibari::game().player_x() == rest, "letting go stops" );

    tap( 1100, 20 );
    check( casibari::game().player_x() == x, "the button starts the field again" );
    tap( 1220, 20 );
    check( casibari::view() == View::Menu, "the other button opens the menu" );

    tap( 860, 550 );
    check( casibari::view() == View::Play && casibari::level() == 10, "tapping a field opens it" );
    run( 500 );
    picture( "big" );

    // Field nine with dynamite, up to the first blast.
    press( Key::Secondary ); run( 100 );
    tap( 1100, 440 );
    check( casibari::level() == 8, "field nine" );
    bool blast = false;
    int last = 0;
    for ( const char* p = CASIBARI_WALKS[8]; *p && !blast; ++p ) {
        const char one[2] = { *p, 0 };
        walk( one );
        for ( int j = 0; j < casibari::game().height(); ++j )
            for ( int i = 0; i < casibari::game().width(); ++i )
                blast |= casibari::game().at( i, j ).kind == casibari::Kind::Blast;
        last = casibari::game().now();
    }
    run( 150 );
    check( blast && last > 0, "the dynamite goes off" );
    picture( "blast" );

    press( Key::Reset ); run( 100 );
    check( casibari::game().now() < 5, "R starts again" );

    // Under the falling stones of field two, standing still.
    press( Key::Secondary ); run( 100 );
    tap( 860, 200 );
    check( casibari::level() == 1, "field two" );
    for ( int i = 0; i < 60 && casibari::game().status() == Status::Playing; ++i ) {
        axes( i % 9 < 6 ? 1.f : 0.f, i % 9 < 6 ? 0.f : 1.f, 0, 0 );
        run( 120 );
        axes( 0, 0, 0, 0 );
        run( 240 );
    }
    if ( casibari::game().status() == Status::Dead ) { run( 1300 ); picture( "dead" ); }

    // One field of every other page: open it by its tab, play it, look at it.
    for ( const int n : { 12, 25, 37, 57 } ) {
        press( Key::Secondary ); run( 100 );
        tap( 560 + n / 12 * 150, 120 );
        check( casibari::selected() / 12 == n / 12, "a tab turns the page" );
        if ( n == 12 ) picture( "page" );
        tap( 600 + n % 3 * 253, 200 + n % 12 / 3 * 116 );
        check( casibari::view() == View::Play && casibari::level() == n, "the field opens" );
        press( Key::Reset ); run( 48 );     // the walk starts at tick zero
        const std::string path = CASIBARI_WALKS[n];
        const int half = int( path.size() ) * 2 / 3;
        walk( path.c_str(), half );
        picture( ( "field" + std::to_string( n + 1 ) ).c_str() );
        walk( path.c_str() + casibari::game().now() );
        check( casibari::game().status() == Status::Won, "keys play it to the end" );
        run( 600 );
    }

    // Promise 20: the Hap button, with two thumbs and with one.
    using casibari::Kind;
    press( Key::Secondary ); run( 100 );
    tap( 560, 120 ); tap( 600, 200 );
    const auto again = [&] { press( Key::Reset ); run( 60 ); };
    const auto drag = [&]( int dx, int dy ) { touch( 700, 400, true ); run( 40 ); touch( 700 + dx, 400 + dy, true ); run( 500 ); };
    const auto lift = [&] { touch( 700, 400, false ); run( 200 ); };
    const auto at = [&]( int dx, int dy ) { return casibari::game().at( casibari::game().player_x() + dx, casibari::game().player_y() + dy ).kind; };
    const auto& g = casibari::game();
    again();
    const int hx = g.player_x(), hy = g.player_y();
    check( casibari::on_bite_button( 92, 608 ) && !casibari::on_bite_button( 700, 400 ), "20: the button is there after a touch" );
    casibari::bite_button( true ); drag( 70, 0 );
    check( g.player_x() == hx && at( 1, 0 ) == Kind::Empty, "20: holding it, a drag eats and stays" );
    picture( "hap" );
    casibari::bite_button( false ); run( 500 );
    check( g.player_x() == hx, "20: letting go of it first does not walk" );
    lift(); drag( 70, 0 ); lift();
    check( g.player_x() > hx, "20: the next drag walks" );

    again();
    casibari::bite_button( true ); run( 100 ); casibari::bite_button( false );
    drag( 0, 70 ); lift();
    check( g.player_y() == hy && at( 0, 1 ) == Kind::Empty, "20: a short tap locks it" );
    casibari::bite_button( true ); run( 100 ); casibari::bite_button( false );
    drag( 0, 70 ); lift();
    check( g.player_y() > hy, "20: another tap frees it" );

    again();
    tap( 92, 608 ); drag( 0, 70 ); lift();
    check( g.player_y() == hy && at( 0, 1 ) == Kind::Empty, "20: with one finger as well" );
    tap( 92, 608 ); drag( 0, 70 ); lift();
    check( g.player_y() > hy, "20: and off again" );

    std::printf( "CASIBARI app: %d checks, %d failed\n", checks, failures );
    return failures ? 1 : 0;
}
