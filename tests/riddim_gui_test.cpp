//
//  PocketOS Labs - RIDDIM real PocketOS/PocketGUI integration tests
//

// Includes
#include "../src/riddim_host/host.h"
#include "../src/apps/riddim_live/app.h"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>

using namespace riddim_live;
using namespace riddim_host;

static uint32_t now = 0;

static void tick( unsigned n = 4, bool audio = false ) {
    for ( unsigned i = 0; i < n; ++i ) {
        now += 34;
        step( now );
        if ( audio ) for ( int block = 0; block < 6; ++block ) pull();
    }
}

static void tap( int x, int y ) {
    touch( x, y, true );
    tick( 2, true );
    touch( x, y, false );
    tick( 3, true );
}

static void drag( int x, int y, int dx ) {
    touch( x, y, true );
    tick( 2, true );
    for ( int n = 1; n <= 6; ++n ) {
        touch( x + dx * n / 6, y, true );
        tick( 1, true );
    }
    touch( x + dx, y, false );
    tick( 4, true );
}

static void screenshot( const char* name ) {
    auto* out = fopen( name, "wb" );
    assert( out );
    fprintf( out, "P6\n%d %d\n255\n", WIDTH, HEIGHT );
    for ( int i = 0; i < WIDTH * HEIGHT; ++i ) {
        const uint16_t v = pixels()[i];
        const uint8_t rgb[] = { uint8_t( ( ( v >> 11 ) & 31 ) * 255 / 31 ),
            uint8_t( ( ( v >> 5 ) & 63 ) * 255 / 63 ), uint8_t( ( v & 31 ) * 255 / 31 ) };
        fwrite( rgb, 1, 3, out );
    }
    fclose( out );
}

int main() {
    assert( start() );
    tick( 230 );
    assert( ready() && frames() > 0 && view() == 3 );
    constexpr uint16_t masks[] = { 0x1111, 0x0101, 0x4444, 0xffff };
    for ( unsigned i = 0; i < 4; ++i ) assert( state().track( i ).steps == masks[i] );
    assert( state().bpm() == 132 && !state().playing() );

    // Show exact native RGB565 frames in both theme states.
    screenshot( "build/riddim/theme-a.ppm" );
    const std::vector<uint16_t> before( pixels(), pixels() + WIDTH * HEIGHT );
    tap( 860, 30 );
    tick( 25, true );
    screenshot( "build/riddim/theme-b.ppm" );
    unsigned different = 0;
    for ( int i = 0; i < WIDTH * HEIGHT; ++i ) different += before[i] != pixels()[i];
    assert( different > WIDTH * HEIGHT / 3 );

    // Start through the real touch pipeline, then adjust the open hat.
    tap( 365, 30 );
    assert( state().playing() );
    bool audible = false;
    for ( unsigned i = 0; i < 80; ++i ) {
        const auto* pcm = pull();
        for ( unsigned s = 0; s < BLOCK * 2; ++s ) audible |= pcm[s] != 0;
    }
    assert( audible );

    // Pattern, instrument editor and bank share one live engine.
    tap( 253, 263 ); // Clap step 2
    assert( state().playing() && state().track( 1 ).steps == ( masks[1] ^ 2 ) );
    tap( 580, 76 );
    assert( selected() == 2 );
    tap( 493, 510 );
    assert( state().playing() && view() == 0 && selected() == 2 );
    screenshot( "build/riddim/theme-synth.ppm" );
    const float cutoff = state().track( 2 ).patch[Cutoff];
    drag( 774, 280, -30 );
    assert( state().playing() && state().track( 2 ).patch[Cutoff] < cutoff );

    tap( 110, 510 );
    assert( view() == 2 );
    tap( 700, 212 );
    assert( state().playing() && state().track( 2 ).preset == 1 && view() == 0 );

    tap( 350, 510 );
    assert( view() == 1 );
    tap( 510, 451 );
    assert( state().count() == 5 && state().playing() && selected() == 4 );
    tap( 493, 510 );
    assert( view() == 3 );
    tap( 207, 204 );
    assert( state().track( 4 ).steps & 1 );
    tap( 75, 450 ); // Previous track page also selects its first instrument.
    assert( selected() == 0 && state().track( 1 ).steps == ( masks[1] ^ 2 ) );
    tap( 493, 510 );
    assert( view() == 0 && state().playing() );
    tap( 493, 510 );
    assert( view() == 3 && state().playing() );
    tap( 366, 30 );
    assert( !state().playing() );

    // HOME is the real launcher, not a web view.
    tap( 40, 30 );
    tick( 25 );
    assert( !ready() );

    puts( "RIDDIM PocketGUI FAST PASS: native boot and RGB565 light/dark, real touch knob, live preset, add track, pattern, PCM, HOME" );
    return 0;
}
