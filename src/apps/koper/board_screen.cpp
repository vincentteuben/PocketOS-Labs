//
//  PocketOS Labs - RIZZISTA - screen for a board
//

// Includes
#include "board_screen.h"
#include "studio.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace pocketos::koper {

namespace {

constexpr int PANEL = 300;
constexpr int PANEL_FROM = 1000; // Pixels; on a narrower screen the panel starts closed.
constexpr int LAYER_ROW = 50;
constexpr int PROPERTY_ROW = 30;
constexpr int PANEL_TITLE = 48;
constexpr int SWATCH = 26;
constexpr int NAMES = 108;         // Width of the names of the properties.
constexpr int HINT = 60;           // Height of the line of help while drawing.
constexpr int CHIP = 136;
constexpr float AUTO_STEP = 0.04f;   // Seconds of drawing at once between two pictures.
constexpr float AUTO_LONG = 0.15f;   // The same when a picture itself takes long.
using Seconds = std::chrono::duration<float>;
constexpr float AUTO_MOST = 45;       // Seconds on the clock; then it keeps what it has.
constexpr int MOST_VARIANTS = 12;    // That Auto tries for one other drawing.
constexpr int FEW = 100;             // Connections.
constexpr size_t MANY_WIRES = 60;    // More than this and they are thin.
constexpr float USUAL_WIDTH = 0.5f; // Of a track, when no project file tells it.
constexpr float NARROW_WIDTH = 0.25f; // The same between pads that are close together.
constexpr uint16_t WIRE = 0x9FFF;  // Of a connection that still has to be made.
constexpr uint16_t FAINT_WIRE = 0x4C73; // The same when there are many.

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

// The side in words, with the name when that says something else.
std::string side_of( const BoardLayer& layer ) {
    const std::string side = layer.name == "F.Cu" ? "the front" : layer.name == "B.Cu" ? "the back" : layer.title;
    return layer.title.rfind( layer.name, 0 ) == 0 ? side : side + " (" + layer.title + ")";
}

// A drawing in a few words, to know it again.
template <class Tracks, class Vias>
std::string signature( const Tracks& tracks, const Vias& vias ) {
    std::vector<std::array<long, 5>> items;
    const auto whole = []( float v ) { return std::lround( double( v ) * 1e4 ); };
    for ( const auto& t : tracks ) {
        std::array<long, 2> a{ whole( t.a.x ), whole( t.a.y ) }, b{ whole( t.b.x ), whole( t.b.y ) };
        if ( b < a ) std::swap( a, b );
        items.push_back( { long( t.layer ), a[0], a[1], b[0], b[1] } );
    }
    for ( const auto& v : vias ) items.push_back( { -1, whole( v.at.x ), whole( v.at.y ), 0, 0 } );
    std::sort( items.begin(), items.end() );
    std::string result;
    for ( const auto& item : items )
        for ( const long number : item ) result += std::to_string( number ) + " ";
    return result;
}

// The same of what Auto drew on a board.
std::string signature( const Board& board ) {
    std::vector<Track> tracks;
    std::vector<Via> vias;
    for ( const auto& t : board.tracks )
        if ( t.automatic && !t.locked ) tracks.push_back( t );
    for ( const auto& v : board.vias )
        if ( v.automatic && !v.locked ) vias.push_back( v );
    return signature( tracks, vias );
}

// A net with a name of its own on one pad only leads nowhere. KiCad finds that good.
std::string lonely_net( const Board& board ) {
    std::vector<int> number( board.nets.size() );
    for ( const auto& pad : board.pads )
        if ( pad.net != NO_NET ) ++number[size_t( pad.net )];
    for ( size_t i = 0; i < number.size(); ++i ) {
        const auto& name = board.nets[i];
        if ( number[i] == 1 && name.compare( 0, 12, "unconnected-" ) && name.compare( 0, 4, "Net-" ) ) return name;
    }
    return {};
}

bool has_automatic( const Board& board ) {
    const auto own = []( const auto& item ) { return item.automatic && !item.locked; };
    return std::any_of( board.tracks.begin(), board.tracks.end(), own ) || std::any_of( board.vias.begin(), board.vias.end(), own );
}

} // namespace


const BoardScreen::Action BoardScreen::VIEW_ACTIONS[] = { Action::Open, Action::Minus, Action::Fit, Action::Plus, Action::Layers, Action::Flip, Action::Check, Action::Draw };
const BoardScreen::Action BoardScreen::DRAW_ACTIONS[] = { Action::Track, Action::Side, Action::Layers, Action::Check, Action::Minus, Action::Plus, Action::Fit, Action::Done };

const char* BoardScreen::open( std::string content, std::string file, std::string title, const Rules& rules, bool draw ) {
    auto next = std::make_shared<Desk>();
    if ( const char* error = next->open( std::move( content ), rules ) ) return error;

    *this = {};
    file_ = std::move( file );
    title_ = std::move( title );
    picture_.open( next->board() );
    renew( std::move( next ) );
    if ( draw ) start_drawing();
    return nullptr;
}

// Another state of the same board. Everything that counts in the old one is gone.
void BoardScreen::renew( DeskPointer desk ) {
    const size_t layers = desk_ ? board().layers.size() : 0, parts = desk_ ? board().parts.size() : 0;
    const int part = choice_.part;
    desk_ = std::move( desk );
    if ( layers && layers != board().layers.size() ) picture_.open( board() );
    else picture_.change( board() );
    listed_.clear();
    for ( size_t i = 0; i < board().layers.size(); ++i )
        if ( !board().layers[i].empty() || board().layers[i].kind == LayerKind::Copper ) listed_.push_back( int( i ) );
    let_loose();
    if ( parts == board().parts.size() ) choice_.part = part;
    found_.clear();
    finding_ = -1;
    listing_ = clean_ = false;
    offer_.reset();
    open_.clear();
    if ( drawing_ ) open_ = desk_->copper().airwires();
    auto_.reset();
    kept_.reset();
    unfinished_ = false;
    later_ = nullptr;
}

void BoardScreen::let_loose() {
    choice_ = {};
    track_ = via_ = -1;
    started_ = false;
    held_ = NO_OWNER;
}

void BoardScreen::start_drawing() {
    let_loose();
    information_ = false;
    offer_.reset();
    finding_ = -1;
    clean_ = false;
    const int front = board().layer( "F.Cu" ), back = board().layer( "B.Cu" );
    if ( board().newer_format || front < 0 || back < 0 ) {
        notice_ = { "This board stays as it is", board().newer_format ? "It was made with a newer KiCad" : "It has no front and back of copper", {}, true };
        return;
    }
    drawing_ = refit_ = true;
    tracking_ = false;
    layer_ = picture_.back() ? back : front;
    picture_.visible[size_t( front )] = picture_.visible[size_t( back )] = true;
    open_ = desk_->copper().airwires();
}

Canvas BoardScreen::panel( PocketOSAppContext& c ) const {
    if ( layers_open_ != 1 ) return {};
    if ( studio_wide( c ) ) return { c.width() - PANEL, workspace_top( c ), PANEL, c.height() - workspace_top( c ) - STUDIO_STATUS };
    if ( wide( c ) && !studio_enabled() ) return { c.width() - SIDEBAR - PANEL, HEADER, PANEL, c.height() - HEADER };
    const int top = workspace_top( c );
    const int room = c.height() - top - toolbar( c, TOTAL ) - ( studio_enabled() ? STUDIO_STATUS : 0 );
    const int h = std::min( room / 2, PANEL_TITLE + int( listed_.size() ) * LAYER_ROW + 16 );
    return { 0, top + room - h, c.width(), h };
}

Canvas BoardScreen::area( PocketOSAppContext& c ) const {
    const bool side = wide( c ) && !studio_enabled();
    const auto beside = panel( c );
    const int help = drawing_ ? HINT : 0;
    if ( studio_wide( c ) ) return { STUDIO_RAIL, workspace_top( c ) + help, c.width() - beside.w - STUDIO_RAIL, c.height() - workspace_top( c ) - help - STUDIO_STATUS };
    if ( studio_enabled() ) return { 0, workspace_top( c ) + help, c.width(), c.height() - workspace_top( c ) - help - STUDIO_STATUS - beside.h };
    return { 0, HEADER + help, c.width() - ( side ? SIDEBAR + beside.w : 0 ), c.height() - HEADER - help - ( side ? 0 : toolbar( c, TOTAL ) + beside.h ) };
}

Button BoardScreen::chip( PocketOSAppContext& c ) const {
    const auto place = area( c );
    return { place.x + place.w - CHIP - 8, workspace_top( c ) + 5, CHIP, HINT - 10 };
}

bool BoardScreen::carded( PocketOSAppContext& c ) const {
    return has_choice() && !tracking_ && ( drawing_ || !( wide( c ) && layers_open_ == 1 ) );
}

std::vector<BoardScreen::CardAction> BoardScreen::card_actions( PocketOSAppContext& c ) const {
    using A = CardAction;
    Box box;
    if ( !notice_.title.empty() ) return {};
    if ( offer_ ) return { A::Update, A::Later };
    if ( finding_ >= 0 || clean_ ) return {};
    if ( information_ ) return BoardEdit::rectangle( *desk_, box ) && !board().newer_format ? std::vector<A>{ A::Size } : std::vector<A>{};
    if ( !drawing_ || !carded( c ) ) return {};
    if ( track_ >= 0 || via_ >= 0 ) return { A::Delete };
    if ( choice_.part != NO_OWNER ) return { A::Turn, A::Delete };
    return {};
}

int BoardScreen::other_side() const {
    const int front = board().layer( "F.Cu" );
    return layer_ == front ? board().layer( "B.Cu" ) : front;
}

const char* BoardScreen::side_word() const {
    if ( !started_ ) return layer_word();
    // From a hole with copper on both sides the track can go on without a via.
    if ( !( start_.layers & desk_->copper().bit( other_side() ) ) ) return "Via";
    return "Swap";
}

std::string BoardScreen::chip_word() const {
    if ( auto_ ) return "Stop";
    if ( tracking_ ) return number( new_width( started_ ? start_.net : NO_NET ), 2 ) + " mm";
    return drawing_ && !later_ && ( !open_.empty() || has_automatic( board() ) ) ? "Auto" : "";
}

const char* BoardScreen::layer_word() const { return board().layers[size_t( layer_ )].name == "B.Cu" ? "Back" : "Front"; }

std::string BoardScreen::hint() const {
    if ( auto_ ) return "Drawing, " + std::to_string( auto_->made() ) + " of " + std::to_string( auto_->total() ) + " connections";
    if ( later_ ) return "One moment...";
    if ( !tracking_ ) return open_.empty() ? std::string( "Every connection is made. " ) + ( has_automatic( board() ) ? "Drag parts, or press Auto for another drawing" : "Drag a part to move it, tap to choose" ) : count( int( open_.size() ), "connection", "connections" ) + " open. Drag parts, press Track, or Auto for all";
    const std::string side = std::string( layer_word() ) + " side: ";
    if ( !started_ ) return side + "tap the pad or track where it starts";
    return side + "tap the next pad, or an empty place for a corner";
}

Canvas BoardScreen::list( PocketOSAppContext& c ) const {
    const auto all = panel( c );
    int h = all.h - PANEL_TITLE - 12;
    // On a wide screen the foot is for what is chosen, but some layers stay in sight.
    if ( wide( c ) && has_choice() && !drawing_ ) h = std::max( 2 * LAYER_ROW, h - PANEL_TITLE - 12 - int( lines( c ).size() ) * PROPERTY_ROW );
    if ( h < int( listed_.size() ) * LAYER_ROW ) h -= h % LAYER_ROW;
    return { all.x, all.y + PANEL_TITLE, all.w, std::min( h, int( listed_.size() ) * LAYER_ROW ) };
}

std::string BoardScreen::size() const {
    const auto& size = board().size;
    return size.empty() ? std::string() : number( size.width(), 1 ) + " x " + number( size.height(), 1 ) + " mm";
}

bool BoardScreen::incomplete() const {
    return board().newer_format || !board().not_shown.empty() || board().lost_letters;
}

// What the panel and the card tell about the choice.
std::vector<BoardScreen::Row> BoardScreen::properties() const {
    std::vector<Row> rows;
    if ( choice_.part != NO_OWNER ) {
        const auto& part = board().parts[size_t( choice_.part )];
        const auto colon = part.library.find( ':' );
        rows.push_back( { "Name", part.reference } );
        rows.push_back( { "Value", part.value } );
        // The net comes early, because a tap on a pad asks for that.
        if ( choice_.pad >= 0 ) {
            const auto& pad = board().pads[size_t( choice_.pad )];
            rows.push_back( { "Pad", pad.number.empty() ? "Without a number" : pad.number } );
            if ( !pad.function.empty() ) rows.push_back( { "Pin", pad.function } );
            rows.push_back( { "Net", pad.net == NO_NET ? "Not connected" : board().nets[size_t( pad.net )] } );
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
        for ( const auto& p : board().pads )
            if ( p.net == choice_.net ) ++pads, parts.insert( p.part );
        for ( const auto& layer : board().layers )
            for ( const auto& s : layer.strokes )
                if ( s.net == choice_.net && s.part == NO_OWNER && ( s.a.x != s.b.x || s.a.y != s.b.y ) ) ++tracks;
        for ( const auto& h : board().holes )
            if ( h.via && h.drill.net == choice_.net ) ++vias;
        rows.push_back( { "Net", board().nets[size_t( choice_.net )] } );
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
    const uint16_t ground = c.theme_color( studio_enabled() ? Color::Surface : Color::Background ), ink = c.theme_color( Color::Text ), faint = c.theme_color( Color::TextMuted ), line = c.theme_color( Color::Surface );

    c.fill_rect( all.x, all.y, all.w, all.h, 0, ground );
    scroll( c, 0 );
    const int text_down = ( LAYER_ROW - c.text_height( Size::Small ) ) / 2;
    for ( size_t i = 0; i < listed_.size(); ++i ) {
        const int y = rows.y + int( i ) * LAYER_ROW - int( scrolled_ );
        if ( y + LAYER_ROW <= rows.y || y >= rows.y + rows.h ) continue;
        const bool on = picture_.visible[size_t( listed_[i] )];
        const uint16_t color = BoardView::color_of( board(), listed_[i] );
        const int left = all.x + MARGIN, middle = y + ( LAYER_ROW - SWATCH ) / 2;
        // A full square is on, an empty one is off.
        const int edge = on ? 3 : 1;
        c.fill_rect( left - edge, middle - edge, SWATCH + 2 * edge, SWATCH + 2 * edge, 8, on ? ink : faint );
        c.fill_rect( left, middle, SWATCH, SWATCH, 6, on ? color : ground );
        c.text( left + SWATCH + 14, y + text_down, Size::Small, on ? ink : faint,
            fitted( c, layer_name( board().layers[size_t( listed_[i] )] ), Size::Small, all.w - 2 * MARGIN - SWATCH - 14 - 50 ).c_str() );
        const char* state = on ? ( studio_enabled() ? "[x]" : "on" ) : ( studio_enabled() ? "[ ]" : "off" );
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

    if ( !wide( c ) || !has_choice() || drawing_ ) return;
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
    const auto& b = board();
    std::vector<const char*> labels;
    for ( const auto action : card_actions( c ) ) {
        constexpr const char* WORDS[] = { "Turn", "Delete", "Size", "Update", "Not now" };
        labels.push_back( WORDS[size_t( action )] );
    }
    const auto show = [&]( const std::string& title, const std::string& second, const std::string& third, bool warning = false ) {
        card_height_ = labels.empty() ? card( c, place, title, second, third, warning ? WARNING : accent ) : card_with_buttons( c, place, title, second, third, labels, card_width( labels.size() ) );
    };
    card_height_ = 0;
    if ( !notice_.title.empty() ) {
        show( notice_.title, notice_.second, notice_.third, notice_.warning );
    } else if ( offer_ ) {
        show( "Schematic is different", in_words( *offer_ ), "Update brings it to the board. What is there stays in its place" );
    } else if ( finding_ >= 0 ) {
        const auto& f = found_[size_t( finding_ )];
        const bool last = finding_ + 1 == int( found_.size() );
        show( f.title, f.detail, std::string( f.kind ) + ", " + std::to_string( finding_ + 1 ) + " of " + std::to_string( found_.size() ) + ( last ? ", tap Check for the list" : ", tap Check for the next" ), true );
    } else if ( clean_ ) {
        const auto lonely = lonely_net( b );
        show( "Nothing wrong found", "Every connection is made and nothing is too close" + std::string( desk_->rules().from_project ? "" : ", by the usual rules of KiCad" ),
            !lonely.empty() ? "Only one pad has " + lonely + ". Does it need a terminal for the power?" : netlist_ ? "Prints, and rules of your own in KiCad, are not checked" : "Whether it is the same as the schematic was not checked, open both files for that" );
    } else if ( information_ ) {
        std::string second = size().empty() ? "No closed edge" : size();
        if ( b.thickness > 0 ) second += ", " + millimetres( b.thickness ) + " thick";
        second += ", " + count( b.copper, "copper layer", "copper layers" ) + ", " + count( b.placed, "part", "parts" );
        std::string third;
        const auto add = [&]( const std::string& value ) { third += ( third.empty() ? "" : ". " ) + value; };
        if ( b.newer_format ) add( "Made with a newer KiCad, something may be missing" );
        std::string missing;
        for ( const auto& [what, amount] : b.not_shown ) missing += ( missing.empty() ? "Not shown: " : ", " ) + what + " (" + std::to_string( amount ) + ")";
        if ( !missing.empty() ) add( missing );
        if ( b.lost_letters ) add( count( b.lost_letters, "letter", "letters" ) + " shown as a question mark" );
        if ( third.empty() ) add( count( int( b.tracks.size() ), "track", "tracks" ) + " and " + count( int( b.vias.size() ), "via", "vias" ) + ". The solder mask is not drawn" );
        show( b.title.empty() ? title_ : b.title, second, third, incomplete() );
    } else if ( carded( c ) ) {
        if ( via_ >= 0 ) {
            const auto& via = b.vias[size_t( via_ )];
            show( "Via", via.net == NO_NET ? "On no net" : "Net " + b.nets[size_t( via.net )], millimetres( via.size ) + " wide, hole of " + millimetres( via.drill ) );
        } else if ( track_ >= 0 ) {
            const auto& t = b.tracks[size_t( track_ )];
            show( "Track", t.net == NO_NET ? "On no net" : "Net " + b.nets[size_t( t.net )], millimetres( t.width ) + " wide, " + number( run_of( *desk_, track_ ).length, 1 ) + " mm long, on " + side_of( b.layers[size_t( t.layer )] ) );
        } else if ( choice_.part != NO_OWNER ) {
            const auto& part = b.parts[size_t( choice_.part )];
            const auto colon = part.library.find( ':' );
            std::string third = count( part.pads, "pad", "pads" ) + ", at " + number( part.at.x, 2 ) + " and " + millimetres( part.at.y );
            if ( choice_.pad >= 0 ) {
                const auto& pad = b.pads[size_t( choice_.pad )];
                third = "Pad " + pad.number + ( pad.net == NO_NET ? " is not connected" : " on net " + b.nets[size_t( pad.net )] );
            }
            show( part.reference + "  " + part.value,
                std::string( part.dnp ? "Not placed, " : "" ) + ( part.back ? "Back, " : "Front, " ) + ( colon == std::string::npos ? part.library : part.library.substr( colon + 1 ) ), third );
        } else {
            std::string second;
            for ( const auto& row : properties() )
                if ( row.name != "Net" ) second += ( second.empty() ? "" : ", " ) + row.name + " " + row.value;
            show( "Net " + b.nets[size_t( choice_.net )], second, "Everything that is connected to it is lit" );
        }
    }
}

Point BoardScreen::on_grid( Point p ) const {
    const double step = double( grid() );
    return { float( std::round( double( p.x ) / step ) * step ), float( std::round( double( p.y ) / step ) * step ) };
}

void BoardScreen::draw_work( PocketOSAppContext& c ) {
    const uint16_t accent = c.theme_color( Color::AccentBright );
    const bool back = picture_.back();
    const auto turned = [&]( Point p ) { return Point{ back ? -p.x : p.x, p.y }; };
    const auto box_of = [&]( Box box, Point by ) {
        box = { box.x0 + by.x, box.y0 + by.y, box.x1 + by.x, box.y1 + by.y };
        return back ? Box{ -box.x1, box.y0, -box.x0, box.y1 } : box;
    };
    const bool moving = held_ != NO_OWNER && ( shift_.x != 0 || shift_.y != 0 );
    const bool many = open_.size() > MANY_WIRES && !started_;
    if ( !auto_ )
        for ( const auto& w : open_ )
            if ( !moving && ( !started_ || w.net == start_.net ) ) picture_.view.draw_line( c, turned( w.a ), turned( w.b ), many ? FAINT_WIRE : WIRE, many ? 1 : 2 );

    if ( auto_ ) {
        const float scale = picture_.view.scale();
        // First the far side, so that the near one lies over it.
        for ( const bool near : { false, true } )
            for ( const auto& t : auto_->tracks() )
                if ( ( board().layers[size_t( t.layer )].name == ( back ? "B.Cu" : "F.Cu" ) ) == near ) picture_.view.draw_line( c, turned( t.a ), turned( t.b ), BoardView::color_of( board(), t.layer ), std::max( 1, int( t.width * scale + 0.5f ) ) );
        for ( const auto& v : auto_->vias() ) picture_.view.draw_line( c, turned( v.at ), turned( v.at ), 0xffff, std::max( 3, int( v.size * scale + 0.5f ) ) );
    }

    if ( track_ >= 0 )
        for ( const int i : run_of( *desk_, track_ ).tracks ) picture_.view.draw_line( c, turned( board().tracks[size_t( i )].a ), turned( board().tracks[size_t( i )].b ), 0xffff );
    if ( via_ >= 0 ) picture_.view.draw_marker( c, turned( board().vias[size_t( via_ )].at ), 0xffff );
    if ( started_ ) picture_.view.draw_marker( c, turned( start_.at ), 0xffff );
    if ( !moving ) return;

    // The part on its way, with a line from each pad to the nearest one of its net.
    picture_.view.draw_box( c, box_of( board().parts[size_t( held_ )].box, shift_ ), accent );
    for ( const auto& pad : board().pads ) {
        if ( pad.part != held_ ) continue;
        const Point at{ pad.at.x + shift_.x, pad.at.y + shift_.y };
        Box box;
        for ( const auto& [layer, k] : pad.fills ) box.add( ( layer < 0 ? board().through : board().layers[size_t( layer )] ).fills[k].box );
        for ( const auto& [layer, k] : pad.strokes ) {
            const auto& s = ( layer < 0 ? board().through : board().layers[size_t( layer )] ).strokes[k];
            Box line;
            line.add( s.a ), line.add( s.b );
            box.add( line.grown( s.width / 2 ) );
        }
        if ( !box.empty() ) picture_.view.draw_box( c, box_of( box, shift_ ), accent );
        if ( pad.net == NO_NET ) continue;
        float nearest = 1e9f;
        Point to;
        for ( const auto& other : board().pads ) {
            const float away = std::hypot( other.at.x - at.x, other.at.y - at.y );
            if ( other.net == pad.net && other.part != held_ && away < nearest ) nearest = away, to = other.at;
        }
        if ( nearest < 1e9f ) picture_.view.draw_line( c, turned( at ), turned( to ), WIRE, 2 );
    }
}

void BoardScreen::draw_faults( PocketOSAppContext& c ) {
    const int room = c.width() - 2 * MARGIN - BACK_WIDTH - MARGIN;
    const auto layout = c.gui_list_begin( fault_list_, fitted( c, summary_, Size::Normal, room ).c_str(), nullptr, int( found_.size() ) );
    fault_layout_ = layout;
    for ( int i = layout.first; i <= layout.last; ++i ) {
        const auto& f = found_[size_t( i )];
        constexpr size_t LETTERS = 60; // PocketOS cuts a longer row without dots.
        const std::string detail = f.detail.size() > LETTERS ? f.detail.substr( 0, LETTERS ) + "..." : f.detail;
        c.gui_list_item( layout, i, f.title.c_str(), detail.empty() ? nullptr : detail.c_str(), f.kind, f.kind[0] == 'E' );
    }
    c.gui_list_end( layout, fault_list_ );
    c.gui_button( c.width() - MARGIN - BACK_WIDTH, 8, BACK_WIDTH, HEADER - 20, "Back" );
}

void BoardScreen::draw( PocketOSAppContext& c, const Changes& changes ) {
    if ( listing_ ) return draw_faults( c );
    if ( layers_open_ < 0 ) layers_open_ = studio_wide( c ) || ( !studio_enabled() && wide( c ) && c.width() >= PANEL_FROM );
    const auto place = area( c );
    picture_.resize( place );
    if ( fresh_ || whole_ || ( refit_ && picture_.all_shown() ) ) picture_.fit( fresh_, foot( c ) );
    fresh_ = refit_ = whole_ = false;
    picture_.view.step( c.animations_enabled() );

    const uint16_t ground = c.theme_color( Color::Background );
    c.clear( ground );
    picture_.upper = drawing_ ? layer_ : -1;
    picture_.draw( c, board(), choice_ );
    if ( drawing_ ) draw_work( c );
    if ( finding_ >= 0 ) {
        const auto& f = found_[size_t( finding_ )];
        const auto turned = [&]( Point p ) { return Point{ picture_.back() ? -p.x : p.x, p.y }; };
        picture_.view.draw_marker( c, turned( f.at ), 0xffff );
        if ( f.wire ) picture_.view.draw_line( c, turned( f.at ), turned( f.to ), 0xffff, 3 ), picture_.view.draw_marker( c, turned( f.to ), 0xffff );
    }
    c.fill_rect( 0, 0, c.width(), HEADER, 0, ground );
    if ( studio_enabled() ) studio_bar( c, true );
    else if ( wide( c ) ) c.fill_rect( c.width() - SIDEBAR, HEADER, SIDEBAR, c.height() - HEADER, 0, ground );
    else c.fill_rect( 0, c.height() - toolbar( c, TOTAL ), c.width(), toolbar( c, TOTAL ), 0, ground );
    draw_panel( c );
    c.fill_rect( 0, HEADER - 2, c.width(), 2, 0, c.theme_color( Color::Surface ) );

    c.gui_button( MARGIN, 8, BACK_WIDTH, HEADER - 20, "Back" );
    const int x = MARGIN + BACK_WIDTH + 16;
    const std::string right = incomplete() ? "Not all shown" : picture_.back() ? "Back side" : size();
    const int taken = changes.any() ? changes.width() : c.text_width( right.c_str(), Size::Small );
    c.text( x, ( HEADER - c.text_height( Size::Normal ) ) / 2, Size::Normal, c.theme_color( Color::Text ), fitted( c, ( studio_enabled() ? ( studio_wide( c ) ? "RIZZISTA  /  " : "PCB / " ) : "" ) + title_, Size::Normal, c.width() - x - taken - 2 * MARGIN ).c_str() );
    if ( changes.any() ) draw_changes( c, changes );
    else c.text( c.width() - MARGIN - taken, ( HEADER - c.text_height( Size::Small ) ) / 2, Size::Small, incomplete() ? WARNING : c.theme_color( Color::TextMuted ), right.c_str() );

    if ( drawing_ ) {
        c.fill_rect( place.x, workspace_top( c ), place.w, HINT, 0, c.theme_color( Color::Surface ) );
        const auto word = chip_word();
        const auto rows = wrapped( c, hint(), place.w - 2 * MARGIN - ( word.empty() ? 0 : CHIP + 8 ), 2 );
        constexpr int ROW = 26;
        int y = workspace_top( c ) + ( HINT - c.text_height( Size::Small ) - ( int( rows.size() ) - 1 ) * ROW ) / 2;
        for ( const auto& row : rows ) c.text( place.x + MARGIN, y, Size::Small, c.theme_color( Color::Text ), row.c_str() ), y += ROW;
        if ( !word.empty() ) panel_button( c, chip( c ), word.c_str(), !tracking_ );
    }
    draw_card( c );
    studio_rail( c, drawing_, true );
    studio_status( c, ( "PCB  |  " + size() + "  |  " + count( board().placed, "part", "parts" ) + "  |  " + ( picture_.back() ? "Back" : "Front" ) ).c_str() );

    const bool lit = pressed_ >= 0 && c.millis() - pressed_at_ < PRESS_MS;
    for ( int i = 0; i < TOTAL; ++i ) {
        const auto b = tool( c, i, TOTAL );
        const auto what = actions()[i];
        constexpr const char* LABELS[] = { "Open", "", "Fit", "", "Layers", "Flip", "Check", "Draw", "Track", "", "Done" };
        const char* label = what == Action::Side ? side_word() : LABELS[size_t( what )];
        const bool active = ( what == Action::Layers && layers_open_ == 1 ) || ( what == Action::Flip && picture_.back() ) || ( what == Action::Track && tracking_ ) || ( what == Action::Check && finding_ >= 0 );
        studio_button( c, b, label, lit && pressed_ == i, active );
        // The colour of the tracks that come there.
        if ( what == Action::Side ) c.fill_rect( b.x + 14, b.y + b.h - 11, b.w - 28, 5, 2, BoardView::color_of( board(), layer_ ) );
        if ( what == Action::Minus || what == Action::Plus ) draw_sign( c, b, what == Action::Plus );
    }
}


void BoardScreen::scroll( PocketOSAppContext& c, float by ) {
    const float most = float( int( listed_.size() ) * LAYER_ROW - list( c ).h );
    scrolled_ = std::clamp( scrolled_ + by, 0.0f, std::max( most, 0.0f ) );
}

// The widths go round, each a step wider.
void BoardScreen::choose_width() {
    const float least = desk_->rules().track, now = new_width( started_ ? start_.net : NO_NET );
    std::vector<float> widths{ 0.2f, 0.25f, 0.3f, 0.4f, 0.5f, 0.8f, 1, 1.5f, 2, desk_->rules().of( started_ ? board().net_names[size_t( start_.net )] : "" ).track };
    std::sort( widths.begin(), widths.end() );
    width_ = 0;
    for ( const float w : widths )
        if ( w >= least && w > now + 0.001f ) {
            width_ = w;
            return;
        }
    for ( const float w : widths )
        if ( w >= least ) {
            width_ = w;
            return;
        }
}

float BoardScreen::new_width( int net ) const {
    if ( width_ > 0 ) return width_;
    const auto& rules = desk_->rules();
    return std::max( rules.track, rules.from_project ? rules.of( net == NO_NET ? "" : board().net_names[size_t( net )] ).track : USUAL_WIDTH );
}

bool BoardScreen::changed( const char* title, const BoardEdit& edit, const std::string& error ) {
    if ( !error.empty() ) {
        notice_ = { title, error, {}, true };
        return false;
    }
    const auto remark = edit.remark();
    renew( edit.desk() );
    if ( !remark.empty() ) notice_ = { "Done", remark, {}, false };
    return true;
}

void BoardScreen::step_back( Project& project, bool again ) {
    const auto words = again ? std::string( "The change is back" ) : project.undo( file_ );
    if ( again && !project.redo( file_ ) ) return;
    std::string content;
    auto next = std::make_shared<Desk>();
    if ( words.empty() || !project.read( file_, content ) || next->open( std::move( content ), desk_->rules() ) ) return;
    renew( std::move( next ) );
    information_ = false;
    notice_ = { again ? "Done again" : "Undone", words, {}, false };
}

std::string BoardScreen::in_words( const Follow& follow ) {
    std::string words;
    const auto add = [&]( int number, const char* one, const char* many ) {
        if ( number ) words += ( words.empty() ? "" : ", " ) + count( number, one, many );
    };
    add( follow.added, "part is new", "parts are new" );
    add( follow.changed, "part has another name or value", "parts have another name or value" );
    add( follow.nets, "pad has another connection", "pads have another connection" );
    if ( !follow.extra.empty() ) words += ( words.empty() ? "" : ", " ) + follow.extra.front() + ( follow.extra.size() > 1 ? " and " + std::to_string( follow.extra.size() - 1 ) + " more are" : " is" ) + " not in it any more";
    if ( !follow.lacking.empty() ) words += ( words.empty() ? "" : ", " ) + ( "no pad for " + follow.lacking.front() ) + ( follow.lacking.size() > 1 ? " and " + std::to_string( follow.lacking.size() - 1 ) + " more" : "" );
    return words;
}

void BoardScreen::offer_update() {
    auto follow = difference();
    let_loose();
    information_ = false;
    if ( follow.needed() ) offer_ = std::move( follow ), refit_ = true;
    else if ( !follow.lacking.empty() ) notice_ = { "Schematic is different", in_words( follow ), "Choose a package with more pads in KiCad", true };
    else if ( !follow.extra.empty() ) notice_ = { "Schematic is different", in_words( follow ), drawing_ ? "To take a part off: tap it and press Delete" : "To take a part off: press Draw, tap it and press Delete", false };
}

void BoardScreen::check() {
    found_.clear();
    clean_ = false;
    const auto& result = desk_->faults();
    if ( const auto follow = difference(); follow.needed() || !follow.extra.empty() || !follow.lacking.empty() ) found_.push_back( { "Schematic is different", in_words( follow ), "Warning", board().size.empty() ? board().extent.center() : board().size.center(), true, false, {} } );
    const bool behind = !found_.empty();
    int open = 0;
    for ( const auto& f : result.faults ) {
        open += f.rule == BoardRule::Open;
        found_.push_back( { describe( f.rule ), f.detail, f.rule == BoardRule::Open ? "Open" : f.error ? "Error" : "Warning", f.at, false, f.rule == BoardRule::Open, f.to } );
    }
    if ( result.left_out || !result.complete ) found_.push_back( { "Not everything is in this list", result.left_out ? std::to_string( result.left_out ) + " more were left out" : "The board has too much to check in full", "Note", board().extent.center(), false, false, {} } );
    const bool faults = !found_.empty();
    if ( !desk_->rules().strange().empty() ) found_.push_back( { "Not every rule was followed", "Look in KiCad for " + desk_->rules().strange(), "Note", board().extent.center(), false, false, {} } );
    if ( faults && !desk_->rules().from_project ) found_.push_back( { "Checked with the usual rules of KiCad", "Open the project file (.kicad_pro) too for your own", "Note", board().extent.center(), false, false, {} } );
    // What is open says how far the work is, so it is counted by itself.
    summary_ = count( result.errors - open, "error", "errors" ) + ", " + count( result.warnings + behind, "warning", "warnings" ) + ", " + std::to_string( open ) + " open";
    fault_list_ = {};
}

void BoardScreen::show_fault( int index ) {
    let_loose();
    information_ = false;
    listing_ = false;
    if ( found_[size_t( index )].update ) {
        finding_ = -1;
        offer_update();
        return;
    }
    finding_ = fault_list_.selected = index;
    const auto& f = found_[size_t( index )];
    const Point at = f.wire ? Point{ ( f.at.x + f.to.x ) / 2, ( f.at.y + f.to.y ) / 2 } : f.at;
    // Both ends of a connection have to be in the picture.
    const float room = f.wire ? float( std::min( picture_.view.canvas().w, picture_.view.canvas().h - 2 * CARD ) ) / ( std::hypot( f.to.x - f.at.x, f.to.y - f.at.y ) + 5 ) : 1e9f;
    picture_.view.look_at( { picture_.back() ? -at.x : at.x, at.y }, std::min( std::max( 12.0f, picture_.view.scale() ), room ) );
}

// During a track the button makes a via; otherwise it chooses the side of the next one.
void BoardScreen::press_side( Project& project ) {
    const int other = other_side();
    if ( started_ && !( start_.layers & desk_->copper().bit( other ) ) ) {
        if ( start_.kind == Grip::Kind::Pad ) {
            notice_ = { "No via here", "Solder would run away through a via in this pad", "Tap an empty place for a first piece of track, then press Via", true };
            return;
        }
        const auto start = start_;
        const auto name = board().nets[size_t( start.net )];
        BoardEdit edit( project, file_, desk_ );
        if ( !changed( "No via here", edit, edit.place_via( start.net, start.at ) ) ) return;
        go_on( name, start.at, desk_->copper().all_layers() );
    }
    layer_ = other;
    if ( tracking_ ) return; // The line above the board says it.
    let_loose();
    information_ = false;
    const bool back = board().layers[size_t( layer_ )].name == "B.Cu";
    notice_ = { back ? "You draw on the back now" : "You draw on the front now", std::string( "New tracks come " ) + ( back ? "on the back, in blue. The front is faint" : "on the front, in red. The back is faint" ), "To turn the board over: press Done, then Flip", false };
}

// The track goes on from (at) after a change, in which nets can get other numbers.
void BoardScreen::go_on( const std::string& net, Point at, uint64_t layers ) {
    const auto& nets = board().nets;
    const auto found = std::find( nets.begin(), nets.end(), net );
    if ( found == nets.end() ) return;
    started_ = true;
    start_ = { Grip::Kind::Track, -1, int( found - nets.begin() ), at, layers };
    choice_.net = start_.net;
}

void BoardScreen::press( PocketOSAppContext& c, Action action, Project& project ) {
    const auto place = area( c );
    const float x = float( place.x ) + float( place.w ) / 2, y = float( place.y ) + float( place.h ) / 2;
    pressed_ = int( std::find( actions(), actions() + TOTAL, action ) - actions() );
    pressed_at_ = c.millis();
    if ( action != Action::Minus && action != Action::Plus && action != Action::Check && action != Action::Layers ) finding_ = -1, clean_ = false;

    switch ( action ) {
    case Action::Open: break;
    case Action::Minus: picture_.view.zoom( 1 / ZOOM_STEP, x, y ); break;
    case Action::Plus: picture_.view.zoom( ZOOM_STEP, x, y ); break;
    case Action::Fit: picture_.fit( false, foot( c ) ); break;
    case Action::Layers: layers_open_ = layers_open_ != 1; break;
    case Action::Flip:
        picture_.flip();
        // The print and drawings of the other side take over.
        for ( size_t i = 0; i < board().layers.size(); ++i ) {
            const auto& layer = board().layers[i];
            const int other = layer.name.rfind( "F.", 0 ) == 0 && layer.kind != LayerKind::Copper ? board().layer( "B." + layer.name.substr( 2 ) ) : -1;
            if ( other >= 0 ) std::vector<bool>::swap( picture_.visible[i], picture_.visible[size_t( other )] );
        }
        break;
    case Action::Check:
        information_ = false;
        offer_.reset();
        // While looking at one it goes to the next, and after the last back to the list.
        if ( finding_ >= 0 && finding_ + 1 < int( found_.size() ) ) return show_fault( finding_ + 1 );
        let_loose();
        tracking_ = false;
        if ( finding_ < 0 ) check();
        finding_ = -1;
        clean_ = found_.empty();
        listing_ = !clean_;
        break;
    case Action::Draw: start_drawing(); break;
    case Action::Track:
        let_loose();
        offer_.reset();
        information_ = false;
        tracking_ = !tracking_;
        break;
    case Action::Side: press_side( project ); break;
    case Action::Done:
        let_loose();
        drawing_ = tracking_ = false;
        refit_ = true;
        break;
    }
}

// Without a width of the user a track is wide where it can and thin where it must.
float BoardScreen::drawn_width() const { return width_ > 0 ? width_ : std::max( desk_->rules().track, desk_->rules().from_project ? 0 : USUAL_WIDTH ); }

void BoardScreen::start_all( bool only_open ) {
    const auto bare = only_open || unfinished_ ? nullptr : BoardEdit::without_auto( *desk_ );
    if ( bare ) {
        // On another board the plain way is the best one again.
        const auto kept = desk_;
        const size_t open = open_.size();
        variant_ = desk_->text() == last_ ? variant_ + 1 : 0;
        drawings_.insert( signature( board() ) );
        renew( bare );
        kept_ = kept, kept_open_ = open;
    }
    let_loose();
    offer_.reset();
    earlier_.reset();
    finding_ = -1;
    information_ = clean_ = auto_stop_ = unfinished_ = searched_ = false;
    whole_ = true;
    tries_ = 0;
    auto_from_ = auto_seen_ = std::chrono::steady_clock::now();
    try_all( bare ? variant_ : 0 );
}

void BoardScreen::try_all( int variant ) {
    auto_ = std::make_unique<AutoRoute>( desk_, drawn_width(), width_ > 0 ? width_ : std::min( drawn_width(), std::max( NARROW_WIDTH, desk_->rules().track ) ), variant );
}

void BoardScreen::finish_again( Project& project ) {
    const bool late = auto_->busy();
    const size_t left = size_t( auto_->total() + auto_->skipped() - auto_->made() );
    Drawing drawing{ auto_->tracks(), auto_->vias() };
    const bool good = auto_->made() && left <= kept_open_;
    const auto name = signature( drawing.tracks, drawing.vias );
    if ( auto_stop_ ) earlier_.reset();
    else if ( !good || drawings_.count( name ) ) {
        if ( good && !earlier_ && name != signature( kept_->board() ) ) earlier_ = std::move( drawing );
        if ( !late && ++tries_ < MOST_VARIANTS ) {
            try_all( ++variant_ );
            return;
        }
        if ( earlier_ ) drawings_.clear(); // All were there, so they come round again.
    } else earlier_ = std::move( drawing );

    const bool stopped = auto_stop_;
    const auto bare = desk_, kept = kept_;
    const auto found = std::move( earlier_ );
    earlier_.reset();
    refit_ = true;
    renew( kept );
    if ( !stopped ) last_ = desk_->text(); // The next time goes on with the variant after this one.
    if ( !found ) {
        if ( stopped ) notice_ = { "Stopped", "The drawing that was there is back", "Press Auto to try again", false };
        else if ( late ) {
            unfinished_ = !open_.empty();
            notice_ = { "The time was up", "The drawing that was there stays", unfinished_ ? "Press Auto to go on with what is open" : "Press Auto to try again", false };
        } else if ( open_.empty() ) notice_ = { "No other drawing found", "The one that was there stays", "Move a part, then press Auto again", false };
        else {
            const auto from = auto_from_; // The time counts for both.
            start_all( true );
            auto_from_ = from;
            searched_ = true;
        }
        return;
    }
    BoardEdit edit( project, file_, desk_ );
    const auto before = open_.size();
    if ( !changed( "Nothing drawn", edit, edit.draw_all( found->tracks, found->vias, bare.get() ) ) ) return;
    last_ = desk_->text();
    drawings_.insert( signature( board() ) );
    const auto more = notice_.second;
    notice_ = { "Another drawing", ( open_.empty() ? "Every connection is made" : count( int( open_.size() ), "connection is", "connections are" ) + " open" + ( before > open_.size() ? ", that was " + std::to_string( before ) : "" ) ) + ", with " + count( int( board().vias.size() ), "via", "vias" ),
        more.empty() ? "Press Auto for the next one. Undo brings the last one back" : more, false };
}

void BoardScreen::finish_all( Project& project ) {
    auto_->stop();
    if ( kept_ ) return finish_again( project );
    const int before = int( open_.size() ), made = auto_->made();
    int left = auto_->total() + auto_->skipped() - made;
    const int vias = int( auto_->vias().size() );
    const auto tracks = auto_->tracks();
    const auto drops = auto_->vias();
    const bool stopped = auto_stop_, late = !stopped && left > 0 && auto_->busy();
    refit_ = true;
    auto_.reset();
    if ( !made && !stopped && Seconds( std::chrono::steady_clock::now() - auto_from_ ).count() >= AUTO_MOST ) {
        notice_ = { "The time was up", "The board stays as it was", "Press Auto to try again", false };
        return;
    }
    if ( !made && searched_ && !stopped ) {
        notice_ = { "No better drawing found", "The one that was there stays, with " + count( before, "connection", "connections" ) + " open", "Move a part, then press Auto again", false };
        return;
    }
    if ( !made ) {
        notice_ = { "Nothing drawn", stopped ? "It was stopped before the first new track" : "There is no way for any of them", stopped ? "Press Auto to start again" : "Give the parts more room. To make the board larger, tap its name and then Size", true };
        return;
    }
    BoardEdit edit( project, file_, desk_ );
    if ( !changed( "Nothing drawn", edit, edit.draw_all( tracks, drops ) ) ) return;
    const auto more = notice_.second;
    last_ = desk_->text();
    drawings_.insert( signature( board() ) );
    unfinished_ = ( stopped || late ) && !open_.empty();
    left = int( open_.size() ); // As the bar above it counts them.
    const int drawn = std::max( made, before - left );
    const auto& faults = desk_->faults().faults;
    const bool beside = left && std::any_of( faults.begin(), faults.end(), []( const auto& f ) { return f.rule == BoardRule::Outside; } );
    std::string second = left ? count( left, "stays", "stay" ) + " open. " + ( stopped ? "It was stopped, press Auto to go on" : late ? "The time was up, press Auto to go on" : beside ? "Drag the parts beside the board onto it, then press Auto" : "Move parts apart, or draw " + std::string( left == 1 ? "it" : "them" ) + " with Track" ) : "On both sides, with " + count( vias, "via", "vias" ) + ". Check looks everything over";
    notice_ = { left ? std::to_string( drawn ) + " of " + std::to_string( drawn + left ) + " connections drawn" : made == 1 ? "The connection is drawn" : "All " + std::to_string( made ) + " connections drawn", second, !more.empty() ? more : left ? "Undo takes it all away again" : "Press Auto again for another drawing. Undo takes it away", false };
}

void BoardScreen::work( Project& project ) {
    if ( later_ || auto_ ) keep_awake();
    if ( later_ && --later_in_ <= 0 ) {
        const auto change = std::move( later_ );
        later_ = nullptr;
        change( project );
    }
    if ( !auto_ ) return;
    // At first a few go one for each picture, so that there is something to see.
    const auto now = std::chrono::steady_clock::now();
    const float step = std::clamp( Seconds( now - auto_seen_ ).count(), AUTO_STEP, AUTO_LONG );
    const bool more = !auto_stop_ && Seconds( now - auto_from_ ).count() < AUTO_MOST && auto_->go_on( !tries_ && auto_->total() < ( auto_->first() ? FEW : FEW / 4 ) ? 0 : step );
    auto_seen_ = std::chrono::steady_clock::now();
    if ( !more ) finish_all( project );
}

void BoardScreen::press_card( CardAction action, Project& project ) {
    BoardEdit edit( project, file_, desk_ );
    const int part = choice_.part;
    switch ( action ) {
    case CardAction::Turn:
        if ( heavy() ) {
            later_in_ = 2;
            later_ = [this, part]( Project& project ) {
                BoardEdit edit( project, file_, desk_ );
                changed( "It cannot turn here", edit, edit.turn_part( part ) );
            };
        } else changed( "It cannot turn here", edit, edit.turn_part( part ) );
        break;
    case CardAction::Delete: changed( "Nothing deleted", edit, via_ >= 0 ? edit.remove_via( via_ ) : track_ >= 0 ? edit.remove_run( track_ ) : edit.remove_part( part ) ); break;
    case CardAction::Size: break; // The app has the text field.
    case CardAction::Later: offer_.reset(), refit_ = true; break;
    case CardAction::Update: {
        const auto follow = std::move( *offer_ );
        offer_.reset();
        if ( !changed( "Not updated", edit, edit.catch_up( follow.edits, "The board is as it was before the update" ) ) ) break;
        start_drawing();
        notice_ = { "The board follows the schematic", follow.added ? count( follow.added, "new part stands", "new parts stand" ) + " beside the board" : in_words( follow ),
            follow.remark.empty() && follow.added ? "Drag " + std::string( follow.added == 1 ? "it" : "them" ) + " onto the board" : follow.remark, false };
        if ( follow.added ) refit_ = true, picture_.fit();
        break;
    }
    }
}

std::string BoardScreen::size_text() const { return number( board().size.width(), 2 ) + " x " + number( board().size.height(), 2 ); }

void BoardScreen::resize( Project& project, const std::string& text ) {
    // Two numbers, with anything between them.
    std::vector<float> numbers;
    for ( size_t at = 0; at < text.size(); ) {
        if ( !std::isdigit( uint8_t( text[at] ) ) ) {
            ++at;
            continue;
        }
        std::string digits;
        for ( ; at < text.size() && ( std::isdigit( uint8_t( text[at] ) ) || text[at] == '.' || text[at] == ',' ); ++at ) digits += text[at] == ',' ? '.' : text[at];
        numbers.push_back( std::strtof( digits.c_str(), nullptr ) );
    }
    if ( numbers.size() != 2 ) {
        notice_ = { "The size stays as it was", "Write it like 50 x 40", {}, true };
        return;
    }
    BoardEdit edit( project, file_, desk_ );
    if ( changed( "The size stays as it was", edit, edit.resize( numbers[0], numbers[1] ) ) ) information_ = true, refit_ = true, picture_.fit();
}


// A tap with the tool for tracks.
void BoardScreen::tap_track( Point p, Project& project ) {
    const auto& copper = desk_->copper();
    const uint64_t here = copper.bit( layer_ ), both = copper.bit( board().layer( "F.Cu" ) ) | copper.bit( board().layer( "B.Cu" ) );
    const float reach = TOUCH / picture_.view.scale(), hit = 2 / picture_.view.scale();
    // What the finger is on goes before what is near, and this side before the other.
    const auto grip = [&]( float distance ) {
        const auto near = grip_at( *desk_, p, distance, here );
        return near.kind != Grip::Kind::Nothing ? near : grip_at( *desk_, p, distance, both );
    };
    Grip to = grip( hit );
    if ( to.kind == Grip::Kind::Nothing ) to = grip( reach );
    const auto front_or_back = [&]( uint64_t layers ) { return board().layer( layers & copper.bit( board().layer( "F.Cu" ) ) ? "F.Cu" : "B.Cu" ); };

    if ( !started_ ) {
        if ( to.kind == Grip::Kind::Nothing ) notice_ = { "Start on a pad or a track", "Tap closer to one", {}, true };
        else if ( to.net == NO_NET ) notice_ = { "No track from here", "This copper has no connection in the schematic", {}, true };
        else {
            started_ = true;
            start_ = to;
            choice_.net = to.net;
            if ( !( to.layers & here ) ) layer_ = front_or_back( to.layers );
        }
        return;
    }

    const auto start = start_;
    const auto name = board().nets[size_t( start.net )];
    const bool arrives = to.kind != Grip::Kind::Nothing && to.net == start.net;
    if ( !arrives ) {
        // Near other copper a finger can still mean an empty place.
        if ( const auto other = grip( hit ); other.kind != Grip::Kind::Nothing ) {
            notice_ = { "Not to here", other.net == NO_NET ? "This copper has no connection in the schematic" : "This is net " + board().nets[size_t( other.net )] + ", and the track is " + name, {}, true };
            return;
        }
        to = { Grip::Kind::Nothing, -1, start.net, on_grid( p ), here };
    } else if ( std::hypot( to.at.x - start.at.x, to.at.y - start.at.y ) < 0.01f ) {
        let_loose(); // The same place again ends it.
        return;
    } else if ( !( to.layers & here ) ) {
        notice_ = { "That is on the other side", std::string( "The track is on the " ) + ( front_or_back( here ) == board().layer( "F.Cu" ) ? "front" : "back" ), std::string( "Press " ) + side_word() + " first", true };
        return;
    }

    BoardEdit edit( project, file_, desk_ );
    std::vector<Point> way;
    const float wanted = new_width( start.net );
    auto error = edit.draw_track( { start.net, start.at, to.at, layer_, wanted }, way );
    // A width that nobody asked for gives way where there is little room.
    const float narrow = std::max( NARROW_WIDTH, desk_->rules().track );
    const bool again = !error.empty() && width_ == 0 && narrow < wanted && edit.draw_track( { start.net, start.at, to.at, layer_, narrow }, way ).empty();
    if ( again ) error.clear();
    if ( !changed( "No track made", edit, error ) ) {
        notice_.third = std::string( "Try the other side with " ) + side_word() + ", go round with corners, or move a part";
        return;
    }
    if ( !arrives ) go_on( name, way.back(), desk_->copper().bit( layer_ ) );
    if ( again && notice_.title.empty() ) notice_ = { "Done", "This track is " + number( narrow, 2 ) + " mm wide, because there is little room", {}, false };
}

// Where a part would go when the finger lifts now.
Point BoardScreen::dragged( const PocketOSEvent& e ) const {
    // A finger is never quite still, so a tap moves nothing.
    constexpr int STILL = 12;
    if ( std::max( std::abs( e.x - touch_x_ ), std::abs( e.y - touch_y_ ) ) < STILL ) return {};
    const float scale = picture_.view.scale();
    const Point by = on_grid( { float( e.x - touch_x_ ) / scale, float( e.y - touch_y_ ) / scale } );
    return { picture_.back() ? -by.x : by.x, by.y };
}

// First what is on the near side, then what shines through.
void BoardScreen::tap( Point p ) {
    const Spotlight before = choice_;
    const int track = track_, via = via_;
    let_loose();
    information_ = clean_ = false;
    finding_ = -1;
    const float reach = TOUCH / 2 / picture_.view.scale();
    auto near = picture_.visible;
    for ( size_t i = 0; i < near.size(); ++i )
        if ( board().layers[i].name != ( picture_.back() ? "B.Cu" : "F.Cu" ) ) near[i] = false;

    bool copper = false;
    for ( size_t i = 0; i < near.size(); ++i ) copper = copper || ( picture_.visible[i] && board().layers[i].kind == LayerKind::Copper );
    if ( copper ) {
        // A direct hit comes before something that is only close.
        for ( const float distance : { 1e-4f, reach } )
            for ( const auto* layers : { &near, &picture_.visible } ) {
                if ( choice_.pad >= 0 || choice_.net != NO_NET ) break;
                choice_.pad = board().pad_at( p, *layers, distance );
                if ( choice_.pad < 0 ) choice_.net = board().track_at( p, *layers, distance );
            }
        if ( choice_.pad >= 0 ) {
            choice_.part = board().pads[size_t( choice_.pad )].part;
            choice_.net = board().pads[size_t( choice_.pad )].net;
        }
    }
    if ( choice_.part == NO_OWNER && choice_.net == NO_NET ) choice_.part = board().part_at( p, picture_.back() );
    if ( copper && choice_.part == NO_OWNER && choice_.net == NO_NET ) {
        choice_.net = board().area_at( p, near );
        if ( choice_.net == NO_NET ) choice_.net = board().area_at( p, picture_.visible );
    }

    // While drawing a tap means one track or via, not everything on its net.
    if ( drawing_ && choice_.part == NO_OWNER ) {
        uint64_t layers = 0;
        for ( size_t i = 0; i < near.size(); ++i )
            if ( picture_.visible[i] ) layers |= desk_->copper().bit( int( i ) );
        const auto grip = grip_at( *desk_, p, reach, layers );
        if ( grip.kind == Grip::Kind::Via ) via_ = grip.index;
        if ( grip.kind == Grip::Kind::Track ) track_ = grip.index;
        choice_.net = NO_NET;
        if ( ( track_ >= 0 && track_ == track ) || ( via_ >= 0 && via_ == via ) ) track_ = via_ = -1;
        return;
    }

    // The same again puts it away.
    if ( before.part == choice_.part && before.pad == choice_.pad && before.net == choice_.net ) choice_ = {};
}

BoardScreen::Wish BoardScreen::event( PocketOSAppContext& c, const PocketOSEvent& e, Project& project, const Changes& changes ) {
    using Type = PocketOSEventType;
    constexpr float KEY_PAN = 80;
    const auto place = area( c ), side = panel( c );
    const auto within = []( const Canvas& a, int x, int y ) { return x >= a.x && x < a.x + a.w && y >= a.y && y < a.y + a.h; };
    used_ = true;

    if ( listing_ ) {
        int row = -1;
        if ( e.type == Type::KeyEscape || ( e.type == Type::Tap && e.y < HEADER && e.x >= c.width() - MARGIN - BACK_WIDTH - 8 ) ) listing_ = false;
        else if ( e.type == Type::KeyActivate ) row = fault_list_.selected;
        else if ( e.type != Type::Tap ) used_ = c.gui_list_event( fault_list_, e, int( found_.size() ) );
        else if ( e.y >= fault_layout_.top && e.y < fault_layout_.bottom ) row = int( ( float( e.y - fault_layout_.top ) + fault_list_.scroll ) / float( fault_layout_.row_height ) );
        if ( row >= 0 && row < int( found_.size() ) ) show_fault( row );
        return Wish::None;
    }

    // While it is busy only Stop does something, and looking closer.
    if ( auto_ || later_ ) {
        if ( auto_ && ( e.type == Type::KeyEscape || ( e.type == Type::Tap && ( chip( c ).contains( e.x, e.y ) || ( e.y < HEADER && e.x < MARGIN + BACK_WIDTH + 8 ) ) ) ) ) auto_stop_ = true;
        if ( e.type == Type::Drag && within( place, e.x, e.y ) ) picture_.view.pan( e.dx, e.dy );
        return Wish::None;
    }

    const bool on_card = card_height_ && within( place, e.x, e.y ) && e.y >= place.y + place.h - card_height_;
    switch ( e.type ) {
    case Type::DragStart:
        drag_ = within( place, e.x, e.y ) ? Drag::Picture : within( side, e.x, e.y ) ? Drag::List : Drag::None;
        held_ = NO_OWNER;
        shift_ = {};
        touch_x_ = e.x, touch_y_ = e.y;
        if ( drawing_ && !tracking_ && drag_ == Drag::Picture && !on_card ) held_ = board().part_at( picture_.to_board( float( e.x ), float( e.y ) ), picture_.back() );
        return Wish::None;
    case Type::Drag:
        if ( held_ != NO_OWNER ) shift_ = dragged( e );
        else if ( drag_ == Drag::Picture ) picture_.view.pan( e.dx, e.dy );
        if ( drag_ == Drag::List ) scroll( c, -e.dy );
        return Wish::None;
    case Type::DragEnd: {
        const int part = held_;
        drag_ = Drag::None;
        held_ = NO_OWNER;
        if ( part == NO_OWNER || ( shift_.x == 0 && shift_.y == 0 ) ) return Wish::None;
        notice_ = {};
        const Point by = shift_;
        shift_ = {};
        const auto move = [this, part, by]( Project& project ) {
            BoardEdit edit( project, file_, desk_ );
            changed( "It stays where it was", edit, edit.move_part( part, by ) );
            let_loose();
            choice_.part = part;
        };
        // On a full board this takes a moment, so first the screen says that.
        if ( heavy() ) later_ = move, later_in_ = 2;
        else move( project );
        return Wish::None;
    }
    case Type::KeyLeft: picture_.view.pan( KEY_PAN, 0 ); return Wish::None;
    case Type::KeyRight: picture_.view.pan( -KEY_PAN, 0 ); return Wish::None;
    case Type::KeyUp: picture_.view.pan( 0, KEY_PAN ); return Wish::None;
    case Type::KeyDown: picture_.view.pan( 0, -KEY_PAN ); return Wish::None;
    case Type::KeyNextPage: press( c, Action::Minus, project ); return Wish::None;
    case Type::KeyPreviousPage: press( c, Action::Plus, project ); return Wish::None;
    case Type::Tap:
        // A short drag also counts as a tap. DragEnd comes next and moves the part.
        if ( held_ != NO_OWNER && ( shift_.x != 0 || shift_.y != 0 ) ) return Wish::None;
        break;
    case Type::KeyEscape:
        used_ = has_choice() || information_ || started_ || tracking_ || offer_ || finding_ >= 0 || clean_;
        if ( !started_ ) tracking_ = false;
        let_loose();
        information_ = clean_ = false;
        finding_ = -1;
        offer_.reset();
        return Wish::None;
    default: used_ = false; return Wish::None;
    }

    const auto buttons = card_actions( c );
    const bool noticed = !notice_.title.empty();
    notice_ = {};

    for ( int i = 0; i < TOTAL; ++i )
        if ( tool( c, i, TOTAL ).contains( e.x, e.y ) ) {
            const auto action = actions()[i];
            press( c, action, project );
            return action == Action::Open ? Wish::Open : Wish::None;
        }
    if ( studio_wide( c ) ) for ( int i=0;i<4;i++ ) if ( studio_rail_button( c,i ).contains( e.x,e.y ) ) {
        constexpr Action browse[]={Action::Open,Action::Layers,Action::Draw,Action::Fit};
        constexpr Action edit[]={Action::Track,Action::Side,Action::Layers,Action::Done};
        const auto action=drawing_?edit[i]:browse[i];press(c,action,project);
        return action==Action::Open?Wish::Open:Wish::None;
    }
    if ( e.y < HEADER ) {
        if ( e.x < MARGIN + BACK_WIDTH + 8 ) {
            if ( finding_ >= 0 ) finding_ = -1, listing_ = true;
            else if ( drawing_ ) press( c, Action::Done, project );
            else return Wish::Back;
            return Wish::None;
        }
        switch ( changes_at( c, changes, e.x ) ) {
        case Press::Save: return Wish::Save;
        case Press::Undo: step_back( project, false ); return Wish::None;
        case Press::Redo: step_back( project, true ); return Wish::None;
        case Press::None: break;
        }
        information_ = !information_;
        let_loose();
        offer_.reset();
        finding_ = -1;
        clean_ = false;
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
    if ( const auto word = chip_word(); !word.empty() && chip( c ).contains( e.x, e.y ) ) {
        if ( tracking_ ) choose_width();
        else start_all();
        return Wish::None;
    }
    if ( !within( place, e.x, e.y ) ) return Wish::None;
    if ( on_card ) {
        for ( size_t i = 0; i < buttons.size(); ++i )
            if ( card_button( c, place, int( i ), int( buttons.size() ), card_width( buttons.size() ) ).contains( e.x, e.y ) ) {
                if ( buttons[i] == CardAction::Size ) return Wish::Size;
                press_card( buttons[i], project );
                return Wish::None;
            }
        // A tap beside the buttons puts the card away.
        if ( !noticed && !tracking_ ) let_loose(), information_ = clean_ = false, finding_ = -1, offer_.reset();
        return Wish::None;
    }
    if ( noticed && !tracking_ ) return Wish::None; // This tap only puts the message away.
    offer_.reset();
    const Point p = picture_.to_board( float( e.x ), float( e.y ) );
    if ( tracking_ ) tap_track( p, project );
    else {
        tap( p );
        // The card must not cover what was chosen.
        const int hidden = e.y + 2 * MARGIN - ( place.y + place.h - CARD - ( wide( c ) ? 0 : CARD_BUTTONS + 26 ) );
        if ( carded( c ) && hidden > 0 ) picture_.view.pan( 0, float( -hidden ) );
    }
    return Wish::None;
}

std::string BoardScreen::situation() const {
    std::string result = title_ + ", board" + ( size().empty() ? "" : " of " + size() ) + ", " + count( board().placed, "part", "parts" );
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
    if ( listing_ ) result = "Check found: " + summary_;
    if ( drawing_ ) result += std::string( ", drawing on the " ) + layer_word() + ": " + ( tracking_ && !auto_ && !later_ ? hint().substr( std::string( layer_word() ).size() + 7 ) : hint() ); // Without "Back side: ".
    if ( track_ >= 0 ) result += ", chosen track";
    if ( via_ >= 0 ) result += ", chosen via";
    if ( finding_ >= 0 ) result += std::string( ", " ) + found_[size_t( finding_ )].kind + ": " + found_[size_t( finding_ )].title + ", " + found_[size_t( finding_ )].detail;
    if ( auto_ ) result += ", busy";
    if ( clean_ ) result += ", nothing wrong";
    if ( offer_ ) result += ", question: Update? " + in_words( *offer_ );
    if ( !notice_.title.empty() ) result += ", message: " + notice_.title + ": " + notice_.second;
    return result;
}

} // namespace pocketos::koper
