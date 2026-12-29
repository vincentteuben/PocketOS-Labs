//
//  PocketOS Labs - HELLYARD - tests of the picture, rules P3, P5 and P9 to P14
//

// Includes
#include "../../src/apps/hellyard/arena.h"
#include "../../src/apps/hellyard/rival.h"
#include "../../src/apps/hellyard/view.h"
#include "check.h"
#include <algorithm>
#include <cstring>
#include <set>
#include <vector>

using namespace hellyard;

namespace {

constexpr int W = 320, H = 270;
View view;

// The same two computers fight; with or without somebody who looks.
uint32_t outcome( bool looked_at ) {
    const Arena& arena = refinery();
    const Ways ways( arena );
    Rival a, b;
    Fight fight;
    fight.start( arena, 41 );
    a.start( arena, ways, 0, SKILLS[2], 5 ), b.start( arena, ways, 1, SKILLS[2], 9 );
    if ( looked_at ) view.start( fight, 1 );
    std::vector<uint16_t> pixels( size_t( W * H ) );
    for ( int s = 0; s < 1500; ++s ) {
        const Hands hands[2]{ a.think( fight ), b.think( fight ) };
        fight.step( arena, hands );
        if ( !looked_at ) continue;
        view.step( fight, fight.events.data(), fight.event_count );
        if ( s % 25 == 0 ) view.draw( pixels.data(), W, H, fight, uint16_t( s * 977 ), int16_t( s * 5 ) );
    }
    return fight.sum();
}

float brightness( const std::vector<uint16_t>& pixels, int y0, int y1 ) {
    float sum = 0;
    for ( int y = y0; y < y1; ++y )
        for ( int x = 0; x < W; ++x ) {
            const V3 c = unpack( pixels[size_t( y * W + x )] );
            sum += c.x + c.y + c.z;
        }
    return sum / float( ( y1 - y0 ) * W * 3 );
}

int different( const std::vector<uint16_t>& a, const std::vector<uint16_t>& b, int y0, int y1 ) {
    int count = 0;
    for ( size_t i = size_t( y0 * W ); i < size_t( y1 * W ); ++i ) count += a[i] != b[i];
    return count;
}

void test_blast() {
    Fight fight;
    fight.start( refinery(), 3 );
    view.start( fight, 0 );
    const Hands still[2]{ { 0, 0, fight.fighters[0].yaw }, { 0, 0, fight.fighters[1].yaw } };
    // From one hero to a blast in front of him.
    const V3 at = metres( fight.fighters[0].at );
    const float yaw = float( fight.fighters[0].yaw ) * RADIANS;
    const V3 there = at + look( {}, yaw ).ahead * 5 + V3{ 0, .3f, 0 };
    const auto draw = [&]( std::vector<uint16_t>& pixels ) { view.draw_from( pixels.data(), W, H, fight, look( at + V3{ 0, 1.6f, 0 } + look( {}, yaw ).ahead, yaw ) ); };
    const auto step = [&] {
        fight.step( refinery(), still );
        view.step( fight, fight.events.data(), fight.event_count );
    };
    std::vector<uint16_t> before( size_t( W * H ) ), now = before, late = before;
    for ( int i = 0; i < 240; ++i ) step();
    draw( before );
    const Event blast{ What::Blast, 0, 0, 0, { int32_t( there.x * 1000 ), int32_t( there.y * 1000 ), int32_t( there.z * 1000 ) }, {} };
    fight.step( refinery(), still );
    view.step( fight, &blast, 1 );
    step(), step();
    draw( now );
    const float dark = brightness( before, H * 3 / 4, H ), lit = brightness( now, H * 3 / 4, H );
    std::printf( "     The ground goes from %.2f to %.2f\n", double( dark ), double( lit ) );
    CHECK( lit > dark * 1.3f );
    for ( int i = 0; i < 50; ++i ) step();
    draw( now );
    CHECK( different( before, now, 0, H / 2 ) > W * H / 40 ); // Smoke before the sky.
    for ( int i = 0; i < 310; ++i ) step(); // Six seconds in all.
    draw( now );
    for ( int i = 0; i < 240; ++i ) step();
    draw( late );
    const int soot = different( before, now, H / 2, H ), above = different( before, late, 0, H / 3 ), later = different( now, late, 0, H );
    std::printf( "     Six seconds later: %d points of soot; four seconds after that %d points changed\n", soot, later );
    CHECK( soot > 50 );
    CHECK( later < W * H / 50 ); // Only the flames of the chimneys move.
    (void)above;
    view.start( fight, 0 );
    for ( int i = 0; i < 2; ++i ) step();
    draw( late );
    CHECK( different( before, late, H * 2 / 3, H ) < 30 );
}

// Places all over the yard, low and high, and every way to look there.
template <class Look> void everywhere( Look look_at ) {
    for ( const V3 at : { V3{ -20, 0, -20 }, V3{ 20, 0, 20 }, V3{ -20, 0, 20 }, V3{ 20, 0, -20 }, V3{ 0, 3, 0 }, V3{ 14, 2.6f, 1.3f }, V3{ -13.8f, 5.2f, -9.5f }, V3{ 13.8f, 5.2f, 9.5f }, V3{ 0, 0, -12 }, V3{ 21.5f, 1, 21.5f } } )
        for ( int turn = 0; turn < 8; ++turn ) look_at( at + V3{ 0, 1.6f, 0 }, float( turn ) * .7853982f );
}

void test_damage() {
    const uint8_t* bank = reinterpret_cast<const uint8_t*>( PICTURE_BANK );
    Pictures pictures;
    CHECK( pictures.read( bank, PICTURE_BANK_BYTES ) && pictures.there() );
    CHECK( !pictures.read( nullptr, 0 ) && !pictures.there() );
    std::vector<uint8_t> copy( bank, bank + PICTURE_BANK_BYTES );
    const auto refused = [&]( size_t size ) { return !pictures.read( copy.data(), size ) && !pictures.there() && pictures.weapons.empty() && pictures.heroes.empty(); };
    for ( const size_t size : { size_t( 1 ), size_t( 7 ), size_t( 100 ), copy.size() / 2, copy.size() - 1 } ) CHECK( refused( size ) );
    for ( size_t i = 0; i < copy.size(); i += copy.size() / 40 ) {
        copy[i] ^= 0x41;
        CHECK( refused( copy.size() ) );
        copy[i] ^= 0x41;
    }
    // Also behind the sum: a strange picture gives colours or a no, and never reads outside itself.
    uint32_t length = 0;
    std::memcpy( &length, bank + 8, 4 );
    std::vector<uint8_t> strange( bank + 12, bank + 12 + length );
    Picture picture;
    CHECK( read_jpeg( strange.data(), strange.size(), picture ) );
    int no = 0;
    for ( uint32_t i = 0; i < 60; ++i ) {
        std::vector<uint8_t> hurt = strange;
        for ( uint32_t k = 0; k < 3; ++k ) hurt[scramble( i * 7 + k ) % ( i < 40 ? 700 : hurt.size() )] = uint8_t( scramble( i * 11 + k ) );
        if ( i % 5 == 0 ) hurt.resize( scramble( i ) % hurt.size() );
        no += !read_jpeg( hurt.data(), hurt.size(), picture );
    }
    std::printf( "     60 damaged pictures: %d refused, the others drawn as far as they go\n", no );
    CHECK( no > 5 );
}

void test_triangles( View& painted ) {
    CHECK( PICTURE_BANK_BYTES <= 2100000 );
    Fight fight;
    fight.start( refinery(), 3 );
    view.start( fight, 0 ), painted.start( fight, 0 );
    std::vector<uint16_t> pixels( size_t( W * H ) );
    size_t before = 0, now = 0;
    everywhere( [&]( V3 at, float yaw ) {
        painted.draw_from( pixels.data(), W, H, fight, look( at, yaw ) );
        const size_t old = painted.triangles();
        view.draw_from( pixels.data(), W, H, fight, look( at, yaw ) );
        CHECK( view.triangles() < old + 200 );
        before += old, now += view.triangles();
    } );
    std::printf( "     Triangles in a frame: %zu with what is painted, %zu with the pictures\n", before / 80, now / 80 );
    CHECK( now * 4 < before * 3 );
}

// Who looks over the wall has to see the ground behind it, and never the end of the refinery.
void test_closed() {
    const Skin& works = view.pictures().works_shape;
    float low = 99, gap = 0;
    for ( const Skin::Corner& c : works.corners ) low = std::min( low, c.at.y );
    std::vector<float> turns;
    for ( const Skin::Corner& c : works.corners )
        if ( c.at.y < low + .01f ) turns.push_back( std::atan2( c.at.x, c.at.z ) );
    std::sort( turns.begin(), turns.end() );
    for ( size_t i = 0; i < turns.size(); ++i ) gap = std::max( gap, i ? turns[i] - turns[i - 1] : turns[0] + 6.2831853f - turns.back() );
    float deepest = 99;
    everywhere( [&]( V3 eye, float yaw ) {
        for ( int i = 0; i < 16; ++i ) {
            const V3 way = look( {}, yaw + float( i ) * .049f ).ahead;
            // Over the top of the wall, 5.2 metres high and 22 from the middle, also in a jump of 1.3 metres.
            const float far = std::min( ( way.x > 0 ? 22 - eye.x : -22 - eye.x ) / way.x, ( way.z > 0 ? 22 - eye.z : -22 - eye.z ) / way.z );
            const float along = eye.x * way.x + eye.z * way.z, to = std::sqrt( along * along + 48 * 48 - eye.x * eye.x - eye.z * eye.z ) - along;
            if ( far > 2 ) deepest = std::min( deepest, eye.y + 1.3f + ( 5.2f - eye.y - 1.3f ) * to / far );
        }
    } );
    std::printf( "     Seen down to %.1f m, there down to %.1f m; the widest step around is %.3f\n", double( deepest ), double( low ), double( gap ) );
    CHECK( low < deepest && gap < .12f );
    // Under each flame is a chimney: the highest point of the refinery in that direction, just below the fire.
    Shapes shapes;
    shapes.make();
    CHECK( shapes.flares.size() == 3 );
    for ( const V3& flame : shapes.flares ) {
        const float turn = std::atan2( flame.x, flame.z );
        float top = 0;
        for ( const Skin::Corner& c : works.corners )
            if ( std::fabs( std::atan2( c.at.x, c.at.z ) - turn ) < .025f ) top = std::max( top, c.at.y );
        // As high as it looks from the middle of the yard, where the refinery is drawn: 48 metres away.
        const float high = 2.2f + ( flame.y + 1.1f - 2.2f ) * 48 / std::hypot( flame.x, flame.z );
        std::printf( "     A flame at %.1f m on a chimney of %.1f m\n", double( high ), double( top ) );
        CHECK( std::fabs( top - high ) < 1.2f );
    }
}

struct Size { V3 low{ 9, 9, 9 }, high{ -9, -9, -9 }; };
template <class Shape> Size size( const Shape& shape ) {
    Size s;
    for ( const auto& c : shape.corners ) {
        s.low = { std::min( s.low.x, c.at.x ), std::min( s.low.y, c.at.y ), std::min( s.low.z, c.at.z ) };
        s.high = { std::max( s.high.x, c.at.x ), std::max( s.high.y, c.at.y ), std::max( s.high.z, c.at.z ) };
    }
    return s;
}

void test_weapons( const Shapes& shapes ) {
    static constexpr const char* NAMES[WEAPONS]{ "Hailstorm", "Rattler", "Rocket", "Bolt" };
    CHECK( view.pictures().weapons.size() == size_t( WEAPONS ) );
    for ( int k = 0; k < WEAPONS; ++k ) {
        const auto& parts = view.pictures().weapons[size_t( k )].parts;
        const Size body = size( parts[0] ), old = size( shapes.weapon[k] );
        const V3 muzzle = shapes.muzzle[k], hand = shapes.left_hand[k];
        float end = body.high.z;
        if ( k == Rattler ) end = std::max( end, size( parts[1] ).high.z );
        std::printf( "     %s: from %.3f to %.3f m, painted from %.3f; shots leave at %.3f\n", NAMES[k], double( body.low.z ), double( end ), double( old.low.z ), double( muzzle.z ) );
        CHECK( muzzle.z > end - .01f && muzzle.z - end < .05f );
        CHECK( std::fabs( body.low.z - old.low.z ) < .03f );
        // Something to hold, close to the palm.
        float near = 9;
        for ( const Skin& part : parts )
            for ( const Skin::Corner& c : part.corners ) near = std::min( near, size_of( c.at - hand ) );
        CHECK( near < .07f );
    }
    const Size pump = size( view.pictures().weapons[Hailstorm].parts[1] ), barrels = size( view.pictures().weapons[Rattler].parts[1] ), warhead = size( view.pictures().weapons[Rocket].parts[1] ), painted = size( shapes.warhead );
    const float hand = shapes.left_hand[Hailstorm].z;
    CHECK( hand > pump.low.z + .05f && hand < pump.high.z - .05f && pump.high.x < .045f );
    CHECK( std::fabs( barrels.low.x + barrels.high.x ) < .004f && std::fabs( barrels.low.y + barrels.high.y ) < .004f ); // They turn around their middle.
    CHECK( std::fabs( warhead.high.z - painted.high.z ) < .02f && std::fabs( warhead.low.z - painted.low.z ) < .02f );
}

void test_heroes( const Shapes& shapes ) {
    CHECK( view.pictures().heroes.size() == HEROES );
    for ( size_t who = 0; who < HEROES; ++who ) {
        const Hero& h = shapes.hero[who];
        const Mesh* old[]{ &h.hips, &h.chest, &h.head, &h.upper_arm, &h.lower_arm, &h.hand, &h.upper_leg, &h.lower_leg, &h.boot };
        const auto& parts = view.pictures().heroes[who].parts;
        float most = 0;
        for ( size_t i = 0; i < parts.size(); ++i ) {
            const Size a = size( parts[i] ), b = size( *old[i] );
            const bool limb = i == Pictures::UpperArm || i == Pictures::LowerArm || i == Pictures::UpperLeg || i == Pictures::LowerLeg;
            for ( const V3& d : { a.low - b.low, a.high - b.high } ) {
                const float off = std::max( std::max( std::fabs( d.x ), std::fabs( d.y ) ), std::fabs( d.z ) * ( limb ? .43f : 1.f ) );
                if ( off > .06f ) std::printf( "     Part %zu of hero %zu is %.3f m off\n", i, who, double( off ) );
                most = std::max( most, off );
            }
        }
        std::printf( "     Hero %zu: no part ends more than %.3f m from the painted one\n", who, double( most ) );
        CHECK( most < .07f );
    }
}

void test_yard() {
    Canvas other;
    other.more( refinery() );
    const uint32_t layout = other.layout();
    CHECK( layout == view.canvas().layout() );
    View given;
    CHECK( !given.take( refinery(), other.high(), layout ^ 1 ) && !given.take( refinery(), other.high() - 1, layout ) );
    uint16_t* room = given.take( refinery(), other.high(), layout );
    CHECK( room );
    const size_t size = size_t( Canvas::WIDE ) * size_t( other.high() - SHADES );
    std::fill( room, room + size, uint16_t( 0x1234 ) );
    given.make( refinery() );
    CHECK( given.canvas().sheet()[size_t( Canvas::WIDE ) * SHADES + size - 1] == 0x1234 && given.canvas().sheet()[0] == view.canvas().sheet()[0] );
    CHECK( !given.take( refinery(), other.high(), layout ) ); // Not in the middle of a fight.
}

// The other fields: each has a picture of its own, and is not drawn slower than the refinery.
void test_fields() {
    std::set<uint32_t> layouts{ view.canvas().layout() };
    Fight fight;
    std::vector<uint16_t> pixels( size_t( W * H ) );
    int above_all = 0;
    const auto frames = [&]( int number ) {
        fight.start( field( number ), 3 ), view.start( fight, 0 );
        size_t most = 0, sum = 0;
        everywhere( [&]( V3 at, float yaw ) {
            view.draw_from( pixels.data(), W, H, fight, look( at, yaw ) );
            most = std::max( most, view.triangles() ), sum += view.triangles();
            above_all += int( std::count( pixels.begin(), pixels.end(), 0x4321 ) );
        } );
        std::printf( "     %s: %zu triangles in a frame, at most %zu\n", FIELD_NAMES[number], sum / 80, most );
        return std::make_pair( sum, most );
    };
    const auto first = frames( Refinery );
    for ( int number = 1; number < FIELDS; ++number ) {
        Canvas same;
        same.more( field( number ) );
        const uint32_t before = view.canvas().layout();
        CHECK( layouts.insert( same.layout() ).second );
        view.next( field( number ) );
        CHECK( !view.take_next( same.high(), before ) && !view.take_next( same.high() + 1, same.layout() ) && !view.take_sky( 0, 100 ) && !view.take_sky( 100000, 100 ) );
        uint16_t *const room = view.take_next( same.high(), same.layout() ), *const above = view.take_sky( 512, 128 );
        CHECK( room && above && view.canvas().layout() == before ); // The old one is still there.
        std::fill( room, room + size_t( Canvas::WIDE ) * size_t( same.high() - SHADES ), uint16_t( 0x1234 ) ), std::fill( above, above + 512 * 128, uint16_t( 0x4321 ) );
        while ( view.more_next() < 100 ) CHECK( view.canvas().layout() == before );
        CHECK( view.canvas().layout() == same.layout() && view.canvas().sheet()[size_t( Canvas::WIDE ) * SHADES] == 0x1234 );
        above_all = 0;
        const auto now = frames( number );
        CHECK( above_all > W * H * 5 ); // Its own sky.
        CHECK( now.first < first.first * 3 / 2 && now.second < first.second * 3 / 2 );
    }
    view.next( refinery() ), view.forget();
    CHECK( view.more_next() == 100 );
}

} // namespace

int main() {
    view.make( refinery() );
    CHECK( outcome( false ) == outcome( true ) );
    pass( "P3: the same fight with and without a picture" );
    test_blast();
    pass( "P5: an explosion lights the ground, smokes, and leaves only soot" );
    test_damage();
    static View painted;
    painted.make( refinery(), nullptr, 0 );
    CHECK( !painted.pictures().there() && view.pictures().there() );
    test_triangles( painted );
    pass( "P9: damaged pictures are refused, and the game paints its own" );
    pass( "P10: small pictures, and fewer triangles in every place" );
    test_closed();
    pass( "P11: the refinery is closed all around, with its flames on its chimneys" );
    Shapes shapes;
    shapes.make();
    test_weapons( shapes );
    pass( "P12: the weapons fit the hands and the shots" );
    test_heroes( shapes );
    pass( "P13: the heroes are as big as the rules think" );
    test_yard();
    test_fields();
    pass( "P14: only a picture of this yard is taken" );
}
