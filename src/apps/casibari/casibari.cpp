//
//   ###   ###   ####  ###  ####   ###  ####   ###
//  #     #   # #       #   #   # #   # #   #   #
//  #     #####  ###    #   ####  ##### ####    #
//  #     #   #     #   #   #   # #   # #  #    #
//   ###  #   # ####   ###  ####  #   # #   #  ###
//
//  PocketOS Labs - CASIBARI, a digging game among falling boulders
//

// Includes
#include "casibari.h"
#include "apps/app_support.h"
#include "art.h"
#include "levels.h"
#include "sound.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace casibari {
namespace {

using namespace pocketos_app;

constexpr int TICK_MS = 120, BAR = 44;
constexpr int DEAD_WAIT_MS = 900, WON_WAIT_MS = 500, TIP_MS = 5000;
constexpr PocketOSTextSize NORMAL = PocketOSTextSize::Normal;
constexpr uint16_t WHITE = 0xFFFF, GOLD_TEXT = 0xFE8A, SOFT = 0xC5F6, RED = 0xE1C4, PANEL = 0x18C5, BUTTON = 0x3A0B;

// ALL IN ONE already paints the standard PocketOS gameplay controls.
#ifdef POCKETOS_LABS_ALLINONE
constexpr bool OWN_TOUCH_BUTTONS = false;
#else
constexpr bool OWN_TOUCH_BUTTONS = true;
#endif

struct Box {
    int x, y, w, h;
    bool holds( int px, int py ) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

struct Speck { float x, y, vx, vy; int life, total, radius; uint16_t color; float gravity; };

// Version, then the best number of ticks for every field; zero is not done yet.
// The first version had room for 24 fields and is still read.
struct Save { char tag[4] = { 'C', 'S', 'B', '2' }; uint32_t best[120] = {}; } save;
struct OldSave { char tag[4]; uint32_t best[24]; };
static_assert( LEVEL_COUNT <= 120, "The save file has room for 120 fields" );

constexpr int PAGE = 12, PAGES = ( LEVEL_COUNT + PAGE - 1 ) / PAGE;
constexpr const char* PAGE_NAMES[] = { "Casibari", "Kompas", "Laarzen", "Sleutels", "Alles" };
static_assert( PAGES == int( sizeof( PAGE_NAMES ) / sizeof( PAGE_NAMES[0] ) ), "Every page has a name" );

Art art;
Sound sound;
Game field;
View screen = View::Menu;
int current = 0, choice = 0;
bool record = false, streaming = false;

uint32_t tick_at = 0, frame_at = 0, ended_at = 0, started_at = 0, clock_now = 0, news_at = 0;
const char* news = nullptr;
float camera_x = 0, camera_y = 0, shake = 0;
std::vector<Speck> specks;

// What the hero is walking into, so that it can be eaten bit by bit.
struct { bool active = false; int x = 0, y = 0, sides = 0; } bitten;

// Input between two ticks. A short tap counts as one step.
Dir held = Dir::None, tapped = Dir::None;
bool bite_held = false, tapped_bite = false, bomb_asked = false;
uint32_t primary = 0, secondary = 0, reset = 0;
bool finger = false, steering = false, menu_released = true;
int anchor_x = 0, anchor_y = 0;

// The Hap button. PocketOS follows one finger, so the host reports the other
// thumb through bite_button(); with a single finger a short tap locks it.
struct { bool seen = false, down = false, locked = false, used = false, drag = false; uint32_t since = 0; } hap;
int screen_height = 0;

float rnd() {
    static uint32_t state = 7;
    state = state * 1664525u + 1013904223u;
    return float( state >> 16 ) / 65535.f;
}

Box restart_box( int w ) { return { w - 232, 3, 112, BAR - 6 }; }
Box menu_box( int w ) { return { w - 114, 3, 108, BAR - 6 }; }
Box bomb_box( int w, int h ) { return { w - 150, h - 170, 116, 116 }; }
Box hap_box( int h ) { return { 34, h - 170, 116, 116 }; }
Box page_box( int page, int w ) {
    const int bw = ( w - 520 ) / PAGES - 10;
    return { 500 + page * ( bw + 10 ), 98, bw, 46 };
}
Box level_box( int n, int w, int h ) {
    const int bw = ( w - 520 ) / 3 - 14, bh = ( h - 254 ) / 4 - 14, place = n % PAGE;
    return { 500 + place % 3 * ( bw + 14 ), 158 + place / 3 * ( bh + 14 ), bw, bh };
}

void open_level( PocketOSAppContext& c, int n ) {
    current = choice = std::clamp( n, 0, LEVEL_COUNT - 1 );
    const auto& level = LEVELS[current];
    field.load( level.field, level.rows, level.needed );

    screen = View::Play;
    record = false;
    tick_at = started_at = c.millis();
    ended_at = 0;
    news = nullptr;
    camera_x = camera_y = -1;
    shake = 0;
    specks.clear();
    bitten.active = false;
    held = tapped = Dir::None;
    bomb_asked = steering = false;
    hap.locked = hap.drag = false;
}

void open_menu() {
    screen = View::Menu;
    menu_released = false;
    steering = false;
}

void burst( float x, float y, int count, float speed, uint16_t color, int life, int radius, float gravity ) {
    for ( int i = 0; i < count && specks.size() < 500; ++i ) {
        const float a = rnd() * 6.283f, v = speed * ( .3f + .7f * rnd() );
        const int l = int( float( life ) * ( .5f + .5f * rnd() ) );
        specks.push_back( { x, y, std::cos( a ) * v, std::sin( a ) * v, l, l, radius, color, gravity } );
    }
}

int open_sides( int x, int y ) {
    const auto open = [&]( int tx, int ty ) {
        const Kind k = field.at( tx, ty ).kind;
        return k != Kind::Bush && k != Kind::Steel && k != Kind::Brick;
    };
    return int( open( x, y - 1 ) ) | int( open( x + 1, y ) ) * 2 | int( open( x, y + 1 ) ) * 4 | int( open( x - 1, y ) ) * 8;
}

void step_game( PocketOSAppContext& c ) {
    Input in;
    in.dir = tapped != Dir::None ? tapped : held;
    in.bite = tapped != Dir::None ? tapped_bite : bite_held;
    in.bomb = bomb_asked;
    tapped = Dir::None;
    bomb_asked = false;

    // Look at the shape of the neighbour before it is eaten.
    const auto s = step_of( in.dir );
    const int tx = field.player_x() + s.x, ty = field.player_y() + s.y;
    const int sides = field.at( tx, ty ).kind == Kind::Bush ? open_sides( tx, ty ) : -1;

    const Status before = field.status();
    field.tick( in );
    const uint32_t e = field.events();

    const float hx = ( float( tx ) + .5f ) * TILE, hy = ( float( ty ) + .5f ) * TILE;
    bitten = { sides >= 0 && field.player_x() == tx && field.player_y() == ty, tx, ty, std::max( sides, 0 ) };

    if ( e & Munch ) { sound.play( Sfx::Munch ); burst( hx, hy, 5, 90, 0x5E6A, 380, 2, 300 ); }
    if ( e & Coin ) { sound.play( Sfx::Coin ); burst( hx, hy, 12, 150, 0xFF10, 450, 2, 60 ); }
    if ( e & PickUp ) sound.play( Sfx::PickUp );
    if ( e & Push ) sound.play( Sfx::Push );
    if ( e & Unlock ) sound.play( Sfx::Unlock );
    if ( e & Turn ) {
        static constexpr const char* NEWS[4] = { "Alles valt nu omhoog!", "Alles valt nu naar rechts!", "Alles valt nu omlaag.", "Alles valt nu naar links!" };
        sound.play( Sfx::Turn );
        shake = std::max( shake, 5.f );
        news = NEWS[int( field.gravity() ) - 1];
        news_at = c.millis();
    }
    if ( e & Weight ) {
        sound.play( Sfx::Weight );
        news = field.heavy() ? "Zware laarzen: jij valt nu ook." : "Je bent weer licht.";
        news_at = c.millis();
    }
    if ( e & Hop ) sound.play( Sfx::Hop );
    if ( e & FuseLit ) sound.play( Sfx::Fuse );
    if ( e & Thud ) { sound.play( Sfx::Thud ); shake = std::max( shake, 1.5f ); }
    if ( e & Clink ) sound.play( Sfx::Clink );
    if ( e & ExitOpen ) sound.play( Sfx::Open );

    if ( e & Boom ) {
        sound.play( Sfx::Boom );
        shake = 11;
        for ( int y = 1; y < field.height() - 1; ++y )
            for ( int x = 1; x < field.width() - 1; ++x ) {
                const auto& cell = field.at( x, y );
                if ( cell.kind == Kind::Blast && cell.since == field.now() )
                    burst( ( float( x ) + .5f ) * TILE, ( float( y ) + .5f ) * TILE, 7, 330, rnd() > .5f ? 0xFD84 : 0x6289, 650, 3, 420 );
            }
    }

    if ( field.status() != before ) {
        ended_at = c.millis();
        sound.play( field.status() == Status::Won ? Sfx::Won : Sfx::Died );

        if ( field.status() == Status::Won ) {
            auto& best = save.best[current];
            record = !best || field.now() < best;
            if ( record ) {
                best = field.now();
                c.write_file( SAVE_PATH, &save, sizeof( save ) );
            }
        }
    }
}

const Sprite* picture( const Cell& cell, int x, int y, uint32_t now ) {
    switch ( cell.kind ) {
    case Kind::Rock: return &art.rock[cell.spin % 8];
    case Kind::Gold: return &art.gold[( now / 130 + uint32_t( x * 5 + y * 3 ) ) % 24 < 4 ? ( now / 130 + uint32_t( x * 5 + y * 3 ) ) % 4 : 0];
    case Kind::Brick: return &art.brick[( x * 7 + y * 3 ) % 2];
    case Kind::Steel: return &art.steel[( x * 3 + y * 5 ) % 2];
    case Kind::Exit: return &art.exit[field.exit_open()];
    case Kind::Crab: return &art.crab[now / 140 % 2];
    case Kind::Glow: return &art.glow[now / 110 % 4];
    case Kind::Barrel: return &art.barrel[cell.timer && now / 60 % 2];
    case Kind::Dynamite: return &art.dynamite;
    case Kind::Bomb: return &art.bomb[now / 90 % 2];
    case Kind::GateLeft: case Kind::GateRight: case Kind::GateUp: case Kind::GateDown:
        return &art.gate[int( cell.kind ) - int( Kind::GateLeft )];
    case Kind::CompassUp: case Kind::CompassRight: case Kind::CompassDown: case Kind::CompassLeft:
        return &art.compass[int( cell.kind ) - int( Kind::CompassUp )];
    case Kind::Boots: return &art.boots;
    case Kind::Key: return &art.key;
    case Kind::Door: return &art.door;
    default: return nullptr;
    }
}

void draw_ground( const Canvas& to, int cx, int cy ) {
    for ( int y = to.top; y < to.h; ++y ) {
        const uint16_t* row = &art.ground[std::size_t( ( ( y + cy ) % Art::GROUND + Art::GROUND ) % Art::GROUND * Art::GROUND )];
        for ( int x = 0; x < to.w; ) {
            const int from = ( ( x + cx ) % Art::GROUND + Art::GROUND ) % Art::GROUND;
            const int count = std::min( Art::GROUND - from, to.w - x );
            std::memcpy( to.pixels + y * to.w + x, row + from, std::size_t( count ) * 2 );
            x += count;
        }
    }
}

void draw_field( const Canvas& to, uint32_t now ) {
    const float since = float( now - tick_at );
    const int cx = int( std::lround( camera_x + ( rnd() - .5f ) * shake ) ), cy = int( std::lround( camera_y + ( rnd() - .5f ) * shake ) );
    draw_ground( to, cx, cy );

    const int x0 = std::max( 0, cx / TILE - 1 ), x1 = std::min( field.width(), ( cx + to.w ) / TILE + 2 );
    const int y0 = std::max( 0, cy / TILE - 1 ), y1 = std::min( field.height(), ( cy + to.h ) / TILE + 2 );

    const auto progress = [&]( const Cell& cell ) {
        const float ticks = float( uint16_t( field.now() - cell.since ) );
        return std::min( 1.f, ( ticks + since / TICK_MS ) / float( std::max<int>( cell.ticks, 1 ) ) );
    };

    // First everything that stands still, then what moves, then the fire.
    for ( int layer = 0; layer < 3; ++layer ) {
        for ( int y = y0; y < y1; ++y ) {
            for ( int x = x0; x < x1; ++x ) {
                const auto& cell = field.at( x, y );
                int px = x * TILE - cx, py = y * TILE - cy + BAR;

                if ( cell.kind == Kind::Blast ) {
                    if ( layer == 2 ) {
                        const int age = std::min( 5, int( progress( cell ) * 6 ) );
                        to.draw( art.blast[age], px - TILE / 4, py - TILE / 4 );
                    }
                    continue;
                }

                if ( cell.kind == Kind::Bush ) {
                    if ( layer == 0 ) to.draw( art.bush[( x * 3 + y * 5 + x * y ) % 2][open_sides( x, y )], px, py );
                    continue;
                }

                const bool still = cell.kind >= Kind::GateLeft || cell.kind == Kind::Brick || cell.kind == Kind::Steel || cell.kind == Kind::Exit;
                if ( cell.kind == Kind::Empty || layer != ( still ? 0 : 1 ) ) continue;

                const float p = progress( cell );
                px += int( std::lround( float( cell.from_x ) * ( 1 - p ) * TILE ) );
                py += int( std::lround( float( cell.from_y ) * ( 1 - p ) * TILE ) );
                if ( cell.loose ) px += int( std::lround( std::sin( float( now ) * .05f ) * 2 ) );
                if ( !still && cell.kind != Kind::Glow ) to.draw( art.shadow, px + 3, py + 6 );

                if ( cell.kind == Kind::Player ) {
                    if ( bitten.active && p < 1 ) {
                        const int eaten = std::clamp( int( p * TILE ) - 8, 0, TILE );
                        const int bx = bitten.x * TILE - cx, by = bitten.y * TILE - cy + BAR;
                        const auto d = field.facing();
                        to.draw_part( art.bush[( x * 3 + y * 5 + x * y ) % 2][bitten.sides], bx, by,
                            d == Dir::Right ? eaten : 0, d == Dir::Down ? eaten : 0,
                            d == Dir::Left ? TILE - eaten : TILE, d == Dir::Up ? TILE - eaten : TILE );
                    }

                    const bool walking = p < 1 || held != Dir::None;
                    const uint32_t mouth = walking ? now / 55 % 4 : ( now / 100 % 30 == 0 ? 1 : 0 );
                    to.draw( art.player[int( field.facing() ) - 1][mouth], px, py );
                } else if ( const auto* s = picture( cell, x, y, now ) ) to.draw( *s, px, py );
            }
        }
    }

    for ( const auto& s : specks )
        to.dot( int( s.x ) - cx, int( s.y ) - cy + BAR, s.radius, s.color, 255 * s.life / s.total );

    // Dynamite in the hand burns above the hero.
    if ( field.fuse() )
        to.draw( art.bomb[now / 70 % 2], field.player_x() * TILE - cx, field.player_y() * TILE - cy + BAR - TILE * 3 / 4 );
}

bool render_play( void* user, uint16_t* pixels ) {
    const auto& c = *static_cast<PocketOSAppContext*>( user );
    const Canvas to{ pixels, c.width(), c.height(), BAR };
    draw_field( to, clock_now );
    std::fill( pixels, pixels + BAR * to.w, PANEL );

    // Small pictures in the status bar are allowed above the field.
    const Canvas bar{ pixels, to.w, BAR + 6, 0 };
    bar.draw( art.gold[0], 398, -4 );
    if ( field.dynamite() ) bar.draw( art.dynamite, 590, -4 );
    if ( field.keys() ) bar.draw( art.key, 846, -4 );
    if ( field.heavy() ) bar.draw( art.boots, 992, -4 );
    if ( field.gravity() != Dir::Down ) bar.draw( art.compass[int( field.gravity() ) - 1], 938, -4 );

    const auto button = [&]( const Box& b, const Sprite& picture, uint16_t color ) {
        // See-through while the hero is under it.
        const int hx = field.player_x() * TILE - int( camera_x ), hy = field.player_y() * TILE - int( camera_y ) + BAR;
        const bool over = hx + TILE > b.x && hy + TILE > b.y && hx < b.x + b.w && hy < b.y + b.h;
        for ( int y = 0; y < b.h; ++y )
            for ( int x = 0; x < b.w; ++x ) {
                const int dx = x - b.w / 2, dy = y - b.h / 2;
                if ( dx * dx + dy * dy < b.w * b.w / 4 ) to.dot( b.x + x, b.y + y, 0, color, over ? 70 : 190 );
            }
        if ( !over ) to.draw( picture, b.x + ( b.w - TILE ) / 2, b.y + 14 );
    };

    if ( OWN_TOUCH_BUTTONS && field.status() == Status::Playing ) {
        if ( field.dynamite() ) button( bomb_box( to.w, to.h ), art.dynamite, BUTTON );
        if ( hap.seen ) button( hap_box( to.h ), art.player[1][2], hap.down || hap.locked ? 0xC3A0 : BUTTON );
    }

    return true;
}

bool render_menu( void* user, uint16_t* pixels ) {
    const auto& c = *static_cast<PocketOSAppContext*>( user );
    const Canvas to{ pixels, c.width(), c.height(), 0 };
    draw_ground( to, 0, 0 );

    for ( int x = 0; x * TILE < to.w; ++x )
        to.draw( art.bush[x % 2][x * 7 % 5 == 0 ? 3 : 1], x * TILE, to.h - TILE );

    const float bob = std::sin( float( clock_now ) * .003f ) * 6;
    to.draw( art.big_rock, 300, 236 );
    to.draw( art.hero, 60, 210 + int( bob ) );
    to.draw( art.big_gold, 336, 396 );
    return true;
}

void label( PocketOSAppContext& c, const Box& b, const char* words, uint16_t color, int height ) {
    const int w = c.text_width_at_height( words, NORMAL, height );
    c.text_at_height( b.x + ( b.w - w ) / 2, b.y + ( b.h - height ) / 2, NORMAL, height, color, words );
}

void draw_play( PocketOSAppContext& c ) {
    char line[96];
    const auto& level = LEVELS[current];
    c.draw_rgb565_frame( c.width(), c.height(), render_play, &c, true );

    std::snprintf( line, sizeof( line ), "%d. %s", current + 1, level.name );
    c.text_at_height( 16, 9, NORMAL, 26, WHITE, line );
    std::snprintf( line, sizeof( line ), "%d van %d", field.gold(), field.needed() );
    c.text_at_height( 452, 9, NORMAL, 26, field.exit_open() ? 0x9FF3 : GOLD_TEXT, line );

    if ( field.dynamite() ) {
        std::snprintf( line, sizeof( line ), "x %d", field.dynamite() );
        c.text_at_height( 642, 9, NORMAL, 26, WHITE, line );
    }

    if ( field.keys() ) {
        std::snprintf( line, sizeof( line ), "%d", field.keys() );
        c.text_at_height( 902, 9, NORMAL, 26, WHITE, line );
    }

    const int seconds = field.now() * TICK_MS / 1000;
    std::snprintf( line, sizeof( line ), "%d:%02d", seconds / 60, seconds % 60 );
    c.text_at_height( 760, 9, NORMAL, 26, SOFT, line );

    const Box again = restart_box( c.width() ), menu = menu_box( c.width() );
    c.ui_round_rect( again.x, again.y, again.w, again.h, 9, BUTTON );
    c.ui_round_rect( menu.x, menu.y, menu.w, menu.h, 9, BUTTON );
    label( c, again, "Opnieuw", WHITE, 24 );
    label( c, menu, "Velden", WHITE, 24 );

    if ( OWN_TOUCH_BUTTONS && field.dynamite() && field.status() == Status::Playing ) {
        const Box b = bomb_box( c.width(), c.height() );
        label( c, { b.x, b.y + 66, b.w, 34 }, "Bom", WHITE, 26 );
    }

    if ( OWN_TOUCH_BUTTONS && hap.seen && field.status() == Status::Playing ) {
        const Box b = hap_box( c.height() );
        label( c, { b.x, b.y + 66, b.w, 34 }, "Hap", WHITE, 26 );
    }

    const auto banner = [&]( const char* words, uint16_t color ) {
        const int w = c.text_width_at_height( words, NORMAL, 28 ) + 48;
        // Never over the hero.
        const bool low = field.player_y() * TILE - int( camera_y ) > c.height() * 2 / 3 - BAR;
        const Box b{ ( c.width() - w ) / 2, low ? BAR + 24 : c.height() - 74, w, 50 };
        c.ui_round_rect( b.x, b.y, b.w, b.h, 14, PANEL );
        label( c, b, words, color, 28 );
    };

    if ( field.status() == Status::Playing ) {
        if ( !field.possible() ) banner( "Er is te weinig goud over. Tik op Opnieuw of druk op R.", GOLD_TEXT );
        else if ( news && clock_now - news_at < 2500 ) banner( news, 0xD5FF );
        else if ( field.exit_open() && field.now() % 40 < 30 ) banner( "Genoeg goud! Ga naar de poort.", 0x9FF3 );
        else if ( clock_now - started_at < TIP_MS ) banner( level.tip, WHITE );
        return;
    }

    const bool won = field.status() == Status::Won;
    if ( clock_now - ended_at < uint32_t( won ? WON_WAIT_MS : DEAD_WAIT_MS ) ) return;

    const Box b{ c.width() / 2 - 280, c.height() / 2 - 110, 560, 220 };
    c.ui_round_rect( b.x, b.y, b.w, b.h, 22, PANEL );
    label( c, { b.x, b.y + 24, b.w, 56 }, won ? "Gelukt!" : "Au!", won ? 0x9FF3 : RED, 52 );

    if ( won ) std::snprintf( line, sizeof( line ), record ? "%d:%02d, je beste tijd" : "%d:%02d", seconds / 60, seconds % 60 );
    else std::snprintf( line, sizeof( line ), "Je had %d van de %d goud.", field.gold(), field.needed() );
    label( c, { b.x, b.y + 92, b.w, 34 }, line, WHITE, 28 );

    const char* next = !won ? "Tik of druk op Enter voor nog een keer" : current + 1 < LEVEL_COUNT
        ? "Tik of druk op Enter voor het volgende veld" : "Dat was het laatste veld. Knap gedaan!";
    label( c, { b.x, b.y + 154, b.w, 34 }, next, SOFT, 24 );
}

void draw_menu( PocketOSAppContext& c ) {
    c.draw_rgb565_frame( c.width(), c.height(), render_menu, &c, true );
    c.text_at_height( 60, 84, NORMAL, 72, 0xFB46, "CASIBARI" );
    c.text_at_height( 62, 160, NORMAL, 26, WHITE, "Eet het groen, pak het goud," );
    c.text_at_height( 62, 190, NORMAL, 26, WHITE, "pas op voor de keien." );
    c.text_at_height( 62, 540, NORMAL, 24, SOFT, "Pijltjes, of sleep met je vinger: lopen" );
    c.text_at_height( 62, 570, NORMAL, 24, SOFT, "WASD, of Hap vasthouden: happen" );
    c.text_at_height( 62, 600, NORMAL, 24, SOFT, "B: dynamiet   R: opnieuw" );

    int done = 0;
    for ( int n = 0; n < LEVEL_COUNT; ++n ) done += save.best[n] != 0;
    char line[64];
    std::snprintf( line, sizeof( line ), "Kies een veld. Gehaald: %d van %d", done, LEVEL_COUNT );
    c.text_at_height( 502, 58, NORMAL, 28, WHITE, line );

    const int page = choice / PAGE;
    for ( int p = 0; p < PAGES; ++p ) {
        const Box b = page_box( p, c.width() );
        c.ui_round_rect( b.x, b.y, b.w, b.h, 12, p == page ? 0xFE8A : BUTTON );
        label( c, b, PAGE_NAMES[p], p == page ? 0x2104 : WHITE, 24 );
    }

    for ( int n = page * PAGE; n < std::min( LEVEL_COUNT, ( page + 1 ) * PAGE ); ++n ) {
        const Box b = level_box( n, c.width(), c.height() );
        const bool active = n == choice;
        if ( active ) c.ui_round_rect( b.x - 4, b.y - 4, b.w + 8, b.h + 8, 18, 0xFE8A );
        c.ui_round_rect( b.x, b.y, b.w, b.h, 15, active ? 0x4A2D : PANEL );

        std::snprintf( line, sizeof( line ), "%d", n + 1 );
        c.text_at_height( b.x + 16, b.y + 10, NORMAL, 40, active ? WHITE : SOFT, line );
        c.text_at_height( b.x + 16, b.y + b.h - 36, NORMAL, 24, WHITE, LEVELS[n].name );

        if ( save.best[n] ) {
            const uint32_t s = save.best[n] * TICK_MS / 1000;
            std::snprintf( line, sizeof( line ), "%u:%02u", unsigned( s / 60 ), unsigned( s % 60 ) );
            const int w = c.text_width_at_height( line, NORMAL, 26 );
            c.text_at_height( b.x + b.w - w - 16, b.y + 16, NORMAL, 26, 0x9FF3, line );
        }
    }
}

Dir direction( float x, float y ) {
    if ( std::fabs( x ) < .5f && std::fabs( y ) < .5f ) return Dir::None;
    return std::fabs( x ) >= std::fabs( y ) ? ( x > 0 ? Dir::Right : Dir::Left ) : ( y > 0 ? Dir::Down : Dir::Up );
}

// Put a finger anywhere and drag: the hero keeps walking that way.
Dir steer( PocketOSAppContext& c ) {
    const bool down = c.service_bool( "INPUT", "touching" );
    const int x = c.service_int( "INPUT", "x" ), y = c.service_int( "INPUT", "y" );

    if ( down && !finger ) {
        hap.drag = false;
        steering = y > BAR && ( !OWN_TOUCH_BUTTONS || ( !hap_box( c.height() ).holds( x, y ) && !( field.dynamite() && bomb_box( c.width(), c.height() ).holds( x, y ) ) ) );
        anchor_x = x;
        anchor_y = y;
    }
    finger = down;
    if ( !down || !steering ) { steering = steering && down; return Dir::None; }

    const int dx = x - anchor_x, dy = y - anchor_y, far = std::max( std::abs( dx ), std::abs( dy ) );
    if ( far < 22 ) return Dir::None;

    // The centre follows the finger, so turning back is a short move.
    if ( far > 70 ) {
        anchor_x += dx * ( far - 70 ) / far;
        anchor_y += dy * ( far - 70 ) / far;
    }
    return std::abs( dx ) >= std::abs( dy ) ? ( dx > 0 ? Dir::Right : Dir::Left ) : ( dy > 0 ? Dir::Down : Dir::Up );
}

bool pressed( PocketOSAppContext& c, const char* key, uint32_t& last ) {
    const auto now = uint32_t( c.service_int( "INPUT", key ) );
    const bool yes = now != last;
    last = now;
    return yes;
}

bool proceed( PocketOSAppContext& c ) {
    const uint32_t wait = field.status() == Status::Won ? WON_WAIT_MS : DEAD_WAIT_MS;
    if ( field.status() == Status::Playing || c.millis() - ended_at < wait ) return false;

    if ( field.status() == Status::Dead ) open_level( c, current );
    else if ( current + 1 < LEVEL_COUNT ) open_level( c, current + 1 );
    else open_menu();
    return true;
}

void update_menu( PocketOSAppContext& c ) {
    const Dir d = direction( c.service_float( "INPUT", "move_x" ), c.service_float( "INPUT", "move_y" ) );

    if ( d == Dir::None ) menu_released = true;
    else if ( menu_released ) {
        menu_released = false;
        const auto s = step_of( d );

        // Past the side of a page comes the next page, on the same row.
        const int column = choice % 3 + s.x, row = choice % PAGE / 3 + s.y;
        const int turn = column < 0 ? -1 : column > 2 ? 1 : 0;
        const int next = ( choice / PAGE + turn ) * PAGE + row * 3 + ( column + 3 ) % 3;
        if ( row >= 0 && row < PAGE / 3 && next >= 0 && next < LEVEL_COUNT ) { choice = next; sound.play( Sfx::Select ); }
    }

    if ( pressed( c, "primary_count", primary ) ) open_level( c, choice );
    pressed( c, "secondary_count", secondary );
    pressed( c, "reset_count", reset );
}

void update_play( PocketOSAppContext& c ) {
    const Dir bite = direction( c.service_float( "INPUT", "look_x" ), c.service_float( "INPUT", "look_y" ) );
    const Dir keys = direction( c.service_float( "INPUT", "move_x" ), c.service_float( "INPUT", "move_y" ) );
    const Dir drag = steer( c );
    const Dir before = held;
    held = bite != Dir::None ? bite : keys != Dir::None ? keys : drag;

    // A drag that has bitten never turns into a walk, whichever thumb lifts first.
    if ( drag != Dir::None && ( hap.down || hap.locked ) ) hap.drag = hap.used = true;
    if ( !steering ) hap.drag = false;
    bite_held = bite != Dir::None || ( keys == Dir::None && drag != Dir::None && hap.drag );
    if ( held != Dir::None && held != before ) { tapped = held; tapped_bite = bite_held; }

    if ( pressed( c, "primary_count", primary ) && !proceed( c ) ) bomb_asked = true;
    if ( pressed( c, "reset_count", reset ) ) open_level( c, current );
    if ( pressed( c, "secondary_count", secondary ) ) { open_menu(); return; }

    // After a pause of the browser the game goes on where it was.
    const uint32_t now = c.millis();
    if ( now - tick_at > TICK_MS * 4 ) tick_at = now - TICK_MS;
    while ( now - tick_at >= TICK_MS ) { tick_at += TICK_MS; step_game( c ); }
}

void move_camera( PocketOSAppContext& c, float dt ) {
    const auto& hero = field.at( field.player_x(), field.player_y() );
    const float view_w = c.width(), view_h = float( c.height() - BAR );
    const float all_w = float( field.width() * TILE ), all_h = float( field.height() * TILE );
    float x = ( float( field.player_x() ) + .5f ) * TILE, y = ( float( field.player_y() ) + .5f ) * TILE;

    if ( hero.kind == Kind::Player && hero.since == field.now() ) {
        const float left = 1 - std::min( 1.f, float( clock_now - tick_at ) / TICK_MS );
        x += float( hero.from_x ) * left * TILE;
        y += float( hero.from_y ) * left * TILE;
    }

    const float to_x = all_w <= view_w ? ( all_w - view_w ) / 2 : std::clamp( x - view_w / 2, 0.f, all_w - view_w );
    const float to_y = all_h <= view_h ? ( all_h - view_h ) / 2 : std::clamp( y - view_h / 2, 0.f, all_h - view_h );
    const float k = camera_x == -1 && camera_y == -1 ? 1 : 1 - std::exp( -dt * 7 );
    camera_x += ( to_x - camera_x ) * k;
    camera_y += ( to_y - camera_y ) * k;
}

void init( PocketOSAppContext& c ) {
    art.make();

    Save stored;
    std::size_t size = 0;
    if ( c.read_file( SAVE_PATH, &stored, sizeof( stored ), size ) ) {
        if ( size == sizeof( Save ) && std::memcmp( stored.tag, "CSB2", 4 ) == 0 ) save = stored;
        else if ( size == sizeof( OldSave ) && std::memcmp( stored.tag, "CSB1", 4 ) == 0 )
            std::copy_n( stored.best, 24, save.best );
    }

    streaming = c.stream_pcm( []( void*, int16_t* out, std::size_t frames ) { sound.render( out, frames ); }, nullptr );
    primary = uint32_t( c.service_int( "INPUT", "primary_count" ) );
    secondary = uint32_t( c.service_int( "INPUT", "secondary_count" ) );
    reset = uint32_t( c.service_int( "INPUT", "reset_count" ) );
    c.set_core_mode( PocketOSCoreMode::NoBrakes );

    // Coming back from HOME continues the same field.
    tick_at = frame_at = c.millis();
    if ( screen == View::Menu ) open_menu();
}

void exit( PocketOSAppContext& c ) {
    if ( streaming ) c.stream_pcm( nullptr, nullptr );
    streaming = false;
    c.set_core_mode( PocketOSCoreMode::SleepyCore );
}

void update( PocketOSAppContext& c ) {
    clock_now = c.millis();
    screen_height = c.height();
    if ( OWN_TOUCH_BUTTONS && c.service_bool( "INPUT", "touching" ) ) hap.seen = true;
    const float dt = std::min( .1f, float( clock_now - frame_at ) / 1000.f );
    frame_at = clock_now;

    if ( screen == View::Menu ) update_menu( c );
    else update_play( c );

    if ( screen == View::Menu ) { draw_menu( c ); c.invalidate(); return; }

    // Dust drifts the way things fall, as a reminder.
    if ( field.gravity() != Dir::Down && specks.size() < 400 ) {
        const auto s = step_of( field.gravity() );
        const float speed = 90 + rnd() * 120;
        specks.push_back( { camera_x + rnd() * float( c.width() ), camera_y + rnd() * float( c.height() ),
            float( s.x ) * speed, float( s.y ) * speed, 1100, 1100, 2, 0xBD5F, 0 } );
    }

    for ( auto& s : specks ) {
        s.life -= int( dt * 1000 );
        s.x += s.vx * dt;
        s.y += s.vy * dt;
        s.vy += s.gravity * dt;
    }
    specks.erase( std::remove_if( specks.begin(), specks.end(), []( const Speck& s ) { return s.life <= 0; } ), specks.end() );
    shake = std::max( 0.f, shake - dt * 26 );

    move_camera( c, dt );
    draw_play( c );
    c.invalidate();
}

bool event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( e.type != PocketOSEventType::Tap ) return screen == View::Play;

    if ( screen == View::Menu ) {
        for ( int p = 0; p < PAGES; ++p )
            if ( page_box( p, c.width() ).holds( e.x, e.y ) ) { choice = p * PAGE; sound.play( Sfx::Select ); return true; }

        const int first = choice / PAGE * PAGE;
        for ( int n = first; n < std::min( LEVEL_COUNT, first + PAGE ); ++n )
            if ( level_box( n, c.width(), c.height() ).holds( e.x, e.y ) ) { open_level( c, n ); return true; }
        return false;
    }

    if ( restart_box( c.width() ).holds( e.x, e.y ) ) open_level( c, current );
    else if ( menu_box( c.width() ).holds( e.x, e.y ) ) open_menu();
    else if ( proceed( c ) ) return true;
    else if ( on_bite_button( e.x, e.y ) ) hap.locked = !hap.locked;
    else if ( OWN_TOUCH_BUTTONS && bomb_box( c.width(), c.height() ).holds( e.x, e.y ) ) bomb_asked = true;
    return true;
}

} // namespace

const Game& game() { return field; }

bool on_bite_button( int x, int y ) {
    return OWN_TOUCH_BUTTONS && hap.seen && screen == View::Play && field.status() == Status::Playing && hap_box( screen_height ).holds( x, y );
}

void bite_button( bool down ) {
    if ( down == hap.down ) return;
    hap.down = down;
    if ( down ) { hap.since = clock_now; hap.used = false; }
    else if ( !hap.used && clock_now - hap.since < 350 ) hap.locked = !hap.locked;
}

View view() { return screen; }
int level() { return current; }
int selected() { return choice; }
uint32_t best_ticks( int n ) { return n >= 0 && n < LEVEL_COUNT ? save.best[n] : 0; }

PocketOSApp descriptor() {
    return make_descriptor( "CASIBARI", "Digging among falling boulders", pocket_os_app_icon( "FLAPPY" ),
        init, update, exit, event, nullptr, 0, nullptr, 0, 0xE9A4, true, true,
        PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite );
}

} // namespace casibari
