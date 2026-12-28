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
    Renderer renderer;
    std::vector<uint16_t> image(640*360);
    assert(renderer.draw(image.data(),640,360,640,base,0,0,.12f,true,false));
    assert(std::set<uint16_t>(image.begin(),image.end()).size()>12);
    auto light=image;
    assert(renderer.draw(image.data(),640,360,640,base,1,.4f,.1f,true,true));
    assert(image!=light);
    assert(renderer.draw(image.data(),640,360,640,a,0,0,0,false,true));
    std::cout<<"GRAVITOM physics/FENIX FAST PASS; deterministic score "<<a.score<<", impacts "<<a.hits<<", final Z "<<a.nodes[0].p.z<<"\n";
}
