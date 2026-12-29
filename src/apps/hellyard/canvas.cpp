//
//  PocketOS Labs - HELLYARD - everything FENIX reads its colours from
//

// Includes
#include "canvas.h"
#include "arena.h"
#include <array>
#include <cstring>

namespace hellyard {

float cloud( float x, float y, int seed ) {
    const float fx = std::floor( x ), fy = std::floor( y );
    const int ix = int( fx ), iy = int( fy );
    const float tx = ease( x - fx ), ty = ease( y - fy );
    return mix( mix( chance( ix, iy, seed ), chance( ix + 1, iy, seed ), tx ), mix( chance( ix, iy + 1, seed ), chance( ix + 1, iy + 1, seed ), tx ), ty );
}

float clouds( float x, float y, int seed, int layers ) {
    float sum = 0, size = .5f, all = 0;
    for ( int i = 0; i < layers; ++i ) sum += cloud( x, y, seed + i ) * size, all += size, size *= .5f, x = x * 2.03f + 17, y = y * 2.03f + 31;
    return sum / all;
}

V3 Air::sky_light( V3 way ) const {
    const float up = hold( way.y );
    V3 c = mix( sky[0], sky[1], ease( up * 3.6f ) );
    c = mix( c, sky[2], ease( up * 2.2f - .25f ) );
    c = mix( c, sky[3], ease( up * 1.5f - .45f ) );
    const V3 flat = unit( { to_sun.x, 0, to_sun.z } ), at = unit( { way.x, 0, way.z } );
    const float toward = hold( dot( flat, at ) * .5f + .5f );
    c = c * mix( .62f, 1.1f, toward );
    c += glow * ( std::pow( toward, 7.f ) * std::pow( 1 - up, 3.5f ) );
    return c;
}

const Air& air_of( int field ) {
    static const std::array<Air, FIELDS> all = [] {
        std::array<Air, FIELDS> list;
        const auto both = []( Air& a, V3 at, V3 one, V3 other ) { a.lamps.push_back( { at, one } ), a.lamps.push_back( { { -at.x, at.y, -at.z }, other } ); };
        const V3 sodium{ 7, 3.6f, 1.1f }, cyan{ 1.2f, 4.6f, 5.6f }, red{ 6, .9f, .5f }, white{ 6, 6.4f, 7 }, pink{ 6.5f, 1.1f, 4.4f }, warm{ 7, 4.3f, 1.8f }, green{ 1.2f, 5.6f, 2.2f };
        {   // An evening that burns.
            Air& a = list[Refinery];
            a.to_sun = unit( { -.72f, .46f, .56f } ), a.sun = { 2.5f, 1.42f, .72f };
            a.sky[0] = hex( 0xf08a5c ), a.sky[1] = hex( 0xa0446a ), a.sky[2] = hex( 0x46306e ), a.sky[3] = hex( 0x221c4c ), a.glow = { 1.1f, .55f, .16f };
            both( a, { -2.6f, 2.45f, -2.6f }, sodium, sodium );
            both( a, { 2.6f, 2.45f, -2.6f }, sodium, sodium );
            both( a, { -21.6f, 3.9f, -12 }, sodium * 2, sodium * 2 );
            both( a, { 12, 3.9f, -21.6f }, sodium * 2, sodium * 2 );
            both( a, { 13.4f, 2.1f, .25f }, cyan, cyan );
            both( a, { -12.4f, 3.7f, -9.5f }, red * 1.3f, red * 1.3f );
            both( a, { -6.4f, 2.1f, -15.5f }, cyan * 1.2f, cyan * 1.2f );
            both( a, { 7.75f, 3.6f, -6.3f }, red, red );
        }
        {   // The hottest hour.
            Air& a = list[GoldMill];
            a.to_sun = unit( { .62f, .52f, .58f } ), a.sun = { 3, 2.25f, 1.4f };
            a.sky[0] = hex( 0xf0cf9c ), a.sky[1] = hex( 0x8fb4c4 ), a.sky[2] = hex( 0x3d7fae ), a.sky[3] = hex( 0x1f5488 ), a.glow = { .8f, .55f, .22f };
            both( a, { -1, 2.2f, -1.6f }, sodium * .8f, sodium * .8f );
            both( a, { -14.35f, 2.2f, -8.5f }, sodium * .7f, sodium * .7f );
            both( a, { 7.15f, 2.3f, -13.5f }, sodium * .7f, sodium * .7f );
        }
        {   // Night, with the big lights of the dock on.
            Air& a = list[DryDock];
            a.to_sun = unit( { -.5f, .62f, -.6f } ), a.sun = { .52f, .68f, 1 };
            a.sky[0] = hex( 0x37587a ), a.sky[1] = hex( 0x1c3656 ), a.sky[2] = hex( 0x101f3e ), a.sky[3] = hex( 0x081028 ), a.glow = { .2f, .3f, .4f };
            for ( const float x : { -10.f, 10.f } ) both( a, { x, 7.4f, -7.6f }, white * 4.5f, white * 4.5f );
            both( a, { -21.6f, 4.2f, -15 }, sodium * 3, sodium * 3 );
            both( a, { -21.6f, 4.2f, 15 }, sodium * 3, sodium * 3 );
            both( a, { 14, 4.2f, -21.6f }, sodium * 3, sodium * 3 );
            both( a, { -1.5f, 1.8f, -6.6f }, warm * 1.2f, warm * 1.2f );
            both( a, { 0, 6.1f, -2.4f }, warm * 1.4f, warm * 1.4f );
            both( a, { -7.3f, 3.6f, -4.5f }, red * 1.4f, red * 1.4f );
            both( a, { 9.6f, 2.2f, -13 }, cyan * 1.6f, cyan * 1.6f );
            both( a, { -1.2f, 2.3f, -14.1f }, white * 1.6f, white * 1.6f );
        }
        {   // The first light of the day, and neon that nobody turned off.
            Air& a = list[DeadHotel];
            a.to_sun = unit( { -.78f, .30f, -.55f } ), a.sun = { 2.5f, 1.45f, 1 };
            a.sky[0] = hex( 0xffb48c ), a.sky[1] = hex( 0xd4869e ), a.sky[2] = hex( 0x7478b0 ), a.sky[3] = hex( 0x3c5088 ), a.glow = { .9f, .5f, .3f };
            both( a, { -1.35f, 2.8f, 0 }, pink * 2, pink * 2 );
            both( a, { 0, 2.8f, -1.35f }, cyan * 1.8f, cyan * 1.8f );
            both( a, { -16, 2.45f, -4.5f }, sodium, sodium );
            both( a, { -16, 5.5f, -8 }, sodium, sodium );
            both( a, { 6.7f, 1.9f, -9.5f }, cyan * 1.5f, cyan * 1.5f );
            both( a, { -21.6f, 3.6f, -13 }, pink * 1.5f, pink * 1.5f );
            both( a, { 9.5f, 3.6f, -21.6f }, sodium * 1.5f, sodium * 1.5f );
            both( a, { -1.5f, 2.9f, -13.4f }, pink * 1.2f, pink * 1.2f );
        }
        {   // Night. Every bar is open.
            Air& a = list[OldTown];
            a.to_sun = unit( { .55f, .66f, -.5f } ), a.sun = { .5f, .58f, .95f };
            a.sky[0] = hex( 0x7a4274 ), a.sky[1] = hex( 0x3e2d62 ), a.sky[2] = hex( 0x1c2048 ), a.sky[3] = hex( 0x0b1130 ), a.glow = { .4f, .2f, .35f };
            both( a, { -2.8f, 2.4f, -2.8f }, warm * 1.4f, warm * 1.4f );
            both( a, { 2.8f, 2.4f, -2.8f }, warm * 1.4f, warm * 1.4f );
            both( a, { 0, 5.4f, -2.6f }, warm * 1.4f, warm * 1.4f );
            both( a, { -8.2f, 3.2f, -8.6f }, pink * 2.2f, pink * 2.2f );
            both( a, { -12.6f, 3, -3.2f }, cyan * 2, cyan * 2 );
            both( a, { 7.2f, 3.4f, -8.8f }, green * 1.8f, green * 1.8f );
            both( a, { 12.2f, 3, -12 }, warm * 2, warm * 2 );
            both( a, { -21.6f, 3.4f, -7 }, warm * 2.6f, warm * 2.6f );
            both( a, { -21.6f, 3.4f, 7.5f }, pink * 2.4f, pink * 2.4f );
            both( a, { -14, 3.4f, -21.6f }, cyan * 2.4f, cyan * 2.4f );
            both( a, { 8, 3.4f, -21.6f }, warm * 2.6f, warm * 2.6f );
            both( a, { 11.6f, 1.9f, -3.2f }, cyan * 1.6f, cyan * 1.6f );
        }
        return list;
    }();
    return all[size_t( field > 0 && field < FIELDS ? field : 0 )];
}


// -- What light reaches a place. Boxes only, sorted in squares of two metres.

struct Canvas::Rays {
    static constexpr int SIDE = 24;
    static constexpr float CELL = 2;
    float top = 5.25f; // Above this there is only sky.
    struct Box { V3 low, high; Look look; };
    std::vector<Box> boxes;
    std::array<std::vector<uint16_t>, SIDE * SIDE> cells;

    explicit Rays( const Arena& arena ) {
        for ( int i = 0; i < arena.solid_count; ++i ) {
            const Solid& s = arena.solids[i];
            if ( s.look == Look::Floor ) continue;
            const Box box{ metres( s.low ), metres( s.high ), s.look };
            const auto cell = []( float v ) { return std::clamp( int( ( v + SIDE ) / CELL ), 0, SIDE - 1 ); };
            for ( int x = cell( box.low.x ); x <= cell( box.high.x - .001f ); ++x )
                for ( int z = cell( box.low.z ); z <= cell( box.high.z - .001f ); ++z ) cells[size_t( z * SIDE + x )].push_back( uint16_t( boxes.size() ) );
            boxes.push_back( box ), top = std::max( top, box.high.y + .05f );
        }
    }

    bool inside( V3 p ) const {
        for ( const Box& b : boxes )
            if ( p.x > b.low.x && p.x < b.high.x && p.y > b.low.y && p.y < b.high.y && p.z > b.low.z && p.z < b.high.z ) return true;
        return false;
    }

    // The first box within `far` metres, or null. The floor is not a box.
    const Box* hit( V3 from, V3 way, float far, float* where = nullptr ) const {
        if ( way.y > 0 ) far = std::min( far, ( top - from.y ) / way.y );
        const float bx = 1 / ( std::fabs( way.x ) > 1e-6f ? way.x : 1e-6f ), by = 1 / ( std::fabs( way.y ) > 1e-6f ? way.y : 1e-6f ), bz = 1 / ( std::fabs( way.z ) > 1e-6f ? way.z : 1e-6f );
        int x = int( ( from.x + SIDE ) / CELL ), z = int( ( from.z + SIDE ) / CELL );
        const int sx = way.x > 0 ? 1 : -1, sz = way.z > 0 ? 1 : -1;
        float next_x = ( float( x + ( sx > 0 ) ) * CELL - SIDE - from.x ) * bx, next_z = ( float( z + ( sz > 0 ) ) * CELL - SIDE - from.z ) * bz;
        const float step_x = std::fabs( CELL * bx ), step_z = std::fabs( CELL * bz );
        const Box* found = nullptr;
        float first = far;
        for ( float t = 0; t < first; ) {
            if ( x < 0 || z < 0 || x >= SIDE || z >= SIDE ) break;
            for ( const uint16_t i : cells[size_t( z * SIDE + x )] ) {
                const Box& b = boxes[i];
                float x0 = ( b.low.x - from.x ) * bx, x1 = ( b.high.x - from.x ) * bx, y0 = ( b.low.y - from.y ) * by, y1 = ( b.high.y - from.y ) * by, z0 = ( b.low.z - from.z ) * bz, z1 = ( b.high.z - from.z ) * bz;
                if ( x0 > x1 ) std::swap( x0, x1 );
                if ( y0 > y1 ) std::swap( y0, y1 );
                if ( z0 > z1 ) std::swap( z0, z1 );
                const float enter = std::max( std::max( x0, y0 ), std::max( z0, 0.f ) ), leave = std::min( x1, std::min( y1, z1 ) );
                if ( enter < leave && enter < first ) first = enter, found = &b;
            }
            if ( next_x < next_z ) t = next_x, next_x += step_x, x += sx;
            else t = next_z, next_z += step_z, z += sz;
        }
        if ( where ) *where = first;
        return found;
    }
};

namespace {

V3 plain( Look look ) {
    switch ( look ) {
    case Look::Red: return hex( 0xb4392a );
    case Look::Blue: return hex( 0x2c6ea8 );
    case Look::Yellow: return hex( 0xcf972a );
    case Look::Green: return hex( 0x47824a );
    case Look::Crate: return hex( 0x9a6c3a );
    case Look::Block: return hex( 0x9c9694 );
    case Look::Machine: return hex( 0x58657a );
    case Look::Pillar: return hex( 0x6a6670 );
    case Look::Deck: case Look::Stair: return hex( 0x77757e );
    case Look::Rail: return hex( 0xd8a52c );
    case Look::Wall: return hex( 0x7c6a66 );
    case Look::Stone: return hex( 0xb09a74 );
    case Look::Brick: return hex( 0xa05a3c );
    case Look::Hull: return hex( 0x34465e );
    case Look::Keel: return hex( 0x8a2e24 );
    case Look::Cabin: return hex( 0xc8c4b6 );
    case Look::Plaster: return hex( 0xc2a298 );
    case Look::Tile: return hex( 0x5aa8ac );
    case Look::Sign: return hex( 0x5a2a4e );
    case Look::RedHouse: return hex( 0xb8483c );
    case Look::BlueHouse: return hex( 0x3a6ca8 );
    case Look::YellowHouse: return hex( 0xd8a640 );
    case Look::GreenHouse: return hex( 0x458a5e );
    default: return hex( 0x6e6668 );
    }
}

// What a texel is made of. The tilts bend it a little out of the wall, for ribs and rivets.
struct Stuff { V3 paint; float tilt_u = 0, tilt_v = 0, shine = 0; V3 glow{}; };

// 5 by 7 letters, as rows of bits.
const char* letter( char c ) {
    switch ( c ) {
    case 'A': return "01110100011000111111100011000110001";
    case 'B': return "11110100011000111110100011000111110";
    case 'C': return "01110100011000010000100001000101110";
    case 'D': return "11110100011000110001100011000111110";
    case 'E': return "11111100001000011110100001000011111";
    case 'F': return "11111100001000011110100001000010000";
    case 'G': return "01110100011000010111100011000101110";
    case 'H': return "10001100011000111111100011000110001";
    case 'I': return "01110001000010000100001000010001110";
    case 'J': return "00111000100001000010000101001001100";
    case 'K': return "10001100101010011000101001001010001";
    case 'L': return "10000100001000010000100001000011111";
    case 'M': return "10001110111010110101100011000110001";
    case 'N': return "10001110011010110011100011000110001";
    case 'O': return "01110100011000110001100011000101110";
    case 'P': return "11110100011000111110100001000010000";
    case 'R': return "11110100011000111110101001001010001";
    case 'S': return "01111100001000001110000010000111110";
    case 'T': return "11111001000010000100001000010000100";
    case 'U': return "10001100011000110001100011000101110";
    case 'V': return "10001100011000110001100010101000100";
    case 'W': return "10001100011000110101101011101110001";
    case 'X': return "10001100010101000100010101000110001";
    case 'Y': return "10001100010101000100001000010000100";
    case 'Z': return "11111000010001000100010001000011111";
    case '0': return "01110100011001110101110011000101110";
    case '1': return "00100011000010000100001000010001110";
    case '2': return "01110100010000100010001000100011111";
    case '7': return "11111000010001000100010000100001000";
    case '-': return "00000000000000011111000000000000000";
    default: return nullptr;
    }
}
// Whether (x, y) lies on the text; y goes up, a letter is `tall` high.
bool written( const char* text, float x, float y, float tall ) {
    const float dot = tall / 7;
    if ( x < 0 || y < 0 || y >= tall ) return false;
    const int column = int( x / dot ), row = 6 - int( y / dot ), number = column / 6;
    if ( number >= int( std::strlen( text ) ) || column % 6 == 5 ) return false;
    const char* bits = letter( text[number] );
    return bits && bits[row * 5 + column % 6] == '1';
}
float width_of( const char* text, float tall ) { return ( float( std::strlen( text ) ) * 6 - 1 ) * tall / 7; }

float stripe( float at, float every, float wide ) { // 1 inside a stripe.
    const float r = at - std::floor( at / every ) * every;
    return r < wide ? 1.f : 0.f;
}

V3 rusted( V3 paint, float u, float v, int seed, float much ) {
    const float spot = clouds( u * 1.3f, v * 1.3f, seed, 4 ), fine = clouds( u * 9, v * 9, seed + 40, 2 );
    const float rust = ease( ( spot + much - .74f ) * 7 + ( fine - .5f ) );
    return mix( paint, mix( hex( 0x6a3418 ), hex( 0x9c5626 ), fine ), rust * .85f );
}

// Stones or tiles in rows, each row moved half of one. The joints lie deeper.
void rows( Stuff& s, float u, float v, float wide, float tall, float joint, V3 between, int seed, float vary ) {
    const float row = v / tall;
    const int iv = int( std::floor( row ) );
    const float along = u / wide + ( iv & 1 ? .5f : 0.f );
    const int iu = int( std::floor( along ) );
    const float du = ( along - float( iu ) ) * wide, dv = ( row - float( iv ) ) * tall;
    s.paint = s.paint * ( 1 - vary + 2 * vary * chance( iu, iv, seed ) );
    if ( du < joint || dv < joint ) s.paint = between;
    else if ( du < joint * 2 ) s.tilt_u = -.5f;
    else if ( dv < joint * 2 ) s.tilt_v = -.5f;
}

// The other fields, when there is no picture of them: plainer than the refinery, but every field looks like itself.
Stuff other_stuff( const Solid& solid, int field, int number, int side, V3 at, float u, float v, float w, float h ) {
    Stuff s;
    const int seed = number * 31 + side * 7;
    const float dirt = clouds( u * .7f + float( number ), v * .7f, 11, 4 ), grain = chance( int( std::floor( ( u + 50 ) * 22 ) ), int( std::floor( ( v + 50 ) * 22 ) ), seed );
    s.paint = plain( solid.look );
    const bool flat = side == 2 || side == 3;
    if ( solid.look == Look::Floor ) {
        static constexpr uint32_t GROUND[FIELDS]{ 0x7a7070, 0xc09a68, 0x6c7074, 0xa88c7c, 0x6a6470 };
        s.paint = hex( GROUND[field] );
        if ( field == DeadHotel ) rows( s, at.x + 50, at.z + 50, 1, 1, .035f, hex( 0x5a4a44 ), 5, .12f );
        if ( field == OldTown ) rows( s, at.x + 50, at.z + 50, .34f, .2f, .035f, hex( 0x2c2830 ), 5, .2f );
        if ( field == DryDock && ( std::fabs( std::remainder( at.x, 4.f ) ) < .03f || std::fabs( std::remainder( at.z, 4.f ) ) < .03f ) ) s.paint = s.paint * .5f;
        s.paint = s.paint * ( .7f + .5f * clouds( at.x * .4f, at.z * .4f, 3, 5 ) );
        return s;
    }
    if ( solid.look == Look::Wall ) s.paint = hex( field == GoldMill ? 0xa89068 : field == DryDock ? 0x747a80 : field == DeadHotel ? 0xc0a094 : at.x + at.z < 0 ? 0xb8584a : 0x4a7a9c );
    const bool stone = solid.look == Look::Stone || ( field == GoldMill && ( solid.look == Look::Wall || solid.look == Look::Stair || solid.look == Look::Block ) );
    const bool house = solid.look >= Look::RedHouse || solid.look == Look::Plaster || solid.look == Look::Cabin || ( solid.look == Look::Wall && field >= DeadHotel );
    if ( stone ) rows( s, u + 50, v + 50, .62f, .34f, .035f, hex( 0x5c4c38 ), seed, .16f );
    else if ( solid.look == Look::Brick ) rows( s, u + 50, v + 50, .42f, .17f, .03f, hex( 0x4a3a34 ), seed, .18f );
    else if ( solid.look == Look::Tile ) rows( s, u + 50, v + 50, .3f, .3f, .03f, hex( 0x35585c ), seed, .1f );
    else if ( solid.look == Look::Hull || solid.look == Look::Keel ) rows( s, u + 50, v + 50, 2, 1.1f, .03f, s.paint * .5f, seed, .06f ), s.shine = .3f;
    else if ( solid.look == Look::Sign ) s.paint = stripe( v, .5f, .06f ) > 0 ? hex( 0xff5ac0 ) : s.paint, s.glow = stripe( v, .5f, .06f ) > 0 ? V3{ 1, .2f, .7f } : V3{};
    else if ( house && !flat && h > 1.8f && w > 1.5f ) {
        // A window in every part of the wall, and a white edge.
        const float each = w / float( std::max( 1, int( w / 1.6f ) ) ), du = u - std::floor( u / each ) * each - each / 2, dv = v - std::floor( v / 2.7f ) * 2.7f - 1.55f;
        const bool lit = field != DeadHotel && chance( int( u / each ), int( v / 2.7f ), seed ) > .55f;
        if ( std::fabs( du ) < .42f && std::fabs( dv ) < .62f && v < h - .4f ) {
            s.paint = std::fabs( du ) > .34f || std::fabs( dv ) > .54f || std::fabs( du ) < .03f ? hex( 0xe8e0d0 ) : lit ? hex( 0xffc870 ) : hex( 0x1c2430 );
            if ( lit && std::fabs( du ) < .34f && std::fabs( dv ) < .54f ) s.glow = { .9f, .55f, .2f };
        }
        if ( v > h - .18f || u < .1f || u > w - .1f ) s.paint = hex( 0xe0d8c8 );
    }
    s.paint = s.paint * ( .72f + .4f * dirt ) * ( .94f + .1f * grain );
    if ( !house && !stone && solid.look != Look::Sign ) s.paint = rusted( s.paint, u, v, seed, solid.look == Look::Tile ? 0 : .1f );
    return s;
}

// side: 0 and 1 look along x, 2 and 3 up and down, 4 and 5 along z.
Stuff stuff( const Solid& solid, int number, int side, V3 at, float u, float v, float w, float h ) {
    Stuff s;
    const int seed = number * 31 + side * 7;
    const float dirt = clouds( u * .7f + float( number ), v * .7f, 11, 4 ), grain = chance( int( std::floor( ( u + 50 ) * 22 ) ), int( std::floor( ( v + 50 ) * 22 ) ), seed );
    s.paint = plain( solid.look );
    switch ( solid.look ) {
    case Look::Floor: {
        // Concrete slabs with cracks, oil and painted lines.
        const float x = at.x, z = at.z, wide = clouds( x * .22f, z * .22f, 3, 4 );
        s.paint = mix( hex( 0x5d5456 ), hex( 0x8a7f7c ), wide ) * ( .86f + grain * .1f + .16f * clouds( x * 4, z * 4, 5, 3 ) );
        const float gx = std::fabs( std::remainder( x, 4.f ) ), gz = std::fabs( std::remainder( z, 4.f ) );
        if ( std::min( gx, gz ) < .035f ) s.paint = s.paint * .45f;
        const float crack = std::fabs( clouds( x * .5f, z * .5f, 21, 5 ) - .5f );
        if ( crack < .006f ) s.paint = s.paint * .5f;
        const float oil = clouds( x * .33f + 9, z * .33f, 61, 4 );
        s.paint = mix( s.paint, hex( 0x2a2228 ), ease( ( oil - .62f ) * 9 ) * .8f );
        s.shine = ease( ( oil - .62f ) * 9 );
        const float worn = ease( ( clouds( x * 2, z * 2, 77, 4 ) - .36f ) * 6 );
        const V3 yellow = hex( 0xe0a624 ), white = hex( 0xd8d0c6 );
        // A yellow line around the deck, stripes before the stairs, lanes to the corners.
        const float edge = std::max( std::fabs( x ), std::fabs( z ) );
        if ( std::fabs( edge - 5.6f ) < .09f && std::fabs( x ) > 1.9f ) s.paint = mix( s.paint, yellow, worn );
        if ( std::fabs( x ) < 1.7f && std::fabs( z ) > 10.1f && std::fabs( z ) < 11 && stripe( x + std::fabs( z ), .7f, .35f ) > 0 ) s.paint = mix( s.paint, yellow, worn );
        const float lane = std::fabs( std::fabs( x ) - std::fabs( z ) );
        if ( x * z > 0 && lane < .1f && std::fabs( x ) > 7 && std::fabs( x ) < 18 && stripe( x + 50, 1.6f, .9f ) > 0 ) s.paint = mix( s.paint, white, worn * .8f );
        // The letters of both sides in the sand-coloured corners.
        for ( const float way : { -1.f, 1.f } ) {
            const char* name = way < 0 ? "WRECKER" : "HANGMAN";
            const float tall = 1.5f, tx = -way * x, tz = z * way, left = -16.5f - width_of( name, tall ) / 2;
            if ( tz > 13.3f && tz < 14.8f && written( name, tx - left, 14.8f - tz, tall ) ) s.paint = mix( s.paint, white, worn * .85f );
        }
        break;
    }
    case Look::Wall: {
        if ( side == 2 || side == 3 ) break;
        // A concrete foot, ribbed steel above it, the colours of the two heroes on top.
        if ( v < 1.1f ) {
            s.paint = mix( hex( 0x6d6263 ), hex( 0x968a86 ), clouds( u * .6f, v * 1.4f, seed, 4 ) ) * ( .85f + .2f * grain );
            if ( v > .86f && v < 1.06f ) s.paint = mix( s.paint, stripe( u + v, .5f, .25f ) > 0 ? hex( 0xdba327 ) : hex( 0x241c20 ), .85f );
            if ( v > 1.06f ) s.tilt_v = .5f;
        } else {
            const float rib = std::sin( u * 6.2831853f / .36f );
            s.tilt_u = rib * .55f;
            const bool wrecker = at.x + at.z < 0;
            s.paint = wrecker ? hex( 0x3d6c98 ) : hex( 0xa85a34 );
            s.paint = s.paint * ( .8f + .3f * dirt );
            if ( v > 4.35f && v < 4.95f ) s.paint = wrecker ? hex( 0xd9b63a ) : hex( 0xd8d2ca );
            s.paint = rusted( s.paint, u, v * .5f, 300 + side, .12f + .22f * hold( 1 - ( v - 1.1f ) / 1.4f ) );
            // Rust that ran down from the top.
            const float run = clouds( u * 3, v * .16f, 91 + side, 3 );
            s.paint = mix( s.paint, hex( 0x54301e ), ease( ( run - .6f ) * 6 ) * .55f );
            s.shine = .25f;
            // Big letters on the long walls.
            const char* text = wrecker ? "NO MERCY" : "OWN RISK";
            const float tall = 1.8f, left = w / 2 - width_of( text, tall ) / 2;
            if ( written( text, u - left, v - 1.9f, tall ) ) s.paint = mix( s.paint, hex( 0xe8ddcc ), .55f + .35f * ease( ( clouds( u * 3, v * 3, 8, 3 ) - .3f ) * 4 ) );
        }
        break;
    }
    case Look::Red: case Look::Blue: case Look::Yellow: case Look::Green: {
        // A shipping container.
        s.paint = s.paint * ( .82f + .32f * dirt ) * ( .95f + .08f * grain );
        s.shine = .35f;
        const bool top = side == 2 || side == 3;
        const float frame = .12f;
        if ( !top ) {
            const bool edge = u < frame || u > w - frame || v < frame || v > h - frame;
            const bool end = w < 3;
            if ( edge ) {
                s.paint = s.paint * .82f;
                if ( u < .03f || v > h - .03f ) s.tilt_v = .4f;
                // Corner castings.
                if ( ( u < .18f || u > w - .18f ) && ( v < .16f || v > h - .16f ) ) s.paint = hex( 0x3a3438 );
            } else if ( end ) {
                // Two doors with bars.
                if ( std::fabs( u - w / 2 ) < .02f ) s.paint = s.paint * .35f;
                for ( const float bar : { .3f, .42f, .58f, .7f } ) {
                    const float off = u - w * bar;
                    if ( std::fabs( off ) < .03f ) s.paint = hex( 0xb8b2b0 ), s.tilt_u = off * 22;
                    if ( std::fabs( off ) < .09f && std::fabs( v - 1.1f ) < .05f ) s.paint = hex( 0x8c8688 );
                }
            } else {
                const float rib = u / .28f - std::floor( u / .28f );
                s.tilt_u = rib < .16f ? -.8f : rib > .46f && rib < .62f ? .8f : 0;
                if ( rib > .62f || rib < .16f ) s.paint = s.paint * .86f;
                static constexpr const char* NAMES[6]{ "HELLYARD", "WRECKER", "CRUDE OIL", "DANGER", "HANGMAN", "EXPLOSIVE" };
                const char* name = NAMES[( number / 2 ) % 6];
                const float tall = .84f, left = w * .5f - width_of( name, tall ) / 2;
                if ( written( name, u - left, v - ( h - 1.5f ), tall ) ) s.paint = mix( s.paint, hex( 0xefe6d8 ), .86f );
            }
            s.paint = rusted( s.paint, u, v, seed, .1f + .25f * hold( 1 - v / .9f ) );
            const float run = clouds( u * 4, v * .3f, seed + 3, 3 );
            s.paint = mix( s.paint, hex( 0x5a3018 ), ease( ( run - .64f ) * 7 ) * .5f );
        } else {
            s.tilt_u = std::sin( u * 22 ) * .3f;
            s.paint = rusted( s.paint * .9f, u, v, seed, .2f );
        }
        break;
    }
    case Look::Deck: {
        if ( side == 3 ) {
            // Tread plate: small ribs, each across the next.
            const float cu = u / .16f, cv = v / .16f;
            const int iu = int( std::floor( cu ) ), iv = int( std::floor( cv ) );
            const float fu = cu - float( iu ) - .5f, fv = cv - float( iv ) - .5f, turn = ( iu + iv ) & 1 ? 1.f : -1.f;
            const float a = ( fu + fv * turn ) * .707f, b = ( fv - fu * turn ) * .707f;
            s.paint = hex( 0x6c6a74 ) * ( .8f + .35f * dirt );
            if ( std::fabs( a ) < .12f && std::fabs( b ) < .42f ) s.paint = s.paint * 1.35f, s.tilt_u = a * 5, s.tilt_v = a * 5 * turn;
            if ( std::fabs( std::remainder( u, 1.5f ) ) < .015f || std::fabs( std::remainder( v, 1.5f ) ) < .015f ) s.paint = s.paint * .4f;
            if ( u < .22f || v < .22f || u > w - .22f || v > h - .22f ) s.paint = mix( s.paint, stripe( u + v, .5f, .25f ) > 0 ? hex( 0xdba327 ) : hex( 0x2a2226 ), .8f );
            s.paint = rusted( s.paint, u, v, seed, .1f );
            s.shine = .5f;
        } else if ( side == 2 ) s.paint = hex( 0x4a464e ) * ( stripe( u, .75f, .12f ) > 0 || stripe( v, 1.5f, .16f ) > 0 ? 1.5f : .9f );
        else s.paint = stripe( u + v, .4f, .2f ) > 0 ? hex( 0xdba327 ) : hex( 0x2a2226 );
        break;
    }
    case Look::Stair:
        s.paint = hex( 0x6c6a74 ) * ( .8f + .35f * dirt );
        if ( side == 3 && ( v < .07f || v > h - .07f ) ) s.paint = hex( 0xdba327 );
        else if ( side == 3 && stripe( v, .09f, .03f ) > 0 ) s.paint = s.paint * .6f;
        if ( side != 3 && v > h - .05f ) s.paint = hex( 0xdba327 );
        s.paint = rusted( s.paint, u, v, seed, .1f );
        s.shine = .4f;
        break;
    case Look::Rail: {
        const float post = std::fabs( std::remainder( u, 1.45f ) );
        s.paint = hex( 0xdaa62c ) * ( .85f + .25f * dirt );
        if ( side != 3 && post > .05f && v > .1f && v < h - .1f ) {
            // Mesh between the posts.
            const bool wire = stripe( u + v, .13f, .035f ) > 0 || stripe( u - v + 20, .13f, .035f ) > 0;
            s.paint = wire ? hex( 0x9a8a68 ) : hex( 0x2c2630 );
        }
        s.shine = .4f;
        break;
    }
    case Look::Crate: {
        // Planks in a frame with a cross.
        const float edge = std::min( std::min( u, w - u ), std::min( v, h - v ) ), cross = std::fabs( u / w - v / h ) * std::min( w, h );
        const bool frame = edge < .13f || ( cross < .08f && side != 3 );
        const float plank = v / .2f - std::floor( v / .2f );
        const float veins = clouds( frame ? u * 2 : u * 1.2f, v * 16, seed, 3 );
        s.paint = mix( hex( 0x7a5028 ), hex( 0xb58348 ), veins ) * ( frame ? 1.12f : .8f );
        if ( !frame && plank < .08f ) s.paint = s.paint * .35f;
        if ( std::fabs( edge - .13f ) < .014f ) s.paint = s.paint * .45f;
        if ( frame && edge < .13f && std::fabs( std::min( u, w - u ) - .065f ) < .022f && std::fabs( std::min( v, h - v ) - .065f ) < .022f ) s.paint = hex( 0x4a4448 );
        break;
    }
    case Look::Block:
        s.paint = mix( hex( 0x7f7775 ), hex( 0xaaa19c ), clouds( u * 1.3f, v * 1.3f, seed, 4 ) ) * ( .88f + .14f * grain );
        if ( side != 3 && v > .42f && v < .78f ) s.paint = mix( s.paint, stripe( u + v, .6f, .3f ) > 0 ? hex( 0xc23a2a ) : hex( 0xddd5cb ), .5f + .4f * ease( ( dirt - .3f ) * 4 ) );
        if ( chance( int( u * 5 ), int( v * 5 ), seed ) > .94f ) s.paint = s.paint * .7f;
        break;
    case Look::Machine: {
        s.paint = hex( 0x556276 ) * ( .84f + .3f * dirt );
        s.shine = .45f;
        if ( side == 2 || side == 3 ) break;
        // Panels with vents, pipes, dials and small lamps.
        const float pu = u / 1.0f, pv = v / 1.05f;
        const int iu = int( pu ), iv = int( pv );
        const float fu = pu - float( iu ), fv = pv - float( iv ), kind = chance( iu, iv, seed );
        if ( fu < .03f || fv < .03f ) s.paint = s.paint * .4f;
        else if ( kind < .34f ) {
            if ( fu > .15f && fu < .85f && fv > .2f && fv < .8f ) {
                const float slat = fv * 12 - std::floor( fv * 12 );
                s.paint = s.paint * ( slat < .5f ? .35f : 1.1f ), s.tilt_v = slat < .5f ? 0 : .6f;
            }
        } else if ( kind < .62f ) {
            const float r = std::sqrt( ( fu - .5f ) * ( fu - .5f ) + ( fv - .55f ) * ( fv - .55f ) );
            if ( r < .24f ) s.paint = hex( 0xe8e0d0 ), s.glow = V3{ .22f, .18f, .1f };
            if ( r > .2f && r < .26f ) s.paint = hex( 0x26222a ), s.glow = {};
            if ( r < .2f && std::fabs( ( fu - .5f ) - ( fv - .55f ) * ( kind * 8 - 3.6f ) ) < .025f && fv > .52f ) s.paint = hex( 0xc02418 );
        } else if ( kind < .84f ) {
            for ( const float pipe : { .25f, .55f, .8f } ) {
                const float off = ( fu - pipe ) / .1f;
                if ( std::fabs( off ) < 1 ) s.paint = ( pipe > .5f ? hex( 0xa8623a ) : hex( 0x8a8c96 ) ) * ( 1.1f - .5f * off * off ), s.tilt_u = off * .9f;
                if ( std::fabs( off ) < 1.25f && std::fabs( fv - .3f ) < .04f ) s.paint = hex( 0x3a3a44 );
            }
        } else {
            for ( int i = 0; i < 4; ++i ) {
                const float du = fu - .2f - .2f * float( i ), dv = fv - .7f;
                if ( du * du + dv * dv < .003f ) {
                    const V3 light = i == int( kind * 40 ) % 4 ? hex( 0xff3a20 ) : hex( 0x40ff70 );
                    s.paint = light, s.glow = light * 1.3f;
                }
            }
            if ( fv > .2f && fv < .5f && fu > .14f && fu < .86f ) s.paint = hex( 0x122028 ), s.glow = V3{ .1f, .9f, .75f } * stripe( fv + .13f * std::sin( fu * 22 ), .11f, .03f ) + V3{ .01f, .06f, .07f };
        }
        if ( std::fabs( v - 2.1f ) < .1f ) s.paint = stripe( u + v, .4f, .2f ) > 0 ? hex( 0xdba327 ) : hex( 0x241c20 ), s.glow = {}, s.tilt_u = s.tilt_v = 0;
        s.paint = rusted( s.paint, u, v, seed, .06f );
        break;
    }
    case Look::Pillar: {
        s.paint = hex( 0x625e6c ) * ( .8f + .35f * dirt );
        if ( u < .1f || u > w - .1f ) s.paint = s.paint * 1.25f;
        else if ( std::fabs( u - w / 2 ) < .16f ) s.paint = s.paint * .7f;
        const float ru = std::fabs( u - .05f ), rv = std::fabs( std::remainder( v, .3f ) );
        if ( ( ru < .025f || std::fabs( u - w + .05f ) < .025f ) && rv < .025f ) s.paint = hex( 0xa8a4b0 );
        if ( v > .5f && v < 1.1f ) s.paint = stripe( u + v, .36f, .18f ) > 0 ? hex( 0xdba327 ) : hex( 0x241c20 );
        s.paint = rusted( s.paint, u, v, seed, .12f );
        s.shine = .4f;
        break;
    }
    default: break;
    }
    return s;
}

V3 developed( V3 light ) { // From light to paper: bright things keep their colour a little.
    const auto one = []( float v ) { return v * ( 1 + v * .16f ) / ( 1 + v * .72f ) * 1.12f; };
    return { one( light.x ), one( light.y ), one( light.z ) };
}

} // namespace


// -- The table of paints.

void Canvas::paints() {
    static constexpr uint32_t COLOURS[PAINTS]{ 0x141218, 0x26232a, 0x34363f, 0x6a7080, 0x9aa2b4, 0xc4ccdc, 0xffc23c, 0xc8963c, 0x7a4220, 0xb06c34, 0x4e6a34, 0x7c9c4c, 0xf07a1c, 0xd0301c, 0x861a14, 0xe8e4dc, 0xd8c49a,
        0x4a4086, 0x7a6cd0, 0xffcf3a, 0x2f7ad0, 0x1c3f78, 0x3f9a48, 0x24502c, 0x9a5f3c, 0xe8b08c, 0xdcb84c, 0x55525c, 0x8e8a94, 0x8a4a24, 0xc0703c, 0x8a8280, 0xb8946a,
        0x5fb8d8, 0x6cf0ff, 0xffa030, 0xff4024, 0x60ff80, 0xffffff, 0xffe27a, 0x4a90ff, 0xff7018, 0xb06078, 0x3a2348 };
    for ( int p = 0; p < PAINTS; ++p ) {
        const V3 paint = hex( COLOURS[p] );
        const bool glows = p >= GlowCyan && p <= Ember, metal = p == Steel || p == SteelLight || p == Chrome || p == Gold || p == Brass || p == Copper;
        for ( int row = 0; row < SHADES; ++row ) {
            const float t = float( row ) / float( SHADE_WHOLE );
            V3 c = t < 1 ? mix( paint * V3{ .10f, .085f, .17f }, paint, std::pow( t, 1.15f ) ) : mix( paint, mix( paint, V3{ 1, .93f, .82f }, metal ? .92f : .72f ), hold( ( t - 1 ) / .72f ) );
            if ( metal && t < 1 ) c = mix( c, V3{ .5f, .24f, .3f } * t, .16f ); // The evening sky in it.
            if ( glows ) c = mix( paint * .75f, mix( paint, { 1, 1, 1 }, .55f ), hold( t / 1.7f ) );
            // Sixteen texels each, so that no rounding reaches the neighbour.
            for ( int i = 0; i < 16; ++i ) sheet_[size_t( row * WIDE + p * 16 + i )] = pack( c );
        }
    }
}


// -- The evening sky, all around.

void Canvas::sky() {
    const V3 sun = air_->to_sun;
    for ( int y = 0; y < SKY_HIGH; ++y ) {
        const float up = mix( SKY_TOP, SKY_LOW, ( float( y ) + .5f ) / SKY_HIGH ), cu = std::cos( up ), su = std::sin( up );
        for ( int x = 0; x < WIDE; ++x ) {
            const float turn = ( float( x ) + .5f ) / WIDE * 6.2831853f;
            const V3 way{ std::sin( turn ) * cu, su, std::cos( turn ) * cu };
            V3 c = air_->sky_light( way );
            // Long clouds, lit from below by the sun. Seen on a flat layer far above.
            const float lay = 1 / ( std::max( su, 0.f ) + .16f ), px = way.x * lay * 1.5f, pz = way.z * lay * 1.5f;
            const float thick = clouds( px * .7f + 3, pz * 1.9f, 501, 6 ), body = ease( ( thick - .47f ) * 5 );
            const float lit = ease( ( thick - clouds( ( px + sun.x * .22f ) * .7f + 3, ( pz + sun.z * .22f ) * 1.9f, 501, 6 ) ) * 5 + .35f );
            const float near = hold( dot( way, sun ) );
            const V3 cloud_light = mix( hex( 0x5c2f5e ), mix( hex( 0xff8a5a ), hex( 0xffd08a ), near * near ), lit );
            c = mix( c, cloud_light, body * ease( su * 7 + .1f ) * .82f );
            c += V3{ 1, .62f, .28f } * ( std::pow( near, 40.f ) * .55f ) + V3{ 1, .8f, .5f } * ( std::pow( near, 400.f ) * .8f );
            if ( near > .99905f ) c = { 1.2f, 1.05f, .8f };
            // The first stars, away from the sun.
            const float star = chance( x, y, 99 );
            if ( star > .9992f && su > .4f ) c += V3{ .5f, .5f, .6f } * ( hold( .5f - near ) * ( 1 - body ) * 1.6f );
            // Smoke of the works low on the horizon.
            c = mix( c, hex( 0x7a3a50 ), ease( .55f - su * 6 ) * .35f );
            sheet_[size_t( SHADES + y ) * WIDE + size_t( x )] = pack( c, chance( x, y, 7 ) );
        }
    }
}


// -- The arena.

void Canvas::piece( const Arena& arena, const Rays& rays, Piece& p, const Solid& solid, int side ) {
    constexpr float EVERY = .25f;
    const float w = size_of( p.right ), h = size_of( p.up );
    const V3 du = p.right * ( 1 / w ), dv = p.up * ( 1 / h ), sun = air_->to_sun;
    const int number = int( &p - pieces_.data() );
    (void)number;

    // The light, on points a quarter of a metre apart.
    const int cw = std::max( 2, int( std::ceil( w / EVERY ) ) + 1 ), ch = std::max( 2, int( std::ceil( h / EVERY ) ) + 1 );
    struct Lit { float sun; V3 rest; };
    std::vector<Lit> lit( size_t( cw * ch ) );
    static const std::vector<V3> ways = [] {
        std::vector<V3> list; // Evenly over half a ball, most of them straight up.
        for ( int i = 0; i < 40; ++i ) {
            const float r = std::sqrt( ( float( i ) + .5f ) / 40 ), a = float( i ) * 2.3999632f;
            list.push_back( { r * std::cos( a ), r * std::sin( a ), std::sqrt( 1 - r * r ) } );
        }
        return list;
    }();
    for ( int y = 0; y < ch; ++y )
        for ( int x = 0; x < cw; ++x ) {
            const float u = hold( float( x ) / float( cw - 1 ) * w, .02f, w - .02f ), v = hold( float( y ) / float( ch - 1 ) * h, .02f, h - .02f );
            V3 at = p.corner + du * u + dv * v + p.normal * .02f;
            Lit& l = lit[size_t( y * cw + x )];
            l = {};
            if ( rays.inside( at ) ) {
                l.sun = -1;
                continue;
            }
            if ( dot( p.normal, sun ) > -.5f )
                for ( int i = 0; i < 4; ++i ) {
                    const V3 way = unit( sun + V3{ i & 1 ? .02f : -.02f, i & 2 ? .015f : -.015f, 0 } );
                    if ( !rays.hit( at + du * ( i & 1 ? .06f : -.06f ) + dv * ( i & 2 ? .06f : -.06f ), way, 60 ) ) l.sun += .25f;
                }
            for ( const V3& one : ways ) {
                const V3 way = du * one.x + dv * one.y + p.normal * one.z;
                float far = 0;
                const Rays::Box* box = rays.hit( at, way, 40, &far );
                const float down = way.y < 0 ? at.y / -way.y : 1e9f;
                V3 light;
                if ( box && far < down ) light = plain( box->look ) * V3{ .42f, .33f, .4f };
                else if ( way.y < 0 ) light = V3{ .24f, .19f, .21f };
                else light = air_->sky_light( way );
                l.rest += light * ( 1.f / float( ways.size() ) );
            }
            for ( const Lamp& lamp : air_->lamps ) {
                const V3 to = lamp.at - at;
                const float far = size_of( to );
                if ( far > 11 || far < .05f ) continue;
                const float slope = dot( to, p.normal ) / far;
                if ( slope <= 0 ) continue;
                float end = 0;
                if ( rays.hit( at, to * ( 1 / far ), far - .35f, &end ) ) continue;
                l.rest += lamp.light * ( slope * ease( 1 - far / 11 ) / ( 1 + far * far * .9f ) );
            }
        }
    // Under something else it is not seen, but its neighbours blend with it.
    for ( int pass = 0; pass < 3; ++pass )
        for ( int y = 0; y < ch; ++y )
            for ( int x = 0; x < cw; ++x ) {
                Lit& l = lit[size_t( y * cw + x )];
                if ( l.sun >= 0 ) continue;
                Lit sum{};
                int count = 0;
                for ( int i = 0; i < 4; ++i ) {
                    const int nx = x + ( i == 0 ) - ( i == 1 ), ny = y + ( i == 2 ) - ( i == 3 );
                    if ( nx < 0 || ny < 0 || nx >= cw || ny >= ch || lit[size_t( ny * cw + nx )].sun < 0 ) continue;
                    sum.sun += lit[size_t( ny * cw + nx )].sun, sum.rest += lit[size_t( ny * cw + nx )].rest, ++count;
                }
                if ( count ) l = { sum.sun / float( count ) * .5f, sum.rest * ( .6f / float( count ) ) };
            }
    for ( Lit& l : lit ) l.sun = std::max( l.sun, 0.f );

    // The place of this piece on the whole side of its solid, for patterns that go on.
    const V3 low = metres( solid.low ), high = metres( solid.high );
    const V3 origin{ du.x + dv.x + p.normal.x < 0 ? high.x : low.x, low.y, du.z + dv.z + p.normal.z < 0 ? high.z : low.z };
    const V3 size = high - low;
    const float whole_w = std::fabs( dot( size, du ) ), whole_h = std::fabs( dot( size, dv ) );
    const float from_u = std::fabs( dot( p.corner - ( du.x + du.y + du.z > 0 ? low : high ), du ) ), from_v = std::fabs( dot( p.corner - ( dv.x + dv.y + dv.z > 0 ? low : high ), dv ) );
    (void)origin;
    const int solid_number = int( scramble( uint32_t( std::abs( solid.low.x + solid.high.x ) / 100 * 911 + std::abs( solid.low.z + solid.high.z ) / 100 * 13 + solid.low.y / 100 ) ) % 97 );

    for ( int y = 0; y < p.high; ++y )
        for ( int x = 0; x < p.wide; ++x ) {
            const float u = ( float( x ) + .5f ) / float( p.wide ) * w, v = h - ( float( y ) + .5f ) / float( p.high ) * h;
            const float gx = hold( u / w * float( cw - 1 ), 0, float( cw ) - 1.001f ), gy = hold( v / h * float( ch - 1 ), 0, float( ch ) - 1.001f );
            const int ix = int( gx ), iy = int( gy );
            const float tx = gx - float( ix ), ty = gy - float( iy );
            const Lit &a = lit[size_t( iy * cw + ix )], &b = lit[size_t( iy * cw + ix + 1 )], &c = lit[size_t( ( iy + 1 ) * cw + ix )], &d = lit[size_t( ( iy + 1 ) * cw + ix + 1 )];
            const float shone = mix( mix( a.sun, b.sun, tx ), mix( c.sun, d.sun, tx ), ty );
            const V3 rest = mix( mix( a.rest, b.rest, tx ), mix( c.rest, d.rest, tx ), ty );
            const V3 at = p.corner + du * u + dv * v;
            const bool other = arena.field && ( solid.look >= Look::Stone || solid.look == Look::Floor || solid.look == Look::Wall || ( arena.field == GoldMill && ( solid.look == Look::Stair || solid.look == Look::Block ) ) );
            const Stuff s = other ? other_stuff( solid, arena.field, solid_number, side, at, from_u + u, from_v + v, whole_w, whole_h ) : stuff( solid, solid_number, side, at, from_u + u, from_v + v, whole_w, whole_h );
            const V3 n = unit( p.normal + du * s.tilt_u + dv * s.tilt_v );
            const float slope = hold( dot( n, sun ) ), s4 = slope * slope * slope * slope;
            V3 light = air_->sun * ( ease( shone * 1.3f - .15f ) * ( slope + s.shine * .25f * s4 * s4 * s4 ) );
            light += rest * ( 1.15f + s.tilt_v * .35f + ( s.tilt_u * dot( du, sun ) ) * .35f );
            V3 colour = s.paint * light + s.glow;
            colour = developed( colour * 1.18f );
            sheet_[size_t( p.top + y ) * WIDE + size_t( p.left + x )] = pack( colour, .5f + ( chance( x, y, p.top ) - .5f ) * .8f );
        }
}

Canvas::Canvas() = default;
Canvas::~Canvas() = default;
Canvas::Canvas( Canvas&& ) = default;
Canvas& Canvas::operator=( Canvas&& ) = default;

void Canvas::make( const Arena& arena, bool with_sky ) {
    while ( more( arena, with_sky ) < 100 ) {}
}

int Canvas::more( const Arena& arena, bool with_sky ) {
    if ( made() ) return 100;
    if ( !rays_ ) {
        begin( arena );
        return 0;
    }
    if ( painted_ < pieces_.size() ) {
        const Order& o = orders_[painted_];
        piece( arena, *rays_, pieces_[painted_], arena.solids[o.solid], o.side );
        ++painted_;
        return int( painted_ * 98 / pieces_.size() );
    }
    if ( with_sky ) sky();
    fill_air( *rays_ );
    first_ = sheet_;
    rays_.reset();
    return 100;
}

uint16_t* Canvas::take( const Arena& arena, int high, uint32_t layout ) {
    if ( made() || painted_ ) return nullptr;
    if ( !rays_ ) begin( arena );
    if ( high != this->high() || layout != this->layout() ) return nullptr; // Of another arena.
    painted_ = pieces_.size();
    // The paints stay as they are: the upper rows may not lose any colour.
    return sheet_.data() + size_t( SHADES ) * WIDE;
}

uint16_t* Canvas::take_sky( int wide, int high ) {
    if ( wide < 64 || wide > 8192 || high < 16 || high > 4096 ) return nullptr;
    dome_.wide = wide, dome_.high = high;
    dome_.pixels.assign( size_t( wide ) * size_t( high ), 0 );
    return dome_.pixels.data();
}

uint32_t Canvas::layout() const {
    uint32_t sum = 2166136261u;
    for ( const Piece& p : pieces_ ) {
        for ( const V3& v : { p.corner, p.right, p.up } )
            for ( const float f : { v.x, v.y, v.z } ) sum = ( sum ^ uint32_t( int32_t( std::lround( f * 1000 ) ) ) ) * 16777619u;
        for ( const int n : { p.left, p.top, p.wide, p.high } ) sum = ( sum ^ uint32_t( n ) ) * 16777619u;
    }
    return sum;
}

void Canvas::begin( const Arena& arena ) {
    air_ = &air_of( arena.field );
    rays_ = std::make_unique<Rays>( arena );
    const Rays& rays = *rays_;
    pieces_.clear(), orders_.clear();
    painted_ = 0;
    int x = 0, y = SHADES + SKY_HIGH, tallest = 0;
    constexpr float MOST = 4;
    for ( int i = 0; i < arena.solid_count; ++i ) {
        const Solid& s = arena.solids[i];
        const V3 low = metres( s.low ), high = metres( s.high );
        for ( int side = 0; side < 6; ++side ) {
            const int axis = side / 2;
            const bool plus = side & 1;
            if ( s.look == Look::Floor && side != 3 ) continue;
            if ( side == 2 && s.low.y <= 0 ) continue;
            if ( s.look == Look::Wall && side != 3 && ( axis == 0 ? ( plus ? high.x : -low.x ) : ( plus ? high.z : -low.z ) ) > 22.5f ) continue; // The outside.
            // Seen from outside: right, up and out of the wall.
            V3 corner, right, up, normal;
            const V3 d = high - low;
            if ( axis == 0 ) {
                normal = { plus ? 1.f : -1.f, 0, 0 }, up = { 0, d.y, 0 };
                right = { 0, 0, plus ? d.z : -d.z }, corner = { plus ? high.x : low.x, low.y, plus ? low.z : high.z };
            } else if ( axis == 2 ) {
                normal = { 0, 0, plus ? 1.f : -1.f }, up = { 0, d.y, 0 };
                right = { plus ? -d.x : d.x, 0, 0 }, corner = { plus ? high.x : low.x, low.y, plus ? high.z : low.z };
            } else {
                normal = { 0, plus ? 1.f : -1.f, 0 }, right = { d.x, 0, 0 };
                up = { 0, 0, plus ? d.z : -d.z }, corner = { low.x, plus ? high.y : low.y, plus ? low.z : high.z };
            }
            const float w = size_of( right ), h = size_of( up );
            const int nu = std::max( 1, int( std::ceil( w / MOST - .01f ) ) ), nv = std::max( 1, int( std::ceil( h / MOST - .35f ) ) );
            for ( int a = 0; a < nu; ++a )
                for ( int b = 0; b < nv; ++b ) {
                    Piece p;
                    p.right = right * ( 1.f / float( nu ) ), p.up = up * ( 1.f / float( nv ) ), p.normal = normal;
                    p.corner = corner + p.right * float( a ) + p.up * float( b );
                    // Nothing to see when all of it lies against or in something else.
                    int hidden = 0, all = 0;
                    for ( int k = 0; k < 9; ++k )
                        for ( int m = 0; m < 9; ++m, ++all )
                            hidden += rays.inside( p.corner + p.right * ( .02f + .12f * float( k ) ) + p.up * ( .02f + .12f * float( m ) ) + normal * .02f );
                    if ( hidden == all ) continue;
                    p.wide = std::max( 4, int( std::ceil( size_of( p.right ) * TEXELS ) ) ), p.high = std::max( 4, int( std::ceil( size_of( p.up ) * TEXELS ) ) );
                    pieces_.push_back( p );
                    orders_.push_back( { i, side } );
                }
        }
    }
    // The tallest first, row after row.
    std::vector<int> row( pieces_.size() );
    for ( size_t i = 0; i < row.size(); ++i ) row[i] = int( i );
    std::stable_sort( row.begin(), row.end(), [&]( int a, int b ) { return pieces_[size_t( a )].high > pieces_[size_t( b )].high; } );
    for ( const int i : row ) {
        Piece& p = pieces_[size_t( i )];
        if ( x + p.wide > WIDE ) x = 0, y += tallest, tallest = 0;
        p.left = x, p.top = y;
        x += p.wide, tallest = std::max( tallest, p.high );
    }
    sheet_.assign( size_t( y + tallest ) * WIDE, 0 );
    paints();
}

void Canvas::fill_air( const Rays& rays ) {
    // The light in the air: points two metres apart, on three heights.
    lit_.resize( 24 * 24 * 3 );
    for ( int h = 0; h < 3; ++h )
        for ( int z = 0; z < 24; ++z )
            for ( int px = 0; px < 24; ++px ) {
                const V3 at{ float( px ) * 2 - 23, .9f + float( h ) * 2.6f, float( z ) * 2 - 23 };
                Light& l = lit_[size_t( ( h * 24 + z ) * 24 + px )];
                l = {};
                int open = 0;
                for ( int k = 0; k < 5; ++k ) {
                    const V3 from = at + V3{ k == 1 ? .7f : k == 2 ? -.7f : 0, 0, k == 3 ? .7f : k == 4 ? -.7f : 0 };
                    if ( rays.inside( from ) ) continue;
                    ++open;
                    if ( !rays.hit( from, air_->to_sun, 60 ) ) l.sun += 1;
                    for ( int i = 0; i < 12; ++i ) {
                        const V3 way = unit( { std::cos( float( i ) * 2.4f ), .1f + .075f * float( i ), std::sin( float( i ) * 2.4f ) } );
                        l.rest += ( rays.hit( from, way, 30 ) ? V3{ .16f, .13f, .15f } : air_->sky_light( way ) ) * ( 1 / 12.f );
                    }
                    for ( const Lamp& lamp : air_->lamps ) {
                        const V3 to = lamp.at - from;
                        const float far = size_of( to );
                        if ( far < 11 && !rays.hit( from, to * ( 1 / far ), far - .35f ) ) l.rest += lamp.light * ( .5f * ease( 1 - far / 11 ) / ( 1 + far * far * .9f ) );
                    }
                }
                if ( open ) l.sun *= air_->strength() / float( open ), l.rest = l.rest * ( 1.f / float( open ) );
                else l = { .3f * air_->strength(), { .3f, .25f, .3f } };
            }
}

Canvas::Light Canvas::light_at( V3 at ) const {
    if ( lit_.empty() ) return { 1, { .5f, .5f, .5f } };
    const float x = hold( ( at.x + 23 ) / 2, 0, 22.99f ), z = hold( ( at.z + 23 ) / 2, 0, 22.99f ), h = hold( ( at.y - .9f ) / 2.6f, 0, 1.99f );
    const int ix = int( x ), iz = int( z ), ih = int( h );
    Light sum{ 0, {} };
    for ( int i = 0; i < 8; ++i ) {
        const float part = ( i & 1 ? x - float( ix ) : 1 - x + float( ix ) ) * ( i & 2 ? z - float( iz ) : 1 - z + float( iz ) ) * ( i & 4 ? h - float( ih ) : 1 - h + float( ih ) );
        const Light& l = lit_[size_t( ( ( ih + ( i >> 2 ) ) * 24 + iz + ( i >> 1 & 1 ) ) * 24 + ix + ( i & 1 ) )];
        sum.sun += l.sun * part, sum.rest += l.rest * part;
    }
    return sum;
}


// -- What the fight leaves behind.

void Canvas::scorch( V3 at, float size, uint32_t seed ) {
    for ( const Piece& p : pieces_ ) {
        const float away = dot( at - p.corner, p.normal );
        if ( away < -.1f || away > size ) continue;
        const float w = size_of( p.right ), h = size_of( p.up ), reach = std::sqrt( std::max( 0.f, size * size - away * away ) );
        const float u = dot( at - p.corner, p.right ) / w, v = h - dot( at - p.corner, p.up ) / h;
        if ( u < -reach || v < -reach || u > w + reach || v > h + reach ) continue;
        dirty_ = true;
        const float sx = float( p.wide ) / w, sy = float( p.high ) / h;
        for ( int y = std::max( 0, int( ( v - reach ) * sy ) ); y < std::min( p.high, int( ( v + reach ) * sy ) + 1 ); ++y )
            for ( int x = std::max( 0, int( ( u - reach ) * sx ) ); x < std::min( p.wide, int( ( u + reach ) * sx ) + 1 ); ++x ) {
                const float du = ( float( x ) + .5f ) / sx - u, dv = ( float( y ) + .5f ) / sy - v, far = std::sqrt( du * du + dv * dv + away * away ) / size;
                if ( far >= 1 ) continue;
                // Streaks away from the middle.
                const float turn = std::atan2( dv, du ), streak = cloud( turn * 4 + 30, far * 2, int( seed ) ) * .55f + clouds( du * 5, dv * 5, int( seed ), 2 ) * .45f;
                const float soot = ease( ( 1 - far ) * 1.5f - .55f + streak * .6f ) * .8f;
                uint16_t& c = sheet_[size_t( p.top + y ) * WIDE + size_t( p.left + x )];
                c = pack( mix( unpack( c ), V3{ .05f, .04f, .05f }, soot ), chance( x, y, 3 ) );
            }
    }
}

void Canvas::hole( V3 at, uint32_t seed ) {
    for ( const Piece& p : pieces_ ) {
        if ( std::fabs( dot( at - p.corner, p.normal ) ) > .09f ) continue;
        const float w = size_of( p.right ), h = size_of( p.up ), u = dot( at - p.corner, p.right ) / w, v = h - dot( at - p.corner, p.up ) / h;
        if ( u < 0 || v < 0 || u > w || v > h ) continue;
        dirty_ = true;
        const int cx = int( u / w * float( p.wide ) ), cy = int( v / h * float( p.high ) );
        for ( int y = -2; y <= 2; ++y )
            for ( int x = -2; x <= 2; ++x ) {
                const int px = cx + x, py = cy + y, far = x * x + y * y;
                if ( px < 0 || py < 0 || px >= p.wide || py >= p.high || far > 5 ) continue;
                uint16_t& c = sheet_[size_t( p.top + py ) * WIDE + size_t( p.left + px )];
                const float dark = far == 0 ? .9f : far < 2 ? .6f : chance( x, y, int( seed ) ) * .4f;
                c = pack( x + y == 2 ? mix( unpack( c ), V3{ 1, .85f, .7f }, .3f ) : unpack( c ) * ( 1 - dark ) );
            }
        return;
    }
}

void Canvas::clean() {
    if ( dirty_ ) sheet_ = first_;
    dirty_ = false;
}

} // namespace hellyard
