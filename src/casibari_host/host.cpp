//
//  PocketOS Labs - CASIBARI virtual RAITH device
//  One display, one touchscreen, keys, one save file and PCM sound.
//

// Includes
#include "host.h"
#include "../apps/casibari/casibari.h"
#include "apps/launcher/runtime.h"
#include "pocketos/internal.h"
#include "pocketos/settings.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <memory>

namespace {

using namespace casibari_host;
constexpr uint32_t FINGER_MS = 26;
constexpr unsigned MAX_INPUT = 48;

std::array<uint16_t, std::size_t( WIDTH * HEIGHT )> framebuffer{}, presented{};
std::array<int16_t, BLOCK * 2> audio{};
std::array<uint8_t, SAVE_CAPACITY> save{};
std::size_t save_bytes = 0;
uint32_t save_changes = 0;

std::unique_ptr<PocketOS> os;
uint32_t clock_ms = 0, frame_count = 0, finger_since = 0;
int volume = 100;
bool startup_launched = false, attached = false;
void ( *render )( void*, int16_t*, std::size_t ) = nullptr;
void* render_user = nullptr;

float axis[4]{};
uint32_t presses[3]{};

struct Finger { int x = 0, y = 0; bool down = false; };
Finger finger;
std::array<Finger, MAX_INPUT> input{};
unsigned input_count = 0;

bool init( void*, PocketOSPlatformState* state ) {
    state->video_ready = true;
    state->touch_ready = true;
    state->buttons_ready = true;
    state->audio_ready = true;
    state->storage_ready = true;
    return true;
}

void update( void*, PocketOSPlatformState* state ) {
    if ( input_count && ( input[0].down == finger.down || clock_ms - finger_since >= FINGER_MS ) ) {
        if ( input[0].down != finger.down ) finger_since = clock_ms;
        finger = input[0];
        for ( unsigned i = 1; i < input_count; ++i ) input[i - 1] = input[i];
        --input_count;
    }

    state->touching = finger.down;
    state->touch_x = uint16_t( finger.x );
    state->touch_y = uint16_t( finger.y );
    state->move_x = axis[0];
    state->move_y = axis[1];
    state->look_x = axis[2];
    state->look_y = axis[3];
    state->primary_count = presses[0];
    state->secondary_count = presses[1];
    state->reset_count = presses[2];
}

uint16_t* video( void*, std::size_t* capacity ) {
    *capacity = framebuffer.size();
    return framebuffer.data();
}

void blit( void*, int x, int y, int w, int h, const uint16_t* src, int stride ) {
    if ( x < 0 || y < 0 || w < 1 || h < 1 || x + w > WIDTH || y + h > HEIGHT ) return;
    for ( int row = 0; row < h; ++row )
        std::memcpy( presented.data() + ( y + row ) * WIDTH + x, src + row * stride, std::size_t( w ) * 2 );
    ++frame_count;
}

bool stream( void*, void ( *callback )( void*, int16_t*, std::size_t ), void* user ) {
    // The host makes all calls one after the other, so detaching is immediate.
    render = callback;
    render_user = user;
    attached = callback != nullptr;
    return true;
}

bool storage_read( void*, const char* path, void* output, std::size_t capacity, std::size_t* size ) {
    if ( size ) *size = 0;
    if ( !size || !output || !path || std::strcmp( path, casibari::SAVE_PATH ) != 0 || !save_bytes || save_bytes > capacity ) return false;
    std::memcpy( output, save.data(), save_bytes );
    *size = save_bytes;
    return true;
}

bool storage_write( void*, const char* path, const void* data, std::size_t size ) {
    return path && std::strcmp( path, casibari::SAVE_PATH ) == 0 && load_save( data, size );
}

} // namespace


PocketOSApp* pocket_os_default_apps( std::size_t& count ) {
    static PocketOSApp apps[] = { pocket_os_launcher_app(), casibari::descriptor() };
    count = sizeof( apps ) / sizeof( apps[0] );
    return apps;
}

PocketOSPlatform pocket_os_platform_default() { return {}; }
PocketOSPlatform pocket_os_platform_null() { return {}; }


namespace casibari_host {

bool start() {
    if ( os ) return false;

    PocketOSPlatform p{};
    p.video_width = WIDTH;
    p.video_height = HEIGHT;
    p.video_format = PocketOSPixelFormat::RGB565;
    p.init = init;
    p.update = update;
    p.millis = []( void* ) { return clock_ms; };
    p.micros = []( void* ) { return clock_ms * 1000; };
    p.video_framebuffer = video;
    p.video_blit_rgb565 = blit;
    p.audio_stream_pcm_s16 = stream;
    p.audio_volume = []( void*, int percent ) { volume = std::clamp( percent, 0, 100 ); };
    p.storage_read = storage_read;
    p.storage_write = storage_write;

    os = std::make_unique<PocketOS>( p );
    if ( !os->init() ) return false;
    os->set_target_fps( 60 );
    return true;
}

void step( uint32_t now ) {
    clock_ms = now;
    if ( !os ) return;
    os->loop();

    // Open the game once after the boot; HOME works as usual afterwards.
    if ( !startup_launched && !pocketos::S( os.get() )->boot_active ) {
        startup_launched = true;
        PocketOSAppContext c( os.get(), "LAUNCHER" );
        c.launch_app( "CASIBARI" );
    }
}

// Ask the real Silk runtime, never an HTML imitation.
int home_state() {
    if ( !os || !startup_launched ) return -1;
    auto* state = pocketos::S( os.get() );
    return std::strcmp( state->apps[state->current_app].id, "LAUNCHER" ) == 0 ? 1 : 0;
}

bool toggle_home() {
    const int home = home_state();
    if ( home < 0 ) return false;
    cancel();
    axes( 0, 0, 0, 0 );
    PocketOSAppContext c( os.get(), home ? "LAUNCHER" : "CASIBARI" );
    return c.launch_app( home ? "CASIBARI" : "LAUNCHER" );
}

void touch( int x, int y, bool down ) {
    const Finger next{ std::clamp( x, 0, WIDTH - 1 ), std::clamp( y, 0, HEIGHT - 1 ), down };

    // Moves may be joined, but a press or a release is never lost.
    if ( input_count && input[input_count - 1].down == down ) input[input_count - 1] = next;
    else if ( input_count < MAX_INPUT ) input[input_count++] = next;
}

void cancel() {
    input_count = 0;
    input[input_count++] = { finger.x, finger.y, false };
}

void axes( float move_x, float move_y, float look_x, float look_y ) {
    const float values[4] = { move_x, move_y, look_x, look_y };
    for ( int i = 0; i < 4; ++i ) axis[i] = std::clamp( values[i], -1.f, 1.f );
}

void press( Key key ) { if ( unsigned( key ) < 3 ) ++presses[unsigned( key )]; }
const uint16_t* pixels() { return presented.data(); }
uint32_t frames() { return frame_count; }
bool ready() { return os && attached; }

const int16_t* pull() {
    audio.fill( 0 );
    if ( render ) render( render_user, audio.data(), BLOCK );
    if ( volume != 100 ) for ( auto& sample : audio ) sample = int16_t( int32_t( sample ) * volume / 100 );
    return audio.data();
}

bool load_save( const void* data, std::size_t size ) {
    if ( !data || !size || size > save.size() ) return false;
    std::memcpy( save.data(), data, size );
    save_bytes = size;
    ++save_changes;
    return true;
}

const uint8_t* save_data() { return save.data(); }
std::size_t save_size() { return save_bytes; }
uint32_t save_revision() { return save_changes; }

} // namespace casibari_host
