//
//  PocketOS Labs - YUANA 3D - the rules
//

// Includes
#include "game.h"
#include <algorithm>
#include <cstdlib>

namespace yuana3d {
namespace {

constexpr int EMPTY = 30000; // Nothing to avoid at the start.
constexpr int HER_LENGTH = 300, HER_WIDTH = 350;

struct Size { int length, width, low, high; };

// Half lengths and widths; from low to high it hurts.
Size size_of( Kind kind ) {
    switch ( kind ) {
    case Kind::Crab: return { 350, 550, 0, 600 };
    case Kind::Rock: return { 450, 600, 0, 9000 };
    case Kind::Log: return { 250, 9000, 0, 650 };
    case Kind::Net: return { 100, 9000, 850, 9000 };
    default: return { 500, 550, 0, 0 };
    }
}

// How high she is, so many steps before or after the top of a jump.
int arc( int from_top ) { return 1848 - 4 * from_top * from_top; }

} // namespace


int speed_at( int way ) { return std::min( LAST_SPEED, FIRST_SPEED + way / 11000 ); }

void Game::start( uint32_t seed ) {
    *this = Game();
    random_ = seed * 2654435761u ^ 0x59554133u;
    if ( !random_ ) random_ = 1;
    last_row = EMPTY;
    while ( last_row < SIGHT ) make_row();
}

int Game::chance( int count ) {
    random_ ^= random_ << 13;
    random_ ^= random_ >> 17;
    random_ ^= random_ << 5;
    return int( ( random_ >> 8 ) % uint32_t( count ) );
}

void Game::add( Kind kind, int lane_of, int32_t at, int high ) {
    for ( Thing& thing : things ) {
        if ( thing.kind != Kind::None ) continue;
        thing = { kind, int8_t( lane_of ), int16_t( high ), at };
        return;
    }
}

// One row, and the mangoes on the way to it. The mangoes show a lane that is good.
void Game::make_row() {
    const int32_t from = last_row;
    // Rounded up: she may be a little faster at the end of the gap.
    const int fast = std::min( LAST_SPEED, speed_at( from ) + 3 );
    const int gap = std::max( LEAST_GAP, 92 - rows / 3 );
    const int32_t at = from + gap * fast;
    int good = chance( 3 ) - 1;
    Kind passed = Kind::None; // What stands in the good lane.

    const int pattern = rows < 4 ? rows : 4 + chance( 12 );
    if ( pattern == 0 ) good = 0, passed = Kind::Crab, add( Kind::Crab, 0, at );
    else if ( pattern == 1 ) good = good ? good : 1, add( Kind::Rock, 0, at );
    else if ( pattern == 2 || pattern == 4 || pattern == 5 ) passed = Kind::Log, add( Kind::Log, 0, at );
    else if ( pattern == 3 || pattern == 6 || pattern == 7 ) passed = Kind::Net, add( Kind::Net, 0, at );
    else {
        // The other lanes are closed by rocks or crabs; the good one is empty or has a crab.
        const int closed = pattern - 8; // 0..7
        for ( int other = -1; other <= 1; ++other ) {
            if ( other == good ) continue;
            if ( closed >= 5 || chance( 3 ) ) add( chance( 3 ) ? Kind::Rock : Kind::Crab, other, at );
        }
        if ( closed % 3 == 0 ) passed = Kind::Crab, add( Kind::Crab, good, at );
    }

    if ( rows > 0 && chance( 4 ) )
        for ( int i = 0; i < 4; ++i ) add( Kind::Mango, good, from + ( 26 + 6 * i ) * fast, 550 );
    if ( ( passed == Kind::Crab || passed == Kind::Log ) && ( rows < 4 || chance( 2 ) ) )
        for ( int i = -1; i <= 1; ++i ) add( Kind::Mango, good, at + i * 9 * fast, arc( 9 * i ) + 550 );

    last_row = at;
    ++rows;
}

void Game::meet( Thing& thing ) {
    const Size size = size_of( thing.kind );
    const bool wide = thing.kind == Kind::Log || thing.kind == Kind::Net;
    if ( std::abs( thing.at - way ) >= size.length + HER_LENGTH ) return;
    if ( !wide && std::abs( thing.lane * LANE - x ) >= size.width + HER_WIDTH ) return;
    const int tall = duck ? DUCKING : STANDING;

    if ( thing.kind == Kind::Mango ) {
        if ( thing.high < y - 350 || thing.high > y + tall + 350 ) return;
        thing.kind = Kind::None;
        ++mangoes;
        events |= TookMango;
        if ( mangoes % MANGOES_FOR_HEART == 0 && hearts < MAX_HEARTS ) ++hearts, events |= GotHeart;
        return;
    }

    if ( y >= size.high || y + tall <= size.low ) return;
    if ( thing.kind == Kind::Crab && y > 0 && rise < 0 ) {
        thing.kind = Kind::None;
        rise = BOUNCE_SPEED;
        ++crabs;
        events |= Stomped;
        return;
    }
    if ( safe ) return;
    --hearts;
    safe = SAFE_STEPS;
    events |= Hurt;
    if ( !hearts ) over = true, events |= Over;
}

void Game::step( const Press& press ) {
    events = 0;
    if ( over ) return;
    ++steps;
    if ( safe ) --safe;
    const bool before = way < FINISH;
    way += speed_at( way );
    if ( before && way >= FINISH ) events |= Finished;

    // To the side.
    const int wanted = std::clamp( lane + int( press.right ) - int( press.left ), -1, 1 );
    if ( wanted != lane ) lane = wanted, events |= Steered;
    const int off = lane * LANE - x;
    x += std::clamp( off, -LANE / LANE_STEPS, LANE / LANE_STEPS );

    // Up and down.
    if ( early ) --early;
    if ( duck ) --duck;
    if ( press.jump ) early = EARLY_JUMP + 1;
    if ( press.duck ) {
        early = 0;
        duck = DUCK_STEPS;
        if ( in_air() ) rise = DIVE_SPEED;
        events |= Ducked;
    }
    if ( early && !in_air() ) {
        early = duck = 0;
        rise = JUMP_SPEED;
        events |= Jumped;
    }
    if ( in_air() ) {
        if ( rise < 0 && duck ) duck = DUCK_STEPS; // The ducking counts from the ground.
        y += rise;
        rise -= GRAVITY;
        if ( y <= 0 ) y = rise = 0, events |= Landed;
    }

    for ( Thing& thing : things ) {
        if ( thing.kind == Kind::None ) continue;
        meet( thing );
        if ( over ) return;
        if ( thing.at < way - 8000 ) thing.kind = Kind::None;
    }
    while ( last_row < way + SIGHT ) make_row();
}

} // namespace yuana3d
