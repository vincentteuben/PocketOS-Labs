//
//  ####  ##### ####  ####  ##### #   #
//  #   #   #   #   # #   #   #   ## ##
//  ####    #   #   # #   #   #   # # #
//  #  #    #   #   # #   #   #   #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS Labs - RIDDIM live synthesis
//

#pragma once

// Includes
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include "pocketos/contracts/Audio.h"
#include "fm_bank.h"

namespace riddim_live {

constexpr float PI = 3.14159265358979323846f;
constexpr uint32_t RATE = Audio::SAMPLE_RATE;
constexpr unsigned MAX_TRACKS = 12;
constexpr unsigned MAX_VOICES = 8;
constexpr unsigned STEPS = 16;

enum Param {
    Frequency, WaveA, WaveB, Mix, Ratio, Detune, FM, FMColor, Noise, Pitch, PitchDecay,
    Attack, Decay, Sustain, Release, Cutoff, Resonance, Highpass, Drive, LfoRate, LfoDepth,
    Bursts, BurstRate, Level, Pan, Note, Gate, Pitched, ParameterCount
};

struct Control { const char* name; float min, max, step, initial; };
inline constexpr Control controls[ParameterCount] = {
    { "FREQ", 20, 12000, 1, 60 }, { "OSC A", 0, 3, 1, 0 }, { "OSC B", 0, 3, 1, 0 },
    { "MIX", 0, 1, .01f, 0 }, { "RATIO", .1f, 8, .01f, 2 }, { "DETUNE", -100, 100, 1, 0 },
    { "FM", 0, 8, .01f, 0 }, { "FM ENV", 0, 1, .01f, .2f }, { "NOISE", 0, 1, .01f, 0 },
    { "PITCH", 0, 48, 1, 0 }, { "P DECAY", 2, 500, 1, 40 },
    { "A", 0, 5000, 1, 3 }, { "D", 0, 5000, 1, 240 }, { "S", 0, 1, .01f, 0 },
    { "R", 0, 5000, 1, 80 }, { "CUTOFF", 20, 20000, 1, 12000 }, { "RESO", 0, 1, .01f, 0 },
    { "HP", 0, 1, .01f, 0 }, { "DRIVE", 0, 8, .01f, 0 }, { "LFO Hz", .1f, 20, .1f, 2 },
    { "LFO ST", 0, 2, .01f, 0 }, { "BURSTS", 1, 5, 1, 1 }, { "RATE", 6, 120, 1, 75 },
    { "LEVEL", 0, 1, .01f, .75f }, { "PAN", -1, 1, .01f, 0 }, { "NOTE", 0, 127, 1, 60 },
    { "GATE", 20, 1500, 1, 120 }, { "MIDI", 0, 1, 1, 0 }
};

inline float clamp( float x, float lo, float hi ) {
    return std::isfinite( x ) ? std::max( lo, std::min( hi, x ) ) : lo;
}

struct Patch {
    std::array<float, ParameterCount> v{};

    constexpr Patch() {
        for ( unsigned i = 0; i < ParameterCount; ++i ) v[i] = controls[i].initial;
    }

    float operator[]( Param p ) const { return v[p]; }

    void set( Param p, float value ) {
        const auto& c = controls[p];
        v[p] = clamp( value, c.min, c.max );
        if ( p == WaveA || p == WaveB || p == Bursts || p == Note || p == Pitched ) v[p] = roundf( v[p] );
    }
};

inline const char* const drums[] = { "KICK", "CLAP", "OPEN HAT", "CLOSED HAT" };

inline Patch drum_patch( unsigned i ) {
    Patch p;

    // One general-purpose synth; no rendered/baked samples.
    if ( i == 0 ) {
        p.set( Frequency, 52 ); p.set( Pitch, 36 ); p.set( PitchDecay, 34 ); p.set( Attack, 1 );
        p.set( Decay, 280 ); p.set( Noise, .025f ); p.set( Cutoff, 6500 ); p.set( Drive, 2.1f );
        p.set( Level, .9f ); p.set( Gate, 310 ); p.set( Ratio, 1.41f ); p.set( WaveB, 1 );
    } else if ( i == 1 ) {
        p.set( Frequency, 720 ); p.set( Noise, .98f ); p.set( Mix, .22f ); p.set( WaveB, 3 );
        p.set( Ratio, 1.41f ); p.set( Attack, 1 ); p.set( Decay, 170 ); p.set( Cutoff, 2100 );
        p.set( Highpass, 1 ); p.set( Bursts, 4 ); p.set( BurstRate, 90 ); p.set( Drive, .7f );
        p.set( Level, .65f ); p.set( Gate, 200 );
    } else if ( i == 2 ) {
        p.set( Frequency, 4100 ); p.set( Ratio, 1.41f ); p.set( FM, 2.1f ); p.set( FMColor, 1 );
        p.set( Mix, .12f ); p.set( Noise, .72f ); p.set( Attack, 2 ); p.set( Decay, 380 );
        p.set( Cutoff, 6400 ); p.set( Highpass, 1 ); p.set( Level, .45f ); p.set( Gate, 420 ); p.set( Pan, .24f );
    } else {
        p.set( Frequency, 5600 ); p.set( Ratio, 1.73f ); p.set( FM, 2.4f ); p.set( FMColor, 1 );
        p.set( Noise, .8f ); p.set( Attack, 1 ); p.set( Decay, 68 ); p.set( Cutoff, 6800 );
        p.set( Highpass, 1 ); p.set( Level, .42f ); p.set( Gate, 80 ); p.set( Pan, -.22f );
    }

    return p;
}

inline Patch gm_patch( unsigned program ) {
    const auto& f = bank[std::min( program, 127u )].fm;
    Patch p;
    p.set( Pitched, 1 ); p.set( Frequency, 261.626f ); p.set( Ratio, f[0] ); p.set( FM, f[1] );
    p.set( Attack, f[2] * 1000 ); p.set( Decay, f[3] * 1000 ); p.set( Sustain, f[4] );
    p.set( Release, f[5] * 1000 ); p.set( Level, f[6] * .7f ); p.set( FMColor, f[7] );
    p.set( Cutoff, 14000 ); p.set( Gate, 170 );
    return p;
}

inline Patch init_patch() {
    Patch p;
    p.set( Pitched, 1 ); p.set( Frequency, 261.626f ); p.set( Sustain, .7f );
    return p;
}

inline float blep( float t, float dt ) {
    if ( t < dt ) {
        t /= dt;
        return t + t - t * t - 1;
    }
    if ( t > 1 - dt ) {
        t = ( t - 1 ) / dt;
        return t * t + t + t + 1;
    }
    return 0;
}

inline float oscillator( unsigned kind, float phase, float dt, float mod = 0 ) {
    if ( kind == 0 ) return sinf( 2 * PI * phase + mod );
    if ( kind == 1 ) return 1 - 4 * fabsf( phase - .5f );
    if ( kind == 2 ) return 2 * phase - 1 - blep( phase, dt );
    return ( phase < .5f ? 1 : -1 ) + blep( phase, dt ) - blep( fmodf( phase + .5f, 1 ), dt );
}


struct Voice {
    bool active = false;
    bool releasing = false;
    uint32_t noise = 1;
    float age = 0, phase = 0, phase_b = 0, ic1 = 0, ic2 = 0;
    float env = 0, release_level = 0, released = 0, gate = 0, midi_hz = 0;
};

struct Track {
    Patch patch, smooth;
    std::array<Voice, MAX_VOICES> voices{};
    uint16_t steps = 0;
    uint32_t serial = 0;
    int preset = -1; // 0..3 drums; 4..131 GM; -1 init.
    bool muted = false;
    float a1 = 0, a2 = 0, a3 = 0, k = 0;

    const char* name() const {
        return preset < 0 ? "SYNTH" : preset < 4 ? drums[preset] : bank[preset - 4].name;
    }
};


// Shared DSP for the Live compatibility engine and the unified V2 instrument runtime.
// Smooth the control block and prepare stable SVF coefficients at device rate.
inline void prepare_track( Track& t, size_t frames, uint32_t rate = RATE ) {
    const float slew = 1 - expf( -float( frames ) / ( rate * .012f ) );

    for ( unsigned j = 0; j < ParameterCount; ++j ) {
        if ( j == WaveA || j == WaveB || j == Bursts || j == Note || j == Pitched )
            t.smooth.v[j] = t.patch.v[j];
        else
            t.smooth.v[j] += ( t.patch.v[j] - t.smooth.v[j] ) * slew;
    }

    const float g = tanf( PI * std::min( t.smooth[Cutoff], rate * .42f ) / rate );
    t.k = 2 - 1.9f * t.smooth[Resonance];
    t.a1 = 1 / ( 1 + g * ( g + t.k ) );
    t.a2 = g * t.a1;
    t.a3 = g * t.a2;
}


inline void release_voice( Voice& v ) {
    v.releasing = true;
    v.released = 0;
    v.release_level = v.env;
}

inline float sample_voice( Track& t, Voice& v, uint32_t rate = RATE ) {
    const float DT = 1.0f / rate;
    const auto& p = t.smooth;
    const float a = p[Attack] * .001f, d = p[Decay] * .001f;

    if ( !v.releasing && v.age >= v.gate ) release_voice( v );

    if ( v.releasing ) {
        const float r = p[Release] * .001f;
        // The original V2 UI permits instantaneous ADSR segments.
        // Release=0 terminates without a division by zero or stale sample.
        if ( r <= 0 ) { v.env = 0; v.active = false; return 0; }
        v.env = v.release_level * std::max( 0.0f, 1 - v.released / r );
        v.released += DT;
        if ( v.env <= 0 ) { v.active = false; return 0; }
    } else {
        // Zero attack skips directly into decay; zero decay steps to sustain.
        if ( v.age < a ) v.env = v.age / a;
        else {
            const float tail = d > 0 ? std::max( 0.0f, 1 - ( v.age - a ) / d ) : 0;
            v.env = p[Sustain] + ( 1 - p[Sustain] ) * tail * tail;
        }
    }

    const float base = p[Pitched] ? v.midi_hz : p[Frequency];
    const float bend = p[Pitch] * expf( -v.age / ( p[PitchDecay] * .001f ) )
        + p[LfoDepth] * sinf( 2 * PI * v.age * p[LfoRate] );
    const float hz = base * exp2f( bend / 12 );
    const float da = clamp( hz * DT, .00001f, .42f );
    const float db = clamp( hz * p[Ratio] * exp2f( p[Detune] / 1200 ) * DT, .00001f, .42f );
    const float fm_tail = d > 0 ? expf( -v.age / d ) : 0;
    const float color = p[FMColor] + ( 1 - p[FMColor] ) * fm_tail;
    const float mod = p[FM] * color * sinf( 2 * PI * v.phase_b );
    const float osc_a = oscillator( unsigned( p[WaveA] ), v.phase, da, mod );
    const float osc_b = oscillator( unsigned( p[WaveB] ), v.phase_b, db );
    v.phase += da;
    v.phase_b += db;
    if ( v.phase >= 1 ) v.phase -= 1;
    if ( v.phase_b >= 1 ) v.phase_b -= 1;

    v.noise ^= v.noise << 13;
    v.noise ^= v.noise >> 17;
    v.noise ^= v.noise << 5;
    const float noise = float( v.noise ) / 2147483648.0f - 1;
    const float tick = v.age * p[BurstRate];
    const float burst = p[Bursts] > 1 && tick < p[Bursts]
        ? .2f + .8f * expf( -5 * ( tick - floorf( tick ) ) ) : 1;
    const float raw = ( osc_a * ( 1 - p[Mix] ) + osc_b * p[Mix] ) * ( 1 - p[Noise] )
        + noise * p[Noise] * burst;

    // Bounded trapezoidal state-variable LP/HP filter.
    const float v3 = raw - v.ic2;
    const float v1 = t.a1 * v.ic1 + t.a2 * v3;
    const float v2 = v.ic2 + t.a2 * v.ic1 + t.a3 * v3;
    v.ic1 = 2 * v1 - v.ic1;
    v.ic2 = 2 * v2 - v.ic2;
    const float hp = raw - t.k * v1 - v2;
    const float x = ( v2 * ( 1 - p[Highpass] ) + hp * p[Highpass] ) * ( 1 + p[Drive] );

    v.age += DT;
    return x / ( 1 + fabsf( x ) ) * v.env * p[Level];
}


class Engine {
public:
    Engine() { reset(); }

    void reset() {
        tracks_ = {};
        count_ = 4;
        // Vincent's iPad groove: quarter kick, clap 1/9, offbeat open hat, all closed hats.
        constexpr uint16_t pattern[] = { 0x1111, 0x0101, 0x4444, 0xFFFF };

        for ( unsigned i = 0; i < count_; ++i ) {
            tracks_[i].patch = tracks_[i].smooth = drum_patch( i );
            tracks_[i].steps = pattern[i];
            tracks_[i].preset = int( i );
        }
        playing_ = false;
        step_ = -1;
        until_ = 0;
        bpm_ = 132;
        master_ = .8f;
        peak_ = 0;
    }

    unsigned count() const { return count_; }
    const Track& track( unsigned i ) const { return tracks_[i]; }
    bool playing() const { return playing_; }
    int step() const { return step_; }
    int bpm() const { return bpm_; }
    float master() const { return master_; }
    float peak() const { return peak_; }

    void tempo( int bpm ) { bpm_ = std::max( 60, std::min( bpm, 220 ) ); }
    void master( float level ) { master_ = clamp( level, 0, 1 ); }

    bool add() {
        if ( count_ == MAX_TRACKS ) return false;
        auto& t = tracks_[count_++];
        t = Track{};
        t.patch = t.smooth = init_patch();
        return true;
    }

    void set( unsigned track, Param param, float value ) {
        if ( track < count_ && param < ParameterCount ) tracks_[track].patch.set( param, value );
    }

    void preset( unsigned i, int program ) {
        if ( i >= count_ || program < -1 || program >= 132 ) return;
        auto& t = tracks_[i];
        t.preset = program;
        t.patch = program < 0 ? init_patch() : program < 4 ? drum_patch( unsigned( program ) )
                                                           : gm_patch( unsigned( program - 4 ) );
    }

    void toggle( unsigned i, unsigned step ) {
        if ( i < count_ && step < STEPS ) tracks_[i].steps ^= uint16_t( 1u << step );
    }

    void mute( unsigned i ) {
        if ( i < count_ ) tracks_[i].muted = !tracks_[i].muted;
    }

    void start() {
        if ( playing_ ) return;
        playing_ = true;
        step_ = -1;
        until_ = 0;
    }

    void stop() {
        playing_ = false;
        step_ = -1;
        for ( auto& t : tracks_ )
            for ( auto& v : t.voices )
                if ( v.active && !v.releasing ) release_voice( v );
    }

    void trigger( unsigned i ) {
        if ( i >= count_ ) return;
        auto& t = tracks_[i];
        Voice* slot = nullptr;

        for ( auto& v : t.voices ) {
            if ( !v.active ) { slot = &v; break; }
            if ( !slot || v.age > slot->age ) slot = &v;
        }

        *slot = Voice{};
        slot->active = true;
        slot->noise = ( ++t.serial * 0x45D9F3Bu ) | 1u;
        slot->gate = t.patch[Gate] * .001f;
        slot->midi_hz = 440 * exp2f( ( t.patch[Note] - 69 ) / 12 );
    }

    // Audio contract: fixed sample rate, stereo PCM16, blocks <= 256 frames.
    // UI and PCM pull run serially in the Labs host. No lock or heap allocation.
    void render( int16_t* out, size_t frames ) {
        if ( !out || frames > 256 ) return;
        for ( unsigned i = 0; i < count_; ++i ) prepare_track( tracks_[i], frames );

        peak_ *= .94f;

        for ( size_t n = 0; n < frames; ++n ) {
            if ( playing_ && until_ <= 0 ) {
                step_ = ( step_ + 1 ) % STEPS;

                for ( unsigned i = 0; i < count_; ++i )
                    if ( tracks_[i].steps & ( 1u << step_ ) ) trigger( i );

                until_ += double( RATE ) * 60 / bpm_ / 4;
            }

            if ( playing_ ) --until_;

            float l = 0, r = 0;

            for ( unsigned i = 0; i < count_; ++i ) {
                auto& t = tracks_[i];
                float sum = 0;

                for ( auto& v : t.voices ) if ( v.active ) sum += sample_voice( t, v );
                if ( t.muted ) continue;

                l += sum * sqrtf( ( 1 - t.smooth[Pan] ) * .5f );
                r += sum * sqrtf( ( 1 + t.smooth[Pan] ) * .5f );
            }

            l *= master_ * .75f;
            r *= master_ * .75f;
            l /= 1 + fabsf( l );
            r /= 1 + fabsf( r );
            peak_ = std::max( peak_, std::max( fabsf( l ), fabsf( r ) ) );
            out[n * 2] = int16_t( l * 32767 );
            out[n * 2 + 1] = int16_t( r * 32767 );
        }
    }

private:
    std::array<Track, MAX_TRACKS> tracks_{};
    unsigned count_ = 4;
    int step_ = -1, bpm_ = 132;
    bool playing_ = false;
    double until_ = 0;
    float master_ = .8f, peak_ = 0;
};

} // namespace riddim_live
