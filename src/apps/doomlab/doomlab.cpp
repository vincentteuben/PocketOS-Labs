//
//  PocketOS Labs - engine lab
//

// Includes
#include "pocketos/app.h"
#include "bridge.h"

#include <cstdlib>
#include <cstring>
#include <fstream>
#include <vector>

#if POCKET_OS_APP_HELLO

namespace {

using namespace pocketos::labs;

Session session;
std::vector<int16_t> music;
bool music_started = false;
uint32_t primary = 0, jump = 0, pulse_start = 0;
uint16_t pulse = 0, keys = 0;

constexpr const char* LABELS[] = { "Up", "Down", "Left", "Right", "Fire", "Use", "OK", "Menu" };

struct RenderState {
    const Frame* frame;
    int w, h;
};

bool render_frame( void* user, uint16_t* pixels ) {
    const auto& state = *static_cast<const RenderState*>( user );
    return render( *state.frame, pixels, state.w, state.h );
}

// Optional original Lab soundtrack, separate from the external engine.
// The run script supplies a bounded, local mono PCM16 file.
void start_music( PocketOSAppContext& c ) {
    const char* path = std::getenv( "POCKETOS_LAB_SCORE" );
    if ( music_started || !path || !*path ) return;

    std::ifstream in( path, std::ios::binary | std::ios::ate );
    const auto size = in.tellg();
    if ( !in || size <= 0 || size > 2 * 1024 * 1024 || size % 2 ) return;

    music.resize( size_t( size ) / 2 );
    in.seekg( 0 );

    if ( in.read( reinterpret_cast<char*>( music.data() ), size ) )
        music_started = c.loop_pcm( music.data(), music.size(), 22050, 1 );
}

void init( PocketOSAppContext& c ) {
    keys = pulse = 0;
    primary = uint32_t( c.service_int( "INPUT", "primary_count" ) );
    jump = uint32_t( c.service_int( "INPUT", "jump_count" ) );

    if ( session.start( std::getenv( "POCKETOS_LAB_ENGINE" ), std::getenv( "POCKETOS_LAB_WAD" ) ) )
        start_music( c );
}

void stop_music( PocketOSAppContext& c ) {
    if ( music_started && !c.stop_pcm_loop() ) return;

    music_started = false;
    music.clear();
}

void exit( PocketOSAppContext& c ) {
    session.stop();
    stop_music( c );
}

uint16_t input( PocketOSAppContext& c, const Layout& geometry ) {
    uint16_t held = 0;
    const auto x = c.service_float( "INPUT", "move_x" );
    const auto y = c.service_float( "INPUT", "move_y" );

    if ( x < -.5f ) held |= Left;
    if ( x > .5f ) held |= Right;
    if ( y < -.5f ) held |= Up;
    if ( y > .5f ) held |= Down;

    if ( c.service_bool( "INPUT", "touching" ) )
        held |= hit_test( geometry, c.service_int( "INPUT", "x" ), c.service_int( "INPUT", "y" ) );

    const auto next_primary = uint32_t( c.service_int( "INPUT", "primary_count" ) );
    const auto next_jump = uint32_t( c.service_int( "INPUT", "jump_count" ) );
    if ( next_primary != primary || next_jump != jump ) {
        pulse = ( next_primary != primary ? Fire | Enter : 0 ) | ( next_jump != jump ? Use : 0 );
        pulse_start = c.millis();
        primary = next_primary;
        jump = next_jump;
    }

    if ( c.millis() - pulse_start >= 90 ) pulse = 0;
    return held | pulse;
}

void update( PocketOSAppContext& c ) {
    const auto geometry = layout( c.width(), c.height() );
    session.poll();
    const uint16_t desired = input( c, geometry );
    session.input( desired );
    keys = desired;

    if ( !session.running() && music_started ) stop_music( c );

    if ( session.has_frame() && session.running() ) {
        RenderState state{ &session.frame(), c.width(), c.height() };
        c.draw_rgb565_frame( c.width(), c.height(), render_frame, &state, true );
    } else {
        c.clear( c.theme_color( PocketOSThemeColor::Background ) );
        c.center_text( "Engine Lab", c.height() / 4, PocketOSTextSize::Normal,
            c.theme_color( PocketOSThemeColor::Text ) );
        c.center_text( session.status(), c.height() / 4 + 42, PocketOSTextSize::Small,
            c.theme_color( PocketOSThemeColor::TextMuted ) );
    }

    const int footer = geometry.buttons[0].y;
    c.fill_rect( 0, footer, c.width(), c.height() - footer, 0,
        c.theme_color( PocketOSThemeColor::Background ) );

    for ( size_t i = 0; i < geometry.buttons.size(); ++i ) {
        const auto& b = geometry.buttons[i];
        if ( b.w < 12 || b.h < 12 ) continue;

        c.gui_button( b.x + 3, b.y + 3, b.w - 6, b.h - 6, LABELS[i],
            bool( keys & ( 1u << i ) ) );
    }

    c.center_text( "Swipe up for HOME", c.height() - c.height() / 12,
        PocketOSTextSize::Small, c.theme_color( PocketOSThemeColor::TextMuted ) );
}

bool event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( e.type != PocketOSEventType::Tap ) return false;

    const auto mask = hit_test( layout( c.width(), c.height() ), e.x, e.y );
    if ( !mask ) return false;

    pulse = mask;
    pulse_start = c.millis();
    return true;
}

} // namespace

// The existing Hello catalogue slot is replaced only in the throwaway Labs
// checkout. No extra Core app capacity or new public ABI is introduced.
PocketOSApp pocket_os_hello_world_app() {
    PocketOSApp app{};
    std::memcpy( app.id, "DOOMLAB", 8 );
    app.description = "External engine lab";
    app.icon = pocket_os_icon( PocketOSIcon::Video );
    app.init = init;
    app.update = update;
    app.exit = exit;
    app.event = event;
    app.accent = 0x7a98;
    app.fullscreen = true;
    app.manifest.required_capabilities = PocketOSCapabilityVideo;
    return app;
}
#endif
