//
//  PocketOS Labs - HELLYARD - the five fields
//

// Includes
#include "arena.h"
#include <array>
#include <vector>

namespace hellyard {
namespace {

struct Built {
    std::vector<Solid> solids;
    std::vector<Spot> barrels;
    std::vector<Store> stores;
    std::vector<Pad> pads;
    Arena arena{};

    static Spot turned( Spot s ) { return { -s.x, s.y, -s.z }; }

    // From (x, y, z) with a size, in centimetres.
    void one( int x, int y, int z, int w, int h, int d, Look look ) { solids.push_back( { { x * 10, y * 10, z * 10 }, { ( x + w ) * 10, ( y + h ) * 10, ( z + d ) * 10 }, look } ); }
    void both( int x, int y, int z, int w, int h, int d, Look look, Look other ) {
        one( x, y, z, w, h, d, look );
        one( -x - w, y, -z - d, w, h, d, other );
    }
    void both( int x, int y, int z, int w, int h, int d, Look look ) { both( x, y, z, w, h, d, look, look ); }
    void barrel( int x, int y, int z ) {
        const Spot at{ x * 10, y * 10, z * 10 };
        barrels.push_back( at ), barrels.push_back( turned( at ) );
    }
    void store( int x, int y, int z, Supply kind ) {
        const Spot at{ x * 10, y * 10, z * 10 };
        stores.push_back( { at, kind } ), stores.push_back( { turned( at ), kind } );
    }

    // Steps of `rise` up to `count` times that, each `deep` further along x or z.
    void stairs( int count, int rise, int x, int z, int step_x, int step_z, int w, int d, int from_y = 0 ) {
        for ( int i = 0; i < count; ++i ) both( x + step_x * i, from_y, z + step_z * i, w, rise * ( i + 1 ), d, Look::Stair );
    }
    void walls() {
        both( -2300, 0, -2300, 4600, 520, 100, Look::Wall );
        both( -2300, 0, -2200, 100, 520, 4400, Look::Wall );
    }
    void pad( int x, int y, int z, int up ) {
        const Spot at{ x * 10, y * 10, z * 10 };
        pads.push_back( { at, up } ), pads.push_back( { turned( at ), up } );
    }

    explicit Built( int number ) {
        switch ( number ) {
        case GoldMill: gold_mill(); break;
        case DryDock: dry_dock(); break;
        case DeadHotel: dead_hotel(); break;
        case OldTown: old_town(); break;
        default: refinery(); break;
        }
        arena = { solids.data(), int( solids.size() ), barrels.data(), int( barrels.size() ), stores.data(), int( stores.size() ), pads.data(), int( pads.size() ),
            { { { -20000, 0, -20000 }, 8192 }, { { 20000, 0, 20000 }, 40960 }, { { 20000, 0, -20000 }, 57344 }, { { -20000, 0, 20000 }, 24576 } }, ARENA_HALF, number };
    }

    void refinery() {
        // The ground and the four walls.
        one( -2300, -100, -2300, 4600, 100, 4600, Look::Floor );
        walls();

        // The deck in the middle, on four pillars, with a stair on two sides.
        one( -450, 270, -450, 900, 30, 900, Look::Deck );
        both( -440, 0, -440, 70, 270, 70, Look::Pillar );
        both( 370, 0, -440, 70, 270, 70, Look::Pillar );
        for ( int i = 0; i < 9; ++i ) both( -130, 0, -450 - 60 * ( 9 - i ), 260, 30 * ( i + 1 ), 60, Look::Stair );
        both( -450, 300, -450, 290, 90, 20, Look::Rail );
        both( 160, 300, -450, 290, 90, 20, Look::Rail );

        // A bridge to the containers on both sides.
        both( 450, 270, -110, 700, 30, 220, Look::Deck );
        both( 1150, 0, -250, 600, 260, 240, Look::Red, Look::Blue );
        both( 1150, 0, 10, 600, 260, 240, Look::Yellow, Look::Green );
        both( 1750, 0, -60, 100, 100, 120, Look::Crate );
        both( 1750, 100, 60, 100, 80, 120, Look::Crate );
        both( 1750, 0, 60, 100, 100, 120, Look::Crate );

        // Containers as walls between the corners.
        both( -1500, 0, -1250, 240, 260, 600, Look::Blue, Look::Yellow );
        both( -1500, 260, -1250, 240, 260, 600, Look::Red, Look::Green );
        both( 700, 0, -1500, 600, 260, 240, Look::Green, Look::Red );
        both( 1300, 0, -1480, 100, 100, 200, Look::Crate );
        both( -900, 0, -1900, 240, 260, 600, Look::Yellow, Look::Blue );
        // These two keep the corners out of each other's sight.
        both( 1960, 0, -950, 240, 260, 600, Look::Red, Look::Yellow );
        both( 200, 0, -2200, 240, 260, 420, Look::Blue, Look::Green );

        // Machines, blocks to hide behind and crates.
        both( -1050, 0, -550, 300, 420, 300, Look::Machine );
        both( 650, 0, -900, 250, 420, 250, Look::Machine );
        both( -500, 0, -1250, 300, 110, 60, Look::Block );
        both( 250, 0, -1150, 60, 110, 300, Look::Block );
        both( -1950, 0, -500, 60, 110, 300, Look::Block );
        both( -350, 0, -1950, 60, 110, 300, Look::Block );
        both( 1000, 0, -550, 120, 100, 120, Look::Crate );
        both( -1250, 0, -1700, 130, 100, 130, Look::Crate );
        both( 1750, 0, -1850, 130, 100, 130, Look::Crate );

        barrel( -560, 0, -620 ), barrel( -560, 0, -700 ), barrel( -640, 0, -660 );
        barrel( 560, 0, -780 ), barrel( 560, 0, -700 );
        barrel( -1180, 0, -900 ), barrel( -1180, 0, -980 );
        barrel( 1450, 0, -1420 ), barrel( 1450, 0, -1500 ), barrel( 1530, 0, -1460 );
        barrel( -1700, 0, -300 ), barrel( 1550, 0, -500 );

        store( 0, 0, -160, Supply::Rockets );
        store( 380, 300, -380, Supply::Bolts );
        store( -1700, 0, -1000, Supply::Armour );
        store( 1000, 0, -1800, Supply::Health );
        store( -600, 0, -1050, Supply::Bullets );
        store( 1450, 260, -130, Supply::Dynamite );
        store( -1100, 0, 1000, Supply::Bullets );
        store( 2050, 0, -200, Supply::Health );

        // From the corners up to the deck and the high containers.
        pads.push_back( { { -8200, 0, -2050 }, 200 } ), pads.push_back( { { 8200, 0, 2050 }, 200 } );
        pads.push_back( { { -11500, 0, -11500 }, 240 } ), pads.push_back( { { 11500, 0, 11500 }, 240 } );
    }

    // The ruin of a mill of stone, in the burning sun. In the middle its high floor, with a tunnel through it.
    void gold_mill() {
        one( -2300, -100, -2300, 4600, 100, 4600, Look::Floor );
        walls();
        both( -500, 0, -300, 390, 300, 600, Look::Stone );
        one( -110, 250, -300, 220, 50, 600, Look::Deck );
        stairs( 9, 30, -950, -130, 50, 0, 50, 260 );
        one( -90, 300, -90, 180, 220, 180, Look::Machine );
        both( -500, 300, -300, 260, 100, 45, Look::Brick );
        both( -500, 300, 200, 45, 100, 100, Look::Brick );
        both( -455, 300, 255, 200, 60, 45, Look::Brick );

        // What stands of the halls around it: walls with a door and gaps.
        both( -1500, 0, -1200, 550, 360, 55, Look::Stone );
        both( -950, 250, -1200, 200, 110, 55, Look::Stone );
        both( -750, 0, -1200, 200, 360, 55, Look::Stone );
        both( -550, 0, -1200, 130, 180, 55, Look::Stone );
        both( -1500, 0, -1145, 55, 280, 480, Look::Brick );
        both( -1500, 0, -430, 55, 200, 320, Look::Brick );
        both( 650, 0, -1550, 55, 400, 450, Look::Stone );
        both( 650, 0, -1100, 55, 220, 200, Look::Stone );
        both( 705, 0, -1550, 350, 260, 55, Look::Brick );
        both( 1150, 0, -1050, 420, 330, 55, Look::Stone );
        both( 1570, 0, -1050, 180, 150, 55, Look::Stone );
        // A tower to climb, with fallen stones as its steps, and a chimney that everybody sees.
        both( 1200, 0, -350, 450, 350, 450, Look::Stone );
        both( 1200, 350, -350, 45, 90, 180, Look::Brick );
        both( 1605, 350, -80, 45, 90, 180, Look::Brick );
        both( 1650, 0, -350, 150, 90, 150, Look::Block );
        both( 1650, 0, -200, 150, 180, 150, Look::Block );
        both( 1650, 0, -50, 150, 270, 150, Look::Block );
        both( -1980, 0, -700, 180, 820, 180, Look::Brick );
        both( -2005, 0, -725, 230, 110, 230, Look::Stone );
        // These two keep the corners out of each other's sight.
        both( 1960, 0, -1000, 240, 300, 550, Look::Stone );
        both( 200, 0, -2200, 240, 300, 420, Look::Stone );

        both( -500, 0, -800, 300, 110, 60, Look::Block );
        both( 250, 0, -900, 60, 110, 260, Look::Block );
        both( -350, 0, -1950, 60, 110, 300, Look::Block );
        both( -1850, 0, -1450, 260, 110, 60, Look::Block );
        both( 1000, 0, -650, 120, 100, 120, Look::Crate );
        both( -1300, 0, -1700, 130, 100, 130, Look::Crate );
        both( 1750, 0, -1700, 130, 100, 130, Look::Crate );
        both( 900, 0, -1900, 120, 100, 120, Look::Crate );
        both( 1020, 0, -1900, 120, 100, 120, Look::Crate );
        both( 960, 100, -1890, 110, 100, 110, Look::Crate );

        barrel( -620, 0, -420 ), barrel( -620, 0, -500 ), barrel( -540, 0, -460 );
        barrel( -1380, 0, -1080 ), barrel( -1380, 0, -1000 );
        barrel( 780, 0, -1430 ), barrel( 860, 0, -1430 ), barrel( 780, 0, -1350 );
        barrel( 1900, 0, -300 ), barrel( 1900, 0, -220 );
        barrel( 560, 0, -420 ), barrel( -1700, 0, -250 );

        store( 0, 0, -160, Supply::Rockets );
        store( -300, 300, 100, Supply::Bolts );
        store( -1250, 0, -900, Supply::Armour );
        store( 1300, 0, -1500, Supply::Health );
        store( -100, 0, -1250, Supply::Bullets );
        store( 1420, 350, -130, Supply::Dynamite );
        store( -800, 0, 1000, Supply::Bullets );
        store( 2050, 0, -350, Supply::Health );
        pad( -650, 0, 250, 200 ), pad( 1050, 0, 200, 210 );
    }

    // A ship on its blocks at night, under two cranes. You fight on it, under it and around it.
    void dry_dock() {
        one( -2300, -100, -2300, 4600, 100, 4600, Look::Floor );
        walls();
        for ( const int z : { -850, -450, -50, 350, 750 } ) one( -50, 0, z, 100, 200, 100, Look::Block ); // Not wider: he has to pass them on whole metres.
        one( -190, 200, -950, 380, 90, 1900, Look::Keel );
        one( -300, 290, -1000, 600, 130, 2000, Look::Hull );
        both( -210, 290, -1250, 420, 130, 250, Look::Hull );
        both( -110, 290, -1400, 220, 130, 150, Look::Hull );
        one( -140, 420, -220, 280, 230, 440, Look::Cabin );
        one( -190, 650, -260, 380, 25, 520, Look::Deck );
        one( -60, 675, -60, 120, 170, 120, Look::Keel );
        both( -300, 420, -1000, 20, 90, 840, Look::Rail );
        both( -300, 420, 140, 20, 90, 860, Look::Rail );
        both( -200, 420, -800, 200, 90, 160, Look::Crate );
        // The way up along its side.
        stairs( 14, 30, -480, -820, 0, 55, 180, 55 );
        both( -480, 390, -50, 180, 30, 200, Look::Deck );
        // Two cranes over it.
        both( -1330, 0, -800, 75, 760, 75, Look::Pillar );
        both( 1255, 0, -800, 75, 760, 75, Look::Pillar );
        both( -1500, 760, -820, 3000, 110, 115, Look::Yellow );
        both( 560, 640, -830, 180, 120, 135, Look::Cabin );
        both( -760, 560, -795, 65, 200, 65, Look::Machine );

        // The steps of the dock.
        both( -2200, 0, -300, 260, 45, 1500, Look::Tile );
        both( -2200, 45, -300, 130, 45, 1500, Look::Tile );
        both( -1650, 0, -1450, 600, 260, 240, Look::Red, Look::Blue );
        both( -1450, 260, -1450, 600, 260, 240, Look::Green, Look::Yellow );
        both( 700, 0, -1600, 240, 260, 600, Look::Yellow, Look::Green );
        both( 1500, 0, -1250, 240, 260, 600, Look::Blue, Look::Red );
        both( -1050, 0, -600, 300, 420, 300, Look::Machine );
        both( 1760, 0, -1200, 120, 100, 120, Look::Crate );
        both( 1760, 100, -1070, 120, 80, 120, Look::Crate );
        both( 1760, 0, -1070, 120, 100, 120, Look::Crate );
        both( 1960, 0, -950, 240, 260, 600, Look::Green, Look::Red );
        both( 200, 0, -2200, 240, 260, 420, Look::Red, Look::Blue );
        both( -500, 0, -1250, 60, 110, 300, Look::Block );
        both( 700, 0, -650, 300, 110, 60, Look::Block );
        both( -1750, 0, -650, 60, 110, 300, Look::Block );
        both( -350, 0, -1950, 60, 110, 300, Look::Block );
        both( 1000, 0, -350, 130, 100, 130, Look::Crate );
        both( -1300, 0, -1900, 130, 100, 130, Look::Crate );
        both( 1700, 0, -1850, 130, 100, 130, Look::Crate );

        barrel( -560, 0, -500 ), barrel( -560, 0, -420 );
        barrel( 480, 0, -900 ), barrel( 480, 0, -820 ), barrel( 560, 0, -860 );
        barrel( -1180, 0, -900 ), barrel( -1180, 0, -980 );
        barrel( 1330, 0, -1450 ), barrel( 1330, 0, -1530 ), barrel( 1410, 0, -1490 );
        barrel( -1850, 0, -900 ), barrel( 1550, 0, -350 );

        store( -130, 0, -260, Supply::Rockets );
        store( 0, 420, -400, Supply::Bolts );
        store( -1700, 0, -950, Supply::Armour );
        store( 1050, 0, -1850, Supply::Health );
        store( -750, 0, -1050, Supply::Bullets );
        store( 1620, 260, -1100, Supply::Dynamite );
        store( -1000, 0, 700, Supply::Bullets );
        store( 2005, 45, -150, Supply::Health );
        pad( -650, 0, 250, 240 ), pad( 1400, 0, -900, 200 );
    }

    // What is left of a hotel at dawn. An empty pool in the middle, floors of concrete on both sides.
    void dead_hotel() {
        both( -2300, -250, -2300, 4600, 250, 1900, Look::Floor );
        both( -2300, -250, -400, 1600, 250, 800, Look::Floor );
        one( -700, -250, -400, 1400, 100, 800, Look::Tile );
        walls();
        both( -700, -150, -400, 1400, 155, 20, Look::Tile );
        both( -700, -150, -380, 20, 155, 760, Look::Tile );
        for ( int i = 0; i < 4; ++i ) both( -680 + 45 * i, -150, -160, 45, 120 - 30 * i, 320, Look::Stair );
        one( -110, -150, -110, 220, 560, 220, Look::Sign );

        // Two floors of rooms without walls.
        both( -1950, 270, -1000, 700, 30, 1500, Look::Deck );
        both( -1950, 570, -1000, 700, 30, 700, Look::Deck );
        for ( const int z : { -980, -330 } )
            for ( const int x : { -1940, -1310 } ) both( x, 0, z, 50, 270, 50, Look::Pillar ), both( x, 300, z, 50, 270, 50, Look::Pillar );
        both( -1940, 0, 430, 50, 270, 50, Look::Pillar ), both( -1310, 0, 430, 50, 270, 50, Look::Pillar );
        both( -1890, 0, -680, 330, 270, 25, Look::Plaster );
        both( -1650, 0, -100, 340, 270, 25, Look::Plaster );
        both( -1890, 300, -680, 240, 270, 25, Look::Plaster );
        both( -1270, 300, -1000, 20, 90, 820, Look::Rail );
        both( -1270, 300, 60, 20, 90, 440, Look::Rail );
        both( -1950, 300, 480, 680, 90, 20, Look::Rail );
        stairs( 9, 30, -1250, 440, 0, -60, 170, 60 );

        // The lobby, the tower of the lift, and cabins.
        both( -750, 0, -1400, 420, 330, 30, Look::Plaster );
        both( -330, 240, -1400, 220, 90, 30, Look::Plaster );
        both( -110, 0, -1400, 480, 330, 30, Look::Plaster );
        both( 340, 0, -1370, 30, 240, 420, Look::Plaster );
        both( 800, 0, -1550, 350, 700, 350, Look::Plaster );
        both( 1450, 0, -1500, 30, 280, 420, Look::Plaster );
        both( 1480, 0, -1500, 280, 280, 30, Look::Plaster );
        both( -500, 0, -950, 350, 110, 60, Look::Block );
        both( 700, 0, -700, 60, 110, 300, Look::Block );
        both( -350, 0, -1950, 60, 110, 300, Look::Block );
        both( -1000, 0, -1700, 300, 110, 60, Look::Block );
        both( 550, 0, -1080, 125, 210, 95, Look::Machine );
        both( 675, 0, -1080, 125, 210, 95, Look::Machine );
        both( 1050, 0, -850, 130, 100, 130, Look::Crate );
        both( -1300, 0, -1400, 130, 100, 130, Look::Crate );
        both( 1700, 0, -1850, 130, 100, 130, Look::Crate );
        both( -1550, 300, -950, 120, 100, 120, Look::Crate );
        both( 1960, 0, -1300, 240, 290, 500, Look::Plaster );
        both( 200, 0, -2200, 240, 290, 420, Look::Plaster );

        barrel( -850, 0, -500 ), barrel( -850, 0, -580 ), barrel( -930, 0, -540 );
        barrel( 640, -150, -340 ), barrel( 560, -150, -340 );
        barrel( 1590, 0, -1400 ), barrel( 1590, 0, -1320 );
        barrel( -620, 0, -1300 ), barrel( -540, 0, -1300 );
        barrel( -1450, 0, -850 ), barrel( -1450, 300, 380 ), barrel( 900, 0, -1100 );

        store( 0, -150, -230, Supply::Rockets );
        store( -1700, 300, 200, Supply::Bolts );
        store( -1750, 0, -450, Supply::Armour );
        store( 1300, 0, -1700, Supply::Health );
        store( 0, 0, -1150, Supply::Bullets );
        store( -1400, 300, -500, Supply::Dynamite );
        store( -800, 0, 900, Supply::Bullets );
        store( 2050, 0, -650, Supply::Health );
        pad( -1090, 0, -130, 200 ), pad( 1000, 0, -300, 160 );
    }

    // Streets between painted houses at night. Over one of them goes a bridge, from balcony to balcony.
    void old_town() {
        one( -2300, -100, -2300, 4600, 100, 4600, Look::Floor );
        walls();
        // The gables of the street behind the wall.
        static constexpr Look ROW[4]{ Look::RedHouse, Look::YellowHouse, Look::BlueHouse, Look::GreenHouse };
        for ( int i = 0; i < 6; ++i ) {
            const int at = -2150 + i * 730, high = i % 2 ? 90 : 160;
            both( at, 520, -2300, 620, high, 100, ROW[i % 4], ROW[( i + 2 ) % 4] ), both( at + 170, 520 + high, -2300, 280, 110, 100, ROW[i % 4], ROW[( i + 2 ) % 4] );
            both( -2300, 520, at, 100, high, 620, ROW[( i + 1 ) % 4], ROW[( i + 3 ) % 4] ), both( -2300, 520 + high, at + 170, 100, 110, 280, ROW[( i + 1 ) % 4], ROW[( i + 3 ) % 4] );
        }
        // The market in the middle, with a floor above it and a roof over that.
        one( -400, 270, -400, 800, 30, 800, Look::Deck );
        both( -390, 0, -390, 60, 270, 60, Look::Pillar ), both( 330, 0, -390, 60, 270, 60, Look::Pillar );
        both( -390, 300, -390, 40, 260, 40, Look::Pillar ), both( 350, 300, -390, 40, 260, 40, Look::Pillar );
        one( -450, 560, -450, 900, 45, 900, Look::RedHouse );
        one( -250, 605, -250, 500, 90, 500, Look::RedHouse );
        stairs( 9, 30, -940, -150, 60, 0, 60, 300 );
        both( -400, 300, -400, 20, 90, 250, Look::Rail ), both( -400, 300, 150, 20, 90, 250, Look::Rail );
        both( -380, 300, -400, 240, 90, 20, Look::Rail );
        one( -50, 0, -50, 100, 150, 100, Look::Block );

        // Four houses on each half. The low roofs can be reached.
        both( -1600, 0, -1350, 650, 560, 450, Look::RedHouse, Look::YellowHouse );
        both( -1460, 560, -1350, 370, 120, 450, Look::RedHouse, Look::YellowHouse );
        both( -1340, 680, -1350, 130, 90, 450, Look::RedHouse, Look::YellowHouse );
        both( -1750, 0, -600, 400, 440, 550, Look::BlueHouse, Look::GreenHouse );
        both( -1390, 440, -600, 40, 70, 550, Look::BlueHouse, Look::GreenHouse );
        both( 500, 0, -1550, 450, 560, 600, Look::GreenHouse, Look::BlueHouse );
        both( 500, 560, -1430, 450, 120, 360, Look::GreenHouse, Look::BlueHouse );
        both( 500, 680, -1320, 450, 90, 140, Look::GreenHouse, Look::BlueHouse );
        both( 1250, 0, -1400, 450, 440, 450, Look::YellowHouse, Look::RedHouse );
        both( 1250, 440, -990, 450, 70, 40, Look::YellowHouse, Look::RedHouse );
        // Balconies, a stair to the first one, and the bridge over the street.
        both( -950, 270, -1350, 200, 30, 450, Look::Deck );
        both( -750, 270, -1230, 1250, 30, 200, Look::Deck );
        stairs( 9, 30, -950, -420, 0, -60, 170, 60 );
        both( -770, 300, -1350, 20, 90, 120, Look::Rail ), both( -750, 300, -1230, 1250, 90, 20, Look::Rail );
        both( 950, 270, -1300, 300, 30, 200, Look::Deck );

        both( 1960, 0, -950, 240, 300, 550, Look::BlueHouse, Look::RedHouse );
        both( 200, 0, -2200, 240, 300, 420, Look::YellowHouse, Look::GreenHouse );
        both( -550, 0, -750, 300, 110, 60, Look::Block );
        both( 700, 0, -650, 60, 110, 300, Look::Block );
        both( -350, 0, -1950, 60, 110, 300, Look::Block );
        both( -1950, 0, -1250, 60, 110, 300, Look::Block );
        both( 1100, 0, -450, 125, 210, 95, Look::Machine );
        both( 450, 0, -750, 120, 100, 120, Look::Crate );
        both( -1100, 0, -1750, 130, 100, 130, Look::Crate );
        both( 1750, 0, -1800, 130, 100, 130, Look::Crate );
        both( 1700, 0, -1300, 120, 100, 120, Look::Crate );

        barrel( -640, 0, -330 ), barrel( -640, 0, -250 );
        barrel( 420, 0, -950 ), barrel( 420, 0, -1030 );
        barrel( -1050, 0, -780 ), barrel( -1130, 0, -780 ), barrel( -1210, 0, -780 );
        barrel( 1100, 0, -1500 ), barrel( 1180, 0, -1500 );
        barrel( -1850, 0, -400 ), barrel( -1850, 0, -320 ), barrel( 1550, 0, -500 );

        store( 0, 0, -200, Supply::Rockets );
        store( 200, 300, -200, Supply::Bolts );
        store( -1250, 0, -300, Supply::Armour );
        store( 1050, 0, -1800, Supply::Health );
        store( -100, 0, -1000, Supply::Bullets );
        store( 1450, 440, -1200, Supply::Dynamite );
        store( -900, 0, 900, Supply::Bullets );
        store( 2050, 0, -200, Supply::Health );
        pad( -1250, 0, 150, 240 ), pad( 1100, 0, -850, 220 );
    }
};

} // namespace


const Arena& field( int number ) {
    static const std::array<Built, FIELDS> all{ Built( Refinery ), Built( GoldMill ), Built( DryDock ), Built( DeadHotel ), Built( OldTown ) };
    return all[size_t( number > 0 && number < FIELDS ? number : 0 )].arena;
}

} // namespace hellyard
