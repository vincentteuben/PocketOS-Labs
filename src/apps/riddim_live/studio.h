//
//  ####  ##### ####  ####  ##### #   #
//  #   # #   # #   # #   # # # # # # #
//  ####  ##### #   # #   # # # # #   #
//  #  #  # #   #   # #   # #   # #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS Labs - one V2 project, one live audio player.
//

#pragma once

// Includes
#include "synth.h"
#include "v2/player.h"
#include "v2/project_codec.h"
#include "pocketos/gui.h"
#include <cstdio>

namespace riddim_live {
namespace studio_detail {
using namespace riddim::v2;
using namespace pocketos;

// Diagnostics are value copies of the song, never a parallel sequencer.
struct TrackInfo {
    Name title{};
    Patch patch{};
    uint16_t steps = 0, releases = 0;
    int preset = -1;
    bool muted = false;
    InstrumentType type = InstrumentType::Synth;

    const char* name() const { return title.value; }
};

class Studio {
public:
    Studio() {
        Name name{}; name.assign( "RIDDIM" ); song_.setName( name );
        song_.setBpm( 132 );
        Master m{}; m.gain_centidb = -194; song_.setMaster( m );
        Sample sample{}; sample.name.assign( "Kick.wav" ); sample.asset.assign( "builtin:kick" );
        sample.frames = 7680; sample.sample_rate = 16000; sample.channels = 1;
        song_.addSample( sample, kick_id );
        float phase = 0;
        for ( unsigned n = 0; n < 7680; ++n ) {
            const float t = float( n ) / 16000;
            phase += 6.2831853f * ( 48 + 105 * expf( -t * 48 ) ) / 16000;
            kick_[n] = int16_t( 26000 * sinf( phase ) * expf( -t * 15 ) );
        }
        Pattern p{}; p.name.assign( "P01" );
        song_.addPattern( p, pattern_id ); song_.insertOrder( 0, { pattern_id, 1 } );

        const uint16_t beats[] = { 0x1111, 0x0101, 0x4444, 0xffff };
        velocity = 127; // Live groove's original full-strength triggers
        for ( unsigned i = 0; i < 4; ++i ) {
            Instrument instrument{}; instrument.name.assign( drums[i] );
            instrument.synth = makeLivePatch( drum_patch( i ), int( i ) );
            append( instrument );
            for ( unsigned n = 0; n < 16; ++n )
                if ( beats[i] & ( 1u << n ) ) put( i, n, 60 );
        }
        velocity = 100;
    }

    const SongStore& song() const { return song_; }
    TransportState transport() const { return player_.state(); }
    unsigned count() const { return unsigned( song_.channelCount() ); }
    bool playing() const { return playing_; }
    bool attached() const { return streaming_; }
    bool recording() const { return recording_; }
    int bpm() const { return song_.bpm(); }
    float master() const { return song_.master().mute ? 0 : powf( 10, song_.master().gain_centidb / 2000.f ); }
    const char* status() const { return status_; }
    PatternId pattern_id{};
    unsigned pattern_index = 0, step_page = 0, order_index = 0, edit_step = 0;
    unsigned velocity = 100, note_steps = 1, octave = 4;
    SampleId kick_id{}, import_id{};
    Instrument draft{};
    bool capturing = false;

    Channel channel( unsigned i ) const {
        Channel ch{}; song_.channelAt( i, ch ); return ch;
    }
    Instrument instrument( unsigned i ) const {
        Instrument inst{}; findInstrument( song_, channel( i ).instrument, inst ); return inst;
    }
    Pattern pattern() const {
        Pattern p{}; findPattern( song_, pattern_id, p ); return p;
    }
    TrackInfo track( unsigned i ) const {
        const auto ch = channel( i ); const auto inst = instrument( i );
        TrackInfo t{}; t.title = ch.name; t.type = inst.type; t.muted = ch.mix.mute;
        if ( inst.type == InstrumentType::Synth ) {
            t.patch = livePatch( inst.synth ); t.preset = inst.synth.live ? inst.synth.preset : -1;
        } else if ( inst.type == InstrumentType::Bank ) {
            SynthPatch p{}; if ( bankPreset( inst.bank, p ) ) t.patch = livePatch( p );
        }
        size_t n = 0; song_.eventCount( pattern_id, n );
        for ( size_t j = 0; j < n; ++j ) {
            Event e{}; song_.eventAt( pattern_id, j, e );
            if ( e.channel != ch.id || e.tick % ticks_per_step ) continue;
            const unsigned pos = e.tick / ticks_per_step;
            if ( pos < step_page || pos >= step_page + 16 ) continue;
            const auto mask = uint16_t( 1u << ( pos - step_page ) );
            if ( e.type == EventType::Note ) t.steps |= mask; else t.releases |= mask;
        }
        return t;
    }

    int step() const {
        const auto t = player_.state();
        if ( !playing_ || t.pattern != pattern_id || t.local_tick / ticks_per_step < step_page ) return -1;
        const int n = int( t.local_tick / ticks_per_step - step_page );
        return n < 16 ? n : -1;
    }

    bool begin( PocketOSAppContext& c ) {
        if ( streaming_ ) return true;
        player_.setSampleResolver( resolve, this );
        if ( player_.prepare( { RATE }, song_.limits(), {} ) != Result::Ok ) {
            status_ = "PLAYER PREPARE FAILED"; return false;
        }
        generation_ = 0; dirty_ = true;
        if ( !flush() || !c.stream_pcm( render, this ) ) { status_ = "STREAM UNAVAILABLE"; return false; }
        streaming_ = true; return true;
    }

    void service( PocketOSAppContext& c ) {
        if ( capturing && player_detail::load( captured_ ) >= capture_capacity ) finishCapture( c, true );
        if ( !streaming_ ) return;
        const auto t = player_.state();
        for ( auto& h : held_ ) {
            if ( h.id && h.off && t.frame >= h.off ) {
                if ( player_.liveNoteOff( h.channel, h.id ) == Result::Ok ) h = {};
            }
        }
        RecordedNote n{};
        while ( player_.popRecorded( n ) == Result::Ok ) {
            if ( song_.putEvent( n.pattern, n.event ) == Result::Ok ) dirty_ = true;
            else status_ = "RECORDED NOTE COULD NOT BE SAVED";
        }
        if ( dirty_ ) flush();
        if ( waiting_ && t.frame > requested_frame_ ) waiting_ = false;
        if ( !waiting_ ) {
            if ( playing_ && t.mode == TransportMode::Stopped ) { playing_ = false; status_ = "STOPPED"; }
            recording_ = t.recording;
        }
        if ( t.last_error != Result::Ok ) status_ = "PLAYER COMMAND FAILED";
        if ( t.record_dropped ) status_ = "RECORD QUEUE OVERFLOW";
        if ( playing_ || capturing || waiting_ ) c.invalidate();
    }

    void leave( PocketOSAppContext& c ) {
        finishCapture( c, false );
        if ( streaming_ && c.stream_pcm( nullptr, nullptr ) ) {
            player_.panic(); player_.render( nullptr, 0 );
            streaming_ = false;
            for ( auto& h : held_ ) h = {};
            audition_sample_.panic( 0 ); audition_tail_ = 0;
        }
        playing_ = recording_ = waiting_ = false;
    }

    void play( PocketOSAppContext& c, bool arrangement ) {
        if ( capturing ) { status_ = "STOP RECORDING FIRST"; return; }
        if ( !begin( c ) ) return;
        if ( playing_ ) {
            if ( player_.request( { CommandType::Stop, {} } ) == Result::Ok ) {
                playing_ = false; recording_ = false; waiting_ = true; requested_frame_ = player_.state().frame;
                status_ = "STOPPED";
            } else status_ = "PLAYER QUEUE BUSY";
            return;
        }
        if ( dirty_ && !flush() ) { status_ = "PREPARING PROJECT / TRY PLAY AGAIN"; return; }
        if ( player_.request( { arrangement ? CommandType::PlaySong : CommandType::PlayPattern,
                                arrangement ? PatternId{} : pattern_id } ) != Result::Ok ) {
            status_ = "PLAYER QUEUE BUSY"; return;
        }
        playing_ = waiting_ = true; requested_frame_ = player_.state().frame;
        status_ = arrangement ? "PLAYING SONG" : "PLAYING PATTERN";
    }

    void tempo( int n ) { if ( song_.setBpm( uint16_t( std::max( 20, std::min( 400, n ) ) ) ) == Result::Ok ) dirty_ = true; }

    void master( float v ) {
        auto m = song_.master(); m.gain_centidb = int16_t( v <= .00002f ? -9600 : 2000 * log10f( clamp( v, .00002f, 1 ) ) );
        m.mute = false; mixMaster( m );
    }
    void mixMaster( Master m ) {
        if ( song_.setMaster( m ) != Result::Ok ) return;
        if ( !streaming_ || player_.setMasterMix( m ) != Result::Ok ) dirty_ = true;
    }
    void mix( unsigned i, riddim::v2::Mix m ) {
        auto ch = channel( i ); if ( !ch.id ) return; ch.mix = m;
        if ( song_.updateChannel( ch ) != Result::Ok ) return;
        if ( !streaming_ || player_.setChannelMix( ch.id, m ) != Result::Ok ) dirty_ = true;
    }
    void mute( unsigned i ) { auto m = channel( i ).mix; m.mute = !m.mute; mix( i, m ); }

    bool add() {
        Instrument inst{}; inst.name.assign( "SYNTH" ); inst.synth = makeLivePatch( init_patch() );
        return append( inst );
    }
    bool setInstrument( unsigned i, Instrument inst ) {
        auto ch = channel( i ); if ( !ch.id ) return false;
        inst.id = ch.instrument;
        if ( song_.updateInstrument( inst ) != Result::Ok ) { status_ = "INVALID INSTRUMENT"; return false; }
        ch.name = inst.name; song_.updateChannel( ch );
        if ( !streaming_ || player_.setInstrument( song_, inst ) != Result::Ok ) dirty_ = true;
        status_ = "INSTRUMENT UPDATED"; return true;
    }
    bool preset( unsigned i, int program ) {
        if ( program < -1 || program >= 132 || i >= count() ) return false;
        Instrument inst{}; inst.synth = makeLivePatch( program < 0 ? init_patch() :
            program < 4 ? drum_patch( unsigned( program ) ) : gm_patch( unsigned( program - 4 ) ), program );
        inst.name.assign( program < 0 ? "SYNTH" : program < 4 ? drums[program] : bank[program-4].name );
        return setInstrument( i, inst );
    }
    bool legacyBank( unsigned i, const char* key, unsigned program ) {
        Instrument inst{}; inst.type = InstrumentType::Bank; inst.bank.bank.assign( key ); inst.bank.program = uint8_t( program );
        if ( program >= bankCount( inst.bank ) ) return false;
        inst.name.assign( bankName( inst.bank ) ); return setInstrument( i, inst );
    }
    void set( unsigned i, Param param, float value ) {
        if ( i >= count() ) return;
        auto inst = instrument( i );
        if ( inst.type == InstrumentType::Sample ) return;
        SynthPatch old = inst.synth;
        if ( inst.type == InstrumentType::Bank && !bankPreset( inst.bank, old ) ) return;
        auto p = livePatch( old ); p.set( param, value );
        inst.type = InstrumentType::Synth; inst.synth = makeLivePatch( p, old.live ? old.preset : -1 );
        setInstrument( i, inst );
    }

    void toggle( unsigned i, unsigned local ) {
        const unsigned n = step_page + local; const auto ch = channel( i );
        if ( !ch.id || n >= pattern().steps ) return;
        edit_step = n;
        const auto r = song_.eraseEvent( pattern_id, ch.id, n * ticks_per_step );
        if ( r == Result::Ok ) dirty_ = true;
        else if ( r == Result::NotFound ) {
            const auto inst = instrument( i );
            uint8_t pitch = 60;
            Tick gate = ticks_per_step;
            if ( inst.type != InstrumentType::Sample ) {
                const auto p = track( i ).patch;
                pitch = uint8_t( p[Note] );
                gate = std::max( Tick( 1 ), Tick( p[Gate] * song_.bpm() * ticks_per_quarter / 60000.f + .5f ) );
            }
            put( i, n, pitch, gate );
        }
    }
    void erase( unsigned i ) {
        if ( song_.eraseEvent( pattern_id, channel( i ).id, edit_step * ticks_per_step ) == Result::Ok ) dirty_ = true;
    }
    void rest() { moveStep( 1 ); }
    void releaseCell( unsigned i ) {
        if ( song_.putEvent( pattern_id, { channel( i ).id, edit_step * ticks_per_step, EventType::Release, 0, 0, 0 } ) == Result::Ok ) {
            dirty_ = true; moveStep( 1 );
        }
    }
    void moveStep( int delta ) {
        edit_step = unsigned( std::max( 0, std::min( int( pattern().steps ) - 1, int( edit_step ) + delta ) ) );
        step_page = edit_step / 16 * 16;
    }
    void selectPattern( int delta ) {
        pattern_index = unsigned( std::max( 0, std::min( int( song_.patternCount() ) - 1, int( pattern_index ) + delta ) ) );
        Pattern p{}; if ( song_.patternAt( pattern_index, p ) == Result::Ok ) { pattern_id = p.id; edit_step = step_page = 0; }
    }
    void newPattern() {
        Pattern p{}; char b[16]; snprintf( b, sizeof b, "P%02u", unsigned( song_.patternCount() + 1 ) ); p.name.assign( b );
        PatternId id{};
        if ( song_.addPattern( p, id ) == Result::Ok ) {
            pattern_id = id; pattern_index = unsigned( song_.patternCount() - 1 ); edit_step = step_page = 0; dirty_ = true;
            status_ = "PATTERN CREATED";
        } else status_ = "PATTERN CAPACITY REACHED";
    }
    void orderAdd() {
        if ( song_.insertOrder( song_.orderCount(), { pattern_id, 1 } ) == Result::Ok ) {
            order_index = unsigned( song_.orderCount() - 1 ); dirty_ = true;
        }
    }
    void orderRemove() {
        if ( song_.eraseOrder( order_index ) == Result::Ok ) {
            if ( order_index && order_index >= song_.orderCount() ) --order_index;
            dirty_ = true;
        }
    }
    void orderMove( int delta ) {
        const int n = int( order_index ) + delta;
        if ( n >= 0 && n < int( song_.orderCount() ) && song_.moveOrder( order_index, unsigned( n ) ) == Result::Ok ) {
            order_index = unsigned( n ); dirty_ = true;
        }
    }
    void repeat( int delta ) {
        OrderEntry o{}; if ( song_.orderAt( order_index, o ) != Result::Ok ) return;
        o.repeats = uint8_t( std::max( 1, std::min( 255, int( o.repeats ) + delta ) ) );
        if ( song_.updateOrder( order_index, o ) == Result::Ok ) dirty_ = true;
    }

    void record( PocketOSAppContext& c ) {
        if ( !begin( c ) ) return;
        if ( player_.request( { recording_ ? CommandType::RecordOff : CommandType::RecordOn, {} } ) == Result::Ok ) {
            recording_ = !recording_; waiting_ = true; requested_frame_ = player_.state().frame;
        }
    }
    void key( unsigned i, uint32_t token, uint8_t pitch, bool pressed ) {
        const auto ch = channel( i );
        if ( !pressed ) {
            for ( auto& h : held_ ) if ( h.id.value == token ) {
                h.off = std::max( h.start + 1323, player_.state().frame ); return;
            }
            return;
        }
        if ( !ch.id ) return;
        if ( streaming_ ) hold( ch.id, token, pitch, uint8_t( velocity ), 0 );
        if ( !playing_ ) { put( i, edit_step, pitch ); moveStep( 1 ); }
    }
    void audition( PocketOSAppContext& c, unsigned i ) {
        if ( !begin( c ) ) return;
        const auto ch = channel( i ); const auto t = track( i );
        const unsigned gate = unsigned( t.patch[Gate] );
        hold( ch.id, ++audition_token_, uint8_t( t.patch[Note] ), 110, std::max( 30u, gate ) );
    }
    void auditionSample( PocketOSAppContext& c ) {
        if ( !begin( c ) ) return;
        Sample meta{}; const auto a = draftAsset();
        if ( !a.samples || findSample( song_, draft.sample.sample, meta ) != Result::Ok ) return;
        audition_sample_.panic( 0 );
        if ( audition_sample_.prepare( { RATE }, draft.sample, meta, a, 1 ) == Result::Ok &&
             audition_sample_.noteOn( { 1 }, draft.sample.root_note, 100, 0 ) == Result::Ok )
            audition_tail_ = RATE; // bounded one-second key gate for loop audition
    }
    riddim::v2::Level channelLevel( unsigned i ) const {
        riddim::v2::Level l{}; player_.level( channel( i ).id, l ); return l;
    }

    // Sampler retains V2's existing bounded built-in/import/record assets.
    PcmAsset draftAsset() {
        PcmAsset a{}; resolve( this, draft.sample.sample, a ); return a;
    }
    int safeGain() {
        auto a = draftAsset(); const auto peak = samplePeak( a, draft.sample.start_frame, draft.sample.end_frame );
        return !peak ? sample_gain_max : peak >= 32767 ? 0 : sampleGainForPeak( peak, 32767 );
    }
    void clampTrimGain() {
        draft.sample.gain_centidb = int16_t( std::min( int( draft.sample.gain_centidb ), safeGain() ) );
    }
    void sampleEditor( unsigned i ) {
        draft = instrument( i );
        if ( draft.type != InstrumentType::Sample ) {
            draft = {}; draft.type = InstrumentType::Sample; draft.id = channel( i ).instrument;
            selectSample( kick_id );
        }
    }
    void selectSample( SampleId id ) {
        PcmAsset a{}; if ( !resolve( this, id, a ) ) return;
        draft.type = InstrumentType::Sample; draft.sample.sample = id;
        draft.sample.start_frame = 0; draft.sample.end_frame = a.frames; draft.sample.gain_centidb = 0;
        Sample meta{}; if ( findSample( song_, id, meta ) == Result::Ok ) draft.name = meta.name;
        clampTrimGain();
    }
    void normalize() {
        const auto a = draftAsset(); const auto peak = samplePeak( a, draft.sample.start_frame, draft.sample.end_frame );
        if ( !peak ) { status_ = "SILENT SELECTION"; return; }
        draft.sample.gain_centidb = sampleGainForPeak( peak, 29204 ); status_ = "NORMALIZED TO -1 dBFS";
    }
    void applySample( unsigned i ) { setInstrument( i, draft ); }
    void loadWav( PocketOSAppContext& c ) {
        if ( import_id ) { selectSample( import_id ); status_ = "IMPORTED WAV SELECTED"; return; }
        size_t bytes = 0; WavInfo info{};
        if ( !c.read_file( "apps/riddim-sample.wav", wav_, sizeof wav_, bytes ) ||
             bytes > sizeof wav_ || decodeWav( wav_, bytes, imported_, capture_capacity, info ) != Result::Ok ) {
            status_ = "WAV UNAVAILABLE / PCM16 MONO OR STEREO, MAX 32768 SAMPLES"; return;
        }
        Sample s{}; s.name.assign( "Imported.wav" ); s.asset.assign( "apps/riddim-sample.wav" );
        s.frames = info.frames; s.sample_rate = info.rate; s.channels = info.channels;
        if ( song_.addSample( s, import_id ) != Result::Ok ) { status_ = "SAMPLE CAPACITY REACHED"; return; }
        import_asset_ = { imported_, info.frames, info.rate, info.channels }; selectSample( import_id );
        dirty_ = true; status_ = "WAV IMPORTED";
    }
    bool finishCapture( PocketOSAppContext& c, bool keep ) {
        if ( !capturing ) return true;
        if ( !c.capture_pcm( nullptr, nullptr ) ) { status_ = "CAPTURE DETACH FAILED"; return false; }
        capturing = false;
        const auto n = player_detail::load( captured_ );
        if ( !keep || !n ) { status_ = keep ? "NO MICROPHONE DATA" : "RECORDING DISCARDED"; return true; }
        Sample sample{}; sample.name.assign( "Recorded.wav" ); sample.asset.assign( "apps/riddim-sample.wav" );
        sample.frames = n; sample.sample_rate = capture_rate_; sample.channels = 1;
        if ( song_.addSample( sample, import_id ) != Result::Ok ) { status_ = "SAMPLE CAPACITY REACHED"; return true; }
        import_asset_ = { imported_, n, capture_rate_, 1 }; selectSample( import_id ); dirty_ = true; status_ = "RECORDING READY"; return true;
    }
    void capture( PocketOSAppContext& c ) {
        if ( capturing ) { finishCapture( c, true ); return; }
        if ( import_id ) { status_ = "USER SAMPLE SLOT OCCUPIED"; return; }
        player_detail::store( captured_, 0 ); capture_rate_ = 0;
        if ( !c.capture_pcm( receive, this ) ) { status_ = "ENABLE MICROPHONE IN BROWSER FIRST"; return; }
        capturing = true; status_ = "RECORDING / TAP STOP REC";
    }

    void saveProject( PocketOSAppContext& c ) {
        size_t bytes = 0; const size_t n = import_id ? size_t( import_asset_.frames ) * import_asset_.channels : 0;
        if ( ProjectCodec::encode( song_, kick_id, import_id, imported_, n, project_data_, sizeof project_data_, bytes ) == Result::Ok &&
             c.write_file( "apps/riddim-v2.project", project_data_, bytes ) ) status_ = "PROJECT SAVED";
        else status_ = "PROJECT SAVE FAILED";
    }
    bool loadProject( PocketOSAppContext& c ) {
        if ( capturing && !finishCapture( c, false ) ) return false;
        size_t bytes = 0; ProjectCodec::Assets a{};
        if ( !c.read_file( "apps/riddim-v2.project", project_data_, sizeof project_data_, bytes ) ||
             bytes > sizeof project_data_ || ProjectCodec::decode( project_data_, bytes, scratch_, a ) != Result::Ok ||
             !scratch_.patternCount() || !scratch_.channelCount() ) {
            status_ = "PROJECT INVALID OR UNAVAILABLE / SESSION UNCHANGED"; return false;
        }
        // Detach before replacing any sample storage borrowed by the player.
        leave( c );
        if ( streaming_ ) { status_ = "STREAM DETACH FAILED"; return false; }
        ProjectCodec::copyPcm( project_data_, a, imported_ ); song_ = scratch_;
        kick_id = a.kick; import_id = a.import; import_asset_ = a.import ? PcmAsset{ imported_, a.frames, a.rate, a.channels } : PcmAsset{};
        Pattern p{}; song_.patternAt( 0, p ); pattern_id = p.id;
        pattern_index = order_index = edit_step = step_page = 0; dirty_ = true;
        begin( c ); status_ = "PROJECT LOADED"; return true;
    }

private:
    SongStore song_, scratch_;
    ContinuousPlayer player_;
    SampleRuntime audition_sample_;
    unsigned audition_tail_ = 0;
    StereoFrame audition_buffer_[256]{};
    uint8_t project_data_[ProjectCodec::max_bytes]{};
    static constexpr unsigned capture_capacity = 32768;
    int16_t kick_[7680]{}, imported_[capture_capacity]{};
    uint8_t wav_[66048]{};
    PcmAsset import_asset_{};
    uint32_t captured_ = 0, capture_rate_ = 0, audition_token_ = 0x80000000u;
    struct Held { ChannelId channel{}; VoiceId id{}; Frame start = 0, off = 0; };
    Held held_[16]{};
    uint64_t generation_ = 0;
    Frame requested_frame_ = 0;
    bool streaming_ = false, dirty_ = true, playing_ = false, recording_ = false, waiting_ = false;
    const char* status_ = "EDIT ANY STEP WHILE PLAYING";

    bool append( const Instrument& inst ) {
        if ( song_.channelCount() >= song_.limits().channels ) { status_ = "TRACK CAPACITY REACHED"; return false; }
        InstrumentId id{}; if ( song_.addInstrument( inst, id ) != Result::Ok ) return false;
        Channel c{}; c.name = inst.name; c.instrument = id; ChannelId cid{};
        if ( song_.addChannel( c, cid ) != Result::Ok ) { song_.removeInstrument( id ); return false; }
        dirty_ = true; return true;
    }
    void put( unsigned i, unsigned n, uint8_t pitch, Tick gate = 0 ) {
        const auto ch = channel( i ); if ( !ch.id || n >= pattern().steps ) return;
        const Tick remaining = Tick( ( unsigned( pattern().steps ) - n ) * ticks_per_step );
        const Tick duration = std::min( gate ? gate : Tick( note_steps * ticks_per_step ), remaining );
        if ( song_.putEvent( pattern_id, { ch.id, n * ticks_per_step, EventType::Note, pitch,
              uint8_t( velocity ), duration } ) == Result::Ok ) dirty_ = true;
        else status_ = "EVENT CAPACITY REACHED";
    }
    bool flush() {
        if ( !dirty_ ) return true;
        const auto r = player_.publishLive( song_, generation_ + 1 );
        if ( r == Result::Ok ) { ++generation_; dirty_ = false; return true; }
        if ( r != Result::Busy ) status_ = "PLAYER SNAPSHOT INVALID OR SOURCE UNAVAILABLE";
        return false;
    }
    void hold( ChannelId ch, uint32_t token, uint8_t pitch, uint8_t vel, unsigned gate_ms ) {
        if ( !ch || !token ) return;
        Held* slot = nullptr;
        for ( auto& h : held_ ) {
            if ( h.id.value == token ) { player_.liveNoteOff( h.channel, h.id ); h = {}; slot = &h; break; }
            if ( !h.id && !slot ) slot = &h;
        }
        if ( !slot || player_.liveNoteOn( { ch, { token }, pitch, vel } ) != Result::Ok ) { status_ = "LIVE NOTE QUEUE FULL"; return; }
        const auto frame = player_.state().frame;
        *slot = { ch, { token }, frame, gate_ms ? frame + uint64_t( gate_ms ) * RATE / 1000 : 0 };
    }
    static bool resolve( void* user, SampleId id, PcmAsset& a ) {
        auto& self = *static_cast<Studio*>( user );
        if ( id && id == self.kick_id ) { a = { self.kick_, 7680, 16000, 1 }; return true; }
        if ( id && id == self.import_id ) { a = self.import_asset_; return true; }
        return false;
    }
    static void render( void* user, int16_t* out, size_t frames ) {
        auto& self = *static_cast<Studio*>( user );
        self.player_.render( out, frames );
        if ( !frames || frames > 256 || !self.audition_sample_.active() ) return;
        if ( self.audition_tail_ <= frames ) {
            self.audition_tail_ = 0; self.audition_sample_.noteOff( { 1 }, 0 );
        } else self.audition_tail_ -= unsigned( frames );
        self.audition_sample_.render( self.audition_buffer_, frames );
        for ( size_t f = 0; f < frames; ++f ) {
            const auto v = self.audition_buffer_[f];
            const int l = out[2*f] + v.left / 32768, r = out[2*f+1] + v.right / 32768;
            out[2*f] = int16_t( std::max( -32768, std::min( 32767, l ) ) );
            out[2*f+1] = int16_t( std::max( -32768, std::min( 32767, r ) ) );
        }
    }
    static void receive( void* user, const int16_t* pcm, size_t n, uint32_t rate ) {
        auto& self = *static_cast<Studio*>( user );
        if ( !pcm || rate < 8000 || rate > 192000 ) return;
        const auto count = player_detail::load( self.captured_ );
        if ( count && rate != self.capture_rate_ ) return;
        self.capture_rate_ = rate;
        const size_t take = std::min( n, size_t( capture_capacity - count ) );
        for ( size_t i = 0; i < take; ++i ) self.imported_[count + i] = pcm[i];
        player_detail::store( self.captured_, count + uint32_t( take ) );
    }
};
} // namespace studio_detail

using Studio = studio_detail::Studio;
} // namespace riddim_live
