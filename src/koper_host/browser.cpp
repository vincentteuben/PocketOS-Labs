//
//  PocketOS Labs - Koper - browser functions
//

// Includes
#include "host.h"
#include "../apps/koper/koper.h"

#include <emscripten.h>

extern "C" {

EMSCRIPTEN_KEEPALIVE int koper_start( int width, int height ) {
    koper_host::has_file_picker( true );
    return koper_host::start( width, height );
}

EMSCRIPTEN_KEEPALIVE void koper_step( double now ) { koper_host::step( uint32_t( now ) ); }
EMSCRIPTEN_KEEPALIVE void koper_touch( int x, int y, int down ) { koper_host::touch( x, y, down != 0 ); }

EMSCRIPTEN_KEEPALIVE void koper_pinch( float factor, float x, float y ) {
    pocketos::koper::pinch( factor, x, y );
    koper_host::wake();
}

EMSCRIPTEN_KEEPALIVE void koper_pan( float dx, float dy ) {
    pocketos::koper::pan( dx, dy );
    koper_host::wake();
}

EMSCRIPTEN_KEEPALIVE void koper_cancel() { koper_host::cancel_touch(); }

EMSCRIPTEN_KEEPALIVE void koper_clear_files() { koper_host::clear_files(); }

EMSCRIPTEN_KEEPALIVE void koper_add_file( const char* name, const char* data, int size ) {
    koper_host::add_file( name, std::string( data, size_t( size ) ) );
}

EMSCRIPTEN_KEEPALIVE void koper_publish_files() { koper_host::publish_files(); }
EMSCRIPTEN_KEEPALIVE int koper_take_file_request() { return koper_host::take_file_request(); }

EMSCRIPTEN_KEEPALIVE const uint16_t* koper_pixels() { return koper_host::pixels(); }
EMSCRIPTEN_KEEPALIVE uint32_t koper_frames() { return koper_host::frames(); }

// Read out by screen readers, and used by the tests.
EMSCRIPTEN_KEEPALIVE const char* koper_situation() {
    static std::string words;
    words = pocketos::koper::situation();
    return words.c_str();
}

} // extern "C"
