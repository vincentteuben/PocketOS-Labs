// GRAVITOM - deterministic articulated test robot, world units in metres.
#pragma once

// Includes
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace gravitom {
struct V {
    float x=0,y=0,z=0;
    V operator+(V b) const { return {x+b.x,y+b.y,z+b.z}; }
    V operator-(V b) const { return {x-b.x,y-b.y,z-b.z}; }
    V operator*(float s) const { return {x*s,y*s,z*s}; }
    V& operator+=(V b) { return *this=*this+b; }
};
inline float dot(V a,V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline V cross(V a,V b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
inline float length(V a) { return std::sqrt(dot(a,a)); }
inline V unit(V a) { return a*(1.f/std::max(.00001f,length(a))); }

constexpr int STEPS=12;
constexpr float RISE=.30f, RUN=.55f, TOP=STEPS*RISE, HALF_WIDTH=1.65f;
constexpr float DT=1.f/120;
enum Part { Pelvis, Chest, Head, LShoulder,RShoulder,LElbow,RElbow,LHand,RHand,LKnee,RKnee,LFoot,RFoot, Count };
struct Node { V p, old; float radius; float cooldown=0, damage=0; };
struct Link { int a,b; float distance; bool visible; float radius; };
struct Impact { V p; float force=0; };

class Robot {
public:
    std::array<Node,Count> nodes{};
    std::array<Link,22> links{};
    int score=0, hits=0, damaged=0, ticks=0;
    bool running=false, finished=false;
    Impact impact{};

    void reset() {
        const V p[Count]={{0,1.02f,-.58f},{0,1.53f,-.58f},{0,1.95f,-.58f},
            {-.32f,1.57f,-.58f},{.32f,1.57f,-.58f},{-.43f,1.19f,-.58f},{.43f,1.19f,-.58f},
            {-.44f,.83f,-.56f},{.44f,.83f,-.56f},{-.19f,.60f,-.58f},{.19f,.60f,-.58f},
            {-.19f,.16f,-.53f},{.19f,.16f,-.53f}};
        const float r[Count]={.23f,.25f,.22f,.13f,.13f,.12f,.12f,.12f,.12f,.13f,.13f,.16f,.16f};
        for(int i=0;i<Count;++i) { V q=p[i]+V{0,TOP,0}; nodes[i]={q,q,r[i]}; }
        const int edges[22][2]={{0,1},{1,2},{1,3},{1,4},{3,5},{4,6},{5,7},{6,8},{0,9},{0,10},{9,11},{10,12},
            {3,4},{0,3},{0,4},{2,3},{2,4},{1,9},{1,10},{0,11},{0,12},{9,10}};
        for(int i=0;i<22;++i) {
            int a=edges[i][0],b=edges[i][1];
            links[i]={a,b,length(nodes[a].p-nodes[b].p),i<12,i==0?.23f:i==1?.11f:.115f};
        }
        score=hits=damaged=ticks=0; running=finished=false; impact={};
    }

    static V direction(float yaw,float pitch) {
        return {std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch)};
    }
    void launch(float yaw,float pitch,float force) {
        if(running||finished)return;
        V v=direction(yaw,pitch)*(2.2f+force*5.6f);
        for(int i=0;i<Count;++i) {
            const float scale=i==Chest?1.5f:i==Head?1.25f:.60f;
            nodes[i].old=nodes[i].p-v*(DT*scale);
        }
        running=true;
    }
    static float floor_at(float x,float z) {
        if(std::abs(x)>HALF_WIDTH||z<-2.0f||z>=STEPS*RUN)return 0;
        if(z<0)return TOP;
        return TOP-(int(z/RUN)+1)*RISE;
    }

    void step() {
        impact={};
        if(!running)return;
        ++ticks;
        for(auto& n:nodes) {
            n.cooldown=std::max(0.f,n.cooldown-DT);
            V velocity=(n.p-n.old)*.997f;
            n.old=n.p;
            n.p+=velocity+V{0,-9.81f*DT*DT,0};
        }
        // Distance constraints keep each rigid segment attached. The cross braces
        // stabilise the torso; limb bend remains intentionally compliant.
        for(int iteration=0;iteration<24;++iteration) {
            for(unsigned k=0;k<links.size();++k) {
                auto l=links[k]; auto& a=nodes[l.a]; auto& b=nodes[l.b];
                V d=b.p-a.p; float dist=length(d);
                if(dist<.00001f)continue;
                // The long limb braces are upper limits, not fixed joints.
                if(k>=17 && dist<l.distance)continue;
                V q=d*((dist-l.distance)/dist*(k>=17?.20f:.48f));
                a.p+=q; b.p+=q*(-1);
            }
            for(auto& n:nodes) {
                // A sphere collides with real 3D step boxes. In contrast to a
                // heightfield, approaching the side of a tall step cannot
                // teleport a limb onto the top of the staircase.
                auto contact=[&](V normal,float penetration){
                    if(penetration<=0)return;
                    V displacement=n.p-n.old;
                    float speed=std::max(0.f,-dot(displacement,normal)/DT);
                    n.p+=normal*penetration;
                    if(speed>0){
                        V tangent=displacement-normal*dot(displacement,normal);
                        V outgoing=tangent*.78f+normal*(speed*DT*.20f);
                        n.old=n.p-outgoing;
                        if(speed>1.3f && n.cooldown<=0){
                            n.cooldown=.18f;
                            float energy=speed*speed;
                            score+=int(energy*7); ++hits;
                            float before=n.damage;
                            n.damage+=energy;
                            if(before<28 && n.damage>=28){++damaged;score+=120;}
                            if(speed>impact.force)impact={n.p,speed};
                        }
                    }else n.old+=normal*penetration;
                };
                if(n.p.y<n.radius)contact({0,1,0},n.radius-n.p.y);
                auto block=[&](float lo,float hi,float top){
                    if(n.p.z+n.radius<lo||n.p.z-n.radius>hi||
                       std::abs(n.p.x)>HALF_WIDTH+n.radius||n.p.y>top+n.radius)return;
                    V q{std::clamp(n.p.x,-HALF_WIDTH,HALF_WIDTH),
                        std::clamp(n.p.y,0.f,top),std::clamp(n.p.z,lo,hi)};
                    V delta=n.p-q;float dist=length(delta);
                    if(dist>=n.radius)return;
                    if(dist>.00001f){contact(delta*(1.f/dist),n.radius-dist);return;}
                    // In the solid: choose the nearest exterior face. Bottom
                    // is excluded because the ground already supports it.
                    const float depths[]={top-n.p.y,n.p.x+HALF_WIDTH,HALF_WIDTH-n.p.x,n.p.z-lo,hi-n.p.z};
                    const V normals[]={{0,1,0},{-1,0,0},{1,0,0},{0,0,-1},{0,0,1}};
                    int face=0;
                    for(int i=1;i<5;++i)if(depths[i]<depths[face])face=i;
                    contact(normals[face],n.radius+depths[face]);
                };
                block(-2,0,TOP);
                for(int i=0;i<STEPS-1;++i)block(i*RUN,(i+1)*RUN,TOP-(i+1)*RISE);
            }
        }
        float motion=0;
        for(auto& n:nodes)motion+=length(n.p-n.old);
        if(ticks>=120*9 || (ticks>120*3 && motion<.008f)) { running=false; finished=true; }
    }
};
}
