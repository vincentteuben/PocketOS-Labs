//
//  PocketOS Labs - HELLYARD - WebAssembly bridge
//

// Includes
#include "host.h"
#include "../apps/hellyard/hellyard.h"
#include <emscripten.h>

// The page keeps progress in its own storage and tells whether that worked.
EM_JS( int, keep_file, ( const uint8_t* data, int size ), {
    return Module.keepFile && Module.keepFile( HEAPU8.slice( data, data + size ) ) ? 1 : 0;
} );

EM_JS( void, post_packet, ( const uint8_t* data, int size ), {
    if ( Module.postPacket ) Module.postPacket( HEAPU8.slice( data, data + size ) );
} );

extern "C" {

EMSCRIPTEN_KEEPALIVE int hellyard_start( int w, int h ) {
    hellyard_host::set_store( []( const void* data, size_t size ) {
        return keep_file( static_cast<const uint8_t*>( data ), int( size ) ) != 0;
    } );
    hellyard_host::set_post( []( const uint8_t* data, size_t size ) { post_packet( data, int( size ) ); } );
    return hellyard_host::start( w, h );
}
EMSCRIPTEN_KEEPALIVE uint16_t* hellyard_take_yard( int high, uint32_t layout ) { return hellyard::take_yard( high, layout ); }
EMSCRIPTEN_KEEPALIVE uint16_t* hellyard_take_sky( int wide, int high ) { return hellyard::take_sky( wide, high ); }
EMSCRIPTEN_KEEPALIVE void hellyard_expect_fields( int pictures ) { hellyard::expect_fields( pictures != 0 ); }
EMSCRIPTEN_KEEPALIVE int hellyard_wanted_field() { return hellyard::wanted_field(); }
EMSCRIPTEN_KEEPALIVE void hellyard_gives_field( int good ) { hellyard::gives_field( good != 0 ); }
EMSCRIPTEN_KEEPALIVE int hellyard_field_here() { return hellyard::field_here(); }
// Paints for some milliseconds; how much is done, of 100.
EMSCRIPTEN_KEEPALIVE int hellyard_prepare( double ms ) {
    const double until = emscripten_get_now() + ms;
    int done = 0;
    do done = hellyard::prepare(); while ( done < 100 && emscripten_get_now() < until );
    return done;
}
EMSCRIPTEN_KEEPALIVE int hellyard_home_state() { return hellyard_host::home_state(); }
EMSCRIPTEN_KEEPALIVE int hellyard_toggle_home() { return hellyard_host::toggle_home(); }
EMSCRIPTEN_KEEPALIVE void hellyard_step( double ms ) { hellyard_host::step( uint32_t( ms ) ); }
EMSCRIPTEN_KEEPALIVE const uint16_t* hellyard_pixels() { return hellyard_host::pixels(); }
EMSCRIPTEN_KEEPALIVE uint32_t hellyard_frames() { return hellyard_host::frames(); }
EMSCRIPTEN_KEEPALIVE const int16_t* hellyard_pcm() { return hellyard_host::pull(); }
EMSCRIPTEN_KEEPALIVE void hellyard_finger( uint32_t id, int x, int y, int down ) { hellyard_host::finger( id, x, y, down != 0 ); }
EMSCRIPTEN_KEEPALIVE void hellyard_key( int code, int down ) { hellyard_host::key( uint16_t( code ), down != 0 ); }
EMSCRIPTEN_KEEPALIVE void hellyard_pad( int there, uint32_t buttons, int left_x, int left_y, int right_x, int right_y ) {
    hellyard_host::pad( there != 0, buttons, left_x, left_y, right_x, right_y );
}
EMSCRIPTEN_KEEPALIVE void hellyard_let_go() { hellyard_host::let_go(); }

// Progress: the page gives what it kept before the start.
EMSCRIPTEN_KEEPALIVE uint8_t* hellyard_file_buffer() {
    static uint8_t buffer[hellyard_host::FILE_CAPACITY];
    return buffer;
}
EMSCRIPTEN_KEEPALIVE int hellyard_file_set( int size ) { return size >= 0 && hellyard_host::set_file( hellyard_file_buffer(), size_t( size ) ); }

// A mouse that is held by the page, and the triggers of a gamepad.
EMSCRIPTEN_KEEPALIVE void hellyard_mouse( int x, int y, int wheel, int left, int right ) { hellyard_host::mouse( x, y, wheel, left != 0, right != 0 ); }
EMSCRIPTEN_KEEPALIVE void hellyard_triggers( int left, int right ) { hellyard_host::triggers( left, right ); }

// The other player.
EMSCRIPTEN_KEEPALIVE int hellyard_wants_link() { return hellyard_host::wants_link(); }
EMSCRIPTEN_KEEPALIVE void hellyard_linked( int number ) { hellyard_host::linked( number ); }
EMSCRIPTEN_KEEPALIVE uint8_t* hellyard_packet_buffer() {
    static uint8_t buffer[512];
    return buffer;
}
EMSCRIPTEN_KEEPALIVE void hellyard_packet( int size ) {
    if ( size > 0 && size <= 512 ) hellyard_host::packet( hellyard_packet_buffer(), size_t( size ) );
}

// Only to look at, for the page and its test.
EMSCRIPTEN_KEEPALIVE int hellyard_screen() { return int( hellyard::screen() ); }
EMSCRIPTEN_KEEPALIVE int hellyard_together() { return hellyard::together(); }
EMSCRIPTEN_KEEPALIVE int hellyard_me() { return hellyard::me(); }
EMSCRIPTEN_KEEPALIVE uint32_t hellyard_steps() { return hellyard::fight().steps; }
EMSCRIPTEN_KEEPALIVE int hellyard_fighter( int who, int part ) {
    const auto& f = hellyard::fight().fighters[size_t( who & 1 )];
    return part == 0 ? f.at.x : part == 1 ? f.at.y : part == 2 ? f.at.z : part == 3 ? f.health : part == 4 ? f.points : part == 5 ? f.ammo[hellyard::Rattler] : part == 6 ? f.yaw : f.weapon;
}
EMSCRIPTEN_KEEPALIVE int hellyard_yaw() { return hellyard::looks_yaw(); }
EMSCRIPTEN_KEEPALIVE int hellyard_link_state() { return int( hellyard::link_state() ); }
EMSCRIPTEN_KEEPALIVE int hellyard_detail() { return hellyard::detail(); }
EMSCRIPTEN_KEEPALIVE int hellyard_save_failed() { return hellyard::save_failed(); }

} // extern "C"
