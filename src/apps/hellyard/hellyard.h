//
//  PocketOS Labs - HELLYARD - the app
//
//  Rules P of doc/HELLYARD-CONTRACT.md.
//
//      Touch, Keyboard, Gamepad, Outside  ->  Hands  ->  Fight or Link  ->  View (FENIX) -> screen
//                                                              |
//                                                              +--->  Sound -> PCM16
//

#pragma once

// Includes
#include "link.h"
#include "pocketos/app.h"
#include "pocketos/contracts/Gamepad.h"
#include "pocketos/contracts/Keyboard.h"
#include "pocketos/contracts/Touch.h"

namespace hellyard {

// What a shooting game needs and PocketOS has no contract for: a mouse that
// turns without end, and packets to one other device.
class Outside {
public:
    virtual ~Outside() = default;

    // How far the mouse went since the last call, in pixels, and what is down now.
    struct Moved { int x = 0, y = 0, wheel = 0; bool left = false, right = false, there = false; };
    virtual Moved mouse() = 0;

    virtual bool can_link() const = 0;
    virtual void want_link( bool wanted ) = 0; // The player looks for somebody, or stops with it.
    virtual int linked() const = 0; // -1 is nobody; 0 and 1 are the two players.
    virtual void send( const uint8_t* data, size_t size ) = 0;
    virtual size_t receive( uint8_t* data, size_t capacity ) = 0; // 0 when there is nothing.
};

PocketOSApp descriptor();

// The target hands over what it has; null means "not there".
void connect( const Touch* touch, Keyboard* keyboard, const Gamepad* gamepad, Outside* outside );

// Paints a small part of the yard and tells how much is done, of 100. A target may call this
// before the app opens; what is left then is done at once.
int prepare();
// Or it has a picture of the whole yard: room for its rows from SHADES on, or null when it does not fit.
// Its height and its layout have to be those of this arena.
uint16_t* take_yard( int high, uint32_t layout );

// The other fields. A target with pictures of them says so, and looks at wanted_field() now and then: 16 times
// a number that is new for every question, plus the field; or -1 when nothing is asked. It then calls
// take_yard(), take_sky(), fills both, and gives_field(). When the question changes, that room is gone.
// Without pictures the game paints the field itself, in small parts.
void expect_fields( bool pictures );
int wanted_field();
uint16_t* take_sky( int wide, int high );
void gives_field( bool good );

// The window is no longer looked at (rule P2).
void pause();

// Is this place part of the fight now? Then the finger does not work PocketOS itself.
bool is_control( int x, int y );

enum class Screen : uint8_t { Title, Level, Invite, Fight, Paused, Won, Alone, WrongSize, Hero, Field };

struct Kept { // On the device.
    bool by_itself = true; // For thumbs: the gun shoots when it would hit.
    uint8_t sound = 0; // Everything, no music, nothing.
    uint8_t speed = 5; // Of the mouse, 1 to 9.
    uint8_t skill = 1;
    uint8_t hero = 0; // One of heroes.h.
    uint8_t field = 0; // One of arena.h.
    uint16_t won[3]{}; // Fights won from the computer.
};

// For the target and the tests.
Screen screen();
const Fight& fight();
int me();
bool together(); // Two people.
int hero_of( int who ); // Of the two that fight.
int field_here(); // The one in the picture.
uint16_t looks_yaw();
int16_t looks_pitch();
const Kept& kept();
bool save_failed();
Link::State link_state();
int detail(); // Of 100: the picture has fewer points when the device is slow.

constexpr const char* SAVE_FILE = "apps/hellyard.save";
constexpr size_t SAVE_BYTES = 13;

} // namespace hellyard
