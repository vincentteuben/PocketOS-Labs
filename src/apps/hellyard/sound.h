//
//  PocketOS Labs - HELLYARD - everything you hear
//
//  One bank with weapons, explosions, voices and music, as IMA ADPCM. It listens to
//  what happens in a fight, like the view does, and never changes the fight.
//

#pragma once

// Includes
#include "heroes.h"
#include "rules.h"
#include <cstddef>
#include <cstdint>

namespace hellyard {

enum class Cue : uint8_t {
    Shot0, Shot1, Rack, Mg0, Mg1, Mg2, Rocket, Rail, Blast0, Blast1, Blast2, Drum0, Drum1, Ping0, Ping1, Ping2, Whir, Pad, Take, Grunt0, Grunt1, Grunt2, Step0, Step1,
    Wrecker0, Wrecker1, Wrecker2, Wrecker3, Wrecker4, Wrecker5, Wrecker6, Wrecker7, Wrecker8, Wrecker9, Title,
    Hangman0, Hangman1, Hangman2, Hangman3, Hangman4, Hangman5, Hangman6, Music,
    Banshee0, Banshee1, Banshee2, Banshee3, Banshee4, Banshee5, Banshee6, Banshee7, Banshee8, Banshee9,
    Anvil0, Anvil1, Anvil2, Anvil3, Anvil4, Anvil5, Anvil6, Anvil7, Anvil8, Anvil9, Cry0, Cry1, Cry2, CUES
};

class Sound {
public:
    static constexpr int RATE = 48000, VOICES = 24;

    // The bank has to stay where it is. False when it is not a whole bank.
    bool open( const uint8_t* bank, size_t size, int rate = RATE );
    bool ready() const { return bank_ != nullptr; }

    void start( uint32_t seed, int me ); // A new fight; the music goes on.
    void cast( int first, int second ) { heroes_[0] = uint8_t( first % HEROES ), heroes_[1] = uint8_t( second % HEROES ); } // Who fights: each hero has a voice.
    void stop(); // Silence, at once.
    void pause( bool paused ) { paused_ = paused; }
    void music( float loud ) { music_goal_ = loud; }
    void talk( bool talks ) { talks_ = talks; } // Whether the heroes say something by themselves.

    // Once for every step of the fight.
    void step( const Fight& fight, const Event* events, int count, uint16_t yaw );
    void step_quiet(); // For the menu.

    // `side` from -1 (left) to 1 (right); a voice line pushes the music back.
    void play( Cue cue, float loud = 1, float side = 0, float speed = 1, float dull = 0 );
    void say( int hero, int line );
    void present( int hero ); // What a hero says when somebody chooses him; the one before him is silent.

    void render( int16_t* stereo, size_t frames );
    Cue talks() const; // The line that is heard now, or CUES.

private:
    struct Voice {
        const uint8_t* data = nullptr;
        uint32_t samples = 0, done = 0;
        float at = 0, speed = 1, left = 0, right = 0, dull = 0, low = 0;
        int value = 0, index = 0, before = 0, now = 0;
        Cue cue = Cue::CUES;
        bool loops = false, talks = false;
    };
    struct Kept { uint32_t offset, samples, rate; };
    void place( Cue cue, float loud, Spot at, float speed = 1 );
    void next( Voice& voice );
    float dice() { dice_ = dice_ * 1664525u + 1013904223u; return float( dice_ >> 8 ) / 16777216; }

    const uint8_t* bank_ = nullptr;
    float rate_ = RATE;
    Kept kept_[size_t( Cue::CUES )]{};
    Voice voices_[VOICES];
    int me_ = 0, quiet_for_ = 0, rack_in_ = 0, last_line_[2]{ -1, -1 };
    uint8_t heroes_[2]{ 0, 1 };
    float ear_x_ = 0, ear_y_ = 0, ear_z_ = 0, right_x_ = 1, right_z_ = 0;
    float strides_[2]{};
    Spot was_[2]{};
    float music_goal_ = .5f, music_now_ = 0, duck_ = 1, press_ = 1;
    bool paused_ = false, talks_ = true;
    uint32_t dice_ = 1;
};

} // namespace hellyard
