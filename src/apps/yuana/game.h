//
//  #   # #   #  ###  #   #  ###
//   # #  #   # #   # ##  # #   #
//    #   #   # ##### # # # #####
//    #   #   # #   # #  ## #   #
//    #    ###  #   # #   # #   #
//
//  PocketOS Labs - YUANA - rules of the game
//
//  Rules G1..G9 of doc/YUANA-CONTRACT.md. This file knows no screen, no clock
//  and no PocketOS. A Game is plain data: copy it and you have a second game.
//

#pragma once

// Includes
#include <array>
#include <cstddef>
#include <cstdint>

namespace yuana {

constexpr int TILE = 48; // Units per tile.
constexpr int ONE = 256; // Fine steps per unit; positions are whole fine steps.
constexpr int ROWS = 14;
constexpr int MAX_COLUMNS = 256;
constexpr int MAX_THINGS = 96;
constexpr int MAX_LOOSE = 24;
constexpr int MAX_FLOWERS = 32;
constexpr int MAX_HEARTS = 3;
constexpr int MANGOES_PER_HEART = 25;
constexpr int STEPS_PER_SECOND = 60;

// The size of Yuana, from the left upper corner.
constexpr int BODY_W = 28;
constexpr int BODY_H = 44;

enum class Theme : uint8_t { Beach, Cunucu, Cave, Coast };

// A level is made of parts that stand side by side. The last text of a part is
// the row of the ground; '#' in it goes down to the bottom of the level.
//
//   #  ground             B  block of coral stone   =  plank, open from below
//   -  loose plank        U  parasol that throws    ^  sharp thing
//   |  wind out of a blowhole
//   o  mango              h  hibiscus flower        F  flag
//   @  start              G  goal
//   c  crab   s  snake    p  pelican   b  bat
//   >  plank that goes to the side     v  plank that goes up and down
//   t d k r n             only to look at: palm, divi-divi, cactus, rock, hut
struct Part {
    const char* const* rows;
    int count;
};

struct Level {
    const char* name;
    Theme theme;
    const Part* parts;
    int part_count;
};

struct Buttons {
    bool left = false;
    bool right = false;
    bool jump = false;
};

enum class Kind : uint8_t { Crab, Snake, Pelican, Bat, SidePlank, LiftPlank };
enum class State : uint8_t { Playing, Won, Lost };

// What happened in the last step, for sounds and stars.
enum Event : uint32_t {
    Jumped = 1,
    Landed = 2,
    TookMango = 4,
    TookFlower = 8,
    GotHeart = 16,
    Stomped = 32,
    Hurt = 64,
    Fell = 128,
    Bounced = 256,
    Flagged = 512,
    WonLevel = 1024,
    LostLevel = 2048,
    Crumbled = 4096
};

struct Thing {
    int32_t x, y; // Left upper corner in fine steps.
    int32_t from_x, from_y;
    int16_t w, h; // In units.
    int16_t phase;
    int8_t way; // -1 looks to the left, 1 to the right.
    Kind kind;
    bool alive;
};

struct Loose {
    int16_t column, row;
    int16_t steps; // 0 is still; counts up after the first touch.
};

class Game {
public:
    // Reads a level. False when it is not a good level; then nothing changes.
    bool start( const Level& level );

    // One sixtieth of a second.
    void step( Buttons buttons );

    // The sign at a place. Outside the level: solid at the sides, open above and below.
    char at( int column, int row ) const;
    bool solid( int column, int row ) const;

    // A loose plank that has fallen is away for a while.
    int loose_steps( int column, int row ) const;

    // Position in fine steps, speed in fine steps per step.
    int32_t x = 0, y = 0, vx = 0, vy = 0;
    bool looks_left = false;
    bool on_ground = false;
    int hearts = MAX_HEARTS;
    int safe_steps = 0;
    int mangoes = 0;
    unsigned flowers = 0; // One bit per flower, from left to right.
    State state = State::Playing;
    uint32_t events = 0;
    uint32_t steps = 0;
    int32_t flag_x = 0, flag_y = 0;

    int columns = 0;
    int thing_count = 0;
    std::array<Thing, MAX_THINGS> things{};

private:
    bool blocked( int32_t left, int32_t top ) const;
    void hurt();
    void move_things();
    void meet_things( int32_t old_bottom );
    void take_signs();

    std::array<std::array<char, MAX_COLUMNS>, ROWS> map_{};
    std::array<Loose, MAX_LOOSE> loose_{};
    int loose_count_ = 0;
    int edge_steps_ = 0; // Steps since the ground was left.
    int early_steps_ = 0; // Steps since jump was pressed.
    int carried_by_ = -1;
    bool jump_held_ = false;
    bool own_jump_ = false; // A jump that a short press may cut off.
};

} // namespace yuana
