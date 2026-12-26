//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - screen for a board
//
//     +---------------------------+---------+-----+
//     | Back  title               | Undo   Save   |
//     | hint           [ 0.5 mm ] | Layers  |Track|  the line of help is there
//     |                           | F.Cu  o |Front|  while drawing; the panel is
//     |          board            | B.Cu  o | Lay.|  beside a wide screen and
//     |                           |---------|Check|  over the foot of a tall one
//     |                           | U1      | ... |
//     | card with the choice      | ...     | Done|
//     +---------------------------+---------+-----+
//
//  A track goes from copper to copper of the same net: tap where it starts, tap
//  corners on empty places when it needs them, and tap where it ends. Via takes it
//  to the other side. Auto draws all connections that are open, while you watch.
//

#pragma once

// Includes
#include "auto_route.h"
#include "board_view.h"
#include "make_board.h"
#include "widgets.h"

#include <functional>
#include <chrono>
#include <memory>
#include <optional>
#include <set>
#include <string>

namespace pocketos::koper {

class BoardScreen {
public:
    // What the app has to do after a touch.
    enum class Wish : uint8_t { None, Open, Back, Save, Size };

    // Null, or a readable reason why this is no board.
    // (file) is its name in the project, (draw) begins with the tools for drawing.
    const char* open( std::string content, std::string file, std::string title, const Rules& rules, bool draw );
    const std::string& file() const { return file_; }

    // The schematic of this board. offer_update() tells at once when they differ,
    // otherwise Check does.
    void compare_with( Netlist netlist ) { netlist_ = std::move( netlist ); }
    void offer_update();

    void tell( Notice notice ) { notice_ = std::move( notice ); }

    void draw( PocketOSAppContext& c, const Changes& changes );
    // Goes on with work that takes longer than a touch. Once for each picture.
    void work( Project& project );
    Wish event( PocketOSAppContext& c, const PocketOSEvent& e, Project& project, const Changes& changes );

    // After Wish::Size: what the text field starts with, and what came out of it.
    std::string size_text() const;
    void resize( Project& project, const std::string& text );

    // True when a key had a meaning here; the last event.
    bool used() const { return used_; }

    std::string situation() const;
    const Board* preview() const { return ( desk_ && !auto_ && !later_ && !listing_ ) ? &board() : nullptr; }
    void zoom( float factor, float x, float y ) { held_ = NO_OWNER, picture_.view.zoom( factor, x, y ); }
    void pan( float dx, float dy ) { picture_.view.pan( dx, dy ); }

private:
    enum class Action : uint8_t { Open, Minus, Fit, Plus, Layers, Flip, Check, Draw, Track, Side, Done };
    static const Action VIEW_ACTIONS[], DRAW_ACTIONS[];
    static constexpr int TOTAL = 8; // Buttons, in both.

    // The buttons on the card.
    enum class CardAction : uint8_t { Turn, Delete, Size, Update, Later };

    struct Row {
        std::string name;
        std::string value;
        bool whole = false; // Over the whole width of the panel.
    };

    Canvas area( PocketOSAppContext& c ) const;  // Of the picture.
    Canvas panel( PocketOSAppContext& c ) const; // Empty when it is closed.
    Canvas list( PocketOSAppContext& c ) const;  // The layers on the panel.
    Button chip( PocketOSAppContext& c ) const;  // Beside the line of help.
    std::string chip_word() const;               // The width of a new track, Auto or Stop; or empty.
    int foot( PocketOSAppContext& c ) const { return offer_ ? CARD + ( wide( c ) ? 0 : CARD_BUTTONS ) : drawing_ ? CARD : 0; } // Kept free for a card.
    std::vector<Row> properties() const;
    std::vector<Row> lines( PocketOSAppContext& c ) const;
    std::string size() const;
    std::string hint() const;
    bool incomplete() const;
    const Board& board() const { return desk_->board(); }
    bool has_choice() const { return choice_.part != NO_OWNER || choice_.net != NO_NET || track_ >= 0 || via_ >= 0; }
    bool carded( PocketOSAppContext& c ) const;  // The choice has a card.
    const Action* actions() const { return drawing_ ? DRAW_ACTIONS : VIEW_ACTIONS; }
    std::vector<CardAction> card_actions( PocketOSAppContext& c ) const;
    static int card_width( size_t buttons ) { return buttons > 1 ? 150 : 170; }
    const char* layer_word() const;              // Front or Back, of the new track.
    const char* side_word() const;               // On the button: that side, or what it does during a track.
    int other_side() const;
    float drawn_width() const;                   // Of what Auto draws.
    bool heavy() const { return board().pads.size() + board().tracks.size() > 2500; } // A change takes a moment.

    void draw_panel( PocketOSAppContext& c );
    void draw_card( PocketOSAppContext& c );
    void draw_work( PocketOSAppContext& c );     // What drawing adds to the picture.
    void draw_faults( PocketOSAppContext& c );
    void press( PocketOSAppContext& c, Action action, Project& project );
    void press_card( CardAction action, Project& project );
    void tap( Point p );
    void tap_track( Point p, Project& project );
    void press_side( Project& project );
    void scroll( PocketOSAppContext& c, float by );
    void let_loose();
    void choose_width();
    void start_drawing();
    void start_all( bool only_open = false );    // Otherwise also what Auto drew before.
    void try_all( int variant );
    void finish_all( Project& project );
    void finish_again( Project& project );       // The same when it drew before.
    void go_on( const std::string& net, Point at, uint64_t layers );

    // After a change, also one by Undo. (error) is why there was none.
    bool changed( const char* title, const BoardEdit& edit, const std::string& error );
    void renew( DeskPointer desk );
    void step_back( Project& project, bool again );

    // Checking.
    struct Found {
        std::string title, detail;
        const char* kind = "";
        Point at;
        bool update = false; // The line about the schematic.
        bool wire = false;   // A connection that is missing, up to (to).
        Point to{};
    };
    void check();
    void show_fault( int index );
    Follow difference() const { return netlist_ && netlist_->problem.empty() ? follow_schematic( *desk_, *netlist_ ) : Follow(); }
    static std::string in_words( const Follow& follow );

    float new_width( int net ) const;
    float grid() const { return picture_.view.scale() > 40 ? 0.1f : 0.5f; }
    Point on_grid( Point p ) const;
    Point dragged( const PocketOSEvent& e ) const;

    DeskPointer desk_;
    std::string file_;
    std::string title_;
    std::optional<Netlist> netlist_;
    BoardView picture_;
    std::vector<int> listed_; // The layers that have something on them.
    Spotlight choice_;
    int layers_open_ = -1;    // -1 until the first picture knows the screen.
    float scrolled_ = 0;
    int card_height_ = 0;
    bool information_ = false;
    bool fresh_ = true;       // The board still has to be fitted.
    bool used_ = false;
    enum class Drag : uint8_t { None, Picture, List } drag_ = Drag::None;
    int pressed_ = -1;
    uint32_t pressed_at_ = 0;
    Notice notice_;
    std::optional<Follow> offer_;

    // Drawing.
    bool drawing_ = false;
    bool tracking_ = false;   // The tool for tracks, otherwise the hand.
    int layer_ = 0;           // Of the next track.
    float width_ = 0;         // That the user chose, or zero.
    bool started_ = false;    // The track has its first end.
    Grip start_;
    std::unique_ptr<AutoRoute> auto_; // While it is busy.
    bool auto_stop_ = false;
    bool unfinished_ = false;   // Auto had no time for all, so it goes on where it was.
    struct Drawing {
        std::vector<NewTrack> tracks;
        std::vector<NewVia> vias;
    };
    DeskPointer kept_;          // The board as it is, while Auto looks for another drawing.
    size_t kept_open_ = 0;      // How many connections are open on it.
    int variant_ = 0, tries_ = 0;
    bool searched_ = false;     // There was no other drawing, so now it tries only what is open.
    std::set<std::string> drawings_; // What Auto showed already.
    std::string last_;          // What it showed last, on a board that did not change since.
    std::optional<Drawing> earlier_; // One of those, for when there is nothing new.
    std::chrono::steady_clock::time_point auto_from_, auto_seen_; // When it began, and the last picture.
    std::function<void( Project& )> later_; // A change that waits until the screen says so.
    int later_in_ = 0;          // Pictures.
    bool whole_ = false;        // Show the whole board, also when someone came closer.
    bool refit_ = false;        // The picture has another size.
    std::vector<Airwire> open_; // Connections that still have to be made.
    int track_ = -1, via_ = -1; // The chosen one.
    int held_ = NO_OWNER;     // The part under the finger.
    int touch_x_ = 0, touch_y_ = 0;
    Point shift_;

    // What Check found.
    std::vector<Found> found_;
    std::string summary_;
    bool listing_ = false;
    bool clean_ = false;      // Nothing was found, and the card says so.
    int finding_ = -1;
    PocketOSListViewState fault_list_;
    PocketOSListViewLayout fault_layout_;
};

} // namespace pocketos::koper
