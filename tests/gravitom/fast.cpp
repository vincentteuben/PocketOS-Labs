#include "../../src/apps/gravitom/physics.h"
#include "../../src/apps/gravitom/render.h"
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
        assert(r.finished);++cases;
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
    assert(length(result.at-a.nodes[Pelvis].p)<2.f);
    for(const auto& n:a.nodes)assert(length(n.p-result.at)<length(result.eye-result.at)*.5f);
    View beginning=return_view(result,0),end=return_view(result,1);
    assert(length(beginning.eye-result.eye)<.00001f);
    assert(length(end.eye-view.eye)<.00001f&&length(end.at-view.at)<.00001f);
    auto middle=return_view(result,.5f);
    assert(length(middle.eye-beginning.eye)>.5f&&length(middle.eye-end.eye)>.5f);
    Renderer renderer;
    std::vector<uint16_t> image(640*360);
    assert(renderer.draw(image.data(),640,360,640,base,overview_view(),0,.12f,true,false));
    assert(std::set<uint16_t>(image.begin(),image.end()).size()>12);
    auto light=image;
    assert(renderer.draw(image.data(),640,360,640,base,aim_view(),.4f,.1f,true,true));
    assert(image!=light);
    assert(renderer.draw(image.data(),640,360,640,a,result,0,0,false,true));
    std::cout<<"GRAVITOM physics/FENIX FAST PASS; deterministic score "<<a.score<<", impacts "<<a.hits<<", final Z "<<a.nodes[0].p.z<<"\n";
}
