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
constexpr float SPIN_GAIN=3.f, MAX_SPIN=35.f;
constexpr float LAUNCH_BASE=2.1f, LAUNCH_POWER=3.3f;
constexpr float TANGENT_KEEP=.99f, RESTITUTION=.72f;
constexpr float BREAK_DAMAGE=28;
constexpr int GROUND_SCORE_CAP=120;
enum Part { Pelvis, Chest, Head, LShoulder,RShoulder,LElbow,RElbow,LHand,RHand,LKnee,RKnee,LFoot,RFoot, Count };
// The six body regions, with independent left/right limb targets.
enum Target { TargetHead, TargetNeck, TargetTorso, TargetLArm, TargetRArm,
              TargetLLeg, TargetRLeg, TargetLFoot, TargetRFoot, TargetCount };
inline const char* target_name(Target t){
    const char* names[]={"HEAD","NECK","TORSO","LEFT ARM","RIGHT ARM","LEFT LEG","RIGHT LEG","LEFT FOOT","RIGHT FOOT"};
    return names[int(t)];
}
struct Node { V p, old; float radius; float cooldown=0, damage=0, stair_damage=0; uint16_t stair_mask=0; };
struct Link { int a,b; float distance; bool visible; float radius; };
struct Impact { V p; float force=0; int part=-1; bool stair=false, fracture=false; };

class Robot {
public:
    std::array<Node,Count> nodes{};
    std::array<Link,22> links{};
    int score=0, hits=0, damaged=0, ticks=0;
    int stair_hits=0, stair_steps=0, stair_breaks=0, stair_score=0, ground_score=0;
    uint16_t stair_mask=0;
    bool running=false, finished=false;
    int flips=0;
    float tumble=0, previous_axis=0, fold=0;
    Target launched_target=TargetTorso;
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
        score=hits=damaged=ticks=stair_hits=stair_steps=stair_breaks=stair_score=ground_score=0;
        stair_mask=0; running=finished=false; impact={};
        flips=0;tumble=previous_axis=fold=0;launched_target=TargetTorso;
    }

    static V direction(float yaw,float pitch) {
        return {std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch)};
    }
    V target_point(Target target) const {
        switch(target){
            case TargetHead:return nodes[Head].p;
            case TargetNeck:return (nodes[Chest].p+nodes[Head].p)*.5f;
            case TargetTorso:return nodes[Chest].p*.62f+nodes[Pelvis].p*.38f;
            case TargetLArm:return (nodes[LShoulder].p+nodes[LElbow].p)*.5f;
            case TargetRArm:return (nodes[RShoulder].p+nodes[RElbow].p)*.5f;
            case TargetLLeg:return nodes[LKnee].p;
            case TargetRLeg:return nodes[RKnee].p;
            case TargetLFoot:return nodes[LFoot].p;
            case TargetRFoot:return nodes[RFoot].p;
            default:return nodes[Chest].p;
        }
    }
    void launch(float yaw,float pitch,float force,Target target=TargetTorso) {
        if(running||finished)return;
        launched_target=target;
        V v=direction(yaw,pitch)*(LAUNCH_BASE+force*LAUNCH_POWER);
        V center{};
        for(const auto& n:nodes)center+=n.p*(1.f/Count);
        // Equal-mass inertia around the initial body centre. Moving the
        // impact point changes the angular impulse, not the score directly.
        V inertia{};
        for(const auto& n:nodes){V r=n.p-center;inertia+=V{r.y*r.y+r.z*r.z,r.x*r.x+r.z*r.z,r.x*r.x+r.y*r.y}*(1.f/Count);}
        V torque=cross(target_point(target)-center,v);
        V spin{torque.x/std::max(.08f,inertia.x),torque.y/std::max(.08f,inertia.y),torque.z/std::max(.08f,inertia.z)};
        spin=spin*SPIN_GAIN;
        float speed=length(spin);if(speed>MAX_SPIN)spin=spin*(MAX_SPIN/speed);
        fold=std::clamp((length(spin)-5.f)/14.f,0.f,.85f);
        for(auto& n:nodes)n.old=n.p-(v+cross(spin,n.p-center))*DT;
        running=true;
    }
    static float floor_at(float x,float z) {
        if(std::abs(x)>HALF_WIDTH||z<-2.0f||z>=STEPS*RUN)return 0;
        if(z<0)return TOP;
        return TOP-(int(z/RUN)+1)*RISE;
    }

    // A qualified stair impact is a top/riser contact with a real numbered
    // step. Landing on the floor, landing platform or outer side earns a
    // small capped consolation score, never the main reward.
    void record_contact(int part,float speed,int stair,V point) {
        auto& n=nodes[part];
        if(speed<=1.3f||n.cooldown>0)return;
        n.cooldown=.18f;
        ++hits;
        const float energy=speed*speed;
        const bool fracture=n.damage<BREAK_DAMAGE&&n.damage+energy>=BREAK_DAMAGE;
        n.damage+=energy;
        if(fracture)++damaged;
        const bool qualified=stair>=0&&stair<STEPS;
        if(qualified){
            const auto bit=uint16_t(1u<<stair);
            // One scoring contact per body part per step prevents farming
            // the same edge with constraint jitter or repeated bouncing.
            if(!(n.stair_mask&bit)){
                n.stair_mask|=bit;
                ++stair_hits;
                stair_score+=65+int(std::min(energy,35.f)*4);
                if(!(stair_mask&bit)){stair_mask|=bit;++stair_steps;stair_score+=180;}
                const float before=n.stair_damage;
                n.stair_damage+=energy;
                if(before<BREAK_DAMAGE&&n.stair_damage>=BREAK_DAMAGE){++stair_breaks;stair_score+=200;}
            }
        }else ground_score=std::min(GROUND_SCORE_CAP,ground_score+int(std::min(energy,25.f)*2));
        score=stair_score+ground_score;
        // Never lose a fracture event to an incidental stronger impact in
        // the same tick. The visual/sound feedback is cosmetic only.
        if(impact.part<0||(fracture&&!impact.fracture)||(fracture==impact.fracture&&speed>impact.force))
            impact={point,speed,part,qualified,fracture};
    }

    void step() {
        impact={};
        if(!running)return;
        ++ticks;
        for(auto& n:nodes) {
            n.cooldown=std::max(0.f,n.cooldown-DT);
            V velocity=(n.p-n.old)*.9994f;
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
                // Soft hip/knee fold under rapid rotation. Shorter upper
                // limits let the limbs tuck into a roll without shrinking
                // any visible rigid bone. The bias relaxes as the robot stops.
                float limit=l.distance*(k>=17&&k<=20?1-.40f*fold:1.f);
                if(k>=17 && dist<limit)continue;
                V q=d*((dist-limit)/dist*(k>=17?.13f:.48f));
                a.p+=q; b.p+=q*(-1);
            }
            for(auto& n:nodes) {
                // A sphere collides with real 3D step boxes. In contrast to a
                // heightfield, approaching the side of a tall step cannot
                // teleport a limb onto the top of the staircase.
                auto contact=[&](V normal,float penetration,int stair=-1){
                    if(penetration<=0)return;
                    V displacement=n.p-n.old;
                    float speed=std::max(0.f,-dot(displacement,normal)/DT);
                    n.p+=normal*penetration;
                    if(speed>0){
                        V tangent=displacement-normal*dot(displacement,normal);
                        const bool arena_floor=stair<0&&n.p.y<.6f;
                        V outgoing=tangent*(arena_floor?.985f:TANGENT_KEEP)+normal*(speed*DT*(speed>1.3f?(arena_floor?.65f:RESTITUTION):0.f));
                        n.old=n.p-outgoing;
                        // An outer side-wall hit is not a stair descent.
                        if(std::abs(normal.x)>.65f)stair=-1;
                        record_contact(int(&n-nodes.data()),speed,stair,n.p-normal*n.radius);
                    }else n.old+=normal*penetration;
                };
                if(n.p.y<n.radius)contact({0,1,0},n.radius-n.p.y);
                auto block=[&](float lo,float hi,float top,int stair=-1){
                    if(n.p.z+n.radius<lo||n.p.z-n.radius>hi||
                       std::abs(n.p.x)>HALF_WIDTH+n.radius||n.p.y>top+n.radius)return;
                    V q{std::clamp(n.p.x,-HALF_WIDTH,HALF_WIDTH),
                        std::clamp(n.p.y,0.f,top),std::clamp(n.p.z,lo,hi)};
                    V delta=n.p-q;float dist=length(delta);
                    if(dist>=n.radius)return;
                    if(dist>.00001f){contact(delta*(1.f/dist),n.radius-dist,stair);return;}
                    // In the solid: choose the nearest exterior face. Bottom
                    // is excluded because the ground already supports it.
                    const float depths[]={top-n.p.y,n.p.x+HALF_WIDTH,HALF_WIDTH-n.p.x,n.p.z-lo,hi-n.p.z};
                    const V normals[]={{0,1,0},{-1,0,0},{1,0,0},{0,0,-1},{0,0,1}};
                    int face=0;
                    for(int i=1;i<5;++i)if(depths[i]<depths[face])face=i;
                    contact(normals[face],n.radius+depths[face],stair);
                };
                block(-2,0,TOP);
                for(int i=0;i<STEPS-1;++i)block(i*RUN,(i+1)*RUN,TOP-(i+1)*RISE,i);
            }
        }
        // Measure complete somersaults from the actual head-to-pelvis axis,
        // not animation time, hit count or points. Ignore side-on degeneracy.
        V axis=nodes[Head].p-nodes[Pelvis].p;
        if(axis.y*axis.y+axis.z*axis.z>.20f){
            float angle=std::atan2(axis.z,axis.y);
            float rotation=std::remainder(angle-previous_axis,6.28318530718f);
            tumble+=rotation;
            const float target_fold=std::clamp((std::abs(rotation)/DT-2.5f)/12.f,0.f,.85f);
            fold+=std::clamp(target_fold-fold,-DT*1.6f,DT*5.f);
            previous_axis=angle;
            flips=std::max(flips,int(std::abs(tumble)/6.28318530718f));
        }
        float motion=0;
        for(auto& n:nodes)motion+=length(n.p-n.old);
        if(ticks>=120*9 || (ticks>120*3 && motion<.008f)) { running=false; finished=true; }
    }
};
}
