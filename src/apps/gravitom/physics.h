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
        for(int iteration=0;iteration<9;++iteration) {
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
                // Sphere against tread, riser and side edges. Swept sampling of
                // the horizontal footprint avoids dropping through stair noses.
                float floor=0;
                for(float dx:{-n.radius*.7f,0.f,n.radius*.7f})
                    for(float dz:{-n.radius*.7f,0.f,n.radius*.7f})
                        floor=std::max(floor,floor_at(n.p.x+dx,n.p.z+dz));
                float min_y=floor+n.radius;
                if(n.p.y>=min_y)continue;
                float speed=std::max(0.f,(n.old.y-n.p.y)/DT);
                n.p.y=min_y;
                if(iteration==0 || n.old.y>min_y+.015f) {
                    V d=n.p-n.old;
                    n.old={n.p.x-d.x*.78f,n.p.y+speed*DT*.20f,n.p.z-d.z*.78f};
                    if(speed>1.3f && n.cooldown<=0) {
                        n.cooldown=.18f;
                        float energy=speed*speed;
                        score+=int(energy*7); ++hits;
                        float before=n.damage;
                        n.damage+=energy;
                        if(before<28 && n.damage>=28) { ++damaged; score+=120; }
                        if(speed>impact.force)impact={n.p,speed};
                    }
                }
            }
        }
        float motion=0;
        for(auto& n:nodes)motion+=length(n.p-n.old);
        if(ticks>=120*9 || (ticks>120*3 && motion<.008f)) { running=false; finished=true; }
    }
};
}
