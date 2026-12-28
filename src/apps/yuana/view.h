//
//  PocketOS Labs - YUANA - the picture of a game
//
//  Rule A6 of doc/YUANA-CONTRACT.md: looking never changes a Game.
//

#pragma once

// Includes
#include "art.h"
#include "game.h"

namespace yuana {

class View {
public:
    // The size of the screen in pixels, and a game to look at from its start.
    void open( const Game& game, int w, int h );

    // Once per step of the game: moves the camera and the loose stars.
    void step( const Game& game );

    void draw( const Target& target, const Art& art, const Game& game ) const;

    // Time goes on while a menu lies over the game.
    void wait() { ++time_; }
    uint32_t time() const { return time_; }

private:
    enum Look : uint8_t { Star, Puff, Petal, Stone };
    struct Bit {
        float x, y, vx, vy;
        int life = 0, whole = 1;
        Look look = Star;
    };

    // The part of the map where she is: the first column, and how many.
    void look_at_area( const Game& game );
    float hold( float camera_x ) const;
    void burst( float x, float y, Look look, int count, float speed );
    void draw_layer( const Target& target, const Picture& picture, int y, float speed ) const;

    float camera_x_ = 0, camera_y_ = 0, ahead_ = 0;
    float area_x_ = 0, area_wide_ = 0;
    float wide_ = 960; // Units that fit on the screen; it is always 540 high.
    float ground_ = 0; // The height where Yuana stood last.
    uint32_t time_ = 0;
    uint32_t dice_ = 1;
    int parasol_steps_ = 0;
    int land_steps_ = 0;
    int change_steps_ = 0; // She just grew or shrank.
    int from_power_ = 0, power_ = 0;
    int dark_steps_ = 0; // Out of a burrow it gets light again.
    int room_ = -1;
    std::array<Bit, 80> bits_{};
    size_t next_bit_ = 0;
};

// Pixels per tile on a screen of this height, and the scale of all drawings.
int tile_pixels( int h );
float drawing_scale( int h );

} // namespace yuana
