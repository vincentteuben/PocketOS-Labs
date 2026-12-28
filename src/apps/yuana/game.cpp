//
//  PocketOS Labs - YUANA - rules of the game
//

// Includes
#include "game.h"
#include <cstring>

namespace yuana {
namespace {

// Speeds in fine steps per step. 256 is one unit.
constexpr int RUN = 1330, RUN_FASTER = 120, RUN_SLOWER = 150, AIR_FASTER = 95, AIR_SLOWER = 45;
constexpr int JUMP = 3430, PULL_HELD = 141, PULL_CUT = 380, PULL_DOWN = 195, FASTEST_FALL = 3500;
constexpr int BOUNCE = 2300, BOUNCE_HELD = 3300, PARASOL = 5250, WIND = 330, WIND_FASTEST = 2000;
constexpr int KNOCK_UP = 1700, KNOCK_SIDE = 900;

constexpr int LATE_STEPS = 6, EARLY_STEPS = 6, SAFE_STEPS = 90;
constexpr int LOOSE_FALLS = 26, LOOSE_BACK = 200;
constexpr int CELL = TILE * ONE;
constexpr int AWAKE = 22 * CELL; // Animals further away stand still.
constexpr int PLANK_RANGE = 4 * CELL;
constexpr const char* SIGNS = ".#B=-U^|ohF@Gcspb>vtdkrn";

// 0..256..0 in 512 steps, slow at both ends.
int32_t swing( int phase ) {
    const int p = phase < 256 ? phase : 512 - phase;
    return p * p * ( 768 - 2 * p ) >> 16;
}

int32_t toward( int32_t value, int32_t goal, int32_t change ) {
    return value < goal ? ( value + change > goal ? goal : value + change )
                        : ( value - change < goal ? goal : value - change );
}

bool make_thing( char sign, int column, int row, Thing& thing ) {
    thing = {};
    thing.alive = true;
    thing.way = -1;

    switch ( sign ) {
    case 'c': thing.kind = Kind::Crab, thing.w = 40, thing.h = 28; break;
    case 's': thing.kind = Kind::Snake, thing.w = 60, thing.h = 26; break;
    case 'p': thing.kind = Kind::Pelican, thing.w = 52, thing.h = 34; break;
    case 'b': thing.kind = Kind::Bat, thing.w = 44, thing.h = 30; break;
    case '>': thing.kind = Kind::SidePlank, thing.w = 96, thing.h = 14; break;
    case 'v': thing.kind = Kind::LiftPlank, thing.w = 96, thing.h = 14; break;
    default: return false;
    }

    const bool plank = sign == '>' || sign == 'v';
    thing.x = column * CELL + ( plank || sign == 's' ? 0 : ( TILE - thing.w ) / 2 * ONE );
    thing.y = row * CELL + ( plank ? 0 : ( TILE - thing.h ) * ONE );
    thing.from_x = thing.x;
    thing.from_y = thing.y;
    thing.phase = int16_t( column * 37 % 512 ); // Not all at the same moment.
    return true;
}

} // namespace


bool Game::start( const Level& level ) {
    Game next;
    if ( !level.parts || level.part_count < 1 ) return false;

    for ( auto& row : next.map_ ) row.fill( '.' );
    int starts = 0, goals = 0, flowers_here = 0;

    // Part after part, from left to right.
    for ( int n = 0; n < level.part_count; ++n ) {
        const Part& part = level.parts[n];
        const int above = ROWS - 2 - part.count;
        if ( !part.rows || part.count < 1 || above < 0 ) return false;
        const int width = int( std::strlen( part.rows[0] ) );
        if ( width < 1 || next.columns + width > MAX_COLUMNS ) return false;

        for ( int line = 0; line < part.count; ++line ) {
            if ( int( std::strlen( part.rows[line] ) ) != width ) return false;
            const int row = above + line;

            for ( int i = 0; i < width; ++i ) {
                const char sign = part.rows[line][i];
                const int column = next.columns + i;
                if ( !std::strchr( SIGNS, sign ) ) return false;

                Thing thing;
                if ( make_thing( sign, column, row, thing ) ) {
                    if ( next.thing_count == MAX_THINGS ) return false;
                    next.things[size_t( next.thing_count++ )] = thing;
                    continue;
                }

                if ( sign == '@' ) {
                    ++starts;
                    next.x = column * CELL + ( TILE - BODY_W ) / 2 * ONE;
                    next.y = row * CELL + ( TILE - BODY_H ) * ONE;
                    continue;
                }

                if ( sign == '-' ) {
                    if ( next.loose_count_ == int( next.loose_.size() ) ) return false;
                    next.loose_[size_t( next.loose_count_++ )] = { int16_t( column ), int16_t( row ), 0 };
                }

                if ( sign == 'h' && ++flowers_here > MAX_FLOWERS ) return false;
                goals += sign == 'G';
                next.map_[size_t( row )][size_t( column )] = sign;

                // The ground goes on to the bottom.
                if ( sign == '#' && line == part.count - 1 )
                    for ( int deep = row + 1; deep < ROWS; ++deep ) next.map_[size_t( deep )][size_t( column )] = '#';
            }
        }

        next.columns += width;
    }

    if ( starts != 1 || goals != 1 ) return false;
    next.flag_x = next.x;
    next.flag_y = next.y;
    *this = next;
    return true;
}

char Game::at( int column, int row ) const {
    if ( column < 0 || column >= columns ) return 'B';
    if ( row < 0 || row >= ROWS ) return '.';
    return map_[size_t( row )][size_t( column )];
}

bool Game::solid( int column, int row ) const {
    const char sign = at( column, row );
    return sign == '#' || sign == 'B';
}

int Game::loose_steps( int column, int row ) const {
    for ( int i = 0; i < loose_count_; ++i )
        if ( loose_[size_t( i )].column == column && loose_[size_t( i )].row == row ) return loose_[size_t( i )].steps;
    return 0;
}

bool Game::blocked( int32_t left, int32_t top ) const {
    if ( left < 0 ) return true;
    const int last_column = ( left + BODY_W * ONE - 1 ) / CELL, last_row = ( top + BODY_H * ONE - 1 ) / CELL;

    for ( int row = top / CELL; row <= last_row; ++row )
        for ( int column = left / CELL; column <= last_column; ++column )
            if ( solid( column, row ) ) return true;

    return false;
}

void Game::hurt() {
    if ( safe_steps || state != State::Playing ) return;
    events |= Hurt;
    safe_steps = SAFE_STEPS + 1; // This step counts too.
    --hearts;
    vy = -KNOCK_UP;
    vx = looks_left ? KNOCK_SIDE : -KNOCK_SIDE;
    own_jump_ = false;
}

void Game::move_things() {
    for ( int i = 0; i < thing_count; ++i ) {
        Thing& thing = things[size_t( i )];
        if ( !thing.alive ) continue;
        const int32_t distance = thing.from_x - x;
        if ( distance > AWAKE || distance < -AWAKE ) continue;

        if ( thing.kind == Kind::Crab || thing.kind == Kind::Snake ) {
            const int32_t next = thing.x + thing.way * ( thing.kind == Kind::Crab ? 220 : 340 );
            const int32_t front = thing.way < 0 ? next : next + thing.w * ONE - 1;
            const int column = front < 0 ? -1 : front / CELL, row = thing.y / CELL;
            const char below = at( column, row + 1 );

            // Turn at a wall and at the end of the ground.
            if ( solid( column, row ) || at( column, row ) == '^' || ( below != '#' && below != 'B' && below != '=' ) )
                thing.way = int8_t( -thing.way );
            else thing.x = next;
            continue;
        }

        const int32_t before = swing( thing.phase );
        thing.phase = int16_t( ( thing.phase + ( thing.kind == Kind::Bat ? 3 : 2 ) ) % 512 );
        const int32_t now = swing( thing.phase );
        const int32_t old_x = thing.x;

        switch ( thing.kind ) {
        case Kind::SidePlank: thing.x = thing.from_x + PLANK_RANGE / 256 * now; break;
        case Kind::LiftPlank: thing.y = thing.from_y - PLANK_RANGE / 256 * now; break;
        case Kind::Pelican:
            thing.x = thing.from_x - 5 * CELL / 256 * now;
            thing.y = thing.from_y + 40 * swing( thing.phase * 3 % 512 );
            break;
        default: thing.y = thing.from_y - 3 * CELL / 256 * now; break;
        }
        if ( now != before && thing.kind == Kind::Pelican ) thing.way = now > before ? -1 : 1;

        // Who stands on a plank goes along, unless the ground is in the way.
        if ( carried_by_ == i ) {
            const int32_t side = x + thing.x - old_x, top = thing.y - BODY_H * ONE;
            if ( side >= 0 && !blocked( side, y ) ) x = side;
            if ( top >= 0 && !blocked( x, top ) ) y = top;
        }
    }
}

void Game::meet_things( int32_t old_bottom ) {
    const int32_t falling = vy;
    bool scratched = false;

    for ( int i = 0; i < thing_count; ++i ) {
        Thing& thing = things[size_t( i )];
        if ( !thing.alive || thing.kind == Kind::SidePlank || thing.kind == Kind::LiftPlank ) continue;
        if ( x + BODY_W * ONE <= thing.x + 4 * ONE || x >= thing.x + ( thing.w - 4 ) * ONE ) continue;
        if ( y + BODY_H * ONE <= thing.y || y >= thing.y + thing.h * ONE ) continue;

        if ( falling > 0 && old_bottom <= thing.y + 16 * ONE ) {
            thing.alive = false;
            events |= Stomped;
            vy = jump_held_ ? -BOUNCE_HELD : -BOUNCE;
            own_jump_ = false;
            on_ground = false;
            edge_steps_ = LATE_STEPS + 1;
        } else scratched = true;
    }

    // Animals can walk through each other. Landing on one of them costs nothing.
    if ( scratched && !( events & Stomped ) ) hurt();
}

void Game::take_signs() {
    const int first_row = y / CELL, last_row = ( y + BODY_H * ONE - 1 ) / CELL;
    const int first = x / CELL, last = ( x + BODY_W * ONE - 1 ) / CELL;

    for ( int row = first_row; row <= last_row; ++row ) {
        for ( int column = first; column <= last; ++column ) {
            if ( row >= ROWS || column >= columns ) continue;
            if ( hearts <= 0 ) return; // Lost: no mango or goal helps any more.
            char& sign = map_[size_t( row )][size_t( column )];
            // The place of Yuana, seen from the corner of this tile.
            const int left = ( x - column * CELL ) / ONE, top = ( y - row * CELL ) / ONE;

            if ( sign == 'o' ) {
                sign = '.';
                events |= TookMango;
                if ( ++mangoes % MANGOES_PER_HEART == 0 && hearts < MAX_HEARTS ) {
                    ++hearts;
                    events |= GotHeart;
                }
            } else if ( sign == 'h' ) {
                // Flowers have a number from left to right; the eaten ones became '*'.
                int number = 0;
                for ( int c = 0; c < column; ++c )
                    for ( int r = 0; r < ROWS; ++r ) number += map_[size_t( r )][size_t( c )] == 'h' ||
                        map_[size_t( r )][size_t( c )] == '*';
                sign = '*';
                flowers |= 1u << number;
                events |= TookFlower;
            } else if ( sign == 'F' ) {
                const int32_t place = column * CELL + ( TILE - BODY_W ) / 2 * ONE;
                if ( flag_x < place ) {
                    flag_x = place;
                    flag_y = row * CELL + ( TILE - BODY_H ) * ONE;
                    events |= Flagged;
                }
            } else if ( sign == '^' ) {
                if ( left + BODY_W > 10 && left < 38 && top + BODY_H > 14 ) hurt();
            } else if ( sign == '|' ) {
                vy = vy - WIND < -WIND_FASTEST ? toward( vy, -WIND_FASTEST, WIND ) : vy - WIND;
                own_jump_ = false;
            } else if ( sign == 'U' ) {
                if ( vy > 0 && top + BODY_H > 12 ) {
                    vy = -PARASOL;
                    own_jump_ = false;
                    events |= Bounced;
                }
            } else if ( sign == 'G' && state == State::Playing ) {
                state = State::Won;
                events |= WonLevel;
            }
        }
    }
}

void Game::step( Buttons buttons ) {
    events = 0;
    if ( state != State::Playing ) return;
    ++steps;
    if ( safe_steps ) --safe_steps;

    for ( int i = 0; i < loose_count_; ++i ) {
        Loose& plank = loose_[size_t( i )];
        if ( plank.steps && ++plank.steps > LOOSE_BACK ) plank.steps = 0;
        if ( plank.steps == LOOSE_FALLS ) events |= Crumbled;
    }

    move_things();

    // Run.
    const int way = int( buttons.right ) - int( buttons.left );
    if ( way ) {
        looks_left = way < 0;
        const bool turning = ( vx > 0 && way < 0 ) || ( vx < 0 && way > 0 );
        vx = toward( vx, way * RUN, ( on_ground ? RUN_FASTER : AIR_FASTER ) * ( turning ? 2 : 1 ) );
    } else vx = toward( vx, 0, on_ground ? RUN_SLOWER : AIR_SLOWER );

    // Jump. A press just before landing or just after an edge counts.
    if ( buttons.jump && !jump_held_ ) early_steps_ = EARLY_STEPS + 1;
    else if ( early_steps_ ) --early_steps_;
    edge_steps_ = on_ground ? 0 : edge_steps_ + 1;
    jump_held_ = buttons.jump;

    if ( early_steps_ && edge_steps_ <= LATE_STEPS ) {
        vy = -JUMP;
        own_jump_ = true;
        early_steps_ = 0;
        edge_steps_ = LATE_STEPS + 1;
        on_ground = false;
        events |= Jumped;
    } else {
        vy += vy >= 0 ? PULL_DOWN : own_jump_ && !jump_held_ ? PULL_CUT : PULL_HELD;
        if ( vy > FASTEST_FALL ) vy = FASTEST_FALL;
    }

    // Sideways first, then up or down. No speed is more than half a tile.
    const int32_t next_x = x + vx;
    if ( !blocked( next_x, y ) ) x = next_x;
    else {
        x = vx > 0 ? ( ( next_x + BODY_W * ONE - 1 ) / CELL ) * CELL - BODY_W * ONE
                   : next_x < 0 ? 0 : ( next_x / CELL + 1 ) * CELL;
        vx = 0;
    }

    const int32_t old_bottom = y + BODY_H * ONE;
    const bool was_on_ground = on_ground;
    const int32_t fall_speed = vy;
    int32_t next_y = y + vy;
    on_ground = false;
    carried_by_ = -1;

    if ( next_y < 0 ) next_y = 0, vy = 0;
    if ( vy < 0 ) {
        if ( blocked( x, next_y ) ) {
            next_y = ( next_y / CELL + 1 ) * CELL;
            vy = 0;
        }
        y = next_y;
    } else {
        // The highest floor between the old and the new place.
        const int32_t bottom = next_y + BODY_H * ONE;
        int32_t floor = bottom;
        bool found = false;
        const int row = ( bottom - 1 ) / CELL;

        for ( int column = x / CELL; column <= ( x + BODY_W * ONE - 1 ) / CELL; ++column ) {
            const char sign = at( column, row );
            const int broken = sign == '-' ? loose_steps( column, row ) : 0;
            const bool plank = sign == '=' || ( sign == '-' && broken < LOOSE_FALLS );
            if ( !solid( column, row ) && !( plank && old_bottom <= row * CELL ) ) continue;
            floor = row * CELL;
            found = true;
        }

        for ( int i = 0; i < thing_count; ++i ) {
            const Thing& thing = things[size_t( i )];
            if ( thing.kind != Kind::SidePlank && thing.kind != Kind::LiftPlank ) continue;
            if ( x + BODY_W * ONE <= thing.x || x >= thing.x + thing.w * ONE ) continue;
            // A lift comes up by less than 6 units in a step.
            if ( old_bottom > thing.y + 6 * ONE || bottom < thing.y || thing.y > floor ) continue;
            if ( thing.y < BODY_H * ONE || blocked( x, thing.y - BODY_H * ONE ) ) continue;
            floor = thing.y;
            found = true;
            carried_by_ = i;
        }

        y = floor - BODY_H * ONE;
        if ( found ) {
            on_ground = true;
            vy = 0;
            own_jump_ = false;
            if ( !was_on_ground && fall_speed > 600 ) events |= Landed;

            for ( int i = 0; i < loose_count_ && carried_by_ < 0; ++i ) {
                Loose& plank = loose_[size_t( i )];
                const bool here = plank.row * CELL == floor && plank.column * CELL < x + BODY_W * ONE &&
                    ( plank.column + 1 ) * CELL > x;
                if ( here && !plank.steps ) plank.steps = 1;
            }
        }
    }

    // meet_things looks at the falling speed, also when the ground was reached in the same step.
    if ( on_ground ) {
        vy = fall_speed > PULL_DOWN ? fall_speed : 0;
        const int32_t stayed = vy;
        meet_things( old_bottom );
        if ( vy == stayed ) vy = 0;
    } else meet_things( old_bottom );

    if ( state == State::Playing ) take_signs();

    if ( y > ROWS * CELL ) {
        events = ( events & ~uint32_t( Hurt ) ) | Fell;
        --hearts;
        x = flag_x;
        y = flag_y;
        vx = vy = 0;
        safe_steps = SAFE_STEPS;
        looks_left = own_jump_ = false;
    }

    if ( hearts <= 0 ) {
        hearts = 0;
        state = State::Lost;
        events |= LostLevel;
    }
}

} // namespace yuana
