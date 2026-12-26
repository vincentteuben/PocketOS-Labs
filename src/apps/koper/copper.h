//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - copper of a board
//
//  Knows how far everything on a board is from everything else, and what is
//  connected. Checks the distances, and says whether something new has room.
//
//     Board + Rules -> Copper -> check()      faults, and what is still open
//                             -> blocked()    may this new track be here?
//

#pragma once

// Includes
#include "board.h"
#include "rules.h"

#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace pocketos::koper {

enum class BoardRule : uint8_t {
    Short,        // Copper of two nets touches.
    Near,         // Copper of two nets is too close.
    HoleNear,     // A hole is too close to copper of another net.
    HolesNear,    // Two holes are too close.
    EdgeNear,     // Copper is too close to the edge.
    Thin,         // A track is too thin.
    ViaSmall,
    RingThin,     // Too little copper around a hole.
    HoleSmall,
    PartsOverlap,
    NoEdge,       // The board has no closed edge.
    Open,         // A connection is missing.
    LooseEnd,     // A track that ends on nothing.
    OldArea       // A copper area was filled before something else changed.
};

const char* describe( BoardRule rule );

struct BoardFault {
    BoardRule rule;
    bool error = true; // Otherwise a warning.
    Point at;
    std::string detail;
    size_t one = 0, other = 0; // What it is about, as places in the file.
    Point to{};                // The other end of a connection that is missing.
};

// A connection that still has to be made.
struct Airwire {
    Point a, b;
    int net = NO_NET;
    size_t one = 0, other = 0;
};

class Copper {
public:
    Copper( const Board& board, const Rules& rules );

    enum class Kind : uint8_t { Pad, Track, Via, Figure, Area, Hole, Edge };

    struct Item {
        Kind kind = Kind::Figure;
        int index = -1;       // In the list of the board that belongs to its kind.
        int net = NO_NET;
        int part = NO_OWNER;
        uint64_t layers = 0;  // One bit for each copper layer.
        float clearance = 0;  // What it needs around it.
        bool own_clearance = false; // Given to this pad alone.
        size_t source = 0;
        Point at;
    };

    // A thick line; an area has one for each side, without any width.
    struct Piece {
        Point a, b;
        float radius = 0;
        int item = 0;
        uint64_t layers = 0;
    };

    std::vector<Item> items;
    std::vector<Piece> pieces;
    std::vector<NetClass> classes; // Of each net of the board.

    struct Result {
        std::vector<BoardFault> faults; // Errors first.
        int errors = 0;
        int warnings = 0;
        int left_out = 0;
        bool complete = true;           // Everything was looked at.
    };
    Result check() const;

    // What is not connected yet, the shortest way for each.
    std::vector<Airwire> airwires() const;

    // Something new: thick lines with a net, or a hole when (drill) is set.
    struct Fresh {
        Piece piece;
        int net = NO_NET;
        float drill = 0;
        float clearance = -1; // Below zero: that of its net.
    };
    // Why it cannot be there, or empty. Things in (ignored), by their place in
    // the file, are about to go. Filled areas make room by themselves.
    std::string blocked( const Fresh& fresh, const std::set<size_t>& ignored = {} ) const;

    // The item that is most in the way, or -1. Only looks for sides, so for a
    // path that began in a free place.
    int obstacle( const Fresh& fresh, const std::set<size_t>& ignored = {} ) const;

    // Puts a new track down, for what comes after it. Only for obstacle() and blocked().
    void lay( const Fresh& fresh );

    // Everything within (reach) of a line.
    void around( const Piece& piece, float reach, const std::function<void( int )>& found ) const;

    float between( const Item& a, const Item& b ) const;

    const Board& board() const { return board_; }
    uint64_t bit( int layer ) const;    // Of a layer in Board::layers; zero when it is no copper.
    uint64_t all_layers() const { return all_; }
    std::string name( int item ) const; // In words, such as "pad 2 of R3".

    // The number of its group for each item; what has the same number hangs together.
    const std::vector<int>& groups() const;

    static float distance( const Piece& a, const Piece& b, Point* where = nullptr );

private:
    struct Contact {
        int one, other;
        float distance;
        Point at;
        bool joined;
    };

    void put( const Piece& piece );
    void find_contacts() const;
    std::vector<int> partners_; // The other net of a pair, of each net.
    bool excused( const Item& a, const Item& b ) const;
    void courtyards( const std::function<void( BoardFault )>& add ) const;

    const Board& board_;
    const Rules& rules_;
    std::vector<int> bits_; // Of each layer of the board, -1 for no copper.
    uint64_t all_ = 0;
    float widest_ = 0; // The most that any item asks for.
    struct Area {
        int item;
        const Fill* fill;
    };
    std::vector<Area> areas_;

    // Squares with the pieces in them.
    Point corner_;
    float square_ = 1;
    int columns_ = 0, rows_ = 0;
    std::vector<std::vector<uint32_t>> squares_;
    mutable std::vector<uint32_t> seen_;
    mutable uint32_t look_ = 0;

    mutable bool known_ = false;
    mutable bool complete_ = true;
    mutable std::vector<Contact> contacts_;
    mutable std::vector<int> groups_;
};

} // namespace pocketos::koper
