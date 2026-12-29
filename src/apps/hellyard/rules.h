//
//  PocketOS Labs - HELLYARD - the rules of the fight
//
//  doc/HELLYARD-CONTRACT.md, rules R and W. Whole numbers only: two devices that
//  get the same hands play the same fight, bit for bit.
//

#pragma once

// Includes
#include <array>
#include <cstdint>

namespace hellyard {

constexpr int STEPS_PER_SECOND = 60;
constexpr int BODY = 400, TALL = 1800, EYES = 1600; // Half the width, the height, and where the shots begin.
constexpr int APART = 700; // Closer than this the two push each other away.
constexpr int WALK = 130, CLIMB = 450;
constexpr int FULL = 100, POINTS_TO_WIN = 10;
constexpr int OUT_STEPS = 120, SAFE_STEPS = 60, SUPPLY_STEPS = 900, BARREL_STEPS = 1200;
constexpr int BLAST = 4500, BLAST_POWER = 110, FUSE = 90, BARREL_HEALTH = 20;
constexpr int BARREL_WIDE = 320, BARREL_TALL = 1000;

struct Spot { int32_t x = 0, y = 0, z = 0; };

// -- The arena.

// What it is made of: only for the picture. The second row is for the other fields.
enum class Look : uint8_t { Floor, Wall, Deck, Stair, Red, Blue, Yellow, Green, Crate, Block, Machine, Pillar, Rail,
    Stone, Brick, Hull, Keel, Cabin, Plaster, Tile, Sign, RedHouse, BlueHouse, YellowHouse, GreenHouse, LOOKS };
struct Solid { Spot low, high; Look look; };

enum class Supply : uint8_t { Health, Armour, Bullets, Rockets, Bolts, Dynamite };
struct Store { Spot at; Supply kind; };
struct Start { Spot at; uint16_t yaw; };
struct Pad { Spot at; int32_t up; }; // Square, 1600 wide.

constexpr int MOST_BARRELS = 24, MOST_STORES = 16, STARTS = 4;
struct Arena {
    const Solid* solids; int solid_count;
    const Spot* barrels; int barrel_count;
    const Store* stores; int store_count;
    const Pad* pads; int pad_count;
    Start starts[STARTS];
    int32_t edge = 0; // Nobody goes further than this from the middle, however high he flies. 0 is no edge.
    int field = 0; // Which one it is, for the picture.
};

// -- Hands.

enum Button : uint8_t { Fire = 1, Jump = 2, Throw = 4, Again = 8 };
enum Weapon : uint8_t { Hailstorm, Rattler, Rocket, Bolt, WEAPONS };

struct Hands {
    int8_t side = 0, ahead = 0; // To the right and forward, seen from where he looks.
    uint16_t yaw = 0; // 0 looks along z, a quarter turn along x.
    int16_t pitch = 0; // Up is positive, at most a quarter turn.
    uint8_t buttons = 0, weapon = Hailstorm;
    bool operator==( const Hands& o ) const {
        return side == o.side && ahead == o.ahead && yaw == o.yaw && pitch == o.pitch && buttons == o.buttons && weapon == o.weapon;
    }
    bool operator!=( const Hands& o ) const { return !( *this == o ); }
};

// -- What happened in the last step, for picture and sound.

enum class What : uint8_t { Shot, Trail, Impact, Blast, Threw, Hurt, Out, Back, Took, Jumped, Landed, Padded, Empty, Won, Started };
struct Event {
    What what;
    uint8_t who = 0, kind = 0; // The fighter; the weapon, supply or size.
    int16_t much = 0;
    Spot at, to;
};
constexpr int MOST_EVENTS = 64;

// -- The state of a fight. Copying it is enough to go back in time.

struct Fighter {
    Spot at, speed;
    uint16_t yaw = 0;
    int16_t pitch = 0;
    int16_t health = FULL, armour = 0;
    int16_t ammo[WEAPONS]{ 0, 100, 5, 3 };
    int16_t dynamite = 2;
    int16_t wait = 0, throw_wait = 0; // Steps before the next shot.
    int16_t out = 0, safe = 0;
    int16_t points = 0;
    uint8_t weapon = Hailstorm, held = 0;
    bool ground = true, again = false;
};

enum class Flies : uint8_t { Nothing, Rocket, Stick };
struct Flying {
    Flies kind = Flies::Nothing;
    uint8_t owner = 0;
    int16_t left = 0;
    Spot at, speed;
};

struct Barrel {
    int16_t health = BARREL_HEALTH, fuse = 0, gone = 0;
    uint8_t by = 0;
};

struct Fight {
    uint32_t steps = 0, chance = 1;
    int8_t winner = -1;
    uint8_t rounds = 0;
    std::array<Fighter, 2> fighters;
    std::array<Flying, 24> flying;
    std::array<Barrel, MOST_BARRELS> barrels;
    std::array<int16_t, MOST_STORES> stores{};

    std::array<Event, MOST_EVENTS> events;
    int event_count = 0;

    void start( const Arena& arena, uint32_t seed );
    void step( const Arena& arena, const Hands ( &hands )[2] );
    uint32_t sum() const; // Of everything but the events.

private:
    void walk( const Arena& arena, int who, const Hands& hands );
    void part_them( const Arena& arena );
    void shoot( const Arena& arena, int who, const Hands& hands );
    void bullet( const Arena& arena, int who, uint8_t weapon, Spot from, Spot to, int harm, bool through );
    void fly( const Arena& arena );
    void blast( const Arena& arena, Spot at, int by, int size );
    void harm( int who, int by, int much );
    void settle( const Arena& arena );
    void come_back( const Arena& arena, int who );
    void clean( const Arena& arena );
    bool push( const Arena& arena, Fighter& f, int axis, int32_t way );
    bool blocked( const Arena& arena, const Spot& at ) const;
    void tell( const Event& event );
    int roll( int most ); // -most to most.

    // Only inside one step.
    int hurt_[2]{};
    uint8_t hurt_by_[2]{};
};

// -- Sums that others use too.

int32_t sine( uint16_t angle ); // Times 16384.
inline int32_t cosine( uint16_t angle ) { return sine( uint16_t( angle + 16384 ) ); }
Spot toward( uint16_t yaw, int16_t pitch, int32_t far );
uint16_t angle_to( int32_t x, int32_t z ); // The yaw that looks along (x, z).
int32_t root( int64_t n );
int32_t distance( Spot a, Spot b );
constexpr int32_t CLEAR = 65537;
// How far from a to b (65536 is b) the first solid thing is, or CLEAR.
int32_t first_solid( const Arena& arena, Spot a, Spot b );
int32_t meets( Spot a, Spot b, Spot low, Spot high );
inline Spot along( Spot a, Spot b, int32_t t ) {
    return { a.x + int32_t( int64_t( b.x - a.x ) * t / 65536 ), a.y + int32_t( int64_t( b.y - a.y ) * t / 65536 ), a.z + int32_t( int64_t( b.z - a.z ) * t / 65536 ) };
}

constexpr int16_t MOST_AMMO[WEAPONS]{ 0, 200, 20, 10 };
constexpr int16_t MOST_DYNAMITE = 5;
constexpr int16_t WAITS[WEAPONS]{ 52, 4, 48, 90 };

} // namespace hellyard
