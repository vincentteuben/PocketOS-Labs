//
//  PocketOS Labs - YUANA 3D - music and sounds
//

// Includes
#include "music.h"
#include <algorithm>
#include <cmath>

namespace yuana3d {

using namespace riddim::v2;

namespace {

constexpr size_t BLOCK = 256; // The most that RIDDIM makes at once.
constexpr float FADE = 0.004f; // For each sample, so that it never cracks.

// Bends the loudest peaks instead of cutting them off.
int16_t soft( float value ) {
    constexpr float KNEE = 22000, ROOM = 9000;
    const float size = std::fabs( value );
    if ( size > KNEE ) value = std::copysign( KNEE + ROOM * ( 1 - ROOM / ( ROOM + size - KNEE ) ), value );
    return int16_t( std::lround( value ) );
}

} // namespace

void Music::song( int number ) {
    wanted_ = std::clamp( number, 0, SONGS - 1 );
    playing_ = -1; // Also when it is the same one: from its beginning.
    open_.store( false );
    effects_.band( false );
}

void Music::band() {
    wanted_ = playing_ = -1;
    open_.store( false );
    effects_.tune( 6 );
    effects_.band( true );
}

// RIDDIM handles a command in its next block. True when it handled the last one and is silent.
bool Music::ready() {
    const TransportState state = player_.state();
    if ( asked_ && state.frame == asked_at_ ) return false;
    asked_ = false;
    return state.mode == TransportMode::Stopped;
}

void Music::begin() {
    asked_at_ = player_.state().frame;
    asked_ = player_.request( { CommandType::PlaySong, {} } ) == Result::Ok;
}

void Music::update() {
    if ( !prepared_ ) prepared_ = player_.prepare( {}, store_.limits(), {} ) == Result::Ok;
    if ( !prepared_ ) return;

    const bool silent = ready();
    if ( playing_ >= 0 ) {
        if ( silent ) begin(); // It has ended.
        return;
    }
    if ( asked_ || ( !silent && !closed_.load() ) ) return; // First the old song fades.
    if ( !silent ) {
        asked_at_ = player_.state().frame;
        asked_ = player_.request( { CommandType::Stop, {} } ) == Result::Ok;
        return;
    }
    if ( wanted_ < 0 || !write_song( wanted_, store_ ) || player_.publish( store_, version_ + 1 ) != Result::Ok ) return;
    ++version_;
    playing_ = wanted_;
    begin();
    open_.store( true );
}

void Music::fill( int16_t* out, size_t frames ) {
    if ( !out ) return;
    while ( frames ) {
        const size_t count = std::min( frames, BLOCK );
        effects_.fill( out, count );
        const bool still = paused_.load() || muted_.load(), open = open_.load() && !still;
        // While it stands still RIDDIM gets no time, so it goes on where it was.
        if ( !still || level_ > 0 ) {
            int16_t song[BLOCK * 2]{};
            player_.render( song, count );
            for ( size_t i = 0; i < count; ++i ) {
                level_ = std::clamp( level_ + ( open ? FADE : -FADE ), 0.0f, 1.0f );
                for ( size_t side = 0; side < 2; ++side ) {
                    int16_t& sample = out[i * 2 + side];
                    sample = soft( float( sample ) + float( song[i * 2 + side] ) * level_ );
                }
            }
        }
        closed_.store( level_ <= 0 );
        out += count * 2;
        frames -= count;
    }
}

} // namespace yuana3d
