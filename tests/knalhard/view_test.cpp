//
//  PocketOS Labs - KNALHARD - tests of the picture, rules P3 and P5
//

// Includes
#include "../../src/apps/knalhard/arena.h"
#include "../../src/apps/knalhard/rival.h"
#include "../../src/apps/knalhard/view.h"
#include "check.h"

using namespace knalhard;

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

} // namespace

int main() {
    view.make( refinery() );
    CHECK( outcome( false ) == outcome( true ) );
    pass( "P3: the same fight with and without a picture" );
    test_blast();
    pass( "P5: an explosion lights the ground, smokes, and leaves only soot" );
}
