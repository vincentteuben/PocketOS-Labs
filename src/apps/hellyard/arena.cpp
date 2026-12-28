//
//  PocketOS Labs - HELLYARD - the old refinery
//

// Includes
#include "arena.h"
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

    Built() {
        // The ground and the four walls.
        one( -2300, -100, -2300, 4600, 100, 4600, Look::Floor );
        both( -2300, 0, -2300, 4600, 520, 100, Look::Wall );
        both( -2300, 0, -2200, 100, 520, 4400, Look::Wall );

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

        arena = { solids.data(), int( solids.size() ), barrels.data(), int( barrels.size() ), stores.data(), int( stores.size() ), pads.data(), int( pads.size() ),
            { { { -20000, 0, -20000 }, 8192 }, { { 20000, 0, 20000 }, 40960 }, { { 20000, 0, -20000 }, 57344 }, { { -20000, 0, 20000 }, 24576 } }, ARENA_HALF };
    }
};

} // namespace


const Arena& refinery() {
    static const Built built;
    return built.arena;
}

} // namespace hellyard
