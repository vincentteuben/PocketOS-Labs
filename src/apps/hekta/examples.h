// HEKTA Gallery - editable models built from the same sketch/extrude operations.
#pragma once
#include "cad.h"

namespace hekta::cad {
namespace examples {

struct Builder {
    Doc doc;
    int part(Sketch s,float depth,V center,Material material,Finish finish=Sharp,float radius=0,
             float rx=0,float ry=0,float rz=0) {
        const int sketch=add(doc,std::move(s));
        const int body=extrude(doc,sketch,depth);
        if(body<0)return -1;
        auto& b=doc.bodies[body];
        auto c=sketch_bounds(doc.sketches[sketch]).center();
        b.x=center.x-c.x;b.y=center.y-c.y;b.z=center.z;
        b.material=material;b.finish=finish;b.radius=radius;
        b.rx=rx;b.ry=ry;b.rz=rz;
        return body;
    }
    int box(float w,float h,float depth,V c,Material m,Finish f=Sharp,float r=0,
            float rx=0,float ry=0,float rz=0) {
        return part(shape(w==h?Square:Rectangle,{-w/2,-h/2},{w/2,h/2}),depth,c,m,f,r,rx,ry,rz);
    }
    int disc(float r,float depth,V c,Material m,Finish f=Sharp,float finish=0,float rx=0,float ry=0) {
        return part(shape(Circle,{0,0},{r,0}),depth,c,m,f,finish,rx,ry);
    }
    int sphere(float r,V c,Material m,float stretch=1) {
        return disc(r,2*r*stretch,c,m,Round,r*.96f,-90);
    }
    int rod(V a,V b,float r,Material m,bool faceted=false) {
        const V v=sub(b,a);const float l=len3(v);
        V c{(a.x+b.x)/2,(a.y+b.y)/2,(a.z+b.z)/2};
        float rx=-std::asin(std::clamp(v.y/l,-1.f,1.f))*180/PI,ry=std::atan2(v.x,v.z)*180/PI;
        if(faceted)return part({Loop,circle({0,0},r,8),5},l,c,m,Bevel,r*.15f,rx,ry);
        return disc(r,l,c,m,Bevel,std::min(r*.12f,l*.1f),rx,ry);
    }
    int polygon(std::vector<P> p,float depth,V c,Material m,float rz=0,float ry=0) {
        return part({Loop,std::move(p),5},depth,c,m,Bevel,1,0,ry,rz);
    }
};

// Current GRAVITOM reset pose (physics.h and render.cpp at Labs 82b92b1).
// Millimetres; reflect Z to face the HEKTA camera. Shaft taper is approximated
// by an editable octagonal prism with bevelled ends, not an imported mesh.
inline Doc dummy() {
    Builder a;
    const V nodes[]={{0,1020,0},{0,1530,0},{0,1950,0},{-320,1570,0},{320,1570,0},
        {-430,1190,0},{430,1190,0},{-440,830,-20},{440,830,-20},{-190,600,0},
        {190,600,0},{-190,160,-50},{190,160,-50}};
    const float radii[]={230,250,220,130,130,120,120,120,120,130,130,160,160};
    const int edges[][2]={{0,1},{1,2},{1,3},{1,4},{3,5},{4,6},{5,7},{6,8},{0,9},{0,10},{9,11},{10,12}};
    for(int i=0;i<12;++i){
        V p=nodes[edges[i][0]],q=nodes[edges[i][1]],v=sub(q,p);
        a.rod({p.x+.12f*v.x,p.y+.12f*v.y,p.z+.12f*v.z},
              {p.x+.88f*v.x,p.y+.88f*v.y,p.z+.88f*v.z},i==0?230:i==1?110:115,Blue,true);
    }
    for(int i=0;i<13;++i)a.sphere(radii[i],nodes[i],i<3?Blue:i>=11?Graphite:Alloy,i==2?1.06f:1.f);
    for(float side:{-85.f,85.f}){
        a.sphere(54,{side,1982,-198},Graphite);
        a.sphere(21,{side,2002,-237},Ivory);
    }
    a.rod({-75,1530,-248},{75,1530,-248},38,Ivory);
    for(float side:{-320.f,320.f})a.sphere(55,{side,1570,-95},Ivory);
    return a.doc;
}
inline Doc crown_cube() {
    Builder a;a.box(40,40,40,{0,0,0},Crown);return a.doc;
}
inline Doc feature_lab() {
    Builder a;
    a.part(shape(Triangle,{-22,-20},{22,20}),30,{-65,30,0},Red);
    a.box(40,40,40,{0,30,0},Gold,Bevel,5);
    a.box(44,34,32,{65,30,0},Blue,Round,6);
    a.disc(19,30,{-65,-30,0},Alloy,Bevel,4);
    Sketch point=shape(Point,{0,0},{0,0});point.thickness=25;
    a.part(point,30,{0,-30,0},Green,Round,6);
    Sketch line=shape(Line,{-20,0},{20,0});line.thickness=14;
    a.part(line,24,{65,-30,0},Accent,Round,4);
    add(a.doc,shape(Guide,{-95,-60},{95,-60}));
    return a.doc;
}
inline Doc piston() {
    Builder a;
    a.disc(36,15,{0,8,0},Graphite,Bevel,3,-90);
    a.disc(29,88,{0,56,0},Blue,Bevel,3,-90);
    a.disc(34,12,{0,103,0},Alloy,Bevel,3,-90);
    a.disc(12,75,{0,145,0},Alloy,Bevel,2,-90);
    a.disc(19,10,{0,184,0},Gold,Bevel,2,-90);
    a.box(38,23,26,{0,199,0},Blue,Round,4);
    for(float x:{-23.f,23.f})for(float z:{-23.f,23.f})a.disc(5,6,{x,17,z},Ivory,Bevel,1,-90);
    return a.doc;
}
inline Doc rover() {
    Builder a;
    a.box(124,29,174,{0,43,0},Graphite,Round,4);
    a.box(110,24,128,{0,64,-4},Blue,Round,5);
    for(float x:{-77.f,77.f})for(float z:{-54.f,54.f}){
        a.disc(41,32,{x,39,z},Graphite,Round,5,0,90);
        a.disc(22,4,{x+(x<0?-17:17),39,z},Alloy,Bevel,2,0,90);
        a.disc(7,6,{x+(x<0?-20:20),39,z},Gold,Bevel,1,0,90);
    }
    a.rod({0,77,20},{0,142,20},7,Alloy);
    a.box(49,25,27,{0,145,15},Blue,Round,4);
    a.disc(9,5,{0,145,-1},Graphite,Bevel,1);
    a.disc(4,3,{0,145,-5},Ivory,Round,1);
    for(float x:{-32.f,32.f})a.box(25,11,5,{x,56,-70},Ivory,Round,2);
    return a.doc;
}
inline Doc rocket() {
    Builder a;
    a.disc(28,114,{0,102,0},Ivory,Bevel,2,-90);
    a.disc(28,48,{0,181,0},Blue,Round,23,-90);
    a.disc(30,14,{0,43,0},Red,Bevel,4,-90);
    a.disc(21,27,{0,24,0},Graphite,Bevel,5,-90);
    for(int i=0;i<4;++i){
        float t=PI*.5f*i;
        a.polygon({{-15,-20},{25,-20},{-15,44}},8,{31*std::cos(t),48,31*std::sin(t)},Red,0,-t*180/PI);
    }
    a.disc(12,6,{0,119,-28},Graphite,Bevel,1);
    a.disc(8,3,{0,119,-32},Bright,Round,1);
    return a.doc;
}
inline Doc wind_turbine() {
    Builder a;
    a.disc(44,12,{0,6,0},Graphite,Bevel,2,-90);
    a.disc(14,202,{0,110,0},Ivory,Bevel,2,-90);
    a.box(40,28,68,{0,216,10},Alloy,Round,5);
    for(int i=0;i<3;++i){
        float t=i*2*PI/3;
        // A tapered convex profile. Rotate about the rotor centre.
        const float u=std::sin(t),v=std::cos(t);
        a.polygon({{-12,-49},{15,-49},{8,47},{-5,49}},8,
                  {-u*66,216+v*66,-26},Blue,t*180/PI);
    }
    a.disc(22,26,{0,216,-32},Ivory,Round,10);
    a.disc(9,10,{0,216,-46},Gold,Round,4);
    return a.doc;
}
inline Doc console() {
    Builder a;
    a.box(190,104,22,{0,0,0},Blue,Round,8);
    a.box(114,76,5,{0,5,-12},Graphite,Round,4);
    a.box(104,65,3,{0,5,-15},Accent,Round,3);
    a.box(25,8,4,{-72,-8,-14},Graphite,Round,2);
    a.box(8,25,5,{-72,-8,-14.5f},Graphite,Round,2);
    for(int i=0;i<4;++i){
        const float t=PI*.5f*i;
        a.disc(6,5,{72+11*std::cos(t),-4+11*std::sin(t),-14},i==0?Red:i==1?Gold:i==2?Green:Ivory,Round,2);
    }
    a.box(44,5,3,{0,-37,-12},Alloy,Round,1);
    return a.doc;
}
inline Doc staircase() {
    Builder a;
    a.box(140,12,205,{0,6,0},Graphite,Bevel,2);
    for(int i=0;i<6;++i){
        float h=18.f*(i+1),z=-85.f+i*34;
        a.box(120,h,34,{0,12+h/2,z},Alloy);
        a.box(120,4,32,{0,14+h,z},Blue,Bevel,1);
    }
    for(float x:{-66.f,66.f}){
        a.rod({x,51,-85},{x,141,85},4,Gold);
        for(int i:{0,2,5})a.rod({x,14+18.f*(i+1),-85.f+34*i},{x,51+18.f*i,-85.f+34*i},3,Alloy);
    }
    return a.doc;
}
inline Doc lamp() {
    Builder a;
    a.disc(48,12,{0,6,0},Graphite,Bevel,3,-90);
    a.disc(18,16,{0,19,0},Alloy,Bevel,2,-90);
    a.rod({0,27,0},{-31,106,0},8,Blue);
    a.rod({-31,106,0},{38,163,-4},7,Blue);
    a.disc(15,21,{-31,106,0},Alloy,Bevel,2);
    a.disc(13,20,{38,163,-4},Alloy,Bevel,2);
    a.disc(34,26,{61,151,-4},Gold,Bevel,8,-55,35);
    a.disc(25,5,{66,142,-9},Ivory,Round,2,-55,35);
    return a.doc;
}
inline Doc pavilion() {
    Builder a;
    a.box(184,13,142,{0,7,0},Graphite,Bevel,2);
    a.box(170,8,125,{0,17,0},Alloy,Bevel,1);
    for(float x:{-66.f,66.f})for(float z:{-43.f,43.f}){
        a.box(23,8,23,{x,25,z},Gold,Bevel,1);
        a.disc(8,82,{x,68,z},Ivory,Bevel,1,-90);
        a.box(23,8,23,{x,111,z},Gold,Bevel,1);
    }
    a.box(176,14,132,{0,122,0},Blue,Bevel,3);
    a.part(shape(Triangle,{-80,-14},{80,32}),134,{0,150,0},Gold,Bevel,2);
    return a.doc;
}

struct Example { const char* name;const char* description;Doc(*make)();float yaw,pitch; };
inline constexpr Example catalog[]={
    {"GRAVITOM dummy","32 editable robot parts",dummy,-.28f,.14f},
    {"Crown cube","Original vector crown",crown_cube,-.32f,.18f},
    {"Feature lab","Point, line, bevel and round",feature_lab,-.35f,.25f},
    {"Hydraulic piston","Coaxial cylinders",piston,-.30f,.19f},
    {"Survey rover","Wheel and sensor assembly",rover,-.55f,.34f},
    {"Rocket","Radial fins and round nose",rocket,-.33f,.16f},
    {"Wind turbine","Rotated blade profiles",wind_turbine,-.42f,.17f},
    {"Pocket console","Layered enclosure",console,-.28f,.13f},
    {"Staircase","Repeated risers and treads",staircase,-.72f,.33f},
    {"Desk lamp","Angled arms and joints",lamp,-.38f,.20f},
    {"Pavilion","Columns and roof extrusion",pavilion,-.50f,.30f}
};
inline constexpr int COUNT=sizeof(catalog)/sizeof(catalog[0]);
} // namespace examples
inline Doc dummy(){return examples::dummy();}
} // namespace hekta::cad
