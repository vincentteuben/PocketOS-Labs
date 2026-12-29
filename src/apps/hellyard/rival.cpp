//
//  PocketOS Labs - HELLYARD - the computer as opponent
//

// Includes
#include "rival.h"
#include <algorithm>
#include <cstdlib>
#include <deque>
#include <map>

namespace hellyard {
namespace {

constexpr int GAP = 1000, JUMP_UP = 1050;

bool body_free( const Arena& arena, Spot at, int32_t up = 0 ) {
    for ( int i = 0; i < arena.solid_count; ++i ) {
        const Solid& s = arena.solids[i];
        if ( at.x + BODY > s.low.x && at.x - BODY < s.high.x && at.z + BODY > s.low.z && at.z - BODY < s.high.z && at.y + TALL + up > s.low.y && at.y < s.high.y ) return false;
    }
    for ( int i = 0; i < arena.barrel_count; ++i ) {
        const Spot& b = arena.barrels[i];
        if ( std::abs( at.x - b.x ) < BODY + BARREL_WIDE && std::abs( at.z - b.z ) < BODY + BARREL_WIDE && at.y < b.y + BARREL_TALL && at.y + TALL > b.y ) return false;
    }
    return true;
}

// Whether he can fall from here to that height.
bool room_down( const Arena& arena, Spot at, int32_t low ) {
    for ( ; at.y > low; at.y -= 400 )
        if ( !body_free( arena, at ) ) return false;
    return true;
}

int turn_between( uint16_t from, uint16_t to ) { return int16_t( uint16_t( to - from ) ); }

} // namespace


Ways::Ways( const Arena& arena ) {
    // On each square, every height on which a body fits and has something under it.
    std::map<std::pair<int, int>, std::vector<int>> there;
    for ( int x = -21; x <= 21; ++x )
        for ( int z = -21; z <= 21; ++z ) {
            std::vector<int32_t> tops;
            for ( int i = 0; i < arena.solid_count; ++i ) {
                const Solid& s = arena.solids[i];
                if ( x * GAP + BODY > s.low.x && x * GAP - BODY < s.high.x && z * GAP + BODY > s.low.z && z * GAP - BODY < s.high.z ) tops.push_back( s.high.y );
            }
            std::sort( tops.begin(), tops.end() );
            tops.erase( std::unique( tops.begin(), tops.end() ), tops.end() );
            for ( const int32_t y : tops ) {
                const Spot at{ x * GAP, y, z * GAP };
                if ( y > 5300 || !body_free( arena, at ) ) continue;
                there[{ x, z }].push_back( int( places_.size() ) );
                Place place;
                place.at = at;
                places_.push_back( place );
            }
        }
    for ( int n = 0; n < int( places_.size() ); ++n ) {
        const Spot at = places_[size_t( n )].at;
        const int x = at.x / GAP, z = at.z / GAP;
        for ( int i = 0; i < 4; ++i ) {
            const auto found = there.find( { x + ( i == 0 ) - ( i == 1 ), z + ( i == 2 ) - ( i == 3 ) } );
            if ( found == there.end() ) continue;
            for ( const int m : found->second ) {
                const Spot to = places_[size_t( m )].at;
                const int32_t up = to.y - at.y;
                if ( up > JUMP_UP ) continue;
                // Halfway there has to be room at the higher of the two.
                Spot half{ ( at.x + to.x ) / 2, std::max( at.y, to.y ), ( at.z + to.z ) / 2 }, above = at;
                above.y = half.y;
                if ( !body_free( arena, half ) || !body_free( arena, above ) || !room_down( arena, { to.x, at.y, to.z }, to.y ) ) continue;
                places_[size_t( n )].next.push_back( m );
            }
        }
        for ( int i = 0; i < arena.pad_count; ++i ) {
            const Pad& pad = arena.pads[i];
            if ( std::abs( at.x - pad.at.x ) > 700 || std::abs( at.z - pad.at.z ) > 700 || at.y != pad.at.y ) continue;
            const int32_t high = pad.up * pad.up / 10 - 300;
            for ( int m = 0; m < int( places_.size() ); ++m ) {
                const Spot to = places_[size_t( m )].at;
                if ( to.y < 1500 || to.y > high || std::abs( to.x - pad.at.x ) > 2600 || std::abs( to.z - pad.at.z ) > 2600 ) continue;
                if ( first_solid( arena, { pad.at.x, to.y + 200, pad.at.z }, { to.x, to.y + 200, to.z } ) != CLEAR ) continue;
                places_[size_t( n )].next.push_back( m );
                places_[size_t( n )].pad = true;
            }
        }
    }
    back_.resize( places_.size() );
    for ( int n = 0; n < int( places_.size() ); ++n )
        for ( const int m : places_[size_t( n )].next ) back_[size_t( m )].push_back( n );
}

int Ways::nearest( Spot at ) const {
    int best = -1;
    int64_t least = INT64_MAX;
    for ( int n = 0; n < int( places_.size() ); ++n ) {
        const Spot& p = places_[size_t( n )].at;
        const int64_t x = p.x - at.x, z = p.z - at.z, y = p.y - at.y;
        const int64_t far = x * x + z * z + y * y * 6;
        if ( far < least ) least = far, best = n;
    }
    return best;
}

std::vector<int> Ways::toward( int goal ) const {
    std::vector<int> far( places_.size(), -1 );
    if ( goal < 0 ) return far;
    std::deque<int> open{ goal };
    far[size_t( goal )] = 0;
    while ( !open.empty() ) {
        const int n = open.front();
        open.pop_front();
        for ( const int m : back_[size_t( n )] )
            if ( far[size_t( m )] < 0 ) far[size_t( m )] = far[size_t( n )] + 1, open.push_back( m );
    }
    return far;
}


void Rival::start( const Arena& arena, const Ways& ways, int me, Skill skill, uint32_t seed ) {
    *this = {};
    arena_ = &arena, ways_ = &ways, me_ = me, skill_ = skill;
    chance_ = seed * 747796405u | 1;
}

int Rival::roll( int most ) {
    chance_ ^= chance_ << 13, chance_ ^= chance_ >> 17, chance_ ^= chance_ << 5;
    return most > 0 ? int( chance_ % uint32_t( most ) ) : 0;
}

bool Rival::visible( const Fight& fight ) const {
    const Fighter &own = fight.fighters[size_t( me_ )], &other = fight.fighters[size_t( 1 - me_ )];
    if ( other.out ) return false;
    const uint16_t way = angle_to( other.at.x - own.at.x, other.at.z - own.at.z );
    // As wide as a screen shows, or close behind: one hears that.
    if ( std::abs( turn_between( hands_.yaw, way ) ) > 10500 && distance( own.at, other.at ) > 4500 ) return false;
    const Spot eyes{ own.at.x, own.at.y + EYES, own.at.z };
    return first_solid( *arena_, eyes, { other.at.x, other.at.y + 1000, other.at.z } ) == CLEAR || first_solid( *arena_, eyes, { other.at.x, other.at.y + 1650, other.at.z } ) == CLEAR;
}

void Rival::choose( const Fight& fight ) {
    const Fighter& own = fight.fighters[size_t( me_ )];
    const auto& places = ways_->places();
    Spot want = places[size_t( roll( int( places.size() ) ) )].at;
    // What it needs most, as far as it knows that it lies there.
    int best = -1;
    for ( int i = 0; i < arena_->store_count; ++i ) {
        if ( taken_[i] && fight.steps < taken_[i] + SUPPLY_STEPS ) continue;
        const Store& store = arena_->stores[i];
        int need = 0;
        switch ( store.kind ) {
        case Supply::Health: need = ( FULL - own.health ) * 2; break;
        case Supply::Armour: need = ( FULL - own.armour ) * 3 / 4; break;
        case Supply::Bullets: need = 50 - own.ammo[Rattler]; break;
        case Supply::Rockets: need = 80 - own.ammo[Rocket] * 10; break;
        case Supply::Bolts: need = 60 - own.ammo[Bolt] * 10; break;
        case Supply::Dynamite: need = 30 - own.dynamite * 10; break;
        }
        need += 40 - distance( store.at, own.at ) / 1000 + roll( 30 );
        if ( need > 45 && need > best ) best = need, want = store.at;
    }
    if ( since_ < 400 && own.health > 40 && roll( 3 ) ) want = last_;
    goal_ = ways_->nearest( want );
    goal_steps_ = 900;
    far_ = ways_->toward( goal_ );
}

Hands Rival::think( const Fight& fight ) {
    const Fighter &own = fight.fighters[size_t( me_ )], &other = fight.fighters[size_t( 1 - me_ )];
    hands_.buttons = 0;
    hands_.side = hands_.ahead = 0;
    if ( fight.winner >= 0 || own.out ) {
        hands_.yaw = own.yaw, hands_.pitch = 0;
        goal_ = -1, seen_ = 0, since_ = 999;
        return hands_;
    }
    if ( own.safe == SAFE_STEPS - 1 ) hands_.yaw = own.yaw;

    // Eyes and ears.
    if ( visible( fight ) ) ++seen_, since_ = 0, last_ = other.at;
    else seen_ = 0, since_ = std::min( since_ + 1, 999 );
    for ( int i = 0; i < fight.event_count; ++i ) {
        const Event& e = fight.events[size_t( i )];
        if ( e.what == What::Shot && e.who != me_ && distance( e.at, own.at ) < 25000 && since_ > 60 ) since_ = 60, last_ = e.at;
        if ( e.what == What::Took && e.who == me_ && e.much < MOST_STORES ) taken_[e.much] = fight.steps;
    }

    // Where to.
    if ( goal_ >= 0 && far_[size_t( ways_->nearest( own.at ) )] <= 0 ) {
        goal_ = -1;
        // Whatever lay here is his now, or somebody else was first: now it knows.
        for ( int i = 0; i < arena_->store_count; ++i )
            if ( distance( arena_->stores[i].at, own.at ) < 900 ) taken_[i] = fight.steps;
    }
    if ( goal_ < 0 || --goal_steps_ < 0 ) choose( fight );
    if ( fight.steps % 40 == 0 ) {
        stuck_ = distance( before_, own.at ) < 700 ? stuck_ + 1 : 0;
        before_ = own.at;
        if ( stuck_ > 1 ) choose( fight );
        if ( stuck_ > 2 ) lost_ = 30, lost_way_ = uint16_t( roll( 65536 ) ); // The way that it knows does not work here: first a bit somewhere else.
    }
    const auto& places = ways_->places();
    const int here = ways_->nearest( own.at );
    int next = here;
    for ( const int m : places[size_t( here )].next )
        if ( far_[size_t( m )] >= 0 && far_[size_t( m )] < far_[size_t( next )] ) next = m;
    if ( far_[size_t( here )] < 0 ) goal_ = -1;
    Spot walk = places[size_t( next )].at;
    const bool by_pad = places[size_t( here )].pad && walk.y > own.at.y + JUMP_UP && own.ground;
    if ( by_pad )
        for ( int i = 0; i < arena_->pad_count; ++i )
            if ( distance( arena_->pads[i].at, own.at ) < 1800 ) walk = arena_->pads[i].at;

    const bool fights = seen_ > skill_.notices;
    const int32_t far = distance( own.at, last_ );
    int32_t way_x = walk.x - own.at.x, way_z = walk.z - own.at.z;
    int pace = 100;
    if ( fights && own.ground && far < 14000 && !by_pad ) {
        // Around the other one, and away when he is too close for rockets.
        if ( --dodge_steps_ < 0 ) dodge_ = roll( 2 ) ? 1 : -1, dodge_steps_ = ( 25 + roll( 50 ) ) * 100 / std::max( skill_.pace, 20 ); // Who is slower also turns back less often.
        const uint16_t to = angle_to( last_.x - own.at.x, last_.z - own.at.z );
        const Spot side = toward( uint16_t( to + dodge_ * 16384 ), 0, 1000 ), on = toward( to, 0, far > 9000 ? 600 : far < 3500 ? -600 : 0 );
        const Spot there{ own.at.x + side.x + on.x, own.at.y, own.at.z + side.z + on.z };
        // Not off the deck, and not into a wall.
        if ( body_free( *arena_, there ) && first_solid( *arena_, { there.x, there.y + 300, there.z }, { there.x, there.y - 900, there.z } ) != CLEAR ) way_x = side.x + on.x, way_z = side.z + on.z, pace = skill_.pace;
        else dodge_steps_ = 0;
    }

    if ( lost_ > 0 ) {
        --lost_;
        const Spot off = toward( lost_way_, 0, 1000 );
        way_x = off.x, way_z = off.z;
    }

    // Look: at him, at where he was, or along the way.
    uint16_t want_yaw = hands_.yaw;
    int want_pitch = 0;
    if ( fight.steps % 24 == 0 ) off_yaw_ = roll( skill_.misses * 2 + 1 ) - skill_.misses, off_pitch_ = ( roll( skill_.misses * 2 + 1 ) - skill_.misses ) / 3;
    if ( seen_ ) {
        Spot aim{ other.at.x, other.at.y + 1000, other.at.z };
        if ( own.weapon == Rocket ) {
            const int32_t steps = far / 550;
            aim.x += other.speed.x * steps, aim.z += other.speed.z * steps;
            if ( other.ground ) aim.y = other.at.y + 300;
        }
        const Spot eyes{ own.at.x, own.at.y + EYES, own.at.z };
        const int32_t x = aim.x - eyes.x, z = aim.z - eyes.z, flat = root( int64_t( x ) * x + int64_t( z ) * z );
        want_yaw = uint16_t( angle_to( x, z ) + off_yaw_ );
        want_pitch = int16_t( angle_to( aim.y - eyes.y, flat ) ) + off_pitch_;
    } else if ( since_ < 150 && since_ < 999 ) want_yaw = angle_to( last_.x - own.at.x, last_.z - own.at.z );
    else if ( way_x || way_z ) want_yaw = angle_to( way_x, way_z );
    const int turn = turn_between( hands_.yaw, want_yaw );
    hands_.yaw = uint16_t( hands_.yaw + std::clamp( turn / 3 + ( turn > 0 ) - ( turn < 0 ), -skill_.turns, skill_.turns ) );
    hands_.pitch = int16_t( std::clamp( hands_.pitch + std::clamp( ( want_pitch - hands_.pitch ) / 3, -skill_.turns, skill_.turns ), -15000, 15000 ) );

    // Walk there, whichever way it looks.
    if ( std::abs( way_x ) + std::abs( way_z ) > 120 ) {
        const uint16_t to = uint16_t( angle_to( way_x, way_z ) - hands_.yaw );
        hands_.side = int8_t( sine( to ) * pace / 16384 ), hands_.ahead = int8_t( cosine( to ) * pace / 16384 );
    }
    if ( own.ground && !( own.held & Jump ) && ( ( walk.y > own.at.y + CLIMB && !by_pad ) || stuck_ > 0 || ( fights && roll( 1000 ) < skill_.hops ) ) ) hands_.buttons |= Jump;

    // Which weapon, and when.
    if ( fights ) {
        uint8_t weapon = Hailstorm;
        if ( far > 5500 && own.ammo[Rocket] && far < 22000 ) weapon = Rocket;
        else if ( far > 9000 && own.ammo[Bolt] ) weapon = Bolt;
        else if ( far > 4500 && own.ammo[Rattler] ) weapon = Rattler;
        if ( fight.steps % 45 == 0 || ( hands_.weapon != Hailstorm && !own.ammo[hands_.weapon] ) ) hands_.weapon = weapon;
        if ( fight.steps % 30 == 0 ) rests_ = roll( 100 ) < skill_.rests;
        const int close = 500 + 900000 / std::max( far, 500 );
        if ( !rests_ && std::abs( turn_between( hands_.yaw, want_yaw ) ) < close && std::abs( want_pitch - hands_.pitch ) < close ) hands_.buttons |= Fire;
        if ( own.dynamite && far > 5000 && far < 10000 && roll( 400 ) < 2 ) hands_.buttons |= Throw;
    } else if ( since_ < 120 && since_ > 30 && own.dynamite && far > 5000 && far < 13000 && roll( 250 ) == 0 ) hands_.buttons |= Throw;
    return hands_;
}

} // namespace hellyard
