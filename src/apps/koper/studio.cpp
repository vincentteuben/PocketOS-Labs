// RIZZISTA Studio - common PocketGUI presentation
#include "studio.h"
#include <cstring>

namespace pocketos::koper {

namespace {
bool enabled = false; // Classic remains the baseline for Dushi's exact UI tests.
}

void enable_studio( bool value ) { enabled = value; }
bool studio_enabled() { return enabled; }
bool studio_wide( PocketOSAppContext& c ) { return enabled && c.width() >= 1080 && c.height() >= 580; }
int workspace_top( PocketOSAppContext& c ) { return HEADER + ( enabled ? STUDIO_TOOLS * ( studio_wide( c ) ? 1 : 2 ) : 0 ); }
int workspace_side( PocketOSAppContext& c ) { return enabled ? 0 : ( wide( c ) ? SIDEBAR : 0 ); }

Button studio_cell( PocketOSAppContext& c, int index ) {
    const int step = c.width() / 5;
    return { 5 + index % 5 * step, HEADER + 6 + index / 5 * STUDIO_TOOLS, step - 10, STUDIO_TOOLS - 12 };
}

Button studio_theme( PocketOSAppContext& c ) {
    if ( !studio_wide( c ) ) return studio_cell( c, 9 );
    return { c.width() - 112, HEADER + 6, 102, STUDIO_TOOLS - 12 };
}
Button studio_3d( PocketOSAppContext& c ) {
    if ( !studio_wide( c ) ) return studio_cell( c, 8 );
    return { c.width() - 220, HEADER + 6, 100, STUDIO_TOOLS - 12 };
}
void toggle_theme( PocketOSAppContext& c ) {
    c.service_set_bool( "THEME", "toggle", true );
    c.invalidate();
}
void studio_bar( PocketOSAppContext& c, bool board ) {
    if ( !enabled ) return;
    c.fill_rect( 0, HEADER, c.width(), workspace_top( c ) - HEADER, 0, c.theme_color( Color::Surface ) );
    const auto theme = studio_theme( c );
    studio_button( c, theme,
        c.service_bool( "THEME", "dark" ) ? "Light" : "Dark" );
    if ( board ) {
        const auto button = studio_3d( c );
        studio_button( c, button, "3D" );
    }
}
// CAD ribbon: flat, framed tools with a restrained active accent.
void studio_button( PocketOSAppContext& c, const Button& b, const char* text, bool pressed, bool active ) {
    if ( !enabled ) { c.gui_button( b.x, b.y, b.w, b.h, text, pressed, active ); return; }
    const auto edge = active || pressed ? c.theme_color( Color::AccentBright ) : c.theme_color( Color::TextMuted );
    c.fill_rect( b.x, b.y, b.w, b.h, 5, edge );
    c.fill_rect( b.x + 1, b.y + 1, b.w - 2, b.h - 2, 4,
        active || pressed ? c.theme_color( Color::AccentBright ) : c.theme_color( Color::Background ) );
    const auto label = fitted( c, text, Size::Small, b.w - 8 );
    c.text( b.x + ( b.w - c.text_width( label.c_str(), Size::Small ) ) / 2,
        b.y + ( b.h - c.text_height( Size::Small ) ) / 2, Size::Small,
        active || pressed ? 0xffff : c.theme_color( Color::Text ), label.c_str() );
}
Button studio_rail_button( PocketOSAppContext& c, int index ) {
    return { 6, workspace_top( c ) + 10 + index * 76, STUDIO_RAIL - 12, 68 };
}
void studio_rail( PocketOSAppContext& c, bool drawing, bool board ) {
    if ( !studio_wide( c ) ) return;
    const int top = workspace_top( c );
    const auto surface = c.theme_color( Color::Surface ), ink = c.theme_color( Color::Text );
    c.fill_rect( 0, top, STUDIO_RAIL, c.height() - top - STUDIO_STATUS, 0, surface );
    c.fill_rect( STUDIO_RAIL - 1, top, 1, c.height() - top - STUDIO_STATUS, 0, c.theme_color( Color::TextMuted ) );
    const char* labels[4];
    if ( drawing && board ) { labels[0]="Track";labels[1]="Side";labels[2]="Layers";labels[3]="Done"; }
    else if ( drawing ) { labels[0]="Part";labels[1]="Line";labels[2]="Label";labels[3]="Done"; }
    else { labels[0]="Open";labels[1]=board?"Layers":"Check";labels[2]="Draw";labels[3]=board?"Fit":"Board"; }
    for ( int i=0;i<4;i++ ) {
        const auto b=studio_rail_button(c,i);
        const int x=b.x+b.w/2,y=b.y+22;
        c.fill_rect(b.x,b.y,b.w,b.h,5,c.theme_color(Color::Background));
        const auto line=[&](int a,int d,int f,int g){ c.line(x+a,y+d,x+f,y+g,ink);c.line(x+a,y+d+1,x+f,y+g+1,ink); };
        const char* label=labels[i];
        if(!std::strcmp(label,"Open")) {line(-16,-9,-5,-9);line(-5,-9,-2,-3);line(-2,-3,16,-3);line(16,-3,12,12);line(12,12,-16,12);line(-16,12,-16,-9);}
        else if(!std::strcmp(label,"Layers")) {for(int k=-8;k<=8;k+=8){line(-15,k,0,k-6);line(0,k-6,15,k);line(15,k,0,k+6);line(0,k+6,-15,k);}}
        else if(!std::strcmp(label,"Done")||!std::strcmp(label,"Check")){line(-13,0,-4,9);line(-4,9,14,-10);}
        else if(!std::strcmp(label,"Draw")||!std::strcmp(label,"Line")||!std::strcmp(label,"Track")) {line(-14,12,-14,-2);line(-14,-2,7,-2);line(7,-2,7,-13);line(4,12,14,2);}
        else {line(-13,-12,13,-12);line(13,-12,13,12);line(13,12,-13,12);line(-13,12,-13,-12);line(-19,-5,-13,-5);line(13,5,19,5);}
        const char* short_name=!std::strcmp(label,"Check")?"ERC":!std::strcmp(label,"Layers")?"Lyrs":label;
        const auto name=fitted(c,short_name,Size::Small,b.w-4);
        c.text(b.x+(b.w-c.text_width(name.c_str(),Size::Small))/2,b.y+44,Size::Small,ink,name.c_str());
    }
}
void studio_status( PocketOSAppContext& c, const char* value ) {
    if ( !enabled ) return;
    c.fill_rect( 0, c.height() - STUDIO_STATUS, c.width(), STUDIO_STATUS, 0, c.theme_color( Color::Surface ) );
    c.text( MARGIN, c.height() - STUDIO_STATUS + 4, Size::Small,
            c.theme_color( Color::TextMuted ), fitted( c, value, Size::Small, c.width() - 2 * MARGIN ).c_str() );
}
}
