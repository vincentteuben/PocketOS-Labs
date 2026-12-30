//
//  PocketOS Labs - ALL IN ONE
//  App catalogue -> one Core -> one Silk -> one virtual RAITH device
//
#include "host.h"
#include "../runtime/boot_identity.h"
#include "../apps/casibari/casibari.h"
#include "../apps/raith_arcade/apps.h"
#include "../apps/gravitom/gravitom.h"
#include "../apps/hekta/hekta.h"
#include "../apps/hekta/studio.h"
#include "../apps/koper/koper.h"
#include "../apps/koper/files.h"
#include "../apps/koper/studio.h"
#include "../apps/riddim_live/app.h"
#include "../apps/yuana/yuana.h"
#include "../apps/hellyard/hellyard.h"
#include "apps/launcher/runtime.h"
#include "apps/launcher/catalogue.h"
#include "apps/launcher/layout.h"
#include "pocketos/contracts/Audio.h"
#include "example.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define EXPORT
#endif

namespace {
constexpr int WIDTH = 1280, HEIGHT = 720;
constexpr size_t BLOCK = 256;
constexpr size_t MAX_PROJECT = 512 * 1024, MAX_CAD_FILE = 8 * 1024 * 1024;
constexpr const char* external_ids[] = { "", "DOOM", "WOLF3D", "NEVERBALL", "STK" };
std::array<uint16_t, WIDTH * HEIGHT> framebuffer{}, presented{};
std::array<int16_t, BLOCK * Audio::CHANNELS> audio{};
std::unique_ptr<PocketOS> os;
uint32_t clock_ms = 0, frames = 0, boots = 0;
int volume = 70, brightness = 100;
void ( *render_audio )( void*, int16_t*, size_t ) = nullptr;
void* render_user = nullptr;
void ( *receive_audio )( void*, const int16_t*, size_t, uint32_t ) = nullptr;
void* receive_user = nullptr;
bool microphone_enabled = false;
uint32_t capture_rate = 0;

struct StoreFile {
    const char* path;
    size_t capacity;
    std::vector<uint8_t> data;
    uint32_t revision = 0;
};
// Restrict the virtual storage to explicitly owned app files (no host paths).
StoreFile files[] = {
    { "apps/riddim-v2.project", MAX_PROJECT, {} },
    { "apps/riddim-sample.wav", 66048, {} },
    { "apps/riddim-slot2.project", MAX_PROJECT, {} },
    { "apps/riddim-slot3.project", MAX_PROJECT, {} },
    { "apps/riddim-slot4.project", MAX_PROJECT, {} },
    { "apps/riddim-slot5.project", MAX_PROJECT, {} },
    { "apps/riddim-slot6.project", MAX_PROJECT, {} },
    { casibari::SAVE_PATH, 512, {} },
    { gravitom::SAVE_PATH, 512, {} },
    { yuana::SAVE_FILE, 64, {} },
    { hellyard::SAVE_FILE, hellyard::SAVE_BYTES, {} }
};
constexpr int FILE_COUNT = sizeof( files ) / sizeof( files[0] );

StoreFile* find_file( const char* path ) {
    if ( path ) for ( auto& f : files ) if ( std::strcmp( path, f.path ) == 0 ) return &f;
    return nullptr;
}

StoreFile* file_index( int index ) { return index >= 0 && index < FILE_COUNT ? &files[index] : nullptr; }

bool write_file( const char* path, const void* data, size_t size ) {
    auto* f = find_file( path );
    if ( !f || ( size && !data ) || size > f->capacity ) return false;
    std::vector<uint8_t> next;
    if ( size ) {
        const auto* bytes = static_cast<const uint8_t*>( data );
        next.assign( bytes, bytes + size );
    }
    f->data = std::move( next );
    ++f->revision;
    return true;
}

bool storage_read( void*, const char* path, void* out, size_t capacity, size_t* size ) {
    if ( size ) *size = 0;
    const auto* f = find_file( path );
    if ( !f || !out || !size || f->data.empty() || f->data.size() > capacity ) return false;
    std::memcpy( out, f->data.data(), f->data.size() );
    *size = f->data.size();
    return true;
}

bool storage_write( void*, const char* path, const void* data, size_t size ) { return write_file( path, data, size ); }

struct GuestFrame {
    std::vector<uint16_t> pixels;
    int width = 0, height = 0;
    std::string status = "Loading engine...";
} guest[5];

bool render_guest( void* userdata, uint16_t* pixels ) {
    const auto& g = *static_cast<const GuestFrame*>( userdata );
    std::fill_n( pixels, WIDTH * HEIGHT, uint16_t( 0 ) );
    if ( g.pixels.empty() ) return true;
    // Letterbox a guest into the Core framebuffer without changing the IO device.
    const int w = std::min( WIDTH, HEIGHT * g.width / g.height );
    const int h = std::min( HEIGHT, WIDTH * g.height / g.width );
    if ( !w || !h ) return true;
    const int x0 = ( WIDTH - w ) / 2, y0 = ( HEIGHT - h ) / 2;
    for ( int y = 0; y < h; ++y ) {
        const auto* from = g.pixels.data() + size_t( y ) * g.height / h * g.width;
        auto* to = pixels + size_t( y + y0 ) * WIDTH + x0;
        for ( int x = 0; x < w; ++x ) to[x] = from[x * g.width / w];
    }
    return true;
}

template<int I> void draw_guest( PocketOSAppContext& c ) {
    auto& g = guest[I];
    if ( g.pixels.empty() ) {
        c.clear( c.theme_color( PocketOSThemeColor::Background ) );
        c.center_text( external_ids[I], HEIGHT / 2 - 40, PocketOSTextSize::Normal, c.theme_color( PocketOSThemeColor::Text ) );
        c.center_text( g.status.c_str(), HEIGHT / 2 + 5, PocketOSTextSize::Small, c.theme_color( PocketOSThemeColor::Text ) );
    } else c.draw_rgb565_frame( WIDTH, HEIGHT, render_guest, &g, true );
}

template<int I> PocketOSApp external_app( const char* name, const char* desc, uint16_t color ) {
    PocketOSApp app{};
    std::strncpy( app.id, external_ids[I], sizeof( app.id ) - 1 );
    app.description = desc;
    app.icon = pocket_os_app_icon( "FLAPPY" );
    app.update = draw_guest<I>;
    app.accent = color;
    app.fullscreen = true;
    app.favourite = true;
    app.manifest.display_name = name;
    app.manifest.required_capabilities = PocketOSCapabilityVideo;
    return app;
}

// YUANA's existing device contracts: a game finger is independent of Silk's
// navigation finger, and HID keys never enter text edit by accident.
class GameFingers : public Touch {
public:
    uint32_t get( Contact* out, uint32_t capacity ) const override {
        if ( !out ) return 0;
        const auto count = std::min( capacity, uint32_t( contacts.size() ) );
        for ( unsigned i = 0; i < count; ++i ) out[i] = contacts[i].value;
        return count;
    }
    void set( uint32_t id, int x, int y, bool down ) {
        auto it = std::find_if( contacts.begin(), contacts.end(), [=]( const Entry& f ) { return f.value.id == id; } );
        if ( it == contacts.end() ) {
            if ( down && contacts.size() < 10 ) contacts.push_back( {{ id, x, y }, false, false} );
        } else if ( down ) {
            it->value.x = x; it->value.y = y; it->lifted = false;
        } else if ( it->seen ) contacts.erase( it );
        else it->lifted = true;
    }
    void after_picture() {
        for ( auto& f : contacts ) f.seen = true;
        contacts.erase( std::remove_if( contacts.begin(), contacts.end(), []( const Entry& f ) { return f.lifted; } ), contacts.end() );
    }
    void clear() { contacts.clear(); }
private:
    struct Entry { Contact value; bool seen, lifted; };
    std::vector<Entry> contacts;
};

class GameKeys : public Keyboard {
public:
    bool is_down( uint16_t key ) const override { return key < held.size() && held[key]; }
    bool read( Event& event ) override {
        if ( events.empty() ) return false;
        event = events.front(); events.pop_front(); return true;
    }
    void set( uint16_t key, bool pressed ) {
        if ( key >= held.size() || held[key] == pressed ) return;
        held[key] = pressed;
        if ( events.size() < 64 ) events.push_back( { key, pressed } );
    }
    void clear() { held.fill( false ); events.clear(); }
private:
    std::array<bool, 232> held{};
    std::deque<Event> events;
};

class GamePad : public Gamepad {
public:
    bool get( State& out ) const override { out = state; return available; }
    State state{};
    bool available = false;
};
GameFingers game_fingers;
GameKeys game_keys;
GamePad gamepad;

// HELLYARD uses the same device input contracts; the browser supplies only
// relative mouse motion and bounded peer packets, never a second Core.
class HellyardOutside : public hellyard::Outside {
public:
    Moved mouse() override {
        const Moved out = motion;
        motion.x = motion.y = motion.wheel = 0;
        motion.left = left; motion.right = right;
        return out;
    }
    void move( int x, int y, int wheel, bool l, bool r ) {
        motion.there = true;
        motion.x = std::clamp( motion.x + std::clamp(x,-4096,4096), -8192, 8192 );
        motion.y = std::clamp( motion.y + std::clamp(y,-4096,4096), -8192, 8192 );
        motion.wheel = std::clamp( motion.wheel + std::clamp(wheel,-16,16), -32, 32 );
        left = l; right = r;
        motion.left = motion.left || l; motion.right = motion.right || r;
    }
    void clear_mouse() { motion = {}; left = right = false; }
    bool can_link() const override { return capable; }
    void want_link( bool w ) override {
        wanted = w;
        if ( !w ) { number = -1; inbox.clear(); outbox.clear(); }
    }
    int linked() const override { return number; }
    void send( const uint8_t* data, size_t size ) override {
        if ( number >= 0 && data && size && size <= 512 && outbox.size() < 256 ) outbox.emplace_back(data,data+size);
    }
    size_t receive( uint8_t* data, size_t capacity ) override {
        return pop(inbox,data,capacity);
    }
    static size_t pop(std::deque<std::vector<uint8_t>>& queue, uint8_t* data, size_t capacity) {
        if (!data || queue.empty()) return 0;
        auto one = std::move(queue.front()); queue.pop_front();
        if (one.size() > capacity) return 0;
        std::memcpy(data,one.data(),one.size()); return one.size();
    }
    void link(int n) { number = wanted && (n==0 || n==1) ? n : -1; if(number<0){inbox.clear();outbox.clear();} }
    Moved motion{};
    bool left=false, right=false, wanted=false, capable=false;
    int number=-1;
    std::deque<std::vector<uint8_t>> inbox,outbox;
};
HellyardOutside hellyard_world;
uint8_t hellyard_packet[512]{};

struct Finger { int x = 0, y = 0; bool down = false; };
Finger finger;
std::deque<Finger> touches;
std::deque<uint16_t> keys;
std::deque<uint8_t> navigation;
uint32_t finger_since = 0, shell_id = 0;
bool shell_busy = false, keyboard = false, text_focus = false;
float axes[4]{};
uint32_t presses[3]{}, pad_previous=0;

std::map<std::string, std::string> cad_files;
std::vector<pocketos::koper::ProjectFile> cad_pending, cad_saving;
auto cad_save_state = pocketos::koper::SaveState::Idle;
std::string cad_save_words;
uint32_t cad_revision = 0;
bool cad_request = false;

const char* active() {
    if ( !os ) return "";
    const auto* s = pocketos::S( os.get() );
    return s->app_count ? s->apps[s->current_app].id : "";
}

bool pulse_open() {
    if ( !os ) return false;
    const auto& silk = pocketos::S( os.get() )->silk.view();
    return silk.quick_actions_open || silk.pulse_slide.position() != 0 || silk.pulse_slide.moving();
}

bool is_yuana() { return !pulse_open() && std::strcmp( active(), "YUANA" ) == 0; }
bool is_hellyard() { return !pulse_open() && std::strcmp( active(), "HELLYARD" ) == 0; }

bool platform_init( void*, PocketOSPlatformState* state ) {
    state->video_ready = state->touch_ready = state->buttons_ready = true;
    state->audio_ready = state->storage_ready = true;
    return true;
}

void platform_update( void*, PocketOSPlatformState* state ) {
    if ( !touches.empty() && ( touches.front().down == finger.down || clock_ms - finger_since >= 26 ) ) {
        if ( touches.front().down != finger.down ) finger_since = clock_ms;
        finger = touches.front(); touches.pop_front();
    }
    text_focus = state->field_text_focus;
    state->hardware_keyboard = keyboard;
    if ( !text_focus ) keys.clear();
    while ( !keys.empty() && state->enqueue_text_key( keys.front() ) ) keys.pop_front();
    state->touching = finger.down;
    state->touch_x = uint16_t( finger.x ); state->touch_y = uint16_t( finger.y );
    state->move_x = axes[0]; state->move_y = axes[1];
    state->look_x = axes[2]; state->look_y = axes[3];
    Gamepad::State pad{};
    if ( !pulse_open() && ( !std::strcmp( active(), "CASIBARI" ) || !std::strcmp( active(), "GRAVITOM" ) ) && gamepad.get( pad ) ) {
        const auto axis = []( int value ) { return float(value) / 32767.f; };
        const auto held = [&]( uint32_t bit ) { return bool( pad.buttons & bit ); };
        const float x = std::clamp( axis(pad.left_x) + int(held(Gamepad::Right)) - int(held(Gamepad::Left)), -1.f, 1.f );
        const float y = std::clamp( -axis(pad.left_y) + int(held(Gamepad::Down)) - int(held(Gamepad::Up)), -1.f, 1.f );
        const bool grav = !std::strcmp( active(), "GRAVITOM" );
        const bool bite = !grav && held(Gamepad::X);
        if (!bite) {
            state->move_x = std::clamp( state->move_x + x, -1.f, 1.f );
            state->move_y = std::clamp( state->move_y + y, -1.f, 1.f );
        }
        state->look_x = std::clamp( state->look_x + axis(pad.right_x) + (bite ? x : 0), -1.f, 1.f );
        state->look_y = std::clamp( state->look_y + (grav ? axis(pad.right_y) : -axis(pad.right_y)) + (bite ? y : 0), -1.f, 1.f );
    }
    state->primary_count = presses[0]; state->secondary_count = presses[1]; state->reset_count = presses[2];
    while ( !navigation.empty() && state->navigation_count < sizeof( state->navigation_keys ) ) {
        state->navigation_keys[state->navigation_count++] = navigation.front(); navigation.pop_front();
    }
}

uint16_t* video( void*, size_t* capacity ) { *capacity = framebuffer.size(); return framebuffer.data(); }

void blit( void*, int x, int y, int w, int h, const uint16_t* source, int stride ) {
    if ( x < 0 || y < 0 || w < 1 || h < 1 || x + w > WIDTH || y + h > HEIGHT ) return;
    for ( int row = 0; row < h; ++row )
        std::memcpy( presented.data() + size_t( y + row ) * WIDTH + x, source + row * stride, size_t( w ) * 2 );
    ++frames;
}

bool stream( void*, void ( *callback )( void*, int16_t*, size_t ), void* user ) {
    render_audio = callback; render_user = callback ? user : nullptr; return true;
}

bool capture( void*, void ( *callback )( void*, const int16_t*, size_t, uint32_t ), void* user ) {
    if ( callback && !microphone_enabled ) return false;
    receive_audio = callback; receive_user = callback ? user : nullptr; capture_rate = 0; return true;
}

void wake() { if ( os ) os->invalidate(); }

void queue_finger( Finger next ) {
    if ( !touches.empty() && touches.back().down == next.down ) touches.back() = next;
    else if ( touches.size() < 128 ) touches.push_back( next );
    else { touches.clear(); touches.push_back( { next.x, next.y, false } ); if ( next.down ) touches.push_back( next ); }
    wake();
}

int app_slot( int app_index ) {
    if ( !os || app_index < 1 ) return -1;
    const auto* state = pocketos::S( os.get() );
    pocketos_launcher::VisibleCatalogue cat( int( state->app_count ), [&]( int i ) { return state->apps[i].id; } );
    for ( int i = 1; i < cat.count; ++i ) if ( cat.at( i ) == app_index ) return i - 1;
    return -1;
}

pocketos_launcher::Layout launcher_layout() {
    return { WIDTH, HEIGHT, allinone_app_count() };
}

const pocketos::koper::ProjectFile* cad_save_index( int index ) {
    return index >= 0 && size_t( index ) < cad_saving.size() ? &cad_saving[index] : nullptr;
}
} // namespace

PocketOSApp* pocket_os_default_apps( size_t& count ) {
    static PocketOSApp apps[] = {
        pocket_os_launcher_app(),
        external_app<1>( "DOOM", "External engine", 0xc286 ),
        external_app<2>( "Wolfenstein", "External engine", 0xcc48 ),
        external_app<3>( "Neverball", "FENIX external engine", 0x4d9e ),
        external_app<4>( "SuperTuxKart", "FENIX external engine", 0x54f8 ),
        pocket_os_hekta_app(), pocket_os_koper_app(), riddim_live::descriptor(),
        gravitom::descriptor(), casibari::descriptor(), yuana::descriptor(), hellyard::descriptor(),
        raith_arcade::doekie_app(), raith_arcade::chess_app()
    };
    count = sizeof( apps ) / sizeof( apps[0] );
    return apps;
}
PocketOSPlatform pocket_os_platform_default() { return {}; }
PocketOSPlatform pocket_os_platform_null() { return {}; }

namespace pocketos::koper {
std::vector<std::string> project_files() {
    std::vector<std::string> names;
    for ( const auto& entry : cad_files ) names.push_back( entry.first );
    return names;
}
bool read_project_file( const std::string& name, std::string& content ) {
    const auto f = cad_files.find( name );
    if ( f == cad_files.end() ) return false;
    content = f->second; return true;
}
bool host_keeps( const std::string& name ) { return cad_files.find( name ) != cad_files.end(); }
uint32_t project_revision() { return cad_revision; }
void keep_awake() { wake(); }
bool request_files() { cad_request = true; return true; }
void save_files( std::vector<ProjectFile> changed ) { cad_pending = std::move( changed ); cad_save_state = SaveState::Busy; }
SaveState save_state( std::string& message ) {
    const auto result = cad_save_state; message = cad_save_words;
    if ( result != SaveState::Busy ) { cad_save_state = SaveState::Idle; cad_save_words.clear(); }
    return result;
}
std::string example_file( const std::string& name ) {
    const bool board = name.size() > 4 && name.compare( name.size() - 4, 4, "_pcb" ) == 0;
    return board ? KOPER_EXAMPLE_STUDIO_BOARD : KOPER_EXAMPLE_STUDIO_SHEET;
}
} // namespace pocketos::koper

extern "C" {
EXPORT int allinone_start( uint32_t low, uint32_t high ) {
    const auto euid = rod::euid_from_words( low, high );
    if ( os || boots || !rod::valid_euid( euid ) ) return 0;
    PocketOSPlatform p{};
    p.video_width = WIDTH; p.video_height = HEIGHT; p.video_format = PocketOSPixelFormat::RGB565;
    p.init = platform_init; p.update = platform_update;
    p.millis = []( void* ) { return clock_ms; }; p.micros = []( void* ) { return clock_ms * 1000; };
    p.video_framebuffer = video; p.video_blit_rgb565 = blit;
    p.audio_stream_pcm_s16 = stream; p.audio_capture_pcm_s16 = capture;
    p.audio_volume = []( void*, int value ) { volume = std::clamp( value, 0, 100 ); };
    p.video_brightness = []( void*, int value ) { brightness = std::clamp( value, 0, 100 ); };
    p.storage_read = storage_read; p.storage_write = storage_write;
    pocketos::koper::enable_studio( true );
    yuana::connect( &game_fingers, &game_keys, &gamepad );
    yuana::external_touch_deck( true );
    hellyard::connect( &game_fingers, &game_keys, &gamepad, &hellyard_world );
    os = std::make_unique<PocketOS>( p );
    if ( !os->init() || !rod::publish_boot_identity( *os, euid ) ) { os.reset(); return 0; }
    ++boots;
    os->set_target_fps( 30 );
    return 1;
}
EXPORT void allinone_step( uint32_t now ) {
    if ( !os ) return;
    clock_ms = now;
    os->invalidate(); os->loop(); game_fingers.after_picture();
}
EXPORT int allinone_width() { return WIDTH; }
EXPORT int allinone_height() { return HEIGHT; }
EXPORT int allinone_booted() { return os && !pocketos::S( os.get() )->boot_active; }
EXPORT uint32_t allinone_boot_count() { return boots; }
EXPORT const char* allinone_euid() {
    return os ? pocketos::S( os.get() )->service_registry.get_string( "/IDENTITY/euid", "" ) : "";
}
EXPORT const char* allinone_active() { return active(); }
EXPORT int allinone_app_count() { return os ? int( pocketos::S( os.get() )->app_count ) : 0; }
EXPORT const char* allinone_app_id( int index ) {
    return index >= 0 && index < allinone_app_count() ? pocketos::S( os.get() )->apps[index].id : "";
}
EXPORT int allinone_launch( const char* id ) {
    if ( !allinone_booted() || !id || !*id ) return 0;
    allinone_cancel();
    auto& silk = pocketos::S( os.get() )->silk;
    return silk.launch( *os, id );
}
EXPORT void allinone_home() {
    if ( !allinone_booted() ) return;
    allinone_cancel(); pocketos::S( os.get() )->silk.home( *os );
}
EXPORT void allinone_pulse() {
    if ( !allinone_booted() ) return;
    if (is_hellyard()) hellyard::pause();
    allinone_cancel(); pocketos::S( os.get() )->silk.toggle_pulse( *os );
}
EXPORT int allinone_pulse_open() { return pulse_open(); }
EXPORT int allinone_theme_dark() {
    return os && PocketOSAppContext( os.get(), active() ).service_bool( "THEME", "dark" );
}
EXPORT int allinone_tile_x( int index ) {
    const auto l = launcher_layout(); const int slot = app_slot( index );
    return slot < 0 || !l.valid() ? -1 : l.x( ( slot % l.page_size ) % l.columns ) + l.tile_width / 2;
}
EXPORT int allinone_tile_y( int index ) {
    const auto l = launcher_layout(); const int slot = app_slot( index );
    return slot < 0 || !l.valid() ? -1 : l.y( ( slot % l.page_size ) / l.columns ) + l.tile_height / 2;
}
EXPORT int allinone_tile_page( int index ) {
    const auto l = launcher_layout(); const int slot = app_slot( index );
    return slot < 0 || !l.valid() ? -1 : slot / l.page_size;
}
EXPORT int allinone_tile_page_x( int page ) {
    const auto l = launcher_layout();
    return l.valid() && page >= 0 && page < l.page_count ? l.dot_x( page ) : -1;
}
EXPORT int allinone_tile_page_y() { return launcher_layout().bottom + 5; }
EXPORT const uint16_t* allinone_pixels() { return presented.data(); }
EXPORT uint32_t allinone_frames() { return frames; }
EXPORT void allinone_touch( int x, int y, int down ) { allinone_finger( 1, x, y, down ); }
EXPORT void allinone_finger( uint32_t id, int x, int y, int down ) {
    x = std::clamp( x, 0, WIDTH - 1 ); y = std::clamp( y, 0, HEIGHT - 1 );
    const bool yuana_game = is_yuana(), hellyard_game = is_hellyard();
    if ( yuana_game || hellyard_game ) game_fingers.set( id, x, y, down != 0 );
    const bool game_control = (yuana_game && yuana::is_control(x,y)) || (hellyard_game && hellyard::is_control(x,y));
    if ( !shell_busy && down && !game_control ) { shell_busy = true; shell_id = id; }
    if ( shell_busy && id == shell_id ) {
        queue_finger( { x, y, down != 0 } );
        if ( !down ) shell_busy = false;
    }
}
EXPORT void allinone_cancel() {
    touches.clear(); queue_finger( { finger.x, finger.y, false } ); shell_busy = false;
    game_fingers.clear(); game_keys.clear(); gamepad.state = {}; gamepad.available = false; pad_previous = 0;
    hellyard_world.clear_mouse();
    axes[0] = axes[1] = axes[2] = axes[3] = 0;
}
EXPORT void allinone_axes( float x, float y, float lx, float ly ) {
    const float values[] = {x, y, lx, ly};
    for ( int i = 0; i < 4; ++i ) axes[i] = std::clamp( values[i], -1.f, 1.f );
}
EXPORT void allinone_press( int key ) { if ( key >= 0 && key < 3 ) ++presses[key]; }
EXPORT void allinone_key( int code ) { if ( code > 0 && code <= 260 && keys.size() < 128 ) keys.push_back( uint16_t( code ) ); }
EXPORT void allinone_hid( int code, int down ) { if ( (is_yuana() || is_hellyard()) && code > 0 && code < 232 ) game_keys.set( uint16_t( code ), down != 0 ); }
EXPORT int allinone_hellyard_screen() { return int(hellyard::screen()); }
EXPORT uint32_t allinone_hellyard_steps() { return hellyard::fight().steps; }
EXPORT int allinone_hellyard_together() { return hellyard::together(); }
EXPORT void allinone_hellyard_pause() { if (is_hellyard()) hellyard::pause(); }
EXPORT void allinone_hellyard_mouse(int x,int y,int wheel,int left,int right) {
    if(is_hellyard()) hellyard_world.move(x,y,wheel,left!=0,right!=0);
}
EXPORT uint16_t* allinone_hellyard_take_yard(int high,uint32_t layout) { return hellyard::take_yard(high,layout); }
EXPORT uint16_t* allinone_hellyard_take_sky(int wide,int high) { return hellyard::take_sky(wide,high); }
EXPORT void allinone_hellyard_expect_fields(int yes) { hellyard::expect_fields(yes!=0); }
EXPORT int allinone_hellyard_wanted_field() { return hellyard::wanted_field(); }
EXPORT void allinone_hellyard_gives_field(int good) { hellyard::gives_field(good!=0); }
EXPORT void allinone_hellyard_link_capable(int yes) { hellyard_world.capable=yes!=0; }
EXPORT int allinone_hellyard_wants_link() { return hellyard_world.wanted; }
EXPORT void allinone_hellyard_linked(int n) { hellyard_world.link(n); }
EXPORT uint8_t* allinone_hellyard_packet_buffer() { return hellyard_packet; }
EXPORT void allinone_hellyard_packet(int size) {
    if(hellyard_world.number>=0 && size>0 && size<=512 && hellyard_world.inbox.size()<256)
        hellyard_world.inbox.emplace_back(hellyard_packet,hellyard_packet+size);
}
EXPORT int allinone_hellyard_outgoing() {
    return int(HellyardOutside::pop(hellyard_world.outbox,hellyard_packet,sizeof(hellyard_packet)));
}
EXPORT void allinone_pad( int there, uint32_t buttons, int x, int y ) {
    allinone_gamepad( there, buttons, x, y, 0, 0, 0, 0 );
}
EXPORT void allinone_gamepad( int there, uint32_t buttons, int lx, int ly, int rx, int ry, int lt, int rt ) {
    gamepad.available = there != 0;
    if ( !gamepad.available ) { gamepad.state = {}; pad_previous = 0; return; }
    const auto axis = []( int v ) { return int16_t( std::clamp( v, -32767, 32767 ) ); };
    const auto trigger = []( int v ) { return uint16_t( std::clamp( v, 0, 65535 ) ); };
    gamepad.state = { buttons & 0x3fffu, axis( lx ), axis( ly ), axis( rx ), axis( ry ), trigger( lt ), trigger( rt ) };
    const uint32_t fresh = gamepad.state.buttons & ~pad_previous;
    pad_previous = gamepad.state.buttons;
    if ( allinone_game_ready() && ( !std::strcmp( active(), "CASIBARI" ) || !std::strcmp( active(), "GRAVITOM" ) ) ) {
        if ( fresh & Gamepad::A ) ++presses[0];
        if ( fresh & (Gamepad::B | Gamepad::Start) ) ++presses[1];
        if ( fresh & Gamepad::Y ) ++presses[2];
    }

}
EXPORT uint32_t allinone_guest_mask() {
    Gamepad::State pad{};
    const int id=allinone_external_id();
    if ( !id || !gamepad.get( pad ) ) return 0;
    constexpr int DEAD = 12000;
    const auto has = [&]( uint32_t bit ) { return bool( pad.buttons & bit ); };
    if ( id >= 3 ) {
        return uint32_t(pad.left_y > DEAD || has(Gamepad::Up) || (id==4 && pad.right_trigger>32767))
            | uint32_t(pad.left_y < -DEAD || has(Gamepad::Down) || (id==4 && pad.left_trigger>32767)) << 1
            | uint32_t(pad.left_x < -DEAD || has(Gamepad::Left)) << 2
            | uint32_t(pad.left_x > DEAD || has(Gamepad::Right)) << 3
            | uint32_t(has(Gamepad::A)) << 6
            | uint32_t(has(Gamepad::Start) || has(Gamepad::B)) << 7
            | uint32_t(id==3 && (has(Gamepad::L1)||pad.right_x<-DEAD)) << 8
            | uint32_t(id==3 && (has(Gamepad::R1)||pad.right_x>DEAD)) << 9
            | uint32_t(id==3 && has(Gamepad::Y)) << 10
            | uint32_t(id==3 && has(Gamepad::X)) << 11;
    }
    // DOOM's legacy engine has digital keys. Its adapter consumes the
    // standard Gamepad state, not platform or Touch Deck-specific events.
    return uint32_t( pad.left_y > DEAD || has( Gamepad::Up ) )
        | uint32_t( pad.left_y < -DEAD || has( Gamepad::Down ) ) << 1
        | uint32_t( pad.right_x < -DEAD || has( Gamepad::Left ) ) << 2
        | uint32_t( pad.right_x > DEAD || has( Gamepad::Right ) ) << 3
        | uint32_t( has( Gamepad::R1 ) || pad.right_trigger > 32767 ) << 4
        | uint32_t( has( Gamepad::X ) ) << 5
        | uint32_t( has( Gamepad::A ) ) << 6
        | uint32_t( has( Gamepad::Start ) ) << 7
        | uint32_t( pad.left_x < -DEAD ) << 8
        | uint32_t( pad.left_x > DEAD ) << 9;
}
EXPORT uint32_t allinone_doom_mask() { return allinone_external_id()==1 ? allinone_guest_mask() : 0; }
EXPORT int allinone_game_ready() {
    return allinone_booted() && !pulse_open() && !pocketos::S(os.get())->silk.transition_active();
}
EXPORT void allinone_nav( int code ) { if ( code >= 8 && code <= 15 && navigation.size() < 16 ) navigation.push_back( uint8_t( code ) ); }
EXPORT void allinone_keyboard( int available ) { keyboard = available != 0; }
EXPORT int allinone_editing() { return text_focus; }
EXPORT int allinone_external_id() {
    if ( !allinone_booted() || pulse_open() || pocketos::S( os.get() )->silk.transition_active() ) return 0;
    for ( int i = 1; i < 5; ++i ) if ( std::strcmp( active(), external_ids[i] ) == 0 ) return i;
    return 0;
}
EXPORT int allinone_external_frame( int id, const uint16_t* pixels, int w, int h ) {
    if ( id < 1 || id > 4 || id != allinone_external_id() || !pixels || w < 1 || h < 1 || w > 1920 || h > 1080 ) return 0;
    auto& g = guest[id]; g.width = w; g.height = h;
    g.pixels.assign( pixels, pixels + size_t( w ) * h ); wake(); return 1;
}
EXPORT void allinone_external_status( int id, const char* message ) {
    if ( id < 1 || id > 4 || !message ) return;
    guest[id].status = std::string( message ).substr( 0, 100 ); wake();
}
EXPORT const int16_t* allinone_audio() {
    audio.fill( 0 );
    if ( render_audio && !pulse_open() ) render_audio( render_user, audio.data(), BLOCK );
    for ( auto& s : audio ) s = int16_t( int32_t( s ) * volume / 100 );
    return audio.data();
}
EXPORT int allinone_audio_frames() { return BLOCK; }
EXPORT int allinone_audio_rate() { return Audio::SAMPLE_RATE; }
EXPORT int allinone_volume() { return volume; }
EXPORT int allinone_brightness() { return brightness; }
EXPORT int allinone_capture_enable( int enabled ) {
    microphone_enabled = enabled != 0;
    if ( !microphone_enabled ) { receive_audio = nullptr; receive_user = nullptr; }
    return microphone_enabled;
}
EXPORT int allinone_capture_active() { return receive_audio != nullptr; }
EXPORT int allinone_capture_feed( const int16_t* samples, size_t frames_count, uint32_t rate ) {
    if ( !microphone_enabled || !receive_audio || !samples || !frames_count || frames_count > 32768 ||
        rate < 8000 || rate > 192000 || ( capture_rate && capture_rate != rate ) ) return 0;
    capture_rate = rate; receive_audio( receive_user, samples, frames_count, rate ); return 1;
}
EXPORT int allinone_file_count() { return FILE_COUNT; }
EXPORT const char* allinone_file_path( int index ) { const auto* f = file_index( index ); return f ? f->path : ""; }
EXPORT const uint8_t* allinone_file_data( int index ) { const auto* f = file_index( index ); return f && !f->data.empty() ? f->data.data() : nullptr; }
EXPORT size_t allinone_file_size( int index ) { const auto* f = file_index( index ); return f ? f->data.size() : 0; }
EXPORT uint32_t allinone_file_revision( int index ) { const auto* f = file_index( index ); return f ? f->revision : 0; }
EXPORT int allinone_file_write( const char* path, const void* data, size_t size ) { return write_file( path, data, size ); }
EXPORT int allinone_hekta_take_open() { return hekta::take_open(); }
EXPORT int allinone_hekta_take_save() { return hekta::take_save(); }
EXPORT int allinone_hekta_import( const char* data, int bytes ) {
    const bool ok = data && bytes >= 0 && size_t( bytes ) <= hekta::cad::MAX_FILE && hekta::import_document( std::string( data, size_t( bytes ) ) );
    if ( ok ) wake();
    return ok;
}
EXPORT const char* allinone_hekta_export() {
    static std::string document; document = hekta::export_document(); return document.c_str();
}
EXPORT void allinone_hekta_saved() { hekta::saved(); wake(); }
EXPORT int allinone_riddim_project_slot() { return int( riddim_live::state().project_slot ); }
EXPORT void allinone_koper_clear() { cad_files.clear(); }
EXPORT int allinone_koper_add( const char* name, const char* contents, size_t size ) {
    if ( !name || !*name || !contents || !size || size > MAX_CAD_FILE || std::strlen( name ) > 255 ||
        std::strchr( name, '/' ) || std::strchr( name, '\\' ) || cad_files.size() >= 64 ) return 0;
    size_t total = size;
    for ( const auto& entry : cad_files ) if ( entry.first != name ) total += entry.second.size();
    if ( total > MAX_CAD_FILE * 2 ) return 0;
    cad_files[name] = std::string( contents, size ); return 1;
}
EXPORT void allinone_koper_publish() { ++cad_revision; wake(); }
EXPORT int allinone_koper_request() { const bool result = cad_request; cad_request = false; return result; }
EXPORT int allinone_koper_unsaved() { return pocketos::koper::unsaved(); }
EXPORT int allinone_koper_take_save() {
    if ( !cad_saving.empty() || cad_pending.empty() ) return 0;
    cad_saving = std::move( cad_pending ); cad_pending.clear(); return int( cad_saving.size() );
}
EXPORT const char* allinone_koper_save_name( int index ) { const auto* f = cad_save_index( index ); return f ? f->name.c_str() : ""; }
EXPORT const char* allinone_koper_save_data( int index ) { const auto* f = cad_save_index( index ); return f ? f->content.data() : nullptr; }
EXPORT int allinone_koper_save_size( int index ) { const auto* f = cad_save_index( index ); return f ? int( f->content.size() ) : 0; }
EXPORT void allinone_koper_finish_save( int saved, const char* message ) {
    cad_saving.clear(); cad_save_state = saved ? pocketos::koper::SaveState::Saved : pocketos::koper::SaveState::Failed;
    cad_save_words = message ? message : ""; wake();
}
EXPORT void allinone_koper_pinch( float factor, float x, float y ) { if ( std::strcmp( active(), "RIZZISTA" ) == 0 ) pocketos::koper::pinch( factor, x, y ); }
EXPORT void allinone_koper_pan( float dx, float dy ) { if ( std::strcmp( active(), "RIZZISTA" ) == 0 ) pocketos::koper::pan( dx, dy ); }
} // extern "C"

