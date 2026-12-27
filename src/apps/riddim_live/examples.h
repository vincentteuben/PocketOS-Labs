//
//  PocketOS Labs - original RIDDIM factory songs
//  All notes, envelopes and oscillator patches are native project data.
//
#pragma once

#include "v2/song_store.h"
#include <new>

namespace riddim_live {
namespace factory {
using namespace riddim::v2;

enum SongId { Reggae, Disco, Euphoric, Raw, French, OriginalGroove, Count };
struct SongInfo { const char* title; const char* button; unsigned bpm; };
inline constexpr SongInfo songs[] = {
    { "Palm Shade", "ACOUSTIC REGGAE", 84 },
    { "Mirrorball Circuit", "FUNKY DISCO HOUSE", 124 },
    { "Skyline in Amber", "EUPHORIC HARDSTYLE", 150 },
    { "Iron Pulse", "RAW HARDSTYLE", 155 },
    { "Voltage Rush", "RAW FRENCHCORE", 200 },
    { "RIDDIM", "ORIGINAL GROOVE", 132 }
};
inline constexpr unsigned track_count = 9;

// Separate saved copies; factory data itself is immutable.
inline const char* projectPath( unsigned n ) {
    constexpr const char* paths[] = { "apps/riddim-v2.project", "apps/riddim-slot2.project",
        "apps/riddim-slot3.project", "apps/riddim-slot4.project", "apps/riddim-slot5.project",
        "apps/riddim-slot6.project" };
    return n < Count ? paths[n] : paths[0];
}

inline Patch acoustic( unsigned part ) {
    Patch p = init_patch();
    p.set( WaveA, part == 0 ? 1 : 0 ); p.set( WaveB, part == 0 ? 0 : 1 );
    p.set( Mix, .22f ); p.set( Ratio, part == 0 ? 2 : 3.01f );
    p.set( FM, part == 0 ? .25f : 1.65f ); p.set( FMColor, .06f );
    p.set( Attack, 3 ); p.set( Decay, part == 0 ? 240 : 135 );
    p.set( Sustain, part == 0 ? .46f : .07f ); p.set( Release, part == 0 ? 95 : 135 );
    p.set( Cutoff, part == 0 ? 850 : 3300 ); p.set( Level, part == 0 ? .8f : .54f );
    return p;
}

inline Patch electronic( unsigned genre, unsigned part ) {
    Patch p = init_patch();
    const bool hard = genre >= Euphoric, aggressive = genre >= Raw;
    p.set( WaveA, part == 0 ? 1 : 2 ); p.set( WaveB, part == 0 ? 0 : 2 );
    p.set( Mix, part == 0 ? .38f : .46f ); p.set( Ratio, part == 0 ? 1 : 1.008f );
    p.set( Detune, part == 0 ? 0 : ( part == 3 ? 17 : -12 ) );
    p.set( FM, part == 0 ? .45f : 0 ); p.set( Attack, part == 3 && hard ? 12 : 3 );
    p.set( Decay, hard ? 290 : 160 ); p.set( Sustain, hard ? .58f : .33f );
    p.set( Release, part == 0 ? 42 : hard ? 135 : 95 );
    p.set( Cutoff, part == 0 ? 1250 : hard ? 8200 : 4200 );
    p.set( Resonance, part == 0 ? .16f : .12f ); p.set( Drive, hard ? 1.3f : .3f );
    p.set( Level, part == 0 ? .78f : .50f );
    if ( aggressive && part == 3 ) {
        // Original inharmonic metallic screech; note pitches are not a sample.
        p.set( WaveA, 0 ); p.set( WaveB, 3 ); p.set( Ratio, genre == Raw ? 3.17f : 2.71f );
        p.set( FM, 4.8f ); p.set( FMColor, .85f ); p.set( Noise, .11f );
        p.set( Pitch, 17 ); p.set( PitchDecay, 44 ); p.set( LfoRate, 9 );
        p.set( LfoDepth, .9f ); p.set( Drive, 5 ); p.set( Cutoff, 5800 );
        p.set( Resonance, .65f ); p.set( Release, 72 );
    }
    return p;
}

inline Patch percussion( unsigned genre, unsigned lane ) {
    Patch p = drum_patch( lane );
    if ( genre == Reggae ) {
        if ( lane == 0 ) { p.set( Pitch, 20 ); p.set( PitchDecay, 24 ); p.set( Drive, .35f ); p.set( Decay, 240 ); }
        if ( lane == 1 ) { p.set( Frequency, 1150 ); p.set( Noise, .42f ); p.set( Bursts, 1 );
            p.set( Decay, 75 ); p.set( Cutoff, 3000 ); p.set( Drive, .25f ); }
        if ( lane >= 2 ) { p.set( Level, .34f ); p.set( Decay, lane == 2 ? 195 : 50 ); }
    } else if ( genre == Disco ) {
        if ( lane == 0 ) { p.set( Frequency, 49 ); p.set( Pitch, 28 ); p.set( Drive, 1.2f ); }
        if ( lane == 1 ) { p.set( Decay, 135 ); p.set( Cutoff, 3200 ); }
    } else {
        if ( lane == 0 ) {
            // Distorted pitched tail is tuned by the sequencer; no kick sample.
            p.set( Pitched, 1 ); p.set( WaveB, 1 ); p.set( Mix, .32f ); p.set( Ratio, 2.01f );
            p.set( FM, genre == Euphoric ? .8f : 2.4f ); p.set( FMColor, .35f );
            p.set( Pitch, genre == French ? 44 : 39 ); p.set( PitchDecay, genre == French ? 17 : 30 );
            p.set( Decay, genre == French ? 225 : 340 ); p.set( Sustain, .15f );
            p.set( Release, 45 ); p.set( Drive, genre == Euphoric ? 3.8f : 7.4f );
            p.set( Cutoff, genre == French ? 3200 : 2300 ); p.set( Level, .95f );
        }
        if ( lane == 1 ) { p.set( Decay, 105 ); p.set( Drive, 1.15f ); }
        if ( lane >= 2 ) p.set( Decay, lane == 2 ? 230 : 47 );
    }
    return p;
}

struct Builder {
    SongStore& store;
    ChannelId channels[track_count]{};
    bool ok = true;

    void check( Result r ) { ok &= r == Result::Ok; }
    void track( unsigned lane, const char* title, Patch patch, int gain, int pan, int preset = -1 ) {
        Instrument inst{}; InstrumentId id{}; inst.name.assign( title ); inst.synth = makeLivePatch( patch, preset );
        check( store.addInstrument( inst, id ) );
        Channel ch{}; ch.name = inst.name; ch.instrument = id; ch.mix.gain_centidb = int16_t( gain );
        ch.mix.pan_permille = int16_t( pan ); check( store.addChannel( ch, channels[lane] ) );
    }
    PatternId pattern( const char* title, unsigned steps ) {
        Pattern p{}; PatternId id{}; p.name.assign( title ); p.steps = uint16_t( steps );
        check( store.addPattern( p, id ) ); return id;
    }
    void note( PatternId p, unsigned lane, unsigned step, unsigned pitch, unsigned velocity,
               unsigned length = 1, unsigned offset = 0 ) {
        Pattern part{}; check( findPattern( store, p, part ) );
        const Tick tick = step * ticks_per_step + offset;
        if ( tick >= part.lengthTicks() ) { ok = false; return; }
        const Tick gate = std::min( Tick( length * ticks_per_step ), part.lengthTicks() - tick );
        check( store.putEvent( p, { channels[lane], tick, EventType::Note, uint8_t( pitch ),
            uint8_t( velocity ), gate } ) );
    }
    void order( PatternId p, unsigned repeat ) {
        check( store.insertOrder( store.orderCount(), { p, uint8_t( repeat ) } ) );
    }
};

// Five original harmonic cycles, expressed as MIDI roots and chord quality.
// Each section spans four bars; chord voices occupy three independent tracks
// because RIDDIM cells are monophonic per track/tick. This stays editable.
struct Harmony { uint8_t root; bool minor; };
inline constexpr Harmony chords[5][4] = {
    {{43,false},{48,false},{45,true},{50,false}}, // G C Am D
    {{45,true},{41,false},{48,false},{43,false}}, // Am F C G
    {{42,true},{38,false},{45,false},{40,false}}, // F#m D A E
    {{41,true},{37,false},{43,false},{40,true}},  // Fm Db G Em
    {{46,true},{42,false},{37,false},{44,false}}  // Bbm Gb Db Ab
};

// A different original sixteenth-note motif for every genre. -1 is a rest;
// degrees 0,1,2 index the chord tones, 3 is the upper root, 4 the upper fifth.
inline constexpr int motifs[5][16] = {
    {-1,-1,2,-1,-1,1,-1,0,-1,-1,3,-1,2,-1,-1,1},
    {0,-1,-1,2,-1,3,-1,1,-1,2,-1,4,3,-1,1,-1},
    {3,-1,2,1,3,-1,4,-1,2,-1,1,0,1,-1,2,-1},
    {0,-1,-1,3,-1,2,-1,-1,0,3,-1,-1,4,-1,1,-1},
    {3,-1,1,2,-1,4,3,-1,2,-1,0,2,1,-1,3,-1}
};

inline bool build( SongStore& out, unsigned genre, SampleId& kick ) {
    if ( genre >= Count ) return false;
    // The target is detached scratch storage (or the initial empty song).
    out.~SongStore(); new ( &out ) SongStore();
    Builder b{ out }; Name name{}; name.assign( songs[genre].title );
    b.check( out.setName( name ) ); b.check( out.setBpm( uint16_t( songs[genre].bpm ) ) );
    Master m{}; m.gain_centidb = genre == OriginalGroove ? -194 : -80;
    b.check( out.setMaster( m ) );
    Sample sample{}; sample.name.assign( "Kick.wav" ); sample.asset.assign( "builtin:kick" );
    sample.frames = 7680; sample.sample_rate = 16000; sample.channels = 1;
    b.check( out.addSample( sample, kick ) ); // available to the sampler, never used by factory tracks

    if ( genre == OriginalGroove ) {
        const auto p = b.pattern( "P01", 16 );
        constexpr uint16_t masks[] = { 0x1111, 0x0101, 0x4444, 0xffff };
        for ( unsigned i = 0; i < 4; ++i ) {
            b.track( i, drums[i], drum_patch( i ), 0, 0, int( i ) );
            for ( unsigned s = 0; s < 16; ++s ) if ( masks[i] & ( 1u << s ) ) b.note( p, i, s, 60, 127 );
        }
        b.order( p, 1 ); return b.ok;
    }

    const bool reggae = genre == Reggae, disco = genre == Disco, hard = genre >= Euphoric;
    constexpr int drum_gains[] = { 20, -560, -1080, -1350 };
    for ( unsigned i = 0; i < 4; ++i )
        b.track( i, reggae && i == 1 ? "RIM / SNARE" : drums[i], percussion( genre, i ), drum_gains[i] + ( reggae ? 250 : 0 ), 0 );
    b.track( 4, reggae ? "ROUND BASS" : "SYNTH BASS", reggae ? acoustic( 0 ) : electronic( genre, 0 ), reggae ? 20 : -230, 0 );
    for ( unsigned i = 0; i < 3; ++i ) {
        constexpr const char* guitar[] = { "NYLON LOW", "NYLON MID", "NYLON HIGH" };
        constexpr const char* synth[] = { "CHORD LOW", "CHORD MID", "CHORD HIGH" };
        b.track( 5+i, reggae ? guitar[i] : synth[i], reggae ? acoustic( 1 ) : electronic( genre, 1+i%2 ),
            hard ? -1030 : reggae ? -430 : -680, ( int( i ) - 1 ) * 420 );
    }
    Patch lead = reggae ? acoustic( 1 ) : electronic( genre, 3 );
    if ( reggae ) { lead.set( Ratio, 2.01f ); lead.set( FM, .7f ); lead.set( Decay, 300 ); lead.set( Release, 220 ); }
    b.track( 8, reggae ? "MELODICA" : genre >= Raw ? "SCREECH" : disco ? "DISCO LEAD" : "SKY LEAD", lead, reggae ? -100 : -350, 160 );

    constexpr const char* sections[] = { "INTRO", "GROOVE", "BREAK", "CHORUS", "OUTRO" };
    PatternId ids[5]{};
    for ( unsigned section = 0; section < 5; ++section ) {
        const bool intro = section == 0, groove = section == 1, breakdown = section == 2,
                   chorus = section == 3, outro = section == 4;
        // Four bars per phrase; all four harmony positions, within the 256-event bound.
        ids[section] = b.pattern( sections[section], 64 );
        for ( unsigned bar = 0; bar < 4; ++bar ) {
            const unsigned h = ( bar + ( ( breakdown || chorus ) ? 2 : 0 ) ) % 4;
            const auto chord = chords[genre][h];
            const unsigned base = bar * 16;
            const unsigned bass = chord.root - 12;
            const unsigned tone[] = { unsigned( chord.root + 12 ), unsigned( chord.root + 12 + ( chord.minor ? 3 : 4 ) ),
                unsigned( chord.root + 19 ), unsigned( chord.root + 24 ), unsigned( chord.root + 31 ) };
            for ( unsigned s = 0; s < 16; ++s ) {
                const bool beat = s % 4 == 0, offbeat = s % 4 == 2;
                // Reggae one-drop; disco four-on-floor; distorted hard dance with fills.
                if ( !breakdown && ( reggae ? s == 8 || ( groove && s == 14 ) :
                    beat || ( chorus && genre >= Raw && bar % 2 == 1 && s == 15 ) ) )
                    b.note( ids[section], 0, base+s, hard ? bass : 60, 122, hard ? 3 : 2 );
                if ( !breakdown && !intro && ( reggae ? s == 8 : s == 4 || s == 12 ) )
                    b.note( ids[section], 1, base+s, 60, 112 );
                if ( !breakdown && !outro && offbeat ) b.note( ids[section], 2, base+s, 60, 87 );
                if ( !breakdown && ( disco || hard ? s%2 == 0 : s%4 == 0 || s%4 == 3 ) )
                    b.note( ids[section], 3, base+s, 60, s%4 ? 67 : 88, 1, reggae && s%4 == 3 ? 3 : 0 );
                if ( !breakdown && !intro ) {
                    if ( reggae && ( s == 0 || s == 3 || s == 7 || s == 10 || s == 14 ) )
                        b.note( ids[section], 4, base+s, bass + ( s == 7 ? 7 : s == 14 ? 12 : 0 ), 114, s == 0 ? 3 : 2 );
                    if ( disco && ( s == 0 || s == 3 || s == 6 || s == 8 || s == 11 || s == 14 ) )
                        b.note( ids[section], 4, base+s, bass + ( s == 3 || s == 11 ? 12 : s == 6 ? 7 : 0 ), 111, 2 );
                    if ( hard && offbeat ) b.note( ids[section], 4, base+s, bass + ( genre == French ? 12 : 0 ), 100, 2 );
                }
                const bool stab = reggae ? offbeat : disco ? s == 2 || s == 7 || s == 10 || s == 14 :
                    ( breakdown || intro ? s == 0 || s == 8 : s == 0 || s == 6 || s == 10 || s == 14 );
                if ( stab && ( !outro || bar < 3 ) ) for ( unsigned i = 0; i < 3; ++i )
                    b.note( ids[section], 5+i, base+s, tone[i], reggae ? 90 : 94,
                        reggae ? 1 : disco ? 2 : breakdown || intro ? 7 : 3, reggae ? 2+i : 0 );
                const int degree = motifs[genre][s];
                if ( degree >= 0 && ( chorus || ( groove && bar % 2 == 1 ) || ( breakdown && s%2 == 0 ) ) )
                    b.note( ids[section], 8, base+s, tone[degree] + ( hard ? 12 : 0 ), 103,
                        hard ? 2 : 1 );
            }
        }
    }
    b.order( ids[0], 1 ); b.order( ids[1], 2 ); b.order( ids[2], 1 );
    b.order( ids[3], 2 ); b.order( ids[1], 1 ); b.order( ids[3], 2 ); b.order( ids[4], 1 );
    return b.ok && validateSong( out ) == Result::Ok;
}
} // namespace factory
} // namespace riddim_live
