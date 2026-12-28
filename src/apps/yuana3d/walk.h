//
//  PocketOS Labs - YUANA 3D - the rules of the free levels
//
//  Rules W1..W9 of doc/YUANA3D-CONTRACT.md. Whole millimetres and steps only.
//  x goes to the right, y up and z to the far side.
//

#pragma once

// Includes
#include "game.h"
#include "levels.h"
#include <cstdint>
#include <vector>

namespace yuana3d {

constexpr int WALK_SPEED = 120, SLIDE_SPEED = 300;
constexpr int HER_RADIUS = 300, STEP_UP = 550, LEDGE = 100;
constexpr int ROPE = 4200, ROPE_END = 3400, HAND = 1400, GRAB = 1200, WIDEST_SWING = 3300;
constexpr int PATROL = 1500, DOOR = 2300;

// What the hands do: a direction in the world, up to 100 long, and a press.
struct Hold { int x = 0, z = 0; bool jump = false; };

// Besides the events of the run.
enum WalkEvent : uint32_t { Splashed = 512, SlideOn = 1024, SlideOff = 2048, Grabbed = 4096, LetGo = 8192, NewParasol = 16384, DoorOpen = 32768, Ready = 65536 };

struct Point { int x = 0, y = 0, z = 0; };

struct Item {
    char kind = 0; // A letter of levels.h; 0 when it is gone.
    Point at;
    int home = 0; // A crab walks around it.
};

// Whole square root, rounded down.
int root( int64_t value );

class Walk {
public:
    bool load( const Level& level );
    void step( const Hold& hold );

    Point at, start;
    int vx = 0, vz = 0, rise = 0;
    int face_x = 0, face_z = 100; // Where she looks.
    bool ground = true;
    int slide = -1, side = 0, hop = 0, hop_rise = 0, speed = 0; // Millimetres along the slide, or -1.
    int liana = -1; // The item she hangs on.
    int swing_x = 0, swing_z = 0;
    int safe = 0, coyote = 0, early = 0, wait = 0;

    int hearts = MAX_HEARTS, mangoes = 0;
    bool over = false, ready = false;
    uint32_t steps = 0, events = 0;
    std::vector<Item> items;

    const Level* level = nullptr;
    // Height of the ground in millimetres; water lies lower.
    int height( int column, int row ) const;
    int floor_at( int x, int z ) const;
    bool open() const { return mangoes >= level->needed; }
    bool in_air() const { return !ground && slide < 0 && liana < 0; }

    // The slide: its length, and the place `along` it, `side` from its middle.
    int slide_length() const { return slide_ends_.empty() ? 0 : slide_ends_.back(); }
    Point slide_at( int along, int side, int* way_x = nullptr, int* way_z = nullptr, int* down = nullptr ) const;

private:
    void walk( const Hold& hold, bool jump );
    void ride( const Hold& hold, bool jump );
    void swing( const Hold& hold, bool jump );
    void meet();
    void hurt( bool back );
    bool blocked( int x, int z ) const;

    std::vector<Point> slide_points_;
    std::vector<int> slide_ends_; // Length up to the end of each piece.
};

} // namespace yuana3d
