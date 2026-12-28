// GRAVITOM - original procedural FENIX staircase and articulated robot
#include "render.h"

namespace gravitom {
namespace {
using Tri=fenix::triangle_face_t;
using Mesh=std::vector<Tri>;
fenix::vertex_3d_t fv(V p){return {p.x,p.y,p.z};}
void tri(Mesh& m,V a,V b,V c) {
    V n=unit(cross(b-a,c-a));
    if(length(n)<.5f)return;
    m.push_back({{fv(a),{0,0}},{fv(b),{0,0}},{fv(c),{0,0}},fv(n)});
}
void quad(Mesh& m,V a,V b,V c,V d){tri(m,a,b,c);tri(m,a,c,d);}
void box(Mesh& m,V a,V b){
    V p{a.x,a.y,a.z},q{b.x,a.y,a.z},r{b.x,b.y,a.z},s{a.x,b.y,a.z};
    V P{a.x,a.y,b.z},Q{b.x,a.y,b.z},R{b.x,b.y,b.z},S{a.x,b.y,b.z};
    quad(m,p,s,r,q);quad(m,P,Q,R,S);quad(m,p,P,S,s);quad(m,q,r,R,Q);
    quad(m,s,S,R,r);quad(m,p,q,Q,P);
}
void sphere(Mesh& m,V center,float r,float sy=1){
    constexpr int N=10,M=6;
    auto vertex=[&](int i,int j){
        float a=float(i)*3.14159265f/M,b=float(j)*6.2831853f/N;
        return center+V{r*std::sin(a)*std::cos(b),r*sy*std::cos(a),r*std::sin(a)*std::sin(b)};
    };
    for(int i=0;i<M;++i)for(int j=0;j<N;++j)
        quad(m,vertex(i,j),vertex(i+1,j),vertex(i+1,j+1),vertex(i,j+1));
}
void shaft(Mesh& m,V a,V b,float r,float end_r) {
    V axis=unit(b-a),u=unit(cross(axis,std::abs(axis.y)>.9f?V{1,0,0}:V{0,1,0})),v=cross(axis,u);
    constexpr int N=8;
    for(int i=0;i<N;++i){
        float t=i*6.2831853f/N,s=(i+1)*6.2831853f/N;
        V x=u*std::cos(t)+v*std::sin(t),y=u*std::cos(s)+v*std::sin(s);
        quad(m,a+x*r,a+y*r,b+y*end_r,b+x*end_r);
        tri(m,a,a+y*r,a+x*r);
        if(end_r>0)tri(m,b,b+x*end_r,b+y*end_r);
    }
}
}

bool Renderer::draw(uint16_t* pixels,int w,int h,int stride,const Robot& robot,const View& view,float yaw,float pitch,bool arrow,bool dark,const Particles* particles) {
    if(!pixels||w<=0||h<=0||stride<w)return false;
    for(auto& m:mesh_)m.clear();
    // Exactly one straight flight. Individual slab faces catch FENIX lighting.
    box(mesh_[0],{-HALF_WIDTH,0,-2},{HALF_WIDTH,TOP,0});
    for(int i=0;i<STEPS;++i) {
        float z=i*RUN, y=TOP-(i+1)*RISE;
        if(y>0)box(mesh_[0],{-HALF_WIDTH,0,z},{HALF_WIDTH,y,z+RUN});
        box(mesh_[1],{-HALF_WIDTH,y,z},{HALF_WIDTH,y+.017f,z+.035f});
    }
    // Ground plane and flat projected robot contact shadows; not a second renderer.
    box(mesh_[2],{-45,-.12f,-45},{45,-.035f,45});
    for(const auto& n:robot.nodes) {
        V p=n.p; float floor=Robot::floor_at(p.x,p.z);
        if(p.y-floor<1.6f) {
            float r=n.radius*(1.1f+.18f*(p.y-floor));
            V a{p.x-r,floor+.022f,p.z-r},b{p.x+r,floor+.022f,p.z+r};
            quad(mesh_[1],a,{a.x,a.y,b.z},b,{b.x,b.y,a.z});
        }
    }
    for(const auto& l:robot.links) if(l.visible) {
        V a=robot.nodes[l.a].p,b=robot.nodes[l.b].p;
        shaft(mesh_[3],mix(a,b,.12f),mix(a,b,.88f),l.radius,l.radius*.83f);
    }
    for(int i=0;i<Count;++i) {
        const auto& n=robot.nodes[i];
        int material=(i==Head||i==Chest||i==Pelvis||i==LFoot||i==RFoot)?3:4;
        // Crash-test joints light up when their cartoon damage threshold is crossed.
        if(n.damage>=BREAK_DAMAGE)material=6;
        sphere(mesh_[material],n.p,n.radius,i==Head?1.06f:1.f);
    }
    // Eye sockets track head/torso orientation; bold blue aiming arrow.
    V head=robot.nodes[Head].p;
    V forward=unit(cross(robot.nodes[RShoulder].p-robot.nodes[LShoulder].p,robot.nodes[Head].p-robot.nodes[Chest].p));
    V right=unit(robot.nodes[RShoulder].p-robot.nodes[LShoulder].p);
    for(float side:{-.085f,.085f})sphere(mesh_[4],head+forward*.193f+right*side+V{0,.032f,0},.046f);
    if(arrow){
        V d=Robot::direction(yaw,pitch),tip=robot.nodes[Chest].p-d*.32f,tail=tip-d*1.52f;
        shaft(mesh_[5],tail,tip-d*.46f,.11f,.11f);
        shaft(mesh_[5],tip-d*.46f,tip,.30f,0);
    }
    if(particles)for(const auto& particle:*particles){
        if(particle.life<=0)continue;
        float r=.035f+.045f*std::min(1.f,particle.life/.35f);
        box(mesh_[7],particle.p-V{r,r,r},particle.p+V{r,r,r});
    }
    // Interpolate complete eye and look-at vectors, rather than snapping Euler angles.
    V eye=view.eye,at=view.at;
    V z=unit(at-eye),x=unit(cross({0,1,0},z)),y=cross(z,x);
    auto transform=[&](fenix::vertex_3d_t p,bool normal){
        V v{p.x,p.y,p.z}; if(!normal)v=v-eye;
        return fenix::vertex_3d_t{dot(v,x),dot(v,y),dot(v,z)};
    };
    for(auto& m:mesh_)for(auto& t:m){
        t.v0.pos=transform(t.v0.pos,false);t.v1.pos=transform(t.v1.pos,false);t.v2.pos=transform(t.v2.pos,false);
        t.normal=transform(t.normal,true);
    }
    std::fill_n(pixels,size_t(stride)*h,dark?0x00c5:0xdedc);
    depth_.resize(size_t(w)*h);
    uint16_t colors[]={uint16_t(dark?0x8c73:0xbdf7),uint16_t(dark?0x3188:0x9cf3),
        uint16_t(dark?0x08e7:0xc618),0xfd24,0x2965,0x259f,0xf9a4,0xff45};
    fenix::camera_t cam{};cam.pos={0,0,0};cam.focal_length=view.focal;
    fenix::config_t cfg{};cfg.backface_culling=false;cfg.ambient=.70f;
    cfg.light=transform({-.8f,1,-.6f},true);
    for(unsigned i=0;i<mesh_.size();++i){
        auto& m=mesh_[i];if(m.empty())continue;
        cfg.clear_depth=i==0;
        const fenix::texture_t tex{&colors[i],1,1,1};
        if(!fenix::fenix3d_render_model(cfg,{pixels,size_t(stride)*h,w,h,stride},
            {uint32_t(m.size()),m.data(),{}},&tex,cam,depth_.data(),depth_.size()))return false;
    }
    return true;
}
}
