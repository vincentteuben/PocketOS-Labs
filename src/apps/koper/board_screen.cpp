//
//  PocketOS Labs - RIZZISTA - screen for a board
//

// Includes
#include "board_screen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

namespace pocketos::koper {

namespace {

constexpr int PANEL = 300;
constexpr int PANEL_FROM = 1000; // Pixels; on a narrower screen the panel starts closed.
constexpr int LAYER_ROW = 50;
constexpr int PROPERTY_ROW = 30;
constexpr int PANEL_TITLE = 48;
constexpr int SWATCH = 26;
constexpr int NAMES = 108;         // Width of the names of the properties.

std::string number( float value, int decimals ) {
    char text[32];
    std::snprintf( text, sizeof( text ), "%.*f", decimals, double( value ) );
    std::string result = text;
    if ( result.find( '.' ) != std::string::npos ) {
        while ( result.back() == '0' ) result.pop_back();
        if ( result.back() == '.' ) result.pop_back();
    }
    return result == "-0" ? "0" : result;
}

std::string millimetres( float value ) { return number( value, 2 ) + " mm"; }

// The name in the file, and which side it is on.
std::string layer_name( const BoardLayer& layer ) {
    if ( layer.title != layer.name ) return layer.title;
    if ( layer.name == "Edge.Cuts" ) return "Edge.Cuts";
    if ( layer.name.rfind( "F.", 0 ) == 0 ) return layer.name + " (front)";
    if ( layer.name.rfind( "B.", 0 ) == 0 ) return layer.name + " (back)";
    return layer.name;
}

} // namespace


const char* BoardScreen::open( std::string content, std::string title ) {
    auto next = std::make_unique<Board>();
    if ( const char* error = next->load( std::move( content ) ) ) return error;

    *this = {};
    board_ = std::move( next );
    title_ = std::move( title );
    picture_.open( *board_ );
    for ( size_t i = 0; i < board_->layers.size(); ++i )
        if ( !board_->layers[i].empty() || board_->layers[i].kind == LayerKind::Copper ) listed_.push_back( int( i ) );
    return nullptr;
}

Canvas BoardScreen::panel( PocketOSAppContext& c ) const {
    if ( layers_open_ != 1 ) return {};
    if ( wide( c ) ) return { c.width() - SIDEBAR - PANEL, HEADER, PANEL, c.height() - HEADER };
    const int room = c.height() - HEADER - TOOLBAR;
    const int h = std::min( room / 2, PANEL_TITLE + int( listed_.size() ) * LAYER_ROW + 16 );
    return { 0, HEADER + room - h, c.width(), h };
}

Canvas BoardScreen::area( PocketOSAppContext& c ) const {
    const bool side = wide( c );
    const auto beside = panel( c );
    return { 0, HEADER, c.width() - ( side ? SIDEBAR + beside.w : 0 ), c.height() - HEADER - ( side ? 0 : TOOLBAR + beside.h ) };
}

Canvas BoardScreen::list( PocketOSAppContext& c ) const {
    const auto all = panel( c );
    int h = all.h - PANEL_TITLE - 12;
    // On a wide screen the foot is for what is chosen, but some layers stay in sight.
    if ( wide( c ) && has_choice() ) h = std::max( 2 * LAYER_ROW, h - PANEL_TITLE - 12 - int( lines( c ).size() ) * PROPERTY_ROW );
    if ( h < int( listed_.size() ) * LAYER_ROW ) h -= h % LAYER_ROW;
    return { all.x, all.y + PANEL_TITLE, all.w, std::min( h, int( listed_.size() ) * LAYER_ROW ) };
}

std::string BoardScreen::size() const {
    const auto& size = board_->size;
    return size.empty() ? std::string() : number( size.width(), 1 ) + " x " + number( size.height(), 1 ) + " mm";
}

bool BoardScreen::incomplete() const {
    return board_->newer_format || !board_->not_shown.empty() || board_->lost_letters;
}

// What the panel and the card tell about the choice.
std::vector<BoardScreen::Row> BoardScreen::properties() const {
    std::vector<Row> rows;
    if ( choice_.part != NO_OWNER ) {
        const auto& part = board_->parts[size_t( choice_.part )];
        const auto colon = part.library.find( ':' );
        rows.push_back( { "Name", part.reference } );
        rows.push_back( { "Value", part.value } );
        // The net comes early, because a tap on a pad asks for that.
        if ( choice_.pad >= 0 ) {
            const auto& pad = board_->pads[size_t( choice_.pad )];
            rows.push_back( { "Pad", pad.number.empty() ? "Without a number" : pad.number } );
            if ( !pad.function.empty() ) rows.push_back( { "Pin", pad.function } );
            rows.push_back( { "Net", pad.net == NO_NET ? "Not connected" : board_->nets[size_t( pad.net )] } );
        }
        rows.push_back( { "Package", colon == std::string::npos ? part.library : part.library.substr( colon + 1 ) } );
        rows.push_back( { "Side", part.back ? "Back" : "Front" } );
        if ( part.dnp ) rows.push_back( { "Placed", "No" } );
        if ( choice_.pad < 0 && !part.kind.empty() ) rows.push_back( { "Kind", part.kind } );
        rows.push_back( { "X, Y mm", number( part.at.x, 2 ) + ", " + number( part.at.y, 2 ) } );
        rows.push_back( { "Turned", number( part.angle, 1 ) + " degrees" } );
        if ( choice_.pad < 0 ) rows.push_back( { "Pads", std::to_string( part.pads ) } );
    }
    if ( choice_.pad < 0 && choice_.net != NO_NET ) {
        std::set<int> parts;
        int pads = 0, tracks = 0, vias = 0;
        for ( const auto& p : board_->pads )
            if ( p.net == choice_.net ) ++pads, parts.insert( p.part );
        for ( const auto& layer : board_->layers )
            for ( const auto& s : layer.strokes )
                if ( s.net == choice_.net && s.part == NO_OWNER && ( s.a.x != s.b.x || s.a.y != s.b.y ) ) ++tracks;
        for ( const auto& h : board_->holes )
            if ( h.via && h.drill.net == choice_.net ) ++vias;
        rows.push_back( { "Net", board_->nets[size_t( choice_.net )] } );
        rows.push_back( { "Parts", std::to_string( parts.size() ) } );
        rows.push_back( { "Pads", std::to_string( pads ) } );
        rows.push_back( { "Tracks", std::to_string( tracks ) } );
        rows.push_back( { "Vias", std::to_string( vias ) } );
    }
    return rows;
}


// The same for the panel. A long value goes on in the next lines, below its name.
std::vector<BoardScreen::Row> BoardScreen::lines( PocketOSAppContext& c ) const {
    constexpr size_t MOST = 4;
    std::vector<Row> result;
    for ( const auto& row : properties() ) {
        constexpr int WHOLE = PANEL - 2 * MARGIN;
        if ( c.text_width( row.value.c_str(), Size::Small ) <= WHOLE - NAMES ) {
            result.push_back( { row.name, row.value } );
            continue;
        }
        result.push_back( { row.name, "" } );
        std::string rest = row.value;
        for ( size_t line = 1; !rest.empty(); ++line ) {
            size_t length = rest.size();
            while ( length > 1 && c.text_width( rest.substr( 0, length ).c_str(), Size::Small ) > WHOLE ) --length;
            // Rather between two words than inside one.
            if ( length < rest.size() )
                if ( const auto end = rest.find_last_of( " _-/", length - 1 ); end != std::string::npos && end >= length / 2 ) length = end + 1;
            if ( line == MOST ) length = rest.size(); // The last line gets the dots.
            result.push_back( { "", fitted( c, rest.substr( 0, length ), Size::Small, WHOLE ), true } );
            rest.erase( 0, length );
        }
    }
    return result;
}

void BoardScreen::draw_panel( PocketOSAppContext& c ) {
    const auto all = panel( c );
    if ( all.w <= 0 ) return;
    const auto rows = list( c );
    const uint16_t ground = c.theme_color( Color::Background ), ink = c.theme_color( Color::Text ), faint = c.theme_color( Color::TextMuted ), line = c.theme_color( Color::Surface );

    c.fill_rect( all.x, all.y, all.w, all.h, 0, ground );
    scroll( c, 0 );
    const int text_down = ( LAYER_ROW - c.text_height( Size::Small ) ) / 2;
    for ( size_t i = 0; i < listed_.size(); ++i ) {
        const int y = rows.y + int( i ) * LAYER_ROW - int( scrolled_ );
        if ( y + LAYER_ROW <= rows.y || y >= rows.y + rows.h ) continue;
        const bool on = picture_.visible[size_t( listed_[i] )];
        const uint16_t color = BoardView::color_of( *board_, listed_[i] );
        const int left = all.x + MARGIN, middle = y + ( LAYER_ROW - SWATCH ) / 2;
        // A full square is on, an empty one is off.
        const int edge = on ? 3 : 1;
        c.fill_rect( left - edge, middle - edge, SWATCH + 2 * edge, SWATCH + 2 * edge, 8, on ? ink : faint );
        c.fill_rect( left, middle, SWATCH, SWATCH, 6, on ? color : ground );
        c.text( left + SWATCH + 14, y + text_down, Size::Small, on ? ink : faint,
            fitted( c, layer_name( board_->layers[size_t( listed_[i] )] ), Size::Small, all.w - 2 * MARGIN - SWATCH - 14 - 50 ).c_str() );
        const char* state = on ? "on" : "off";
        c.text( all.x + all.w - MARGIN - c.text_width( state, Size::Small ), y + text_down, Size::Small, faint, state );
    }

    // The list slides behind its title and its foot.
    const int foot = rows.y + rows.h;
    c.fill_rect( all.x, all.y, all.w, PANEL_TITLE, 0, ground );
    c.fill_rect( all.x, foot, all.w, all.y + all.h - foot, 0, ground );
    if ( wide( c ) ) c.fill_rect( all.x, all.y, 2, all.h, 0, line );
    else c.fill_rect( all.x, all.y, all.w, 2, 0, line );
    const int title_down = ( PANEL_TITLE - c.text_height( Size::Small ) ) / 2;
    const int hidden = int( listed_.size() ) * LAYER_ROW - rows.h;
    c.text( all.x + MARGIN, all.y + title_down, Size::Small, c.theme_color( Color::AccentBright ), "LAYERS" );
    const char* more = hidden <= 0 ? "tap: on or off" : "drag for more";
    c.text( all.x + all.w - MARGIN - c.text_width( more, Size::Small ), all.y + title_down, Size::Small, faint, more );

    if ( !wide( c ) || !has_choice() ) return;
    const int top = foot + 12;
    c.fill_rect( all.x + MARGIN, top - 6, all.w - 2 * MARGIN, 2, 0, line );
    c.text( all.x + MARGIN, top + title_down, Size::Small, c.theme_color( Color::AccentBright ), choice_.part != NO_OWNER ? "PART" : "NET" );
    int y = top + PANEL_TITLE;
    const auto told = lines( c );
    for ( size_t i = 0; i < told.size(); ++i ) {
        const auto& row = told[i];
        // A name never stands there without its value.
        const size_t needed = i + 1 < told.size() && told[i + 1].whole && !row.whole ? 2 : 1;
        if ( y + int( needed ) * PROPERTY_ROW > all.y + all.h ) break;
        c.text( all.x + MARGIN, y, Size::Small, faint, row.name.c_str() );
        c.text( all.x + MARGIN + ( row.whole ? 0 : NAMES ), y, Size::Small, ink, row.value.c_str() );
        y += PROPERTY_ROW;
    }
}

void BoardScreen::draw_card( PocketOSAppContext& c ) {
    const auto place = area( c );
    const uint16_t accent = c.theme_color( Color::AccentBright );
    const auto& b = *board_;
    if ( information_ ) {
        std::string second = size().empty() ? "No closed edge" : size();
        if ( b.thickness > 0 ) second += ", " + number( b.thickness, 2 ) + " thick";
        second += ", " + count( b.copper, "copper layer", "copper layers" ) + ", " + count( b.placed, "part", "parts" );
        std::string third;
        const auto add = [&]( const std::string& value ) { third += ( third.empty() ? "" : ". " ) + value; };
        if ( b.newer_format ) add( "Made with a newer KiCad, something may be missing" );
        std::string missing;
        for ( const auto& [what, amount] : b.not_shown ) missing += ( missing.empty() ? "Not shown: " : ", " ) + what + " (" + std::to_string( amount ) + ")";
        if ( !missing.empty() ) add( missing );
        if ( b.lost_letters ) add( count( b.lost_letters, "letter", "letters" ) + " shown as a question mark" );
        if ( third.empty() ) add( count( int( b.tracks.size() ), "track", "tracks" ) + " and " + count( int( b.vias.size() ), "via", "vias" ) + ". The solder mask is not drawn" );
        card_height_ = card( c, place, b.title.empty() ? title_ : b.title, second, third, incomplete() ? WARNING : accent );
    } else if ( has_choice() && !( wide( c ) && layers_open_ == 1 ) ) {
        if ( choice_.part != NO_OWNER ) {
            const auto& part = b.parts[size_t( choice_.part )];
            const auto colon = part.library.find( ':' );
            std::string third = count( part.pads, "pad", "pads" ) + ", at " + number( part.at.x, 2 ) + " and " + millimetres( part.at.y );
            if ( choice_.pad >= 0 ) {
                const auto& pad = b.pads[size_t( choice_.pad )];
                third = "Pad " + pad.number + ( pad.net == NO_NET ? " is not connected" : " on net " + b.nets[size_t( pad.net )] );
            }
            card_height_ = card( c, place, part.reference + "  " + part.value,
                std::string( part.dnp ? "Not placed, " : "" ) + ( part.back ? "Back, " : "Front, " ) + ( colon == std::string::npos ? part.library : part.library.substr( colon + 1 ) ), third, accent );
        } else {
            std::string second;
            for ( const auto& row : properties() )
                if ( row.name != "Net" ) second += ( second.empty() ? "" : ", " ) + row.name + " " + row.value;
            card_height_ = card( c, place, "Net " + b.nets[size_t( choice_.net )], second, "Everything that is connected to it is lit", accent );
        }
    }
}

void BoardScreen::draw( PocketOSAppContext& c ) {
    if ( layers_open_ < 0 ) layers_open_ = wide( c ) && c.width() >= PANEL_FROM;
    const auto place = area( c );
    picture_.resize( place );
    if ( fresh_ ) picture_.fit( true );
    fresh_ = false;
    picture_.view.step( c.animations_enabled() );

    const uint16_t ground = c.theme_color( Color::Background );
    c.clear( ground );
    picture_.draw( c, *board_, choice_ );
    c.fill_rect( 0, 0, c.width(), HEADER, 0, ground );
    if ( wide( c ) ) c.fill_rect( c.width() - SIDEBAR, HEADER, SIDEBAR, c.height() - HEADER, 0, ground );
    else c.fill_rect( 0, c.height() - TOOLBAR, c.width(), TOOLBAR, 0, ground );
    draw_panel( c );
    c.fill_rect( 0, HEADER - 2, c.width(), 2, 0, c.theme_color( Color::Surface ) );

    c.gui_button( MARGIN, 8, BACK_WIDTH, HEADER - 20, "Back" );
    const int x = MARGIN + BACK_WIDTH + 16;
    const std::string right = incomplete() ? "Not all shown" : picture_.back() ? "Back side" : size();
    const int taken = c.text_width( right.c_str(), Size::Small );
    c.text( x, ( HEADER - c.text_height( Size::Normal ) ) / 2, Size::Normal, c.theme_color( Color::Text ), fitted( c, title_, Size::Normal, c.width() - x - taken - 2 * MARGIN ).c_str() );
    c.text( c.width() - MARGIN - taken, ( HEADER - c.text_height( Size::Small ) ) / 2, Size::Small, incomplete() ? WARNING : c.theme_color( Color::TextMuted ), right.c_str() );
    draw_card( c );

    constexpr const char* LABELS[] = { "Open", "", "Fit", "", "Layers", "Flip" };
    const bool lit = pressed_ >= 0 && c.millis() - pressed_at_ < PRESS_MS;
    for ( int i = 0; i < BUTTONS; ++i ) {
        const auto b = tool( c, i );
        const auto what = Tool( i );
        const bool narrow = what == Tool::Layers && c.text_width( LABELS[i], Size::Normal ) > b.w - 16;
        c.gui_button( b.x, b.y, b.w, b.h, narrow ? "Layer" : LABELS[i], lit && pressed_ == i, ( what == Tool::Layers && layers_open_ == 1 ) || ( what == Tool::Flip && picture_.back() ) );
        if ( what == Tool::Minus || what == Tool::Plus ) draw_sign( c, b, what == Tool::Plus );
    }
}


void BoardScreen::scroll( PocketOSAppContext& c, float by ) {
    const float most = float( int( listed_.size() ) * LAYER_ROW - list( c ).h );
    scrolled_ = std::clamp( scrolled_ + by, 0.0f, std::max( most, 0.0f ) );
}

void BoardScreen::press( PocketOSAppContext& c, int index ) {
    const auto place = area( c );
    const float x = float( place.x ) + float( place.w ) / 2, y = float( place.y ) + float( place.h ) / 2;
    pressed_ = index;
    pressed_at_ = c.millis();
    switch ( Tool( index ) ) {
    case Tool::Open: break;
    case Tool::Minus: picture_.view.zoom( 1 / ZOOM_STEP, x, y ); break;
    case Tool::Plus: picture_.view.zoom( ZOOM_STEP, x, y ); break;
    case Tool::Fit: picture_.fit(); break;
    case Tool::Layers: layers_open_ = layers_open_ != 1; break;
    case Tool::Flip:
        picture_.flip();
        // The print and drawings of the other side take over.
        for ( size_t i = 0; i < board_->layers.size(); ++i ) {
            const auto& layer = board_->layers[i];
            const int other = layer.name.rfind( "F.", 0 ) == 0 && layer.kind != LayerKind::Copper ? board_->layer( "B." + layer.name.substr( 2 ) ) : -1;
            if ( other >= 0 ) std::vector<bool>::swap( picture_.visible[i], picture_.visible[size_t( other )] );
        }
        break;
    }
}

// First what is on the near side, then what shines through.
void BoardScreen::tap( Point p ) {
    const Spotlight before = choice_;
    choice_ = {};
    information_ = false;
    const float reach = TOUCH / 2 / picture_.view.scale();
    auto near = picture_.visible;
    for ( size_t i = 0; i < near.size(); ++i )
        if ( board_->layers[i].name != ( picture_.back() ? "B.Cu" : "F.Cu" ) ) near[i] = false;

    bool copper = false;
    for ( size_t i = 0; i < near.size(); ++i ) copper = copper || ( picture_.visible[i] && board_->layers[i].kind == LayerKind::Copper );
    if ( copper ) {
        // A direct hit comes before something that is only close.
        for ( const float distance : { 1e-4f, reach } )
            for ( const auto* layers : { &near, &picture_.visible } ) {
                if ( choice_.pad >= 0 || choice_.net != NO_NET ) break;
                choice_.pad = board_->pad_at( p, *layers, distance );
                if ( choice_.pad < 0 ) choice_.net = board_->track_at( p, *layers, distance );
            }
        if ( choice_.pad >= 0 ) {
            choice_.part = board_->pads[size_t( choice_.pad )].part;
            choice_.net = board_->pads[size_t( choice_.pad )].net;
        }
    }
    if ( choice_.part == NO_OWNER && choice_.net == NO_NET ) choice_.part = board_->part_at( p, picture_.back() );
    if ( copper && choice_.part == NO_OWNER && choice_.net == NO_NET ) {
        choice_.net = board_->area_at( p, near );
        if ( choice_.net == NO_NET ) choice_.net = board_->area_at( p, picture_.visible );
    }

    // The same again puts it away.
    if ( before.part == choice_.part && before.pad == choice_.pad && before.net == choice_.net ) choice_ = {};
}

BoardScreen::Wish BoardScreen::event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    using Type = PocketOSEventType;
    constexpr float KEY_PAN = 80;
    const auto place = area( c ), side = panel( c );
    const auto within = []( const Canvas& a, int x, int y ) { return x >= a.x && x < a.x + a.w && y >= a.y && y < a.y + a.h; };
    used_ = true;

    switch ( e.type ) {
    case Type::DragStart: drag_ = within( place, e.x, e.y ) ? Drag::Picture : within( side, e.x, e.y ) ? Drag::List : Drag::None; return Wish::None;
    case Type::Drag:
        if ( drag_ == Drag::Picture ) picture_.view.pan( e.dx, e.dy );
        if ( drag_ == Drag::List ) scroll( c, -e.dy );
        return Wish::None;
    case Type::DragEnd: drag_ = Drag::None; return Wish::None;
    case Type::KeyLeft: picture_.view.pan( KEY_PAN, 0 ); return Wish::None;
    case Type::KeyRight: picture_.view.pan( -KEY_PAN, 0 ); return Wish::None;
    case Type::KeyUp: picture_.view.pan( 0, KEY_PAN ); return Wish::None;
    case Type::KeyDown: picture_.view.pan( 0, -KEY_PAN ); return Wish::None;
    case Type::KeyNextPage: press( c, int( Tool::Minus ) ); return Wish::None;
    case Type::KeyPreviousPage: press( c, int( Tool::Plus ) ); return Wish::None;
    case Type::Tap: break;
    case Type::KeyEscape:
        used_ = has_choice() || information_;
        choice_ = {};
        information_ = false;
        return Wish::None;
    default: used_ = false; return Wish::None;
    }

    for ( int i = 0; i < BUTTONS; ++i )
        if ( tool( c, i ).contains( e.x, e.y ) ) {
            press( c, i );
            return Tool( i ) == Tool::Open ? Wish::Open : Wish::None;
        }
    if ( e.y < HEADER ) {
        if ( e.x < MARGIN + BACK_WIDTH + 8 ) return Wish::Back;
        information_ = !information_;
        choice_ = {};
        return Wish::None;
    }
    if ( within( list( c ), e.x, e.y ) && side.w > 0 ) {
        const size_t row = size_t( ( float( e.y - list( c ).y ) + scrolled_ ) / LAYER_ROW );
        if ( row < listed_.size() ) {
            const size_t layer = size_t( listed_[row] );
            picture_.visible[layer] = !picture_.visible[layer];
        }
        return Wish::None;
    }
    if ( within( place, e.x, e.y ) ) {
        const bool card = information_ || ( has_choice() && !( wide( c ) && layers_open_ == 1 ) );
        // A tap on the card puts it away.
        if ( card && e.y >= place.y + place.h - card_height_ ) choice_ = {}, information_ = false;
        else tap( picture_.to_board( float( e.x ), float( e.y ) ) );
    }
    return Wish::None;
}

std::string BoardScreen::situation() const {
    std::string result = title_ + ", board" + ( size().empty() ? "" : " of " + size() ) + ", " + count( board_->placed, "part", "parts" );
    if ( incomplete() ) result += ", not all shown";
    result += picture_.back() ? ", from the back" : ", from the front";
    int on = 0;
    for ( const int i : listed_ ) on += picture_.visible[size_t( i )];
    result += ", " + std::to_string( on ) + " of " + count( int( listed_.size() ), "layer", "layers" ) + " on";
    if ( has_choice() ) {
        result += ", chosen";
        for ( const auto& row : properties() ) result += " " + row.name + " " + row.value + ";";
        result.pop_back();
    }
    if ( information_ ) result += ", information";
    return result;
}

} // namespace pocketos::koper
