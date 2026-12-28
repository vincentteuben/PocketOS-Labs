#pragma once
#include "camera.h"
#include "graphics/fenix/fenix3d.h"
#include <vector>

namespace gravitom {
struct Particle { V p,velocity; float life=0; };
using Particles=std::array<Particle,24>;
class Renderer {
public:
    bool draw(uint16_t* pixels,int w,int h,int stride,const Robot& robot,const View& view,float yaw,float pitch,bool arrow,bool dark,const Particles* particles=nullptr);
private:
    std::vector<float> depth_;
    std::array<std::vector<fenix::triangle_face_t>,8> mesh_;
};
}
