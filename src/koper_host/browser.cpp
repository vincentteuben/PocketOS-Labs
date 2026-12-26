//
//  PocketOS Labs - RIZZISTA - browser functions
//

// Includes
#include "host.h"
#include "../apps/koper/koper.h"
#include "../apps/koper/studio.h"

#include <emscripten.h>

static std::vector<pocketos::koper::ProjectFile> saving;

extern "C" {

EMSCRIPTEN_KEEPALIVE void koper_studio( int enabled ) { pocketos::koper::enable_studio( enabled != 0 ); }
EMSCRIPTEN_KEEPALIVE void koper_studio_action( int action ) {
    pocketos::koper::studio_request( action );
    koper_host::wake();
}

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

EMSCRIPTEN_KEEPALIVE int koper_unsaved() { return pocketos::koper::unsaved(); }

EMSCRIPTEN_KEEPALIVE void koper_key( int code ) { koper_host::key( uint16_t( code ) ); }
EMSCRIPTEN_KEEPALIVE void koper_has_keyboard( int available ) { koper_host::has_keyboard( available != 0 ); }
EMSCRIPTEN_KEEPALIVE int koper_editing() { return koper_host::editing(); }

// The number of files to store, once after each Save.
EMSCRIPTEN_KEEPALIVE int koper_take_save() {
    saving.clear();
    return koper_host::take_save( saving ) ? int( saving.size() ) : 0;
}
EMSCRIPTEN_KEEPALIVE const char* koper_save_name( int index ) { return saving[size_t( index )].name.c_str(); }
EMSCRIPTEN_KEEPALIVE const char* koper_save_data( int index ) { return saving[size_t( index )].content.data(); }
EMSCRIPTEN_KEEPALIVE int koper_save_size( int index ) { return int( saving[size_t( index )].content.size() ); }
EMSCRIPTEN_KEEPALIVE void koper_finish_save( int saved, const char* message ) {
    saving.clear();
    koper_host::finish_save( saved != 0, message );
}

EMSCRIPTEN_KEEPALIVE const uint16_t* koper_pixels() { return koper_host::pixels(); }
EMSCRIPTEN_KEEPALIVE uint32_t koper_frames() { return koper_host::frames(); }

// Read out by screen readers, and used by the tests.
EMSCRIPTEN_KEEPALIVE const char* koper_situation() {
    static std::string words;
    words = pocketos::koper::situation();
    return words.c_str();
}

} // extern "C"
