//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - application
//
//  Opens KiCad schematics to look at them, to change names and values, and to
//  draw. Everything that knows a circuit is in project.h and circuit.h; this
//  file only turns touches into those calls.
//
//     +--------------------------------+
//     | Back  title             parts  |  header, tap for information; Undo and
//     |                                |  Save stand here after a change
//     |                                |
//     |            sheet               |  drag, tap a part or a sheet
//     |                                |
//     | card with the chosen part      |
//     | Open  -  Fit  +  Check  Draw   |  at the side on a wide screen
//     | Part Line Label  -  +   Done   |  while drawing
//     +--------------------------------+
//

// Includes
#include "koper.h"
#include "studio.h"
#include "pcb3d.h"
#include "erc.h"
#include "board_screen.h"
#include "files.h"
#include "make_board.h"
#include "project.h"
#include "view.h"
#include "walk.h"
#include "widgets.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <set>

namespace pocketos::koper {

namespace {

constexpr int EDIT_WIDTH = 190;
constexpr int DRAW_WIDTH = 124; // The same while drawing, for more buttons.
constexpr int HINT = 40;        // Height of the line of help while drawing.
constexpr int EDIT_CAPACITY = 128; // Of the PocketOS text field, with its end.
constexpr const char* SAVE_FIRST = "Save your changes first";

enum class Screen : uint8_t { Welcome, List, Sheet, Parts, Faults, Board };

enum class Action : uint8_t { Open, Minus, Fit, Plus, Check, Draw, Part, Line, Label, Done, Board };
constexpr Action VIEW_ACTIONS[] = { Action::Open, Action::Minus, Action::Fit, Action::Plus, Action::Check, Action::Draw, Action::Board };
constexpr Action DRAW_ACTIONS[] = { Action::Part, Action::Line, Action::Label, Action::Minus, Action::Plus, Action::Done };

// What a tap on the sheet does while drawing.
enum class Tool : uint8_t { Hand, Part, Line, Label };

// What the text field is for.
enum class Typing : uint8_t { Name, Value, NewLabel, Label, NewDrawing, BoardSize };

constexpr size_t NOTHING = size_t( -1 );

// What waits behind the question about unsaved changes.
enum class Next : uint8_t { None, Open, Leave, Close };

// Something that Check found, in the circuit or in the drawing.
struct Found {
    std::string title;
    std::string detail;
    const char* kind = ""; // Error, Warning, Look for the drawing, or Note.
    std::vector<Place> trail; // The way to its sheet.
    Point at;
};

struct State {
    Screen screen = Screen::Welcome;
    std::unique_ptr<Schematic> sheet;
    BoardScreen board;
    Pcb3D pcb3d;
    bool model3d = false;
    int studio_action = 0;
    std::vector<Place> places;
    Project project;
    std::vector<std::string> files;
    PocketOSListViewState list;
    PocketOSListViewLayout list_layout;
    View view;
    TidyResult tidy;
    std::vector<Found> findings;
    PocketOSListViewState finding_list;
    std::string summary;  // Above the list.
    std::string problem;  // Why the circuit was not checked, or what was left out.
    bool complete = true; // The drawing was checked to its end.
    int parts = 0;
    Uses uses; // Names of repeated sheets, from the first sheet.
    int finding = -1; // -1 is off.
    bool checked = false;
    int selected = NO_OWNER;
    bool information = false;
    bool dragging = false;
    bool example = false;
    std::string example_name;
    bool from_list = false; // The first sheet was chosen in the list.
    bool from_sheet = false; // The board was opened there.
    std::string message; // Why a file did not open.
    Notice notice;
    int card_height = 0; // As it was drawn last, 0 without a card.
    Next next = Next::None;
    bool let_go = false; // The user chose to lose the changes.
    bool editing = false;
    Typing typing = Typing::Value;

    // Drawing.
    bool drawing = false;
    Tool tool = Tool::Hand;
    std::vector<Choice> choices;
    PocketOSListViewState choice_list;
    size_t choice = 0;
    std::unique_ptr<Circuit> circuit; // Of the open sheet.
    bool has_start = false; // The line that is being drawn has its first end.
    Knot start;
    size_t line = NOTHING;  // The chosen line and label, as their place in the file.
    size_t label = NOTHING;
    Knot label_at;
    int held = NO_OWNER;    // The part under the finger.
    int touch_x = 0, touch_y = 0;
    Knot shift;             // How far it is dragged.

    std::string shown_text; // What the text field started with.
    std::vector<ProjectFile> saving;
    uint32_t revision = 0;
    int pressed = -1;
    uint32_t pressed_at = 0;
    int ignore = 0; // Frames in which the end of a cancelled touch can still arrive.
};

std::unique_ptr<State> state;
bool close_now = false; // The host may close the program.


const Action* actions() { return state->drawing ? DRAW_ACTIONS : VIEW_ACTIONS; }
int button_count() { return int( state->drawing ? std::size( DRAW_ACTIONS ) : std::size( VIEW_ACTIONS ) ); }

Canvas canvas( PocketOSAppContext& c ) {
    if ( studio_wide( c ) ) return { STUDIO_RAIL, workspace_top( c ), c.width() - STUDIO_INSPECTOR - STUDIO_RAIL, c.height() - workspace_top( c ) - STUDIO_STATUS };
    if ( studio_enabled() ) return { 0, workspace_top( c ), c.width(), c.height() - workspace_top( c ) - STUDIO_STATUS };
    return { 0, HEADER, c.width() - ( wide( c ) ? SIDEBAR : 0 ), c.height() - HEADER - toolbar( c, button_count() ) };
}


// At the left above a sheet; at the right above the list, where the title is at the left.
Button back_button( PocketOSAppContext& c ) {
    return { state->screen != Screen::Sheet ? c.width() - MARGIN - BACK_WIDTH : MARGIN, 8, BACK_WIDTH, HEADER - 20 };
}

Button welcome_button( PocketOSAppContext& c, int index ) {
    const int w = std::min( 420, c.width() - 2 * MARGIN );
    return { ( c.width() - w ) / 2, c.height() / 2 - 40 + index * 84, w, 70 };
}

bool can_edit() {
    return state->selected != NO_OWNER && !state->sheet->symbols[size_t( state->selected )].power;
}

// The buttons on the card of what is chosen.
enum class CardAction : uint8_t { Value, Name, Turn, Mirror, Delete, Rename };

std::vector<CardAction> card_actions() {
    using A = CardAction;
    if ( !state->drawing ) return can_edit() ? std::vector<A>{ A::Value, A::Name } : std::vector<A>{};
    if ( state->selected != NO_OWNER )
        return can_edit() ? std::vector<A>{ A::Turn, A::Mirror, A::Delete, A::Value, A::Name } : std::vector<A>{ A::Turn, A::Mirror, A::Delete };
    if ( state->label != NOTHING ) return { A::Rename, A::Delete };
    if ( state->line != NOTHING ) return { A::Delete };
    return {};
}

int card_button_width() { return card_actions().size() > 2 ? DRAW_WIDTH : EDIT_WIDTH; }

int part_card_height( PocketOSAppContext& c ) {
    if ( studio_wide( c ) ) return 0;
    return CARD + ( !card_actions().empty() && ( !wide( c ) || studio_enabled() ) ? CARD_BUTTONS : 0 );
}

Button card_button( PocketOSAppContext& c, int index ) {
    if ( studio_wide( c ) ) return { c.width() - STUDIO_INSPECTOR + 12, workspace_top( c ) + 143 + index * 43, STUDIO_INSPECTOR - 24, 39 };
    return card_button( c, canvas( c ), index, int( card_actions().size() ), card_button_width() );
}

// The question about unsaved changes: Save, Do not save, Stay here.
Button question_panel( PocketOSAppContext& c ) {
    const int w = std::min( 660, c.width() - 2 * MARGIN );
    return { ( c.width() - w ) / 2, ( c.height() - 420 ) / 2, w, 420 };
}

Button question_button( PocketOSAppContext& c, int index ) {
    const auto panel = question_panel( c );
    return { panel.x + 28, panel.y + 150 + index * 84, panel.w - 56, 70 };
}

Button edit_field( PocketOSAppContext& c ) {
    const int w = std::min( 760, c.width() - 2 * MARGIN - 40 );
    return { ( c.width() - w ) / 2, 190, w, 64 };
}


bool ends_with( const std::string& name, std::string_view end ) {
    return name.size() > end.size() &&
        std::equal( end.begin(), end.end(), name.end() - end.size(),
            []( char a, char b ) { return a == std::tolower( uint8_t( b ) ); } );
}

bool is_schematic( const std::string& name ) { return ends_with( name, ".kicad_sch" ); }
bool is_board( const std::string& name ) { return ends_with( name, ".kicad_pcb" ); }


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

std::string title_of( const Place& place ) {
    return state->example ? ( studio_enabled() ? "Example: 555 Blinker" : "Example: blinking lights" ) : place.file;
}

// Nothing is chosen and no line is half done.
void let_loose() {
    state->selected = NO_OWNER;
    state->line = state->label = NOTHING;
    state->has_start = false;
    state->held = NO_OWNER;
}

void forget_findings() {
    state->findings.clear();
    state->finding = -1;
    state->checked = false;
}

std::string beside( const std::string& name, const char* end ) { return name.substr( 0, name.rfind( '.' ) ) + end; }

bool taken( const std::string& name ) {
    std::string there;
    return read_project_file( name, there ) || host_keeps( name );
}

// The example and the files of the user never mix. Both files of it come along, under a
// name that the user does not have: saving it may not replace anything.
std::string begin_example( const char* end ) {
    if ( state->example ) return state->example_name + end;
    state->project.clear();
    state->example = true;
    std::string name = "example-lights";
    for ( int i = 2; taken( name + ".kicad_sch" ) || taken( name + ".kicad_pcb" ) || taken( name + ".kicad_pro" ); ++i ) name = "example-lights-" + std::to_string( i );
    state->example_name = name;
    for ( const char* part : { ".kicad_sch", ".kicad_pcb" } ) state->project.offer( name + part, example_file( name + part ) );
    return name + end;
}

// Opens the last of (trail). On failure everything stays as it was.
bool show( std::vector<Place> trail, bool example = false ) {
    auto& place = trail.back();
    std::string content;
    auto next = std::make_unique<Schematic>();
    const char* error = nullptr;

    if ( example != state->example ) state->project.clear();
    state->example = example;

    if ( !state->project.read( place.file, content ) ) error = "is not among the opened files";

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
    state->circuit = std::make_unique<Circuit>( *state->sheet );
    if ( first ) state->drawing = false;
    state->tool = Tool::Hand;
    state->places = std::move( trail );
    state->screen = Screen::Sheet;
    state->message.clear();
    state->notice = {};
    let_loose();
    state->information = false;
    forget_findings();
    state->view.fit( state->sheet->extent, true );
    return true;
}

// Opens a board. On failure everything stays as it was.
bool show_board( const std::string& name, bool example = false, bool draw = false ) {
    std::string content, settings;
    const char* error = nullptr;
    if ( example != state->example ) state->project.clear();
    state->example = example;
    Rules rules;
    if ( !example && state->project.read( beside( name, ".kicad_pro" ), settings ) ) rules.load( settings );
    if ( !state->project.read( name, content ) ) error = "is not among the opened files";
    if ( !error ) error = state->board.open( std::move( content ), name, example ? ( studio_enabled() ? "Example: 555 Blinker" : "Example: blinking lights" ) : name, rules, draw );
    if ( error ) {
        state->message = name + ": " + error;
        return false;
    }

    // The schematic with the same name tells what has to be on the board.
    const auto sheet = beside( name, ".kicad_sch" );
    Schematic top;
    if ( state->project.read( sheet, content ) && !top.load( std::move( content ) ) ) {
        const Place first{ sheet, "/" + top.uuid };
        if ( state->project.closed( sheet ).empty() ) state->board.compare_with( netlist_of( state->project, first ) );
    }
    state->screen = Screen::Board;
    state->message.clear();
    state->notice = {};
    return true;
}

// From the sheet to its board. Makes one when there is none.
void go_to_board() {
    const auto first = state->places.front();
    const auto reason = state->project.closed( first.file );
    if ( !reason.empty() ) {
        state->notice = { "No board from here", reason, {}, true };
        return;
    }
    const auto name = beside( first.file, ".kicad_pcb" );
    std::string content, remark;
    bool fresh = false;
    if ( !state->project.read( name, content ) && !state->example ) {
        if ( host_keeps( name ) ) {
            state->notice = { "There is a board already", name + " is in the same folder", "Open the folder, or both files together", true };
            return;
        }
        const auto netlist = netlist_of( state->project, first );
        if ( !netlist.problem.empty() ) {
            state->notice = { "No board from here", netlist.problem, {}, true };
            return;
        }
        state->project.offer( name, make_board( netlist, remark ), true );
        fresh = true;
    }
    if ( !show_board( name, state->example, fresh ) ) return;
    state->from_sheet = true;
    if ( fresh ) state->board.tell( { "A new board with every part", remark.empty() ? "The thin lines show what still has to be connected" : remark, "Drag the parts to a good place, then press Track, or Auto for all", false } );
    else state->board.offer_update();
}

bool show_file( const std::string& name ) {
    state->from_sheet = false;
    return is_board( name ) ? show_board( name ) : show( { { name, {} } } );
}

// Reads the open sheet again after a change. The view stays where it is.
void refresh() {
    const auto& place = state->places.back();
    const auto read = [&]( const std::string& file, const std::string& path, const Uses* uses ) {
        std::string content;
        auto sheet = std::make_unique<Schematic>();
        if ( !state->project.read( file, content ) || sheet->load( std::move( content ), path, uses ) ) sheet.reset();
        return sheet;
    };

    // The first sheet can hold the names of this one.
    const auto& first = state->places.front();
    if ( state->places.size() > 1 && !state->uses.empty() )
        if ( const auto sheet = read( first.file, first.path, nullptr ) ) state->uses = sheet->uses;

    auto sheet = read( place.file, place.path, state->places.size() > 1 ? &state->uses : nullptr );
    if ( !sheet ) return;
    if ( state->places.size() == 1 ) state->uses = sheet->uses;
    state->tidy = tidy_texts( *sheet );
    state->parts = part_count( *sheet );
    const size_t parts = state->sheet->symbols.size();
    state->sheet = std::move( sheet );
    state->circuit = std::make_unique<Circuit>( *state->sheet );
    state->line = state->label = NOTHING; // Their places in the file are old.
    forget_findings();
    if ( state->sheet->symbols.size() != parts ) state->selected = NO_OWNER; // The parts have other numbers now.
}


bool has_unsaved() {
    return !state->project.unsaved().empty();
}

// Of the sheets, or of the board with this name.
Changes changes_of( const std::string& board = {} ) {
    return { state->project.can_undo( board ), state->project.can_redo( board ), has_unsaved(), !state->saving.empty() };
}

void tell( Notice notice ) {
    if ( state->screen == Screen::Board ) state->board.tell( std::move( notice ) );
    else state->notice = std::move( notice );
}

void save() {
    if ( !state->saving.empty() ) return;
    state->saving = state->project.unsaved();
    if ( !state->saving.empty() ) save_files( state->saving );
}

// The host tells when the files are stored. Until then they stay unsaved.
void follow_save() {
    if ( state->saving.empty() ) return;

    std::string words;
    const auto result = save_state( words );
    if ( result == SaveState::Busy ) return;

    if ( result == SaveState::Saved ) {
        state->project.saved( state->saving );
        std::string names;
        for ( const auto& file : state->saving ) names += ( names.empty() ? "" : ", " ) + file.name;
        tell( { "Saved", names, words, false } );
    } else {
        tell( { "Not saved", words.empty() ? "The device did not answer" : words, "Your changes are still here", true } );
    }
    state->saving.clear();
}

void undo() {
    const auto words = state->project.undo();
    if ( words.empty() ) return;
    if ( state->drawing ) let_loose();
    refresh();
    state->notice = { "Undone", words, {}, false };
}

void redo() {
    if ( !state->project.redo() ) return;
    if ( state->drawing ) let_loose();
    refresh();
    state->notice = { "Done again", "The change is back", {}, false };
}

// Why nothing can change on this sheet, shown as a message.
bool closed() {
    const auto reason = state->project.closed( state->places.front().file );
    if ( !reason.empty() ) state->notice = { "Not possible from here", reason, "A change belongs to the whole project", true };
    return !reason.empty();
}

void begin_typing( PocketOSAppContext& c, Typing typing, std::string text, const char* hint ) {
    std::replace( text.begin(), text.end(), '\n', ' ' );
    if ( text.size() >= size_t( EDIT_CAPACITY ) ) {
        state->notice = { "Too long to change here", "This text has more than 127 letters", {}, true };
        return;
    }

    const auto b = edit_field( c );
    state->editing = c.begin_text_edit( b.x, b.y, b.w, b.h, text.c_str(), hint, EDIT_CAPACITY );
    state->typing = typing;
    state->shown_text = text;
}

void begin_edit( PocketOSAppContext& c, Typing typing ) {
    if ( closed() ) return;
    const auto& part = state->sheet->symbols[size_t( state->selected )];
    int ignored = 0;
    const bool name = typing == Typing::Name;
    begin_typing( c, typing, printable( name ? part.stored_reference : part.stored_value, ignored ), name ? "R1" : "10k" );
}

// The answer of a drawing action. True when something changed.
bool drawn( const char* title, const std::string& error ) {
    if ( !error.empty() ) {
        state->notice = { title, error, {}, true };
        return false;
    }
    refresh();
    if ( !state->project.remark().empty() ) state->notice = { "Done", state->project.remark(), {}, false };
    return true;
}

void new_drawing( std::string name ) {
    constexpr std::string_view END = ".kicad_sch";
    if ( name.empty() ) name = "drawing";
    if ( is_schematic( name ) ) name.resize( name.size() - END.size() );
    if ( name.find_first_of( "/\\:*?\"<>|" ) != std::string::npos ) {
        state->message = "A name of a file cannot have / \\ : * ? \" < > |";
        return;
    }
    name += END;
    if ( taken( name ) ) {
        state->message = name + ": exists already, choose another name";
        return;
    }
    state->project.clear();
    state->example = false;
    state->project.offer( name, Project::empty_sheet() );
    if ( !show( { { name, {} } } ) ) return;
    state->from_list = false;
    state->drawing = true;
    const auto& page = state->sheet->page;
    state->view.look_at( page.center(), 12 );
    state->view.step( false );
}

void finish_edit( std::string text ) {
    // New files are waiting, so this text belongs to a sheet that is gone.
    if ( state->revision != project_revision() ) return;
    const bool same = text == state->shown_text;
    const size_t begin = text.find_first_not_of( ' ' );
    text = begin == std::string::npos ? "" : text.substr( begin, text.find_last_not_of( ' ' ) - begin + 1 );
    if ( state->typing == Typing::NewDrawing ) return new_drawing( text );
    if ( state->typing == Typing::NewLabel && text.empty() ) {
        state->notice = { "No name typed", "Tap the pin or line again and type its name", {}, true };
        return;
    }
    if ( state->typing == Typing::BoardSize ) {
        if ( !same ) state->board.resize( state->project, text );
        return;
    }
    if ( same ) return;

    const auto &first = state->places.front(), &here = state->places.back();
    if ( state->typing == Typing::NewLabel ) {
        if ( drawn( "No name here", state->project.put_label( first, here, state->label_at, text ) ) ) state->tool = Tool::Hand;
        return;
    }
    if ( state->typing == Typing::Label ) {
        drawn( "Name not changed", state->project.rename_label( first, here, state->label, text ) );
        return;
    }
    if ( state->selected == NO_OWNER ) return;

    const bool name = state->typing == Typing::Name;
    const auto& part = state->sheet->symbols[size_t( state->selected )];
    const auto error = state->project.change( first, here, part, state->selected, name ? Field::Name : Field::Value, text );
    if ( !error.empty() ) {
        state->notice = { name ? "Name not changed" : "Value not changed", error, {}, true };
        return;
    }

    refresh();
    if ( !state->project.remark().empty() )
        state->notice = { name ? "Name changed" : "Value changed", state->project.remark(), {}, false };
}

// New files: one schematic opens at once, more give a list.
void take_files() {
    std::vector<std::string> files;
    state->project.clear();
    state->example = false;
    state->let_go = false;
    state->next = Next::None;
    for ( const auto& name : project_files() )
        if ( is_schematic( name ) || is_board( name ) ) files.push_back( name );

    if ( files.size() < 2 ) {
        state->from_list = false;
        if ( files.empty() ) state->message = "Choose a file that ends in .kicad_sch or .kicad_pcb";
        else if ( show_file( files.front() ) ) return;
        // What was open belongs to files that are gone.
        state->screen = Screen::Welcome;
        state->board = {};
    } else {
        state->files = std::move( files );
        state->list = {};
        state->screen = Screen::List;
        state->board = {};
        state->message.clear();
    }
}

void open_files() {
    if ( has_unsaved() && !state->let_go ) {
        state->next = Next::Open;
        return;
    }
    if ( request_files() ) return;

    // A host without a picker shows its folder.
    take_files();
}

// One step back: the sheet above, then the list if there was one, then the start.
void back() {
    if ( state->screen == Screen::Parts ) {
        state->screen = Screen::Sheet;
        state->tool = Tool::Hand;
        return;
    }
    if ( state->screen == Screen::Faults ) {
        state->screen = Screen::Sheet;
        state->checked = false;
        return;
    }
    if ( state->screen == Screen::Sheet && state->finding >= 0 ) {
        state->finding = -1;
        state->screen = Screen::Faults;
        return;
    }
    if ( state->screen == Screen::Sheet && state->drawing && state->places.size() < 2 ) {
        state->drawing = false;
        let_loose();
        return;
    }

    if ( state->screen == Screen::Board && state->from_sheet ) {
        state->screen = Screen::Sheet;
        state->message.clear();
        return;
    }

    if ( state->screen != Screen::Sheet || state->places.size() < 2 ) {
        const bool list = ( state->screen == Screen::Sheet || state->screen == Screen::Board ) && state->from_list;
        if ( !list && has_unsaved() && !state->let_go ) {
            state->next = Next::Leave;
            return;
        }
        if ( !list ) state->project.clear(), state->example = false;
        state->screen = list ? Screen::List : Screen::Welcome;
        state->board = {}; // A board can take many megabytes.
        state->message.clear();
        return;
    }

    auto trail = state->places;
    trail.pop_back();
    show( std::move( trail ), state->example );
}


// The way from the first sheet to the one with (path).
std::vector<Place> trail_to( const std::vector<Place>& sheets, const std::string& path ) {
    std::vector<Place> trail;
    for ( const auto& sheet : sheets )
        if ( path.compare( 0, sheet.path.size(), sheet.path ) == 0 && ( path.size() == sheet.path.size() || path[sheet.path.size()] == '/' ) ) trail.push_back( sheet );
    return trail;
}


// A sheet that was opened by itself is checked from its main sheet, when that is among
// the opened files. Otherwise everything that comes from elsewhere would look open.
void go_below_main() {
    if ( state->places.size() > 1 || state->example ) return;
    const auto here = state->places.back().file;
    std::vector<Place> best;
    size_t most = 1;
    for ( const auto& name : state->files ) {
        if ( name == here || !is_schematic( name ) ) continue;
        Walk walk( state->project );
        const Tree* tree = walk.open( name );
        if ( !tree || !is_main_sheet( tree->root() ) ) continue;
        walk.visit( { name, "/" + std::string( tree->root().find( "uuid" ).word( 1 ) ) } );
        const auto found = std::find_if( walk.visits.begin(), walk.visits.end(), [&]( const Place& p ) { return p.file == here; } );
        if ( !walk.problem.empty() || found == walk.visits.end() || walk.visits.size() <= most ) continue;
        most = walk.visits.size();
        best = trail_to( walk.visits, found->path );
    }
    if ( best.empty() ) return;
    const auto alone = state->places;
    if ( !show( { best.front() } ) || !show( best ) ) show( alone );
}

// Checks the circuit of the whole project and the drawing of this sheet.
void check_all() {
    go_below_main();
    forget_findings();
    const auto circuit = electrical_check( state->project, state->places.front() );
    Walk walk( state->project );
    walk.visit( state->places.front() );
    for ( const auto& f : circuit.faults )
        state->findings.push_back( { describe( f.rule ), f.detail, f.error ? "Error" : "Warning", trail_to( walk.visits, f.sheet.path ), f.at } );

    auto drawing = check( *state->sheet );
    state->complete = drawing.complete;
    for ( const auto& f : drawing.findings ) state->findings.push_back( { describe( f.problem ), f.detail, "Look", state->places, f.place } );
    // Many lines can end on nothing; the place tells them apart.
    for ( auto& f : state->findings )
        if ( f.detail.empty() ) f.detail = "At " + millimetres( int( std::lround( f.at.x * 100 ) ) * 100 ) + " by " + millimetres( int( std::lround( f.at.y * 100 ) ) * 100 ) + " mm";

    state->problem = circuit.problem;
    if ( circuit.left_out ) state->problem = "There is more than this list can hold: " + std::to_string( circuit.left_out ) + " left out";
    if ( !circuit.missing.empty() )
        state->problem = count( int( circuit.missing.size() ), "sheet is", "sheets are" ) + " not among the opened files: " + circuit.missing.front() + ( circuit.missing.size() > 1 ? " and others" : "" ) + ". Faults can come from that; choose all files of the project at once";
    if ( const Tree* tree = walk.open( state->places.front().file ); tree && state->problem.empty() )
        for ( Node item = tree->root().first(); item && state->problem.empty(); item = item.next() )
            if ( item.name() == "hierarchical_label" ) state->problem = "This is one sheet of a larger project. Open its main sheet too, or choose all its files at once";
    if ( !state->problem.empty() && !state->findings.empty() )
        state->findings.insert( state->findings.begin(), { "Not everything was checked", state->problem, "Note", state->places, state->sheet->page.center() } );
    state->summary = count( circuit.errors, "error", "errors" ) + ", " + count( circuit.warnings, "warning", "warnings" ) + ", " +
        std::to_string( drawing.findings.size() ) + ( state->complete ? "" : "+" ) + " about the drawing";
    state->finding_list = {};
    state->checked = true;
}

// Goes to a line of the list, on another sheet when it is there.
void show_finding( int index ) {
    const auto found = state->findings[size_t( index )];
    if ( !found.trail.empty() && found.trail.back().path != state->places.back().path ) {
        // Another sheet begins without findings, but these belong to all sheets.
        const auto findings = state->findings;
        const auto summary = state->summary, problem = state->problem;
        const auto list = state->finding_list;
        const bool complete = state->complete;
        if ( !show( found.trail, state->example ) ) return;
        state->findings = findings;
        state->summary = summary;
        state->problem = problem;
        state->finding_list = list;
        state->complete = complete;
    }
    let_loose();
    state->screen = Screen::Sheet;
    state->information = false;
    state->finding = state->finding_list.selected = index;
    state->checked = true;
    state->view.look_at( found.at, std::max( 8.0f, state->view.scale() ) );
}

void press_check() {
    state->message.clear();
    state->notice = {};
    let_loose();
    state->information = false;

    // While looking at one it goes to the next, and after the last back to the list.
    if ( state->finding >= 0 && state->finding + 1 < int( state->findings.size() ) ) return show_finding( state->finding + 1 );
    if ( state->finding < 0 ) check_all();
    state->finding = -1;
    if ( !state->findings.empty() ) state->screen = Screen::Faults;
}

void choose_tool( Tool tool ) {
    let_loose();
    state->tool = state->tool == tool && tool != Tool::Part ? Tool::Hand : tool;
}

void press_tool( PocketOSAppContext& c, Action action ) {
    const auto area = canvas( c );
    const float x = float( area.x ) + float( area.w ) / 2, y = float( area.y ) + float( area.h ) / 2;
    state->pressed = int( std::find( actions(), actions() + button_count(), action ) - actions() );
    state->pressed_at = c.millis();

    // Another action than Check puts its result away.
    const bool zoom = action == Action::Minus || action == Action::Plus;
    if ( action != Action::Check && !zoom ) state->finding = -1;
    if ( action != Action::Check ) state->checked = false;

    switch ( action ) {
    case Action::Open: open_files(); break;
    case Action::Minus: state->view.zoom( 1 / ZOOM_STEP, x, y ); break;
    case Action::Fit: state->view.fit( state->sheet->extent ); break;
    case Action::Plus: state->view.zoom( ZOOM_STEP, x, y ); break;
    case Action::Check: press_check(); break;
    case Action::Draw:
        if ( closed() ) break;
        let_loose();
        state->information = false;
        state->drawing = true;
        state->tool = Tool::Hand;
        break;
    case Action::Part:
        choose_tool( Tool::Part );
        state->choices = state->project.choices( state->places.back() );
        state->screen = Screen::Parts;
        break;
    case Action::Line: choose_tool( Tool::Line ); break;
    case Action::Label: choose_tool( Tool::Label ); break;
    case Action::Board: go_to_board(); break;
    case Action::Done:
        let_loose();
        state->drawing = false;
        break;
    }
}

// Moves the sheet up when the card would cover the chosen part.
void uncover_part( PocketOSAppContext& c ) {
    const auto area = canvas( c );
    const auto& box = state->sheet->symbols[size_t( state->selected )].box;
    const float limit = float( area.y + area.h - part_card_height( c ) - 2 * 26 - MARGIN ); // It can get two more lines.
    const float hidden = state->view.screen_y( box.y1 ) - limit;
    const float room = state->view.screen_y( box.y0 ) - float( area.y );
    if ( hidden <= 0 || room <= 0 ) return;
    state->view.look_at( state->view.to_sheet( float( area.x ) + float( area.w ) / 2,
        float( area.y ) + float( area.h ) / 2 + std::min( hidden, room ) ), state->view.scale() );
}

// The smallest part below the finger, so a part inside another is reachable.
int part_at( Point p, float pixels = 6 ) {
    const float reach = pixels / state->view.scale();
    int best = NO_OWNER;
    float best_size = 1e9f;
    for ( size_t i = 0; i < state->sheet->symbols.size(); ++i ) {
        const auto& box = state->sheet->symbols[i].box;
        const float size = box.width() * box.height();
        if ( box.empty() || !box.grown( reach ).contains( p ) || size >= best_size ) continue;
        best = int( i );
        best_size = size;
    }

    // The name and the value belong to their part.
    for ( const auto& text : state->sheet->texts )
        if ( best == NO_OWNER && text.symbol != NO_OWNER && text.box().grown( reach ).contains( p ) ) best = text.symbol;
    return best;
}

// The pin, line or label that a finger means. False on an empty place; then
// (at) is on the grid.
bool snap( Point p, Knot& at ) {
    const float reach = TOUCH / state->view.scale();
    float nearest = reach;
    at = on_grid( p );
    for ( const auto& t : state->circuit->terminals ) {
        const Point place = point( t.at );
        const float away = std::hypot( place.x - p.x, place.y - p.y );
        if ( t.kind == Circuit::Kind::NoConnect || t.kind == Circuit::Kind::Flag || away >= nearest ) continue;
        nearest = away;
        at = t.at;
    }
    return nearest < reach || state->circuit->line_at( p, reach, at ) >= 0;
}

// Chooses a label or a line below the finger.
bool choose_line( Point p ) {
    const float reach = 6.0f / state->view.scale();
    for ( const auto& l : state->sheet->labels )
        if ( l.kind != "hierarchical_label" && l.box.grown( reach ).contains( p ) ) {
            state->label = l.source;
            return true;
        }

    Knot at;
    const int line = state->circuit->line_at( p, TOUCH / 2 / state->view.scale(), at );
    if ( line < 0 ) return false;
    state->line = state->circuit->lines[size_t( line )].source;
    return true;
}

// A tap while drawing. False when it means the same as without drawing.
bool tap_drawing( PocketOSAppContext& c, Point p ) {
    const auto &first = state->places.front(), &here = state->places.back();
    Knot at;
    switch ( state->tool ) {
    case Tool::Part: {
        int index = NO_OWNER;
        if ( drawn( "It cannot stand here", state->project.place_part( first, here, state->choices[state->choice].key, on_grid( p ), index ) ) ) {
            state->tool = Tool::Hand;
            state->selected = index;
        }
        return true;
    }
    case Tool::Line: {
        const bool hit = snap( p, at );
        if ( !state->has_start ) {
            state->has_start = hit;
            state->start = at;
            if ( !hit ) state->notice = { "Start on a pin or a line", "Tap closer to one", {}, true };
        } else if ( at == state->start ) {
            state->has_start = false;
        } else if ( drawn( "No line made", state->project.draw_line( first, here, state->start, at ) ) ) {
            // On an empty place the line goes on from there.
            state->has_start = !hit;
            state->start = at;
        }
        return true;
    }
    case Tool::Label:
        if ( snap( p, state->label_at ) ) begin_typing( c, Typing::NewLabel, "", "OUT" );
        else state->notice = { "No name here", "A name belongs on a line or a pin", {}, true };
        return true;
    case Tool::Hand: break;
    }

    // The body of a part goes before a line, and a line before the room around a part.
    const int part = part_at( p );
    state->line = state->label = NOTHING;
    if ( part != NO_OWNER && state->sheet->symbols[size_t( part )].body.contains( p ) ) return false;
    if ( !choose_line( p ) ) return false;
    state->selected = NO_OWNER;
    return true;
}

void tap_sheet( PocketOSAppContext& c, Point p ) {
    const bool had_card = state->selected != NO_OWNER || state->information || state->checked || state->finding >= 0 ||
        state->line != NOTHING || state->label != NOTHING;
    state->information = false;
    state->checked = false;
    state->finding = -1;
    if ( state->drawing && tap_drawing( c, p ) ) return;

    if ( const int best = part_at( p ); best != NO_OWNER ) {
        state->selected = best == state->selected ? NO_OWNER : best;
        if ( state->selected != NO_OWNER ) uncover_part( c );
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

void press_card( PocketOSAppContext& c, CardAction action ) {
    const auto &first = state->places.front(), &here = state->places.back();
    auto& project = state->project;
    const int part = state->selected;
    switch ( action ) {
    case CardAction::Value: begin_edit( c, Typing::Value ); break;
    case CardAction::Name: begin_edit( c, Typing::Name ); break;
    case CardAction::Turn: drawn( "It cannot turn here", project.turn_part( first, here, part, Project::Turn::Left ) ); break;
    case CardAction::Mirror: drawn( "It cannot turn here", project.turn_part( first, here, part, Project::Turn::Mirror ) ); break;
    case CardAction::Rename: {
        std::string name;
        for ( const auto& l : state->sheet->labels )
            if ( l.source == state->label ) name = l.name;
        begin_typing( c, Typing::Label, name, "OUT" );
        break;
    }
    case CardAction::Delete: {
        const auto error = part != NO_OWNER ? project.remove_part( first, here, part )
            : state->label != NOTHING ? project.remove_label( first, here, state->label ) : project.remove_line( first, here, state->line );
        if ( error.empty() ) let_loose();
        drawn( "Nothing deleted", error );
        break;
    }
    }
}

// Where a part would go when the finger lifts now.
Knot dragged( const PocketOSEvent& e ) {
    // A finger is never quite still, so a tap moves nothing.
    constexpr int STILL = 12;
    if ( std::max( std::abs( e.x - state->touch_x ), std::abs( e.y - state->touch_y ) ) < STILL ) return {};
    const float scale = state->view.scale();
    return on_grid( { float( e.x - state->touch_x ) / scale, float( e.y - state->touch_y ) / scale } );
}


// Something in the file that the picture does not show.
bool incomplete() {
    const auto& sheet = *state->sheet;
    return sheet.newer_format || !sheet.not_shown.empty() || sheet.lost_letters || sheet.outside;
}

void message_card( PocketOSAppContext& c, const Canvas& area ) {
    if ( !state->message.empty() ) card( c, area, state->message == SAVE_FIRST ? "Your changes are not saved" : "Cannot open this file", state->message, "Tap to go on", WARNING );
}

// The card of what is chosen, with its buttons.
void choice_card( PocketOSAppContext& c, const Canvas& area, const std::string& title, const std::string& second, const std::string& third ) {
    const auto buttons = card_actions();
    std::vector<const char*> labels;
    for ( const auto button : buttons ) {
        const char* label = "";
        switch ( button ) {
        case CardAction::Value: label = state->drawing ? "Value" : "Edit value"; break;
        case CardAction::Name: label = state->drawing ? "Name" : "Edit name"; break;
        case CardAction::Turn: label = "Turn"; break;
        case CardAction::Mirror: label = "Mirror"; break;
        case CardAction::Delete: label = "Delete"; break;
        case CardAction::Rename: label = "Rename"; break;
        }
        labels.push_back( label );
    }
    if ( studio_wide( c ) ) {
        const int x = area.x + area.w + 14, y = area.y, w = STUDIO_INSPECTOR - 28;
        c.fill_rect( area.x + area.w, y, STUDIO_INSPECTOR, area.h, 0, c.theme_color( Color::Surface ) );
        c.text( x, y + 14, Size::Small, c.theme_color( Color::AccentBright ), "PROPERTIES" );
        c.fill_rect( x, y + 39, w, 38, 4, c.theme_color( Color::Background ) );
        c.text( x + 7, y + 43, Size::Normal, c.theme_color( Color::Text ), fitted( c, title, Size::Normal, w ).c_str() );
        c.text( x, y + 83, Size::Small, c.theme_color( Color::Text ), fitted( c, second, Size::Small, w ).c_str() );
        c.text( x, y + 112, Size::Small, c.theme_color( Color::TextMuted ), fitted( c, third, Size::Small, w ).c_str() );
        for ( size_t i = 0; i < labels.size(); ++i ) {
            const auto b = card_button( c, int( i ) );
            studio_button( c, b, labels[i] );
        }
        state->card_height = 0;
    } else state->card_height = card_with_buttons( c, area, title, second, third, labels, card_button_width() );
}

void draw_cards( PocketOSAppContext& c ) {
    const auto& sheet = *state->sheet;
    const uint16_t accent = c.theme_color( Color::AccentBright );

    const auto area = canvas( c );
    state->card_height = 0;

    if ( !state->message.empty() ) {
        message_card( c, area );
    } else if ( !state->notice.title.empty() ) {
        const auto& n = state->notice;
        state->card_height = card( c, area, n.title, n.second, n.third, n.warning ? WARNING : accent );
    } else if ( state->finding >= 0 ) {
        const auto& found = state->findings[size_t( state->finding )];
        const bool last = state->finding + 1 == int( state->findings.size() );
        state->card_height = card( c, area, found.title, found.detail,
            std::string( found.kind ) + ", " + std::to_string( state->finding + 1 ) + " of " + std::to_string( state->findings.size() ) +
                ( last ? ", tap Check for the list" : ", tap Check for the next" ),
            WARNING );
    } else if ( state->checked && state->findings.empty() ) {
        const bool all = state->complete && state->problem.empty();
        state->card_height = card( c, area, all ? "Nothing wrong found" : "Nothing found, but not all is checked",
            !state->problem.empty() ? state->problem
                : state->complete ? "The connections of the whole project and the drawing of this sheet are good. Footprints and libraries are not checked" : "This drawing has too much to check in full",
            "It cannot tell whether the circuit does what you want", all ? accent : WARNING );
    } else if ( state->information ) {
        std::string second = count( state->parts, "part", "parts" ) + ", " +
            count( int( sheet.wires.size() ), "line", "lines" );
        if ( !sheet.date.empty() ) second += ", " + sheet.date;
        if ( !sheet.revision.empty() ) second += ", rev " + sheet.revision;
        if ( !sheet.company.empty() ) second += ", " + sheet.company;

        std::string third;
        const auto add = [&]( const std::string& value ) { third += ( third.empty() ? "" : ". " ) + value; };
        if ( sheet.newer_format ) add( "Made with a newer KiCad, something may be missing" );
        std::string missing;
        for ( const auto& [what, number] : sheet.not_shown ) missing += ( missing.empty() ? "Not shown: " : ", " ) + what + " (" + std::to_string( number ) + ")";
        if ( !missing.empty() ) add( missing );
        if ( state->tidy.moved ) add( count( state->tidy.moved, "text", "texts" ) + " moved to stay readable" );
        if ( sheet.lost_letters ) add( count( sheet.lost_letters, "letter", "letters" ) + " shown as a question mark" );
        if ( sheet.outside ) add( count( sheet.outside, "item", "items" ) + " far outside the page" );
        if ( third.empty() ) add( "Everything in the file is shown" );
        state->card_height = card( c, area, sheet.title.empty() ? state->places.back().file : sheet.title, second, third, accent );
    } else if ( state->selected != NO_OWNER ) {
        const auto& part = sheet.symbols[size_t( state->selected )];
        std::string second = part.description.empty() ? part.library : part.description;
        std::string third = count( int( part.pins.size() ), "pin", "pins" );
        if ( !part.footprint.empty() && !state->drawing ) third += ", footprint " + part.footprint;
        if ( part.dnp ) third = "Not placed on the board, " + third;
        if ( part.power ) third = part.value == "PWR_FLAG" ? "Tells the check that this line has a supply" : "This name makes a connection, so it stays as it is";
        choice_card( c, area, part.power ? part.value : part.reference + "  " + part.value, second, third );
    } else if ( state->label != NOTHING ) {
        for ( const auto& l : sheet.labels )
            if ( l.source == state->label ) choice_card( c, area, l.name, "Name of a line", "Lines with the same name are connected" );
    } else if ( state->line != NOTHING ) {
        choice_card( c, area, "Line", "Up to the next pin or dot", "" );
    }
}

// Below the on-screen keyboard only the title remains, because that keyboard
// brings its own field and keys.
void draw_edit( PocketOSAppContext& c ) {
    const auto b = edit_field( c );
    const auto part = [] { return state->selected == NO_OWNER ? std::string() : state->sheet->symbols[size_t( state->selected )].reference; };
    std::string title;
    switch ( state->typing ) {
    case Typing::Name: title = "New name for " + part(); break;
    case Typing::Value: title = "New value for " + part(); break;
    case Typing::NewLabel: title = "Name of this line"; break;
    case Typing::Label: title = "New name of this line"; break;
    case Typing::NewDrawing: title = "Name of the new drawing"; break;
    case Typing::BoardSize: title = "Width x height of the board in mm"; break;
    }
    constexpr int KEYBOARD_TOP = 56;

    c.clear( c.theme_color( Color::Background ) );
    c.text( MARGIN, ( KEYBOARD_TOP - c.text_height( Size::Normal ) ) / 2, Size::Normal, c.theme_color( Color::Text ),
        fitted( c, title, Size::Normal, c.width() - 2 * MARGIN ).c_str() );
    c.gui_panel( b.x - 20, b.y - 24, b.w + 40, b.h + 100, 20, true );
    c.fill_rect( b.x - 3, b.y - 3, b.w + 6, b.h + 6, 18, c.theme_color( Color::Background ) );
    c.text( b.x + 8, b.y + b.h + 24, Size::Small, c.theme_color( Color::TextMuted ), "Enter keeps it, Escape leaves it as it was" );
}

void draw_question( PocketOSAppContext& c ) {
    const auto panel = question_panel( c );
    const auto files = state->project.unsaved();
    const std::string what = files.size() == 1 ? files.front().name + " has changes that are not saved"
                                               : count( int( files.size() ), "file", "files" ) + " have changes that are not saved";
    c.fill_rect( panel.x - 6, panel.y - 6, panel.w + 12, panel.h + 12, 30, c.theme_color( Color::Background ) );
    c.gui_panel( panel.x, panel.y, panel.w, panel.h, 24, true );
    c.text( panel.x + 30, panel.y + 28, Size::Normal, c.theme_color( Color::Text ), "Save your changes?" );
    c.text( panel.x + 30, panel.y + 86, Size::Small, c.theme_color( Color::TextMuted ),
        fitted( c, what, Size::Small, panel.w - 60 ).c_str() );

    constexpr const char* LABELS[] = { "Save", "Do not save", "Stay here" };
    for ( int i = 0; i < 3; ++i ) panel_button( c, question_button( c, i ), LABELS[i], i == 0 );
}

// What drawing adds to the picture of the sheet.
void draw_choices( PocketOSAppContext& c ) {
    const uint16_t accent = c.theme_color( Color::AccentBright );
    if ( state->line != NOTHING )
        for ( size_t i = 0; i < state->circuit->lines.size(); ++i )
            if ( state->circuit->lines[i].source == state->line )
                for ( const int k : state->circuit->run( int( i ) ) )
                    state->view.draw_line( c, point( state->circuit->lines[size_t( k )].a ), point( state->circuit->lines[size_t( k )].b ), accent );
    if ( state->label != NOTHING )
        for ( const auto& l : state->sheet->labels )
            if ( l.source == state->label ) state->view.draw_box( c, l.box.grown( 0.5f ), accent );
    if ( state->has_start ) state->view.draw_marker( c, point( state->start ), accent );
    if ( state->held != NO_OWNER && state->shift != Knot{} ) state->view.draw_ghost( c, *state->sheet, state->held, point( state->shift ), accent );
}

std::string hint() {
    switch ( state->tool ) {
    case Tool::Part: return "Tap where it goes: " + state->choices[state->choice].title;
    case Tool::Line: return state->has_start ? "Tap the next pin or line, or an empty place for a corner" : "Tap the pin or line where it starts";
    case Tool::Label: return "Tap the pin or line that gets a name";
    case Tool::Hand: break;
    }
    return state->sheet->symbols.empty() ? "Tap Part to choose the first part" : "Tap to choose, drag a part to move it";
}

void draw_sheet( PocketOSAppContext& c ) {
    const uint16_t background = c.theme_color( Color::Background );
    const auto area = canvas( c );

    state->view.resize( area );
    state->view.step( c.animations_enabled() );
    c.clear( background );
    if ( state->drawing || studio_enabled() ) state->view.draw_paper( c, state->sheet->page );
    state->view.draw( c, *state->sheet, state->selected );
    if ( state->drawing ) draw_choices( c );

    if ( state->finding >= 0 && state->findings[size_t( state->finding )].kind[0] != 'N' )
        state->view.draw_marker( c, state->findings[size_t( state->finding )].at, WARNING );

    // Header and toolbar cover what the sheet drew outside its canvas.
    c.fill_rect( 0, 0, c.width(), HEADER, 0, background );
    if ( studio_wide( c ) ) {
        c.fill_rect( area.x + area.w, area.y, STUDIO_INSPECTOR, area.h, 0, c.theme_color( Color::Surface ) );
        c.text( area.x + area.w + 14, area.y + 14, Size::Small, c.theme_color( Color::AccentBright ), "PROJECT / SCHEMATIC" );
        c.fill_rect( area.x + area.w + 12, area.y + 43, STUDIO_INSPECTOR - 24, 2, 0, c.theme_color( Color::TextMuted ) );
        c.text( area.x + area.w + 14, area.y + 56, Size::Small, c.theme_color( Color::TextMuted ), count( state->parts, "part", "parts" ).c_str() );
        c.text( area.x + area.w + 14, area.y + 86, Size::Small, c.theme_color( Color::TextMuted ), count( int( state->sheet->wires.size() ), "wire", "wires" ).c_str() );
        c.text( area.x + area.w + 14, area.y + 126, Size::Small, c.theme_color( Color::TextMuted ), "Tap a part to inspect" );
    } else if ( !studio_enabled() && wide( c ) ) c.fill_rect( area.w, HEADER, SIDEBAR, area.h, 0, background );
    else c.fill_rect( 0, area.y + area.h, c.width(), toolbar( c, button_count() ), 0, background );
    c.fill_rect( 0, HEADER - 2, c.width(), 2, 0, c.theme_color( Color::Surface ) );

    const auto button = back_button( c );
    c.gui_button( button.x, button.y, button.w, button.h, "Back" );
    const int x = button.x + button.w + 16;

    // After a change Undo and Save take the place of the number of parts.
    const auto changes = changes_of();
    const std::string parts = incomplete() ? "Not all shown" : count( state->parts, "part", "parts" );
    const int parts_width = changes.any() ? changes.width() : c.text_width( parts.c_str(), Size::Small );
    const std::string title = fitted( c, ( studio_enabled() ? ( studio_wide( c ) ? "RIZZISTA  /  " : "SCH / " ) : "" ) + title_of( state->places.back() ), Size::Normal, c.width() - x - parts_width - 2 * MARGIN );
    c.text( x, ( HEADER - c.text_height( Size::Normal ) ) / 2, Size::Normal, c.theme_color( Color::Text ), title.c_str() );
    if ( changes.any() ) {
        draw_changes( c, changes );
    } else {
        c.text( c.width() - MARGIN - parts_width, ( HEADER - c.text_height( Size::Small ) ) / 2, Size::Small,
            incomplete() ? WARNING : c.theme_color( Color::TextMuted ), parts.c_str() );
    }

    if ( state->drawing ) {
        c.fill_rect( area.x, workspace_top( c ), area.w, HINT, 0, c.theme_color( Color::Surface ) );
        c.text( area.x + MARGIN, workspace_top( c ) + ( HINT - c.text_height( Size::Small ) ) / 2, Size::Small, c.theme_color( Color::Text ),
            fitted( c, hint(), Size::Small, area.w - 2 * MARGIN ).c_str() );
    }
    draw_cards( c );

    studio_rail( c, state->drawing, false );
    studio_bar( c, false );
    studio_status( c, ( "SCHEMATIC  |  " + parts + "  |  " + count( int( state->sheet->wires.size() ), "wire", "wires" ) + ( state->checked ? "  |  Checked" : "" ) ).c_str() );
    constexpr const char* LABELS[] = { "Open", "", "Fit", "", "Check", "Draw", "Part", "Line", "Label", "Done", "Board" };
    const bool lit = state->pressed >= 0 && c.millis() - state->pressed_at < PRESS_MS;
    for ( int i = 0; i < button_count(); ++i ) {
        const auto b = tool( c, i, button_count() );
        const Action action = actions()[i];
        const bool active = action == Action::Check ? state->finding >= 0 : ( action == Action::Part && state->tool == Tool::Part ) ||
            ( action == Action::Line && state->tool == Tool::Line ) || ( action == Action::Label && state->tool == Tool::Label );
        studio_button( c, b, LABELS[size_t( action )], lit && state->pressed == i, active );

        if ( action == Action::Minus || action == Action::Plus ) draw_sign( c, b, action == Action::Plus );
    }
}

void draw_welcome( PocketOSAppContext& c ) {
    c.clear( c.theme_color( Color::Background ) );
    c.center_text( "RIZZISTA", c.height() / 2 - 230, Size::Big, c.theme_color( Color::Text ) );
    c.center_text( "KiCad schematics and boards", c.height() / 2 - 136, Size::Normal, c.theme_color( Color::TextMuted ) );

    constexpr const char* LABELS[] = { "Open a file", "New drawing", "Example schematic", "Example board" };
    for ( int i = 0; i < 4; ++i ) {
        const auto b = welcome_button( c, i );
        c.gui_button( b.x, b.y, b.w, b.h, LABELS[i], false, i == 0 );
    }

    message_card( c, { 0, 0, c.width(), c.height() } );
}

void draw_list( PocketOSAppContext& c ) {
    const int total = int( state->files.size() );
    const auto layout = c.gui_list_begin( state->list, "Choose a sheet or board", "RIZZISTA", total );
    state->list_layout = layout;
    for ( int i = layout.first; i <= layout.last; ++i ) {
        const auto& name = state->files[size_t( i )];
        c.gui_list_item( layout, i, ( state->project.changed( name ) ? name + " (not saved)" : name ).c_str(), nullptr, is_board( name ) ? "Board" : nullptr );
    }
    c.gui_list_end( layout, state->list );
    const auto button = back_button( c );
    c.gui_button( button.x, button.y, button.w, button.h, "Back" );
    message_card( c, { 0, 0, c.width(), c.height() } );
}

void draw_faults( PocketOSAppContext& c ) {
    const int total = int( state->findings.size() );
    // The part about the drawing goes when there is no room beside Back.
    std::string title = state->summary;
    const auto room = back_button( c ).x - 2 * MARGIN;
    if ( c.text_width( title.c_str(), Size::Normal ) > room ) title.erase( title.rfind( ',' ) );
    title = fitted( c, title, Size::Normal, room );
    const auto layout = c.gui_list_begin( state->finding_list, title.c_str(), nullptr, total );
    state->list_layout = layout;
    for ( int i = layout.first; i <= layout.last; ++i ) {
        const auto& found = state->findings[size_t( i )];
        std::string detail = state->places.size() > 1 || ( !found.trail.empty() && found.trail.size() > 1 )
            ? found.trail.back().file + ( found.detail.empty() ? "" : ": " + found.detail ) : found.detail;
        constexpr size_t LETTERS = 60; // PocketOS cuts a longer row without dots.
        if ( detail.size() > LETTERS ) detail = detail.substr( 0, LETTERS ) + "...";
        c.gui_list_item( layout, i, found.title.c_str(), detail.empty() ? nullptr : detail.c_str(), found.kind, found.kind[0] == 'E' );
    }
    c.gui_list_end( layout, state->finding_list );
    const auto button = back_button( c );
    c.gui_button( button.x, button.y, button.w, button.h, "Back" );
}

void draw_parts( PocketOSAppContext& c ) {
    const int total = int( state->choices.size() );
    const auto layout = c.gui_list_begin( state->choice_list, "Choose a part", "RIZZISTA", total );
    state->list_layout = layout;
    for ( int i = layout.first; i <= layout.last; ++i ) {
        const auto& choice = state->choices[size_t( i )];
        c.gui_list_item( layout, i, choice.title.c_str(), nullptr, choice.prefix.empty() ? nullptr : choice.prefix.c_str() );
    }
    c.gui_list_end( layout, state->choice_list );
    const auto button = back_button( c );
    c.gui_button( button.x, button.y, button.w, button.h, "Back" );
}


void init( PocketOSAppContext& c ) {
#ifdef POCKETOS_LABS_ALLINONE
    // HOME and other native apps must not discard an unsaved CAD workspace.
    if ( !state ) {
        state = std::make_unique<State>();
        state->revision = project_revision();
    }
#else
    state = std::make_unique<State>();
    state->revision = project_revision();
#endif
    state->view.resize( canvas( c ) );
}

void exit( PocketOSAppContext& ) {
#ifndef POCKETOS_LABS_ALLINONE
    state.reset();
#endif
}

void update( PocketOSAppContext& c ) {
    if ( state->ignore ) --state->ignore;

    follow_save();
    if ( !state->editing && state->revision != project_revision() ) {
        state->revision = project_revision();
        state->model3d = false;
        take_files();
    }

    if ( state->editing ) return draw_edit( c );

    if ( state->studio_action && state->next == Next::None ) {
        const int action = state->studio_action;
        state->studio_action = 0;
        if ( action == 1 ) toggle_theme( c );
        else if ( action == 3 ) state->model3d = false;
        else if ( action == 2 && state->screen == Screen::Board && !state->model3d ) {
            if ( const auto* board = state->board.preview(); board && state->pcb3d.open( *board ) ) state->model3d = true;
        }
    }
    if ( state->model3d && state->screen == Screen::Board ) {
        state->pcb3d.draw( c );
        if ( state->next != Next::None ) draw_question( c );
        return;
    }
    switch ( state->screen ) {
    case Screen::Welcome: draw_welcome( c ); break;
    case Screen::List: draw_list( c ); break;
    case Screen::Parts: draw_parts( c ); break;
    case Screen::Faults: draw_faults( c ); break;
    case Screen::Sheet: draw_sheet( c ); break;
    case Screen::Board:
        state->board.work( state->project );
        state->board.draw( c, changes_of( state->board.file() ) );
        message_card( c, { 0, 0, c.width(), c.height() } );
        break;
    }
    if ( state->next != Next::None ) draw_question( c );
}

void answer_question( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( e.type != PocketOSEventType::Tap ) return;

    const auto next = state->next;
    if ( question_button( c, 0 ).contains( e.x, e.y ) ) {
        // Stay, so that the answer of the host is seen.
        state->next = Next::None;
        save();
    } else if ( question_button( c, 1 ).contains( e.x, e.y ) ) {
        // The changes go when the user really leaves, not when the file picker is closed again.
        state->next = Next::None;
        state->let_go = true;
        if ( next == Next::Open ) open_files();
        else if ( next == Next::Close ) close_now = true;
        else back();
    } else if ( question_button( c, 2 ).contains( e.x, e.y ) ) {
        state->next = Next::None;
    }
}

bool sheet_event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    using Type = PocketOSEventType;
    const auto area = canvas( c );
    const bool on_canvas = e.y >= area.y && e.y < area.y + area.h && ( !studio_wide( c ) || (e.x >= area.x && e.x < area.x + area.w) );
    constexpr float KEY_PAN = 80;

    switch ( e.type ) {
    case Type::DragStart:
        state->dragging = on_canvas;
        state->held = NO_OWNER;
        state->shift = {};
        state->touch_x = e.x;
        state->touch_y = e.y;
        if ( on_canvas && state->drawing && state->tool == Tool::Hand ) {
            const Point p = state->view.to_sheet( e.x, e.y );
            const bool card = !card_actions().empty() && e.y >= area.y + area.h - part_card_height( c );
            if ( const int part = part_at( p, TOUCH / 2 ); !card && part != NO_OWNER &&
                state->sheet->symbols[size_t( part )].box.grown( TOUCH / 2 / state->view.scale() ).contains( p ) )
                state->held = part;
        }
        return true;
    case Type::Drag:
        if ( state->held != NO_OWNER ) state->shift = dragged( e );
        else if ( state->dragging ) state->view.pan( e.dx, e.dy );
        return true;
    case Type::DragEnd: {
        const int part = state->held;
        state->held = NO_OWNER;
        state->dragging = false;
        if ( part == NO_OWNER || state->shift == Knot{} ) return true;
        state->notice = {};
        state->line = state->label = NOTHING;
        drawn( "It stays where it was", state->project.move_part( state->places.front(), state->places.back(), part, state->shift ) );
        state->selected = part;
        return true;
    }
    case Type::KeyLeft: state->view.pan( KEY_PAN, 0 ); return true;
    case Type::KeyRight: state->view.pan( -KEY_PAN, 0 ); return true;
    case Type::KeyUp: state->view.pan( 0, KEY_PAN ); return true;
    case Type::KeyDown: state->view.pan( 0, -KEY_PAN ); return true;
    case Type::KeyNextPage: press_tool( c, Action::Minus ); return true;
    case Type::KeyPreviousPage: press_tool( c, Action::Plus ); return true;
    case Type::Tap:
        // A short drag also counts as a tap. DragEnd comes next and moves the part.
        if ( state->held != NO_OWNER && state->shift != Knot{} ) return true;
        break;
    case Type::KeyEscape:
        if ( !state->drawing ) return false;
        let_loose();
        state->tool = Tool::Hand;
        return true;
    default: return false;
    }

    const bool noticed = !state->notice.title.empty();
    state->notice = {};

    for ( int i = 0; i < button_count(); ++i )
        if ( tool( c, i, button_count() ).contains( e.x, e.y ) ) {
            press_tool( c, actions()[i] );
            return true;
        }

    if ( studio_wide( c ) ) for ( int i=0;i<4;i++ ) if ( studio_rail_button( c,i ).contains( e.x,e.y ) ) {
        constexpr Action browse[]={Action::Open,Action::Check,Action::Draw,Action::Board};
        constexpr Action edit[]={Action::Part,Action::Line,Action::Label,Action::Done};
        press_tool(c,state->drawing?edit[i]:browse[i]); return true;
    }
    if ( e.y < HEADER ) {
        if ( e.x < MARGIN + BACK_WIDTH + 8 ) {
            back();
        } else if ( const auto press = changes_at( c, changes_of(), e.x ); press != Press::None ) {
            if ( press == Press::Save ) save();
            if ( press == Press::Undo ) undo();
            if ( press == Press::Redo ) redo();
        } else {
            state->information = !state->information;
            let_loose();
            state->finding = -1;
            state->checked = false;
        }
    } else if ( studio_wide( c ) && e.x >= area.x + area.w && e.y >= area.y ) {
        if ( state->message.empty() && !noticed && state->finding < 0 && !state->checked && !state->information ) {
            const auto buttons = card_actions();
            for ( size_t i = 0; i < buttons.size(); ++i )
                if ( card_button( c, int( i ) ).contains( e.x, e.y ) ) { press_card( c, buttons[i] ); break; }
        }
    } else if ( on_canvas && noticed && ( !state->drawing || e.y >= area.y + area.h - state->card_height ) ) {
        // This tap only puts the message away.
    } else if ( on_canvas && ( state->selected != NO_OWNER || state->line != NOTHING || state->label != NOTHING ) &&
        e.y >= area.y + area.h - std::max( part_card_height( c ), state->card_height ) ) {
        const auto buttons = card_actions();
        for ( size_t i = 0; i < buttons.size(); ++i )
            if ( card_button( c, int( i ) ).contains( e.x, e.y ) ) {
                press_card( c, buttons[i] );
                break;
            }
    } else if ( on_canvas && state->card_height && e.y >= area.y + area.h - state->card_height ) {
        // A tap on a card puts it away, and does not reach what is behind it.
        state->information = false;
        state->checked = false;
        state->finding = -1;
    } else if ( on_canvas && state->drawing && e.y < workspace_top( c ) + HINT ) {
        // The line of help is no part of the sheet.
    } else if ( on_canvas ) {
        tap_sheet( c, state->view.to_sheet( e.x, e.y ) );
    }

    return true;
}

bool event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( state->editing ) {
        if ( e.type == PocketOSEventType::TextSubmit || e.type == PocketOSEventType::TextCancel ) {
            state->editing = false;
            if ( e.type == PocketOSEventType::TextSubmit ) finish_edit( c.text_edit_value() );
        }
        return true;
    }

    if ( state->ignore ) {
        state->dragging = false;
        state->held = NO_OWNER;
        return true;
    }

    if ( state->next != Next::None ) {
        answer_question( c, e );
        return true;
    }

    state->let_go = false;

    if ( !state->message.empty() && e.type == PocketOSEventType::Tap ) {
        state->message.clear();
        return true;
    }

    if ( state->model3d && state->screen == Screen::Board ) {
        if ( !state->pcb3d.event( c, e ) ) state->model3d = false;
        return true;
    }
    if ( studio_enabled() && e.type == PocketOSEventType::Tap && ( state->screen == Screen::Sheet || state->screen == Screen::Board ) ) {
        if ( studio_theme( c ).contains( e.x, e.y ) ) { toggle_theme( c ); return true; }
        if ( state->screen == Screen::Board && studio_3d( c ).contains( e.x, e.y ) ) {
            state->studio_action = 2;
            return true;
        }
    }
    if ( state->screen == Screen::Sheet ) return sheet_event( c, e );
    if ( state->screen == Screen::Board ) {
        switch ( state->board.event( c, e, state->project, changes_of( state->board.file() ) ) ) {
        case BoardScreen::Wish::Open: open_files(); break;
        case BoardScreen::Wish::Back: back(); break;
        case BoardScreen::Wish::Save: save(); break;
        case BoardScreen::Wish::Size: begin_typing( c, Typing::BoardSize, state->board.size_text(), "50 x 40" ); break;
        case BoardScreen::Wish::None: return state->board.used();
        }
        return true;
    }

    if ( state->screen == Screen::List || state->screen == Screen::Parts || state->screen == Screen::Faults ) {
        const bool parts = state->screen == Screen::Parts, faults = state->screen == Screen::Faults;
        auto& list = parts ? state->choice_list : faults ? state->finding_list : state->list;
        const size_t total = parts ? state->choices.size() : faults ? state->findings.size() : state->files.size();
        if ( e.type == PocketOSEventType::Tap && back_button( c ).contains( e.x, e.y ) ) {
            back();
            return true;
        }

        int row = -1;

        // The list helper only reports a change of row, so a tap finds its own.
        if ( e.type == PocketOSEventType::KeyActivate ) row = list.selected;
        else if ( e.type != PocketOSEventType::Tap ) return c.gui_list_event( list, e, int( total ) );
        else if ( e.y >= state->list_layout.top && e.y < state->list_layout.bottom )
            row = int( ( float( e.y - state->list_layout.top ) + list.scroll ) / float( state->list_layout.row_height ) );

        if ( row < 0 || size_t( row ) >= total ) return false;
        list.selected = row;
        if ( faults ) {
            show_finding( row );
            return true;
        }
        if ( parts ) {
            state->choice = size_t( row );
            state->screen = Screen::Sheet;
            return true;
        }
        if ( show_file( state->files[size_t( row )] ) ) state->from_list = true;
        return true;
    }

    if ( e.type != PocketOSEventType::Tap ) return false;
    if ( welcome_button( c, 0 ).contains( e.x, e.y ) ) {
        open_files();
        return true;
    }
    if ( welcome_button( c, 1 ).contains( e.x, e.y ) ) {
        begin_typing( c, Typing::NewDrawing, "drawing", "drawing" );
        return true;
    }
    if ( welcome_button( c, 2 ).contains( e.x, e.y ) ) {
        if ( show( { { begin_example( ".kicad_sch" ), {} } }, true ) ) state->from_list = false;
        return true;
    }
    if ( welcome_button( c, 3 ).contains( e.x, e.y ) ) {
        if ( show_board( begin_example( ".kicad_pcb" ), true ) ) state->from_list = state->from_sheet = false;
        return true;
    }
    return false;
}

} // namespace


void studio_request( int action ) { if ( state && studio_enabled() ) state->studio_action = action; }

std::string situation() {
    if ( !state ) return "closed";

    std::string result;
    switch ( state->screen ) {
    case Screen::Welcome: result = "Start"; break;
    case Screen::List: result = "Choose a sheet or board, " + count( int( state->files.size() ), "file", "files" ); break;
    case Screen::Parts: break;
    case Screen::Board: result = state->board.situation(); if ( state->model3d ) result += ", FENIX 3D"; break;
    case Screen::Faults: result = "Check found: " + state->summary; break;
    case Screen::Sheet:
        result = title_of( state->places.back() ) + ", " + count( state->parts, "part", "parts" );
        if ( incomplete() ) result += ", not all shown";
        if ( state->selected != NO_OWNER ) result += ", chosen " + state->sheet->symbols[size_t( state->selected )].reference + " " +
            state->sheet->symbols[size_t( state->selected )].value;
        if ( state->finding >= 0 ) result += std::string( ", " ) + state->findings[size_t( state->finding )].kind + ": " + state->findings[size_t( state->finding )].title + ", " + state->findings[size_t( state->finding )].detail;
        else if ( state->checked && state->findings.empty() ) result += state->complete && state->problem.empty() ? ", nothing wrong" : ", not fully checked";
        break;
    }

    if ( state->screen == Screen::Parts ) result = "Choose a part, " + count( int( state->choices.size() ), "part", "parts" );
    if ( state->screen == Screen::Sheet && state->drawing ) {
        result += ", drawing: " + hint();
        if ( state->line != NOTHING ) result += ", chosen line";
        if ( state->label != NOTHING ) result += ", chosen name";
    }
    if ( has_unsaved() ) result += ", not saved";
    if ( !state->saving.empty() ) result += ", saving";
    if ( state->editing ) result += state->typing == Typing::Value ? ", typing a value" : state->typing == Typing::BoardSize ? ", typing the size of the board" : ", typing a name";
    if ( state->next != Next::None ) result += ", question: Save your changes?";
    if ( !state->notice.title.empty() ) result += ", message: " + state->notice.title + ": " + state->notice.second;
    if ( !state->message.empty() ) result += ", message: " + state->message;
    return result;
}

bool unsaved() {
    return state && has_unsaved() && !state->let_go;
}

bool may_close() {
    return close_now;
}

void ask_to_close() {
    if ( state && has_unsaved() ) state->next = Next::Close;
    else close_now = true;
}

void refuse_files() {
    if ( state ) state->message = SAVE_FIRST;
}

void pinch( float factor, float x, float y ) {
    if ( state && state->model3d ) { state->pcb3d.zoom( factor ); return; }
    if ( !state || state->editing || state->next != Next::None || !( factor > 0.1f && factor < 10.0f ) ) return;
    if ( state->screen == Screen::Sheet ) state->held = NO_OWNER, state->view.zoom( factor, x, y );
    if ( state->screen == Screen::Board ) state->board.zoom( factor, x, y );
}

void pan( float dx, float dy ) {
    if ( state && state->model3d ) { state->pcb3d.rotate( dx, dy ); return; }
    if ( !state || state->editing || state->next != Next::None ) return;
    if ( state->screen == Screen::Sheet ) state->view.pan( dx, dy );
    if ( state->screen == Screen::Board ) state->board.pan( dx, dy );
}

void ignore_touch() {
    if ( state ) state->ignore = 4;
}

} // namespace pocketos::koper


PocketOSApp pocket_os_koper_app() {
    PocketOSApp app{};
    std::memcpy( app.id, "RIZZISTA", 9 );
    app.description = "Draw KiCad schematics and boards";
    app.icon = pocket_os_icon( PocketOSIcon::Registry );
    app.init = pocketos::koper::init;
    app.update = pocketos::koper::update;
    app.exit = pocketos::koper::exit;
    app.event = pocketos::koper::event;
    app.fullscreen = true;
    app.manifest.required_capabilities = PocketOSCapabilityVideo;
    return app;
}
