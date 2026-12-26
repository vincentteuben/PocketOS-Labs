//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - drawing on a board
//
//  Each action works on the text of the file. The result is read and checked
//  again, and only when it has no fault that was not there before it takes the
//  place of the file.
//
//     Desk -> BoardEdit -> pieces of text -> Desk -> compare the faults -> Project
//

#pragma once

// Includes
#include "copper.h"
#include "project.h"
#include "router.h"

#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace pocketos::koper {

// One board as it is now: its text, what is on it and what is wrong with it.
class Desk {
public:
    // Null, or a readable reason why this is no board.
    const char* open( std::string text, const Rules& rules );

    const Board& board() const { return board_; }
    const Rules& rules() const { return rules_; }
    const std::string& text() const { return text_; }
    const Copper& copper() const;
    const Copper::Result& faults() const;

private:
    std::string text_;
    Board board_;
    Rules rules_;
    mutable std::unique_ptr<Copper> copper_; // Made when something asks for it.
    mutable std::optional<Copper::Result> faults_;
};

using DeskPointer = std::shared_ptr<const Desk>;

// Tracks up to the next pad, via or junction.
struct Run {
    std::vector<int> tracks; // In Board::tracks.
    float length = 0;
};
Run run_of( const Desk& desk, int track );

// What a finger means that wants to connect something.
struct Grip {
    enum class Kind : uint8_t { Nothing, Pad, Via, Track } kind = Kind::Nothing;
    int index = -1;   // In the list of the board.
    int net = NO_NET;
    Point at;         // Where a track begins or ends there.
    uint64_t layers = 0;
};
// Only copper of these layers (bits of Copper), and not farther than (reach).
Grip grip_at( const Desk& desk, Point p, float reach, uint64_t layers );

// Copper that has no place in the file yet.
struct NewTrack {
    Point a, b;
    int layer = 0;    // In Board::layers.
    int net = NO_NET;
    float width = 0;
};
struct NewVia {
    Point at;
    int net = NO_NET;
    float size = 0, drill = 0;
};

class BoardEdit {
public:
    BoardEdit( Project& project, std::string file, DeskPointer desk );

    // Each returns an empty text, or a readable reason; then nothing changed.
    // After a change desk() is the new board.
    std::string move_part( int part, Point by );
    std::string turn_part( int part );                // A quarter to the left.
    std::string draw_track( const Trip& trip, std::vector<Point>& way );
    std::string place_via( int net, Point at );
    // What Auto made. The nets have the numbers of this board, or of (from): the board
    // without_auto(). Then it comes in the place of what Auto drew before.
    std::string draw_all( const std::vector<NewTrack>& tracks, const std::vector<NewVia>& vias, const Desk* from = nullptr );
    std::string remove_run( int track );
    std::string remove_via( int via );
    std::string remove_part( int part );             // Its tracks stay.
    std::string resize( float width, float height );  // Of a plain rectangle; its corner at the left top stays.

    const DeskPointer& desk() const { return desk_; }

    // What the user has to know about the change, or empty.
    const std::string& remark() const { return remark_; }

    // Changes that the schematic asks for. These can bring faults, which the user then sees.
    std::string catch_up( std::vector<Project::Edit> edits, const std::string& undone ) { return commit( std::move( edits ), undone, false ); }

    // The board without what Auto drew on it, or null when there is nothing of that.
    static DeskPointer without_auto( const Desk& desk );

    // The width and height of the edge, when it is a plain rectangle.
    static bool rectangle( const Desk& desk, Box& box );

private:
    struct Lead;
    std::string shift( int part, Point by, bool turn );
    std::string commit( std::vector<Project::Edit> edits, const std::string& undone, bool strict = true );
    std::string net_text( int net ) const;
    std::string segment( Point a, Point b, float width, int layer, int net, bool automatic ) const;
    std::string via( const NewVia& via, bool automatic ) const;
    Project::Edit behind( const std::vector<std::string>& items ) const;
    Project::Edit without( size_t source ) const;
    static void beside( std::vector<Project::Edit>& edits, Project::Edit last );

    Project& project_;
    std::string file_;
    DeskPointer desk_;
    Tree tree_;
    std::string remark_;
};

} // namespace pocketos::koper
