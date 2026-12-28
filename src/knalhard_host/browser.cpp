//
//  PocketOS Labs - KNALHARD - WebAssembly bridge
//

// Includes
#include "host.h"
#include "../apps/knalhard/knalhard.h"
#include <emscripten.h>

// The page keeps progress in its own storage and tells whether that worked.
EM_JS( int, keep_file, ( const uint8_t* data, int size ), {
    return Module.keepFile && Module.keepFile( HEAPU8.slice( data, data + size ) ) ? 1 : 0;
} );

EM_JS( void, post_packet, ( const uint8_t* data, int size ), {
    if ( Module.postPacket ) Module.postPacket( HEAPU8.slice( data, data + size ) );
} );

extern "C" {

EMSCRIPTEN_KEEPALIVE int knalhard_start( int w, int h ) {
    knalhard_host::set_store( []( const void* data, size_t size ) {
        return keep_file( static_cast<const uint8_t*>( data ), int( size ) ) != 0;
    } );
    knalhard_host::set_post( []( const uint8_t* data, size_t size ) { post_packet( data, int( size ) ); } );
    return knalhard_host::start( w, h );
}
EMSCRIPTEN_KEEPALIVE int knalhard_home_state() { return knalhard_host::home_state(); }
EMSCRIPTEN_KEEPALIVE int knalhard_toggle_home() { return knalhard_host::toggle_home(); }
EMSCRIPTEN_KEEPALIVE void knalhard_step( double ms ) { knalhard_host::step( uint32_t( ms ) ); }
EMSCRIPTEN_KEEPALIVE const uint16_t* knalhard_pixels() { return knalhard_host::pixels(); }
EMSCRIPTEN_KEEPALIVE uint32_t knalhard_frames() { return knalhard_host::frames(); }
EMSCRIPTEN_KEEPALIVE const int16_t* knalhard_pcm() { return knalhard_host::pull(); }
EMSCRIPTEN_KEEPALIVE void knalhard_finger( uint32_t id, int x, int y, int down ) { knalhard_host::finger( id, x, y, down != 0 ); }
EMSCRIPTEN_KEEPALIVE void knalhard_key( int code, int down ) { knalhard_host::key( uint16_t( code ), down != 0 ); }
EMSCRIPTEN_KEEPALIVE void knalhard_pad( int there, uint32_t buttons, int left_x, int left_y, int right_x, int right_y ) {
    knalhard_host::pad( there != 0, buttons, left_x, left_y, right_x, right_y );
}
EMSCRIPTEN_KEEPALIVE void knalhard_let_go() { knalhard_host::let_go(); }

// Progress: the page gives what it kept before the start.
EMSCRIPTEN_KEEPALIVE uint8_t* knalhard_file_buffer() {
    static uint8_t buffer[knalhard_host::FILE_CAPACITY];
    return buffer;
}
EMSCRIPTEN_KEEPALIVE int knalhard_file_set( int size ) { return size >= 0 && knalhard_host::set_file( knalhard_file_buffer(), size_t( size ) ); }

// A mouse that is held by the page, and the triggers of a gamepad.
EMSCRIPTEN_KEEPALIVE void knalhard_mouse( int x, int y, int wheel, int left, int right ) { knalhard_host::mouse( x, y, wheel, left != 0, right != 0 ); }
EMSCRIPTEN_KEEPALIVE void knalhard_triggers( int left, int right ) { knalhard_host::triggers( left, right ); }

// The other player.
EMSCRIPTEN_KEEPALIVE int knalhard_wants_link() { return knalhard_host::wants_link(); }
EMSCRIPTEN_KEEPALIVE void knalhard_linked( int number ) { knalhard_host::linked( number ); }
EMSCRIPTEN_KEEPALIVE uint8_t* knalhard_packet_buffer() {
    static uint8_t buffer[512];
    return buffer;
}
EMSCRIPTEN_KEEPALIVE void knalhard_packet( int size ) {
    if ( size > 0 && size <= 512 ) knalhard_host::packet( knalhard_packet_buffer(), size_t( size ) );
}

// Only to look at, for the page and its test.
EMSCRIPTEN_KEEPALIVE int knalhard_screen() { return int( knalhard::screen() ); }
EMSCRIPTEN_KEEPALIVE int knalhard_together() { return knalhard::together(); }
EMSCRIPTEN_KEEPALIVE int knalhard_me() { return knalhard::me(); }
EMSCRIPTEN_KEEPALIVE uint32_t knalhard_steps() { return knalhard::fight().steps; }
EMSCRIPTEN_KEEPALIVE int knalhard_fighter( int who, int part ) {
    const auto& f = knalhard::fight().fighters[size_t( who & 1 )];
    return part == 0 ? f.at.x : part == 1 ? f.at.y : part == 2 ? f.at.z : part == 3 ? f.health : part == 4 ? f.points : part == 5 ? f.ammo[knalhard::Ratel] : part == 6 ? f.yaw : f.weapon;
}
EMSCRIPTEN_KEEPALIVE int knalhard_yaw() { return knalhard::looks_yaw(); }
EMSCRIPTEN_KEEPALIVE int knalhard_link_state() { return int( knalhard::link_state() ); }
EMSCRIPTEN_KEEPALIVE int knalhard_detail() { return knalhard::detail(); }
EMSCRIPTEN_KEEPALIVE int knalhard_save_failed() { return knalhard::save_failed(); }

} // extern "C"
