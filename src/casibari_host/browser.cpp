//
//  PocketOS Labs - CASIBARI WebAssembly bridge
//

// Includes
#include "host.h"
#include "../apps/casibari/casibari.h"
#include <array>
#include <emscripten.h>

using namespace casibari_host;

namespace {
std::array<uint8_t, SAVE_CAPACITY> upload{};
}

extern "C" {

EMSCRIPTEN_KEEPALIVE int casibari_start() { return start(); }
EMSCRIPTEN_KEEPALIVE int casibari_home_state() { return casibari_host::home_state(); }
EMSCRIPTEN_KEEPALIVE int casibari_toggle_home() { return casibari_host::toggle_home(); }
EMSCRIPTEN_KEEPALIVE void casibari_step( double ms ) { step( uint32_t( ms ) ); }
EMSCRIPTEN_KEEPALIVE void casibari_touch( int x, int y, int down ) { touch( x, y, down != 0 ); }
EMSCRIPTEN_KEEPALIVE int casibari_on_bite( int x, int y ) { return casibari::on_bite_button( x, y ); }
EMSCRIPTEN_KEEPALIVE void casibari_bite( int down ) { casibari::bite_button( down != 0 ); }
EMSCRIPTEN_KEEPALIVE void casibari_cancel() { cancel(); }
EMSCRIPTEN_KEEPALIVE void casibari_axes( float mx, float my, float lx, float ly ) { axes( mx, my, lx, ly ); }
EMSCRIPTEN_KEEPALIVE void casibari_press( unsigned key ) { press( Key( key ) ); }
EMSCRIPTEN_KEEPALIVE const uint16_t* casibari_pixels() { return pixels(); }
EMSCRIPTEN_KEEPALIVE uint32_t casibari_frames() { return frames(); }
EMSCRIPTEN_KEEPALIVE const int16_t* casibari_pcm() { return pull(); }
EMSCRIPTEN_KEEPALIVE int casibari_ready() { return ready(); }

EMSCRIPTEN_KEEPALIVE uint8_t* casibari_save_buffer() { return upload.data(); }
EMSCRIPTEN_KEEPALIVE int casibari_save_load( std::size_t size ) { return size <= upload.size() && load_save( upload.data(), size ); }
EMSCRIPTEN_KEEPALIVE const uint8_t* casibari_save_data() { return save_data(); }
EMSCRIPTEN_KEEPALIVE std::size_t casibari_save_size() { return save_size(); }
EMSCRIPTEN_KEEPALIVE uint32_t casibari_save_revision() { return save_revision(); }

// Read-only evidence for the browser test.
EMSCRIPTEN_KEEPALIVE int casibari_view() { return int( casibari::view() ); }
EMSCRIPTEN_KEEPALIVE int casibari_level() { return casibari::level(); }
EMSCRIPTEN_KEEPALIVE int casibari_status() { return int( casibari::game().status() ); }
EMSCRIPTEN_KEEPALIVE int casibari_gold() { return casibari::game().gold(); }
EMSCRIPTEN_KEEPALIVE int casibari_tick() { return casibari::game().now(); }
EMSCRIPTEN_KEEPALIVE int casibari_x() { return casibari::game().player_x(); }
EMSCRIPTEN_KEEPALIVE int casibari_y() { return casibari::game().player_y(); }
EMSCRIPTEN_KEEPALIVE uint32_t casibari_best( int level ) { return casibari::best_ticks( level ); }

} // extern "C"
