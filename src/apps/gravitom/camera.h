#pragma once
#include "physics.h"

namespace gravitom {
struct View {
    V eye, at;
    float focal;
};

inline V mix(V a,V b,float t){return a*(1-t)+b*t;}
inline float ease(float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
inline View view_between(View a,View b,float t){
    t=ease(t);
    return {mix(a.eye,b.eye,t),mix(a.at,b.at,t),a.focal*(1-t)+b.focal*t};
}
// Frame the whole flight, standing dummy and landing with head/foot room.
inline View overview_view(){return {{20,13.8f,17.1f},{0,-.55f,2.3f},149};}
inline View aim_view(){return {{-.62f,TOP+4,-5.1f},{0,TOP+.9f,.9f},104};}

// Crane around the dummy rather than translating straight through the shot.
// Both endpoints are the approved ARENA V2 camera compositions.
inline View aim_flight(float t){
    View v=view_between(overview_view(),aim_view(),t);
    const float arc=std::sin(ease(t)*3.14159265f);
    v.eye.x+=2.8f*arc;v.eye.y+=1.35f*arc;
    v.focal-=9.f*arc;
    return v;
}

inline View result_view(const Robot& robot){
    V lo=robot.nodes[0].p,hi=lo;
    for(const auto& n:robot.nodes){
        lo={std::min(lo.x,n.p.x-n.radius),std::min(lo.y,n.p.y-n.radius),std::min(lo.z,n.p.z-n.radius)};
        hi={std::max(hi.x,n.p.x+n.radius),std::max(hi.y,n.p.y+n.radius),std::max(hi.z,n.p.z+n.radius)};
    }
    V center=(lo+hi)*.5f;
    // Look uphill from the open side, not through the staircase. Fit the
    // whole robot even if it ended up beside or halfway down the steps.
    V offset=unit({center.x<-.25f?-3.f:3.f,2.5f,3.2f});
    return {center+offset*std::max(4.5f,length(hi-lo)*2.1f),center,112};
}

inline View tracking_view(const Robot& robot,float progress=0){
    V center=robot.nodes[Pelvis].p*.55f+robot.nodes[Chest].p*.45f;
    V at=mix(overview_view().at,center,.68f);
    // Wide dolly that follows the fall, keeping multiple steps in frame.
    const float angle=.52f*ease(progress);
    const float c=std::cos(angle),s=std::sin(angle);
    return {at+V{10.2f*c+5.1f*s,5.3f-.9f*ease(progress),10.2f*s-5.1f*c},at,122+8*ease(progress)};
}

inline View cinema_result_view(const Robot& robot,float progress,float after=0){
    View v=result_view(robot);
    V offset=v.eye-v.at;
    float t=ease(progress),angle=(offset.x<0?-1.f:1.f)*((.30f+.14f*std::sin(after*.55f))*t);
    float c=std::cos(angle),s=std::sin(angle);
    V orbit{offset.x*c+offset.z*s,offset.y,offset.z*c-offset.x*s};
    v.eye=v.at+orbit*(1-.09f*t);
    v.focal=112+9*t;
    return v;
}

inline View return_view(View from,float progress){
    View v=view_between(from,overview_view(),progress);
    // A small crane-like arc clears the stairs on the flight back to the full overview.
    float lift=1.6f*std::sin(ease(progress)*3.14159265f);
    v.eye.y+=lift;
    v.eye.x+=(from.eye.x<0?-1.f:1.f)*lift*1.25f;
    v.at.y+=lift;
    return v;
}

inline void drag_arrow(float& yaw,float& pitch,float dx,float dy){
    // The player grabs the arrow's tail, opposite to the launch vector.
    // Move the visible tail with the finger in both screen axes.
    yaw=std::clamp(yaw-dx*.007f,-.78f,.78f);
    pitch=std::clamp(pitch+dy*.007f,-.50f,.85f);
}
}
