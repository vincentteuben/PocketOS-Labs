//
//  PocketOS Labs - KNALHARD - triangles for FENIX
//
//  FENIX fills the triangles; this part turns and projects them first. The shade
//  of a round thing goes from corner to corner because its colours lie from dark
//  to shining under each other on the sheet: FENIX slides over them.
//

#pragma once

// Includes
#include "graphics/fenix/fenix3d.h"
#include "shapes.h"

namespace knalhard {

class Painter {
public:
    // The eye looks along its `ahead`; `zoom` is the height of the picture for a thing as far as it is high.
    void begin( uint16_t* pixels, float* depth, int w, int h, const Frame& eye, float zoom, const Canvas& canvas );
    void sky();
    void arena();
    struct Shade { Canvas::Light light{ 1, { .5f, .5f, .5f } }; float more = 0; }; // More makes it glow.
    void put( const Mesh& mesh, const Frame& at, const Shade& shade, float size = 1 );
    void flush();

    bool sees( V3 middle, float reach ) const;
    // Where a point is in the picture. False when it is behind the eye.
    bool find( V3 at, float& x, float& y, float& far ) const;
    float scale() const { return focal_; } // Pixels of a metre at one metre.
    const Frame& eye() const { return eye_; }
    size_t triangles() const { return drawn_; }

private:
    struct Point { V3 at; float u, v; };
    void polygon( const Point* points, int count, uint32_t light );

    fenix::surface_t surface_{};
    fenix::config_t config_;
    float* depth_ = nullptr;
    const Canvas* canvas_ = nullptr;
    Frame eye_;
    float focal_ = 1, half_w_ = 0, half_h_ = 0;
    std::vector<fenix::prepared_face_t> waiting_;
    size_t count_ = 0, drawn_ = 0;
    struct Seen { V3 at; float x, y, v; };
    std::vector<Seen> seen_;
    std::vector<std::pair<float, int>> order_;
    bool deep_ = true;
};

} // namespace knalhard
