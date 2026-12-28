//
//  PocketOS Labs - CASIBARI sound
//  Every sound is calculated while it plays; there are no recordings.
//

#pragma once

// Includes
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace casibari {

enum class Sfx : uint8_t { Munch, Coin, Thud, Clink, Push, Boom, Died, Won, Open, PickUp, Fuse, Hop, Select, Turn, Weight, Unlock };

class Sound {
public:
    // Called by the game. A full queue drops the sound, never the game.
    void play( Sfx sfx ) {
        const unsigned head = head_.load( std::memory_order_relaxed );
        if ( head - tail_.load( std::memory_order_acquire ) >= queue_.size() ) return;
        queue_[head % queue_.size()] = sfx;
        head_.store( head + 1, std::memory_order_release );
    }

    // Called by the audio driver: interleaved stereo at 44100 Hz.
    void render( int16_t* out, std::size_t frames ) {
        unsigned tail = tail_.load( std::memory_order_relaxed );
        while ( tail != head_.load( std::memory_order_acquire ) ) start( queue_[tail++ % queue_.size()] );
        tail_.store( tail, std::memory_order_release );

        for ( std::size_t i = 0; i < frames; ++i ) {
            float sum = 0;

            for ( auto& v : voices_ ) {
                if ( v.at >= v.length ) continue;
                const int at = v.at++;
                if ( at < 0 ) continue;

                const float t = float( at ) / float( v.length );
                const float envelope = ( 1 - t ) * ( 1 - t ) * std::min( 1.f, float( at ) / 60.f );
                v.phase += ( v.from + ( v.to - v.from ) * t ) / 44100.f;
                v.phase -= std::floor( v.phase );
                random_ = random_ * 1664525u + 1013904223u;
                v.low += ( float( int32_t( random_ ) ) / 2147483648.f - v.low ) * v.filter;

                const float tone = v.square ? ( v.phase < .5f ? .5f : -.5f ) : std::sin( v.phase * 6.2831853f );
                sum += ( tone * ( 1 - v.noise ) + v.low * v.noise ) * envelope * v.gain;
            }

            // Soft limit, so that many sounds at once never crack.
            const auto sample = int16_t( sum / ( 1 + std::fabs( sum ) ) * 30000.f );
            out[i * 2] = out[i * 2 + 1] = sample;
        }
    }

private:
    struct Voice {
        int at = 0, length = 0;
        float from = 0, to = 0, gain = 0, noise = 0, filter = 1;
        bool square = false;
        float phase = 0, low = 0;
    };

    void add( int delay_ms, int ms, float from, float to, float gain, float noise = 0, float filter = 1, bool square = false ) {
        auto* v = &voices_[0];
        for ( auto& candidate : voices_ ) if ( candidate.length - candidate.at < v->length - v->at ) v = &candidate;
        *v = {};
        v->at = -delay_ms * 44;
        v->length = ms * 44;
        v->from = from;
        v->to = to;
        v->gain = gain;
        v->noise = noise;
        v->filter = filter;
        v->square = square;
    }

    void start( Sfx sfx ) {
        switch ( sfx ) {
        case Sfx::Munch: turn_ = !turn_; add( 0, 55, turn_ ? 300 : 240, 140, .3f, .75f, .5f ); break;
        case Sfx::Coin: add( 0, 90, 988, 988, .35f ); add( 70, 260, 1319, 1319, .4f ); break;
        case Sfx::Thud: add( 0, 150, 110, 45, .9f ); add( 0, 40, 0, 0, .4f, 1, .2f ); break;
        case Sfx::Clink: add( 0, 120, 1900, 1700, .18f ); break;
        case Sfx::Push: add( 0, 110, 70, 60, .6f, .8f, .12f ); break;
        case Sfx::Boom: add( 0, 900, 0, 0, 2.4f, 1, .09f ); add( 0, 500, 90, 28, 1.6f ); add( 0, 120, 0, 0, .9f, 1, .7f ); break;
        case Sfx::Died: add( 120, 200, 420, 300, .3f, 0, 1, true ); add( 300, 450, 300, 90, .3f, 0, 1, true ); break;
        case Sfx::Won:
            for ( int i = 0; i < 5; ++i ) {
                static constexpr float NOTES[5] = { 523, 659, 784, 1047, 1319 };
                add( i * 95, i == 4 ? 600 : 160, NOTES[i], NOTES[i], .4f );
            }
            break;
        case Sfx::Open: add( 60, 120, 659, 659, .4f ); add( 160, 120, 784, 784, .4f ); add( 260, 380, 1047, 1047, .4f ); break;
        case Sfx::PickUp: add( 0, 130, 500, 900, .35f ); break;
        case Sfx::Fuse: add( 0, 700, 0, 0, .35f, 1, .9f ); break;
        case Sfx::Hop: add( 0, 180, 300, 760, .35f ); break;
        case Sfx::Turn: add( 0, 600, 180, 720, .35f ); add( 80, 600, 270, 1080, .25f ); add( 0, 500, 0, 0, .5f, 1, .1f ); break;
        case Sfx::Weight: add( 0, 260, 260, 70, .6f ); add( 180, 160, 80, 50, .8f ); break;
        case Sfx::Unlock: add( 0, 60, 1500, 1500, .25f ); add( 90, 90, 420, 420, .4f ); add( 170, 240, 840, 840, .3f ); break;
        case Sfx::Select: add( 0, 60, 700, 700, .25f ); break;
        }
    }

    std::array<Voice, 16> voices_{};
    std::array<Sfx, 32> queue_{};
    std::atomic<unsigned> head_{ 0 }, tail_{ 0 };
    uint32_t random_ = 1;
    bool turn_ = false;
};

} // namespace casibari
