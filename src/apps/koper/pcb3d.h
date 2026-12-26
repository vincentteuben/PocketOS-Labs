#pragma once

#include "board.h"
#include "widgets.h"
#include "graphics/fenix/fenix3d.h"

namespace pocketos::koper {

class Pcb3D {
public:
    bool open( const Board& board );
    void rotate( float dx, float dy );
    void zoom( float factor );
    void reset();
    void draw( PocketOSAppContext& c );
    bool event( PocketOSAppContext& c, const PocketOSEvent& e );
    size_t triangles() const { return faces_.size(); }
    bool simplified() const { return simplified_; }
    bool render( int w, int h, uint16_t background, uint16_t* pixels );
private:
    std::vector<fenix::triangle_face_t> faces_;
    std::vector<float> depth_;
    std::vector<uint16_t> image_;
    Point center_{};
    float scale_ = 1, yaw_ = -.37f, pitch_ = .72f, distance_ = 3.8f;
    bool simplified_ = false, front_ = true, components_ = true, copper_ = true;
    size_t board_faces_ = 0, copper_faces_ = 0;
    int parts_ = 0, tracks_ = 0, vias_ = 0;
    int cached_w_ = 0, cached_h_ = 0;
    uint16_t cached_ground_ = 0;
    bool dirty_ = true;
    void tri( fenix::vertex_3d_t a, fenix::vertex_3d_t b, fenix::vertex_3d_t d, unsigned material );
    void quad( fenix::vertex_3d_t a, fenix::vertex_3d_t b, fenix::vertex_3d_t d, fenix::vertex_3d_t e, unsigned material );
    void box( Point at, float w, float h, float z0, float z1, float angle, unsigned material );
    void track( Point a, Point b, float width, float z, unsigned material );
    void cylinder( Point at, float radius, float z0, float z1, unsigned material );
};
}
