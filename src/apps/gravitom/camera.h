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
constexpr float TAU=6.28318530718f;
constexpr float ARENA_CENTER_Z=2.3f, ARENA_RADIUS=9.58f;
// Orbit the entire arena around its centre. Dragging right moves scene right,
// dragging down exposes more of the top. Never lose the complete arena rim.
struct OverviewOrbit {
    float yaw=0,tilt=0;
    void drag(float dx,float dy){
        yaw=std::remainder(yaw+dx*.008f,TAU);
        tilt=std::clamp(tilt+dy*.004f,-.15f,.27f);
    }
    View view() const {
        View v=overview_view();
        if(yaw==0&&tilt==0)return v;
        V d=v.eye-v.at;
        float radius=length(d),a=std::atan2(d.x,d.z)+yaw,e=std::asin(d.y/radius)+tilt;
        v.eye=v.at+V{radius*std::cos(e)*std::sin(a),radius*std::sin(e),radius*std::cos(e)*std::cos(a)};
        V z=unit(v.at-v.eye),x=unit(cross({0,1,0},z)),y=cross(z,x);
        auto fit=[&](V p){
            V q=p-v.eye;float depth=dot(q,z);
            v.focal=std::min(v.focal,72.f*depth*.493f/std::max(.01f,std::abs(dot(q,y))));
            v.focal=std::min(v.focal,72.f*depth*.795f/std::max(.01f,std::abs(dot(q,x))));
        };
        for(int i=0;i<48;++i)for(float h:{-.54f,.69f}){
            float a=i*TAU/48;
            fit({ARENA_RADIUS*std::cos(a),h,ARENA_CENTER_Z+ARENA_RADIUS*std::sin(a)});
        }
        for(float x:{-HALF_WIDTH,HALF_WIDTH})for(float z:{-2.f,STEPS*RUN})fit({x,TOP,z});
        for(float x:{-.7f,.7f})for(float z:{-1.f,0.f})fit({x,TOP+2.35f,z});
        return v;
    }
};
inline View aim_view(){return {{-.62f,TOP+4,-5.1f},{0,TOP+.9f,.9f},104};}
// Straight rear close-up keeps all nine target markers separated on touch.
inline View target_view(){return {{-.15f,TOP+1.5f,-4.8f},{0,TOP+1.05f,-.55f},96};}
// A second dolly moves to the chosen impact point. Even the foot arrow
// remains fully visible, without changing the existing yaw/pitch axes.
inline View angle_view(V target){return {target+V{-.75f,1.9f,-5.7f},target+V{0,0,.35f},90};}
inline V screen_point(View v,V p,int width,int height){
    V z=unit(v.at-v.eye),x=unit(cross({0,1,0},z)),y=cross(z,x),q=p-v.eye;
    float d=std::max(.05f,dot(q,z)),f=height*v.focal/72.f;
    return {width*.5f+f*dot(q,x)/d,height*.5f-f*dot(q,y)/d,d};
}
inline Target pick_target(const Robot& pose,View v,int width,int height,float x,float y,Target fallback){
    float best=std::pow(height*.083f,2);Target target=fallback;
    for(int i=0;i<TargetCount;++i){
        V p=screen_point(v,pose.target_point(Target(i)),width,height);
        float dist=(p.x-x)*(p.x-x)+(p.y-y)*(p.y-y);
        if(dist<best){best=dist;target=Target(i);}
    }
    return target;
}

// Crane around the dummy rather than translating straight through the shot.
// Both endpoints are the approved ARENA V2 camera compositions.
inline View aim_flight(float t,View overview=overview_view(),View destination=aim_view()){
    View v=view_between(overview,destination,t);
    if(length(overview.eye-overview_view().eye)>.001f){
        // Spherical flight from any orbit angle; never cut through the stairs.
        V a=overview.eye-overview.at,b=destination.eye-destination.at;
        float u=ease(t),ra=length(a),rb=length(b),r=ra+(rb-ra)*u;
        float yaw=std::atan2(a.x,a.z),dy=std::remainder(std::atan2(b.x,b.z)-yaw,TAU);
        float ea=std::asin(a.y/ra),eb=std::asin(b.y/rb),e=ea+(eb-ea)*u;
        yaw+=dy*u;
        v.eye=v.at+V{r*std::cos(e)*std::sin(yaw),r*std::sin(e),r*std::cos(e)*std::cos(yaw)};
        v.eye.y+=1.35f*std::sin(u*TAU*.5f);
        v.focal-=9.f*std::sin(u*TAU*.5f);
        return v;
    }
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

inline View return_view(View from,float progress,View overview=overview_view()){
    View v=view_between(from,overview,progress);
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
