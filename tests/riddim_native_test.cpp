//
//  PocketOS Labs - RIDDIM native DSP FAST
//

// Includes
#include "../src/apps/riddim_live/synth.h"
#include <cassert>
#include <cstdio>
#include <vector>

using namespace riddim_live;

static std::vector<int16_t> collect( Engine& engine, unsigned blocks ) {
    std::vector<int16_t> pcm( size_t( blocks ) * 512 );

    for ( unsigned i = 0; i < blocks; ++i ) engine.render( pcm.data() + size_t( i ) * 512, 256 );
    return pcm;
}

static double rms( const std::vector<int16_t>& samples ) {
    double sum = 0;
    for ( auto v : samples ) sum += double( v ) * v;
    return sqrt( sum / samples.size() ) / 32768;
}

int main() {
    Engine e;
    assert( e.count() == 4 && e.bpm() == 132 );
    constexpr uint16_t masks[] = { 0x1111, 0x1010, 0x4444, 0xAAAA };
    std::vector<int16_t> drums_pcm[4];

    for ( unsigned i = 0; i < 4; ++i ) {
        assert( e.track( i ).steps == masks[i] );
        assert( e.track( i ).preset == int( i ) );
        Engine drum;
        drum.trigger( i );
        drums_pcm[i] = collect( drum, 120 );
        assert( rms( drums_pcm[i] ) > .001 );
        assert( rms( collect( drum, 20 ) ) < .001 );
    }

    for ( unsigned i = 0; i < 4; ++i )
        for ( unsigned j = i + 1; j < 4; ++j ) assert( drums_pcm[i] != drums_pcm[j] );

    // Every native bank patch comes from the same generated shared FM table.
    for ( unsigned p = 0; p < 128; ++p ) {
        Engine gm;
        gm.preset( 0, int( p + 4 ) );
        assert( gm.track( 0 ).patch[FM] == bank[p].fm[1] );
        assert( gm.track( 0 ).patch[Ratio] == bank[p].fm[0] );
        gm.trigger( 0 );
        assert( rms( collect( gm, 60 ) ) > .0005 );
    }

    Engine a, b;
    a.trigger( 2 );
    b.trigger( 2 );
    assert( collect( a, 5 ) == collect( b, 5 ) );
    b.set( 2, Cutoff, 800 );
    b.set( 2, Noise, .05f );
    assert( collect( a, 15 ) != collect( b, 15 ) );

    e.start();
    collect( e, 60 );
    const int step = e.step();
    e.set( 0, Frequency, 95 );
    e.preset( 1, 4 + 81 );
    assert( e.add() && e.playing() && e.step() == step );
    collect( e, 120 );
    assert( e.step() != step );

    while ( e.add() ) {}
    assert( e.count() == MAX_TRACKS );

    for ( unsigned i = 0; i < e.count(); ++i ) {
        e.set( i, Resonance, .92f );
        e.set( i, Drive, 8 );
        e.set( i, Pitch, 48 );
        e.set( i, Noise, .5f );
        for ( unsigned n = 0; n < MAX_VOICES + 1; ++n ) e.trigger( i );
    }

    assert( rms( collect( e, 30 ) ) < 1 );
    e.stop();
    collect( e, 400 );
    assert( !e.playing() && e.step() == -1 );
    assert( rms( collect( e, 10 ) ) == 0 );

    puts( "RIDDIM native DSP FAST PASS: PCM16 44100 stereo, 4 drums, 128 shared FM patches, active edits, clock continuity, 12x8 voice bound" );
    return 0;
}
