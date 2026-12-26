// RIZZISTA Studio - common PocketGUI presentation
#include "studio.h"

namespace pocketos::koper {

namespace {
bool enabled = false; // Classic remains the baseline for Dushi's exact UI tests.
}

void enable_studio( bool value ) { enabled = value; }
bool studio_enabled() { return enabled; }
bool studio_wide( PocketOSAppContext& c ) { return enabled && c.width() >= 1080 && c.height() >= 580; }
int workspace_top( PocketOSAppContext& c ) { return HEADER + ( studio_wide( c ) ? STUDIO_TOOLS : 0 ); }
int workspace_side( PocketOSAppContext& c ) { return studio_wide( c ) ? 0 : ( wide( c ) ? SIDEBAR : 0 ); }

Button studio_theme( PocketOSAppContext& c ) {
    return { c.width() - 112, HEADER + 6, 102, STUDIO_TOOLS - 12 };
}
Button studio_3d( PocketOSAppContext& c ) {
    return { c.width() - 220, HEADER + 6, 100, STUDIO_TOOLS - 12 };
}
void toggle_theme( PocketOSAppContext& c ) {
    c.service_set_bool( "THEME", "toggle", true );
    c.invalidate();
}
void studio_bar( PocketOSAppContext& c, bool board ) {
    if ( !studio_wide( c ) ) return;
    c.fill_rect( 0, HEADER, c.width(), STUDIO_TOOLS, 0, c.theme_color( Color::Surface ) );
    const auto theme = studio_theme( c );
    c.gui_button( theme.x, theme.y, theme.w, theme.h,
        c.service_bool( "THEME", "dark" ) ? "Light" : "Dark" );
    if ( board ) {
        const auto button = studio_3d( c );
        c.gui_button( button.x, button.y, button.w, button.h, "3D" );
    }
}
void studio_status( PocketOSAppContext& c, const char* value ) {
    if ( !studio_wide( c ) ) return;
    c.fill_rect( 0, c.height() - STUDIO_STATUS, c.width(), STUDIO_STATUS, 0, c.theme_color( Color::Surface ) );
    c.text( MARGIN, c.height() - STUDIO_STATUS + 4, Size::Small,
            c.theme_color( Color::TextMuted ), value );
}
}
