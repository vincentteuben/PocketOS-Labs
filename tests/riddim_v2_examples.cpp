//
//  RIDDIM factory songs: real V2 codec, native player, original synthesis.
//
#include "../src/apps/riddim_live/examples.h"
#include "../src/apps/riddim_live/v2/player.h"
#include "../src/apps/riddim_live/v2/project_codec.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

using namespace riddim::v2;
namespace factory = riddim_live::factory;

int main() {
    auto song = std::make_unique<SongStore>();
    auto decoded = std::make_unique<SongStore>();
    auto player = std::make_unique<ContinuousPlayer>();
    std::vector<uint8_t> bytes( ProjectCodec::max_bytes ), again( ProjectCodec::max_bytes );
    uint32_t hashes[factory::Count]{};
    for ( unsigned n = 0; n < factory::Count; ++n ) {
        SampleId kick{};
        assert( factory::build( *song, n, kick ) );
        assert( song->bpm() == factory::songs[n].bpm && !std::strcmp( song->name().value, factory::songs[n].title ) );
        assert( song->patternCount() == ( n == factory::OriginalGroove ? 1 : 5 ) );
        assert( song->orderCount() == ( n == factory::OriginalGroove ? 1 : 7 ) );
        assert( song->channelCount() == ( n == factory::OriginalGroove ? 4 : factory::track_count ) );
        for ( unsigned i = 0; i < song->instrumentCount(); ++i ) {
            Instrument p{}; assert( song->instrumentAt( i, p ) == Result::Ok );
            assert( p.type == InstrumentType::Synth && p.synth.live );
        }
        size_t used = 0, repeated = 0;
        assert( ProjectCodec::encode( *song, kick, {}, nullptr, 0, bytes.data(), bytes.size(), used ) == Result::Ok );
        hashes[n] = ProjectCodec::crc( bytes.data(), used - 4 );
        for ( unsigned i = 0; i < n; ++i ) assert( hashes[n] != hashes[i] );
        ProjectCodec::Assets a{};
        assert( ProjectCodec::decode( bytes.data(), used, *decoded, a ) == Result::Ok );
        assert( a.kick == kick && !a.import );
        assert( ProjectCodec::encode( *decoded, a.kick, {}, nullptr, 0, again.data(), again.size(), repeated ) == Result::Ok );
        assert( used == repeated && !std::memcmp( bytes.data(), again.data(), used ) );

        unsigned duration_steps = 0, event_total = 0, largest = 0;
        for ( unsigned i = 0; i < song->orderCount(); ++i ) {
            OrderEntry entry{}; Pattern p{}; assert( song->orderAt( i, entry ) == Result::Ok );
            assert( findPattern( *song, entry.pattern, p ) == Result::Ok );
            duration_steps += p.steps * entry.repeats;
        }
        // Render every factory section through the production sample clock.
        // One complete section including every bar and chord; no whole-song PCM buffer.
        double min_rms = 1, max_peak = 0;
        for ( unsigned i = 0; i < song->patternCount(); ++i ) {
            Pattern p{}; size_t events = 0; assert( song->patternAt( i, p ) == Result::Ok );
            assert( song->eventCount( p.id, events ) == Result::Ok && events > 0 );
            event_total += unsigned( events ); largest = std::max( largest, unsigned( events ) );
            player->panic(); player->render( nullptr, 0 );
            assert( player->prepare( { 44100 }, song->limits(), {} ) == Result::Ok );
            assert( player->publish( *decoded, 1 ) == Result::Ok );
            assert( player->request( { CommandType::PlayPattern, p.id } ) == Result::Ok );
            int16_t pcm[512]{}; double square = 0; int peak = 0; unsigned clipping = 0;
            const unsigned blocks = unsigned( std::ceil( p.steps * 15.0 / song->bpm() * 44100 / 256 ) );
            for ( unsigned block = 0; block < blocks; ++block ) {
                player->render( pcm, 256 );
                for ( int x : pcm ) {
                    square += double( x ) * x;
                    peak = std::max( peak, std::abs( x ) );
                    clipping += std::abs( x ) >= 32767;
                }
            }
            const double rms = std::sqrt( square / ( blocks * 512 ) ) / 32768;
            min_rms = std::min( min_rms, rms ); max_peak = std::max( max_peak, peak / 32768.0 );
            assert( player->state().last_error == Result::Ok && player->state().mode == TransportMode::Pattern );
            std::printf( "%s / %s RMS %.4f peak %d clip %u\n", song->name().value, p.name.value, rms, peak, clipping );
            assert( rms > .009 && peak > 1000 && clipping == 0 );
        }
        std::printf( "%s: %u BPM, %u events (max %u/pattern), %.1fs, %zu bytes, min RMS %.3f, peak %.3f PASS\n",
            song->name().value, song->bpm(), event_total, largest, duration_steps * 15.0 / song->bpm(),
            used, min_rms, max_peak );
    }
    puts( "RIDDIM factory FAST PASS: all five original songs + original groove, editable synths, exact codec roundtrips and every section audible without clipping" );
}
