//
//  PocketOS Labs - KNALHARD - every drawing of the contract, played for real
//

// Includes
#include "check.h"
#include "stage.h"
#include <string>

using namespace knalhard_cards;

int main() {
    bool good = true;
    for ( const Card& card : CARDS ) {
        Stage stage( card );
        for ( const Moment& m : card.moments ) {
            stage.to( m.steps );
            const Fighter &a = stage.fight.fighters[0], &b = stage.fight.fighters[1];
            const int health_a = a.out ? 0 : a.health, health_b = b.out ? 0 : b.health;
            const bool same = health_a == m.a && ( m.b < 0 || health_b == m.b ) && a.points == m.a_points && b.points == m.b_points && stage.barrels_left() == m.barrels;
            if ( same ) continue;
            good = false;
            std::printf( "FAIL %s step %d: health %d %d, points %d %d, barrels %d; drawn %d %d, %d %d, %d\n", card.promise, m.steps, health_a, health_b, a.points, b.points,
                stage.barrels_left(), m.a, m.b, m.a_points, m.b_points, m.barrels );
        }
        if ( good ) pass( ( std::string( card.promise ) + ": drawing, " + card.title ).c_str() );
    }
    return good ? 0 : 1;
}
