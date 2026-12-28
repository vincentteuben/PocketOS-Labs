//
//  #   # #   #  ###  #   #  ###     ###  ####
//   # #  #   # #   # ##  # #   #       # #   #
//    #   #   # ##### # # # #####     ##  #   #
//    #   #   # #   # #  ## #   #       # #   #
//    #    ###  #   # #   # #   #    ###  ####
//
//  PocketOS Labs - YUANA 3D - the app: menus, presses, the record
//

// Includes
#include "yuana3d.h"
#include "../yuana/game.h"
#include "../yuana/sound.h"
#include "apps/app_support.h"
#include "view.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace yuana3d {
namespace {

// USB HID numbers of the keys.
enum Key : uint16_t {
    KeyA = 4, KeyD = 7, KeyE = 8, KeyF = 9, KeyM = 16, KeyP = 19, KeyQ = 20, KeyR = 21, KeyS = 22, KeyW = 26, KeyEnter = 40, KeyEscape = 41, KeySpace = 44,
    KeyRight = 79, KeyLeft = 80, KeyDown = 81, KeyUp = 82
};

constexpr int MAX_FINGERS = 8;
constexpr int MOST_STEPS = 4; // In one picture; a slow moment makes the game slow, not wild.
constexpr float STICK = 62; // Units from the middle to the edge.
constexpr float LOOK = 0.0055f, LOOK_FAST = 0.045f; // The camera: radians for each unit of a drag, and for each step of a key.
constexpr int SWIPE = 30; // Units; a shorter way is a tap.
constexpr uint16_t WHITE = 0xffff, YELLOW = rgb( 0xffe27a ), DARK = rgb( 0x123440 );

const Touch* touch = nullptr;
Keyboard* keyboard = nullptr;
const Gamepad* gamepad = nullptr;

View view;
Game play;
Walk stroll;
yuana::Sound sound; // The steel band of the first game.

Screen now = Screen::Title;
Record best;
bool failed_to_save = false, new_metres = false, new_mangoes = false;
int screen_w = 0, screen_h = 0;
uint32_t last_ms = 0, behind = 0;
uint32_t since = 0; // Steps on this screen.
bool streaming = false, active = false, used_finger = false;
int shown_place = 0, place_steps = 0;
bool roams = false; // A free level, not the run.
int level_now = 0, chosen = 0; // The last choice is the run.
int all_mangoes = 0, opened = 0;
bool better = false;

float unit() { return float( std::min( screen_w, screen_h ) ) / 540; }
int px( float units ) { return int( std::lround( units * unit() ) ); }
float wide() { return float( screen_w ) / unit(); }
float high() { return float( screen_h ) / unit(); }


// -- The record: 'Y', '3', version, three numbers, three bytes for each level, sum.

uint8_t sum_of( const uint8_t* bytes, size_t count ) {
    uint8_t sum = 0;
    for ( size_t i = 0; i < count; ++i ) sum = uint8_t( sum * 31 + bytes[i] );
    return sum;
}

Record read_record( PocketOSAppContext& c ) {
    uint8_t bytes[SAVE_BYTES + 1]{};
    size_t size = 0;
    if ( !c.read_file( SAVE_FILE, bytes, sizeof( bytes ), size ) ) return {};
    const int version = size == OLD_SAVE_BYTES[0] ? 1 : size == OLD_SAVE_BYTES[1] ? 2 : 3;
    if ( version == 3 && size != SAVE_BYTES ) return {};
    if ( bytes[0] != 'Y' || bytes[1] != '3' || bytes[2] != version || sum_of( bytes, size - 1 ) != bytes[size - 1] ) return {};
    const auto number = [&]( int at ) { return uint32_t( bytes[at] ) | uint32_t( bytes[at + 1] ) << 8 | uint32_t( bytes[at + 2] ) << 16 | uint32_t( bytes[at + 3] ) << 24; };
    Record record;
    record.metres = number( 3 ), record.mangoes = number( 7 ), record.runs = number( 11 );
    for ( size_t i = 0; 16 + 3 * ( i + 1 ) <= size; ++i ) record.levels[i] = { bytes[15 + 3 * i], uint16_t( bytes[16 + 3 * i] | bytes[17 + 3 * i] << 8 ) };
    return record;
}

// Most mangoes and least time each count on their own.
bool keep_best( Record::Best& mine, const Record::Best& other ) {
    if ( !other.seconds ) return false;
    const bool more = !mine.seconds || other.mangoes > mine.mangoes || other.seconds < mine.seconds;
    mine.mangoes = std::max( mine.mangoes, other.mangoes );
    mine.seconds = mine.seconds ? std::min( mine.seconds, other.seconds ) : other.seconds;
    return more;
}

void write_record( PocketOSAppContext& c ) {
    // Another window may have saved a better run since the start.
    const Record kept = read_record( c );
    best.metres = std::max( best.metres, kept.metres );
    best.mangoes = std::max( best.mangoes, kept.mangoes );
    best.runs = std::max( best.runs, kept.runs );
    for ( int i = 0; i < GAMES; ++i ) keep_best( best.levels[i], kept.levels[i] );
    uint8_t bytes[SAVE_BYTES]{ 'Y', '3', 3 };
    int at = 3;
    for ( const uint32_t number : { best.metres, best.mangoes, best.runs } )
        for ( int shift = 0; shift < 32; shift += 8 ) bytes[at++] = uint8_t( number >> shift );
    for ( const Record::Best& level : best.levels ) bytes[at++] = level.mangoes, bytes[at++] = uint8_t( level.seconds ), bytes[at++] = uint8_t( level.seconds >> 8 );
    bytes[SAVE_BYTES - 1] = sum_of( bytes, SAVE_BYTES - 1 );
    failed_to_save = !c.write_file( SAVE_FILE, bytes, sizeof( bytes ) );
}


// -- Screens.

void show( Screen next ) {
    now = next;
    since = 0;
    sound.pause( now == Screen::Paused || now == Screen::WrongSize );
}

// Behind the title she runs over an empty beach.
void open_title() {
    roams = false;
    play.start( 0 );
    sound.tune( 6 );
    show( Screen::Title );
}

void open_choice() {
    if ( roams ) open_title(); // For the beach behind the choices.
    show( Screen::Choose );
}

void begin_level( int number ) {
    level_now = chosen = number;
    roams = true;
    stroll.load( LEVELS[number] );
    all_mangoes = int( std::count_if( stroll.items.begin(), stroll.items.end(), []( const Item& i ) { return i.kind == 'm'; } ) );
    opened = 0;
    view.open_level( stroll );
    static constexpr int TUNES[LEVEL_COUNT]{ 0, 1, 3 };
    sound.tune( TUNES[number] );
    show( Screen::Walk );
}

void begin() {
    roams = false;
    chosen = LEVEL_COUNT;
    play.start( best.runs + 1 );
    ++best.runs;
    new_metres = new_mangoes = false;
    shown_place = -1, place_steps = 0; // No name of a place until the first step.
    show( Screen::Play );
}


// -- Hands.

struct Box { float x, y, w, h; };

struct Hands {
    Press press;
    float stick_x = 0, stick_y = 0; // To the right and forward, up to 1.
    bool jump = false; // In a free level.
    float drag_x = 0, drag_y = 0; // The camera: a drag in units,
    float look_x = 0, look_y = 0; // and a key or a stick that is held, up to 1.
    bool go = false, back = false, mute = false, tap = false;
    int x = 0, y = 0;
};

// One finger on the screen, and the swipe it is making.
struct Finger {
    uint32_t id = 0;
    bool there = false, seen = false, idle = false, fired = false;
    float x = 0, y = 0; // Where the swipe begins.
    int last_x = 0, last_y = 0, side = 0, up = 0; // The swipe that already counted goes on this way.
    int still = 0, age = 0;
    bool stick = false, look = false, taps = false; // In a free level: walks, turns the camera, and may still be a tap.
    float from_x = 0, from_y = 0;
};
Finger fingers[MAX_FINGERS];
uint32_t old_pad = 0;
bool steered = false; // The player knows how to turn the camera.
int keys_walk = 0; // Pictures since the keys walked: until then a mouse only turns the camera.
bool hands_new = true; // What is down already when the app opens does not count.

int read_fingers( PocketOSAppContext& c, Touch::Contact* contacts ) {
    if ( touch ) return int( touch->get( contacts, MAX_FINGERS ) );
    if ( !c.service_bool( "INPUT", "touching" ) ) return 0;
    contacts[0] = { 1, c.service_int( "INPUT", "x" ), c.service_int( "INPUT", "y" ) };
    return 1;
}

Box jump_box() { return { wide() - 128, high() - 150, 104, 104 }; }

bool on_pause_button( int x, int y ) { return x > screen_w - px( 84 ) && y < px( 84 ); }

void move_finger( Finger& f, int x, int y, Press& press ) {
    f.still = std::abs( x - f.last_x ) + std::abs( y - f.last_y ) > px( 3 ) ? 0 : f.still + 1;
    f.last_x = x, f.last_y = y;
    ++f.age;
    if ( f.idle ) return;

    // The same swipe going on is still one swipe; after a rest it is a new one.
    if ( f.still > 5 ) f.side = f.up = 0, f.x = float( x ), f.y = float( y );
    if ( f.side && ( float( x ) - f.x ) * float( f.side ) > 0 ) f.x = float( x ), f.y = float( y );
    if ( f.up && ( f.y - float( y ) ) * float( f.up ) > 0 ) f.x = float( x ), f.y = float( y );

    const float dx = float( x ) - f.x, dy = f.y - float( y ), far = float( px( SWIPE ) );
    if ( std::fabs( dx ) < far && std::fabs( dy ) < far ) return;
    f.side = f.up = 0;
    if ( std::fabs( dx ) > std::fabs( dy ) ) f.side = dx > 0 ? 1 : -1;
    else f.up = dy > 0 ? 1 : -1;
    press.left = press.left || f.side < 0;
    press.right = press.right || f.side > 0;
    press.jump = press.jump || f.up > 0;
    press.duck = press.duck || f.up < 0;
    f.fired = true;
    f.x = float( x ), f.y = float( y );
}

Hands read_hands( PocketOSAppContext& c ) {
    Hands hands;
    Press& press = hands.press;

    Keyboard::Event event;
    for ( int i = 0; keyboard && i < 64 && keyboard->read( event ); ++i ) {
        if ( !event.pressed ) continue;
        used_finger = false;
        switch ( event.key ) {
        case KeyLeft: case KeyA: press.left = true; break;
        case KeyRight: case KeyD: press.right = true; break;
        case KeyUp: case KeyW: press.jump = true; break;
        case KeySpace: press.jump = hands.go = hands.jump = true; break;
        case KeyDown: case KeyS: press.duck = true; break;
        case KeyEnter: hands.go = true; break;
        case KeyEscape: case KeyP: hands.back = true; break;
        case KeyM: hands.mute = true; break;
        default: break;
        }
    }

    if ( keyboard ) {
        const auto held = [&]( Key one, Key two ) { return keyboard->is_down( one ) || keyboard->is_down( two ) ? 1.0f : 0.0f; };
        hands.stick_x = held( KeyRight, KeyD ) - held( KeyLeft, KeyA );
        hands.stick_y = held( KeyUp, KeyW ) - held( KeyDown, KeyS );
        hands.look_x = held( KeyE, KeyE ) - held( KeyQ, KeyQ );
        hands.look_y = held( KeyR, KeyR ) - held( KeyF, KeyF );
        keys_walk = now == Screen::Walk && ( hands.stick_x != 0 || hands.stick_y != 0 ) ? 600 : std::max( 0, keys_walk - 1 );
    }

    Gamepad::State pad{};
    if ( gamepad && gamepad->get( pad ) ) {
        uint32_t held = pad.buttons;
        if ( std::abs( pad.left_x ) + std::abs( pad.left_y ) > 6000 ) hands.stick_x = float( pad.left_x ) / 32767, hands.stick_y = float( pad.left_y ) / 32767;
        if ( std::abs( pad.right_x ) + std::abs( pad.right_y ) > 6000 ) hands.look_x = float( pad.right_x ) / 32767, hands.look_y = -float( pad.right_y ) / 32767;
        if ( held & Gamepad::Left ) hands.stick_x = -1;
        if ( held & Gamepad::Right ) hands.stick_x = 1;
        if ( held & Gamepad::Down ) hands.stick_y = -1;
        if ( held & Gamepad::Up ) hands.stick_y = 1;
        if ( pad.left_x < -16000 ) held |= Gamepad::Left;
        if ( pad.left_x > 16000 ) held |= Gamepad::Right;
        if ( pad.left_y < -20000 ) held |= Gamepad::Down;
        if ( pad.left_y > 20000 ) held |= Gamepad::Up;
        const uint32_t fresh = held & ~old_pad;
        old_pad = held;
        press.left = press.left || ( fresh & Gamepad::Left );
        press.right = press.right || ( fresh & Gamepad::Right );
        press.jump = press.jump || ( fresh & ( Gamepad::A | Gamepad::Up ) );
        press.duck = press.duck || ( fresh & ( Gamepad::B | Gamepad::X | Gamepad::Down ) );
        hands.go = hands.go || ( fresh & Gamepad::A );
        hands.jump = hands.jump || ( fresh & ( Gamepad::A | Gamepad::B ) );
        hands.back = hands.back || ( fresh & Gamepad::Start );
    } else old_pad = 0;

    Touch::Contact contacts[MAX_FINGERS]{};
    const int count = std::clamp( read_fingers( c, contacts ), 0, MAX_FINGERS );
    for ( Finger& f : fingers ) f.seen = false;
    for ( int i = 0; i < count; ++i ) {
        const auto& contact = contacts[i];
        Finger* f = std::find_if( std::begin( fingers ), std::end( fingers ), [&]( const Finger& one ) { return one.there && one.id == contact.id; } );
        if ( f != std::end( fingers ) ) {
            f->seen = true;
            if ( f->stick ) {
                f->last_x = contact.x, f->last_y = contact.y;
                continue;
            }
            if ( f->look ) {
                if ( std::hypot( float( contact.x ) - f->from_x, float( contact.y ) - f->from_y ) > float( px( 12 ) ) ) f->taps = false;
                ++f->age;
                if ( !f->taps ) {
                    hands.drag_x += float( contact.x - f->last_x ) / unit(), hands.drag_y += float( contact.y - f->last_y ) / unit();
                    f->last_x = contact.x, f->last_y = contact.y;
                }
                continue;
            }
            move_finger( *f, contact.x, contact.y, press );
            continue;
        }
        f = std::find_if( std::begin( fingers ), std::end( fingers ), []( const Finger& one ) { return !one.there; } );
        if ( f == std::end( fingers ) ) continue;
        *f = Finger();
        f->id = contact.id;
        f->there = f->seen = true;
        f->x = float( contact.x ), f->y = float( contact.y );
        f->last_x = contact.x, f->last_y = contact.y;
        // A finger from before, on a button or in a menu does not steer.
        f->idle = hands_new || now != Screen::Play || on_pause_button( contact.x, contact.y );
        if ( hands_new ) continue;
        if ( now == Screen::Walk && !on_pause_button( contact.x, contact.y ) ) {
            // The left side is the stick, wherever the thumb lands. The right side turns the camera; its button and a tap jump.
            const bool taken = std::any_of( std::begin( fingers ), std::end( fingers ), []( const Finger& one ) { return one.there && one.stick; } );
            f->stick = !taken && !keys_walk && contact.x < screen_w / 2;
            f->from_x = f->x, f->from_y = f->y;
            const Box jump = jump_box();
            const bool on_jump = !keys_walk && std::hypot( f->x / unit() - jump.x - 52, f->y / unit() - jump.y - 52 ) < 66;
            f->look = !f->stick;
            f->taps = f->look && !on_jump;
            hands.jump = hands.jump || ( f->look && on_jump );
        }
        hands.tap = true;
        used_finger = !keys_walk || now != Screen::Walk; // A mouse needs no buttons on the screen.
        hands.x = contact.x, hands.y = contact.y;
    }
    for ( Finger& f : fingers ) {
        if ( !f.there || f.seen ) continue;
        if ( !f.idle && !f.fired && f.age < 24 ) press.jump = true; // A tap.
        if ( f.look && f.taps && f.age < 24 ) hands.jump = true;
        f.there = false;
    }
    for ( Finger& f : fingers ) {
        if ( !f.there || !f.stick ) continue;
        float dx = float( f.last_x ) - f.from_x, dy = f.from_y - float( f.last_y );
        const float reach = std::max( 1.0f, STICK * unit() ), far = std::hypot( dx, dy );
        // The middle comes along with a thumb that goes too far, so that turning back works at once.
        if ( far > reach ) f.from_x += dx * ( 1 - reach / far ), f.from_y -= dy * ( 1 - reach / far ), dx *= reach / far, dy *= reach / far;
        hands.stick_x = dx / reach, hands.stick_y = dy / reach;
    }
    hands_new = false;
    return hands;
}

void forget_hands() {
    Keyboard::Event event;
    for ( int i = 0; keyboard && i < 64 && keyboard->read( event ); ++i ) {}
    for ( Finger& f : fingers ) f.there = false;
    hands_new = true;
    old_pad = ~0u; // Buttons that are down already do not count.
}


// -- Words over the picture.

constexpr PocketOSTextSize FONT = PocketOSTextSize::Normal;

// align: 0 begins at x, 1 has x in the middle, 2 ends at x.
void words( PocketOSAppContext& c, float x, float y, float size, const char* text, uint16_t colour, int align = 0, bool edge = true ) {
    int h = std::max( 10, px( size ) ), w = c.text_width_at_height( text, FONT, h );
    const int room = screen_w - px( 24 );
    if ( w > room ) h = std::max( 8, h * room / w ), w = c.text_width_at_height( text, FONT, h );
    const int left = px( x ) - ( align == 0 ? 0 : align == 1 ? w / 2 : w ), top = px( y );
    if ( edge ) c.text_at_height( left + std::max( 1, h / 14 ), top + std::max( 1, h / 12 ), FONT, h, DARK, text );
    c.text_at_height( left, top, FONT, h, colour, text );
}

bool inside( const Box& box, const Hands& hands ) {
    return hands.tap && hands.x >= px( box.x ) && hands.x < px( box.x + box.w ) && hands.y >= px( box.y ) && hands.y < px( box.y + box.h );
}

void panel( PocketOSAppContext& c, const Box& box, uint16_t colour, float round = 18 ) {
    c.ui_round_rect( px( box.x ), px( box.y ), px( box.w ), px( box.h ), px( round ), colour );
}

void button( PocketOSAppContext& c, const Box& box, const char* text, bool main ) {
    panel( c, { box.x, box.y + 4, box.w, box.h }, rgb( 0x0f2a35 ), 16 );
    panel( c, box, main ? rgb( 0xffcf4a ) : rgb( 0x3f7f92 ), 16 );
    words( c, box.x + box.w / 2, box.y + box.h / 2 - 13, 26, text, main ? rgb( 0x3a2408 ) : WHITE, 1, false );
}

Box sound_box() { return { wide() - 66, 14, 52, 52 }; }

void sound_button( PocketOSAppContext& c ) {
    const Box box = sound_box();
    panel( c, box, rgb( 0x1d4a5a ), 14 );
    c.fill_rect( px( box.x + 11 ), px( box.y + 20 ), px( 8 ), px( 12 ), 0, WHITE );
    c.fill_triangle( px( box.x + 15 ), px( box.y + 26 ), px( box.x + 28 ), px( box.y + 12 ), px( box.x + 28 ), px( box.y + 40 ), WHITE );
    if ( sound.muted() ) {
        for ( int i = 0; i < std::max( 2, px( 3 ) ); ++i ) {
            c.ui_line( px( box.x + 33 ) + i, px( box.y + 19 ), px( box.x + 43 ) + i, px( box.y + 33 ), WHITE );
            c.ui_line( px( box.x + 43 ) + i, px( box.y + 19 ), px( box.x + 33 ) + i, px( box.y + 33 ), WHITE );
        }
    } else {
        c.fill_rect( px( box.x + 33 ), px( box.y + 20 ), px( 3 ), px( 12 ), 1, WHITE );
        c.fill_rect( px( box.x + 40 ), px( box.y + 15 ), px( 3 ), px( 22 ), 1, WHITE );
    }
}

Box panel_box() {
    const float w = std::min( 500.0f, wide() - 32 );
    return { ( wide() - w ) / 2, ( high() - 340 ) / 2, w, 340 };
}

// Two buttons at the bottom of a panel. The first is the one for Enter.
Box choice( int i ) {
    const Box box = panel_box();
    const float w = ( box.w - 60 ) / 2;
    return { box.x + 20 + float( 1 - i ) * ( w + 20 ), box.y + box.h - 78, w, 56 };
}

void heart( PocketOSAppContext& c, float x, float y, uint16_t colour, float s ) {
    c.ui_fill_circle( px( x - 6 * s ), px( y - 4 * s ), px( 7.5f * s ), colour );
    c.ui_fill_circle( px( x + 6 * s ), px( y - 4 * s ), px( 7.5f * s ), colour );
    c.fill_triangle( px( x - 13 * s ), px( y - 1 * s ), px( x + 13 * s ), px( y - 1 * s ), px( x ), px( y + 14 * s ), colour );
}

Box choice_box( int i ) {
    // Two by two when lying down, under each other when standing up.
    const bool upright = high() > wide();
    const float w = upright ? std::min( 470.0f, wide() - 40 ) : std::min( 400.0f, ( wide() - 60 ) / 2 ), h = 104;
    const float left = upright ? ( wide() - w ) / 2 : wide() / 2 - w - 10 + float( i % 2 ) * ( w + 20 );
    const float top = upright ? std::max( 150.0f, high() / 2 - 260 ) + float( i ) * ( h + 20 ) : std::max( 130.0f, high() / 2 - 120 ) + float( i / 2 ) * ( h + 22 );
    return { left, top, w, h };
}

void draw_choice( PocketOSAppContext& c ) {
    char text[64];
    words( c, wide() / 2, high() > wide() ? 70 : 46, 52, "Kies een spel", rgb( 0xffcf4a ), 1 );
    static constexpr uint32_t COLOURS_NL[GAMES]{ 0x1f8fc0, 0xc9772e, 0x5a4a94, 0x3f7f52 };
    for ( int i = 0; i < GAMES; ++i ) {
        const Box box = choice_box( i );
        if ( i == chosen ) panel( c, { box.x - 5, box.y - 5, box.w + 10, box.h + 10 }, rgb( 0xffcf4a ), 22 );
        panel( c, box, rgb( COLOURS_NL[i] ), 18 );
        std::snprintf( text, sizeof( text ), "%d. %s", i + 1, i < LEVEL_COUNT ? LEVELS[i].name : "De renbaan" );
        words( c, box.x + 20, box.y + 18, 32, text, WHITE );
        if ( i == LEVEL_COUNT ) {
            const Record::Best& run = best.levels[i];
            if ( run.seconds ) std::snprintf( text, sizeof( text ), "Gehaald: %d:%02d, record %u m", run.seconds / 60, run.seconds % 60, unsigned( best.metres ) );
            else if ( best.metres ) std::snprintf( text, sizeof( text ), "Al %u van %d meter", unsigned( std::min<uint32_t>( best.metres, FINISH / 1000 ) ), FINISH / 1000 );
            else std::snprintf( text, sizeof( text ), "Ren naar de vuurtoren" );
        } else if ( best.levels[i].seconds ) std::snprintf( text, sizeof( text ), "Gehaald: %d mango's, %d:%02d", best.levels[i].mangoes, best.levels[i].seconds / 60, best.levels[i].seconds % 60 );
        else std::snprintf( text, sizeof( text ), "Nog niet gehaald" );
        words( c, box.x + 20, box.y + 62, 23, text, best.levels[i].seconds ? YELLOW : WHITE );
    }
    sound_button( c );
}

// What helps at this place.
const char* walk_hint() {
    if ( opened ) return "De vuurtoren is open!";
    if ( since < 260 ) return LEVELS[level_now].hint;
    if ( level_now == 0 && since < 620 && !steered ) return used_finger ? "Veeg rechts om rond te kijken" : "Sleep met de muis om rond te kijken";
    if ( stroll.liana >= 0 ) return used_finger ? "Duw mee met de zwaai, tik rechts: loslaten" : "Duw mee met de zwaai, spatie: loslaten";
    if ( stroll.slide >= 0 || best.levels[level_now].seconds ) return nullptr;
    for ( const Item& item : stroll.items ) {
        const int far = std::abs( item.at.x - stroll.at.x ) + std::abs( item.at.z - stroll.at.z );
        if ( item.kind == 'L' && far < 5500 ) return "Spring naar de bloem aan de liaan";
        if ( item.kind == 'k' && far < 6000 ) return "Een krab! Spring erop";
        if ( item.kind == 'F' && far < 5000 && !stroll.open() ) return "Nog dicht: zoek meer mango's";
    }
    return nullptr;
}

// An arrow at the edge of the picture when the open lighthouse is not in it.
void draw_pointer( PocketOSAppContext& c ) {
    if ( !stroll.open() ) return;
    for ( const Item& item : stroll.items ) {
        if ( item.kind != 'F' ) continue;
        const float way = std::remainder( std::atan2( float( item.at.x - stroll.at.x ), float( item.at.z - stroll.at.z ) ) - view.turned(), 6.2831853f );
        if ( std::fabs( way ) < 0.45f ) return;
        const float side = way > 0 ? 1.0f : -1.0f, x = way > 0 ? wide() - 34 : 34, y = high() * 0.45f, beat = 5 * std::sin( float( since ) * 0.12f );
        c.fill_triangle( px( x + side * ( 20 + beat ) ), px( y ), px( x + side * ( beat - 18 ) ), px( y - 28 ), px( x + side * ( beat - 18 ) ), px( y + 28 ), DARK );
        c.fill_triangle( px( x + side * ( 14 + beat ) ), px( y ), px( x + side * ( beat - 14 ) ), px( y - 20 ), px( x + side * ( beat - 14 ) ), px( y + 20 ), YELLOW );
    }
}

void ring( PocketOSAppContext& c, float x, float y, float r ) {
    const auto at = [&]( int i, float far, bool up ) {
        const float angle = float( i % 28 ) / 28 * 6.2831853f;
        return up ? px( y + std::sin( angle ) * far ) : px( x + std::cos( angle ) * far );
    };
    for ( int i = 0; i < 28; ++i ) {
        const float in = r - 4;
        c.fill_triangle( at( i, r, false ), at( i, r, true ), at( i + 1, r, false ), at( i + 1, r, true ), at( i, in, false ), at( i, in, true ), WHITE );
        c.fill_triangle( at( i + 1, r, false ), at( i + 1, r, true ), at( i + 1, in, false ), at( i + 1, in, true ), at( i, in, false ), at( i, in, true ), WHITE );
    }
}

void draw_touch( PocketOSAppContext& c ) {
    if ( !used_finger ) return;
    const Box jump = jump_box();
    c.ui_fill_circle( px( jump.x + 52 ), px( jump.y + 52 ), px( 52 ), rgb( 0x1d4a5a ) );
    ring( c, jump.x + 52, jump.y + 52, 52 );
    c.fill_triangle( px( jump.x + 52 ), px( jump.y + 26 ), px( jump.x + 26 ), px( jump.y + 62 ), px( jump.x + 78 ), px( jump.y + 62 ), WHITE );
    float x = 90, y = high() - 98, dx = 0, dy = 0;
    for ( const Finger& f : fingers )
        if ( f.there && f.stick ) x = f.from_x / unit(), y = f.from_y / unit(), dx = float( f.last_x ) / unit() - x, dy = float( f.last_y ) / unit() - y;
    ring( c, x, y, STICK );
    c.ui_fill_circle( px( x + dx ), px( y + dy ), px( 27 ), rgb( 0x1d4a5a ) );
    c.ui_fill_circle( px( x + dx ), px( y + dy ), px( 24 ), WHITE );
}

// The first four rows each teach one thing.
const char* lesson() {
    if ( best.runs > 3 ) return nullptr;
    const Thing* next = nullptr;
    for ( const Thing& t : play.things ) {
        if ( t.kind == Kind::None || t.kind == Kind::Mango || t.at < play.way ) continue;
        if ( !next || t.at < next->at ) next = &t;
    }
    if ( !next || play.way > 105000 || next->at - play.way > 26000 ) return nullptr;
    switch ( next->kind ) {
    case Kind::Crab: return used_finger ? "Een krab! Veeg omhoog" : "Een krab! Pijltje omhoog";
    case Kind::Rock: return used_finger ? "Ga eromheen: veeg opzij" : "Ga eromheen: pijltje opzij";
    case Kind::Log: return "Spring over de boomstam";
    default: return used_finger ? "Duik onder het net: veeg omlaag" : "Duik onder het net: pijltje omlaag";
    }
}

void draw_words( PocketOSAppContext& c ) {
    char text[64];
    const float middle = wide() / 2;

    if ( now == Screen::Title ) {
        const float bob = 4 * std::sin( float( since ) * 0.045f );
        const bool upright = high() > wide();
        const float y = upright ? 86 : 52;
        words( c, middle, y + bob, upright ? 92 : 96, "YUANA 3D", rgb( 0xffcf4a ), 1 );
        words( c, middle, y + 112, 26, "Klimmen, glijden en slingeren op Aruba", WHITE, 1 );
        if ( since / 32 % 4 ) words( c, middle, high() - 94, 32, used_finger ? "Tik om te spelen" : "Druk op spatie of tik", YELLOW, 1 );
        words( c, wide() - 12, high() - 26, 16, "Team Dushi, met FENIX van Vincent", WHITE, 2 );
        sound_button( c );
        return;
    }
    if ( now == Screen::Choose ) {
        draw_choice( c );
        return;
    }
    const int hearts = roams ? stroll.hearts : play.hearts;

    for ( int i = 0; i < MAX_HEARTS; ++i ) {
        heart( c, 32 + 36.0f * float( i ), 34, DARK, 1.2f );
        heart( c, 32 + 36.0f * float( i ), 34, i < hearts ? rgb( 0xff4f6d ) : rgb( 0x4d7280 ), 0.95f );
    }
    c.ui_fill_circle( px( 28 ), px( 76 ), px( 12 ), DARK );
    c.ui_fill_circle( px( 28 ), px( 76 ), px( 10 ), rgb( 0xffb52e ) );
    c.ui_fill_circle( px( 33 ), px( 66 ), px( 4 ), rgb( 0x4fb04a ) );
    if ( roams && !stroll.open() ) std::snprintf( text, sizeof( text ), "%d van %d", stroll.mangoes, stroll.level->needed );
    else std::snprintf( text, sizeof( text ), "%d", roams ? stroll.mangoes : play.mangoes );
    words( c, 48, 62, 28, text, roams && stroll.open() ? YELLOW : WHITE );
    if ( !roams ) std::snprintf( text, sizeof( text ), play.way < FINISH ? "%d van %d m" : "%d m", play.metres(), FINISH / 1000 ), words( c, middle, 18, 40, text, WHITE, 1 );
    else if ( since < 260 || now != Screen::Walk ) words( c, middle, 18, 40, LEVELS[level_now].name, WHITE, 1 );

    if ( now == Screen::Walk ) {
        draw_pointer( c );
        draw_touch( c );
        if ( const char* hint = walk_hint() ) words( c, middle, 106, 30, hint, YELLOW, 1 );
    }
    if ( now == Screen::Play || now == Screen::Walk ) {
        panel( c, { wide() - 66, 14, 52, 52 }, rgb( 0x1d4a5a ), 14 );
        c.fill_rect( px( wide() - 51 ), px( 28 ), px( 8 ), px( 24 ), 1, WHITE );
        c.fill_rect( px( wide() - 37 ), px( 28 ), px( 8 ), px( 24 ), 1, WHITE );
        if ( now == Screen::Walk ) return;
        static constexpr const char* PLACES_NL[PLACES]{ "Het strand", "De cunucu", "De zon gaat onder", "Nacht bij de vuurtoren" };
        if ( place_steps ) words( c, middle, 74, 34, PLACES_NL[shown_place], YELLOW, 1 );
        else if ( const char* hint = lesson() ) words( c, middle, 78, 30, hint, YELLOW, 1 );
        return;
    }

    const Box box = panel_box();
    panel( c, { box.x - 4, box.y - 4, box.w + 8, box.h + 8 }, rgb( 0xffcf4a ), 26 );
    panel( c, box, rgb( 0x173d4b ), 22 );
    if ( now == Screen::Paused ) {
        words( c, middle, box.y + 30, 46, "Even pauze", WHITE, 1 );
        words( c, middle, box.y + 106, 22, roams ? "Lopen: linkerduim of pijltjes" : "Opzij: veeg of pijltjes", WHITE, 1, false );
        words( c, middle, box.y + 140, 22, roams ? "Springen: tik rechts of spatie" : "Springen: tik, veeg omhoog of spatie", WHITE, 1, false );
        words( c, middle, box.y + 174, 22, roams ? "Liaan: spring erheen, spring weer los" : "Duiken: veeg omlaag of pijltje omlaag", WHITE, 1, false );
        if ( roams ) words( c, middle, box.y + 208, 22, "Camera: veeg rechts, of Q E R F", WHITE, 1, false );
        button( c, choice( 0 ), "Verder", true );
        button( c, choice( 1 ), "Stoppen", false );
        sound_button( c );
        return;
    }
    if ( now == Screen::Ready && !roams ) {
        const int seconds = int( play.steps ) / STEPS_PER_SECOND;
        words( c, middle, box.y + 26, 50, "Gehaald!", YELLOW, 1 );
        words( c, middle, box.y + 98, 30, "Je bent bij de vuurtoren", WHITE, 1, false );
        std::snprintf( text, sizeof( text ), "Tijd %d:%02d, %d mango's", seconds / 60, seconds % 60, play.mangoes );
        words( c, middle, box.y + 148, 24, text, WHITE, 1, false );
        words( c, middle, box.y + 200, 18, failed_to_save ? "Bewaren lukte niet" : "Bewaard", failed_to_save ? rgb( 0xff9f8a ) : rgb( 0xa8f08a ), 1, false );
        button( c, choice( 0 ), "Verder rennen", true );
        button( c, choice( 1 ), "Kiezen", false );
        return;
    }
    if ( roams ) {
        const bool good = now == Screen::Ready;
        words( c, middle, box.y + 26, 50, good ? "Gehaald!" : "Oei!", YELLOW, 1 );
        std::snprintf( text, sizeof( text ), "%d van %d mango's", stroll.mangoes, all_mangoes );
        words( c, middle, box.y + 98, 34, text, WHITE, 1, false );
        const int seconds = int( stroll.steps ) / STEPS_PER_SECOND;
        if ( good ) std::snprintf( text, sizeof( text ), "Tijd %d:%02d%s", seconds / 60, seconds % 60, better ? ", je beste tot nu toe" : "" );
        else std::snprintf( text, sizeof( text ), "Je harten zijn op" );
        words( c, middle, box.y + 148, 24, text, WHITE, 1, false );
        if ( good ) words( c, middle, box.y + 200, 18, failed_to_save ? "Bewaren lukte niet" : "Bewaard", failed_to_save ? rgb( 0xff9f8a ) : rgb( 0xa8f08a ), 1, false );
        button( c, choice( 0 ), good ? "Volgend level" : "Nog een keer", true );
        button( c, choice( 1 ), good ? "Nog een keer" : "Kiezen", false );
        return;
    }
    words( c, middle, box.y + 26, 50, new_metres ? "Nieuw record!" : "Oei!", YELLOW, 1 );
    std::snprintf( text, sizeof( text ), "%d meter", play.metres() );
    words( c, middle, box.y + 98, 38, text, WHITE, 1, false );
    std::snprintf( text, sizeof( text ), "%d mango's%s", play.mangoes, new_mangoes ? ", je beste oogst" : "" );
    words( c, middle, box.y + 148, 24, text, WHITE, 1, false );
    std::snprintf( text, sizeof( text ), "Record: %u meter", unsigned( best.metres ) );
    words( c, middle, box.y + 184, 22, text, rgb( 0xbfe3ea ), 1, false );
    words( c, middle, box.y + 218, 18, failed_to_save ? "Bewaren lukte niet" : "Bewaard", failed_to_save ? rgb( 0xff9f8a ) : rgb( 0xa8f08a ), 1, false );
    button( c, choice( 0 ), "Nog een keer", true );
    button( c, choice( 1 ), "Stoppen", false );
}


// -- What a picture of time does.

// The band knows the events of the first game.
uint32_t heard( uint32_t events ) {
    uint32_t out = 0;
    if ( events & Jumped ) out |= yuana::Jumped;
    if ( events & Landed ) out |= yuana::Landed;
    if ( events & Ducked ) out |= yuana::Burrowed;
    if ( events & TookMango ) out |= yuana::TookMango;
    if ( events & GotHeart ) out |= yuana::GotHeart;
    if ( events & Stomped ) out |= yuana::Stomped;
    if ( events & Hurt ) out |= yuana::Hurt;
    if ( events & Over ) out |= yuana::LostLevel;
    if ( events & Finished ) out |= yuana::WonLevel;
    return out;
}

void step_play( PocketOSAppContext& c, const Hands& hands, int steps ) {
    if ( hands.back || ( hands.tap && on_pause_button( hands.x, hands.y ) ) ) {
        sound.click();
        show( Screen::Paused );
        return;
    }
    for ( int i = 0; i < steps; ++i ) {
        play.step( i == 0 ? hands.press : Press{} );
        view.step( play );
        sound.notice( heard( play.events ) );
        ++since;
        if ( place_steps ) --place_steps;
        const int place = place_at( play.metres() );
        if ( place != shown_place ) {
            // The tunes of the beach, the cunucu, the coast and the clouds.
            static constexpr int TUNES[PLACES]{ 0, 1, 3, 5 };
            shown_place = place;
            place_steps = 130;
            sound.tune( TUNES[place] );
        }
        const bool finished = ( play.events & Finished ) && !play.over;
        if ( !play.over && !finished ) continue;
        new_metres = uint32_t( play.metres() ) > best.metres;
        new_mangoes = uint32_t( play.mangoes ) > best.mangoes;
        best.metres = std::max( best.metres, uint32_t( play.metres() ) );
        best.mangoes = std::max( best.mangoes, uint32_t( play.mangoes ) );
        if ( finished ) keep_best( best.levels[LEVEL_COUNT], { 0, uint16_t( std::max( 1, int( play.steps ) / STEPS_PER_SECOND ) ) } );
        write_record( c );
        show( finished ? Screen::Ready : Screen::Over );
        return;
    }
}

uint32_t heard_walking( uint32_t events ) {
    uint32_t out = heard( events );
    if ( events & SlideOn ) out |= yuana::Bounced;
    if ( events & Grabbed ) out |= yuana::TookFlower;
    if ( events & NewParasol ) out |= yuana::Flagged;
    if ( events & DoorOpen ) out |= yuana::Grew;
    if ( events & Ready ) out |= yuana::WonLevel;
    return out;
}

void step_walk( PocketOSAppContext& c, const Hands& hands, int steps ) {
    if ( hands.back || ( hands.tap && on_pause_button( hands.x, hands.y ) ) ) {
        sound.click();
        show( Screen::Paused );
        return;
    }
    if ( hands.drag_x != 0 || hands.look_x != 0 ) steered = true;
    // The world comes along with the finger.
    view.steer( -hands.drag_x * LOOK, hands.drag_y * LOOK );
    for ( int i = 0; i < steps; ++i ) {
        view.steer( hands.look_x * LOOK_FAST, hands.look_y * LOOK_FAST * 0.45f );
        // Forward is where the camera looks.
        const float x = hands.stick_x, y = hands.stick_y, s = std::sin( view.turned() ), co = std::cos( view.turned() );
        Hold hold;
        if ( std::hypot( x, y ) > 0.18f ) hold.x = int( std::lround( 100 * ( x * co + y * s ) ) ), hold.z = int( std::lround( 100 * ( y * co - x * s ) ) );
        hold.jump = i == 0 && hands.jump;
        stroll.step( hold );
        view.step( stroll );
        sound.notice( heard_walking( stroll.events ) );
        ++since;
        if ( opened ) --opened;
        if ( stroll.events & DoorOpen ) opened = 200;
        if ( stroll.over ) {
            show( Screen::Over );
            return;
        }
        if ( !stroll.ready ) continue;
        better = keep_best( best.levels[level_now], { uint8_t( stroll.mangoes ), uint16_t( std::clamp( int( stroll.steps ) / STEPS_PER_SECOND, 1, 65535 ) ) } );
        write_record( c );
        show( Screen::Ready );
        return;
    }
}

void step_choice( const Hands& hands ) {
    const Press& p = hands.press;
    const int across = high() > wide() ? 1 : 2;
    int next = chosen;
    if ( p.left && ( across == 1 || chosen % 2 ) ) --next;
    if ( p.right && ( across == 1 || chosen % 2 == 0 ) ) ++next;
    if ( p.jump && !hands.go ) next -= across;
    if ( p.duck ) next += across;
    if ( next >= 0 && next < GAMES && next != chosen ) chosen = next, sound.click();
    bool go = hands.go;
    for ( int i = 0; i < GAMES; ++i )
        if ( inside( choice_box( i ), hands ) ) chosen = i, go = true;
    if ( hands.back ) sound.click(), open_title();
    else if ( go ) sound.click(), chosen < LEVEL_COUNT ? begin_level( chosen ) : begin();
}

void step_menu( const Hands& hands, int steps ) {
    for ( int i = 0; i < steps; ++i ) {
        ++since;
        if ( now != Screen::Title && now != Screen::Choose ) continue;
        play.things.fill( Thing{} );
        if ( play.way > 250000 ) play.start( 0 );
        play.step( { false, false, since % 240 == 200, false } );
        view.step( play );
    }
    if ( now != Screen::Over && now != Screen::Ready && inside( sound_box(), hands ) ) {
        sound.mute( !sound.muted() );
        return;
    }
    if ( now == Screen::Title ) {
        if ( !hands.go && !hands.tap ) return;
        sound.click();
        // First the level that is not finished yet.
        chosen = 0;
        while ( chosen < LEVEL_COUNT && best.levels[chosen].seconds ) ++chosen;
        open_choice();
        return;
    }
    if ( now == Screen::Choose ) {
        step_choice( hands );
        return;
    }
    // Wait a moment: the last swipe of a run may still be going on.
    if ( since < 30 && ( now == Screen::Over || now == Screen::Ready ) ) return;
    const bool first = hands.go || inside( choice( 0 ), hands ), second = hands.back || inside( choice( 1 ), hands );
    if ( !first && !second ) return;
    sound.click();
    if ( now == Screen::Ready ) {
        if ( hands.back || ( !roams && !first ) ) open_choice();
        else if ( !roams ) show( Screen::Play ); // On for a longer record.
        else if ( first && level_now + 1 == LEVEL_COUNT ) begin();
        else begin_level( first ? level_now + 1 : level_now );
    } else if ( now == Screen::Over ) {
        if ( !first ) open_choice();
        else roams ? begin_level( level_now ) : begin();
    } else if ( first || hands.back ) show( roams ? Screen::Walk : Screen::Play ), since = 300; // Escape goes back to the game.
    else open_choice();
}

bool fits( int w, int h ) {
    return w >= 320 && w <= 1280 && h >= 270 && h <= 1280 && w * 5 <= h * 12 && h * 5 <= w * 12;
}

void init( PocketOSAppContext& c ) {
    c.set_core_mode( PocketOSCoreMode::NoBrakes );
    last_ms = c.millis();
    behind = 0;
    active = true;
    streaming = false;
    forget_hands();
    best = read_record( c );
    if ( now == Screen::Play || now == Screen::Walk ) show( Screen::Paused );
    if ( c.width() != screen_w || c.height() != screen_h ) {
        screen_w = c.width();
        screen_h = c.height();
        if ( fits( screen_w, screen_h ) ) view.open( screen_w, screen_h ), open_title();
        else show( Screen::WrongSize );
    } else show( now );
}

void leave( PocketOSAppContext& c ) {
    pause();
    sound.pause( true );
    c.stream_pcm( nullptr, nullptr );
    streaming = active = false;
    c.set_core_mode( PocketOSCoreMode::SleepyCore );
}

bool draw_picture( void*, uint16_t* pixels ) {
    view.face( now == Screen::Title || now == Screen::Choose ? 1.0f : 0.0f );
    roams ? view.draw( pixels, stroll ) : view.draw( pixels, play );
    return true;
}

void update( PocketOSAppContext& c ) {
    c.invalidate();
    if ( now == Screen::WrongSize ) {
        c.clear( rgb( 0x173d4b ) );
        c.center_text( "YUANA 3D past niet op dit scherm", c.height() / 2 - 8, PocketOSTextSize::Small, 0xffff );
        return;
    }

    // PocketOS refuses the stream while it is muted, so ask again.
    if ( !streaming && c.supports_stream_pcm() )
        streaming = c.stream_pcm( []( void*, int16_t* out, size_t frames ) { sound.fill( out, frames ); }, nullptr );

    // PULSE lies over the game: its taps and keys are not for us.
    if ( c.hidden() ) {
        pause();
        forget_hands();
        last_ms = c.millis();
        return;
    }

    const uint32_t ms = c.millis();
    behind += std::min<uint32_t>( ms - last_ms, 250 ) * STEPS_PER_SECOND;
    last_ms = ms;
    int steps = int( behind / 1000 );
    behind %= 1000;
    steps = std::min( steps, MOST_STEPS );

    // A picture without a step keeps the presses for the next one.
    static Press waiting;
    Hands hands = read_hands( c );
    Press& p = hands.press;
    p = { p.left || waiting.left, p.right || waiting.right, p.jump || waiting.jump, p.duck || waiting.duck };
    waiting = steps || now != Screen::Play ? Press{} : p;
    static bool waits = false;
    hands.jump = hands.jump || waits;
    waits = !steps && now == Screen::Walk && hands.jump;

    if ( hands.mute ) sound.mute( !sound.muted() );
    if ( now == Screen::Play ) step_play( c, hands, steps );
    else if ( now == Screen::Walk ) step_walk( c, hands, steps );
    else step_menu( hands, steps );

    c.draw_rgb565_frame( uint16_t( screen_w ), uint16_t( screen_h ), draw_picture, nullptr, true );
    draw_words( c );
}

// Taps are read from the contacts; do not let PocketOS use them for something else.
bool event( PocketOSAppContext&, const PocketOSEvent& e ) { return e.type == PocketOSEventType::Tap; }

} // namespace


PocketOSApp descriptor() {
    return pocketos_app::make_descriptor( "YUANA3D", "Klimmen, glijden, slingeren", pocket_os_app_icon( "FLAPPY" ), init, update,
        leave, event, nullptr, 0, nullptr, 0, 0x55eb, true, true,
        PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite );
}

void connect( const Touch* t, Keyboard* k, const Gamepad* g ) {
    touch = t;
    keyboard = k;
    gamepad = g;
}

void pause() {
    if ( now == Screen::Play || now == Screen::Walk ) show( Screen::Paused );
}

// The upper edge stays free for PULSE and the lower edge for HOME.
bool is_control( int x, int y ) {
    if ( !active || ( now != Screen::Play && now != Screen::Walk ) ) return false;
    return on_pause_button( x, y ) || ( y > screen_h / 10 && y < screen_h - screen_h / 20 );
}

Screen screen() { return now; }
Game& game() { return play; }
Walk& walk() { return stroll; }
float view_turned() { return view.turned(); }
float view_tilted() { return view.tilted(); }
int level() { return level_now; }
bool roaming() { return roams; }
const Record& record() { return best; }
bool save_failed() { return failed_to_save; }

} // namespace yuana3d
