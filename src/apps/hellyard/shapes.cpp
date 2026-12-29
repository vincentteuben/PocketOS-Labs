//
//  PocketOS Labs - HELLYARD - everything that is not a wall
//

// Includes
#include "shapes.h"

namespace hellyard {

uint32_t Mesh::corner( V3 at, V3 normal ) {
    corners.push_back( { at, normal } );
    return uint32_t( corners.size() - 1 );
}

void Mesh::done() {
    reach = 0;
    for ( const Corner& c : corners ) reach = std::max( reach, size_of( c.at ) );
}

void Mesh::box( V3 m, V3 h, float round ) {
    round = std::min( round, std::min( h.x, std::min( h.y, h.z ) ) * .9f );
    // Each of the eight corners has a point for each of its three sides.
    uint32_t p[8][3];
    for ( int i = 0; i < 8; ++i ) {
        const V3 s{ i & 1 ? 1.f : -1.f, i & 2 ? 1.f : -1.f, i & 4 ? 1.f : -1.f };
        const V3 in = h - V3{ round, round, round };
        p[i][0] = corner( m + s * V3{ h.x, in.y, in.z }, { s.x, 0, 0 } );
        p[i][1] = corner( m + s * V3{ in.x, h.y, in.z }, { 0, s.y, 0 } );
        p[i][2] = corner( m + s * V3{ in.x, in.y, h.z }, { 0, 0, s.z } );
    }
    static constexpr int SIDES[3][4]{ { 0, 2, 6, 4 }, { 0, 1, 5, 4 }, { 0, 1, 3, 2 } };
    for ( int axis = 0; axis < 3; ++axis )
        for ( int plus = 0; plus < 2; ++plus ) {
            const int* q = SIDES[axis];
            const int o = plus << axis;
            quad( p[q[0] + o][axis], p[q[1] + o][axis], p[q[2] + o][axis], p[q[3] + o][axis] );
        }
    if ( round <= 0 ) return;
    for ( int axis = 0; axis < 3; ++axis ) { // The edges along this axis.
        const int b = ( axis + 1 ) % 3, c = ( axis + 2 ) % 3;
        for ( int i = 0; i < 4; ++i ) {
            const int one = ( i & 1 ) << b | ( i >> 1 ) << c, other = one | 1 << axis;
            quad( p[one][b], p[other][b], p[other][c], p[one][c] );
        }
    }
    for ( auto& i : p ) face( i[0], i[1], i[2] );
}

void Mesh::turned( V3 a, V3 b, const std::vector<Ring>& rings, int sides ) {
    const V3 axis = unit( b - a ), side = unit( cross( axis, std::fabs( axis.y ) < .9f ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 } ) ), over = cross( axis, side );
    const float length = size_of( b - a );
    const auto ring = [&]( const Ring& r, float out, float ahead ) {
        const uint32_t first = uint32_t( corners.size() );
        for ( int i = 0; i < sides; ++i ) {
            const float t = float( i ) * 6.2831853f / float( sides );
            const V3 way = side * std::cos( t ) + over * std::sin( t );
            corner( a + axis * ( r.at * length ) + way * r.r, unit( way * out + axis * ahead ) );
        }
        return first;
    };
    for ( size_t i = 0; i + 1 < rings.size(); ++i ) {
        const float rise = ( rings[i + 1].at - rings[i].at ) * length, wider = rings[i + 1].r - rings[i].r;
        if ( rise == 0 && wider == 0 ) continue;
        const uint32_t one = ring( rings[i], std::fabs( rise ) + 1e-5f, -wider ), two = ring( rings[i + 1], std::fabs( rise ) + 1e-5f, -wider );
        for ( int k = 0; k < sides; ++k ) {
            const uint32_t n = uint32_t( ( k + 1 ) % sides ), u = uint32_t( k );
            if ( rings[i].r > 0 ) face( one + u, one + n, two + n );
            if ( rings[i + 1].r > 0 ) face( one + u, two + n, two + u );
        }
    }
    for ( const bool end : { false, true } ) {
        const Ring& r = end ? rings.back() : rings.front();
        if ( r.r <= 0 ) continue;
        const uint32_t first = ring( r, 0, end ? 1.f : -1.f );
        for ( int k = 1; k + 1 < sides; ++k ) face( first, first + uint32_t( k ), first + uint32_t( k + 1 ) );
    }
}

void Mesh::ball( V3 m, V3 size, int sides, int rings ) {
    const uint32_t first = uint32_t( corners.size() );
    for ( int y = 0; y <= rings; ++y )
        for ( int x = 0; x < sides; ++x ) {
            const float up = float( y ) * 3.1415927f / float( rings ), t = float( x ) * 6.2831853f / float( sides );
            const V3 n{ std::sin( up ) * std::cos( t ), -std::cos( up ), std::sin( up ) * std::sin( t ) };
            corner( m + n * size, unit( { n.x / size.x, n.y / size.y, n.z / size.z } ) );
        }
    for ( int y = 0; y < rings; ++y )
        for ( int x = 0; x < sides; ++x ) {
            const uint32_t a = first + uint32_t( y * sides + x ), b = first + uint32_t( y * sides + ( x + 1 ) % sides ), s = uint32_t( sides );
            if ( y ) face( a, b, b + s );
            if ( y + 1 < rings ) face( a, b + s, a + s );
        }
}

void Mesh::pipe( const std::vector<V3>& points, float r, int sides ) {
    uint32_t before = 0;
    V3 side{};
    for ( size_t i = 0; i < points.size(); ++i ) {
        const V3 way = unit( points[std::min( i + 1, points.size() - 1 )] - points[i ? i - 1 : 0] );
        if ( !i ) side = unit( cross( way, std::fabs( way.y ) < .9f ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 } ) );
        side = unit( side - way * dot( side, way ) );
        const V3 over = cross( way, side );
        const uint32_t first = uint32_t( corners.size() );
        for ( int k = 0; k < sides; ++k ) {
            const float t = float( k ) * 6.2831853f / float( sides );
            const V3 n = side * std::cos( t ) + over * std::sin( t );
            corner( points[i] + n * r, n );
        }
        if ( i )
            for ( int k = 0; k < sides; ++k ) {
                const uint32_t u = uint32_t( k ), n = uint32_t( ( k + 1 ) % sides );
                quad( before + u, before + n, first + n, first + u );
            }
        before = first;
    }
}

void Mesh::hoop( V3 m, V3 axis, float r, float thick, int around, int sides ) {
    axis = unit( axis );
    const V3 side = unit( cross( axis, std::fabs( axis.y ) < .9f ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 } ) ), over = cross( axis, side );
    std::vector<V3> points;
    for ( int i = 0; i <= around; ++i ) {
        const float t = float( i ) * 6.2831853f / float( around );
        points.push_back( m + side * ( std::cos( t ) * r ) + over * ( std::sin( t ) * r ) );
    }
    pipe( points, thick, sides );
}

void Mesh::plate( const std::vector<Flat>& outline, float x0, float x1, float round ) {
    V3 middle{};
    const size_t n = outline.size();
    for ( const Flat& p : outline ) middle += V3{ 0, p.y, p.z } * ( 1.f / float( n ) );
    std::vector<V3> outer, inner, ways;
    for ( size_t i = 0; i < n; ++i ) {
        const V3 p{ 0, outline[i].y, outline[i].z }, q{ 0, outline[( i + 1 ) % n].y, outline[( i + 1 ) % n].z };
        V3 way = unit( cross( { 1, 0, 0 }, q - p ) );
        if ( dot( way, ( p + q ) * .5f - middle ) < 0 ) way = way * -1;
        ways.push_back( way );
        outer.push_back( p );
    }
    for ( size_t i = 0; i < n; ++i ) inner.push_back( outer[i] - unit( ways[i] + ways[( i + n - 1 ) % n] ) * ( round * 1.2f ) );
    for ( size_t i = 0; i < n; ++i ) {
        const size_t k = ( i + 1 ) % n;
        const V3 w = ways[i], r{ round, 0, 0 }, a0{ x0, 0, 0 }, a1{ x1, 0, 0 };
        const uint32_t s0 = corner( outer[i] + a0 + r, w ), s1 = corner( outer[k] + a0 + r, w ), s2 = corner( outer[k] + a1 - r, w ), s3 = corner( outer[i] + a1 - r, w );
        quad( s0, s1, s2, s3 );
        quad( s0, s1, corner( inner[k] + a0, { -1, 0, 0 } ), corner( inner[i] + a0, { -1, 0, 0 } ) );
        quad( s3, s2, corner( inner[k] + a1, { 1, 0, 0 } ), corner( inner[i] + a1, { 1, 0, 0 } ) );
    }
    for ( const float x : { x0, x1 } ) {
        const uint32_t first = uint32_t( corners.size() );
        for ( const V3& p : inner ) corner( p + V3{ x, 0, 0 }, { x == x0 ? -1.f : 1.f, 0, 0 } );
        for ( uint32_t k = 1; k + 1 < n; ++k ) face( first, first + k, first + k + 1 );
    }
}

void Mesh::spike( V3 from, V3 to, float r, int sides ) { turned( from, to, { { 0, r }, { .6f, r * .55f }, { 1, 0 } }, sides ); }

void Mesh::add( const Mesh& o, const Frame& at, V3 size ) {
    const uint32_t first = uint32_t( corners.size() );
    for ( const Corner& c : o.corners ) corners.push_back( { at.out( c.at * size ), unit( at.turn( V3{ c.normal.x / size.x, c.normal.y / size.y, c.normal.z / size.z } ) ) } );
    for ( const Face& f : o.faces ) faces.push_back( { f.a + first, f.b + first, f.c + first, f.paint, f.shine } );
}


namespace {

void hailstorm( Shapes& s ) {
    Mesh& m = s.weapon[Hailstorm];
    // Two barrels with a rib between them.
    for ( const float x : { -.021f, .021f } ) {
        m.with( Steel, 90 ).turned( { x, .062f, .08f }, { x, .062f, .74f }, { { 0, .0225f }, { .05f, .0225f }, { .06f, .0195f }, { .93f, .018f }, { .935f, .0215f }, { .99f, .0225f }, { 1, .021f }, { 1, .0145f } }, 14 );
        m.with( Black, 0 ).turned( { x, .062f, .70f }, { x, .062f, .7395f }, { { 0, .001f }, { 1, .0145f } }, 14 );
    }
    m.with( Dark, 60 ).box( { 0, .078f, .40f }, { .006f, .006f, .32f }, .002f );
    for ( int i = 0; i < 9; ++i ) m.with( Steel, 70 ).box( { 0, .086f, .12f + .07f * float( i ) }, { .0075f, .003f, .012f }, .001f );
    m.with( Gold, 100 ).ball( { 0, .095f, .715f }, { .006f, .006f, .006f }, 8, 5 );
    // The receiver, engraved, with gold lines.
    m.with( SteelLight, 85 ).plate( { { -.10f, .012f }, { -.08f, .082f }, { .02f, .094f }, { .10f, .086f }, { .10f, .022f }, { .0f, .008f } }, -.037f, .037f, .009f );
    for ( const float x : { -.0375f, .0375f } ) {
        m.with( Gold, 95 ).hoop( { x, .053f, .025f }, { 1, 0, 0 }, .021f, .0022f, 18, 5 );
        m.with( Gold, 95 ).box( { x, .076f, .01f }, { .0012f, .0016f, .075f } );
        m.with( Gold, 95 ).box( { x, .026f, .03f }, { .0012f, .0016f, .06f } );
        m.with( Gold, 95 ).spike( { x, .053f, .025f }, { x * 1.06f, .066f, .025f }, .006f, 5 );
        for ( const float z : { -.06f, .085f } ) m.with( Dark, 80 ).turned( { x * .97f, .05f, z }, { x * 1.07f, .05f, z }, { { 0, .008f }, { .7f, .008f }, { 1, .005f } }, 8 );
    }
    m.with( Dark, 70 ).box( { 0, .099f, -.03f }, { .009f, .008f, .028f }, .003f );
    // Four shells on its side, ready to load.
    for ( int i = 0; i < 4; ++i ) {
        const float z = -.035f + .027f * float( i );
        m.with( Red, 60 ).tube( { -.05f, .032f, z }, { -.05f, .084f, z }, .0105f, .0105f, 9 );
        m.with( Brass, 95 ).turned( { -.05f, .018f, z }, { -.05f, .034f, z }, { { 0, .0125f }, { .2f, .0125f }, { .25f, .011f }, { 1, .011f } }, 9 );
    }
    m.with( Rubber, 10 ).box( { -.049f, .05f, .005f }, { .0055f, .011f, .058f }, .003f );
    // The stock and the grip of old kwihi wood.
    m.with( Wood, 55 ).plate( { { -.07f, .016f }, { -.09f, .074f }, { -.17f, .062f }, { -.21f, .035f }, { -.17f, -.004f } }, -.026f, .026f, .012f );
    m.plate( { { -.17f, .06f }, { -.42f, .052f }, { -.425f, -.075f }, { -.33f, -.058f }, { -.17f, .002f } }, -.024f, .024f, .012f );
    m.with( WoodLight, 60 ).plate( { { -.24f, .045f }, { -.40f, .038f }, { -.402f, -.045f }, { -.335f, -.034f }, { -.24f, .008f } }, -.0258f, .0258f, .006f );
    m.with( Rubber, 5 ).plate( { { -.42f, .055f }, { -.445f, .055f }, { -.45f, -.08f }, { -.424f, -.08f } }, -.026f, .026f, .006f );
    m.with( Gold, 90 ).plate( { { -.413f, .054f }, { -.421f, .054f }, { -.426f, -.077f }, { -.418f, -.077f } }, -.0263f, .0263f, .001f );
    // Trigger and guard.
    m.with( Dark, 70 ).pipe( { { 0, .012f, .045f }, { 0, -.014f, .04f }, { 0, -.03f, .015f }, { 0, -.03f, -.02f }, { 0, -.012f, -.045f }, { 0, .012f, -.055f } }, .004f, 6 );
    m.with( Gold, 90 ).pipe( { { 0, .012f, .005f }, { 0, -.006f, .009f }, { 0, -.016f, .002f } }, .0035f, 6 );
    m.with( Dark, 60 ).tube( { 0, .028f, .10f }, { 0, .028f, .60f }, .016f, .016f, 10 );
    m.with( SteelLight, 90 ).turned( { 0, .028f, .60f }, { 0, .028f, .635f }, { { 0, .019f }, { .5f, .021f }, { .8f, .019f }, { 1, .011f } }, 12 );
    m.with( Steel, 80 ).box( { 0, .045f, .615f }, { .042f, .024f, .008f }, .005f );
    // The part that slides when it loads.
    std::vector<Mesh::Ring> ribs{ { 0, .022f }, { .03f, .031f } };
    for ( int i = 0; i < 9; ++i ) ribs.push_back( { .08f + .1f * float( i ), .033f } ), ribs.push_back( { .105f + .1f * float( i ), .029f } ), ribs.push_back( { .13f + .1f * float( i ), .033f } );
    ribs.push_back( { .97f, .031f } ), ribs.push_back( { 1, .022f } );
    s.pump.with( WoodLight, 55 ).turned( { 0, .026f, .27f }, { 0, .026f, .47f }, ribs, 12 );
    s.muzzle[Hailstorm] = { 0, .062f, .76f }, s.left_hand[Hailstorm] = { 0, .0f, .37f };
}

void rattler( Shapes& s ) {
    Mesh& m = s.weapon[Rattler];
    // The motor housing.
    m.with( Steel, 70 ).turned( { 0, .03f, -.22f }, { 0, .03f, .16f }, { { 0, .035f }, { .04f, .058f }, { .3f, .062f }, { .31f, .055f }, { .36f, .055f }, { .37f, .066f }, { .9f, .066f }, { .95f, .058f }, { 1, .058f } }, 18 );
    m.with( Orange, 60 ).turned( { 0, .03f, .1f }, { 0, .03f, .155f }, { { 0, .067f }, { .1f, .0695f }, { .9f, .0695f }, { 1, .067f } }, 18 );
    for ( int i = 0; i < 12; ++i ) {
        const float t = float( i ) * .5236f;
        m.with( Black, 10 ).box( { std::cos( t ) * .062f, .03f + std::sin( t ) * .062f, -.13f }, { .004f + .004f * std::fabs( std::cos( t ) ), .004f + .004f * std::fabs( std::sin( t ) ), .022f } );
        m.with( Chrome, 90 ).ball( { std::cos( t + .2f ) * .0675f, .03f + std::sin( t + .2f ) * .0675f, .075f }, { .005f, .005f, .005f }, 6, 4 );
    }
    m.with( Dark, 60 ).box( { 0, .1f, -.02f }, { .03f, .014f, .13f }, .006f );
    // The handle on top, with a rubber hold.
    m.with( Dark, 70 ).pipe( { { 0, .105f, -.11f }, { 0, .15f, -.105f }, { 0, .168f, -.08f }, { 0, .168f, .04f }, { 0, .15f, .065f }, { 0, .105f, .07f } }, .0085f, 8 );
    std::vector<Mesh::Ring> grip{ { 0, .010f } };
    for ( int i = 0; i < 8; ++i ) grip.push_back( { .05f + .12f * float( i ), .0145f } ), grip.push_back( { .11f + .12f * float( i ), .0145f } ), grip.push_back( { .13f + .12f * float( i ), .0115f } );
    grip.push_back( { 1, .010f } );
    m.with( Rubber, 15 ).turned( { 0, .168f, -.075f }, { 0, .168f, .035f }, grip, 10 );
    // The drum with bullets, and the belt that goes in.
    m.with( Olive, 35 ).turned( { -.085f, -.075f, -.03f }, { .085f, -.075f, -.03f }, { { 0, .05f }, { .06f, .078f }, { .3f, .08f }, { .31f, .074f }, { .36f, .074f }, { .37f, .08f }, { .63f, .08f }, { .64f, .074f }, { .69f, .074f }, { .7f, .08f }, { .94f, .078f }, { 1, .05f } }, 18 );
    m.with( Yellow, 40 ).turned( { -.012f, -.075f, -.03f }, { .012f, -.075f, -.03f }, { { 0, .0815f }, { 1, .0815f } }, 18 );
    m.with( Dark, 70 ).turned( { -.095f, -.075f, -.03f }, { -.084f, -.075f, -.03f }, { { 0, .018f }, { .5f, .026f }, { 1, .026f } }, 10 );
    for ( int i = 0; i < 11; ++i ) {
        const float t = float( i ) / 10, a = -2.45f + t * 2.6f;
        const V3 p{ -.062f - .034f * std::cos( a * .9f ), -.03f + .062f * std::sin( a ) + .035f * t, .005f };
        m.with( Brass, 100 ).turned( { p.x, p.y, p.z - .05f }, { p.x, p.y, p.z + .02f }, { { 0, .0082f }, { .1f, .0082f }, { .14f, .0070f }, { 1, .0070f } }, 7 );
        m.with( Copper, 95 ).spike( { p.x, p.y, p.z + .02f }, { p.x, p.y, p.z + .048f }, .0062f, 7 );
        m.with( Dark, 40 ).box( { p.x, p.y, p.z - .02f }, { .010f, .010f, .006f }, .003f );
    }
    // Back end: grip, cables, a small screen.
    m.with( Rubber, 15 ).plate( { { -.245f, -.01f }, { -.195f, -.012f }, { -.215f, -.115f }, { -.262f, -.108f } }, -.019f, .019f, .009f );
    m.with( Red, 60 ).box( { 0, -.026f, -.188f }, { .006f, .012f, .006f }, .003f );
    m.with( Rubber, 25 ).pipe( { { .05f, .055f, -.17f }, { .085f, .06f, -.12f }, { .092f, .03f, -.05f }, { .09f, -.02f, -.03f } }, .0085f, 7 );
    m.with( RedDark, 25 ).pipe( { { .04f, .075f, -.17f }, { .078f, .085f, -.1f }, { .082f, .06f, -.02f }, { .06f, .05f, .03f } }, .0055f, 6 );
    m.with( Dark, 60 ).box( { .018f, .122f, -.045f }, { .02f, .012f, .028f }, .004f );
    m.with( GlowGreen, 0 ).box( { .018f, .1345f, -.045f }, { .014f, .0006f, .02f } );
    // The barrels turn on their own.
    Mesh& b = s.barrels;
    for ( int i = 0; i < 6; ++i ) {
        const float t = float( i ) * 1.0471976f;
        const V3 p{ std::cos( t ) * .036f, std::sin( t ) * .036f, 0 };
        b.with( Steel, 95 ).turned( p + V3{ 0, 0, .14f }, p + V3{ 0, 0, .66f }, { { 0, .0125f }, { .94f, .0115f }, { .945f, .0135f }, { 1, .0135f }, { 1, .0075f } }, 9 );
        b.with( Black, 0 ).turned( p + V3{ 0, 0, .64f }, p + V3{ 0, 0, .6598f }, { { 0, .001f }, { 1, .0075f } }, 9 );
    }
    for ( const float z : { .16f, .37f, .615f } ) b.with( Dark, 80 ).turned( { 0, 0, z }, { 0, 0, z + .024f }, { { 0, .047f }, { .15f, .053f }, { .85f, .053f }, { 1, .047f } }, 18 );
    b.with( Chrome, 90 ).tube( { 0, 0, .15f }, { 0, 0, .64f }, .012f, .012f, 8 );
    b.with( Orange, 60 ).turned( { 0, 0, .64f }, { 0, 0, .668f }, { { 0, .018f }, { .6f, .016f }, { 1, .004f } }, 10 );
    s.muzzle[Rattler] = { 0, .066f, .69f }, s.left_hand[Rattler] = { 0, .168f, -.02f };
}

void rocket( Shapes& s ) {
    Mesh& m = s.weapon[Rocket];
    // The pipe: wide at the back where the flames come out.
    m.with( Olive, 45 ).turned( { 0, .07f, -.40f }, { 0, .07f, .52f }, { { 0, .088f }, { .03f, .09f }, { .10f, .062f }, { .12f, .058f }, { .95f, .058f }, { .955f, .066f }, { 1, .068f }, { 1, .053f } }, 20 );
    m.with( Black, 0 ).turned( { 0, .07f, .30f }, { 0, .07f, .5199f }, { { 0, .001f }, { .02f, .053f }, { 1, .0531f } }, 20 );
    m.with( Black, 0 ).turned( { 0, .07f, -.4004f }, { 0, .07f, -.38f }, { { 0, .078f }, { 1, .05f } }, 20 );
    for ( const float z : { -.24f, -.02f, .33f } ) m.with( Dark, 75 ).turned( { 0, .07f, z }, { 0, .07f, z + .03f }, { { 0, .0585f }, { .12f, .0635f }, { .88f, .0635f }, { 1, .0585f } }, 20 );
    m.with( Yellow, 45 ).turned( { 0, .07f, .39f }, { 0, .07f, .412f }, { { 0, .0587f }, { 1, .0587f } }, 20 );
    m.with( Yellow, 45 ).turned( { 0, .07f, .425f }, { 0, .07f, .433f }, { { 0, .0587f }, { 1, .0587f } }, 20 );
    // A shield against the heat, with holes.
    m.with( Dark, 55 ).turned( { 0, .07f, .04f }, { 0, .07f, .30f }, { { 0, .060f }, { .04f, .0665f }, { .96f, .0665f }, { 1, .060f } }, 20 );
    for ( int i = 0; i < 5; ++i )
        for ( const float t : { .35f, 1.05f, 2.09f, 2.79f } ) {
            const V3 out{ std::cos( t ), std::sin( t ), 0 }, p = V3{ 0, .07f, .075f + .047f * float( i ) } + out * .0655f;
            m.with( Olive, 20 ).turned( p, p + out * .0025f, { { 0, .0135f }, { 1, .0125f } }, 9 );
        }
    // Sight with a red eye.
    m.with( Dark, 60 ).box( { -.028f, .158f, .0f }, { .02f, .022f, .062f }, .006f );
    m.with( Steel, 80 ).box( { -.02f, .133f, .0f }, { .01f, .008f, .035f }, .002f );
    m.with( Black, 90 ).turned( { -.028f, .162f, .06f }, { -.028f, .162f, .08f }, { { 0, .015f }, { 1, .017f } }, 12 );
    m.with( GlowRed, 0 ).turned( { -.028f, .162f, .079f }, { -.028f, .162f, .0815f }, { { 0, .013f }, { 1, .011f } }, 12 );
    m.with( Glass, 100 ).turned( { -.028f, .162f, -.066f }, { -.028f, .162f, -.0615f }, { { 0, .012f }, { 1, .014f } }, 12 );
    m.with( GlowOrange, 0 ).box( { -.028f, .1805f, -.03f }, { .007f, .001f, .004f } );
    m.with( GlowGreen, 0 ).box( { -.028f, .1805f, -.012f }, { .007f, .001f, .004f } );
    // Grips.
    m.with( Rubber, 15 ).plate( { { -.03f, .02f }, { .02f, .02f }, { .0f, -.095f }, { -.048f, -.088f } }, -.019f, .019f, .009f );
    m.with( Dark, 70 ).pipe( { { 0, .015f, .07f }, { 0, -.02f, .065f }, { 0, -.034f, .04f }, { 0, -.034f, .012f } }, .004f, 6 );
    m.with( Red, 70 ).box( { 0, -.004f, .032f }, { .005f, .013f, .005f }, .002f );
    m.with( Rubber, 15 ).turned( { 0, .015f, .26f }, { 0, -.075f, .25f }, { { 0, .018f }, { .2f, .022f }, { .5f, .019f }, { .8f, .022f }, { 1, .018f } }, 10 );
    m.with( Olive, 40 ).box( { 0, .014f, .255f }, { .024f, .01f, .035f }, .005f );
    m.with( Rubber, 30 ).pipe( { { .045f, .03f, -.18f }, { .075f, .015f, -.1f }, { .07f, .02f, .0f }, { .04f, .025f, .05f } }, .007f, 7 );
    // One red stripe for every wall that it took down.
    for ( const float x : { -1.f, 1.f } )
        for ( int i = 0; i < 5; ++i ) m.with( i < 4 ? RedDark : White, 40 ).box( { x * .0535f, .07f, -.18f + .022f * float( i ) }, { .0042f, .022f, .005f }, .001f );
    s.muzzle[Rocket] = { 0, .07f, .56f }, s.left_hand[Rocket] = { 0, -.03f, .25f };
    // What lies ready in it.
    s.warhead.with( Red, 70 ).turned( { 0, .07f, .40f }, { 0, .07f, .60f }, { { 0, .042f }, { .45f, .046f }, { .52f, .049f }, { .7f, .043f }, { .88f, .026f }, { .97f, .010f }, { 1, 0 } }, 16 );
    s.warhead.with( White, 60 ).turned( { 0, .07f, .472f }, { 0, .07f, .492f }, { { 0, .0475f }, { 1, .0492f } }, 16 );
    s.warhead.with( Gold, 95 ).ball( { 0, .07f, .598f }, { .008f, .008f, .008f }, 8, 5 );
}

void bolt( Shapes& s ) {
    Mesh& m = s.weapon[Bolt];
    // The body.
    m.with( Violet, 70 ).plate( { { -.25f, .02f }, { -.22f, .10f }, { -.05f, .115f }, { .13f, .105f }, { .15f, .06f }, { .13f, .0f }, { -.12f, -.005f } }, -.036f, .036f, .012f );
    m.with( VioletLight, 85 ).plate( { { -.19f, .088f }, { -.05f, .10f }, { .10f, .094f }, { .115f, .074f }, { -.17f, .07f } }, -.0385f, .0385f, .004f );
    m.with( Dark, 60 ).plate( { { -.25f, .085f }, { -.25f, .0f }, { -.33f, -.035f }, { -.35f, .06f } }, -.022f, .022f, .010f );
    m.with( Rubber, 5 ).plate( { { -.342f, .068f }, { -.362f, .066f }, { -.345f, -.046f }, { -.325f, -.04f } }, -.026f, .026f, .006f );
    // Two rails with lightning between them.
    for ( const float y : { .098f, .022f } ) {
        const float out = y > .06f ? 1.f : -1.f;
        m.with( Steel, 95 ).plate( { { .10f, y - .011f }, { .10f, y + .011f }, { .70f, y + .011f * ( out > 0 ? .7f : 1.f ) }, { .745f, y - .004f * out }, { .70f, y - .011f * ( out > 0 ? 1.f : .7f ) } }, -.015f, .015f, .004f );
        m.with( Gold, 100 ).box( { 0, y - out * .012f, .42f }, { .007f, .002f, .28f } );
    }
    m.with( GlowCyan, 0 ).tube( { 0, .06f, .12f }, { 0, .06f, .70f }, .0095f, .0065f, 8 );
    for ( int i = 0; i < 6; ++i ) {
        const float z = .17f + .095f * float( i ), r = .058f - .0035f * float( i );
        m.with( i % 2 ? Copper : Dark, 90 ).hoop( { 0, .06f, z }, { 0, 0, 1 }, r, .0082f, 18, 7 );
        m.with( GlowBlue, 0 ).hoop( { 0, .06f, z + .012f }, { 0, 0, 1 }, r - .006f, .0028f, 14, 5 );
    }
    // The ball where the charge gathers.
    m.with( GlowCyan, 0 ).ball( { 0, .062f, -.02f }, { .0405f, .026f, .026f }, 14, 8 );
    for ( const float x : { -.036f, .036f } ) {
        m.with( Chrome, 100 ).hoop( { x, .062f, -.02f }, { 1, 0, 0 }, .030f, .0052f, 18, 7 );
        for ( int i = 0; i < 4; ++i ) m.with( Dark, 40 ).box( { x, .062f, -.10f - .022f * float( i ) }, { .0035f, .022f, .006f }, .001f );
        m.with( GlowCyan, 0 ).box( { x * 1.03f, .024f, .06f }, { .0012f, .003f, .045f } );
        for ( const float z : { -.18f, .11f } ) m.with( Chrome, 95 ).ball( { x, .035f, z }, { .005f, .006f, .006f }, 7, 5 );
    }
    m.with( Dark, 60 ).box( { 0, .124f, -.03f }, { .012f, .010f, .07f }, .004f );
    m.with( Dark, 60 ).turned( { 0, .152f, -.10f }, { 0, .152f, .06f }, { { 0, .018f }, { .12f, .018f }, { .16f, .0135f }, { .8f, .0135f }, { .86f, .021f }, { 1, .022f } }, 12 );
    m.with( Glass, 100 ).turned( { 0, .152f, -.102f }, { 0, .152f, -.0995f }, { { 0, .013f }, { 1, .015f } }, 12 );
    m.with( GlowBlue, 0 ).turned( { 0, .152f, .0595f }, { 0, .152f, .0615f }, { { 0, .018f }, { 1, .016f } }, 12 );
    m.with( Rubber, 15 ).plate( { { -.075f, .0f }, { -.025f, .0f }, { -.05f, -.112f }, { -.098f, -.104f } }, -.018f, .018f, .009f );
    m.with( Dark, 70 ).pipe( { { 0, .0f, .03f }, { 0, -.028f, .022f }, { 0, -.036f, -.005f }, { 0, -.03f, -.03f } }, .004f, 6 );
    m.with( GlowCyan, 0 ).box( { 0, -.012f, -.008f }, { .004f, .012f, .004f } );
    m.with( Dark, 50 ).plate( { { .14f, .008f }, { .32f, .008f }, { .30f, -.018f }, { .17f, -.018f } }, -.021f, .021f, .006f );
    m.with( Rubber, 30 ).pipe( { { .03f, .015f, -.2f }, { .06f, -.012f, -.1f }, { .055f, -.012f, .05f }, { .02f, .0f, .16f } }, .0062f, 7 );
    m.with( GlowBlue, 0 ).pipe( { { -.03f, .09f, -.2f }, { -.052f, .11f, -.12f }, { -.048f, .118f, .02f }, { -.02f, .105f, .12f } }, .0036f, 6 );
    s.muzzle[Bolt] = { 0, .06f, .76f }, s.left_hand[Bolt] = { 0, -.03f, .23f };
}

// Parts that hang between two points go from the middle along z, one metre long.
void hero( Hero& h, HeroName name ) {
    const bool hangman = name == Hangman || name == Anvil; // Broad, with a beard.
    constexpr Paint SKINS[HEROES]{ SkinBrown, SkinPink, SkinPink, SkinBrown }, COATS[HEROES]{ RedDark, Dark, Violet, Tan }, VESTS[HEROES]{ Rubber, Steel, Dark, Brass };
    const Paint skin = SKINS[name], coat = COATS[name], vest = VESTS[name], trousers = hangman ? Rubber : Dark, hair = name == Anvil ? SteelLight : name == Banshee ? White : Hair;
    h.hips.with( trousers, 15 ).ball( { 0, .02f, 0 }, { .19f, .15f, .14f }, 14, 8 );
    h.hips.with( Dark, 40 ).turned( { 0, .07f, 0 }, { 0, .14f, 0 }, { { 0, .1f }, { .1f, .18f }, { .9f, .185f }, { 1, .1f } }, 16 );
    h.hips.with( Gold, 100 ).box( { 0, .105f, .175f }, { .036f, .03f, .012f }, .006f );
    for ( const float x : { -.17f, .17f } ) h.hips.with( Dark, 25 ).box( { x, .04f, .06f }, { .035f, .06f, .05f }, .012f );
    h.hips.with( Red, 40 ).tube( { -.19f, .0f, -.05f }, { -.19f, .12f, -.05f }, .017f, .017f, 7 );
    h.hips.with( Red, 40 ).tube( { -.19f, .0f, -.09f }, { -.19f, .12f, -.09f }, .017f, .017f, 7 );

    // The middle of the chest is where the hips end.
    Mesh round;
    round.with( coat, 20 ).turned( { 0, 0, 0 }, { 0, .5f, 0 }, { { 0, .165f }, { .25f, .185f }, { .55f, .225f }, { .8f, .235f }, { .93f, .19f }, { 1, .09f } }, 18 );
    h.chest.add( round, {}, { 1.05f, 1, .72f } );
    Mesh armour;
    armour.with( vest, 45 ).turned( { 0, .06f, 0 }, { 0, .43f, 0 }, { { 0, .19f }, { .06f, .205f }, { .3f, .222f }, { .32f, .212f }, { .36f, .212f }, { .38f, .226f }, { .75f, .246f }, { .96f, .232f }, { 1, .2f } }, 18 );
    h.chest.add( armour, {}, { .98f, 1, .78f } );
    h.chest.with( Dark, 45 ).box( { 0, .30f, .185f }, { .1f, .075f, .012f }, .008f );
    if ( hangman ) {
        h.chest.with( Orange, 40 ).plate( { { .19f, .345f }, { .206f, .345f }, { .206f, .255f }, { .19f, .255f } }, -.02f, .02f, .002f );
        h.chest.with( Orange, 40 ).box( { 0, .30f, .198f }, { .06f, .018f, .006f }, .002f );
    } else {
        h.chest.with( Red, 50 ).spike( { 0, .30f, .19f }, { 0, .36f, .200f }, .022f, 5 );
        for ( const float a : { 1.57f, 3.14f, 4.71f } ) h.chest.with( Red, 50 ).spike( { 0, .30f, .19f }, { std::sin( a ) * .06f, .30f + std::cos( a ) * .06f, .200f }, .022f, 5 );
    }
    for ( const float x : { -1.f, 1.f } ) {
        h.chest.with( Dark, 40 ).box( { x * .13f, .42f, .02f }, { .03f, .012f, .16f }, .008f );
        h.chest.with( coat, 35 ).ball( { x * .235f, .405f, 0 }, { .095f, .085f, .095f }, 12, 7 );
        h.chest.with( vest, 50 ).ball( { x * .25f, .44f, 0 }, { .088f, .06f, .09f }, 12, 6 );
        h.chest.with( Olive, 30 ).box( { x * .09f, .14f, .165f }, { .035f, .045f, .025f }, .008f );
    }
    // A pack on his back with a small lamp.
    h.chest.with( Dark, 25 ).box( { 0, .27f, -.21f }, { .13f, .16f, .065f }, .03f );
    h.chest.with( hangman ? GlowOrange : GlowBlue, 0 ).box( { 0, .36f, -.277f }, { .06f, .012f, .004f } );
    h.chest.with( hangman ? GlowOrange : GlowBlue, 0 ).box( { 0, .33f, -.277f }, { .06f, .006f, .004f } );
    h.chest.with( Steel, 60 ).tube( { .1f, .4f, -.21f }, { .1f, .62f, -.23f }, .006f, .003f, 6 );
    h.chest.with( skin, 20 ).tube( { 0, .45f, 0 }, { 0, .58f, .01f }, .066f, .06f, 12 );

    // Around the middle of the head.
    h.head.with( skin, 22 ).ball( { 0, .02f, 0 }, { .098f, .125f, .112f }, 16, 10 );
    h.head.ball( { 0, -.055f, .025f }, { .078f, .07f, .085f }, 14, 8 );
    h.head.plate( { { .095f, .035f }, { .10f, -.005f }, { .135f, -.022f }, { .105f, -.032f } }, -.015f, .015f, .006f );
    for ( const float x : { -.098f, .098f } ) h.head.ball( { x, .0f, -.005f }, { .016f, .032f, .024f }, 8, 5 );
    if ( hangman ) {
        // Straw-blond, a big moustache and a beard.
        h.head.with( hair, 30 ).ball( { 0, .062f, -.022f }, { .108f, .098f, .112f }, 16, 8 );
        for ( int i = 0; i < 9; ++i ) h.head.spike( { -.08f + .02f * float( i ), .115f, .05f }, { -.10f + .025f * float( i ), .16f + .02f * float( i % 3 ), .105f }, .026f, 5 );
        for ( const float x : { -1.f, 1.f } ) {
            h.head.with( hair, 25 ).ball( { x * .032f, -.043f, .105f }, { .036f, .017f, .021f }, 10, 6 );
            h.head.spike( { x * .055f, -.045f, .10f }, { x * .105f, -.03f, .085f }, .014f, 6 );
            h.head.with( White, 60 ).ball( { x * .037f, .018f, .096f }, { .017f, .011f, .012f }, 8, 5 );
            h.head.with( BlueDark, 90 ).ball( { x * .036f, .018f, .106f }, { .007f, .008f, .004f }, 7, 4 );
            h.head.with( hair, 20 ).box( { x * .037f, .038f, .104f }, { .022f, .005f, .009f }, .003f );
        }
        h.head.ball( { 0, -.10f, .06f }, { .062f, .048f, .055f }, 12, 7 );
    } else {
        // Sunglasses, and a row of red spikes for a haircut.
        h.head.with( Black, 100 ).box( { 0, .02f, .10f }, { .088f, .022f, .017f }, .01f );
        h.head.box( { 0, .024f, .045f }, { .102f, .007f, .06f }, .004f );
        h.head.with( Glass, 100 ).box( { -.042f, .024f, .1175f }, { .033f, .010f, .001f } );
        h.head.box( { .042f, .024f, .1175f }, { .033f, .010f, .001f } );
        h.head.with( Black, 25 ).ball( { 0, .07f, -.02f }, { .101f, .085f, .105f }, 14, 7 );
        for ( int i = 0; i < 7; ++i ) {
            const float t = float( i ) / 6, a = -.95f + t * 2.3f;
            const V3 from{ 0, .06f + std::cos( a ) * .08f, -.02f - std::sin( a ) * .1f }, way{ 0, std::cos( a ), -std::sin( a ) };
            h.head.with( name == Banshee ? White : Red, 35 ).spike( from, from + way * ( .115f - .05f * std::fabs( t - .4f ) ), .034f, 6 );
            for ( const float x : { -1.f, 1.f } ) h.head.spike( from + V3{ x * .045f, -.012f, 0 }, from + way * .055f + V3{ x * .078f, 0, 0 }, .02f, 5 );
        }
        h.head.with( Black, 20 ).ball( { 0, -.105f, .075f }, { .026f, .03f, .02f }, 8, 5 );
        h.head.with( Gold, 100 ).ball( { -.106f, -.03f, .0f }, { .008f, .011f, .008f }, 7, 5 );
        h.head.with( White, 40 ).box( { 0, -.052f, .106f }, { .028f, .006f, .004f }, .002f );
    }
    const auto limb = [&]( Mesh& m, Paint p, int shine, std::vector<Mesh::Ring> rings ) { m.with( p, shine ).turned( {}, { 0, 0, 1 }, rings, 12 ); };
    limb( h.upper_arm, coat, 20, { { 0, .05f }, { .1f, .068f }, { .5f, .064f }, { .9f, .052f }, { 1, .045f } } );
    if ( hangman ) limb( h.lower_arm, coat, 20, { { 0, .045f }, { .1f, .056f }, { .7f, .046f }, { .72f, .054f }, { .85f, .054f }, { 1, .035f } } );
    else {
        limb( h.lower_arm, skin, 25, { { 0, .042f }, { .15f, .054f }, { .5f, .046f }, { 1, .032f } } );
        limb( h.lower_arm, Yellow, 40, { { .7f, .035f }, { .7f, .047f }, { .84f, .044f }, { .84f, .035f } } );
    }
    h.hand.with( Rubber, 25 ).ball( { 0, 0, .02f }, { .042f, .045f, .055f }, 10, 6 );
    limb( h.upper_leg, trousers, 12, { { 0, .07f }, { .1f, .092f }, { .5f, .084f }, { .95f, .062f }, { 1, .05f } } );
    limb( h.lower_leg, trousers, 12, { { 0, .05f }, { .08f, .062f }, { .35f, .066f }, { .8f, .05f }, { 1, .048f } } );
    limb( h.lower_leg, Dark, 45, { { -.06f, .03f }, { -.03f, .068f }, { .14f, .072f }, { .18f, .05f } } );
    // The boot begins at the ankle and points along z.
    h.boot.with( Rubber, 30 ).tube( { 0, .13f, 0 }, { 0, -.02f, 0 }, .062f, .058f, 12 );
    h.boot.box( { 0, -.035f, .05f }, { .055f, .045f, .125f }, .028f );
    h.boot.with( Dark, 10 ).box( { 0, -.078f, .05f }, { .06f, .014f, .135f }, .008f );
    h.boot.with( Steel, 80 ).box( { 0, -.04f, .165f }, { .045f, .03f, .015f }, .012f );
    for ( Mesh* m : { &h.hips, &h.chest, &h.head, &h.upper_arm, &h.lower_arm, &h.hand, &h.upper_leg, &h.lower_leg, &h.boot } ) m->done();
}

void things( Shapes& s ) {
    s.barrel.with( Red, 55 ).turned( {}, { 0, 1, 0 }, { { 0, .30f }, { .02f, .315f }, { .045f, .30f }, { .30f, .30f }, { .325f, .315f }, { .35f, .30f }, { .64f, .30f }, { .665f, .315f }, { .69f, .30f }, { .955f, .30f }, { .98f, .315f }, { 1, .30f }, { 1, .28f }, { .975f, .275f } }, 18 );
    s.barrel.with( Yellow, 45 ).turned( { 0, .41f, 0 }, { 0, .58f, 0 }, { { 0, .3025f }, { 1, .3025f } }, 18 );
    for ( int i = 0; i < 3; ++i ) {
        const float t = float( i ) * 2.0944f;
        const Frame f = look( { std::sin( t ) * .299f, .435f, std::cos( t ) * .299f }, t );
        Mesh sign;
        sign.with( Black, 20 ).turned( { 0, .0f, .001f }, { 0, .0f, .006f }, { { 0, .001f }, { 1, .001f } }, 3 );
        sign.box( { 0, .06f, .004f }, { .012f, .04f, .003f } ), sign.box( { 0, .004f, .004f }, { .012f, .01f, .003f } );
        s.barrel.add( sign, f );
    }
    s.barrel.with( Dark, 70 ).turned( { .14f, .97f, .08f }, { .14f, 1.01f, .08f }, { { 0, .05f }, { .5f, .05f }, { 1, .035f } }, 10 );

    s.rocket.with( Olive, 40 ).turned( { 0, 0, -.26f }, { 0, 0, .10f }, { { 0, .034f }, { .06f, .044f }, { 1, .044f } }, 12 );
    s.rocket.with( Red, 70 ).turned( { 0, 0, .10f }, { 0, 0, .30f }, { { 0, .044f }, { .1f, .052f }, { .45f, .048f }, { .8f, .024f }, { 1, 0 } }, 12 );
    s.rocket.with( White, 50 ).turned( { 0, 0, .06f }, { 0, 0, .09f }, { { 0, .0455f }, { 1, .0455f } }, 12 );
    for ( int i = 0; i < 4; ++i ) {
        Mesh fin;
        fin.with( RedDark, 40 ).plate( { { -.27f, .04f }, { -.12f, .04f }, { -.22f, .12f }, { -.29f, .12f } }, -.004f, .004f, .002f );
        s.rocket.add( fin, look( {}, 0, 0, float( i ) * 1.5708f + .785f ) );
    }
    s.rocket.with( GlowYellow, 0 ).turned( { 0, 0, -.34f }, { 0, 0, -.255f }, { { 0, .0f }, { .6f, .03f }, { 1, .034f } }, 10 );

    for ( int i = 0; i < 3; ++i ) {
        const V3 p{ i == 2 ? 0 : i ? .034f : -.034f, i == 2 ? .034f : -.024f, 0 };
        s.stick.with( Red, 45 ).turned( p + V3{ 0, 0, -.13f }, p + V3{ 0, 0, .13f }, { { 0, .027f }, { .03f, .033f }, { .97f, .033f }, { 1, .027f } }, 10 );
        s.stick.with( Cream, 20 ).turned( p + V3{ 0, 0, -.045f }, p + V3{ 0, 0, .045f }, { { 0, .0338f }, { 1, .0338f } }, 10 );
    }
    for ( const float z : { -.075f, .075f } ) s.stick.with( Black, 20 ).hoop( { 0, -.004f, z }, { 0, 0, 1 }, .062f, .009f, 12, 5 );
    s.stick.with( Tan, 10 ).pipe( { { 0, .03f, .12f }, { 0, .05f, .16f }, { .02f, .075f, .18f }, { .05f, .08f, .2f } }, .006f, 5 );
    s.stick.with( GlowYellow, 0 ).ball( { .05f, .08f, .2f }, { .014f, .014f, .014f }, 7, 5 );

    s.shell.with( Red, 50 ).tube( { 0, 0, -.012f }, { 0, 0, .035f }, .0105f, .0105f, 7 );
    s.shell.with( Brass, 95 ).tube( { 0, 0, -.03f }, { 0, 0, -.01f }, .0115f, .0115f, 7 );
    s.cartridge.with( Brass, 100 ).tube( { 0, 0, -.025f }, { 0, 0, .025f }, .007f, .0065f, 6 );

    const auto chunk = [&]( Mesh& m, Paint p, int shine, V3 h ) {
        m.with( p, shine ).box( {}, h, std::min( h.x, std::min( h.y, h.z ) ) * .3f );
        m.box( { h.x * .5f, h.y * .4f, h.z * .8f }, h * .55f, h.x * .1f );
    };
    chunk( s.chunk[0], RedDark, 40, { .09f, .02f, .12f } );
    chunk( s.chunk[1], Concrete, 5, { .06f, .05f, .07f } );
    chunk( s.chunk[2], Dark, 60, { .11f, .015f, .04f } );

    // The jump pad: a round plate with arrows that glow.
    s.pad.with( Dark, 50 ).turned( { 0, -.02f, 0 }, { 0, .09f, 0 }, { { 0, .85f }, { .5f, .84f }, { 1, .74f }, { 1, .62f }, { .7f, .58f } }, 24 );
    s.pad.with( Steel, 70 ).turned( { 0, .0f, 0 }, { 0, .065f, 0 }, { { 0, .57f }, { 1, .57f } }, 24 );
    for ( int i = 0; i < 3; ++i ) s.pad.with( GlowCyan, 0 ).hoop( { 0, .075f, 0 }, { 0, 1, 0 }, .15f + .19f * float( i ), .016f, 24, 5 );
    for ( int i = 0; i < 8; ++i ) {
        const float t = float( i ) * .785f;
        s.pad.with( GlowBlue, 0 ).ball( { std::cos( t ) * .68f, .092f, std::sin( t ) * .68f }, { .03f, .014f, .03f }, 7, 4 );
    }

    // Supplies float at about a metre.
    Mesh& health = s.supply[0];
    health.with( White, 60 ).box( {}, { .20f, .145f, .085f }, .03f );
    for ( const float z : { -.087f, .087f } ) health.with( Red, 60 ).box( { 0, 0, z }, { .032f, .095f, .006f }, .003f ), health.box( { 0, 0, z }, { .095f, .032f, .006f }, .003f );
    health.with( Dark, 50 ).pipe( { { -.07f, .145f, 0 }, { -.06f, .19f, 0 }, { .06f, .19f, 0 }, { .07f, .145f, 0 } }, .012f, 7 );
    Mesh& armour = s.supply[1];
    Mesh shell;
    shell.with( Blue, 85 ).turned( { 0, -.2f, 0 }, { 0, .2f, 0 }, { { 0, .15f }, { .1f, .17f }, { .6f, .2f }, { .9f, .19f }, { 1, .12f } }, 16 );
    armour.add( shell, {}, { 1.1f, 1, .68f } );
    armour.with( Gold, 100 ).spike( { 0, -.07f, .125f }, { 0, .13f, .15f }, .05f, 4 );
    for ( const float x : { -.17f, .17f } ) armour.with( SteelLight, 90 ).ball( { x, .16f, 0 }, { .07f, .06f, .09f }, 10, 6 );
    Mesh& bullets = s.supply[2];
    bullets.with( Olive, 35 ).box( { 0, -.03f, 0 }, { .19f, .11f, .10f }, .015f );
    bullets.with( Yellow, 40 ).box( { 0, -.03f, .101f }, { .1f, .03f, .002f } ), bullets.box( { 0, -.03f, -.101f }, { .1f, .03f, .002f } );
    for ( int i = 0; i < 7; ++i ) {
        const V3 p{ -.135f + .045f * float( i ), .06f, .0f };
        bullets.with( Brass, 100 ).tube( p, p + V3{ 0, .07f, 0 }, .017f, .016f, 8 );
        bullets.with( Copper, 95 ).spike( p + V3{ 0, .07f, 0 }, p + V3{ 0, .13f, 0 }, .015f, 8 );
    }
    Mesh& rockets = s.supply[3];
    for ( int i = 0; i < 3; ++i ) rockets.add( s.rocket, look( { -.13f + .13f * float( i ), -.02f, 0 }, 0, 1.5708f ), { .95f, .95f, .95f } );
    rockets.with( Dark, 60 ).box( { 0, -.10f, 0 }, { .21f, .02f, .07f }, .008f ), rockets.box( { 0, .04f, 0 }, { .21f, .015f, .065f }, .008f );
    Mesh& bolts = s.supply[4];
    for ( int i = 0; i < 2; ++i ) {
        const float x = i ? .085f : -.085f;
        bolts.with( GlowCyan, 0 ).tube( { x, -.12f, 0 }, { x, .12f, 0 }, .048f, .048f, 12 );
        for ( const float y : { -.14f, 0.f, .14f } ) bolts.with( y == 0 ? Gold : Dark, 90 ).turned( { x, y - .025f, 0 }, { x, y + .025f, 0 }, { { 0, .055f }, { .2f, .063f }, { .8f, .063f }, { 1, .055f } }, 12 );
    }
    bolts.with( Violet, 80 ).box( { 0, 0, 0 }, { .05f, .03f, .03f }, .008f );
    s.supply[5].add( s.stick, look( {}, .5f, .5f ), { 1.7f, 1.7f, 1.7f } );
    // A plate under it shows where it will come back.
    s.ring.with( Dark, 50 ).turned( { 0, 0, 0 }, { 0, .05f, 0 }, { { 0, .42f }, { 1, .36f }, { 1, .3f } }, 20 );
    s.ring.with( GlowWhite, 0 ).hoop( { 0, .05f, 0 }, { 0, 1, 0 }, .30f, .012f, 20, 5 );

    // A lamp points along z.
    s.fixture.with( Dark, 60 ).box( { 0, 0, -.06f }, { .22f, .12f, .06f }, .02f );
    s.fixture.with( GlowWhite, 0 ).box( { 0, 0, .004f }, { .19f, .09f, .006f } );
}

// The refinery behind the walls: chimneys, columns, tanks and pipes.
void works( Shapes& s ) {
    Mesh& m = s.works;
    const auto chimney = [&]( float x, float z, float high, float r, bool burns ) {
        m.with( Concrete, 5 ).turned( { x, 0, z }, { x, high, z }, { { 0, r }, { .62f, r * .72f } }, 12 );
        for ( int i = 0; i < 5; ++i ) {
            const float a = .62f + .076f * float( i );
            m.with( i & 1 ? White : Red, 10 ).turned( { x, 0, z }, { x, high, z }, { { a, r * ( .72f - .02f * float( i ) ) }, { a + .076f, r * ( .70f - .02f * float( i ) ) } }, 12 );
        }
        if ( burns ) s.flares.push_back( { x, high + .3f, z } );
        for ( const float a : { .5f, .8f } ) m.with( GlowRed, 0 ).ball( { x, high * a, z - ( z > 0 ? r : -r ) }, { .28f, .28f, .28f }, 6, 4 );
    };
    const auto column = [&]( float x, float z, float high, float r ) {
        std::vector<Mesh::Ring> rings{ { 0, r * .9f } };
        for ( int i = 0; i < 6; ++i ) {
            const float a = .04f + .15f * float( i );
            rings.push_back( { a, r } ), rings.push_back( { a + .125f, r } ), rings.push_back( { a + .127f, r * 1.08f } ), rings.push_back( { a + .14f, r * 1.08f } ), rings.push_back( { a + .142f, r } );
        }
        rings.push_back( { .95f, r * .9f } ), rings.push_back( { 1, r * .3f } );
        m.with( SteelLight, 60 ).turned( { x, 0, z }, { x, high, z }, rings, 14 );
        for ( int i = 1; i < 6; ++i ) {
            const float y = high * ( .04f + .15f * float( i ) );
            m.with( Dark, 20 ).turned( { x, y - .12f, z }, { x, y, z }, { { 0, r * 1.5f }, { 1, r * 1.5f } }, 14 );
            m.with( Yellow, 20 ).hoop( { x, y + .95f, z }, { 0, 1, 0 }, r * 1.48f, .06f, 14, 4 );
            m.with( i & 1 ? GlowOrange : GlowYellow, 0 ).ball( { x + r * 1.4f, y + .7f, z - r * .6f }, { .16f, .16f, .16f }, 6, 4 );
            m.with( GlowOrange, 0 ).ball( { x - r * 1.4f, y + .7f, z + r * .6f }, { .16f, .16f, .16f }, 6, 4 );
        }
        m.with( Rust, 25 ).pipe( { { x + r * 1.2f, 0, z }, { x + r * 1.2f, high * .97f, z }, { x + r * .6f, high * 1.06f, z }, { x, high * 1.04f, z } }, r * .16f, 7 );
    };
    const auto tank = [&]( float x, float z, float r, float high ) {
        m.with( Cream, 25 ).turned( { x, 0, z }, { x, high, z }, { { 0, r }, { .82f, r }, { .83f, r * 1.02f }, { .86f, r * 1.02f }, { .87f, r * .98f }, { 1, r * .2f } }, 20 );
        m.with( Rust, 10 ).turned( { x, high * .2f, z }, { x, high * .26f, z }, { { 0, r * 1.005f }, { 1, r * 1.005f } }, 20 );
    };
    const auto sphere = [&]( float x, float z, float r ) {
        m.with( White, 45 ).ball( { x, r * 1.5f, z }, { r, r, r }, 18, 11 );
        for ( int i = 0; i < 8; ++i ) m.with( Steel, 30 ).tube( { x + std::cos( float( i ) * .785f ) * r, 0, z + std::sin( float( i ) * .785f ) * r }, { x + std::cos( float( i ) * .785f ) * r * .96f, r * 1.5f, z + std::sin( float( i ) * .785f ) * r * .96f }, .16f, .16f, 6 );
        m.with( Yellow, 20 ).hoop( { x, r * 1.5f, z }, { 0, 1, 0 }, r * 1.04f, .1f, 20, 4 );
    };
    chimney( -34, 33, 34, 2.2f, true ), chimney( 38, 30, 28, 1.8f, true ), chimney( 27, -41, 38, 2.4f, false ), chimney( -40, -28, 25, 1.7f, true ), chimney( -46, 4, 31, 2, false );
    column( -28, 30, 19, 1.7f ), column( -23.5f, 34, 23, 1.4f ), column( 31, 34, 17, 1.8f ), column( 30, -29, 21, 1.6f ), column( 35, -32, 16, 2 ), column( -31, -31, 18, 1.5f );
    tank( 4, 36, 8, 9.5f ), tank( 21, 42, 7, 8 ), tank( -6, -37, 8.5f, 9 ), tank( -40, 17, 7, 10 ), tank( 40, -8, 8, 9 );
    sphere( 39, 13, 5 ), sphere( -14, 38, 4.4f ), sphere( 12, -36, 5 ), sphere( -37, -12, 4.6f );
    // A bridge of pipes along two sides.
    for ( const float z : { -26.f, 26.f } ) {
        for ( int i = 0; i < 4; ++i ) m.with( i % 2 ? Rust : SteelLight, 45 ).tube( { -30, 6.6f + .5f * float( i & 1 ), z + .55f * float( i ) }, { 30, 6.6f + .5f * float( i & 1 ), z + .55f * float( i ) }, .24f, .24f, 8 );
        for ( float x = -28; x <= 28; x += 8 ) m.with( Rust, 15 ).box( { x, 3.2f, z + .8f }, { .16f, 3.2f, .16f } ), m.box( { x, 6.2f, z + .8f }, { .2f, .14f, 1.5f } );
    }
}

} // namespace


void Shapes::make() {
    hellyard::hailstorm( *this ), hellyard::rattler( *this ), hellyard::rocket( *this ), hellyard::bolt( *this );
    for ( int i = 0; i < HEROES; ++i ) hellyard::hero( hero[i], HeroName( i ) );
    things( *this );
    hellyard::works( *this );
    for ( Mesh& m : weapon ) m.done();
    for ( Mesh& m : supply ) m.done();
    for ( Mesh& m : chunk ) m.done();
    for ( Mesh* m : { &pump, &barrels, &warhead, &barrel, &rocket, &stick, &shell, &cartridge, &pad, &ring, &fixture, &works } ) m->done();
}

} // namespace hellyard
