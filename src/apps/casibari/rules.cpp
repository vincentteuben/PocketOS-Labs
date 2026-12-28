//
//  PocketOS Labs - CASIBARI rules
//

// Includes
#include "rules.h"
#include <cstring>

namespace casibari {
namespace {

bool heavy( Kind k ) { return k == Kind::Rock || k == Kind::Gold || k == Kind::Barrel; }
bool round( Kind k ) { return k == Kind::Rock || k == Kind::Gold; }
bool creature( Kind k ) { return k == Kind::Crab || k == Kind::Glow; }

} // namespace

bool kind_of( char letter, Kind& kind, Dir& dir ) {
    dir = Dir::None;

    switch ( letter ) {
    case ' ': kind = Kind::Empty; return true;
    case '.': kind = Kind::Bush; return true;
    case 'O': kind = Kind::Rock; return true;
    case '*': kind = Kind::Gold; return true;
    case '#': kind = Kind::Brick; return true;
    case '%': kind = Kind::Steel; return true;
    case 'X': kind = Kind::Exit; return true;
    case '@': kind = Kind::Player; return true;
    case 'c': kind = Kind::Crab; dir = Dir::Right; return true;
    case 'w': kind = Kind::Glow; dir = Dir::Left; return true;
    case 'b': kind = Kind::Barrel; return true;
    case 'd': kind = Kind::Dynamite; return true;
    case '<': kind = Kind::GateLeft; return true;
    case '>': kind = Kind::GateRight; return true;
    case '^': kind = Kind::GateUp; return true;
    case 'v': kind = Kind::GateDown; return true;
    default: return false;
    }
}

bool Game::load( const char* const* rows, int count, int needed ) {
    if ( !rows || count < 3 || count > MAX_H || needed < 0 ) return false;

    const int width = int( std::strlen( rows[0] ) );
    if ( width < 3 || width > MAX_W ) return false;

    Game fresh;
    int players = 0;
    fresh.w_ = width;
    fresh.h_ = count;
    fresh.needed_ = needed;

    for ( int y = 0; y < count; ++y ) {
        if ( int( std::strlen( rows[y] ) ) != width ) return false;

        for ( int x = 0; x < width; ++x ) {
            auto& c = fresh.cell( x, y );
            if ( !kind_of( rows[y][x], c.kind, c.dir ) ) return false;

            // Every rule looks at neighbours, so the border must be closed.
            const bool edge = x == 0 || y == 0 || x == width - 1 || y == count - 1;
            if ( edge && c.kind != Kind::Steel ) return false;

            c.spin = uint8_t( ( x * 5 + y * 3 ) % 8 );

            if ( c.kind == Kind::Player ) {
                fresh.px_ = x;
                fresh.py_ = y;
                ++players;
            }
        }
    }

    if ( players != 1 ) return false;
    *this = fresh;
    return true;
}

void Game::move( int x, int y, int tx, int ty, int ticks ) {
    Cell moving = cell( x, y );
    moving.from_x = int8_t( x - tx );
    moving.from_y = int8_t( y - ty );
    moving.ticks = uint8_t( ticks );
    moving.since = now_;

    cell( tx, ty ) = moving;
    cell( x, y ) = {};
    done_[std::size_t( ty * MAX_W + tx )] = now_;
}

void Game::explode( int x, int y ) {
    const Kind remains = is( x, y, Kind::Glow ) ? Kind::Gold : Kind::Empty;
    events_ |= Boom;

    for ( int ty = y - 1; ty <= y + 1; ++ty ) {
        for ( int tx = x - 1; tx <= x + 1; ++tx ) {
            auto& c = cell( tx, ty );
            if ( c.kind == Kind::Steel || c.kind == Kind::Exit ) continue;

            const bool self = tx == x && ty == y;

            // Powder, dynamite and creatures join in, a moment later.
            if ( !self && ( c.kind == Kind::Barrel || c.kind == Kind::Bomb || c.kind == Kind::Dynamite ||
                creature( c.kind ) ) ) {
                if ( !c.timer || c.timer > CHAIN_TICKS ) c.timer = CHAIN_TICKS;
                continue;
            }

            if ( c.kind == Kind::Player ) {
                status_ = Status::Dead;
                events_ |= Died;
            }

            // A second blast never burns the gold that a first one leaves.
            const Kind next = c.kind == Kind::Blast && c.next == Kind::Gold ? Kind::Gold : remains;
            c = {};
            c.kind = Kind::Blast;
            c.next = next;
            c.timer = BLAST_TICKS;
            c.since = now_;
            c.ticks = BLAST_TICKS;
            done_[std::size_t( ty * MAX_W + tx )] = now_;
        }
    }
}

// Eats or picks up what lies there. True when the place is free to enter.
bool Game::take( int x, int y ) {
    switch ( at( x, y ).kind ) {
    case Kind::Empty: return true;
    case Kind::Bush: events_ |= Munch; return true;
    case Kind::Gold:
        // Falling gold is as hard as a rock.
        if ( at( x, y ).falling ) return false;
        ++gold_;
        events_ |= Coin | ( gold_ == needed_ ? uint32_t( ExitOpen ) : 0u );
        return true;
    case Kind::Dynamite:
        if ( at( x, y ).timer ) return false;
        ++dynamite_;
        events_ |= PickUp;
        return true;
    default: return false;
    }
}

void Game::act( Input input ) {
    if ( input.bomb && dynamite_ && !fuse_ ) {
        --dynamite_;
        fuse_ = FUSE_TICKS;
        events_ |= FuseLit;
    }

    if ( busy_ ) { --busy_; return; }

    if ( input.dir == Dir::None ) { lean_ = 0; return; }
    facing_ = input.dir;

    const auto d = step_of( input.dir );
    const int tx = px_ + d.x, ty = py_ + d.y;
    const Kind there = at( tx, ty ).kind;

    if ( input.bite ) {
        if ( there != Kind::Empty && take( tx, ty ) ) cell( tx, ty ) = {};
        lean_ = 0;
        return;
    }

    int x = tx, y = ty, ticks = 1;
    const bool gate = ( there == Kind::GateLeft && input.dir == Dir::Left ) ||
        ( there == Kind::GateRight && input.dir == Dir::Right ) ||
        ( there == Kind::GateUp && input.dir == Dir::Up ) ||
        ( there == Kind::GateDown && input.dir == Dir::Down );

    if ( gate ) {
        x += d.x;
        y += d.y;
        if ( !take( x, y ) ) return;
        ticks = 2;
        busy_ = 1;
        events_ |= Hop;
    } else if ( there == Kind::Exit ) {
        if ( !exit_open() ) return;
        status_ = Status::Won;
        events_ |= Won;
    } else if ( creature( there ) ) {
        explode( px_, py_ );
        return;
    } else if ( ( there == Kind::Rock || there == Kind::Barrel ) && d.y == 0 ) {
        const auto& load = at( tx, ty );
        const bool pushable = !load.falling && !load.timer && is( tx + d.x, ty, Kind::Empty );
        if ( !pushable ) { lean_ = 0; return; }

        // One tick of leaning first, so a passing touch does not move it.
        if ( lean_dir_ != input.dir ) lean_ = 0;
        lean_dir_ = input.dir;
        if ( ++lean_ < 2 ) return;

        cell( tx, ty ).spin = uint8_t( ( cell( tx, ty ).spin + 8 + d.x * 2 ) % 8 );
        cell( tx, ty ).loose = false;
        move( tx, ty, tx + d.x, ty, 1 );
        events_ |= Push;
        lean_ = 1;
    } else if ( !take( tx, ty ) ) {
        lean_ = 0;
        return;
    } else lean_ = 0;

    const int old_x = px_, old_y = py_;
    move( px_, py_, x, y, ticks );
    px_ = x;
    py_ = y;

    // Leaving the burning dynamite behind.
    if ( fuse_ ) {
        auto& c = cell( old_x, old_y );
        c = {};
        c.kind = Kind::Bomb;
        c.timer = uint8_t( fuse_ );
        c.since = now_;
        fuse_ = 0;
    }
}

void Game::drop( int x, int y ) {
    auto& c = cell( x, y );
    const auto& below = at( x, y + 1 );

    if ( below.kind == Kind::Empty ) {
        if ( !c.falling && !c.loose ) { c.loose = true; return; }
        c.falling = true;
        c.loose = false;
        move( x, y, x, y + 1, 1 );
        return;
    }

    if ( c.falling ) {
        if ( c.kind == Kind::Barrel ) { explode( x, y ); return; }

        if ( below.kind == Kind::Player || creature( below.kind ) || below.kind == Kind::Barrel ) {
            explode( x, y + 1 );
            return;
        }

        // Something still on its way down is caught up with, not landed on.
        if ( !below.falling ) {
            c.falling = false;
            events_ |= c.kind == Kind::Gold ? Clink : Thud;
        }
        return;
    }

    if ( round( c.kind ) && round( below.kind ) && !below.falling ) {
        for ( int side : { -1, 1 } ) {
            if ( !is( x + side, y, Kind::Empty ) || !is( x + side, y + 1, Kind::Empty ) ) continue;
            if ( !c.loose ) { c.loose = true; return; }

            c.loose = false;
            c.falling = true;
            c.spin = uint8_t( ( c.spin + 8 + side * 2 ) % 8 );
            move( x, y, x + side, y, 1 );
            return;
        }
    }

    c.loose = false;
}

void Game::walk( int x, int y ) {
    // Creatures take two ticks for a step, so the player is faster.
    if ( now_ % 2 ) return;

    auto& c = cell( x, y );
    const int hand = c.kind == Kind::Crab ? -1 : 1;

    for ( const int quarter : { hand, 0 } ) {
        const Dir d = turned( c.dir, quarter );
        const auto s = step_of( d );

        if ( is( x + s.x, y + s.y, Kind::Player ) ) { explode( x + s.x, y + s.y ); return; }

        if ( is( x + s.x, y + s.y, Kind::Empty ) ) {
            c.dir = d;
            move( x, y, x + s.x, y + s.y, 2 );
            return;
        }
    }

    c.dir = turned( c.dir, -hand );
}

void Game::tick( Input input ) {
    events_ = 0;
    if ( status_ == Status::Won ) return;
    ++now_;

    if ( status_ == Status::Playing ) act( input );
    if ( status_ == Status::Won ) return;

    if ( fuse_ && --fuse_ == 0 ) explode( px_, py_ );

    // From the bottom up, so a stack comes down together.
    for ( int y = h_ - 2; y > 0; --y ) {
        for ( int x = 1; x < w_ - 1; ++x ) {
            auto& c = cell( x, y );
            if ( done_[std::size_t( y * MAX_W + x )] == now_ ) continue;

            if ( c.kind == Kind::Blast ) {
                if ( --c.timer == 0 ) {
                    const Kind next = c.next;
                    c = {};
                    c.kind = next;
                }
                continue;
            }

            if ( c.timer && --c.timer == 0 ) { explode( x, y ); continue; }
            if ( heavy( c.kind ) && !( c.kind == Kind::Barrel && c.timer ) ) drop( x, y );
            else if ( creature( c.kind ) && !c.timer ) walk( x, y );
        }
    }
}

bool Game::possible() const {
    int left = gold_;

    for ( int y = 0; y < h_; ++y )
        for ( int x = 0; x < w_; ++x ) {
            const auto& c = at( x, y );
            if ( c.kind == Kind::Gold || ( c.kind == Kind::Blast && c.next == Kind::Gold ) ) ++left;
            else if ( c.kind == Kind::Glow ) left += 9;
        }

    return left >= needed_;
}

uint64_t Game::signature() const {
    uint64_t hash = 1469598103934665603ull;
    const auto mix = [&]( uint64_t v ) { hash = ( hash ^ v ) * 1099511628211ull; };

    mix( uint64_t( px_ * 64 + py_ ) );
    mix( uint64_t( gold_ * 64 + dynamite_ ) );
    mix( uint64_t( fuse_ * 8 + busy_ * 4 + lean_ + ( now_ % 2 ) * 1024 ) );

    for ( int y = 1; y < h_ - 1; ++y )
        for ( int x = 1; x < w_ - 1; ++x ) {
            const auto& c = at( x, y );
            if ( c.kind == Kind::Empty || c.kind == Kind::Bush || c.kind == Kind::Steel ) continue;
            mix( uint64_t( y * MAX_W + x ) << 24 | uint64_t( c.kind ) << 16 | uint64_t( c.dir ) << 12 |
                uint64_t( c.timer ) << 4 | uint64_t( c.loose ) << 1 | uint64_t( c.falling ) );
        }

    return hash;
}

} // namespace casibari
