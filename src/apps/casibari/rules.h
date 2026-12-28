//
//  PocketOS Labs - CASIBARI rules
//  The whole game without a screen, sound or clock.
//

#pragma once

// Includes
#include <array>
#include <cstddef>
#include <cstdint>

namespace casibari {

// Contract
//   In:     a level as text, then one Input per tick.
//   Out:    the next state of the field and the events of that tick. The same
//           level and the same inputs always give the same result.
//   Cannot: load() refuses a field that is too large, is not a rectangle or
//           does not have exactly one player, and leaves the game unchanged.

constexpr int MAX_W = 48, MAX_H = 26;
constexpr int BLAST_TICKS = 4, FUSE_TICKS = 16, CHAIN_TICKS = 2;

enum class Kind : uint8_t {
    Empty, Bush, Rock, Gold, Brick, Steel, Exit, Player,
    Crab,       // keeps its left claw on the wall, leaves nothing behind
    Glow,       // keeps right, turns into nine gold when it bursts
    Barrel,     // powder: explodes when it lands or when something lands on it
    Dynamite,   // to pick up
    Bomb,       // placed dynamite with a burning fuse
    GateLeft, GateRight, GateUp, GateDown,
    Blast,
    CompassUp, CompassRight, CompassDown, CompassLeft,  // from now on rocks fall that way
    Boots,      // the hero falls as well; a second pair undoes it
    Key, Door
};

enum class Dir : uint8_t { None, Up, Right, Down, Left };

struct Step { int x, y; };
constexpr Step step_of( Dir d ) {
    return d == Dir::Up ? Step{ 0, -1 } : d == Dir::Right ? Step{ 1, 0 }
        : d == Dir::Down ? Step{ 0, 1 } : d == Dir::Left ? Step{ -1, 0 } : Step{ 0, 0 };
}
constexpr Dir turned( Dir d, int quarter ) { return Dir( ( int( d ) - 1 + quarter + 4 ) % 4 + 1 ); }

struct Cell {
    Kind kind = Kind::Empty;
    Kind next = Kind::Empty;    // Blast only: what remains afterwards
    Dir dir = Dir::None;        // crabs and glows: where they look
    uint8_t timer = 0;          // Blast, Bomb and lit barrels
    bool loose = false;         // about to fall
    bool falling = false;
    // Only for drawing: where it came from and in which tick.
    int8_t from_x = 0, from_y = 0;
    uint8_t ticks = 1, spin = 0;
    uint16_t since = 0;
};

struct Input {
    Dir dir = Dir::None;
    bool bite = false;          // eat the neighbour without walking there
    bool bomb = false;
};

enum Event : uint32_t {
    Munch = 1, Coin = 2, Thud = 4, Push = 8, Boom = 16, Died = 32, Won = 64,
    ExitOpen = 128, PickUp = 256, FuseLit = 512, Hop = 1024, Clink = 2048, Turn = 4096, Weight = 8192, Unlock = 16384
};

enum class Status : uint8_t { Playing, Dead, Won };

class Game {
public:
    bool load( const char* const* rows, int count, int needed );
    void tick( Input input );

    int width() const { return w_; }
    int height() const { return h_; }
    const Cell& at( int x, int y ) const { return cells_[std::size_t( y * MAX_W + x )]; }
    Status status() const { return status_; }
    bool exit_open() const { return gold_ >= needed_; }
    int gold() const { return gold_; }
    int needed() const { return needed_; }
    int dynamite() const { return dynamite_; }
    int keys() const { return keys_; }
    Dir gravity() const { return gravity_; }
    bool heavy() const { return heavy_; }
    int player_x() const { return px_; }
    int player_y() const { return py_; }
    Dir facing() const { return facing_; }
    uint16_t now() const { return now_; }
    uint32_t events() const { return events_; }
    int fuse() const { return fuse_; }
    // False when even all gold still on the field is not enough.
    bool possible() const;
    // Equal for states that differ only in eaten bushes and drawing data.
    uint64_t signature() const;

private:
    Cell& cell( int x, int y ) { return cells_[std::size_t( y * MAX_W + x )]; }
    bool is( int x, int y, Kind kind ) const { return at( x, y ).kind == kind; }
    void move( int x, int y, int tx, int ty, int ticks );
    void explode( int x, int y );
    void act( Input input );
    void drop( int x, int y );
    void walk( int x, int y );
    bool take( int x, int y );
    bool free( int x, int y ) const;
    bool offers( Dir d ) const;
    void update( int x, int y );

    std::array<Cell, std::size_t( MAX_W * MAX_H )> cells_{};
    std::array<uint16_t, std::size_t( MAX_W * MAX_H )> done_{};
    int w_ = 0, h_ = 0, px_ = 0, py_ = 0;
    int gold_ = 0, needed_ = 0, dynamite_ = 0, fuse_ = 0, keys_ = 0;
    int lean_ = 0, busy_ = 0;
    Dir facing_ = Dir::Right, lean_dir_ = Dir::None, gravity_ = Dir::Down;
    bool heavy_ = false;
    Status status_ = Status::Playing;
    uint16_t now_ = 0;
    uint32_t events_ = 0;
};

// The letters of a level; anything else is refused.
bool kind_of( char letter, Kind& kind, Dir& dir );

} // namespace casibari
