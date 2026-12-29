//
//  PocketOS Labs - HELLYARD - light, fire, smoke and sparks
//

// Includes
#include "fire.h"

namespace hellyard {

namespace {

constexpr int SHAPE = 64, SHAPES_MADE = 6, TILE = 8;
constexpr size_t MOST_PARTS = 1600;

// Clouds of smoke: how thick, and how much it bulges to the right and up.
struct Shape { float thick, right, up; };
const Shape* shapes() {
    static const std::vector<Shape> made = [] {
        std::vector<Shape> all( size_t( SHAPE * SHAPE * SHAPES_MADE ) );
        std::vector<float> high( SHAPE * SHAPE );
        for ( int n = 0; n < SHAPES_MADE; ++n ) {
            for ( int y = 0; y < SHAPE; ++y )
                for ( int x = 0; x < SHAPE; ++x ) {
                    const float dx = ( float( x ) + .5f ) / SHAPE * 2 - 1, dy = ( float( y ) + .5f ) / SHAPE * 2 - 1, r = std::sqrt( dx * dx + dy * dy );
                    const float lumps = clouds( dx * 2.3f + 20, dy * 2.3f + 20, 500 + n, 4 );
                    high[size_t( y * SHAPE + x )] = hold( ( 1 - r * r ) * 1.15f + ( lumps - .56f ) * 1.7f * ( 1.15f - r ) ) * ( r < 1 ? ease( ( 1 - r ) * 4 ) : 0 );
                }
            for ( int y = 0; y < SHAPE; ++y )
                for ( int x = 0; x < SHAPE; ++x ) {
                    const auto at = [&]( int a, int b ) { return high[size_t( std::min( std::max( b, 0 ), SHAPE - 1 ) * SHAPE + std::min( std::max( a, 0 ), SHAPE - 1 ) )]; };
                    all[size_t( ( n * SHAPE + y ) * SHAPE + x )] = { at( x, y ), ( at( x - 2, y ) - at( x + 2, y ) ) * 2.2f, ( at( x, y + 2 ) - at( x, y - 2 ) ) * 2.2f };
                }
        }
        return all;
    }();
    return made.data();
}

// The colour of something that glows, from 0 (out) to 1 (white).
V3 heat( float t ) {
    t = hold( t );
    return { hold( t * 2.9f ) * ( .45f + t * .95f ), hold( ( t - .2f ) * 1.45f ) * ( .3f + t * .95f ), hold( ( t - .6f ) * 2.2f ) * .85f };
}

} // namespace

void Flames::start() { parts_.clear(), glows_.clear(), dice_ = 1; }

void Flames::add( const Part& part ) {
    if ( parts_.size() < MOST_PARTS ) parts_.push_back( part );
}
void Flames::light( V3 at, V3 light, float reach, int lasts ) { glows_.push_back( { at, light, reach, lasts, lasts } ); }

void Flames::step() {
    for ( Glow& g : glows_ ) --g.left;
    glows_.erase( std::remove_if( glows_.begin(), glows_.end(), []( const Glow& g ) { return g.left <= 0; } ), glows_.end() );
    constexpr float T = 1.f / 60;
    for ( Part& p : parts_ ) {
        p.age += T;
        p.at += p.speed * T;
        p.speed = p.speed * ( 1 - p.drag * T );
        p.speed.y += p.lift * T;
        p.turn += p.spin * T;
        if ( p.kind != Kind::Spark || p.at.y >= .02f || p.speed.y >= 0 ) continue;
        const float low = .02f + ( arena_ ? float( ground_under( *arena_, int( p.at.x * 1000 ), int( p.at.z * 1000 ) ) ) * .001f : 0 );
        if ( p.at.y < low ) p.at.y = low, p.speed = p.speed * V3{ .6f, -.35f, .6f };
    }
    parts_.erase( std::remove_if( parts_.begin(), parts_.end(), []( const Part& p ) { return p.age >= p.lasts; } ), parts_.end() );
}

void Flames::blast( V3 at, float size, V3 away ) {
    const float s = size;
    light( at + V3{ 0, .6f * s, 0 }, V3{ 2.7f, 1.25f, .4f } * ( .8f + s * .4f ), 11 * s, 36 );
    light( at + V3{ 0, .8f * s, 0 }, { 1.3f, 1.15f, .9f }, 15 * s, 7 );
    add( { Kind::Shine, 0, at, {}, { 1.9f, 1.35f, .8f }, 0, .12f, 1.8f * s, 3.6f * s, 0, 0, 0, 0, 1 } );
    add( { Kind::Shine, 0, at + V3{ 0, .4f, 0 }, {}, { .8f, .3f, .08f }, 0, .75f, 3.4f * s, 5.0f * s, 0, 0, 0, 0, .8f } );
    add( { Kind::Ring, 0, at, {}, { 1.2f, .85f, .55f }, 0, .3f, .5f * s, 5.4f * s, 0, 0, 0, 0, .8f } );
    // The ball of fire, and tongues that shoot out of it.
    for ( int i = 0; i < int( 20 * s ); ++i ) {
        V3 way = any();
        way.y = std::fabs( way.y ) * .9f + .1f;
        const float fast = ( 2 + 7 * dice() ) * s;
        add( { Kind::Flame, uint8_t( i % SHAPES_MADE ), at + way * ( .35f * s ), way * fast + away * 1.5f, {}, -.02f * dice(), .5f + .55f * dice(), .5f * s, ( 1.15f + .8f * dice() ) * s, dice() * 6, ( dice() - .5f ) * 3, 4.2f, 2.4f, 1 } );
    }
    for ( int i = 0; i < 7; ++i ) { // Tongues.
        V3 way = any();
        way.y = std::fabs( way.y ) * .8f + .25f;
        way = unit( way );
        const float fast = ( 9 + 6 * dice() ) * s;
        for ( int k = 0; k < 5; ++k ) add( { Kind::Flame, uint8_t( k ), at, way * ( fast * ( 1 - .15f * float( k ) ) ), {}, -.012f * float( k ), .42f + .2f * dice(), .22f * s, ( .34f + .1f * float( k ) ) * s, dice() * 6, 2, 2.6f, -5, 1 } );
    }
    // Smoke that rises for seconds.
    for ( int i = 0; i < int( 17 * s ); ++i ) {
        V3 way = any();
        way.y = std::fabs( way.y );
        const float dark = .16f + .16f * dice();
        add( { Kind::Smoke, uint8_t( i % SHAPES_MADE ), at + way * ( .5f * s ) + V3{ 0, .3f, 0 }, way * ( ( 1.2f + 3.6f * dice() ) * s ) + V3{ 0, 1.2f, 0 }, { dark, dark * .93f, dark * .95f }, -.12f - .2f * dice(), 1.7f + 1.9f * dice(), .7f * s, ( 1.9f + 1.3f * dice() ) * s, dice() * 6, ( dice() - .5f ) * 1.1f, 2.1f, .75f, .8f } );
    }
    // A cloud of dust along the ground.
    for ( int i = 0; i < 14; ++i ) {
        const float t = float( i ) * .449f + dice() * .3f;
        add( { Kind::Smoke, uint8_t( i % SHAPES_MADE ), at + V3{ 0, .15f, 0 }, V3{ std::cos( t ), .06f, std::sin( t ) } * ( 8.5f * s ), { .42f, .34f, .31f }, 0, .8f + .5f * dice(), .3f * s, 1.25f * s, dice() * 6, 1, 3.6f, .2f, .45f } );
    }
    for ( int i = 0; i < int( 60 * s ); ++i ) {
        V3 way = any();
        way.y = std::fabs( way.y ) * 1.2f;
        add( { Kind::Spark, 0, at, way * ( ( 5 + 15 * dice() ) * s ), { 2.6f, 1.5f, .55f }, 0, .5f + 1.1f * dice(), .02f, .035f, 0, 0, .9f, -11, 1 } );
    }
}

void Flames::flash( V3 at, V3 way, int weapon, bool own ) {
    static constexpr V3 LIGHTS[WEAPONS]{ { 2.0f, 1.25f, .5f }, { 1.6f, 1.0f, .4f }, { 1.9f, 1.05f, .4f }, { .3f, .85f, 1.4f } };
    static constexpr float SIZES[WEAPONS]{ .34f, .2f, .3f, .3f };
    const float s = SIZES[weapon] * ( own ? .36f : 1.f );
    light( at + way * .3f, LIGHTS[weapon], weapon == Rattler ? 5.5f : 8, weapon == Rattler ? 3 : 6 );
    add( { Kind::Shine, 0, at, {}, LIGHTS[weapon] * .7f, 0, .06f, s * 2.4f, s * 3, 0, 0, 0, 0, .9f } );
    if ( weapon == Bolt ) {
        for ( int i = 0; i < 10; ++i ) add( { Kind::Spark, 0, at, ( any() + way ) * 4.f, { .8f, 2.2f, 3.4f }, 0, .16f + .2f * dice(), .008f, .012f, 0, 0, 4, 0, 1 } );
        return;
    }
    for ( int i = 0; i < ( weapon == Rattler ? 3 : 6 ); ++i ) add( { Kind::Flame, uint8_t( dice() * 5.9f ), at + way * ( s * .55f * float( i ) ), way * 1.5f, {}, .015f * float( i ) - .02f, .1f, s * ( .85f - .1f * float( i ) ), s * ( 1.2f - .15f * float( i ) ), dice() * 6, 5, 3, 0, 1 } );
    if ( weapon == Hailstorm )
        for ( int i = 0; i < 12; ++i ) add( { Kind::Spark, 0, at, way * ( 9 + 9 * dice() ) + any() * 2.6f, { 2.4f, 1.4f, .5f }, 0, .12f + .22f * dice(), .006f, .01f, 0, 0, 3, -6, 1 } );
    const int smoke = weapon == Rattler ? 1 : 4;
    for ( int i = 0; i < smoke; ++i ) add( { Kind::Smoke, uint8_t( i ), at + way * ( .1f * float( i ) ), way * ( 1.8f * dice() ) + V3{ 0, .4f, 0 }, { .5f, .46f, .46f }, 0, .5f + .4f * dice(), s * .5f, s * 2.1f, dice() * 6, 1, 2.5f, .5f, weapon == Rattler ? .12f : .3f } );
}

void Flames::trail( V3 from, V3 to, int weapon ) {
    const V3 way = unit( to - from );
    const float far = size_of( to - from );
    if ( weapon == Bolt ) {
        // A white line, a blue glow, and a spiral around it.
        const V3 side = unit( cross( way, std::fabs( way.y ) < .9f ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 } ) ), over = cross( way, side );
        const int parts = std::min( 150, int( far / .16f ) + 1 );
        for ( int i = 0; i < parts; ++i ) {
            const V3 p = from + way * ( far * float( i ) / float( parts ) );
            add( { Kind::Shine, 0, p, {}, { .55f, 1.25f, 2.0f }, 0, .34f + .12f * dice(), .17f, .05f, 0, 0, 0, 0, 1 } );
            const float t = float( i ) * .62f;
            const V3 out = side * std::cos( t ) + over * std::sin( t );
            add( { Kind::Shine, 0, p + out * .13f, out * .3f, { .62f, .42f, 1.7f }, 0, .55f + .25f * dice(), .055f, .02f, 0, 0, .5f, 0, 1 } );
        }
        for ( float d = 1; d < far; d += 5 ) light( from + way * d, { .55f, 1.5f, 2.6f }, 4.5f, 12 );
        return;
    }
    if ( weapon == Rocket || far < 2.5f ) return;
    if ( weapon == Rattler && dice() < .4f ) return;
    const float start = .15f + .5f * dice();
    add( { Kind::Spark, 1, from + way * ( far * start ), way * 120.f, { 1.9f, 1.25f, .55f }, 0, std::min( .06f, far * ( 1 - start ) / 120 ), .012f, .012f, 0, 0, 0, 0, 1 } );
}

void Flames::impact( V3 at, V3 back, int weapon ) {
    const V3 n = unit( back );
    const bool heavy = weapon == Bolt;
    for ( int i = 0; i < ( heavy ? 26 : 6 ); ++i ) add( { Kind::Spark, 0, at + n * .03f, ( n * 1.2f + any() ) * ( 2 + 4 * dice() ), heavy ? V3{ .8f, 2, 3.2f } : V3{ 2.4f, 1.5f, .6f }, 0, .16f + .35f * dice(), .01f, .014f, 0, 0, 1.5f, -10, 1 } );
    add( { Kind::Smoke, uint8_t( dice() * 5.9f ), at + n * .08f, n * .9f + V3{ 0, .3f, 0 }, { .5f, .44f, .41f }, 0, .4f + .3f * dice(), .06f, heavy ? .6f : .32f, dice() * 6, 1, 2, .3f, .5f } );
    add( { Kind::Shine, 0, at + n * .05f, {}, heavy ? V3{ .8f, 2, 3 } : V3{ 1.8f, 1.1f, .5f }, 0, heavy ? .22f : .07f, heavy ? .7f : .17f, .1f, 0, 0, 0, 0, 1 } );
    if ( heavy ) light( at + n * .3f, { .6f, 1.5f, 2.3f }, 5.5f, 12 );
}

void Flames::burn( V3 at, V3 speed, float size ) {
    for ( int i = 0; i < 2; ++i ) add( { Kind::Flame, uint8_t( dice() * 5.9f ), at + any() * ( size * .12f ), speed + any() * ( size * .5f ), {}, 0, .16f + .14f * dice(), size * .55f, size * .8f, dice() * 6, 3, 1, 1, 1 } );
    add( { Kind::Smoke, uint8_t( dice() * 5.9f ), at + any() * ( size * .2f ), speed * .4f + any() * .3f, { .42f, .39f, .4f }, -.06f, .8f + .7f * dice(), size * .5f, size * 2.0f, dice() * 6, ( dice() - .5f ) * 2, 1.4f, .3f, .4f } );
}
void Flames::flare( V3 at ) {
    for ( int i = 0; i < 2; ++i ) add( { Kind::Flame, uint8_t( dice() * 5.9f ), at + any() * .5f, V3{ 2.2f, 5.5f, -1.4f } + any() * 1.3f, {}, 0, .8f + .5f * dice(), 1.9f, 1.1f, dice() * 6, 2, .3f, 1, 1 } );
    if ( dice() < .3f ) add( { Kind::Smoke, uint8_t( dice() * 5.9f ), at + V3{ 1.4f, 5, -.9f }, { 2.6f, 3.4f, -1.6f }, { .2f, .17f, .2f }, 0, 3.5f, 1.2f, 4.5f, dice() * 6, .4f, .1f, 0, .35f } );
    add( { Kind::Shine, 0, at + V3{ .5f, 1.5f, 0 }, {}, { .5f, .2f, .05f }, 0, .07f, 7, 7, 0, 0, 0, 0, .5f } );
}
void Flames::fuse( V3 at ) {
    for ( int i = 0; i < 3; ++i ) add( { Kind::Spark, 0, at, any() * ( 1.5f + 2 * dice() ), { 2.8f, 2, .9f }, 0, .12f + .16f * dice(), .008f, .01f, 0, 0, 2, -5, 1 } );
    add( { Kind::Shine, 0, at, {}, { 1.8f, 1.1f, .4f }, 0, .04f, .16f, .1f, 0, 0, 0, 0, 1 } );
}
void Flames::puff( V3 at, float size, float grey ) {
    for ( int i = 0; i < 7; ++i ) add( { Kind::Smoke, uint8_t( i % SHAPES_MADE ), at, V3{ dice() - .5f, .1f, dice() - .5f } * ( size * 6 ), { grey, grey * .9f, grey * .86f }, 0, .4f + .4f * dice(), size * .4f, size * 1.3f, dice() * 6, 1, 3, .2f, .35f } );
}
void Flames::ring( V3 at, V3 light_of, float size ) {
    add( { Kind::Ring, 0, at, {}, light_of, 0, .4f, .2f, size, 0, 0, 0, 0, .8f } );
    for ( int i = 0; i < 18; ++i ) add( { Kind::Shine, 0, at + V3{ ( dice() - .5f ) * size, dice() * .4f, ( dice() - .5f ) * size }, { 0, 2 + 4 * dice(), 0 }, light_of, 0, .3f + .4f * dice(), .07f, .02f, 0, 0, 1, 0, 1 } );
    light( at + V3{ 0, .5f, 0 }, light_of * 1.4f, 4, 16 );
}
void Flames::hit( V3 at, V3 colour ) { // Pieces of armour, no blood.
    for ( int i = 0; i < 12; ++i ) add( { Kind::Spark, 0, at, any() * ( 2 + 4 * dice() ), colour, 0, .15f + .3f * dice(), .012f, .016f, 0, 0, 1.5f, -9, 1 } );
    add( { Kind::Shine, 0, at, {}, colour * .6f, 0, .09f, .4f, .2f, 0, 0, 0, 0, 1 } );
}


// -- Drawing.

// Light on what is already in the picture. The depth tells where a pixel is, and
// how its neighbours lie tells which way the surface looks.
void Flames::lights( uint16_t* pixels, const float* depth, int w, int h, const Painter& painter ) {
    const float focal = painter.scale(), per = 1 / focal, hw = float( w ) * .5f, hh = float( h ) * .5f;
    struct Near { float much; V3 at, light; float reach; };
    std::vector<Near> list;
    for ( const Glow& g : glows_ ) {
        if ( !painter.sees( g.at, g.reach ) ) continue;
        const float t = float( g.left ) / float( g.lasts );
        list.push_back( { g.reach / ( 1 + size_of( g.at - painter.eye().at ) ), painter.eye().in( g.at ), g.light * ( t * t ), g.reach * ( .6f + .4f * t ) } );
    }
    std::sort( list.begin(), list.end(), []( const Near& a, const Near& b ) { return a.much > b.much; } );
    if ( list.size() > 7 ) list.resize( 7 );
    for ( const Near& g : list ) {
        int x0 = 0, x1 = w - 2, y0 = 0, y1 = h - 2;
        if ( g.at.z > g.reach + .1f ) {
            const float z = g.at.z - g.reach, k = focal / z;
            x0 = std::max( x0, int( hw + std::min( ( g.at.x - g.reach ) * k, ( g.at.x - g.reach ) * focal / ( g.at.z + g.reach ) ) ) );
            x1 = std::min( x1, int( hw + std::max( ( g.at.x + g.reach ) * k, ( g.at.x + g.reach ) * focal / ( g.at.z + g.reach ) ) ) );
            y0 = std::max( y0, int( hh - std::max( ( g.at.y + g.reach ) * k, ( g.at.y + g.reach ) * focal / ( g.at.z + g.reach ) ) ) );
            y1 = std::min( y1, int( hh - std::min( ( g.at.y - g.reach ) * k, ( g.at.y - g.reach ) * focal / ( g.at.z + g.reach ) ) ) );
        }
        const float most = g.reach * g.reach, less = 1 / most, near = g.at.z - g.reach, away = g.at.z + g.reach;
        for ( int y = y0; y <= y1; ++y ) {
            const float sy = ( hh - float( y ) - .5f ) * per;
            const float* line = depth + size_t( y ) * size_t( w );
            uint16_t* out = pixels + size_t( y ) * size_t( w );
            for ( int x = x0; x <= x1; ++x ) {
                const float z = line[x];
                if ( z > away || z < near ) continue;
                const float sx = ( float( x ) + .5f - hw ) * per;
                const V3 d{ g.at.x - sx * z, g.at.y - sy * z, g.at.z - z };
                const float far = dot( d, d );
                if ( far >= most ) continue;
                float fall = 1 - far * less;
                fall *= fall;
                const float q = 1 / z, a = ( 1 / line[x + 1] - q ) * focal, b = ( q - 1 / line[x + w] ) * focal, c = q - a * sx - b * sy;
                const float n = a * a + b * b + c * c;
                float slope = -( a * d.x + b * d.y + c * d.z );
                slope = slope * std::fabs( slope ) / ( n * far + 1e-6f ); // The square is good enough, and saves a root.
                slope = .3f + .9f * hold( slope );
                const float s = fall * slope;
                const uint16_t p = out[x];
                const float r = float( p >> 11 ), gr = float( p >> 5 & 63 ), bl = float( p & 31 );
                const float grain = float( ( x * 5 + y * 3 ) & 7 ) * .125f;
                const int ro = int( r * ( 1 + 1.5f * s * g.light.x ) + s * g.light.x * 2.2f + grain ), go = int( gr * ( 1 + 1.5f * s * g.light.y ) + s * g.light.y * 4.4f + grain ), bo = int( bl * ( 1 + 1.5f * s * g.light.z ) + s * g.light.z * 2.2f + grain );
                out[x] = uint16_t( std::min( ro, 31 ) << 11 | std::min( go, 63 ) << 5 | std::min( bo, 31 ) );
            }
        }
    }
}

void Flames::sprite( const Part& p, float x, float y, float far, float reach ) {
    const int x0 = std::max( 0, int( x - reach ) ), x1 = std::min( w_ - 1, int( x + reach ) + 1 ), y0 = std::max( 0, int( y - reach ) ), y1 = std::min( h_ - 1, int( y + reach ) + 1 );
    if ( x0 > x1 || y0 > y1 ) return;
    for ( int ty = y0 / TILE; ty <= y1 / TILE; ++ty )
        for ( int tx = x0 / TILE; tx <= x1 / TILE; ++tx ) used_[size_t( ty * ( w_ / TILE + 1 ) + tx )] = 1;
    const float t = hold( p.age / p.lasts ), per = 1 / reach;
    const bool glow = p.kind == Kind::Shine || p.kind == Kind::Ring;
    const float cut = hold( ( far - .1f ) * ( glow ? .45f : 1.1f ) + ( p.small < .2f && glow ? 1.f : 0.f ) ); // Not right into the eye.
    if ( p.kind == Kind::Shine || p.kind == Kind::Ring ) {
        const float much = p.much * ( 1 - t ) * ( p.kind == Kind::Ring ? 1 - t : 1.f ) * cut, soft = 1 / ( .25f + reach * .004f );
        for ( int py = y0; py <= y1; ++py )
            for ( int px = x0; px <= x1; ++px ) {
                const float dx = ( float( px ) + .5f - x ) * per, dy = ( float( py ) + .5f - y ) * per, r = dx * dx + dy * dy;
                if ( r >= 1 ) continue;
                const float hidden = hold( ( far_[size_t( py * w_ + px )] - far ) * soft + 1 );
                if ( hidden <= 0 ) continue;
                float s;
                if ( p.kind == Kind::Ring ) {
                    const float edge = std::sqrt( r );
                    s = edge > .68f ? ( edge < .93f ? ( edge - .68f ) * 4 : ( 1 - edge ) * 14.3f ) : 0;
                    s *= s;
                } else s = 1 - r, s = s * s * s;
                s *= much * hidden;
                Cell& c = cells_[size_t( py * w_ + px )];
                c.r += p.colour.x * s, c.g += p.colour.y * s, c.b += p.colour.z * s;
            }
        return;
    }
    const Shape* shape = shapes() + size_t( p.shape ) * SHAPE * SHAPE;
    const float cs = std::cos( p.turn ), sn = std::sin( p.turn ), size = mix( p.small, p.big, 1 - ( 1 - t ) * ( 1 - t ) );
    const float soft = 1 / ( size * .7f + .05f );
    const bool flame = p.kind == Kind::Flame;
    const float hot = flame ? 1.12f - t * 1.05f : 0, thin = flame ? 1 - t * t : ( t < .12f ? t / .12f : ( 1 - t ) * 1.136f );
    for ( int py = y0; py <= y1; ++py ) {
        const float dy = ( float( py ) + .5f - y ) * per;
        for ( int px = x0; px <= x1; ++px ) {
            const float dx = ( float( px ) + .5f - x ) * per;
            const int u = int( ( dx * cs - dy * sn + 1 ) * ( SHAPE / 2 ) ), v = int( ( dx * sn + dy * cs + 1 ) * ( SHAPE / 2 ) );
            if ( u < 0 || v < 0 || u >= SHAPE || v >= SHAPE ) continue;
            const Shape& at = shape[v * SHAPE + u];
            if ( at.thick <= .01f ) continue;
            const float hidden = hold( ( far_[size_t( py * w_ + px )] - far ) * soft + .6f ) * cut;
            if ( hidden <= 0 ) continue;
            Cell& c = cells_[size_t( py * w_ + px )];
            if ( flame ) {
                const float dense = hold( at.thick * 1.7f - t * .55f ) * thin * hidden;
                if ( dense <= 0 ) continue;
                const V3 f = heat( hot * ( .42f + .66f * at.thick ) );
                const float a = dense * .8f, keep = 1 - a;
                c.r = c.r * keep + f.x * a, c.g = c.g * keep + f.y * a, c.b = c.b * keep + f.z * a, c.through *= keep;
            } else {
                const float a = hold( at.thick * 1.25f ) * thin * p.much * hidden, keep = 1 - a;
                // The evening sun warms one side of it. The turn of the shape is turned back.
                const float right = at.right * cs + at.up * sn, up = at.up * cs - at.right * sn;
                const float lit = hold( .55f + .2f * right + .4f * up ), warm = hold( up * .5f + right * .7f );
                const V3 s = p.colour * ( .55f + .9f * lit ) + V3{ .34f, .15f, .06f } * warm;
                c.r = c.r * keep + s.x * a, c.g = c.g * keep + s.y * a, c.b = c.b * keep + s.z * a, c.through *= keep;
            }
        }
    }
}

void Flames::streak( const Part& p, const Painter& painter ) {
    float x0, y0, z0, x1, y1, z1;
    const float back = p.shape ? .02f : .022f; // Seconds that it leaves behind.
    if ( !painter.find( p.at, x0, y0, z0 ) || !painter.find( p.at - p.speed * back, x1, y1, z1 ) ) return;
    x0 *= .5f, y0 *= .5f, x1 *= .5f, y1 *= .5f;
    const float far = std::min( z0, z1 ), t = p.age / p.lasts, wide = std::max( .55f, painter.scale() * .5f * p.big / far );
    const int steps = std::min( 160, int( std::max( std::fabs( x1 - x0 ), std::fabs( y1 - y0 ) ) / std::max( .8f, wide * .7f ) ) + 1 );
    const V3 light = p.colour * ( p.shape ? 1.f : 1 - t * t ) * std::min( 1.f, .35f + painter.scale() * .5f * p.big / far );
    for ( int i = 0; i <= steps; ++i ) {
        const float k = float( i ) / float( steps ), x = mix( x0, x1, k ), y = mix( y0, y1, k ), z = mix( z0, z1, k ), s = 1 - k * .85f;
        if ( x < -4 || y < -4 || x > float( w_ + 4 ) || y > float( h_ + 4 ) ) continue;
        for ( int py = std::max( 0, int( y - wide ) ); py <= std::min( h_ - 1, int( y + wide ) ); ++py )
            for ( int px = std::max( 0, int( x - wide ) ); px <= std::min( w_ - 1, int( x + wide ) ); ++px ) {
                if ( far_[size_t( py * w_ + px )] < z ) continue;
                const float dx = std::fabs( float( px ) + .5f - x ), dy = std::fabs( float( py ) + .5f - y ), f = hold( 1 - std::max( dx, dy ) / ( wide + .5f ) ) * s;
                used_[size_t( py / TILE * ( w_ / TILE + 1 ) + px / TILE )] = 1;
                Cell& c = cells_[size_t( py * w_ + px )];
                c.r = std::max( c.r, light.x * f ), c.g = std::max( c.g, light.y * f ), c.b = std::max( c.b, light.z * f );
            }
    }
}

void Flames::draw( uint16_t* pixels, const float* depth, int w, int h, const Painter& painter ) {
    lights( pixels, depth, w, h, painter );
    if ( parts_.empty() ) return;
    w_ = ( w + 1 ) / 2, h_ = ( h + 1 ) / 2;
    const size_t all = size_t( w_ ) * size_t( h_ );
    cells_.assign( all, { 0, 0, 0, 1 } );
    far_.resize( all );
    const int tiles_w = w_ / TILE + 1, tiles_h = h_ / TILE + 1;
    used_.assign( size_t( tiles_w * tiles_h ), 0 );
    for ( int y = 0; y < h_; ++y )
        for ( int x = 0; x < w_; ++x ) far_[size_t( y * w_ + x )] = depth[size_t( std::min( y * 2 + 1, h - 1 ) ) * size_t( w ) + size_t( std::min( x * 2 + 1, w - 1 ) )];

    // The furthest first.
    order_.clear();
    for ( size_t i = 0; i < parts_.size(); ++i )
        if ( parts_[i].age >= 0 ) order_.push_back( { -painter.eye().in( parts_[i].at ).z, int( i ) } );
    std::sort( order_.begin(), order_.end() );
    for ( const auto& one : order_ ) {
        const Part& p = parts_[size_t( one.second )];
        if ( p.kind == Kind::Spark ) {
            streak( p, painter );
            continue;
        }
        float x, y, far;
        if ( !painter.find( p.at, x, y, far ) || far < .07f ) continue;
        const float t = hold( p.age / p.lasts ), size = mix( p.small, p.big, 1 - ( 1 - t ) * ( 1 - t ) );
        // Smoke in your face is thin: you can always see something of the fight.
        if ( p.kind == Kind::Smoke && far < 4 ) {
            Part thin = p;
            thin.much *= hold( ( far - .8f ) / 3.2f );
            if ( thin.much > .01f ) sprite( thin, x * .5f, y * .5f, far, std::max( .8f, size * painter.scale() * .5f / far ) );
            continue;
        }
        sprite( p, x * .5f, y * .5f, far, std::max( .8f, size * painter.scale() * .5f / far ) );
    }

    // Over the picture, smoothly.
    for ( int ty = 0; ty < tiles_h; ++ty )
        for ( int tx = 0; tx < tiles_w; ++tx ) {
            bool any_used = false;
            for ( int dy = -1; dy <= 1 && !any_used; ++dy )
                for ( int dx = -1; dx <= 1; ++dx )
                    if ( tx + dx >= 0 && ty + dy >= 0 && tx + dx < tiles_w && ty + dy < tiles_h && used_[size_t( ( ty + dy ) * tiles_w + tx + dx )] ) any_used = true;
            if ( !any_used ) continue;
            for ( int y = ty * TILE * 2; y < std::min( h, ( ty + 1 ) * TILE * 2 ); ++y ) {
                const int cy = std::min( std::max( ( y - 1 ) >> 1, 0 ), h_ - 1 ), cy1 = std::min( cy + 1, h_ - 1 );
                const float fy = y & 1 ? .25f : .75f;
                for ( int x = tx * TILE * 2; x < std::min( w, ( tx + 1 ) * TILE * 2 ); ++x ) {
                    const int cx = std::min( std::max( ( x - 1 ) >> 1, 0 ), w_ - 1 ), cx1 = std::min( cx + 1, w_ - 1 );
                    const float fx = x & 1 ? .25f : .75f;
                    const Cell &a = cells_[size_t( cy * w_ + cx )], &b = cells_[size_t( cy * w_ + cx1 )], &c = cells_[size_t( cy1 * w_ + cx )], &d = cells_[size_t( cy1 * w_ + cx1 )];
                    const float wa = ( 1 - fx ) * ( 1 - fy ), wb = fx * ( 1 - fy ), wc = ( 1 - fx ) * fy, wd = fx * fy;
                    const float through = a.through * wa + b.through * wb + c.through * wc + d.through * wd;
                    const V3 more{ a.r * wa + b.r * wb + c.r * wc + d.r * wd, a.g * wa + b.g * wb + c.g * wc + d.g * wd, a.b * wa + b.b * wb + c.b * wc + d.b * wd };
                    if ( through > .997f && more.x + more.y + more.z < .004f ) continue;
                    uint16_t& out = pixels[size_t( y ) * size_t( w ) + size_t( x )];
                    V3 v = unpack( out ) * through + more;
                    // Too bright turns to white, like on film.
                    const float over = std::max( 0.f, std::max( v.x, std::max( v.y, v.z ) ) - 1 ) * .22f;
                    v += V3{ over, over, over };
                    out = pack( v, float( ( x * 5 + y * 3 ) & 7 ) * .125f );
                }
            }
        }
}

} // namespace hellyard
