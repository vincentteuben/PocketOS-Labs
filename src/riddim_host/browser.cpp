//
//  PocketOS Labs - RIDDIM WebAssembly display and audio contract bridge.
//

// Includes
#include "host.h"
#include "../apps/riddim_live/app.h"
#include <emscripten.h>

extern "C" {

EMSCRIPTEN_KEEPALIVE int riddim_start() { return riddim_host::start(); }
EMSCRIPTEN_KEEPALIVE void riddim_step( double ms ) { riddim_host::step( uint32_t( ms ) ); }
EMSCRIPTEN_KEEPALIVE void riddim_touch( int x, int y, int down ) { riddim_host::touch( x, y, down != 0 ); }
EMSCRIPTEN_KEEPALIVE void riddim_cancel() { riddim_host::cancel(); }
EMSCRIPTEN_KEEPALIVE const uint16_t* riddim_pixels() { return riddim_host::pixels(); }
EMSCRIPTEN_KEEPALIVE uint32_t riddim_frames() { return riddim_host::frames(); }
EMSCRIPTEN_KEEPALIVE const int16_t* riddim_pcm() { return riddim_host::pull(); }
EMSCRIPTEN_KEEPALIVE int riddim_ready() { return riddim_host::ready(); }

// Read-only transport/patch test evidence. The UI never edits through JS.
EMSCRIPTEN_KEEPALIVE int riddim_playing() { return riddim_live::state().playing(); }
EMSCRIPTEN_KEEPALIVE int riddim_playhead() { return riddim_live::state().step(); }
EMSCRIPTEN_KEEPALIVE unsigned riddim_selected() { return riddim_live::selected(); }
EMSCRIPTEN_KEEPALIVE unsigned riddim_tracks() { return riddim_live::state().count(); }
EMSCRIPTEN_KEEPALIVE int riddim_view() { return riddim_live::view(); }
EMSCRIPTEN_KEEPALIVE int riddim_steps( unsigned track ) {
    const auto& engine = riddim_live::state();
    return track < engine.count() ? engine.track( track ).steps : -1;
}
EMSCRIPTEN_KEEPALIVE float riddim_value( unsigned track, unsigned param ) {
    const auto& engine = riddim_live::state();
    if ( track >= engine.count() || param >= riddim_live::ParameterCount ) return -1;
    return engine.track( track ).patch.v[param];
}
EMSCRIPTEN_KEEPALIVE int riddim_preset( unsigned track ) {
    const auto& engine = riddim_live::state();
    return track < engine.count() ? engine.track( track ).preset : -2;
}

} // extern "C"
