// PocketOS Labs - isolated virtual display and Wolfenstein 3D adapter.
// SPDX-License-Identifier: GPL-2.0-or-later

#include "pocketos/internal.h"
#include "../runtime/boot_identity.h"
#include "apps/launcher/runtime.h"
#include "apps/hello_world/runtime.h"
#include "apps/fountain/runtime.h"
#include "apps/theme/runtime.h"
#include "bridge.h"

#include <emscripten.h>
#include <emscripten/fiber.h>
#include <array>
#include <cstring>
#include <memory>

// One key event: the SDL key code, negative when released, 0 for none.
EM_JS( int, take_key, (), { return Module.labKeyQueue?.shift() || 0; });
EM_JS( void, engine_exited, ( int code ), { Module.labExit = code + 1; });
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
enum ShellMode { Boot, Launcher, Wolf, Pulse, Other, Transition };
std::array<uint16_t, PIXELS> framebuffer{};
std::array<uint16_t, PIXELS> presented{};
std::array<uint16_t, WOLF_WIDTH * WOLF_HEIGHT> engine_frame{};
std::array<int16_t, 2 * 8192> sound{};
std::unique_ptr<PocketOS> os;
uint32_t frames = 0, game_ticks = 0;
bool engine_ready = false, engine_created = false, engine_done = false, blitted = false;
bool game_clock_running = false;
double epoch = 0, game_elapsed = 0, game_epoch = 0, last_step = 0;
unsigned touch_sample = 0;

// The engine is one long-running program with its own waits. It gets a fiber, and
// runs one slice per displayed frame until the shim calls wolf_yield().
constexpr double SLICE_MS = 12;
emscripten_fiber_t host_fiber, engine_fiber;
alignas( 16 ) std::array<char, 512 * 1024> engine_stack;
std::array<char, 64 * 1024> host_asyncify, engine_asyncify;
double slice_start = 0;

void engine_entry( void* ) {
    static char name[] = "wolf3d", game[] = "--game", wl1[] = "wl1", config[] = "--configdir", save[] = "/save";
    static char* argv[] = { name, game, wl1, config, save, nullptr };
    wolf_set_default_keys();
    wolf_engine_main( 5, argv );
}

void run_engine_slice() {
    if ( engine_done ) return;
    if ( !engine_created ) {
        emscripten_fiber_init_from_current_context( &host_fiber, host_asyncify.data(), host_asyncify.size() );
        emscripten_fiber_init( &engine_fiber, engine_entry, nullptr, engine_stack.data(), engine_stack.size(),
                               engine_asyncify.data(), engine_asyncify.size() );
        engine_created = true;
    }

    while ( const int key = take_key() ) wolf_push_key( uint32_t( key < 0 ? -key : key ), key > 0 );

    slice_start = emscripten_get_now();
    emscripten_fiber_swap( &host_fiber, &engine_fiber );
}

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
    if ( std::strcmp( id, "WOLF3D" ) == 0 ) return Wolf;
    if ( std::strcmp( id, "LAUNCHER" ) == 0 ) return Launcher;
    return Other;
}

void update_game_clock( bool running, double now ) {
    if ( running == game_clock_running ) return;
    if ( game_clock_running ) game_elapsed += now - game_epoch;
    else game_epoch = now;
    game_clock_running = running;
}

// 640x400 with the tall pixels of VGA mode 13h: every fifth row repeats.
bool render( void*, uint16_t* output ) {
    for ( int y = 0; y < HEIGHT; ++y )
        std::memcpy( output + y * WIDTH, engine_frame.data() + y * WOLF_HEIGHT / HEIGHT * WOLF_WIDTH, WIDTH * 2 );

    return true;
}

void app_update( PocketOSAppContext& c ) {
    if ( engine_ready ) c.draw_rgb565_frame( WIDTH, HEIGHT, render, nullptr, true );
    else {
        c.clear( c.theme_color( PocketOSThemeColor::Background ) );
        c.center_text( "WOLFENSTEIN 3D", HEIGHT / 2 - 20, PocketOSTextSize::Normal, c.theme_color( PocketOSThemeColor::Text ) );
    }
}

} // namespace

PocketOSApp* pocket_os_default_apps( size_t& count ) {
    static PocketOSApp apps[] = {
        pocket_os_launcher_app(), {}, pocket_os_hello_world_app(),
        pocket_os_fountain_app(), pocket_os_theme_app()
    };
    auto& wolf = apps[1];
    std::memcpy( wolf.id, "WOLF3D", 7 );
    wolf.description = "Shareware by Apogee";
    wolf.fullscreen = true;
    wolf.update = app_update;
    wolf.accent = 0x3B9A;
    wolf.manifest.display_name = "WOLF 3D";
    wolf.manifest.required_capabilities = PocketOSCapabilityVideo;
    count = sizeof( apps ) / sizeof( apps[0] );
    return apps;
}

PocketOSPlatform pocket_os_platform_default() { return {}; }
PocketOSPlatform pocket_os_platform_null() { return {}; }

uint32_t wolf_ticks() {
    const auto current = game_clock_running ? emscripten_get_now() - game_epoch : 0;
    return uint32_t( game_elapsed + current );
}

bool wolf_slice_used() { return emscripten_get_now() - slice_start > SLICE_MS; }

void wolf_yield() { emscripten_fiber_swap( &engine_fiber, &host_fiber ); }

void wolf_present( const uint16_t* pixels, int stride ) {
    for ( int y = 0; y < WOLF_HEIGHT; ++y )
        std::memcpy( engine_frame.data() + y * WOLF_WIDTH, pixels + y * stride, WOLF_WIDTH * 2 );

    engine_ready = true;
}

extern "C" {

// The engine is compiled with exit() renamed to this. Its fiber stays parked;
// the page reloads, because the engine cannot start twice in one instance.
[[noreturn]] void wolf_exit( int code ) {
    engine_done = true;
    engine_exited( code );
    for ( ;; ) wolf_yield();
}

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
    // A backgrounded WebKit page must not advance the game by the absent wall time.
    if ( take_clock_reset() && game_clock_running ) game_epoch += now - last_step;

    blitted = false;
    os->loop();
    if ( blitted ) ++frames;

    const bool playing = shell_mode() == Wolf;
    update_game_clock( playing, now );
    if ( playing ) {
        // Outside the Core lifecycle, never recursively from an app callback.
        run_engine_slice();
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
// Mixes the next part of the engine's 44.1 kHz stereo sound; returns the frames written.
EMSCRIPTEN_KEEPALIVE int lab_mix( int frames ) {
    const int limit = int( sound.size() / 2 );
    return wolf_mix_audio( sound.data(), frames < limit ? frames : limit );
}
EMSCRIPTEN_KEEPALIVE const int16_t* lab_sound() { return sound.data(); }

// Read by the page (letter keys walk only during play) and by the tests.
EMSCRIPTEN_KEEPALIVE int lab_playing() { return wolf_playing(); }
EMSCRIPTEN_KEEPALIVE int lab_menu() { return wolf_menu(); }
EMSCRIPTEN_KEEPALIVE uint32_t lab_clock() { return wolf_ticks(); }
EMSCRIPTEN_KEEPALIVE const int32_t* lab_observe() {
    static int32_t values[7];
    wolf_observe( values );
    return values;
}
EMSCRIPTEN_KEEPALIVE int lab_shell_mode() { return shell_mode(); }

} // extern "C"
