//
//  PocketOS Labs - CASIBARI contract tests
//  Every test names the promise of doc/CASIBARI-CONTRACT.md that it proves.
//

// Includes
#include "../src/apps/casibari/levels.h"
#include "../src/apps/casibari/rules.h"
#include "casibari/cards.h"
#include "casibari/solutions.h"
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

using namespace casibari;

namespace {

constexpr char LETTERS[] = " .O*#%X@cwbdB<>^v!8624gkD";
int failures = 0, checks = 0;

void check( bool good, const char* what, int line ) {
    ++checks;
    if ( good ) return;
    ++failures;
    std::printf( "FAIL line %d: %s\n", line, what );
}

#define CHECK( what, condition ) check( ( condition ), what, __LINE__ )

Input input_of( char letter ) {
    Input in;
    const char* letters = "-URDL";
    if ( letter == 'B' ) in.bomb = true;
    else if ( letter >= 'a' ) { in.bite = true; letter = char( letter - 32 ); }
    if ( const char* found = std::strchr( letters, letter ) ) in.dir = Dir( found - letters );
    return in;
}

struct Field {
    Game game;
    uint32_t events = 0;
    bool loaded = false;

    Field( std::initializer_list<const char*> rows, int needed = 1 ) {
        const std::vector<const char*> list( rows );
        loaded = game.load( list.data(), int( list.size() ), needed );
    }

    Field& play( const char* walk ) {
        for ( ; *walk; ++walk ) { game.tick( input_of( *walk ) ); events |= game.events(); }
        return *this;
    }

    // The middle of the field as text, compared with one written by hand.
    bool shows( std::initializer_list<const char*> rows ) const {
        int y = 1;
        for ( const char* row : rows ) {
            for ( int x = 0; row[x]; ++x ) {
                const char seen = LETTERS[int( game.at( x + 1, y ).kind )];
                if ( seen != row[x] ) return false;
            }
            ++y;
        }
        return true;
    }
};

void loading() {
    CHECK( "in: a proper field loads", Field( { "%%%%", "%@.%", "%%%%" } ).loaded );
    CHECK( "refuse: no player", !Field( { "%%%%", "%..%", "%%%%" } ).loaded );
    CHECK( "refuse: two players", !Field( { "%%%%", "%@@%", "%%%%" } ).loaded );
    CHECK( "refuse: ragged rows", !Field( { "%%%%", "%@.%", "%%%" } ).loaded );
    CHECK( "refuse: open border", !Field( { "%%%%", "%@..", "%%%%" } ).loaded );
    CHECK( "refuse: unknown letter", !Field( { "%%%%", "%@?%", "%%%%" } ).loaded );

    const std::string wide( MAX_W + 1, '%' );
    Field big( { wide.c_str(), wide.c_str(), wide.c_str() } );
    CHECK( "refuse: too wide", !big.loaded );

    Field keep( { "%%%%%", "%@..%", "%%%%%" } );
    keep.play( "R" );
    const char* bad[] = { "%%%", "%.%", "%%%" };
    CHECK( "refuse: a refused field leaves the game alone", !keep.game.load( bad, 3, 1 ) && keep.shows( { " @." } ) );

    Field a( { "%%%%%%", "%@O .%", "%.O*.%", "%%%%%%" } ), b = a;
    a.play( "DRR-U" ); b.play( "DRR-U" );
    CHECK( "out: same input, same result", a.game.signature() == b.game.signature() );
}

void promises() {
    CHECK( "1: walking eats the bush", Field( { "%%%%%", "%@..%", "%%%%%" } ).play( "RR" ).shows( { "  @" } ) );
    CHECK( "1: brick stops the player", Field( { "%%%%%", "%@#.%", "%%%%%" } ).play( "RR" ).shows( { "@#." } ) );
    CHECK( "1: no walking up into a rock", Field( { "%%%", "%O%", "%@%", "%%%" } ).play( "UU" ).shows( { "O", "@" } ) );
    CHECK( "1: a bite eats without walking", Field( { "%%%%%", "%@..%", "%%%%%" } ).play( "r" ).shows( { "@ ." } ) );

    Field fall( { "%%%%%", "%O.@%", "% ..%", "% ..%", "%%%%%" } );
    CHECK( "2: first a wobble", fall.play( "-" ).shows( { "O.@", " ..", " .." } ) );
    CHECK( "2: then one place a tick", fall.play( "-" ).shows( { " .@", "O..", " .." } ) );
    CHECK( "2: down to the ground", fall.play( "--" ).shows( { " .@", " ..", "O.." } ) && ( fall.events & Thud ) );
    CHECK( "2: a bush carries a rock", Field( { "%%%%", "%O@%", "%..%", "%%%%" } ).play( "----" ).shows( { "O@", ".." } ) );
    CHECK( "2: gold falls too", Field( { "%%%%", "%*@%", "% .%", "%%%%" } ).play( "---" ).shows( { " @", "*." } ) );

    CHECK( "3: rolls to the free side", Field( { "%%%%%%", "%.O @%", "%.O .%", "%%%%%%" } ).play( "------" ).shows( { ".  @", ".OO." } ) );
    CHECK( "3: stays when there is no room", Field( { "%%%%%%", "%.O.@%", "%.O .%", "%%%%%%" } ).play( "------" ).shows( { ".O.@", ".O ." } ) );
    CHECK( "3: brick is not round", Field( { "%%%%%%", "%.O @%", "%.# .%", "%%%%%%" } ).play( "------" ).shows( { ".O @", ".# ." } ) );

    Field still( { "%%%", "%O%", "%@%", "%%%" } );
    CHECK( "4: a rock at rest does not kill", still.play( "--------" ).game.status() == Status::Playing );
    CHECK( "4: a falling rock kills", Field( { "%%%", "%O%", "% %", "%@%", "%%%" } ).play( "---" ).game.status() == Status::Dead );
    CHECK( "4: falling gold kills", Field( { "%%%", "%*%", "% %", "%@%", "%%%" } ).play( "---" ).game.status() == Status::Dead );
    CHECK( "4: walking on under a rock is safe", Field( { "%%%%%", "%.OO%", "%@..%", "%%%%%" } ).play( "RR" ).game.status() == Status::Playing );

    Field push( { "%%%%%%", "%@O .%", "%....%", "%%%%%%" } );
    CHECK( "5: leaning takes one tick", push.play( "R" ).shows( { "@O ." } ) );
    CHECK( "5: then it moves", push.play( "R" ).shows( { " @O." } ) && ( push.events & Push ) );
    CHECK( "5: not into a bush", push.play( "RRR" ).shows( { " @O." } ) );
    CHECK( "5: a barrel moves too", Field( { "%%%%%", "%@b %", "%...%", "%%%%%" } ).play( "RR" ).shows( { " @b" } ) );
    CHECK( "5: gold is taken, not pushed", Field( { "%%%%%", "%@* %", "%...%", "%%%%%" } ).play( "R" ).shows( { " @ " } ) );

    Field boom( { "%%%%%%%", "%b.#.@%", "% ###.%", "%.#X#.%", "%###..%", "%%%%%%%" } );
    boom.play( "--" );
    CHECK( "6: exactly three by three, the exit stays", boom.play( "-----" ).shows( { "  #.@", "  ##.", "  X#.", "###.." } ) );

    CHECK( "7: a resting barrel is quiet", Field( { "%%%%", "%b@%", "%..%", "%%%%" } ).play( "--------" ).shows( { "b@", ".." } ) );
    CHECK( "7: it bursts on landing", Field( { "%%%%%%", "%b..@%", "% ...%", "%%%%%%" } ).play( "---" ).events & Boom );
    CHECK( "7: a rock on top sets it off", Field( { "%%%%%%", "%O..@%", "% ...%", "%b...%", "%%%%%%" } ).play( "---" ).events & Boom );
    CHECK( "7: powder lights powder", Field( { "%%%%%%%%", "%b.....%", "% b.b.@%", "%......%", "%%%%%%%%" } ).play( "----------" ).game.at( 4, 2 ).kind == Kind::Barrel );
    CHECK( "7: the chain reaches the next one", Field( { "%%%%%%%%", "%b.....%", "% bb..@%", "%%%%%%%%" } ).play( "-------------" ).shows( { "    ..", "    .@" } ) );

    // A ring of six places: twelve ticks for a round, along the left wall.
    Field ring( { "%%%%%%%", "%c  %@%", "%   %.%", "%%%%%%%" } );
    CHECK( "8: a crab walks round", ring.play( "----" ).shows( { "  c%@", "   %." } ) );
    bool back = false;
    for ( int i = 0; i < 20 && !back; ++i ) back = ring.play( "-" ).shows( { "c  %@", "   %." } );
    CHECK( "8: and comes back", back );
    CHECK( "8: a crab that reaches you", Field( { "%%%%%%", "%c  @%", "%%%%%%" } ).play( "--------" ).game.status() == Status::Dead );
    CHECK( "8: walking into a crab", Field( { "%%%%", "%@c%", "%%%%" } ).play( "R" ).game.status() == Status::Dead );

    Field glow( { "%%%%%%%", "%.O...%", "%. ...%", "%.w..@%", "%.....%", "%%%%%%%" }, 9 );
    glow.play( "------------------------------" );
    const auto count = []( const Game& g, Kind kind ) {
        int n = 0;
        for ( int y = 0; y < g.height(); ++y ) for ( int x = 0; x < g.width(); ++x ) n += g.at( x, y ).kind == kind;
        return n;
    };
    CHECK( "9: a glow leaves nine gold", ( glow.events & Boom ) && count( glow.game, Kind::Gold ) == 9 );
    CHECK( "9: and is gone", count( glow.game, Kind::Glow ) == 0 );
    Field crab( { "%%%%%%%", "%.O...%", "%. ...%", "%.c..@%", "%.....%", "%%%%%%%" } );
    crab.play( "------------------------------" );
    CHECK( "9: a crab leaves nothing", ( crab.events & Boom ) && count( crab.game, Kind::Gold ) + count( crab.game, Kind::Crab ) == 0 );

    CHECK( "10: through with the arrow", Field( { "%%%%%", "%@>.%", "%%%%%" } ).play( "R-" ).shows( { " >@" } ) );
    CHECK( "10: not against it", Field( { "%%%%%", "%@<.%", "%%%%%" } ).play( "RR" ).shows( { "@<." } ) );
    CHECK( "10: not when the other side is full", Field( { "%%%%%", "%@>O%", "%%%%%" } ).play( "RR" ).shows( { "@>O" } ) );

    Field bomb( { "%%%%%%%%%", "%@d.....%", "%...%%%.%", "%%%%%%%%%" } );
    bomb.play( "RBRRRR" );
    CHECK( "11: it lies where you lit it", bomb.shows( { " B   @." } ) );
    bomb.play( "----------" );
    CHECK( "11: not before sixteen ticks", !( bomb.events & Boom ) );
    bomb.play( "-" );
    CHECK( "11: then it goes", ( bomb.events & Boom ) && bomb.game.status() == Status::Playing );
    CHECK( "11: staying is fatal", Field( { "%%%%", "%@d%", "%%%%" } ).play( "RB----------------" ).game.status() == Status::Dead );
    CHECK( "11: no dynamite, no bomb", Field( { "%%%%", "%@.%", "%%%%" } ).play( "BR" ).shows( { " @" } ) );

    CHECK( "12: closed without gold", Field( { "%%%%%", "%@X*%", "%%%%%" } ).play( "RR" ).game.status() == Status::Playing );
    CHECK( "12: open with enough", Field( { "%%%%%", "%@*X%", "%%%%%" } ).play( "RR" ).game.status() == Status::Won );

    // The compass stones are the arrows of a number pad: 8 up, 6 right, 2 down, 4 left.
    Field up( { "%%%%%", "%  .%", "%O..%", "%@8.%", "%%%%%" } );
    CHECK( "15: down until the stone is taken", up.game.gravity() == Dir::Down );
    CHECK( "15: the stone is used up", up.play( "R" ).shows( { "  .", "O..", " @." } ) && up.game.gravity() == Dir::Up );
    CHECK( "15: rocks fall up", up.play( "-" ).shows( { "O .", " ..", " @." } ) );
    CHECK( "15: to the left", Field( { "%%%%%%", "%.  O%", "%@4..%", "%%%%%%" } ).play( "R---" ).shows( { ".O  ", " @.." } ) );
    CHECK( "15: to the right", Field( { "%%%%%%", "%O  .%", "%.6@.%", "%%%%%%" } ).play( "L---" ).shows( { "  O.", ".@ ." } ) );
    CHECK( "15: and back down", Field( { "%%%%", "%O.%", "% .%", "%82%", "% @%", "%%%%" } ).play( "ULRR" ).game.gravity() == Dir::Up );
    CHECK( "15: a rock from the side kills", Field( { "%%%%%%", "%@4 O%", "%....%", "%%%%%%" } ).play( "R----" ).game.status() == Status::Dead );
    CHECK( "15: sideways a rock rolls off a rock", Field( { "%%%%%%", "%.O O%", "%.   %", "%.4@.%", "%%%%%%" } ).play( "L--------" ).shows( { ".O  ", ".O  " } ) );
    CHECK( "15: a barrel bursts on the ceiling", Field( { "%%%%%%", "%  ..%", "%b...%", "%..8@%", "%%%%%%" } ).play( "L----" ).events & Boom );

    CHECK( "16: down: pushed sideways", Field( { "%%%%%", "%@O %", "%...%", "%%%%%" } ).play( "RR" ).shows( { " @O" } ) );
    Field across( { "%%%%", "%@4%", "%O.%", "% .%", "%%%%" } );
    CHECK( "16: left: pushed down", across.play( "RLDD" ).shows( { "  ", "@.", "O." } ) );
    CHECK( "16: left: not along the fall", Field( { "%%%%%%", "%4@..%", "%.O .%", "%%%%%%" } ).play( "LDRRR" ).shows( { "  ..", "@O ." } ) );

    Field boots( { "%%%%%", "%@g.%", "%.  %", "%.  %", "%%%%%" } );
    CHECK( "17: light: walking on air", Field( { "%%%%%", "%@  %", "%   %", "%%%%%" } ).play( "RR--" ).shows( { "  @", "   " } ) );
    CHECK( "17: boots: one place a tick", boots.play( "R-" ).shows( { "  .", ".@ ", ".  " } ) && boots.game.heavy() );
    CHECK( "17: down to the ground, unhurt", boots.play( "---" ).shows( { "  .", ".  ", ".@ " } ) && boots.game.status() == Status::Playing );
    CHECK( "17: a second pair: light again", Field( { "%%%%%%", "%@gg.%", "%..  %", "%%%%%%" } ).play( "RR--" ).shows( { "  @.", "..  " } ) );
    CHECK( "17: up when the rocks fall up", Field( { "%%%%%", "%  .%", "%  .%", "%@g8%", "%%%%%" } ).play( "RRLL---" ).shows( { " @.", "  .", "   " } ) );

    CHECK( "18: not up through the air", Field( { "%%%%", "% .%", "% .%", "%g@%", "%%%%" } ).play( "LUU" ).shows( { " .", " .", "@ " } ) );
    CHECK( "18: up through the green", Field( { "%%%%", "%..%", "%..%", "%g@%", "%%%%" } ).play( "LUU" ).shows( { "@.", " .", "  " } ) );
    CHECK( "18: and down again after it", Field( { "%%%%", "%..%", "%..%", "%g@%", "%%%%" } ).play( "LUU--" ).shows( { " .", " .", "@ " } ) );
    CHECK( "18: hold on sideways", Field( { "%%%%%", "%@g.%", "%.  %", "%%%%%" } ).play( "RR" ).shows( { "  @", ".  " } ) );

    CHECK( "18: a gate the wrong way is no hold", Field( { "%%%%%", "%@g<%", "%. .%", "%%%%%" } ).play( "RR" ).shows( { "  <", ".@." } ) );

    Field lock( { "%%%%%%", "%@kDD%", "%%%%%%" } );
    CHECK( "19: open with a key", lock.play( "RR" ).shows( { "  @D" } ) );
    CHECK( "19: one key, one lock", lock.play( "RR" ).shows( { "  @D" } ) && lock.game.keys() == 0 );
    CHECK( "19: closed without", Field( { "%%%%", "%@D%", "%%%%" } ).play( "RR" ).shows( { "@D" } ) );
    CHECK( "19: a blast leaves it shut", Field( { "%%%%%%%", "%b..#@%", "% D.#.%", "%%%%%%%" } ).play( "--------" ).shows( { "  .#@", " D.#." } ) );

    CHECK( "13: enough gold left", Field( { "%%%%%", "%@*X%", "%%%%%" } ).game.possible() );
    CHECK( "13: too little gold", !Field( { "%%%%%", "%@*X%", "%%%%%" }, 2 ).game.possible() );
    CHECK( "13: a glow counts as nine", Field( { "%%%%%", "%@%w%", "%%%%%" }, 9 ).game.possible() );
}

// The drawings of the graphic contract, played with the real rules.
void drawings() {
    for ( const auto& card : casibari_cards::CARDS ) {
        Game game;

        for ( const auto& frame : card.frames ) {
            if ( !frame.walk ) break;
            std::vector<std::string> rows;
            for ( const char* row : frame.rows ) if ( row ) rows.push_back( row );

            if ( !*frame.walk ) {
                const std::string edge( rows[0].size() + 2, '%' );
                std::vector<std::string> closed{ edge };
                for ( const auto& row : rows ) closed.push_back( "%" + row + "%" );
                closed.push_back( edge );
                std::vector<const char*> list;
                for ( const auto& row : closed ) list.push_back( row.c_str() );
                CHECK( card.title, game.load( list.data(), int( list.size() ), card.needed ) );
            }

            for ( const char* p = frame.walk; *p; ++p ) game.tick( input_of( *p ) );

            for ( std::size_t y = 0; y < rows.size(); ++y )
                for ( std::size_t x = 0; x < rows[y].size(); ++x ) {
                    char letter = LETTERS[int( game.at( int( x ) + 1, int( y ) + 1 ).kind )];
                    if ( letter == 'X' && game.exit_open() ) letter = 'E';
                    CHECK( frame.caption, letter == rows[y][x] );
                }
        }
    }
}

void every_field() {
    CHECK( "14: a walk for every field", sizeof( CASIBARI_WALKS ) / sizeof( CASIBARI_WALKS[0] ) == std::size_t( LEVEL_COUNT ) );

    for ( int n = 0; n < LEVEL_COUNT; ++n ) {
        Game game;
        const bool loaded = game.load( LEVELS[n].field, LEVELS[n].rows, LEVELS[n].needed );
        CHECK( LEVELS[n].name, loaded );

        // Doing nothing must be safe, so there is time to look around.
        Game idle = game;
        for ( int i = 0; i < 400; ++i ) idle.tick( {} );
        CHECK( LEVELS[n].name, idle.status() == Status::Playing && idle.possible() );

        uint32_t events = 0;
        for ( const char* p = CASIBARI_WALKS[n]; *p; ++p ) { game.tick( input_of( *p ) ); events |= game.events(); }
        CHECK( LEVELS[n].name, game.status() == Status::Won );

        // Each page of the menu is about its own rule; the last one mixes them.
        static constexpr uint32_t THEME[5] = { 0, Turn, Weight, Unlock, 0 };
        const uint32_t theme = THEME[n / 12 % 5];
        CHECK( LEVELS[n].name, ( events & theme ) == theme );
    }
}

} // namespace

int main() {
    loading();
    promises();
    drawings();
    every_field();
    std::printf( "CASIBARI: %d checks, %d failed\n", checks, failures );
    return failures ? 1 : 0;
}
