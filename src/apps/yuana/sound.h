//
//  PocketOS Labs - YUANA - music and sounds
//
//  A small steel band, played while it sounds: no recordings. The tunes are our
//  own. Rule A5 of doc/YUANA-CONTRACT.md. fill() may run on an audio thread;
//  the other functions belong to the game.
//

#pragma once

// Includes
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace yuana {

class Sound {
public:
    // The melody of a theme, 0..5; 6 is for the menus.
    void tune( int number ) { tune_.store( number ); }

    // Plays the sounds of the events of one step (enum Event).
    void notice( uint32_t events );
    void click();

    // Without the band only the sounds of the events are left. It comes back at its first note.
    void band( bool on ) { band_.store( on ); }

    void pause( bool on ) { paused_.store( on ); }
    void mute( bool on ) { muted_.store( on ); }
    bool muted() const { return muted_.load(); }

    // Stereo PCM16 at 44100 Hz.
    void fill( int16_t* out, size_t frames );

private:
    enum class Tone : uint8_t { None, Pan, Bass, Drum, Shaker, Chirp };
    struct Voice {
        Tone tone = Tone::None;
        float phase = 0, step = 0, bend = 0, level = 0, fade = 1, bright = 0, side = 0;
        int wait = 0;
        uint32_t noise = 1;
    };

    void play( Tone tone, float hertz, float level, float seconds, float bend = 0, float side = 0, float wait = 0 );
    void play_step();
    void play_effects( uint32_t events );

    std::atomic<int> tune_{ 6 };
    std::atomic<bool> paused_{ true }, muted_{ false }, band_{ true };
    std::atomic<uint32_t> events_{ 0 };

    // Only fill() uses these.
    std::array<Voice, 28> voices_{};
    size_t next_ = 0;
    int now_ = -1, step_ = 0, left_ = 0, mango_run_ = 0, since_mango_ = 0;
    float open_ = 0;
    std::array<float, 16384> echo_{};
    size_t echo_at_ = 0;
};

} // namespace yuana
