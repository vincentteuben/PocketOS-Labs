//
//  PocketOS Labs - YUANA 3D - music and sounds
//
//  RIDDIM plays the songs of the levels. The band and the effects of the first
//  YUANA play in the menus and over the songs. Rules M1 to M6 and A5 of
//  doc/YUANA3D-CONTRACT.md. fill() may run on an audio thread; the other
//  functions belong to the game.
//

#pragma once

// Includes
#include "songs.h"
#include "../riddim_live/v2/player.h"
#include "../yuana/sound.h"
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace yuana3d {

class Music {
public:
    void song( int number ); // From its beginning.
    void band(); // The steel band, for the menus.
    void update(); // Once for every picture.

    void notice( uint32_t events ) { effects_.notice( events ); } // Of enum yuana::Event.
    void click() { effects_.click(); }
    void pause( bool on ) { paused_.store( on ), effects_.pause( on ); }
    void mute( bool on ) { muted_.store( on ), effects_.mute( on ); }
    bool muted() const { return muted_.load(); }

    // Stereo PCM16 at 44100 Hz.
    void fill( int16_t* out, size_t frames );

    int playing() const { return playing_; } // The number of the song that sounds, or -1.
    riddim::v2::TransportState place() const { return player_.state(); }

private:
    bool ready();
    void begin();

    yuana::Sound effects_;
    riddim::v2::SongStore store_;
    riddim::v2::ContinuousPlayer player_;
    std::atomic<bool> paused_{ true }, muted_{ false }, open_{ false }, closed_{ true };

    // Of the game.
    int wanted_ = -1, playing_ = -1;
    bool prepared_ = false, asked_ = false;
    uint64_t version_ = 0, asked_at_ = 0;

    // Of fill().
    float level_ = 0;
};

} // namespace yuana3d
