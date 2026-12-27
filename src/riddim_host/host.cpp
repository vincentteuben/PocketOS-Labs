//
//  PocketOS Labs - RIDDIM virtual RAITH device
//  One native display, one touchscreen, bounded storage and PCM contracts.
//

// Includes
#include "host.h"
#include "../apps/riddim_live/app.h"
#include "apps/launcher/runtime.h"
#include "pocketos/internal.h"
#include "pocketos/settings.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <memory>

namespace {

using namespace riddim_host;
constexpr uint32_t FINGER_MS = 26;
constexpr unsigned MAX_INPUT = 48;

std::array<uint16_t, WIDTH * HEIGHT> framebuffer{}, presented{};
std::array<int16_t, BLOCK * Audio::CHANNELS> audio{};
std::unique_ptr<PocketOS> os;
uint32_t clock_ms = 0, frame_count = 0, finger_since = 0;
int volume = 100;
bool startup_launched = false;
void ( *render )( void*, int16_t*, size_t ) = nullptr;
void* render_user = nullptr;

std::array<uint8_t, PROJECT_CAPACITY> project_bytes{};
std::array<uint8_t, SAMPLE_CAPACITY> sample_bytes{};
std::array<std::array<uint8_t, riddim::v2::ProjectCodec::max_bytes>, 5> extra_projects{};
struct File {
    uint8_t* data;
    size_t capacity, size = 0;
    uint32_t revision = 0;
};
std::array<File, 7> files{{ { project_bytes.data(), project_bytes.size() },
    { sample_bytes.data(), sample_bytes.size() },
    { extra_projects[0].data(), extra_projects[0].size() },
    { extra_projects[1].data(), extra_projects[1].size() },
    { extra_projects[2].data(), extra_projects[2].size() },
    { extra_projects[3].data(), extra_projects[3].size() },
    { extra_projects[4].data(), extra_projects[4].size() } }};

bool microphone_enabled = false;
void ( *receive )( void*, const int16_t*, size_t, uint32_t ) = nullptr;
void* receive_user = nullptr;
uint32_t received_frames = 0, capture_rate = 0;

File* file( FileSlot slot ) {
    const auto index = unsigned( slot );
    return index < files.size() ? &files[index] : nullptr;
}

bool path_slot( const char* path, FileSlot& slot ) {
    if ( !path ) return false;
    if ( std::strcmp( path, "apps/riddim-v2.project" ) == 0 ) slot = FileSlot::Project;
    else if ( std::strcmp( path, "apps/riddim-sample.wav" ) == 0 ) slot = FileSlot::Sample;
    else {
        for ( unsigned n = 1; n < riddim_live::factory::Count; ++n ) {
            if ( std::strcmp( path, riddim_live::factory::projectPath( n ) ) == 0 ) {
                slot = FileSlot( n + 1 ); return true;
            }
        }
        return false;
    }
    return true;
}

bool storage_read( void*, const char* path, void* output, size_t capacity, size_t* size ) {
    if ( size ) *size = 0;
    FileSlot slot{};
    if ( !size || !output || !path_slot( path, slot ) ) return false;
    const auto* entry = file( slot );
    if ( !entry || !entry->size || entry->size > capacity ) return false;
    std::memcpy( output, entry->data, entry->size );
    *size = entry->size;
    return true;
}

bool storage_write( void*, const char* path, const void* data, size_t size ) {
    FileSlot slot{};
    return path_slot( path, slot ) && write_file( slot, data, size );
}

bool capture( void*, void ( *callback )( void*, const int16_t*, size_t, uint32_t ), void* user ) {
    // Detachment is synchronous, including after permission is revoked.
    if ( callback && !microphone_enabled ) return false;
    receive = callback;
    receive_user = callback ? user : nullptr;
    if ( callback ) {
        received_frames = 0;
        capture_rate = 0;
    }
    return true;
}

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
}

uint16_t* video( void*, size_t* capacity ) {
    *capacity = framebuffer.size();
    return framebuffer.data();
}

void blit( void*, int x, int y, int w, int h, const uint16_t* src, int stride ) {
    if ( x < 0 || y < 0 || w < 1 || h < 1 || x + w > WIDTH || y + h > HEIGHT ) return;

    for ( int row = 0; row < h; ++row )
        std::memcpy( presented.data() + ( y + row ) * WIDTH + x, src + row * stride, size_t( w ) * 2 );

    ++frame_count;
}

bool stream( void*, void ( *callback )( void*, int16_t*, size_t ), void* user ) {
    // All calls are serialized by the host; detach returns before another pull.
    render = callback;
    render_user = user;
    if ( !render ) audio.fill( 0 );
    return true;
}

void set_volume( void*, int percent ) { volume = std::clamp( percent, 0, 100 ); }

} // namespace


// Native PocketOS app catalogue. RIDDIM is the startup app; HOME uses Silk.
PocketOSApp* pocket_os_default_apps( size_t& count ) {
    static PocketOSApp apps[] = { pocket_os_launcher_app(), riddim_live::descriptor() };
    count = sizeof( apps ) / sizeof( apps[0] );
    return apps;
}

PocketOSPlatform pocket_os_platform_default() { return {}; }
PocketOSPlatform pocket_os_platform_null() { return {}; }


namespace riddim_host {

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
    p.audio_volume = set_volume;
    p.storage_read = storage_read;
    p.storage_write = storage_write;
    p.audio_capture_pcm_s16 = capture;

    os = std::make_unique<PocketOS>( p );
    if ( !os->init() ) return false;

    // 30 Hz display and independent PCM pull. No audio clock from video.
    os->set_target_fps( 30 );
    return true;
}

void step( uint32_t now ) {
    clock_ms = now;
    if ( !os ) return;
    os->loop();

    // The pinned catalogue reserves index zero for the genuine launcher.
    // Auto-open RIDDIM once after boot; subsequent HOME gestures are normal.
    if ( !startup_launched && !pocketos::S( os.get() )->boot_active ) {
        startup_launched = true;
        PocketOSAppContext c( os.get(), "LAUNCHER" );
        c.launch_app( "RIDDIM" );
    }
}

void touch( int x, int y, bool down ) {
    const Finger next{ std::clamp( x, 0, WIDTH - 1 ), std::clamp( y, 0, HEIGHT - 1 ), down };

    // Coalesce move samples, never replace a different down/up edge.
    if ( input_count && input[input_count - 1].down == down ) input[input_count - 1] = next;
    else if ( input_count < MAX_INPUT ) input[input_count++] = next;
    else {
        input_count = 0;
        input[input_count++] = { next.x, next.y, false };
        if ( down ) input[input_count++] = next;
    }
}

void cancel() {
    input_count = 0;
    input[input_count++] = { finger.x, finger.y, false };
}

const uint16_t* pixels() { return presented.data(); }
uint32_t frames() { return frame_count; }
bool ready() { return os && riddim_live::attached(); }

bool write_file( FileSlot slot, const void* data, size_t size ) {
    auto* entry = file( slot );
    if ( !entry || !data || !size || size > entry->capacity ) return false;
    std::memmove( entry->data, data, size );
    entry->size = size;
    ++entry->revision;
    return true;
}

const uint8_t* file_data( FileSlot slot ) {
    const auto* entry = file( slot );
    return entry && entry->size ? entry->data : nullptr;
}

size_t file_size( FileSlot slot ) {
    const auto* entry = file( slot );
    return entry ? entry->size : 0;
}

size_t file_capacity( FileSlot slot ) {
    const auto* entry = file( slot );
    return entry ? entry->capacity : 0;
}

uint32_t file_revision( FileSlot slot ) {
    const auto* entry = file( slot );
    return entry ? entry->revision : 0;
}

void capture_enable( bool enabled ) {
    microphone_enabled = enabled;
    if ( !enabled ) {
        receive = nullptr;
        receive_user = nullptr;
    }
}

bool capture_enabled() { return microphone_enabled; }
bool capture_active() { return receive != nullptr; }
uint32_t capture_frames() { return received_frames; }

bool capture_feed( const int16_t* samples, size_t frames, uint32_t rate ) {
    if ( !microphone_enabled || !receive || !samples || !frames || frames > 32768 ||
        rate < 8000 || rate > 192000 || ( capture_rate && rate != capture_rate ) ) return false;
    capture_rate = rate;
    // Capture callback consumes borrowed, mono PCM16 samples synchronously.
    receive( receive_user, samples, frames, rate );
    received_frames += uint32_t( frames );
    return true;
}

const int16_t* pull() {
    audio.fill( 0 );

    if ( render ) render( render_user, audio.data(), BLOCK );
    if ( volume != 100 )
        for ( auto& sample : audio ) sample = int16_t( int32_t( sample ) * volume / 100 );

    return audio.data();
}

} // namespace riddim_host
