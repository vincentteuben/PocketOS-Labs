//
//  PocketOS Labs - YUANA - WebAssembly bridge
//

// Includes
#include "host.h"
#include "../apps/yuana/yuana.h"
#include <emscripten.h>

// The page keeps progress in its own storage and tells whether that worked.
EM_JS( int, keep_file, ( const uint8_t* data, int size ), {
    return Module.keepFile && Module.keepFile( HEAPU8.slice( data, data + size ) ) ? 1 : 0;
} );

extern "C" {

EMSCRIPTEN_KEEPALIVE int yuana_start( int w, int h ) {
    yuana_host::set_store( []( const void* data, size_t size ) {
        return keep_file( static_cast<const uint8_t*>( data ), int( size ) ) != 0;
    } );
    return yuana_host::start( w, h );
}
EMSCRIPTEN_KEEPALIVE int yuana_home_state() { return yuana_host::home_state(); }
EMSCRIPTEN_KEEPALIVE int yuana_toggle_home() { return yuana_host::toggle_home(); }
EMSCRIPTEN_KEEPALIVE void yuana_step( double ms ) { yuana_host::step( uint32_t( ms ) ); }
EMSCRIPTEN_KEEPALIVE const uint16_t* yuana_pixels() { return yuana_host::pixels(); }
EMSCRIPTEN_KEEPALIVE uint32_t yuana_frames() { return yuana_host::frames(); }
EMSCRIPTEN_KEEPALIVE const int16_t* yuana_pcm() { return yuana_host::pull(); }
EMSCRIPTEN_KEEPALIVE void yuana_finger( uint32_t id, int x, int y, int down ) { yuana_host::finger( id, x, y, down != 0 ); }
EMSCRIPTEN_KEEPALIVE void yuana_key( int code, int down ) { yuana_host::key( uint16_t( code ), down != 0 ); }
EMSCRIPTEN_KEEPALIVE void yuana_pad( int there, uint32_t buttons, int left_x, int left_y ) {
    yuana_host::pad( there != 0, buttons, left_x, left_y );
}
EMSCRIPTEN_KEEPALIVE void yuana_let_go() { yuana_host::let_go(); }

// Progress: the page gives what it kept before the start.
EMSCRIPTEN_KEEPALIVE uint8_t* yuana_file_buffer() {
    static uint8_t buffer[yuana_host::FILE_CAPACITY];
    return buffer;
}
EMSCRIPTEN_KEEPALIVE int yuana_file_set( int size ) { return size >= 0 && yuana_host::set_file( yuana_file_buffer(), size_t( size ) ); }

// Only to look at, for the page and its test.
EMSCRIPTEN_KEEPALIVE int yuana_screen() { return int( yuana::screen() ); }
EMSCRIPTEN_KEEPALIVE int yuana_x() { return yuana::game().x / yuana::ONE; }
EMSCRIPTEN_KEEPALIVE int yuana_y() { return yuana::game().y / yuana::ONE; }
EMSCRIPTEN_KEEPALIVE uint32_t yuana_game_steps() { return yuana::game().steps; }
EMSCRIPTEN_KEEPALIVE int yuana_finished( int n ) { return yuana::finished( n ); }
EMSCRIPTEN_KEEPALIVE int yuana_save_failed() { return yuana::save_failed(); }

} // extern "C"
