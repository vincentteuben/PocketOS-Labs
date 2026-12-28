//
//  PocketOS Labs - YUANA 3D - the camera and the picture
//

// Includes
#include "view.h"
#include <algorithm>
#include <cmath>

namespace yuana3d {
namespace {

constexpr float TURN = 6.2831853f, FAR = 118, SEA_LEVEL = -0.35f;

struct Look { uint32_t top, low, tint, sand, land, sea; float night; };
constexpr Look LOOKS[PLACES]{
    { 0x1f8fe0, 0xb9ecf5, 0xffffff, 0xf6dfa4, 0x8fc25a, 0x14b4c4, 0 }, // The beach.
    { 0x3aa0dc, 0xf6e6bd, 0xfff6e2, 0xe9b878, 0xb9a552, 0x1fa3b0, 0 }, // The cunucu.
    { 0x5a3f8f, 0xffa35c, 0xffc9a0, 0xf0b98a, 0x8f8a4a, 0x7a6fae, 0.15f }, // The sun goes down.
    { 0x0b1238, 0x35508f, 0x8fa6e0, 0xb7a988, 0x4f7a56, 0x1c4f8c, 1 }, // Night at the lighthouse.
};

// In the order of enum Paint, in the light of the day.
constexpr uint32_t COLOURS[PAINTS]{
    0x55bd58, 0x3a9a50, 0x9fe06a, 0xff8a4c, 0xf0603f, 0xffffff, 0x2b2230, 0xff5d8f, 0xffe07a, 0xfdf3b4,
    0xf0532d, 0xff8a5c, 0xd93f24, 0xffb52e, 0xff7f3a, 0x4fb04a, 0x8a8494, 0xaaa4b0, 0x7fae5a, 0x8a5a38, 0xb98556,
    0xa87b4f, 0xe9e2cf, 0xef4b4b, 0xffd23f, 0x3f8fe0, 0xffffff, 0x96683f, 0x3fa04c, 0x6cc458, 0x3f9a58, 0x6cc46c, 0xfff3c4,
    0xffd766, 0xff9fb0, 0x7fd0e6, 0xd9603f, 0x3f7f92, 0xfff2b0, 0xfaf6ea, 0xe2574b, 0xfff6a0, 0x3f7fd0, 0xffffff, 0xfff8e6,
    0, 0, 0x6fe0d8, 0x92ece2, 0xffffff, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0xb9824e, 0x4f9e3f, 0x9fd65c
};

float part( uint32_t hex, int shift ) { return float( hex >> shift & 255 ); }
float mix( float a, float b, float t ) { return a + ( b - a ) * t; }

uint32_t hash( uint32_t n ) {
    n = ( n ^ n >> 15 ) * 0x2c1b3c6du;
    n = ( n ^ n >> 12 ) * 0x297a2d39u;
    return n ^ n >> 15;
}

uint16_t pack( float r, float g, float b ) {
    const auto whole = []( float v ) { return uint32_t( std::clamp( v, 0.0f, 255.0f ) ); };
    return rgb( whole( r ) << 16 | whole( g ) << 8 | whole( b ) );
}

int haze_at( float z ) { return std::clamp( int( ( z - 30 ) / 11 ), 0, HAZE - 1 ); }

} // namespace


void View::open( int w, int h ) {
    shapes_.make();
    w_ = w;
    h_ = h;
    depth_.assign( size_t( w ) * size_t( h ), 0 );
    light_.show_textures = true;
    light_.ambient = 0.55f;
    light_.intensity = 1.1f;
    light_.clear_depth = false;
    light_.perspective_step = 16;
}


// -- Time.

void View::burst( Spot3 at, int count, Paint paint, float power ) {
    for ( int i = 0; i < count; ++i ) {
        const uint32_t n = hash( time_ * 131 + uint32_t( next_spark_ ) );
        const float angle = float( n & 1023 ) / 1023 * TURN, fast = power * ( 0.4f + float( n >> 10 & 255 ) / 255 );
        sparks_[next_spark_] = { at.x, at.y, at.z, std::cos( angle ) * fast, power * ( 0.5f + float( n >> 18 & 255 ) / 255 ), std::sin( angle ) * fast,
            18 + int( n >> 26 & 15 ), paint };
        next_spark_ = ( next_spark_ + 1 ) % int( std::size( sparks_ ) );
    }
}

void View::step( const Game& game ) {
    ++time_;
    const float moved = float( speed_at( game.way ) ) / 1000;
    run_ += moved * 0.36f;
    const float x = float( game.x ) / 1000, y = float( game.y ) / 1000;
    lean_ += ( std::clamp( float( game.lane * LANE - game.x ) / 1800, -1.0f, 1.0f ) * 0.32f - lean_ ) * 0.3f;
    squash_ += ( ( game.duck && !game.in_air() ? 1.0f : 0.0f ) - squash_ ) * 0.35f;
    if ( shake_ ) --shake_;

    for ( Spark& s : sparks_ ) {
        if ( !s.left ) continue;
        --s.left;
        s.x += s.dx, s.y += s.dy, s.z += s.dz - moved;
        s.dy -= 0.006f;
    }
    if ( game.events & TookMango ) burst( { x, y + 0.9f, 0.4f }, 8, Mango, 0.05f );
    if ( game.events & Stomped ) burst( { x, y + 0.3f, 0.3f }, 14, Shell, 0.07f );
    if ( game.events & GotHeart ) burst( { x, y + 1.3f, 0.2f }, 16, Petal, 0.07f );
    if ( game.events & Landed ) burst( { x, 0.1f, 0 }, 8, SandLight, 0.04f );
    if ( game.events & Finished ) burst( { x, y + 1.5f, 1 }, 60, Lamp, 0.12f );
    if ( game.events & Hurt ) burst( { x, y + 0.8f, 0.4f }, 14, White, 0.07f ), shake_ = 22;
    if ( !game.in_air() && !game.over && time_ % ( game.duck ? 2 : 7 ) == 0 ) burst( { x, 0.06f, -0.2f }, 1, SandLight, 0.025f );
}


// -- Colours. The last metres of a place change slowly into the next.

void View::mix_colours( float metres ) {
    const int place = place_at( int( metres ) );
    const float along = std::fmod( metres, float( PLACE_LENGTH ) );
    const float t = std::clamp( ( along - float( PLACE_LENGTH - 60 ) ) / 60, 0.0f, 1.0f );
    const Look &a = LOOKS[place], &b = LOOKS[( place + 1 ) % PLACES];
    const auto between = [&]( uint32_t from, uint32_t to ) {
        return Rgb{ mix( part( from, 16 ), part( to, 16 ), t ), mix( part( from, 8 ), part( to, 8 ), t ), mix( part( from, 0 ), part( to, 0 ), t ) };
    };
    sky_top_ = between( a.top, b.top );
    sky_low_ = between( a.low, b.low );
    night_ = mix( a.night, b.night, t );
    const Rgb tint = between( a.tint, b.tint ), sand = between( a.sand, b.sand ), land = between( a.land, b.land ), sea = between( a.sea, b.sea );

    for ( int paint = 0; paint < PAINTS; ++paint ) {
        Rgb c{ part( COLOURS[paint], 16 ), part( COLOURS[paint], 8 ), part( COLOURS[paint], 0 ) };
        float bright = 1;
        const Rgb* from = nullptr;
        switch ( paint ) {
        case Sea: from = &sea; break;
        case SeaLight: from = &sea, bright = 1.09f; break;
        case WetSand: from = &sand, bright = 0.8f; break;
        case Sand: from = &sand; break;
        case SandLight: from = &sand, bright = 1.05f; break;
        case Path: from = &sand, bright = 0.93f; break;
        case PathDark: from = &sand, bright = 0.88f; break;
        case Land: from = &land; break;
        case LandDark: from = &land, bright = 0.92f; break;
        case Shadow: from = &sand, bright = 0.62f; break;
        case ShadowLand: from = &land, bright = 0.6f; break;
        default: break;
        }
        if ( from ) c = { from->r * bright, from->g * bright, from->b * bright };
        // Lamps and windows shine at night, and so do mangoes a little. The ground has its own colours for each place.
        const float glow = paint == Lamp || paint == Window ? 1.0f : paint == Mango || paint == MangoRed ? 0.7f : 0;
        const auto lit = [&]( float value, float tinted ) { return value * mix( from ? mix( 1, tinted / 255, 0.4f ) : tinted / 255, 1, glow ); };
        c = { lit( c.r, tint.r ), lit( c.g, tint.g ), lit( c.b, tint.b ) };
        for ( int haze = 0; haze < HAZE; ++haze ) {
            const float far = float( haze ) / float( HAZE - 1 ) * 0.8f * ( 1 - glow * night_ * 0.7f );
            table_[haze * TABLE_W + paint] = pack( mix( c.r, sky_low_.r, far ), mix( c.g, sky_low_.g, far ), mix( c.b, sky_low_.b, far ) );
        }
    }
}


// -- The world.

bool View::look( Spot3 at, float& x, float& y, float& size ) const {
    // The camera turns around X and Y only.
    const float cy = std::cos( camera_.rotate.y ), sy = std::sin( camera_.rotate.y ), cx = std::cos( camera_.rotate.x ), sx = std::sin( camera_.rotate.x );
    const float dx = at.x - camera_.pos.x, dy = at.y - camera_.pos.y, dz = at.z - camera_.pos.z;
    const float side = dx * cy - dz * sy, ahead = dx * sy + dz * cy;
    const float up = dy * cx + ahead * sx, far = ahead * cx - dy * sx;
    if ( far < 0.2f ) return false;
    size = 0.5f * float( h_ ) * camera_.focal_length / camera_.sensor_height / far;
    x = float( w_ ) / 2 + side * size;
    y = float( h_ ) / 2 - up * size;
    return true;
}

void View::dot( float x, float y, float rx, float ry, uint16_t colour ) {
    const int top = std::max( 0, int( std::ceil( y - ry ) ) ), bottom = std::min( h_ - 1, int( std::floor( y + ry ) ) );
    if ( !( x > -4000 && x < 6000 && rx < 4000 && rx > 0 && ry > 0 ) ) return;
    for ( int row = top; row <= bottom; ++row ) {
        const float down = ( float( row ) - y ) / ry, half = rx * std::sqrt( std::max( 0.0f, 1 - down * down ) );
        const int left = std::max( 0, int( std::lround( x - half ) ) ), right = std::min( w_ - 1, int( std::lround( x + half ) ) );
        if ( left <= right ) std::fill( target_.data + size_t( row ) * size_t( w_ ) + left, target_.data + size_t( row ) * size_t( w_ ) + right + 1, colour );
    }
}

void View::sky() {
    float x = 0, horizon = 0, size = 0;
    const float ahead = std::cos( camera_.rotate.y ) < 0 ? -1.0f : 1.0f;
    const Spot3 end = free_ ? Spot3{ camera_.pos.x + std::sin( turn_ ) * 400, SEA_LEVEL, camera_.pos.z + std::cos( turn_ ) * 400 }
                            : Spot3{ camera_.pos.x, bend_y( FAR ), ahead * FAR };
    if ( !look( end, x, horizon, size ) ) horizon = float( h_ ) / 2;
    const auto blend = [&]( float t ) {
        t = std::clamp( t, 0.0f, 1.0f );
        return pack( mix( sky_top_.r, sky_low_.r, t ), mix( sky_top_.g, sky_low_.g, t ), mix( sky_top_.b, sky_low_.b, t ) );
    };
    const float high = std::max( 1.0f, horizon );
    for ( int row = 0; row < h_; ++row ) {
        const float t = float( row ) / high;
        // Two shades in turn, so that the bands of RGB565 do not show.
        const uint16_t one = blend( t * t ), two = blend( ( t + 0.012f ) * ( t + 0.012f ) );
        uint16_t* out = target_.data + size_t( row ) * size_t( w_ );
        for ( int i = 0; i < w_; ++i ) out[i] = ( i + row ) & 1 ? one : two;
    }

    const float unit = float( std::min( w_, h_ ) ) / 540, slide = free_ ? -turn_ * float( h_ ) * 1.2f : -curve_ * 60000 * unit;
    if ( night_ > 0.02f )
        for ( uint32_t i = 0; i < 90; ++i ) {
            const uint32_t n = hash( i + 7 );
            const float sx = std::fmod( float( n % 4096 ) / 4096 * float( w_ ) + slide * 0.2f + float( w_ ) * 4, float( w_ ) ), sy = float( n >> 12 & 1023 ) / 1023 * horizon * 0.85f;
            const float shine = night_ * ( 0.5f + 0.5f * std::sin( float( time_ ) * 0.03f + float( i ) ) );
            const float r = ( n >> 24 ) % 3 ? 1.0f : 1.8f;
            if ( shine > 0.25f ) dot( sx, sy, r * unit, r * unit, pack( mix( sky_top_.r, 255, shine ), mix( sky_top_.g, 250, shine ), mix( sky_top_.b, 220, shine ) ) );
        }

    // One round light for sun and moon; it sinks when the evening comes.
    const float place = metres_ / float( PLACE_LENGTH ) - std::floor( metres_ / float( PLACE_LENGTH * PLACES ) ) * PLACES;
    const float low = place < 1.8f ? 0.3f : place < 3 ? mix( 0.3f, 1.05f, ( place - 1.8f ) / 1.2f ) : place > 3.85f ? 0.3f : 0.28f;
    // In a free level the sun stands still while the camera turns.
    const float off = std::remainder( -0.5f - turn_, TURN );
    const float sun_x = free_ ? std::fabs( off ) < 1.3f ? float( w_ ) / 2 + std::tan( off ) * float( h_ ) * 1.2f : -3000.0f : float( w_ ) * 0.3f + slide * 0.35f, sun_y = horizon * low, sun = ( place > 1.6f && place < 3 ? 62.0f : 40.0f ) * unit;
    const bool moon = night_ > 0.5f;
    for ( int ring = 3; ring >= 1; --ring ) {
        const float t = 0.2f * float( 4 - ring ) * ( moon ? 0.35f : 1 );
        const float back = std::clamp( sun_y / high, 0.0f, 1.0f );
        dot( sun_x, sun_y, sun * ( 1 + 0.32f * float( ring ) ), sun * ( 1 + 0.32f * float( ring ) ),
            pack( mix( mix( sky_top_.r, sky_low_.r, back * back ), 255, t ), mix( mix( sky_top_.g, sky_low_.g, back * back ), 240, t ), mix( mix( sky_top_.b, sky_low_.b, back * back ), 180, t ) ) );
    }
    dot( sun_x, sun_y, sun, sun, moon ? rgb( 0xf3f0dc ) : rgb( 0xfff3b0 ) );

    for ( int i = 0; i < 6; ++i ) {
        const uint32_t n = hash( uint32_t( i ) + 91 );
        const float wide = float( w_ ) + 400 * unit, big = ( 26 + float( n >> 8 & 31 ) ) * unit;
        float cx = std::fmod( float( n & 255 ) / 255 * wide + float( time_ ) * 0.12f * unit + slide * 0.5f + wide * 8, wide ) - 200 * unit;
        const float cy = horizon * ( 0.15f + 0.1f * float( i ) );
        const float t = mix( 0.75f, 0.12f, night_ );
        const uint16_t cloud = pack( mix( sky_low_.r, 255, t ), mix( sky_low_.g, 255, t ), mix( sky_low_.b, 255, t ) );
        dot( cx, cy, big * 1.9f, big * 0.42f, cloud );
        dot( cx - big * 0.5f, cy - big * 0.25f, big * 0.75f, big * 0.5f, cloud );
        dot( cx + big * 0.45f, cy - big * 0.35f, big * 0.9f, big * 0.65f, cloud );
    }
}

// Strips along the shore, in pieces of three metres that stay with the world.
// Painted from far to near, so the ground needs no depth.
void View::ground( const Game& game ) {
    constexpr float PIECE = 3;
    const int first = game.way / 3000 - 4;
    const float offset = float( game.way % 3000 ) / 1000;
    const float wave = std::sin( float( time_ ) * 0.035f ) * 0.5f;
    struct Strip { float left, right; Paint even, odd; bool wavy_left, wavy_right; };
    const Strip strips[]{
        { -190, -40, Sea, Sea, false, false }, { -40, -15, Sea, SeaLight, false, false }, { -15, -8, Shallow, ShallowLight, false, true },
        { -8, -7.2f, Foam, Foam, true, true }, { -7.2f, -5.2f, WetSand, WetSand, true, false }, { -5.2f, -2.8f, Sand, SandLight, false, false },
        { -2.8f, 2.8f, Path, PathDark, false, false }, { 2.8f, 8, Sand, SandLight, false, false }, { 8, 30, Land, LandDark, false, false }, { 30, 190, Land, Land, false, false },
    };

    light_.flat_shading = false;
    const int pieces = int( FAR / PIECE ) + 4;
    const bool back = std::cos( camera_.rotate.y ) < 0;
    for ( int i = 0; i < pieces; ++i ) {
        // Seen from the front, the ground behind her matters too.
        const int n = back ? 4 - pieces + i : pieces - 1 - i - 4;
        const float z0 = float( n ) * PIECE - offset, z1 = z0 + PIECE;
        const int piece = first + 4 + n;
        const int haze = haze_at( std::fabs( z0 ) );
        Mesh& mesh = floor_[haze];
        mesh.faces.clear();
        const auto shore = [&]( int at ) { return wave * 0.8f + 0.35f * std::sin( float( at ) * 1.3f ) + 0.25f * std::sin( float( at ) * 0.5f + float( time_ ) * 0.02f ); };
        for ( const Strip& s : strips ) {
            const float near_wave = shore( piece ), far_wave = shore( piece + 1 );
            const auto point = [&]( float x, bool wavy, float z, float w ) { return Spot3{ x + ( wavy ? w : 0 ) + bend_x( z ), bend_y( std::fabs( z ) ), z }; };
            const Spot3 a = point( s.left, s.wavy_left, z0, near_wave ), b = point( s.right, s.wavy_right, z0, near_wave );
            const Spot3 c = point( s.right, s.wavy_right, z1, far_wave ), d = point( s.left, s.wavy_left, z1, far_wave );
            const Spot3 inside{ 0, -50, z0 };
            mesh.quad( a, b, c, d, piece & 1 ? s.odd : s.even, &inside );
        }
        const fenix::texture_t colours{ table_ + haze * TABLE_W, TABLE_W, TABLE_W, 1 };
        fenix::fenix3d_render_model( light_, target_, { uint32_t( mesh.faces.size() ), mesh.faces.data(), {} }, &colours, camera_ );
    }
    light_.flat_shading = true;
}

// `at` is seen from Yuana; the world bends away under it.
// `whole` turns the figure once more around its upright line, after its own turns.
void View::put( const Mesh& mesh, Spot3 at, Spot3 turn, Spot3 size, float whole ) {
    float far = at.z;
    if ( free_ ? !seen( at, mesh.reach * std::max( { size.x, size.y, size.z } ), far ) : at.z < camera_.pos.z - 3 && std::cos( camera_.rotate.y ) > 0 ) return;
    fenix::transformation_t t;
    t.translate = { at.x, at.y, at.z };
    if ( !free_ ) t.translate = { at.x + bend_x( at.z ), at.y + bend_y( at.z ), at.z };
    if ( whole != 0 ) {
        // FENIX turns around X, Y and Z; find the three turns that give all four together.
        const float cx = std::cos( turn.x ), sx = std::sin( turn.x ), cy = std::cos( turn.y ), sy = std::sin( turn.y ), cz = std::cos( turn.z ), sz = std::sin( turn.z );
        const float c = std::cos( whole ), s = std::sin( whole );
        const float m00 = c * cz * cy - s * sy, m10 = sz * cy, m20 = -s * cz * cy - c * sy;
        const float m21 = -s * ( cz * sy * sx - sz * cx ) + c * cy * sx, m22 = -s * ( cz * sy * cx + sz * sx ) + c * cy * cx;
        turn = { std::atan2( m21, m22 ), std::asin( std::clamp( -m20, -1.0f, 1.0f ) ), std::atan2( m10, m00 ) };
    }
    t.rotate = { turn.x, turn.y, turn.z };
    t.scale = { size.x, size.y, size.z };
    const fenix::texture_t colours{ table_ + haze_at( far ) * TABLE_W, TABLE_W, TABLE_W, 1 };
    fenix::fenix3d_render_model( light_, target_, { uint32_t( mesh.faces.size() ), mesh.faces.data(), t }, &colours, camera_, depth_.data(), depth_.size() );
}

void View::shadow( float x, float z, float w, float l ) {
    if ( z > 60 || z < -8 ) return;
    if ( shade_.faces.empty() ) {
        const Spot3 inside{ 0, -1, 0 };
        for ( int i = 0; i < 10; ++i ) {
            const float a = TURN * float( i ) / 10, b = TURN * float( i + 1 ) / 10;
            shade_.triangle( { 0, 0, 0 }, { std::cos( a ), 0, std::sin( a ) }, { std::cos( b ), 0, std::sin( b ) }, Shadow, &inside );
        }
    }
    fenix::transformation_t t;
    t.translate = { x + bend_x( z ), 0.01f + bend_y( z ), z };
    t.scale = { w, 1, l };
    const fenix::texture_t colours{ table_ + haze_at( z ) * TABLE_W, TABLE_W, TABLE_W, 1 };
    light_.flat_shading = false;
    fenix::fenix3d_render_model( light_, target_, { uint32_t( shade_.faces.size() ), shade_.faces.data(), t }, &colours, camera_ );
    light_.flat_shading = true;
}

// What stands beside the way depends only on the place, so it is always the same walk.
void View::scenery( const Game& game ) {
    constexpr int EVERY = 5;
    const float here = float( game.way ) / 1000;
    const int first = int( here ) / EVERY - 1, count = int( FAR ) / EVERY;
    for ( const bool only_shadow : { true, false } )
        for ( int i = 0; i < count; ++i ) {
            const int number = first + i;
            if ( number < 0 ) continue;
            const float z = float( number * EVERY ) - here;
            const uint32_t n = hash( uint32_t( number ) * 3 + 11 );
            const int place = place_at( number * EVERY );
            const float free = float( n & 255 ) / 255, size = 0.8f + float( n >> 8 & 127 ) / 320, turn = float( n >> 16 & 255 ) / 255 * TURN;
            const auto stand = [&]( const Mesh& mesh, float x, float s, float angle, float wide ) {
                if ( only_shadow ) shadow( x, z, wide * s, wide * s * 0.6f );
                else put( mesh, { x, 0, z }, { 0, angle, 0 }, { s, s, s } );
            };

            // The land side.
            const int kind = int( n >> 24 ) % 8;
            const float x = 4.6f + free * 4;
            if ( number % ( PLACE_LENGTH / EVERY ) == 60 && place == 3 ) stand( shapes_.tower, 13, 1.2f, 0, 2 );
            else if ( number % 9 == 4 ) stand( shapes_.house[n >> 5 & 1 ? number % 3 : ( number + 1 ) % 3], 10.5f + free * 2, 1, 0, 2.2f );
            else if ( place == 0 ) kind < 4 ? stand( shapes_.palm, x, size, turn, 0.9f ) : kind < 6 ? stand( shapes_.bush, x, size, turn, 0.8f ) : stand( shapes_.parasol, 4.6f + free * 2, 1, turn, 1.1f );
            else if ( place == 1 ) kind < 4 ? stand( shapes_.tall_cactus, x, size, turn * 0.1f, 0.6f ) : kind < 6 ? stand( shapes_.divi, x + 1.6f, size * 1.2f, 0, 1.1f ) : stand( shapes_.boulder, x, size, turn, 1 );
            else if ( place == 2 ) kind < 3 ? stand( shapes_.palm, x, size, turn, 0.9f ) : kind < 6 ? stand( shapes_.divi, x + 1.6f, size * 1.2f, 0, 1.1f ) : stand( shapes_.bush, x, size, turn, 0.8f );
            else kind < 3 ? stand( shapes_.boulder, x, size * 1.3f, turn, 1 ) : kind < 6 ? stand( shapes_.tall_cactus, x, size, turn * 0.1f, 0.6f ) : stand( shapes_.palm, x, size, turn, 0.9f );

            // The sea side.
            if ( number % 11 == 7 && !only_shadow )
                put( shapes_.boat, { -19 - free * 16, -0.15f + 0.1f * std::sin( float( time_ ) * 0.04f + float( number ) ), z }, { 0, turn, 0.05f * std::sin( float( time_ ) * 0.03f + float( number ) ) } );
            if ( number % 4 == 1 ) {
                if ( place == 0 && kind > 2 ) stand( shapes_.parasol, -4.5f, 0.9f, turn, 1.1f );
                else if ( place != 0 ) stand( shapes_.boulder, -5 - free * 2, 0.6f + free * 0.4f, turn, 1 );
            }
        }
}

void View::things( const Game& game ) {
    const float finish = float( FINISH - game.way ) / 1000;
    if ( finish < FAR - 8 ) put( shapes_.arch, { 0, 0, finish } );
    for ( const bool only_shadow : { true, false } )
        for ( const Thing& thing : game.things ) {
            if ( thing.kind == Kind::None ) continue;
            const float z = float( thing.at - game.way ) / 1000, x = float( thing.lane * LANE ) / 1000;
            if ( z > FAR - 8 ) continue;
            const float beat = float( time_ ) * 0.16f + float( thing.at % 1000 );
            const uint32_t n = hash( uint32_t( thing.at ) );
            switch ( thing.kind ) {
            case Kind::Mango:
                if ( only_shadow ) shadow( x, z, 0.22f, 0.14f );
                else put( shapes_.mango, { x, float( thing.high ) / 1000 + 0.06f * std::sin( beat * 0.6f ), z }, { 0, float( time_ ) * 0.06f + z * 0.2f, 0.25f } );
                break;
            case Kind::Crab:
                if ( only_shadow ) shadow( x, z, 0.75f, 0.4f );
                else {
                    const float side = 0.12f * std::sin( beat * 0.7f ), hop = 0.03f * std::fabs( std::sin( beat * 1.4f ) );
                    put( shapes_.crab, { x + side, hop, z }, { 0, 0, 0.05f * std::sin( beat * 1.4f ) }, { 1.1f, 1, 1.1f } );
                    put( shapes_.claw, { x + side, hop + 0.05f * std::sin( beat ), z }, { 0, 0, 0 }, { 1.1f, 1, 1.1f } );
                }
                break;
            case Kind::Rock: {
                const bool plant = place_at( thing.at / 1000 ) == 1;
                if ( only_shadow ) shadow( x, z, 0.95f, 0.6f );
                else if ( plant ) put( shapes_.cactus, { x, 0, z }, { 0, 0.2f - 0.4f * float( n & 1 ), 0 }, { 1.1f, 1.05f, 1.1f } );
                else put( shapes_.rock, { x, 0, z }, { 0, float( n % 4 ) * 1.57f, 0 }, { 0.9f, 1, 0.9f } );
                break;
            }
            case Kind::Log:
                if ( only_shadow ) shadow( x, z, 3, 0.45f );
                else put( shapes_.log, { x, 0, z } );
                break;
            case Kind::Net:
                if ( only_shadow ) shadow( x, z, 3, 0.15f );
                else put( shapes_.net, { x, 0, z }, { 0.04f * std::sin( beat * 0.4f ), 0, 0 } );
                break;
            default: break;
            }
        }
}

void View::yuana( const Game& game ) {
    if ( game.safe && !game.over && game.safe / 5 % 2 ) return;
    Pose pose{ float( game.x ) / 1000, float( game.y ) / 1000, 0 };
    pose.step = run_ * TURN / 2;
    pose.lean = lean_;
    pose.squash = squash_;
    if ( game.in_air() ) pose.does = Pose::Flies, pose.rise = std::clamp( float( game.rise ) / 168, -1.0f, 1.0f );
    yuana( pose );
}

void View::yuana( const Pose& pose ) {
    const bool air = pose.does == Pose::Flies, slides = pose.does == Pose::Slides, hangs = pose.does == Pose::Hangs;
    const float step = pose.step, low = 1 - 0.5f * pose.squash, lean = -pose.lean, up = pose.rise;
    const float walks = pose.does == Pose::Runs && !pose.still ? 1.0f : 0.0f;
    const float bob = 0.05f * std::fabs( std::sin( step ) ) * low * walks - ( slides ? 0.3f : 0 );
    const float forward = slides ? -0.45f : ( 0.04f + 0.12f * walks ) + 0.75f * pose.squash - 0.12f * up;
    const float cy = std::cos( pose.turn ), sy = std::sin( pose.turn );

    // Everything hangs on a line that leans to the side she goes; then she turns as a whole.
    const auto at = [&]( float px, float py, float pz ) {
        const float tall = py * low + bob;
        return Spot3{ px + tall * pose.lean * 0.8f, tall, pz };
    };
    const auto part = [&]( const Mesh& mesh, Spot3 p, Spot3 turn, Spot3 size = { 1, 1, 1 } ) {
        put( mesh, { pose.x + p.x * cy + p.z * sy, pose.y + p.y, pose.z - p.x * sy + p.z * cy }, turn, size, pose.turn );
    };
    part( shapes_.trunk, at( 0, 0.66f, 0 ), { forward, 0, lean }, { 1, 0.9f + 0.1f * low, 1 } );
    const Spot3 neck = at( 0, 0.95f, 0.08f + 0.28f * pose.squash - ( slides ? 0.2f : 0 ) );
    const Spot3 nod{ -0.06f - 0.2f * up + 0.05f * std::sin( step * 2 ) * walks, pose.lean * 0.8f, lean * 0.6f };
    part( shapes_.head, neck, nod );
    part( shapes_.eyes, neck, nod );
    for ( int side = 0; side < 2; ++side ) {
        const float s = side ? 1.0f : -1.0f, swing = std::sin( step + ( side ? TURN / 2 : 0 ) ) * walks;
        const float leg = slides ? -1.4f : hangs ? 0.35f * s + 0.3f * std::sin( step ) : air ? ( side ? -0.9f : 0.5f ) : swing * 0.95f;
        part( shapes_.leg, at( 0.15f * s, 0.46f, 0 ), { leg, 0, 0 }, { 1, low * ( air ? 0.85f : 1 ), 1 } );
        // Arms go up in the air, and forward to a liana.
        const Spot3 arm = hangs ? Spot3{ -2.35f, 0, -0.35f * s } : slides ? Spot3{ -0.3f, 0, s * ( 2.3f + 0.2f * std::sin( step * 3 ) ) }
            : air ? Spot3{ 0.3f, 0, s * ( 1.9f + 0.4f * up ) } : Spot3{ -swing * 0.8f, 0, s * 0.45f };
        part( shapes_.arm, at( 0.25f * s, 0.8f, 0.03f - ( slides ? 0.2f : 0 ) ), arm );
    }
    Spot3 joint = at( 0, 0.52f, -0.16f );
    for ( int i = 0; i < 5; ++i ) {
        const float wag = 0.3f * std::sin( step - 0.7f * float( i ) ) + pose.lean * 0.7f * float( i ) * 0.3f;
        const float rise = -0.35f + 0.33f * float( i ) * ( 1 - 0.6f * pose.squash ) + 0.25f * up + ( slides ? 0.3f : 0 );
        part( shapes_.tail[i], joint, { rise, wag, 0 } );
        joint = { joint.x - std::sin( wag ) * std::cos( rise ) * 0.25f, joint.y + std::sin( rise ) * 0.25f, joint.z - std::cos( wag ) * std::cos( rise ) * 0.25f };
    }
}

void View::sparks() {
    for ( const Spark& s : sparks_ ) {
        float x = 0, y = 0, size = 0;
        if ( !s.left || !look( { s.x, free_ ? s.y : std::max( 0.02f, s.y ), s.z }, x, y, size ) ) continue;
        const float r = std::max( 1.0f, 0.045f * size * std::min( 1.0f, float( s.left ) / 14 ) );
        dot( x, y, r, r, table_[s.paint] );
    }
}

void View::target( uint16_t* pixels ) {
    target_ = {};
    target_.data = pixels;
    target_.capacity = size_t( w_ ) * size_t( h_ );
    target_.width = target_.stride = w_;
    target_.height = h_;
}

void View::draw( uint16_t* pixels, const Game& game ) {
    target( pixels );
    free_ = false;
    metres_ = float( game.way ) / 1000;
    curve_ = 0.0011f * std::sin( metres_ / 95 ) * ( 1 - face_ );
    mix_colours( metres_ );

    // Behind her and a little above. A screen that stands up needs more distance to show three lanes.
    const float x = float( game.x ) / 1000, y = float( game.y ) / 1000;
    const float upright = std::clamp( 1.25f - float( w_ ) / float( h_ ), 0.0f, 0.75f );
    const float shake = shake_ ? 0.05f * float( shake_ ) / 22 * std::sin( float( shake_ ) * 2.3f ) : 0;
    camera_.pos = { x * 0.72f + shake, 2.75f + 2.6f * upright + y * 0.25f + shake, -4.3f - 4.2f * upright };
    camera_.rotate = { 0.2f + 0.07f * upright, 0, 0 };
    camera_.focal_length = 46;
    light_.light = { -0.5f, 0.8f, face_ > 0 ? 0.7f : -0.55f };
    if ( face_ > 0 ) {
        camera_.pos = { 1.5f, 1.3f, 2.9f + 1.4f * upright };
        camera_.rotate = { 0.08f, TURN / 2 + 0.42f - 0.2f * upright, 0 };
    }

    std::fill( depth_.begin(), depth_.end(), 1e9f );
    sky();
    ground( game );
    const float far = 1 - std::min( 0.5f, y * 0.25f );
    shadow( x, 0, 0.42f * far, 0.36f * far );
    scenery( game );
    things( game );
    yuana( game );
    sparks();
}

} // namespace yuana3d
