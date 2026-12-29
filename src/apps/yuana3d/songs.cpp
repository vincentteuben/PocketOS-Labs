//
//  PocketOS Labs - YUANA 3D - the songs of the levels
//

// Includes
#include "songs.h"
#include <algorithm>
#include <cstring>
#include <new>

namespace yuana3d {

using namespace riddim::v2;
using riddim_live::Patch;

const SongText SONG_TEXTS[SONGS]{
    // The beach: steel pan over a lazy off beat.
    { "Bon Bini", 108, 3, "c d e f g a b",
        {
            { "BEGIN", "C F G C", "x.......x.......", "", "", "o.x.o.x.o.x.o.x.", "......o.......o.", "...o......o.....",
                "1-----5-8---5---", "....x-......x-..", "1.3.5.8.5.3.5.3.", { "", "", "", "" }, true },
            { "ZAND", "C F G C", "X..x..x.X..x..x.", "....x.......x...", "..x...x...x...x.", "o.x.o.x.o.x.o.x.", "......x.......xo", "...x..o...x.....",
                "1--5--8-1--5--8-", "..x-..x-..x-..x-", "",
                { "e5:2 r g5:2 r e5:2 c5:2 r:2 d5:2 e5:2", "f5:2 r a5:2 r f5:2 c5:2 r:2 e5:2 f5:2", "g5:2 r d5:2 r b4:2 d5:2 r:2 f5:2 d5:2", "e5:3 d5:3 c5:4 r:6" }, false },
            { "SCHELP", "C F G C", "X..x..x.X..x..x.", "....x.......x...", "..x...x...x...x.", "o.x.o.x.o.x.o.x.", "......x.......xo", "...x..o...x.....",
                "1--5--8-1--5--8-", "..x-..x-..x-..x-", "8.5.3.5.8.5.3.5.",
                { "e5:2 r g5:2 r e5:2 c5:2 r:2 d5:2 e5:2", "f5:2 r a5:2 r f5:2 c5:2 r:2 e5:2 f5:2", "g5:2 r b5:2 r a5:2 g5:2 r:2 f5:2 d5:2", "c5:3 e5:3 c5:4 r:6" }, true },
            { "GOLF", "Am F C G", "X..x..x.X..x..x.", "....X.......X..o", "..x...x...x...x.", "o.x.o.xxo.x.o.xx", "......x...x...xo", "...x..x...x..x..",
                "1--5--8-1--5--8-", "..x-..x-..x-..x-", "1.3.5.8.5.3.5.8.",
                { "a5:3 c6:3 a5:2 g5:4 e5:4", "f5:3 a5:3 f5:2 e5:4 c5:4", "e5:3 g5:3 c6:2 b5:4 g5:4", "d5:3 g5:3 b5:2 a5:2 g5:2 r:4" }, false },
            { "ZON", "Am F C G", "X..x..x.X..x..x.", "....X.......X..o", "..x...x...x...x.", "o.x.o.xxo.x.o.xx", "......x...x...xo", "...x..x...x..x..",
                "1--5--8-1--5--8-", "..x-..x-..x-..x-", "1.3.5.8.5.3.5.8.",
                { "a5:3 c6:3 a5:2 g5:4 e5:4", "f5:3 a5:3 f5:2 e5:4 c5:4", "e5:2 g5:2 c6:4 e6:4 d6:4", "d6:3 b5:3 g5:2 g5:2 a5:2 b5:4" }, true },
            { "SCHADUW", "F G Em Am", "x.......x.......", "", "......o.......o.", "o.x.o.x.o.x.o.x.", "x.....x...x.....", "...x..o......x..",
                "1-------5---8---", "x-----..x-----..", "1.5.8.5.3.5.8.5.",
                { "a5:6 g5:2 f5:4 c5:4", "b5:6 a5:2 g5:4 d5:4", "g5:6 e5:2 b4:4 e5:4", "c5:4 e5:4 a5:4 r:4" }, true },
        },
        "0123412534123412534123412534" },

    // The slide: fast, and the tune keeps tumbling down.
    { "Roetsj", 138, 0, "g a b c d e f#",
        {
            { "BEGIN", "G D Em C", "X...X...X...X...", "", "..o...o...o...o.", "oooooooooooooooo", "", "",
                "..1-..1-..1-..1-", "", "8.5.3.1.8.5.3.1.", { "", "", "", "" }, true },
            { "TRAP", "G D Em C", "X...X...X...X...", "....x.......x...", "..x...x...x...x.", "oxooxoxooxooxoxo", "", "..x..x....x..x..",
                "..1-..1-..1-..8-", "x-..x-..x-..x-..", "",
                { "g5 f#5 e5 d5 b4:2 d5:2 g5:2 b5:2 a5:2 g5:2", "f#5 e5 d5 c5 a4:2 d5:2 f#5:2 a5:2 g5:2 f#5:2", "e5 d5 c5 b4 g4:2 b4:2 e5:2 g5:2 f#5:2 e5:2", "c5:2 e5:2 g5:2 c6:2 b5:2 a5:2 g5:2 r:2" }, false },
            { "BOCHT", "G D C D", "X...X...X...X...", "....x.......x...", "..x...x...x...x.", "o.x.o.xxo.x.o.xx", "", "..x..x....x..x..",
                "..1-..1-..1-..8-", "x-..x-..x-..x-..", "8.5.3.1.8.5.3.1.",
                { "g5 f#5 e5 d5 b4:2 d5:2 g5:2 b5:2 a5:2 g5:2", "f#5 e5 d5 c5 a4:2 d5:2 f#5:2 a5:2 g5:2 f#5:2", "c6:2 b5:2 a5:2 g5:2 f#5:2 e5:2 d5:2 r:2", "d5:2 f#5:2 a5:2 d6:2 c6:2 a5:2 f#5:2 r:2" }, true },
            { "SUIZEN", "Em C G D", "X...X...X...X...", "....X.......X...", "..X...X...X...X.", "o.x.o.xxo.x.o.xx", "..............xx", "..x..x....x..x..",
                "1.1-8.1-1.1-8.1-", "x--x--x-x-----x-", "1.5.8.5.3.5.8.5.",
                { "b5:6 g5:2 e5:4 g5:4", "c6:6 g5:2 e5:4 g5:4", "d6:6 b5:2 g5:4 b5:4", "a5:4 b5:2 a5:2 f#5:4 d5:4" }, false },
            { "PLONS", "Em C G D", "X...X...X...X...", "....X.......X...", "..X...X...X...X.", "o.x.o.xxo.x.o.xx", "..............xx", "..x..x....x..x..",
                "1.1-8.1-1.1-8.1-", "x--x--x-x-----x-", "1.5.8.5.3.5.8.5.",
                { "b5:6 g5:2 e5:4 g5:4", "c6:6 g5:2 e5:4 g5:4", "d6:4 e6:2 d6:2 b5:4 g5:4", "f#5:2 g5:2 a5:2 b5:2 c6:2 d6:2 e6:2 f#6:2" }, true },
            { "OMHOOG", "C D Em D", "X.......X.......", "", "..o...o...o...o.", "o.o.o.o.o.o.o.o.", "x.....x.....x...", "...x......x.....",
                "1---1---1---1---", "x-------x-------", "1.3.5.8.1.3.5.8.",
                { "e5:4 g5:4 c6:8", "f#5:4 a5:4 d6:8", "g5:4 b5:4 e6:8", "f#6:4 d6:4 a5:4 f#5:4" }, true },
        },
        "0123412534123412534123412534" },

    // The lianas: hand drums, wood and a flute that swings from note to note.
    { "Liaan", 100, 6, "d e f g a bb c",
        {
            { "BEGIN", "Dm C Bb C", "x.........x.....", "", "", "o.ooo.ooo.ooo.oo", "X..x..x...x..x..", "....o.xo....o.xo",
                "1-------5-------", "", "1..5..8.3..5..8.", { "", "", "", "" }, false },
            { "STAM", "Dm C Bb C", "X.....x...x.....", "....o.......x...", "", "o.xoo.xoo.xoo.xo", "X..x..x...x..x..", "....x.xo....x.xo",
                "1--1--5-..8-5-..", "", "1..5..8.3..5..8.",
                { "r:4 d5:2 f5:2 a5:6 g5:2", "e5:4 g5:4 c5:6 r:2", "r:4 d5:2 f5:2 bb5:6 a5:2", "g5:4 e5:4 c5:4 r:4" }, false },
            { "TAK", "Dm C Bb Dm", "X.....x...x.....", "....o.......x...", "", "o.xoo.xoo.xoo.xo", "X..x..x...x..x..", "....x.xo....x.xo",
                "1--1--5-..8-5-..", "......x-......x-", "1..5..8.3..5..8.",
                { "r:4 d5:2 f5:2 a5:4 d6:4", "c6:4 g5:2 a5:2 g5:6 r:2", "bb5:3 a5:3 g5:2 f5:4 d5:4", "d5:6 f5:2 a5:4 r:4" }, true },
            { "ZWAAI", "Gm Dm C Dm", "X..x..x.X..x..x.", "....x.......x..o", "......o.......o.", "o.xoo.x.o.x.o.x.", "X..x..x.X..x..x.", "..x...xx..x...xx",
                "1--1--5-1--1--8-", "..x-..x-..x-..x-", "1.35..8.1.35..8.",
                { "g5:3 bb5:3 d6:6 c6:2 bb5:2", "a5:3 f5:3 d5:6 r:4", "g5:3 c6:3 e6:6 d6:2 c6:2", "d6:6 a5:2 f5:4 r:4" }, false },
            { "SPRONG", "Gm Dm Bb C", "X..x..x.X..x..x.", "....x.......x..o", "......o.......o.", "o.xoo.x.o.x.o.x.", "X..x..x.X..x..x.", "..x...xx..x...xx",
                "1--1--5-1--1--8-", "..x-..x-..x-..x-", "1.35..8.1.35..8.",
                { "g5:3 bb5:3 d6:6 c6:2 bb5:2", "a5:3 d6:3 f6:6 r:4", "d6:3 f6:3 d6:2 bb5:4 f5:4", "e5:2 g5:2 c6:2 e6:2 d6:4 c6:4" }, true },
            { "BLAD", "Bb F Gm Am", "x...............", "", "", "o...o...o...o...", "x.....x.........", "....o.......o.o.",
                "1-----------5---", "x---------------", "1..3..5...8..5..",
                { "d6:6 c6:2 bb5:8", "a5:6 g5:2 f5:8", "bb5:4 a5:4 g5:4 d5:4", "e5:4 a5:4 c6:4 r:4" }, true },
        },
        "0123412534123412534123412" },

    // The run: she hears the lighthouse calling.
    { "Naar de Vuurtoren", 152, 0, "a b c d e f g",
        {
            { "BEGIN", "Am F C G", "X...X...X...X...", "", "..x...x...x...x.", "o.o.o.o.o.o.o.o.", "", "",
                "1.1.1.1.1.1.1.1.", "", "1.5.8.5.1.5.8.5.", { "", "", "", "" }, true },
            { "PAD", "Am F C G", "X...X...X...X...", "....X.......X...", "..x...x...x...x.", "oxoxoxoxoxoxoxox", "", "...x..x....x..x.",
                "1.1.8.1.1.1.8.1.", "x-....x-....x-..", "",
                { "a5:3 e5:3 a5:2 b5:2 c6:4 b5:2", "a5:3 f5:3 a5:2 c6:2 a5:4 g5:2", "g5:3 e5:3 g5:2 c6:2 e6:4 d6:2", "d6:3 b5:3 g5:2 a5:2 b5:4 r:2" }, false },
            { "KLIF", "Am F C Em", "X...X...X...X...", "....X.......X...", "..x...x...x...x.", "oxoxoxoxoxoxoxox", "", "...x..x....x..x.",
                "1.1.8.1.1.1.8.1.", "x-....x-....x-..", "1.5.8.5.1.5.8.5.",
                { "a5:3 e5:3 a5:2 b5:2 c6:4 b5:2", "a5:3 f5:3 a5:2 c6:2 a5:4 g5:2", "g5:3 e5:3 g5:2 c6:2 e6:4 d6:2", "b5:3 g5:3 b5:2 e6:4 d6:2 r:2" }, true },
            { "LICHT", "F G Am Em", "X...X...X...X..x", "....X.......X..o", "..X...X...X...X.", "o.x.o.xxo.x.o.xx", "..........x..x..", "...x..x....x..x.",
                "1.1.8.1.1.1.8.1.", "x--x--x-..x-....", "1.5.8.5.3.5.8.5.",
                { "c6:6 a5:2 f5:4 a5:4", "d6:6 b5:2 g5:4 b5:4", "e6:6 c6:2 a5:4 c6:4", "b5:4 e6:4 b5:4 g5:4" }, false },
            { "BAAK", "F G C G", "X...X...X...X..x", "....X.......X..o", "..X...X...X...X.", "o.x.o.xxo.x.o.xx", "..........x..x..", "...x..x....x..x.",
                "1.1.8.1.1.1.8.1.", "x--x--x-..x-....", "1.5.8.5.3.5.8.5.",
                { "c6:6 a5:2 f5:4 a5:4", "d6:6 b5:2 g5:4 b5:4", "e6:4 g6:4 e6:4 c6:4", "d6:4 b5:2 d6:2 g6:4 r:4" }, true },
            { "WIND", "F C Dm G", "X.......X.......", "", "..o...o...o...o.", "o.o.o.o.o.o.o.o.", "x..x..x.........", "..........x..x..",
                "1-------1-------", "x-------x-------", "1.3.5.8.5.3.5.8.",
                { "a5:8 c6:8", "g5:8 e6:8", "f6:6 e6:2 d6:4 a5:4", "b5:4 d6:4 g6:4 r:4" }, true },
        },
        "0123412534123412534123412534" },
};

int read_note( const char*& text ) {
    static constexpr int NOTES[7]{ 9, 11, 0, 2, 4, 5, 7 }; // From A.
    const char letter = char( *text | 32 );
    if ( letter < 'a' || letter > 'g' ) return -1;
    int note = NOTES[letter - 'a'];
    ++text;
    if ( *text == '#' ) ++note, ++text;
    else if ( *text == 'b' ) --note, ++text;
    return ( note + 12 ) % 12;
}

namespace {

constexpr int BARS = 4, BAR = 16;

enum Lane { Kick, Snare, Hat, Shaker, Low, High, Bass, Chord1, Chord2, Chord3, Pluck, Lead, LANES };
static_assert( LANES == SongStore::channel_capacity, "every track of RIDDIM is used" );
constexpr const char* LANE_NAMES[LANES]{ "KICK", "SNARE", "HAT", "SHAKER", "LOW DRUM", "HIGH DRUM", "BASS", "CHORD 1", "CHORD 2", "CHORD 3", "PLUCK", "LEAD" };

struct Setting { riddim_live::Param what; float value; };

Patch changed( Patch patch, std::initializer_list<Setting> settings ) {
    for ( const Setting& s : settings ) patch.set( s.what, s.value );
    return patch;
}

// The instruments. Each is the one synth of RIDDIM with other knobs.
Patch instrument( int song, int lane ) {
    using namespace riddim_live;
    constexpr Param Mix = riddim_live::Mix; // Not the mixer of a track.
    const bool fast = song == 1 || song == 3, jungle = song == 2;
    const Patch blank = init_patch();
    switch ( lane ) {
    case Kick:
        return fast ? changed( drum_patch( 0 ), { { Pitch, 32 }, { Drive, 1.6f }, { Decay, 230 }, { Gate, 250 } } )
                    : changed( drum_patch( 0 ), { { Pitch, 20 }, { PitchDecay, 26 }, { Drive, 0.5f }, { Decay, 210 }, { Gate, 230 } } );
    case Snare:
        if ( fast ) return changed( drum_patch( 1 ), { { Decay, 140 }, { Cutoff, 2900 } } );
        return changed( drum_patch( 1 ), { { Frequency, jungle ? 880.0f : 1150.0f }, { Noise, 0.42f }, { Bursts, 1 }, { Decay, 80 }, { Cutoff, 3000 }, { Drive, 0.25f } } );
    case Hat: return changed( drum_patch( 2 ), { { Decay, fast ? 170.0f : 120.0f }, { Gate, 180 }, { Pan, 0 } } );
    case Shaker: return changed( drum_patch( 3 ), { { FM, 0 }, { Noise, 1 }, { Attack, fast ? 3.0f : 9.0f }, { Decay, fast ? 45.0f : 62.0f }, { Pan, 0 } } );
    case Low: return changed( Patch(), { { Frequency, 104 }, { Pitch, 9 }, { PitchDecay, 28 }, { Attack, 1 }, { Decay, 260 }, { Noise, 0.03f }, { Cutoff, 2600 }, { Drive, 0.6f }, { Gate, 270 } } );
    case High: return changed( Patch(), { { Frequency, jungle ? 262.0f : 310.0f }, { Pitch, 5 }, { PitchDecay, 16 }, { Attack, 1 }, { Decay, 130 }, { Noise, 0.05f }, { Cutoff, 4200 }, { Drive, 0.4f }, { Gate, 140 } } );
    case Bass:
        // The upper tones let a small speaker follow the bass too.
        return fast ? changed( blank, { { WaveA, 2 }, { WaveB, 3 }, { Mix, 0.35f }, { Ratio, 1 }, { Detune, 6 }, { Attack, 2 }, { Decay, 170 }, { Sustain, 0.4f }, { Release, 40 }, { Cutoff, 900 }, { Resonance, 0.25f }, { Drive, 1.4f } } )
                    : changed( blank, { { WaveA, 1 }, { WaveB, 0 }, { Mix, 0.25f }, { Ratio, 2 }, { FM, 0.5f }, { FMColor, 0.1f }, { Attack, 3 }, { Decay, 260 }, { Sustain, 0.5f }, { Release, 70 }, { Cutoff, 1100 }, { Drive, 0.8f } } );
    case Chord1:
    case Chord2:
    case Chord3:
        if ( fast ) return changed( blank, { { WaveA, 2 }, { WaveB, 2 }, { Mix, 0.5f }, { Ratio, 1 }, { Detune, 11 }, { Attack, 5 }, { Decay, 220 }, { Sustain, 0.4f }, { Release, 90 }, { Cutoff, 3000 }, { Resonance, 0.12f }, { Drive, 0.2f } } );
        if ( jungle ) return changed( blank, { { WaveA, 1 }, { WaveB, 0 }, { Mix, 0.4f }, { Ratio, 1 }, { Detune, 7 }, { Attack, 40 }, { Decay, 500 }, { Sustain, 0.6f }, { Release, 260 }, { Cutoff, 1800 } } );
        return changed( blank, { { WaveA, 0 }, { WaveB, 1 }, { Mix, 0.22f }, { Ratio, 3.01f }, { FM, 1.5f }, { FMColor, 0.06f }, { Attack, 3 }, { Decay, 150 }, { Sustain, 0.1f }, { Release, 130 }, { Cutoff, 3400 } } );
    case Pluck:
        if ( fast ) return changed( blank, { { WaveA, 3 }, { WaveB, 1 }, { Mix, 0.4f }, { Ratio, 2 }, { Attack, 2 }, { Decay, 110 }, { Sustain, 0.05f }, { Release, 70 }, { Cutoff, 2600 }, { Resonance, 0.2f } } );
        // Wood: a marimba.
        return changed( blank, { { Ratio, 3.93f }, { FM, 1.1f }, { FMColor, 0 }, { Attack, 1 }, { Decay, 240 }, { Sustain, 0 }, { Release, 160 }, { Cutoff, 6000 } } );
    default:
        if ( jungle ) // A flute with some breath.
            return changed( blank, { { WaveB, 1 }, { Mix, 0.35f }, { Ratio, 2 }, { Noise, 0.05f }, { Attack, 38 }, { Decay, 300 }, { Sustain, 0.75f }, { Release, 130 }, { Cutoff, 4200 }, { LfoRate, 5.2f }, { LfoDepth, 0.13f } } );
        if ( song == 3 ) // Bright and wide, for the open sea.
            return changed( blank, { { WaveA, 2 }, { WaveB, 3 }, { Mix, 0.4f }, { Ratio, 1 }, { Detune, 9 }, { Attack, 6 }, { Decay, 260 }, { Sustain, 0.55f }, { Release, 130 }, { Cutoff, 5200 }, { Drive, 0.5f }, { LfoRate, 5.5f }, { LfoDepth, 0.08f } } );
        if ( song == 1 )
            return changed( blank, { { WaveA, 3 }, { WaveB, 0 }, { Mix, 0.35f }, { Ratio, 2 }, { FM, 0.3f }, { Attack, 2 }, { Decay, 200 }, { Sustain, 0.35f }, { Release, 100 }, { Cutoff, 4200 } } );
        // A steel pan: the metal rings bright at first, round after that.
        return changed( blank, { { WaveB, 0 }, { Mix, 0.18f }, { Ratio, 2.005f }, { FM, 1.9f }, { FMColor, 0.12f }, { Attack, 2 }, { Decay, 620 }, { Sustain, 0.06f }, { Release, 260 }, { Cutoff, 7500 } } );
    }
}

// In hundredths of a decibel, and from -1000 left to 1000 right.
constexpr int GAINS[SONGS][LANES]{
    { -250, -250, -800, -900, -450, -450, -400, -600, -600, -600, -650, -100 },
    { -250, -250, -1000, -900, -500, -650, -350, -950, -950, -950, -900, -300 },
    { -250, -250, -800, -900, -250, -250, -400, -650, -650, -650, -450, -200 },
    { -250, -250, -1000, -900, -500, -650, -350, -950, -950, -950, -900, -400 },
};
constexpr int SIDES[LANES]{ 0, 0, 180, -350, -300, 350, 0, -450, 0, 450, -250, 120 };

struct Writer {
    SongStore& song;
    ChannelId channels[LANES]{};
    int swing = 0;
    bool good = true;

    void check( bool fine ) { good = good && fine; }

    void put( PatternId to, int lane, int step, int length, int pitch, int loud ) {
        const Tick tick = Tick( step * int( ticks_per_step ) + ( step % 2 ? swing : 0 ) );
        const Tick end = std::min<Tick>( Tick( ( step + length ) * int( ticks_per_step ) ), Tick( BARS * BAR ) * ticks_per_step );
        check( song.putEvent( to, { channels[lane], tick, EventType::Note, uint8_t( pitch ), uint8_t( loud ), end - tick } ) == Result::Ok );
    }

    // Calls note( step, length, character ) for a line that repeats.
    template <class Note> void line( const char* text, Note note ) {
        const int size = int( std::strlen( text ) );
        if ( !size ) return;
        check( size == BAR );
        if ( size != BAR ) return;
        for ( int i = 0; i < BAR; ++i ) {
            if ( text[i] == '.' || text[i] == '-' ) continue;
            int length = 1;
            while ( i + length < BAR && text[i + length] == '-' ) ++length;
            note( i, length, text[i] );
        }
    }

    void drum( PatternId to, int lane, const char* text, int first ) {
        line( text, [&]( int i, int, char c ) {
            check( c == 'o' || c == 'x' || c == 'X' );
            put( to, lane, first + i, 1, 60, c == 'X' ? 120 : c == 'x' ? 96 : 58 );
        } );
    }

    void part( const Part& p, PatternId to ) {
        const char* chords = p.chords;
        for ( int bar = 0; bar < BARS; ++bar ) {
            const int first = bar * BAR;
            while ( *chords == ' ' ) ++chords;
            const int root = read_note( chords );
            const bool minor = *chords == 'm';
            chords += minor;
            check( root >= 0 && ( *chords == ' ' || !*chords ) );
            if ( root < 0 ) return;
            const int tones[4]{ root, root + ( minor ? 3 : 4 ), root + 7, root + 12 };

            drum( to, Kick, p.kick, first );
            drum( to, Snare, p.fill && bar == BARS - 1 ? "....x..x..xoxxXX" : p.snare, first );
            drum( to, Hat, p.hat, first );
            drum( to, Shaker, p.shaker, first );
            drum( to, Low, p.low, first );
            drum( to, High, p.high, first );

            const auto tone = [&]( char c ) {
                const char* found = std::strchr( "1358", c );
                check( found != nullptr );
                return found ? tones[found - "1358"] : root;
            };
            line( p.bass, [&]( int i, int length, char c ) {
                const int low = root > 7 ? 24 : 36; // The lowest root is G sharp of 52 Hz.
                put( to, Bass, first + i, length, low + tone( c ), 108 );
            } );
            line( p.stab, [&]( int i, int length, char ) {
                // The three notes stay near each other from chord to chord.
                for ( int k = 0; k < 3; ++k ) put( to, Chord1 + k, first + i, length, 57 + ( tones[k] + 3 ) % 12, 92 );
            } );
            line( p.pluck, [&]( int i, int length, char c ) { put( to, Pluck, first + i, length, 60 + tone( c ), i % 4 ? 82 : 100 ); } );
            melody( to, p.lead[bar], first );
        }
        check( !*chords );
    }

    void melody( PatternId to, const char* text, int first ) {
        int at = 0;
        while ( *text ) {
            if ( *text == ' ' ) {
                ++text;
                continue;
            }
            int pitch = -1;
            if ( *text == 'r' ) ++text;
            else {
                const int note = read_note( text );
                check( note >= 0 && *text >= '3' && *text <= '7' );
                if ( !good ) return;
                pitch = note + 12 * ( *text++ - '0' + 1 );
            }
            int length = 0;
            if ( *text == ':' )
                for ( ++text; *text >= '0' && *text <= '9'; ++text ) length = length * 10 + *text - '0';
            else length = 1;
            check( length > 0 && at + length <= BAR && ( !*text || *text == ' ' ) );
            if ( !good ) return;
            if ( pitch >= 0 ) put( to, Lead, first + at, length, pitch, at % 8 ? 98 : 112 );
            at += length;
        }
        check( at == 0 || at == BAR );
    }
};

} // namespace

bool write_song( int number, SongStore& out ) {
    if ( number < 0 || number >= SONGS ) return false;
    const SongText& text = SONG_TEXTS[number];
    out.~SongStore();
    new ( &out ) SongStore();
    Writer w{ out };
    w.swing = text.swing;

    Name name;
    w.check( name.assign( text.title ) );
    w.check( out.setName( name ) == Result::Ok && out.setBpm( uint16_t( text.beats ) ) == Result::Ok );
    w.check( out.setMaster( { -400, false } ) == Result::Ok );
    for ( int i = 0; i < LANES; ++i ) {
        Instrument synth;
        InstrumentId id;
        w.check( synth.name.assign( LANE_NAMES[i] ) );
        synth.synth = makeLivePatch( instrument( number, i ) );
        w.check( out.addInstrument( synth, id ) == Result::Ok );
        Channel channel;
        channel.name = synth.name;
        channel.instrument = id;
        channel.mix.gain_centidb = int16_t( GAINS[number][i] );
        channel.mix.pan_permille = int16_t( SIDES[i] );
        w.check( out.addChannel( channel, w.channels[i] ) == Result::Ok );
    }

    PatternId parts[SONG_PARTS];
    for ( int i = 0; i < SONG_PARTS; ++i ) {
        Pattern pattern;
        w.check( pattern.name.assign( text.parts[i].name ) );
        pattern.steps = BARS * BAR;
        w.check( out.addPattern( pattern, parts[i] ) == Result::Ok );
        if ( w.good ) w.part( text.parts[i], parts[i] );
    }
    for ( const char* c = text.order; *c && w.good; ++c ) {
        w.check( *c >= '0' && *c < '0' + SONG_PARTS );
        if ( w.good ) w.check( out.insertOrder( out.orderCount(), { parts[*c - '0'], 1 } ) == Result::Ok );
    }
    return w.good && validateSong( out ) == Result::Ok;
}

} // namespace yuana3d
