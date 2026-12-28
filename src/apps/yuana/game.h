//
//  #   # #   #  ###  #   #  ###
//   # #  #   # #   # ##  # #   #
//    #   #   # ##### # # # #####
//    #   #   # #   # #  ## #   #
//    #    ###  #   # #   # #   #
//
//  PocketOS Labs - YUANA - rules of the game
//
//  Rules G1..G14 of doc/YUANA-CONTRACT.md. This file knows no screen, no clock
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
constexpr int MAX_COLUMNS = 240; // Of a level without its rooms.
constexpr int MAX_ROOMS = 2;
constexpr int MAX_ROOM_COLUMNS = 48;
constexpr int ALL_COLUMNS = MAX_COLUMNS + MAX_ROOMS * ( MAX_ROOM_COLUMNS + 1 );
constexpr int MAX_THINGS = 96;
constexpr int MAX_LOOSE = 32;
constexpr int MAX_FLOWERS = 32;
constexpr int MAX_HEARTS = 3;
constexpr int MANGOES_PER_HEART = 25;
constexpr int STEPS_PER_SECOND = 60;

// The size of Yuana, from the left upper corner.
constexpr int BODY_W = 28;
constexpr int BODY_H = 44;
constexpr int BIG_H = 60; // Only where there is room; under a low ceiling she ducks.
constexpr int TONGUE = 3 * TILE;

enum class Theme : uint8_t { Beach, Cunucu, Cave, Coast, Night, Sky };
constexpr int THEMES = 6;

// A level is made of parts that stand side by side. The last text of a part is
// the row of the ground; '#' in it goes down to the bottom of the level.
//
//   #  ground             B  block of coral stone   =  plank, open from below
//   -  loose plank        U  parasol that throws    ^  sharp thing
//   |  wind out of a blowhole
//   o  mango              h  hibiscus flower        F  flag
//   @  start              G  goal
//   P  papaya: big        C  cactus fruit: long tongue
//   X  cracked block, breaks for a big Yuana
//   u  burrow to a secret room, and back    q  the same, under a stone
//   g  golden mango, one in each room       K  king crab
//   c  crab   s  snake    p  pelican   b  bat
//   >  plank that goes to the side     v  plank that goes up and down
//   t d k r n             only to look at: palm, divi-divi, cactus, rock, hut
struct Part {
    const char* const* rows;
    int count;
};

// The first burrow of a level, from the left, goes to the first room.
struct Room {
    Theme theme;
    Part part;
};

struct Level {
    const char* name;
    Theme theme;
    const Part* parts;
    int part_count;
    const Room* rooms = nullptr;
    int room_count = 0;
};

struct Buttons {
    bool left = false;
    bool right = false;
    bool jump = false;
    bool down = false;
    bool tongue = false;
};

enum Power : int { Small, Big, LongTongue };

enum class Kind : uint8_t { Crab, Snake, Pelican, Bat, SidePlank, LiftPlank, King };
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
    Crumbled = 4096,
    Grew = 8192, // Also when she got the long tongue.
    Shrunk = 1 << 14,
    Broke = 1 << 15, // A cracked block, at spot_column and spot_row.
    Burrowed = 1 << 16,
    Tongued = 1 << 17, // The tongue goes out.
    Licked = 1 << 18, // It has an animal.
    TookGold = 1 << 19,
    HitKing = 1 << 20,
    KingGone = 1 << 21
};

struct Thing {
    int32_t x, y; // Left upper corner in fine steps.
    int32_t from_x, from_y;
    int16_t w, h; // In units.
    int16_t phase; // For the king: steps that he is dizzy.
    int8_t way; // -1 looks to the left, 1 to the right.
    Kind kind;
    bool alive;
    int8_t lives;
};

struct Loose {
    int16_t column, row;
    int16_t steps; // 0 is still; counts up after the first touch.
};

class Game {
public:
    // Reads a level. False when it is not a good level; then nothing changes.
    // The power comes along from the level before.
    bool start( const Level& level, int with_power = Small );

    // One sixtieth of a second.
    void step( Buttons buttons );

    // The sign at a place, seen from where Yuana is: the level, or a room.
    // Outside of that: solid at the sides, open above and below.
    char at( int column, int row ) const;
    // The same without looking where she is. The rooms lie behind the level.
    char sign( int column, int row ) const;
    bool solid( int column, int row ) const;

    // A loose plank that has fallen is away for a while.
    int loose_steps( int column, int row ) const;

    // From the feet up, in units.
    int height() const;
    // Whether down brings her somewhere.
    bool at_burrow() const;
    // The king crab when he is still there.
    const Thing* king() const;
    // The end of the tongue, from the front of the body; 0 is inside. And its height.
    int32_t tongue_length() const;
    int32_t tongue_y() const;
    bool tongue_left() const { return tongue_left_; }

    // Position in fine steps, speed in fine steps per step.
    int32_t x = 0, y = 0, vx = 0, vy = 0;
    bool looks_left = false;
    bool on_ground = false;
    int hearts = MAX_HEARTS;
    int safe_steps = 0;
    int mangoes = 0;
    unsigned flowers = 0; // One bit per flower, from left to right.
    unsigned gold = 0; // One bit per room.
    int power = Small;
    int room = -1; // -1 is the level itself.
    int spot_column = 0, spot_row = 0;
    State state = State::Playing;
    uint32_t events = 0;
    uint32_t steps = 0;
    int32_t flag_x = 0, flag_y = 0;

    int columns = 0; // Of the level itself.
    int all_columns = 0; // With the rooms.
    int room_count = 0;
    struct Area {
        int16_t first, last; // Columns.
        Theme theme;
        int16_t in_column, in_row, out_column, out_row; // Its burrows: in the level, and in the room.
    };
    std::array<Area, MAX_ROOMS> rooms{};
    int thing_count = 0;
    std::array<Thing, MAX_THINGS> things{};

private:
    bool blocked( int32_t left, int32_t top ) const;
    void hurt();
    void move_things();
    void meet_things( int32_t old_bottom );
    void take_signs();
    bool take_item( int column, int row );
    void take_mango();
    void break_block( int row );
    void travel( int to_room );
    void move_tongue( bool pressed );
    bool here( const Thing& thing ) const;

    std::array<std::array<char, ALL_COLUMNS>, ROWS> map_{};
    std::array<Loose, MAX_LOOSE> loose_{};
    int loose_count_ = 0;
    int edge_steps_ = 0; // Steps since the ground was left.
    int early_steps_ = 0; // Steps since jump was pressed.
    int carried_by_ = -1;
    bool jump_held_ = false, down_held_ = false, tongue_held_ = false;
    bool tongue_left_ = false;
    int tongue_steps_ = 0;
    bool own_jump_ = false; // A jump that a short press may cut off.
};

} // namespace yuana
