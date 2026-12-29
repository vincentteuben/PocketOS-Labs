//
//  #   # #   #  ###  #   #  ###
//   # #  #   # #   # ##  # #   #
//    #   #   # ##### # # # #####
//    #   #   # #   # #  ## #   #
//    #    ###  #   # #   # #   #
//
//  PocketOS Labs - YUANA - the app: menus, buttons, progress
//

// Includes
#include "yuana.h"
#include "apps/app_support.h"
#include "levels.h"
#include "sound.h"
#include "view.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace yuana {
namespace {

// USB HID numbers of the keys.
enum Key : uint16_t {
    KeyA = 4, KeyC = 6, KeyD = 7, KeyM = 16, KeyP = 19, KeyS = 22, KeyW = 26, KeyX = 27, KeyZ = 29, KeyEnter = 40, KeyEscape = 41, KeySpace = 44,
    KeyRight = 79, KeyLeft = 80, KeyDown = 81, KeyUp = 82, KeyLeftShift = 225, KeyRightShift = 229
};

constexpr int MAX_FINGERS = 8;
constexpr int MOST_STEPS = 4; // In one picture; a slow moment makes the game slow, not wild.
constexpr uint8_t DONE = 128, GOLD = 8; // Flowers are the lowest three bits.
constexpr int MENU_TUNE = THEMES, LAST = LEVELS - 1;

const Touch* touch = nullptr;
Keyboard* keyboard = nullptr;
const Gamepad* gamepad = nullptr;

Art art;
View view;
Game play;
Sound sound;

Screen now = Screen::Loading;
int number = 0, chosen = 0;
int loading = 0;
int screen_w = 0, screen_h = 0;
int power = Small; // What Yuana takes along to the next level.
int hint_steps = 0;
const char* hint = nullptr;
uint32_t last_ms = 0, behind = 0;
uint32_t since = 0; // Steps on this screen.
bool finger_buttons = false, external_deck = false;
bool streaming = false;
bool active = false;

uint8_t progress[LEVELS]{};
bool failed_to_save = false;

// What the hands do.
struct Hands {
    bool left = false, right = false, jump = false, dig = false, tongue = false;
    // Only true in the picture where it starts.
    bool go = false, back = false, less = false, more = false, up = false, down = false, mute = false;
    bool jump_tap = false, dig_tap = false, tongue_tap = false;
    bool tap = false;
    int x = 0, y = 0;
};

uint32_t old_fingers[MAX_FINGERS]{};
int old_finger_count = 0;
uint32_t old_pad = 0;
// Where a finger began decides what it does until it is let go. Running and jumping may change on the way.
// High is above the buttons, for example to pull PULSE down.
enum class Role : uint8_t { Free, High, Tongue, Dig };
Role old_roles[MAX_FINGERS]{};
bool jump_down = false;
bool jump_waits = false; // Jump was still down in a menu; it counts again after it is let go.
bool fingers_new = true; // Fingers that are down already when the app opens do not count.

float unit() { return art.scale; }
float wide() { return float( screen_w ) / unit(); }
int px( float units ) { return int( std::lround( units * unit() ) ); }
bool narrow_map() { return wide() < 900; }


// -- Progress: 'Y', 'U', version, one byte per level, sum.

uint8_t sum_of( const uint8_t* bytes, size_t count ) {
    uint8_t sum = 0;
    for ( size_t i = 0; i < count; ++i ) sum = uint8_t( sum * 31 + bytes[i] );
    return sum;
}

void read_progress( PocketOSAppContext& c ) {
    uint8_t bytes[SAVE_BYTES + 1]{};
    size_t size = 0;
    std::fill( std::begin( progress ), std::end( progress ), uint8_t( 0 ) );
    if ( !c.read_file( SAVE_FILE, bytes, sizeof( bytes ), size ) || size < 4 || bytes[0] != 'Y' || bytes[1] != 'U' ) return;

    // Version 1.0 had four levels. They have another place now.
    static constexpr int OLD_LEVELS = 4, PLACES[OLD_LEVELS]{ 0, 3, 6, 11 };
    const bool old = bytes[2] == 1 && size == 4 + OLD_LEVELS;
    if ( !old && ( bytes[2] != 2 || size != SAVE_BYTES ) ) return;
    if ( sum_of( bytes, size - 1 ) != bytes[size - 1] ) return;

    if ( old )
        for ( int i = 0; i < OLD_LEVELS; ++i ) progress[PLACES[i]] = bytes[3 + i] & uint8_t( DONE | 7 );
    else
        for ( int i = 0; i < LEVELS; ++i ) progress[i] = bytes[3 + i] & uint8_t( DONE | GOLD | 7 );
}

void write_progress( PocketOSAppContext& c ) {
    // Another window may have saved more since the start.
    uint8_t mine[LEVELS];
    std::copy( std::begin( progress ), std::end( progress ), mine );
    read_progress( c );
    for ( int i = 0; i < LEVELS; ++i ) progress[i] |= mine[i];

    uint8_t bytes[SAVE_BYTES]{ 'Y', 'U', 2 };
    static_assert( SAVE_BYTES == LEVELS + 4 );
    for ( int i = 0; i < LEVELS; ++i ) bytes[3 + i] = progress[i];
    bytes[SAVE_BYTES - 1] = sum_of( bytes, SAVE_BYTES - 1 );
    failed_to_save = !c.write_file( SAVE_FILE, bytes, sizeof( bytes ) );
}

// After the level before it. The last one only after all others.
bool is_open( int n ) {
    if ( n == 0 || ( progress[n] & DONE ) ) return true;
    if ( n == LAST ) return std::all_of( progress, progress + LAST, []( uint8_t value ) { return ( value & DONE ) != 0; } );
    return ( progress[n - 1] & DONE ) != 0;
}


// -- Screens.

// The music plays on in the menus, and stops when the game is paused.
void set_music() { sound.pause( now == Screen::Paused || now == Screen::Loading || now == Screen::WrongSize ); }

void show( Screen next ) {
    now = next;
    since = 0;
    jump_waits = jump_down;
    set_music();
}

// Paints where Yuana is, when it is not in the art yet, and plays its tune.
void go_there() {
    const bool secret = play.room >= 0;
    const Theme theme = secret ? play.rooms[size_t( play.room )].theme : level( number ).theme;
    World& world = art.world[secret];
    if ( world.theme != int( theme ) ) paint_world( world, art.scale, theme, screen_w, screen_h );
    if ( now == Screen::Play || now == Screen::Ending ) sound.tune( int( theme ) );
}

void say( const char* text ) {
    hint = text;
    hint_steps = 260;
}

void begin( int n ) {
    number = chosen = n;
    if ( !play.start( level( n ), power ) ) return;
    view.open( play, screen_w, screen_h );
    show( Screen::Play );
    hint = nullptr;
    go_there();
}

void go_to_map() {
    sound.tune( MENU_TUNE );
    show( Screen::Map );
}

void open_title() {
    number = 0;
    power = Small; // From the title it is a new walk.
    play.start( level( 0 ) );
    view.open( play, screen_w, screen_h );
    sound.tune( MENU_TUNE );
    show( Screen::Title );
    go_there();
}


// -- Hands.

int read_fingers( PocketOSAppContext& c, Touch::Contact* fingers ) {
    if ( touch ) return int( touch->get( fingers, MAX_FINGERS ) );
    if ( !c.service_bool( "INPUT", "touching" ) ) return 0;
    fingers[0] = { 1, c.service_int( "INPUT", "x" ), c.service_int( "INPUT", "y" ) };
    return 1;
}

// The two extra round buttons are only there when they do something.
struct Spot { float x, y; };
Spot tongue_spot() { return { wide() - 206, 540 - 62 }; }
Spot down_spot() { return { 142, 540 - 172 }; }
bool near( Spot spot, int x, int y ) { return std::abs( x - px( spot.x ) ) < px( 50 ) && std::abs( y - px( spot.y ) ) < px( 50 ); }

bool on_pause_button( int x, int y ) { return x > screen_w - px( 84 ) && y < px( 84 ); }

Hands read_hands( PocketOSAppContext& c ) {
    Hands hands;

    if ( keyboard ) {
        const auto down = [&]( Key key ) { return keyboard->is_down( key ); };
        hands.left = down( KeyLeft ) || down( KeyA );
        hands.right = down( KeyRight ) || down( KeyD );
        hands.dig = down( KeyDown ) || down( KeyS );
        hands.tongue = down( KeyX ) || down( KeyC ) || down( KeyLeftShift ) || down( KeyRightShift );
        hands.jump = down( KeySpace ) || down( KeyUp ) || down( KeyW ) || down( KeyZ );

        Keyboard::Event event;
        for ( int i = 0; i < 64 && keyboard->read( event ); ++i ) {
            if ( !event.pressed ) continue;
            finger_buttons = false;
            switch ( event.key ) {
            case KeySpace: case KeyZ: hands.jump_tap = hands.go = true; break;
            case KeyEnter: hands.go = true; break;
            case KeyEscape: case KeyP: hands.back = true; break;
            case KeyLeft: case KeyA: hands.less = true; break;
            case KeyRight: case KeyD: hands.more = true; break;
            case KeyUp: case KeyW: hands.up = hands.jump_tap = true; break;
            case KeyDown: case KeyS: hands.down = hands.dig_tap = true; break;
            case KeyX: case KeyC: case KeyLeftShift: case KeyRightShift: hands.tongue_tap = true; break;
            case KeyM: hands.mute = true; break;
            default: break;
            }
        }
    }

    Gamepad::State pad{};
    if ( gamepad && gamepad->get( pad ) ) {
        uint32_t held = pad.buttons;
        if ( pad.left_x < -12000 ) held |= Gamepad::Left;
        if ( pad.left_x > 12000 ) held |= Gamepad::Right;
        // Up is positive. Down has to be meant: walking may not end in a burrow.
        if ( pad.left_y < -20000 ) held |= Gamepad::Down;
        if ( pad.left_y > 20000 ) held |= Gamepad::Up;
        const uint32_t fresh = held & ~old_pad;
        old_pad = held;
        hands.left = hands.left || ( held & Gamepad::Left );
        hands.right = hands.right || ( held & Gamepad::Right );
        hands.jump = hands.jump || ( held & ( Gamepad::A | Gamepad::B ) );
        hands.dig = hands.dig || ( held & Gamepad::Down );
        hands.tongue = hands.tongue || ( held & ( Gamepad::X | Gamepad::Y ) );
        hands.go = hands.go || ( fresh & Gamepad::A );
        hands.dig_tap = hands.dig_tap || ( fresh & Gamepad::Down );
        hands.tongue_tap = hands.tongue_tap || ( fresh & ( Gamepad::X | Gamepad::Y ) );
        hands.jump_tap = hands.jump_tap || ( fresh & ( Gamepad::A | Gamepad::B ) );
        hands.back = hands.back || ( fresh & Gamepad::Start );
        hands.less = hands.less || ( fresh & Gamepad::Left );
        hands.more = hands.more || ( fresh & Gamepad::Right );
        hands.up = hands.up || ( fresh & Gamepad::Up );
        hands.down = hands.down || ( fresh & Gamepad::Down );
    } else old_pad = 0;

    // Each finger on its own: one runs while the other jumps.
    Touch::Contact fingers[MAX_FINGERS]{};
    const int count = std::clamp( read_fingers( c, fingers ), 0, MAX_FINGERS );
    Role roles[MAX_FINGERS]{};
    for ( int i = 0; i < count; ++i ) {
        const auto& finger = fingers[i];
        const auto* const old = std::find( old_fingers, old_fingers + old_finger_count, finger.id );
        const bool known = old != old_fingers + old_finger_count;
        if ( known ) roles[i] = old_roles[old - old_fingers];
        else if ( finger.y < px( 100 ) ) roles[i] = Role::High;
        else if ( now == Screen::Play && play.power == LongTongue && near( tongue_spot(), finger.x, finger.y ) ) roles[i] = Role::Tongue;
        else if ( now == Screen::Play && play.at_burrow() && near( down_spot(), finger.x, finger.y ) ) roles[i] = Role::Dig;
        if ( !known && !fingers_new ) {
            hands.tap = true;
            hands.x = finger.x;
            hands.y = finger.y;
            finger_buttons = !external_deck;
        }
        if ( roles[i] == Role::High ) continue;
        if ( roles[i] == Role::Tongue ) {
            hands.tongue = true;
            if ( !known && !fingers_new ) hands.tongue_tap = true;
        } else if ( roles[i] == Role::Dig ) {
            hands.dig = true;
            if ( !known && !fingers_new ) hands.dig_tap = true;
        } else if ( finger.x > screen_w / 2 ) {
            hands.jump = true;
            if ( !known && !fingers_new ) hands.jump_tap = true;
        } else if ( finger.x < px( 142 ) ) hands.left = true;
        else hands.right = true;
    }
    old_finger_count = count;
    for ( int i = 0; i < count; ++i ) old_fingers[i] = fingers[i].id, old_roles[i] = roles[i];
    fingers_new = false;
    return hands;
}


// -- Words over the picture.

constexpr PocketOSTextSize FONT = PocketOSTextSize::Normal;

void words( PocketOSAppContext& c, float x, float y, float height, const char* text, Color color, int align = 0, bool edge = true ) {
    const int h = std::max( 10, px( height ) ), w = c.text_width_at_height( text, FONT, h );
    const int left = px( x ) - ( align == 0 ? 0 : align == 1 ? w / 2 : w ), top = px( y );
    if ( edge ) c.text_at_height( left + std::max( 1, h / 14 ), top + std::max( 1, h / 12 ), FONT, h, rgb565( hex( 0x123440 ) ), text );
    c.text_at_height( left, top, FONT, h, rgb565( color ), text );
}

struct Box { float x, y, w, h; };

bool inside( const Box& box, const Hands& hands ) {
    return hands.tap && hands.x >= px( box.x ) && hands.x < px( box.x + box.w ) && hands.y >= px( box.y ) && hands.y < px( box.y + box.h );
}

void panel( PocketOSAppContext& c, const Box& box, Color color, float round = 18 ) {
    c.ui_round_rect( px( box.x ), px( box.y ), px( box.w ), px( box.h ), px( round ), rgb565( color ) );
}

void button( PocketOSAppContext& c, const Box& box, const char* text, bool main ) {
    panel( c, { box.x, box.y + 4, box.w, box.h }, hex( 0x0f2a35 ), 16 );
    panel( c, box, main ? hex( 0xffcf4a ) : hex( 0x3f7f92 ), 16 );
    words( c, box.x + box.w / 2, box.y + box.h / 2 - 13, 26, text, main ? hex( 0x3a2408 ) : hex( 0xffffff ), 1, false );
}

Box sound_box() { return { wide() - 66, 14, 52, 52 }; }

void sound_button( PocketOSAppContext& c ) {
    const Box box = sound_box();
    panel( c, box, hex( 0x1d4a5a ), 14 );
    const uint16_t white = rgb565( hex( 0xffffff ) );
    c.fill_rect( px( box.x + 11 ), px( box.y + 20 ), px( 8 ), px( 12 ), 0, white );
    c.fill_triangle( px( box.x + 15 ), px( box.y + 26 ), px( box.x + 28 ), px( box.y + 12 ), px( box.x + 28 ), px( box.y + 40 ), white );
    if ( sound.muted() ) {
        for ( int i = 0; i < std::max( 2, px( 3 ) ); ++i ) {
            c.ui_line( px( box.x + 33 ) + i, px( box.y + 19 ), px( box.x + 43 ) + i, px( box.y + 33 ), white );
            c.ui_line( px( box.x + 43 ) + i, px( box.y + 19 ), px( box.x + 33 ) + i, px( box.y + 33 ), white );
        }
    } else {
        c.fill_rect( px( box.x + 33 ), px( box.y + 20 ), px( 3 ), px( 12 ), 1, white );
        c.fill_rect( px( box.x + 40 ), px( box.y + 15 ), px( 3 ), px( 22 ), 1, white );
    }
}

Box panel_box() {
    const float w = std::min( 500.0f, wide() - 24 );
    return { ( wide() - w ) / 2, 122, w, 320 };
}

// Two buttons at the bottom of a panel. The first is the one for Enter.
Box choice( int i ) {
    const Box box = panel_box();
    const float w = ( box.w - 60 ) / 2;
    return { box.x + 20 + float( 1 - i ) * ( w + 20 ), box.y + box.h - 78, w, 56 };
}

// Four regions of three, two beside each other when the screen is wide; the last level alone.
Box card_box( int n ) {
    constexpr float gap = 10, apart = 34;
    if ( narrow_map() ) {
        const float left = ( wide() - CARD_W * 4 - gap * 2 - apart ) / 2;
        if ( n == LAST ) return { left + CARD_W * 3 + gap * 2 + apart, 232, CARD_W, CARD_H };
        return { left + float( n % 3 ) * ( CARD_W + gap ), 74 + float( n / 3 ) * ( CARD_H + gap ), CARD_W, CARD_H };
    }
    const float left = ( wide() - CARD_W * 6 - gap * 4 - apart ) / 2;
    if ( n == LAST ) return { ( wide() - CARD_W ) / 2, 398, CARD_W, CARD_H };
    return { left + float( n % 6 ) * ( CARD_W + gap ) + ( n % 6 > 2 ? apart - gap : 0 ), 104 + float( n / 6 ) * 148, CARD_W, CARD_H };
}


// -- The picture under the words. It writes every pixel.

bool draw_picture( void*, uint16_t* pixels ) {
    const Target target{ pixels, screen_w, screen_h };
    view.draw( target, art, play );
    const auto put = [&]( const Picture& picture, float x, float y, int alpha = 255 ) { draw( target, picture, px( x ), px( y ), false, alpha ); };

    if ( now == Screen::Title ) {
        const float bob = 5 * std::sin( float( view.time() ) * 0.045f );
        const bool narrow = wide() < 800;
        if ( !narrow ) put( art.portrait, wide() * 0.24f, 468 );
        put( art.logo, narrow ? wide() / 2 : wide() * 0.65f, 170 + bob );
    }

    if ( now == Screen::Map ) {
        // The game behind the map gets dark, so that thirteen cards are easy to read.
        for ( int i = 0; i < screen_w * screen_h; ++i ) pixels[i] = uint16_t( ( pixels[i] >> 2 & 0x39e7 ) + 0x00a3 );
        for ( int n = 0; n < LEVELS; ++n ) {
            const Box box = card_box( n );
            if ( n == chosen ) put( art.card_frame, box.x, box.y );
            put( art.card[int( level( n ).theme )], box.x, box.y, is_open( n ) ? 255 : 110 );
            for ( int i = 0; i < FLOWERS; ++i )
                put( progress[n] >> i & 1 ? art.small_flower : art.no_small_flower, box.x + 62 + 25.0f * float( i ), box.y + 18 );
            if ( level( n ).room_count ) put( progress[n] & GOLD ? art.small_gold : art.no_small_gold, box.x + 112, box.y + 45 );
        }
    }

    if ( now == Screen::Play || now == Screen::Paused || now == Screen::Won || now == Screen::Lost ) {
        for ( int i = 0; i < MAX_HEARTS; ++i ) put( i < play.hearts ? art.heart : art.no_heart, 32 + 32.0f * float( i ), 32 );
        put( art.mango, 148, 34 );
        for ( int i = 0; i < FLOWERS; ++i ) put( play.flowers >> i & 1 ? art.flower : art.no_flower, 256 + 40.0f * float( i ), 32 );
        if ( play.room_count ) put( play.gold ? art.gold : art.no_gold, 384, 32 );
    }

    if ( now == Screen::Play ) {
        put( art.button_pause, wide() - 40, 40 );
        if ( finger_buttons ) {
            put( art.button_left, 78, 540 - 74 );
            put( art.button_right, 206, 540 - 74 );
            put( art.button_jump, wide() - 88, 540 - 82 );
            if ( play.power == LongTongue ) put( art.button_tongue, tongue_spot().x, tongue_spot().y );
            if ( play.at_burrow() ) put( art.button_down, down_spot().x, down_spot().y );
        }
    }
    return true;
}

void draw_words( PocketOSAppContext& c ) {
    char text[64];
    constexpr Color white = hex( 0xffffff ), yellow = hex( 0xffe27a );

    if ( now == Screen::Play || now == Screen::Paused || now == Screen::Won || now == Screen::Lost ) {
        std::snprintf( text, sizeof( text ), "%d", play.mangoes );
        words( c, 168, 18, 28, text, white );
    }

    if ( now == Screen::Play && since < 150 ) words( c, wide() / 2, 92, 44, level( number ).name, white, 1 );
    if ( now == Screen::Play && play.at_burrow() && !finger_buttons ) words( c, wide() / 2, 96, 28, "Pijltje omlaag", yellow, 1 );
    else if ( now == Screen::Play && hint && hint_steps && since >= 150 ) words( c, wide() / 2, 96, 28, hint, yellow, 1 );

    if ( now == Screen::Title ) {
        const float x = wide() < 800 ? wide() / 2 : wide() * 0.65f;
        words( c, x, 256, 26, "Een leguaantje op weg naar de vuurtoren", white, 1 );
        if ( since / 32 % 4 ) words( c, x, 318, 30, finger_buttons ? "Tik om te beginnen" : "Druk op spatie of tik", yellow, 1 );
        words( c, wide() - 12, 512, 16, "YUANA 2.0  Team Dushi", white, 2 );
        sound_button( c );
    }

    if ( now == Screen::Map ) {
        static constexpr const char* REGIONS_NL[REGIONS]{ "Het strand", "De cunucu", "De grotten", "De ruige kust" };
        words( c, wide() / 2, 18, 36, "Waar gaan we heen?", white, 1 );
        for ( int n = 0; n < LEVELS; ++n ) {
            const Box box = card_box( n );
            words( c, box.x + box.w / 2, box.y + box.h - 38, 18, level( n ).name, white, 1, false );
            const char* state = !is_open( n ) ? "Nog op slot" : progress[n] & DONE ? "Gehaald" : "Nieuw";
            words( c, box.x + box.w / 2, box.y + box.h - 18, 14, state, progress[n] & DONE ? hex( 0xa8f08a ) : yellow, 1, false );
            if ( !narrow_map() && n < LAST && n % 3 == 1 ) words( c, box.x + box.w / 2, box.y - 29, 22, REGIONS_NL[n / 3], white, 1 );
        }
        if ( !narrow_map() ) {
            const Box last = card_box( LAST );
            words( c, last.x - 24, last.y + 38, 20, "Zoek de bloemen en holen", white, 2 );
            words( c, last.x + last.w + 24, last.y + 38, 20, "Wie woont er bij de toren?", white );
        }
        sound_button( c );
    }

    if ( now == Screen::Paused || now == Screen::Won || now == Screen::Lost ) {
        const Box box = panel_box();
        const float x = box.x + box.w / 2;
        panel( c, { box.x - 4, box.y - 4, box.w + 8, box.h + 8 }, hex( 0xffcf4a ), 26 );
        panel( c, box, hex( 0x173d4b ), 22 );

        if ( now == Screen::Paused ) {
            words( c, x, box.y + 34, 46, "Even pauze", white, 1 );
            words( c, x, box.y + 112, 22, "Lopen: pijltjes. Springen: spatie, lang is hoog.", white, 1, false );
            words( c, x, box.y + 144, 22, "Tong: X, na een cactusvrucht.", white, 1, false );
            words( c, x, box.y + 176, 22, "Een hol in: pijltje omlaag. Geluid: M.", white, 1, false );
            button( c, choice( 0 ), "Verder", true );
            button( c, choice( 1 ), "Kaart", false );
            sound_button( c );
        } else if ( now == Screen::Won ) {
            const int flowers = int( play.flowers & 1 ) + int( play.flowers >> 1 & 1 ) + int( play.flowers >> 2 & 1 );
            words( c, x, box.y + 30, 50, flowers == FLOWERS ? "Dushi!" : "Gehaald!", yellow, 1 );
            std::snprintf( text, sizeof( text ), "%d mango's, %d van de 3 bloemen", play.mangoes, flowers );
            words( c, x, box.y + 112, 24, text, white, 1, false );
            const unsigned seconds = play.steps / STEPS_PER_SECOND;
            std::snprintf( text, sizeof( text ), "Tijd %u:%02u", seconds / 60, seconds % 60 );
            words( c, x, box.y + 146, 24, text, white, 1, false );
            words( c, x, box.y + 184, 18, failed_to_save ? "Bewaren lukte niet" : "Bewaard", failed_to_save ? hex( 0xff9f8a ) : hex( 0xa8f08a ), 1, false );
            button( c, choice( 0 ), "Verder", true );
            button( c, choice( 1 ), "Nog een keer", false );
        } else {
            words( c, x, box.y + 34, 46, "Oei!", yellow, 1 );
            words( c, x, box.y + 118, 24, "De hartjes zijn op.", white, 1, false );
            words( c, x, box.y + 150, 24, "Yuana wil het nog een keer proberen.", white, 1, false );
            button( c, choice( 0 ), "Nog een keer", true );
            button( c, choice( 1 ), "Kaart", false );
        }
    }

    if ( now == Screen::Ending ) {
        int flowers = 0;
        for ( const auto value : progress ) flowers += ( value & 1 ) + ( value >> 1 & 1 ) + ( value >> 2 & 1 );
        words( c, wide() / 2, 74, 58, "Masha danki!", yellow, 1 );
        words( c, wide() / 2, 152, 28, "Yuana is bij de vuurtoren.", white, 1 );
        const int gold = int( std::count_if( progress, progress + LEVELS, []( uint8_t value ) { return ( value & GOLD ) != 0; } ) );
        if ( flowers == LEVELS * FLOWERS && gold == LAST ) std::snprintf( text, sizeof( text ), "Alles gevonden. Wat een kampioen!" );
        else std::snprintf( text, sizeof( text ), "%d van de %d bloemen, %d van de %d gouden mango's", flowers, LEVELS * FLOWERS, gold, LAST );
        words( c, wide() / 2, 192, 24, text, white, 1 );
        if ( since > 90 && since / 32 % 4 ) words( c, wide() / 2, 236, 22, "Tik of druk op spatie", yellow, 1 );
    }
}


// -- What a picture of time does.

void step_play( PocketOSAppContext& c, Hands hands, int steps ) {
    if ( hands.back || ( hands.tap && on_pause_button( hands.x, hands.y ) ) ) {
        sound.click();
        show( Screen::Paused );
        return;
    }

    if ( jump_waits && !hands.jump ) jump_waits = false;
    if ( jump_waits ) hands.jump = hands.jump_tap = false;
    const int before = play.power;

    for ( int i = 0; i < steps; ++i ) {
        // A tap that began and ended between two pictures still jumps, once.
        play.step( { hands.left, hands.right, hands.jump || ( hands.jump_tap && i == 0 ), hands.dig || ( hands.dig_tap && i == 0 ),
            hands.tongue || ( hands.tongue_tap && i == 0 ) } );
        view.step( play );
        sound.notice( play.events );
        ++since;
        if ( hint_steps && since > 150 ) --hint_steps;
        if ( play.events & Burrowed ) go_there();
        if ( play.power > before && play.power == Big ) say( "Groot! Kapotte blokken breken nu" );
        if ( play.power > before && play.power == LongTongue ) say( finger_buttons ? "Lange tong! Tik op de tong" : "Lange tong! Druk op X" );

        if ( play.state == State::Won ) {
            power = play.power;
            progress[number] |= uint8_t( DONE | play.flowers | ( play.gold ? GOLD : 0 ) );
            write_progress( c );
            show( Screen::Won );
            return;
        }
        if ( play.state == State::Lost ) {
            power = Small;
            show( Screen::Lost );
            return;
        }
    }
}

void step_menu( PocketOSAppContext& c, const Hands& hands, int steps ) {
    for ( int i = 0; i < steps; ++i ) {
        if ( now != Screen::Paused ) view.wait();
        ++since;
    }

    const bool has_sound_button = now == Screen::Title || now == Screen::Map || now == Screen::Paused;
    if ( has_sound_button && inside( sound_box(), hands ) ) {
        sound.mute( !sound.muted() );
        return;
    }

    if ( now == Screen::Title ) {
        if ( hands.go || hands.tap ) sound.click(), go_to_map();
        return;
    }

    if ( now == Screen::Map ) {
        const int before = chosen;
        if ( hands.back ) return open_title();
        if ( hands.less && chosen > 0 ) --chosen;
        if ( hands.more && chosen + 1 < LEVELS ) ++chosen;
        const int row = narrow_map() ? 3 : 6;
        if ( hands.up && chosen == LAST ) chosen = LAST - row / 2 - 1;
        else if ( hands.up && chosen >= row ) chosen -= row;
        else if ( hands.down && chosen < LAST ) chosen = std::min( chosen + row, LAST );
        bool go = hands.go;
        for ( int n = 0; n < LEVELS; ++n )
            if ( inside( card_box( n ), hands ) ) chosen = n, go = true;
        if ( chosen != before ) sound.click();
        if ( go && is_open( chosen ) ) begin( chosen );
        return;
    }

    if ( now == Screen::Ending ) {
        if ( since > 60 && ( hands.go || hands.back || hands.tap ) ) go_to_map();
        return;
    }

    // A panel with two buttons. Wait a moment: the jump button may still be down.
    if ( since < 20 && now != Screen::Paused ) return;
    const bool first = hands.go || inside( choice( 0 ), hands ), second = hands.back || inside( choice( 1 ), hands );
    if ( !first && !second ) return;
    sound.click();

    if ( now == Screen::Paused ) {
        // Escape goes back to the game; only the button leaves it.
        if ( first || hands.back ) show( Screen::Play ), since = 200;
        else go_to_map();
    } else if ( now == Screen::Won ) {
        if ( first && number + 1 == LEVELS ) show( Screen::Ending ), sound.tune( int( Theme::Beach ) );
        else if ( first ) chosen = number + 1, go_to_map();
        else if ( hands.back ) go_to_map();
        else begin( number );
    } else if ( first ) begin( number );
    else go_to_map();
    (void)c;
}

bool fits( int w, int h ) { return w >= 480 && w <= 1280 && h >= 270 && h <= 960 && h * 4 <= w * 3; }

// Old key presses do not count.
void forget_keys() {
    Keyboard::Event event;
    for ( int i = 0; keyboard && i < 64 && keyboard->read( event ); ++i ) {}
}

void init( PocketOSAppContext& c ) {
    c.set_core_mode( PocketOSCoreMode::NoBrakes );
    last_ms = c.millis();
    behind = 0;
    fingers_new = active = true;
    old_finger_count = 0;
    old_pad = ~0u; // Buttons that are down already do not count.
    streaming = false;
    read_progress( c );
    if ( now == Screen::Play ) show( Screen::Paused );
    if ( c.width() != screen_w || c.height() != screen_h ) {
        screen_w = c.width();
        screen_h = c.height();
        loading = 0;
        show( fits( screen_w, screen_h ) ? Screen::Loading : Screen::WrongSize );
    }
    set_music();
    forget_keys();
}

void leave( PocketOSAppContext& c ) {
    pause();
    c.stream_pcm( nullptr, nullptr );
    streaming = active = false;
    c.set_core_mode( PocketOSCoreMode::SleepyCore );
}

void update( PocketOSAppContext& c ) {
    c.invalidate();

    if ( now == Screen::WrongSize ) {
        c.clear( rgb565( hex( 0x173d4b ) ) );
        c.center_text( c.height() > c.width() ? "Draai het scherm: YUANA is breed" : "YUANA past niet op dit scherm", c.height() / 2 - 8, PocketOSTextSize::Small, 0xffff );
        return;
    }

    if ( now == Screen::Loading ) {
        // First the words, then the painting, one part per picture.
        c.clear( rgb565( hex( 0x2fa8e6 ) ) );
        c.center_text( "Yuana wordt wakker...", c.height() / 2 - 16, PocketOSTextSize::Normal, 0xffff );
        if ( loading == 2 ) {
            paint_figures( art, drawing_scale( screen_h ) );
            for ( World& world : art.world ) world.theme = -1;
        }
        if ( loading == 3 ) paint_cards( art );
        if ( loading == 4 ) open_title();
        ++loading;
        last_ms = c.millis();
        return;
    }

    // PocketOS refuses the stream while it is muted, so ask again.
    if ( !streaming && c.supports_stream_pcm() )
        streaming = c.stream_pcm( []( void*, int16_t* out, size_t frames ) { sound.fill( out, frames ); }, nullptr );

    // PULSE lies over the game: its taps and keys are not for us.
    if ( c.hidden() ) {
        pause();
        forget_keys();
        fingers_new = true;
        old_finger_count = 0;
        old_pad = ~0u;
        last_ms = c.millis();
        return;
    }

    const uint32_t ms = c.millis();
    behind += std::min<uint32_t>( ms - last_ms, 250 ) * STEPS_PER_SECOND;
    last_ms = ms;
    int steps = int( behind / 1000 );
    behind %= 1000;
    steps = std::min( steps, MOST_STEPS );

    static Hands waiting;
    Hands hands = read_hands( c );
    // A picture without a step keeps the taps for the next one.
    hands.jump_tap = hands.jump_tap || waiting.jump_tap;
    hands.dig_tap = hands.dig_tap || waiting.dig_tap;
    hands.tongue_tap = hands.tongue_tap || waiting.tongue_tap;
    waiting = {};
    if ( !steps ) waiting.jump_tap = hands.jump_tap, waiting.dig_tap = hands.dig_tap, waiting.tongue_tap = hands.tongue_tap;

    jump_down = hands.jump;
    if ( hands.mute ) sound.mute( !sound.muted() );
    if ( now == Screen::Play ) step_play( c, hands, steps );
    else step_menu( c, hands, steps );

    c.draw_rgb565_frame( uint16_t( screen_w ), uint16_t( screen_h ), draw_picture, nullptr, true );
    draw_words( c );
}

// Taps are read from the contacts; do not let PocketOS use them for something else.
bool event( PocketOSAppContext&, const PocketOSEvent& e ) { return e.type == PocketOSEventType::Tap; }

} // namespace


PocketOSApp descriptor() {
    return pocketos_app::make_descriptor( "YUANA", "Leguaantje op avontuur", pocket_os_app_icon( "FLAPPY" ), init, update,
        leave, event, nullptr, 0, nullptr, 0, 0x55eb, true, true,
        PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite );
}

void connect( const Touch* t, Keyboard* k, const Gamepad* g ) {
    touch = t;
    keyboard = k;
    gamepad = g;
}

void external_touch_deck( bool enabled ) { external_deck=enabled; if(enabled)finger_buttons=false; }

void pause() {
    if ( now == Screen::Play ) show( Screen::Paused );
    else if ( !active ) sound.pause( true );
}

bool is_control( int x, int y ) {
    if ( !active || now != Screen::Play ) return false;
    return y > screen_h - px( 224 ) || on_pause_button( x, y );
}

Screen screen() { return now; }
const Game& game() { return play; }
int level_number() { return number; }
unsigned saved_flowers( int n ) { return n >= 0 && n < LEVELS ? progress[n] & 7u : 0; }
bool finished( int n ) { return n >= 0 && n < LEVELS && ( progress[n] & DONE ); }
bool saved_gold( int n ) { return n >= 0 && n < LEVELS && ( progress[n] & GOLD ); }
bool open_level( int n ) { return n >= 0 && n < LEVELS && is_open( n ); }
bool save_failed() { return failed_to_save; }

} // namespace yuana
