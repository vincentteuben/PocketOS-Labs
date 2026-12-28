//
//  PocketOS Labs - YUANA 3D - the camera and the picture of the free levels
//
//  The world stands still here and the camera turns with her. The water is
//  painted without depth; the land and everything on it have depth.
//

// Includes
#include "view.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace yuana3d {
namespace {

constexpr float TURN = 6.2831853f, SEA_LEVEL = -0.35f;

float metres( int mm ) { return float( mm ) / 1000; }
Spot3 metres( const Point& p ) { return { metres( p.x ), metres( p.y ), metres( p.z ) }; }
constexpr float LOWEST = 0.07f, HIGHEST = 1.1f; // How far the camera can look down.
constexpr int HOLD = 120;

float wrap( float angle ) { return std::remainder( angle, TURN ); }

} // namespace


// Could a figure around `at` be in the picture?
bool View::seen( Spot3 at, float reach, float& far ) const {
    const float cy = std::cos( camera_.rotate.y ), sy = std::sin( camera_.rotate.y ), cx = std::cos( camera_.rotate.x ), sx = std::sin( camera_.rotate.x );
    const float dx = at.x - camera_.pos.x, dy = at.y - camera_.pos.y, dz = at.z - camera_.pos.z;
    const float side = dx * cy - dz * sy, ahead = dx * sy + dz * cy;
    const float up = dy * cx + ahead * sx;
    far = ahead * cx - dy * sx;
    if ( everything_ ) return far <= FAR;
    if ( far < -reach || far > FAR ) return false;
    const float high = camera_.sensor_height / camera_.focal_length, wide = high * float( w_ ) / float( h_ );
    const float front = std::max( far, 0.0f );
    return std::fabs( side ) < front * wide + reach * ( 1 + wide ) && std::fabs( up ) < front * high + reach * ( 1 + high );
}

// A tree between the camera and her is left out.
bool View::hides( Spot3 at ) const {
    const float dx = at.x - camera_.pos.x, dz = at.z - camera_.pos.z;
    const float side = dx * std::cos( turn_ ) - dz * std::sin( turn_ ), ahead = dx * std::sin( turn_ ) + dz * std::cos( turn_ );
    return ahead > -1 && ahead < behind().back - 0.4f && std::fabs( side ) < 1.6f;
}


// -- The land, made once for each level.

void View::build( const Walk& walk ) {
    const Level& level = *walk.level;
    land_.clear();
    chute_.clear();
    constexpr float HALF = float( CELL ) / 2000, LIP = 0.16f;
    for ( int row = 0; row < level.rows; ++row )
        for ( int column = 0; column < level.columns; ++column ) {
            const int high = walk.height( column, row );
            if ( high < 0 ) continue;
            Block block;
            block.at = { metres( column * CELL ) + HALF, metres( high ), metres( ( level.rows - 1 - row ) * CELL ) + HALF };
            const bool odd = ( column + row ) & 1, green = high > 0;
            const Spot3 inside{ 0, -3, 0 };
            block.mesh.quad( { -HALF, 0, -HALF }, { HALF, 0, -HALF }, { HALF, 0, HALF }, { -HALF, 0, HALF },
                green ? odd ? Land : LandDark : odd ? Sand : SandLight, &inside );
            for ( int i = 0; i < 4; ++i ) {
                const int right = i == 0 ? 1 : i == 1 ? -1 : 0, away = i == 2 ? 1 : i == 3 ? -1 : 0;
                const float down = std::max( SEA_LEVEL - 0.05f, metres( walk.height( column + right, row - away ) ) ) - block.at.y;
                if ( down >= 0 ) continue;
                const float x = float( right ) * HALF, z = float( away ) * HALF, ax = float( away ) * HALF, az = float( right ) * HALF;
                const Spot3 middle{ 0, down / 2, 0 };
                const float edge = std::max( down, -LIP );
                block.mesh.quad( { x - ax, 0, z - az }, { x + ax, 0, z + az }, { x + ax, edge, z + az }, { x - ax, edge, z - az }, green ? LandDark : WetSand, &middle );
                if ( down < edge ) block.mesh.quad( { x - ax, edge, z - az }, { x + ax, edge, z + az }, { x + ax, down, z + az }, { x - ax, down, z - az }, Cliff, &middle );
            }
            block.mesh.share();
            land_.push_back( std::move( block ) );
        }

    // The slide: stripes of a metre between two red edges, on poles.
    const int length = walk.slide_length();
    for ( int from = 0; from < length; from += 1000 ) {
        const int to = std::min( length, from + 1000 );
        Block block;
        block.at = metres( walk.slide_at( ( from + to ) / 2, 0 ) );
        const auto point = [&]( int along, int side, float up ) {
            const Spot3 p = metres( walk.slide_at( along, side ) );
            return Spot3{ p.x - block.at.x, p.y - block.at.y + up, p.z - block.at.z };
        };
        block.mesh.quad( point( from, -900, 0.04f ), point( from, 900, 0.04f ), point( to, 900, 0.04f ), point( to, -900, 0.04f ), from / 1000 % 2 ? FlagYellow : Mango );
        for ( const int side : { -1, 1 } ) block.mesh.quad( point( from, 900 * side, 0.04f ), point( from, 1050 * side, 0.45f ), point( to, 1050 * side, 0.45f ), point( to, 900 * side, 0.04f ), FlagRed );
        if ( from / 1000 % 4 == 2 ) {
            const Point here = walk.slide_at( from, 0 );
            const float floor = std::max( -1.0f, metres( walk.floor_at( here.x, here.z ) ) );
            if ( metres( here.y ) - floor > 0.4f ) block.mesh.tube( { point( from, 0, 0 ).x, floor - block.at.y, point( from, 0, 0 ).z }, 0.13f, point( from, 0, 0 ), 0.1f, Pole, 6 );
        }
        block.mesh.share();
        chute_.push_back( std::move( block ) );
    }
}


// Islands of our own around the level: she cannot go there, but there is always something to see.
void View::build_around( const Walk& walk ) {
    islets_.clear();
    props_.clear();
    const Level& level = *walk.level;
    const float half_x = metres( level.columns * CELL ) / 2, half_z = metres( level.rows * CELL ) / 2;
    uint32_t seed = uint32_t( level.columns * 977 + level.rows * 131 + level.look );
    const auto chance = [&] {
        seed = seed * 1664525u + 1013904223u;
        return float( seed >> 16 & 1023 ) / 1023;
    };
    constexpr int NEAR = 9, ALL = 19;
    for ( int i = 0; i < ALL; ++i ) {
        const bool hill = i == ALL - 1, near = i < NEAR;
        const float angle = hill ? 2.2f : TURN * ( float( near ? i : i - NEAR ) + ( near ? 0.2f : 0.6f ) + 0.5f * chance() ) / float( near ? NEAR : ALL - 1 - NEAR );
        const float wide = hill ? 34 : near ? 5 + 5 * chance() : 11 + 9 * chance(), tall = hill ? 26 : wide * ( 0.15f + 0.3f * chance() );
        const float s = std::sin( angle ), c = std::cos( angle );
        const float border = std::min( half_x / std::max( 0.01f, std::fabs( s ) ), half_z / std::max( 0.01f, std::fabs( c ) ) );
        const float away = border + wide * 1.3f + ( hill ? 95 : near ? 9 + 14 * chance() : 48 + 45 * chance() );
        Islet one;
        one.wide = wide;
        one.at = { half_x + s * away, 0, half_z + c * away };
        // A beach, a slope and a top, each a ring of corners that is not quite round.
        constexpr int SIDES = 11;
        const float rings[4][2]{ { 1, SEA_LEVEL }, { 0.8f, 0.25f }, { hill ? 0.42f : 0.5f, tall * 0.62f }, { hill ? 0.1f : 0.2f, tall } };
        float bump[SIDES];
        for ( float& b : bump ) b = 0.86f + 0.14f * chance();
        const auto point = [&]( int ring, int side ) {
            const float a = TURN * float( side % SIDES ) / SIDES, r = wide * rings[ring][0] * bump[side % SIDES];
            return Spot3{ std::cos( a ) * r, rings[ring][1], std::sin( a ) * r };
        };
        const Spot3 inside{ 0, -40, 0 }, top{ 0, tall * 1.04f, 0 };
        for ( int side = 0; side < SIDES; ++side ) {
            for ( int ring = 0; ring < 3; ++ring )
                one.land.quad( point( ring, side ), point( ring, side + 1 ), point( ring + 1, side + 1 ), point( ring + 1, side ), ring ? side % 2 ? Land : LandDark : side % 2 ? Sand : SandLight, &inside );
            one.land.triangle( point( 3, side ), point( 3, side + 1 ), top, Land, &inside );
        }
        one.land.share();
        // Trees and houses on the beach and the first slope.
        for ( int k = 0; !hill && k < ( near ? 4 : 5 ); ++k ) {
            const float a = TURN * ( float( k ) + 0.7f * chance() ) / ( near ? 4 : 5 ), n = chance();
            const float r = 0.72f, y = 0.25f;
            const bool house = !near && k == 0;
            const Mesh* mesh = house ? &shapes_.house[i % 3] : level.look == 1 ? n < 0.5f ? &shapes_.tall_cactus : n < 0.8f ? &shapes_.divi : &shapes_.boulder
                : n < 0.65f ? &shapes_.palm : n < 0.8f ? &shapes_.bush : &shapes_.parasol;
            props_.push_back( { mesh, { one.at.x + std::cos( a ) * wide * r, y - 0.1f, one.at.z + std::sin( a ) * wide * r }, house ? 0 : TURN * chance(), near ? 1 + 0.3f * chance() : 1.3f + 0.4f * chance() } );
        }
        islets_.push_back( std::move( one ) );
    }
}

void View::around() {
    if ( bare_ ) return;
    for ( const Islet& one : islets_ ) put( one.land, one.at );
    for ( const Prop& p : props_ ) put( *p.mesh, p.at, { 0, p.turn, 0 }, { p.size, p.size, p.size } );
}


// -- Time.

void View::open_level( const Walk& walk ) {
    build( walk );
    build_around( walk );
    for ( Spark& s : sparks_ ) s = Spark();
    turn_ = her_turn_ = float( walk.level->turn ) * TURN / 8;
    focus_ = metres( walk.at );
    back_ = 5;
    lift_ = tilt_ = 0;
    hand_ = 0;
    shake_ = 0;
    run_ = lean_ = squash_ = 0;
}

// The camera stands on a circle around a point above her head.
View::Behind View::behind() const {
    const float up = 1.35f + 1.4f * upright() + lift_, angle = std::clamp( std::atan2( up, back_ ) + tilt_, LOWEST, HIGHEST ), far = std::hypot( up, back_ );
    return { std::cos( angle ) * far, 1.75f + std::sin( angle ) * far, angle };
}

void View::steer( float right, float up ) {
    if ( right == 0 && up == 0 ) return;
    turn_ = wrap( turn_ + right );
    // Not further than the camera really goes, or the way back would seem stuck.
    const float now = behind().angle;
    tilt_ += std::clamp( now + up, LOWEST, HIGHEST ) - now;
    hand_ = HOLD;
}

void View::step( const Walk& walk ) {
    ++time_;
    if ( hand_ ) --hand_;
    if ( shake_ ) --shake_;
    const Spot3 her = metres( walk.at );
    const float speed = std::hypot( float( walk.vx ), float( walk.vz ) );
    const bool slides = walk.slide >= 0, hangs = walk.liana >= 0;
    run_ += slides ? 0.05f : hangs ? 0.03f : speed > 8 ? speed / 1000 * 0.42f : 0.015f;

    // She turns quickly to where she goes, and the camera comes after her slowly. When she
    // walks towards the camera it stays, or the stick would mean something else every moment.
    const float wanted = std::atan2( float( walk.face_x ), float( walk.face_z ) );
    const float left = wrap( wanted - her_turn_ );
    her_turn_ += left * 0.25f;
    lean_ += ( ( walk.ground ? std::clamp( left, -1.0f, 1.0f ) * 0.3f : 0 ) - lean_ ) * 0.2f;
    const float around = wrap( wanted - turn_ );
    if ( hand_ ) {} // The hands have it.
    else if ( slides ) turn_ += around * 0.07f;
    else if ( !hangs && speed > 30 ) turn_ += std::sin( around ) * ( std::fabs( around ) < 2.5f ? 0.016f : 0 );

    const float jump = std::hypot( her.x - focus_.x, her.y - focus_.y, her.z - focus_.z );
    if ( jump > 10 ) focus_ = her;
    focus_.x += ( her.x - focus_.x ) * 0.3f;
    focus_.z += ( her.z - focus_.z ) * 0.3f;
    focus_.y += ( her.y - focus_.y ) * ( slides || walk.ground ? 0.16f : 0.07f );

    // A hill between the camera and her: come nearer, and look from higher up.
    const float upright = this->upright(), rise = behind().high - lift_ - 1.2f;
    const float most = 6 + 4 * upright + ( slides ? 1.2f : hangs ? 1.8f : 0 );
    float free = most, above = 0;
    for ( float far = 1.5f; far <= most; far += 0.5f ) {
        const float floor = metres( walk.floor_at( int( ( focus_.x - std::sin( turn_ ) * far ) * 1000 ), int( ( focus_.z - std::cos( turn_ ) * far ) * 1000 ) ) );
        const float line = focus_.y + 1.2f + rise * far / most;
        if ( floor + 0.6f < line ) continue;
        free = std::max( 3.0f, far - 0.6f );
        above = std::clamp( floor + 0.9f - line, 0.0f, 4.0f );
        break;
    }
    back_ += ( free - back_ ) * ( free < back_ ? 0.15f : 0.04f );
    lift_ += ( above - lift_ ) * 0.08f;

    for ( Spark& s : sparks_ ) {
        if ( !s.left ) continue;
        --s.left;
        s.x += s.dx, s.y += s.dy, s.z += s.dz;
        s.dy -= 0.006f;
    }
    const uint32_t e = walk.events;
    if ( e & TookMango ) burst( { her.x, her.y + 0.9f, her.z }, 10, Mango, 0.06f );
    if ( e & Stomped ) burst( { her.x, her.y + 0.3f, her.z }, 14, Shell, 0.07f );
    if ( e & Landed ) burst( { her.x, her.y + 0.05f, her.z }, 8, SandLight, 0.04f );
    if ( e & Hurt ) burst( { her.x, her.y + 0.8f, her.z }, 14, White, 0.07f ), shake_ = 22;
    if ( e & NewParasol ) burst( { her.x, her.y + 1.5f, her.z }, 16, Petal, 0.07f );
    if ( e & Grabbed ) burst( { her.x, her.y + 1.4f, her.z }, 10, LianaLight, 0.05f );
    if ( e & Ready ) burst( { her.x, her.y + 1.5f, her.z }, 60, Lamp, 0.12f );
    if ( slides && time_ % 2 ) burst( { her.x, her.y + 0.1f, her.z }, 1, White, 0.03f );
    if ( walk.ground && speed > 60 && time_ % 7 == 0 ) burst( { her.x, her.y + 0.06f, her.z }, 1, SandLight, 0.025f );
    if ( walk.open() && time_ % 6 == 0 )
        for ( const Item& item : walk.items )
            if ( item.kind == 'F' ) burst( { metres( item.at.x ), metres( item.at.y ) + 15.5f, metres( item.at.z ) }, 1, Lamp, 0.08f );
}


// -- The picture.

// Draws what floor_[haze] holds, without depth.
void View::flat( int haze ) {
    Mesh& mesh = floor_[haze];
    if ( mesh.faces.empty() ) return;
    painter_.put( mesh, {}, haze, false, false );
    mesh.faces.clear();
}

void View::water( const Walk& walk ) {
    const float s = std::sin( turn_ ), c = std::cos( turn_ );
    const Spot3 inside{ camera_.pos.x, -50, camera_.pos.z };
    // The open sea in bands, from far to near.
    for ( int haze = HAZE - 1; haze >= 0; --haze ) {
        const float near = haze ? HAZE_FROM + HAZE_STEP * float( haze ) : -20, far = haze == HAZE - 1 ? 900 : HAZE_FROM + HAZE_STEP * float( haze + 1 ), wide = far * 1.8f + 20;
        const auto point = [&]( float ahead, float side ) { return Spot3{ camera_.pos.x + s * ahead + c * side, SEA_LEVEL, camera_.pos.z + c * ahead - s * side }; };
        floor_[haze].faces.clear();
        floor_[haze].quad( point( near, -wide ), point( near, wide ), point( far, wide ), point( far, -wide ), Sea, &inside );
        flat( haze );
    }

    const auto rug = [&]( float x, float z, float w, float l, Paint paint ) {
        float far = 0;
        if ( !seen( { x, SEA_LEVEL, z }, w + l, far ) ) return;
        floor_[haze_at( far )].quad( { x - w, SEA_LEVEL, z - l }, { x + w, SEA_LEVEL, z - l }, { x + w, SEA_LEVEL, z + l }, { x - w, SEA_LEVEL, z + l }, paint, &inside );
    };
    // Glitter that drifts slowly.
    const int mx = int( camera_.pos.x / 5 ), mz = int( camera_.pos.z / 5 );
    for ( int i = -9; i <= 9; ++i )
        for ( int j = -9; j <= 9; ++j ) {
            const uint32_t n = uint32_t( ( mx + i ) * 7919 + ( mz + j ) * 104729 ) * 2654435761u;
            const float beat = std::sin( float( time_ ) * 0.02f + float( n >> 20 & 63 ) );
            if ( beat > 0 ) rug( float( mx + i ) * 5 + float( n >> 8 & 15 ) / 4, float( mz + j ) * 5 + float( n >> 12 & 15 ) / 4, 0.9f * beat, 0.07f, SeaLight );
        }
    for ( const Islet& one : islets_ ) {
        float away = 0;
        if ( bare_ || !seen( { one.at.x, SEA_LEVEL, one.at.z }, one.wide * 1.3f, away ) ) continue;
        for ( const bool foam : { false, true } )
            for ( int i = 0; i < 12; ++i ) {
                const float a = TURN * float( i ) / 12, b = TURN * float( i + 1 ) / 12, r = one.wide * ( foam ? 1.05f : 1.22f );
                floor_[haze_at( away )].triangle( { one.at.x, SEA_LEVEL, one.at.z }, { one.at.x + std::cos( a ) * r, SEA_LEVEL, one.at.z + std::sin( a ) * r },
                    { one.at.x + std::cos( b ) * r, SEA_LEVEL, one.at.z + std::sin( b ) * r }, foam ? Foam : ShallowLight, &inside );
            }
    }
    for ( int haze = HAZE - 1; haze >= 0; --haze ) flat( haze );
    const Level& level = *walk.level;
    const float wave = 0.22f + 0.1f * std::sin( float( time_ ) * 0.04f );
    for ( const bool foam : { false, true } ) {
        for ( int row = 0; row < level.rows; ++row )
            for ( int column = 0; column < level.columns; ++column ) {
                if ( walk.height( column, row ) >= 0 ) continue;
                const float x = metres( column * CELL ) + 1, z = metres( ( level.rows - 1 - row ) * CELL ) + 1;
                bool shore = false;
                for ( int right = -1; right <= 1; ++right )
                    for ( int away = -1; away <= 1; ++away ) {
                        if ( walk.height( column + right, row - away ) < 0 ) continue;
                        shore = true;
                        if ( foam && ( !right || !away ) ) rug( x + float( right ) * ( 1 - wave ), z + float( away ) * ( 1 - wave ), right ? wave : 1, away ? wave : 1, Foam );
                    }
                if ( shore && !foam ) rug( x, z, 1, 1, ( column + row ) & 1 ? Shallow : ShallowLight );
            }
        for ( int haze = HAZE - 1; haze >= 0; --haze ) flat( haze );
    }
}

void View::blocks( const std::vector<Block>& all ) {
    for ( const Block& block : all ) put( block.mesh, block.at );
}

// A round shadow on whatever lies below.
void View::blot( const Walk& walk, float x, float z, float size, float above ) {
    const int floor = walk.floor_at( int( x * 1000 ), int( z * 1000 ) );
    const float y = floor < 0 ? SEA_LEVEL : metres( floor );
    if ( shade_land_.faces.empty() ) {
        const Spot3 inside{ 0, -1, 0 };
        for ( int i = 0; i < 10; ++i ) {
            const float a = TURN * float( i ) / 10, b = TURN * float( i + 1 ) / 10;
            for ( Mesh* mesh : { &shade_land_, &shade_ } )
                if ( mesh == &shade_land_ || int( shade_.faces.size() ) < 10 )
                    mesh->triangle( { 0, 0, 0 }, { std::cos( a ), 0, std::sin( a ) }, { std::cos( b ), 0, std::sin( b ) }, mesh == &shade_ ? Shadow : ShadowLand, &inside );
        }
    }
    const float small = size * ( 1 - std::min( 0.5f, above * 0.15f ) );
    put( floor == 0 ? shade_ : shade_land_, { x, y + 0.04f, z }, {}, { small, 1, small }, 0, false );
}

void View::lianas( const Walk& walk ) {
    for ( size_t i = 0; i < walk.items.size(); ++i ) {
        const Item& item = walk.items[i];
        if ( item.kind != 'L' ) continue;
        const Spot3 top = metres( item.at );
        // The tree stands beside the way across.
        const bool along_x = walk.floor_at( item.at.x - 2 * CELL, item.at.z ) >= 0 || walk.floor_at( item.at.x + 2 * CELL, item.at.z ) >= 0;
        const Spot3 foot{ top.x + ( along_x ? 0 : 4.6f ), 0, top.z + ( along_x ? 4.6f : 0 ) };
        if ( !hides( foot ) ) put( shapes_.mangrove, { top.x, 0, top.z }, { 0, along_x ? 0 : TURN / 4, 0 } );

        const bool held = walk.liana == int( i );
        const float sway = 0.25f * std::sin( float( time_ ) * 0.025f + float( i ) );
        Spot3 end{ top.x + ( along_x ? sway : 0 ), metres( ROPE_END ), top.z + ( along_x ? 0 : sway ) };
        if ( held ) end = { metres( walk.at.x ) + std::sin( her_turn_ ) * 0.2f, metres( walk.at.y ) + 1.05f, metres( walk.at.z ) + std::cos( her_turn_ ) * 0.2f };
        rope_.faces.clear();
        rope_.reach = 0;
        const auto near = [&]( Spot3 p ) { return Spot3{ p.x - end.x, p.y - end.y, p.z - end.z }; };
        const Spot3 half{ ( top.x + end.x ) / 2, ( top.y + end.y ) / 2, ( top.z + end.z ) / 2 };
        rope_.tube( near( top ), 0.06f, near( half ), 0.07f, Liana, 5 );
        rope_.tube( near( half ), 0.07f, { 0, 0, 0 }, 0.08f, LianaLight, 5 );
        rope_.tube( { 0, 0, 0 }, 0.08f, { 0, -0.7f, 0 }, 0.03f, Liana, 5 );
        // A flower to jump to.
        if ( !held ) rope_.ball( { 0, -0.05f, 0 }, { 0.24f, 0.24f, 0.24f }, Petal, 7, 5 ), rope_.ball( { 0, -0.05f, 0 }, { 0.13f, 0.29f, 0.29f }, PetalHeart, 6, 4 );
        put( rope_, end );
    }
}

void View::inhabitants( const Walk& walk ) {
    for ( const Item& item : walk.items ) {
        if ( !item.kind || item.kind == 'L' ) continue;
        const Spot3 at = metres( item.at );
        const uint32_t n = uint32_t( item.home * 31 + item.at.z ) * 2654435761u;
        const float turn = float( n >> 20 & 255 ) / 255 * TURN, size = 0.85f + float( n >> 12 & 127 ) / 400, beat = float( time_ ) * 0.16f + float( n >> 28 );
        const auto stand = [&]( const Mesh& mesh, float wide, float s, float angle ) {
            if ( hides( at ) ) return;
            blot( walk, at.x, at.z, wide * s );
            put( mesh, at, { 0, angle, 0 }, { s, s, s } );
        };
        switch ( item.kind ) {
        case 'm':
            blot( walk, at.x, at.z, 0.22f );
            put( shapes_.mango, { at.x, at.y + 0.08f * std::sin( beat * 0.6f ), at.z }, { 0, float( time_ ) * 0.06f, 0.25f }, { 1.15f, 1.15f, 1.15f } );
            break;
        case 'k': {
            const float hop = 0.03f * std::fabs( std::sin( beat * 1.4f ) ), face = std::atan2( at.x - metres( walk.at.x ), at.z - metres( walk.at.z ) );
            blot( walk, at.x, at.z, 0.65f );
            // It looks at her.
            put( shapes_.crab, { at.x, at.y + hop, at.z }, { 0, face, 0 }, { 1.1f, 1, 1.1f } );
            put( shapes_.claw, { at.x, at.y + hop + 0.05f * std::sin( beat ), at.z }, { 0, face, 0 }, { 1.1f, 1, 1.1f } );
            break;
        }
        case 'p': stand( shapes_.palm, 0.9f, size, turn ); break;
        case 'c': stand( shapes_.tall_cactus, 0.6f, size, turn ); break;
        case 'd': stand( shapes_.divi, 1, size, 0.3f ); break;
        case 'r': stand( shapes_.boulder, 1, 1.1f, turn ); break;
        case 'b': stand( shapes_.bush, 0.7f, size, turn ); break;
        case 'h': stand( shapes_.house[n % 3], 2, 0.9f, 0 ); break;
        case 'C': stand( shapes_.parasol, 1.1f, walk.start.x == item.at.x && walk.start.z == item.at.z ? 1.15f : 1, turn ); break;
        case 'F': {
            put( shapes_.tower, at );
            // Its doors: dark while it is shut, bright when she may come in.
            rope_.faces.clear();
            rope_.reach = 0;
            const Paint door = walk.open() ? Lamp : Door;
            for ( const float side : { -1.0f, 1.0f } ) {
                rope_.box( { 1.68f * side, 0.9f, 0 }, { 0.1f, 0.9f, 0.45f }, door );
                rope_.box( { 0, 0.9f, 1.68f * side }, { 0.45f, 0.9f, 0.1f }, door );
            }
            put( rope_, at );
            break;
        }
        default: break;
        }
    }
}

void View::draw( uint16_t* pixels, const Walk& walk ) {
    target( pixels );
    free_ = true;
    curve_ = 0;
    metres_ = float( walk.level->look * PLACE_LENGTH + 10 );
    mix_colours( metres_ );

    const float shake = shake_ ? 0.05f * float( shake_ ) / 22 * std::sin( float( shake_ ) * 2.3f ) : 0;
    const Behind stand = behind();
    const float s = std::sin( turn_ ), c = std::cos( turn_ );
    camera_.pos = { focus_.x - s * stand.back + shake, focus_.y + stand.high + shake, focus_.z - c * stand.back };
    // Never under the ground or the water.
    camera_.pos.y = std::max( { camera_.pos.y, 0.4f, metres( walk.floor_at( int( camera_.pos.x * 1000 ), int( camera_.pos.z * 1000 ) ) ) + 0.5f } );
    // A little above her head, so that there is room to see where she goes.
    camera_.rotate = { stand.angle, turn_, 0 };
    camera_.focal_length = 39;
    light_.light = { -0.45f, 0.8f, -0.55f };

    std::fill( depth_.begin(), depth_.end(), 1e9f );
    painter_.begin( target_, camera_, light_, table_, depth_ );
    sky();
    water( walk );
    around();
    blocks( land_ );
    blocks( chute_ );
    const float wide = metres( walk.level->columns * CELL ), deep = metres( walk.level->rows * CELL );
    const float bob = 0.1f * std::sin( float( time_ ) * 0.04f );
    put( shapes_.boat, { -9, bob - 0.4f, deep * 0.6f }, { 0, 0.6f, bob * 0.4f } );
    put( shapes_.boat, { wide * 0.45f, bob - 0.4f, deep + 14 }, { 0, 2.1f, -bob * 0.4f } );
    put( shapes_.boat, { wide + 11, bob - 0.4f, deep * 0.3f }, { 0, 4, bob * 0.4f } );
    inhabitants( walk );
    lianas( walk );

    if ( !walk.safe || walk.over || walk.safe / 5 % 2 == 0 ) {
        const Spot3 her = metres( walk.at );
        Pose pose{ her.x, her.y, her.z };
        pose.turn = her_turn_;
        pose.step = run_ * TURN / 2;
        pose.lean = lean_;
        pose.still = std::abs( walk.vx ) + std::abs( walk.vz ) < 15;
        pose.does = walk.slide >= 0 && !walk.hop ? Pose::Slides : walk.liana >= 0 ? Pose::Hangs : walk.ground ? Pose::Runs : Pose::Flies;
        if ( pose.does == Pose::Flies ) pose.rise = std::clamp( float( walk.slide >= 0 ? walk.hop_rise : walk.rise ) / 168, -1.0f, 1.0f );
        if ( walk.slide < 0 ) blot( walk, her.x, her.z, 0.42f, std::max( 0.0f, her.y - metres( walk.floor_at( walk.at.x, walk.at.z ) ) ) );
        yuana( pose );
    }
    painter_.flush();
    sparks();
}

} // namespace yuana3d
