//
//  PocketOS Labs - YUANA 3D - the rules of the free levels
//

// Includes
#include "walk.h"
#include <algorithm>
#include <cstdlib>

namespace yuana3d {
namespace {

constexpr int WATER = -1500, SPLASH = -300, FLOOR_FORGET = 6;

int width_of( char kind ) {
    switch ( kind ) {
    case 'p': return 350;
    case 'c': return 450;
    case 'd': return 400;
    case 'r': return 900;
    case 'F': return 1800;
    default: return 0;
    }
}

int64_t square( int64_t v ) { return v * v; }
int near_to( int value, int wanted, int most ) { return value + std::clamp( wanted - value, -most, most ); }

} // namespace


int root( int64_t value ) {
    if ( value <= 0 ) return 0;
    int64_t low = 0, high = 3000000;
    while ( low < high ) {
        const int64_t middle = ( low + high + 1 ) / 2;
        if ( middle * middle <= value ) low = middle;
        else high = middle - 1;
    }
    return int( low );
}

int Walk::height( int column, int row ) const {
    if ( column < 0 || row < 0 || column >= level->columns || row >= level->rows ) return WATER;
    const char letter = level->ground[row][column];
    return letter == '~' ? WATER : ( letter >= 'a' ? letter - 'a' + 10 : letter - '0' ) * HEIGHT;
}

int Walk::floor_at( int x, int z ) const {
    if ( x < 0 || z < 0 ) return WATER;
    return height( x / CELL, level->rows - 1 - z / CELL );
}

bool Walk::load( const Level& wanted ) {
    *this = Walk();
    level = &wanted;
    bool started = false;
    constexpr int EIGHTHS[8][2]{ { 0, 100 }, { 71, 71 }, { 100, 0 }, { 71, -71 }, { 0, -100 }, { -71, -71 }, { -100, 0 }, { -71, 71 } };
    face_x = EIGHTHS[level->turn & 7][0], face_z = EIGHTHS[level->turn & 7][1];
    for ( int row = 0; row < level->rows; ++row )
        for ( int column = 0; column < level->columns; ++column ) {
            const char kind = level->things[row][column];
            if ( kind == ' ' ) continue;
            Point here{ column * CELL + CELL / 2, height( column, row ), ( level->rows - 1 - row ) * CELL + CELL / 2 };
            if ( kind == 'Y' ) {
                at = start = here;
                started = true;
                continue;
            }
            if ( kind == 'm' ) here.y += 700;
            if ( kind == 'L' ) here.y = ROPE_END + ROPE;
            items.push_back( { kind, here, here.x } );
        }

    int length = 0;
    for ( int i = 0; i < level->bends; ++i ) {
        const Bend& bend = level->slide[i];
        const Point next{ bend.column * CELL + CELL / 2, bend.height * HEIGHT, ( level->rows - 1 - bend.row ) * CELL + CELL / 2 };
        if ( i ) {
            const Point& last = slide_points_.back();
            length += root( square( next.x - last.x ) + square( next.y - last.y ) + square( next.z - last.z ) );
        }
        slide_points_.push_back( next );
        slide_ends_.push_back( length );
    }
    for ( int i = 1; i <= level->slide_mangoes; ++i ) {
        Point over = slide_at( length / ( level->slide_mangoes + 1 ) * i, i % 2 ? 350 : -350 );
        over.y += 700;
        items.push_back( { 'm', over, over.x } );
    }
    return started;
}

Point Walk::slide_at( int along, int off, int* way_x, int* way_z, int* down ) const {
    size_t i = 1;
    while ( i + 1 < slide_ends_.size() && along >= slide_ends_[i] ) ++i;
    const Point &a = slide_points_[i - 1], &b = slide_points_[i];
    const int length = std::max( 1, slide_ends_[i] - slide_ends_[i - 1] ), part = along - slide_ends_[i - 1];
    const auto between = [&]( int from, int to ) { return from + int( int64_t( to - from ) * part / length ); };
    const auto way = [&]( size_t piece ) {
        const Point &from = slide_points_[piece - 1], &to = slide_points_[piece];
        const int flat = std::max( 1, root( square( to.x - from.x ) + square( to.z - from.z ) ) );
        return Point{ int( int64_t( to.x - from.x ) * 1000 / flat ), 0, int( int64_t( to.z - from.z ) * 1000 / flat ) };
    };
    // Around a bend the direction turns bit by bit.
    constexpr int ROUND = 1500;
    int wx = way( i ).x, wz = way( i ).z;
    const int before = i > 1 ? std::max( 0, ROUND - part ) : 0, after = i + 1 < slide_ends_.size() ? std::max( 0, ROUND - ( length - part ) ) : 0;
    if ( before || after ) {
        const Point other = way( before ? i - 1 : i + 1 );
        const int weight = before ? before : after;
        wx = ( wx * ( 2 * ROUND - weight ) + other.x * weight ) / ( 2 * ROUND );
        wz = ( wz * ( 2 * ROUND - weight ) + other.z * weight ) / ( 2 * ROUND );
        const int now = std::max( 1, root( square( wx ) + square( wz ) ) );
        wx = wx * 1000 / now, wz = wz * 1000 / now;
    }
    if ( way_x ) *way_x = wx;
    if ( way_z ) *way_z = wz;
    if ( down ) *down = int( int64_t( a.y - b.y ) * 1000 / length );
    return { between( a.x, b.x ) + wz * off / 1000, between( a.y, b.y ), between( a.z, b.z ) - wx * off / 1000 };
}

// A wall, a tree or the edge of the map.
bool Walk::blocked( int x, int z ) const {
    const int most = at.y + ( ground ? STEP_UP : LEDGE );
    for ( const int dx : { -HER_RADIUS, HER_RADIUS } )
        for ( const int dz : { -HER_RADIUS, HER_RADIUS } )
            if ( floor_at( x + dx, z + dz ) > most ) return true;
    if ( x < HER_RADIUS || z < HER_RADIUS || x > level->columns * CELL - HER_RADIUS || z > level->rows * CELL - HER_RADIUS ) return true;
    for ( const Item& item : items ) {
        const int width = width_of( item.kind );
        if ( !width || at.y > item.at.y + 2600 ) continue;
        const int64_t far = square( width + HER_RADIUS ), now = square( at.x - item.at.x ) + square( at.z - item.at.z );
        const int64_t then = square( x - item.at.x ) + square( z - item.at.z );
        if ( then < far && then < now ) return true;
    }
    return false;
}

void Walk::walk( const Hold& hold, bool jump ) {
    // The stick is a circle, so no direction is faster.
    int wx = hold.x, wz = hold.z;
    const int long_ = root( square( wx ) + square( wz ) );
    if ( long_ > 100 ) wx = wx * 100 / long_, wz = wz * 100 / long_;
    if ( wx || wz ) face_x = wx, face_z = wz;
    wx = wx * WALK_SPEED / 100;
    wz = wz * WALK_SPEED / 100;

    // Speed from the slide or a liana stays a while.
    const int now = root( square( vx ) + square( vz ) );
    if ( now > WALK_SPEED + 6 ) {
        const int next = now - ( ground ? 5 : 1 );
        // The stick bends the way, but never adds speed.
        const int bent_x = vx + wx / 20, bent_z = vz + wz / 20, bent = std::max( 1, root( square( bent_x ) + square( bent_z ) ) );
        vx = bent_x * std::min( next, bent ) / bent;
        vz = bent_z * std::min( next, bent ) / bent;
    } else {
        const int most = ground ? 12 : 6;
        vx = near_to( vx, wx, most );
        vz = near_to( vz, wz, most );
    }

    if ( jump && ( ground || coyote ) ) {
        rise = JUMP_SPEED;
        ground = false;
        coyote = early = 0;
        events |= Jumped;
    }
    if ( coyote ) --coyote;

    // In halves, so that nothing is thin enough to pass through.
    for ( int half = 0; half < 2; ++half ) {
        const int dx = half ? vx - vx / 2 : vx / 2, dz = half ? vz - vz / 2 : vz / 2;
        if ( !blocked( at.x + dx, at.z ) ) at.x += dx;
        else vx = 0;
        if ( !blocked( at.x, at.z + dz ) ) at.z += dz;
        else vz = 0;
    }

    int floor = WATER;
    for ( const int dx : { -HER_RADIUS, HER_RADIUS } )
        for ( const int dz : { -HER_RADIUS, HER_RADIUS } ) floor = std::max( floor, floor_at( at.x + dx, at.z + dz ) );
    if ( ground ) {
        if ( floor >= at.y - STEP_UP ) at.y = floor;
        else ground = false, rise = 0, coyote = FLOOR_FORGET;
    }
    if ( !ground ) {
        at.y += rise;
        rise = std::max( rise - GRAVITY, -220 );
        if ( rise <= 0 && at.y <= floor ) {
            at.y = floor;
            rise = 0;
            ground = true;
            events |= Landed;
        }
    }

    // The top of the slide takes her along.
    if ( ground && !slide_points_.empty() ) {
        const Point& top = slide_points_[0];
        if ( std::abs( at.y - top.y ) < STEP_UP && square( at.x - top.x ) + square( at.z - top.z ) < square( 900 ) ) {
            slide = side = hop = hop_rise = 0;
            speed = std::max( 60, root( square( vx ) + square( vz ) ) );
            ground = false;
            events |= SlideOn;
        }
    }

    // A rope within reach. Not the one she just let go.
    if ( ground || wait ) return;
    for ( size_t i = 0; i < items.size(); ++i ) {
        const Item& item = items[i];
        if ( item.kind != 'L' ) continue;
        if ( square( at.x - item.at.x ) + square( at.z - item.at.z ) + square( at.y + HAND - ROPE_END ) >= square( GRAB ) ) continue;
        liana = int( i );
        swing_x = at.x - item.at.x;
        swing_z = at.z - item.at.z;
        rise = 0;
        events |= Grabbed;
        return;
    }
}

void Walk::ride( const Hold& hold, bool jump ) {
    int way_x = 0, way_z = 0, down = 0;
    slide_at( slide, 0, &way_x, &way_z, &down );
    speed = std::clamp( speed + ( GRAVITY * down + 500 ) / 1000, 60, SLIDE_SPEED );
    slide += speed;
    // The part of the stick that points across.
    const int across = ( hold.x * way_z - hold.z * way_x ) / 1000;
    side = std::clamp( side + across * 40 / 100, -600, 600 );
    if ( jump && !hop ) hop_rise = 120, hop = 1, events |= Jumped, early = 0;
    if ( hop ) {
        hop += hop_rise;
        hop_rise -= GRAVITY;
        if ( hop <= 0 ) hop = hop_rise = 0;
    }
    const bool end = slide >= slide_length();
    at = slide_at( std::min( slide, slide_length() ), side, &way_x, &way_z );
    at.y += hop;
    face_x = way_x / 10;
    face_z = way_z / 10;
    if ( !end ) return;
    slide = -1;
    vx = speed * way_x / 1000;
    vz = speed * way_z / 1000;
    rise = 60;
    ground = false;
    events |= SlideOff;
}

void Walk::swing( const Hold& hold, bool jump ) {
    const Item& item = items[size_t( liana )];
    // A pendulum: pulled back to the middle, the harder the further. The hands push a little.
    vx += hold.x * 3 / 100 - swing_x * GRAVITY / ROPE;
    vz += hold.z * 3 / 100 - swing_z * GRAVITY / ROPE;
    if ( !hold.x && !hold.z && steps % 8 == 0 ) vx -= ( vx > 0 ) - ( vx < 0 ), vz -= ( vz > 0 ) - ( vz < 0 );
    swing_x += vx;
    swing_z += vz;
    const int far = root( square( swing_x ) + square( swing_z ) );
    if ( far > WIDEST_SWING ) {
        swing_x = int( int64_t( swing_x ) * WIDEST_SWING / far );
        swing_z = int( int64_t( swing_z ) * WIDEST_SWING / far );
        vx = vx / 2;
        vz = vz / 2;
    }
    if ( hold.x || hold.z ) face_x = hold.x, face_z = hold.z;
    // She climbs to the end of the rope in a few steps.
    const int wanted = item.at.y - root( square( ROPE ) - square( swing_x ) - square( swing_z ) ) - HAND;
    at = { item.at.x + swing_x, near_to( at.y, wanted, 90 ), item.at.z + swing_z };
    if ( !jump ) return;
    early = 0;
    liana = -1;
    wait = 24;
    rise = 90;
    ground = false;
    events |= LetGo | Jumped;
}

void Walk::hurt( bool back ) {
    if ( !safe || back ) {
        --hearts;
        safe = SAFE_STEPS;
        events |= Hurt;
        if ( !hearts ) over = true, events |= Over;
    }
    if ( !back || over ) return;
    at = start;
    vx = vz = rise = 0;
    ground = true;
}

void Walk::meet() {
    for ( Item& item : items ) {
        const int64_t flat = square( at.x - item.at.x ) + square( at.z - item.at.z );
        const int up = at.y - item.at.y;
        switch ( item.kind ) {
        case 'm':
            if ( flat >= square( 850 ) || up > 400 || up < -2000 ) break;
            item.kind = 0;
            ++mangoes;
            events |= TookMango;
            if ( mangoes == level->needed ) events |= DoorOpen;
            break;
        case 'k':
            if ( flat >= square( 800 ) || up >= 600 || up < -900 ) break;
            if ( in_air() && rise < 0 && up > -100 ) {
                item.kind = 0;
                rise = BOUNCE_SPEED;
                events |= Stomped;
            } else if ( !safe ) {
                const int far = std::max( 1, root( flat ) );
                vx = ( at.x - item.at.x ) * 60 / far;
                vz = ( at.z - item.at.z ) * 60 / far;
                hurt( false );
            }
            break;
        case 'C':
            if ( flat >= square( 1500 ) || !ground || ( start.x == item.at.x && start.z == item.at.z ) ) break;
            start = item.at;
            events |= NewParasol;
            break;
        case 'F':
            if ( flat >= square( DOOR ) || up > 600 || up < -600 || !open() ) break;
            ready = true;
            events |= Ready;
            break;
        default: break;
        }
        if ( over || ready ) return;
    }
}

void Walk::step( const Hold& hold ) {
    events = 0;
    if ( over || ready || !level ) return;
    ++steps;
    if ( safe ) --safe;
    if ( wait ) --wait;
    if ( early ) --early;
    if ( hold.jump ) early = EARLY_JUMP + 1;

    // The crabs walk to and fro, 40 mm in a step.
    const int round = int( steps * 40 % ( 4 * PATROL ) );
    const int off = round < PATROL ? round : round < 3 * PATROL ? 2 * PATROL - round : round - 4 * PATROL;
    for ( Item& item : items )
        if ( item.kind == 'k' ) item.at.x = item.home + off;

    if ( slide >= 0 ) ride( hold, early > 0 );
    else if ( liana >= 0 ) swing( hold, early > 0 );
    else walk( hold, early > 0 );

    if ( at.y < SPLASH ) {
        events |= Splashed;
        hurt( true );
        if ( over ) return;
    }
    meet();
}

} // namespace yuana3d
