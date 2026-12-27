//
//  PocketOS Labs - RIDDIM real PocketOS/PocketGUI integration tests
//

// Includes
#include "../src/riddim_host/host.h"
#include "../src/apps/riddim_live/app.h"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include "fixtures/riddim_v2_project_v1.h"

using namespace riddim_live;
using namespace riddim_host;

static uint32_t now = 0;

static void tick( unsigned n = 4, bool audio = false ) {
    for ( unsigned i = 0; i < n; ++i ) {
        now += 34;
        step( now );
        if ( audio ) for ( int block = 0; block < 6; ++block ) pull();
    }
}

static void tap( int x, int y ) {
    touch( x, y, true );
    tick( 2, true );
    touch( x, y, false );
    tick( 3, true );
}

static void drag( int x, int y, int dx ) {
    touch( x, y, true );
    tick( 2, true );
    for ( int n = 1; n <= 6; ++n ) {
        touch( x + dx * n / 6, y, true );
        tick( 1, true );
    }
    touch( x + dx, y, false );
    tick( 4, true );
}

static void screenshot( const char* name ) {
    auto* out = fopen( name, "wb" );
    assert( out );
    fprintf( out, "P6\n%d %d\n255\n", WIDTH, HEIGHT );
    for ( int i = 0; i < WIDTH * HEIGHT; ++i ) {
        const uint16_t v = pixels()[i];
        const uint8_t rgb[] = { uint8_t( ( ( v >> 11 ) & 31 ) * 255 / 31 ),
            uint8_t( ( ( v >> 5 ) & 63 ) * 255 / 63 ), uint8_t( ( v & 31 ) * 255 / 31 ) };
        fwrite( rgb, 1, 3, out );
    }
    fclose( out );
}

namespace v2 = riddim::v2;

static void workspace( int x, int y, int id ) {
    if ( view() != 1 ) tap( 350, 510 );
    assert( view() == 1 );
    tap( x, y );
    assert( view() == id );
}

static bool pcm_signal( unsigned blocks = 20 ) {
    bool audible = false;
    for ( unsigned i = 0; i < blocks; ++i ) {
        const auto* pcm = pull();
        for ( unsigned s = 0; s < BLOCK * 2; ++s ) audible |= pcm[s] != 0;
    }
    return audible;
}

static std::vector<uint8_t> mono_wav() {
    constexpr unsigned samples = 400;
    std::vector<uint8_t> data( 44 + samples * 2 );
    const auto u16 = [&]( size_t offset, uint16_t n ) {
        data[offset] = uint8_t( n ); data[offset + 1] = uint8_t( n >> 8 );
    };
    const auto u32 = [&]( size_t offset, uint32_t n ) {
        for ( unsigned b = 0; b < 4; ++b ) data[offset + b] = uint8_t( n >> ( b * 8 ) );
    };
    std::memcpy( data.data(), "RIFF", 4 ); u32( 4, uint32_t( data.size() - 8 ) );
    std::memcpy( data.data() + 8, "WAVEfmt ", 8 ); u32( 16, 16 );
    u16( 20, 1 ); u16( 22, 1 ); u32( 24, 16000 ); u32( 28, 32000 ); u16( 32, 2 ); u16( 34, 16 );
    std::memcpy( data.data() + 36, "data", 4 ); u32( 40, samples * 2 );
    for ( unsigned n = 0; n < samples; ++n ) u16( 44 + 2 * n, uint16_t( int16_t( n % 32 < 16 ? 800 : -800 ) ) );
    return data;
}

static void v2_workspaces() {
    // Full keyboard note entry and the mixer are views of the same V2 project.
    tap( 601, 450 );
    assert( state().song().patternCount() == 2 && state().pattern_index == 1 );
    const auto second = state().pattern_id;
    workspace( 829, 230, 5 ); // KEYS
    const auto ch = state().channel( selected() );
    assert( state().edit_step == 0 );
    tap( 33, 398 ); // white key, lower region
    v2::Event note{};
    assert( state().song().cell( second, ch.id, 0, note ) == v2::Result::Ok && note.type == v2::EventType::Note );
    assert( note.pitch <= 127 && state().edit_step == 1 );
    tap( 557, 442 ); // explicit release cell
    assert( state().song().cell( second, ch.id, 24, note ) == v2::Result::Ok && note.type == v2::EventType::Release );
    screenshot( "build/riddim/theme-keys.ppm" );

    workspace( 130, 332, 6 ); // MIXER
    screenshot( "build/riddim/theme-mixer.ppm" );
    assert( !state().channel( 0 ).mix.mute && !state().channel( 0 ).mix.solo );
    tap( 70, 390 ); assert( state().channel( 0 ).mix.mute );
    tap( 70, 390 ); assert( !state().channel( 0 ).mix.mute );
    tap( 185, 390 ); assert( state().channel( 0 ).mix.solo );
    tap( 185, 390 ); assert( !state().channel( 0 ).mix.solo );
    const auto initial_gain = state().channel( 0 ).mix.gain_centidb;
    drag( 70, 265, -25 );
    assert( state().channel( 0 ).mix.gain_centidb < initial_gain );

    // New arrangement entries, repeat edits and whole-song transport.
    workspace( 363, 332, 7 );
    tap( 92, 450 );
    assert( state().song().orderCount() == 2 );
    v2::OrderEntry order{};
    assert( state().song().orderAt( 1, order ) == v2::Result::Ok && order.pattern == second );
    tap( 867, 450 );
    assert( state().song().orderAt( 1, order ) == v2::Result::Ok && order.repeats == 2 );
    tap( 402, 450 );
    assert( state().song().orderAt( 0, order ) == v2::Result::Ok && order.pattern == second );
    tap( 557, 450 );
    assert( state().song().orderAt( 1, order ) == v2::Result::Ok && order.pattern == second );
    screenshot( "build/riddim/theme-arrangement.ppm" );
    tap( 365, 30 );
    assert( state().playing() && state().transport().mode == v2::TransportMode::Song );
    const auto clock = state().transport().frame;
    workspace( 130, 332, 6 );
    assert( state().playing() && state().transport().mode == v2::TransportMode::Song && state().transport().frame > clock );
    tap( 365, 30 ); assert( !state().playing() );

    // Original bank selection remains reachable in addition to Live FM patches.
    workspace( 112, 451, 2 ); // ADD BANK
    tap( 769, 165 ); // existing legacy GM bank
    tap( 250, 212 );
    assert( state().count() == 6 && view() == 0 );
    const auto legacy_bank = state().instrument( selected() );
    assert( legacy_bank.type == v2::InstrumentType::Bank && std::strcmp( legacy_bank.bank.bank.value, v2::mapped_bank_key ) == 0 );

    // Native project Save/Open uses the host's bounded file bridge. Verify
    // that UI changes are restored and no browser-side sequencer is involved.
    workspace( 596, 332, 8 );
    const auto saved_bpm = state().bpm();
    const auto revision = file_revision( FileSlot::Project );
    tap( 245, 402 );
    assert( file_size( FileSlot::Project ) > 100 && file_revision( FileSlot::Project ) > revision );
    std::vector<uint8_t> saved( file_data( FileSlot::Project ), file_data( FileSlot::Project ) + file_size( FileSlot::Project ) );
    assert( !write_file( FileSlot::Project, saved.data(), file_capacity( FileSlot::Project ) + 1 ) );
    screenshot( "build/riddim/theme-project.ppm" );
    tap( 616, 30 ); assert( state().bpm() == saved_bpm + 1 );
    tap( 712, 402 ); assert( state().bpm() == saved_bpm && state().song().orderCount() == 2 );

    // Import and commit a user-owned WAV while retaining the genuine V2 sampler.
    const auto wav = mono_wav();
    assert( write_file( FileSlot::Sample, wav.data(), wav.size() ) );
    assert( file_size( FileSlot::Sample ) == wav.size() );
    workspace( 310, 451, 4 ); // ADD SAMPLE (new track with built-in source)
    assert( state().instrument( selected() ).type == v2::InstrumentType::Sample );
    tap( 363, 206 ); // LOAD WAV
    assert( state().import_id );
    const auto sample_track = selected();
    tap( 220, 288 ); // genuine waveform trim marker (toward the start)
    assert( state().draft.sample.start_frame > 0 && state().draft.sample.end_frame == 400 );
    tap( 820, 206 ); // normalize a quiet waveform, original PCM remains intact
    tap( 771, 389 ); // one shot -> loop
    tap( 771, 443 ); // select
    auto inst = state().instrument( sample_track );
    assert( inst.type == v2::InstrumentType::Sample && inst.sample.sample == state().import_id );
    assert( inst.sample.end_frame == 400 && inst.sample.gain_centidb > 1200 && inst.sample.mode == v2::SampleMode::Loop );
    screenshot( "build/riddim/theme-sampler.ppm" );
    // Sample pitch edits remain live while the V2 pattern clock is advancing.
    tap( 365, 30 );
    assert( state().playing() );
    const auto sample_clock = state().transport().frame;
    const auto pitch = inst.sample.pitch_semitones;
    drag( 100, 405, 25 );
    assert( state().instrument( sample_track ).sample.pitch_semitones > pitch );
    assert( state().playing() && state().transport().frame > sample_clock );
    tap( 365, 30 );
    assert( !state().playing() );
    tap( 830, 510 );
    assert( pcm_signal() );

    // Restore pre-import project, record synthetic borrowed mono PCM through
    // the same capture callback used by the browser. Physical microphone
    // permission/acoustics are deliberately not claimed as tested here.
    workspace( 596, 332, 8 );
    assert( write_file( FileSlot::Project, saved.data(), saved.size() ) );
    tap( 712, 402 ); assert( !state().import_id );
    workspace( 596, 230, 4 );
    int16_t captured[512]{};
    for ( unsigned n = 0; n < 512; ++n ) captured[n] = int16_t( int( n ) - 256 );
    capture_enable( false );
    assert( !capture_feed( captured, 512, 16000 ) );
    capture_enable( true );
    assert( !capture_active() );
    tap( 593, 206 ); // native RECORD
    assert( state().capturing && capture_active() );
    assert( capture_feed( captured, 512, 16000 ) && capture_frames() == 512 );
    assert( !capture_feed( captured, 1, 22050 ) );
    tap( 593, 206 ); // native STOP REC
    assert( state().import_id && !state().capturing && !capture_active() );
    assert( !capture_feed( captured, 512, 16000 ) );
    tap( 820, 206 ); tap( 771, 443 );
    inst = state().instrument( selected() );
    assert( inst.type == v2::InstrumentType::Sample && inst.sample.end_frame == 512 && inst.sample.gain_centidb > 1200 );
    capture_enable( false );

    // A real legacy V2 project loads intact via the native project screen,
    // including the sample and original bank, not a resynthesized approximation.
    workspace( 596, 332, 8 );
    assert( write_file( FileSlot::Project, legacy_v2_project, sizeof legacy_v2_project ) );
    tap( 712, 402 );
    assert( state().bpm() == 141 && state().count() == 3 && state().song().orderCount() == 2 );
    assert( !state().instrument( 0 ).synth.live && state().instrument( 0 ).synth.cutoff_hz == 4444 );
    assert( state().instrument( 1 ).type == v2::InstrumentType::Bank );
    assert( state().instrument( 2 ).type == v2::InstrumentType::Sample && state().import_id );
    assert( write_file( FileSlot::Project, legacy_v2_project, sizeof legacy_v2_project - 1 ) );
    tap( 712, 402 );
    assert( state().bpm() == 141 && state().count() == 3 && state().song().orderCount() == 2 );
}

int main() {
    assert( start() );
    tick( 230 );
    assert( ready() && frames() > 0 && view() == 7 );
    assert( state().bpm() == 84 && state().count() == 9 && state().song().patternCount() == 5 );
    assert( std::strcmp( state().song().name().value, "Palm Shade" ) == 0 && !state().playing() );
    tap( 365, 30 ); assert( state().playing() && state().transport().mode == v2::TransportMode::Song );
    assert( pcm_signal( 160 ) );
    // All five editable factory projects, each with a separate native save slot.
    for ( unsigned n = 0; n < 5; ++n ) {
        workspace( 596, 332, 8 );
        tap( 169 + int( n % 3 ) * 309, 199 + int( n / 3 ) * 44 );
        assert( view() == 7 && !state().playing() && state().project_slot == n );
        assert( state().bpm() == int( factory::songs[n].bpm ) && state().count() == 9 );
        workspace( 596, 332, 8 );
        tap( 616, 30 ); // edit before saving
        tap( 245, 402 );
        const auto slot = FileSlot( n ? n + 1 : 0 );
        assert( file_size( slot ) > 100 && file_revision( slot ) == 1 );
        tap( 452, 30 ); assert( state().bpm() == int( factory::songs[n].bpm ) );
        tap( 712, 402 ); assert( state().bpm() == int( factory::songs[n].bpm + 1 ) );
    }
    // Restoring another slot must not touch the remaining saved projects.
    tap( 259, 331 ); tap( 712, 402 );
    assert( state().bpm() == 85 && state().project_slot == 0 );
    screenshot( "build/riddim/theme-factory-project.ppm" );
    // Keep the entire old regression journey against the user-approved groove.
    tap( 787, 243 ); assert( view() == 3 && state().project_slot == 5 );
    workspace( 596, 332, 8 ); tap( 259, 331 ); tap( 493, 510 );
    assert( view() == 3 && state().project_slot == 0 );
    constexpr uint16_t masks[] = { 0x1111, 0x0101, 0x4444, 0xffff };
    const auto& original_song = state().song();
    assert( original_song.channelCount() == 4 && original_song.instrumentCount() == 4 );
    assert( original_song.patternCount() == 1 && original_song.orderCount() == 1 );
    for ( unsigned i = 0; i < 4; ++i ) {
        assert( state().track( i ).steps == masks[i] );
        const auto inst = state().instrument( i );
        assert( inst.type == riddim::v2::InstrumentType::Synth && inst.synth.live );
        assert( inst.synth.preset == int( i ) && riddim::v2::livePatch( inst.synth ).v == drum_patch( i ).v );
        assert( std::strcmp( inst.name.value, drums[i] ) == 0 );
    }
    assert( state().bpm() == 132 && !state().playing() );

    // Show exact native RGB565 frames in both theme states.
    screenshot( "build/riddim/theme-a.ppm" );
    const std::vector<uint16_t> before( pixels(), pixels() + WIDTH * HEIGHT );
    tap( 860, 30 );
    tick( 25, true );
    screenshot( "build/riddim/theme-b.ppm" );
    unsigned different = 0;
    for ( int i = 0; i < WIDTH * HEIGHT; ++i ) different += before[i] != pixels()[i];
    assert( different > WIDTH * HEIGHT / 3 );

    // Start through the real touch pipeline, then adjust the open hat.
    tap( 365, 30 );
    assert( state().playing() );
    bool audible = false;
    for ( unsigned i = 0; i < 80; ++i ) {
        const auto* pcm = pull();
        for ( unsigned s = 0; s < BLOCK * 2; ++s ) audible |= pcm[s] != 0;
    }
    assert( audible );

    // Pattern, instrument editor and bank share one live engine.
    tap( 253, 263 ); // Clap step 2
    assert( state().playing() && state().track( 1 ).steps == ( masks[1] ^ 2 ) );
    tap( 580, 76 );
    assert( selected() == 2 );
    tap( 493, 510 );
    assert( state().playing() && view() == 0 && selected() == 2 );
    screenshot( "build/riddim/theme-synth.ppm" );
    const float cutoff = state().track( 2 ).patch[Cutoff];
    drag( 774, 280, -30 );
    assert( state().playing() && state().track( 2 ).patch[Cutoff] < cutoff );

    tap( 110, 510 );
    assert( view() == 2 );
    tap( 700, 212 );
    assert( state().playing() && state().track( 2 ).preset == 1 && view() == 0 );

    tap( 350, 510 );
    assert( view() == 1 );
    tap( 510, 451 );
    assert( state().count() == 5 && state().playing() && selected() == 4 );
    tap( 493, 510 );
    assert( view() == 3 );
    tap( 207, 204 );
    assert( state().track( 4 ).steps & 1 );
    tap( 75, 450 ); // Previous track page also selects its first instrument.
    assert( selected() == 0 && state().track( 1 ).steps == ( masks[1] ^ 2 ) );
    tap( 493, 510 );
    assert( view() == 0 && state().playing() );
    tap( 493, 510 );
    assert( view() == 3 && state().playing() );
    tap( 366, 30 );
    assert( !state().playing() );

    v2_workspaces();

    // HOME is the real launcher, not a web view.
    tap( 40, 30 );
    tick( 25 );
    assert( !ready() );

    puts( "RIDDIM PocketGUI FAST PASS: native boot and RGB565 light/dark, real touch knob, live preset, add track, full V2 keyboard/mixer/arrangement/sampler/project/legacy bank, native WAV/capture/file bridge, PCM, HOME" );
    return 0;
}
