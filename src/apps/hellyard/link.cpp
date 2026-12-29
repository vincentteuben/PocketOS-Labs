//
//  PocketOS Labs - HELLYARD - one fight on two devices
//

// Includes
#include "link.h"
#include <algorithm>
#include <cstdlib>

namespace hellyard {
namespace {

constexpr uint32_t RING = 256;
constexpr uint32_t SUM_EVERY = 32;
constexpr size_t HEAD = 40, HAND = 7, TAIL = 4;
constexpr int MOST_HANDS = int( ( MOST_PACKET - HEAD - TAIL ) / HAND );

void put( uint8_t* at, uint32_t v ) { at[0] = uint8_t( v ), at[1] = uint8_t( v >> 8 ), at[2] = uint8_t( v >> 16 ), at[3] = uint8_t( v >> 24 ); }
uint32_t get( const uint8_t* at ) { return uint32_t( at[0] ) | uint32_t( at[1] ) << 8 | uint32_t( at[2] ) << 16 | uint32_t( at[3] ) << 24; }

uint32_t sum_of( const uint8_t* bytes, size_t count ) {
    uint32_t h = 2166136261u;
    for ( size_t i = 0; i < count; ++i ) h = ( h ^ bytes[i] ) * 16777619u;
    return h ^ h >> 15;
}

void pack( uint8_t* at, const Hands& h ) {
    at[0] = uint8_t( h.side ), at[1] = uint8_t( h.ahead );
    at[2] = uint8_t( h.yaw ), at[3] = uint8_t( h.yaw >> 8 );
    at[4] = uint8_t( uint16_t( h.pitch ) ), at[5] = uint8_t( uint16_t( h.pitch ) >> 8 );
    at[6] = uint8_t( ( h.buttons & 15 ) | h.weapon << 4 );
}

Hands unpack( const uint8_t* at ) {
    Hands h;
    h.side = int8_t( at[0] ), h.ahead = int8_t( at[1] );
    h.yaw = uint16_t( at[2] | at[3] << 8 );
    h.pitch = int16_t( uint16_t( at[4] | at[5] << 8 ) );
    h.buttons = at[6] & 15, h.weapon = at[6] >> 4;
    return h;
}

// The same thing seen twice: once as a guess, once for real.
bool alike( const Event& a, const Event& b ) {
    // Barrels never move: a blast next to it is another barrel.
    if ( a.what == What::Blast && a.kind == 1 && distance( a.at, b.at ) > 0 ) return false;
    return a.what == b.what && a.who == b.who && a.kind == b.kind && distance( a.at, b.at ) < 2500;
}

} // namespace


void Link::open( const Arena& arena, int me, uint32_t seed, int hero, int field, Fields fields ) {
    *this = {};
    arena_ = fields && !( me & 1 ) ? &fields( field ) : &arena;
    choice_ = uint8_t( ( hero & 15 ) | ( field & 15 ) << 4 ), fields_ = fields;
    me_ = me & 1;
    seed_ = seed;
    state_ = State::Greeting;
    kept_.resize( KEPT );
    if ( !me_ ) now_.start( *arena_, seed );
    // The first hands do nothing.
    mine_ = theirs_ = HAND_DELAY;
}

Hands Link::guess( uint32_t number ) const {
    const int other = 1 - me_;
    if ( number < theirs_ ) return hands_[other][number % RING];
    // He goes on with what he did.
    return hands_[other][( theirs_ - 1 ) % RING];
}

void Link::show( Kept& kept ) {
    std::vector<bool> used( kept.shown.size() );
    const size_t before = kept.shown.size();
    for ( int i = 0; i < now_.event_count; ++i ) {
        const Event& e = now_.events[size_t( i )];
        bool known = false;
        for ( size_t k = 0; k < before && !known; ++k )
            if ( !used[k] && alike( kept.shown[k], e ) ) used[k] = known = true;
        // A guess is often off by a step or a few.
        for ( uint32_t off = 1; off <= 12 && !known; ++off )
            for ( const uint32_t near : { now_.steps - 1 - off, now_.steps - 1 + off } ) {
                Kept& other = kept_[near % KEPT];
                if ( known || other.before.steps != near || e.what == What::Trail || e.what == What::Shot || e.what == What::Hurt || e.what == What::Impact ) continue;
                known = std::any_of( other.shown.begin(), other.shown.end(), [&]( const Event& o ) { return alike( o, e ); } );
            }
        if ( known ) continue;
        kept.shown.push_back( e );
        fresh_.push_back( e );
    }
}

void Link::go( uint32_t number, bool old ) {
    Kept& kept = kept_[number % KEPT];
    kept.before = now_;
    if ( !old ) kept.shown.clear();
    kept.used[me_] = hands_[me_][number % RING];
    kept.used[1 - me_] = guess( number );
    now_.step( *arena_, kept.used );
    show( kept );
}

void Link::check() {
    // A step is sure when the hands of both are known.
    const uint32_t sure = std::min( { mine_, theirs_, next_ } );
    for ( ; sure_ < sure; ++sure_ ) {
        if ( ( sure_ + 1 ) % SUM_EVERY ) continue;
        const uint32_t step = sure_ + 1;
        const Fight& then = step == next_ ? now_ : kept_[step % KEPT].before;
        sum_step_ = step, sum_ = then.sum();
        my_sums_[step / SUM_EVERY % 8] = { step, sum_ };
    }
    const Sum& own = my_sums_[their_sum_.step / SUM_EVERY % 8];
    if ( their_sum_.step && own.step == their_sum_.step && own.sum != their_sum_.sum ) state_ = State::Differs;
}

bool Link::step( const Hands& mine ) {
    fresh_.clear();
    if ( state_ == State::Greeting || state_ == State::Fighting ) ++calls_;
    if ( state_ == State::Greeting && calls_ > GREETING_STEPS ) state_ = State::Lost;
    if ( state_ != State::Fighting ) return false;
    if ( ++silence_ > LOST_STEPS ) {
        state_ = State::Lost;
        return false;
    }

    if ( wrong_ < next_ ) {
        const uint32_t until = next_;
        now_ = kept_[wrong_ % KEPT].before;
        for ( uint32_t n = wrong_; n < until; ++n ) go( n, true ), ++again_;
    }
    wrong_ = ~0u;
    check();
    if ( state_ != State::Fighting ) return false;

    if ( next_ >= theirs_ + MOST_GUESSED || mine_ >= heard_ + RING / 2 ) return false;
    // Who is ahead waits now and then, so that both guess equally little.
    const int ahead = int( next_ ) - other_next_ - trip_ / 2;
    if ( eased_ ) --eased_;
    else if ( ahead - ahead_theirs_ > 2 ) {
        eased_ = 10;
        return false;
    }

    hands_[me_][mine_ % RING] = mine;
    ++mine_;
    go( next_++, false );
    check();
    return state_ == State::Fighting;
}

size_t Link::send( uint8_t* out, size_t capacity ) {
    if ( ( state_ != State::Greeting && state_ != State::Fighting && state_ != State::OtherVersion && state_ != State::Differs ) || !out || capacity < MOST_PACKET ) return 0;
    out[0] = 'B', out[1] = 'D', out[2] = VERSION, out[3] = uint8_t( me_ );
    put( out + 4, seed_ );
    put( out + 8, next_ );
    put( out + 12, theirs_ );
    put( out + 16, sum_step_ );
    put( out + 20, sum_ );
    put( out + 24, calls_ );
    put( out + 28, echo_ ? echo_ : 0 );
    put( out + 32, echo_ ? calls_ - echo_at_ : 0 );
    const int ahead = std::clamp( int( next_ ) - other_next_ - trip_ / 2, -100, 100 );
    out[36] = uint8_t( int8_t( state_ == State::Fighting ? ahead : 0 ) );
    out[37] = uint8_t( state_ );
    const uint32_t first = std::max<uint32_t>( heard_, HAND_DELAY );
    const int count = std::clamp( int( mine_ - first ), 0, std::min( MOST_HANDS, 60 ) );
    out[38] = uint8_t( count ), out[39] = choice_;
    for ( int i = 0; i < count; ++i ) pack( out + HEAD + size_t( i ) * HAND, hands_[me_][( first + uint32_t( i ) ) % RING] );
    size_t size = HEAD + size_t( count ) * HAND;
    // Where the hands begin is what the other one said that he has; send it along to be sure.
    put( out + size, first );
    size += 4;
    put( out + size, sum_of( out, size ) );
    return size + 4;
}

void Link::receive( const uint8_t* in, size_t size ) {
    if ( ( state_ != State::Greeting && state_ != State::Fighting ) || !in || size < HEAD + 8 || size > MOST_PACKET || in[0] != 'B' || in[1] != 'D' ) return;
    if ( get( in + size - 4 ) != sum_of( in, size - 4 ) || in[3] != 1 - me_ ) return;
    if ( in[2] != VERSION ) {
        state_ = State::OtherVersion;
        return;
    }
    const int count = in[38];
    if ( count > MOST_HANDS || size != HEAD + size_t( count ) * HAND + 8 ) return;
    if ( in[37] == uint8_t( State::OtherVersion ) ) {
        state_ = State::OtherVersion;
        return;
    }

    if ( state_ == State::Greeting ) {
        // Number 0 waits until number 1 has the seed.
        if ( me_ ) {
            seed_ = get( in + 4 );
            choice_ = uint8_t( ( choice_ & 15 ) | ( in[39] & 0xf0 ) );
            if ( fields_ ) arena_ = &fields_( field() );
            now_.start( *arena_, seed_ );
        } else if ( get( in + 4 ) != seed_ ) return;
        other_choice_ = in[39];
        state_ = State::Fighting;
    } else if ( get( in + 4 ) != seed_ ) return;
    if ( in[37] == uint8_t( State::Differs ) ) {
        state_ = State::Differs;
        return;
    }
    silence_ = 0;

    const uint32_t first = get( in + size - 8 ), has = get( in + 12 ), other_next = get( in + 8 );
    if ( has > mine_ || first > theirs_ + RING || other_next > next_ + RING * 4 ) return;
    heard_ = std::max( heard_, has );
    if ( int( other_next ) >= other_next_ ) {
        other_next_ = int( other_next );
        ahead_theirs_ = int8_t( in[36] );
        echo_ = get( in + 24 ), echo_at_ = calls_;
        const uint32_t back = get( in + 28 ), held = get( in + 32 );
        if ( back && back <= calls_ && held <= calls_ - back ) {
            const int trip = int( std::min<uint32_t>( calls_ - back - held, 200 ) );
            trip_ = trip_ ? ( trip_ * 7 + trip + 4 ) / 8 : trip;
        }
        const Sum theirs{ get( in + 16 ), get( in + 20 ) };
        if ( theirs.step % SUM_EVERY == 0 && theirs.step >= their_sum_.step ) their_sum_ = theirs;
    }

    for ( uint32_t i = 0; i < uint32_t( count ); ++i ) {
        const uint32_t number = first + i;
        if ( number != theirs_ || theirs_ >= next_ + RING / 2 ) continue; // Known already, or not its turn.
        const Hands h = unpack( in + HEAD + i * HAND );
        hands_[1 - me_][number % RING] = h;
        ++theirs_;
        if ( number < next_ && kept_[number % KEPT].used[1 - me_] != h ) wrong_ = std::min( wrong_, number );
    }
}

} // namespace hellyard
