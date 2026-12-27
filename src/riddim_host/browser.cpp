//
//  PocketOS Labs - RIDDIM WebAssembly display and audio contract bridge.
//

// Includes
#include "host.h"
#include "../apps/riddim_live/app.h"
#include <emscripten.h>
#include <array>

namespace {
std::array<uint8_t, riddim_host::PROJECT_CAPACITY> file_upload{};
std::array<int16_t, riddim_host::CAPTURE_BLOCK> microphone_block{};
} // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE int riddim_start() { return riddim_host::start(); }
EMSCRIPTEN_KEEPALIVE void riddim_step( double ms ) { riddim_host::step( uint32_t( ms ) ); }
EMSCRIPTEN_KEEPALIVE void riddim_touch( int x, int y, int down ) { riddim_host::touch( x, y, down != 0 ); }
EMSCRIPTEN_KEEPALIVE void riddim_cancel() { riddim_host::cancel(); }
EMSCRIPTEN_KEEPALIVE const uint16_t* riddim_pixels() { return riddim_host::pixels(); }
EMSCRIPTEN_KEEPALIVE uint32_t riddim_frames() { return riddim_host::frames(); }
EMSCRIPTEN_KEEPALIVE const int16_t* riddim_pcm() { return riddim_host::pull(); }
EMSCRIPTEN_KEEPALIVE int riddim_ready() { return riddim_host::ready(); }

// Exchange bounded device files. Native Open/Load validates the file format.
EMSCRIPTEN_KEEPALIVE uint8_t* riddim_file_buffer() { return file_upload.data(); }
EMSCRIPTEN_KEEPALIVE size_t riddim_file_capacity( unsigned slot ) { return riddim_host::file_capacity( riddim_host::FileSlot( slot ) ); }
EMSCRIPTEN_KEEPALIVE const uint8_t* riddim_file_data( unsigned slot ) { return riddim_host::file_data( riddim_host::FileSlot( slot ) ); }
EMSCRIPTEN_KEEPALIVE size_t riddim_file_size( unsigned slot ) { return riddim_host::file_size( riddim_host::FileSlot( slot ) ); }
EMSCRIPTEN_KEEPALIVE uint32_t riddim_file_revision( unsigned slot ) { return riddim_host::file_revision( riddim_host::FileSlot( slot ) ); }
EMSCRIPTEN_KEEPALIVE int riddim_file_import( unsigned slot, size_t size ) {
    return size <= file_upload.size() && riddim_host::write_file( riddim_host::FileSlot( slot ), file_upload.data(), size );
}

// Capture permission is explicit. Input is delivered only after native Record.
EMSCRIPTEN_KEEPALIVE void riddim_capture_enable( int enabled ) { riddim_host::capture_enable( enabled != 0 ); }
EMSCRIPTEN_KEEPALIVE int riddim_capture_enabled() { return riddim_host::capture_enabled(); }
EMSCRIPTEN_KEEPALIVE int riddim_capture_active() { return riddim_host::capture_active(); }
EMSCRIPTEN_KEEPALIVE uint32_t riddim_capture_frames() { return riddim_host::capture_frames(); }
EMSCRIPTEN_KEEPALIVE int16_t* riddim_capture_buffer() { return microphone_block.data(); }
EMSCRIPTEN_KEEPALIVE unsigned riddim_capture_capacity() { return microphone_block.size(); }
EMSCRIPTEN_KEEPALIVE int riddim_capture_feed( size_t frames, uint32_t rate ) {
    return frames <= microphone_block.size() && riddim_host::capture_feed( microphone_block.data(), frames, rate );
}

// Read-only transport/patch test evidence. The UI never edits through JS.
EMSCRIPTEN_KEEPALIVE int riddim_playing() { return riddim_live::state().playing(); }
EMSCRIPTEN_KEEPALIVE int riddim_playhead() { return riddim_live::state().step(); }
EMSCRIPTEN_KEEPALIVE unsigned riddim_selected() { return riddim_live::selected(); }
EMSCRIPTEN_KEEPALIVE unsigned riddim_tracks() { return riddim_live::state().count(); }
EMSCRIPTEN_KEEPALIVE unsigned riddim_project_slot() { return riddim_live::state().project_slot; }
EMSCRIPTEN_KEEPALIVE unsigned riddim_bpm() { return riddim_live::state().bpm(); }
EMSCRIPTEN_KEEPALIVE unsigned riddim_patterns() { return riddim_live::state().song().patternCount(); }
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
