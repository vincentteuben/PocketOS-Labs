//
//  #   #  ###  ####  ##### ####
//  #  #  #   # #   # #     #   #
//  ###   #   # ####  ####  ####
//  #  #  #   # #     #     #  #
//  #   #  ###  #     ##### #   #
//
//  PocketOS Labs - Koper - application
//
//  Opens KiCad schematics to look at them.
//
//     +--------------------------------+
//     | Back  title             parts  |  header, tap for information
//     |                                |
//     |            sheet               |  drag, tap a part or a sheet
//     |                                |
//     | card with the chosen part      |
//     | Open    -    Fit    +   Check  |  at the side on a wide screen
//     +--------------------------------+
//

// Includes
#include "koper.h"
#include "files.h"
#include "view.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <set>

namespace pocketos::koper {

namespace {

using Color = PocketOSThemeColor;
using Size = PocketOSTextSize;

constexpr int HEADER = 72;
constexpr int TOOLBAR = 92;     // Height below a tall screen.
constexpr int SIDEBAR = 136;    // Width beside a wide screen.
constexpr int CARD = 128;
constexpr int MARGIN = 18;
constexpr int BUTTONS = 5;
constexpr int BACK_WIDTH = 112;
constexpr float ZOOM_STEP = 1.6f;
constexpr uint16_t WARNING = 0xD9A6;
constexpr uint32_t PRESS_MS = 160;

enum class Screen : uint8_t { Welcome, List, Sheet };

// One open sheet, and how to come back to it.
struct Place {
    std::string file;
    std::string path;
};

struct State {
    Screen screen = Screen::Welcome;
    std::unique_ptr<Schematic> sheet;
    std::vector<Place> places;
    std::vector<std::string> files;
    PocketOSListViewState list;
    PocketOSListViewLayout list_layout;
    View view;
    TidyResult tidy;
    std::vector<Finding> findings;
    bool complete = true;
    int parts = 0;
    Uses uses; // Names of repeated sheets, from the first sheet.
    int finding = -1; // -1 is off.
    bool checked = false;
    int selected = NO_OWNER;
    bool information = false;
    bool dragging = false;
    bool example = false;
    bool from_list = false; // The first sheet was chosen in the list.
    std::string message;
    uint32_t revision = 0;
    int pressed = -1;
    uint32_t pressed_at = 0;
    int ignore = 0; // Frames in which the end of a cancelled touch can still arrive.
};

std::unique_ptr<State> state;


bool wide( PocketOSAppContext& c ) {
    return c.width() > c.height();
}

Canvas canvas( PocketOSAppContext& c ) {
    return { 0, HEADER, c.width() - ( wide( c ) ? SIDEBAR : 0 ), c.height() - HEADER - ( wide( c ) ? 0 : TOOLBAR ) };
}

struct Button {
    int x, y, w, h;
    bool contains( int px, int py ) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

Button tool( PocketOSAppContext& c, int index ) {
    if ( wide( c ) ) {
        const int step = ( c.height() - HEADER - MARGIN ) / BUTTONS;
        return { c.width() - SIDEBAR + 8, HEADER + 8 + index * step, SIDEBAR - 16, step - 10 };
    }

    const int step = ( c.width() - 2 * MARGIN + 10 ) / BUTTONS;
    return { MARGIN + index * step, c.height() - TOOLBAR + 14, step - 10, TOOLBAR - 28 };
}

// At the left above a sheet; at the right above the list, where the title is at the left.
Button back_button( PocketOSAppContext& c ) {
    return { state->screen == Screen::List ? c.width() - MARGIN - BACK_WIDTH : MARGIN, 8, BACK_WIDTH, HEADER - 20 };
}

Button welcome_button( PocketOSAppContext& c, int index ) {
    const int w = std::min( 420, c.width() - 2 * MARGIN );
    return { ( c.width() - w ) / 2, c.height() / 2 + 10 + index * 88, w, 72 };
}

// Shortens a text with dots until it fits.
std::string fitted( PocketOSAppContext& c, std::string value, Size size, int width ) {
    if ( c.text_width( value.c_str(), size ) <= width ) return value;
    while ( !value.empty() && c.text_width( ( value + "..." ).c_str(), size ) > width ) value.pop_back();
    return value + "...";
}

std::string base_name( const std::string& path ) {
    const size_t slash = path.find_last_of( "/\\" );
    return slash == std::string::npos ? path : path.substr( slash + 1 );
}

bool is_schematic( const std::string& name ) {
    constexpr std::string_view END = ".kicad_sch";
    return name.size() > END.size() &&
        std::equal( END.begin(), END.end(), name.end() - END.size(),
            []( char a, char b ) { return a == std::tolower( uint8_t( b ) ); } );
}


// The gates of one chip are one part. Power signs are no parts.
int part_count( const Schematic& sheet ) {
    std::set<std::string> names;
    int nameless = 0;

    for ( const auto& symbol : sheet.symbols ) {
        if ( symbol.power ) continue;
        if ( symbol.part.empty() || symbol.part.back() == '?' ) ++nameless;
        else names.insert( symbol.part );
    }

    return int( names.size() ) + nameless;
}

// Opens the last of (trail). On failure everything stays as it was.
bool show( std::vector<Place> trail, bool example = false ) {
    auto& place = trail.back();
    std::string content;
    auto next = std::make_unique<Schematic>();
    const char* error = nullptr;

    if ( example ) content = example_file();
    else if ( !read_project_file( place.file, content ) ) error = "is not among the opened files";

    const bool first = trail.size() == 1;
    if ( !error ) error = next->load( std::move( content ), place.path, first ? nullptr : &state->uses );
    if ( error ) {
        state->message = place.file + ": " + error;
        return false;
    }

    if ( place.path.empty() ) place.path = "/" + next->uuid;
    if ( first ) state->uses = next->uses;
    state->tidy = tidy_texts( *next );
    state->parts = part_count( *next );
    state->sheet = std::move( next );
    state->places = std::move( trail );
    state->screen = Screen::Sheet;
    state->message.clear();
    state->selected = NO_OWNER;
    state->information = false;
    state->findings.clear();
    state->finding = -1;
    state->checked = false;
    state->example = example;
    state->view.fit( state->sheet->extent, true );
    return true;
}

// New files: one schematic opens at once, more give a list.
void take_files() {
    std::vector<std::string> files;
    for ( const auto& name : project_files() )
        if ( is_schematic( name ) ) files.push_back( name );

    if ( files.empty() ) {
        state->message = "Choose a file that ends in .kicad_sch";
    } else if ( files.size() == 1 ) {
        if ( show( { { files.front(), {} } } ) ) state->from_list = false;
    } else {
        state->files = std::move( files );
        state->list = {};
        state->screen = Screen::List;
        state->message.clear();
    }
}

void open_files() {
    if ( request_files() ) return;

    // A host without a picker shows its folder.
    take_files();
}

// One step back: the sheet above, then the list if there was one, then the start.
void back() {
    if ( state->screen != Screen::Sheet || state->places.size() < 2 ) {
        const bool list = state->screen == Screen::Sheet && state->from_list;
        state->screen = list ? Screen::List : Screen::Welcome;
        state->message.clear();
        return;
    }

    auto trail = state->places;
    trail.pop_back();
    show( std::move( trail ), state->example );
}


// The next problem in the drawing, and after the last one the end.
void next_finding() {
    state->selected = NO_OWNER;
    state->information = false;
    state->message.clear();
    if ( !state->checked && state->finding < 0 ) {
        auto result = check( *state->sheet );
        state->findings = std::move( result.findings );
        state->complete = result.complete;
    }
    state->checked = true;

    if ( ++state->finding >= int( state->findings.size() ) ) {
        const bool none = state->findings.empty();
        state->finding = -1;
        state->checked = none || !state->complete;
        if ( !none ) state->view.fit( state->sheet->extent );
        return;
    }

    state->view.look_at( state->findings[size_t( state->finding )].place, std::max( 8.0f, state->view.scale() ) );
}

void press_tool( PocketOSAppContext& c, int index ) {
    const auto area = canvas( c );
    const float x = float( area.x ) + float( area.w ) / 2, y = float( area.y ) + float( area.h ) / 2;
    state->pressed = index;
    state->pressed_at = c.millis();

    // Another action than Check puts its result away.
    if ( index != 4 && index != 1 && index != 3 ) state->finding = -1;
    if ( index != 4 ) state->checked = false;

    switch ( index ) {
    case 0: open_files(); break;
    case 1: state->view.zoom( 1 / ZOOM_STEP, x, y ); break;
    case 2: state->view.fit( state->sheet->extent ); break;
    case 3: state->view.zoom( ZOOM_STEP, x, y ); break;
    default: next_finding(); break;
    }
}

void tap_sheet( Point p ) {
    const bool had_card = state->selected != NO_OWNER || state->information || state->checked || state->finding >= 0;
    state->information = false;
    state->checked = false;
    state->finding = -1;

    // The smallest part below the finger, so a part inside another is reachable.
    const float reach = 6.0f / state->view.scale();
    int best = NO_OWNER;
    float best_size = 1e9f;
    for ( size_t i = 0; i < state->sheet->symbols.size(); ++i ) {
        const auto& box = state->sheet->symbols[i].box;
        const float size = box.width() * box.height();
        if ( box.empty() || !box.grown( reach ).contains( p ) || size >= best_size ) continue;
        best = int( i );
        best_size = size;
    }

    if ( best != NO_OWNER ) {
        state->selected = best == state->selected ? NO_OWNER : best;
        return;
    }

    state->selected = NO_OWNER;
    if ( had_card ) return;

    for ( const auto& sheet : state->sheet->sheets )
        if ( sheet.box.contains( p ) ) {
            const auto& here = state->places.back();
            auto trail = state->places;
            trail.push_back( { base_name( sheet.file ), here.path + "/" + sheet.uuid } );
            show( std::move( trail ) );
            return;
        }
}


void card( PocketOSAppContext& c, const Canvas& area, const std::string& title, const std::string& second, const std::string& third,
    uint16_t accent ) {
    const int y = area.y + area.h - CARD, w = area.w - 2 * MARGIN;
    c.fill_rect( MARGIN - 4, y - 4, w + 8, CARD + 4, 24, c.theme_color( Color::Background ) );
    c.gui_panel( MARGIN, y, w, CARD - 8, 20, true );
    c.fill_rect( MARGIN + 14, y + 18, 6, CARD - 44, 3, accent );

    const int x = MARGIN + 34, room = w - 52;
    c.text( x, y + 14, Size::Normal, c.theme_color( Color::Text ), fitted( c, title, Size::Normal, room ).c_str() );
    c.text( x, y + 56, Size::Small, c.theme_color( Color::Text ), fitted( c, second, Size::Small, room ).c_str() );
    c.text( x, y + 82, Size::Small, c.theme_color( Color::TextMuted ), fitted( c, third, Size::Small, room ).c_str() );
}

// Something in the file that the picture does not show.
bool incomplete() {
    const auto& sheet = *state->sheet;
    return sheet.newer_format || !sheet.not_shown.empty() || sheet.lost_letters || sheet.outside;
}

void message_card( PocketOSAppContext& c, const Canvas& area ) {
    if ( !state->message.empty() ) card( c, area, "Cannot open this file", state->message, "Tap to go on", WARNING );
}

std::string count( int number, const char* one, const char* many ) {
    return std::to_string( number ) + " " + ( number == 1 ? one : many );
}

void draw_cards( PocketOSAppContext& c ) {
    const auto& sheet = *state->sheet;
    const uint16_t accent = c.theme_color( Color::AccentBright );

    const auto area = canvas( c );

    if ( !state->message.empty() ) {
        message_card( c, area );
    } else if ( state->finding >= 0 ) {
        const auto& found = state->findings[size_t( state->finding )];
        card( c, area, describe( found.problem ), found.detail.empty() ? "In the drawing itself" : found.detail,
            std::to_string( state->finding + 1 ) + " of " + ( state->complete ? "" : "more than " ) +
                std::to_string( state->findings.size() ) +
                ", tap Check for the next",
            WARNING );
    } else if ( state->checked ) {
        if ( state->complete )
            card( c, area, "The drawing is tidy", "No colliding lines, parts or texts, every line leaves its pin well",
                "This is not an electrical check", accent );
        else
            card( c, area, "Not everything was checked", "This drawing has too much to check in full",
                state->findings.empty() ? "Nothing found in the first part" : "There may be more than the list showed", WARNING );
    } else if ( state->information ) {
        std::string second = count( state->parts, "part", "parts" ) + ", " +
            count( int( sheet.wires.size() ), "line", "lines" );
        if ( !sheet.date.empty() ) second += ", " + sheet.date;
        if ( !sheet.revision.empty() ) second += ", rev " + sheet.revision;
        if ( !sheet.company.empty() ) second += ", " + sheet.company;

        std::string third;
        const auto add = [&]( const std::string& value ) { third += ( third.empty() ? "" : ". " ) + value; };
        if ( sheet.newer_format ) add( "Made with a newer KiCad, something may be missing" );
        for ( const auto& [what, number] : sheet.not_shown ) add( "Not shown: " + what + " x" + std::to_string( number ) );
        if ( state->tidy.moved ) add( count( state->tidy.moved, "text", "texts" ) + " moved to stay readable" );
        if ( sheet.lost_letters ) add( count( sheet.lost_letters, "letter", "letters" ) + " shown as a question mark" );
        if ( sheet.outside ) add( count( sheet.outside, "item", "items" ) + " far outside the page" );
        if ( third.empty() ) add( "Everything in the file is shown" );
        card( c, area, sheet.title.empty() ? state->places.back().file : sheet.title, second, third, accent );
    } else if ( state->selected != NO_OWNER ) {
        const auto& part = sheet.symbols[size_t( state->selected )];
        std::string second = part.description.empty() ? part.library : part.description;
        std::string third = count( int( part.pins.size() ), "pin", "pins" );
        if ( !part.footprint.empty() ) third += ", footprint " + part.footprint;
        if ( part.dnp ) third = "Not placed on the board, " + third;
        card( c, area, part.power ? part.value : part.reference + "  " + part.value, second, third, accent );
    }
}

void draw_sheet( PocketOSAppContext& c ) {
    const uint16_t background = c.theme_color( Color::Background );
    const auto area = canvas( c );

    state->view.resize( area );
    state->view.step( c.animations_enabled() );
    c.clear( background );
    state->view.draw( c, *state->sheet, state->selected );

    if ( state->finding >= 0 )
        state->view.draw_marker( c, state->findings[size_t( state->finding )].place, WARNING );

    // Header and toolbar cover what the sheet drew outside its canvas.
    c.fill_rect( 0, 0, c.width(), HEADER, 0, background );
    if ( wide( c ) ) c.fill_rect( area.w, HEADER, SIDEBAR, area.h, 0, background );
    else c.fill_rect( 0, area.y + area.h, c.width(), TOOLBAR, 0, background );
    c.fill_rect( 0, HEADER - 2, c.width(), 2, 0, c.theme_color( Color::Surface ) );

    const auto button = back_button( c );
    c.gui_button( button.x, button.y, button.w, button.h, "Back" );
    const int x = button.x + button.w + 16;

    const std::string parts = incomplete() ? "Not all shown" : count( state->parts, "part", "parts" );
    const int parts_width = c.text_width( parts.c_str(), Size::Small );
    const std::string title = fitted( c, state->places.back().file, Size::Normal, c.width() - x - parts_width - 2 * MARGIN );
    c.text( x, ( HEADER - c.text_height( Size::Normal ) ) / 2, Size::Normal, c.theme_color( Color::Text ), title.c_str() );
    c.text( c.width() - MARGIN - parts_width, ( HEADER - c.text_height( Size::Small ) ) / 2, Size::Small,
        incomplete() ? WARNING : c.theme_color( Color::TextMuted ), parts.c_str() );

    draw_cards( c );

    constexpr const char* LABELS[BUTTONS] = { "Open", "", "Fit", "", "Check" };
    const bool lit = state->pressed >= 0 && c.millis() - state->pressed_at < PRESS_MS;
    for ( int i = 0; i < BUTTONS; ++i ) {
        const auto b = tool( c, i );
        c.gui_button( b.x, b.y, b.w, b.h, LABELS[i], lit && state->pressed == i, i == 4 && state->finding >= 0 );

        // The minus and plus of the font are too small for a finger to aim at.
        constexpr int SIGN = 26, STROKE = 4;
        const int x = b.x + b.w / 2, y = b.y + b.h / 2;
        const uint16_t ink = c.theme_color( Color::Text );
        if ( i == 1 || i == 3 ) c.fill_rect( x - SIGN / 2, y - STROKE / 2, SIGN, STROKE, 0, ink );
        if ( i == 3 ) c.fill_rect( x - STROKE / 2, y - SIGN / 2, STROKE, SIGN, 0, ink );
    }
}

void draw_welcome( PocketOSAppContext& c ) {
    c.clear( c.theme_color( Color::Background ) );
    c.center_text( "Koper", c.height() / 2 - 190, Size::Big, c.theme_color( Color::Text ) );
    c.center_text( "Look at KiCad schematics", c.height() / 2 - 96, Size::Normal, c.theme_color( Color::TextMuted ) );

    const auto open = welcome_button( c, 0 ), example = welcome_button( c, 1 );
    c.gui_button( open.x, open.y, open.w, open.h, "Open a file", false, true );
    c.gui_button( example.x, example.y, example.w, example.h, "Show the example" );

    message_card( c, { 0, 0, c.width(), c.height() - 12 } );
}

void draw_list( PocketOSAppContext& c ) {
    const int total = int( state->files.size() );
    const auto layout = c.gui_list_begin( state->list, "Choose a sheet", "Koper", total );
    state->list_layout = layout;
    for ( int i = layout.first; i <= layout.last; ++i ) c.gui_list_item( layout, i, state->files[size_t( i )].c_str() );
    c.gui_list_end( layout, state->list );
    const auto button = back_button( c );
    c.gui_button( button.x, button.y, button.w, button.h, "Back" );
    message_card( c, { 0, 0, c.width(), c.height() - 12 } );
}


void init( PocketOSAppContext& c ) {
    state = std::make_unique<State>();
    state->revision = project_revision();
    state->view.resize( canvas( c ) );
}

void exit( PocketOSAppContext& ) {
    state.reset();
}

void update( PocketOSAppContext& c ) {
    if ( state->ignore ) --state->ignore;

    if ( state->revision != project_revision() ) {
        state->revision = project_revision();
        take_files();
    }

    switch ( state->screen ) {
    case Screen::Welcome: draw_welcome( c ); break;
    case Screen::List: draw_list( c ); break;
    case Screen::Sheet: draw_sheet( c ); break;
    }
}

bool sheet_event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    using Type = PocketOSEventType;
    const auto area = canvas( c );
    const bool on_canvas = e.y >= area.y && e.y < area.y + area.h;
    constexpr float KEY_PAN = 80;

    switch ( e.type ) {
    case Type::DragStart:
        state->dragging = on_canvas;
        return true;
    case Type::Drag:
        if ( state->dragging ) state->view.pan( e.dx, e.dy );
        return true;
    case Type::DragEnd:
        state->dragging = false;
        return true;
    case Type::KeyLeft: state->view.pan( KEY_PAN, 0 ); return true;
    case Type::KeyRight: state->view.pan( -KEY_PAN, 0 ); return true;
    case Type::KeyUp: state->view.pan( 0, KEY_PAN ); return true;
    case Type::KeyDown: state->view.pan( 0, -KEY_PAN ); return true;
    case Type::KeyNextPage: press_tool( c, 1 ); return true;
    case Type::KeyPreviousPage: press_tool( c, 3 ); return true;
    case Type::Tap: break;
    default: return false;
    }

    for ( int i = 0; i < BUTTONS; ++i )
        if ( tool( c, i ).contains( e.x, e.y ) ) {
            press_tool( c, i );
            return true;
        }

    if ( e.y < HEADER ) {
        if ( e.x < MARGIN + BACK_WIDTH + 8 ) {
            back();
        } else {
            state->information = !state->information;
            state->selected = NO_OWNER;
            state->finding = -1;
            state->checked = false;
        }
    } else if ( on_canvas ) {
        tap_sheet( state->view.to_sheet( e.x, e.y ) );
    }

    return true;
}

bool event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( state->ignore ) {
        state->dragging = false;
        return true;
    }

    if ( !state->message.empty() && e.type == PocketOSEventType::Tap ) {
        state->message.clear();
        return true;
    }

    if ( state->screen == Screen::Sheet ) return sheet_event( c, e );

    if ( state->screen == Screen::List ) {
        if ( e.type == PocketOSEventType::Tap && back_button( c ).contains( e.x, e.y ) ) {
            back();
            return true;
        }

        int row = -1;

        // The list helper only reports a change of row, so a tap finds its own.
        if ( e.type == PocketOSEventType::KeyActivate ) row = state->list.selected;
        else if ( e.type != PocketOSEventType::Tap ) return c.gui_list_event( state->list, e, int( state->files.size() ) );
        else if ( e.y >= state->list_layout.top && e.y < state->list_layout.bottom )
            row = int( ( float( e.y - state->list_layout.top ) + state->list.scroll ) / float( state->list_layout.row_height ) );

        if ( row < 0 || size_t( row ) >= state->files.size() ) return false;
        state->list.selected = row;
        if ( show( { { state->files[size_t( row )], {} } } ) ) state->from_list = true;
        return true;
    }

    if ( e.type != PocketOSEventType::Tap ) return false;
    if ( welcome_button( c, 0 ).contains( e.x, e.y ) ) {
        open_files();
        return true;
    }
    if ( welcome_button( c, 1 ).contains( e.x, e.y ) ) {
        if ( show( { { "Example: blinking lights", {} } }, true ) ) state->from_list = false;
        return true;
    }
    return false;
}

} // namespace


std::string situation() {
    if ( !state ) return "closed";

    std::string result;
    switch ( state->screen ) {
    case Screen::Welcome: result = "Start"; break;
    case Screen::List: result = "Choose a sheet, " + count( int( state->files.size() ), "file", "files" ); break;
    case Screen::Sheet:
        result = state->places.back().file + ", " + count( state->parts, "part", "parts" );
        if ( incomplete() ) result += ", not all shown";
        if ( state->selected != NO_OWNER ) result += ", chosen " + state->sheet->symbols[size_t( state->selected )].reference;
        if ( state->finding >= 0 ) result += std::string( ", " ) + describe( state->findings[size_t( state->finding )].problem );
        else if ( state->checked ) result += state->complete ? ", tidy" : ", not fully checked";
        break;
    }

    if ( !state->message.empty() ) result += ", message: " + state->message;
    return result;
}

void pinch( float factor, float x, float y ) {
    if ( state && state->screen == Screen::Sheet && factor > 0.1f && factor < 10.0f ) state->view.zoom( factor, x, y );
}

void pan( float dx, float dy ) {
    if ( state && state->screen == Screen::Sheet ) state->view.pan( dx, dy );
}

void ignore_touch() {
    if ( state ) state->ignore = 4;
}

} // namespace pocketos::koper


PocketOSApp pocket_os_koper_app() {
    PocketOSApp app{};
    std::memcpy( app.id, "KOPER", 6 );
    app.description = "Look at KiCad schematics";
    app.icon = pocket_os_icon( PocketOSIcon::Registry );
    app.init = pocketos::koper::init;
    app.update = pocketos::koper::update;
    app.exit = pocketos::koper::exit;
    app.event = pocketos::koper::event;
    app.fullscreen = true;
    app.manifest.required_capabilities = PocketOSCapabilityVideo;
    return app;
}
