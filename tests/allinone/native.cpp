//
//  PocketOS Labs - ALL IN ONE FAST
//  One pinned Core, real Silk navigation, native apps and guest bridge.
//

#include "../../src/allinone/host.h"
#include "../../src/apps/casibari/casibari.h"
#include "../../src/apps/raith_arcade/game.h"
#include "../../src/apps/raith_arcade/ninja_chess_rules.h"
#include "../../src/apps/gravitom/gravitom.h"
#include "../../src/apps/hellyard/hellyard.h"
#include "../../src/apps/hekta/studio.h"
#include "../../src/apps/koper/koper.h"
#include "../../src/apps/riddim_live/app.h"
#include "../../src/apps/yuana/yuana.h"
#include "apps/launcher/catalogue.h"
#include "pocketos/contracts/Gamepad.h"
#include "apps/launcher/layout.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>

namespace {
unsigned checks = 0;
uint32_t clock_ms = 0;
std::string identity;

void check( bool ok, const char* message ) {
    if ( !ok ) {
        std::cerr << "FAIL: " << message << " (active=" << allinone_active() << ", clock=" << clock_ms << ")\n";
        std::exit( 1 );
    }
    ++checks;
}

void ticks( uint32_t duration ) {
    for ( const auto end = clock_ms + duration; clock_ms < end; clock_ms += 34 ) allinone_step( clock_ms );
}

void tap( int x, int y ) {
    allinone_touch( x, y, 1 ); ticks( 136 );
    allinone_touch( x, y, 0 ); ticks( 272 );
}

void tap_riddim( int x, int y ) { tap( x * 4 / 3, y * 4 / 3 ); }

void hellyard_key( int code ) {
    allinone_hid( code, 1 ); ticks( 136 );
    allinone_hid( code, 0 ); ticks( 136 );
}

bool active( const char* id ) { return std::string( allinone_active() ) == id; }

void same_core() {
    check( allinone_boot_count() == 1, "exactly one Core boot" );
    check( identity == allinone_euid(), "same Core registry EUID" );
}

uint64_t framebuffer_hash() {
    const auto* pixels = allinone_pixels();
    check( pixels != nullptr, "RGB565 framebuffer exposed" );
    uint64_t hash = 14695981039346656037ull;
    for ( size_t i = 0, n = size_t( allinone_width() ) * allinone_height(); i < n; ++i ) {
        hash ^= pixels[i]; hash *= 1099511628211ull;
    }
    return hash;
}

size_t distinct_colors() {
    const auto* pixels = allinone_pixels();
    std::set<uint16_t> colors;
    for ( size_t i = 0, n = size_t( allinone_width() ) * allinone_height(); i < n; i += 13 ) colors.insert( pixels[i] );
    return colors.size();
}

void home() {
    allinone_home(); ticks( 1000 );
    check( active( "LAUNCHER" ), "HOME goes back to real Silk launcher" );
    check( allinone_external_id() == 0, "guest is inactive at HOME" );
    same_core();
}

void tile( const char* id ) {
    if ( !active( "LAUNCHER" ) ) home();
    size_t count = 0;
    const auto* apps = pocket_os_default_apps( count );
    pocketos_launcher::VisibleCatalogue catalogue( int( count ), [&]( int i ) { return apps[i].id; } );
    const pocketos_launcher::Layout layout( allinone_width(), allinone_height(), catalogue.count );
    check( layout.valid(), "real pinned launcher geometry valid" );
    int slot = -1;
    for ( int i = 1; i < catalogue.count; ++i ) if ( std::string( apps[catalogue.at( i )].id ) == id ) slot = i - 1;
    check( slot >= 0, "app has actual registered Silk tile" );
    const int page = slot / layout.page_size;
    if ( layout.page_count > 1 ) { check( layout.direct_pages(), "launcher has direct page selectors" ); tap( layout.dot_x( page ), layout.bottom + 5 ); ticks( 700 ); }
    slot %= layout.page_size;
    const auto before = framebuffer_hash();
    tap( layout.x( slot % layout.columns ) + layout.tile_width / 2,
         layout.y( slot / layout.columns ) + layout.tile_height / 2 );
    ticks( 1100 );
    check( active( id ), "touching real Silk tile launches requested app" );
    check( framebuffer_hash() != before && distinct_colors() > 2, "real compositor changes to app UI" );
    same_core();
    std::cout << "PASS Silk tile " << id << '\n';
}

void pulse( bool open ) {
    allinone_pulse(); ticks( 900 );
    check( bool( allinone_pulse_open() ) == open, "real Silk PULSE state changes" );
    same_core();
}

} // namespace

int main() {
    check( allinone_start( 0x10203040u, 0x50607080u ), "boot real PocketOS" );
    ticks( 8200 );
    check( allinone_booted() && active( "LAUNCHER" ), "boot completed at launcher" );
    check( allinone_width() == 1280 && allinone_height() == 720, "shared native display dimensions" );
    check( allinone_app_count() == 14, "one launcher plus thirteen actual apps" );
    check( allinone_frames() > 0 && distinct_colors() > 3, "launcher presents nonempty RGB565 frames" );
    identity = allinone_euid();
    check( !identity.empty(), "readable native boot identity" );
    same_core();

    // Native RIDDIM actually plays its default factory project through shared PCM.
    tile( "RIDDIM" );
    check( riddim_live::attached() && riddim_live::state().bpm() == 84, "RIDDIM attaches with original factory reggae project" );
    tap_riddim( 365, 30 );
    check( riddim_live::state().playing(), "RIDDIM Play responds to real touch" );
    bool audible = false;
    for ( int i = 0; i < 80; ++i ) {
        ticks( 34 );
        const auto* pcm = allinone_audio();
        const auto frames = allinone_audio_frames();
        check( pcm && frames > 0, "shared audio provides PCM" );
        for ( size_t j = 0; j < size_t( frames ) * 2; ++j ) audible |= pcm[j] != 0;
        if ( audible ) break;
    }
    check( audible, "original RIDDIM synthesis actually reaches central PCM" );
    const int volume = allinone_volume();
    pulse( true );
    const auto* quiet = allinone_audio();
    check( std::all_of( quiet, quiet + 2 * allinone_audio_frames(), []( int16_t v ) { return v == 0; } ), "PULSE silences shared native PCM" );
    pulse( false );
    check( active( "RIDDIM" ) && allinone_volume() == volume, "PULSE shares state and resumes same app" );
    if ( riddim_live::state().playing() ) tap_riddim( 365, 30 );
    const bool dark = allinone_theme_dark() != 0;
    tap_riddim( 865, 30 );
    check( bool( allinone_theme_dark() ) != dark, "RIDDIM Theme updates shared Core state" );
    const int shared_theme = allinone_theme_dark();

    // Exercise a genuine native Save Project through the central storage
    // contract; verify structure, revision, owner isolation, and bounds.
    int project = -1;
    for ( int i = 0; i < allinone_file_count(); ++i )
        if ( std::string( allinone_file_path( i ) ) == "apps/riddim-v2.project" ) project = i;
    check( project >= 0, "RIDDIM file slot present in shared store" );
    const auto revision = allinone_file_revision( project );
    tap_riddim( 350, 510 ); tap_riddim( 596, 332 ); tap_riddim( 245, 402 ); ticks( 400 );
    check( allinone_file_revision( project ) > revision && allinone_file_size( project ) > 100, "native SAVE persists a real RIDDIM project" );
    const auto* saved = allinone_file_data( project );
    check( saved && std::string( reinterpret_cast<const char*>( saved ), 4 ) == "RV2P", "RIDDIM saved valid project signature" );
    check( !allinone_file_write( "../outside", saved, 4 ), "shared store rejects arbitrary host paths" );
    check( !allinone_file_write( allinone_file_path( project ), nullptr, 4 ), "shared store rejects null nonempty payload" );
    check( !allinone_file_write( allinone_file_path( project ), saved, 1024 * 1024 ), "project store enforces size cap" );
    const auto saved_revision = allinone_file_revision( project );
    home();
    check( !riddim_live::attached(), "inactive synth detaches shared PCM" );

    // CAD edits, not just descriptors or a menu screenshot.
    tile( "HEKTA" );
    check( hekta::studio::active(), "HEKTA Studio is live" );
    check( allinone_theme_dark() == shared_theme, "shared theme survives HEKTA switch" );
    const size_t sketches = hekta::studio::document().sketches.size();
    tap( 158, 89 ); tap( 340, 200 );
    check( hekta::studio::document().sketches.size() == sketches + 1, "HEKTA native point drawing" );
    home();

    tile( "RIZZISTA" );
    tap( 640, 523 ); ticks( 650 );
    const auto schematic = pocketos::koper::situation();
    check( schematic.find( "555 Blinker" ) != std::string::npos, "RIZZISTA opens actual pinned 555 schematic" );
    home();

    tile( "GRAVITOM" );
    check( allinone_game_ready(), "GRAVITOM ready" );
    const float orbit_before=gravitom::overview_yaw();
    allinone_gamepad(1,0,32767,0,0,0,0,0); ticks(200); allinone_gamepad(1,0,0,0,0,0,0,0); ticks(80);
    check( gravitom::overview_yaw()!=orbit_before, "GRAVITOM deck orbits overview" );
    allinone_gamepad(1,1,0,0,0,0,0,0); ticks(100); allinone_gamepad(1,0,0,0,0,0,0,0); ticks(1000);
    check( gravitom::aim_phase()==1, "GRAVITOM deck enters first AIM stage" );
    const int old_target=gravitom::selected_target();
    allinone_gamepad(1,0,32767,0,0,0,0,0); ticks(100); allinone_gamepad(1,0,0,0,0,0,0,0); ticks(100);
    check( gravitom::selected_target()!=old_target, "GRAVITOM deck selects different body region" );
    const int chosen_target=gravitom::selected_target();
    allinone_gamepad(1,1,0,0,0,0,0,0); ticks(100); allinone_gamepad(1,0,0,0,0,0,0,0); ticks(500);
    check( gravitom::aim_phase()==2, "GRAVITOM deck enters angle stage" );
    const float yaw_before=gravitom::direction_yaw();
    allinone_gamepad(1,0,32767,0,0,-32767,0,0); ticks(200); allinone_gamepad(1,0,0,0,0,0,0,0); ticks(100);
    check( gravitom::direction_yaw()!=yaw_before && gravitom::launch_force()<100, "GRAVITOM angle and force through deck" );
    const int lower_force=gravitom::launch_force();
    allinone_gamepad(1,0,0,0,0,32767,0,0); ticks(200); allinone_gamepad(1,0,0,0,0,0,0,0); ticks(100);
    check( gravitom::launch_force()>lower_force, "GRAVITOM Force + matches keyboard force direction" );

    home();

    tile( "CASIBARI" );
    check( casibari::view() == casibari::View::Menu, "CASIBARI native menu" );
    allinone_gamepad(1,1,0,0,0,0,0,0); ticks(100); allinone_gamepad(1,0,0,0,0,0,0,0); ticks(100);
    check( casibari::view() == casibari::View::Play, "CASIBARI native field opens" );
    const int field = casibari::level();
    const auto& puzzle=casibari::game();
    const int px=puzzle.player_x(),py=puzzle.player_y();
    // Select a traversable neighbour so this verifies actual walking, not simply the mask.
    const std::array<casibari::Dir,4> dirs={casibari::Dir::Right,casibari::Dir::Left,casibari::Dir::Up,casibari::Dir::Down};
    for(const auto dir:dirs){
        const auto d=casibari::step_of(dir);
        const auto kind=puzzle.at(px+d.x,py+d.y).kind;
        if(kind!=casibari::Kind::Empty&&kind!=casibari::Kind::Bush&&kind!=casibari::Kind::Gold)continue;
        allinone_gamepad(1,0,d.x*32767,-d.y*32767,0,0,0,0); ticks(200);
        allinone_gamepad(1,0,0,0,0,0,0,0); ticks(100);
        break;
    }
    check( puzzle.player_x()!=px || puzzle.player_y()!=py, "CASIBARI deck walks real field" );
    check( !casibari::on_bite_button(90,600), "CASIBARI does not expose duplicate hidden deck button" );
    home();

    tile( "YUANA" ); ticks( 1200 );
    check( yuana::screen() == yuana::Screen::Title, "YUANA runs on shared display, not WrongSize" );
    allinone_gamepad(1,1,0,0,0,0,0,0); ticks(100); allinone_gamepad(1,0,0,0,0,0,0,0); ticks(100);
    check( yuana::screen() == yuana::Screen::Map, "YUANA title opens actual level map" );
    home();

    // The eleventh tile is a native game, not another Core or a redirect.
    tile( "HELLYARD" );
    check( allinone_external_id() == 0 && hellyard::screen() == hellyard::Screen::Title, "HELLYARD native title on shared 1280x720 device" );
    // The game's menu uses 540-unit coordinates scaled by 4/3 on this device.
    tap( 640, 388 );
    check( hellyard::screen() == hellyard::Screen::Hero, "HELLYARD touch opens hero selection" );
    tap( 268, 557 );
    check( hellyard::screen() == hellyard::Screen::Field, "HELLYARD touch confirms the hero" );
    tap( 268, 577 );
    check( hellyard::screen() == hellyard::Screen::Level, "HELLYARD touch confirms the arena" );
    tap( 640, 348 );
    for ( int i = 0; i < 400 && hellyard::screen() != hellyard::Screen::Fight; ++i ) ticks( 34 );
    check( hellyard::screen() == hellyard::Screen::Fight && !hellyard::together(), "HELLYARD opens a real solo fight" );
    const auto at = hellyard::fight().fighters[0].at;
    const auto initial_steps = hellyard::fight().steps;
    allinone_hid( 26, 1 ); ticks( 850 ); allinone_hid( 26, 0 ); ticks( 68 ); // W
    const auto walked = hellyard::fight().fighters[0].at;
    check( hellyard::fight().steps > initial_steps && std::abs( walked.x - at.x ) + std::abs( walked.z - at.z ) > 500, "HELLYARD HID moves a real fighter" );
    int hellyard_save = -1;
    for ( int i = 0; i < allinone_file_count(); ++i )
        if ( std::string( allinone_file_path( i ) ) == hellyard::SAVE_FILE ) hellyard_save = i;
    check( hellyard_save >= 0 && allinone_file_size( hellyard_save ) == hellyard::SAVE_BYTES, "HELLYARD choices persist via shared bounded store" );
    pulse( true );
    const auto pulse_steps = hellyard::fight().steps;
    ticks( 500 );
    check( hellyard::fight().steps == pulse_steps, "HELLYARD solo fight stops behind PULSE" );
    pulse( false );
    check( hellyard::screen() == hellyard::Screen::Paused, "HELLYARD retains paused fight on PULSE close" );
    hellyard_key( 40 ); // Enter
    check( hellyard::screen() == hellyard::Screen::Fight && hellyard::fight().steps > pulse_steps, "HELLYARD resumes real fight after PULSE" );
    home();
    const auto home_steps = hellyard::fight().steps;
    ticks( 500 );
    check( hellyard::fight().steps == home_steps, "HELLYARD solo fight stops behind HOME" );
    tile( "HELLYARD" );
    check( hellyard::screen() == hellyard::Screen::Paused && hellyard::fight().steps == home_steps, "HELLYARD retains its paused game across Silk app switches" );
    home();

    tile( "HEKTA" );
    check( hekta::studio::document().sketches.size() == sketches + 1, "HEKTA unsaved work survives app switches" );
    home();
    tile( "RIZZISTA" );
    check( pocketos::koper::situation() == schematic, "RIZZISTA open schematic survives switches" );
    home();
    tile( "GRAVITOM" );
    check( gravitom::mode() == 1 && gravitom::aim_phase()==2 && gravitom::selected_target()==chosen_target, "GRAVITOM selected impact and AIM stage retained" );
    home();
    tile( "CASIBARI" );
    check( casibari::view() == casibari::View::Play && casibari::level() == field, "CASIBARI field retained" );
    home();
    tile( "YUANA" );
    check( yuana::screen() == yuana::Screen::Map, "YUANA level map retained" );
    home();
    tile( "RIDDIM" );
    check( riddim_live::attached() && riddim_live::state().bpm() == 84, "RIDDIM resumes same original project" );
    check( allinone_file_revision( project ) == saved_revision && allinone_file_size( project ) > 100, "shared project bytes retained across app switches" );
    home();

    // Original RAITH Arcade games use the shared RGB565 Core and real touch.
    auto arcade_tap = [](int x, int y) { tap(40 + x * 3 / 2, y * 3 / 2); };
    tile("DOEKIE");
    check(doekie_piece(1)==0 && doekie_piece(5)==0, "Doekie starts with the original first puzzle");
    arcade_tap(675,428); ticks(1800);
    check(doekie_mode()==4 && doekie_stars()==0, "original incomplete rail reaches retry, no star");
    arcade_tap(180,240); arcade_tap(532,240);
    check(doekie_piece(1)==1 && doekie_piece(5)==1, "touch repairs both missing original rails");
    arcade_tap(675,428); ticks(3000);
    check(doekie_mode()==3 && doekie_stars()==1, "repaired original coaster passes and awards one star");
    home(); tile("DOEKIE");
    check(doekie_mode()==3 && doekie_stars()==1, "Doekie retains progress across HOME");
    arcade_tap(482,428);
    check(doekie_mode()==0 && doekie_stars()==1, "next original puzzle unlocks");
    home();

    tile("NINJACHESS");
    check(ninja_turn()==1 && ninja_piece(52)==ninja_rules::P, "original chess initial position");
    arcade_tap(122,219); // local two-player match
    arcade_tap(470,370); arcade_tap(470,266);
    check(ninja_turn()==-1 && ninja_piece(52)==0 && ninja_piece(36)==ninja_rules::P, "touch plays e2-e4");
    arcade_tap(470,110); arcade_tap(470,214);
    check(ninja_turn()==1 && ninja_piece(12)==0 && ninja_piece(28)==-ninja_rules::P, "local opponent plays e7-e5");
    pulse(true); pulse(false);
    home(); tile("NINJACHESS");
    check(ninja_piece(36)==ninja_rules::P && ninja_piece(28)==-ninja_rules::P, "chess board survives HOME/PULSE");
    arcade_tap(122,171); // computer match resets the board
    arcade_tap(470,370); arcade_tap(470,266); ticks(1500);
    check(ninja_turn()==1 && ninja_piece(36)==ninja_rules::P, "original computer responds to e2-e4");
    home();

    using namespace ninja_rules;
    auto original=initial();
    check(moves(original).n==20 && !legal(original,{52,28,Q}), "original chess legal opening moves");
    auto fool=apply(apply(apply(apply(original,{53,45,Q}),{12,28,Q}),{54,38,Q}),{3,39,Q});
    check(ninja_rules::check(fool,1) && moves(fool).n==0, "original chess detects Fool's Mate");

    // External descriptors are real Core apps. This native gate tests only the
    // handoff/pause and frame bridge with a diagnostic color pattern: no game
    // assets, gameplay, third-party engine boot, or game fixture is claimed.
    const char* guests[] = { "DOOM", "WOLF3D", "NEVERBALL", "STK" };
    const std::array<uint16_t, 4> diagnostic{ 0xf800, 0x07e0, 0x001f, 0xffff };
    for ( int i = 0; i < 4; ++i ) {
        tile( guests[i] );
        check( allinone_external_id() == i + 1, "active descriptor identifies its engine only" );
        if ( i == 0 ) {
            check( allinone_doom_mask() == 0, "DOOM controller starts neutral" );
            allinone_gamepad( 1, Gamepad::R1 | Gamepad::X | Gamepad::A | Gamepad::Start, -32767, 32767, 32767, 0, 0, 0 );
            check( allinone_doom_mask() == ( 1u | 8u | 16u | 32u | 64u | 128u | 256u ), "forward turn strafe and four action bits combine" );
            allinone_gamepad( 1, 0, 32768, -32768, -32768, 0, -1, 65536 );
            check( allinone_doom_mask() == ( 2u | 4u | 16u | 512u ), "axes and trigger clamp to valid Gamepad state" );
            allinone_gamepad( 1, Gamepad::Up | Gamepad::Left, 0, 0, 0, 0, 0, 0 );
            check( allinone_doom_mask() == 5u, "physical D-pad controls DOOM" );
            allinone_gamepad( 0, Gamepad::R1, 0, 32767, 0, 0, 0, 0 );
            check( allinone_doom_mask() == 0, "disconnected pad is neutral" );
            allinone_gamepad( 1, Gamepad::R1, 0, 32767, 0, 0, 0, 0 );
        } else {
            check( allinone_doom_mask() == 0, "no DOOM input leaks into other guests" );
            allinone_gamepad(1,0,32767,32767,32767,0,0,0);
            check( allinone_guest_mask()==(i<3?521u:9u), "guest-specific movement mask" );
            allinone_gamepad(0,0,0,0,0,0,0,0);
            check( allinone_guest_mask()==0, "guest controller disconnect clears input" );
        }
        check( !allinone_external_frame( ( i + 1 ) % 4 + 1, diagnostic.data(), 2, 2 ), "rejects frame from inactive guest" );
        check( !allinone_external_frame( i + 1, diagnostic.data(), 1921, 2 ), "rejects oversized frame before reading it" );
        check( allinone_external_frame( i + 1, diagnostic.data(), 2, 2 ), "active guest frame accepted" ); ticks( 250 );
        const auto* surface = allinone_pixels();
        check( surface[180 * 1280 + 460] == diagnostic[0] && surface[180 * 1280 + 820] == diagnostic[1] &&
               surface[540 * 1280 + 460] == diagnostic[2] && surface[540 * 1280 + 820] == diagnostic[3], "diagnostic guest frame really composed into central RGB565 surface" );
        pulse( true );
        check( allinone_external_id() == 0 && active( guests[i] ), "PULSE pauses guest without relaunching Core" );
        check( allinone_doom_mask() == 0, "PULSE releases gamepad" );
        check( !allinone_external_frame( i + 1, diagnostic.data(), 2, 2 ), "paused guest cannot submit stale frames" );
        pulse( false );
        check( allinone_external_id() == i + 1, "same guest resumes when PULSE closes" );
        check( allinone_doom_mask() == 0, "resumed gamepad is neutral" );
        home();
    }

    // Second boot is rejected or idempotent and cannot replace identity.
    (void) allinone_start( 1u, 2u ); ticks( 100 ); same_core();
    check( active( "LAUNCHER" ), "second start cannot replace original Core" );
    std::cout << "ALL IN ONE native FAST PASS: " << checks << " checks; nine real native apps, four external descriptor handoffs, one Core EUID " << identity << '\n';
}

