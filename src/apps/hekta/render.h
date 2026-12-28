//
//  HEKTA - CPU-only RGB565 viewport
//
#pragma once

// Includes
#include "model.h"
#include "graphics/fenix/fenix3d.h"
#include <array>
#include <vector>

namespace hekta {

using Mesh = std::array<fenix::triangle_face_t, 12>;
Mesh mesh( const Document& d );

class Renderer {
public:
    bool texture( int n );
    int texture_size() const { return size_; }
    const std::vector<uint16_t>& texels() const { return texels_; }
    int regenerations() const { return regenerations_; }
    bool sketch( uint16_t* pixels, int width, int height, const Document& d, float scale, bool dark, int stride = 0 );
    bool solid( uint16_t* pixels, int width, int height, const Document& d,
        float pitch, float yaw, float zoom, int selected, bool preview, bool dark, int stride = 0 );
    int pick( float x, float y ) const;

private:
    std::vector<uint16_t> texels_;
    std::vector<float> depth_;
    std::array<std::array<fenix::prepared_face_t,2>,FaceCount> faces_{};
    std::array<fenix::prepared_model_t,FaceCount> prepared_{};
    int size_ = 0, regenerations_ = 0;
};

} // namespace hekta
