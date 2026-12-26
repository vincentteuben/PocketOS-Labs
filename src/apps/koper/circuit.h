//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - lines that find their way
//
//  The lines, pins and labels of one sheet as a network. It leads a new line
//  around the parts, and takes the lines along when a part moves. It knows
//  nothing about files or screens.
//
//     Schematic -> Circuit -> connect(), follow(), remove() -> project.cpp
//                     |                                        writes what
//                     +-> nets(): proof that nothing came loose     changed
//

#pragma once

// Includes
#include "schematic.h"

#include <set>
#include <string>
#include <vector>

namespace pocketos::koper {

// A place in steps of 0.0001 mm, the smallest that KiCad knows. Whole numbers
// make "exactly on the pin" a plain comparison.
struct Knot {
    int x = 0;
    int y = 0;

    bool operator==( Knot o ) const { return x == o.x && y == o.y; }
    bool operator!=( Knot o ) const { return !( *this == o ); }
    bool operator<( Knot o ) const { return y != o.y ? y < o.y : x < o.x; }
};

constexpr int GRID = 12700; // 1.27 mm, the usual KiCad grid.

Knot knot( Point p );
Point point( Knot k );
Knot on_grid( Point p );

// As KiCad writes it: 86.36, not 86.3600.
std::string millimetres( int units );

class Circuit {
public:
    static constexpr size_t FRESH = size_t( -1 ); // Not in the file yet.

    struct Line {
        Knot a, b;
        bool bus = false;
        bool plain = true;
        size_t source = FRESH;
        bool gone = false;
        bool changed = false;
    };

    struct Joint {
        Knot at;
        size_t source = FRESH;
        bool gone = false;
    };

    enum class Kind : uint8_t { Pin, SheetPin, BusEntry, Label, Flag, NoConnect };

    // Something that a line can end at.
    struct Terminal {
        Kind kind = Kind::Pin;
        Knot at;
        Knot in; // From the end into the part, one step long. Zero when any way is fine.
        int symbol = NO_OWNER;
        float length = 0;
        size_t source = 0;
        bool moved = false;
    };

    explicit Circuit( const Schematic& sheet );

    std::vector<Line> lines;
    std::vector<Joint> joints;
    std::vector<Terminal> terminals;

    // Each function returns an empty text, or a readable reason.

    // Leads a new line around the parts. When a pin has a line already, the new
    // one may join that line where it reads best.
    std::string connect( Knot from, Knot to );

    // Part (symbol) already stands at its new place. Its pins were at (old) and
    // its body in (before); the lines follow. A part without any line that
    // lands on one with both pins comes to stand in that line.
    std::string follow( int symbol, const std::vector<Knot>& old, const Box& before );

    // Takes away a whole line: all its pieces up to a pin, a branch or a label.
    void remove( int line );
    std::vector<int> run( int line ) const;

    // After a part has gone.
    void tidy( const std::set<Knot>& places );

    // The line below a place, or -1. (at) becomes the nearest point on it.
    int line_at( Point p, float reach, Knot& at ) const;

    // Something would connect to a line or a pin at this place. The pins of the
    // parts in (group) do not count.
    bool lands( Knot at, const std::vector<int>& group ) const;

    // A name halfway a line, where another line or a pin is too. KiCad gives it to
    // one of them, and which one can change with the next action.
    bool unclear( Knot at ) const;

    static bool on_line( const Line& line, Knot at );

    // For each terminal the number of its net, by the rules of KiCad: things
    // connect at the ends of a line, only a name connects halfway, and only an
    // entry connects to a bus. A sign for "not connected" has -1.
    // (of_lines) receives the same for each line. KiCad 10 also connects at a dot
    // halfway a line, and at a name where lines cross; KiCad 7 does not. The rules
    // for drawing are those of KiCad 7, and drawing refuses where the two differ.
    enum class Reading : uint8_t { KiCad7, KiCad10 };
    std::vector<int> nets( Reading reading = Reading::KiCad7, std::vector<int>* of_lines = nullptr ) const;

    // Whether those two differ here: a dot or a name (at) halfway lines that go on.
    bool differs( Knot at, bool dot ) const;

    // How many nets of (before) came apart, and how many joined.
    static void compare( const std::vector<int>& before, const std::vector<int>& after, int& broken, int& joined );

    bool cut = false; // follow() opened a line for the part.

private:
    // An end of a new line. (way) is the direction of travel there, or -1.
    struct Goal {
        Knot at;
        int way = -1;
        std::vector<int> net; // Lines where this end may join as well.
    };

    struct Solid {
        Box body, box;
        int symbol = NO_OWNER;
        bool power = false;
    };

    bool route( const Goal& from, const Goal& to, float room, bool strict, std::vector<Knot>& path ) const;
    bool lead( const Goal& from, const Goal& to, std::vector<Knot>& path ) const;
    bool legal( const std::vector<Knot>& path, const Goal& from, const Goal& to ) const;
    void add( const std::vector<Knot>& path, const std::vector<int>& reuse, std::set<Knot>& touched );
    void split( int line, Knot at );
    bool through( const Line& line, const Box& body ) const;

    int ends_at( Knot k ) const;
    int joint_at( Knot k ) const;
    std::vector<int> net_at( Knot k ) const;
    bool terminal_at( Knot k ) const;
    int leave( const Terminal& pin ) const;

    std::vector<Solid> solids_;
    std::vector<Box> sheets_;
    std::vector<Box> texts_;
    Box page_;
};

} // namespace pocketos::koper
