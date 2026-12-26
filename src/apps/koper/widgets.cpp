//
//  PocketOS Labs - RIZZISTA - pieces of the screen
//

// Includes
#include "widgets.h"

#include <algorithm>

namespace pocketos::koper {

bool wide( PocketOSAppContext& c ) {
    return c.width() > c.height();
}

Button tool( PocketOSAppContext& c, int index ) {
    if ( wide( c ) ) {
        const int step = ( c.height() - HEADER - MARGIN ) / BUTTONS;
        return { c.width() - SIDEBAR + 8, HEADER + 8 + index * step, SIDEBAR - 16, step - 10 };
    }

    const int step = ( c.width() - 2 * MARGIN + 10 ) / BUTTONS;
    return { MARGIN + index * step, c.height() - TOOLBAR + 14, step - 10, TOOLBAR - 28 };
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

// Breaks a text at its spaces. What does not fit in (most) lines ends with dots.
static std::vector<std::string> wrapped( PocketOSAppContext& c, std::string text, int width, size_t most ) {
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
    c.fill_rect( MARGIN - 4, y - 4, w + 8, height + 4, 24, c.theme_color( Color::Background ) );
    c.gui_panel( MARGIN, y, w, height - 8, 20, true );
    c.fill_rect( MARGIN + 14, y + 18, 6, CARD - 44 + int( above.size() + below.size() - 2 ) * ROW, 3, accent );

    const int x = MARGIN + 34;
    c.text( x, y + 14, Size::Normal, c.theme_color( Color::Text ), fitted( c, title, Size::Normal, room ).c_str() );
    int line = y + 56;
    for ( const auto& row : above ) c.text( x, line, Size::Small, c.theme_color( Color::Text ), row.c_str() ), line += ROW;
    for ( const auto& row : below ) c.text( x, line, Size::Small, c.theme_color( Color::TextMuted ), row.c_str() ), line += ROW;
    return height;
}

} // namespace pocketos::koper
