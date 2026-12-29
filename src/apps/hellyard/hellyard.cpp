//
//  #   # #   #  ###  #     #   #  ###  ####  ####
//  #  #  ##  # #   # #     #   # #   # #   # #   #
//  ###   # # # ##### #     ##### ##### ####  #   #
//  #  #  #  ## #   # #     #   # #   # #  #  #   #
//  #   # #   # #   # ##### #   # #   # #   # ####
//
//  PocketOS Labs - HELLYARD - the app: menus, hands, and what stands over the picture
//

// Includes
#include "hellyard.h"
#include "apps/app_support.h"
#include "arena.h"
#include "heroes.h"
#include "rival.h"
#include "sound.h"
#include "view.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

namespace hellyard {

// Made from sounds.bin by tools/build_hellyard.py.
extern const uint64_t SOUND_BANK[];
extern const size_t SOUND_BANK_BYTES;

namespace {

// USB HID numbers of the keys.
enum Key : uint16_t {
    KeyA = 4, KeyD = 7, KeyE = 8, KeyF = 9, KeyG = 10, KeyM = 16, KeyP = 19, KeyQ = 20, KeyR = 21, KeyS = 22, KeyW = 26, Key1 = 30, Key4 = 33,
    KeyEnter = 40, KeyEscape = 41, KeySpace = 44, KeyRight = 79, KeyLeft = 80, KeyDown = 81, KeyUp = 82, KeyControl = 224
};

constexpr int MOST_FINGERS = 8, PCM_RATE = 44100;
constexpr float STICK = 62; // Units from the middle of the stick to its edge.
constexpr float FINGER_TURN = .00116f; // Radians for each unit of a drag, times the chosen speed.
constexpr float MOUSE_TURN = .00044f; // Radians for each pixel, times the chosen speed.
constexpr float PAD_TURN = .052f, KEY_TURN = .034f; // Radians in a step.
constexpr uint16_t WHITE = 0xffff, BLACK = 0, YELLOW = rgb( 0xffb52e ), RED = rgb( 0xff3b1f ), GREY = rgb( 0xb9b2b0 ), DARK = rgb( 0x120808 ), IRON = rgb( 0x2b2527 );
constexpr const char* WEAPON_NAMES[WEAPONS]{ "HAILSTORM", "RATTLER", "ROCKETS", "BOLT" };
constexpr const char* SKILL_NAMES[3]{ "EASY", "NORMAL", "BRUTAL" };

const Touch* touch = nullptr;
Keyboard* keyboard = nullptr;
const Gamepad* gamepad = nullptr;
Outside* outside = nullptr;

View view;
Sound sound;
std::unique_ptr<Ways> ways;
int ways_of = -1; // Of this field.
Fight alone; // Against the computer, and the fight behind the menus.
Link link;
Rival rival, other_rival;

Screen now = Screen::Title;
Kept keeps;
bool failed_to_save = false, streaming = false, active = false;
int screen_w = 0, screen_h = 0;
uint32_t last_ms = 0, behind = 0, since = 0, seeds = 1; // `since` counts steps on this screen.
bool two = false; // Two people; otherwise the computer.
bool by_finger = false; // Buttons on the screen are only for fingers.
bool by_arrows = false; // Aims with the arrow keys, without a mouse.
bool enter_shoots = false; // Pressed in the fight, not in the menu before it.
bool by_enter = false; // Shot with it in this fight.
float arrow_for = 0; // How long an arrow is down, in pictures.
bool shows = true; // The computer plays against itself, behind a menu.
int cast_of[2]{ Wrecker, Hangman }; // Who plays, but in a fight of two only you are known here.
bool for_two = false; // The choices are made for a fight against a friend.
Fight posed; // One hero who stands still to be looked at.
bool asked = false; // For another fight.
bool soon = false; // The fight begins when its field is there.
bool met = false; // The other one of a fight of two.
int waits = 0; // For how many steps nothing came from him.

// The field in the picture, and the one that is wanted.
int here = Refinery, wish = Refinery, question = 0;
bool opened = false, by_picture = false, taken = false, given = false;
uint32_t asked_at = 0;
constexpr uint32_t PATIENCE = 6000, PART_MS = 8; // How long a picture may take to come, and a part of our own painting.
int chosen = 0;

float yaw = 0, pitch = 0; // Where the player looks. The fight follows two steps later.
int weapon = Hailstorm, last_weapon = Hailstorm;
float orbit = 0, podium = 0; // Where the eye goes around, and the side from which the winner is seen.

// What was just hit, for the middle of the screen.
int hit_for = 0, news_for = 0, short_for = 0;
constexpr int LAST_LOOK = 150; // Steps between the last hit and the menu, in slow motion.
int hurt_for = 0;
V3 hurt_from; // Where the last damage came from.
bool sure = false; // Asked before a fight of two is left.
int damage = 0, run_now = 0, run_best = 0; // Numbers for the end.
uint32_t began = 0, ended = 0;
constexpr uint32_t LESSON_STEPS = 150;
bool hit_out = false;
std::string news;
uint16_t news_colour = WHITE;

float unit_px() { return float( std::min( screen_w, screen_h ) ) / 540; }
int px( float units ) { return int( std::lround( units * unit_px() ) ); }
float wide() { return float( screen_w ) / unit_px(); }
float high() { return float( screen_h ) / unit_px(); }
bool upright() { return screen_h > screen_w; }

const Fight& seen() { return two ? link.fight() : alone; }
int my() { return two ? link.me() : 0; }
int hero_at( int who ) { return !two ? cast_of[who & 1] : who == my() ? keeps.hero : link.other_hero() % HEROES; }
const HeroCard& card( int who ) { return HERO_CARDS[hero_at( who )]; }
bool twins() { return hero_at( 0 ) == hero_at( 1 ); } // Two people may choose the same one.
std::string called( int who ) { return twins() && who == my() ? "YOU" : card( who ).name; }
const Arena& ground() { return two ? link.arena() : field( here ); }
bool loading() { return wish != here; }
// Two people, but this device does not have their field yet.
bool lost_ground() { return two && ground().field != here; }
bool in_fight() { return now == Screen::Fight || ( two && now == Screen::Paused ); }


// -- What is kept: 'K', 'H', version, sound and field, speed, skill and hero, three times two bytes, sum.

uint8_t sum_of( const uint8_t* bytes, size_t count ) {
    uint8_t sum = 7;
    for ( size_t i = 0; i < count; ++i ) sum = uint8_t( sum * 31 + bytes[i] );
    return sum;
}

Kept read_kept( PocketOSAppContext& c ) {
    uint8_t b[SAVE_BYTES + 1]{};
    size_t size = 0;
    if ( !c.read_file( SAVE_FILE, b, sizeof( b ), size ) || size != SAVE_BYTES || b[0] != 'K' || b[1] != 'H' || b[2] != 1 || sum_of( b, size - 1 ) != b[size - 1] ) return {};
    Kept k;
    k.sound = uint8_t( std::min<int>( b[3] & 3, 2 ) ), k.by_itself = !( b[3] & 4 ), k.field = uint8_t( ( b[3] >> 4 ) % FIELDS ), k.speed = uint8_t( std::clamp<int>( b[4], 1, 9 ) ), k.skill = uint8_t( std::min<int>( b[5] & 15, 2 ) ), k.hero = uint8_t( ( b[5] >> 4 ) % HEROES );
    for ( int i = 0; i < 3; ++i ) k.won[i] = uint16_t( b[6 + i * 2] | b[7 + i * 2] << 8 );
    return k;
}

void write_kept( PocketOSAppContext& c ) {
    uint8_t b[SAVE_BYTES]{ 'K', 'H', 1, uint8_t( keeps.sound | ( keeps.by_itself ? 0 : 4 ) | keeps.field << 4 ), keeps.speed, uint8_t( keeps.skill | keeps.hero << 4 ) };
    for ( int i = 0; i < 3; ++i ) b[6 + i * 2] = uint8_t( keeps.won[i] ), b[7 + i * 2] = uint8_t( keeps.won[i] >> 8 );
    b[SAVE_BYTES - 1] = sum_of( b, SAVE_BYTES - 1 );
    failed_to_save = !c.write_file( SAVE_FILE, b, sizeof( b ) );
}


// -- From one screen to the next.

void loudness() { sound.music( keeps.sound ? 0 : in_fight() ? .34f : .5f ); }

void show( Screen next ) {
    now = next;
    since = 0, chosen = 0, sure = soon = false;
    view.praise( -1 );
    sound.pause( now == Screen::WrongSize || ( now == Screen::Paused && !two ) );
    loudness();
}

void click() { sound.play( Cue::Ping1, .35f, 0, .7f ); }

void tell( const std::string& text, uint16_t colour, int steps = 110 ) { news = text, news_colour = colour, news_for = steps; }

void look_like( const Fighter& f ) { yaw = float( f.yaw ) * RADIANS, pitch = 0; }

void cast() { view.cast( hero_at( 0 ), hero_at( 1 ) ), sound.cast( hero_at( 0 ), hero_at( 1 ) ); }

// The computer is somebody else than you.
void meet_other() { cast_of[0] = keeps.hero, cast_of[1] = ( keeps.hero + 1 + int( ( ++seeds * 2654435761u >> 16 ) % ( HEROES - 1 ) ) ) % HEROES; }

void fresh_fight() {
    cast();
    view.start( seen(), my() );
    sound.start( ++seeds * 7919u, my() );
    look_like( seen().fighters[size_t( my() )] );
    weapon = last_weapon = Hailstorm;
    hit_for = short_for = news_for = hurt_for = 0;
    by_enter = false, damage = run_now = run_best = 0, began = seen().steps;
    asked = false;
}

// -- The field. It comes while the menu goes on.

const Ways& paths() {
    if ( ways_of != here ) ways = std::make_unique<Ways>( field( here ) ), ways_of = here;
    return *ways;
}

void want( int number ) {
    if ( number == wish ) return;
    wish = number, ++question, taken = given = false, asked_at = last_ms;
    loading() ? view.next( field( wish ) ) : view.forget();
}

// Two computers fight behind the menus.
void open_show() {
    two = false, shows = true;
    meet_other(), cast();
    alone.start( field( here ), ++seeds );
    rival.start( field( here ), paths(), 1, SKILLS[1], seeds + 1 );
    other_rival.start( field( here ), paths(), 0, SKILLS[2], seeds + 2 );
    view.start( alone, 0 );
}

void stop_link() {
    link.close();
    if ( outside ) outside->want_link( false );
    two = false;
}

void open_title() {
    stop_link();
    if ( !shows ) open_show();
    show( Screen::Title );
}

// The one you may become, close by.
void pose() {
    static constexpr uint8_t HOLDS[HEROES]{ Hailstorm, Rattler, Bolt, Rocket };
    posed.start( field( here ), 1 );
    Fighter& f = posed.fighters[0];
    f.weapon = HOLDS[keeps.hero], f.yaw = uint16_t( f.yaw + 32768 ), f.pitch = -500, f.safe = 0, f.ammo[Rocket] = 1;
    posed.fighters[1].out = 1;
    posed.fighters[1].at.y = -9000;
    view.cast( keeps.hero, keeps.hero ), view.start( posed, 0 ), view.praise( 0 );
}

void choose_hero( int hero ) {
    if ( hero != keeps.hero ) keeps.hero = uint8_t( hero ), pose(), sound.present( hero );
}

void open_heroes() { show( Screen::Hero ), chosen = keeps.hero, pose(), sound.present( keeps.hero ); }

void open_fields() {
    show( Screen::Field ), chosen = keeps.field;
    open_show();
    want( keeps.field );
}

// A part of the work, when there is any.
void load_field() {
    if ( !loading() || ( by_picture && !given && ( taken || last_ms - asked_at < PATIENCE ) ) ) return;
    given = true; // From here on it is ours.
    // The clock of the device may stand still during a picture, so not that one.
    using Clock = std::chrono::steady_clock;
    for ( const auto from = Clock::now(); view.more_next() < 100; )
        if ( Clock::now() - from >= std::chrono::milliseconds( PART_MS ) ) return;
    here = wish;
    if ( two ) return;
    if ( now == Screen::Hero ) pose();
    else if ( shows ) open_show();
}

void begin_alone() {
    two = shows = false;
    alone.start( field( here ), ++seeds );
    rival.start( field( here ), paths(), 1, SKILLS[keeps.skill], seeds );
    fresh_fight();
    show( Screen::Fight );
}

void begin_together( int number ) {
    two = true, shows = false;
    met = false, waits = 0;
    link.open( field( here ), number, ( last_ms * 2654435761u ) ^ ( seeds << 20 ), keeps.hero, here, field );
    fresh_fight();
    show( Screen::Fight );
}


// -- Menus. Every screen is a list of buttons.

struct Box { float x, y, w, h; };
enum class Does : uint8_t { Hero0, Hero1, Hero2, Hero3, Field0, Field1, Field2, Field3, Field4, Chosen, Computer, Together, Skill0, Skill1, Skill2, Back, Go, Quit, Again, Noise, Slower, Faster, Itself };
struct Choice { Box box; std::string text; Does does; bool main; };

const char* noise_name() { return keeps.sound == 0 ? "SOUND: ALL" : keeps.sound == 1 ? "SOUND: NO MUSIC" : "SOUND: OFF"; }

// At the side of the hero, or under him.
Box hero_list() { return upright() ? Box{ 40, high() - 430, wide() - 80, 410 } : Box{ 36, 108, std::min( 330.f, wide() * .38f ), 420 }; }

std::vector<Choice> choices() {
    std::vector<Choice> list;
    const float middle = wide() / 2, w = std::min( 420.f, wide() - 60 );
    const auto column = [&]( float y, std::initializer_list<std::pair<std::string, Does>> rows ) {
        for ( const auto& row : rows ) list.push_back( { { middle - w / 2, y, w, 58 }, row.first, row.second, list.empty() } ), y += 70;
    };
    const float top = upright() ? high() * .46f : 262;
    char text[48];
    switch ( now ) {
    case Screen::Title: column( top, { { "FIGHT THE COMPUTER", Does::Computer }, { "FIGHT A FRIEND", Does::Together }, { noise_name(), Does::Noise } } ); break;
    case Screen::Level: {
        const auto name = [&]( int i ) {
            if ( keeps.won[i] ) std::snprintf( text, sizeof( text ), "%s (%u WON)", SKILL_NAMES[i], unsigned( keeps.won[i] ) );
            else std::snprintf( text, sizeof( text ), "%s", SKILL_NAMES[i] );
            return std::string( text );
        };
        column( top - 30, { { name( 0 ), Does::Skill0 }, { name( 1 ), Does::Skill1 }, { name( 2 ), Does::Skill2 }, { "BACK", Does::Back } } );
        break;
    }
    case Screen::Hero: {
        const Box b = hero_list();
        const float each = b.h / float( HEROES + 2 );
        for ( int i = 0; i < HEROES + 2; ++i ) list.push_back( { { b.x, b.y + each * float( i ), b.w, each - 10 }, i < HEROES ? HERO_CARDS[i].name : i == HEROES ? std::string( "TAKE " ) + HERO_CARDS[keeps.hero].him : "BACK", i < HEROES ? Does( i ) : i == HEROES ? Does::Chosen : Does::Back, !i } );
        break;
    }
    case Screen::Field: {
        const Box b = hero_list();
        const float each = b.h / float( FIELDS + 2 );
        for ( int i = 0; i < FIELDS + 2; ++i ) list.push_back( { { b.x, b.y + each * float( i ), b.w, each - 9 }, i < FIELDS ? FIELD_NAMES[i] : i == FIELDS ? "FIGHT HERE" : "BACK", i < FIELDS ? Does( int( Does::Field0 ) + i ) : i == FIELDS ? Does::Chosen : Does::Back, !i } );
        break;
    }
    case Screen::Invite: column( high() - 84, { { "BACK", Does::Back } } ); break;
    case Screen::Paused:
        if ( by_finger ) {
            // One button more: a thumb may leave the shooting to the game.
            const auto row = [&]( int i, float x, float w_of, const std::string& name, Does does ) { list.push_back( { { x, top - 46 + 62 * float( i ), w_of, 54 }, name, does, !i } ); };
            const float left = middle - w / 2;
            row( 0, left, w, "GO ON", Does::Go ), row( 1, left, w, noise_name(), Does::Noise ), row( 2, left, w, keeps.by_itself ? "AUTO FIRE: ON" : "AUTO FIRE: OFF", Does::Itself );
            row( 3, left, 72, "-", Does::Slower ), row( 3, left + w - 72, 72, "+", Does::Faster );
            row( 4, left, w, sure ? "SURE? THIS ENDS THE FIGHT" : "QUIT", Does::Quit );
            break;
        }
        column( top - 40, { { "GO ON", Does::Go }, { noise_name(), Does::Noise } } );
        std::snprintf( text, sizeof( text ), "AIMING: %d", int( keeps.speed ) );
        list.push_back( { { middle - w / 2, top + 100, 72, 58 }, "-", Does::Slower, false } );
        list.push_back( { { middle + w / 2 - 72, top + 100, 72, 58 }, "+", Does::Faster, false } );
        list.push_back( { { middle - w / 2, top + 170, w, 58 }, sure ? "SURE? THIS ENDS THE FIGHT" : "QUIT", Does::Quit, false } );
        break;
    case Screen::Won: column( high() - 160, { { two && asked ? "WAITING FOR THE OTHER..." : "AGAIN", Does::Again }, { "QUIT", Does::Quit } } ); break;
    case Screen::Alone: column( top + 40, { { "BACK", Does::Back } } ); break;
    default: break;
    }
    return list;
}

void act( PocketOSAppContext& c, Does does ) {
    click();
    switch ( does ) {
    case Does::Hero0: case Does::Hero1: case Does::Hero2: case Does::Hero3:
        // Once to look at him, once more to take him.
        if ( int( does ) != keeps.hero ) choose_hero( chosen = int( does ) );
        else act( c, Does::Chosen );
        break;
    case Does::Field0: case Does::Field1: case Does::Field2: case Does::Field3: case Does::Field4:
        if ( const int one = int( does ) - int( Does::Field0 ); one != keeps.field ) keeps.field = uint8_t( chosen = one ), want( one );
        else act( c, Does::Chosen );
        break;
    case Does::Chosen:
        write_kept( c );
        if ( now == Screen::Hero ) {
            open_fields();
            break;
        }
        if ( !for_two ) show( Screen::Level ), chosen = keeps.skill;
        else {
            show( Screen::Invite );
            if ( outside && outside->can_link() ) outside->want_link( true );
        }
        break;
    case Does::Computer: case Does::Together: for_two = does == Does::Together, open_heroes(); break;
    case Does::Skill0: case Does::Skill1: case Does::Skill2:
        keeps.skill = uint8_t( int( does ) - int( Does::Skill0 ) );
        write_kept( c );
        if ( loading() ) soon = true;
        else begin_alone();
        break;
    case Does::Quit:
        if ( two && now == Screen::Paused && !sure ) sure = true;
        else open_title();
        break;
    case Does::Back:
        if ( now == Screen::Hero ) open_show();
        if ( now == Screen::Level || now == Screen::Invite ) stop_link(), open_fields();
        else if ( now == Screen::Field ) open_heroes();
        else open_title();
        break;
    case Does::Go: show( Screen::Fight ), since = 999; break;
    case Does::Again: two ? void( asked = true ) : begin_alone(); break;
    case Does::Noise: keeps.sound = uint8_t( ( keeps.sound + 1 ) % 3 ), loudness(), write_kept( c ); break;
    case Does::Itself: keeps.by_itself = !keeps.by_itself, write_kept( c ); break;
    case Does::Slower: case Does::Faster: keeps.speed = uint8_t( std::clamp( keeps.speed + ( does == Does::Faster ? 1 : -1 ), 1, 9 ) ), write_kept( c ); break;
    }
}


// -- Hands.

// One finger, and what it holds since it came down.
struct Finger {
    enum Role : uint8_t { Nothing, Walks, Looks, Fires, Jumps, Throws };
    uint32_t id = 0;
    bool there = false, seen = false;
    Role role = Nothing;
    float from_x = 0, from_y = 0, x = 0, y = 0;
};
Finger fingers[MOST_FINGERS];
uint32_t old_pad = 0;
bool hands_new = true;

struct Input {
    float side = 0, ahead = 0, turn = 0, tilt = 0; // Up to 1; turn and tilt are held.
    float now_turn = 0, now_tilt = 0; // Radians, at once.
    uint8_t buttons = 0;
    int next = 0, pick = -1; // Weapons.
    int menu = 0, across = 0; // A row down, a button to the right.
    bool go = false, back = false, noise = false, tap = false, helps = false; // `helps`: thumbs aim a little less precisely than a mouse.
    float x = 0, y = 0;
};

Box fire_box() { return { wide() - 158, high() - 172, 124, 124 }; }
Box jump_box() { return { wide() - 256, high() - 104, 84, 84 }; }
Box throw_box() { return { wide() - 112, high() - 268, 76, 76 }; }
Box pause_box() { return { wide() - 68, 14, 54, 54 }; }
Box slot_box( int i ) {
    const float w = 84, y = upright() ? 130 : high() - 62;
    return { wide() / 2 - 2 * w + float( i ) * w + 3, y, w - 6, 50 };
}
bool on( const Box& b, float x, float y, float more = 0 ) { return x >= b.x - more && x < b.x + b.w + more && y >= b.y - more && y < b.y + b.h + more; }

void touch_down( Finger& f, Input& in ) {
    in.tap = true, in.x = f.x, in.y = f.y;
    // From the menu on, so that a fight begins with the right words. The pause may not move under a finger.
    if ( now != Screen::Paused ) by_finger = true;
    if ( now != Screen::Fight ) return;
    if ( on( pause_box(), f.x, f.y, 10 ) ) {
        in.back = true;
        return;
    }
    for ( int i = 0; i < WEAPONS; ++i )
        if ( on( slot_box( i ), f.x, f.y, 3 ) ) {
            in.pick = i;
            return;
        }
    const bool walks = std::any_of( std::begin( fingers ), std::end( fingers ), []( const Finger& one ) { return one.there && one.role == Finger::Walks; } );
    f.role = on( fire_box(), f.x, f.y, 8 ) ? Finger::Fires : on( jump_box(), f.x, f.y, 8 ) ? Finger::Jumps : on( throw_box(), f.x, f.y, 8 ) ? Finger::Throws : f.x < wide() * .45f && !walks ? Finger::Walks : Finger::Looks;
}

void read_touch( PocketOSAppContext& c, Input& in ) {
    Touch::Contact contacts[MOST_FINGERS]{};
    int count = 0;
    if ( touch ) count = int( std::min<uint32_t>( touch->get( contacts, MOST_FINGERS ), MOST_FINGERS ) );
    else if ( c.service_bool( "INPUT", "touching" ) ) contacts[0] = { 1, c.service_int( "INPUT", "x" ), c.service_int( "INPUT", "y" ) }, count = 1;

    for ( Finger& f : fingers ) f.seen = false;
    for ( int i = 0; i < count; ++i ) {
        const float x = float( contacts[i].x ) / unit_px(), y = float( contacts[i].y ) / unit_px();
        Finger* f = std::find_if( std::begin( fingers ), std::end( fingers ), [&]( const Finger& one ) { return one.there && one.id == uint32_t( contacts[i].id ); } );
        if ( f != std::end( fingers ) ) {
            f->seen = true;
            // The finger that shoots or jumps turns too.
            if ( f->role >= Finger::Looks ) in.now_turn += ( x - f->x ) * FINGER_TURN * float( keeps.speed ), in.now_tilt -= ( y - f->y ) * FINGER_TURN * float( keeps.speed );
            f->x = x, f->y = y;
            continue;
        }
        f = std::find_if( std::begin( fingers ), std::end( fingers ), []( const Finger& one ) { return !one.there; } );
        if ( f == std::end( fingers ) ) continue;
        *f = Finger();
        f->id = uint32_t( contacts[i].id ), f->there = f->seen = true;
        f->x = f->from_x = x, f->y = f->from_y = y;
        if ( !hands_new ) touch_down( *f, in ); // A finger from before the app does nothing.
    }
    for ( Finger& f : fingers ) {
        f.there = f.there && f.seen;
        if ( !f.there || now != Screen::Fight ) continue;
        in.helps = in.helps || f.role != Finger::Nothing;
        if ( f.role == Finger::Fires ) in.buttons |= Fire;
        if ( f.role == Finger::Jumps ) in.buttons |= Jump;
        if ( f.role == Finger::Throws ) in.buttons |= Throw;
        if ( f.role != Finger::Walks ) continue;
        float dx = f.x - f.from_x, dy = f.from_y - f.y;
        const float far = std::hypot( dx, dy );
        // The middle comes along with a thumb that goes too far, so that turning back works at once.
        if ( far > STICK ) f.from_x += dx * ( 1 - STICK / far ), f.from_y -= dy * ( 1 - STICK / far ), dx *= STICK / far, dy *= STICK / far;
        if ( far > 8 ) in.side = dx / STICK, in.ahead = dy / STICK;
    }
}

void read_keys( Input& in ) {
    // Over a fight only the arrows and Enter: the other keys may still be down from walking and jumping.
    const bool calm = !in_fight() && now != Screen::Paused && now != Screen::Won;
    Keyboard::Event event;
    for ( int i = 0; keyboard && i < 64 && keyboard->read( event ); ++i ) {
        if ( !event.pressed || hands_new ) continue;
        by_finger = false;
        if ( event.key >= Key1 && event.key <= Key4 ) in.pick = event.key - Key1;
        switch ( event.key ) {
        case KeyEnter:
            // It shoots too: the last shot may not press a button of the menu that follows.
            in.go = !( by_enter && ( now == Screen::Won || now == Screen::Alone ) && since < 75 );
            enter_shoots = now == Screen::Fight, by_enter = by_enter || enter_shoots;
            break;
        case KeySpace: in.go = calm, in.buttons |= Jump; break;
        case KeyEscape: case KeyP: in.back = true; break;
        case KeyM: in.noise = true; break;
        case KeyE: in.next = 1; break;
        case KeyQ: in.pick = last_weapon; break;
        case KeyG: case KeyF: in.buttons |= Throw; break;
        case KeyControl: in.buttons |= Fire; break;
        case KeyUp: in.menu = -1; break;
        case KeyW: in.menu = calm ? -1 : 0; break;
        case KeyDown: in.menu = 1; break;
        case KeyS: in.menu = calm ? 1 : 0; break;
        case KeyLeft: in.across = -1; break;
        case KeyRight: in.across = 1; break;
        default: break;
        }
    }
    if ( !keyboard ) return;
    const auto held = [&]( Key key ) { return keyboard->is_down( key ) ? 1.f : 0.f; };
    in.side += held( KeyD ) - held( KeyA ), in.ahead += held( KeyW ) - held( KeyS );
    // A tap turns a little, holding turns fast.
    const float turn = held( KeyRight ) - held( KeyLeft ), tilt = held( KeyUp ) - held( KeyDown );
    arrow_for = turn != 0 || tilt != 0 ? arrow_for + 1 : 0;
    const float fast = std::min( 1.f, .3f + arrow_for * .05f );
    in.turn += turn * fast, in.tilt += tilt * fast;
    if ( arrow_for > 0 && now == Screen::Fight && !hands_new ) by_arrows = true;
    if ( keyboard->is_down( KeySpace ) ) in.buttons |= Jump;
    if ( keyboard->is_down( KeyG ) || keyboard->is_down( KeyF ) ) in.buttons |= Throw;
    enter_shoots = enter_shoots && keyboard->is_down( KeyEnter );
    if ( keyboard->is_down( KeyControl ) || enter_shoots ) in.buttons |= Fire;
}

float curve( int value ) { // Slow around the middle, for aiming.
    const float v = float( value ) / 32767, far = std::max( 0.f, ( std::fabs( v ) - .14f ) / .86f );
    return ( v < 0 ? -1.f : 1.f ) * far * ( .35f + .65f * far );
}

void read_pad( Input& in ) {
    Gamepad::State pad{};
    if ( !gamepad || !gamepad->get( pad ) ) {
        old_pad = 0;
        return;
    }
    const uint32_t fresh = hands_new ? 0 : pad.buttons & ~old_pad;
    old_pad = pad.buttons;
    const auto walk = []( int v ) { return std::abs( v ) > 6000 ? float( v ) / 32767 : 0.f; };
    in.side += walk( pad.left_x ), in.ahead += walk( pad.left_y );
    in.turn += curve( pad.right_x ) * PAD_TURN / KEY_TURN, in.tilt += curve( pad.right_y ) * PAD_TURN / KEY_TURN * .7f;
    in.helps = in.helps || pad.buttons || pad.left_x || pad.right_x;
    if ( fresh ) by_finger = false;
    if ( pad.right_trigger > 20000 || ( pad.buttons & Gamepad::R1 ) ) in.buttons |= Fire;
    if ( pad.left_trigger > 20000 || ( pad.buttons & Gamepad::L1 ) ) in.buttons |= Throw;
    if ( pad.buttons & Gamepad::A ) in.buttons |= Jump;
    if ( fresh & ( Gamepad::Y | Gamepad::Right ) ) in.next = 1;
    if ( fresh & ( Gamepad::X | Gamepad::Left ) ) in.next = -1;
    if ( fresh & Gamepad::Left ) in.across = -1;
    if ( fresh & Gamepad::Right ) in.across = 1;
    if ( fresh & Gamepad::Up ) in.menu = -1;
    if ( fresh & Gamepad::Down ) in.menu = 1;
    if ( fresh & Gamepad::A ) in.go = true;
    if ( fresh & Gamepad::Start ) in.back = true;
    if ( ( fresh & Gamepad::B ) && now != Screen::Fight ) in.back = true;
}

void read_mouse( Input& in ) {
    if ( !outside ) return;
    const Outside::Moved m = outside->mouse();
    if ( !m.there || now != Screen::Fight || hands_new ) return;
    by_finger = false;
    if ( m.x || m.y ) by_arrows = false;
    in.now_turn += float( m.x ) * MOUSE_TURN * float( keeps.speed ), in.now_tilt -= float( m.y ) * MOUSE_TURN * float( keeps.speed );
    if ( m.left ) in.buttons |= Fire;
    if ( m.right ) in.buttons |= Throw;
    if ( m.wheel ) in.next = m.wheel > 0 ? 1 : -1;
}

Input read_input( PocketOSAppContext& c ) {
    Input in;
    read_touch( c, in ), read_keys( in ), read_pad( in ), read_mouse( in );
    hands_new = false;
    return in;
}

void forget_hands() {
    Keyboard::Event event;
    for ( int i = 0; keyboard && i < 64 && keyboard->read( event ); ++i ) {}
    for ( Finger& f : fingers ) f.there = false;
    if ( outside ) outside->mouse();
    hands_new = true;
    old_pad = ~0u;
}


// -- The fight.

bool can_shoot( const Fighter& f, int kind ) { return kind == Hailstorm || f.ammo[kind] > 0; }

void take( int kind ) {
    if ( kind == weapon ) return;
    last_weapon = weapon, weapon = kind;
}

void pick_weapon( const Input& in ) {
    const Fighter& f = seen().fighters[size_t( my() )];
    if ( in.pick >= 0 && in.pick < WEAPONS ) can_shoot( f, in.pick ) ? take( in.pick ) : tell( std::string( WEAPON_NAMES[in.pick] ) + " IS EMPTY", GREY, 50 );
    for ( int i = 1, kind = weapon; in.next && i < WEAPONS; ++i ) {
        kind = ( kind + in.next + WEAPONS ) % WEAPONS;
        if ( !can_shoot( f, kind ) ) continue;
        take( kind );
        break;
    }
    // Empty: back to the one that never is.
    if ( !f.out && f.weapon == weapon && !f.wait && !can_shoot( f, weapon ) ) take( Hailstorm );
}

// A thumb close to the other one is drawn a little towards him.
void help_aim( const Fight& f ) {
    const Fighter &a = f.fighters[size_t( my() )], &b = f.fighters[size_t( 1 - my() )];
    if ( a.out || b.out ) return;
    const Spot eyes{ a.at.x, a.at.y + EYES, a.at.z }, chest{ b.at.x, b.at.y + 1100, b.at.z };
    const V3 to = metres( chest ) - metres( eyes );
    const float flat = std::hypot( to.x, to.z ), way = std::remainder( std::atan2( to.x, to.z ) - yaw, 6.2831853f ), up = std::atan2( to.y, flat ) - pitch;
    if ( std::fabs( way ) > .16f || std::fabs( up ) > .22f || first_solid( ground(), eyes, chest ) != CLEAR ) return;
    yaw += way * .075f, pitch += up * .06f;
}

// A thumb on glass can not follow somebody who runs, and arrow keys can not either. So they point roughly, and the
// game does the rest: it draws to him, stays with him, and shoots when it would hit.
void help_thumb( const Fight& f, Input& in, bool may_shoot ) {
    const Fighter &a = f.fighters[size_t( my() )], &b = f.fighters[size_t( 1 - my() )];
    if ( a.out || b.out ) return;
    const Spot eyes{ a.at.x, a.at.y + EYES, a.at.z }, chest{ b.at.x, b.at.y + 1100, b.at.z };
    if ( first_solid( ground(), eyes, chest ) != CLEAR ) return;
    V3 goal = metres( chest );
    const float away = size_of( goal - metres( eyes ) );
    if ( weapon == Rocket ) goal += metres( Spot{ b.speed.x, 0, b.speed.z } ) * ( away / .55f ); // Where he will be.
    const V3 to = goal - metres( eyes );
    const float way = std::remainder( std::atan2( to.x, to.z ) - yaw, 6.2831853f ), up = std::atan2( to.y, std::hypot( to.x, to.z ) ) - pitch;
    if ( std::fabs( way ) > .5f || std::fabs( up ) > .5f ) return;
    // Who swipes away from him wants to go away.
    const float turns = in.now_turn + in.turn * KEY_TURN;
    const bool leaves = std::fabs( turns ) > .012f && turns * way < 0;
    if ( !leaves ) {
        // He runs, and so do you: that part at once. The rest softly.
        const V3 moves = metres( Spot{ b.speed.x - a.speed.x, 0, b.speed.z - a.speed.z } );
        const float along = ( moves.x * to.z - moves.z * to.x ) / std::max( 1.f, to.x * to.x + to.z * to.z );
        yaw += way * .13f + std::clamp( along, -.04f, .04f ), pitch += up * .13f;
    }
    const float body = std::min( .3f, .42f / std::max( 1.f, away ) + .012f );
    if ( may_shoot && std::fabs( way ) < body && std::fabs( up ) < body * 1.8f && !b.safe && !( weapon == Rocket && away < 4 ) ) in.buttons |= Fire;
}

Hands hands_from( const Input& in, bool still ) {
    Hands h;
    h.yaw = uint16_t( int32_t( std::lround( std::remainder( yaw, 6.2831853f ) / RADIANS ) ) );
    h.pitch = int16_t( std::lround( pitch / RADIANS ) );
    h.weapon = uint8_t( weapon );
    if ( asked ) h.buttons = Again;
    if ( still ) return h;
    float side = in.side, ahead = in.ahead;
    const float far = std::hypot( side, ahead );
    if ( far > 1 ) side /= far, ahead /= far;
    h.side = int8_t( std::lround( side * 100 ) ), h.ahead = int8_t( std::lround( ahead * 100 ) );
    h.buttons |= in.buttons;
    return h;
}

void notice( PocketOSAppContext& c, const Fight& f, const Event* events, int count ) {
    const int mine = my();
    for ( int i = 0; i < count; ++i ) {
        const Event& e = events[i];
        switch ( e.what ) {
        case What::Hurt:
            if ( e.who != mine && e.kind == mine ) hit_for = 12, hit_out = false, damage += e.much;
            if ( e.who == mine ) {
                // From the explosion that did it, or else from the weapon of the other one.
                const Event* near = nullptr;
                for ( int k = 0; k < count; ++k )
                    if ( events[k].what == What::Blast && ( !near || distance( events[k].at, e.at ) < distance( near->at, e.at ) ) ) near = &events[k];
                if ( near && distance( near->at, e.at ) > 6000 ) near = nullptr;
                hurt_from = metres( near ? near->at : f.fighters[size_t( 1 - mine )].at );
                hurt_for = near || e.kind != mine ? 60 : 0;
            }
            break;
        case What::Out:
            if ( e.who != mine ) hit_for = 26, hit_out = true, run_best = std::max( run_best, ++run_now );
            else run_now = 0, hurt_for = 0;
            if ( e.kind == e.who ) tell( e.who == mine ? "YOU BLEW YOURSELF UP" : called( e.who ) + " BLEW " + card( e.who ).itself + " UP", e.who == mine ? RED : YELLOW );
            else tell( e.who == mine ? "YOU GOT WRECKED" : called( e.who ) + " GOT WRECKED", e.who == mine ? RED : YELLOW );
            break;
        case What::Back:
            if ( e.who == mine ) look_like( f.fighters[size_t( mine )] ), weapon = Hailstorm, last_weapon = Hailstorm;
            break;
        case What::Took: {
            static constexpr const char* NAMES[]{ "HEALTH", "ARMOUR", "BULLETS", "ROCKETS", "BOLTS", "DYNAMITE" };
            if ( e.who == mine ) tell( std::string( "+ " ) + NAMES[e.kind % 6], WHITE, 60 );
            break;
        }
        case What::Started:
            fresh_fight();
            if ( now == Screen::Won ) show( Screen::Fight );
            break;
        case What::Won:
            ended = ( f.steps - began ) / uint32_t( STEPS_PER_SECOND );
            if ( !two && e.who == mine && keeps.won[keeps.skill] < 65535 ) ++keeps.won[keeps.skill], write_kept( c );
            break;
        default: break;
        }
    }
}

float best_side( const Fighter& f );

// After the last hit the pieces fly at half speed. The fight itself stands still by then.
bool slow( size_t events ) { return short_for > 0 && now == Screen::Fight && !events && short_for % 2; }

// One step of the fight, with everything that comes with it.
void step_once( PocketOSAppContext& c, Input in, bool still ) {
    if ( !still ) {
        yaw += in.turn * KEY_TURN, pitch += in.tilt * KEY_TURN * .8f;
        if ( by_finger ) help_thumb( seen(), in, keeps.by_itself );
        else if ( by_arrows ) help_thumb( seen(), in, false );
        else if ( in.helps ) help_aim( seen() );
        pitch = std::clamp( pitch, -1.5f, 1.5f );
    }
    const uint16_t ear = uint16_t( int32_t( std::lround( std::remainder( yaw, 6.2831853f ) / RADIANS ) ) );
    const Hands mine = hands_from( in, still );
    hit_for = std::max( 0, hit_for - 1 ), hurt_for = std::max( 0, hurt_for - 1 ), news_for = std::max( 0, news_for - 1 );
    if ( two ) {
        waits = link.step( mine ) || link.state() != Link::State::Fighting ? 0 : waits + 1;
        uint8_t packet[MOST_PACKET];
        const size_t size = link.send( packet, sizeof( packet ) );
        if ( size && outside ) outside->send( packet, size );
        const std::vector<Event> fresh = link.fresh();
        if ( !slow( fresh.size() ) ) view.step( link.fight(), fresh.data(), int( fresh.size() ) );
        sound.step( link.fight(), fresh.data(), int( fresh.size() ), ear );
        notice( c, link.fight(), fresh.data(), int( fresh.size() ) );
    } else {
        const Hands both[2]{ mine, rival.think( alone ) };
        alone.step( ground(), both );
        if ( !slow( size_t( alone.event_count ) ) ) view.step( alone, alone.events.data(), alone.event_count );
        sound.step( alone, alone.events.data(), alone.event_count, ear );
        notice( c, alone, alone.events.data(), alone.event_count );
    }
    if ( seen().winner >= 0 && now != Screen::Won ) short_for = std::min( short_for + 1, LAST_LOOK );
    else short_for = 0;
    if ( short_for == LAST_LOOK ) show( Screen::Won ), asked = false, view.fire().start(), view.praise( seen().winner ), podium = best_side( seen().fighters[size_t( seen().winner )] ), orbit = 0; // First see how it ended.
    if ( now == Screen::Won && seen().winner >= 0 ) {
        const V3 at = metres( seen().fighters[size_t( seen().winner )].at );
        view.fire().light( at + V3{ 0, 3, 0 }, { .5f, .38f, .24f }, 6, 2 );
    }
}

void read_packets() {
    uint8_t packet[MOST_PACKET];
    for ( int i = 0; i < 64; ++i ) {
        const size_t size = outside->receive( packet, sizeof( packet ) );
        if ( !size ) return;
        link.receive( packet, size );
    }
}

void step_fight( PocketOSAppContext& c, const Input& in, int steps ) {
    if ( now == Screen::Fight ) {
        if ( in.back ) {
            click(), show( Screen::Paused );
            return;
        }
        yaw += in.now_turn, pitch = std::clamp( pitch + in.now_tilt, -1.5f, 1.5f );
        pick_weapon( in );
    }
    if ( two && outside ) read_packets();
    if ( two && link.state() == Link::State::Fighting ) {
        want( ground().field ); // Number 0 chose it.
        if ( !met && !lost_ground() ) met = true, fresh_fight();
    }
    if ( lost_ground() ) {
        // The other one waits, but he has to hear that somebody is still here.
        uint8_t packet[MOST_PACKET];
        const size_t size = link.send( packet, sizeof( packet ) );
        if ( size && outside ) outside->send( packet, size );
        since += uint32_t( steps );
    } else for ( int i = 0; i < steps; ++i ) ++since, step_once( c, in, now != Screen::Fight );
    if ( !two ) return;
    const Link::State state = link.state();
    if ( !outside || outside->linked() < 0 || state == Link::State::Lost || state == Link::State::Differs || state == Link::State::OtherVersion ) {
        news = state == Link::State::OtherVersion ? "The other player has a different version" : state == Link::State::Differs ? "The two fights went out of step" : "The connection is gone";
        stop_link();
        open_show();
        show( Screen::Alone );
    }
}

void step_show( int steps ) {
    for ( int i = 0; i < steps; ++i ) {
        ++since;
        if ( now == Screen::Hero ) {
            view.step( posed, nullptr, 0 ), sound.step_quiet();
            view.fire().light( metres( posed.fighters[0].at ) + V3{ 0, 2.6f, 0 }, { .5f, .4f, .3f }, 6, 2 );
            continue;
        }
        const Hands both[2]{ other_rival.think( alone ), rival.think( alone ) };
        alone.step( ground(), both );
        view.step( alone, alone.events.data(), alone.event_count );
        sound.step_quiet();
        if ( alone.winner >= 0 ) open_show();
    }
}

void step_menu( PocketOSAppContext& c, const Input& in, int steps ) {
    if ( two || now == Screen::Won ) step_fight( c, in, steps );
    else if ( shows ) step_show( steps );
    else since += uint32_t( steps );
    orbit += float( steps ) * .0016f;
    if ( now == Screen::Fight || now == Screen::WrongSize ) return; // Another fight began.

    if ( now == Screen::Invite && outside && outside->linked() >= 0 ) {
        if ( outside->linked() == 1 ) want( here ); // The one who invites chooses the field.
        if ( loading() ) return;
        click(), begin_together( outside->linked() );
        return;
    }
    if ( soon && !loading() ) {
        begin_alone();
        return;
    }
    const std::vector<Choice> list = choices();
    if ( in.noise ) act( c, Does::Noise );
    if ( list.empty() || ( now == Screen::Won && since < 30 ) ) return;
    const int count = int( list.size() );
    if ( in.menu || in.across ) chosen += in.menu ? in.menu : in.across, sure = false;
    chosen = std::clamp( chosen, 0, count - 1 );
    if ( now == Screen::Hero && in.menu && chosen < HEROES ) choose_hero( chosen );
    if ( now == Screen::Field && in.menu && chosen < FIELDS ) keeps.field = uint8_t( chosen ), want( chosen );
    if ( in.back ) act( c, now == Screen::Paused ? Does::Go : Does::Back );
    else if ( in.go ) act( c, list[size_t( chosen )].does );
    else if ( in.tap )
        for ( const Choice& one : list )
            if ( on( one.box, in.x, in.y ) ) {
                act( c, one.does );
                break;
            }
}


// -- The picture. A slow device gets fewer points; the words stay sharp.

constexpr int DETAILS[]{ 100, 80, 65, 50 };
int detail_now = 0, slow_for = 0, fast_for = 0, try_after = 240;
float took = 16;
std::vector<uint16_t> small;
std::vector<Box> shades; // Darker places, for the words over them.
bool dimmed = false;

void judge_speed( uint32_t ms ) {
    if ( ms > 200 ) return; // Not a picture but a pause.
    took += ( float( ms ) - took ) * .08f;
    slow_for = took > 21 ? slow_for + 1 : 0, fast_for = took < 17.6f ? fast_for + 1 : 0;
    if ( slow_for > 45 && detail_now + 1 < int( std::size( DETAILS ) ) ) ++detail_now, slow_for = fast_for = 0, took = 16, try_after = std::min( try_after * 2, 7200 );
    if ( fast_for > try_after && detail_now > 0 ) --detail_now, fast_for = 0;
}

// Around a fight, but not through a wall.
Frame eye_around( V3 at, float turn, float far, float up ) {
    const auto spot = []( V3 v ) { return Spot{ int32_t( v.x * 1000 ), int32_t( v.y * 1000 ), int32_t( v.z * 1000 ) }; };
    const V3 way{ std::sin( turn ) * far, up, std::cos( turn ) * far };
    float t = float( std::min( first_solid( ground(), spot( at ), spot( at + way ) ), 65536 ) ) / 65536;
    const V3 eye = at + way * std::max( .12f, t - .06f ), to = unit( at - eye );
    return look( eye, std::atan2( to.x, to.z ), std::asin( to.y ) );
}

// The winner from the front, or from the side with the most room.
float best_side( const Fighter& f ) {
    const V3 at = metres( f.at ) + V3{ 0, 1.25f, 0 };
    float best = 0, most = -1;
    for ( const float off : { 0.f, .7f, -.7f, 1.4f, -1.4f, 2.2f, -2.2f, 3.1f } ) {
        float room = 9;
        for ( const float sway : { -.35f, 0.f, .35f } ) room = std::min( room, size_of( eye_around( at, float( f.yaw ) * RADIANS + off + sway, 3.4f, .5f ).at - at ) );
        if ( room > most + .3f ) most = room, best = float( f.yaw ) * RADIANS + off;
    }
    return best;
}

void draw_scene( uint16_t* pixels, int w, int h ) {
    const uint16_t y = uint16_t( int32_t( std::lround( std::remainder( yaw, 6.2831853f ) / RADIANS ) ) );
    if ( lost_ground() ) std::fill( pixels, pixels + size_t( w ) * size_t( h ), DARK );
    else if ( now == Screen::Hero ) {
        // At the free side of the picture.
        const Fighter& f = posed.fighters[0];
        const float turn = float( f.yaw ) * RADIANS + .12f + .3f * std::sin( float( since ) * .012f ), far = upright() ? 2.6f : 2.05f;
        const V3 at = metres( f.at ) + V3{ 0, upright() ? .8f : 1.12f, 0 }, eye = at + V3{ std::sin( turn ) * far, .22f, std::cos( turn ) * far }, to = unit( at - eye );
        view.draw_from( pixels, w, h, posed, look( eye, std::atan2( to.x, to.z ) - ( upright() ? 0.f : .27f ), std::asin( to.y ) ), .72f );
    } else if ( shows ) {
        const V3 eye{ std::sin( orbit ) * 17, 8.5f, std::cos( orbit ) * 17 }, to = unit( V3{ 0, 2.6f, 0 } - eye );
        view.draw_from( pixels, w, h, alone, look( eye, std::atan2( to.x, to.z ), std::asin( to.y ) ), upright() ? .9f : .7f );
    } else if ( now == Screen::Won ) {
        const Fight& f = seen();
        view.draw_from( pixels, w, h, f, eye_around( metres( f.fighters[size_t( std::max<int>( 0, f.winner ) )].at ) + V3{ 0, 1.05f, 0 }, podium + .35f * std::sin( orbit * 4 ), 3.4f, .5f ), .7f );
    } else if ( const Fight& f = seen(); f.fighters[size_t( my() )].out ) {
        // From behind the place where he fell, at the one who did it.
        const Fighter &fell = f.fighters[size_t( my() )], &other = f.fighters[size_t( 1 - my() )];
        const V3 at = metres( fell.at ) + V3{ 0, 1.3f, 0 }, goal = other.out ? at : metres( other.at ) + V3{ 0, 1.1f, 0 }, way = goal - at;
        const float turn = other.out || std::hypot( way.x, way.z ) < .5f ? yaw : std::atan2( way.x, way.z );
        Frame eye = eye_around( at, turn + 3.1415927f, 2.4f, 1.3f );
        const V3 to = unit( mix( at, goal, .8f ) - eye.at );
        view.draw_from( pixels, w, h, f, look( eye.at, std::atan2( to.x, to.z ), std::asin( to.y ) ) );
    } else view.draw( pixels, w, h, seen(), y, int16_t( std::lround( pitch / RADIANS ) ) );
}

void darken( uint16_t* pixels, int x0, int y0, int x1, int y1 ) {
    for ( int y = std::max( 0, y0 ); y < std::min( screen_h, y1 ); ++y )
        for ( uint16_t *p = pixels + y * screen_w + std::max( 0, x0 ), *end = pixels + y * screen_w + std::min( screen_w, x1 ); p < end; ++p ) *p = uint16_t( ( *p >> 1 & 0x7bef ) - ( *p >> 3 & 0x18e3 ) );
}

void redden( uint16_t* pixels, float much ) {
    const float rim = float( std::min( screen_w, screen_h ) ) * .3f;
    for ( int y = 0; y < screen_h; ++y ) {
        const float v = float( std::min( y, screen_h - 1 - y ) );
        for ( int x = 0; x < screen_w; ++x ) {
            const float near = std::min( v, float( std::min( x, screen_w - 1 - x ) ) );
            if ( near >= rim ) {
                x = std::max( x, screen_w - 1 - int( rim ) );
                continue;
            }
            const int k = int( ( 1 - near / rim ) * ( 1 - near / rim ) * much * 32 );
            uint16_t& p = pixels[size_t( y ) * size_t( screen_w ) + size_t( x )];
            const int r = p >> 11, g = p >> 5 & 63, b = p & 31;
            p = uint16_t( ( r + ( ( 29 - r ) * k >> 5 ) ) << 11 | ( g - ( g * k >> 5 ) ) << 5 | ( b - ( b * k >> 5 ) ) );
        }
    }
}

bool draw_picture( void*, uint16_t* pixels ) {
    const int part = DETAILS[detail_now], w = std::max( 160, screen_w * part / 100 ), h = std::max( 135, screen_h * part / 100 );
    if ( part == 100 ) draw_scene( pixels, screen_w, screen_h );
    else {
        small.resize( size_t( w ) * size_t( h ) );
        draw_scene( small.data(), w, h );
        static std::vector<int> column;
        column.resize( size_t( screen_w ) );
        for ( int x = 0; x < screen_w; ++x ) column[size_t( x )] = x * w / screen_w;
        for ( int y = 0, old = -1; y < screen_h; ++y ) {
            uint16_t* to = pixels + size_t( y ) * size_t( screen_w );
            const int row = y * h / screen_h;
            if ( row == old ) std::copy( to - screen_w, to, to );
            else {
                const uint16_t* from = small.data() + size_t( row ) * size_t( w );
                for ( int x = 0; x < screen_w; ++x ) to[x] = from[column[size_t( x )]];
            }
            old = row;
        }
    }
    const Fighter& f = seen().fighters[size_t( my() )];
    const float hurt = shows || now == Screen::Won ? 0 : std::max( view.hurt() * .8f, f.health < 30 && !f.out ? .22f + .1f * std::sin( float( since ) * .12f ) : 0.f );
    if ( hurt > .04f ) redden( pixels, hurt );
    if ( dimmed ) darken( pixels, 0, 0, screen_w, screen_h );
    for ( const Box& b : shades ) darken( pixels, px( b.x ), px( b.y ), px( b.x + b.w ), px( b.y + b.h ) );
    return true;
}


// -- Words over the picture.

constexpr PocketOSTextSize FONT = PocketOSTextSize::Normal;

// align: 0 begins at x, 1 has x in the middle, 2 ends at x.
void words( PocketOSAppContext& c, float x, float y, float size, const std::string& text, uint16_t colour, int align = 0, bool edge = true ) {
    int h = std::max( 9, px( size ) ), w = c.text_width_at_height( text.c_str(), FONT, h );
    const int room = screen_w - px( 20 );
    if ( w > room ) h = std::max( 8, h * room / w ), w = c.text_width_at_height( text.c_str(), FONT, h );
    const int left = px( x ) - ( align == 0 ? 0 : align == 1 ? w / 2 : w ), top = px( y );
    if ( edge ) c.text_at_height( left + std::max( 1, h / 14 ), top + std::max( 1, h / 12 ), FONT, h, DARK, text.c_str() );
    c.text_at_height( left, top, FONT, h, colour, text.c_str() );
}

void ring( PocketOSAppContext& c, float x, float y, float r, float thick, uint16_t colour ) {
    constexpr int PARTS = 26;
    const auto at = [&]( int i, float far, bool down ) {
        const float a = float( i % PARTS ) / PARTS * 6.2831853f;
        return down ? px( y + std::sin( a ) * far ) : px( x + std::cos( a ) * far );
    };
    for ( int i = 0; i < PARTS; ++i ) {
        const float in = r - thick;
        c.fill_triangle( at( i, r, false ), at( i, r, true ), at( i + 1, r, false ), at( i + 1, r, true ), at( i, in, false ), at( i, in, true ), colour );
        c.fill_triangle( at( i + 1, r, false ), at( i + 1, r, true ), at( i + 1, in, false ), at( i + 1, in, true ), at( i, in, false ), at( i, in, true ), colour );
    }
}

// The name of the game, in our own iron letters: slanted, burning at the top.
struct Plank { char letter; float p[8]; };
constexpr Plank PLANKS[]{
    { 'E', { 0, 0, 1.3f, 0, 1.3f, 6, 0, 6 } }, { 'E', { 0, 0, 3.8f, 0, 3.8f, 1.2f, 0, 1.2f } }, { 'E', { 0, 2.4f, 3.3f, 2.4f, 3.3f, 3.6f, 0, 3.6f } }, { 'E', { 0, 4.8f, 3.8f, 4.8f, 3.8f, 6, 0, 6 } },
    { 'Y', { 0, 0, 1.4f, 0, 2.7f, 3.4f, 1.4f, 3.6f } }, { 'Y', { 2.8f, 0, 4.2f, 0, 2.7f, 3.6f, 1.5f, 3.2f } }, { 'Y', { 1.4f, 3, 2.7f, 3, 2.7f, 6, 1.4f, 6 } },
    { 'A', { 1.3f, 0, 2.2f, 0, 1.25f, 6, 0, 6 } }, { 'A', { 2, 0, 2.9f, 0, 4.2f, 6, 2.95f, 6 } }, { 'A', { 1, 3.6f, 3.2f, 3.6f, 3.4f, 4.7f, .8f, 4.7f } },
    { 'L', { 0, 0, 1.3f, 0, 1.3f, 6, 0, 6 } }, { 'L', { 0, 4.8f, 3.5f, 4.8f, 3.5f, 6, 0, 6 } },
    { 'H', { 0, 0, 1.3f, 0, 1.3f, 6, 0, 6 } }, { 'H', { 2.8f, 0, 4.1f, 0, 4.1f, 6, 2.8f, 6 } }, { 'H', { 0, 2.4f, 4, 2.4f, 4, 3.6f, 0, 3.6f } },
    { 'R', { 0, 0, 1.3f, 0, 1.3f, 6, 0, 6 } }, { 'R', { 1, 0, 3.4f, 0, 4, .7f, 1, 1.2f } }, { 'R', { 2.8f, .6f, 4, .7f, 4, 2.8f, 2.8f, 2.6f } }, { 'R', { 1, 2.4f, 4, 2.4f, 3.4f, 3.6f, 1, 3.6f } }, { 'R', { 1.6f, 3.3f, 3, 3.3f, 4.2f, 6, 2.8f, 6 } },
    { 'D', { 0, 0, 1.3f, 0, 1.3f, 6, 0, 6 } }, { 'D', { 1, 0, 3.1f, 0, 4.1f, 1, 1, 1.2f } }, { 'D', { 2.8f, .8f, 4.1f, 1, 4.1f, 5, 2.8f, 5.2f } }, { 'D', { 1, 4.8f, 4.1f, 5, 3.1f, 6, 1, 6 } } };

// The part of a plank between two heights, as triangles.
void plank( PocketOSAppContext& c, const float* p, float x, float y, float size, float top, float bottom, uint16_t colour ) {
    float in[24], out[24];
    int count = 4;
    std::copy( p, p + 8, in );
    for ( int side = 0; side < 2; ++side ) {
        const float edge = side ? bottom : top, sign = side ? -1.f : 1.f;
        int n = 0;
        for ( int i = 0; i < count; ++i ) {
            const float *a = in + i * 2, *b = in + ( i + 1 ) % count * 2, da = ( a[1] - edge ) * sign, db = ( b[1] - edge ) * sign;
            if ( da >= 0 ) out[n * 2] = a[0], out[n * 2 + 1] = a[1], ++n;
            if ( ( da >= 0 ) != ( db >= 0 ) ) out[n * 2] = a[0] + ( b[0] - a[0] ) * da / ( da - db ), out[n * 2 + 1] = edge, ++n;
        }
        std::copy( out, out + n * 2, in ), count = n;
    }
    const auto sx = [&]( int i ) { return px( x + ( in[i * 2] - in[i * 2 + 1] * .16f + 1 ) * size ); };
    const auto sy = [&]( int i ) { return px( y + in[i * 2 + 1] * size ); };
    for ( int i = 2; i < count; ++i ) c.fill_triangle( sx( 0 ), sy( 0 ), sx( i - 1 ), sy( i - 1 ), sx( i ), sy( i ), colour );
}

void logo( PocketOSAppContext& c, float middle, float y, float width ) {
    static constexpr char NAME[] = "HELLYARD";
    static constexpr float AT[9]{ 0, 4.75f, 9.2f, 13.2f, 16.7f, 21.1f, 25.8f, 30.5f, 35.2f }; // Where each letter begins.
    const float size = width / AT[8], left = middle - width / 2;
    const auto all = [&]( float dx, float dy, float top, float bottom, uint16_t colour ) {
        for ( int i = 0; i < 8; ++i )
            for ( const Plank& one : PLANKS )
                if ( one.letter == NAME[i] ) plank( c, one.p, left + AT[i] * size + dx, y + dy, size, top, bottom, colour );
    };
    const float rim = size * .42f;
    for ( int i = 0; i < 8; ++i ) all( std::cos( float( i ) * .785f ) * rim, std::sin( float( i ) * .785f ) * rim + size * .25f, 0, 6, DARK );
    static constexpr uint32_t BANDS[10]{ 0xfff3c4, 0xffe28e, 0xffcf5c, 0xffb52e, 0xff9620, 0xe8501a, 0xcf3012, 0xa81c10, 0x82120e, 0x5e0c0c };
    for ( int i = 0; i < 10; ++i ) all( 0, 0, float( i ) * .6f, float( i + 1 ) * .6f + .02f, rgb( BANDS[i] ) );
}

void draw_choices( PocketOSAppContext& c ) {
    const std::vector<Choice> list = choices();
    for ( int i = 0; i < int( list.size() ); ++i ) {
        const Choice& one = list[size_t( i )];
        const bool lit = i == chosen;
        c.ui_round_rect( px( one.box.x - 3 ), px( one.box.y - 3 ), px( one.box.w + 6 ), px( one.box.h + 6 ), px( 7 ), lit ? rgb( 0xffe28e ) : DARK );
        c.ui_round_rect( px( one.box.x ), px( one.box.y ), px( one.box.w ), px( one.box.h ), px( 5 ), lit ? rgb( 0xd8330f ) : IRON );
        const float size = one.text.size() > 22 ? 21.f : 27.f;
        words( c, one.box.x + one.box.w / 2, one.box.y + one.box.h / 2 - size / 2, size, one.text, WHITE, 1, false );
    }
    if ( now == Screen::Paused ) words( c, wide() / 2, std::find_if( list.begin(), list.end(), []( const Choice& one ) { return one.does == Does::Slower; } )->box.y + 15, 26, "AIMING: " + std::to_string( keeps.speed ), WHITE, 1 );
}

void bar( PocketOSAppContext& c, float y, int value, int most, uint16_t colour, bool cross ) {
    c.fill_rect( px( 52 ), px( y ), px( 180 ), px( 20 ), 0, DARK );
    if ( value > 0 ) c.fill_rect( px( 54 ), px( y + 2 ), std::max( 1, px( 176.f * float( std::min( value, most ) ) / float( most ) ) ), px( 16 ), 0, colour );
    if ( cross ) c.fill_rect( px( 30 ), px( y + 1 ), px( 6 ), px( 18 ), 0, WHITE ), c.fill_rect( px( 24 ), px( y + 7 ), px( 18 ), px( 6 ), 0, WHITE );
    else {
        c.fill_triangle( px( 24 ), px( y + 1 ), px( 42 ), px( y + 1 ), px( 33 ), px( y + 20 ), WHITE );
        c.fill_rect( px( 24 ), px( y + 1 ), px( 18 ), px( 7 ), 0, WHITE );
    }
    words( c, 240, y - 1, 22, std::to_string( value ), WHITE );
}

void draw_stand( PocketOSAppContext& c ) {
    const Fight& f = seen();
    const int mine = my();
    const float middle = wide() / 2, y = upright() ? 84 : 14;
    char text[24];
    std::snprintf( text, sizeof( text ), "%d - %d", f.fighters[size_t( mine )].points, f.fighters[size_t( 1 - mine )].points );
    words( c, middle, y, 38, text, WHITE, 1 );
    words( c, middle - 62, y + 9, 21, called( mine ), rgb( card( mine ).colour ), 2 );
    words( c, middle + 62, y + 9, 21, called( 1 - mine ), rgb( card( 1 - mine ).colour ) );
}

void draw_slots( PocketOSAppContext& c, const Fighter& f ) {
    static constexpr const char* SHORT[WEAPONS]{ "HAIL", "RATTLER", "ROCKET", "BOLT" };
    for ( int i = 0; i < WEAPONS; ++i ) {
        const Box b = slot_box( i );
        const bool mine = i == weapon, full = can_shoot( f, i );
        c.fill_rect( px( b.x ), px( b.y + b.h - 4 ), px( b.w ), px( 4 ), 0, mine ? YELLOW : IRON );
        words( c, b.x + b.w / 2, b.y + 4, by_finger ? 15.f : 13.5f, by_finger ? std::string( SHORT[i] ) : std::to_string( i + 1 ) + " " + SHORT[i], mine ? YELLOW : full ? WHITE : rgb( 0x7a6f6d ), 1, false );
        if ( i ) words( c, b.x + b.w / 2, b.y + 20, 22, std::to_string( f.ammo[i] ), full ? WHITE : rgb( 0x7a6f6d ), 1, false );
        else words( c, b.x + b.w / 2, b.y + 22, 18, "ALWAYS", WHITE, 1, false );
    }
}

void draw_buttons( PocketOSAppContext& c, const Fighter& f ) {
    const Box fire = fire_box(), jump = jump_box(), stick = throw_box();
    const auto down = []( Finger::Role role ) { return std::any_of( std::begin( fingers ), std::end( fingers ), [&]( const Finger& one ) { return one.there && one.role == role; } ); };
    ring( c, fire.x + 62, fire.y + 62, 62, 6, down( Finger::Fires ) ? YELLOW : RED );
    c.ui_fill_circle( px( fire.x + 62 ), px( fire.y + 62 ), px( 20 ), down( Finger::Fires ) ? YELLOW : RED );
    ring( c, jump.x + 42, jump.y + 42, 42, 5, down( Finger::Jumps ) ? YELLOW : WHITE );
    c.fill_triangle( px( jump.x + 42 ), px( jump.y + 20 ), px( jump.x + 22 ), px( jump.y + 54 ), px( jump.x + 62 ), px( jump.y + 54 ), down( Finger::Jumps ) ? YELLOW : WHITE );
    ring( c, stick.x + 38, stick.y + 38, 38, 5, f.dynamite ? WHITE : IRON );
    c.fill_rect( px( stick.x + 31 ), px( stick.y + 22 ), px( 14 ), px( 32 ), px( 2 ), f.dynamite ? RED : IRON );
    float x = 100, y = high() - 110, dx = 0, dy = 0;
    for ( const Finger& one : fingers )
        if ( one.there && one.role == Finger::Walks ) x = one.from_x, y = one.from_y, dx = one.x - x, dy = one.y - y;
    ring( c, x, y, STICK, 4, WHITE );
    ring( c, x + dx, y + dy, 26, 26, WHITE );
}

// A red arc on the side that the damage came from.
void draw_hurt( PocketOSAppContext& c, float x, float y ) {
    if ( !hurt_for ) return;
    const V3 to = hurt_from - metres( seen().fighters[size_t( my() )].at );
    const float middle = std::atan2( to.x, to.z ) - yaw, wide_as = .2f + .35f * float( std::min( hurt_for, 40 ) ) / 40, far = 88, thick = 5 + 11 * float( std::min( hurt_for, 40 ) ) / 40;
    constexpr int PARTS = 8;
    const auto at_x = [&]( float a, float r ) { return px( x + std::sin( a ) * r ); };
    const auto at_y = [&]( float a, float r ) { return px( y - std::cos( a ) * r ); };
    for ( int i = 0; i < PARTS; ++i ) {
        const float a = middle + wide_as * ( float( i ) * 2 / PARTS - 1 ), b = middle + wide_as * ( float( i + 1 ) * 2 / PARTS - 1 );
        // Thick in the middle, and pointed at both ends.
        const float ra = thick * ( 1 - std::fabs( float( i ) * 2 / PARTS - 1 ) ), rb = thick * ( 1 - std::fabs( float( i + 1 ) * 2 / PARTS - 1 ) );
        c.fill_triangle( at_x( a, far ), at_y( a, far ), at_x( b, far ), at_y( b, far ), at_x( a, far + ra ), at_y( a, far + ra ), RED );
        c.fill_triangle( at_x( b, far ), at_y( b, far ), at_x( b, far + rb ), at_y( b, far + rb ), at_x( a, far + ra ), at_y( a, far + ra ), RED );
    }
}

// How to play, in the first ten seconds of a fight. Null when something else is told.
const char* lesson() {
    static std::string point;
    point = std::string( "POINT AT " ) + card( 1 - my() ).him + ", THE GUN DOES THE REST";
    const Fight& f = seen();
    if ( f.winner >= 0 || news_for || ( two && link.state() == Link::State::Greeting ) ) return nullptr;
    const char* const fingers_do[]{ "FIRST TO TEN WINS", "LEFT THUMB WALKS, RIGHT THUMB AIMS", keeps.by_itself ? point.c_str() : "HOLD THE RED BUTTON TO SHOOT", "TAP A WEAPON TO USE IT" };
    const char* const keys_do[]{ "FIRST TO TEN WINS", "W A S D TO WALK, MOUSE OR ARROWS TO AIM", "LEFT BUTTON OR ENTER TO SHOOT", "KEYS 1 TO 4 CHANGE YOUR WEAPON" };
    const uint32_t part = ( f.steps - began ) / LESSON_STEPS;
    return part >= std::size( keys_do ) ? nullptr : by_finger ? fingers_do[part] : keys_do[part];
}

void draw_lesson( PocketOSAppContext& c ) {
    const char* const text = lesson();
    if ( !text ) return;
    words( c, wide() / 2, high() * .26f, 30, text, YELLOW, 1 );
    const uint32_t steps = seen().steps - began;
    if ( steps / LESSON_STEPS != 3 || steps / 15 % 2 ) return;
    // There they are.
    const Box a = slot_box( 0 ), z = slot_box( WEAPONS - 1 );
    const int x = px( a.x - 5 ), y = px( a.y - 5 ), w = px( z.x + z.w + 5 ) - x, h = px( a.h + 10 ), t = std::max( 2, px( 4 ) );
    c.fill_rect( x, y, w, t, 0, YELLOW ), c.fill_rect( x, y + h - t, w, t, 0, YELLOW );
    c.fill_rect( x, y, t, h, 0, YELLOW ), c.fill_rect( x + w - t, y, t, h, 0, YELLOW );
}

void draw_fight( PocketOSAppContext& c ) {
    const Fight& f = seen();
    const Fighter& mine = f.fighters[size_t( my() )];
    const float middle = wide() / 2, centre = high() / 2;
    if ( lost_ground() ) {
        words( c, middle, centre - 50, 48, FIELD_NAMES[ground().field], YELLOW, 1 ), words( c, middle, centre + 12, 26, "LOADING...", WHITE, 1 );
        return;
    }
    draw_stand( c );
    const int health = std::max<int>( 0, mine.health );
    bar( c, 18, health, FULL, health < 30 ? RED : rgb( 0x5fd13c ), true );
    bar( c, 46, mine.armour, FULL, rgb( 0x4aa3ff ), false );
    draw_slots( c, mine );
    words( c, upright() ? wide() - 24 : slot_box( 3 ).x + 96, upright() ? 188 : high() - 50, 22, ( by_finger ? "DYNAMITE " : "G: DYNAMITE " ) + std::to_string( mine.dynamite ), mine.dynamite ? WHITE : GREY, upright() ? 2 : 0 );

    if ( !mine.out ) {
        // The cross is as wide as the shots spread.
        const float gap = weapon == Hailstorm ? 20 : weapon == Rattler ? 11 : 6, arm = 9;
        const uint16_t colour = hit_for ? hit_out ? RED : YELLOW : WHITE;
        for ( int i = 0; i < 2; ++i ) {
            const float s = i ? 1.f : -1.f, far = s > 0 ? gap : -gap - arm;
            c.fill_rect( px( middle + far ) - 1, px( centre - 1.5f ) - 1, px( arm ) + 2, px( 3 ) + 2, 0, BLACK ), c.fill_rect( px( middle - 1.5f ) - 1, px( centre + far ) - 1, px( 3 ) + 2, px( arm ) + 2, 0, BLACK );
            c.fill_rect( px( middle + far ), px( centre - 1.5f ), px( arm ), std::max( 1, px( 3 ) ), 0, colour ), c.fill_rect( px( middle - 1.5f ), px( centre + far ), std::max( 1, px( 3 ) ), px( arm ), 0, colour );
        }
        if ( hit_for )
            for ( const float sx : { -1.f, 1.f } )
                for ( const float sy : { -1.f, 1.f } ) {
                    const float a = hit_out ? 14 : 10, b = hit_out ? 30 : 20;
                    c.fill_triangle( px( middle + sx * a ), px( centre + sy * a ), px( middle + sx * b - 3 ), px( centre + sy * b ), px( middle + sx * b ), px( centre + sy * b - 3 ), colour );
                }
        draw_hurt( c, middle, centre );
    } else if ( f.winner < 0 ) words( c, middle, high() * .62f, 28, "YOU WILL BE BACK", WHITE, 1 );

    if ( waits > 20 ) words( c, middle, high() * .20f, 26, "WAITING FOR THE OTHER...", YELLOW, 1 );
    if ( f.winner >= 0 ) words( c, middle, high() * .26f, 56, f.winner == my() ? "YOU WIN" : "YOU LOSE", f.winner == my() ? YELLOW : RED, 1 );
    else if ( two && link.state() == Link::State::Greeting ) words( c, middle, high() * .26f, 34, "THE OTHER ONE IS COMING...", YELLOW, 1 );
    else if ( news_for ) words( c, middle, high() * .26f, news_for > 90 ? 38.f + float( news_for - 90 ) * .5f : 38.f, news, news_colour, 1 );
    else draw_lesson( c );

    if ( by_finger ) draw_buttons( c, mine );
    if ( by_finger || !outside ) {
        const Box b = pause_box();
        c.fill_rect( px( b.x + 15 ), px( b.y + 14 ), px( 8 ), px( 26 ), 0, WHITE ), c.fill_rect( px( b.x + 31 ), px( b.y + 14 ), px( 8 ), px( 26 ), 0, WHITE );
    }
}

void draw_words( PocketOSAppContext& c ) {
    const float middle = wide() / 2, top = upright() ? high() * .46f : 262;
    const float across = std::min( wide() - 60, 820.f );
    switch ( now ) {
    case Screen::Title:
        logo( c, middle, upright() ? high() * .2f : 62, across );
        words( c, wide() - 12, high() - 24, 15, "Runs on FENIX by Vincent. Music and voices: AI", WHITE, 2 );
        break;
    case Screen::Hero: {
        const HeroCard& who = HERO_CARDS[keeps.hero];
        const float x = upright() ? middle : ( hero_list().x + hero_list().w + wide() ) / 2, y = upright() ? hero_list().y - 96 : high() - 92;
        words( c, upright() ? middle : 36, upright() ? 60 : 40, 44, "WHO ARE YOU?", YELLOW, upright() ? 1 : 0 );
        words( c, x, y, 50, who.name, rgb( who.colour ), 1 );
        words( c, x, y + 54, 21, who.his_story, WHITE, 1 );
        break;
    }
    case Screen::Field: {
        const float x = upright() ? middle : ( hero_list().x + hero_list().w + wide() ) / 2, y = upright() ? hero_list().y - 104 : high() - 100;
        words( c, upright() ? middle : 36, upright() ? 60 : 40, 44, "PICK A FIELD", YELLOW, upright() ? 1 : 0 );
        words( c, x, y, 50, FIELD_NAMES[keeps.field], YELLOW, 1 );
        words( c, x, y + 56, 21, loading() ? "Loading..." : for_two ? "Whoever invites picks the field." : FIELD_STORIES[keeps.field], WHITE, 1 );
        break;
    }
    case Screen::Level:
        if ( soon ) words( c, middle, top - 190, 26, "Loading...", WHITE, 1 );
        words( c, middle, top - 150, 48, "HOW HARD DO YOU WANT IT?", YELLOW, 1 );
        words( c, middle, top - 84, 24, std::string( "You are " ) + HERO_CARDS[cast_of[0]].name + ". The computer is " + HERO_CARDS[cast_of[1]].name + ".", WHITE, 1 );
        break;
    case Screen::Invite:
        words( c, middle, 40, 44, "FIGHT A FRIEND", YELLOW, 1 );
        if ( !outside || !outside->can_link() ) words( c, middle, high() * .4f, 26, "This device can not connect yet", WHITE, 1 );
        break;
    case Screen::Fight: draw_fight( c ); return;
    case Screen::Paused:
        draw_stand( c );
        words( c, middle, top - 134, 48, two ? "THE FIGHT GOES ON" : "PAUSE", YELLOW, 1 );
        words( c, middle, top - 74, 19, by_finger ? "Left thumb walks, right thumb aims and shoots" : "Walk W A S D. Aim mouse or arrows. Shoot left button or Enter. Jump space. Dynamite G. Weapons 1 to 4", WHITE, 1 );
        break;
    case Screen::Won: {
        const int winner = std::max<int>( 0, seen().winner );
        draw_stand( c );
        words( c, middle, upright() ? 130 : 76, 58, twins() && winner == my() ? "YOU WIN" : called( winner ) + " WINS", rgb( card( winner ).colour ), 1 );
        char text[80];
        std::snprintf( text, sizeof( text ), "TIME %u:%02u    DAMAGE %d    BEST RUN %d", unsigned( ended / 60 ), unsigned( ended % 60 ), damage, run_best );
        const float y = upright() ? 210 : 146;
        words( c, middle, y, 24, text, WHITE, 1 );
        if ( two && link.other_asks() && !asked ) words( c, middle, y + 36, 26, called( 1 - my() ) + " WANTS ANOTHER FIGHT", YELLOW, 1 );
        if ( !two && failed_to_save ) words( c, middle, high() - 24, 16, "Could not save", RED, 1 );
        break;
    }
    case Screen::Alone: words( c, middle, top - 70, 30, news, WHITE, 1 ); break;
    default: break;
    }
    draw_choices( c );
}


// -- PocketOS.

bool fits( int w, int h ) { return w >= 320 && w <= 1280 && h >= 270 && h <= 1280 && w * 5 <= h * 12 && h * 5 <= w * 12; }

void init( PocketOSAppContext& c ) {
    c.set_core_mode( PocketOSCoreMode::NoBrakes );
    last_ms = c.millis();
    behind = 0;
    active = true, streaming = false;
    forget_hands();
    keeps = read_kept( c );
    if ( !opened ) { // The yard itself may be painted already: see prepare().
        opened = true;
        view.make( refinery() );
        sound.open( reinterpret_cast<const uint8_t*>( SOUND_BANK ), SOUND_BANK_BYTES, PCM_RATE );
    }
    seeds += last_ms;
    if ( c.width() != screen_w || c.height() != screen_h ) {
        screen_w = c.width(), screen_h = c.height();
        if ( fits( screen_w, screen_h ) ) open_show(), open_title();
        else show( Screen::WrongSize );
    } else show( now == Screen::Fight ? Screen::Paused : now );
}

void leave( PocketOSAppContext& c ) {
    if ( two || now == Screen::Invite ) open_title(); // The other one hears it from the connection.
    pause();
    sound.stop();
    c.stream_pcm( nullptr, nullptr );
    streaming = active = false;
    c.set_core_mode( PocketOSCoreMode::SleepyCore );
}

void fill( void*, int16_t* out, size_t frames ) {
    sound.render( out, frames );
    if ( keeps.sound == 2 ) std::fill( out, out + frames * 2, int16_t( 0 ) );
}

void update( PocketOSAppContext& c ) {
    c.invalidate();
    if ( now == Screen::WrongSize ) {
        c.clear( DARK );
        c.center_text( "HELLYARD does not fit this screen", c.height() / 2 - 8, PocketOSTextSize::Small, WHITE );
        return;
    }
    // PocketOS refuses the stream while it is muted, so ask again.
    if ( !streaming && c.supports_stream_pcm() ) streaming = c.stream_pcm( fill, nullptr );

    // PULSE lies over the game: its taps and keys are not for us.
    const bool covered = c.hidden();
    if ( covered ) pause(), forget_hands();

    const uint32_t ms = c.millis(), passed = ms - last_ms;
    last_ms = ms;
    if ( !loading() ) judge_speed( passed );
    load_field();
    // Two people share one clock: a slow moment has to be made up for.
    behind += std::min<uint32_t>( passed, two ? 1500 : 250 ) * uint32_t( STEPS_PER_SECOND );
    const int steps = std::min( int( behind / 1000 ), two ? 90 : 4 );
    behind = two ? behind - uint32_t( steps ) * 1000 : behind % 1000;

    Input in = covered ? Input{} : read_input( c );
    // A picture without a step keeps the presses for the next one.
    static uint8_t waiting = 0;
    in.buttons |= waiting;
    waiting = steps || now != Screen::Fight ? 0 : in.buttons;

    if ( now == Screen::Fight ) step_fight( c, in, steps );
    else step_menu( c, in, steps );

    dimmed = now == Screen::Paused || now == Screen::Invite || now == Screen::Alone || now == Screen::Level;
    shades.clear();
    if ( now == Screen::Fight ) {
        shades.push_back( { 14, 10, 268, 64 } );
        shades.push_back( { slot_box( 0 ).x - 3, slot_box( 0 ).y, 336, 50 } );
        if ( const char* text = lesson() ) {
            const float w = std::min( wide(), float( c.text_width_at_height( text, FONT, std::max( 9, px( 30 ) ) ) ) / unit_px() + 28 );
            const Box b{ ( wide() - w ) / 2, high() * .26f - 7, w, 46 };
            shades.push_back( b ), shades.push_back( b );
        }
    }
    c.draw_rgb565_frame( uint16_t( screen_w ), uint16_t( screen_h ), draw_picture, nullptr, true );
    draw_words( c );
}

// Taps are read from the contacts; do not let PocketOS use them for something else.
bool event( PocketOSAppContext&, const PocketOSEvent& e ) { return e.type == PocketOSEventType::Tap; }

} // namespace


PocketOSApp descriptor() {
    return pocketos_app::make_descriptor( "HELLYARD", "Four heroes, five fields", pocket_os_app_icon( "DOOM" ), init, update, leave, event,
        nullptr, 0, nullptr, 0, RED, true, true, PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite );
}

void connect( const Touch* t, Keyboard* k, const Gamepad* g, Outside* o ) { touch = t, keyboard = k, gamepad = g, outside = o; }

uint16_t* take_yard( int high, uint32_t layout ) {
    if ( !opened ) return view.take( refinery(), high, layout );
    if ( !loading() || taken || given ) return nullptr;
    uint16_t* const room = view.take_next( high, layout );
    taken = room != nullptr, given = !room;
    return room;
}
uint16_t* take_sky( int wide, int high ) { return taken && !given ? view.take_sky( wide, high ) : nullptr; }
void expect_fields( bool pictures ) { by_picture = pictures; }
int wanted_field() { return loading() && by_picture && !given ? question * 16 + wish : -1; }
void gives_field( bool good ) {
    if ( !loading() || given ) return;
    if ( !good ) view.next( field( wish ) );
    given = true;
}
int prepare() { return view.more( refinery() ); }

void pause() {
    if ( now == Screen::Fight ) show( Screen::Paused );
}

// The upper edge stays free for PULSE and the lower edge for HOME.
bool is_control( int x, int y ) {
    if ( !active || now != Screen::Fight ) return false;
    return on( pause_box(), float( x ) / unit_px(), float( y ) / unit_px(), 10 ) || ( y > screen_h / 12 && y < screen_h - screen_h / 40 );
}

Screen screen() { return now; }
const Fight& fight() { return seen(); }
int me() { return my(); }
bool together() { return two; }
int hero_of( int who ) { return hero_at( who & 1 ); }
int field_here() { return here; }
uint16_t looks_yaw() { return uint16_t( int32_t( std::lround( std::remainder( yaw, 6.2831853f ) / RADIANS ) ) ); }
int16_t looks_pitch() { return int16_t( std::lround( pitch / RADIANS ) ); }
const Kept& kept() { return keeps; }
bool save_failed() { return failed_to_save; }
Link::State link_state() { return link.state(); }
int detail() { return DETAILS[detail_now]; }

} // namespace hellyard
