//
//  PocketOS Labs - KNALHARD - plays a drawing with the real rules
//

#pragma once

// Includes
#include "../../src/apps/knalhard/rules.h"
#include "cards.h"
#include <cstring>
#include <vector>

namespace knalhard_cards {

using namespace knalhard;

struct Stage {
    std::vector<Solid> solids;
    std::vector<Spot> barrels;
    Arena arena{};
    Fight fight;
    Hands hands[2];
    Does does;

    explicit Stage( const Card& card ) : does( card.does ) {
        solids.push_back( { { -50000, -1000, -50000 }, { 50000, 0, 50000 }, Look::Floor } );
        Spot a{ 0, 0, 0 }, b{ 0, 0, -40000 };
        for ( int row = 0; row < 5; ++row )
            for ( int column = 0; card.rows[row][column]; ++column ) {
                const Spot at{ column * 1000, 0, ( 2 - row ) * 1000 };
                switch ( card.rows[row][column] ) {
                case 'A': a = at; break;
                case 'B': b = at; break;
                case 'o': barrels.push_back( at ); break;
                case '#': solids.push_back( { { at.x - 500, 0, at.z - 500 }, { at.x + 500, 3000, at.z + 500 }, Look::Wall } ); break;
                default: break;
                }
            }
        arena = { solids.data(), int( solids.size() ), barrels.data(), int( barrels.size() ), nullptr, 0, nullptr, 0,
            { { a, 16384 }, { b, 49152 }, { { -40000, 0, 30000 }, 0 }, { { 40000, 0, 30000 }, 0 } } };
        fight.start( arena, 7 );
        for ( Fighter& f : fight.fighters ) {
            f.safe = 0, f.dynamite = 5;
            for ( int i = 1; i < WEAPONS; ++i ) f.ammo[i] = 10;
        }
        fight.fighters[1].armour = int16_t( card.armour );
        static constexpr uint8_t WITH[]{ Hagelbui, Ratel, Vuurpijl, Bliksem, Hagelbui, Vuurpijl, Vuurpijl, Hagelbui };
        for ( int who = 0; who < 2; ++who ) fight.fighters[size_t( who )].weapon = hands[who].weapon = WITH[int( does )];
        hands[0].yaw = 16384, hands[1].yaw = 49152;
        // At the chest, with both feet on the ground.
        hands[0].pitch = hands[1].pitch = int16_t( does == Does::OwnFeet ? -16000 : does == Does::Dynamite ? -4500 : does == Does::Rocket || does == Does::BothRocket ? -800 : does == Does::Minigun ? -1700 : does == Does::Bolt && !barrels.empty() ? -1550 : -300 );
    }

    void to( int steps ) {
        while ( int( fight.steps ) < steps ) {
            const bool shoots = does != Does::Dynamite && does != Does::Nothing;
            hands[0].buttons = shoots ? Fire : does == Does::Dynamite && !fight.steps ? Throw : 0;
            hands[1].buttons = does == Does::BothRocket ? Fire : 0;
            fight.step( arena, hands );
        }
    }

    int barrels_left() const {
        int left = 0;
        for ( size_t i = 0; i < barrels.size(); ++i ) left += !fight.barrels[i].gone;
        return left;
    }
};

} // namespace knalhard_cards
