#pragma once
#include "camera.h"
#include "showtime.h"
#include "graphics/fenix/fenix3d.h"
#include <vector>

namespace gravitom {
// All three rings and the light pulse repeat together after 36 seconds.
constexpr float ARENA_CYCLE_SECONDS=36.f;
constexpr float ARENA_CENTER_Z=2.3f, ARENA_RADIUS=9.58f;
constexpr float TAU=6.28318530718f;
struct ArenaLights {
    float outer_angle, middle_angle, inner_angle, pulse;
};
inline ArenaLights arena_lights(float phase){
    const float outer=phase*TAU/6.f;
    return {outer,-phase*TAU/9.f,-outer*.5f,.5f+.5f*std::sin(phase*TAU/3.f)};
}
inline float advance_arena_phase(float phase,float dt){
    return std::fmod(phase+dt,ARENA_CYCLE_SECONDS);
}
struct Particle { V p,velocity; float life=0; };
using Particles=std::array<Particle,24>;
class Renderer {
public:
    bool draw(uint16_t* pixels,int w,int h,int stride,const Robot& robot,const View& view,float yaw,float pitch,bool arrow,bool dark,const Particles* particles=nullptr,float phase=0,const Showtime* fx=nullptr);
private:
    std::vector<float> depth_;
    std::array<std::vector<fenix::triangle_face_t>,30> mesh_;
};
}
