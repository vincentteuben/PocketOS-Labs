// PocketOS Labs - isolated virtual display and Doomgeneric adapter.
// SPDX-License-Identifier: GPL-2.0-or-later

#include "pocketos/settings.h"
#include "pocketos/pocket_os.h"
#include "pocketos/app.h"
#include "doomgeneric.h"
#include "doomkeys.h"

#include <emscripten.h>
#include <array>
#include <cstring>
#include <memory>

EM_JS( unsigned, key_mask, (), { return Module.labKeyMask || 0; });

namespace {

constexpr int WIDTH = 640, HEIGHT = 480;
constexpr int PIXELS = WIDTH * HEIGHT;
std::array<uint16_t, PIXELS> framebuffer{};
std::array<uint16_t, PIXELS> presented{};
std::array<uint16_t, 320 * 200> engine_frame{};
std::unique_ptr<PocketOS> os;
uint32_t frames = 0;
uint16_t delivered = 0;
bool engine_ready = false;
double epoch = 0;

constexpr unsigned char KEY_MAP[] = {
    KEY_UPARROW, KEY_DOWNARROW, KEY_LEFTARROW, KEY_RIGHTARROW,
    KEY_FIRE, KEY_USE, KEY_ENTER, KEY_ESCAPE, KEY_STRAFE_L, KEY_STRAFE_R,
    '1', '2', '3', '4', '5', '6'
};

uint32_t millis( void* ) {
    return uint32_t( emscripten_get_now() - epoch );
}

uint32_t micros( void* ) {
    return uint32_t( ( emscripten_get_now() - epoch ) * 1000 );
}

bool platform_init( void*, PocketOSPlatformState* state ) {
    state->video_ready = true;
    state->buttons_ready = true;
    return true;
}

uint16_t* video_buffer( void*, size_t* capacity ) {
    *capacity = framebuffer.size();
    return framebuffer.data();
}

void video_blit( void*, int x, int y, int w, int h, const uint16_t* pixels, int stride ) {
    if ( x < 0 || y < 0 || w < 1 || h < 1 || x + w > WIDTH || y + h > HEIGHT ) return;

    for ( int row = 0; row < h; ++row )
        std::memcpy( presented.data() + ( y + row ) * WIDTH + x, pixels + row * stride, size_t( w ) * 2 );

    ++frames;
}

bool render( void*, uint16_t* output ) {
    for ( int y = 0; y < HEIGHT; ++y ) {
        const auto* source = engine_frame.data() + ( y * 200 / HEIGHT ) * 320;
        for ( int x = 0; x < WIDTH; ++x ) output[y * WIDTH + x] = source[x * 320 / WIDTH];
    }

    return true;
}

void app_update( PocketOSAppContext& c ) {
    c.draw_rgb565_frame( WIDTH, HEIGHT, render, nullptr, true );
}

} // namespace

PocketOSApp* pocket_os_default_apps( size_t& count ) {
    static PocketOSApp app{};
    std::memcpy( app.id, "DOOMLAB", 8 );
    app.description = "External engine lab";
    app.fullscreen = true;
    app.update = app_update;
    app.manifest.required_capabilities = PocketOSCapabilityVideo;
    count = 1;
    return &app;
}

PocketOSPlatform pocket_os_platform_default() { return {}; }
PocketOSPlatform pocket_os_platform_null() { return {}; }

extern "C" {

void DG_Init() {}

void DG_DrawFrame() {
    if ( !DG_ScreenBuffer ) return;

    for ( size_t i = 0; i < engine_frame.size(); ++i ) {
        const uint32_t p = DG_ScreenBuffer[i];
        engine_frame[i] = uint16_t( ( ( p >> 8 ) & 0xf800 ) | ( ( p >> 5 ) & 0x07e0 ) | ( ( p >> 3 ) & 31 ) );
    }
    engine_ready = true;
}

void DG_SleepMs( uint32_t ms ) {
    emscripten_sleep( ms ? ms : 1 );
}

uint32_t DG_GetTicksMs() { return millis( nullptr ); }

int DG_GetKey( int* pressed, unsigned char* key ) {
    const uint16_t requested = uint16_t( key_mask() );
    const uint32_t changed = requested ^ delivered;
    for ( size_t i = 0; i < 16; ++i ) {
        const uint16_t bit = uint16_t( 1u << i );
        if ( !( changed & bit ) ) continue;
        delivered ^= bit;
        *pressed = bool( delivered & bit );
        *key = KEY_MAP[i];
        return 1;
    }
    return 0;
}

void DG_SetWindowTitle( const char* ) {}

EMSCRIPTEN_KEEPALIVE int lab_start() {
    if ( os ) return 0;
    epoch = emscripten_get_now();

    PocketOSPlatform platform{};
    platform.video_width = WIDTH;
    platform.video_height = HEIGHT;
    platform.video_format = PocketOSPixelFormat::RGB565;
    platform.init = platform_init;
    platform.millis = millis;
    platform.micros = micros;
    platform.video_framebuffer = video_buffer;
    platform.video_blit_rgb565 = video_blit;

    os = std::make_unique<PocketOS>( platform );
    if ( !os->init() ) return 0;
    os->set_animations_enabled( false );
    os->set_target_fps( 60 );

    // WAD is written by the browser to the in-memory filesystem only.
    static char name[] = "doomlab", iwad[] = "-iwad", wad[] = "/game.wad";
    static char config[] = "-config", devnull[] = "/dev/null";
    static char* argv[] = { name, iwad, wad, config, devnull, nullptr };
    doomgeneric_Create( 5, argv );

    return 1;
}

EMSCRIPTEN_KEEPALIVE void lab_step() {
    if ( !os ) return;
    doomgeneric_Tick();
    if ( engine_ready ) {
        os->invalidate();
        os->loop();
    }
}

EMSCRIPTEN_KEEPALIVE const uint16_t* lab_pixels() { return presented.data(); }
EMSCRIPTEN_KEEPALIVE uint32_t lab_frames() { return frames; }

} // extern "C"
