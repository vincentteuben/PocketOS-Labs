//
//  PocketOS Labs - YUANA 3D - shapes
//

// Includes
#include "shapes.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

namespace yuana3d {
namespace {

constexpr float TURN = 6.2831853f;

Spot3 operator+( Spot3 a, Spot3 b ) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
Spot3 operator-( Spot3 a, Spot3 b ) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
Spot3 operator*( Spot3 a, float f ) { return { a.x * f, a.y * f, a.z * f }; }
float dot( Spot3 a, Spot3 b ) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Spot3 cross( Spot3 a, Spot3 b ) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }

} // namespace


void Mesh::triangle( Spot3 a, Spot3 b, Spot3 c, Paint paint, const Spot3* inside ) {
    Spot3 normal = cross( b - a, c - a );
    const float size = std::sqrt( dot( normal, normal ) );
    if ( size < 1e-9f ) return;
    normal = normal * ( 1 / size );
    if ( inside && dot( normal, a + b + c - *inside * 3 ) < 0 ) normal = normal * -1;

    for ( const Spot3& p : { a, b, c } ) reach = std::max( reach, std::sqrt( dot( p, p ) ) );
    const fenix::vertex_2d_t colour{ ( float( paint ) + 0.5f ) / float( TABLE_W - 1 ), 0 };
    const auto point = [&]( Spot3 p ) { return fenix::triangle_point_t{ { p.x, p.y, p.z }, colour }; };
    faces.push_back( { point( a ), point( b ), point( c ), { normal.x, normal.y, normal.z } } );
    if ( !inside ) faces.push_back( { point( a ), point( b ), point( c ), { -normal.x, -normal.y, -normal.z } } );
}

void Mesh::share() {
    points.clear();
    corners.clear();
    std::map<std::tuple<float, float, float>, uint32_t> known;
    for ( const fenix::triangle_face_t& face : faces )
        for ( const fenix::triangle_point_t& p : { face.v0, face.v1, face.v2 } ) {
            const auto found = known.emplace( std::make_tuple( p.pos.x, p.pos.y, p.pos.z ), uint32_t( points.size() ) );
            if ( found.second ) points.push_back( p.pos );
            corners.push_back( found.first->second );
        }
}

void Mesh::quad( Spot3 a, Spot3 b, Spot3 c, Spot3 d, Paint paint, const Spot3* inside ) {
    triangle( a, b, c, paint, inside );
    triangle( a, c, d, paint, inside );
}

void Mesh::ball( Spot3 middle, Spot3 size, Paint paint, int sides, int rings ) {
    const auto at = [&]( int ring, int side ) {
        const float down = TURN / 2 * float( ring ) / float( rings ), round = TURN * float( side % sides ) / float( sides );
        return middle + Spot3{ std::sin( down ) * std::cos( round ) * size.x, std::cos( down ) * size.y, std::sin( down ) * std::sin( round ) * size.z };
    };
    for ( int ring = 0; ring < rings; ++ring )
        for ( int side = 0; side < sides; ++side ) {
            if ( ring > 0 ) triangle( at( ring, side ), at( ring, side + 1 ), at( ring + 1, side ), paint, &middle );
            if ( ring + 1 < rings ) triangle( at( ring, side + 1 ), at( ring + 1, side + 1 ), at( ring + 1, side ), paint, &middle );
        }
}

void Mesh::box( Spot3 m, Spot3 h, Paint paint ) {
    const auto at = [&]( int x, int y, int z ) { return m + Spot3{ float( x ) * h.x, float( y ) * h.y, float( z ) * h.z }; };
    for ( const int s : { -1, 1 } ) {
        quad( at( s, -1, -1 ), at( s, 1, -1 ), at( s, 1, 1 ), at( s, -1, 1 ), paint, &m );
        quad( at( -1, s, -1 ), at( 1, s, -1 ), at( 1, s, 1 ), at( -1, s, 1 ), paint, &m );
        quad( at( -1, -1, s ), at( 1, -1, s ), at( 1, 1, s ), at( -1, 1, s ), paint, &m );
    }
}

void Mesh::tube( Spot3 from, float r0, Spot3 to, float r1, Paint paint, int sides ) {
    Spot3 along = to - from;
    along = along * ( 1 / std::sqrt( dot( along, along ) ) );
    Spot3 one = cross( along, std::fabs( along.y ) < 0.9f ? Spot3{ 0, 1, 0 } : Spot3{ 1, 0, 0 } );
    one = one * ( 1 / std::sqrt( dot( one, one ) ) );
    const Spot3 two = cross( along, one ), inside = ( from + to ) * 0.5f;
    const auto round = [&]( Spot3 middle, float r, int side ) {
        const float angle = TURN * float( side % sides ) / float( sides );
        return middle + one * ( std::cos( angle ) * r ) + two * ( std::sin( angle ) * r );
    };
    for ( int i = 0; i < sides; ++i ) {
        triangle( round( from, r0, i ), round( from, r0, i + 1 ), round( to, r1, i ), paint, &inside );
        triangle( round( from, r0, i + 1 ), round( to, r1, i + 1 ), round( to, r1, i ), paint, &inside );
        triangle( from, round( from, r0, i ), round( from, r0, i + 1 ), paint, &inside );
        triangle( to, round( to, r1, i ), round( to, r1, i + 1 ), paint, &inside );
    }
}

void Shapes::make() {
    if ( !trunk.faces.empty() ) return;

    // Yuana. The middle of the trunk, the neck, the hip and the shoulder are the turning points.
    trunk.ball( { 0, 0, 0 }, { 0.27f, 0.36f, 0.25f }, Skin, 10, 6 );
    trunk.ball( { 0, -0.03f, 0.07f }, { 0.21f, 0.3f, 0.22f }, Belly, 8, 5 );
    for ( int i = 0; i < 3; ++i ) {
        const float y = 0.22f - 0.17f * float( i );
        trunk.tube( { 0, y, -0.19f }, 0.075f, { 0, y + 0.07f, -0.4f }, 0.005f, i % 2 ? SpikeDark : Spike, 5 );
    }
    head.ball( { 0, 0.16f, 0.02f }, { 0.35f, 0.3f, 0.33f }, Skin, 12, 7 );
    head.ball( { 0, 0.08f, 0.3f }, { 0.22f, 0.17f, 0.2f }, SkinLight, 8, 5 );
    constexpr float COMB[5][3]{ { 0.45f, 0.14f, 0.16f }, { 0.44f, -0.06f, 0.2f }, { 0.34f, -0.24f, 0.21f }, { 0.18f, -0.31f, 0.18f }, { 0.03f, -0.29f, 0.14f } };
    for ( int i = 0; i < 5; ++i ) {
        const float y = COMB[i][0], z = COMB[i][1], size = COMB[i][2], up = y - 0.16f, back = z - 0.02f, far = std::hypot( up, back );
        head.tube( { 0, y - up / far * 0.05f, z - back / far * 0.05f }, 0.085f, { 0, y + up / far * size, z + back / far * size - 0.05f }, 0.005f, i % 2 ? SpikeDark : Spike, 5 );
    }
    // A hibiscus behind her ear.
    for ( int i = 0; i < 5; ++i ) {
        const float angle = TURN * float( i ) / 5 + 0.3f;
        head.ball( { 0.3f + 0.02f * std::cos( angle ), 0.36f + 0.1f * std::sin( angle ), -0.08f + 0.1f * std::cos( angle ) }, { 0.06f, 0.085f, 0.085f }, Petal, 6, 4 );
    }
    head.ball( { 0.37f, 0.36f, -0.1f }, { 0.05f, 0.05f, 0.05f }, PetalHeart, 5, 4 );
    for ( const float side : { -1.0f, 1.0f } ) {
        eyes.ball( { 0.27f * side, 0.24f, 0.15f }, { 0.12f, 0.14f, 0.13f }, White, 8, 5 );
        eyes.ball( { 0.33f * side, 0.24f, 0.19f }, { 0.07f, 0.09f, 0.08f }, Black, 6, 4 );
    }
    constexpr float THICK[6]{ 0.15f, 0.125f, 0.1f, 0.075f, 0.05f, 0.015f };
    for ( int i = 0; i < 5; ++i ) {
        tail[i].tube( { 0, 0, 0.03f }, THICK[i], { 0, 0, -0.27f }, THICK[i + 1], i % 2 ? SkinDark : Skin, 7 );
        if ( i < 4 ) tail[i].tube( { 0, THICK[i] - 0.02f, -0.1f }, 0.04f, { 0, THICK[i] + 0.09f, -0.17f }, 0.005f, i % 2 ? Spike : SpikeDark, 4 );
    }
    leg.tube( { 0, 0, 0 }, 0.12f, { 0, -0.2f, 0.05f }, 0.085f, Skin, 6 );
    leg.tube( { 0, -0.2f, 0.05f }, 0.085f, { 0, -0.4f, -0.02f }, 0.06f, SkinDark, 6 );
    leg.ball( { 0, -0.4f, 0.06f }, { 0.1f, 0.06f, 0.16f }, SkinDark, 7, 4 );
    arm.tube( { 0, 0, 0 }, 0.075f, { 0, -0.17f, 0.02f }, 0.06f, Skin, 6 );
    arm.tube( { 0, -0.17f, 0.02f }, 0.06f, { 0, -0.24f, 0.17f }, 0.045f, SkinDark, 6 );

    // What she meets. A crab looks at her.
    crab.ball( { 0, 0.34f, 0 }, { 0.46f, 0.23f, 0.32f }, Shell, 10, 5 );
    crab.ball( { 0, 0.3f, -0.05f }, { 0.36f, 0.15f, 0.3f }, ShellLight, 8, 4 );
    for ( const float side : { -1.0f, 1.0f } ) {
        crab.tube( { 0.14f * side, 0.45f, -0.18f }, 0.035f, { 0.17f * side, 0.68f, -0.24f }, 0.03f, Shell, 5 );
        crab.ball( { 0.17f * side, 0.72f, -0.25f }, { 0.095f, 0.1f, 0.09f }, White, 7, 4 );
        crab.ball( { 0.16f * side, 0.72f, -0.32f }, { 0.045f, 0.055f, 0.04f }, Black, 5, 4 );
        for ( int i = 0; i < 3; ++i ) {
            const float z = -0.15f + 0.17f * float( i );
            crab.tube( { 0.36f * side, 0.3f, z }, 0.045f, { 0.62f * side, 0.3f, z * 1.3f }, 0.04f, Claw, 4 );
            crab.tube( { 0.62f * side, 0.3f, z * 1.3f }, 0.04f, { 0.7f * side, 0, z * 1.5f }, 0.015f, Claw, 4 );
        }
        claw.tube( { 0.36f * side, 0.34f, -0.2f }, 0.055f, { 0.56f * side, 0.5f, -0.42f }, 0.05f, Claw, 5 );
        claw.ball( { 0.58f * side, 0.6f, -0.46f }, { 0.14f, 0.18f, 0.11f }, Shell, 7, 4 );
        claw.tube( { 0.52f * side, 0.68f, -0.48f }, 0.06f, { 0.45f * side, 0.88f, -0.5f }, 0.01f, Claw, 5 );
        claw.tube( { 0.64f * side, 0.68f, -0.48f }, 0.06f, { 0.66f * side, 0.9f, -0.5f }, 0.01f, Claw, 5 );
    }
    mango.ball( { 0, 0, 0 }, { 0.25f, 0.3f, 0.22f }, Mango, 9, 6 );
    mango.ball( { 0.07f, 0.06f, -0.03f }, { 0.2f, 0.22f, 0.21f }, MangoRed, 8, 5 );
    mango.tube( { 0, 0.27f, 0 }, 0.03f, { 0.02f, 0.4f, 0 }, 0.02f, Bark, 4 );
    mango.triangle( { 0.02f, 0.37f, 0 }, { 0.2f, 0.5f, 0.05f }, { 0.3f, 0.38f, 0 }, Leaf );
    rock.ball( { 0, 0.75f, 0 }, { 0.78f, 1.1f, 0.6f }, Stone, 7, 5 );
    rock.ball( { -0.2f, 1.55f, 0.05f }, { 0.5f, 0.75f, 0.45f }, StoneLight, 6, 4 );
    rock.ball( { 0.5f, 0.35f, -0.15f }, { 0.4f, 0.5f, 0.4f }, StoneLight, 6, 4 );
    rock.ball( { -0.2f, 2.17f, 0.05f }, { 0.36f, 0.14f, 0.34f }, Moss, 6, 4 );
    const auto grow_cactus = [&]( Mesh& mesh, float high ) {
        mesh.tube( { 0, 0, 0 }, 0.3f, { 0, high, 0 }, 0.26f, Cactus, 8 );
        mesh.ball( { 0, high, 0 }, { 0.26f, 0.25f, 0.26f }, CactusLight, 8, 4 );
        for ( const float side : { -1.0f, 1.0f } ) {
            const float y = high * ( side < 0 ? 0.42f : 0.56f );
            mesh.tube( { 0.2f * side, y, 0 }, 0.16f, { 0.62f * side, y + 0.08f, 0 }, 0.17f, Cactus, 7 );
            mesh.tube( { 0.62f * side, y, 0 }, 0.17f, { 0.64f * side, y + high * 0.32f, 0 }, 0.15f, Cactus, 7 );
            mesh.ball( { 0.64f * side, y + high * 0.32f, 0 }, { 0.15f, 0.15f, 0.15f }, CactusLight, 7, 4 );
        }
        for ( int i = 0; i < 6; ++i ) mesh.box( { i % 2 ? 0.1f : -0.1f, high * ( 0.15f + 0.14f * float( i ) ), -0.28f }, { 0.015f, 0.05f, 0.03f }, Thorn );
        mesh.ball( { 0.02f, high + 0.25f, 0 }, { 0.1f, 0.09f, 0.1f }, Petal, 6, 4 );
    };
    grow_cactus( cactus, 2.1f );
    grow_cactus( tall_cactus, 3.6f );
    log.tube( { -2.75f, 0.33f, 0.05f }, 0.33f, { 2.75f, 0.3f, -0.05f }, 0.28f, Bark, 8 );
    log.tube( { -2.8f, 0.33f, 0.05f }, 0.25f, { -2.74f, 0.33f, 0.05f }, 0.25f, BarkLight, 8 );
    log.tube( { 2.74f, 0.3f, -0.05f }, 0.2f, { 2.8f, 0.3f, -0.05f }, 0.2f, BarkLight, 8 );
    log.tube( { -1.2f, 0.45f, 0 }, 0.1f, { -1.45f, 0.78f, -0.08f }, 0.05f, BarkLight, 5 );
    log.tube( { 1.6f, 0.45f, 0 }, 0.09f, { 1.75f, 0.72f, 0.1f }, 0.04f, BarkLight, 5 );
    for ( int i = -2; i <= 2; ++i ) log.box( { float( i ) * 1.05f + 0.2f, 0.6f, -0.02f }, { 0.3f, 0.03f, 0.1f }, BarkLight );
    // A fishing net that dries between two poles, with floats along the lower rope.
    for ( const float side : { -1.0f, 1.0f } ) {
        net.tube( { 2.95f * side, 0, 0 }, 0.1f, { 2.85f * side, 3.2f, 0 }, 0.075f, Pole, 6 );
        net.ball( { 2.85f * side, 3.25f, 0 }, { 0.13f, 0.13f, 0.13f }, FlagRed, 6, 4 );
    }
    for ( int i = 0; i <= 5; ++i ) net.box( { 0, 1.0f + 0.38f * float( i ), 0 }, { 2.86f, i % 5 ? 0.022f : 0.05f, 0.02f }, i % 5 ? Rope : Pole );
    for ( int i = -7; i <= 7; ++i ) net.box( { float( i ) * 0.38f, 1.95f, 0 }, { 0.02f, 0.95f, 0.02f }, Rope );
    for ( int i = -3; i <= 3; ++i ) net.ball( { float( i ) * 0.8f, 0.99f, -0.03f }, { 0.15f, 0.11f, 0.12f }, i % 2 ? FlagRed : FlagYellow, 7, 4 );
    for ( int i = 0; i < 7; ++i ) {
        const float x = -2.4f + 0.8f * float( i );
        constexpr Paint FLAGS[4]{ FlagBlue, FlagYellow, FlagRed, FlagWhite };
        net.triangle( { x - 0.26f, 2.9f, -0.04f }, { x + 0.26f, 2.9f, -0.04f }, { x, 2.4f, -0.05f }, FLAGS[i % 4] );
    }

    // Along the way.
    Spot3 bend{ 0, 0, 0 };
    for ( int i = 0; i < 5; ++i ) {
        const Spot3 next{ -0.1f * float( ( i + 1 ) * ( i + 1 ) ) * 0.55f, 1.05f * float( i + 1 ), 0 };
        palm.tube( bend, 0.24f - 0.025f * float( i ), next, 0.2f - 0.025f * float( i ), i % 2 ? Trunk : BarkLight, 6 );
        bend = next;
    }
    for ( int i = 0; i < 8; ++i ) {
        const float angle = TURN * float( i ) / 8 + 0.2f, c = std::cos( angle ), s = std::sin( angle );
        const auto rib = [&]( float far, float up, float wide ) { return bend + Spot3{ c * far - s * wide, up, s * far + c * wide }; };
        const Paint paint = i % 2 ? Palm : PalmLight;
        palm.quad( rib( 0, 0.05f, 0 ), rib( 1.1f, 0.42f, 0.32f ), rib( 1.1f, 0.5f, 0 ), rib( 1.1f, 0.42f, -0.32f ), paint );
        palm.quad( rib( 1.1f, 0.5f, 0 ), rib( 1.1f, 0.42f, 0.32f ), rib( 2.3f, -0.45f, 0 ), rib( 1.1f, 0.42f, -0.32f ), paint );
    }
    for ( int i = 0; i < 3; ++i ) palm.ball( bend + Spot3{ 0.17f * std::cos( float( i ) * 2 ), -0.12f, 0.17f * std::sin( float( i ) * 2 ) }, { 0.14f, 0.16f, 0.14f }, Trunk, 6, 4 );

    // The divi-divi always leans away from the trade wind.
    divi.tube( { 0, 0, 0 }, 0.26f, { -0.25f, 0.9f, 0 }, 0.2f, Trunk, 6 );
    divi.tube( { -0.25f, 0.9f, 0 }, 0.2f, { -1.1f, 1.65f, 0 }, 0.13f, Trunk, 6 );
    divi.tube( { -0.6f, 1.2f, 0 }, 0.1f, { -1.4f, 1.7f, 0.4f }, 0.06f, Trunk, 5 );
    divi.ball( { -1.7f, 1.95f, 0 }, { 1.15f, 0.34f, 0.8f }, Palm, 9, 4 );
    divi.ball( { -2.7f, 2.1f, 0.1f }, { 0.95f, 0.24f, 0.6f }, PalmLight, 8, 4 );

    constexpr Paint WALLS[3]{ WallYellow, WallPink, WallBlue };
    for ( int i = 0; i < 3; ++i ) {
        Mesh& h = house[i];
        h.box( { 0, 1.2f, 0 }, { 1.9f, 1.2f, 1.6f }, WALLS[i] );
        const Spot3 inside{ 0, 2.8f, 0 };
        h.quad( { -2.2f, 2.35f, -1.9f }, { 2.2f, 2.35f, -1.9f }, { 1.5f, 3.6f, 0 }, { -1.5f, 3.6f, 0 }, Roof, &inside );
        h.quad( { -2.2f, 2.35f, 1.9f }, { 2.2f, 2.35f, 1.9f }, { 1.5f, 3.6f, 0 }, { -1.5f, 3.6f, 0 }, Roof, &inside );
        for ( const float s : { -1.0f, 1.0f } ) h.triangle( { 2.2f * s, 2.35f, -1.9f }, { 2.2f * s, 2.35f, 1.9f }, { 1.5f * s, 3.6f, 0 }, Roof, &inside );
        h.box( { -1.95f, 0.85f, -0.6f }, { 0.04f, 0.85f, 0.4f }, Door );
        h.box( { -1.95f, 1.35f, 0.75f }, { 0.04f, 0.4f, 0.4f }, Window );
        h.box( { -0.8f, 1.35f, -1.63f }, { 0.4f, 0.4f, 0.04f }, Window );
        h.box( { 0.8f, 1.35f, -1.63f }, { 0.4f, 0.4f, 0.04f }, Window );
    }
    for ( int i = 0; i < 5; ++i ) tower.tube( { 0, 2.4f * float( i ), 0 }, 1.8f - 0.17f * float( i ), { 0, 2.4f * float( i + 1 ), 0 }, 1.63f - 0.17f * float( i ), i % 2 ? TowerRed : Tower, 10 );
    tower.tube( { 0, 12, 0 }, 1.4f, { 0, 12.3f, 0 }, 1.4f, Roof, 10 );
    tower.tube( { 0, 12.3f, 0 }, 0.75f, { 0, 13.6f, 0 }, 0.75f, Lamp, 8 );
    tower.tube( { 0, 13.6f, 0 }, 1.05f, { 0, 14.6f, 0 }, 0.05f, TowerRed, 8 );
    boat.box( { 0, 0.35f, 0 }, { 0.8f, 0.35f, 1.7f }, Hull );
    boat.box( { 0, 0.62f, 0 }, { 0.86f, 0.09f, 1.8f }, HullStripe );
    boat.tube( { 0, 0.6f, 0.2f }, 0.07f, { 0, 4.4f, 0.2f }, 0.04f, Pole, 5 );
    boat.triangle( { 0.05f, 1.1f, 0.3f }, { 0.05f, 4.2f, 0.25f }, { 1.7f, 1.2f, 1.1f }, Sail );
    boat.triangle( { -0.05f, 1.1f, 0.1f }, { -0.05f, 3.6f, 0.15f }, { -1.1f, 1.2f, -0.7f }, FlagRed );
    parasol.tube( { 0, 0, 0 }, 0.05f, { 0, 2.1f, 0 }, 0.05f, Pole, 5 );
    const Spot3 below{ 0, 1.6f, 0 };
    for ( int i = 0; i < 8; ++i ) {
        const auto edge = [&]( int n ) { const float a = TURN * float( n ) / 8; return Spot3{ std::cos( a ) * 1.25f, 1.85f, std::sin( a ) * 1.25f }; };
        parasol.triangle( { 0, 2.4f, 0 }, edge( i ), edge( i + 1 ), i % 2 ? FlagWhite : FlagRed, &below );
    }
    parasol.box( { 0.7f, 0.03f, -0.4f }, { 0.35f, 0.03f, 0.8f }, FlagBlue );
    boulder.ball( { 0, 0.35f, 0 }, { 0.8f, 0.6f, 0.7f }, Stone, 7, 4 );
    boulder.ball( { 0.7f, 0.2f, 0.2f }, { 0.45f, 0.35f, 0.4f }, StoneLight, 6, 4 );
    bush.ball( { 0, 0.3f, 0 }, { 0.6f, 0.45f, 0.55f }, Palm, 7, 4 );
    bush.ball( { 0.45f, 0.25f, -0.1f }, { 0.4f, 0.35f, 0.4f }, PalmLight, 6, 4 );

    // The finish of the run: flags high over the way.
    for ( const float side : { -1.0f, 1.0f } ) arch.tube( { 3.1f * side, 0, 0 }, 0.13f, { 3.1f * side, 4.6f, 0 }, 0.1f, Pole, 6 );
    arch.box( { 0, 4.3f, 0 }, { 3.1f, 0.3f, 0.06f }, FlagRed );
    for ( int i = 0; i < 9; ++i ) {
        const float x = -2.7f + 0.675f * float( i );
        arch.box( { x, 4.3f, -0.08f }, { 0.17f, 0.17f, 0.03f }, i % 2 ? FlagWhite : FlagYellow );
        arch.triangle( { x - 0.28f, 4, -0.04f }, { x + 0.28f, 4, -0.04f }, { x, 3.5f, -0.04f }, i % 2 ? FlagBlue : FlagYellow );
    }

    // A mangrove that bows over the water; a liana hangs from its end, at 0, 7.6, 0.
    for ( int i = 0; i < 5; ++i ) {
        const float angle = TURN * float( i ) / 5;
        mangrove.tube( { std::cos( angle ) * 1.1f, -0.8f, 4.6f + std::sin( angle ) * 1.1f }, 0.09f, { 0, 1.5f, 4.6f }, 0.16f, Trunk, 5 );
    }
    mangrove.tube( { 0, 1.3f, 4.6f }, 0.34f, { 0, 4.6f, 4.3f }, 0.28f, Bark, 7 );
    mangrove.tube( { 0, 4.6f, 4.3f }, 0.28f, { 0, 7, 2.4f }, 0.22f, Bark, 7 );
    mangrove.tube( { 0, 7, 2.4f }, 0.22f, { 0, 7.7f, -0.3f }, 0.14f, BarkLight, 6 );
    mangrove.ball( { 0, 8.4f, 1.6f }, { 2.5f, 0.9f, 2.4f }, Palm, 9, 5 );
    mangrove.ball( { 1.1f, 8.8f, 3 }, { 1.7f, 0.8f, 1.7f }, PalmLight, 8, 4 );
    mangrove.ball( { -1.2f, 8.2f, 3.4f }, { 1.6f, 0.8f, 1.5f }, PalmLight, 8, 4 );

    for ( Mesh* mesh : { &trunk, &head, &eyes, &tail[0], &tail[1], &tail[2], &tail[3], &tail[4], &leg, &arm, &crab, &claw, &mango, &rock, &cactus, &log, &net,
              &palm, &divi, &tall_cactus, &house[0], &house[1], &house[2], &tower, &boat, &parasol, &boulder, &bush, &mangrove, &arch } )
        mesh->share();
}

} // namespace yuana3d
