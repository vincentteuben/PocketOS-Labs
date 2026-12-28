//
//  PocketOS Labs - YUANA 3D - the rules
//
//  Rules R1..R10 and T1..T5 of doc/YUANA3D-CONTRACT.md. Whole millimetres and
//  steps only: no clock, no floating point, no drawing.
//

#pragma once

// Includes
#include <array>
#include <cstdint>

namespace yuana3d {

constexpr int STEPS_PER_SECOND = 60;
constexpr int LANE = 1800, LANE_STEPS = 10;
constexpr int MAX_HEARTS = 3, MANGOES_FOR_HEART = 25, SAFE_STEPS = 90;
constexpr int DUCK_STEPS = 36, EARLY_JUMP = 8;
constexpr int JUMP_SPEED = 168, GRAVITY = 8, BOUNCE_SPEED = 128, DIVE_SPEED = -200;
constexpr int FIRST_SPEED = 150, LAST_SPEED = 290; // Millimetres in one step.
constexpr int STANDING = 1400, DUCKING = 600; // How tall she is.
constexpr int LEAST_GAP = 64; // Steps between two rows.
constexpr int FINISH = 1500000; // The lighthouse.
constexpr int SIGHT = 120000, NEAREST_NEW = 100000;
constexpr int MOST_THINGS = 192;

enum class Kind : uint8_t { None, Mango, Crab, Rock, Log, Net };

struct Thing {
    Kind kind = Kind::None;
    int8_t lane = 0; // -1, 0 or 1. A log and a net lie over all three.
    int16_t high = 0; // Middle of a mango.
    int32_t at = 0; // Along the track.
};

// Only true in the step where the press begins.
struct Press {
    bool left = false, right = false, jump = false, duck = false;
};

// What happened in the last step.
enum Event : uint32_t {
    Jumped = 1, Landed = 2, Ducked = 4, Steered = 8, TookMango = 16, GotHeart = 32, Stomped = 64, Hurt = 128, Over = 256, Finished = 1 << 17
};

int speed_at( int way );

class Game {
public:
    void start( uint32_t seed );
    void step( const Press& press );

    // Where she is.
    int32_t way = 0;
    int x = 0, lane = 0;
    int y = 0, rise = 0;
    int duck = 0; // Steps left.
    int early = 0;
    int safe = 0;

    int hearts = MAX_HEARTS, mangoes = 0, crabs = 0;
    bool over = false;
    uint32_t steps = 0, events = 0;

    std::array<Thing, MOST_THINGS> things{};
    int rows = 0; // Made so far.
    int32_t last_row = 0;

    bool in_air() const { return y > 0 || rise > 0; }
    int metres() const { return way / 1000; }

private:
    void make_row();
    void add( Kind kind, int lane, int32_t at, int high = 0 );
    int chance( int count );
    void meet( Thing& thing );

    uint32_t random_ = 1;
};

} // namespace yuana3d
