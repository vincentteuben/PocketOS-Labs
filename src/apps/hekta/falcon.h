// HEKTA | Falcon | procedural exterior study from supplied screenshots
// Included once by studio.cpp. The project document stays untouched.
#pragma once
#include "graphics/fenix/fenix3d.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace hekta::studio::falcon {
using V=fenix::vertex_3d_t;
using Face=fenix::triangle_face_t;
using Mesh=std::vector<Face>;

enum Material { CERAMIC, PALE, SILVER, GREY, CHARCOAL, BLACK, GLASS,
                ORANGE, GOLD, CYAN, BLUE, RED, GREEN, RUST, IVORY, SAND, STEEL, FLOOR, LED_CYAN, LED_WARM, LED_RED, LED_GREEN, N_MATERIALS };

constexpr uint16_t rgb(unsigned r,unsigned g,unsigned b) {
    return uint16_t((r>>3)<<11|(g>>2)<<5|(b>>3));
}

constexpr uint16_t palette[]={
    rgb(204,207,207),rgb(205,209,215),rgb(174,184,190),rgb(112,126,139),
    rgb(58,70,83),rgb(24,33,45),rgb(24,62,86),rgb(240,136,35),
    rgb(255,209,111),rgb(103,248,255),rgb(26,79,111),rgb(184,52,47),
    rgb(73,217,117),rgb(125,69,55),rgb(195,188,172),rgb(177,164,141),
    rgb(144,154,158),rgb(60,79,105),rgb(89,200,255),rgb(255,175,70),rgb(255,77,43),rgb(111,255,170)
};

V sub(V a,V b){ return {a.x-b.x,a.y-b.y,a.z-b.z}; }
V cross(V a,V b){ return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}

void tri(Mesh& m,V a,V b,V c,V outward,Material mat) {
    V n=cross(sub(b,a),sub(c,a));
    if(dot(n,outward)<0){std::swap(b,c);n={-n.x,-n.y,-n.z};}
    const float d=std::sqrt(dot(n,n));
    if(d<1e-8f)return;
    n={n.x/d,n.y/d,n.z/d};
    const float u=mat==N_MATERIALS-1?1.f:(float(mat)+.125f)/(N_MATERIALS-1);
    m.push_back({{a,{u,0}},{b,{u,0}},{c,{u,0}},n});
}

void quad(Mesh& m,V a,V b,V c,V d,V outward,Material color){
    tri(m,a,b,c,outward,color);
    tri(m,a,c,d,outward,color);
}

// The two rings are convex polygons in the horizontal X/Z plane.
using Ring=std::vector<std::array<float,2>>;
void prism(Mesh& m,const Ring& low,const Ring& high,float y0,float y1,
           Material top,Material walls,Material bottom=CHARCOAL){
    const size_t n=low.size();
    if(n<3||high.size()!=n)return;
    V center={0,(y0+y1)/2,0};
    for(size_t i=0;i<n;++i){center.x+=(low[i][0]+high[i][0])/(2*n);center.z+=(low[i][1]+high[i][1])/(2*n);}
    auto pt=[](const Ring& r,size_t i,float y)->V{return {r[i][0],y,r[i][1]};};
    for(size_t i=1;i+1<n;++i){
        tri(m,pt(high,0,y1),pt(high,i,y1),pt(high,i+1,y1),{0,1,0},top);
        tri(m,pt(low,0,y0),pt(low,i,y0),pt(low,i+1,y0),{0,-1,0},bottom);
    }
    for(size_t i=0;i<n;++i){
        size_t j=(i+1)%n;V a=pt(low,i,y0),b=pt(low,j,y0),c=pt(high,j,y1),d=pt(high,i,y1);
        quad(m,a,b,c,d,sub({(a.x+b.x+c.x+d.x)/4,(y0+y1)/2,(a.z+b.z+c.z+d.z)/4},center),walls);
    }
}

Ring octagon(float x,float z,float w,float l,float cut){
    const float a=w/2,b=l/2,c=std::min(cut,std::min(a,b)*.9f);
    return {{x-a+c,z-b},{x+a-c,z-b},{x+a,z-b+c},{x+a,z+b-c},
            {x+a-c,z+b},{x-a+c,z+b},{x-a,z+b-c},{x-a,z-b+c}};
}

void block(Mesh& m,float x,float y,float z,float w,float h,float l,Material c){
    Ring r={{x-w/2,z-l/2},{x+w/2,z-l/2},{x+w/2,z+l/2},{x-w/2,z+l/2}};
    prism(m,r,r,y-h/2,y+h/2,c,c,c);
}

void bevel(Mesh& m,float x,float y,float z,float w,float h,float l,Material top,Material side){
    Ring a=octagon(x,z,w,l,std::min(w,l)*.10f);
    Ring b=octagon(x,z,w*.88f,l*.92f,std::min(w,l)*.12f);
    prism(m,a,b,y-h/2,y+h/2,top,side);
}

void stud(Mesh& m,float x,float y,float z,float r,Material c){
    Ring ring;
    for(int k=0;k<8;++k){const float a=6.2831853f*k/8;ring.push_back({x+std::cos(a)*r,z+std::sin(a)*r});}
    prism(m,ring,ring,y,y+.037f,c,c,c);
}

void plate(Mesh& m,float x,float y,float z,float w,float l,Material c,bool studs=true){
    block(m,x,y+.055f,z,w-.025f,.11f,l-.025f,c);
    if(!studs)return;
    const int nx=std::max(1,int(w/.135f+.3f)),nz=std::max(1,int(l/.135f+.3f));
    for(int i=0;i<nx;++i)for(int j=0;j<nz;++j)
        stud(m,x+(i-(nx-1)*.5f)*w/nx,y+.11f,z+(j-(nz-1)*.5f)*l/nz,.044f,c);
}

bool inRing(const Ring& p,float x,float z){
    float prev=0;
    for(size_t i=0;i<p.size();++i){
        auto a=p[i],b=p[(i+1)%p.size()];
        float c=(b[0]-a[0])*(z-a[1])-(b[1]-a[1])*(x-a[0]);
        if(i&&prev*c<0)return false;
        if(std::abs(c)>1e-6f)prev=c;
    }
    return true;
}

uint32_t rand32(uint32_t& s){ s^=s<<13;s^=s>>17;s^=s<<5;return s; }

struct Lamp {V p;Material color;float radius,power;};
std::vector<Lamp> lights;

void led(Mesh& m,V p,V dim,Material color,float radius,float power){
    block(m,p.x,p.y,p.z,dim.x,dim.y,dim.z,color);
    lights.push_back({p,color,radius,power});
}

V add(V a,V b){ return {a.x+b.x,a.y+b.y,a.z+b.z}; }
V mul(V a,float b){ return {a.x*b,a.y*b,a.z*b}; }
V unit(V a){return mul(a,1.f/std::max(.000001f,std::sqrt(dot(a,a))));}

// Real polygonal pipework, including coaxial connectors and cables.
void pipe(Mesh& m,V a,V b,float r,Material c,int segments=12){
    V t=unit(sub(b,a)),u=unit(cross(t,std::abs(t.y)<.8f?V{0,1,0}:V{1,0,0})),v=cross(t,u);
    for(int k=0;k<segments;++k){
        float p=6.283185307f*k/segments,q=6.283185307f*(k+1)/segments;
        V n=add(mul(u,std::cos(p)),mul(v,std::sin(p)));
        V next=add(mul(u,std::cos(q)),mul(v,std::sin(q)));
        V av=add(a,mul(n,r)),aw=add(a,mul(next,r)),bv=add(b,mul(n,r)),bw=add(b,mul(next,r));
        quad(m,av,aw,bw,bv,add(n,next),c);
        tri(m,a,aw,av,mul(t,-1),c);tri(m,b,bv,bw,t,c);
    }
}

void rotate_new(Mesh& m,size_t from,float x,float z,float a){
    const float sn=std::sin(a),cs=std::cos(a);
    for(size_t i=from;i<m.size();++i){
        auto& f=m[i];for(auto* p:{&f.v0.pos,&f.v1.pos,&f.v2.pos}){
            float dx=p->x-x,dz=p->z-z;p->x=x+dx*cs+dz*sn;p->z=z-dx*sn+dz*cs;
        }
        const float nx=f.normal.x,nz=f.normal.z;f.normal.x=nx*cs+nz*sn;f.normal.z=nz*cs-nx*sn;
    }
}

void vent(Mesh& m,float x,float y,float z,float radius,float angle){
    const size_t start=m.size();
    pipe(m,{x,y,z},{x,y+.10f,z},radius,CHARCOAL,24);
    for(int k=0;k<24;++k){
        float a=6.2831853f*k/24,b=6.2831853f*(k+1)/24;
        V v0={x+std::cos(a)*radius,y+.125f,z+std::sin(a)*radius};
        V v1={x+std::cos(b)*radius,y+.125f,z+std::sin(b)*radius};
        V v2={x+std::cos(b)*radius*.80f,y+.125f,z+std::sin(b)*radius*.80f};
        V v3={x+std::cos(a)*radius*.80f,y+.125f,z+std::sin(a)*radius*.80f};
        quad(m,v0,v1,v2,v3,{0,1,0},SILVER);
    }
    for(int k=-5;k<=5;++k){
        const float zz=k*radius*.13f;
        const float len=2*std::sqrt(radius*radius*.63f-zz*zz);
        block(m,x,y+.14f,z+zz,len,.045f,radius*.07f,STEEL);
    }
    rotate_new(m,start,x,z,angle);
}

void deck_led(Mesh& m,float x,float y,float z,Material c){
    pipe(m,{x,y-.035f,z},{x,y+.025f,z},.107f,CHARCOAL,16);
    pipe(m,{x,y+.027f,z},{x,y+.055f,z},.076f,c,16);
    lights.push_back({{x,y+.075f,z},c,.70f,1.10f});
}

constexpr float tau=6.283185307f;
V radial(float a,float r,float y){return {r*sinf(a),y,r*cosf(a)};}
uint32_t seed=317;
int dice(int n){return rand32(seed)%n;}
Material alloy(){Material p[]={CERAMIC,CERAMIC,SILVER,SILVER,STEEL,PALE,SILVER,CERAMIC,IVORY,GREY};return p[dice(10)];}

void disc(Mesh& m,float x,float z,float y,float r,float h,Material c,int n=48){
    pipe(m,{x,y,z},{x,y+h,z},r,c,n);
}
void arc(Mesh& m,float a,float b,float ri,float ro,float y0,float y1,float h,Material c){
    V u=radial(a,ri,y0),v=radial(b,ri,y0),w=radial(b,ro,y1),q=radial(a,ro,y1),t={0,-h,0};
    quad(m,u,v,w,q,{0,1,0},c);
    quad(m,w,q,add(q,t),add(w,t),w,GREY);
    quad(m,u,v,add(v,t),add(u,t),mul(u,-1),GREY);
    quad(m,u,q,add(q,t),add(u,t),sub(u,v),GREY);
    quad(m,v,w,add(w,t),add(v,t),sub(v,u),GREY);
}
float roof(float r){return 1.01f-.182f*r;}
void shell(Mesh& m){
    disc(m,0,0,-.32f,3.98f,.54f,CHARCOAL,96);
    disc(m,0,0,-.41f,3.75f,.15f,GREY,96);
    for(int i=0;i<96;i++){
        float a=i*tau/96,b=(i+1)*tau/96;
        arc(m,a,b,.50f,3.99f,roof(.5f)-.10f,roof(3.99f)-.10f,.12f,GREY);
        arc(m,a,b,3.80f,4.04f,-.21f,-.24f,.105f,SILVER);
        for(int k=0;k<4;k++){
            float r=.88f+.775f*k,s=r+.765f;
            arc(m,a+.001f,b-.001f,r,s,roof(r),roof(s),.12f,dice(42)?alloy():RED);
        }
        size_t start=m.size();
        for(int k=0;k<5;k++)block(m,(k-2)*.049f,.052f*dice(6)-.16f,4.0f,.043f,.075f,.035f+dice(6)*.016f,dice(3)?GREY:SILVER);
        if(i%4==0)block(m,0,0,4,.08f,.42f,.11f,SILVER);
        rotate_new(m,start,0,0,a);
        if(i<17||i>=79){
            V p=radial(a,4.075f,0),q=radial(b,4.075f,0),h={0,.135f,0};
            quad(m,add(p,h),add(q,h),sub(q,h),sub(p,h),p,LED_CYAN);
            lights.push_back({add(p,{0,-.24f,0}),LED_CYAN,1.65f,.14f});
            for(float dy:{-.16f,.16f})pipe(m,add(p,{0,dy,0}),add(q,{0,dy,0}),.034f,SILVER,8);
        }
    }
    for(int i=0;i<32;i++){
        float a=(i+.5f)*tau/32;
        size_t start=m.size();
        for(int j=0;j<20;j++){
            float z=1.05f+dice(285)*.01f,x=(dice(17)-8)*.01f*z;
            float y=roof(z)+.014f;
            if(j%4==0)stud(m,x,y,z,.035f,SILVER);
            else block(m,x,y,z,.035f+dice(8)*.018f,.035f+dice(6)*.014f,.07f+dice(7)*.034f,dice(60)?alloy():RED);
        }
        if(i%2==0){
            for(float x:{-.055f,.055f})pipe(m,{x,roof(1.2f)+.05f,1.2f},{x,roof(3.83f)+.05f,3.83f},.027f,STEEL,8);
            for(int j=0;j<9;j++)block(m,0,roof(1.4f+j*.27f)+.07f,1.4f+j*.27f,.18f,.035f,.055f,alloy());
        }
        rotate_new(m,start,0,0,a);
    }
    for(float side:{-1.f,1.f}){
        for(int i=0;i<3;i++){
            float x=side*(.53f+i*.91f),z=2.84f-i*i*.21f;
            vent(m,x,roof(hypotf(x,z))+.035f,z,.425f,side*i*.29f);
        }
        // Radial docking corridors and concentric collars.
        Ring r={{side*.75f,-.32f},{side*3.93f,-.53f},{side*3.93f,.53f},{side*.75f,.32f}};
        prism(m,r,r,.06f,.68f,SILVER,STEEL);
        for(int j=-1;j<2;j++)pipe(m,{side*1,.74f,j*.16f},{side*3.94f,.74f,j*.16f},.037f,GREY);
        for(int k=0;k<14;k++)block(m,side*(1.1f+.20f*k),.765f,0,.17f,.065f,.55f,alloy());
        for(int j=0;j<6;j++){
            float x=3.81f+j*.10f;
            pipe(m,{side*x,.08f,0},{side*(x+.10f),.08f,0},.51f-j*.035f,j%2?SILVER:STEEL,24);
        }
        for(int j=0;j<8;j++){
            float a=j*tau/8;
            block(m,side*4.43f,.08f+.245f*cosf(a),.245f*sinf(a),.07f,.076f,.076f,GREY);
        }
    }
}
void bow(Mesh& m){
    for(float side:{-1.f,1.f}){
        Ring r={{side*.41f,-2.f},{side*3.39f,-2.f},{side*1.52f,-7.12f},{side*.41f,-7.12f}};
        prism(m,r,r,-.32f,.22f,SILVER,STEEL);
        for(int i=0;i<32;i++){
            float z=-2.08f-i*.16f,w=3.39f+(z+2)*.365f;
            block(m,side*(w-.045f),0,z,.16f,.33f,.147f,alloy());
            for(int j=0;j<3;j++)block(m,side*(w+.025f),j*.103f-.105f,z,.095f,.077f,.115f,dice(3)?GREY:CHARCOAL);
            for(int j=0;j<3;j++)block(m,side*.414f,j*.126f-.13f,z,.085f,.098f,.14f,alloy());
        }
        for(int j=0;j<20;j++){
            float z=-2.13f-j*.25f,w=3.39f+(z+2)*.365f;
            for(float x=.54f;x<w-.12f;x+=.25f){
                if(hypotf(x,z)<3.94f)continue;
                block(m,side*x,.247f,z,.242f,.066f,.242f,alloy());
                if(!dice(3))for(float v:{-.055f,.055f})stud(m,side*x,.28f,z+v,.035f,SILVER);
                if(!dice(7))block(m,side*x,.31f,z,.095f,.05f,.19f,GREY);
            }
        }
        for(int k=0;k<3;k++){
            float x=side*(.5f+.086f*k);
            pipe(m,{x,.58f,-2.36f},{x,.34f,-6.92f},.038f,k==0?GREY:SILVER);
        }
        for(float z:{-4.18f,-5.43f}){
            float x=side*(z< -5?1.31f:1.60f);
            disc(m,x,z,.27f,.38f,.06f,STEEL);
            disc(m,x,z,.33f,.31f,.012f,CHARCOAL);
            for(int k=0;k<16;k++){
                float a=k*tau/16;
                size_t start=m.size();
                block(m,x,.387f,z+.342f,.13f,.095f,.084f,alloy());
                rotate_new(m,start,x,z,a);
            }
            disc(m,x,z,.345f,.125f,.026f,LED_WARM);
            lights.push_back({{x,.48f,z},LED_WARM,.88f,1.43f});
        }
        for(int j=0;j<7;j++)block(m,side*(.51f+j*.15f),.014f,-7.14f,.135f,.39f,.08f,j==5?RED:alloy());
        led(m,{side*1.36f,.04f,-7.20f},{.085f,.065f,.055f},LED_RED,.45f,.40f);
    }
    bevel(m,0,.45f,-2.97f,.83f,.49f,3.44f,SILVER,GREY);
    for(int i=0;i<14;i++)block(m,0,.725f,-1.56f-i*.21f,.54f,.06f,.18f,alloy());
    for(float x:{-.31f,.31f})pipe(m,{x,.84f,-1.33f},{x,.71f,-4.43f},.036f,GREY);
}
void canopy(Mesh& m){
    V base={-3.57f,.06f,-2.62f};
    pipe(m,{-2.15f,.12f,-.95f},base,.49f,SILVER,24);
    pipe(m,{-2.15f,.58f,-.95f},{-3.55f,.52f,-2.62f},.081f,STEEL);
    for(int k=0;k<8;k++){
        float z=-2.52f-.126f*k;
        pipe(m,{base.x,.06f,z},{base.x,.06f,z-.13f},k%4==0?.58f:.55f,k%4==0?STEEL:CERAMIC,32);
    }
    auto glass=[](int i,int j){
        float a=tau*i/16,r=.55f-.037f*j-.006f*j*j;
        return V{-3.57f+r*cosf(a),.06f+r*sinf(a),-3.53f-.236f*j};
    };
    for(int i=0;i<16;i++){
        for(int j=0;j<4;j++){
            V a=glass(i,j),b=glass(i+1,j),c=glass(i+1,j+1),d=glass(i,j+1);
            quad(m,a,b,c,d,sub(a,{-3.57f,.06f,a.z}),i==6?BLUE:GLASS);
            if(i%2==0)pipe(m,a,d,.018f,STEEL,8);
            if(j%2==0)pipe(m,a,b,.023f,SILVER,8);
        }
        pipe(m,glass(i,4),glass(i+1,4),.026f,STEEL,8);
        tri(m,glass(i,4),glass(i+1,4),{-3.57f,.06f,-4.474f},{0,0,-1},GLASS);
    }
    led(m,glass(8,3),{.074f,.072f,.062f},LED_CYAN,.35f,.48f);
}
void dorsal(Mesh& m){
    disc(m,0,0,.62f,1.08f,.30f,STEEL);
    disc(m,0,0,.92f,.98f,.15f,RED);
    disc(m,0,0,1.07f,.93f,.10f,SILVER);
    for(int k=0;k<32;k++){
        arc(m,k*tau/32,(k+.97f)*tau/32,.45f,.94f,1.24f,1.13f,.06f,alloy());
    }
    disc(m,0,0,1.16f,.45f,.093f,GLASS);
    for(int j=-1;j<=1;j+=2)for(int k=0;k<2;k++)
        pipe(m,{j*.115f,1.30f+k*.09f,0},{j*.115f,1.30f+k*.09f,-1.34f},.033f,STEEL);
    bevel(m,0,1.32f,.11f,.56f,.15f,.52f,SILVER,GREY);
    // Curved rectangular array with a raised mounting fork.
    disc(m,1.93f,-1.50f,.60f,.33f,.21f,CHARCOAL);
    for(float s:{-.19f,.19f})pipe(m,{1.93f+s,.78f,-1.50f},{1.93f+s,1.22f,-1.50f},.058f,STEEL);
    for(int i=-5;i<=5;i++){
        float x=1.93f+i*.108f,z=-1.52f-.0065f*i*i;
        block(m,x,1.32f,z,.107f,.66f,.088f,alloy());
        for(float t:{-.25f,.25f})block(m,x,1.32f+t,z-.067f,.108f,.055f,.065f,SILVER);
        block(m,x,1.32f,z-.049f,.073f,.20f,.026f,STEEL);
    }
}
Mesh build_ship(){
    lights.clear();seed=317;Mesh m;m.reserve(76000);
    shell(m);bow(m);
    size_t start=m.size();
    canopy(m);
    const V shift={-.34f,0,.70f};
    for(size_t i=start;i<m.size();i++)for(auto* v:{&m[i].v0,&m[i].v1,&m[i].v2})v->pos=add(v->pos,shift);
    lights.back().p=add(lights.back().p,shift);
    dorsal(m);
    for(float side:{-1.f,1.f}){
        for(int i=0;i<36;i++){
            float z=-2.56f-i*.125f,w=3.39f+(z+2)*.365f;
            block(m,side*(w-.12f),.31f,z,.13f,.073f,.116f,alloy());
            stud(m,side*(w-.12f),.35f,z,.033f,SILVER);
            block(m,side*(w+.07f),.085f,z,.044f,.054f,.10f,alloy());
            block(m,side*(w+.07f),-.125f,z,.044f,.046f,.10f,alloy());
        }
        for(int i=0;i<20;i++){
            float z=-2.2f-i*.12f;
            block(m,side*.35f,.755f,z,.077f,.052f,.097f,alloy());
        }
        for(int k=0;k<6;k++){
            float x=side*(.56f+k*.15f);
            for(int j=0;j<3;j++)block(m,x,.13f-j*.12f,-7.192f,.116f,.087f,.04f,alloy());
        }
    }
    for(int k=0;k<26;k++){
        float a=tau*k/26;
        size_t first=m.size();
        for(int j=0;j<8;j++){
            float r=1.20f+j*.347f;
            block(m,.11f,roof(r)+.07f,r,.11f,.05f,.296f,alloy());
            stud(m,.11f,roof(r)+.10f,r,.032f,STEEL);
        }
        rotate_new(m,first,0,0,a);
    }
    for(float side:{-1.f,1.f}){
        for(float z:{-1.42f,1.45f}){
            deck_led(m,side*1.35f,.73f,z,LED_WARM);
            deck_led(m,side*1.61f,.72f,z,LED_RED);
        }
        for(float z:{-1.7f,.2f,1.72f}){
            float x=side*4.18f;
            lights.push_back({{x,-.69f,z},LED_WARM,.94f,2.1f});
            bevel(m,x*.77f,-.61f,z,.49f,.43f,.43f,STEEL,CHARCOAL);
        }
        for(float z:{-3.88f,-4.97f}){
            lights.push_back({{side*2.28f,-.67f,z},z< -4?LED_WARM:LED_RED,.91f,2.7f});
        }
    }
    lights.push_back({{-4.20f,-.72f,-3.96f},LED_WARM,.92f,2.0f});
    return m;
}
struct RGB{float r,g,b;};
RGB unpack(uint16_t c){return {float(c>>11)*255/31,float((c>>5)&63)*255/63,float(c&31)*255/31};}
uint16_t pack(RGB c){auto v=[](float x){return unsigned(std::clamp(x,0.f,255.f));};return rgb(v(c.r),v(c.g),v(c.b));}
RGB mix(RGB a,RGB b,float t){return {a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t};}

struct Scene { Mesh solid,mask; size_t lamp_count; };
float texcoord(uint16_t c){return c==65535?1.f:(float(c)+.125f)/65535.f;}
void set_color(Face& f,uint16_t c){f.v0.tc.u=f.v1.tc.u=f.v2.tc.u=texcoord(c);}

Scene bake(Mesh mesh){
    Scene scene;
    scene.solid=std::move(mesh);
    scene.mask=scene.solid;
    scene.lamp_count=lights.size();
    // Per-face local illumination from actual model-space LED positions.
    // FENIX still handles transforms, clipping, depth and directional shading.
    for(size_t i=0;i<scene.solid.size();++i){
        auto& f=scene.solid[i];
        const int mat=std::clamp(int(f.v0.tc.u*(N_MATERIALS-1)),0,int(N_MATERIALS)-1);
        RGB color=unpack(palette[mat]);
        const RGB base=color;
        const V p=mul(add(add(f.v0.pos,f.v1.pos),f.v2.pos),1.f/3);
        if(mat<LED_CYAN){
            for(const auto& l:lights){
                const V d=sub(l.p,p);const float dist2=dot(d,d);
                if(dist2>l.radius*l.radius||dist2<.00001f)continue;
                const float dist=std::sqrt(dist2);
                const float cosine=std::max(0.f,dot(f.normal,d)/dist);
                const float falloff=1.f-dist/l.radius;
                const float power=l.power*falloff*falloff*(.12f+.88f*cosine)*.9f;
                RGB lc=unpack(palette[l.color]);
                color.r+=lc.r*power;color.g+=lc.g*power;color.b+=lc.b*power;
            }
        }
        set_color(f,pack(mat==FLOOR?base:color));
        set_color(scene.mask[i],mat>=LED_CYAN?palette[mat]:mat==FLOOR?pack({std::min(95.f,(color.r-base.r)*.80f),std::min(95.f,(color.g-base.g)*.80f),std::min(95.f,(color.b-base.b)*.80f)}):0);
    }
    return scene;
}

const std::vector<uint16_t>& full_palette(){
    static const std::vector<uint16_t> colors=[](){
        std::vector<uint16_t> a(65536);
        for(unsigned i=0;i<a.size();++i)a[i]=uint16_t(i);
        return a;
    }();
    return colors;
}

bool fenix_draw(const Mesh& mesh,std::vector<uint16_t>& pixels,int w,int h,float pitch,float yaw,float focal,const V offset,bool emissive){
    auto& colors=full_palette();
    fenix::texture_t texture{colors.data(),colors.size(),65536,1};
    fenix::model_t model{static_cast<uint32_t>(mesh.size()),mesh.data(),{}};
    model.trans.rotate={0,yaw,0};
    model.trans.translate=offset;
    fenix::camera_t cam;cam.pos={0,.18f,-16.f};cam.focal_length=focal;
    cam.pos={0,20*sinf(pitch),-20*cosf(pitch)};cam.rotate={pitch,0,0};
    fenix::config_t cfg;cfg.ambient=.47f;cfg.light={-1.f,1.45f,-.85f};cfg.flat_shading=!emissive;
    std::vector<float> z(size_t(w)*h);
    fenix::surface_t target{pixels.data(),pixels.size(),w,h,w};
    return fenix::fenix3d_render_model(cfg,target,model,&texture,cam,z.data(),z.size());

}
// A simple separable, low-resolution bloom pass. Only visible emissive pixels
// from the second FENIX pass contribute; hidden LEDs cannot shine through hulls.
void blur(std::vector<RGB>& p,int w,int h,int radius){
    std::vector<RGB> tmp(p.size());
    auto addc=[](RGB a,RGB b){return RGB{a.r+b.r,a.g+b.g,a.b+b.b};};
    auto subc=[](RGB a,RGB b){return RGB{a.r-b.r,a.g-b.g,a.b-b.b};};
    auto divc=[](RGB a,float d){return RGB{a.r/d,a.g/d,a.b/d};};
    const int count=2*radius+1;
    for(int y=0;y<h;++y){
        RGB sum{};
        for(int x=-radius;x<=radius;++x)sum=addc(sum,p[size_t(y)*w+std::clamp(x,0,w-1)]);
        for(int x=0;x<w;++x){
            tmp[size_t(y)*w+x]=divc(sum,count);
            sum=addc(subc(sum,p[size_t(y)*w+std::clamp(x-radius,0,w-1)]),p[size_t(y)*w+std::clamp(x+radius+1,0,w-1)]);
        }
    }
    for(int x=0;x<w;++x){
        RGB sum{};
        for(int y=-radius;y<=radius;++y)sum=addc(sum,tmp[size_t(std::clamp(y,0,h-1))*w+x]);
        for(int y=0;y<h;++y){
            p[size_t(y)*w+x]=divc(sum,count);
            sum=addc(subc(sum,tmp[size_t(std::clamp(y-radius,0,h-1))*w+x]),tmp[size_t(std::clamp(y+radius+1,0,h-1))*w+x]);
        }
    }
}

void composite(std::vector<uint16_t>& pixels,const std::vector<uint16_t>& mask,int w,int h){
    const int DS=4,bw=(w+DS-1)/DS,bh=(h+DS-1)/DS;
    std::vector<RGB> glow(size_t(bw)*bh);
    for(int by=0;by<bh;++by)for(int bx=0;bx<bw;++bx){
        RGB c{};
        for(int dy=0;dy<DS;++dy)for(int dx=0;dx<DS;++dx){
            int x=bx*DS+dx,y=by*DS+dy;if(x>=w||y>=h)continue;
            RGB n=unpack(mask[size_t(y)*w+x]);c.r=std::max(c.r,n.r);c.g=std::max(c.g,n.g);c.b=std::max(c.b,n.b);
        }
        glow[size_t(by)*bw+bx]=c;
    }
    const int rad=std::max(2,w/430);
    blur(glow,bw,bh,rad);blur(glow,bw,bh,rad);
    for(int y=0;y<h;++y){
        for(int x=0;x<w;++x){
            size_t i=size_t(y)*w+x;
            const RGB b=unpack(pixels[i]);
            RGB e=unpack(mask[i]);
            if(std::max({e.r,e.g,e.b})<100.f)e={0,0,0};
            const float xx=float(x)/DS,yy=float(y)/DS;
            int ix=int(xx),iy=int(yy),jx=std::min(ix+1,bw-1),jy=std::min(iy+1,bh-1);
            RGB g=mix(mix(glow[size_t(iy)*bw+ix],glow[size_t(iy)*bw+jx],xx-ix),
                     mix(glow[size_t(jy)*bw+ix],glow[size_t(jy)*bw+jx],xx-ix),yy-iy);
            auto out=[](float a,float light,float blur){return static_cast<unsigned char>(std::clamp(std::max(a,light)+blur*1.65f,0.f,255.f));};
            pixels[i]=rgb(out(b.r,e.r,g.r),out(b.g,e.g,g.g),out(b.b,e.b,g.b));
        }
    }
}

struct Camera {
    float pitch=.365f,yaw=-.93f,zoom=1.f;
    void change(float dx,float dy,float factor){
        if(!std::isfinite(dx)||!std::isfinite(dy)||!std::isfinite(factor)||factor<=0)return;
        pitch=std::clamp(pitch+dy*.006f,-1.55f,1.55f);
        yaw=std::remainder(yaw-dx*.006f,tau);
        zoom=std::clamp(zoom*factor,.45f,5.f);
    }
};
struct Viewer {
    Camera camera;
    Scene ship{};
    std::vector<uint16_t> image;
    Camera last;
    int width=0,height=0;
    bool draw(uint16_t* out,int w,int h,int stride){
        if(!out||w<1||h<1||stride<w)return false;
        if(ship.solid.empty())ship=bake(build_ship());
        if(w!=width||h!=height||last.pitch!=camera.pitch||last.yaw!=camera.yaw||last.zoom!=camera.zoom){
            const auto& c=camera;
            const float focal=116.f*c.zoom*std::min(1.f,float(w)/h);
            const V offset={1.35f*sinf(c.yaw),0,1.35f*cosf(c.yaw)};
            image.assign(size_t(w)*h,rgb(20,27,36));
            std::vector<uint16_t> mask(image.size(),0);
            if(!fenix_draw(ship.solid,image,w,h,c.pitch,c.yaw,focal,offset,false)||
               !fenix_draw(ship.mask,mask,w,h,c.pitch,c.yaw,focal,offset,true))return false;
            composite(image,mask,w,h);
            last=c;width=w;height=h;
        }
        for(int y=0;y<h;++y)std::copy_n(image.data()+size_t(y)*w,w,out+size_t(y)*stride);
        return true;
    }
};
}
