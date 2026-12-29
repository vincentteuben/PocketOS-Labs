//
//  PocketOS Labs - YUANA - music and sounds
//

// Includes
#include "sound.h"
#include "game.h"
#include <algorithm>
#include <cmath>

namespace yuana {
namespace {

constexpr float RATE = 44100, TURN = 6.2831853f;
constexpr uint32_t CLICK = 1u << 31;
constexpr int REST = 99;
constexpr int STEPS = 64; // Eight bars of eight notes.

// Half tones above C5. One number is half a beat.
constexpr int8_t SUNNY[STEPS]{
    4, REST, 7, 4, REST, 0, 4, REST, 5, REST, 9, 5, REST, 0, 5, REST,
    2, REST, 7, 5, REST, 2, -1, REST, 0, REST, 4, 7, REST, 4, 0, REST,
    9, REST, 9, 7, REST, 4, 0, REST, 5, REST, 5, 4, REST, 2, -3, REST,
    -5, REST, -1, 2, REST, 5, 2, REST, 4, REST, 2, REST, 0, REST, REST, REST };
constexpr int8_t DUSTY[STEPS]{
    0, 2, 4, REST, 7, REST, 4, 2, 0, REST, -3, REST, 0, 2, REST, REST,
    5, 7, 9, REST, 12, REST, 9, 7, 5, REST, 4, REST, 2, REST, REST, REST,
    7, REST, 7, 9, 7, REST, 4, REST, 5, REST, 5, 7, 5, REST, 2, REST,
    4, REST, 2, 0, -1, REST, 2, REST, 0, REST, 0, REST, REST, REST, REST, REST };
constexpr int8_t DEEP[STEPS]{
    0, REST, REST, 3, REST, REST, 7, REST, 8, REST, REST, 7, REST, REST, 3, REST,
    5, REST, REST, 3, REST, REST, 2, REST, 3, REST, REST, REST, 0, REST, REST, REST,
    0, REST, REST, 3, REST, REST, 7, REST, 12, REST, REST, 10, REST, REST, 7, REST,
    8, REST, REST, 7, REST, REST, 5, REST, 2, REST, 3, REST, 0, REST, REST, REST };

// The lowest note of the chord of each bar, and whether it is a minor chord.
// For the last night at the lighthouse, and for the clouds.
constexpr int8_t STORMY[STEPS]{
    -3, REST, -3, 0, REST, 4, REST, 3, 4, REST, 0, REST, -3, REST, REST, REST,
    -3, REST, -3, 0, REST, 5, REST, 4, 5, 4, 2, -1, -4, REST, REST, REST,
    9, REST, 9, 7, REST, 4, REST, 0, 2, REST, 5, REST, 9, REST, 7, 5,
    4, REST, 8, REST, 11, REST, 8, 4, 9, REST, REST, 4, -3, REST, REST, REST };
constexpr int8_t AIRY[STEPS]{
    12, REST, 7, REST, 4, REST, 7, REST, 11, REST, 7, REST, 4, REST, REST, REST,
    9, REST, 12, REST, 5, REST, 9, REST, 7, REST, 11, REST, 14, REST, REST, REST,
    12, REST, 9, REST, 4, REST, 9, REST, 5, REST, 9, REST, 12, REST, 14, REST,
    11, REST, 7, REST, 14, REST, 11, REST, 12, REST, REST, REST, REST, REST, REST, REST };

struct Chord { int8_t root; bool minor; };
constexpr Chord SUNNY_CHORDS[8]{ { 0, false }, { 5, false }, { 7, false }, { 0, false }, { 9, true }, { 2, true }, { 7, false }, { 0, false } };
constexpr Chord DUSTY_CHORDS[8]{ { 0, false }, { 9, true }, { 5, false }, { 7, false }, { 0, false }, { 5, false }, { 7, false }, { 0, false } };
constexpr Chord DEEP_CHORDS[8]{ { 0, true }, { 8, false }, { 5, true }, { 0, true }, { 0, true }, { 3, false }, { 8, false }, { 0, true } };

constexpr Chord LOW_CHORDS[8]{ { 9, true }, { 9, true }, { 5, false }, { 4, false }, { 9, true }, { 2, true }, { 4, false }, { 9, true } };
constexpr Chord HIGH_CHORDS[8]{ { 0, false }, { 4, true }, { 5, false }, { 7, false }, { 9, true }, { 5, false }, { 7, false }, { 0, false } };

struct Tune {
    const int8_t* melody;
    const Chord* chords;
    int up; // Half tones.
    int beats; // Per minute.
    float drums;
};

constexpr Tune TUNES[7]{ // In the order of Theme, then the menus.
    { SUNNY, SUNNY_CHORDS, 0, 116, 1 },
    { DUSTY, DUSTY_CHORDS, 2, 108, 0.9f },
    { DEEP, DEEP_CHORDS, -3, 84, 0.35f },
    { SUNNY, SUNNY_CHORDS, 3, 128, 1.1f },
    { STORMY, LOW_CHORDS, 0, 138, 1.15f },
    { AIRY, HIGH_CHORDS, 5, 100, 0.25f },
    { DUSTY, DUSTY_CHORDS, 0, 96, 0.5f },
};

float hertz( int half_tones ) { return 523.25f * std::pow( 2.0f, float( half_tones ) / 12 ); }

} // namespace


void Sound::notice( uint32_t events ) {
    if ( events ) events_.fetch_or( events );
}

void Sound::click() { events_.fetch_or( CLICK ); }

void Sound::play( Tone tone, float hz, float level, float seconds, float bend, float side, float wait ) {
    Voice& voice = voices_[next_];
    next_ = ( next_ + 1 ) % voices_.size();
    voice = {};
    voice.tone = tone;
    voice.step = hz / RATE;
    voice.bend = bend / RATE / RATE;
    voice.level = level;
    voice.fade = std::pow( 0.001f, 1 / ( seconds * RATE ) );
    voice.bright = 1;
    voice.side = side;
    voice.wait = int( wait * RATE );
    voice.noise = uint32_t( next_ * 7919 + 17 );
}

void Sound::play_effects( uint32_t events ) {
    if ( events & TookMango ) {
        // Mangoes in a row climb up.
        mango_run_ = since_mango_ < int( RATE * 0.8f ) ? std::min( mango_run_ + 1, 7 ) : 0;
        since_mango_ = 0;
        static constexpr int LADDER[8]{ 7, 9, 12, 14, 16, 19, 21, 24 };
        play( Tone::Pan, hertz( LADDER[mango_run_] ), 0.24f, 0.35f );
    }
    if ( events & Jumped ) play( Tone::Chirp, 330, 0.16f, 0.2f, 2200 );
    if ( events & Bounced ) play( Tone::Chirp, 240, 0.24f, 0.45f, 2100 );
    if ( events & Landed ) play( Tone::Drum, 90, 0.16f, 0.09f, -200 );
    if ( events & Stomped ) play( Tone::Chirp, 620, 0.22f, 0.2f, -1900 ), play( Tone::Drum, 170, 0.35f, 0.14f, -500 );
    if ( events & ( Hurt | Fell ) ) play( Tone::Chirp, 520, 0.26f, 0.5f, -850 );
    if ( events & Crumbled ) play( Tone::Shaker, 0, 0.2f, 0.25f );
    if ( events & Grew )
        for ( int i = 0; i < 5; ++i ) play( Tone::Chirp, 260 * std::pow( 1.26f, float( i ) ), 0.17f, 0.16f, 900, 0, 0.07f * float( i ) );
    if ( events & Shrunk )
        for ( int i = 0; i < 3; ++i ) play( Tone::Chirp, 620 - 150 * float( i ), 0.18f, 0.18f, -900, 0, 0.09f * float( i ) );
    if ( events & Broke ) play( Tone::Shaker, 0, 0.34f, 0.3f ), play( Tone::Drum, 130, 0.45f, 0.2f, -260 );
    if ( events & Tongued ) play( Tone::Chirp, 380, 0.2f, 0.16f, 5200 );
    if ( events & Licked ) play( Tone::Drum, 420, 0.32f, 0.12f, -1500 );
    if ( events & Burrowed ) play( Tone::Chirp, 700, 0.22f, 0.55f, -1000 );
    if ( events & TookGold )
        for ( int i = 0; i < 6; ++i ) play( Tone::Pan, hertz( 12 + i * 4 - i / 2 ), 0.2f, 0.9f, 0, 0, 0.06f * float( i ) );
    if ( events & HitKing ) play( Tone::Drum, 95, 0.6f, 0.4f, -120 ), play( Tone::Chirp, 300, 0.26f, 0.5f, -420 );
    if ( events & KingGone )
        for ( int i = 0; i < 5; ++i ) play( Tone::Pan, hertz( 4 + i * 4 ), 0.24f, 1, 0, 0, 0.1f * float( i ) );
    if ( events & ( TookFlower | GotHeart ) )
        for ( int i = 0; i < 4; ++i ) play( Tone::Pan, hertz( 12 + ( i == 3 ? 12 : i * 4 - ( i == 2 ) ) ), 0.22f, 0.6f, 0, 0, 0.075f * float( i ) );
    if ( events & Flagged )
        for ( int i = 0; i < 3; ++i ) play( Tone::Pan, hertz( 7 + i * 5 ), 0.2f, 0.5f, 0, 0, 0.09f * float( i ) );
    if ( events & WonLevel ) {
        static constexpr int NOTES[7]{ 0, 4, 7, 12, 7, 12, 16 };
        for ( int i = 0; i < 7; ++i ) play( Tone::Pan, hertz( NOTES[i] ), 0.26f, i == 6 ? 1.5f : 0.5f, 0, 0, 0.12f * float( i ) );
    }
    if ( events & LostLevel )
        for ( int i = 0; i < 4; ++i ) play( Tone::Pan, hertz( 3 - 3 * i ), 0.22f, 0.7f, 0, 0, 0.2f * float( i ) );
    if ( events & CLICK ) play( Tone::Pan, hertz( 12 ), 0.16f, 0.2f );
}

void Sound::play_step() {
    const Tune& tune = TUNES[now_];
    const int step = step_ % STEPS, bar = step / 8, beat = step % 8;
    const bool again = step_ / STEPS % 2 != 0; // The second time with a second pan.
    const Chord chord = tune.chords[bar];

    const int note = tune.melody[step];
    if ( note != REST ) {
        play( Tone::Pan, hertz( note + tune.up ), 0.17f, 0.75f, 0, -0.25f );
        if ( again ) play( Tone::Pan, hertz( note + tune.up - 5 ), 0.07f, 0.6f, 0, 0.4f );
    }

    // The bass leans on the off beat; the chord answers.
    const int low = ( chord.root > 7 ? chord.root - 12 : chord.root ) + tune.up - 36;
    if ( beat == 0 ) play( Tone::Bass, hertz( low ), 0.3f, 0.7f );
    if ( beat == 3 ) play( Tone::Bass, hertz( low + 7 ), 0.24f, 0.5f );
    if ( beat == 6 ) play( Tone::Bass, hertz( low + 12 ), 0.22f, 0.4f );
    if ( beat == 2 || beat == 5 ) {
        const int middle = chord.root + tune.up - 12;
        play( Tone::Pan, hertz( middle ), 0.045f, 0.3f, 0, 0.3f );
        play( Tone::Pan, hertz( middle + ( chord.minor ? 3 : 4 ) ), 0.045f, 0.3f, 0, 0.45f );
        play( Tone::Pan, hertz( middle + 7 ), 0.045f, 0.3f, 0, 0.6f );
    }

    const float drums = tune.drums;
    if ( beat == 0 || beat == 4 ) play( Tone::Drum, 62, 0.4f * drums, 0.2f, -110 );
    if ( beat == 3 || beat == 7 ) play( Tone::Drum, 210, 0.13f * drums, 0.16f, -90, -0.4f );
    if ( beat == 6 ) play( Tone::Drum, 300, 0.12f * drums, 0.12f, -120, -0.4f );
    play( Tone::Shaker, 0, ( beat % 2 ? 0.05f : 0.028f ) * drums, 0.06f, 0, 0.35f );
}

void Sound::fill( int16_t* out, size_t frames ) {
    if ( !out ) return;
    const int wanted = std::clamp( tune_.load(), 0, 6 );
    if ( wanted != now_ ) {
        now_ = wanted;
        step_ = left_ = 0;
    }
    play_effects( events_.exchange( 0 ) );
    const bool silent = paused_.load() || muted_.load(), band = band_.load();
    if ( !band ) step_ = left_ = 0;

    for ( size_t i = 0; i < frames; ++i ) {
        // Fade in a few milliseconds, so that it never cracks. Then stand still.
        open_ += silent ? -0.004f : 0.004f;
        open_ = std::clamp( open_, 0.0f, 1.0f );
        if ( silent && open_ <= 0 ) {
            out[i * 2] = out[i * 2 + 1] = 0;
            continue;
        }

        if ( band && left_-- <= 0 ) {
            left_ = int( RATE * 30 / float( TUNES[now_].beats ) );
            play_step();
            ++step_;
        }
        since_mango_ = std::min( since_mango_ + 1, int( RATE ) );

        float left = 0, right = 0;
        for ( Voice& v : voices_ ) {
            if ( v.tone == Tone::None ) continue;
            if ( v.wait > 0 ) {
                --v.wait;
                continue;
            }

            float value = 0;
            v.phase += v.step;
            if ( v.phase >= 1 ) v.phase -= std::floor( v.phase );
            const float angle = v.phase * TURN;
            switch ( v.tone ) {
            case Tone::Pan:
                // The metal rings bright at first, round after that.
                value = std::sin( angle + v.bright * 1.5f * std::sin( angle * 2 ) + v.bright * v.bright * 0.9f * std::sin( angle * 3 ) );
                v.bright *= 0.99985f;
                break;
            case Tone::Bass: value = std::sin( angle ) + 0.35f * std::sin( angle * 2 ) + 0.12f * std::sin( angle * 3 ); break;
            case Tone::Drum: value = std::sin( angle ); break;
            case Tone::Chirp: value = std::sin( angle ) + 0.3f * std::sin( angle * 2 ); break;
            default: v.noise = v.noise * 1664525u + 1013904223u; value = float( v.noise >> 16 ) / 32768 - 1; break;
            }
            v.step = std::max( 20 / RATE, v.step + v.bend );
            value *= v.level;
            v.level *= v.fade;
            if ( v.level < 0.0004f ) v.tone = Tone::None;
            left += value * ( 1 - std::max( 0.0f, v.side ) );
            right += value * ( 1 + std::min( 0.0f, v.side ) );
        }

        // A little room, larger in the cave.
        const float back = echo_[echo_at_];
        echo_[echo_at_] = ( left + right ) * 0.5f + back * ( now_ == int( Theme::Cave ) ? 0.5f : 0.22f );
        echo_at_ = ( echo_at_ + 1 ) % echo_.size();
        const float room = back * ( now_ == int( Theme::Cave ) ? 0.42f : 0.16f );
        const auto soft = [&]( float value ) {
            value = value * 0.95f + room;
            value = value / ( 1 + std::fabs( value ) * 0.35f ) * open_ * 21000;
            return int16_t( std::lround( std::clamp( value, -32000.0f, 32000.0f ) ) );
        };
        out[i * 2] = soft( left );
        out[i * 2 + 1] = soft( right );
    }
}

} // namespace yuana
