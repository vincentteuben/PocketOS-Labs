//
//  RIDDIM unified V2 + Live synthesis FAST acceptance
//

// Includes
#include "../src/apps/riddim_live/v2/player.h"
#include "../src/apps/riddim_live/v2/project_codec.h"
#include "fixtures/riddim_v2_project_v1.h"
#include <cassert>
#include <cmath>
#include <cfenv>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

namespace v2 = riddim::v2;
namespace live = riddim_live;

using namespace v2;

constexpr uint16_t default_masks[] = { 0x1111, 0x0101, 0x4444, 0xffff };

static double rms( const std::vector<int16_t>& pcm ) {
    double sum = 0;
    for ( auto x : pcm ) sum += double( x ) * x;
    return std::sqrt( sum / pcm.size() ) / 32768;
}

static std::vector<int16_t> render( ContinuousPlayer& player, unsigned frames ) {
    std::vector<int16_t> samples( frames * 2 );
    unsigned offset = 0;
    while ( offset < frames ) {
        const unsigned n = std::min( frames - offset, 256u );
        player.render( samples.data() + offset * 2, n );
        offset += n;
    }
    return samples;
}

struct DrumSong {
    SongStore song;
    ChannelId channels[4]{};
    InstrumentId instruments[4]{};
    PatternId pattern{};
    SampleId kick{};
    int16_t kick_pcm[7680]{};

    DrumSong() {
        assert( song.setBpm( 132 ) == Result::Ok );
        Sample sample{};
        sample.name.assign( "Kick.wav" );
        sample.asset.assign( "builtin:kick" );
        sample.frames = 7680;
        sample.sample_rate = 16000;
        assert( song.addSample( sample, kick ) == Result::Ok );
        // Sample fixture is not a default track; it exists solely for V2 sample tests.
        for ( unsigned n = 0; n < 7680; ++n )
            kick_pcm[n] = int16_t( 24000 * sinf( float( n ) * .11f ) * expf( -float( n ) / 1000 ) );
        Pattern p{};
        p.name.assign( "P01" );
        assert( song.addPattern( p, pattern ) == Result::Ok );
        assert( song.insertOrder( 0, { pattern, 1 } ) == Result::Ok );

        for ( unsigned track = 0; track < 4; ++track ) {
            Instrument instrument{};
            instrument.name.assign( live::drums[track] );
            instrument.synth = makeLivePatch( live::drum_patch( track ), int( track ) );
            assert( song.addInstrument( instrument, instruments[track] ) == Result::Ok );
            Channel channel{};
            channel.name = instrument.name;
            channel.instrument = instruments[track];
            assert( song.addChannel( channel, channels[track] ) == Result::Ok );
            for ( unsigned step = 0; step < 16; ++step )
                if ( default_masks[track] & ( 1u << step ) )
                    assert( song.putEvent( pattern, { channels[track], step * ticks_per_step,
                        EventType::Note, 60, 100, ticks_per_step } ) == Result::Ok );
        }
        assert( validateSong( song ) == Result::Ok );
    }

    Instrument instrument( unsigned track ) const {
        Instrument i{};
        assert( findInstrument( song, instruments[track], i ) == Result::Ok );
        return i;
    }

    static bool resolve( void* user, SampleId id, PcmAsset& asset ) {
        auto& self = *static_cast<DrumSong*>( user );
        if ( id != self.kick ) return false;
        asset = { self.kick_pcm, 7680, 16000, 1 };
        return true;
    }

    void prepare( ContinuousPlayer& player ) {
        player.setSampleResolver( resolve, this );
        assert( player.prepare( { 44100 }, song.limits(), {} ) == Result::Ok );
        assert( player.publish( song, 1 ) == Result::Ok );
        assert( player.request( { CommandType::PlayPattern, pattern } ) == Result::Ok );
    }
};


static void legacy_project() {
    SongStore song;
    ProjectCodec::Assets asset{};
    assert( ProjectCodec::decode( legacy_v2_project, sizeof legacy_v2_project, song, asset ) == Result::Ok );
    assert( song.bpm() == 141 && std::strcmp( song.name().value, "Legacy fixture" ) == 0 );
    assert( song.channelCount() == 3 && song.instrumentCount() == 3 && song.patternCount() == 2 && song.orderCount() == 2 );
    assert( song.master().gain_centidb == -321 && !song.master().mute );
    Instrument i{};
    assert( song.instrumentAt( 0, i ) == Result::Ok && i.type == InstrumentType::Synth && !i.synth.live );
    assert( i.synth.waveform == Waveform::Square && i.synth.cutoff_hz == 4444 && i.synth.resonance_permille == 421 );
    assert( i.synth.envelope.attack_ms == 17 && i.synth.envelope.decay_ms == 234 &&
        i.synth.envelope.sustain_permille == 789 && i.synth.envelope.release_ms == 555 );
    assert( song.instrumentAt( 1, i ) == Result::Ok && i.type == InstrumentType::Bank && i.bank.program == 12 );
    assert( std::strcmp( i.bank.bank.value, "RIDDIM.GM_MAP.V1" ) == 0 );
    assert( song.instrumentAt( 2, i ) == Result::Ok && i.type == InstrumentType::Sample );
    assert( i.sample.mode == SampleMode::Loop && i.sample.pitch_semitones == -12 && i.sample.gain_centidb == -1800 );
    assert( i.sample.sample == asset.import && asset.pcm_count == 4 && asset.rate == 22050 );
    int16_t out[4]{};
    ProjectCodec::copyPcm( legacy_v2_project, asset, out );
    assert( out[0] == -32768 && out[1] == 123 && out[2] == 32767 && out[3] == -1 );
    OrderEntry order{};
    assert( song.orderAt( 0, order ) == Result::Ok && order.repeats == 3 );
    assert( song.orderAt( 1, order ) == Result::Ok && order.repeats == 2 );
    std::vector<uint8_t> encoded( ProjectCodec::max_bytes );
    size_t bytes = 0;
    assert( ProjectCodec::encode( song, asset.kick, asset.import, out, 4, encoded.data(), encoded.size(), bytes ) == Result::Ok );
    assert( bytes == sizeof legacy_v2_project && std::memcmp( encoded.data(), legacy_v2_project, bytes ) == 0 );

    // Upgrade a single old synth, preserving the existing bank, sample and arrangement.
    assert( song.instrumentAt( 0, i ) == Result::Ok );
    auto patch = livePatch( i.synth );
    patch.set( live::FM, 2.75f );
    patch.set( live::LfoRate, 7.3f );
    patch.set( live::Highpass, .45f );
    i.synth = makeLivePatch( patch, -1 );
    assert( song.updateInstrument( i ) == Result::Ok );
    assert( ProjectCodec::encode( song, asset.kick, asset.import, out, 4, encoded.data(), encoded.size(), bytes ) == Result::Ok );
    assert( encoded[4] == 2 && encoded[5] == 0 );
    SongStore decoded;
    assert( ProjectCodec::decode( encoded.data(), bytes, decoded, asset ) == Result::Ok );
    assert( decoded.instrumentAt( 0, i ) == Result::Ok && i.synth.live && i.synth.preset == -1 );
    assert( livePatch( i.synth ).v == patch.v );
    assert( decoded.instrumentCount() == 3 && decoded.patternCount() == 2 && decoded.orderCount() == 2 );
    assert( decoded.instrumentAt( 1, i ) == Result::Ok && i.type == InstrumentType::Bank && i.bank.program == 12 );
    assert( decoded.instrumentAt( 2, i ) == Result::Ok && i.type == InstrumentType::Sample && i.sample.pitch_semitones == -12 );
    ProjectCodec::copyPcm( encoded.data(), asset, out );
    assert( out[0] == -32768 && out[1] == 123 && out[2] == 32767 && out[3] == -1 );
    assert( ProjectCodec::decode( encoded.data(), bytes - 1, decoded, asset ) != Result::Ok );
    encoded[bytes / 2] ^= 1;
    assert( ProjectCodec::decode( encoded.data(), bytes, decoded, asset ) != Result::Ok );
}


static std::vector<int16_t> voice( const SynthPatch& patch, uint32_t rate ) {
    SynthRuntime runtime;
    assert( runtime.prepare( { rate }, patch, 8 ) == Result::Ok );
    assert( runtime.noteOn( { 5 }, 60, 100, 0 ) == Result::Ok );
    std::vector<int16_t> pcm( rate );
    StereoFrame stereo[256]{};
    for ( unsigned offset = 0; offset < rate / 2; ) {
        const unsigned n = std::min( rate / 2 - offset, 256u );
        runtime.render( stereo, n );
        for ( unsigned f = 0; f < n; ++f ) {
            pcm[(offset + f) * 2] = int16_t( stereo[f].left / 32768 );
            pcm[(offset + f) * 2 + 1] = int16_t( stereo[f].right / 32768 );
        }
        offset += n;
    }
    runtime.noteOff( { 5 }, rate / 2 );
    runtime.panic( rate / 2 );
    assert( !runtime.active() );
    return pcm;
}


static void synth_bank() {
    for ( uint32_t rate : { 16000u, 44100u, 48000u } ) {
        std::vector<int16_t> drums_pcm[4];
        for ( unsigned j = 0; j < 4; ++j ) {
            const auto p = makeLivePatch( live::drum_patch( j ), int( j ) );
            drums_pcm[j] = voice( p, rate );
            assert( rms( drums_pcm[j] ) > .0005 );
        }
        for ( unsigned a = 0; a < 4; ++a )
            for ( unsigned b = a + 1; b < 4; ++b ) assert( drums_pcm[a] != drums_pcm[b] );
    }
    BankPatch bank{};
    assert( bank.bank.assign( doom_bank_key ) && bankCount( bank ) == 128 );
    for ( unsigned program = 0; program < 128; ++program ) {
        bank.program = uint8_t( program );
        SynthPatch p{};
        assert( bankPreset( bank, p ) && p.live && p.preset == int( program + 4 ) );
        assert( livePatch( p ).v == live::gm_patch( program ).v );
        assert( rms( voice( p, 16000 ) ) > .0001 );
    }
    auto p = makeLivePatch( live::init_patch() );
    p.live_patch.v[live::Cutoff] = std::numeric_limits<float>::quiet_NaN();
    assert( !validSynth( p ) );
}


static void playback() {
    auto base = std::make_unique<DrumSong>();
    auto changed = std::make_unique<DrumSong>();
    auto a = std::make_unique<ContinuousPlayer>();
    auto b = std::make_unique<ContinuousPlayer>();
    base->prepare( *a ); changed->prepare( *b );
    const auto initial = render( *a, 1024 );
    assert( initial == render( *b, 1024 ) && rms( initial ) > .001 );
    const auto before = b->state();
    assert( before.mode == TransportMode::Pattern && before.pattern == changed->pattern );

    // Change the sounding kick and closed hat mid-step, no restart or song replacement.
    Instrument i = changed->instrument( 0 );
    auto patch = livePatch( i.synth );
    patch.set( live::Frequency, 175 ); patch.set( live::Noise, .8f ); patch.set( live::Cutoff, 900 );
    i.synth = makeLivePatch( patch, -1 );
    assert( changed->song.updateInstrument( i ) == Result::Ok );
    assert( b->setInstrument( i.id, i ) == Result::Ok );
    assert( render( *b, 2048 ) != render( *a, 2048 ) );
    auto after = b->state();
    assert( after.mode == TransportMode::Pattern && after.pattern == before.pattern &&
        after.frame == before.frame + 2048 && after.local_tick >= before.local_tick && after.generation == before.generation );

    // Bank preset change and a manually entered step during playback. These share the V2 song store.
    i = changed->instrument( 3 );
    i.synth = makeLivePatch( live::gm_patch( 35 ), 39 );
    assert( changed->song.updateInstrument( i ) == Result::Ok );
    assert( b->setInstrument( i.id, i ) == Result::Ok );
    const auto clk = b->state();
    assert( changed->song.putEvent( changed->pattern, { changed->channels[0], ticks_per_step,
        EventType::Note, 48, 110, ticks_per_step } ) == Result::Ok );
    assert( b->publishLive( changed->song, 2 ) == Result::Ok );
    render( *b, 256 );
    after = b->state();
    assert( after.mode == TransportMode::Pattern && after.frame == clk.frame + 256 && after.generation == 2 );
    assert( changed->song.eraseEvent( changed->pattern, changed->channels[0], ticks_per_step ) == Result::Ok );

    // Live synth -> sampler conversion preserves transport, uses the genuine V2 runtime.
    i = changed->instrument( 0 );
    i.type = InstrumentType::Sample;
    i.sample.sample = changed->kick;
    i.sample.end_frame = 7680;
    assert( changed->song.updateInstrument( i ) == Result::Ok );
    assert( b->setInstrument( changed->song, i ) == Result::Ok );
    auto pos = b->state();
    assert( rms( render( *b, 25000 ) ) > .001 );
    assert( b->state().mode == TransportMode::Pattern && b->state().frame == pos.frame + 25000 );
    assert( b->request( { CommandType::Stop, {} } ) == Result::Ok );
    assert( rms( render( *b, 256 ) ) == 0 );
}


static void exact_live_step() {
    auto base = std::make_unique<DrumSong>();
    auto changed = std::make_unique<DrumSong>();
    auto a = std::make_unique<ContinuousPlayer>();
    auto b = std::make_unique<ContinuousPlayer>();
    base->prepare( *a ); changed->prepare( *b );
    assert( render( *a, 2048 ) == render( *b, 2048 ) );
    // A snapshot published part-way through step 1 must not replay its notes.
    // The added step 2 hit is the only permitted divergence from the reference.
    assert( changed->song.putEvent( changed->pattern, { changed->channels[0], ticks_per_step,
        EventType::Note, 60, 127, ticks_per_step } ) == Result::Ok );
    assert( b->publishLive( changed->song, 2 ) == Result::Ok );
    Frame event_frame{};
    assert( frameAtTick( ticks_per_step, 44100, 132, event_frame ) && event_frame > 2048 );
    const unsigned remaining = unsigned( event_frame - 2048 );
    assert( render( *a, remaining ) == render( *b, remaining ) );
    assert( b->state().frame == event_frame && b->state().generation == 2 );
    assert( render( *a, 512 ) != render( *b, 512 ) );

    // Record a real pitched note on a Live instrument through V2's existing
    // keyboard/record queue; the model is updated only by the UI producer.
    auto i = changed->instrument( 3 );
    i.synth = makeLivePatch( live::gm_patch( 4 ), 8 );
    assert( changed->song.updateInstrument( i ) == Result::Ok );
    assert( b->setInstrument( i.id, i ) == Result::Ok );
    assert( b->request( { CommandType::RecordOn, {} } ) == Result::Ok );
    assert( b->liveNoteOn( { changed->channels[3], { 12345 }, 72, 90 } ) == Result::Ok );
    render( *b, 12000 );
    assert( b->liveNoteOff( changed->channels[3], { 12345 } ) == Result::Ok );
    render( *b, 256 );
    RecordedNote recorded{};
    assert( b->popRecorded( recorded ) == Result::Ok );
    assert( recorded.pattern == changed->pattern && recorded.event.channel == changed->channels[3] &&
        recorded.event.pitch == 72 && recorded.event.tick % ticks_per_step == 0 && recorded.event.duration >= ticks_per_step );
    assert( b->state().mode == TransportMode::Pattern );
}


static void legacy_control_ranges() {
    SynthPatch legacy{};
    legacy.waveform = Waveform::Noise;
    legacy.cutoff_hz = 20000;
    legacy.resonance_permille = 1000;
    legacy.envelope = { 0, 5000, 456, 5000 };
    auto converted = livePatch( legacy );
    assert( converted[live::Noise] == 1 && converted[live::Cutoff] == 20000 && converted[live::Resonance] == 1 );
    assert( converted[live::Attack] == 0 && converted[live::Decay] == 5000 && converted[live::Release] == 5000 );
    assert( std::fabs( converted[live::Sustain] - .456f ) < 1e-6 );
    assert( validSynth( makeLivePatch( converted ) ) );
    legacy.cutoff_hz = 20;
    legacy.envelope = { 5000, 0, 650, 0 };
    converted = livePatch( legacy );
    assert( converted[live::Cutoff] == 20 && converted[live::Attack] == 5000 && converted[live::Decay] == 0 && converted[live::Release] == 0 );
    assert( validSynth( makeLivePatch( converted ) ) );
    for ( unsigned rate : { 8000u, 44100u, 192000u } ) {
        auto p = live::init_patch();
        p.set( live::Attack, 0 ); p.set( live::Decay, 0 ); p.set( live::Release, 0 ); p.set( live::Sustain, .75f );
        p.set( live::FM, 5 ); p.set( live::Resonance, 1 ); p.set( live::Cutoff, 20000 );
        SynthRuntime rt;
        assert( rt.prepare( { rate }, makeLivePatch( p ), 8 ) == Result::Ok );
        assert( rt.noteOn( { 1 }, 60, 127, 0 ) == Result::Ok );
        StereoFrame out[256]{};
        std::feclearexcept( FE_ALL_EXCEPT );
        rt.render( out, 256 );
        assert( !std::fetestexcept( FE_DIVBYZERO | FE_INVALID ) );
        bool nonzero = false;
        for ( auto f : out ) nonzero |= f.left || f.right;
        assert( nonzero );
        rt.noteOff( { 1 }, 256 );
        rt.render( out, 256 );
        assert( !rt.active() );
        for ( auto f : out ) assert( !f.left && !f.right );
        assert( !std::fetestexcept( FE_DIVBYZERO | FE_INVALID ) );
    }
}


static void full_capacity() {
    auto project = std::make_unique<DrumSong>();
    auto& song = project->song;
    // Fill the Live channel profile while keeping the V2 song store as the sole owner.
    for ( unsigned n = 0; n < live::MAX_TRACKS - 4; ++n ) {
        Instrument i{};
        i.name.assign( "Added track" );
        i.synth = makeLivePatch( live::gm_patch( n ), int( n + 4 ) );
        InstrumentId id{};
        assert( song.addInstrument( i, id ) == Result::Ok );
        Channel c{};
        c.name = i.name; c.instrument = id;
        ChannelId channel{};
        assert( song.addChannel( c, channel ) == Result::Ok );
    }
    assert( song.channelCount() == live::MAX_TRACKS );
    for ( unsigned n = 0; n < live::MAX_TRACKS; ++n ) {
        Channel c{};
        assert( song.channelAt( n, c ) == Result::Ok );
        for ( unsigned step = 0; step < 16; ++step )
            assert( song.putEvent( project->pattern, { c.id, step * ticks_per_step,
                EventType::Note, 60, 92, ticks_per_step } ) == Result::Ok );
    }
    size_t events = 0;
    assert( song.eventCount( project->pattern, events ) == Result::Ok && events == 12 * 16 );
    assert( validateSong( song ) == Result::Ok );
    auto player = std::make_unique<ContinuousPlayer>();
    project->prepare( *player );
    const auto pcm = render( *player, 8192 );
    assert( rms( pcm ) > .03 && rms( pcm ) < 1 );
    std::vector<uint8_t> bytes( ProjectCodec::max_bytes );
    size_t size = 0;
    assert( ProjectCodec::encode( song, project->kick, {}, nullptr, 0, bytes.data(), bytes.size(), size ) == Result::Ok );
    SongStore decoded;
    ProjectCodec::Assets asset{};
    assert( ProjectCodec::decode( bytes.data(), size, decoded, asset ) == Result::Ok && decoded.channelCount() == 12 );
    assert( decoded.eventCount( project->pattern, events ) == Result::Ok && events == 12 * 16 );
}


int main() {
    legacy_project();
    synth_bank();
    playback();
    exact_live_step();
    full_capacity();
    legacy_control_ranges();
    puts( "RIDDIM V2 UNIFIED PASS: legacy wire fixture, V2+Live codec, 4 distinct drums/3 rates, all 128 DOOM FM, live patch/preset/step/sample edits, monotonic transport, exact step boundary, keyboard recording, 12 tracks/192 events, legacy range/zero ADSR" );
}
