#pragma once

#include "board.h"
#include "widgets.h"
#include "graphics/fenix/fenix3d.h"
#include <array>

namespace pocketos::koper {

class Pcb3D {
public:
    bool open( const Board& board );
    void rotate( float dx, float dy );
    void zoom( float factor );
    void reset();
    void draw( PocketOSAppContext& c );
    bool event( PocketOSAppContext& c, const PocketOSEvent& e );
    int detailed_models() const { return detailed_; }
    size_t triangles() const { return faces_.size(); }
    bool simplified() const { return simplified_; }
    bool render( int w, int h, uint16_t background, uint16_t* pixels );
private:
    std::vector<fenix::triangle_face_t> faces_;
    std::vector<std::array<fenix::vertex_3d_t,3>> normals_;
    std::vector<float> depth_;
    std::vector<uint8_t> shadow_, blur_;
    std::vector<uint16_t> image_;
    Point center_{};
    float scale_ = 1, yaw_ = -.23f, pitch_ = .62f, distance_ = 3.4f, focal_ = 66.f;
    Point camera_offset_{};
    float width_mm_ = 0, height_mm_ = 0, ground_z_ = .1f;
    int fit_w_ = 0, fit_h_ = 0;
    bool fit_pending_ = true;
    std::string title_;
    bool simplified_ = false, front_ = true, components_ = true, copper_ = true, silk_ = true, mask_ = true;
    size_t board_faces_ = 0, copper_faces_ = 0, silk_faces_ = 0;
    int detailed_ = 0, parts_ = 0, tracks_ = 0, vias_ = 0;
    int cached_w_ = 0, cached_h_ = 0;
    uint16_t cached_ground_ = 0;
    bool dirty_ = true;
    struct Ring { float t, r; unsigned mat; bool stripe = false; };
    void smooth_tri( fenix::vertex_3d_t a, fenix::vertex_3d_t b, fenix::vertex_3d_t d, unsigned material,
        fenix::vertex_3d_t na, fenix::vertex_3d_t nb, fenix::vertex_3d_t nd );
    void profile( fenix::vertex_3d_t a, fenix::vertex_3d_t b, const std::vector<Ring>& rings, int stripe = -1, float stripe_angle = 0 );
    void marking( const std::string& value, Point at, float width, float height, float angle, float z, unsigned material, bool mirror = false );
    void ribbon( const std::vector<fenix::vertex_3d_t>& path, Point across, float width, float thickness, unsigned material );
    void bevel( Point at, float w, float h, float angle, float surface, float sign, bool rows_x, bool notch_positive );
    void tri( fenix::vertex_3d_t a, fenix::vertex_3d_t b, fenix::vertex_3d_t d, unsigned material );
    void quad( fenix::vertex_3d_t a, fenix::vertex_3d_t b, fenix::vertex_3d_t d, fenix::vertex_3d_t e, unsigned material );
    void box( Point at, float w, float h, float z0, float z1, float angle, unsigned material );
    void track( Point a, Point b, float width, float z, unsigned material );
    void rod( fenix::vertex_3d_t a, fenix::vertex_3d_t b, float r0, float r1, unsigned material );
    void package( const Part& part, const std::vector<const Pad*>& pads, float surface );
    void cylinder( Point at, float radius, float z0, float z1, unsigned material );
};
}
