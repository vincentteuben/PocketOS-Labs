//
//  PocketOS Labs - RIZZISTA - view of a sheet
//

// Includes
#include "view.h"
#include "pocketos/resource.h"

#include <algorithm>
#include <cmath>

namespace pocketos::koper {

namespace {

constexpr int READABLE = 8;          // Smallest text cell in pixels.
constexpr int LARGEST = 4000;
constexpr uint16_t WARNING = 0xD9A6; // Red that reads on light and dark.

int whole( float value ) {
    return int( std::lround( value ) );
}

uint16_t color_of( PocketOSAppContext& c, Role role ) {
    using Color = PocketOSThemeColor;

    switch ( role ) {
    case Role::Wire:
    case Role::Bus: return c.theme_color( Color::Accent );
    case Role::Label:
    case Role::Sheet: return c.theme_color( Color::AccentBright );
    case Role::Value:
    case Role::PinNumber:
    case Role::Note: return c.theme_color( Color::TextMuted );
    case Role::Mark: return WARNING;
    default: return c.theme_color( Color::Text );
    }
}

// Turns text a quarter to the left with the coverage of the system font.
// PocketOS itself draws horizontal text only.
void standing_text( PocketOSAppContext& c, const std::string& value, int left, int bottom, int height,
    uint16_t color ) {
    static std::vector<uint8_t> mask;

    const auto& font = pocket_os_system_font();
    const auto& atlas = *font.atlas;
    if ( atlas.format != PocketOSSurfaceFormat::Mask2Bpp ) return;

    const float ratio = float( font.cell_height ) / float( height ); // Font pixels for one screen pixel.
    const int length = whole( text_width( value ) * float( height ) / CELL_PER_CAPITAL ) + 1;
    if ( length <= 0 || length > 4096 || height > 512 ) return;
    mask.assign( size_t( length ) * size_t( height ), 0 );

    const auto* pixels = static_cast<const uint8_t*>( atlas.data );
    const size_t stride = ( size_t( atlas.width ) * 2 + 7 ) / 8;
    constexpr int SAMPLES = 3;
    float start = 0;

    for ( const char sign : value ) {
        const auto code = uint8_t( sign );
        if ( code < font.char_start || code > font.char_end ) continue;

        const int index = code - font.char_start;
        const int cell_x = index % font.atlas_columns * font.cell_width;
        const int cell_y = index / font.atlas_columns * font.cell_height;
        const float advance = float( font.advances[index] ) / ratio;
        const float ink = float( std::min<int>( font.cell_width, font.advances[index] + 1 ) ) / ratio;

        for ( int along = int( start ); along < std::min( length, int( start + ink ) + 1 ); ++along )
            for ( int down = 0; down < height; ++down ) {
                int sum = 0;
                for ( int sample = 0; sample < SAMPLES * SAMPLES; ++sample ) {
                    const float u = ( float( along ) - start + ( float( sample % SAMPLES ) + 0.5f ) / SAMPLES ) * ratio;
                    const float v = ( float( down ) + ( float( sample / SAMPLES ) + 0.5f ) / SAMPLES ) * ratio;
                    if ( u < 0 || u >= float( font.cell_width ) || v >= float( font.cell_height ) ) continue;

                    const int x = cell_x + int( u ), y = cell_y + int( v );
                    sum += pixels[size_t( y ) * stride + size_t( x ) / 4] >> ( 6 - 2 * ( x % 4 ) ) & 3;
                }

                // Along the text is up on the screen, down is to the right.
                auto& target = mask[size_t( length - 1 - along ) * size_t( height ) + size_t( down )];
                target = uint8_t( std::max<int>( target, sum * 255 / ( 3 * SAMPLES * SAMPLES ) ) );
            }

        start += advance;
    }

    const PocketOSSurface surface{ PocketOSSurfaceFormat::Mask8Bpp, uint16_t( height ), uint16_t( length ),
        mask.size(), mask.data() };
    c.draw_image( PocketOSImage{ PocketOSImageType::Mask, &surface }, left, bottom - length, 1, color );
}

} // namespace


void View::fit( const Box& box, bool at_once, int foot ) {
    const Box room = box.grown( margin_ );
    const float s = std::min( float( canvas_.w ) / room.width(), float( std::max( canvas_.h - foot, 1 ) ) / room.height() );
    goal_ = room.center();
    goal_scale_ = std::clamp( s, MIN_SCALE, fitted_ );
    goal_.y += float( foot ) / 2 / goal_scale_;
    if ( at_once ) step( false );
}

void View::pan( float dx, float dy ) {
    goal_.x -= dx / scale_;
    goal_.y -= dy / scale_;

    // A finger moves the paper directly, without easing.
    center_ = goal_;
}

void View::zoom( float factor, float x, float y ) {
    const float next = std::clamp( goal_scale_ * factor, MIN_SCALE, max_scale_ );

    // Keep the place under the finger where it is.
    const float from_x = x - float( canvas_.x ) - float( canvas_.w ) / 2;
    const float from_y = y - float( canvas_.y ) - float( canvas_.h ) / 2;
    goal_.x += from_x / goal_scale_ - from_x / next;
    goal_.y += from_y / goal_scale_ - from_y / next;
    goal_scale_ = next;
}

void View::look_at( Point place, float scale ) {
    goal_ = place;
    goal_scale_ = std::clamp( scale, MIN_SCALE, max_scale_ );
}

bool View::step( bool animated ) {
    const float left = std::fabs( std::log( goal_scale_ / scale_ ) ) +
        ( std::fabs( goal_.x - center_.x ) + std::fabs( goal_.y - center_.y ) ) * scale_ / 200.0f;

    if ( !animated || left < 0.004f ) {
        const bool changed = left > 0;
        scale_ = goal_scale_;
        center_ = goal_;
        return changed;
    }

    constexpr float EASE = 0.35f;
    scale_ *= std::pow( goal_scale_ / scale_, EASE );
    center_.x += ( goal_.x - center_.x ) * EASE;
    center_.y += ( goal_.y - center_.y ) * EASE;
    return true;
}

Point View::to_sheet( float x, float y ) const {
    return { center_.x + ( x - float( canvas_.x ) - float( canvas_.w ) / 2 ) / scale_,
        center_.y + ( y - float( canvas_.y ) - float( canvas_.h ) / 2 ) / scale_ };
}


void View::line( PocketOSAppContext& c, Point a, Point b, int width, uint16_t color ) const {
    float x0 = screen_x( a.x ), y0 = screen_y( a.y ), x1 = screen_x( b.x ), y1 = screen_y( b.y );

    // Cut at the canvas, so a deep zoom never overflows a screen coordinate.
    const float edge = float( width ) + 2;
    const float left = float( canvas_.x ) - edge, right = float( canvas_.x + canvas_.w ) + edge;
    const float top = float( canvas_.y ) - edge, bottom = float( canvas_.y + canvas_.h ) + edge;
    const float dx = x1 - x0, dy = y1 - y0;
    float from = 0, to = 1;
    const auto clip = [&]( float direction, float room ) {
        if ( direction == 0 ) return room >= 0;
        const float t = room / direction;
        if ( direction < 0 ) from = std::max( from, t );
        else to = std::min( to, t );
        return from <= to;
    };
    if ( !clip( -dx, x0 - left ) || !clip( dx, right - x0 ) || !clip( -dy, y0 - top ) || !clip( dy, bottom - y0 ) )
        return;

    x1 = x0 + dx * to;
    y1 = y0 + dy * to;
    x0 += dx * from;
    y0 += dy * from;

    const int ax = whole( x0 ), ay = whole( y0 ), bx = whole( x1 ), by = whole( y1 );
    const int half = width / 2;

    if ( ax == bx || ay == by ) {
        // Straight lines share whole pixels, so corners and pins join exactly.
        c.fill_rect( std::min( ax, bx ) - half, std::min( ay, by ) - half, std::abs( bx - ax ) + width,
            std::abs( by - ay ) + width, 0, color );
        return;
    }

    if ( width > 12 ) {
        // A slanted beam is an area; line by line would take too long.
        const float half_width = float( width ) / 2 / std::hypot( x1 - x0, y1 - y0 );
        const Point side{ -( y1 - y0 ) * half_width, ( x1 - x0 ) * half_width };
        area( c, { to_sheet( x0 + side.x, y0 + side.y ), to_sheet( x1 + side.x, y1 + side.y ),
                     to_sheet( x1 - side.x, y1 - side.y ), to_sheet( x0 - side.x, y0 - side.y ) }, color );
        return;
    }

    const bool steep = std::abs( by - ay ) > std::abs( bx - ax );
    for ( int i = 0; i < width; ++i ) {
        const int shift = i - half;
        c.ui_line( ax + ( steep ? shift : 0 ), ay + ( steep ? 0 : shift ), bx + ( steep ? shift : 0 ),
            by + ( steep ? 0 : shift ), color );
    }
}

// Fills any outline, row by row.
void View::area( PocketOSAppContext& c, const std::vector<Point>& points, uint16_t color ) const {
    Box box;
    for ( const auto& p : points ) box.add( Point{ screen_x( p.x ), screen_y( p.y ) } );

    const int first = std::max( canvas_.y, int( std::floor( box.y0 ) ) );
    const int last = std::min( canvas_.y + canvas_.h - 1, int( std::ceil( box.y1 ) ) );
    if ( box.x1 < float( canvas_.x ) || box.x0 > float( canvas_.x + canvas_.w ) ) return;

    std::vector<float> cuts;
    for ( int row = first; row <= last; ++row ) {
        const float y = float( row ) + 0.5f;
        cuts.clear();

        for ( size_t i = 0, k = points.size() - 1; i < points.size(); k = i++ ) {
            const float ya = screen_y( points[k].y ), yb = screen_y( points[i].y );
            if ( ( ya > y ) == ( yb > y ) ) continue;
            const float xa = screen_x( points[k].x ), xb = screen_x( points[i].x );
            cuts.push_back( xa + ( y - ya ) * ( xb - xa ) / ( yb - ya ) );
        }

        std::sort( cuts.begin(), cuts.end() );
        for ( size_t i = 1; i < cuts.size(); i += 2 ) {
            const int x0 = std::max( canvas_.x, whole( std::max( cuts[i - 1], -1e6f ) ) );
            const int x1 = std::min( canvas_.x + canvas_.w, whole( std::min( cuts[i], 1e6f ) ) );
            if ( x1 > x0 ) c.fill_rect( x0, row, x1 - x0, 1, 0, color );
        }
    }
}

void View::text( PocketOSAppContext& c, const Text& text, uint16_t color, uint16_t faint ) const {
    const Box box = text.box();
    const float x0 = screen_x( box.x0 ), x1 = screen_x( box.x1 );
    const float y0 = screen_y( box.y0 ), y1 = screen_y( box.y1 );
    if ( x1 < float( canvas_.x ) || x0 > float( canvas_.x + canvas_.w ) || y1 < float( canvas_.y ) ||
        y0 > float( canvas_.y + canvas_.h ) )
        return;

    const int cell = whole( std::min( text.height * scale_ * CELL_PER_CAPITAL, 1e6f ) );

    if ( cell < READABLE ) {
        // Too small to read: a faint bar shows that there is text.
        if ( cell >= 3 )
            c.fill_rect( whole( x0 ), whole( y0 ), std::max( 1, whole( x1 - x0 ) ), std::max( 1, whole( y1 - y0 ) ), 0, faint );
        return;
    }

    // Letters larger than the screen show nothing but a colour, and their size
    // no longer fits the integers of the text renderer.
    if ( cell > LARGEST ) return;

    // Capitals fill rows 1 to 25 of the 33 rows in a font cell.
    const float above = float( cell ) * 1.0f / 33.0f;

    if ( text.vertical )
        standing_text( c, text.value, whole( x0 - above ), whole( y1 ), cell, color );
    else
        c.text_at_height( whole( x0 ), whole( y0 - above ), PocketOSTextSize::Normal, cell, color, text.value.c_str() );

    // At small sizes the font loses its point, and 3.3V would read as 33V.
    if ( cell < 18 )
        for ( size_t at = text.value.find( '.' ); at != std::string::npos; at = text.value.find( '.', at + 1 ) ) {
            if ( at + 1 == text.value.size() || !std::isdigit( uint8_t( text.value[at + 1] ) ) ) continue;
            const auto before = text.value.substr( 0, at );
            const float middle = text.vertical ? ( text_width( before ) + text_width( "." ) / 2 ) * text.height * scale_
                : float( c.text_width_at_height( before.c_str(), PocketOSTextSize::Normal, cell ) ) + text_width( "." ) / 2 * text.height * scale_;
            const int size = cell < 12 ? 1 : 2;
            const int px = text.vertical ? whole( y1 - middle ) : whole( x0 + middle );
            if ( text.vertical ) c.fill_rect( whole( x1 ) - size, px - size / 2, size, size + 1, 0, color );
            else c.fill_rect( px - size / 2, whole( y1 ) - size, size + 1, size, 0, color );
        }

    for ( const auto& [begin, end] : text.bars ) {
        const float from = text_width( text.value.substr( 0, begin ) ) * text.height;
        const float to = text_width( text.value.substr( 0, end ) ) * text.height;
        const float gap = text.height * 0.25f;
        const int width = std::max( 1, whole( text.height * scale_ * 0.09f ) );

        if ( text.vertical )
            line( c, { box.x0 - gap, box.y1 - from }, { box.x0 - gap, box.y1 - to }, width, color );
        else
            line( c, { box.x0 + from, box.y0 - gap }, { box.x0 + to, box.y0 - gap }, width, color );
    }
}

void View::draw( PocketOSAppContext& c, const Schematic& schematic, int selected ) const {
    const uint16_t surface = c.theme_color( PocketOSThemeColor::Surface );

    // Filled bodies lie below every line.
    for ( const auto& a : schematic.areas ) area( c, a.points, a.solid ? color_of( c, a.role ) : surface );

    for ( const auto& l : schematic.lines ) {
        int width = std::max( 1, whole( l.width * scale_ ) );
        if ( l.role == Role::Wire && scale_ >= 4 ) width = std::max( width, 2 );
        if ( l.role == Role::Bus ) width = std::max( width, 3 );
        line( c, l.a, l.b, width, color_of( c, l.role ) );
    }

    for ( const auto& d : schematic.dots ) {
        const float x = screen_x( d.center.x ), y = screen_y( d.center.y );
        const int radius = std::max( 2, whole( d.radius * scale_ ) );
        if ( x < float( canvas_.x - radius ) || x > float( canvas_.x + canvas_.w + radius ) ||
            y < float( canvas_.y - radius ) || y > float( canvas_.y + canvas_.h + radius ) )
            continue;
        c.ui_fill_circle( whole( x ), whole( y ), radius, color_of( c, d.role ) );
    }

    for ( const auto& t : schematic.texts ) text( c, t, color_of( c, t.role ), surface );

    if ( selected >= 0 && size_t( selected ) < schematic.symbols.size() ) {
        // Around the part with its own texts, or the frame would run through them.
        Box b = schematic.symbols[size_t( selected )].box;
        for ( const auto& t : schematic.texts )
            if ( t.symbol == selected && !t.value.empty() ) b.add( t.box() );
        draw_box( c, b.grown( 1.0f ), c.theme_color( PocketOSThemeColor::AccentBright ) );
    }
}

void View::draw_box( PocketOSAppContext& c, const Box& b, uint16_t color ) const {
    line( c, { b.x0, b.y0 }, { b.x1, b.y0 }, 3, color );
    line( c, { b.x1, b.y0 }, { b.x1, b.y1 }, 3, color );
    line( c, { b.x1, b.y1 }, { b.x0, b.y1 }, 3, color );
    line( c, { b.x0, b.y1 }, { b.x0, b.y0 }, 3, color );
}

void View::draw_paper( PocketOSAppContext& c, const Box& page ) const {
    constexpr float PITCH = 2.54f;
    constexpr float SMALLEST = 14; // Pixels between two dots.
    const uint16_t color = c.theme_color( PocketOSThemeColor::Surface );
    if ( page.empty() ) return;
    draw_box( c, page, color );
    if ( PITCH * scale_ < SMALLEST ) return;

    const Point low = to_sheet( float( canvas_.x ), float( canvas_.y ) );
    const Point high = to_sheet( float( canvas_.x + canvas_.w ), float( canvas_.y + canvas_.h ) );
    constexpr int size = 3;
    for ( int k = int( std::ceil( std::max( low.y, page.y0 ) / PITCH ) ); float( k ) * PITCH <= std::min( high.y, page.y1 ); ++k )
        for ( int i = int( std::ceil( std::max( low.x, page.x0 ) / PITCH ) ); float( i ) * PITCH <= std::min( high.x, page.x1 ); ++i )
            c.fill_rect( whole( screen_x( float( i ) * PITCH ) ) - size / 2, whole( screen_y( float( k ) * PITCH ) ) - size / 2, size, size, 0, color );
}

void View::draw_ghost( PocketOSAppContext& c, const Schematic& schematic, int symbol, Point shift, uint16_t color ) const {
    for ( const auto& l : schematic.lines )
        if ( l.symbol == symbol ) line( c, { l.a.x + shift.x, l.a.y + shift.y }, { l.b.x + shift.x, l.b.y + shift.y }, 2, color );
}

void View::draw_marker( PocketOSAppContext& c, Point place, uint16_t color ) const {
    constexpr int CORNERS = 32;
    const float radius = std::max( 14.0f / scale_, 2.0f );
    Point before{ place.x + radius, place.y };

    for ( int i = 1; i <= CORNERS; ++i ) {
        const float angle = float( i ) * 6.2831853f / CORNERS;
        const Point next{ place.x + radius * std::cos( angle ), place.y + radius * std::sin( angle ) };
        line( c, before, next, 3, color );
        before = next;
    }
}

} // namespace pocketos::koper
