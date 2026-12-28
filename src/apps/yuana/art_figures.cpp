//
//  PocketOS Labs - YUANA - Yuana, the animals and the small things
//

// Includes
#include "art.h"
#include <cmath>
#include <initializer_list>

namespace yuana {
namespace {

using Several = std::initializer_list<const Shapes*>;
constexpr float TURN = 6.2831853f;
constexpr Color INK = hex( 0x24503a ), WHITE = hex( 0xffffff );

// How Yuana stands. The feet are at 0,0 and the nose points to the right.
struct Body {
    float bob = 0; // Up is negative.
    float lean = 0;
    float step = -1; // 0..1 is a moment of a run, below zero stands still.
    float tail = 0; // -1..1
    float arm = 0; // Degrees, 0 hangs down.
    float air = 0; // 1 pulls the feet up, -1 stretches them.
    int eye = 0; // 0 open, 1 closed, 2 ouch, 3 happy
    bool open_mouth = false;
    Color petal = hex( 0xff5d8f ), heart = hex( 0xffe07a ); // Of the flower behind her ear.
};

void eye( Canvas& c, float x, float y, float size, int kind, Color ink ) {
    if ( kind == 0 ) {
        c.fill( { oval( x, y, size, size * 1.12f ) }, ink, 1.4f );
        c.fill( { oval( x, y, size, size * 1.12f ) }, WHITE );
        c.fill( { oval( x + size * 0.2f, y + size * 0.08f, size * 0.72f, size * 0.86f ) }, hex( 0x2b2230 ) );
        c.fill( { oval( x + size * 0.2f, y + size * 0.5f, size * 0.45f, size * 0.35f ) }, hex( 0x7a4a2a ) );
        c.fill( { oval( x + size * 0.42f, y - size * 0.3f, size * 0.29f, size * 0.32f ) }, WHITE );
        c.fill( { oval( x - size * 0.12f, y + size * 0.42f, size * 0.14f, size * 0.14f ) }, WHITE );
    } else if ( kind == 1 ) {
        c.fill( line( { { x - size, y + 1 }, { x - size * 0.4f, y + size * 0.55f }, { x + size * 0.4f, y + size * 0.55f },
                    { x + size, y + 1 } }, 1.5f, 1.5f ), ink );
    } else if ( kind == 3 ) {
        c.fill( line( { { x - size, y + size * 0.5f }, { x - size * 0.45f, y - size * 0.35f }, { x + size * 0.45f, y - size * 0.35f },
                    { x + size, y + size * 0.5f } }, 1.8f, 1.8f ), ink );
    } else {
        c.fill( line( { { x - size * 0.7f, y - size * 0.7f }, { x + size * 0.5f, y }, { x - size * 0.7f, y + size * 0.7f } }, 1.8f, 1.8f ), ink );
    }
}

void hibiscus( Canvas& c, float x, float y, float size, float turn, Color petal, Color heart ) {
    Shapes petals;
    for ( int i = 0; i < 5; ++i ) {
        const float angle = turn + TURN * float( i ) / 5;
        petals.push_back( oval( x + std::cos( angle ) * size * 0.55f, y + std::sin( angle ) * size * 0.55f, size * 0.52f,
            size * 0.42f, angle * 57.29578f ) );
    }
    c.fill( petals, hex( 0x9c1f4d ), size * 0.11f );
    c.fill( petals, petal );
    for ( int i = 0; i < 5; ++i ) {
        const float angle = turn + TURN * float( i ) / 5;
        c.fill( { bone( x, y, size * 0.13f, x + std::cos( angle ) * size * 0.6f, y + std::sin( angle ) * size * 0.6f, size * 0.03f ) },
            hex( 0xc22a5e, 170 ) );
    }
    c.fill( { bone( x, y, size * 0.13f, x + size * 0.36f, y - size * 0.5f, size * 0.09f ) }, heart );
    c.fill( { oval( x + size * 0.4f, y - size * 0.55f, size * 0.16f, size * 0.16f ) }, hex( 0xffb52e ) );
}

Picture yuana( float scale, const Body& body ) {
    Canvas c( -46, -86, 46, 6, scale );
    const Color skin_light = hex( 0x9fe06a ), skin = hex( 0x55bd58 ), dark = hex( 0x3a9a50 );
    const Color belly = hex( 0xfdf3b4 ), belly_low = hex( 0xf3dd8c ), spike = hex( 0xff8a4c ), spike_low = hex( 0xf0603f );
    const float up = body.bob, lean = body.lean;

    // The tail swings up behind the back and ends in a curl.
    const float s = body.tail * 4;
    const std::vector<Point> tail{ { -8, -14 + up }, { -18, -8 + up }, { -28, -9 + up + s * 0.4f }, { -35, -17 + up + s * 0.7f },
        { -37, -27 + up + s }, { -32, -35 + up + s }, { -25, -34 + up + s }, { -24, -28 + up + s }, { -28, -26 + up + s } };
    Shapes tail_shape = line( tail, 8.5f, 2.2f );
    tail_shape.push_back( oval( -29, -30 + up + s, 4, 4 ) ); // No hole in the curl.

    // Legs. Far leg first; each foot goes round its own small wheel.
    Shapes near_leg, far_leg;
    for ( int side = 0; side < 2; ++side ) {
        float foot_x = side ? 6.0f : -5.0f, foot_y = -2.5f;
        if ( body.step >= 0 ) {
            const float angle = ( body.step + 0.5f * float( side ) ) * TURN;
            foot_x = std::cos( angle ) * 12 + 1;
            foot_y = -2.5f - std::fmax( 0.0f, std::sin( angle ) ) * 10;
        }
        if ( body.air > 0 ) foot_x += side ? 5.0f : -2.0f, foot_y = side ? -10.0f : -5.0f;
        if ( body.air < 0 ) foot_x += side ? 4.0f : -6.0f, foot_y = side ? -3.0f : -1.5f;
        const float hip_x = side ? 3.0f : -4.0f;
        Shapes& leg = side ? far_leg : near_leg;
        leg = { bone( hip_x, -14 + up, 6.5f, ( hip_x + foot_x ) / 2 + 2, ( foot_y - 13 + up ) / 2, 4.8f ),
            bone( ( hip_x + foot_x ) / 2 + 2, ( foot_y - 13 + up ) / 2, 4.6f, foot_x, foot_y, 3.4f ),
            oval( foot_x + 3.5f, foot_y - 0.5f, 6.8f, 3.4f ) };
    }

    const Shapes trunk{ bone( -3, -17 + up, 12.5f, 2 + lean, -29 + up, 9.5f ) };
    const float hx = 4 + lean * 1.6f, hy = -48 + up;
    const Shapes head{ oval( hx, hy, 19, 16.5f ), oval( hx + 13, hy + 5, 11.5f, 9.2f ), oval( hx + 2, hy + 7, 15, 10 ) };

    // The comb: over the head and down the back.
    const Point comb[]{ { hx + 6, hy - 17 }, { hx - 3, hy - 17.5f }, { hx - 11, hy - 13.5f }, { hx - 16.5f, hy - 7 }, { hx - 17.5f, hy + 1.5f },
        { -11 + lean, -31 + up }, { -14.5f, -22 + up } };
    const float sizes[]{ 6, 8.5f, 9.5f, 9, 8, 7.5f, 6.5f };
    Shapes spikes;
    for ( int i = 0; i < 7; ++i ) {
        const float angle = -1.75f - 0.2f * float( i < 5 ? i * 2 : 7 ) ;
        const float dx = std::cos( angle ), dy = std::sin( angle ), size = sizes[i];
        spikes.push_back( poly( { { comb[i].x - dy * size * 0.55f - dx * 3, comb[i].y + dx * size * 0.55f - dy * 3 },
            { comb[i].x + dx * size, comb[i].y + dy * size }, { comb[i].x + dy * size * 0.55f - dx * 3, comb[i].y - dx * size * 0.55f - dy * 3 } }, 1.2f ) );
    }

    const auto arm = [&]( float x, float y, float degrees ) {
        const float angle = ( 80 - degrees ) * 0.0174533f;
        const float ex = x + std::cos( angle ) * 8, ey = y + std::sin( angle ) * 8;
        const float wrist = angle - 0.55f;
        const float wx = ex + std::cos( wrist ) * 6.5f, wy = ey + std::sin( wrist ) * 6.5f;
        return Shapes{ bone( x, y, 4.2f, ex, ey, 3.6f ), bone( ex, ey, 3.6f, wx, wy, 3 ), oval( wx + 1, wy, 3.9f, 3.6f ) };
    };
    const Shapes far_arm = arm( 7 + lean, -28 + up, body.step >= 0 ? body.arm : body.arm * 0.9f + 8 );
    const Shapes near_arm = arm( -1 + lean, -28 + up, body.step >= 0 ? -body.arm : body.arm );

    // One dark edge around everything, then the colours from back to front.
    const Shapes chin{ oval( hx + 9, hy + 17, 6.5f, 6.5f ) };
    for ( const Shapes* shapes : Several{ &tail_shape, &far_leg, &far_arm, &spikes, &trunk, &chin, &near_leg, &head } ) c.fill( *shapes, INK, 2.1f );
    c.fill( far_arm, dark );
    c.fill( far_leg, dark, hex( 0x2f8547 ) );
    c.fill( tail_shape, skin, dark );
    for ( size_t i = 1; i + 2 < tail.size(); ++i ) {
        // A stripe across the tail.
        const float dx = tail[i + 1].x - tail[i].x, dy = tail[i + 1].y - tail[i].y, size = std::hypot( dx, dy );
        const float mx = ( tail[i].x + tail[i + 1].x ) / 2, my = ( tail[i].y + tail[i + 1].y ) / 2;
        c.fill( { bone( mx - dy / size * 9, my + dx / size * 9, 1.6f, mx + dy / size * 9, my - dx / size * 9, 1.6f ) },
            hex( 0x2d8a50, 210 ), 0, &tail_shape );
    }
    c.fill( spikes, spike, spike_low );
    c.fill( trunk, skin_light, skin );
    const Shapes tummy{ oval( 5.5f + lean * 0.7f, -20 + up, 8.5f, 12.5f, -8 ) };
    c.fill( tummy, belly, belly_low, 0, &trunk );
    for ( int i = 0; i < 3; ++i )
        c.fill( { bone( 1, -13.5f + up - 6 * float( i ), 0.7f, 9.5f, -14.2f + up - 6 * float( i ), 0.7f ) }, hex( 0xdcbf69, 190 ), 0, &tummy );
    c.fill( chin, hex( 0xffd977 ), hex( 0xf7b553 ) );
    c.fill( near_leg, skin, dark );
    const Shape& foot = near_leg.back();
    for ( int i = 0; i < 2; ++i )
        c.fill( { bone( foot.a + 1.5f + 3 * float( i ), foot.b - 1, 0.6f, foot.a + 2.2f + 3 * float( i ), foot.b + 2, 0.6f ) }, INK );

    c.fill( head, hex( 0xaeea74 ), hex( 0x58c05a ) );
    c.fill( { oval( hx + 12, hy + 11, 13, 6 ) }, hex( 0xfdf3b4, 235 ), 0, &head );
    // Soft light on the forehead, freckles, a rosy cheek.
    c.fill( { oval( hx - 3, hy - 9, 10, 4.5f, -14 ) }, hex( 0xe6ffb8, 130 ), 0, &head );
    for ( const Point p : { Point{ -12, 1 }, Point{ -9.5f, 6 }, Point{ -14, 6.5f } } ) c.fill( { oval( hx + p.x, hy + p.y, 1.5f, 1.5f ) }, hex( 0x3a9a50, 200 ) );
    c.fill( { oval( hx - 1.5f, hy + 8, 4.8f, 3.2f ) }, hex( 0xff8f8f, 190 ) );
    c.fill( { oval( hx + 20.5f, hy + 0.5f, 1.2f, 1 ) }, INK );

    if ( body.open_mouth ) {
        const Shapes mouth{ oval( hx + 14, hy + 8, 6, 4.2f, -8 ) };
        c.fill( mouth, INK, 1.2f );
        c.fill( mouth, hex( 0x8c2f44 ) );
        c.fill( { oval( hx + 13, hy + 11, 4, 2.4f ) }, hex( 0xff8296 ), 0, &mouth );
    } else {
        c.fill( line( { { hx + 5, hy + 6.5f }, { hx + 8.5f, hy + 9.2f }, { hx + 13.5f, hy + 10 }, { hx + 18.5f, hy + 8.4f }, { hx + 21.5f, hy + 5.5f } }, 1.2f, 1.2f ), INK );
    }
    eye( c, hx + 7, hy - 3.5f, 6.6f, body.eye, INK );

    // A red flower behind the ear.
    hibiscus( c, hx - 8, hy - 9, 7.2f, 0.3f + body.tail * 0.1f, body.petal, body.heart );

    c.fill( near_arm, INK, 1.9f );
    c.fill( near_arm, skin_light, skin );
    return c.take();
}

Picture crab( float scale, float t, bool king = false, bool dizzy = false ) {
    Canvas c( king ? -34.0f : -30.0f, king ? -50.0f : -40.0f, king ? 34.0f : 30.0f, 5, scale );
    const Color ink = king ? hex( 0x3d1f5c ) : hex( 0x7c2431 ), red = king ? hex( 0xb06be0 ) : hex( 0xff7a5c ), low = king ? hex( 0x7a3db5 ) : hex( 0xe04a4a );
    const float bob = std::sin( t * TURN * 2 ) * 1.2f;
    Shapes legs;
    for ( int i = 0; i < 6; ++i ) {
        const float side = i < 3 ? -1.0f : 1.0f, n = float( i % 3 );
        const float swing = std::sin( ( t + n * 0.33f ) * TURN ) * 2.5f;
        const float x = side * ( 7 + n * 4 );
        legs.push_back( bone( x, -9 + bob, 2.2f, x + side * 5, -6, 1.9f ) );
        legs.push_back( bone( x + side * 5, -6, 1.9f, x + side * 5 + swing, -0.5f, 1.3f ) );
    }
    const float claw = king ? 24.0f : 21.0f;
    const Shapes claws{ bone( -14, -14 + bob, 2.4f, -claw, -20 + bob, 2.4f ), oval( -claw, -24 + bob, 6, 6.5f ), bone( 14, -14 + bob, 2.4f, claw, -20 + bob, 2.4f ),
        oval( claw, -24 + bob, 6, 6.5f ) };
    const Shapes shell{ oval( 0, -13 + bob, 17.5f, 11 ) };
    const float apart = king ? 11.5f : 7.0f; // Of the eyes.
    const Shapes stalks{ bone( 0.5f - apart, -20 + bob, 1.8f, -apart, -27 + bob, 1.8f ), bone( apart - 0.5f, -20 + bob, 1.8f, apart, -27 + bob, 1.8f ) };
    for ( const Shapes* s : Several{ &legs, &claws, &stalks, &shell } ) c.fill( *s, ink, 1.8f );
    c.fill( legs, low );
    c.fill( claws, red, low );
    for ( const float x : { -claw, claw } )
        c.fill( { poly( { { x - 2.4f, -32 + bob }, { x + 2.4f, -32 + bob }, { x, -23 + bob } } ) }, ink );
    c.fill( stalks, red );
    c.fill( shell, king ? hex( 0xc98cf0 ) : hex( 0xff9670 ), low );
    c.fill( { oval( -3, -19 + bob, 9, 2.6f ) }, hex( 0xffd0b0, 170 ), 0, &shell );
    for ( const float x : { -apart, apart } ) {
        if ( dizzy ) c.fill( { oval( x, -28 + bob, 4, 4.5f ) }, WHITE, 1.4f );
        eye( c, x, -28 + bob, 4, dizzy ? 2 : 0, ink );
    }
    c.fill( line( { { -4, -9 + bob }, { 0, ( king ? -11 : -7 ) + bob }, { 4, -9 + bob } }, 1.1f, 1.1f ), ink );
    if ( king ) {
        // Angry eyebrows, and a crown that slips when he is dizzy.
        if ( !dizzy ) c.fill( { bone( -16, -34.5f + bob, 1.3f, -8, -31 + bob, 1.3f ), bone( 16, -34.5f + bob, 1.3f, 8, -31 + bob, 1.3f ) }, ink );
        const float x = dizzy ? 3.0f : 0.0f, y = -22 + bob;
        const Shapes crown{ poly( { { x - 5, y }, { x - 6.5f, y - 10 }, { x - 2.6f, y - 5.5f }, { x, y - 13 }, { x + 2.6f, y - 5.5f }, { x + 6.5f, y - 10 }, { x + 5, y } }, 0.5f ) };
        c.fill( crown, hex( 0x7a4a10 ), 1.2f );
        c.fill( crown, hex( 0xffe873 ), hex( 0xf5ac2e ) );
        c.fill( { oval( x, y - 3, 1.4f, 1.4f ) }, hex( 0xe8305c ) );
    }
    for ( const float x : { -10.0f, 10.0f } ) c.fill( { oval( x, -10.5f + bob, 2.6f, 1.8f ) }, hex( 0xffb0b0, 200 ) );
    return c.take();
}

Picture snake( float scale, float t ) {
    // Looks to the right.
    Canvas c( -40, -34, 50, 5, scale );
    const Color ink = hex( 0x523423 ), light = hex( 0xf2cf8f ), low = hex( 0xd19a58 );
    std::vector<Point> spine;
    for ( int i = 0; i <= 14; ++i ) {
        const float x = -34 + 3.6f * float( i );
        spine.push_back( { x, -8 - 4.5f * std::sin( float( i ) * 0.95f - t * TURN ) * ( 1 - float( i ) / 22 ) } );
    }
    spine.push_back( { 20, -15 } );
    spine.push_back( { 24, -20 } );
    const Shapes trunk = line( spine, 2.6f, 7 );
    const Shapes head{ oval( 28, -22, 10.5f, 8, 6 ) };
    c.fill( line( { { 37, -20 }, { 42, -19.5f } }, 0.9f, 0.9f ), hex( 0xe0455e ) );
    if ( t < 0.5f ) c.fill( { bone( 42, -19.5f, 0.8f, 43.5f, -21.5f, 0.6f ), bone( 42, -19.5f, 0.8f, 43.5f, -17.5f, 0.6f ) }, hex( 0xe0455e ) );
    c.fill( trunk, ink, 1.8f );
    c.fill( head, ink, 1.8f );
    c.fill( trunk, light, low );
    for ( size_t i = 1; i < spine.size() - 1; i += 2 )
        c.fill( { oval( spine[i].x, spine[i].y - 1.5f, 2.9f, 3.6f ) }, hex( 0x8d5533 ), 0, &trunk );
    c.fill( head, hex( 0xf7dca4 ), low );
    c.fill( { oval( 22, -26, 4, 2.6f ) }, hex( 0x8d5533 ), 0, &head );
    eye( c, 30, -24, 4.1f, 0, ink );
    c.fill( line( { { 29, -17.5f }, { 33, -16.6f }, { 37, -18.5f } }, 1, 1 ), ink );
    c.fill( { oval( 26, -18.5f, 2.6f, 1.7f ) }, hex( 0xff9a8a, 190 ) );
    return c.take();
}

Picture pelican( float scale, float t ) {
    Canvas c( -44, -44, 54, 26, scale );
    const Color ink = hex( 0x46362f ), brown = hex( 0x9a7a66 ), low = hex( 0x6f5548 );
    const float flap = std::sin( t * TURN );
    const Shapes tail{ poly( { { -18, -3 }, { -33, -8 }, { -31, 2 } }, 1.5f ) };
    const Shapes trunk{ oval( -3, 0, 19, 11.5f, -4 ) };
    const Shapes neck = line( { { 10, -4 }, { 16, -12 }, { 17, -20 } }, 7, 5.5f );
    const Shapes head{ oval( 19, -22, 8.5f, 7.5f ) };
    const Shapes beak{ poly( { { 24, -23 }, { 45, -13 }, { 43, -10 }, { 22, -14 } }, 1 ) };
    const Shapes pouch{ poly( { { 23, -15 }, { 42, -11 }, { 33, -4 }, { 25, -6 } }, 2 ) };
    const Shapes wing{ poly( { { 6, -4 }, { -10, -4 }, { -25, -4 - flap * 26 }, { -12, -10 - flap * 28 }, { 0, -10 - flap * 18 } }, 3 ) };
    const Shapes feet{ bone( -10, 10, 1.4f, -15, 15, 1.4f ), bone( -5, 11, 1.4f, -10, 16, 1.4f ) };
    for ( const Shapes* s : Several{ &tail, &feet, &trunk, &neck, &pouch, &beak, &head } ) c.fill( *s, ink, 1.8f );
    c.fill( feet, hex( 0xf0a040 ) );
    c.fill( tail, low );
    c.fill( trunk, brown, low );
    c.fill( { oval( 2, 7, 13, 5 ) }, hex( 0xd9c0a4 ), 0, &trunk );
    c.fill( neck, hex( 0xfff4dd ), hex( 0xe9d3ac ) );
    c.fill( pouch, hex( 0xffb866 ), hex( 0xf08d4a ) );
    c.fill( beak, hex( 0xffdd8a ), hex( 0xf5b95c ) );
    c.fill( head, hex( 0xfffbe8 ), hex( 0xffe7a6 ) );
    eye( c, 21, -24, 3.6f, 0, ink );
    c.fill( { oval( 16, -19, 2.6f, 1.8f ) }, hex( 0xff9f8a, 180 ) );
    c.fill( wing, ink, 1.8f );
    c.fill( wing, hex( 0xb8957d ), low );
    return c.take();
}

Picture bat( float scale, float t ) {
    Canvas c( -40, -42, 40, 22, scale );
    const Color ink = hex( 0x33264f ), skin = hex( 0x8d73c9 ), low = hex( 0x65509f );
    const float flap = std::sin( t * TURN ) * 12;
    Shapes wings, ears;
    for ( const float s : { -1.0f, 1.0f } ) {
        wings.push_back( poly( { { s * 7, -8 }, { s * 22, -20 - flap }, { s * 36, -8 - flap }, { s * 29, -6 - flap * 0.6f }, { s * 25, 1 - flap * 0.6f }, { s * 19, -1 }, { s * 13, 5 }, { s * 7, 3 } }, 1.5f ) );
        ears.push_back( poly( { { s * 3, -13 }, { s * 10, -26 }, { s * 13, -9 } }, 1.5f ) );
    }
    const Shapes body{ oval( 0, -3, 13.5f, 12.5f ) };
    for ( const Shapes* s : Several{ &wings, &ears, &body } ) c.fill( *s, ink, 1.8f );
    c.fill( wings, skin, low );
    c.fill( ears, skin );
    c.fill( { poly( { { -5.5f, -14 }, { -9.5f, -22 }, { -11, -12 } } ), poly( { { 5.5f, -14 }, { 9.5f, -22 }, { 11, -12 } } ) }, hex( 0xffa8c0 ) );
    c.fill( body, hex( 0xa68be0 ), low );
    eye( c, -5, -5, 4.2f, 0, ink );
    eye( c, 5, -5, 4.2f, 0, ink );
    c.fill( line( { { -3.5f, 3 }, { 0, 4.6f }, { 3.5f, 3 } }, 1, 1 ), ink );
    c.fill( { poly( { { -2.6f, 4 }, { -0.6f, 4.4f }, { -1.8f, 7.2f } } ), poly( { { 2.6f, 4 }, { 0.6f, 4.4f }, { 1.8f, 7.2f } } ) }, WHITE );
    c.fill( { oval( -9, 1, 2.3f, 1.6f ), oval( 9, 1, 2.3f, 1.6f ) }, hex( 0xffa8c0, 180 ) );
    return c.take();
}

Picture heart( float scale, bool full ) {
    Canvas c( -14, -13, 14, 14, scale );
    const Shapes shape{ oval( -5, -4, 6, 6 ), oval( 5, -4, 6, 6 ), poly( { { -10.2f, -1 }, { 10.2f, -1 }, { 0, 10.5f } }, 0.6f ), oval( 0, -1, 6, 4 ) };
    c.fill( shape, full ? hex( 0x8c1f3f ) : hex( 0x1c2b3a, 130 ), 1.8f );
    c.fill( shape, full ? hex( 0xff7a92 ) : hex( 0xffffff, 60 ), full ? hex( 0xe8305c ) : hex( 0xffffff, 60 ) );
    if ( full ) c.fill( { oval( -6, -6, 2.6f, 1.8f, -30 ) }, hex( 0xffffff, 220 ) );
    return c.take();
}

Picture button( float scale, int kind ) {
    const float r = kind == 3 ? 24.0f : kind == 2 ? 56.0f : kind > 3 ? 42.0f : 50.0f;
    Canvas c( -r - 3, -r - 3, r + 3, r + 3, scale );
    c.fill( { oval( 0, 0, r, r ) }, hex( 0x10303c, 90 ), 2 );
    c.fill( { oval( 0, 0, r, r ) }, hex( 0xffffff, 95 ) );
    const Color sign = hex( 0x12384a, 225 );
    if ( kind == 0 ) c.fill( { poly( { { 14, -20 }, { 14, 20 }, { -20, 0 } }, 4 ) }, sign );
    if ( kind == 1 ) c.fill( { poly( { { -14, -20 }, { -14, 20 }, { 20, 0 } }, 4 ) }, sign );
    if ( kind == 2 ) c.fill( { poly( { { -22, 8 }, { 22, 8 }, { 0, -24 } }, 4 ), bone( -16, 24, 4, 16, 24, 4 ) }, sign );
    if ( kind == 3 ) c.fill( { bone( -6, -8, 3, -6, 8, 3 ), bone( 6, -8, 3, 6, 8, 3 ) }, sign );
    if ( kind == 4 ) {
        // A tongue that goes out.
        const Shapes tongue = line( { { -22, -10 }, { -6, 2 }, { 12, 0 } }, 6, 6 );
        c.fill( tongue, hex( 0xf2607c ) );
        c.fill( { oval( 18, -2, 10, 9 ) }, hex( 0xf2607c ) );
    }
    if ( kind == 5 ) c.fill( { poly( { { -18, -8 }, { 18, -8 }, { 0, 14 } }, 4 ), bone( -16, -18, 3.5f, 16, -18, 3.5f ) }, sign );
    return c.take();
}

} // namespace


void paint_figures( Art& art, float scale ) {
    art.scale = scale;

    // A bigger Yuana wears a golden flower, and a purple one with the long tongue.
    static constexpr Color PETALS[3]{ hex( 0xff5d8f ), hex( 0xffc93c ), hex( 0xb765f0 ) }, HEARTS[3]{ hex( 0xffe07a ), hex( 0xff6f3c ), hex( 0xfff3b0 ) };
    for ( int n = 0; n < 5; ++n ) {
        const int power = n < 3 ? n : n - 2;
        Figure& figure = art.yuana[n];
        const float size = scale * ( n == 1 || n == 2 ? float( BIG_H ) / BODY_H : 1.0f );
        Body calm;
        calm.petal = PETALS[power], calm.heart = HEARTS[power];

        for ( int i = 0; i < SWAY_FRAMES; ++i ) {
            const float t = std::sin( float( i ) / SWAY_FRAMES * TURN );
            Body body = calm;
            body.tail = t;
            body.bob = 0.6f + 0.6f * t;
            body.arm = 6 + 4 * t;
            figure.stand[i] = yuana( size, body );
            if ( i == 0 ) {
                body.eye = 1;
                figure.blink = yuana( size, body );
            }
        }
        for ( int i = 0; i < RUN_FRAMES; ++i ) {
            const float t = float( i ) / RUN_FRAMES;
            Body body = calm;
            body.step = t;
            body.lean = 4;
            body.bob = -std::fabs( std::sin( t * TURN ) ) * 3;
            body.tail = std::sin( t * TURN * 2 ) * 0.7f;
            body.arm = 40 + std::sin( t * TURN ) * 45;
            figure.run[i] = yuana( size, body );
        }

        Body jump = calm;
        jump.air = 1, jump.arm = 72, jump.lean = 2, jump.tail = 1, jump.open_mouth = true;
        figure.jump = yuana( size, jump );
        Body fall = calm;
        fall.air = -1, fall.arm = 80, fall.tail = -1, fall.bob = -2;
        figure.fall = yuana( size, fall );
        Body ouch = calm;
        ouch.air = -1, ouch.arm = 60, ouch.eye = 2, ouch.open_mouth = true, ouch.lean = -4;
        figure.ouch = yuana( size, ouch );
        for ( int i = 0; i < 2; ++i ) {
            Body cheer = calm;
            cheer.arm = i ? 85.0f : 55.0f, cheer.eye = 3, cheer.open_mouth = true, cheer.bob = i ? -3.0f : 0.0f, cheer.tail = i ? 1.0f : -1.0f;
            figure.cheer[i] = yuana( size, cheer );
        }
        Body lick = calm;
        lick.lean = 6, lick.bob = 3, lick.arm = 20, lick.tail = 0.8f, lick.open_mouth = true;
        figure.lick = yuana( size, lick );
    }
    Body portrait;
    portrait.arm = 70, portrait.open_mouth = true, portrait.tail = 0.3f;
    art.portrait = yuana( scale * 4.4f, portrait );

    for ( int end = 0; end < 2; ++end ) {
        Canvas c( -9, -9, 9, 9, scale );
        const float r = end ? 6.5f : 3.4f;
        if ( end ) c.fill( { oval( 0, 0, r, r ) }, hex( 0x8c2f44 ), 1.3f );
        c.fill( { oval( 0, 0, r, r ) }, hex( 0xff9aac ), hex( 0xf2607c ) );
        if ( end ) c.fill( { oval( -1.5f, -2.5f, 2.6f, 1.6f ) }, hex( 0xffd5dc, 220 ) );
        ( end ? art.tongue_end : art.tongue ) = c.take();
    }

    for ( int i = 0; i < 4; ++i ) {
        const float t = float( i ) / 4;
        art.crab[i] = crab( scale, t );
        art.snake[i] = snake( scale, t );
        art.pelican[i] = pelican( scale, t );
        art.bat[i] = bat( scale, t );
        art.king[i] = crab( scale * 2, t, true );
    }

    for ( int i = 0; i < 2; ++i ) art.dizzy_king[i] = crab( scale * 2, float( i ) / 2, true, true );

    {
        // Half a papaya: a long orange boat with dark seeds.
        Canvas c( -22, -22, 22, 22, scale );
        const Shapes skin{ oval( 0, 2, 18, 11.5f, -28 ), oval( -7, 6, 11, 10.5f ) }, flesh{ oval( 0, 1, 15, 8.8f, -28 ), oval( -6.5f, 5, 8.8f, 8 ) };
        const Shapes hollow{ oval( -3, 3, 9, 4.2f, -28 ) };
        c.fill( skin, hex( 0x2f5a2c ), 1.7f );
        c.fill( skin, hex( 0x9bd24f ), hex( 0x4d9a3e ) );
        c.fill( flesh, hex( 0xffb04a ), hex( 0xff7a3c ) );
        c.fill( hollow, hex( 0xffd98a ) );
        for ( int i = 0; i < 6; ++i ) c.fill( { oval( -9 + 2.6f * float( i ), 6.4f - 1.4f * float( i ) + ( i % 2 ? 1.3f : -1.3f ), 1.7f, 1.6f ) }, hex( 0x3a2238 ) );
        art.papaya = c.take();
    }
    {
        // The red fruit of a cactus, with a green crown and little thorns.
        Canvas c( -20, -24, 20, 20, scale );
        const Shapes fruit{ oval( 0, 3, 11.5f, 14 ) };
        Shapes leaves;
        for ( int i = -2; i <= 2; ++i ) leaves.push_back( bone( float( i ) * 2.5f, -9, 2.4f, float( i ) * 5.5f, -17 + std::fabs( float( i ) ) * 1.6f, 0.8f ) );
        c.fill( leaves, INK, 1.4f );
        c.fill( fruit, hex( 0x6e1647 ), 1.7f );
        c.fill( leaves, hex( 0x9be064 ), hex( 0x4aa34a ) );
        c.fill( fruit, hex( 0xff6fae ), hex( 0xc9246f ) );
        c.fill( { oval( -4.5f, -2, 2.6f, 5, 12 ) }, hex( 0xffd3e8, 190 ) );
        for ( const Point p : { Point{ 4, -3 }, Point{ 6, 5 }, Point{ -2, 7 }, Point{ 1, 1.5f }, Point{ -7, 6 }, Point{ 3, 12 } } )
            c.fill( { bone( p.x - 1.5f, p.y + 1.5f, 0.7f, p.x + 1.5f, p.y - 1.5f, 0.7f ) }, hex( 0xfff0b8 ) );
        art.fruit = c.take();
    }
    for ( int i = 0; i < 4; ++i ) {
        // The golden mango shines; the empty one is a place to fill. Small ones for the map.
        const bool empty = i % 2 != 0;
        Canvas c( -26, -26, 26, 26, i < 2 ? scale : scale * 0.55f );
        const Shapes fruit{ oval( 0, 2, 13, 11, 35 ), oval( -3, -1.5f, 10, 9.5f ) }, leaf{ oval( 6, -14, 8, 3.3f, -20 ) };
        if ( empty ) {
            c.fill( fruit, hex( 0x1c2b3a, 130 ), 1.6f );
            c.fill( fruit, hex( 0xffffff, 60 ) );
        } else {
            for ( int n = 0; n < 8; ++n ) {
                const float a = TURN * float( n ) / 8 + 0.2f;
                c.fill( { bone( std::cos( a ) * 17, std::sin( a ) * 17, 1.4f, std::cos( a ) * 22, std::sin( a ) * 22, 0.5f ) }, hex( 0xfff2a0, 210 ) );
            }
            c.fill( fruit, hex( 0x8a5a10 ), 1.8f );
            c.fill( fruit, hex( 0xfff39a ), hex( 0xf0a818 ) );
            c.fill( { oval( -6, -3.5f, 2.8f, 4.6f, 35 ) }, hex( 0xffffff, 235 ) );
            c.fill( leaf, INK, 1.4f );
            c.fill( leaf, hex( 0xc4f26a ), hex( 0x58b04a ) );
        }
        ( i == 0 ? art.gold : i == 1 ? art.no_gold : i == 2 ? art.small_gold : art.no_small_gold ) = c.take();
    }

    {
        Canvas c( -16, -20, 16, 16, scale );
        const Shapes fruit{ oval( 0, 1, 11, 9.5f, 35 ), oval( -2.5f, -2, 8.5f, 8 ) };
        c.fill( { bone( -3, -9, 1.5f, -2, -13, 1.2f ) }, hex( 0x6b4423 ), 0.8f );
        c.fill( fruit, hex( 0x9a3d1c ), 1.7f );
        c.fill( fruit, hex( 0xffd34a ), hex( 0xff7a3c ) );
        c.fill( { oval( 4, 5, 7, 5, 35 ) }, hex( 0xf0463c, 120 ), 0, &fruit );
        c.fill( { oval( -5, -4, 2.6f, 4, 35 ) }, hex( 0xfff6c9, 210 ) );
        const Shapes leaf{ oval( 5, -12.5f, 7, 2.9f, -20 ) };
        c.fill( leaf, INK, 1.4f );
        c.fill( leaf, hex( 0x7ed957 ), hex( 0x3fa64c ) );
        art.mango = c.take();
    }
    for ( int i = 0; i < 4; ++i ) {
        // For the game, and small ones for the map.
        const bool empty = i % 2 != 0;
        Canvas c( -22, -22, 22, 22, i < 2 ? scale : scale * 0.6f );
        if ( empty ) {
            Shapes petals;
            for ( int n = 0; n < 5; ++n ) {
                const float a = -0.3f + TURN * float( n ) / 5;
                petals.push_back( oval( std::cos( a ) * 9, std::sin( a ) * 9, 8.4f, 6.8f, a * 57.29578f ) );
            }
            c.fill( petals, hex( 0x1c2b3a, 130 ), 1.6f );
            c.fill( petals, hex( 0xffffff, 60 ) );
        } else hibiscus( c, 0, 0, 16.5f, -0.3f, hex( 0xff6f9c ), hex( 0xffe07a ) );
        ( i == 0 ? art.flower : i == 1 ? art.no_flower : i == 2 ? art.small_flower : art.no_small_flower ) = c.take();
    }
    art.heart = heart( scale, true );
    art.no_heart = heart( scale, false );

    {
        Canvas c( -10, -10, 10, 10, scale );
        std::vector<Point> points;
        for ( int i = 0; i < 10; ++i ) {
            const float a = TURN * float( i ) / 10 - TURN / 4, r = i % 2 ? 3.2f : 8.0f;
            points.push_back( { std::cos( a ) * r, std::sin( a ) * r } );
        }
        c.fill( { poly( points, 0.8f ) }, hex( 0xffe45c ), hex( 0xffb02e ) );
        art.star = c.take();
    }
    {
        Canvas c( -10, -10, 10, 10, scale );
        c.fill( { oval( 0, 0, 8, 8 ) }, hex( 0xfffaf0, 190 ) );
        art.puff = c.take();
    }
    {
        Canvas c( -9, -7, 9, 7, scale );
        c.fill( { oval( 0, 0, 7, 4.5f, 20 ) }, hex( 0xff86ac ), hex( 0xe34a7c ) );
        art.petal = c.take();
    }
    {
        Canvas c( -9, -9, 9, 9, scale );
        const Shapes stone{ poly( { { -6, -3 }, { 1, -7 }, { 7, -1 }, { 3, 6 }, { -5, 5 } }, 1 ) };
        c.fill( stone, hex( 0x5b2f1c ), 1.4f );
        c.fill( stone, hex( 0xffd08a ), hex( 0xd98b4a ) );
        art.crumb = c.take();
    }

    for ( int i = 0; i < 2; ++i ) {
        // The parasol sinks a little when it throws. The place is the middle below.
        const float low = i ? 9.0f : 0.0f;
        Canvas c( -40, -56, 40, 3, scale );
        const Color ink = hex( 0x7a3140 );
        const Shapes pole{ bone( 0, 0, 2, 0, -36 + low, 2 ) };
        const float edge = -24 + low;
        const Shapes roof{ poly( { { -34, edge }, { -29, edge - 11 }, { -17, edge - 19 }, { 0, edge - 22 }, { 17, edge - 19 }, { 29, edge - 11 }, { 34, edge } }, 1.5f ) };
        c.fill( pole, ink, 1.4f );
        c.fill( pole, hex( 0xf5e6c8 ) );
        c.fill( roof, ink, 1.9f );
        c.fill( roof, hex( 0xff6b6b ), hex( 0xe34d5c ) );
        for ( int n = -1; n < 2; n += 2 ) {
            const float s = float( n );
            c.fill( { poly( { { s * 8, edge + 2 }, { s * 22, edge + 2 }, { s * 14, edge - 19 }, { s * 3, edge - 24 } } ) }, hex( 0xfff6e0 ), hex( 0xf3dfb8 ), 0, &roof );
        }
        c.fill( { oval( 0, edge - 24, 3, 2.6f ) }, ink, 1 );
        c.fill( { oval( 0, edge - 24, 3, 2.6f ) }, hex( 0xffd95e ) );
        art.parasol[i] = c.take();
    }

    for ( int raised = 0; raised < 2; ++raised ) {
        for ( int i = 0; i < 2; ++i ) {
            // Aruba blue with a yellow band once Yuana was here.
            Canvas c( -8, -78, 52, 3, scale );
            const float w = i ? 3.0f : -3.0f, down = raised ? 0.0f : 30.0f;
            const Shapes pole{ bone( 0, 0, 2.2f, 0, -72, 2 ) };
            const Shapes cloth{ poly( { { 2, -70 + down }, { 22, -70 + down + w }, { 44, -68 + down - w }, { 44, -44 + down - w }, { 22, -44 + down + w }, { 2, -44 + down } }, 1 ) };
            c.fill( pole, hex( 0x5b4632 ), 1.3f );
            c.fill( cloth, hex( 0x1d3f66 ), 1.6f );
            c.fill( pole, hex( 0xf0d9b0 ) );
            c.fill( cloth, raised ? hex( 0x55b4f2 ) : hex( 0xc9ced6 ), raised ? hex( 0x2f8fdc ) : hex( 0xa3abb7 ) );
            if ( raised ) {
                c.fill( { bone( 0, -51 + down, 1.6f, 22, -51 + down + w, 1.6f ), bone( 22, -51 + down + w, 1.6f, 46, -51 + down - w, 1.6f ) }, hex( 0xffe14d ), 0, &cloth );
                std::vector<Point> star;
                for ( int n = 0; n < 8; ++n ) {
                    const float a = TURN * float( n ) / 8, r = n % 2 ? 2.2f : 6.0f;
                    star.push_back( { 12 + std::cos( a ) * r, -61 + down + w * 0.4f + std::sin( a ) * r } );
                }
                c.fill( { poly( star ) }, WHITE, 1 );
                c.fill( { poly( star ) }, hex( 0xe23b3b ) );
            }
            ( raised ? art.raised_flag : art.flag )[i] = c.take();
        }
    }

    for ( int i = 0; i < 2; ++i ) {
        // One tile wide, the corner is the place.
        Canvas c( 0, -2, 48, 18, scale );
        const Shapes wood{ poly( { { 0, 1 }, { 48, 1 }, { 48, 12 }, { 0, 12 } } ) };
        c.fill( { poly( { { -2, -1.5f }, { 50, -1.5f }, { 50, 14 }, { -2, 14 } } ) }, hex( 0x5e3b22 ) );
        c.fill( wood, i ? hex( 0xf0d6a4 ) : hex( 0xe0a765 ), i ? hex( 0xc9a26a ) : hex( 0xb8773f ) );
        c.fill( { bone( 3, 5, 0.6f, 20, 5.5f, 0.6f ), bone( 26, 8, 0.6f, 45, 7.5f, 0.6f ) }, hex( 0x8a5730, 170 ) );
        c.fill( { bone( 0, -2, 0.9f, 0, 14, 0.9f ) }, hex( 0x5e3b22 ) );
        if ( i ) c.fill( line( { { 20, -1 }, { 25, 4 }, { 22, 8 }, { 27, 13 } }, 1.1f, 0.8f ), hex( 0x5e3b22 ) );
        else c.fill( { oval( 5, 6.5f, 1.3f, 1.3f ), oval( 43, 6.5f, 1.3f, 1.3f ) }, hex( 0x6b4423 ) );
        ( i ? art.loose : art.plank ) = c.take();
    }
    for ( int i = 0; i < 2; ++i ) {
        // A surfboard goes sideways, a raft goes up and down.
        Canvas c( -4, -4, 100, 24, scale );
        if ( i ) {
            const Shapes logs{ bone( 5, 6, 6, 91, 6, 6 ) };
            c.fill( logs, hex( 0x5e3b22 ), 1.8f );
            c.fill( logs, hex( 0xf2c887 ), hex( 0xbf8149 ) );
            for ( const float x : { 18.0f, 78.0f } ) c.fill( { bone( x, 0, 2, x, 12, 2 ) }, hex( 0xfff2d6 ) );
        } else {
            const Shapes board{ poly( { { 2, 5 }, { 16, 1.5f }, { 82, 1.5f }, { 96, 4 }, { 80, 11.5f }, { 16, 11.5f } }, 1.5f ) };
            c.fill( { poly( { { 14, 11 }, { 24, 11 }, { 13, 20 } }, 1 ) }, hex( 0x1e4f63 ), 1.2f );
            c.fill( board, hex( 0x1e4f63 ), 1.8f );
            c.fill( board, hex( 0xffffff ), hex( 0xc8f0f2 ) );
            c.fill( { bone( 0, 6.4f, 1.6f, 100, 6, 1.6f ) }, hex( 0xff6f7d ), 0, &board );
            c.fill( { bone( 0, 9.4f, 0.9f, 100, 9, 0.9f ) }, hex( 0x2fb6c4 ), 0, &board );
        }
        ( i ? art.lift : art.boat ) = c.take();
    }

    art.button_left = button( scale, 0 );
    art.button_right = button( scale, 1 );
    art.button_jump = button( scale, 2 );
    art.button_pause = button( scale, 3 );
    art.button_tongue = button( scale, 4 );
    art.button_down = button( scale, 5 );
}

} // namespace yuana
