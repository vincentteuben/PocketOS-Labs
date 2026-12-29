//
//  PocketOS Labs - YUANA 3D - WebAssembly bridge
//

// Includes
#include "host.h"
#include "../apps/yuana3d/yuana3d.h"
#include <emscripten.h>

// The page keeps progress in its own storage and tells whether that worked.
EM_JS( int, keep_file, ( const uint8_t* data, int size ), {
    return Module.keepFile && Module.keepFile( HEAPU8.slice( data, data + size ) ) ? 1 : 0;
} );

extern "C" {

EMSCRIPTEN_KEEPALIVE int yuana3d_start( int w, int h ) {
    yuana3d_host::set_store( []( const void* data, size_t size ) {
        return keep_file( static_cast<const uint8_t*>( data ), int( size ) ) != 0;
    } );
    return yuana3d_host::start( w, h );
}
EMSCRIPTEN_KEEPALIVE int yuana3d_home_state() { return yuana3d_host::home_state(); }
EMSCRIPTEN_KEEPALIVE int yuana3d_toggle_home() { return yuana3d_host::toggle_home(); }
EMSCRIPTEN_KEEPALIVE void yuana3d_step( double ms ) { yuana3d_host::step( uint32_t( ms ) ); }
EMSCRIPTEN_KEEPALIVE const uint16_t* yuana3d_pixels() { return yuana3d_host::pixels(); }
EMSCRIPTEN_KEEPALIVE uint32_t yuana3d_frames() { return yuana3d_host::frames(); }
EMSCRIPTEN_KEEPALIVE const int16_t* yuana3d_pcm() { return yuana3d_host::pull(); }
EMSCRIPTEN_KEEPALIVE void yuana3d_finger( uint32_t id, int x, int y, int down ) { yuana3d_host::finger( id, x, y, down != 0 ); }
EMSCRIPTEN_KEEPALIVE void yuana3d_key( int code, int down ) { yuana3d_host::key( uint16_t( code ), down != 0 ); }
EMSCRIPTEN_KEEPALIVE void yuana3d_pad( int there, uint32_t buttons, int left_x, int left_y, int right_x, int right_y ) {
    yuana3d_host::pad( there != 0, buttons, left_x, left_y, right_x, right_y );
}
EMSCRIPTEN_KEEPALIVE void yuana3d_let_go() { yuana3d_host::let_go(); }

// Progress: the page gives what it kept before the start.
EMSCRIPTEN_KEEPALIVE uint8_t* yuana3d_file_buffer() {
    static uint8_t buffer[yuana3d_host::FILE_CAPACITY];
    return buffer;
}
EMSCRIPTEN_KEEPALIVE int yuana3d_file_set( int size ) { return size >= 0 && yuana3d_host::set_file( yuana3d_file_buffer(), size_t( size ) ); }

// Only to look at, for the page and its test.
EMSCRIPTEN_KEEPALIVE int yuana3d_screen() { return int( yuana3d::screen() ); }
EMSCRIPTEN_KEEPALIVE int yuana3d_lane() { return yuana3d::game().lane; }
EMSCRIPTEN_KEEPALIVE int yuana3d_height() { return yuana3d::game().y; }
EMSCRIPTEN_KEEPALIVE int yuana3d_ducking() { return yuana3d::game().duck; }
EMSCRIPTEN_KEEPALIVE int yuana3d_way() { return yuana3d::game().way; }
EMSCRIPTEN_KEEPALIVE uint32_t yuana3d_game_steps() { return yuana3d::game().steps; }
EMSCRIPTEN_KEEPALIVE int yuana3d_level() { return yuana3d::level(); }
EMSCRIPTEN_KEEPALIVE int yuana3d_walk( int part ) {
    const auto& w = yuana3d::walk();
    return part == 0 ? w.at.x : part == 1 ? w.at.y : part == 2 ? w.at.z : w.mangoes;
}
EMSCRIPTEN_KEEPALIVE double yuana3d_turned() { return yuana3d::view_turned(); }
EMSCRIPTEN_KEEPALIVE int yuana3d_record() { return int( yuana3d::record().metres ); }
EMSCRIPTEN_KEEPALIVE int yuana3d_save_failed() { return yuana3d::save_failed(); }

} // extern "C"
