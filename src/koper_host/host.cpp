//
//  PocketOS Labs - RIZZISTA - virtual device
//

// Includes
#include "host.h"
#include "../apps/koper/koper.h"
#include "example.h"
#include "../apps/koper/studio.h"
#include "pocketos/pocket_os.h"
#include "pocketos/settings.h"

#include <algorithm>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <vector>

namespace {

constexpr uint32_t AWAKE_MS = 1500; // Longer than every animation.

int width = 0;
int height = 0;
std::vector<uint16_t> framebuffer;
std::vector<uint16_t> presented;
std::unique_ptr<PocketOS> os;

uint32_t clock_ms = 0;
uint32_t awake_until = 0;
uint32_t frame_count = 0;

// A quick tap can start and end between two frames. Each change waits here
// until PocketOS had time to see the one before.
struct Finger {
    int x, y;
    bool down;
};

constexpr uint32_t FINGER_MS = 30;
std::deque<Finger> fingers;
Finger finger{ 0, 0, false };
uint32_t finger_since = 0;

std::map<std::string, std::string> files;
uint32_t revision = 0;
bool ( *look )( const std::string& name ) = nullptr;
bool picker = false;
bool requested = false;

std::deque<uint16_t> keys;
bool keyboard = false;
bool text_focus = false;

std::vector<pocketos::koper::ProjectFile> to_save;
auto save_progress = pocketos::koper::SaveState::Idle;
std::string save_words;


bool platform_init( void*, PocketOSPlatformState* state ) {
    state->video_ready = true;
    state->touch_ready = true;
    state->buttons_ready = true;
    return true;
}

void platform_update( void*, PocketOSPlatformState* state ) {
    if ( !fingers.empty() && ( fingers.front().down == finger.down || clock_ms - finger_since >= FINGER_MS ) ) {
        if ( fingers.front().down != finger.down ) finger_since = clock_ms;
        finger = fingers.front();
        fingers.pop_front();
    }

    text_focus = state->field_text_focus;
    state->hardware_keyboard = keyboard;
    if ( !text_focus ) keys.clear();
    while ( !keys.empty() && state->enqueue_text_key( keys.front() ) ) keys.pop_front();

    state->touching = finger.down;
    state->touch_x = uint16_t( finger.x );
    state->touch_y = uint16_t( finger.y );
}

uint16_t* video_buffer( void*, size_t* capacity ) {
    *capacity = framebuffer.size();
    return framebuffer.data();
}

void video_blit( void*, int x, int y, int w, int h, const uint16_t* source, int stride ) {
    if ( x < 0 || y < 0 || w < 1 || h < 1 || x + w > width || y + h > height ) return;

    for ( int row = 0; row < h; ++row )
        std::memcpy( presented.data() + ( y + row ) * width + x, source + row * stride, size_t( w ) * 2 );

    ++frame_count;
}

} // namespace


// What PocketOS Core expects from a target.
PocketOSApp* pocket_os_default_apps( size_t& count ) {
    static PocketOSApp app = pocket_os_koper_app();
    count = 1;
    return &app;
}

PocketOSPlatform pocket_os_platform_default() { return {}; }
PocketOSPlatform pocket_os_platform_null() { return {}; }


// What the app expects from a host.
namespace pocketos::koper {

std::vector<std::string> project_files() {
    std::vector<std::string> names;
    for ( const auto& [name, content] : files ) names.push_back( name );
    return names;
}

bool read_project_file( const std::string& name, std::string& content ) {
    const auto file = files.find( name );
    if ( file == files.end() ) return false;
    content = file->second;
    return true;
}

bool host_keeps( const std::string& name ) { return look && look( name ); }

uint32_t project_revision() { return revision; }

void keep_awake() { koper_host::wake(); }

bool request_files() {
    requested = picker;
    return picker;
}

void save_files( std::vector<ProjectFile> changed ) {
    to_save = std::move( changed );
    save_progress = SaveState::Busy;
}

SaveState save_state( std::string& message ) {
    const auto result = save_progress;
    message = save_words;
    if ( result != SaveState::Busy ) save_progress = SaveState::Idle, save_words.clear();
    return result;
}

std::string example_file( const std::string& name ) {
    const bool board = name.size() > 4 && name.compare( name.size() - 4, 4, "_pcb" ) == 0;
    if ( studio_enabled() ) return board ? KOPER_EXAMPLE_STUDIO_BOARD : KOPER_EXAMPLE_STUDIO_SHEET;
    return board ? KOPER_EXAMPLE_BOARD : KOPER_EXAMPLE_SHEET;
}

} // namespace pocketos::koper


namespace koper_host {

bool start( int w, int h ) {
    if ( os ) return false;

    width = w;
    height = h;
    framebuffer.assign( size_t( w ) * size_t( h ), 0 );
    presented = framebuffer;

    PocketOSPlatform platform{};
    platform.video_width = uint16_t( w );
    platform.video_height = uint16_t( h );
    platform.video_format = PocketOSPixelFormat::RGB565;
    platform.init = platform_init;
    platform.update = platform_update;
    platform.millis = []( void* ) { return clock_ms; };
    platform.micros = []( void* ) { return clock_ms * 1000; };
    platform.video_framebuffer = video_buffer;
    platform.video_blit_rgb565 = video_blit;

    os = std::make_unique<PocketOS>( platform );
    if ( !os->init() ) return false;

    os->set_target_fps( 60 );
    awake_until = 7000; // The boot picture needs a moment.
    return true;
}

void step( uint32_t now ) {
    clock_ms = now;
    if ( text_focus ) wake(); // The cursor blinks.
    if ( !os || now >= awake_until ) return;

    os->invalidate();
    os->loop();
}

void wake() {
    // A touch during the boot transition must not shorten its existing deadline.
    awake_until = std::max( awake_until, clock_ms + AWAKE_MS );
}

void touch( int x, int y, bool down ) {
    const Finger next{ std::clamp( x, 0, width - 1 ), std::clamp( y, 0, height - 1 ), down };

    // Moves of the same finger melt together, changes do not.
    if ( !fingers.empty() && fingers.back().down == down ) fingers.back() = next;
    else fingers.push_back( next );
    wake();
}

void cancel_touch() {
    pocketos::koper::ignore_touch();
    fingers.clear();
    finger.down = false;
    finger_since = clock_ms;
    wake();
}

const uint16_t* pixels() { return presented.data(); }
uint32_t frames() { return frame_count; }

void clear_files() { files.clear(); }

void add_file( const std::string& name, std::string content ) {
    files[name] = std::move( content );
}

void look_for_files( bool ( *function )( const std::string& name ) ) { look = function; }

void publish_files() {
    cancel_edit();
    ++revision;
    wake();
}

bool take_file_request() {
    const bool result = requested;
    requested = false;
    return result;
}

void has_file_picker( bool available ) { picker = available; }

void key( uint16_t code ) {
    if ( !text_focus ) return;
    keys.push_back( code );
    keyboard = true;
    wake();
}

void cancel_edit() {
    if ( !text_focus ) return;
    keys.clear();
    keys.push_back( TextKeyCancel );
    wake();
}

void has_keyboard( bool available ) { keyboard = available; }
bool editing() { return text_focus; }

bool take_save( std::vector<pocketos::koper::ProjectFile>& changed ) {
    if ( to_save.empty() ) return false;
    changed = std::move( to_save );
    to_save.clear();
    return true;
}

void finish_save( bool saved, const std::string& message ) {
    save_progress = saved ? pocketos::koper::SaveState::Saved : pocketos::koper::SaveState::Failed;
    save_words = message;
    wake();
}

} // namespace koper_host
