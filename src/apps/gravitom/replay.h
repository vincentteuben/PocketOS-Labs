#pragma once
#include "physics.h"
#include <cstdint>
#include <cstring>

namespace gravitom {
// V2 score-only files remain readable. V3 stores deterministic launch inputs,
// not video, frame timing or a second copy of the physics engine.
struct ReplaySave {
    char tag[4]={'G','R','V','3'};
    uint32_t best=0,score=0;
    float yaw=0,pitch=.12f;
    uint32_t force=100,target=TargetTorso;
    bool playable() const {
        return score>0&&score<=best&&best<=10000000&&
            std::abs(yaw)<=.78f&&pitch>=-.50f&&pitch<=.85f&&
            force>=10&&force<=100&&target<TargetCount;
    }
};
static_assert(sizeof(ReplaySave)==28,"GRV3 save layout");
inline ReplaySave decode_replay(const void* data,size_t n){
    ReplaySave save;
    if(n==8&&!std::memcmp(data,"GRV2",4)){
        std::memcpy(&save.best,static_cast<const char*>(data)+4,4);
    }else if(n==sizeof(save)&&!std::memcmp(data,"GRV3",4)){
        std::memcpy(&save,data,n);
        if(!save.playable())save.score=0;
    }
    if(save.best>10000000)return {};
    return save;
}
}
