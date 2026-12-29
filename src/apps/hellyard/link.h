//
//  PocketOS Labs - HELLYARD - one fight on two devices
//
//  Rules N of doc/HELLYARD-CONTRACT.md. Both devices play the whole fight and only
//  send hands. What the other one does is guessed until it arrives; after a wrong
//  guess the last steps are played again. How the packets travel is not known here:
//  a browser uses WebRTC, a PocketOS device could use its radio.
//

#pragma once

// Includes
#include "rules.h"
#include <cstddef>
#include <vector>

namespace hellyard {

constexpr size_t MOST_PACKET = 512;
constexpr int HAND_DELAY = 2;  // Steps before your own hands work, to have fewer wrong guesses.
constexpr int MOST_GUESSED = 24; // Steps ahead of the other one; after that the fight waits.
constexpr uint32_t LOST_STEPS = 300; // Five seconds without a packet.
constexpr uint32_t GREETING_STEPS = 1200; // Twenty seconds without a first one.
constexpr uint8_t VERSION = 3; // One higher when the rules or an arena change.

class Link {
public:
    enum class State : uint8_t { Off, Greeting, Fighting, Lost, Differs, OtherVersion };

    using Fields = const Arena& (*)( int );
    // Number 0 begins the fight and chooses the seed and the arena; number 1 hears both. `hero` and
    // `field` are only passed on: the rules do not know heroes. Without `fields` there is one arena.
    void open( const Arena& arena, int me, uint32_t seed, int hero = 0, int field = 0, Fields fields = nullptr );
    void close() { state_ = State::Off; }

    // Call this 60 times per second. False when the fight had to wait.
    bool step( const Hands& mine );
    // A packet for the other one, or 0.
    size_t send( uint8_t* out, size_t capacity );
    void receive( const uint8_t* data, size_t size );

    State state() const { return state_; }
    int me() const { return me_; }
    const Fight& fight() const { return now_; }
    const Arena& arena() const { return *arena_; }
    int field() const { return choice_ >> 4; } // Number 0 chose it.
    int other_hero() const { return other_choice_ & 15; } // Known from the first packet on.
    bool other_asks() const { return theirs_ && ( hands_[1 - me_][( theirs_ - 1 ) % ( KEPT * 4 )].buttons & Again ); } // For another fight.
    // What happened for the first time in the last call of step().
    const std::vector<Event>& fresh() const { return fresh_; }

    // To look at.
    uint32_t sure() const { return sure_; } // Up to here nothing is guessed.
    uint32_t again() const { return again_; } // Steps played again, in total.
    int trip() const { return trip_; } // Steps there and back.

private:
    static constexpr uint32_t KEPT = 64;
    struct Kept { Fight before; Hands used[2]; std::vector<Event> shown; };

    void go( uint32_t number, bool old );
    Hands guess( uint32_t number ) const;
    void show( Kept& kept );
    void check();

    const Arena* arena_ = nullptr;
    State state_ = State::Off;
    int me_ = 0;
    uint8_t choice_ = 0, other_choice_ = 0; // The hero, and 16 times the arena.
    Fields fields_ = nullptr;
    uint32_t seed_ = 0, silence_ = 0, calls_ = 0;
    Fight now_;
    uint32_t next_ = 0; // The step that comes now.
    uint32_t mine_ = 0, theirs_ = 0; // How many hands are known, from the first on.
    uint32_t heard_ = 0; // How many of mine the other one has.
    uint32_t wrong_ = ~0u; // The first step with a wrong guess.
    uint32_t sure_ = 0, again_ = 0;
    int other_next_ = 0, ahead_theirs_ = 0, eased_ = 0, trip_ = 0;
    uint32_t echo_ = 0, echo_at_ = 0;
    uint32_t sum_step_ = 0, sum_ = 0; // The last sum of my own fight.
    struct Sum { uint32_t step = 0, sum = 0; };
    Sum my_sums_[8], their_sum_;
    Hands hands_[2][KEPT * 4];
    std::vector<Kept> kept_;
    std::vector<Event> fresh_;
};

} // namespace hellyard
