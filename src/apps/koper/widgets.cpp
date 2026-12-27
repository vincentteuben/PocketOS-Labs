//
//  PocketOS Labs - RIZZISTA - pieces of the screen
//

// Includes
#include "widgets.h"
#include "studio.h"

#include <algorithm>

namespace pocketos::koper {

bool wide( PocketOSAppContext& c ) {
    return c.width() > c.height();
}

int toolbar( PocketOSAppContext& c, int total ) {
    return studio_enabled() || wide( c ) ? 0 : TOOLBAR + ( total > ONE_ROW ? TOOLBAR_ROW : 0 );
}

Button tool( PocketOSAppContext& c, int index, int total ) {
    if ( studio_wide( c ) ) {
        const int step = ( c.width() - 230 ) / total;
        return { 8 + index * step, HEADER + 6, step - 8, STUDIO_TOOLS - 12 };
    }
    if ( studio_enabled() ) return studio_cell( c, index );
    if ( wide( c ) ) {
        const int step = ( c.height() - HEADER - MARGIN ) / total;
        return { c.width() - SIDEBAR + 8, HEADER + 8 + index * step, SIDEBAR - 16, step - 10 };
    }

    const int row = total > ONE_ROW ? ( total + 1 ) / 2 : total;
    const int step = ( c.width() - 2 * MARGIN + 10 ) / row;
    return { MARGIN + index % row * step, c.height() - toolbar( c, total ) + 14 + index / row * TOOLBAR_ROW, step - 10, TOOLBAR - 28 };
}

static Button header_button( PocketOSAppContext& c, int index ) {
    return { c.width() - MARGIN - BACK_WIDTH - index * ( BACK_WIDTH + 10 ), 8, BACK_WIDTH, HEADER - 20 };
}

void draw_changes( PocketOSAppContext& c, const Changes& changes ) {
    const auto keep = header_button( c, 0 ), revert = header_button( c, 1 ), again = header_button( c, 2 );
    if ( changes.unsaved ) c.gui_button( keep.x, keep.y, keep.w, keep.h, changes.saving ? "..." : "Save", false, !changes.saving );
    if ( changes.undo ) c.gui_button( revert.x, revert.y, revert.w, revert.h, "Undo" );
    if ( changes.redo ) c.gui_button( again.x, again.y, again.w, again.h, "Redo" );
}

// Only a button that is there does something, so a second tap on Undo cannot become Save.
Press changes_at( PocketOSAppContext& c, const Changes& changes, int x ) {
    if ( !changes.any() ) return Press::None;
    if ( x >= header_button( c, 0 ).x - 5 ) return Press::Save;
    if ( x >= header_button( c, 1 ).x - 5 ) return Press::Undo;
    return changes.redo && x >= header_button( c, 2 ).x - 5 ? Press::Redo : Press::None;
}

std::string fitted( PocketOSAppContext& c, std::string value, Size size, int width ) {
    if ( c.text_width( value.c_str(), size ) <= width ) return value;
    while ( !value.empty() && c.text_width( ( value + "..." ).c_str(), size ) > width ) value.pop_back();
    return value + "...";
}

std::string count( int number, const char* one, const char* many ) {
    return std::to_string( number ) + " " + ( number == 1 ? one : many );
}

void panel_button( PocketOSAppContext& c, const Button& b, const char* label, bool selected ) {
    constexpr int EDGE = 3;
    c.fill_rect( b.x, b.y, b.w, b.h, 16, c.theme_color( Color::Background ) );
    c.gui_button( b.x + EDGE, b.y + EDGE, b.w - 2 * EDGE, b.h - 2 * EDGE, label, false, selected );
}

void draw_sign( PocketOSAppContext& c, const Button& b, bool plus ) {
    constexpr int SIGN = 26, STROKE = 4;
    const int x = b.x + b.w / 2, y = b.y + b.h / 2;
    const uint16_t ink = c.theme_color( Color::Text );
    c.fill_rect( x - SIGN / 2, y - STROKE / 2, SIGN, STROKE, 0, ink );
    if ( plus ) c.fill_rect( x - STROKE / 2, y - SIGN / 2, STROKE, SIGN, 0, ink );
}

std::vector<std::string> wrapped( PocketOSAppContext& c, std::string text, int width, size_t most ) {
    std::vector<std::string> rows;
    while ( rows.size() + 1 < most && c.text_width( text.c_str(), Size::Small ) > width ) {
        size_t end = 0;
        for ( size_t at = text.find( ' ' ); at != text.npos && c.text_width( text.substr( 0, at ).c_str(), Size::Small ) <= width; at = text.find( ' ', at + 1 ) ) end = at;
        if ( end ) {
            rows.push_back( text.substr( 0, end ) );
            text.erase( 0, end + 1 );
            continue;
        }
        // One long word, such as the name of a file.
        end = 1;
        while ( end < text.size() && c.text_width( text.substr( 0, end + 1 ).c_str(), Size::Small ) <= width ) ++end;
        if ( const auto part = text.find_last_of( "_-:/", end - 1 ); part != text.npos && part >= end / 2 ) end = part + 1;
        rows.push_back( text.substr( 0, end ) );
        text.erase( 0, end );
    }
    rows.push_back( fitted( c, text, Size::Small, width ) );
    return rows;
}

int card( PocketOSAppContext& c, const Canvas& area, const std::string& title, const std::string& second, const std::string& third,
    uint16_t accent, int height, int taken ) {
    constexpr int ROW = 26;
    const int w = area.w - 2 * MARGIN, room = w - 52 - taken;
    const size_t most = height == CARD && !taken ? 4 : 3;
    const auto above = wrapped( c, second, room, most ), below = wrapped( c, third, room, most );
    height += int( above.size() + below.size() - 2 ) * ROW;
    const int y = area.y + area.h - height;
    c.fill_rect( area.x + MARGIN - 4, y - 4, w + 8, height + 4, 24, c.theme_color( Color::Background ) );
    if ( studio_enabled() ) c.fill_rect( area.x + MARGIN, y, w, height - 8, 5, c.theme_color( Color::Surface ) );
    else c.gui_panel( area.x + MARGIN, y, w, height - 8, 20, true );
    c.fill_rect( area.x + MARGIN + 14, y + 18, 6, CARD - 44 + int( above.size() + below.size() - 2 ) * ROW, 3, accent );

    const int x = area.x + MARGIN + 34;
    // A long title is in small letters rather than cut off.
    const bool small = c.text_width( title.c_str(), Size::Normal ) > room;
    c.text( x, y + ( small ? 22 : 14 ), small ? Size::Small : Size::Normal, c.theme_color( Color::Text ), fitted( c, title, small ? Size::Small : Size::Normal, room ).c_str() );
    int line = y + 56;
    for ( const auto& row : above ) c.text( x, line, Size::Small, c.theme_color( Color::Text ), row.c_str() ), line += ROW;
    for ( const auto& row : below ) c.text( x, line, Size::Small, c.theme_color( Color::TextMuted ), row.c_str() ), line += ROW;
    return height;
}

Button card_button( PocketOSAppContext& c, const Canvas& area, int index, int total, int at_least ) {
    const int bottom = area.y + area.h - 8;
    if ( wide( c ) && ( !studio_enabled() || studio_wide( c ) ) ) return { area.x + area.w - MARGIN - ( total - index ) * ( at_least + 14 ), bottom - 92, at_least, 64 };

    const int w = ( area.w - 2 * MARGIN - 14 * ( total + 1 ) ) / total;
    return { area.x + MARGIN + 14 + index * ( w + 14 ), bottom - 78, w, 64 };
}

int card_with_buttons( PocketOSAppContext& c, const Canvas& area, const std::string& title, const std::string& second, const std::string& third,
    const std::vector<const char*>& labels, int at_least ) {
    const int total = int( labels.size() );
    const bool side = wide( c ) && ( !studio_enabled() || studio_wide( c ) );
    const int height = card( c, area, title, second, third, c.theme_color( Color::AccentBright ), CARD + ( total && !side ? CARD_BUTTONS : 0 ), side ? total * ( at_least + 14 ) : 0 );
    for ( int i = 0; i < total; ++i ) {
        const auto b = card_button( c, area, i, total, at_least );
        if ( studio_enabled() ) studio_button( c, b, labels[size_t( i )] );
        else panel_button( c, b, labels[size_t( i )] );
    }
    return height;
}

} // namespace pocketos::koper
