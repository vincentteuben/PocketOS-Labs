// HEKTA Studio - bounded, parametric sketch / solid document.
#pragma once

// Includes
#include "graphics/fenix/fenix3d.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

namespace hekta::cad {

constexpr int MAX_SKETCHES=128, MAX_BODIES=96, MAX_POINTS=32;
constexpr size_t MAX_FILE=262144;
constexpr float LIMIT=10000.f, PI=3.14159265358979323846f;
enum Kind { Point, Line, Guide, Triangle, Square, Rectangle, Circle, Loop, KindCount };
enum Finish { Sharp, Bevel, Round };
enum Material { Surface, Text, Muted, Accent, Bright, Background, Gold, Red, Green, Crown, MaterialCount };
inline constexpr const char* KIND_NAMES[]={"Point","Line","Guide","Triangle","Square","Rectangle","Circle","Loop"};
inline constexpr const char* MATERIAL_NAMES[]={"Surface","Text","Muted","Accent","Bright","Background","Gold","Red","Green","Crown SVG"};

struct P {
    float x=0,y=0;
    P operator+(P b) const { return {x+b.x,y+b.y}; }
    P operator-(P b) const { return {x-b.x,y-b.y}; }
    P operator*(float s) const { return {x*s,y*s}; }
};
using V=fenix::vertex_3d_t;
using Tri=fenix::triangle_face_t;
inline float cross(P a,P b) { return a.x*b.y-a.y*b.x; }
inline float len(P a) { return std::hypot(a.x,a.y); }
inline P unit(P a) { return a*(1.f/std::max(.0001f,len(a))); }
inline bool bounded(float v,float max=LIMIT) { return std::isfinite(v)&&std::abs(v)<=max; }
inline bool positive(float v) { return bounded(v)&&v>=.1f; }
inline V sub(V a,V b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline V cross3(V a,V b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
inline float len3(V a) { return std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z); }

struct Sketch { Kind kind=Point; std::vector<P> points; float thickness=5; };
struct Body {
    int sketch=0;
    float depth=20, radius=0;
    Finish finish=Sharp;
    Material material=Muted;
    float x=0,y=0,z=10,rx=0,ry=0,rz=0;
};
struct Doc { std::vector<Sketch> sketches; std::vector<Body> bodies; };
struct Bounds { float x0=0,y0=0,x1=0,y1=0; P center() const {return {(x0+x1)/2,(y0+y1)/2};} };

inline Bounds bounds(const std::vector<P>& p) {
    if(p.empty()) return {};
    Bounds b{p[0].x,p[0].y,p[0].x,p[0].y};
    for(auto q:p){b.x0=std::min(b.x0,q.x);b.y0=std::min(b.y0,q.y);b.x1=std::max(b.x1,q.x);b.y1=std::max(b.y1,q.y);}
    return b;
}
inline std::vector<P> circle(P c,float r,int n=24) {
    std::vector<P> p;
    for(int i=0;i<n;++i){const float a=2*PI*i/n;p.push_back(c+P{std::cos(a),std::sin(a)}*r);}
    return p;
}
inline float area(const std::vector<P>& p) {
    float a=0;
    for(size_t i=0;i<p.size();++i) a+=cross(p[i],p[(i+1)%p.size()]);
    return a*.5f;
}
inline bool convex(const std::vector<P>& p) {
    if(p.size()<3||!std::isfinite(area(p))||area(p)<.005f) return false;
    for(size_t i=0;i<p.size();++i) {
        const P a=p[i],b=p[(i+1)%p.size()];
        if(len(b-a)<.05f) return false;
        // Every vertex must be on the inside of every edge; also rejects star polygons.
        for(size_t j=0;j<p.size();++j) if(cross(b-a,p[j]-a)<-0.002f*len(b-a)) return false;
        if(cross(b-a,p[(i+2)%p.size()]-b)<=.00001f) return false;
    }
    return true;
}
inline std::vector<P> profile(const Sketch& s) {
    auto p=s.points;
    if(s.kind==Guide||p.empty()) return {};
    if(s.kind==Point) return circle(p[0],s.thickness/2);
    if(s.kind==Line&&p.size()==2) {
        const auto v=unit(p[1]-p[0]);const P n{-v.y*s.thickness/2,v.x*s.thickness/2};
        p={p[0]-n,p[1]-n,p[1]+n,p[0]+n};
    }
    if(s.kind==Circle&&p.size()==2) return circle(p[0],len(p[1]-p[0]));
    if(area(p)<0) std::reverse(p.begin(),p.end());
    return p;
}
inline Sketch shape(Kind kind,P a,P b) {
    const float x=std::min(a.x,b.x),y=std::min(a.y,b.y),w=std::abs(b.x-a.x),h=std::abs(b.y-a.y);
    Sketch s; s.kind=kind;
    if(kind==Point)s.points={a};
    else if(kind==Line||kind==Guide||kind==Circle)s.points={a,b};
    else if(kind==Triangle)s.points={{x,y},{x+w,y},{x+w/2,y+h}};
    else {
        const float side=std::max(w,h), sx=kind==Square?side:w,sy=kind==Square?side:h;
        const float ox=kind==Square?(b.x<a.x?a.x-side:a.x):x,oy=kind==Square?(b.y<a.y?a.y-side:a.y):y;
        s.points={{ox,oy},{ox+sx,oy},{ox+sx,oy+sy},{ox,oy+sy}};
    }
    return s;
}
inline Bounds sketch_bounds(const Sketch& s) {
    return bounds(s.kind==Circle?profile(s):s.points);
}
inline bool valid(const Sketch& s) {
    if(s.kind<0||s.kind>=KindCount||!positive(s.thickness)||s.points.size()>MAX_POINTS) return false;
    for(auto p:s.points) if(!bounded(p.x)||!bounded(p.y))return false;
    if(s.kind==Point)return s.points.size()==1;
    if(s.kind==Circle||s.kind==Line||s.kind==Guide)return s.points.size()==2&&len(s.points[1]-s.points[0])>=.1f;
    if(s.kind==Triangle&&s.points.size()!=3)return false;
    if((s.kind==Square||s.kind==Rectangle)&&s.points.size()!=4)return false;
    if(s.kind==Square||s.kind==Rectangle) {
        auto shifted=sketch_bounds(s);
        const float w=shifted.x1-shifted.x0,h=shifted.y1-shifted.y0;
        if(s.kind==Square&&std::abs(w-h)>.01f)return false;
        for(auto p:s.points)if((p.x!=shifted.x0&&p.x!=shifted.x1)||(p.y!=shifted.y0&&p.y!=shifted.y1))return false;
    }
    return convex(profile(s));
}
inline bool valid(const Doc& d) {
    if(d.sketches.size()>MAX_SKETCHES||d.bodies.size()>MAX_BODIES)return false;
    for(const auto& s:d.sketches)if(!valid(s))return false;
    for(const auto& b:d.bodies) {
        if(b.sketch<0||size_t(b.sketch)>=d.sketches.size()||!positive(b.depth)||!bounded(b.radius)||b.radius<0||
           b.finish<Sharp||b.finish>Round||b.material<Surface||b.material>=MaterialCount||
           !bounded(b.x)||!bounded(b.y)||!bounded(b.z)||!bounded(b.rx,3600)||!bounded(b.ry,3600)||!bounded(b.rz,3600)||
           !convex(profile(d.sketches[b.sketch])))return false;
    }
    return true;
}
inline int add(Doc& d,Sketch s) {
    if(d.sketches.size()>=MAX_SKETCHES||!valid(s))return -1;
    d.sketches.push_back(std::move(s));return int(d.sketches.size())-1;
}
inline int extrude(Doc& d,int sketch,float depth=20) {
    if(sketch<0||size_t(sketch)>=d.sketches.size()||d.bodies.size()>=MAX_BODIES||!positive(depth)||
       !convex(profile(d.sketches[sketch])))return -1;
    Body b;b.sketch=sketch;b.depth=depth;b.z=depth/2;d.bodies.push_back(b);return int(d.bodies.size())-1;
}
inline bool edit_sketch(Sketch& s,int property,float value) {
    if(!bounded(value))return false;
    auto b=sketch_bounds(s);auto c=b.center();Sketch next=s;
    if(property==2||property==3){for(auto& p:next.points)if(property==2)p.x+=value-c.x;else p.y+=value-c.y;}
    else if(property==4){if(!positive(value))return false;next.thickness=value;}
    else if(property==0||property==1){
        if(!positive(value))return false;
        const float width=b.x1-b.x0,height=b.y1-b.y0,measure=property==0?width:height;
        if(measure<.05f)return false;
        const float ratio=value/measure;
        for(auto& p:next.points) {
            if(property==0||s.kind==Circle||s.kind==Square)p.x=c.x+(p.x-c.x)*ratio;
            if(property==1||s.kind==Circle||s.kind==Square)p.y=c.y+(p.y-c.y)*ratio;
        }
    } else return false;
    if(!valid(next))return false;
    s=std::move(next);return true;
}
inline std::vector<P> inset(const std::vector<P>& p,float d);
inline float safe_radius(const Sketch& s,const Body& b) {
    const auto p=profile(s);if(p.empty())return 0;
    P c{};for(auto q:p)c=c+q;c=c*(1.f/p.size());
    float r=b.depth*.499f;
    for(size_t i=0;i<p.size();++i){auto e=p[(i+1)%p.size()]-p[i];r=std::min(r,cross(e,c-p[i])/len(e)*.96f);}
    r=std::clamp(b.radius,0.f,std::max(0.f,r));
    // Acute profiles can lose an edge before the centroid limit. Keep the offset convex.
    if(r>0&&!convex(inset(p,r))){float lo=0,hi=r;for(int i=0;i<16;++i){float mid=(lo+hi)*.5f;if(convex(inset(p,mid)))lo=mid;else hi=mid;}r=lo*.98f;}
    return r;
}
inline std::vector<P> inset(const std::vector<P>& p,float d) {
    std::vector<P> out;
    for(size_t i=0;i<p.size();++i){
        P v=p[i],a=unit(v-p[(i+p.size()-1)%p.size()]),b=unit(p[(i+1)%p.size()]-v);
        P na{-a.y,a.x},nb{-b.y,b.x},n=na+nb;
        float denom=n.x*na.x+n.y*na.y;
        out.push_back(v+n*(d/std::max(.0001f,denom)));
    }
    return out;
}
inline std::vector<P> corners(const std::vector<P>& p,float r,bool round) {
    if(!round)return p;
    std::vector<P> out;
    for(size_t i=0;i<p.size();++i){
        P v=p[i],a=p[(i+p.size()-1)%p.size()]-v,b=p[(i+1)%p.size()]-v;
        float cut=std::min({r,len(a)*.35f,len(b)*.35f});
        P l=v+unit(a)*cut,h=v+unit(b)*cut;
        for(int j=0;j<=3;++j){float t=j/3.f,u=1-t;out.push_back(l*(u*u)+v*(2*u*t)+h*(t*t));}
    }
    return out;
}
inline V rotate(V p,float rx,float ry,float rz) {
    float a=rx*PI/180,b=ry*PI/180,c=rz*PI/180;
    V q{p.x,p.y*std::cos(a)-p.z*std::sin(a),p.y*std::sin(a)+p.z*std::cos(a)};
    V v{q.x*std::cos(b)+q.z*std::sin(b),q.y,-q.x*std::sin(b)+q.z*std::cos(b)};
    return {v.x*std::cos(c)-v.y*std::sin(c),v.x*std::sin(c)+v.y*std::cos(c),v.z};
}
struct Mesh { std::vector<Tri> base,shell; };
inline Mesh mesh(const Sketch& s,const Body& b) {
    Mesh m;
    auto p=profile(s);if(!convex(p))return m;auto box=bounds(p);const auto c=box.center();
    const float r=b.finish==Sharp?0:safe_radius(s,b),half=b.depth/2;
    std::vector<std::pair<float,float>> rings;
    if(r<.05f)rings={{-half,0},{half,0}};
    else if(b.finish==Bevel)rings={{-half,r},{-half+r,0},{half-r,0},{half,r}};
    else {
        constexpr int N=5;
        for(int i=0;i<=N;++i){float t=PI*.5f*i/N;rings.push_back({-half+r*(1-std::cos(t)),r*(1-std::sin(t))});}
        for(int i=N;i>=0;--i){float t=PI*.5f*i/N;rings.push_back({half-r*(1-std::cos(t)),r*(1-std::sin(t))});}
    }
    const bool rounded=b.finish==Round&&s.kind!=Circle&&s.kind!=Point&&r>=.05f;
    std::vector<std::vector<P>> polys;
    for(auto ring:rings) {
        // Radial regular profiles preserve their center; other convex profiles use offset edges.
        auto q=inset(p,ring.second);
        polys.push_back(corners(q,std::max(.001f,r-ring.second*.5f),rounded));
    }
    auto world=[&](P v,float z){V q=rotate({v.x-c.x,v.y-c.y,z},b.rx,b.ry,b.rz);return V{q.x+c.x+b.x,q.y+c.y+b.y,q.z+b.z};};
    auto uv=[&](P q){return fenix::vertex_2d_t{(q.x-box.x0)/std::max(.1f,box.x1-box.x0),(box.y1-q.y)/std::max(.1f,box.y1-box.y0)};};
    auto tri=[&](std::vector<Tri>& out,P a,float z,P t,float zt,P u,float zu){
        V x=world(a,z),y=world(t,zt),v=world(u,zu),n=cross3(sub(y,x),sub(v,x));float l=len3(n);
        if(l<.00001f)return;
        out.push_back({{x,uv(a)},{y,uv(t)},{v,uv(u)},{n.x/l,n.y/l,n.z/l}});
    };
    const size_t n=polys[0].size(),last=polys.size()-1;
    for(size_t i=1;i+1<n;++i){
        tri(m.base,polys[0][0],rings[0].first,polys[0][i+1],rings[0].first,polys[0][i],rings[0].first);
        tri(m.shell,polys[last][0],rings[last].first,polys[last][i],rings[last].first,polys[last][i+1],rings[last].first);
    }
    for(size_t k=0;k<last;++k)for(size_t i=0;i<n;++i){
        size_t j=(i+1)%n;float a=rings[k].first,z=rings[k+1].first;
        tri(m.shell,polys[k][i],a,polys[k][j],a,polys[k+1][j],z);
        tri(m.shell,polys[k][i],a,polys[k+1][j],z,polys[k+1][i],z);
    }
    return m;
}
inline std::string save(const Doc& d) {
    std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(9)<<"HEKTA 2\n"<<d.sketches.size()<<' '<<d.bodies.size()<<'\n';
    for(auto& k:d.sketches){s<<k.kind<<' '<<k.thickness<<' '<<k.points.size();for(auto p:k.points)s<<' '<<p.x<<' '<<p.y;s<<'\n';}
    for(auto b:d.bodies)s<<b.sketch<<' '<<b.depth<<' '<<b.radius<<' '<<b.finish<<' '<<b.material<<' '<<b.x<<' '<<b.y<<' '<<b.z<<' '<<b.rx<<' '<<b.ry<<' '<<b.rz<<'\n';
    return s.str();
}
inline bool load(const std::string& data,Doc& d) {
    if(data.size()>MAX_FILE)return false;
    std::istringstream s(data);s.imbue(std::locale::classic());std::string magic;int version,n,m;
    if(!(s>>magic>>version>>n>>m)||magic!="HEKTA"||version!=2||n<0||n>MAX_SKETCHES||m<0||m>MAX_BODIES)return false;
    Doc next;
    for(int i=0;i<n;++i){int kind,count;Sketch p;if(!(s>>kind>>p.thickness>>count)||kind<0||kind>=KindCount||count<1||count>MAX_POINTS)return false;p.kind=Kind(kind);
        for(int j=0;j<count;++j){P q;if(!(s>>q.x>>q.y))return false;p.points.push_back(q);}next.sketches.push_back(std::move(p));}
    for(int i=0;i<m;++i){Body b;int f,k;if(!(s>>b.sketch>>b.depth>>b.radius>>f>>k>>b.x>>b.y>>b.z>>b.rx>>b.ry>>b.rz)||f<Sharp||f>Round||k<Surface||k>=MaterialCount)return false;
        b.finish=Finish(f);b.material=Material(k);next.bodies.push_back(b);}
    s>>std::ws;if(!s.eof()||!valid(next))return false;d=std::move(next);return true;
}

// Recreate the GRAVITOM reset-pose reference from editable CAD features.
// Coordinates and joint/shaft radii are from src/apps/gravitom/physics.h;
// metres are converted to mm. No game's render mesh is imported.
inline Doc dummy() {
    Doc d;
    const V nodes[]={{0,1020,-580},{0,1530,-580},{0,1950,-580},{-320,1570,-580},{320,1570,-580},
        {-430,1190,-580},{430,1190,-580},{-440,830,-560},{440,830,-560},{-190,600,-580},
        {190,600,-580},{-190,160,-530},{190,160,-530}};
    const float radii[]={230,250,220,130,130,120,120,120,120,130,130,160,160};
    auto solid=[&](float radius,float depth,V c,Material material,float round,float rx=0,float ry=0) {
        int i=add(d,shape(Circle,{0,0},{radius,0}));int j=extrude(d,i,depth);auto& b=d.bodies[j];
        b.x=c.x;b.y=c.y;b.z=c.z+580;b.rx=rx;b.ry=ry;b.material=material;b.finish=Round;b.radius=round;
    };
    const int edges[][2]={{0,1},{1,2},{1,3},{1,4},{3,5},{4,6},{5,7},{6,8},{0,9},{0,10},{9,11},{10,12}};
    for(int i=0;i<12;++i){
        V a=nodes[edges[i][0]],b=nodes[edges[i][1]],v=sub(b,a);float l=len3(v),rad=i==0?230:i==1?110:115;
        solid(rad,l*.82f,{(a.x+b.x)/2,(a.y+b.y)/2,(a.z+b.z)/2},Gold,rad*.30f,
            -std::asin(v.y/l)*180/PI,std::atan2(v.x,v.z)*180/PI);
    }
    for(int i=0;i<13;++i)solid(radii[i],radii[i]*2,nodes[i],i==0||i==1||i==2||i==11||i==12?Gold:Muted,radii[i]*.96f);
    for(float side:{-85.f,85.f})solid(46,92,{side,1982,-773},Background,43);
    return d;
}
} // namespace hekta::cad
