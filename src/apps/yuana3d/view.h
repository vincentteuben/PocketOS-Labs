//
//  PocketOS Labs - YUANA 3D - the camera and the picture
//
//  Rule A6 of doc/YUANA3D-CONTRACT.md: it only looks at the game.
//

#pragma once

// Includes
#include "game.h"
#include "painter.h"
#include "shapes.h"
#include "walk.h"
#include <algorithm>
#include <vector>

namespace yuana3d {

constexpr uint16_t rgb( uint32_t hex ) { return uint16_t( ( hex >> 8 & 0xf800 ) | ( hex >> 5 & 0x07e0 ) | ( hex >> 3 & 0x001f ) ); }

// The places along the way, one after another.
constexpr int PLACES = 4, PLACE_LENGTH = 400; // Metres.
constexpr int place_at( int metres ) { return metres / PLACE_LENGTH % PLACES; }

// The haze begins at 40 metres. At 190 a figure has the colour of the horizon, so that nothing jumps into the picture.
constexpr float HAZE_FROM = 40, HAZE_STEP = 10, FAR = 200;
inline int haze_at( float far ) { return std::clamp( int( ( far - HAZE_FROM ) / HAZE_STEP ), 0, HAZE - 1 ); }

class View {
public:
    void open( int w, int h );
    // Once for each step of the game: sparks, shaking and running legs.
    void step( const Game& game );
    void draw( uint16_t* pixels, const Game& game );
    // The free levels (land.cpp). step() also moves the camera, draw() does not.
    void open_level( const Walk& walk );
    void step( const Walk& walk );
    void draw( uint16_t* pixels, const Walk& walk );
    // The hands turn the camera (rules V1 and V2): to the right, and up to look down on her.
    void steer( float right, float up );
    float tilted() const { return behind().angle; } // How far it looks down.
    float turned() const { return turn_; } // Where the camera looks: 0 is the far side, then to the right.
    // FENIX does all the work itself, to compare (rule V4).
    void plain( bool on ) { painter_.plain = on; }
    // Leaves nothing out beforehand, to compare (rule V6).
    void everything( bool on ) { everything_ = on; }
    // Without the islands, to compare (rule V5).
    void bare( bool on ) { bare_ = on; }
    // From 0 to 1: the camera stands before her for the title.
    void face( float amount ) { face_ = amount; }

private:
    struct Rgb { float r, g, b; };
    struct Spark { float x = 0, y = 0, z = 0, dx = 0, dy = 0, dz = 0; int left = 0; Paint paint = Mango; };

    // How she stands or moves, for both games.
    struct Pose {
        float x, y, z, turn = 0, step = 0, lean = 0, squash = 0, rise = 0;
        enum { Runs, Flies, Slides, Hangs } does = Runs;
        bool still = false;
    };
    struct Block { Mesh mesh; Spot3 at; };
    struct Behind { float back, high, angle; }; // Where the camera stands, seen from her.
    Behind behind() const;
    float upright() const { return std::clamp( 1.25f - float( w_ ) / float( h_ ), 0.0f, 0.75f ); } // A screen that stands up.

    void target( uint16_t* pixels );
    void yuana( const Pose& pose );
    bool seen( Spot3 at, float reach, float& far ) const;
    bool hides( Spot3 at ) const;
    void water( const Walk& walk );
    void blocks( const std::vector<Block>& all );
    void blot( const Walk& walk, float x, float z, float size, float above = 0 );
    void lianas( const Walk& walk );
    void inhabitants( const Walk& walk );
    void flat( int haze );
    void build( const Walk& walk );
    void build_around( const Walk& walk );
    void around();
    void mix_colours( float metres );
    void sky();
    void ground( const Game& game );
    void put( const Mesh& mesh, Spot3 at, Spot3 turn = {}, Spot3 size = { 1, 1, 1 }, float whole = 0, bool lit = true );
    void shadow( float x, float z, float w, float l );
    void scenery( const Game& game );
    void things( const Game& game );
    void yuana( const Game& game );
    void sparks();
    void burst( Spot3 at, int count, Paint paint, float power );
    bool look( Spot3 at, float& x, float& y, float& size ) const;
    void dot( float x, float y, float rx, float ry, uint16_t colour );
    float bend_x( float z ) const { return curve_ * z * z; }
    static float bend_y( float z ) { return z > 0 ? -0.0001f * z * z : 0; }

    Shapes shapes_;
    Mesh floor_[HAZE], shade_, shade_land_, rope_;
    std::vector<Block> land_, chute_;
    // The islands around a level, only to look at.
    struct Islet { Spot3 at; float wide; Mesh land; };
    struct Prop { const Mesh* mesh; Spot3 at; float turn, size; };
    std::vector<Islet> islets_;
    std::vector<Prop> props_;
    bool bare_ = false, everything_ = false;
    std::vector<float> depth_;
    Painter painter_;
    uint16_t table_[HAZE * TABLE_W]{};
    fenix::config_t light_;
    fenix::camera_t camera_;
    fenix::surface_t target_{};
    Rgb sky_top_{}, sky_low_{};
    float night_ = 0, metres_ = 0, curve_ = 0, face_ = 0;
    int w_ = 0, h_ = 0;
    bool free_ = false; // A free level: the world stands still and the camera turns.

    // Only step() changes these.
    Spark sparks_[96];
    int next_spark_ = 0, shake_ = 0;
    float run_ = 0, lean_ = 0, squash_ = 0;
    uint32_t time_ = 0;
    float turn_ = 0, her_turn_ = 0, back_ = 5; // The camera and she; how far the camera stands behind.
    float lift_ = 0, tilt_ = 0; // Tilt by the hands.
    int hand_ = 0; // Steps before the camera follows her again.
    Spot3 focus_{};
};

} // namespace yuana3d
