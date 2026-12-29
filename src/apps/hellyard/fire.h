//
//  PocketOS Labs - HELLYARD - light, fire, smoke and sparks
//
//  Drawn over the finished picture, with its depth: the light of an explosion falls
//  on what is near, and smoke hides what is behind it. Everything here is only to
//  look at (rule P3).
//

#pragma once

// Includes
#include "arena.h"
#include "painter.h"

namespace hellyard {

struct Glow { V3 at, light; float reach; int left, lasts; };

class Flames {
public:
    void start();
    void over( const Arena& arena ) { arena_ = &arena; } // Sparks bounce on its floor.
    void step(); // 60 times per second.

    void blast( V3 at, float size, V3 away );
    void flash( V3 at, V3 way, int weapon, bool own );
    void trail( V3 from, V3 to, int weapon );
    void impact( V3 at, V3 back, int weapon );
    void burn( V3 at, V3 speed, float size ); // Behind a rocket, or on a chimney.
    void flare( V3 at ); // The gas flame on a chimney.
    void fuse( V3 at );
    void puff( V3 at, float size, float grey );
    void ring( V3 at, V3 light, float size );
    void hit( V3 at, V3 light );
    void light( V3 at, V3 light, float reach, int lasts );

    void draw( uint16_t* pixels, const float* depth, int w, int h, const Painter& painter );
    size_t parts() const { return parts_.size(); }

private:
    enum class Kind : uint8_t { Flame, Smoke, Spark, Shine, Ring };
    struct Part {
        Kind kind;
        uint8_t shape;
        V3 at, speed, colour;
        float age, lasts, small, big, turn, spin, drag, lift, much;
    };
    void add( const Part& part );
    void lights( uint16_t* pixels, const float* depth, int w, int h, const Painter& painter );
    void sprite( const Part& part, float x, float y, float far, float reach );
    void streak( const Part& part, const Painter& painter );
    float dice() { return float( scramble( ++dice_ ) >> 8 ) / 16777216; }
    V3 any() { return unit( V3{ dice() - .5f, dice() - .5f, dice() - .5f } ); }

    const Arena* arena_ = nullptr;
    std::vector<Part> parts_;
    std::vector<Glow> glows_;
    std::vector<std::pair<float, int>> order_;
    struct Cell { float r, g, b, through; };
    std::vector<Cell> cells_;
    std::vector<float> far_;
    std::vector<uint8_t> used_; // Which tiles of the picture have something.
    int w_ = 0, h_ = 0;
    uint32_t dice_ = 1;
};

} // namespace hellyard
