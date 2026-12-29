//
//  PocketOS Labs - YUANA 3D - tests of the music rules M1..M6
//

// Includes
#include "check.h"
#include "../../src/apps/yuana3d/music.h"
#include "../../src/apps/yuana/game.h"
#include "../../src/apps/riddim_live/v2/project_codec.h"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace yuana3d;
using namespace riddim::v2;

namespace {

constexpr size_t BLOCK = 256;

struct Heard {
    double loudness = 0; // In dB below full.
    int peak = 0;
};

// Plays the game's pictures and the audio device together.
struct Ear {
    std::unique_ptr<Music> music = std::make_unique<Music>();
    std::vector<int16_t> data = std::vector<int16_t>( BLOCK * 2 );

    Heard hear( double seconds, uint32_t events = 0 ) {
        double sum = 0;
        size_t count = 0;
        Heard heard;
        for ( int i = 0; i < int( seconds * 44100 / BLOCK ); ++i ) {
            if ( i % 3 == 0 ) music->update();
            if ( events && i % 40 == 0 ) music->notice( events );
            music->fill( data.data(), BLOCK );
            for ( int16_t v : data ) sum += double( v ) * v, ++count, heard.peak = std::max( heard.peak, std::abs( int( v ) ) );
        }
        heard.loudness = count && sum > 0 ? 10 * std::log10( sum / double( count ) / 32768 / 32768 ) : -99;
        return heard;
    }
};

std::unique_ptr<SongStore> written( int number ) {
    auto song = std::make_unique<SongStore>();
    CHECK( write_song( number, *song ) );
    return song;
}

double seconds( const SongStore& song ) { return double( song.orderCount() ) * 64 * 15 / song.bpm(); }

void own_songs() {
    std::set<std::string> titles;
    std::set<uint32_t> prints;
    for ( int i = 0; i < SONGS; ++i ) {
        const auto song = written( i );
        titles.insert( song->name().value );
        Ear ear;
        ear.music->pause( false );
        CHECK( ear.music->playing() == -1 && ear.hear( 1 ).peak > 1000 ); // The band.
        ear.music->song( i );
        ear.hear( 0.3 );
        CHECK( ear.music->playing() == i && ear.music->place().mode == TransportMode::Song );
        CHECK( ear.music->place().order_index == 0 && ear.music->place().local_tick < 0.3 * song->bpm() / 60 * 96 );
        uint32_t print = 1;
        for ( int block = 0; block < 300; ++block ) {
            ear.hear( BLOCK / 44100.0 + 1e-6 );
            for ( int16_t v : ear.data ) print = print * 16777619u ^ uint16_t( v );
        }
        prints.insert( print );
        // The same level again: from the beginning.
        ear.hear( 9 );
        CHECK( ear.music->place().order_index > 0 );
        ear.music->song( i );
        ear.hear( 0.3 );
        CHECK( ear.music->playing() == i && ear.music->place().order_index == 0 );
        ear.music->band();
        ear.hear( 0.3 );
        CHECK( ear.music->playing() == -1 && ear.music->place().mode == TransportMode::Stopped && ear.hear( 1 ).peak > 1000 );
    }
    CHECK( titles.size() == SONGS && prints.size() == SONGS );
    CHECK( !write_song( SONGS, *std::make_unique<SongStore>() ) && !write_song( -1, *std::make_unique<SongStore>() ) );
    pass( "M1: each level has its own song, from the beginning, and the menus have the band" );
}

void right_notes() {
    for ( int number = 0; number < SONGS; ++number ) {
        const auto song = written( number );
        bool key[12]{};
        for ( const char* c = SONG_TEXTS[number].key; *c; )
            if ( *c == ' ' ) ++c;
            else key[read_note( c )] = true;
        int melody_bars = 0;
        for ( size_t p = 0; p < song->patternCount(); ++p ) {
            Pattern pattern;
            CHECK( song->patternAt( p, pattern ) == Result::Ok );
            size_t count = 0;
            CHECK( song->eventCount( pattern.id, count ) == Result::Ok );
            int roots[4], thirds[4];
            const char* chords = SONG_TEXTS[number].parts[p].chords;
            for ( int bar = 0; bar < 4; ++bar ) {
                while ( *chords == ' ' ) ++chords;
                roots[bar] = read_note( chords );
                thirds[bar] = *chords == 'm' ? 3 : 4;
                chords += *chords == 'm';
            }
            for ( size_t i = 0; i < count; ++i ) {
                Event e;
                Channel channel;
                CHECK( song->eventAt( pattern.id, i, e ) == Result::Ok );
                for ( size_t c = 0; c < song->channelCount(); ++c )
                    if ( Channel x; song->channelAt( c, x ) == Result::Ok && x.id == e.channel ) channel = x;
                const std::string name = channel.name.value;
                if ( name != "BASS" && name != "PLUCK" && name != "LEAD" && name.rfind( "CHORD", 0 ) ) continue; // A drum.
                CHECK( key[e.pitch % 12] );
                if ( name != "LEAD" || e.tick % 384 ) continue;
                const int bar = int( e.tick / 384 ), above = ( e.pitch - roots[bar] + 24 ) % 12;
                CHECK( above == 0 || above == thirds[bar] || above == 7 );
                ++melody_bars;
            }
        }
        CHECK( melody_bars >= 12 );
    }
    pass( "M2: every note is of the key, and the melody begins its bars on the chord" );
}

void loudness() {
    double least = 0, most = -99;
    for ( int i = 0; i < SONGS; ++i ) {
        const auto song = written( i );
        Ear ear;
        ear.music->pause( false );
        ear.music->song( i );
        ear.hear( 0.1 );
        double sum = 0;
        std::printf( "%s:", song->name().value );
        const auto begin = std::chrono::steady_clock::now();
        for ( int part = 0; part < 10; ++part ) {
            const Heard heard = ear.hear( 64 * 15.0 / song->bpm() );
            std::printf( " %.1f", heard.loudness );
            CHECK( heard.loudness > -30 && heard.peak > 3000 && heard.peak < 32000 );
            sum += std::pow( 10, heard.loudness / 10 );
        }
        const double took = std::chrono::duration<double>( std::chrono::steady_clock::now() - begin ).count();
        const double all = 10 * std::log10( sum / 10 );
        std::printf( " dB, together %.1f dB, %.1f%% of one processor\n", all, 100 * took / ( 640 * 15.0 / song->bpm() ) );
        least = std::min( least, all );
        most = std::max( most, all );
        CHECK( ear.hear( 6, 0xffffffffu ).peak < 32000 );
    }
    CHECK( most - least < 3 );
    pass( "M3: every part is heard, nothing reaches the limit and the songs are about equally loud" );
}

void again() {
    // The shortest song; the others end in the same way.
    const auto song = written( SONGS - 1 );
    Ear ear;
    ear.music->pause( false );
    ear.music->song( SONGS - 1 );
    ear.hear( seconds( *song ) - 2 );
    CHECK( ear.music->place().order_index == song->orderCount() - 1 );
    double waited = 0;
    while ( ear.music->place().order_index != 0 || ear.music->place().mode != TransportMode::Song ) {
        ear.hear( 0.1 );
        waited += 0.1;
        CHECK( waited < 2 + 6 );
    }
    CHECK( ear.hear( 5 ).loudness > -30 );
    pass( "M4: a song that has ended begins again" );
}

void standing_still() {
    Ear ear;
    ear.music->pause( false );
    ear.music->song( 2 );
    ear.hear( 12 );
    for ( int way = 0; way < 2; ++way ) {
        const auto stop = [&]( bool on ) { way ? ear.music->mute( on ) : ear.music->pause( on ); };
        stop( true );
        ear.hear( 0.1 );
        const Frame place = ear.music->place().frame;
        CHECK( ear.hear( 20 ).peak == 0 && ear.music->place().frame == place );
        stop( false );
        CHECK( ear.hear( 1 ).loudness > -35 );
        const Frame on = ear.music->place().frame - place;
        CHECK( on > 43000 && on < 46000 && ear.music->place().order_index == 1 );
    }
    // A level that was chosen in silence begins with the sound.
    ear.music->mute( true );
    ear.hear( 0.2 );
    ear.music->song( 0 );
    CHECK( ear.hear( 5 ).peak == 0 );
    ear.music->mute( false );
    ear.hear( 0.5 );
    CHECK( ear.music->playing() == 0 && ear.music->place().order_index == 0 );
    pass( "M5: a song stands still in a pause and goes on where it was" );
}

void projects( const char* folder ) {
    for ( int i = 0; i < SONGS; ++i ) {
        const auto song = written( i );
        CHECK( song->sampleCount() == 0 && song->patternCount() == SONG_PARTS );
        for ( size_t n = 0; n < song->instrumentCount(); ++n ) {
            Instrument synth;
            CHECK( song->instrumentAt( n, synth ) == Result::Ok && synth.type == InstrumentType::Synth && synth.synth.live );
        }
        // RIDDIM wants its own kick drum in the list of a project, also when nothing plays it.
        Sample sample;
        SampleId kick;
        CHECK( sample.name.assign( "Kick.wav" ) && sample.asset.assign( "builtin:kick" ) );
        sample.frames = 7680, sample.sample_rate = 16000;
        CHECK( song->addSample( sample, kick ) == Result::Ok );
        std::vector<uint8_t> bytes( ProjectCodec::max_bytes ), again( ProjectCodec::max_bytes );
        size_t size = 0, size_again = 0;
        CHECK( ProjectCodec::encode( *song, kick, {}, nullptr, 0, bytes.data(), bytes.size(), size ) == Result::Ok );
        const auto back = std::make_unique<SongStore>();
        ProjectCodec::Assets assets{};
        CHECK( ProjectCodec::decode( bytes.data(), size, *back, assets ) == Result::Ok );
        CHECK( ProjectCodec::encode( *back, assets.kick, {}, nullptr, 0, again.data(), again.size(), size_again ) == Result::Ok );
        CHECK( size == size_again && !std::memcmp( bytes.data(), again.data(), size ) );
        if ( !folder ) continue;
        const std::string path = std::string( folder ) + "/" + song->name().value + ".project";
        FILE* file = std::fopen( path.c_str(), "wb" );
        CHECK( file && std::fwrite( bytes.data(), 1, size, file ) == size && !std::fclose( file ) );
        // And the sound itself, raw PCM16, for a person to listen to.
        Ear ear;
        ear.music->pause( false );
        ear.music->song( i );
        file = std::fopen( ( std::string( folder ) + "/" + song->name().value + ".pcm" ).c_str(), "wb" );
        CHECK( file );
        for ( int block = 0; block < int( 100 * 44100 / BLOCK ); ++block ) {
            ear.hear( BLOCK / 44100.0 + 1e-6 );
            CHECK( std::fwrite( ear.data.data(), 4, BLOCK, file ) == BLOCK );
        }
        CHECK( !std::fclose( file ) );
    }
    pass( "M6: the songs are projects of RIDDIM, with synths only" );
}

} // namespace

// music_test <folder> also writes the songs there.
int main( int count, char** words ) {
    std::printf( "Memory for the music: %zu kB\n", sizeof( Music ) / 1024 );
    own_songs();
    right_notes();
    loudness();
    again();
    standing_still();
    projects( count > 1 ? words[1] : nullptr );
    return 0;
}
