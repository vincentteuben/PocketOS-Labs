//
//  PocketOS Labs - YUANA 3D - tests of rules V1 to V5 and G3
//
//  The camera and the picture. The drawings are in view_cards.h.
//

// Includes
#include "check.h"
#include "runner.h"
#include "view_cards.h"
#include "../../src/apps/yuana3d/view.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace yuana3d;

namespace {

constexpr int W = 640, H = 360;
constexpr float DEGREES = 57.29578f;

Level beach() {
    static const std::string sand( 34, '0' ), empty( 34, ' ' ), start = std::string( 17, ' ' ) + "Y" + std::string( 16, ' ' );
    Level level{ "", "", 34, 18, 1, 0, 0, {}, {}, {}, 0, 0 };
    for ( int row = 0; row < 18; ++row ) level.ground[row] = sand.c_str(), level.things[row] = row == 16 ? start.c_str() : empty.c_str();
    return level;
}

void move( View& view, Walk& walk, char what ) {
    CHECK( std::strchr( "qerf^-", what ) );
    for ( int i = 0; i < 10; ++i ) {
        view.steer( what == 'e' ? 0.045f : what == 'q' ? -0.045f : 0, what == 'r' ? 0.02f : what == 'f' ? -0.02f : 0 );
        Hold hold;
        hold.z = what == '^' ? 100 : 0;
        walk.step( hold );
        view.step( walk );
    }
}

void drawings() {
    bool good = true;
    for ( const auto& card : yuana3d_cards::VIEW_CARDS ) {
        const Level level = beach();
        Walk walk;
        CHECK( walk.load( level ) );
        const auto view = std::make_unique<View>();
        view->open( W, H );
        view->open_level( walk );
        for ( int i = 0; i < 6; ++i ) move( *view, walk, '-' ); // The camera finds its place.
        for ( const auto& frame : card.frames ) {
            for ( const char* c = frame.moves; *c; ++c ) move( *view, walk, *c );
            const float angle = ( card.above ? view->turned() : view->tilted() ) * DEGREES;
            if ( std::fabs( std::remainder( angle - float( frame.angle ), 360.0f ) ) <= 8 ) continue;
            std::printf( "%s, %s: drawn %d, played %.1f\n", card.title, frame.caption, frame.angle, double( angle ) );
            good = false;
        }
    }
    CHECK( good );
    pass( "G3: every drawing of the camera happens so in the game" );
}

void turning() {
    const Level level = beach();
    Walk walk;
    CHECK( walk.load( level ) );
    const auto view = std::make_unique<View>();
    view->open( W, H );
    view->open_level( walk );
    float around = 0, before = view->turned();
    for ( int i = 0; i < 20; ++i ) move( *view, walk, 'e' ), around += std::remainder( view->turned() - before, 6.2831853f ), before = view->turned();
    CHECK( around > 6.2831853f );
    for ( int i = 0; i < 20; ++i ) move( *view, walk, 'r' );
    CHECK( view->tilted() * DEGREES > 55 && view->tilted() * DEGREES < 63.5f );
    move( *view, walk, 'f' );
    CHECK( view->tilted() * DEGREES < 55 ); // At the limit the way back works at once.
    for ( int i = 0; i < 20; ++i ) move( *view, walk, 'f' );
    CHECK( view->tilted() * DEGREES > 3.9f && view->tilted() * DEGREES < 10 );
    pass( "V1: the hands turn the camera all the way round, and up and down to a limit" );

    // It stays 120 steps, and then comes behind her while she walks.
    view->open_level( walk );
    view->steer( 1, 0 );
    const float set = view->turned();
    Hold away;
    away.z = 100;
    for ( int i = 0; i < 119; ++i ) {
        walk.step( away );
        view->step( walk );
        CHECK( view->turned() == set );
    }
    for ( int i = 0; i < 60; ++i ) walk.step( away ), view->step( walk );
    CHECK( view->turned() < set - 0.3f );
    pass( "V2: the camera stays where the hands put it, and later comes behind her" );
}

// How many pixels differ by more than two shades in a colour.
int differ( const std::vector<uint16_t>& a, const std::vector<uint16_t>& b ) {
    int count = 0;
    for ( size_t i = 0; i < a.size(); ++i ) {
        const int r = ( a[i] >> 11 ) - ( b[i] >> 11 ), g = ( a[i] >> 5 & 63 ) - ( b[i] >> 5 & 63 ), blue = ( a[i] & 31 ) - ( b[i] & 31 );
        count += std::abs( r ) > 2 || std::abs( g ) > 4 || std::abs( blue ) > 2;
    }
    return count;
}

void far_away() {
    const auto view = std::make_unique<View>();
    view->open( W, H );
    std::vector<uint16_t> with( W * H ), without( W * H );
    int fresh = 0;
    for ( const int from : { 0, 340, 700, 1100, 1300 } ) {
        Game game;
        game.start( uint32_t( from ) );
        const Runner runner{ 0, true };
        while ( game.metres() < from ) game.step( runner.look( game ) );
        for ( int i = 0; i < 900; ++i ) {
            const float way = float( game.way ) / 1000;
            game.step( runner.look( game ) );
            view->step( game );
            Game less = game;
            bool any = false;
            for ( Thing& t : less.things ) {
                const float far = float( t.at ) / 1000 - float( game.way ) / 1000, was = float( t.at ) / 1000 - way;
                if ( t.kind != Kind::None && far <= FAR && was > FAR ) t.kind = Kind::None, any = true;
            }
            if ( !any ) continue;
            ++fresh;
            view->draw( with.data(), game );
            view->draw( without.data(), less );
            const int pixels = differ( with, without );
            if ( pixels ) std::printf( "%d pixels at %d m\n", pixels, game.metres() );
            CHECK( pixels <= 3 ); // Of 230400: the sky is not quite the haze.
        }
    }
    CHECK( fresh > 50 );
    CHECK( haze_at( FAR - 5 ) == HAZE - 1 && NEAREST_NEW >= int( FAR * 1000 ) );
    pass( "V3: what is new in the run begins in the haze" );
}

void same_pixels() {
    const auto view = std::make_unique<View>();
    view->open( W, H );
    std::vector<uint16_t> fast( W * H ), fenix( W * H );
    int pictures = 0;
    const auto compare = [&]( const auto& game ) {
        view->plain( false );
        view->draw( fast.data(), game );
        view->plain( true );
        view->draw( fenix.data(), game );
        CHECK( fast == fenix );
        ++pictures;
    };
    Game game;
    game.start( 5 );
    const Runner runner{ 0, true };
    for ( int i = 0; game.metres() < 1550; ++i ) {
        game.step( runner.look( game ) );
        view->step( game );
        if ( i % 60 == 0 ) compare( game );
    }
    view->face( 1 );
    compare( game );
    view->face( 0 );
    for ( const Level& level : LEVELS ) {
        Walk walk;
        CHECK( walk.load( level ) );
        view->open_level( walk );
        for ( int i = 0; i < 1500; ++i ) {
            Hold hold;
            hold.x = int( 100 * std::sin( float( i ) * 0.013f ) ), hold.z = int( 100 * std::cos( float( i ) * 0.013f ) );
            hold.jump = i % 90 == 0;
            walk.step( hold );
            view->steer( i / 300 % 2 ? 0.03f : 0, i % 400 < 60 ? 0.02f : i % 400 < 130 ? -0.02f : 0 );
            view->step( walk );
            if ( i % 25 == 0 ) compare( walk );
        }
    }
    CHECK( pictures > 200 );
    pass( "V4: the faster way gives every pixel that FENIX gives" );
}

void islands() {
    const auto view = std::make_unique<View>();
    view->open( W, H );
    std::vector<uint16_t> with( W * H ), without( W * H );
    for ( const Level& level : LEVELS ) {
        Walk walk;
        CHECK( walk.load( level ) );
        view->open_level( walk );
        for ( int side = 0; side < 8; ++side ) {
            view->bare( false );
            view->draw( with.data(), walk );
            view->bare( true );
            view->draw( without.data(), walk );
            const int pixels = differ( with, without );
            if ( pixels < 300 ) std::printf( "%s, side %d: %d pixels\n", level.name, side, pixels );
            CHECK( pixels >= 300 );
            view->steer( 6.2831853f / 8, 0 );
        }
        view->bare( false );
    }
    pass( "V5: islands on every side of every level" );
}

void left_out() {
    const auto view = std::make_unique<View>();
    view->open( W, H );
    std::vector<uint16_t> quick( W * H ), all( W * H );
    for ( const Level& level : LEVELS ) {
        Walk walk;
        CHECK( walk.load( level ) );
        view->open_level( walk );
        for ( int side = 0; side < 32; ++side ) {
            view->everything( false );
            view->draw( quick.data(), walk );
            view->everything( true );
            view->draw( all.data(), walk );
            const int pixels = differ( quick, all );
            if ( pixels ) std::printf( "%s, side %d: %d pixels are missing\n", level.name, side, pixels );
            CHECK( pixels == 0 );
            view->steer( 6.2831853f / 16, side == 16 ? 0.6f : 0 );
        }
        view->everything( false );
    }
    pass( "V6: nothing inside the picture is left out" );
}

} // namespace


int main() {
    drawings();
    turning();
    far_away();
    same_pixels();
    islands();
    left_out();
    return 0;
}
