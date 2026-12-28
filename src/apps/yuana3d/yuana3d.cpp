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
    KeyA = 4, KeyD = 7, KeyM = 16, KeyP = 19, KeyS = 22, KeyW = 26, KeyEnter = 40, KeyEscape = 41, KeySpace = 44,
    KeyRight = 79, KeyLeft = 80, KeyDown = 81, KeyUp = 82
};

constexpr int MAX_FINGERS = 8;
constexpr int MOST_STEPS = 4; // In one picture; a slow moment makes the game slow, not wild.
constexpr int SWIPE = 30; // Units; a shorter way is a tap.
constexpr uint16_t WHITE = 0xffff, YELLOW = rgb( 0xffe27a ), DARK = rgb( 0x123440 );

const Touch* touch = nullptr;
Keyboard* keyboard = nullptr;
const Gamepad* gamepad = nullptr;

View view;
Game play;
yuana::Sound sound; // The steel band of the first game.

Screen now = Screen::Title;
Record best;
bool failed_to_save = false, new_metres = false, new_mangoes = false;
int screen_w = 0, screen_h = 0;
uint32_t last_ms = 0, behind = 0;
uint32_t since = 0; // Steps on this screen.
bool streaming = false, active = false, used_finger = false;
int shown_place = 0, place_steps = 0;

float unit() { return float( std::min( screen_w, screen_h ) ) / 540; }
int px( float units ) { return int( std::lround( units * unit() ) ); }
float wide() { return float( screen_w ) / unit(); }
float high() { return float( screen_h ) / unit(); }


// -- The record: 'Y', '3', version, three numbers, sum.

uint8_t sum_of( const uint8_t* bytes, size_t count ) {
    uint8_t sum = 0;
    for ( size_t i = 0; i < count; ++i ) sum = uint8_t( sum * 31 + bytes[i] );
    return sum;
}

Record read_record( PocketOSAppContext& c ) {
    uint8_t bytes[SAVE_BYTES + 1]{};
    size_t size = 0;
    if ( !c.read_file( SAVE_FILE, bytes, sizeof( bytes ), size ) || size != SAVE_BYTES ) return {};
    if ( bytes[0] != 'Y' || bytes[1] != '3' || bytes[2] != 1 || sum_of( bytes, SAVE_BYTES - 1 ) != bytes[SAVE_BYTES - 1] ) return {};
    const auto number = [&]( int at ) { return uint32_t( bytes[at] ) | uint32_t( bytes[at + 1] ) << 8 | uint32_t( bytes[at + 2] ) << 16 | uint32_t( bytes[at + 3] ) << 24; };
    return { number( 3 ), number( 7 ), number( 11 ) };
}

void write_record( PocketOSAppContext& c ) {
    // Another window may have saved a better run since the start.
    const Record kept = read_record( c );
    best = { std::max( best.metres, kept.metres ), std::max( best.mangoes, kept.mangoes ), std::max( best.runs, kept.runs ) };
    uint8_t bytes[SAVE_BYTES]{ 'Y', '3', 1 };
    int at = 3;
    for ( const uint32_t number : { best.metres, best.mangoes, best.runs } )
        for ( int shift = 0; shift < 32; shift += 8 ) bytes[at++] = uint8_t( number >> shift );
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
    play.start( 0 );
    sound.tune( 6 );
    show( Screen::Title );
}

void begin() {
    play.start( best.runs + 1 );
    ++best.runs;
    new_metres = new_mangoes = false;
    shown_place = -1;
    show( Screen::Play );
}


// -- Hands.

struct Hands {
    Press press;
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
};
Finger fingers[MAX_FINGERS];
uint32_t old_pad = 0;
bool hands_new = true; // What is down already when the app opens does not count.

int read_fingers( PocketOSAppContext& c, Touch::Contact* contacts ) {
    if ( touch ) return int( touch->get( contacts, MAX_FINGERS ) );
    if ( !c.service_bool( "INPUT", "touching" ) ) return 0;
    contacts[0] = { 1, c.service_int( "INPUT", "x" ), c.service_int( "INPUT", "y" ) };
    return 1;
}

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
        case KeySpace: press.jump = hands.go = true; break;
        case KeyDown: case KeyS: press.duck = true; break;
        case KeyEnter: hands.go = true; break;
        case KeyEscape: case KeyP: hands.back = true; break;
        case KeyM: hands.mute = true; break;
        default: break;
        }
    }

    Gamepad::State pad{};
    if ( gamepad && gamepad->get( pad ) ) {
        uint32_t held = pad.buttons;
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
        hands.tap = used_finger = true;
        hands.x = contact.x, hands.y = contact.y;
    }
    for ( Finger& f : fingers ) {
        if ( !f.there || f.seen ) continue;
        if ( !f.idle && !f.fired && f.age < 24 ) press.jump = true; // A tap.
        f.there = false;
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

struct Box { float x, y, w, h; };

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
        words( c, middle, y + 112, 26, "Rennen langs de kust van Aruba", WHITE, 1 );
        if ( best.metres ) {
            std::snprintf( text, sizeof( text ), "Record: %u meter, %u mango's", unsigned( best.metres ), unsigned( best.mangoes ) );
            words( c, middle, high() - 134, 24, text, WHITE, 1 );
        }
        if ( since / 32 % 4 ) words( c, middle, high() - 94, 32, used_finger ? "Tik om te rennen" : "Druk op spatie of tik", YELLOW, 1 );
        words( c, wide() - 12, high() - 26, 16, "Team Dushi, met FENIX van Vincent", WHITE, 2 );
        sound_button( c );
        return;
    }

    for ( int i = 0; i < MAX_HEARTS; ++i ) {
        heart( c, 32 + 36.0f * float( i ), 34, DARK, 1.2f );
        heart( c, 32 + 36.0f * float( i ), 34, i < play.hearts ? rgb( 0xff4f6d ) : rgb( 0x4d7280 ), 0.95f );
    }
    c.ui_fill_circle( px( 28 ), px( 76 ), px( 12 ), DARK );
    c.ui_fill_circle( px( 28 ), px( 76 ), px( 10 ), rgb( 0xffb52e ) );
    c.ui_fill_circle( px( 33 ), px( 66 ), px( 4 ), rgb( 0x4fb04a ) );
    std::snprintf( text, sizeof( text ), "%d", play.mangoes );
    words( c, 48, 62, 28, text, WHITE );
    std::snprintf( text, sizeof( text ), "%d m", play.metres() );
    words( c, middle, 18, 40, text, WHITE, 1 );

    if ( now == Screen::Play ) {
        panel( c, { wide() - 66, 14, 52, 52 }, rgb( 0x1d4a5a ), 14 );
        c.fill_rect( px( wide() - 51 ), px( 28 ), px( 8 ), px( 24 ), 1, WHITE );
        c.fill_rect( px( wide() - 37 ), px( 28 ), px( 8 ), px( 24 ), 1, WHITE );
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
        words( c, middle, box.y + 106, 22, "Opzij: veeg of pijltjes", WHITE, 1, false );
        words( c, middle, box.y + 140, 22, "Springen: tik, veeg omhoog of spatie", WHITE, 1, false );
        words( c, middle, box.y + 174, 22, "Duiken: veeg omlaag of pijltje omlaag", WHITE, 1, false );
        button( c, choice( 0 ), "Verder", true );
        button( c, choice( 1 ), "Stoppen", false );
        sound_button( c );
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
        if ( !play.over ) continue;
        new_metres = uint32_t( play.metres() ) > best.metres;
        new_mangoes = uint32_t( play.mangoes ) > best.mangoes;
        best.metres = std::max( best.metres, uint32_t( play.metres() ) );
        best.mangoes = std::max( best.mangoes, uint32_t( play.mangoes ) );
        write_record( c );
        show( Screen::Over );
        return;
    }
}

void step_menu( const Hands& hands, int steps ) {
    for ( int i = 0; i < steps; ++i ) {
        ++since;
        if ( now != Screen::Title ) continue;
        play.things.fill( Thing{} );
        if ( play.way > 250000 ) play.start( 0 );
        play.step( { false, false, since % 240 == 200, false } );
        view.step( play );
    }
    if ( now != Screen::Over && inside( sound_box(), hands ) ) {
        sound.mute( !sound.muted() );
        return;
    }
    if ( now == Screen::Title ) {
        if ( hands.go || hands.tap ) sound.click(), begin();
        return;
    }
    // Wait a moment: the last swipe of a run may still be going on.
    if ( since < 30 && now == Screen::Over ) return;
    const bool first = hands.go || inside( choice( 0 ), hands ), second = hands.back || inside( choice( 1 ), hands );
    if ( !first && !second ) return;
    sound.click();
    if ( now == Screen::Over ) first ? begin() : open_title();
    else if ( first || hands.back ) show( Screen::Play ), since = 200; // Escape goes back to the game.
    else open_title();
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
    if ( now == Screen::Play ) show( Screen::Paused );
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
    view.face( now == Screen::Title ? 1.0f : 0.0f );
    view.draw( pixels, play );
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

    if ( hands.mute ) sound.mute( !sound.muted() );
    if ( now == Screen::Play ) step_play( c, hands, steps );
    else step_menu( hands, steps );

    c.draw_rgb565_frame( uint16_t( screen_w ), uint16_t( screen_h ), draw_picture, nullptr, true );
    draw_words( c );
}

// Taps are read from the contacts; do not let PocketOS use them for something else.
bool event( PocketOSAppContext&, const PocketOSEvent& e ) { return e.type == PocketOSEventType::Tap; }

} // namespace


PocketOSApp descriptor() {
    return pocketos_app::make_descriptor( "YUANA3D", "Rennen langs de kust", pocket_os_app_icon( "FLAPPY" ), init, update,
        leave, event, nullptr, 0, nullptr, 0, 0x55eb, true, true,
        PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite );
}

void connect( const Touch* t, Keyboard* k, const Gamepad* g ) {
    touch = t;
    keyboard = k;
    gamepad = g;
}

void pause() {
    if ( now == Screen::Play ) show( Screen::Paused );
}

// The upper edge stays free for PULSE and the lower edge for HOME.
bool is_control( int x, int y ) {
    if ( !active || now != Screen::Play ) return false;
    return on_pause_button( x, y ) || ( y > screen_h / 10 && y < screen_h - screen_h / 20 );
}

Screen screen() { return now; }
Game& game() { return play; }
const Record& record() { return best; }
bool save_failed() { return failed_to_save; }

} // namespace yuana3d
