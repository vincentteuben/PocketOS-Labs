#include "../../src/apps/gravitom/physics.h"
#include "../../src/apps/gravitom/render.h"
#include "../../src/apps/gravitom/sound.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace gravitom;
int main(){
    Robot base;base.reset();assert(base.score==0);assert(Robot::floor_at(0,-.5f)==TOP);
    auto run=[](float yaw,float pitch,float force){
        Robot r;r.reset();r.launch(yaw,pitch,force);
        for(int i=0;i<1100&&r.running;++i){
            r.step();
            for(auto& n:r.nodes)assert(std::isfinite(n.p.x)&&std::isfinite(n.p.y)&&std::isfinite(n.p.z)&&n.p.y>=0);
            for(auto& l:r.links)if(l.visible)assert(std::abs(length(r.nodes[l.a].p-r.nodes[l.b].p)-l.distance)<.23f);
        }
        assert(r.finished&&r.hits>0&&r.score>0);return r;
    };
    auto a=run(0,.12f,.7f),b=run(0,.12f,.7f),c=run(.55f,-.3f,1);
    assert(a.score==b.score&&a.ticks==b.ticks&&a.nodes[0].p.z==b.nodes[0].p.z);
    assert(a.nodes[0].p.z!=c.nodes[0].p.z&&a.score!=c.score);
    assert(a.nodes[0].p.z>.2f); // actually leaves the top landing
    for(float yaw:{-.75f,-.3f,0.f,.3f,.75f})for(float pitch:{-.45f,.1f,.8f})run(yaw,pitch,.85f);
    // Reproduce the reported exploit at full power: a high diagonal arc
    // damages more joints yet never out-scores a real staircase descent.
    auto descent=run(0,.12f,1),arc=run(.78f,.85f,1);
    assert(arc.damaged>descent.damaged&&arc.stair_steps==0&&arc.score<=GROUND_SCORE_CAP);
    assert(descent.stair_steps>=3&&descent.score>arc.score*10);
    auto glancing=run(.78f,.12f,1);
    assert(glancing.stair_steps==1&&glancing.score<descent.score);
    Robot repeated;repeated.reset();
    repeated.record_contact(Head,20,0,{});
    const int first=repeated.score;
    for(int i=0;i<20;++i){repeated.nodes[Head].cooldown=0;repeated.record_contact(Head,20,0,{});}
    assert(repeated.score==first&&repeated.stair_hits==1&&repeated.stair_steps==1);
    for(int i=0;i<20;++i){repeated.nodes[Head].cooldown=0;repeated.record_contact(Head,80,-1,{});}
    assert(repeated.ground_score==GROUND_SCORE_CAP&&repeated.score==first+GROUND_SCORE_CAP);
    std::cout<<"Score exploit regression PASS: stair "<<descent.score<<" vs diagonal "<<arc.score<<" ("<<arc.damaged<<" damaged)"<<"\n";
    // All eight original PCM cues produce distinct non-clipping clips,
    // stereo frames and silence after their bounded duration.
    std::set<uint64_t> cue_hashes;
    std::array<int16_t,44100*2> clip{};
    for(auto cue:{Cue::Launch,Cue::Hit,Cue::Crack,Cue::Ooh,Cue::Ouch,Cue::Ah,Cue::Finale,Cue::Whoosh}){
        Sound sound;sound.play(cue);sound.render(clip.data(),44100);
        int peak=0;uint64_t hash=1469598103934665603ull;
        for(size_t i=0;i<clip.size();i+=2){
            assert(clip[i]==clip[i+1]);
            peak=std::max(peak,std::abs(int(clip[i])));
            hash=(hash^uint16_t(clip[i]))*1099511628211ull;
        }
        assert(peak>100&&peak<30000);
        for(size_t i=clip.size()-1000;i<clip.size();++i)assert(clip[i]==0);
        cue_hashes.insert(hash);
    }
    assert(cue_hashes.size()==8);
    std::cout<<"8 original PCM cues PASS\n";
    float max_stretch=0;
    int cases=0;
    for(int y=-8;y<=8;++y)for(int p=-5;p<=8;++p)for(float f:{.1f,.4f,.7f,1.f}){
        Robot r;r.reset();r.launch(y*.095f,p*.1f,f);
        for(int i=0;i<1100&&r.running;++i){
            r.step();
            for(auto& n:r.nodes)assert(std::isfinite(n.p.x)&&std::isfinite(n.p.y)&&std::isfinite(n.p.z));
            for(auto& l:r.links)if(l.visible)
                max_stretch=std::max(max_stretch,std::abs(length(r.nodes[l.a].p-r.nodes[l.b].p)-l.distance));
        }
        assert(r.finished&&r.ground_score<=GROUND_SCORE_CAP);
        assert(r.score==r.ground_score+r.stair_score);
        if(r.stair_steps==0)assert(r.score<=GROUND_SCORE_CAP);
        assert(r.stair_hits<=Count*STEPS&&r.stair_steps<=STEPS);
        ++cases;
    }
    assert(max_stretch<.08f);
    std::cout<<cases<<" launch stress cases: max articulation stretch "<<max_stretch<<" m\n";
    // The user drags the tail, not the invisible launch vector.
    float yaw=0,pitch=.12f;
    const auto view=aim_view();
    const V z=unit(view.at-view.eye),x=unit(cross({0,1,0},z)),y=cross(z,x);
    auto screen_tail=[&](float a,float b){
        V d=base.nodes[Chest].p-Robot::direction(a,b)*1.84f-view.eye;
        return V{dot(d,x)/dot(d,z),-dot(d,y)/dot(d,z),0};
    };
    V old=screen_tail(yaw,pitch);
    drag_arrow(yaw,pitch,35,25);
    V moved=screen_tail(yaw,pitch);
    assert(yaw<0&&pitch>.12f&&moved.x>old.x&&moved.y>old.y);
    drag_arrow(yaw,pitch,-35,-25);
    assert(std::abs(yaw)<.00001f&&std::abs(pitch-.12f)<.00001f);
    View result=result_view(a);
    auto cinematic=cinema_result_view(a,1);
    assert(length(cinematic.at-result.at)<.001f&&length(cinematic.eye-result.eye)>.2f);
    assert(length(tracking_view(arc).at-overview_view().at)>.2f);
    assert(length(result.at-a.nodes[Pelvis].p)<2.f);
    for(const auto& n:a.nodes)assert(length(n.p-result.at)<length(result.eye-result.at)*.5f);
    View beginning=return_view(result,0),end=return_view(result,1);
    assert(length(beginning.eye-result.eye)<.00001f);
    const auto overview=overview_view();
    assert(length(end.eye-overview.eye)<.00001f&&length(end.at-overview.at)<.00001f);
    // FENIX perspective, normalized to viewport height. All stair corners and
    // the whole standing dummy must fit with room above/below in the overview.
    const V oz=unit(overview.at-overview.eye),ox=unit(cross({0,1,0},oz)),oy=cross(oz,ox);
    const auto visible=[&](V point){
        V q=point-overview.eye;
        assert(dot(q,oz)>.05f);
        float f=.5f*overview.focal/36.f;
        assert(std::abs(f*dot(q,oy)/dot(q,oz))<.43f);
        assert(std::abs(f*dot(q,ox)/dot(q,oz))<.80f);
    };
    for(float side:{-HALF_WIDTH,HALF_WIDTH}){
        visible({side,0,-2});visible({side,TOP,-2});visible({side,0,STEPS*RUN});
        for(int i=0;i<STEPS;++i){
            visible({side,TOP-i*RISE,i*RUN});
            visible({side,TOP-(i+1)*RISE,(i+1)*RUN});
        }
    }
    for(const auto& n:base.nodes)for(float sx:{-1.f,1.f})for(float sy:{-1.f,1.f})for(float sz:{-1.f,1.f})
        visible(n.p+V{sx,sy,sz}*(n.radius*1.06f));
    auto middle=return_view(result,.5f);
    assert(length(middle.eye-beginning.eye)>.5f&&length(middle.eye-end.eye)>.5f);
    Renderer renderer;
    std::vector<uint16_t> image(640*360);
    assert(renderer.draw(image.data(),640,360,640,base,overview_view(),0,.12f,false,false));
    assert(std::set<uint16_t>(image.begin(),image.end()).size()>12);
    auto light=image;
    assert(renderer.draw(image.data(),640,360,640,base,aim_view(),.4f,.1f,true,true));
    assert(image!=light);
    assert(renderer.draw(image.data(),640,360,640,a,result,0,0,false,true));
    std::cout<<"GRAVITOM physics/FENIX FAST PASS; deterministic score "<<a.score<<", impacts "<<a.hits<<", final Z "<<a.nodes[0].p.z<<"\n";
}
