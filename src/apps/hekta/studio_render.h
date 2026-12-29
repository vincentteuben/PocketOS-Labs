// HEKTA Studio - CPU RGB565 renderer; no browser geometry.
#pragma once
#include "cad.h"
#include "render.h"
#include <array>

namespace hekta::studio {
struct Batch {
    std::vector<cad::Tri> source,transformed;
    std::vector<fenix::prepared_face_t> faces;
    fenix::prepared_model_t prepared{};
    int body=-1,material=0;
};
class View {
public:
    bool rebuild(const cad::Doc& doc);
    bool draw(uint16_t* pixels,int w,int h,int stride,bool dark,float yaw,float pitch,float zoom,
              const std::array<uint16_t,cad::MaterialCount>& colors);
    int pick(float x,float y) const;
    size_t triangles() const {return triangles_;}
    int texture_size() const {return texture_.texture_size();}
private:
    std::vector<Batch> batches_;
    std::vector<float> depth_;
    hekta::Renderer texture_;
    size_t triangles_=0;
    cad::V center_{};
    float scale_=1;
};
}
