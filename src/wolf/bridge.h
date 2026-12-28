// PocketOS Labs - between the SDL shim, the engine fiber and the browser host.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>

constexpr int WOLF_WIDTH = 640, WOLF_HEIGHT = 400;

// Offered by browser.cpp to the shim.
uint32_t wolf_ticks();       // game clock in ms, stands still outside the app
bool wolf_slice_used();      // the engine has run long enough for this frame
void wolf_yield();           // back to PocketOS until the next frame
void wolf_present( const uint16_t* pixels, int stride );

// Offered by the shim to browser.cpp.
void wolf_push_key( uint32_t key, bool down );
int wolf_mix_audio( int16_t* out, int frames );

// Offered by engine_glue.cpp, which sees the engine's own headers.
void wolf_set_default_keys();
bool wolf_playing();
bool wolf_menu();
void wolf_observe( int32_t* out );   // level, health, bullets, x, y, angle, open doors
int wolf_engine_main( int argc, char** argv );
