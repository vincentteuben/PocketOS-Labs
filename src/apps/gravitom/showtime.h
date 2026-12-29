// GRAVITOM - presentation-only choreography. Never writes physics state.
#pragma once
#include "physics.h"

namespace gravitom {
struct Shockwave {
    V at{};
    float life=0, strength=0;
    bool fracture=false;
};

struct Showtime {
    std::array<Shockwave,6> waves{};
    std::array<float,STEPS> treads{};
    unsigned cursor=0;
    float time=0,power=1,charge=0,impact_flash=0,finale=0;
    bool idle=false,aim=false,record=false;
    Target target=TargetTorso;

    void hit(V point,float energy,bool fracture,bool stair){
        const float strength=std::clamp(energy,.15f,1.f);
        waves[cursor++%waves.size()]={point,.64f,strength,fracture};
        if(stair){
            int index=std::clamp(int(point.z/RUN),0,STEPS-1);
            treads[index]=std::max(treads[index],.42f+.58f*strength);
        }
    }
    void advance(float dt){
        for(auto& wave:waves)wave.life=std::max(0.f,wave.life-dt);
        for(auto& tread:treads)tread=std::max(0.f,tread-dt*1.35f);
    }
};

// The standing robot breathes and leans against the incoming impulse. Feet
// remain planted. Only the copy submitted to FENIX is posed; its original
// masses, links, velocities and damage remain untouched by the choreography.
inline Robot display_pose(const Robot& source,const Showtime& fx){
    Robot pose=source;
    if(!fx.idle)return pose;
    const float sway=.045f*std::sin(fx.time*2.7f);
    const float breath=.025f*std::sin(fx.time*4.4f);
    const float recoil=.14f*fx.charge;
    const float brace=.032f*(fx.aim?fx.power:0);
    for(auto& node:pose.nodes){
        float weight=std::clamp((node.p.y-TOP-.23f)/1.73f,0.f,1.f);
        node.p.x+=sway*weight;
        node.p.y+=(breath-brace-recoil*.25f)*weight;
        node.p.z-=recoil*weight;
    }
    return pose;
}
}
