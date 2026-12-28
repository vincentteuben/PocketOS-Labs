//
//  PocketOS Labs - YUANA 3D - the camera and the picture
//
//  Rule A6 of doc/YUANA3D-CONTRACT.md: it only looks at the game.
//

#pragma once

// Includes
#include "game.h"
#include "shapes.h"
#include <vector>

namespace yuana3d {

constexpr uint16_t rgb( uint32_t hex ) { return uint16_t( ( hex >> 8 & 0xf800 ) | ( hex >> 5 & 0x07e0 ) | ( hex >> 3 & 0x001f ) ); }

// The places along the way, one after another.
constexpr int PLACES = 4, PLACE_LENGTH = 400; // Metres.
constexpr int place_at( int metres ) { return metres / PLACE_LENGTH % PLACES; }

class View {
public:
    void open( int w, int h );
    // Once for each step of the game: sparks, shaking and running legs.
    void step( const Game& game );
    void draw( uint16_t* pixels, const Game& game );
    // From 0 to 1: the camera stands before her for the title.
    void face( float amount ) { face_ = amount; }

private:
    struct Rgb { float r, g, b; };
    struct Spark { float x = 0, y = 0, z = 0, dx = 0, dy = 0, dz = 0; int left = 0; Paint paint = Mango; };

    void mix_colours( float metres );
    void sky();
    void ground( const Game& game );
    void put( const Mesh& mesh, Spot3 at, Spot3 turn = {}, Spot3 size = { 1, 1, 1 } );
    void shadow( float x, float z, float w, float l );
    void scenery( const Game& game );
    void things( const Game& game );
    void yuana( const Game& game );
    void sparks();
    void burst( Spot3 at, int count, Paint paint, float power );
    bool look( Spot3 at, float& x, float& y, float& size ) const;
    void dot( float x, float y, float rx, float ry, uint16_t colour );
    float bend_x( float z ) const { return curve_ * z * z; }
    static float bend_y( float z ) { return z > 0 ? -0.0004f * z * z : 0; }

    Shapes shapes_;
    Mesh floor_[HAZE], shade_;
    std::vector<float> depth_;
    uint16_t table_[HAZE * TABLE_W]{};
    fenix::config_t light_;
    fenix::camera_t camera_;
    fenix::surface_t target_{};
    Rgb sky_top_{}, sky_low_{};
    float night_ = 0, metres_ = 0, curve_ = 0, face_ = 0;
    int w_ = 0, h_ = 0;

    // Only step() changes these.
    Spark sparks_[96];
    int next_spark_ = 0, shake_ = 0;
    float run_ = 0, lean_ = 0, squash_ = 0;
    uint32_t time_ = 0;
};

} // namespace yuana3d
