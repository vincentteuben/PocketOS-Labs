//
//  PocketOS Labs - YUANA 3D - shapes
//
//  Every figure is made of balls, boxes and tubes with flat colours. FENIX
//  draws a face with one texture coordinate as plain spans, so a colour is
//  one texel of a small table: 64 colours wide, one row for each depth of haze.
//

#pragma once

// Includes
#include "graphics/fenix/fenix3d.h"
#include <cstdint>
#include <vector>

namespace yuana3d {

enum Paint : uint8_t {
    Skin, SkinDark, SkinLight, Spike, SpikeDark, White, Black, Petal, PetalHeart, Belly,
    Shell, ShellLight, Claw, Mango, MangoRed, Leaf, Stone, StoneLight, Moss, Bark, BarkLight,
    Pole, Rope, FlagRed, FlagYellow, FlagBlue, FlagWhite, Trunk, Palm, PalmLight, Cactus, CactusLight, Thorn,
    WallYellow, WallPink, WallBlue, Roof, Door, Window, Tower, TowerRed, Lamp, Hull, HullStripe, Sail,
    Sea, SeaLight, Shallow, ShallowLight, Foam, WetSand, Sand, SandLight, Path, PathDark, Land, LandDark, Shadow,
    ShadowLand, Cliff, Liana, LianaLight,
    PAINTS
};

constexpr int TABLE_W = 64, HAZE = 16;
static_assert( PAINTS < TABLE_W );

struct Spot3 { float x, y, z; };

struct Mesh {
    std::vector<fenix::triangle_face_t> faces;
    float reach = 0; // The point furthest from the middle.
    // For a figure that stays as it is: every corner once, and which three each face has.
    std::vector<fenix::vertex_3d_t> points;
    std::vector<uint32_t> corners;
    void share();

    // Seen from both sides when there is no inside.
    void triangle( Spot3 a, Spot3 b, Spot3 c, Paint paint, const Spot3* inside = nullptr );
    void quad( Spot3 a, Spot3 b, Spot3 c, Spot3 d, Paint paint, const Spot3* inside = nullptr );
    void ball( Spot3 middle, Spot3 size, Paint paint, int sides = 8, int rings = 5 );
    void box( Spot3 middle, Spot3 half, Paint paint );
    void tube( Spot3 from, float r0, Spot3 to, float r1, Paint paint, int sides = 6 );
};

// All figures. Metres; y is up and z goes away from the viewer.
struct Shapes {
    Mesh trunk, head, eyes, tail[5], leg, arm;
    Mesh crab, claw, mango, rock, cactus, log, net;
    Mesh palm, divi, tall_cactus, house[3], tower, boat, parasol, boulder, bush, mangrove, arch;
    void make();
};

} // namespace yuana3d
