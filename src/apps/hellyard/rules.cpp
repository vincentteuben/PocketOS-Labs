//
//  PocketOS Labs - HELLYARD - the rules of the fight
//

// Includes
#include "rules.h"
#include <algorithm>
#include <cstdlib>

namespace hellyard {
namespace {

constexpr int GRAVITY = 5, JUMP = 108, SWITCH = 15, FAST = 420;
constexpr int PELLETS = 10, PELLET_HARM = 9, BULLET_HARM = 7, BOLT_HARM = 75;
constexpr int ROCKET_SPEED = 550, STICK_SPEED = 210;
constexpr int32_t REACH = 90000;

// A quarter of a sine in 256 pieces, made by the compiler.
constexpr double series( double x ) {
    double term = x, sum = x;
    for ( int i = 1; i < 10; ++i ) term *= -x * x / double( ( 2 * i ) * ( 2 * i + 1 ) ), sum += term;
    return sum;
}
struct Table {
    int32_t at[257]{};
    constexpr Table() {
        for ( int i = 0; i <= 256; ++i ) at[i] = int32_t( series( 1.5707963267948966 * i / 256 ) * 16384 + 0.5 );
    }
};
constexpr Table SINES;

int32_t& part( Spot& s, int axis ) { return axis == 0 ? s.x : axis == 1 ? s.y : s.z; }

bool overlap( const Spot& at, const Spot& low, const Spot& high ) {
    return at.x + BODY > low.x && at.x - BODY < high.x && at.y + TALL > low.y && at.y < high.y && at.z + BODY > low.z && at.z - BODY < high.z;
}

void barrel_box( const Spot& at, Spot& low, Spot& high ) {
    low = { at.x - BARREL_WIDE, at.y, at.z - BARREL_WIDE };
    high = { at.x + BARREL_WIDE, at.y + BARREL_TALL, at.z + BARREL_WIDE };
}

Spot low_of( const Fighter& f ) { return { f.at.x - BODY, f.at.y, f.at.z - BODY }; }
Spot high_of( const Fighter& f ) { return { f.at.x + BODY, f.at.y + TALL, f.at.z + BODY }; }

} // namespace


int32_t sine( uint16_t angle ) {
    const int quarter = angle >> 14;
    int32_t place = angle & 16383;
    if ( quarter & 1 ) place = 16384 - place;
    const int32_t i = place >> 6, rest = place & 63;
    const int32_t value = i >= 256 ? SINES.at[256] : SINES.at[i] + ( SINES.at[i + 1] - SINES.at[i] ) * rest / 64;
    return quarter & 2 ? -value : value;
}

Spot toward( uint16_t yaw, int16_t pitch, int32_t far ) {
    const int64_t flat = int64_t( cosine( uint16_t( pitch ) ) ) * far / 16384;
    return { int32_t( flat * sine( yaw ) / 16384 ), int32_t( int64_t( sine( uint16_t( pitch ) ) ) * far / 16384 ), int32_t( flat * cosine( yaw ) / 16384 ) };
}

uint16_t angle_to( int32_t x, int32_t z ) {
    // Halving sixteen times finds the angle to one unit.
    if ( !x && !z ) return 0;
    uint16_t best = z >= 0 ? ( x >= 0 ? 0 : 49152 ) : ( x >= 0 ? 16384 : 32768 );
    for ( uint16_t bit = 8192; bit; bit = uint16_t( bit >> 1 ) ) {
        const uint16_t next = uint16_t( best + bit );
        if ( int64_t( x ) * cosine( next ) - int64_t( z ) * sine( next ) >= 0 ) best = next;
    }
    return best;
}

int32_t root( int64_t n ) {
    if ( n <= 0 ) return 0;
    int64_t r = 0;
    for ( int64_t bit = int64_t( 1 ) << 30; bit; bit >>= 1 )
        if ( ( r + bit ) * ( r + bit ) <= n ) r += bit;
    return int32_t( r );
}

int32_t distance( Spot a, Spot b ) {
    const int64_t x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return root( x * x + y * y + z * z );
}

int32_t meets( Spot a, Spot b, Spot low, Spot high ) {
    int64_t enter = 0, leave = 65536;
    for ( int axis = 0; axis < 3; ++axis ) {
        const int64_t from = part( a, axis ), way = part( b, axis ) - from, lo = part( low, axis ), hi = part( high, axis );
        if ( !way ) {
            if ( from <= lo || from >= hi ) return CLEAR;
            continue;
        }
        int64_t one = ( lo - from ) * 65536 / way, two = ( hi - from ) * 65536 / way;
        if ( one > two ) std::swap( one, two );
        enter = std::max( enter, one ), leave = std::min( leave, two );
        if ( enter >= leave ) return CLEAR;
    }
    return int32_t( enter );
}

int32_t first_solid( const Arena& arena, Spot a, Spot b ) {
    int32_t first = CLEAR;
    for ( int i = 0; i < arena.solid_count; ++i ) first = std::min( first, meets( a, b, arena.solids[i].low, arena.solids[i].high ) );
    return first;
}


// -- Small helpers.

void Fight::tell( const Event& event ) {
    if ( event_count < MOST_EVENTS ) events[size_t( event_count++ )] = event;
}

int Fight::roll( int most ) {
    chance ^= chance << 13, chance ^= chance >> 17, chance ^= chance << 5;
    return int( chance % uint32_t( most * 2 + 1 ) ) - most;
}

void Fight::clean( const Arena& arena ) {
    winner = -1;
    flying.fill( {} );
    barrels.fill( {} );
    stores.fill( 0 );
    for ( int who = 0; who < 2; ++who ) {
        Fighter& f = fighters[size_t( who )];
        f = {};
        f.at = arena.starts[who].at, f.yaw = arena.starts[who].yaw;
        f.safe = SAFE_STEPS;
    }
}

void Fight::start( const Arena& arena, uint32_t seed ) {
    *this = {};
    chance = seed * 2654435761u | 1;
    clean( arena );
}


// -- Walking.

bool Fight::blocked( const Arena& arena, const Spot& at ) const {
    if ( arena.edge && ( std::abs( at.x ) + BODY > arena.edge || std::abs( at.z ) + BODY > arena.edge ) ) return true;
    for ( int i = 0; i < arena.solid_count; ++i )
        if ( overlap( at, arena.solids[i].low, arena.solids[i].high ) ) return true;
    for ( int i = 0; i < arena.barrel_count; ++i ) {
        if ( barrels[size_t( i )].gone ) continue;
        Spot low, high;
        barrel_box( arena.barrels[i], low, high );
        if ( overlap( at, low, high ) ) return true;
    }
    return false;
}

// Moves as far as possible along one axis. True when something stood in the way.
bool Fight::push( const Arena& arena, Fighter& f, int axis, int32_t way ) {
    if ( !way ) return false;
    Spot next = f.at;
    part( next, axis ) += way;
    if ( !blocked( arena, next ) ) {
        f.at = next;
        return false;
    }
    if ( axis != 1 && f.ground ) {
        // A low step: up, and gravity does the rest.
        for ( int up = 50; up <= CLIMB; up += 50 ) {
            Spot higher = next;
            higher.y += up;
            if ( blocked( arena, higher ) ) continue;
            Spot above = f.at;
            above.y += up;
            if ( blocked( arena, above ) ) break;
            f.at = higher;
            return false;
        }
    }
    // Up to the thing itself, by halves.
    int32_t free = 0;
    for ( int32_t half = std::abs( way ) / 2; ; half /= 2 ) {
        const int32_t tried = free + std::max( half, 1 );
        Spot at = f.at;
        part( at, axis ) += way > 0 ? tried : -tried;
        if ( tried < std::abs( way ) && !blocked( arena, at ) ) free = tried;
        if ( half <= 1 ) break;
    }
    part( f.at, axis ) += way > 0 ? free : -free;
    return true;
}

void Fight::walk( const Arena& arena, int who, const Hands& hands ) {
    Fighter& f = fighters[size_t( who )];
    f.yaw = hands.yaw;
    f.pitch = std::clamp<int16_t>( hands.pitch, -16000, 16000 );

    int32_t side = std::clamp<int>( hands.side, -100, 100 ), ahead = std::clamp<int>( hands.ahead, -100, 100 );
    const int32_t size = root( int64_t( side * side + ahead * ahead ) * 10000 ); // In hundredths.
    if ( size > 10000 ) side = side * 10000 / size, ahead = ahead * 10000 / size;
    const int32_t s = sine( f.yaw ), c = cosine( f.yaw );
    const int32_t want_x = ( side * c + ahead * s ) / 100 * WALK / 16384, want_z = ( ahead * c - side * s ) / 100 * WALK / 16384;
    // Thrown by an explosion he keeps his speed in the air.
    const int32_t grip = f.ground ? 4 : 18;
    const auto nearer = [&]( int32_t have, int32_t want ) {
        const int32_t gap = want - have;
        return have + ( gap / grip ? gap / grip : gap > 0 ? 1 : gap < 0 ? -1 : 0 );
    };
    if ( f.ground || side || ahead ) f.speed.x = nearer( f.speed.x, want_x ), f.speed.z = nearer( f.speed.z, want_z );

    if ( ( hands.buttons & Jump ) && !( f.held & Jump ) && f.ground ) {
        f.speed.y = JUMP;
        f.ground = false;
        tell( { What::Jumped, uint8_t( who ), 0, 0, f.at, f.at } );
    }
    f.speed.y = std::max( f.speed.y - GRAVITY, -FAST );

    if ( push( arena, f, 0, f.speed.x ) ) f.speed.x = 0;
    if ( push( arena, f, 2, f.speed.z ) ) f.speed.z = 0;
    const bool was = f.ground;
    const int32_t falls = f.speed.y;
    if ( was && falls <= 0 ) {
        // Down a stair he keeps his feet on it.
        const int32_t before = f.at.y;
        f.ground = push( arena, f, 1, -CLIMB );
        if ( !f.ground ) f.at.y = before, push( arena, f, 1, falls );
        else f.speed.y = 0;
    } else if ( push( arena, f, 1, falls ) ) {
        f.ground = falls < 0;
        f.speed.y = 0;
        if ( f.ground ) tell( { What::Landed, uint8_t( who ), 0, int16_t( -falls ), f.at, f.at } );
    } else f.ground = false;

    if ( f.ground )
        for ( int i = 0; i < arena.pad_count; ++i ) {
            const Pad& pad = arena.pads[i];
            if ( std::abs( f.at.x - pad.at.x ) > 800 || std::abs( f.at.z - pad.at.z ) > 800 || std::abs( f.at.y - pad.at.y ) > 200 ) continue;
            f.speed.y = pad.up;
            f.ground = false;
            tell( { What::Padded, uint8_t( who ), 0, 0, f.at, f.at } );
        }
}


// -- Shooting.

void Fight::harm( int who, int by, int much ) {
    const Fighter& f = fighters[size_t( who )];
    if ( much <= 0 || f.out || f.safe || winner >= 0 ) return;
    hurt_[who] += much;
    if ( hurt_by_[who] != 2 - who || by != who ) hurt_by_[who] = uint8_t( by + 1 );
}

void Fight::bullet( const Arena& arena, int who, uint8_t weapon, Spot from, Spot to, int much, bool through ) {
    int32_t end = first_solid( arena, from, to );
    const bool wall = end != CLEAR;
    if ( !wall ) end = 65536;

    const int other = 1 - who;
    const Fighter& target = fighters[size_t( other )];
    int32_t body = target.out ? CLEAR : meets( from, to, low_of( target ), high_of( target ) );
    int barrel = -1;
    int32_t nearest = CLEAR;
    for ( int i = 0; i < arena.barrel_count; ++i ) {
        Barrel& b = barrels[size_t( i )];
        if ( b.gone || b.fuse ) continue;
        Spot low, high;
        barrel_box( arena.barrels[i], low, high );
        const int32_t t = meets( from, to, low, high );
        if ( t >= end ) continue;
        if ( through ) b.health = int16_t( b.health - much ), b.by = uint8_t( who );
        else if ( t < nearest ) nearest = t, barrel = i;
    }
    bool struck = false;
    if ( !through && nearest < end && nearest < body ) {
        Barrel& b = barrels[size_t( barrel )];
        b.health = int16_t( b.health - much ), b.by = uint8_t( who );
        end = nearest, struck = true;
    } else if ( body < end ) {
        harm( other, who, much );
        if ( !through ) end = body, struck = true;
    }
    const Spot stop = along( from, to, end );
    tell( { What::Trail, uint8_t( who ), weapon, 0, from, stop } );
    if ( wall && !struck ) tell( { What::Impact, uint8_t( who ), weapon, 0, stop, from } );
}

void Fight::shoot( const Arena& arena, int who, const Hands& hands ) {
    Fighter& f = fighters[size_t( who )];
    if ( f.wait ) --f.wait;
    if ( f.throw_wait ) --f.throw_wait;
    if ( hands.weapon < WEAPONS && hands.weapon != f.weapon && f.wait <= SWITCH ) f.weapon = hands.weapon, f.wait = SWITCH;

    const Spot eyes{ f.at.x, f.at.y + EYES, f.at.z };
    const auto launch = [&]( Flies kind, Spot speed, int left ) {
        for ( Flying& one : flying ) {
            if ( one.kind != Flies::Nothing ) continue;
            one = { kind, uint8_t( who ), int16_t( left ), eyes, speed };
            return;
        }
    };

    if ( ( hands.buttons & Fire ) && !f.wait ) {
        if ( f.weapon != Hailstorm && !f.ammo[f.weapon] ) {
            if ( !( f.held & Fire ) ) tell( { What::Empty, uint8_t( who ), f.weapon, 0, f.at, f.at } );
        } else {
            f.safe = 0;
            f.wait = WAITS[f.weapon];
            if ( f.weapon != Hailstorm ) --f.ammo[f.weapon];
            tell( { What::Shot, uint8_t( who ), f.weapon, 0, eyes, toward( f.yaw, f.pitch, 1000 ) } );
            const auto ray = [&]( int spread ) {
                const int yaw = spread ? roll( spread ) : 0, pitch = spread ? roll( spread ) : 0;
                const Spot way = toward( uint16_t( f.yaw + yaw ), int16_t( std::clamp( f.pitch + pitch, -16383, 16383 ) ), REACH );
                return Spot{ eyes.x + way.x, eyes.y + way.y, eyes.z + way.z };
            };
            if ( f.weapon == Hailstorm )
                for ( int i = 0; i < PELLETS; ++i ) bullet( arena, who, Hailstorm, eyes, ray( 800 ), PELLET_HARM, false );
            else if ( f.weapon == Rattler ) bullet( arena, who, Rattler, eyes, ray( 230 ), BULLET_HARM, false );
            else if ( f.weapon == Bolt ) bullet( arena, who, Bolt, eyes, ray( 0 ), BOLT_HARM, true );
            else launch( Flies::Rocket, toward( f.yaw, f.pitch, ROCKET_SPEED ), 240 );
        }
    }
    if ( ( hands.buttons & Throw ) && !( f.held & Throw ) && !f.throw_wait && f.dynamite ) {
        --f.dynamite;
        f.safe = 0;
        f.throw_wait = 30;
        Spot speed = toward( f.yaw, f.pitch, STICK_SPEED );
        speed.x += f.speed.x / 2, speed.y += 45, speed.z += f.speed.z / 2;
        launch( Flies::Stick, speed, FUSE );
        tell( { What::Threw, uint8_t( who ), 0, 0, eyes, speed } );
    }
}

void Fight::fly( const Arena& arena ) {
    for ( Flying& one : flying ) {
        if ( one.kind == Flies::Nothing ) continue;
        if ( one.kind == Flies::Stick ) one.speed.y -= GRAVITY;
        const Spot next{ one.at.x + one.speed.x, one.at.y + one.speed.y, one.at.z + one.speed.z };
        const int32_t solid = first_solid( arena, one.at, next );
        bool bang = --one.left <= 0;

        if ( one.kind == Flies::Rocket ) {
            int32_t first = solid;
            const Fighter& target = fighters[1 - one.owner];
            if ( !target.out ) first = std::min( first, meets( one.at, next, low_of( target ), high_of( target ) ) );
            for ( int i = 0; i < arena.barrel_count; ++i ) {
                if ( barrels[size_t( i )].gone ) continue;
                Spot low, high;
                barrel_box( arena.barrels[i], low, high );
                first = std::min( first, meets( one.at, next, low, high ) );
            }
            if ( first != CLEAR ) {
                // A little before the wall, so that the blast is in the room.
                one.at = along( one.at, next, std::max( 0, first - 65536 * 60 / ROCKET_SPEED ) );
                bang = true;
            } else one.at = next;
        } else if ( solid == CLEAR ) one.at = next;
        else {
            // Bounce on each side on its own.
            for ( int axis = 0; axis < 3; ++axis ) {
                Spot to = one.at;
                part( to, axis ) += part( one.speed, axis );
                if ( first_solid( arena, one.at, to ) == CLEAR ) one.at = to;
                else part( one.speed, axis ) = -part( one.speed, axis ) * 45 / 100;
            }
            one.speed.x = one.speed.x * 60 / 100, one.speed.z = one.speed.z * 60 / 100;
        }
        if ( !bang ) continue;
        const Spot at = one.at;
        const int owner = one.owner;
        one = {};
        blast( arena, at, owner, 0 );
    }
}

void Fight::blast( const Arena& arena, Spot at, int by, int size ) {
    tell( { What::Blast, uint8_t( by ), uint8_t( size ), 0, at, at } );
    for ( int who = 0; who < 2; ++who ) {
        Fighter& f = fighters[size_t( who )];
        if ( f.out ) continue;
        const Spot low = low_of( f ), high = high_of( f );
        const Spot near{ std::clamp( at.x, low.x, high.x ), std::clamp( at.y, low.y, high.y ), std::clamp( at.z, low.z, high.z ) };
        const int32_t far = distance( at, near );
        if ( far >= BLAST ) continue;
        const Spot middle{ f.at.x, f.at.y + TALL / 2, f.at.z };
        const Spot head{ f.at.x, f.at.y + TALL - 100, f.at.z };
        if ( first_solid( arena, at, middle ) != CLEAR && first_solid( arena, at, head ) != CLEAR ) continue;
        const int much = BLAST_POWER * ( BLAST - far ) / BLAST;
        harm( who, by, who == by ? much / 2 : much );
        if ( f.safe ) continue;
        const int32_t gap = std::max( 1, distance( at, middle ) );
        const int32_t throws = 260 * ( BLAST - far ) / BLAST;
        f.speed.x = std::clamp( f.speed.x + int32_t( int64_t( middle.x - at.x ) * throws / gap ), -FAST, FAST );
        f.speed.y = std::clamp( f.speed.y + int32_t( int64_t( middle.y - at.y ) * throws / gap / 2 ) + throws / 4, -FAST, FAST );
        f.speed.z = std::clamp( f.speed.z + int32_t( int64_t( middle.z - at.z ) * throws / gap ), -FAST, FAST );
        f.ground = false;
    }
    for ( int i = 0; i < arena.barrel_count; ++i ) {
        Barrel& b = barrels[size_t( i )];
        if ( b.gone || b.fuse ) continue;
        const Spot middle{ arena.barrels[i].x, arena.barrels[i].y + BARREL_TALL / 2, arena.barrels[i].z };
        const int32_t far = distance( at, middle );
        if ( far >= BLAST || first_solid( arena, at, middle ) != CLEAR ) continue;
        b.health = int16_t( b.health - BLAST_POWER * ( BLAST - far ) / BLAST );
        b.by = uint8_t( by );
    }
}


// -- The end of a step.

void Fight::come_back( const Arena& arena, int who ) {
    Fighter& f = fighters[size_t( who )];
    const Fighter& other = fighters[size_t( 1 - who )];
    int best = 0;
    int32_t furthest = -1;
    for ( int i = 0; i < STARTS; ++i ) {
        const int32_t far = distance( arena.starts[i].at, other.at );
        if ( far > furthest ) furthest = far, best = i;
    }
    const int16_t points = f.points;
    const uint8_t held = f.held;
    f = {};
    f.points = points, f.held = held;
    f.at = arena.starts[best].at, f.yaw = arena.starts[best].yaw;
    f.safe = SAFE_STEPS;
    tell( { What::Back, uint8_t( who ), 0, 0, f.at, f.at } );
}

// The barrels go first: their harm belongs to this step.
void Fight::settle( const Arena& arena ) {
    for ( int i = 0; i < arena.barrel_count; ++i ) {
        Barrel& b = barrels[size_t( i )];
        if ( b.gone ) {
            if ( --b.gone ) continue;
            b = {};
            // Not on top of somebody.
            Spot low, high;
            barrel_box( arena.barrels[i], low, high );
            for ( const Fighter& f : fighters )
                if ( !f.out && overlap( f.at, low, high ) ) b.gone = 60;
            continue;
        }
        if ( b.fuse ) {
            if ( --b.fuse ) continue;
            const int by = b.by;
            b.gone = BARREL_STEPS;
            blast( arena, { arena.barrels[i].x, arena.barrels[i].y + BARREL_TALL / 2, arena.barrels[i].z }, by, 1 );
        } else if ( b.health <= 0 ) b.fuse = 7;
    }

    bool fell[2]{};
    for ( int who = 0; who < 2; ++who ) {
        Fighter& f = fighters[size_t( who )];
        if ( !hurt_[who] ) continue;
        const int taken = std::min<int>( f.armour, hurt_[who] / 2 );
        f.armour = int16_t( f.armour - taken );
        f.health = int16_t( std::max( 0, f.health - ( hurt_[who] - taken ) ) );
        const Spot chest{ f.at.x, f.at.y + 1100, f.at.z };
        tell( { What::Hurt, uint8_t( who ), uint8_t( hurt_by_[who] - 1 ), int16_t( std::min( hurt_[who], 999 ) ), chest, chest } );
        fell[who] = !f.health;
        hurt_[who] = 0;
    }
    for ( int who = 0; who < 2; ++who ) {
        if ( !fell[who] ) continue;
        Fighter& f = fighters[size_t( who )];
        f.out = OUT_STEPS;
        ++fighters[size_t( 1 - who )].points;
        tell( { What::Out, uint8_t( who ), uint8_t( hurt_by_[who] - 1 ), 0, f.at, f.speed } );
    }
    // Both at ten in the same step: the fight goes on until one is ahead.
    const int a = fighters[0].points, b = fighters[1].points;
    if ( winner < 0 && std::max( a, b ) >= POINTS_TO_WIN && a != b ) {
        winner = int8_t( a > b ? 0 : 1 );
        tell( { What::Won, uint8_t( winner ), 0, 0, {}, {} } );
    }

    for ( int i = 0; i < arena.store_count; ++i ) {
        int16_t& gone = stores[size_t( i )];
        if ( gone ) {
            --gone;
            continue;
        }
        const Store& store = arena.stores[i];
        for ( int turn = 0; turn < 2; ++turn ) {
            // In turns, so that nobody is always first.
            const int who = int( ( steps + uint32_t( turn ) ) & 1 );
            Fighter& f = fighters[size_t( who )];
            if ( f.out || std::abs( f.at.x - store.at.x ) > 900 || std::abs( f.at.z - store.at.z ) > 900 || std::abs( f.at.y - store.at.y ) > 1200 ) continue;
            const auto more = []( int16_t& have, int add, int most ) {
                if ( have >= most ) return false;
                have = int16_t( std::min( have + add, most ) );
                return true;
            };
            bool took = false;
            switch ( store.kind ) {
            case Supply::Health: took = more( f.health, 50, FULL ); break;
            case Supply::Armour: took = more( f.armour, 50, FULL ); break;
            case Supply::Bullets: took = more( f.ammo[Rattler], 60, MOST_AMMO[Rattler] ); break;
            case Supply::Rockets: took = more( f.ammo[Rocket], 5, MOST_AMMO[Rocket] ); break;
            case Supply::Bolts: took = more( f.ammo[Bolt], 3, MOST_AMMO[Bolt] ); break;
            case Supply::Dynamite: took = more( f.dynamite, 2, MOST_DYNAMITE ); break;
            }
            if ( !took ) continue;
            gone = SUPPLY_STEPS;
            tell( { What::Took, uint8_t( who ), uint8_t( store.kind ), int16_t( i ), store.at, store.at } );
            break;
        }
    }
}

// Two fighters never stay inside each other: both are pushed out, equally far.
void Fight::part_them( const Arena& arena ) {
    Fighter &a = fighters[0], &b = fighters[1];
    if ( a.out || b.out || std::abs( a.at.y - b.at.y ) >= TALL ) return;
    const int32_t x = b.at.x - a.at.x, z = b.at.z - a.at.z;
    if ( std::abs( x ) >= APART || std::abs( z ) >= APART ) return;
    // Along the axis on which they are furthest apart already.
    const int axis = std::abs( x ) >= std::abs( z ) ? 0 : 2;
    const int32_t between = axis ? z : x, way = std::min( ( APART - std::abs( between ) + 1 ) / 2, WALK ) * ( between < 0 ? -1 : 1 );
    push( arena, a, axis, -way ), push( arena, b, axis, way );
}

void Fight::step( const Arena& arena, const Hands ( &hands )[2] ) {
    event_count = 0;
    ++steps;
    if ( winner >= 0 ) {
        // Everything stands still until both want to go again.
        for ( int who = 0; who < 2; ++who )
            if ( hands[who].buttons & Again ) fighters[size_t( who )].again = true;
        if ( !fighters[0].again || !fighters[1].again ) return;
        clean( arena );
        ++rounds;
        tell( { What::Started, 0, 0, 0, {}, {} } );
        return;
    }
    hurt_[0] = hurt_[1] = 0;
    hurt_by_[0] = hurt_by_[1] = 0;
    for ( int who = 0; who < 2; ++who ) {
        Fighter& f = fighters[size_t( who )];
        if ( f.out ) {
            if ( !--f.out ) come_back( arena, who );
            continue;
        }
        if ( f.safe ) --f.safe;
        walk( arena, who, hands[who] );
    }
    part_them( arena );
    for ( int who = 0; who < 2; ++who )
        if ( !fighters[size_t( who )].out ) shoot( arena, who, hands[who] );
    for ( int who = 0; who < 2; ++who ) fighters[size_t( who )].held = hands[who].buttons;
    fly( arena );
    settle( arena );
}

uint32_t Fight::sum() const {
    uint32_t h = 2166136261u;
    const auto add = [&]( int32_t v ) {
        for ( int i = 0; i < 4; ++i ) h = ( h ^ ( uint32_t( v ) >> ( i * 8 ) & 255 ) ) * 16777619u;
    };
    const auto spot = [&]( const Spot& s ) { add( s.x ), add( s.y ), add( s.z ); };
    add( int32_t( steps ) ), add( int32_t( chance ) ), add( winner ), add( rounds );
    for ( const Fighter& f : fighters ) {
        spot( f.at ), spot( f.speed );
        for ( const int32_t v : { int32_t( f.yaw ), int32_t( f.pitch ), int32_t( f.health ), int32_t( f.armour ), int32_t( f.dynamite ), int32_t( f.wait ),
                  int32_t( f.throw_wait ), int32_t( f.out ), int32_t( f.safe ), int32_t( f.points ), int32_t( f.weapon ), int32_t( f.held ), int32_t( f.ground ), int32_t( f.again ) } ) add( v );
        for ( const int16_t a : f.ammo ) add( a );
    }
    for ( const Flying& one : flying ) add( int32_t( one.kind ) ), add( one.owner ), add( one.left ), spot( one.at ), spot( one.speed );
    for ( const Barrel& b : barrels ) add( b.health ), add( b.fuse ), add( b.gone ), add( b.by );
    for ( const int16_t s : stores ) add( s );
    for ( int i = 0; i < 2; ++i ) add( hurt_[i] ), add( hurt_by_[i] );
    return h;
}

} // namespace hellyard
