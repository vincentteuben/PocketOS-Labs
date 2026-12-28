//
//  PocketOS Labs - YUANA - Aruba: ground, plants, houses and what lies behind
//

// Includes
#include "art.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace yuana {
namespace {

using Several = std::initializer_list<const Shapes*>;
constexpr float TURN = 6.2831853f;
constexpr Color WHITE = hex( 0xffffff );

// Chance with a memory: the same world every time.
struct Dice {
    uint32_t value;
    float roll( float low, float high ) {
        value = value * 1664525u + 1013904223u;
        return low + ( high - low ) * float( value >> 16 ) / 65535.0f;
    }
};

struct Look {
    Color sky[3];
    Color top, top_low, edge; // The upper edge of the ground.
    Color soil, soil_low, stone, ink;
    Color block, block_low;
};

Look look( Theme theme ) {
    switch ( theme ) {
    case Theme::Beach: return { { hex( 0x2fa8e6 ), hex( 0x8fdcf5 ), hex( 0xe9fbf6 ) }, hex( 0xfff6d8 ), hex( 0xf7e2ae ), hex( 0xdcb877 ), hex( 0xefd193 ),
        hex( 0xd9ae6b ), hex( 0xfbeac0 ), hex( 0x8a6638 ), hex( 0xffe9cf ), hex( 0xe2b993 ) };
    case Theme::Cunucu: return { { hex( 0x3b9be8 ), hex( 0x9ad8f2 ), hex( 0xfdf2cf ) }, hex( 0xb7d65c ), hex( 0x86b545 ), hex( 0x5f8c36 ), hex( 0xdb8f55 ),
        hex( 0xa95f3a ), hex( 0xefb079 ), hex( 0x623622 ), hex( 0xe8b387 ), hex( 0xb97650 ) };
    case Theme::Cave: return { { hex( 0x1b1536 ), hex( 0x352a5c ), hex( 0x5a4680 ) }, hex( 0x7fd4b8 ), hex( 0x4aa593 ), hex( 0x317a75 ), hex( 0x75639a ),
        hex( 0x4a3d6e ), hex( 0x9583b8 ), hex( 0x251d40 ), hex( 0x9787bb ), hex( 0x65558d ) };
    case Theme::Night: return { { hex( 0x0d1440 ), hex( 0x2b3a80 ), hex( 0x7a6fb5 ) }, hex( 0xa6c4d8 ), hex( 0x7295b8 ), hex( 0x47688f ), hex( 0x55608f ),
        hex( 0x343c68 ), hex( 0x7d89b5 ), hex( 0x151a3d ), hex( 0x97a3cc ), hex( 0x5c6899 ) };
    case Theme::Sky: return { { hex( 0x4aa8f0 ), hex( 0xa9dcfa ), hex( 0xffe9f2 ) }, hex( 0xffffff ), hex( 0xf3f8ff ), hex( 0xc2dcf5 ), hex( 0xe9f3ff ),
        hex( 0xc3d8f2 ), hex( 0xffffff ), hex( 0x7da3cf ), hex( 0xffe3ef ), hex( 0xeab8d4 ) };
    default: return { { hex( 0x51489c ), hex( 0xf2788c ), hex( 0xffd08a ) }, hex( 0xffe2b8 ), hex( 0xe9b98d ), hex( 0xb67f66 ), hex( 0x9c6a6a ),
        hex( 0x644459 ), hex( 0xc08d80 ), hex( 0x382540 ), hex( 0xe6b394 ), hex( 0xa5736f ) };
    }
}

Picture ground( float scale, const Look& k, bool up, bool left, bool right, int kind ) {
    // A little larger than a tile: grass hangs over the edge.
    Canvas c( -5, -7, 53, 48, scale );
    Dice dice{ uint32_t( kind * 97 + 13 ) };
    const float x0 = left ? 0.0f : -9.0f, x1 = right ? 48.0f : 57.0f, y0 = up ? 0.0f : -9.0f;
    // Closed sides end on a whole pixel, else a thin line shows between two tiles.
    const float before = -1 / scale, after = 48 + 1 / scale;
    // Only the open sides are round.
    const Shapes cell{ poly( { { before, up ? -6.0f : 0.0f }, { after, up ? -6.0f : 0.0f }, { after, 49.0f }, { before, 49.0f } } ) };
    const Shapes body{ poly( { { x0 + 5, y0 + 5 }, { x1 - 5, y0 + 5 }, { x1 - 5, 70 }, { x0 + 5, 70 } }, 5 ) };
    const Shapes inner{ poly( { { x0 + ( left ? 7.0f : 5.0f ), y0 + 7 }, { x1 - ( right ? 7.0f : 5.0f ), y0 + 7 }, { x1 - ( right ? 7.0f : 5.0f ), 70 }, { x0 + ( left ? 7.0f : 5.0f ), 70 } }, 5 ) };
    c.fill( body, k.ink, 0, &cell );
    c.fill( inner, k.soil, 0, &cell );
    c.fill( { oval( dice.roll( 8, 40 ), dice.roll( 14, 40 ), 16, 9, dice.roll( -30, 30 ) ) }, { k.soil_low.r, k.soil_low.g, k.soil_low.b, 110 }, 0, &inner );
    for ( int i = 0; i < 3; ++i ) {
        const float x = dice.roll( 9, 39 ), y = dice.roll( 20, 42 ), r = dice.roll( 2, 4.6f );
        c.fill( { oval( x, y + 1.2f, r, r * 0.7f ) }, k.soil_low );
        c.fill( { oval( x, y, r, r * 0.7f ) }, k.stone );
    }

    if ( up ) {
        Shapes cover{ bone( x0 + 3.5f, 3.5f, 4.5f, x1 - 3.5f, 3.5f, 4.5f ) };
        for ( int i = 0; i < 6; ++i ) cover.push_back( oval( 4 + 8 * float( i ), 7, 5, 3 + float( ( i * 5 + kind * 2 ) % 4 ) ) );
        const Shapes wide{ poly( { { left ? -5.0f : before, -7 }, { right ? 53.0f : after, -7 }, { right ? 53.0f : after, 30 }, { left ? -5.0f : before, 30 } } ) };
        c.fill( cover, k.ink, 1.7f, &wide );
        c.fill( cover, k.edge, 0, &wide );
        Shapes light{ bone( x0 + 3.5f, 2.5f, 3.6f, x1 - 3.5f, 2.5f, 3.6f ) };
        for ( int i = 0; i < 6; ++i ) light.push_back( oval( 4 + 8 * float( i ), 5, 4.2f, 2 + float( ( i * 5 + kind * 2 ) % 4 ) ) );
        c.fill( light, k.top, k.top_low, 0, &wide );
    }
    return c.take();
}

Picture block( float scale, const Look& k, int kind ) {
    Canvas c( 0, 0, 48, 48, scale );
    c.fill( { poly( { { -1, -1 }, { 49, -1 }, { 49, 49 }, { -1, 49 } } ) }, k.ink );
    const Shapes stone{ poly( { { 5, 5 }, { 43, 5 }, { 43, 43 }, { 5, 43 } }, 3.6f ) };
    c.fill( stone, k.block, k.block_low );
    c.fill( { bone( 7, 5, 1.6f, 40, 5, 1.6f ) }, hex( 0xffffff, 110 ), 0, &stone );
    Dice dice{ uint32_t( kind * 51 + 5 ) };
    // Little shells and holes, as in coral stone.
    for ( int i = 0; i < 5; ++i ) c.fill( { oval( dice.roll( 9, 39 ), dice.roll( 12, 40 ), dice.roll( 1.5f, 3.6f ), dice.roll( 1.4f, 2.6f ) ) }, { k.ink.r, k.ink.g, k.ink.b, 80 } );
    if ( kind ) {
        const float x = 30, y = 28;
        for ( int i = -2; i <= 2; ++i )
            c.fill( { bone( x, y + 6, 1.4f, x + 4.0f * float( i ), y - 5 + std::fabs( float( i ) ), 1.9f ) }, hex( 0xffffff, 120 ) );
    }
    return c.take();
}

Picture cracked( float scale, const Look& k ) {
    // As a block, but its cracks can be seen from far away.
    Canvas c( 0, 0, 48, 48, scale );
    c.fill( { poly( { { -1, -1 }, { 49, -1 }, { 49, 49 }, { -1, 49 } } ) }, k.ink );
    const Shapes stone{ poly( { { 5, 5 }, { 43, 5 }, { 43, 43 }, { 5, 43 } }, 3.6f ) };
    c.fill( stone, hex( 0xffd08a ), hex( 0xd98b4a ) );
    c.fill( { bone( 7, 5, 1.6f, 40, 5, 1.6f ) }, hex( 0xffffff, 130 ), 0, &stone );
    Shapes cracks = line( { { 27, 0 }, { 21, 12 }, { 29, 22 }, { 20, 33 }, { 25, 49 } }, 2.6f, 2 );
    for ( const auto& more : { line( { { 21, 12 }, { 10, 17 }, { 0, 14 } }, 1.9f, 1.4f ), line( { { 29, 22 }, { 40, 20 }, { 49, 27 } }, 2, 1.4f ), line( { { 20, 33 }, { 9, 36 }, { 2, 44 } }, 1.8f, 1.2f ) } )
        cracks.insert( cracks.end(), more.begin(), more.end() );
    c.fill( cracks, hex( 0x5b2f1c ) );
    return c.take();
}

Picture burrow( float scale, const Look& k ) {
    // A small hill with a dark hole, and a wooden arrow. The place is the middle below.
    Canvas c( -36, -70, 36, 4, scale );
    const Color ink = hex( 0x3c2418 );
    const Shapes hill{ oval( 0, 2, 31, 27 ) }, floor{ poly( { { -40, -60 }, { 40, -60 }, { 40, 0 }, { -40, 0 } } ) }, hole{ oval( 0, 0, 19, 19 ) };
    c.fill( { bone( 21, -4, 2.2f, 21, -52, 2.2f ) }, ink, 1.4f );
    c.fill( { bone( 21, -4, 2.2f, 21, -52, 2.2f ) }, hex( 0xd9a868 ) );
    const Shapes arrow{ poly( { { 11, -64 }, { 31, -64 }, { 31, -52 }, { 21, -42 }, { 11, -52 } }, 1.5f ) };
    c.fill( arrow, ink, 1.6f );
    c.fill( arrow, hex( 0xffe08a ), hex( 0xf0a83c ) );
    c.fill( hill, k.ink, 1.9f, &floor );
    c.fill( hill, k.soil, k.soil_low, 0, &floor );
    c.fill( { oval( -8, -19, 12, 3.4f, -14 ) }, k.stone, 0, &hill );
    c.fill( hole, k.ink, 1.6f, &floor );
    c.fill( hole, hex( 0x0d0a18 ), hex( 0x2a1f3a ), 0, &floor );
    return c.take();
}

Picture sharp( float scale, Theme theme, int kind ) {
    Canvas c( -2, -4, 50, 50, scale );
    if ( theme == Theme::Cave || theme == Theme::Night ) {
        const Color ink = hex( 0x3a2470 );
        Shapes stones, light;
        const float top[]{ kind ? 14.0f : 22.0f, 4, kind ? 24.0f : 12.0f };
        for ( int i = 0; i < 3; ++i ) {
            const float x = 9 + 15 * float( i ), lean = 3.0f * float( i - 1 );
            stones.push_back( poly( { { x - 7, 50 }, { x - 6 + lean, top[i] + 9 }, { x + lean * 1.6f, top[i] }, { x + 6 + lean, top[i] + 9 }, { x + 7, 50 } }, 0.8f ) );
            light.push_back( poly( { { x - 5, 50 }, { x - 5 + lean, top[i] + 9 }, { x + lean * 1.6f, top[i] + 2 }, { x + lean, 50 } } ) );
        }
        c.fill( stones, ink, 1.8f );
        c.fill( stones, hex( 0xd9a6ff ), hex( 0x8f5ce0 ) );
        c.fill( light, hex( 0xffe6ff, 210 ), hex( 0xc88bff, 120 ) );
        return c.take();
    }
    if ( theme == Theme::Beach ) {
        Shapes needles;
        for ( int i = 0; i <= 12; ++i ) {
            const float a = TURN / 2 + TURN / 2 * float( i ) / 12, r = i % 2 ? 23.0f : 30.0f;
            needles.push_back( bone( 24, 42, 3.4f, 24 + std::cos( a ) * r * 0.78f, 42 + std::sin( a ) * r, 0.6f ) );
        }
        c.fill( needles, hex( 0x3b2149 ), 1.2f );
        c.fill( needles, hex( 0x9a5fb8 ), hex( 0x6d3f8c ) );
        c.fill( { oval( 24, 41, 14, 11 ) }, hex( 0x3b2149 ), 1.6f );
        c.fill( { oval( 24, 41, 14, 11 ) }, hex( 0xa56ac4 ), hex( 0x6d3f8c ) );
        c.fill( { oval( 19, 36, 4, 2.4f, -25 ) }, hex( 0xe9c4fa, 190 ) );
        return c.take();
    }

    // A round cactus with a red cap, the bushi of Aruba.
    const Color ink = hex( 0x1f4a35 );
    const Shapes ball{ oval( 24, 32, 17, 17.5f ) };
    Shapes thorns;
    for ( int i = 0; i < 13; ++i ) {
        const float a = TURN * float( i ) / 13;
        thorns.push_back( bone( 24 + std::cos( a ) * 15, 32 + std::sin( a ) * 15, 1.5f, 24 + std::cos( a ) * 23, 32 + std::sin( a ) * 23, 0.5f ) );
    }
    c.fill( thorns, hex( 0xfff4cf ), 0.2f );
    c.fill( ball, ink, 1.8f );
    c.fill( ball, hex( 0x74c765 ), hex( 0x2f8a55 ) );
    for ( int i = -2; i <= 2; ++i ) c.fill( { oval( 24 + 6.6f * float( i ), 32, 1.2f, 16.0f - 2.2f * float( i * i ) ) }, hex( 0x226b45, 190 ), 0, &ball );
    for ( int i = 0; i < 10; ++i ) {
        const float x = 11.5f + 6.3f * float( i % 5 ), y = i < 5 ? 27.0f : 38.0f;
        c.fill( { bone( x - 2, y - 2, 0.6f, x + 2, y + 2, 0.6f ), bone( x + 2, y - 2, 0.6f, x - 2, y + 2, 0.6f ) }, hex( 0xfff4cf ), 0, &ball );
    }
    const Shapes cap{ oval( 24, 14, 7.5f, 5 ) };
    c.fill( cap, hex( 0x7c2431 ), 1.6f );
    c.fill( cap, hex( 0xff7f8f ), hex( 0xd93d57 ) );
    if ( kind ) c.fill( { oval( 21, 10, 3, 2.4f ), oval( 26, 10, 3, 2.4f ) }, hex( 0xffc1d8 ) );
    return c.take();
}

void leaf( Canvas& c, float x, float y, float angle, float size, Color light, Color low, Color ink ) {
    std::vector<Point> points;
    for ( int i = 0; i <= 6; ++i ) {
        const float t = float( i ) / 6;
        points.push_back( { x + std::cos( angle ) * size * t, y + std::sin( angle ) * size * t + size * 0.55f * t * t } );
    }
    Shapes stem = line( points, 4.8f, 1 ), hairs;
    for ( size_t i = 1; i < points.size(); ++i )
        hairs.push_back( bone( points[i].x, points[i].y, 2.6f, points[i].x - std::cos( angle ) * 3, points[i].y + 9 - float( i ), 0.8f ) );
    stem.insert( stem.end(), hairs.begin(), hairs.end() );
    c.fill( stem, ink, 1.5f );
    c.fill( stem, light, low );
}

void palm( Canvas& c, float x, float y, float size, bool far ) {
    const Color ink = far ? hex( 0x2f7d7a ) : hex( 0x4a3524 );
    const Color bark = far ? hex( 0x4fa79b ) : hex( 0xd9ab73 ), low = far ? hex( 0x3d938b ) : hex( 0xa8743f );
    std::vector<Point> trunk;
    for ( int i = 0; i <= 8; ++i ) {
        const float t = float( i ) / 8;
        trunk.push_back( { x - 26 * size * t * t, y - 118 * size * t } );
    }
    const Shapes shape = line( trunk, 6.5f * size, 4 * size );
    if ( !far ) c.fill( shape, ink, 1.7f );
    c.fill( shape, bark, low );
    if ( !far )
        for ( int i = 1; i < 8; ++i ) c.fill( { bone( trunk[size_t( i )].x - 7, trunk[size_t( i )].y, 0.9f, trunk[size_t( i )].x + 7, trunk[size_t( i )].y + 1.5f, 0.9f ) }, hex( 0x7d5530, 150 ), 0, &shape );
    const float tx = x - 26 * size, ty = y - 118 * size;
    const Color light = far ? hex( 0x55b8a2 ) : hex( 0x7fd661 ), dark = far ? hex( 0x3fa091 ) : hex( 0x2f9450 ), edge = far ? hex( 0x3fa091 ) : hex( 0x1f5a39 );
    for ( const float a : { -2.6f, -0.5f, -3.25f, 0.12f, -2.05f, -1.05f, -1.55f } ) leaf( c, tx, ty, a, 52 * size, light, dark, edge );
    if ( !far ) {
        const Shapes nuts{ oval( tx - 5, ty + 5, 5, 5.4f ), oval( tx + 5, ty + 6, 5, 5.4f ) };
        c.fill( nuts, ink, 1.4f );
        c.fill( nuts, hex( 0xb77b45 ), hex( 0x7f4f2a ) );
    }
}

void divi( Canvas& c, float x, float y, float size, bool far ) {
    // The trade wind bends every divi-divi to the same side.
    const Color ink = far ? hex( 0x527d5a ) : hex( 0x40301f );
    const Shapes trunk = line( { { x, y }, { x + 2 * size, y - 20 * size }, { x - 6 * size, y - 40 * size }, { x - 26 * size, y - 54 * size }, { x - 52 * size, y - 60 * size } }, 7.5f * size, 2.6f * size );
    const Shapes branch = line( { { x - 6 * size, y - 40 * size }, { x - 22 * size, y - 44 * size }, { x - 40 * size, y - 46 * size } }, 4 * size, 2 * size );
    if ( !far ) c.fill( trunk, ink, 1.8f ), c.fill( branch, ink, 1.8f );
    c.fill( trunk, far ? hex( 0x6b8f62 ) : hex( 0xb98a5c ), far ? hex( 0x5b8058 ) : hex( 0x7d5636 ) );
    c.fill( branch, far ? hex( 0x6b8f62 ) : hex( 0x9c7048 ) );
    const Shapes crown{ oval( x - 30 * size, y - 64 * size, 26 * size, 9 * size, 8 ), oval( x - 58 * size, y - 66 * size, 28 * size, 10 * size, 6 ), oval( x - 84 * size, y - 65 * size, 21 * size, 7.5f * size ),
        oval( x - 48 * size, y - 50 * size, 22 * size, 7 * size ), oval( x - 74 * size, y - 54 * size, 19 * size, 6 * size ) };
    if ( !far ) c.fill( crown, hex( 0x24502f ), 1.8f );
    c.fill( crown, far ? hex( 0x86b56e ) : hex( 0x8fcf5b ), far ? hex( 0x6ea163 ) : hex( 0x3f9048 ) );
    if ( !far )
        for ( const Point p : { Point{ -34, -67 }, Point{ -62, -70 }, Point{ -86, -67 }, Point{ -52, -53 } } )
            c.fill( { oval( x + p.x * size, y + p.y * size, 12 * size, 2.6f * size, 4 ) }, hex( 0xd8f593, 130 ), 0, &crown );
}

void cactus( Canvas& c, float x, float y, float size, bool far, Color light, Color low, Color ink ) {
    const Shapes arms{ bone( x, y, 8.5f * size, x, y - 78 * size, 7.5f * size ),
        bone( x, y - 28 * size, 5.5f * size, x - 20 * size, y - 32 * size, 5.5f * size ), bone( x - 20 * size, y - 32 * size, 5.8f * size, x - 20 * size, y - 60 * size, 5.4f * size ),
        bone( x, y - 40 * size, 5 * size, x + 18 * size, y - 44 * size, 5 * size ), bone( x + 18 * size, y - 44 * size, 5.5f * size, x + 18 * size, y - 84 * size, 5 * size ) };
    if ( !far ) c.fill( arms, ink, 1.8f );
    c.fill( arms, light, low );
    if ( far ) return;
    for ( const Point p : { Point{ -3, 0 }, Point{ 3, 0 } } ) c.fill( { bone( x + p.x * size, y - 3, 0.8f, x + p.x * size, y - 76 * size, 0.8f ) }, { ink.r, ink.g, ink.b, 110 }, 0, &arms );
    c.fill( { bone( x - 20 * size, y - 34 * size, 0.8f, x - 20 * size, y - 60 * size, 0.8f ), bone( x + 18 * size, y - 46 * size, 0.8f, x + 18 * size, y - 84 * size, 0.8f ) }, { ink.r, ink.g, ink.b, 110 }, 0, &arms );
    const Shapes bloom{ oval( x, y - 86 * size, 5.5f, 4 ), oval( x + 18 * size, y - 90 * size, 4, 3 ) };
    c.fill( bloom, hex( 0x9c3a57 ), 1.3f );
    c.fill( bloom, hex( 0xffd3e2 ), hex( 0xff7da6 ) );
}

void house( Canvas& c, float x, float y, float s, Color wall, Color wall_low, Color roof, Color roof_low ) {
    // A cunucu house; the door is in the middle, at x.
    const Color ink = hex( 0x51332a );
    const Shapes walls{ poly( { { x - 58 * s, y }, { x - 58 * s, y - 50 * s }, { x + 58 * s, y - 50 * s }, { x + 58 * s, y } } ) };
    const Shapes top{ poly( { { x - 68 * s, y - 48 * s }, { x - 42 * s, y - 84 * s }, { x + 42 * s, y - 84 * s }, { x + 68 * s, y - 48 * s } }, 2 * s ) };
    const Shapes chimney{ poly( { { x + 26 * s, y - 80 * s }, { x + 26 * s, y - 100 * s }, { x + 40 * s, y - 100 * s }, { x + 40 * s, y - 80 * s } }, 1 ) };
    c.fill( walls, ink, 1.8f * s );
    c.fill( chimney, ink, 1.8f * s );
    c.fill( chimney, wall );
    c.fill( walls, wall, wall_low );
    c.fill( { poly( { { x - 58 * s, y }, { x - 58 * s, y - 8 * s }, { x + 58 * s, y - 8 * s }, { x + 58 * s, y } } ) }, roof_low );
    c.fill( top, ink, 1.8f * s );
    c.fill( top, roof, roof_low );
    for ( int i = -4; i <= 4; ++i ) c.fill( { bone( x + 9.6f * s * float( i ), y - 83 * s, 0.8f * s, x + 14.5f * s * float( i ), y - 49 * s, 0.8f * s ) }, { ink.r, ink.g, ink.b, 90 }, 0, &top );
    const Shapes door{ poly( { { x - 11 * s, y }, { x - 11 * s, y - 32 * s }, { x + 11 * s, y - 32 * s }, { x + 11 * s, y } }, 1.5f * s ) };
    c.fill( door, ink, 3 * s );
    c.fill( door, hex( 0x35b3b8 ), hex( 0x1f8b98 ) );
    c.fill( { oval( x + 6 * s, y - 15 * s, 1.7f * s, 1.7f * s ) }, hex( 0xffe07a ) );
    for ( const float side : { -36.0f, 36.0f } ) {
        const float wx = x + side * s;
        const Shapes window{ poly( { { wx - 9 * s, y - 34 * s }, { wx + 9 * s, y - 34 * s }, { wx + 9 * s, y - 17 * s }, { wx - 9 * s, y - 17 * s } } ) };
        c.fill( window, hex( 0xffffff ), 3.4f * s );
        c.fill( window, hex( 0xffe9a0 ), hex( 0xffc861 ) );
        c.fill( { bone( wx, y - 35 * s, 1.1f * s, wx, y - 16 * s, 1.1f * s ), bone( wx - 10 * s, y - 25.5f * s, 1.1f * s, wx + 10 * s, y - 25.5f * s, 1.1f * s ) }, hex( 0xffffff ) );
    }
}

void lighthouse( Canvas& c, float x, float y, float s, bool far ) {
    const Color ink = far ? hex( 0x6a4672 ) : hex( 0x4a3148 );
    const Shapes tower{ poly( { { x - 25 * s, y }, { x - 16 * s, y - 190 * s }, { x + 16 * s, y - 190 * s }, { x + 25 * s, y } } ) };
    const Shapes foot{ poly( { { x - 38 * s, y }, { x - 34 * s, y - 34 * s }, { x + 34 * s, y - 34 * s }, { x + 38 * s, y } }, 1 ) };
    const Shapes balcony{ poly( { { x - 25 * s, y - 188 * s }, { x + 25 * s, y - 188 * s }, { x + 22 * s, y - 197 * s }, { x - 22 * s, y - 197 * s } }, 1 ) };
    const Shapes lamp{ poly( { { x - 12 * s, y - 197 * s }, { x + 12 * s, y - 197 * s }, { x + 12 * s, y - 222 * s }, { x - 12 * s, y - 222 * s } } ) };
    const Shapes dome{ oval( x, y - 224 * s, 15 * s, 13 * s ) };
    if ( far ) {
        for ( const Shapes* part : Several{ &tower, &foot, &balcony, &lamp, &dome } ) c.fill( *part, ink );
        return;
    }
    c.fill( { oval( x, y - 210 * s, 70 * s, 40 * s ) }, hex( 0xfff0a0, 50 ) );
    c.fill( { oval( x, y - 210 * s, 40 * s, 26 * s ) }, hex( 0xfff0a0, 90 ) );
    for ( const Shapes* part : Several{ &tower, &foot, &dome, &lamp, &balcony } ) c.fill( *part, ink, 1.8f );
    c.fill( tower, hex( 0xfff6e6 ), hex( 0xe9c9b0 ) );
    c.fill( { poly( { { x + 6 * s, y }, { x + 6 * s, y - 190 * s }, { x + 18 * s, y - 190 * s }, { x + 27 * s, y } } ) }, hex( 0xc08f94, 80 ), 0, &tower );
    for ( const float h : { 66.0f, 108.0f, 150.0f } ) {
        c.fill( { oval( x - 3 * s, y - h * s, 4.4f * s, 6.5f * s ) }, ink, 1.2f );
        c.fill( { oval( x - 3 * s, y - h * s, 4.4f * s, 6.5f * s ) }, hex( 0xffd56b ) );
    }
    c.fill( foot, hex( 0xfff1d8 ), hex( 0xe6bfa4 ) );
    const Shapes door{ poly( { { x - 9 * s, y }, { x - 9 * s, y - 26 * s }, { x + 9 * s, y - 26 * s }, { x + 9 * s, y } }, 1.5f ) };
    c.fill( door, ink, 2 );
    c.fill( door, hex( 0x35b3b8 ), hex( 0x1f8b98 ) );
    c.fill( balcony, hex( 0xff8f6b ), hex( 0xe05e55 ) );
    c.fill( lamp, hex( 0xfff9c9 ), hex( 0xffd85e ) );
    for ( const float n : { -6.0f, 0.0f, 6.0f } ) c.fill( { bone( x + n * s, y - 222 * s, 1, x + n * s, y - 197 * s, 1 ) }, ink );
    const Shapes cap{ poly( { { x - 17 * s, y - 238 * s }, { x + 17 * s, y - 238 * s }, { x + 17 * s, y - 221 * s }, { x - 17 * s, y - 221 * s } } ) };
    c.fill( dome, hex( 0xff8f6b ), hex( 0xd84e50 ), 0, &cap );
    c.fill( { bone( x, y - 236 * s, 1.4f, x, y - 246 * s, 1.4f ) }, ink );
}

void cloud( Canvas& c, float x, float y, float s, Color light, Color low ) {
    const Shapes shape{ oval( x, y, 46 * s, 15 * s ), oval( x - 20 * s, y - 11 * s, 20 * s, 16 * s ), oval( x + 10 * s, y - 18 * s, 25 * s, 21 * s ), oval( x + 34 * s, y - 5 * s, 18 * s, 12 * s ) };
    c.fill( shape, light, low );
}

void paint_sky( Backdrop& back, Theme theme, const Look& k, float s, int w, int h ) {
    // The sky, the sun and the clouds stand still, so this is one finished picture.
    const float uw = float( w ) / s, uh = float( h ) / s;
    Canvas c( 0, 0, uw, uh, s );
    if ( theme == Theme::Beach || theme == Theme::Cunucu ) {
        const float x = uw * 0.8f, y = 84;
        for ( int i = 5; i > 0; --i ) c.fill( { oval( x, y, 34 + 17 * float( i ), 34 + 17 * float( i ) ) }, hex( 0xfff6b8, 24 ) );
        c.fill( { oval( x, y, 36, 36 ) }, hex( 0xfffbd8 ), hex( 0xffe98a ) );
        cloud( c, uw * 0.2f, 120, 1.25f, hex( 0xffffff, 245 ), hex( 0xe4f6fb, 200 ) );
        cloud( c, uw * 0.52f, 78, 0.9f, hex( 0xffffff, 235 ), hex( 0xe4f6fb, 190 ) );
        cloud( c, uw * 0.95f, 190, 1.05f, hex( 0xffffff, 235 ), hex( 0xe4f6fb, 190 ) );
        cloud( c, uw * 0.36f, 214, 0.65f, hex( 0xffffff, 200 ), hex( 0xe4f6fb, 160 ) );
    } else if ( theme == Theme::Coast ) {
        const float x = uw * 0.62f, y = 298;
        for ( int i = 7; i > 0; --i ) c.fill( { oval( x, y, 52 + 26 * float( i ), 52 + 26 * float( i ) ) }, hex( 0xffe08a, 22 ) );
        c.fill( { oval( x, y, 56, 56 ) }, hex( 0xfff3b0 ), hex( 0xffc05e ) );
        cloud( c, uw * 0.22f, 140, 1.4f, hex( 0xffb3a7, 220 ), hex( 0xc96f9d, 170 ) );
        cloud( c, uw * 0.86f, 108, 1.1f, hex( 0xffa6a8, 210 ), hex( 0xa9609f, 170 ) );
        cloud( c, uw * 0.48f, 206, 0.8f, hex( 0xffd0a8, 200 ), hex( 0xe5829a, 150 ) );
    } else if ( theme == Theme::Night ) {
        Dice dice{ 31 };
        for ( int i = 0; i < 90; ++i ) {
            const float r = dice.roll( 0.6f, 1.9f ), x = dice.roll( 0, uw ), y = dice.roll( 0, 330 );
            c.fill( { oval( x, y, r, r ) }, hex( 0xfff6d8, int( dice.roll( 110, 250 ) ) ) );
        }
        const float x = uw * 0.24f, y = 118;
        for ( int i = 4; i > 0; --i ) c.fill( { oval( x, y, 40 + 16 * float( i ), 40 + 16 * float( i ) ) }, hex( 0xdfe6ff, 16 ) );
        c.fill( { oval( x, y, 40, 40 ) }, hex( 0xfffbe2 ), hex( 0xe6dcc0 ) );
        for ( const Point p : { Point{ -13, -8 }, Point{ 10, 12 }, Point{ 14, -14 } } ) c.fill( { oval( x + p.x, y + p.y, 7, 6 ) }, hex( 0xd6c9a8, 150 ) );
        cloud( c, uw * 0.66f, 150, 1.2f, hex( 0x8d8ecb, 120 ), hex( 0x5a5d9c, 90 ) );
    } else if ( theme == Theme::Sky ) {
        // A rainbow behind the clouds.
        static constexpr uint32_t BANDS[6]{ 0xff8a8a, 0xffbe7a, 0xfff08a, 0x9fe6a0, 0x8ac8ff, 0xc6a6f5 };
        std::vector<Point> bow;
        for ( int band = 0; band < 6; ++band ) {
            bow.clear();
            for ( int i = 0; i <= 30; ++i ) {
                const float a = TURN / 2 + TURN / 2 * float( i ) / 30, r = 330 - 13 * float( band );
                bow.push_back( { uw * 0.5f + std::cos( a ) * r * 1.2f, 440 + std::sin( a ) * r } );
            }
            c.fill( line( bow, 6.8f, 6.8f ), hex( BANDS[band], 120 ) );
        }
        for ( const Point p : { Point{ 0.12f, 90 }, Point{ 0.44f, 62 }, Point{ 0.8f, 130 }, Point{ 0.3f, 210 }, Point{ 0.93f, 250 } } ) cloud( c, uw * p.x, p.y, 0.9f, hex( 0xffffff, 235 ), hex( 0xe8f2ff, 170 ) );
    } else {
        // Light falls in through holes in the roof.
        for ( const float x : { 0.24f, 0.7f } ) {
            const float m = uw * x;
            c.fill( { poly( { { m - 26, -4 }, { m + 26, -4 }, { m + 116, uh }, { m - 30, uh } } ) }, hex( 0xffefb0, 70 ), hex( 0xffefb0, 6 ) );
            c.fill( { poly( { { m - 12, -4 }, { m + 12, -4 }, { m + 74, uh }, { m - 4, uh } } ) }, hex( 0xfff6d0, 60 ), hex( 0xfff6d0, 4 ) );
        }
    }
    const Picture front = c.take();

    back.sky.assign( size_t( w ) * size_t( h ), 0 );
    static constexpr int GRID[4][4]{ { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    for ( int row = 0; row < h; ++row ) {
        const float t = std::min( 1.0f, float( row ) / float( h ) * 1.45f );
        const float half = t * 2;
        const Color a = half < 1 ? k.sky[0] : k.sky[1], b = half < 1 ? k.sky[1] : k.sky[2];
        const float part = half < 1 ? half : half - 1;
        const float r = float( a.r ) + float( b.r - a.r ) * part, g = float( a.g ) + float( b.g - a.g ) * part, l = float( a.b ) + float( b.b - a.b ) * part;

        for ( int column = 0; column < w; ++column ) {
            const uint32_t p = front.pixels[size_t( row ) * size_t( w ) + size_t( column )];
            const float keep = 1 - float( p >> 24 ) / 255, noise = ( float( GRID[row & 3][column & 3] ) + 0.5f ) / 16;
            // RGB565 has few steps; a fine grid hides the bands.
            const int red = std::min( 31, int( ( r * keep + float( p & 255 ) ) * 31 / 255 + noise ) );
            const int green = std::min( 63, int( ( g * keep + float( p >> 8 & 255 ) ) * 63 / 255 + noise ) );
            const int blue = std::min( 31, int( ( l * keep + float( p >> 16 & 255 ) ) * 31 / 255 + noise ) );
            back.sky[size_t( row ) * size_t( w ) + size_t( column )] = uint16_t( red << 11 | green << 5 | blue );
        }
    }
}

} // namespace


void paint_world( World& world, float scale, Theme theme, int w, int h ) {
    const float s = scale;
    const Look k = look( theme );
    world.theme = int( theme );

    for ( int up = 0; up < 2; ++up )
        for ( int left = 0; left < 2; ++left )
            for ( int right = 0; right < 2; ++right )
                for ( int kind = 0; kind < 3; ++kind ) world.ground[up][left][right][kind] = ground( s, k, up, left, right, kind );
    for ( int kind = 0; kind < 2; ++kind ) {
        world.block[kind] = block( s, k, kind );
        world.sharp[kind] = sharp( s, theme, kind );
    }

    world.cracked = cracked( s, k );
    world.burrow = burrow( s, k );

    {
        Canvas c( -92, -156, 62, 4, s );
        palm( c, 0, 2, 1, false );
        world.palm = c.take();
    }
    {
        Canvas c( -116, -84, 22, 4, s );
        divi( c, 0, 2, 1, false );
        world.divi = c.take();
    }
    {
        Canvas c( -32, -98, 32, 4, s );
        cactus( c, 0, 0, 0.92f, false, hex( 0x7fcf6a ), hex( 0x2f8f58 ), hex( 0x1f4a35 ) );
        world.cactus = c.take();
    }
    {
        Canvas c( -30, -30, 34, 4, s );
        const Shapes stones{ oval( -6, -7, 17, 13 ), oval( 14, -4, 12, 9 ) };
        c.fill( stones, k.ink, 1.8f );
        c.fill( stones, k.block, k.block_low );
        c.fill( { oval( -10, -13, 7, 3, -18 ) }, hex( 0xffffff, 110 ), 0, &stones );
        world.rock = c.take();
    }
    {
        // This stone moved: a dark edge, and something glitters below it.
        Canvas c( -34, -34, 34, 4, s );
        const Shapes floor{ poly( { { -40, -60 }, { 40, -60 }, { 40, 0 }, { -40, 0 } } ) };
        c.fill( { oval( -2, 0, 24, 9 ) }, hex( 0x120c1c ), 0, &floor );
        const Shapes stones{ oval( 2, -13, 20, 14, -10 ) };
        c.fill( stones, k.ink, 1.8f );
        c.fill( stones, k.block, k.block_low );
        c.fill( { oval( -4, -20, 9, 3, -18 ) }, hex( 0xffffff, 110 ), 0, &stones );
        for ( const Point p : { Point{ -23, -7 }, Point{ -17, -15 } } )
            c.fill( { bone( p.x - 4, p.y, 0.5f, p.x + 4, p.y, 0.5f ), bone( p.x, p.y - 5, 0.5f, p.x, p.y + 5, 0.5f ), oval( p.x, p.y, 1.8f, 1.8f ) }, hex( 0xfff3a0 ) );
        world.stone = c.take();
    }
    {
        // A beach hut with a roof of palm leaves.
        Canvas c( -56, -104, 56, 4, s );
        const Color ink = hex( 0x5b3b22 );
        for ( const float x : { -34.0f, 34.0f } ) {
            c.fill( { bone( x, 0, 3, x, -56, 3 ) }, ink, 1.6f );
            c.fill( { bone( x, 0, 3, x, -56, 3 ) }, hex( 0xd9a868 ) );
        }
        const Shapes bar{ poly( { { -40, 0 }, { -40, -24 }, { 40, -24 }, { 40, 0 } }, 1 ) };
        c.fill( bar, ink, 1.6f );
        c.fill( bar, hex( 0x5fd0cf ), hex( 0x2fa3ae ) );
        c.fill( { bone( -42, -25, 2.6f, 42, -25, 2.6f ) }, hex( 0xffe2ad ), 0.4f );
        const Shapes roof{ poly( { { -50, -50 }, { -10, -96 }, { 10, -96 }, { 50, -50 } }, 3 ) };
        c.fill( roof, ink, 1.8f );
        c.fill( roof, hex( 0xf0c878 ), hex( 0xc48d45 ) );
        for ( int i = -6; i <= 6; ++i ) c.fill( { bone( 1.6f * float( i ), -94, 0.8f, 7.6f * float( i ), -48, 0.9f ) }, hex( 0x8f5f2c, 150 ), 0, &roof );
        world.hut = c.take();
    }

    if ( theme == Theme::Night ) {
        Canvas c( -76, -256, 76, 4, s );
        lighthouse( c, 0, 0, 1, false );
        world.goal = c.take();
    } else {
        Canvas c( -74, -106, 74, 4, s );
        if ( theme == Theme::Beach ) house( c, 0, 0, 1, hex( 0xffd65c ), hex( 0xf5b83d ), hex( 0xff7f50 ), hex( 0xd9543b ) );
        else if ( theme == Theme::Cunucu ) house( c, 0, 0, 1, hex( 0xfff3df ), hex( 0xf0d2ac ), hex( 0xe0573f ), hex( 0xb03a35 ) );
        else if ( theme == Theme::Coast ) {
            // The yellow chapel of Alto Vista.
            house( c, 0, 0, 1, hex( 0xffe08a ), hex( 0xeebc5c ), hex( 0xd9694f ), hex( 0xa8433f ) );
            const Shapes cross{ bone( 0, -86, 2.4f, 0, -103, 2.4f ), bone( -6, -97, 2.2f, 6, -97, 2.2f ) };
            c.fill( cross, hex( 0x51332a ), 1.5f );
            c.fill( cross, WHITE );
        } else {
            // The way out of the cave: daylight.
            const Shapes hole{ poly( { { -34, 0 }, { -38, -40 }, { -20, -78 }, { 16, -82 }, { 36, -44 }, { 34, 0 } }, 4 ) };
            c.fill( hole, k.ink, 5 );
            c.fill( hole, k.stone, 2.5f );
            c.fill( hole, hex( 0xaee9fb ), hex( 0xfff4c4 ) );
            c.fill( { oval( 0, 6, 46, 16 ) }, hex( 0x9ccf63 ), 0, &hole );
            c.fill( { oval( 8, -58, 10, 10 ) }, hex( 0xffffff, 230 ), 0, &hole );
            cactus( c, -12, -6, 0.42f, true, hex( 0x5cab62 ), hex( 0x3f8f58 ), k.ink );
        }
        world.goal = c.take();
    }

    for ( int i = 0; i < 4; ++i ) {
        // Spray of a blowhole, one tile that repeats downwards.
        Canvas c( 0, 0, 48, 48, s );
        c.fill( { poly( { { 3, -9 }, { 45, -9 }, { 45, 60 }, { 3, 60 } } ) }, hex( 0xffffff, 46 ) );
        Dice dice{ 77 };
        for ( int n = 0; n < 11; ++n ) {
            const float x = dice.roll( 4, 44 ), size = dice.roll( 10, 24 );
            const float y = std::fmod( dice.roll( 0, 48 ) + 48 - 12.0f * float( i ), 48.0f );
            for ( const float again : { 0.0f, 48.0f, -48.0f } )
                c.fill( { bone( x, y + again, 2.4f, x, y + again + size, 0.7f ) }, hex( 0xffffff, 215 ), hex( 0xffffff, 90 ) );
        }
        world.wind[i] = c.take();
    }

    {
        // What is below in a gap: the sea, or the dark.
        const bool sea = theme == Theme::Beach || theme == Theme::Coast || theme == Theme::Night;
        Canvas c( 0, -12, 48, 110, s );
        std::vector<Point> points{ { -9, 120 } };
        for ( int i = 0; i <= 14; ++i ) points.push_back( { -9 + 66 * float( i ) / 14, sea ? 3 + 4 * std::sin( ( -9 + 66 * float( i ) / 14 ) / 48 * TURN ) : 0 } );
        points.push_back( { 57, 120 } );
        const Shapes water{ poly( points ) };
        const bool evening = theme == Theme::Coast, night = theme == Theme::Night;
        if ( sea ) {
            c.fill( water, hex( 0xffffff, 235 ), hex( 0xffffff, 0 ), 3 );
            c.fill( water, night ? hex( 0x2f4a8f, 240 ) : evening ? hex( 0x9a5a94, 240 ) : hex( 0x2fc0d6, 235 ), night ? hex( 0x0e1540 ) : evening ? hex( 0x3b2a63 ) : hex( 0x0f7fae ) );
        } else if ( theme == Theme::Sky ) c.fill( water, hex( 0xffffff, 0 ), hex( 0xffffff, 230 ) );
        else c.fill( water, { k.ink.r, k.ink.g, k.ink.b, 0 }, k.ink );
        world.deep = c.take();
    }

    Backdrop& back = world.back;
    paint_sky( back, theme, k, s, w, h );

    // Two layers that move slower than the ground. Each repeats after its width.
    constexpr float WIDE = 1440;
    const auto repeat = []( Canvas& c, float reach, float x, auto&& paint ) {
        paint( c, x );
        if ( x - reach < 0 ) paint( c, x + WIDE );
        if ( x + reach > WIDE ) paint( c, x - WIDE );
    };
    const float floor = 11 * TILE - 132; // The usual height of the ground on the screen.

    if ( theme == Theme::Beach || theme == Theme::Coast || theme == Theme::Night ) {
        const bool evening = theme == Theme::Coast, night = theme == Theme::Night;
        const float top = 300;
        Canvas c( 0, 0, WIDE, 250, s );
        const Shapes sea{ poly( { { -9, 60 }, { WIDE + 9, 60 }, { WIDE + 9, 260 }, { -9, 260 } } ) };
        if ( evening ) {
            repeat( c, 200, 260, [&]( Canvas& p, float x ) {
                p.fill( { poly( { { x - 170, 62 }, { x - 120, 34 }, { x - 40, 22 }, { x + 60, 30 }, { x + 150, 62 } }, 4 ) }, hex( 0x7a4f7f ) );
            } );
            repeat( c, 200, 960, [&]( Canvas& p, float x ) {
                // The natural bridge.
                p.fill( line( { { x - 120, 62 }, { x - 96, 38 }, { x - 50, 24 }, { x + 10, 22 }, { x + 64, 32 }, { x + 92, 62 } }, 15, 15 ), hex( 0x7a4f7f ) );
            } );
        } else if ( night ) {
            // The lights of the hotels, far away.
            repeat( c, 260, 500, [&]( Canvas& p, float x ) {
                Dice dice{ 5 };
                p.fill( { oval( x, 66, 230, 16 ) }, hex( 0x232b5e ) );
                for ( int i = 0; i < 9; ++i ) {
                    const float at = x - 170 + 42 * float( i ), high = dice.roll( 12, 40 );
                    p.fill( { poly( { { at - 11, 66 }, { at - 11, 58 - high }, { at + 11, 58 - high }, { at + 11, 66 } } ) }, hex( 0x2b3568 ) );
                    for ( int n = 0; n < 4; ++n ) p.fill( { oval( at + ( n % 2 ? 4.5f : -4.5f ), 54 - high * dice.roll( 0.1f, 0.9f ), 1.4f, 1.6f ) }, hex( 0xffdf8a ) );
                }
            } );
        } else {
            repeat( c, 220, 420, [&]( Canvas& p, float x ) {
                p.fill( { oval( x, 66, 190, 26 ), oval( x + 90, 64, 90, 34 ) }, hex( 0x9fd9c4 ) );
                for ( const float d : { -120.0f, -70.0f, 10.0f, 60.0f, 130.0f } ) palm( p, x + d, 52, 0.3f, true );
            } );
        }
        c.fill( sea, night ? hex( 0x4a5fa8 ) : evening ? hex( 0xd9688c ) : hex( 0x38c3d6 ), night ? hex( 0x161f55 ) : evening ? hex( 0x5a3f86 ) : hex( 0x1497c0 ) );
        Dice dice{ 9 };
        for ( int i = 0; i < 90; ++i ) {
            const float y = dice.roll( 66, 240 ), size = 6 + ( y - 60 ) * 0.13f;
            repeat( c, 60, dice.roll( 0, WIDE ), [&]( Canvas& p, float x ) {
                p.fill( { bone( x - size, y, 0.8f, x + size, y, 0.8f ) }, night ? hex( 0xfff3cc, 70 ) : evening ? hex( 0xffd9a0, 110 ) : hex( 0xffffff, 120 ) );
            } );
        }
        for ( const float at : { 760.0f, 1210.0f } )
            if ( !night ) repeat( c, 60, at, [&]( Canvas& p, float x ) {
                p.fill( { poly( { { x, 30 }, { x, 74 }, { x + 26, 74 } }, 1 ) }, evening ? hex( 0xffe3c0 ) : hex( 0xffffff ) );
                p.fill( { poly( { { x - 4, 38 }, { x - 4, 74 }, { x - 20, 74 } }, 1 ) }, evening ? hex( 0xffb59a ) : hex( 0xffd7c9 ) );
                p.fill( { poly( { { x - 25, 78 }, { x + 31, 78 }, { x + 22, 87 }, { x - 18, 87 } }, 1.5f ) }, evening ? hex( 0x6b3b66 ) : hex( 0xf0665a ) );
            } );
        back.far = c.take();
        back.far_y = int( top * s );
    } else if ( theme == Theme::Cunucu ) {
        Canvas c( 0, 0, WIDE, 330, s );
        repeat( c, 420, 560, [&]( Canvas& p, float x ) {
            // The Hooiberg, like a haystack.
            p.fill( { poly( { { x - 250, 330 }, { x - 110, 92 }, { x - 34, 22 }, { x + 22, 20 }, { x + 104, 88 }, { x + 262, 330 } }, 14 ) }, hex( 0x7fb39a ), hex( 0xb5d6a4 ) );
            p.fill( { poly( { { x + 12, 20 }, { x + 104, 88 }, { x + 262, 330 }, { x + 70, 330 }, { x + 46, 150 } }, 12 ) }, hex( 0x5f988a, 90 ), hex( 0x8fbf93, 60 ) );
        } );
        repeat( c, 420, 1180, [&]( Canvas& p, float x ) {
            p.fill( { oval( x, 330, 330, 150 ), oval( x - 210, 330, 230, 96 ) }, hex( 0xa6cfa2 ), hex( 0xc9e0a8 ) );
        } );
        repeat( c, 420, 80, [&]( Canvas& p, float x ) { p.fill( { oval( x, 340, 300, 110 ) }, hex( 0xb4d6a2 ), hex( 0xcfe3ab ) ); } );
        back.far = c.take();
        back.far_y = int( 150 * s );
    } else if ( theme == Theme::Sky ) {
        // Only small clouds far away.
        Canvas c( 0, 0, WIDE, 300, s );
        for ( int i = 0; i < 9; ++i )
            repeat( c, 120, 160 * float( i ) + 30, [&]( Canvas& p, float x ) { cloud( p, x, 90 + 65 * float( i * 2 % 4 ), 0.8f + 0.2f * float( i % 3 ), hex( 0xffffff, 170 ), hex( 0xd3e8fb, 110 ) ); } );
        back.far = c.take();
        back.far_y = int( 170 * s );
    } else {
        Canvas c( 0, 0, WIDE, 540, s );
        Dice dice{ 4 };
        for ( int i = 0; i < 18; ++i ) {
            const float at = 80 * float( i ) + dice.roll( -20, 20 ), size = dice.roll( 60, 190 ), wide = dice.roll( 18, 40 );
            repeat( c, 60, at, [&]( Canvas& p, float x ) { p.fill( { poly( { { x - wide, -20 }, { x + wide, -20 }, { x + 2, size }, { x - 2, size } }, 5 ) }, hex( 0x2c2350 ), hex( 0x453872 ) ); } );
            repeat( c, 60, at + 40, [&]( Canvas& p, float x ) { p.fill( { poly( { { x - wide, 560 }, { x + wide, 560 }, { x + 3, 540 - size * 0.8f }, { x - 3, 540 - size * 0.8f } }, 5 ) }, hex( 0x4a3c78 ), hex( 0x2c2350 ) ); } );
        }
        // Red signs on the wall, as the first people of the island left them. These are our own.
        for ( const float at : { 300.0f, 1020.0f } )
            repeat( c, 120, at, [&]( Canvas& p, float x ) {
                const Color red = hex( 0xc9655c, 200 );
                std::vector<Point> curl;
                for ( int i = 0; i <= 26; ++i ) curl.push_back( { x + std::cos( float( i ) * 0.5f ) * ( 3 + float( i ) ), 260 + std::sin( float( i ) * 0.5f ) * ( 3 + float( i ) ) } );
                p.fill( line( curl, 2.2f, 2.2f ), red );
                for ( int i = 0; i < 8; ++i ) {
                    const float a = TURN * float( i ) / 8;
                    p.fill( { bone( x + 84 + std::cos( a ) * 15, 236 + std::sin( a ) * 15, 1.8f, x + 84 + std::cos( a ) * 25, 236 + std::sin( a ) * 25, 1.8f ) }, red );
                }
                p.fill( { oval( x + 84, 236, 10, 10 ) }, red );
                p.fill( line( { { x + 60, 300 }, { x + 76, 290 }, { x + 94, 292 }, { x + 112, 284 }, { x + 118, 276 } }, 2.4f, 1.6f ), red );
                p.fill( { bone( x + 74, 292, 1.6f, x + 68, 306, 1.6f ), bone( x + 96, 292, 1.6f, x + 100, 306, 1.6f ) }, red );
            } );
        back.far = c.take();
        back.far_y = 0;
    }

    {
        Canvas c( 0, 0, WIDE, 420, s );
        const float base = 170;
        if ( theme == Theme::Beach ) {
            for ( const float at : { 150.0f, 560.0f, 980.0f, 1330.0f } )
                repeat( c, 300, at, [&]( Canvas& p, float x ) { p.fill( { oval( x, base + 40, 250, 62 ), poly( { { x - 260, base + 40 }, { x + 260, base + 40 }, { x + 260, 440 }, { x - 260, 440 } } ) }, hex( 0xfdf0c8 ), hex( 0xf0d9a2 ) ); } );
            for ( const float at : { 90.0f, 240.0f, 610.0f, 700.0f, 1080.0f, 1290.0f } ) repeat( c, 100, at, [&]( Canvas& p, float x ) { palm( p, x, base - 8, 0.82f, true ); } );
        } else if ( theme == Theme::Cunucu ) {
            for ( const float at : { 100.0f, 480.0f, 900.0f, 1290.0f } )
                repeat( c, 320, at, [&]( Canvas& p, float x ) { p.fill( { oval( x, base + 50, 280, 74 ), poly( { { x - 280, base + 50 }, { x + 280, base + 50 }, { x + 280, 440 }, { x - 280, 440 } } ) }, hex( 0x9cc77c ), hex( 0xc2a86a ) ); } );
            for ( const float at : { 60.0f, 170.0f, 420.0f, 520.0f, 830.0f, 1010.0f, 1240.0f, 1360.0f } )
                repeat( c, 60, at, [&]( Canvas& p, float x ) { cactus( p, x, base, 0.8f + 0.2f * std::sin( at ), true, hex( 0x5ea873 ), hex( 0x4a8f66 ), k.ink ); } );
            for ( const float at : { 330.0f, 720.0f, 1150.0f } ) repeat( c, 120, at, [&]( Canvas& p, float x ) { divi( p, x, base - 6, 0.95f, true ); } );
        } else if ( theme == Theme::Sky ) {
            for ( const float at : { 80.0f, 400.0f, 700.0f, 1040.0f, 1330.0f } )
                repeat( c, 300, at, [&]( Canvas& p, float x ) { p.fill( { oval( x, base + 90, 190, 74 ), oval( x - 80, base + 60, 80, 56 ), oval( x + 50, base + 40, 90, 66 ), poly( { { x - 190, base + 90 }, { x + 190, base + 90 }, { x + 190, 440 }, { x - 190, 440 } } ) }, hex( 0xffffff, 205 ), hex( 0xd9ebfc, 190 ) ); } );
        } else if ( theme == Theme::Night ) {
            for ( const float at : { 60.0f, 520.0f, 1000.0f } )
                repeat( c, 260, at, [&]( Canvas& p, float x ) { p.fill( { oval( x, base + 60, 250, 76 ), poly( { { x - 250, base + 60 }, { x + 250, base + 60 }, { x + 250, 440 }, { x - 250, 440 } } ) }, hex( 0x2d3a72 ), hex( 0x1a2250 ) ); } );
            for ( const float at : { 200.0f, 690.0f, 1240.0f } ) repeat( c, 120, at, [&]( Canvas& p, float x ) { palm( p, x, base - 2, 0.8f, true ); } );
        } else if ( theme == Theme::Coast ) {
            for ( const float at : { 60.0f, 520.0f, 1000.0f } )
                repeat( c, 260, at, [&]( Canvas& p, float x ) {
                    p.fill( { poly( { { x - 240, 440 }, { x - 190, 170 }, { x - 110, 140 }, { x - 20, 150 }, { x + 60, 120 }, { x + 150, 150 }, { x + 230, 440 } }, 8 ) }, hex( 0x7d4f74 ), hex( 0x573a63 ) );
                } );
            repeat( c, 60, 330, [&]( Canvas& p, float x ) { p.fill( { poly( { { x - 130, 440 }, { x - 60, 176 }, { x, 156 }, { x + 70, 180 }, { x + 140, 440 } }, 6 ) }, hex( 0x6b4570 ), hex( 0x54395f ) ); lighthouse( p, x, 160, 0.55f, true ); } );
        } else {
            Dice dice{ 21 };
            for ( int i = 0; i < 12; ++i ) {
                const float at = 120 * float( i ) + dice.roll( -30, 30 ), high = dice.roll( 50, 170 ), wide = dice.roll( 26, 60 );
                repeat( c, 80, at, [&]( Canvas& p, float x ) { p.fill( { poly( { { x - wide * 1.6f, 440 }, { x - 7, 250 - high }, { x + 7, 250 - high }, { x + wide * 1.6f, 440 } }, 6 ) }, hex( 0x5d4c8c ), hex( 0x3b2f63 ) ); } );
            }
        }
        back.near = c.take();
        back.near_y = int( ( floor - base - 14 ) * s );
    }
}

void paint_cards( Art& art ) {
    const float s = art.scale;

    {
        // Five fat letters: Y U A N A.
        Canvas c( -230, -66, 230, 72, s );
        const auto letters = [&]( float drop, float grow, Color above, Color below ) {
            const auto stroke = [&]( float x, std::initializer_list<Point> points ) {
                std::vector<Point> moved;
                for ( const auto& p : points ) moved.push_back( { x + p.x, p.y + drop } );
                return line( moved, 12, 12 );
            };
            Shapes all;
            const auto add = [&]( const Shapes& more ) { all.insert( all.end(), more.begin(), more.end() ); };
            add( stroke( -172, { { -28, -38 }, { 0, 0 }, { 0, 38 } } ) );
            add( stroke( -172, { { 28, -38 }, { 0, 0 } } ) );
            add( stroke( -86, { { -25, -38 }, { -25, 14 }, { -17, 31 }, { 0, 38 }, { 17, 31 }, { 25, 14 }, { 25, -38 } } ) );
            add( stroke( 0, { { -30, 38 }, { 0, -38 }, { 30, 38 } } ) );
            add( stroke( 0, { { -17, 17 }, { 17, 17 } } ) );
            add( stroke( 86, { { -25, 38 }, { -25, -38 }, { 25, 38 }, { 25, -38 } } ) );
            add( stroke( 172, { { -30, 38 }, { 0, -38 }, { 30, 38 } } ) );
            add( stroke( 172, { { -17, 17 }, { 17, 17 } } ) );
            c.fill( all, above, below, grow );
            return all;
        };
        letters( 6, 7, hex( 0x1f4a3a ), hex( 0x1f4a3a ) );
        letters( 0, 7, hex( 0x24503a ), hex( 0x24503a ) );
        letters( 0, 3.4f, hex( 0xfffbe6 ), hex( 0xfff0c0 ) );
        const Shapes all = letters( 0, 0, hex( 0xffd34a ), hex( 0xff6f3c ) );
        for ( const float x : { -200.0f, -112.0f, 60.0f } ) c.fill( { oval( x, -40, 5, 3.4f, -30 ) }, hex( 0xffffff, 190 ), 0, &all );
        art.logo = c.take();
    }

    // A small picture for each kind of land. The name of the level comes below it.
    constexpr float w = CARD_W, h = CARD_H;
    const Shapes shape{ poly( { { 12, 12 }, { w - 12, 12 }, { w - 12, h - 12 }, { 12, h - 12 } }, 10 ) };
    for ( int n = 0; n < THEMES; ++n ) {
        const Theme theme = Theme( n );
        const Look k = look( theme );
        Canvas c( -4, -4, w + 4, h + 4, s );
        c.fill( shape, k.ink, 2.4f );
        c.fill( shape, k.sky[0], k.sky[theme == Theme::Coast ? 1 : 2] );
        const float base = 60;
        c.fill( { oval( w / 2, base + 50, w * 0.72f, 54 ) }, k.top, k.soil, 0, &shape );
        if ( theme == Theme::Beach ) palm( c, w * 0.32f, base, 0.42f, false );
        if ( theme == Theme::Cunucu ) cactus( c, w * 0.26f, base, 0.52f, false, hex( 0x7fcf6a ), hex( 0x2f8f58 ), hex( 0x1f4a35 ) );
        if ( theme == Theme::Cave ) {
            Shapes stones;
            for ( int i = 0; i < 3; ++i ) {
                const float x = w * 0.27f + 14.0f * float( i - 1 ), high = i == 1 ? 44.0f : 28.0f;
                stones.push_back( poly( { { x - 7, base + 6 }, { x - 6, base - high + 9 }, { x, base - high }, { x + 6, base - high + 9 }, { x + 7, base + 6 } }, 1 ) );
            }
            c.fill( stones, hex( 0x3a2470 ), 1.6f );
            c.fill( stones, hex( 0xe6baff ), hex( 0x8f5ce0 ) );
        }
        if ( theme == Theme::Coast ) divi( c, w * 0.44f, base, 0.52f, false );
        if ( theme == Theme::Night ) lighthouse( c, w * 0.26f, base + 2, 0.24f, false );
        const Shapes foot{ poly( { { -9, h - 40 }, { w + 9, h - 40 }, { w + 9, h + 9 }, { -9, h + 9 } } ) };
        c.fill( foot, hex( 0x15303c, 225 ), 0, &shape );
        art.card[n] = c.take();
    }
    Canvas c( -10, -10, w + 10, h + 10, s );
    c.fill( shape, hex( 0xffd34a ), hex( 0xff9d3c ), 7 );
    art.card_frame = c.take();
}

} // namespace yuana
