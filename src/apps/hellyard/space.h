//
//  PocketOS Labs - HELLYARD - points and colours for the picture
//
//  Metres; x to the right, y up, z away. Only for the picture: the fight uses
//  the whole numbers of rules.h.
//

#pragma once

// Includes
#include "rules.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace hellyard {

struct V3 { float x = 0, y = 0, z = 0; };
inline V3 operator+( V3 a, V3 b ) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline V3 operator-( V3 a, V3 b ) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline V3 operator*( V3 a, float s ) { return { a.x * s, a.y * s, a.z * s }; }
inline V3 operator*( V3 a, V3 b ) { return { a.x * b.x, a.y * b.y, a.z * b.z }; }
inline V3& operator+=( V3& a, V3 b ) { return a = a + b; }
inline float dot( V3 a, V3 b ) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross( V3 a, V3 b ) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline float size_of( V3 a ) { return std::sqrt( dot( a, a ) ); }
inline V3 unit( V3 a ) {
    const float s = size_of( a );
    return s > 0 ? a * ( 1 / s ) : V3{ 0, 1, 0 };
}
inline float mix( float a, float b, float t ) { return a + ( b - a ) * t; }
inline V3 mix( V3 a, V3 b, float t ) { return a + ( b - a ) * t; }
inline float hold( float v, float low = 0, float high = 1 ) { return std::min( std::max( v, low ), high ); }
inline float ease( float t ) { return t = hold( t ), t * t * ( 3 - 2 * t ); }

inline V3 metres( Spot s ) { return { float( s.x ) * .001f, float( s.y ) * .001f, float( s.z ) * .001f }; }
constexpr float RADIANS = 6.2831853f / 65536;

// A place and three directions: to its right, up and ahead.
struct Frame {
    V3 at, right{ 1, 0, 0 }, up{ 0, 1, 0 }, ahead{ 0, 0, 1 };
    V3 turn( V3 v ) const { return right * v.x + up * v.y + ahead * v.z; }
    V3 out( V3 v ) const { return at + turn( v ); }
    V3 in( V3 v ) const { // The other way round, for a frame without a size.
        v = v - at;
        return { dot( v, right ), dot( v, up ), dot( v, ahead ) };
    }
    Frame operator*( const Frame& inner ) const { return { out( inner.at ), turn( inner.right ), turn( inner.up ), turn( inner.ahead ) }; }
    Frame sized( float s ) const { return { at, right * s, up * s, ahead * s }; }
};
// First rolled, then tilted up, then turned to the right.
inline Frame look( V3 at, float yaw, float pitch = 0, float roll = 0 ) {
    const float cy = std::cos( yaw ), sy = std::sin( yaw ), cp = std::cos( pitch ), sp = std::sin( pitch ), cr = std::cos( roll ), sr = std::sin( roll );
    const V3 ahead{ sy * cp, sp, cy * cp }, side{ cy, 0, -sy }, over = cross( ahead, side );
    return { at, side * cr + over * sr, over * cr - side * sr, ahead };
}

// -- Colours. Light is a V3 of red, green and blue; 1 is white.

constexpr V3 hex( uint32_t c ) { return { float( c >> 16 & 255 ) / 255, float( c >> 8 & 255 ) / 255, float( c & 255 ) / 255 }; }
constexpr uint16_t rgb( uint32_t c ) { return uint16_t( ( c >> 8 & 0xf800 ) | ( c >> 5 & 0x07e0 ) | ( c >> 3 & 0x001f ) ); }
// `grain` from 0 to 1 decides which way it rounds, so that slopes show no steps.
inline uint16_t pack( V3 c, float grain = .5f ) {
    return uint16_t( int( hold( c.x ) * 31 + grain * .999f ) << 11 | int( hold( c.y ) * 63 + grain * .999f ) << 5 | int( hold( c.z ) * 31 + grain * .999f ) );
}
inline V3 unpack( uint16_t c ) { return { float( c >> 11 ) / 31, float( c >> 5 & 63 ) / 63, float( c & 31 ) / 31 }; }

// -- Chance for the picture, the same on every device.

inline uint32_t scramble( uint32_t n ) {
    n = ( n ^ n >> 16 ) * 0x7feb352du, n = ( n ^ n >> 15 ) * 0x846ca68bu;
    return n ^ n >> 16;
}
inline float chance( int x, int y, int z = 0 ) { return float( scramble( uint32_t( x ) * 73856093u ^ uint32_t( y ) * 19349663u ^ uint32_t( z ) * 83492791u ) >> 8 ) / 16777216; }
float cloud( float x, float y, int seed ); // 0 to 1, soft, about 1 apart.
float clouds( float x, float y, int seed, int layers ); // The same with finer layers in it.

} // namespace hellyard
