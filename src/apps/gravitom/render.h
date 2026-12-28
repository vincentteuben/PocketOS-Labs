#pragma once
#include "camera.h"
#include "graphics/fenix/fenix3d.h"
#include <vector>

namespace gravitom {
class Renderer {
public:
    bool draw(uint16_t* pixels,int w,int h,int stride,const Robot& robot,const View& view,float yaw,float pitch,bool arrow,bool dark);
private:
    std::vector<float> depth_;
    std::array<std::vector<fenix::triangle_face_t>,6> mesh_;
};
}
