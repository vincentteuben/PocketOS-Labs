//
//  PocketOS Labs - CASIBARI art
//

// Includes
#include "art.h"
#include <algorithm>
#include <cmath>

namespace casibari {
namespace {

constexpr float PI = 3.14159265f;

struct Rgb { float r, g, b; };
struct Ink { Rgb c; float a; };

Rgb operator*( Rgb c, float f ) { return { c.r * f, c.g * f, c.b * f }; }
Rgb operator+( Rgb a, Rgb b ) { return { a.r + b.r, a.g + b.g, a.b + b.b }; }
Rgb mix( Rgb a, Rgb b, float t ) { return a * ( 1 - t ) + b * t; }
float unit( float v ) { return std::clamp( v, 0.f, 1.f ); }
float smooth( float a, float b, float v ) { const float t = unit( ( v - a ) / ( b - a ) ); return t * t * ( 3 - 2 * t ); }

constexpr Ink CLEAR{ { 0, 0, 0 }, 0 };

float hash( int x, int y ) {
    uint32_t n = uint32_t( x ) * 374761393u + uint32_t( y ) * 668265263u;
    n = ( n ^ ( n >> 13 ) ) * 1274126177u;
    return float( ( n ^ ( n >> 16 ) ) & 0xffff ) / 65535.f;
}

// Value noise that repeats every `period` cells.
float noise( float x, float y, int period = 1024 ) {
    const int ix = int( std::floor( x ) ), iy = int( std::floor( y ) );
    const float fx = smooth( 0, 1, x - float( ix ) ), fy = smooth( 0, 1, y - float( iy ) );
    const auto at = [&]( int i, int j ) { return hash( ( ( i % period ) + period ) % period, ( ( j % period ) + period ) % period ); };
    const float a = at( ix, iy ) * ( 1 - fx ) + at( ix + 1, iy ) * fx;
    const float b = at( ix, iy + 1 ) * ( 1 - fx ) + at( ix + 1, iy + 1 ) * fx;
    return a * ( 1 - fy ) + b * fy;
}

uint16_t pack( Rgb c, int x, int y ) {
    // Ordered dither hides the steps of five and six bit colour.
    static constexpr int BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    const float d = ( float( BAYER[( y & 3 ) * 4 + ( x & 3 )] ) + .5f ) / 16.f;
    const int r = int( unit( c.r ) * 31 + d ), g = int( unit( c.g ) * 63 + d ), b = int( unit( c.b ) * 31 + d );
    return uint16_t( std::min( r, 31 ) << 11 | std::min( g, 63 ) << 5 | std::min( b, 31 ) );
}

// Paints with nine samples a pixel; u and v run from -1 to 1.
template <class F> void bake( Sprite& s, int size, F paint ) {
    s.size = size;
    s.color.resize( std::size_t( size * size ) );
    s.alpha.resize( std::size_t( size * size ) );

    for ( int y = 0; y < size; ++y ) {
        for ( int x = 0; x < size; ++x ) {
            Rgb sum{ 0, 0, 0 };
            float alpha = 0;

            for ( int i = 0; i < 9; ++i ) {
                const float u = ( float( x ) + ( float( i % 3 ) + .5f ) / 3 ) * 2 / float( size ) - 1;
                const float v = ( float( y ) + ( float( i / 3 ) + .5f ) / 3 ) * 2 / float( size ) - 1;
                const Ink ink = paint( u, v );
                sum = sum + ink.c * ink.a;
                alpha += ink.a;
            }

            const std::size_t at = std::size_t( y * size + x );
            s.color[at] = alpha > 0 ? pack( sum * ( 1 / alpha ), x, y ) : 0;
            s.alpha[at] = uint8_t( unit( alpha / 9 ) * 255 );
        }
    }
}

struct Light { float diffuse, shine; };

// Light on a ball with radius r; the sun stands at the upper left.
Light ball( float u, float v, float r ) {
    const float x = u / r, y = v / r, z = std::sqrt( std::max( 0.f, 1 - x * x - y * y ) );
    const float d = x * -.48f + y * -.62f + z * .62f;
    const float s = std::max( 0.f, x * -.3f + y * -.42f + z * .86f );
    return { .3f + .85f * std::max( 0.f, d ), std::pow( s, 28.f ) };
}

float segment( float u, float v, float ax, float ay, float bx, float by ) {
    const float dx = bx - ax, dy = by - ay;
    const float t = unit( ( ( u - ax ) * dx + ( v - ay ) * dy ) / ( dx * dx + dy * dy ) );
    return std::hypot( u - ax - dx * t, v - ay - dy * t );
}

float box( float u, float v, float w, float h, float r ) {
    const float x = std::fabs( u ) - w + r, y = std::fabs( v ) - h + r;
    return std::hypot( std::max( x, 0.f ), std::max( y, 0.f ) ) + std::min( std::max( x, y ), 0.f ) - r;
}

bool triangle( float u, float v, float ax, float ay, float bx, float by, float cx, float cy ) {
    const float a = ( bx - ax ) * ( v - ay ) - ( by - ay ) * ( u - ax );
    const float b = ( cx - bx ) * ( v - by ) - ( cy - by ) * ( u - bx );
    const float c = ( ax - cx ) * ( v - cy ) - ( ay - cy ) * ( u - cx );
    return ( a >= 0 && b >= 0 && c >= 0 ) || ( a <= 0 && b <= 0 && c <= 0 );
}

Ink rock_ink( float u, float v, float turn ) {
    const float c = std::cos( turn ), s = std::sin( turn );
    const float x = u * c + v * s, y = v * c - u * s;
    const float angle = std::atan2( y, x );
    const float edge = .93f + .035f * std::sin( angle * 3 + 1 ) + .025f * std::sin( angle * 5 );
    if ( std::hypot( u, v ) > edge ) return CLEAR;

    const Light l = ball( u, v, edge );
    const float grain = noise( x * 5 + 40, y * 5 + 40 ) * .6f + noise( x * 13 + 9, y * 13 + 9 ) * .4f;
    Rgb stone = mix( { .52f, .44f, .38f }, { .86f, .77f, .66f }, grain );
    const float fleck = noise( x * 22 + 70, y * 22 + 70 );
    if ( fleck > .8f ) stone = stone * .62f;
    const float crack = std::fabs( y * .8f + x * .35f + .22f * std::sin( x * 5 ) - .12f );
    if ( crack < .035f && x > -.45f ) stone = stone * .55f;
    return { stone * l.diffuse + Rgb{ 1, .95f, .85f } * ( l.shine * .22f ), 1 };
}

Ink gold_ink( float u, float v, float glint ) {
    const float angle = std::atan2( v, u );
    const float edge = .74f + .07f * std::sin( angle * 3 + .6f ) + .05f * std::sin( angle * 7 + 2 );
    if ( std::hypot( u, v ) > edge ) return CLEAR;

    // The nearest of a few points decides which way a facet leans.
    static constexpr float P[7][2] = { { -.3f, -.35f }, { .28f, -.4f }, { .45f, .1f }, { .1f, .02f }, { -.45f, .12f }, { -.12f, .45f }, { .35f, .5f } };
    int best = 0;
    float near = 9, second = 9;
    for ( int i = 0; i < 7; ++i ) {
        const float d = std::hypot( u - P[i][0], v - P[i][1] );
        if ( d < near ) { second = near; near = d; best = i; }
        else second = std::min( second, d );
    }

    const float lean = -P[best][0] * .75f - P[best][1] * 1.05f + .52f;
    Rgb c = mix( { .62f, .32f, .04f }, { 1, .82f, .24f }, unit( lean ) );
    if ( second - near < .05f ) c = mix( c, { 1, .95f, .6f }, .55f );
    if ( std::hypot( u, v ) > edge - .06f ) c = c * .72f;

    const float ray = std::max( 0.f, 1 - ( std::fabs( u + .28f ) + std::fabs( v + .32f ) ) * 5 ) +
        std::max( 0.f, 1 - std::fabs( u + .28f ) * 30 ) * std::max( 0.f, 1 - std::fabs( v + .32f ) * 2.4f ) +
        std::max( 0.f, 1 - std::fabs( v + .32f ) * 30 ) * std::max( 0.f, 1 - std::fabs( u + .28f ) * 2.4f );
    return { mix( c, { 1, 1, .93f }, unit( ray * glint ) ), 1 };
}

// The hero looks to the right. mouth runs from 0 to 1, foot from -1 to 1.
Ink hero_ink( float u, float v, float mouth, float foot ) {
    Ink ink = CLEAR;
    const Rgb red{ .93f, .2f, .13f };

    // Tail, crest and feet lie behind the round body.
    const float tail = segment( u, v, -.55f, .42f, -.97f, .2f + foot * .08f );
    if ( tail < .17f - ( -.55f - u ) * .3f ) ink = { red * ( .75f - v * .3f ), 1 };

    for ( int i = 0; i < 5; ++i ) {
        const float a = PI * ( 1.4f - float( i ) * .16f ) + .02f;
        const float r = .93f + .05f * float( i == 1 || i == 2 );
        const float x = std::cos( a ), y = std::sin( a );
        if ( triangle( u, v, x * r + -.02f, y * r + .06f, std::cos( a - .2f ) * .68f, std::sin( a - .2f ) * .68f + .06f,
            std::cos( a + .2f ) * .68f, std::sin( a + .2f ) * .68f + .06f ) )
            ink = { mix( { 1, .56f, .08f }, { 1, .85f, .25f }, unit( ( std::hypot( u, v ) - .65f ) * 3 ) ), 1 };
    }

    for ( const float side : { -1.f, 1.f } ) {
        const float x = u - side * .3f - foot * side * .1f, y = v - .84f + std::max( 0.f, foot * side ) * .08f;
        if ( x * x / .05f + y * y / .012f < 1 ) ink = { { .72f, .3f, .08f }, 1 };
    }

    const float r = .75f, by = v - .06f;
    if ( u * u + by * by > r * r ) return ink;

    const Light l = ball( u, by, r );
    const float belly = smooth( .2f, .62f, by + u * .25f );
    Rgb skin = mix( red, { 1, .62f, .32f }, belly * .75f );
    if ( noise( u * 9 + 30, by * 9 + 30 ) > .74f && by < .2f ) skin = skin * .86f;
    ink = { skin * l.diffuse + Rgb{ 1, .9f, .85f } * ( l.shine * .6f ), 1 };

    // The mouth is a dark cave with a tongue.
    const float mx = u + .12f, my = by - .1f;
    const float open = .07f + mouth * .62f;
    const float angle = std::fabs( std::atan2( my, mx ) );
    if ( mx > .1f && angle < open ) {
        ink.c = Rgb{ .27f, .03f, .06f } * ( 1.1f - .5f * unit( mx ) );
        if ( mouth > .2f && my > mx * std::tan( open ) * .45f && mx > .22f ) ink.c = { .95f, .45f, .5f };
    } else if ( mx > .1f && angle < open + .06f ) ink.c = ink.c * .7f;

    const float ex = u - .16f, ey = by + .36f + mouth * .06f;
    if ( std::hypot( ex, ey ) < .235f ) ink.c = { .25f, .04f, .04f };
    if ( std::hypot( ex, ey ) < .205f ) ink.c = { 1, 1, .97f };
    if ( std::hypot( ex - .06f, ey - .01f ) < .115f ) ink.c = { .06f, .05f, .1f };
    if ( std::hypot( ex - .1f, ey + .05f ) < .04f ) ink.c = { 1, 1, 1 };
    return ink;
}

Ink crab_ink( float u, float v, float leg ) {
    Ink ink = CLEAR;
    const float x = std::fabs( u ), side = u < 0 ? -1.f : 1.f;
    const Rgb blue{ .2f, .52f, .95f }, dark{ .1f, .26f, .58f };

    for ( int i = 0; i < 3; ++i ) {
        const float lift = ( i % 2 ? leg : -leg ) * side * .07f;
        const float y = .2f + float( i ) * .16f;
        const float d = std::min( segment( x, v, .45f, y, .78f, y - .04f + lift ), segment( x, v, .78f, y - .04f + lift, .9f, y + .24f + lift ) );
        if ( d < .055f ) ink = { dark, 1 };
    }

    if ( segment( x, v, .5f, .05f, .74f, -.3f ) < .09f ) ink = { dark * 1.2f, 1 };
    const float cx = x - .7f, cy = v + .5f;
    if ( std::hypot( cx, cy * .85f ) < .27f && !( std::fabs( cx + .02f ) < ( -cy + .02f ) * .5f ) )
        ink = { mix( blue, { .75f, .9f, 1 }, unit( -cy * 1.5f + .2f ) ), 1 };

    const float ox = u / .66f, oy = ( v - .2f ) / .46f, d = ox * ox + oy * oy;
    if ( d < 1 ) {
        const Light l = ball( ox, oy, 1 );
        ink = { blue * ( l.diffuse + .1f ) + Rgb{ 1, 1, 1 } * ( l.shine * .55f ), 1 };
        if ( std::fabs( std::hypot( u, v - .02f ) - .42f ) < .03f && v > .2f && x < .3f ) ink.c = dark * .8f;
    }

    if ( segment( x, v, .2f, -.12f, .22f, -.32f ) < .05f ) ink = { dark * 1.3f, 1 };
    if ( std::hypot( x - .22f, v + .4f ) < .15f ) ink = { { 1, 1, .96f }, 1 };
    if ( std::hypot( x - .2f, v + .38f ) < .075f ) ink = { { .05f, .05f, .1f }, 1 };
    return ink;
}

Ink barrel_ink( float u, float v, bool lit ) {
    const float bulge = .66f + .12f * ( 1 - v * v );
    if ( std::fabs( v ) > .88f || std::fabs( u ) > bulge ) return CLEAR;

    const float x = u / bulge;
    const float round = std::sqrt( std::max( 0.f, 1 - x * x ) );
    const float plank = std::fabs( std::fmod( std::asin( std::clamp( x, -1.f, 1.f ) ) * 2.4f + 8.5f, 1.f ) - .5f );
    Rgb c = Rgb{ .66f, .38f, .17f } * ( .85f + .3f * noise( x * 4 + 11, v * 2 + float( int( x * 3 + 9 ) ) ) );
    if ( plank > .45f ) c = c * .6f;
    if ( std::fabs( std::fabs( v ) - .62f ) < .1f ) c = { .5f, .53f, .6f };

    if ( std::fabs( v ) < .36f ) {
        c = { .85f, .16f, .1f };
        // A small flame as a warning.
        const float fx = u, fy = v - .03f;
        if ( std::fabs( fx ) < .17f * ( 1 - std::fabs( fy + .02f ) * 1.6f ) + .05f && std::fabs( fy ) < .28f ) c = { 1, .86f, .25f };
        if ( std::fabs( fx ) < .08f && fy > .02f && fy < .2f ) c = { 1, 1, .85f };
    }

    c = c * ( .35f + .75f * round - x * .18f );
    if ( v < -.76f ) c = c * 1.35f;
    if ( lit ) c = mix( c, { 1, .85f, .5f }, .6f );
    return { c, 1 };
}

Ink dynamite_ink( float u, float v, int flame ) {
    Ink ink = CLEAR;
    if ( segment( u, v, .05f, -.5f, .3f, -.78f ) < .045f ) ink = { { .85f, .8f, .7f }, 1 };

    for ( const float x : { -.36f, .36f, 0.f } ) {
        if ( box( u - x, v - .12f, .2f, .62f, .08f ) > 0 ) continue;
        const float t = ( u - x ) / .2f;
        ink = { Rgb{ .9f, .15f, .12f } * ( .5f + .65f * std::sqrt( std::max( 0.f, 1 - t * t ) ) - t * .15f ), 1 };
        if ( v < -.4f ) ink.c = mix( ink.c, { 1, .8f, .7f }, .5f );
    }

    if ( box( u, v - .12f, .6f, .12f, .03f ) < 0 ) ink = { { .16f, .15f, .2f }, 1 };

    if ( flame ) {
        const float d = std::hypot( u - .32f, v + .78f ), a = std::atan2( v + .78f, u - .32f );
        const float star = ( flame == 1 ? .2f : .15f ) * ( 1 + .6f * std::sin( a * 5 + float( flame ) * 2 ) );
        if ( d < star + .05f ) ink = { d < .1f ? Rgb{ 1, 1, .9f } : Rgb{ 1, .75f, .15f }, 1 };
    }
    return ink;
}

Ink glow_ink( float u, float v, float phase ) {
    const float d = std::hypot( u, v ), a = std::atan2( v, u );
    const float halo = std::pow( unit( 1 - d ), 1.6f ) * ( .75f + .2f * std::sin( phase ) );
    const float star = unit( 1 - d * 1.25f ) * std::pow( std::fabs( std::cos( a * 2 + phase * .5f ) ), 18.f );
    const float core = smooth( .42f, .2f, d );
    const Rgb c = mix( { .35f, .85f, 1 }, { .98f, 1, .85f }, unit( core + star ) );
    return { c, unit( halo + core + star ) };
}

Rgb leaves( float u, float v, int variant ) {
    // Overlapping leaves; they continue on the opposite side, so tiles join.
    Rgb c{ .08f, .34f, .12f };
    for ( int i = 0; i < 34; ++i ) {
        const float lx = hash( i, variant * 7 + 3 ) * 2 - 1, ly = hash( i, variant * 7 + 31 ) * 2 - 1, turn = hash( i, variant + 50 ) * 2.6f + .3f;
        for ( int wrap = 0; wrap < 9; ++wrap ) {
            const float x = u - lx - float( wrap % 3 - 1 ) * 2, y = v - ly - float( wrap / 3 - 1 ) * 2;
            if ( x * x + y * y > .14f ) continue;
            const float p = x * std::cos( turn ) + y * std::sin( turn ), q = y * std::cos( turn ) - x * std::sin( turn );
            const float width = .17f * ( 1 - p * p / .13f );
            if ( p * p > .13f || std::fabs( q ) > width ) continue;
            const float tone = .55f + .3f * hash( i, variant + 90 ) + .3f * ( .36f - p ) * .8f;
            c = mix( { .1f, .42f, .13f }, { .45f, .86f, .25f }, unit( tone - .15f ) );
            if ( std::fabs( q ) < .025f ) c = c * 1.18f;
            if ( std::fabs( q ) > width - .035f ) c = c * .68f;
        }
    }
    return c;
}

Ink bush_ink( float u, float v, int sides, int variant, Rgb c ) {
    // An open side gets a ragged edge; round corners where two meet.
    const float wave = .05f * std::sin( ( u + v ) * 9 + float( variant ) ) + .04f * std::sin( ( u - v ) * 14 );
    const float rim = .93f + wave;
    const bool up = sides & 1, right = sides & 2, down = sides & 4, left = sides & 8;
    if ( ( up && v < -rim ) || ( down && v > rim ) || ( left && u < -rim ) || ( right && u > rim ) ) return CLEAR;

    const float R = .5f;
    for ( int i = 0; i < 4; ++i ) {
        const float sx = i % 2 ? 1.f : -1.f, sy = i / 2 ? 1.f : -1.f;
        if ( !( sx > 0 ? right : left ) || !( sy > 0 ? down : up ) ) continue;
        const float x = u * sx - ( rim - R ), y = v * sy - ( rim - R );
        if ( x > 0 && y > 0 && std::hypot( x, y ) > R ) return CLEAR;
    }

    const float light = ( up ? smooth( -.55f, -.9f, v ) * .25f : 0 ) - ( down ? smooth( .5f, .95f, v ) * .4f : 0 );
    return { c * ( .92f + light ), 1 };
}

Ink brick_ink( float u, float v, int variant ) {
    // Two courses of coral stone, as in the old gold mill.
    const int course = v < 0 ? 0 : 1;
    const float shift = course ? .5f : 0;
    const float x = u * .5f + .5f + shift, y = v < 0 ? v + 1 : v;
    const float fx = x - std::floor( x );
    const float edge = std::min( { fx * 2, ( 1 - fx ) * 2, y, 1 - y } );
    const int id = ( int( std::floor( x ) ) & 1 ) * 3 + course + variant * 5;

    if ( edge < .07f ) return { { .24f, .17f, .16f }, 1 };
    const float tone = .8f + .28f * hash( id, 17 );
    Rgb c = mix( { .72f, .43f, .28f }, { .9f, .64f, .42f }, noise( u * 5 + 20 + float( variant * 9 ), v * 5 + 20 ) ) * tone;
    if ( noise( u * 12 + 60, v * 12 + float( variant ) * 20 + 60 ) > .8f ) c = c * .75f;
    if ( edge < .16f ) c = c * ( y < .3f || fx < .15f ? 1.22f : .66f );
    return { c, 1 };
}

Ink steel_ink( float u, float v, int variant ) {
    const float n = noise( u * 3 + 10 + float( variant * 13 ), v * 3 + 10 ) * .6f + noise( u * 9 + 44, v * 9 + float( variant * 7 ) + 44 ) * .4f;
    Rgb c = mix( { .16f, .17f, .25f }, { .36f, .37f, .48f }, n );
    const float d = std::max( std::fabs( u ), std::fabs( v ) );
    if ( d > .8f ) c = c * ( u + v < 0 ? 1.4f : .55f );
    if ( d > .96f ) c = c * .5f;
    return { c, 1 };
}

Ink exit_ink( float u, float v, bool open ) {
    const float d = v > -.15f ? std::fabs( u ) : std::hypot( u, v + .15f );
    const Ink stone = brick_ink( u, v, 1 );
    if ( d > .72f ) return { mix( stone.c, { .5f, .5f, .62f }, .55f ) * .95f, 1 };
    if ( d > .62f ) return { { .12f, .1f, .14f }, 1 };

    if ( open ) {
        const float glow = unit( 1.15f - std::hypot( u, v - .15f ) );
        const float ray = .5f + .5f * std::sin( std::atan2( v - .5f, u ) * 14 );
        return { mix( { .98f, .72f, .2f }, { 1, 1, .85f }, unit( glow + ray * .2f ) ), 1 };
    }

    const float plank = std::fabs( std::fmod( u * 2.4f + 8, 1.f ) - .5f );
    Rgb c = Rgb{ .42f, .25f, .14f } * ( .8f + .4f * noise( u * 3 + 5, v * 9 + 5 ) );
    if ( plank > .44f ) c = c * .55f;
    if ( std::fabs( v + .2f ) < .07f || std::fabs( v - .55f ) < .07f ) c = { .4f, .42f, .5f };
    if ( std::hypot( u - .36f, v - .2f ) < .09f ) c = { .95f, .75f, .25f };
    return { c, 1 };
}

// Points up; the other directions are turned.
Ink gate_ink( float u, float v ) {
    const Ink stone = steel_ink( u, v, 1 );
    if ( std::fabs( u ) > .7f ) return { stone.c * 1.25f, 1 };
    Rgb c{ .07f, .12f, .17f };
    for ( const float y : { -.55f, .05f, .65f } ) {
        const float d = std::fabs( v - y - std::fabs( u ) * .75f + .2f );
        if ( d < .13f && std::fabs( u ) < .55f ) c = mix( { .1f, .55f, .6f }, { .45f, 1, .85f }, unit( .6f - y * .5f ) );
    }
    return { c, 1 };
}

// A polished stone with an arrow that points up; the others are turned.
Ink compass_ink( float u, float v, float du, float dv ) {
    const float d = std::hypot( du, dv );
    if ( d > .9f ) return CLEAR;
    Rgb c = mix( { .30f, .12f, .55f }, { .62f, .38f, .95f }, unit( .55f - ( du + dv ) * .45f ) );
    if ( d > .74f ) c = mix( { .95f, .75f, .3f }, { .6f, .38f, .1f }, unit( .5f + ( du + dv ) * .6f ) );
    const bool head = v > -.56f && v < .02f && std::fabs( u ) < ( v + .56f ) * .82f;
    const bool stem = v >= 0 && v < .52f && std::fabs( u ) < .16f;
    if ( head || stem ) c = { 1, .98f, .82f };
    return { c, unit( ( .9f - d ) * 14 ) };
}

Ink boots_ink( float u, float v ) {
    const float x = u < 0 ? u + .45f : u - .42f;
    const bool leg = x > -.34f && x < .06f && v > -.72f && v < .4f;
    const bool foot = x > -.34f && x < .4f && v > .06f && v < .5f && !( x > .2f && v < .16f );
    const bool sole = x > -.38f && x < .44f && v >= .5f && v < .74f;
    if ( sole ) return { Rgb{ .52f, .56f, .66f } * ( v < .57f ? 1.4f : .9f ), 1 };
    if ( !leg && !foot ) return CLEAR;
    Rgb c = Rgb{ .66f, .30f, .14f } * ( 1.1f - x * .7f );
    if ( v < -.52f ) c = { .93f, .72f, .36f };
    if ( leg && x > -.1f && std::fabs( std::fmod( v + 1, .2f ) - .1f ) < .03f ) c = { .95f, .9f, .75f };
    return { c, 1 };
}

Ink key_ink( float u, float v ) {
    const float x = ( u + v ) * .7071f, y = ( v - u ) * .7071f;
    const float ring = std::hypot( x + .45f, y );
    const bool bow = ring < .4f && ring > .17f;
    const bool stem = x > -.12f && x < .82f && std::fabs( y ) < .1f;
    const bool teeth = y > 0 && y < .34f && ( std::fabs( x - .7f ) < .09f || std::fabs( x - .42f ) < .09f );
    if ( !bow && !stem && !teeth ) return CLEAR;
    return { mix( { .1f, .55f, .62f }, { .65f, 1, .95f }, unit( .6f - y * 1.6f ) ), 1 };
}

Ink door_ink( float u, float v ) {
    Rgb c = steel_ink( u, v, 0 ).c * .8f;
    if ( std::fabs( u ) < .74f && std::fabs( v ) < .74f ) {
        c = mix( { .06f, .38f, .45f }, { .16f, .66f, .7f }, unit( .5f - v * .5f ) );
        if ( std::fabs( std::fmod( u + 2, .37f ) - .185f ) < .025f ) c = c * .6f;
        if ( std::hypot( u, v ) < .42f ) c = { .85f, .95f, .95f };
        if ( std::hypot( u, v + .1f ) < .15f || ( v > -.1f && v < .28f && std::fabs( u ) < .05f + v * .16f ) ) c = { .04f, .08f, .1f };
    }
    return { c, 1 };
}

Ink blast_ink( float u, float v, float age ) {
    const float d = std::hypot( u, v );
    const float torn = noise( u * 3 + age * 2 + 20, v * 3 - age * 3 + 20 ) * .6f + noise( u * 7 + 50, v * 7 - age * 5 + 50 ) * .4f;
    const float radius = .5f + .5f * std::sqrt( age );
    const float body = unit( ( radius - d ) * 2.4f + ( torn - .5f ) * 1.3f );
    if ( body <= 0 ) return CLEAR;

    const float heat = unit( body * 1.3f - age * 1.05f + torn * .35f );
    const Rgb smoke{ .2f, .15f, .15f };
    Rgb c = heat < .35f ? mix( smoke, { .85f, .2f, .05f }, heat / .35f )
        : heat < .7f ? mix( { .85f, .2f, .05f }, { 1, .75f, .15f }, ( heat - .35f ) / .35f )
        : mix( { 1, .75f, .15f }, { 1, 1, .9f }, ( heat - .7f ) / .3f );
    return { c, unit( body * 1.6f ) * ( 1 - smooth( .65f, 1, age ) * .8f ) };
}

} // namespace


void Canvas::draw_part( const Sprite& s, int x, int y, int x0, int y0, int x1, int y1 ) const {
    x0 = std::max( { x0, -x, 0 } );
    y0 = std::max( { y0, top - y, 0 } );
    x1 = std::min( { x1, w - x, s.size } );
    y1 = std::min( { y1, h - y, s.size } );

    for ( int j = y0; j < y1; ++j ) {
        const std::size_t row = std::size_t( j * s.size );
        uint16_t* out = pixels + ( y + j ) * w + x;

        for ( int i = x0; i < x1; ++i ) {
            const unsigned a = s.alpha[row + std::size_t( i )];
            const uint16_t c = s.color[row + std::size_t( i )];
            if ( a >= 250 ) { out[i] = c; continue; }
            if ( a < 4 ) continue;

            // Both halves of the colour at once, with five bits of alpha.
            const uint32_t k = ( a + 4 ) >> 3;
            const uint32_t from = ( out[i] | uint32_t( out[i] ) << 16 ) & 0x07E0F81Fu;
            const uint32_t to = ( c | uint32_t( c ) << 16 ) & 0x07E0F81Fu;
            const uint32_t m = ( ( from * ( 32 - k ) + to * k ) >> 5 ) & 0x07E0F81Fu;
            out[i] = uint16_t( m | m >> 16 );
        }
    }
}

void Canvas::draw( const Sprite& s, int x, int y, int fade ) const {
    if ( fade >= 250 ) { draw_part( s, x, y, 0, 0, s.size, s.size ); return; }

    for ( int j = std::max( 0, top - y ); j < std::min( s.size, h - y ); ++j )
        for ( int i = std::max( 0, -x ); i < std::min( s.size, w - x ); ++i ) {
            const std::size_t at = std::size_t( j * s.size + i );
            const int a = s.alpha[at] * fade / 255;
            if ( a > 7 ) dot( x + i, y + j, 0, s.color[at], a );
        }
}

void Canvas::dot( int x, int y, int radius, uint16_t color, int alpha ) const {
    const uint32_t k = uint32_t( std::clamp( alpha, 0, 255 ) + 4 ) >> 3;
    const uint32_t to = ( color | uint32_t( color ) << 16 ) & 0x07E0F81Fu;

    for ( int j = -radius; j <= radius; ++j )
        for ( int i = -radius; i <= radius; ++i ) {
            const int px = x + i, py = y + j;
            if ( i * i + j * j > radius * radius + radius || px < 0 || py < top || px >= w || py >= h ) continue;
            uint16_t& out = pixels[py * w + px];
            const uint32_t from = ( out | uint32_t( out ) << 16 ) & 0x07E0F81Fu;
            const uint32_t m = ( ( from * ( 32 - k ) + to * k ) >> 5 ) & 0x07E0F81Fu;
            out = uint16_t( m | m >> 16 );
        }
}

void Art::make() {
    if ( ready() ) return;

    // The leaves are the slowest picture, and all sixteen shapes share them.
    std::vector<Rgb> leaf( std::size_t( TILE * TILE * 9 ) );
    for ( int n = 0; n < 2; ++n ) {
        const auto place = []( float u, float v ) {
            return std::size_t( int( ( v + 1 ) * .5f * TILE * 3 ) * TILE * 3 + int( ( u + 1 ) * .5f * TILE * 3 ) );
        };
        bake( bush[n][0], TILE, [&]( float u, float v ) { return Ink{ leaf[place( u, v )] = leaves( u, v, n ), 1 }; } );
        for ( int sides = 0; sides < 16; ++sides )
            bake( bush[n][sides], TILE, [&]( float u, float v ) { return bush_ink( u, v, sides, n, leaf[place( u, v )] ); } );
    }

    for ( int i = 0; i < 8; ++i )
        bake( rock[i], TILE, [&]( float u, float v ) { return rock_ink( u, v, float( i ) * PI / 4 ); } );

    static constexpr float GLINT[4] = { 0, .5f, 1, .5f };
    for ( int i = 0; i < 4; ++i )
        bake( gold[i], TILE, [&]( float u, float v ) { return gold_ink( u, v, GLINT[i] ); } );

    static constexpr float MOUTH[4] = { 0, .5f, 1, .5f }, FOOT[4] = { 0, 1, 0, -1 };
    for ( int i = 0; i < 4; ++i ) {
        const float m = MOUTH[i], f = FOOT[i];
        bake( player[0][i], TILE, [&]( float u, float v ) { return hero_ink( -v, u, m, f ); } );
        bake( player[1][i], TILE, [&]( float u, float v ) { return hero_ink( u, v, m, f ); } );
        bake( player[2][i], TILE, [&]( float u, float v ) { return hero_ink( v, u, m, f ); } );
        bake( player[3][i], TILE, [&]( float u, float v ) { return hero_ink( -u, v, m, f ); } );
        bake( glow[i], TILE, [&]( float u, float v ) { return glow_ink( u, v, float( i ) * PI / 2 ); } );
    }

    for ( int i = 0; i < 2; ++i ) {
        bake( brick[i], TILE, [&]( float u, float v ) { return brick_ink( u, v, i ); } );
        bake( steel[i], TILE, [&]( float u, float v ) { return steel_ink( u, v, i ); } );
        bake( exit[i], TILE, [&]( float u, float v ) { return exit_ink( u, v, i ); } );
        bake( crab[i], TILE, [&]( float u, float v ) { return crab_ink( u, v, i ? 1.f : -1.f ); } );
        bake( barrel[i], TILE, [&]( float u, float v ) { return barrel_ink( u, v, i ); } );
        bake( bomb[i], TILE, [&]( float u, float v ) { return dynamite_ink( u, v, i + 1 ); } );
    }

    // In the order of GateLeft, GateRight, GateUp, GateDown.
    bake( gate[0], TILE, []( float u, float v ) { return gate_ink( v, u ); } );
    bake( gate[1], TILE, []( float u, float v ) { return gate_ink( v, -u ); } );
    bake( gate[2], TILE, []( float u, float v ) { return gate_ink( u, v ); } );
    bake( gate[3], TILE, []( float u, float v ) { return gate_ink( u, -v ); } );

    bake( compass[0], TILE, []( float u, float v ) { return compass_ink( u, v, u, v ); } );
    bake( compass[1], TILE, []( float u, float v ) { return compass_ink( v, -u, u, v ); } );
    bake( compass[2], TILE, []( float u, float v ) { return compass_ink( u, -v, u, v ); } );
    bake( compass[3], TILE, []( float u, float v ) { return compass_ink( v, u, u, v ); } );
    bake( boots, TILE, boots_ink );
    bake( key, TILE, key_ink );
    bake( door, TILE, door_ink );

    bake( dynamite, TILE, []( float u, float v ) { return dynamite_ink( u, v, 0 ); } );
    bake( shadow, TILE, []( float u, float v ) {
        return Ink{ { .02f, .01f, .03f }, .55f * smooth( 1, .55f, std::hypot( u, ( v - .12f ) * 1.02f ) ) };
    } );

    for ( int i = 0; i < 6; ++i )
        bake( blast[i], TILE * 3 / 2, [&]( float u, float v ) { return blast_ink( u, v, float( i ) / 5.f ); } );

    bake( hero, 260, []( float u, float v ) { return hero_ink( u, v, .75f, .4f ); } );
    bake( big_rock, 180, []( float u, float v ) { return rock_ink( u, v, .3f ); } );
    bake( big_gold, 110, []( float u, float v ) { return gold_ink( u, v, 1 ); } );

    ground.resize( std::size_t( GROUND * GROUND ) );
    for ( int y = 0; y < GROUND; ++y )
        for ( int x = 0; x < GROUND; ++x ) {
            const float n = noise( float( x ) / 26, float( y ) / 26, 8 ) * .65f + noise( float( x ) / 6.5f, float( y ) / 6.5f, 32 ) * .35f;
            Rgb c = mix( { .11f, .07f, .09f }, { .21f, .13f, .13f }, n );
            if ( noise( float( x ) / 3.25f, float( y ) / 3.25f, 64 ) > .86f ) c = c * 1.5f;
            ground[std::size_t( y * GROUND + x )] = pack( c, x, y );
        }
}

} // namespace casibari
