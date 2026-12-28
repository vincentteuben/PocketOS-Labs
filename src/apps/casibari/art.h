//
//  PocketOS Labs - CASIBARI art
//  Every picture is calculated once from formulas; there are no image files.
//

#pragma once

// Includes
#include "rules.h"
#include <cstdint>
#include <vector>

namespace casibari {

constexpr int TILE = 52;

struct Sprite {
    int size = 0;
    std::vector<uint16_t> color;
    std::vector<uint8_t> alpha;
};

struct Canvas {
    uint16_t* pixels;
    int w, h, top;      // rows above top belong to the status bar

    void draw( const Sprite& s, int x, int y, int fade = 255 ) const;
    // Only the columns and rows of the sprite inside this part.
    void draw_part( const Sprite& s, int x, int y, int x0, int y0, int x1, int y1 ) const;
    void dot( int x, int y, int radius, uint16_t color, int alpha ) const;
};

struct Art {
    static constexpr int GROUND = TILE * 4;

    Sprite bush[2][16];         // a bit per open side: up 1, right 2, down 4, left 8
    Sprite rock[8], gold[4], brick[2], steel[2], exit[2], gate[4];
    Sprite compass[4], boots, key, door;    // compass: Up Right Down Left
    Sprite player[4][4];        // Up Right Down Left, then the mouth
    Sprite crab[2], glow[4], barrel[2], dynamite, bomb[2], shadow;
    Sprite blast[6];
    Sprite hero, big_rock, big_gold;
    std::vector<uint16_t> ground;

    void make();
    bool ready() const { return !ground.empty(); }
};

} // namespace casibari
