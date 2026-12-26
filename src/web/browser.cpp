// PocketOS Labs - isolated virtual display and Doomgeneric adapter.
// SPDX-License-Identifier: GPL-2.0-or-later

#include "pocketos/internal.h"
#include "../runtime/boot_identity.h"
#include "apps/launcher/runtime.h"
#include "apps/hello_world/runtime.h"
#include "apps/fountain/runtime.h"
#include "apps/theme/runtime.h"
#include "doomgeneric.h"
#include "doomkeys.h"

#include <emscripten.h>
#include <array>
#include <cstring>
#include <memory>

EM_JS( unsigned, key_mask, (), { return Module.labKeyMask || 0; });
EM_JS( unsigned, shell_touch, (), { return Module.labTouchQueue?.shift() || 0; });
EM_JS( unsigned, shell_command, (), { return Module.labShellQueue?.shift() || 0; });
EM_JS( unsigned, take_clock_reset, (), {
    const value = Module.labClockReset || 0;
    Module.labClockReset = 0;
    return value;
});
EM_JS( void, browser_volume, ( int value ), { Module.labAudio?.setSystemVolume(value); });
EM_JS( void, browser_brightness, ( int value ), { Module.labBrightness = value; });
EM_JS( void, browser_tone, ( int hz, int ms ), { Module.labAudio?.systemTone(hz, ms); });
EM_JS( void, browser_restart, (), { Module.labRestart = true; });

namespace {

constexpr int WIDTH = 640, HEIGHT = 480;
constexpr int PIXELS = WIDTH * HEIGHT;
enum ShellMode { Boot, Launcher, Doom, Pulse, Other, Transition };
std::array<uint16_t, PIXELS> framebuffer{};
std::array<uint16_t, PIXELS> presented{};
std::array<uint16_t, 320 * 200> engine_frame{};
std::unique_ptr<PocketOS> os;
uint32_t frames = 0, game_ticks = 0;
uint16_t delivered = 0;
bool engine_ready = false, engine_created = false, blitted = false;
bool game_clock_running = false;
double epoch = 0, game_elapsed = 0, game_epoch = 0, last_step = 0;
unsigned touch_sample = 0;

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
    state->touch_ready = true;
    state->audio_ready = true;
    state->hardware_keyboard = true;
    return true;
}

void platform_update( void*, PocketOSPlatformState* state ) {
    // Packed stream: marker (bit 21), down (bit 20), x/y ten bits each.
    // Deliver one sample per Core loop, preserving fast taps/swipes.
    const unsigned sample = shell_touch();
    if ( sample ) touch_sample = sample;
    state->touching = ( touch_sample & ( 1u << 20 ) ) != 0;
    state->touch_x = uint16_t( touch_sample & 1023u );
    state->touch_y = uint16_t( ( touch_sample >> 10 ) & 1023u );

    for ( unsigned count = 0; count < 16; ++count ) {
        const unsigned command = shell_command();
        if ( !command ) break;
        // The platform is the host, like RAITH. All shell writes are via Silk's
        // own host methods, never writes to the internal view or Core source.
        auto& silk = pocketos::S( os.get() )->silk;
        if ( command == 1 ) silk.home( *os );
        else if ( command == 2 ) silk.toggle_pulse( *os );
        else if ( command >= 8 && command <= 15 )
            state->navigation_keys[state->navigation_count++] = uint8_t( command );
    }
}

uint16_t* video_buffer( void*, size_t* capacity ) {
    *capacity = framebuffer.size();
    return framebuffer.data();
}

void video_blit( void*, int x, int y, int w, int h, const uint16_t* pixels, int stride ) {
    if ( x < 0 || y < 0 || w < 1 || h < 1 || x + w > WIDTH || y + h > HEIGHT ) return;

    for ( int row = 0; row < h; ++row )
        std::memcpy( presented.data() + ( y + row ) * WIDTH + x, pixels + row * stride, size_t( w ) * 2 );

    blitted = true;
}

void volume( void*, int value ) { browser_volume( value ); }
void brightness( void*, int value ) { browser_brightness( value ); }
void tone( void*, int hz, int ms ) { browser_tone( hz, ms ); }
void restart( void* ) { browser_restart(); }

// Read-only host inspection, as used by the pinned Core's RAITH acceptance
// adapters. None of the apps depend on the internal ABI.
ShellMode shell_mode() {
    if ( !os ) return Boot;
    const auto* state = pocketos::S( os.get() );
    if ( state->boot_active ) return Boot;
    const auto& silk = state->silk.view();
    if ( silk.quick_actions_open || silk.pulse_slide.moving() ) return Pulse;
    if ( state->silk.transition_active() ) return Transition;
    const char* id = state->apps[state->current_app].id;
    if ( std::strcmp( id, "DOOM" ) == 0 ) return Doom;
    if ( std::strcmp( id, "LAUNCHER" ) == 0 ) return Launcher;
    return Other;
}

void update_game_clock( bool running, double now ) {
    if ( running == game_clock_running ) return;
    if ( game_clock_running ) game_elapsed += now - game_epoch;
    else game_epoch = now;
    game_clock_running = running;
}

bool render( void*, uint16_t* output ) {
    for ( int y = 0; y < HEIGHT; ++y ) {
        const auto* source = engine_frame.data() + ( y * 200 / HEIGHT ) * 320;
        for ( int x = 0; x < WIDTH; ++x ) output[y * WIDTH + x] = source[x * 320 / WIDTH];
    }

    return true;
}

void app_update( PocketOSAppContext& c ) {
    if ( engine_ready ) c.draw_rgb565_frame( WIDTH, HEIGHT, render, nullptr, true );
    else {
        c.clear( c.theme_color( PocketOSThemeColor::Background ) );
        c.center_text( "DOOM", HEIGHT / 2 - 20, PocketOSTextSize::Normal, c.theme_color( PocketOSThemeColor::Text ) );
    }
}

} // namespace

PocketOSApp* pocket_os_default_apps( size_t& count ) {
    static PocketOSApp apps[] = {
        pocket_os_launcher_app(), {}, pocket_os_hello_world_app(),
        pocket_os_fountain_app(), pocket_os_theme_app()
    };
    auto& doom = apps[1];
    std::memcpy( doom.id, "DOOM", 5 );
    doom.description = "External engine lab";
    doom.fullscreen = true;
    doom.update = app_update;
    doom.accent = 0xC286;
    doom.manifest.display_name = "DOOM";
    doom.manifest.required_capabilities = PocketOSCapabilityVideo;
    count = sizeof( apps ) / sizeof( apps[0] );
    return apps;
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

uint32_t DG_GetTicksMs() {
    const auto current = game_clock_running ? emscripten_get_now() - game_epoch : 0;
    return uint32_t( game_elapsed + current );
}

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

EMSCRIPTEN_KEEPALIVE int lab_start( uint32_t low, uint32_t high ) {
    const auto euid = rod::euid_from_words( low, high );
    if ( os || !rod::valid_euid( euid ) ) return 0;
    epoch = emscripten_get_now();
    last_step = epoch;
    PocketOSPlatform platform{};
    platform.video_width = WIDTH;
    platform.video_height = HEIGHT;
    platform.video_format = PocketOSPixelFormat::RGB565;
    platform.init = platform_init;
    platform.update = platform_update;
    platform.millis = millis;
    platform.micros = micros;
    platform.video_framebuffer = video_buffer;
    platform.video_blit_rgb565 = video_blit;
    platform.video_brightness = brightness;
    platform.audio_volume = volume;
    platform.audio_tone = tone;
    platform.restart = restart;

    os = std::make_unique<PocketOS>( platform );
    if ( !os->init() || !rod::publish_boot_identity( *os, euid ) ) return 0;
    os->set_target_fps( 60 );
    return 1;
}

EMSCRIPTEN_KEEPALIVE void lab_step() {
    if ( !os ) return;
    const double now = emscripten_get_now();
    // A backgrounded WebKit page must not advance Doom by the absent wall time.
    if ( take_clock_reset() && game_clock_running ) game_epoch += now - last_step;

    blitted = false;
    os->loop();
    if ( blitted ) ++frames;

    const bool playing = shell_mode() == Doom;
    update_game_clock( playing, now );
    if ( playing ) {
        if ( !engine_created ) {
            // Lazy engine startup outside Core lifecycle, never recursively from
            // an app callback. The browser has already installed the IWAD.
            static char name[] = "doomlab", iwad[] = "-iwad", wad[] = "/game.wad";
            static char config[] = "-config", devnull[] = "/dev/null";
            static char* argv[] = { name, iwad, wad, config, devnull, nullptr };
            doomgeneric_Create( 5, argv );
            engine_created = true;
        }
        doomgeneric_Tick();
        ++game_ticks;
        os->invalidate();
    }
    last_step = emscripten_get_now();
}

EMSCRIPTEN_KEEPALIVE const char* lab_boot_euid() {
    return os ? os->state_->service_registry.get_string( "/IDENTITY/euid" ) : "";
}

EMSCRIPTEN_KEEPALIVE const uint16_t* lab_pixels() { return presented.data(); }
EMSCRIPTEN_KEEPALIVE uint32_t lab_frames() { return frames; }
EMSCRIPTEN_KEEPALIVE uint32_t lab_game_ticks() { return game_ticks; }
EMSCRIPTEN_KEEPALIVE int lab_shell_mode() { return shell_mode(); }

} // extern "C"
