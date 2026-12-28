//
//  PocketOS Labs - YUANA - the picture of a game
//

// Includes
#include "view.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace yuana {
namespace {

constexpr float HIGH = 540; // Units from top to bottom.
constexpr float DEEP = ROWS * TILE - HIGH; // The lowest place of the camera.

float units( int32_t fine ) { return float( fine ) / ONE; }

} // namespace


int tile_pixels( int h ) { return std::max( 8, int( std::lround( float( h ) * TILE / HIGH ) ) ); }
float drawing_scale( int h ) { return float( tile_pixels( h ) ) / TILE; }

void View::open( const Game& game, int w, int h ) {
    *this = View{};
    wide_ = float( w ) / drawing_scale( h );
    camera_x_ = std::clamp( units( game.x ) - wide_ * 0.4f, 0.0f, std::max( 0.0f, float( game.columns * TILE ) - wide_ ) );
    camera_y_ = DEEP;
    ground_ = units( game.y );
}

void View::burst( float x, float y, Look look, int count, float speed ) {
    for ( int i = 0; i < count; ++i ) {
        dice_ = dice_ * 1664525u + 1013904223u;
        const float angle = 6.2831853f * ( float( i ) + float( dice_ >> 24 ) / 512 ) / float( count );
        const float fast = speed * ( 0.6f + float( dice_ >> 16 & 255 ) / 420 );
        const int life = 18 + int( dice_ >> 8 & 15 );
        bits_[next_bit_] = { x, y, std::cos( angle ) * fast, std::sin( angle ) * fast * 0.8f - ( look == Puff ? 0.2f : 1.2f ), life, life, look };
        next_bit_ = ( next_bit_ + 1 ) % bits_.size();
    }
}

void View::step( const Game& game ) {
    ++time_;
    const float x = units( game.x ) + BODY_W / 2.0f, y = units( game.y );

    if ( game.events & TookMango ) burst( x, y + 18, Star, 5, 2.2f );
    if ( game.events & TookFlower ) burst( x, y + 18, Petal, 12, 3.4f );
    if ( game.events & Stomped ) burst( x, y + BODY_H, Star, 8, 3 );
    if ( game.events & ( Jumped | Landed ) ) burst( x, y + BODY_H, Puff, 4, 1.3f );
    if ( game.events & Hurt ) burst( x, y + 20, Puff, 8, 2.6f );
    if ( game.events & ( Flagged | WonLevel ) ) burst( x, y, Petal, 16, 3.8f );
    if ( game.events & Bounced ) parasol_steps_ = 10;
    if ( game.events & Landed ) land_steps_ = 7;
    if ( parasol_steps_ ) --parasol_steps_;
    if ( land_steps_ ) --land_steps_;

    for ( auto& bit : bits_ ) {
        if ( !bit.life ) continue;
        --bit.life;
        bit.x += bit.vx;
        bit.y += bit.vy;
        bit.vx *= 0.94f;
        bit.vy = bit.look == Puff ? bit.vy * 0.9f : bit.vy + 0.13f;
    }

    // Look a little ahead, and only follow upwards when it is needed.
    if ( game.events & Fell ) camera_x_ = x - wide_ * 0.4f, ground_ = y;
    ahead_ += ( std::clamp( units( game.vx ) * 26, -110.0f, 110.0f ) - ahead_ ) * 0.035f;
    const float goal_x = std::clamp( x - wide_ * 0.45f + ahead_ * std::min( 1.0f, wide_ / 960 ), 0.0f, std::max( 0.0f, float( game.columns * TILE ) - wide_ ) );
    camera_x_ += ( goal_x - camera_x_ ) * 0.13f;

    if ( game.on_ground ) ground_ = y;
    const float look_at = std::min( ground_, y + 60 );
    const float goal_y = std::clamp( std::max( look_at, y - 330 ) - 235, 0.0f, DEEP );
    camera_y_ += ( goal_y - camera_y_ ) * 0.09f;
}

void View::draw_layer( const Target& target, const Picture& picture, int y, float speed ) const {
    if ( !picture.w ) return;
    int x = -int( camera_x_ * speed * float( target.h ) / HIGH ) % picture.w;
    if ( x > 0 ) x -= picture.w;
    for ( ; x < target.w; x += picture.w ) yuana::draw( target, picture, x, y );
}

void View::draw( const Target& target, const Art& art, const Game& game ) const {
    const int tile = tile_pixels( target.h );
    const float s = art.scale;
    const int left = int( std::lround( camera_x_ * s ) ), top = int( std::lround( camera_y_ * s ) );
    const auto px = [&]( float x ) { return int( std::lround( x * s ) ) - left; };
    const auto py = [&]( float y ) { return int( std::lround( y * s ) ) - top; };

    // Behind everything: sky, far away, less far.
    const size_t pixels = size_t( target.w ) * size_t( target.h );
    if ( art.back.sky.size() == pixels ) std::memcpy( target.pixels, art.back.sky.data(), pixels * sizeof( uint16_t ) );
    const int rise = int( ( DEEP - camera_y_ ) * s );
    draw_layer( target, art.back.far, art.back.far_y + rise / 5, 0.16f );
    draw_layer( target, art.back.near, art.back.near_y + rise / 2, 0.42f );

    const int first = std::max( 0, left / tile - 3 ), last = std::min( game.columns - 1, ( left + target.w ) / tile + 3 );
    const auto spot_x = [&]( int column ) { return column * tile - left; };
    const auto spot_y = [&]( int row ) { return row * tile - top; };
    const int middle = tile / 2;

    // Gaps.
    for ( int column = first; column <= last; ++column )
        if ( !game.solid( column, ROWS - 1 ) )
            yuana::draw( target, art.deep, spot_x( column ), py( ROWS * TILE - 74 + 3 * std::sin( float( time_ ) * 0.05f ) ) );

    // Plants and houses stand behind the ground.
    for ( int column = first; column <= last; ++column ) {
        for ( int row = 0; row < ROWS; ++row ) {
            const Picture* plant = nullptr;
            switch ( game.at( column, row ) ) {
            case 't': plant = &art.palm; break;
            case 'd': plant = &art.divi; break;
            case 'k': plant = &art.cactus; break;
            case 'r': plant = &art.rock; break;
            case 'n': plant = &art.hut; break;
            case 'G': plant = &art.goal; break;
            case 'F': {
                const bool reached = game.flag_x >= column * TILE * ONE;
                plant = &( reached ? art.raised_flag : art.flag )[time_ / 14 % 2];
                break;
            }
            default: break;
            }
            if ( plant ) yuana::draw( target, *plant, spot_x( column ) + middle, spot_y( row + 1 ) + 1 );
        }
    }

    for ( int row = ROWS - 1; row >= 0; --row ) {
        if ( spot_y( row ) > target.h + tile || spot_y( row + 1 ) < -tile ) continue;
        for ( int column = first; column <= last; ++column ) {
            const int x = spot_x( column ), y = spot_y( row );
            const int kind = ( column * 7 + row * 13 + column * row ) % 3;

            switch ( game.at( column, row ) ) {
            case '#': {
                const auto open = [&]( int c, int r ) { return !game.solid( c, r ); };
                const bool up = row == 0 ? false : open( column, row - 1 );
                yuana::draw( target, art.ground[up][column > 0 && open( column - 1, row )][column + 1 < game.columns && open( column + 1, row )][kind], x, y );
                break;
            }
            case 'B': yuana::draw( target, art.block[( column * 5 + row * 3 ) % 4 == 0], x, y ); break;
            case '=': yuana::draw( target, art.plank, x, y ); break;
            case '-': {
                const int steps = game.loose_steps( column, row );
                if ( steps < 26 ) yuana::draw( target, art.loose, x + ( steps ? int( steps % 4 < 2 ? s * 1.5f : -s * 1.5f ) : 0 ), y );
                else if ( steps < 56 ) yuana::draw( target, art.loose, x, y + int( float( ( steps - 26 ) * ( steps - 26 ) ) * 0.4f * s ), false, 255 - ( steps - 26 ) * 8 );
                break;
            }
            case '^': yuana::draw( target, art.sharp[column % 2], x, y ); break;
            case 'U': yuana::draw( target, art.parasol[parasol_steps_ > 0], x + middle, y + tile + 1 ); break;
            case '|': yuana::draw( target, art.wind[time_ / 3 % 4], x, y ); break;
            case 'o': yuana::draw( target, art.mango, x + middle, y + middle + int( 3 * s * std::sin( float( time_ ) * 0.07f + float( column ) ) ) ); break;
            case 'h': yuana::draw( target, art.flower, x + middle, y + middle + int( 4 * s * std::sin( float( time_ ) * 0.05f + float( column ) ) ) ); break;
            default: break;
            }
        }
    }

    for ( int i = 0; i < game.thing_count; ++i ) {
        const Thing& thing = game.things[size_t( i )];
        if ( !thing.alive ) continue;
        const float x = units( thing.x ), y = units( thing.y );
        const int frame = int( time_ / 7 + unsigned( i ) ) % 4, mx = px( x + float( thing.w ) / 2 ), my = py( y + float( thing.h ) );
        const bool mirror = thing.way < 0;

        switch ( thing.kind ) {
        case Kind::Crab: yuana::draw( target, art.crab[frame], mx, my + 1 ); break;
        case Kind::Snake: yuana::draw( target, art.snake[frame], mx, my + 1, mirror ); break;
        case Kind::Pelican: yuana::draw( target, art.pelican[frame], mx, my - int( 12 * s ), mirror ); break;
        case Kind::Bat: yuana::draw( target, art.bat[int( time_ / 4 + unsigned( i ) ) % 4], mx, my - int( 11 * s ) ); break;
        case Kind::SidePlank: yuana::draw( target, art.boat, px( x ), py( y ) ); break;
        case Kind::LiftPlank: yuana::draw( target, art.lift, px( x ), py( y ) ); break;
        }
    }

    // Yuana. After a hit she blinks for a while.
    const Picture* pose = &art.stand[time_ / 16 % SWAY_FRAMES];
    if ( game.state == State::Won ) pose = &art.cheer[time_ / 12 % 2];
    else if ( game.state == State::Lost || game.safe_steps > 66 ) pose = &art.ouch;
    else if ( !game.on_ground ) pose = game.vy < 0 ? &art.jump : &art.fall;
    else if ( std::abs( game.vx ) > 200 ) pose = &art.run[( game.x / ONE / 13 % RUN_FRAMES + RUN_FRAMES ) % RUN_FRAMES];
    else if ( time_ % 190 < 9 ) pose = &art.blink;
    const bool faint = game.state == State::Playing && game.safe_steps && game.safe_steps / 5 % 2;
    const int down = land_steps_ && game.on_ground ? int( s * 2 ) : 0;
    yuana::draw( target, *pose, px( units( game.x ) + BODY_W / 2.0f ), py( units( game.y ) + BODY_H ) + 1 + down, game.looks_left, faint ? 110 : 255 );

    for ( const auto& bit : bits_ ) {
        if ( !bit.life ) continue;
        const Picture& picture = bit.look == Star ? art.star : bit.look == Puff ? art.puff : art.petal;
        yuana::draw( target, picture, px( bit.x ), py( bit.y ), false, std::min( 255, 255 * bit.life * 2 / bit.whole ) );
    }
}

} // namespace yuana
