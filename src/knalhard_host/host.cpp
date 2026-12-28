//
//  PocketOS Labs - KNALHARD - virtual device
//  The real Core and launcher, one screen, the contracts of the app.
//

// Includes
#include "host.h"
#include "../apps/knalhard/knalhard.h"
#include "apps/launcher/runtime.h"
#include "pocketos/contracts/Audio.h"
#include "pocketos/internal.h"
#include "pocketos/settings.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <deque>
#include <memory>
#include <vector>

namespace {

using namespace knalhard_host;
constexpr uint32_t FINGER_MS = 26; // PocketOS needs to see both ends of a tap.

int screen_w = 0, screen_h = 0;
std::vector<uint16_t> framebuffer, presented;
std::array<int16_t, BLOCK * Audio::CHANNELS> audio{};
std::unique_ptr<PocketOS> os;
uint32_t clock_ms = 0, frame_count = 0, finger_since = 0;
int volume = 100;
bool launched = false;
void ( *render )( void*, int16_t*, size_t ) = nullptr;
void* render_user = nullptr;

std::array<uint8_t, FILE_CAPACITY> file{};
size_t file_bytes = 0;
bool ( *keep )( const void*, size_t ) = nullptr;

// The Touch contract. A finger that comes and goes between two pictures stays for one.
class Fingers : public Touch {
public:
    uint32_t get( Contact* contacts, uint32_t capacity ) const override {
        if ( !contacts ) return 0;
        const uint32_t count = std::min( capacity, uint32_t( all.size() ) );
        for ( uint32_t i = 0; i < count; ++i ) contacts[i] = all[i].contact;
        return count;
    }

    void set( uint32_t id, int x, int y, bool down ) {
        const auto found = std::find_if( all.begin(), all.end(), [&]( const Finger& f ) { return f.contact.id == id && !f.lifted; } );
        if ( found == all.end() ) {
            if ( down && all.size() < 10 ) all.push_back( { { id, x, y }, false, false } );
            return;
        }
        if ( down ) found->contact.x = x, found->contact.y = y;
        else if ( found->seen ) all.erase( found );
        else found->lifted = true;
    }

    void after_picture() {
        for ( auto& f : all ) f.seen = true;
        all.erase( std::remove_if( all.begin(), all.end(), []( const Finger& f ) { return f.lifted; } ), all.end() );
    }

    void clear() { all.clear(); }

private:
    struct Finger { Contact contact; bool seen, lifted; };
    std::vector<Finger> all;
};

class Keys : public Keyboard {
public:
    bool is_down( uint16_t key ) const override { return key < down.size() && down[key]; }

    bool read( Event& event ) override {
        if ( events.empty() ) return false;
        event = events.front();
        events.pop_front();
        return true;
    }

    void set( uint16_t key, bool pressed ) {
        if ( key >= down.size() || down[key] == pressed ) return;
        down[key] = pressed;
        if ( events.size() < 64 ) events.push_back( { key, pressed } );
    }

    void clear() {
        for ( uint16_t key = 0; key < down.size(); ++key ) set( key, false );
    }

private:
    std::array<bool, 232> down{};
    std::deque<Event> events;
};

class Pad : public Gamepad {
public:
    bool get( State& state ) const override {
        state = {};
        state.buttons = buttons;
        state.left_x = left_x;
        state.left_y = left_y;
        state.right_x = right_x;
        state.right_y = right_y;
        state.left_trigger = left_trigger;
        state.right_trigger = right_trigger;
        return there;
    }

    bool there = false;
    uint16_t left_trigger = 0, right_trigger = 0;
    uint32_t buttons = 0;
    int16_t left_x = 0, left_y = 0, right_x = 0, right_y = 0;
};

// The mouse, and the packets of the other player.
class World : public knalhard::Outside {
public:
    Moved mouse() override {
        const Moved out = moved;
        moved.x = moved.y = moved.wheel = 0;
        // A click that came and went between two pictures counts once.
        moved.left = left, moved.right = right;
        return out;
    }

    void mouse_moved( bool there, int x, int y, int wheel, bool l, bool r ) {
        moved.there = there;
        moved.x += x, moved.y += y, moved.wheel += wheel;
        left = l, right = r;
        moved.left = moved.left || l, moved.right = moved.right || r;
    }

    bool can_link() const override { return post != nullptr; }
    void want_link( bool w ) override {
        wanted = w;
        if ( !w ) number = -1, inbox.clear();
    }
    int linked() const override { return number; }
    void send( const uint8_t* data, size_t size ) override { if ( post && number >= 0 ) post( data, size ); }
    size_t receive( uint8_t* data, size_t capacity ) override {
        while ( !inbox.empty() ) {
            const std::vector<uint8_t> one = std::move( inbox.front() );
            inbox.pop_front();
            if ( one.empty() || one.size() > capacity ) continue;
            std::memcpy( data, one.data(), one.size() );
            return one.size();
        }
        return 0;
    }

    Moved moved;
    bool left = false, right = false, wanted = false;
    int number = -1;
    void ( *post )( const uint8_t*, size_t ) = nullptr;
    std::deque<std::vector<uint8_t>> inbox;
};

World world;
Fingers fingers;
Keys keys;
Pad gamepad;

// The first finger that is not on a game button also works PocketOS itself.
struct Finger { int x = 0, y = 0; bool down = false; };
Finger shell;
std::deque<Finger> shell_queue;
uint32_t shell_id = 0;
bool shell_busy = false;

bool init( void*, PocketOSPlatformState* state ) {
    state->video_ready = true;
    state->touch_ready = true;
    state->buttons_ready = true;
    state->audio_ready = true;
    state->storage_ready = true;
    return true;
}

void update( void*, PocketOSPlatformState* state ) {
    if ( !shell_queue.empty() && ( shell_queue.front().down == shell.down || clock_ms - finger_since >= FINGER_MS ) ) {
        if ( shell_queue.front().down != shell.down ) finger_since = clock_ms;
        shell = shell_queue.front();
        shell_queue.pop_front();
    }
    state->touching = shell.down;
    state->touch_x = uint16_t( shell.x );
    state->touch_y = uint16_t( shell.y );
}

void push_shell( const Finger& next ) {
    if ( !shell_queue.empty() && shell_queue.back().down == next.down ) shell_queue.back() = next;
    else shell_queue.push_back( next );
}

uint16_t* video( void*, size_t* capacity ) {
    *capacity = framebuffer.size();
    return framebuffer.data();
}

void blit( void*, int x, int y, int w, int h, const uint16_t* source, int stride ) {
    if ( x < 0 || y < 0 || w < 1 || h < 1 || x + w > screen_w || y + h > screen_h ) return;
    for ( int row = 0; row < h; ++row )
        std::memcpy( presented.data() + size_t( y + row ) * size_t( screen_w ) + x, source + row * stride, size_t( w ) * 2 );
    ++frame_count;
}

bool stream( void*, void ( *callback )( void*, int16_t*, size_t ), void* user ) {
    render = callback;
    render_user = user;
    return true;
}

bool storage_read( void*, const char* path, void* out, size_t capacity, size_t* size ) {
    if ( size ) *size = 0;
    if ( !path || !size || !out || std::strcmp( path, knalhard::SAVE_FILE ) || !file_bytes || file_bytes > capacity ) return false;
    std::memcpy( out, file.data(), file_bytes );
    *size = file_bytes;
    return true;
}

bool storage_write( void*, const char* path, const void* data, size_t size ) {
    // First really keep it, then say so.
    if ( !path || std::strcmp( path, knalhard::SAVE_FILE ) || !size || size > file.size() ) return false;
    if ( keep && !keep( data, size ) ) return false;
    return set_file( data, size );
}

} // namespace


// The real launcher and the game.
PocketOSApp* pocket_os_default_apps( size_t& count ) {
    static PocketOSApp apps[] = { pocket_os_launcher_app(), knalhard::descriptor() };
    count = sizeof( apps ) / sizeof( apps[0] );
    return apps;
}

PocketOSPlatform pocket_os_platform_default() { return {}; }
PocketOSPlatform pocket_os_platform_null() { return {}; }


namespace knalhard_host {

bool start( int w, int h ) {
    if ( os || w < 1 || h < 1 || w > 4096 || h > 4096 ) return false;
    screen_w = w;
    screen_h = h;
    framebuffer.assign( size_t( w ) * size_t( h ), 0 );
    presented = framebuffer;
    knalhard::connect( &fingers, &keys, &gamepad, &world );

    PocketOSPlatform p{};
    p.video_width = uint16_t( w );
    p.video_height = uint16_t( h );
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
    fingers.after_picture();

    // Open the game once after the start of PocketOS. After that HOME works as always.
    if ( !launched && !pocketos::S( os.get() )->boot_active ) {
        launched = true;
        PocketOSAppContext c( os.get(), "LAUNCHER" );
        c.launch_app( "KNALHARD" );
    }
}

// Ask the real Silk runtime, never an HTML imitation.
int home_state() {
    if ( !os || !launched ) return -1;
    auto* state = pocketos::S( os.get() );
    return std::strcmp( state->apps[state->current_app].id, "LAUNCHER" ) == 0 ? 1 : 0;
}

bool toggle_home() {
    const int home = home_state();
    if ( home < 0 ) return false;
    let_go();
    PocketOSAppContext c( os.get(), home ? "LAUNCHER" : "KNALHARD" );
    return c.launch_app( home ? "KNALHARD" : "LAUNCHER" );
}

int width() { return screen_w; }
int height() { return screen_h; }
const uint16_t* pixels() { return presented.data(); }
uint32_t frames() { return frame_count; }

const int16_t* pull() {
    audio.fill( 0 );
    if ( render ) render( render_user, audio.data(), BLOCK );
    if ( volume != 100 )
        for ( auto& sample : audio ) sample = int16_t( int32_t( sample ) * volume / 100 );
    return audio.data();
}

void finger( uint32_t id, int x, int y, bool down ) {
    x = std::clamp( x, 0, std::max( 0, screen_w - 1 ) );
    y = std::clamp( y, 0, std::max( 0, screen_h - 1 ) );
    fingers.set( id, x, y, down );

    if ( down && !shell_busy && !knalhard::is_control( x, y ) ) {
        shell_busy = true;
        shell_id = id;
    }
    if ( shell_busy && shell_id == id ) {
        push_shell( { x, y, down } );
        shell_busy = down;
    }
}

void key( uint16_t code, bool down ) { keys.set( code, down ); }

void pad( bool there, uint32_t buttons, int left_x, int left_y, int right_x, int right_y ) {
    gamepad.there = there;
    gamepad.buttons = buttons;
    gamepad.left_x = int16_t( std::clamp( left_x, -32767, 32767 ) );
    gamepad.left_y = int16_t( std::clamp( left_y, -32767, 32767 ) );
    gamepad.right_x = int16_t( std::clamp( right_x, -32767, 32767 ) );
    gamepad.right_y = int16_t( std::clamp( right_y, -32767, 32767 ) );
}

void triggers( int left, int right ) {
    gamepad.left_trigger = uint16_t( std::clamp( left, 0, 65535 ) );
    gamepad.right_trigger = uint16_t( std::clamp( right, 0, 65535 ) );
}

void mouse( int x, int y, int wheel, bool left, bool right ) { world.mouse_moved( true, x, y, wheel, left, right ); }

void set_post( void ( *post )( const uint8_t*, size_t ) ) { world.post = post; }
bool wants_link() { return world.wanted; }
void linked( int number ) { world.number = world.wanted ? number : -1; }
void packet( const uint8_t* data, size_t size ) {
    if ( world.number >= 0 && size && size <= 512 && world.inbox.size() < 256 ) world.inbox.emplace_back( data, data + size );
}

void let_go() {
    fingers.clear();
    keys.clear();
    world.mouse_moved( false, 0, 0, 0, false, false );
    world.moved = {};
    gamepad.left_trigger = gamepad.right_trigger = 0;
    pad( gamepad.there, 0, 0 );
    if ( shell_busy || shell.down ) push_shell( { shell.x, shell.y, false } );
    shell_busy = false;
    knalhard::pause();
}

bool set_file( const void* data, size_t size ) {
    if ( size > file.size() || ( size && !data ) ) return false;
    if ( size ) std::memmove( file.data(), data, size );
    file_bytes = size;
    return true;
}

const uint8_t* file_data() { return file.data(); }
size_t file_size() { return file_bytes; }
void set_store( bool ( *store )( const void*, size_t ) ) { keep = store; }

} // namespace knalhard_host
