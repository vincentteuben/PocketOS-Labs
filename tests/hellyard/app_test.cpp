//
//  PocketOS Labs - HELLYARD - tests of the app on the real PocketOS, rules P
//
//  app_test            rules P1, P2 and P6 on 960 by 540
//  app_test 1280 720   one size of rule P4
//  app_test kept       what was kept comes back; app_test broken: a damaged file does no harm
//

// Includes
#include "../../src/apps/hellyard/arena.h"
#include "../../src/apps/hellyard/canvas.h"
#include "../../src/apps/hellyard/hellyard.h"
#include "../../src/apps/hellyard/heroes.h"
#include "../../src/apps/hellyard/sound.h"
#include "../../src/hellyard_host/host.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <set>
#include <string>
#include <vector>

using namespace hellyard;
namespace hellyard {
extern const uint64_t SOUND_BANK[];
extern const size_t SOUND_BANK_BYTES;
}
namespace host = hellyard_host;

namespace {

uint32_t now_ms = 0;
int loudest = 0;
int width = 960, height = 540;
std::vector<std::vector<uint8_t>> posted;

void picture( bool sound = false ) {
    now_ms += 16 + ( now_ms % 3 != 0 );
    host::step( now_ms );
    if ( !sound ) return;
    for ( int i = 0; i < 3; ++i ) {
        const int16_t* pcm = host::pull();
        for ( size_t k = 0; k < host::BLOCK * 2; ++k ) loudest = std::max( loudest, std::abs( int( pcm[k] ) ) );
    }
}
void pictures( int count, bool sound = false ) { while ( count-- ) picture( sound ); }
bool until( Screen wanted, int most = 400 ) {
    while ( most-- && screen() != wanted ) picture();
    return screen() == wanted;
}

void press( uint16_t key ) {
    host::key( key, true ), pictures( 2 );
    host::key( key, false ), pictures( 2 );
}
const Fighter& mine() { return fight().fighters[size_t( me() )]; }
float units() { return float( std::min( width, height ) ) / 540; }
int at_x( float x ) { return int( x * units() ); }
float wide() { return float( width ) / units(); }
float high() { return float( height ) / units(); }
void tap( float x, float y ) {
    static uint32_t id = 900;
    host::finger( ++id, at_x( x ), at_x( y ), true ), pictures( 2 );
    host::finger( id, at_x( x ), at_x( y ), false ), pictures( 2 );
}

constexpr uint16_t W = 26, TWO = 31, ENTER = 40, ESCAPE = 41, SPACE = 44, RIGHT = 79, LEFT = 80, DOWN = 81, UP = 82;

void open() {
    CHECK( host::start( width, height ) );
    int most = 600;
    while ( most-- && host::home_state() != 0 ) picture();
    CHECK( host::home_state() == 0 );
    CHECK( until( Screen::Title ) );
    pictures( 60 ); // The launcher slides away first.
}

void to_title() {
    if ( screen() == Screen::Fight ) press( ESCAPE );
    for ( int i = 0; i < 4 && screen() != Screen::Title; ++i ) {
        if ( screen() == Screen::Paused ) for ( int k = 0; k < 4; ++k ) press( DOWN );
        press( screen() == Screen::Paused ? ENTER : ESCAPE );
    }
    CHECK( screen() == Screen::Title );
}
// Through the choices, with what was chosen before.
void to_level() {
    press( ENTER );
    CHECK( screen() == Screen::Hero );
    press( ENTER );
    CHECK( screen() == Screen::Field );
    press( ENTER );
    CHECK( screen() == Screen::Level );
}
void to_invite() {
    press( DOWN ), press( ENTER );
    CHECK( screen() == Screen::Hero );
    press( ENTER );
    CHECK( screen() == Screen::Field );
    press( ENTER );
    CHECK( screen() == Screen::Invite && host::wants_link() );
}
void quiet_fight() { // Against "easy".
    to_title();
    to_level();
    while ( kept().skill ) press( 82 ), press( ENTER ), to_title(), to_level(); // One row up each time.
    press( ENTER );
    CHECK( until( Screen::Fight, 4000 ) ); // Its field may still have to come.
}

int32_t gone( Spot a, Spot b ) { return std::abs( a.x - b.x ) + std::abs( a.z - b.z ); }

template <class Do> bool happens( int most, Do&& good ) {
    while ( most-- ) {
        if ( good() ) return true;
        picture();
    }
    return good();
}

void test_keys_and_mouse() {
    quiet_fight();
    const Spot start = mine().at;
    host::key( W, true );
    CHECK( happens( 30, [&] { return gone( start, mine().at ) > 800; } ) );
    host::key( W, false );
    const uint16_t yaw = looks_yaw();
    const int16_t pitch = looks_pitch();
    host::mouse( 120, -60, 0, false, false ), pictures( 3 );
    CHECK( int16_t( looks_yaw() - yaw ) > 1000 && looks_pitch() > pitch + 300 );
    CHECK( mine().yaw == looks_yaw() );
    press( TWO );
    CHECK( happens( 10, [] { return mine().weapon == Rattler; } ) );
    const int bullets = mine().ammo[Rattler];
    host::mouse( 0, 0, 0, true, false ), pictures( 40 ), host::mouse( 0, 0, 0, false, false );
    CHECK( mine().ammo[Rattler] < bullets - 2 );
    const int sticks = mine().dynamite;
    host::mouse( 0, 0, 0, false, true ), picture(), host::mouse( 0, 0, 0, false, false );
    CHECK( happens( 40, [&] { return mine().dynamite < sticks; } ) );
    CHECK( happens( 60, [] { return mine().ground; } ) );
    const int32_t ground = mine().at.y;
    press( SPACE );
    CHECK( happens( 20, [&] { return mine().at.y > ground + 200; } ) );
    host::mouse( 0, 0, 1, false, false ), pictures( 3 );
    CHECK( mine().weapon == Rocket );
    press( ESCAPE );
    CHECK( screen() == Screen::Paused );
    press( ENTER );
    CHECK( screen() == Screen::Fight );
}

void test_gamepad() {
    to_title();
    enum { A = 1, X = 4, Y = 8, L1 = 256, R1 = 512, START = 1024 };
    const auto push = []( uint32_t b ) { host::pad( true, b, 0 ), pictures( 2 ), host::pad( true, 0, 0 ), pictures( 2 ); };
    push( 0 ), push( A );
    CHECK( screen() == Screen::Hero );
    push( A );
    CHECK( screen() == Screen::Field );
    push( A );
    CHECK( screen() == Screen::Level );
    push( A );
    CHECK( screen() == Screen::Fight );
    const Spot start = mine().at;
    host::pad( true, 0, 0, 32767 );
    CHECK( happens( 30, [&] { return gone( start, mine().at ) > 800; } ) );
    const uint16_t yaw = looks_yaw();
    host::pad( true, 0, 0, 0, 32767, 0 ), pictures( 10 ), host::pad( true, 0, 0 );
    CHECK( int16_t( looks_yaw() - yaw ) > 1500 );
    push( Y );
    CHECK( happens( 10, [] { return mine().weapon == Rattler; } ) );
    const int bullets = mine().ammo[Rattler], sticks = mine().dynamite;
    host::triggers( 0, 65535 ), pictures( 40 ), host::triggers( 0, 0 );
    CHECK( mine().ammo[Rattler] < bullets - 2 );
    push( L1 );
    CHECK( happens( 40, [&] { return mine().dynamite < sticks; } ) );
    CHECK( happens( 60, [] { return mine().ground; } ) );
    const int32_t ground = mine().at.y;
    push( A );
    CHECK( happens( 20, [&] { return mine().at.y > ground + 200; } ) );
    push( START );
    CHECK( screen() == Screen::Paused );
    push( A );
    CHECK( screen() == Screen::Fight );
    host::pad( false, 0, 0 );
}

void test_fingers() {
    to_title();
    tap( wide() / 2, 262 + 29 );
    CHECK( screen() == Screen::Hero );
    tap( 200, 108 + 70 * 4 + 30 );
    CHECK( screen() == Screen::Field );
    tap( 200, 108 + 60 * 5 + 25 );
    CHECK( screen() == Screen::Level );
    tap( wide() / 2, 232 + 29 );
    CHECK( screen() == Screen::Fight );
    const Spot start = mine().at;
    host::finger( 1, at_x( 120 ), at_x( high() - 120 ), true ), pictures( 2 );
    host::finger( 1, at_x( 120 ), at_x( high() - 180 ), true );
    CHECK( happens( 30, [&] { return gone( start, mine().at ) > 800; } ) );
    // The other thumb turns while the first one walks.
    const uint16_t yaw = looks_yaw();
    host::finger( 2, at_x( wide() * .7f ), at_x( 250 ), true ), pictures( 2 );
    host::finger( 2, at_x( wide() * .7f + 80 ), at_x( 250 ), true ), pictures( 2 );
    CHECK( int16_t( looks_yaw() - yaw ) > 1500 );
    host::finger( 1, 0, 0, false ), host::finger( 2, 0, 0, false ), pictures( 2 );
    tap( wide() / 2 - 40, high() - 36 );
    CHECK( happens( 10, [] { return mine().weapon == Rattler; } ) );
    const int bullets = mine().ammo[Rattler], sticks = mine().dynamite;
    host::finger( 3, at_x( wide() - 96 ), at_x( high() - 110 ), true ), pictures( 40 ), host::finger( 3, 0, 0, false ), pictures( 2 );
    CHECK( mine().ammo[Rattler] < bullets - 2 );
    tap( wide() - 74, high() - 230 );
    CHECK( happens( 40, [&] { return mine().dynamite < sticks; } ) );
    CHECK( happens( 60, [] { return mine().ground; } ) );
    const int32_t ground = mine().at.y;
    tap( wide() - 214, high() - 62 );
    CHECK( happens( 20, [&] { return mine().at.y > ground + 200; } ) );
    tap( wide() - 41, 41 );
    CHECK( screen() == Screen::Paused );
    tap( wide() / 2, 222 + 29 );
    CHECK( screen() == Screen::Fight );
}

void test_leaving() {
    quiet_fight();
    pictures( 20 );
    host::let_go();
    const uint32_t steps = fight().steps;
    pictures( 40 );
    CHECK( screen() == Screen::Paused && fight().steps == steps );
    press( ENTER );
    CHECK( happens( 20, [&] { return fight().steps > steps; } ) );
    CHECK( host::toggle_home() );
    pictures( 20 );
    CHECK( host::home_state() == 1 );
    const uint32_t left = fight().steps;
    pictures( 20 );
    CHECK( host::toggle_home() );
    pictures( 60 );
    CHECK( screen() == Screen::Paused && fight().steps == left );
}

// This test is the other player.
void test_together() {
    to_title();
    to_invite();
    Link other;
    other.open( field( OldTown ), 1, 0, Hangman, OldTown, &field );
    host::linked( 0 );
    int32_t most = 0;
    const auto play = [&]( int count ) {
        while ( count-- ) {
            picture();
            for ( const auto& p : posted ) other.receive( p.data(), p.size() );
            posted.clear();
            Hands hands;
            hands.ahead = 60, hands.yaw = other.fight().fighters[1].yaw;
            other.step( hands );
            uint8_t packet[MOST_PACKET];
            const size_t size = other.send( packet, sizeof( packet ) );
            if ( size ) host::packet( packet, size );
        }
    };
    play( 60 );
    CHECK( other.field() == kept().field && field_here() == kept().field );
    CHECK( screen() == Screen::Fight && together() && me() == 0 );
    CHECK( hero_of( 0 ) == kept().hero && hero_of( 1 ) == Hangman && other.other_hero() == kept().hero );
    CHECK( link_state() == Link::State::Fighting && other.state() == Link::State::Fighting );

    // The window goes away while a key is down: the fight goes on, and this player stands still.
    host::key( W, true ), play( 20 );
    host::let_go();
    play( 30 );
    CHECK( screen() == Screen::Paused );
    const uint32_t steps = fight().steps;
    const Spot here = mine().at;
    for ( int i = 0; i < 60; ++i ) play( 1 ), most = std::max( most, gone( here, mine().at ) );
    CHECK( fight().steps >= steps + 50 && most == 0 );
    CHECK( other.state() == Link::State::Fighting );
    press( ENTER ), play( 5 );
    CHECK( screen() == Screen::Fight );

    // Leaving the app ends it.
    CHECK( host::toggle_home() );
    pictures( 10 );
    CHECK( !host::wants_link() );
    CHECK( host::toggle_home() );
    pictures( 60 );
    CHECK( screen() == Screen::Title && !together() );

    // The other one invites, to a field that is not here yet. He hears from this player all the time.
    to_invite();
    Link second;
    second.open( field( GoldMill ), 0, 99, Anvil, GoldMill, &field );
    other = second;
    host::linked( 1 ), play( 20 );
    CHECK( screen() == Screen::Fight && me() == 1 && field_here() == Refinery && fight().steps == 0 );
    for ( int i = 0; i < 4000 && field_here() != GoldMill; ++i ) play( 1 );
    CHECK( field_here() == GoldMill && other.state() == Link::State::Fighting && other.fight().steps <= uint32_t( MOST_GUESSED + HAND_DELAY + 1 ) );
    play( 200 );
    CHECK( link_state() == Link::State::Fighting && fight().steps > 100 && hero_of( 0 ) == Anvil );
    // And when the other one goes, this player is told.
    host::linked( -1 ), pictures( 2 );
    CHECK( screen() == Screen::Alone );
    press( ENTER );
    CHECK( screen() == Screen::Title );
}

// A slow and sloppy thumb: it points where the other one was a quarter of a second ago, up to
// twelve degrees beside him, and never touches the fire button.
void test_thumbs() {
    quiet_fight();
    std::deque<Spot> past;
    float x = wide() * .65f, y = 250, beside = 0;
    uint32_t dice = 77, id = 5000;
    const float walk_x = 120, walk_y = high() - 120;
    int most = 60 * 600, turns = 0;
    host::finger( 4000, at_x( walk_x ), at_x( walk_y ), true ), host::finger( id, at_x( x ), at_x( y ), true ), pictures( 2 );
    while ( most-- && screen() == Screen::Fight ) {
        const Fighter& other = fight().fighters[1];
        past.push_back( other.at );
        if ( past.size() > 15 ) past.pop_front();
        if ( most % 40 == 0 ) dice = dice * 1664525 + 1013904223, beside = ( float( dice >> 16 ) / 65535 * 2 - 1 ) * 2184;
        const Spot eyes{ mine().at.x, mine().at.y + EYES, mine().at.z }, goal{ past.front().x, past.front().y + 1100, past.front().z };
        const bool sees = !other.out && !mine().out && first_solid( refinery(), eyes, goal ) == CLEAR;
        // Without anybody to see it looks around while it walks.
        const float turn = sees ? float( int16_t( angle_to( goal.x - eyes.x, goal.z - eyes.z ) + int( beside ) - looks_yaw() ) ) : ++turns % 400 < 120 ? 300.f : 0.f;
        const float tilt = sees ? std::atan2( float( goal.y - eyes.y ), std::hypot( float( goal.x - eyes.x ), float( goal.z - eyes.z ) ) ) * 10430 - float( looks_pitch() ) : -float( looks_pitch() ) * .1f;
        x += std::clamp( turn / 60, -9.f, 9.f ), y -= std::clamp( tilt / 60, -5.f, 5.f );
        if ( x < wide() * .48f || x > wide() * .78f || y < 130 || y > high() - 200 ) {
            host::finger( id, 0, 0, false ), picture();
            x = wide() * .63f, y = high() * .45f;
            host::finger( ++id, at_x( x ), at_x( y ), true ), picture();
        } else host::finger( id, at_x( x ), at_x( y ), true );
        host::finger( 4000, at_x( walk_x ), at_x( walk_y - 55 ), true );
        picture();
    }
    host::finger( id, 0, 0, false ), host::finger( 4000, 0, 0, false ), pictures( 2 );
    std::printf( "     A sloppy thumb against easy: %d-%d after %u seconds\n", fight().fighters[0].points, fight().fighters[1].points, fight().steps / 60 );
    CHECK( fight().winner == 0 );
    CHECK( screen() == Screen::Won );
    press( DOWN ), pictures( 90 ), press( DOWN ), press( ENTER );
    CHECK( screen() == Screen::Title );
}

// Nothing but keys: arrows to aim, Enter to shoot, with the eyes of a quarter of a second ago.
void test_only_keys() {
    to_title();
    to_level(), press( ENTER );
    CHECK( screen() == Screen::Fight );
    press( TWO ), pictures( 30 );
    const int full = mine().ammo[mine().weapon];
    host::key( ENTER, true ), pictures( 40 );
    CHECK( mine().ammo[mine().weapon] < full );
    // Down since the menu: that is no shot.
    host::key( ENTER, false ), press( ESCAPE );
    CHECK( screen() == Screen::Paused );
    host::key( ENTER, true ), pictures( 3 );
    CHECK( screen() == Screen::Fight );
    const int left = mine().ammo[mine().weapon];
    pictures( 60 );
    CHECK( mine().ammo[mine().weapon] == left );
    host::key( ENTER, false ), pictures( 2 );

    std::deque<Spot> past;
    int most = 60 * 600, around = 0;
    bool shoots = false;
    const auto hold = []( uint16_t key, bool down ) { host::key( key, down ); };
    hold( W, true );
    while ( most-- && screen() == Screen::Fight ) {
        past.push_back( fight().fighters[1].at );
        if ( past.size() > 15 ) past.pop_front();
        if ( most % 5 == 0 ) { // Fingers are not faster.
            const Spot eyes{ mine().at.x, mine().at.y + EYES, mine().at.z }, goal{ past.front().x, past.front().y + 1100, past.front().z };
            const bool sees = !fight().fighters[1].out && !mine().out && first_solid( refinery(), eyes, goal ) == CLEAR;
            const int turn = sees ? int16_t( angle_to( goal.x - eyes.x, goal.z - eyes.z ) - looks_yaw() ) : ++around % 80 < 24 ? 9000 : 0;
            const int tilt = sees ? int( std::atan2( float( goal.y - eyes.y ), std::hypot( float( goal.x - eyes.x ), float( goal.z - eyes.z ) ) ) * 10430 ) - looks_pitch() : -looks_pitch();
            hold( RIGHT, turn > 1500 ), hold( LEFT, turn < -1500 ), hold( UP, tilt > 1500 ), hold( DOWN, tilt < -1500 );
            shoots = sees && std::abs( turn ) < 2500;
            hold( ENTER, shoots );
        }
        picture();
    }
    for ( const uint16_t key : { W, RIGHT, LEFT, UP, DOWN, ENTER } ) hold( key, false );
    std::printf( "     Only keys against easy: %d-%d after %u seconds\n", fight().fighters[0].points, fight().fighters[1].points, fight().steps / 60 );
    CHECK( fight().winner == 0 && screen() == Screen::Won );
    // Who still shoots does not press a button.
    for ( int i = 0; i < 10; ++i ) press( ENTER );
    CHECK( screen() == Screen::Won && fight().winner == 0 );
    pictures( 60 ), press( DOWN ), press( ENTER );
    CHECK( screen() == Screen::Title );
}

void test_sound() {
    loudest = 0;
    quiet_fight();
    host::key( W, true ), host::mouse( 0, 0, 0, true, true );
    for ( int i = 0; i < 900; ++i ) {
        if ( i % 60 == 0 ) press( uint16_t( 30 + i / 60 % 4 ) );
        host::mouse( 9, 0, 0, i % 50 < 40, i % 100 < 5 );
        picture( true );
        if ( screen() != Screen::Fight ) break;
    }
    host::key( W, false ), host::mouse( 0, 0, 0, false, false );
    std::printf( "     The loudest moment: %d of 32767\n", loudest );
    CHECK( loudest > 8000 && loudest < 32000 );
    CHECK( host::toggle_home() );
    pictures( 20 );
    loudest = 0;
    pictures( 30, true );
    CHECK( loudest == 0 );
    CHECK( host::toggle_home() );
    pictures( 60 );
}

void test_choice() {
    // The computer is never the one that you are, and both change with the choice.
    std::set<int> others;
    for ( int hero = 0; hero < HEROES; ++hero ) {
        to_title();
        press( ENTER );
        CHECK( screen() == Screen::Hero );
        while ( kept().hero > hero ) press( UP );
        while ( kept().hero < hero ) press( DOWN );
        press( ENTER ), press( ENTER );
        CHECK( screen() == Screen::Level && kept().hero == hero );
        press( ENTER );
        CHECK( screen() == Screen::Fight && hero_of( 0 ) == hero && hero_of( 1 ) != hero && hero_of( 1 ) < HEROES );
        others.insert( hero_of( 1 ) );
    }
    CHECK( others.size() >= 2 );
    // A finger looks at somebody first, and takes him with a second tap.
    to_title();
    tap( wide() / 2, 262 + 29 );
    CHECK( screen() == Screen::Hero && kept().hero == Anvil );
    tap( 200, 108 + 70 * 2 + 30 );
    CHECK( screen() == Screen::Hero && kept().hero == Banshee );
    tap( 200, 108 + 70 * 2 + 30 );
    CHECK( screen() == Screen::Field );
    tap( 200, 108 + 60 * 5 + 25 );
    CHECK( screen() == Screen::Level );
    // One way back at a time.
    press( ESCAPE );
    CHECK( screen() == Screen::Field );
    press( ESCAPE );
    CHECK( screen() == Screen::Hero );
    press( ESCAPE );
    CHECK( screen() == Screen::Title );
}

// Room for a picture, and what a page does with it. False when nobody asks.
bool give_field( int number, uint16_t colour, bool good = true ) {
    const int question = wanted_field();
    if ( question < 0 || ( question & 15 ) != number ) return false;
    Canvas same; // It knows how high the picture is, and for which layout.
    same.more( field( number ) );
    CHECK( !take_sky( 512, 128 ) );
    uint16_t* const yard = take_yard( same.high(), same.layout() + ( good ? 0 : 1 ) );
    CHECK( !yard == !good );
    if ( !good ) return true;
    std::fill( yard, yard + size_t( Canvas::WIDE ) * size_t( same.high() - SHADES ), colour );
    CHECK( !take_yard( same.high(), same.layout() ) && !take_sky( 1, 1 ) );
    uint16_t* const above = take_sky( 512, 128 );
    CHECK( above && wanted_field() == question );
    std::fill( above, above + 512 * 128, colour );
    return true;
}
bool shows_only( uint16_t colour ) { return std::count( host::pixels(), host::pixels() + width * height, colour ) > width * height / 3; }

void to_field( int number ) {
    to_title(), press( ENTER ), press( ENTER );
    CHECK( screen() == Screen::Field );
    while ( kept().field > number ) press( UP );
    while ( kept().field < number ) press( DOWN );
}

void test_fields() {
    // Without pictures the game paints the field, while the menu goes on.
    to_field( GoldMill );
    CHECK( field_here() == Refinery && wanted_field() < 0 );
    const uint32_t steps = fight().steps;
    pictures( 5 );
    CHECK( fight().steps > steps && field_here() == Refinery );
    CHECK( happens( 4000, [] { return field_here() == GoldMill; } ) );
    press( ENTER ), press( ENTER );
    CHECK( screen() == Screen::Fight && kept().field == GoldMill && mine().at.y == 0 );
    pictures( 60 );

    // With pictures. Who changes his mind gets another question, and the old room is gone.
    expect_fields( true );
    to_field( DeadHotel );
    const int first = wanted_field();
    CHECK( ( first & 15 ) == DeadHotel && give_field( DeadHotel, 0x07e0 ) );
    press( DOWN );
    CHECK( ( wanted_field() & 15 ) == OldTown && wanted_field() != first );
    CHECK( give_field( OldTown, 0x07ff ) );
    press( ENTER ), press( ENTER ); // In a hurry: it begins when the field is there.
    CHECK( screen() == Screen::Level && field_here() == GoldMill );
    pictures( 30 );
    CHECK( screen() == Screen::Level );
    gives_field( true );
    CHECK( until( Screen::Fight, 60 ) && field_here() == OldTown && wanted_field() < 0 );
    pictures( 5 );
    CHECK( shows_only( 0x07ff ) );
    // A picture of something else: the game paints it. The same when none comes.
    to_field( GoldMill );
    CHECK( give_field( GoldMill, 0, false ) );
    CHECK( happens( 4000, [] { return field_here() == GoldMill; } ) );
    press( UP );
    CHECK( kept().field == Refinery && ( wanted_field() & 15 ) == Refinery );
    pictures( 200 );
    CHECK( field_here() == GoldMill );
    CHECK( happens( 4000, [] { return field_here() == Refinery; } ) );
    // A page that began, and could not finish it.
    press( DOWN );
    CHECK( give_field( GoldMill, 0 ) );
    gives_field( false );
    CHECK( happens( 4000, [] { return field_here() == GoldMill; } ) );
    to_field( Refinery );
    expect_fields( false );
    CHECK( happens( 4000, [] { return field_here() == Refinery; } ) );
    to_title();
}

// What each of the four says, and nobody else.
void test_voices() {
    static constexpr std::pair<Cue, Cue> OWN[HEROES]{ { Cue::Wrecker0, Cue::Wrecker9 }, { Cue::Hangman0, Cue::Hangman6 }, { Cue::Banshee0, Cue::Banshee9 }, { Cue::Anvil0, Cue::Anvil9 } };
    for ( int one = 0; one < HEROES; ++one )
        for ( int two = 0; two < HEROES; ++two ) {
            Sound sound;
            CHECK( sound.open( reinterpret_cast<const uint8_t*>( SOUND_BANK ), SOUND_BANK_BYTES, 8000 ) );
            sound.cast( one, two ), sound.start( uint32_t( one * 4 + two ), 0 );
            Fight fight;
            fight.start( refinery(), 1 );
            int16_t pcm[400];
            std::set<Cue> said[2];
            const auto hear = [&]( const Event& e, int who ) {
                sound.step( fight, &e, 1, 0 );
                const Cue line = sound.talks();
                if ( line != Cue::CUES ) {
                    CHECK( line >= OWN[who ? two : one].first && line <= OWN[who ? two : one].second );
                    said[who].insert( line );
                }
                for ( int i = 0; i < 260; ++i ) sound.step( fight, nullptr, 0, 0 ), sound.render( pcm, 200 ); // More than six seconds.
                CHECK( sound.talks() == Cue::CUES );
            };
            Event e;
            e.what = What::Started, hear( e, 0 );
            CHECK( said[0].size() == 1 );
            for ( int i = 0; i < 40; ++i ) e.what = What::Out, e.who = uint8_t( i & 1 ), e.kind = uint8_t( 1 - e.who ), hear( e, 1 - e.who );
            for ( int who = 0; who < 2; ++who ) {
                e.what = What::Won, e.who = uint8_t( who ), hear( e, who );
                CHECK( said[who].size() >= 4 );
            }
            sound.present( two );
            CHECK( sound.talks() >= OWN[two].first && sound.talks() <= OWN[two].second );
        }
}

void test_size() {
    open();
    std::set<uint16_t> colours( host::pixels(), host::pixels() + width * height );
    CHECK( colours.size() > 200 );
    to_level(), press( ENTER );
    CHECK( screen() == Screen::Fight );
    pictures( 40 );
    colours = { host::pixels(), host::pixels() + width * height };
    CHECK( colours.size() > 200 );
    // The buttons of the menu are on the screen and work.
    host::let_go(), pictures( 2 );
    CHECK( screen() == Screen::Paused );
    const float top = height > width ? high() * .46f : 262;
    tap( wide() / 2, top - 40 + 29 );
    CHECK( screen() == Screen::Fight );
}

} // namespace

int main( int count, char** given ) {
    host::set_post( []( const uint8_t* data, size_t size ) { posted.emplace_back( data, data + size ); } );
    if ( count == 3 ) {
        width = std::atoi( given[1] ), height = std::atoi( given[2] );
        if ( width < 320 ) {
            CHECK( host::start( width, height ) );
            pictures( 400 );
            CHECK( screen() == Screen::WrongSize );
            pass( "before: the screen size" );
            return 0;
        }
        test_size();
        pass( ( "P4: works on " + std::to_string( width ) + " by " + std::to_string( height ) ).c_str() );
        return 0;
    }
    if ( count == 2 && !std::strcmp( given[1], "prepared" ) ) {
        // A browser paints the yard before the app opens.
        int parts = 0;
        while ( prepare() < 100 ) ++parts;
        CHECK( parts > 100 && !take_yard( 1693, 0 ) );
        open();
        to_level(), press( ENTER );
        CHECK( screen() == Screen::Fight );
        pictures( 60 );
        pass( "before: a yard that was painted earlier" );
        return 0;
    }
    // Whole fights take the longest: each in a program of its own, on a small screen.
    if ( count == 2 && !std::strcmp( given[1], "thumbs" ) ) {
        width = 480, height = 270;
        open(), test_thumbs();
        pass( "P7: a thumb that only points roughly wins from easy" );
        return 0;
    }
    if ( count == 2 && !std::strcmp( given[1], "keys" ) ) {
        width = 480, height = 270;
        open(), quiet_fight(), test_only_keys();
        pass( "P8: only keys can shoot, and win from easy" );
        return 0;
    }
    if ( count == 2 ) {
        const bool broken = !std::strcmp( given[1], "broken" );
        uint8_t file[SAVE_BYTES]{ 'K', 'H', 1, 1 | DryDock << 4, 7, 2 | Anvil << 4, 5, 0, 0, 1, 9, 0 };
        uint8_t sum = 7;
        for ( size_t i = 0; i + 1 < SAVE_BYTES; ++i ) sum = uint8_t( sum * 31 + file[i] );
        file[SAVE_BYTES - 1] = uint8_t( sum + broken );
        CHECK( host::set_file( file, sizeof( file ) ) );
        open();
        if ( broken ) CHECK( kept().speed == 5 && kept().won[0] == 0 && kept().skill == 1 && kept().hero == Wrecker && kept().field == Refinery );
        else CHECK( kept().speed == 7 && kept().won[0] == 5 && kept().won[1] == 256 && kept().skill == 2 && kept().sound == 1 && kept().hero == Anvil && kept().field == DryDock );
        pass( broken ? "before: a damaged file" : "before: what was kept" );
        return 0;
    }
    open();
    test_keys_and_mouse(), test_gamepad(), test_fingers();
    pass( "P1: mouse and keys, a gamepad and fingers each do everything" );
    test_choice();
    pass( "H2: everybody can be chosen, and the computer is somebody else" );
    test_fields();
    pass( "P15: a field is chosen and kept, comes while the menu goes on, and is painted here when no picture comes" );
    test_voices();
    pass( "H4: each hero says his own lines, and never those of another one" );
    test_leaving(), test_together();
    pass( "P2: alone it waits, together it goes on, and leaving is told" );
    test_sound();
    pass( "P6: never too loud, and silent after leaving" );
}
