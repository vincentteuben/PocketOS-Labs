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
    assert(arc.stair_steps==0&&arc.score<=GROUND_SCORE_CAP);
    assert(descent.stair_steps>=3&&descent.score>arc.score*10);
    auto glancing=run(.78f,.12f,1);
    assert(glancing.stair_steps<=1&&glancing.score<descent.score);
    Robot repeated;repeated.reset();
    repeated.record_contact(Head,20,0,{});
    const int first=repeated.score;
    for(int i=0;i<20;++i){repeated.nodes[Head].cooldown=0;repeated.record_contact(Head,20,0,{});}
    assert(repeated.score==first&&repeated.stair_hits==1&&repeated.stair_steps==1);
    for(int i=0;i<20;++i){repeated.nodes[Head].cooldown=0;repeated.record_contact(Head,80,-1,{});}
    assert(repeated.ground_score==GROUND_SCORE_CAP&&repeated.score==first+GROUND_SCORE_CAP);
    std::cout<<"Score exploit regression PASS: stair "<<descent.score<<" vs diagonal "<<arc.score<<" ("<<arc.damaged<<" damaged)"<<"\n";
    // All eleven original PCM cues produce distinct non-clipping clips,
    // stereo frames and silence after their bounded duration.
    // Every embedded sample is bounded, bipolar and click-free at its endpoints.
    auto sample_ok=[](const auto& clip){
        assert(clip.size()>2000&&clip.size()<22050&&clip.front()==0&&clip.back()==0);
        auto bounds=std::minmax_element(clip.begin(),clip.end());
        assert(*bounds.first<-30&&*bounds.second>30&&*bounds.first>=-115&&*bounds.second<=115);
    };
    sample_ok(foley::AIR);sample_ok(foley::THUD);sample_ok(foley::CLANG);
    sample_ok(foley::SNAP);sample_ok(foley::GASP);sample_ok(foley::GRUNT);
    std::set<uint64_t> cue_hashes;
    std::array<int16_t,44100*3*2> clip{};
    for(auto cue:{Cue::Launch,Cue::Hit,Cue::Crack,Cue::Ooh,Cue::Ouch,Cue::Ah,Cue::Finale,Cue::Whoosh,Cue::Charge,Cue::Step,Cue::Record}){
        Sound sound(false);sound.play(cue);sound.render(clip.data(),44100*3);
        int peak=0;uint64_t hash=1469598103934665603ull;
        for(size_t i=0;i<clip.size();i+=2){
            assert(clip[i]==clip[i+1]);
            peak=std::max(peak,std::abs(int(clip[i])));
            hash=(hash^uint16_t(clip[i]))*1099511628211ull;
        }
        assert(peak>100&&peak<30000);
        for(size_t i=clip.size()-1000;i<clip.size();++i)assert(clip[i]==0);
        if(cue==Cue::Record){
            double energy=0;
            for(size_t i=44100*2;i<44100*3;i+=2)energy+=double(clip[i])*clip[i];
            assert(peak>17000&&std::sqrt(energy/22050)>1800);
        }
        cue_hashes.insert(hash);
    }
    assert(cue_hashes.size()==11);
    std::cout<<"11 distinct sampled/synthesized PCM cues PASS\n";
    // The soundtrack runs its complete 16-bar loop, separately from any
    // impact cues; validate clock wrap, stereo melody and sustained rhythm.
    Music music;
    float l=0,r=0,peak_music=0;
    unsigned stereo=0;double quiet=0,loud=0;
    for(int i=0;i<Music::LOOP_FRAMES;++i){
        auto mood=i<Music::LOOP_FRAMES/2?MusicScene::Arena:MusicScene::Action;
        music.next(mood,l,r);
        assert(std::isfinite(l)&&std::isfinite(r));
        peak_music=std::max(peak_music,std::max(std::abs(l),std::abs(r)));
        stereo+=std::abs(l-r)>.001f;
        (i<Music::LOOP_FRAMES/2?quiet:loud)+=l*l+r*r;
    }
    assert(music.position()==0&&peak_music<1.f&&peak_music>.1f);
    assert(stereo>Music::LOOP_FRAMES/10&&loud>quiet*1.6);
    // Mix a burst with the soundtrack: compared to isolated cue and bed,
    // a loud impact must actually duck the latter without clipping.
    Sound bed,impact_mix,effect_only(false);
    impact_mix.set_scene(MusicScene::Action);bed.set_scene(MusicScene::Action);
    impact_mix.play(Cue::Hit,1);effect_only.play(Cue::Hit,1);
    std::array<int16_t,4096*2> bpcm{},mpcm{},epcm{};
    bed.render(bpcm.data(),4096);impact_mix.render(mpcm.data(),4096);effect_only.render(epcm.data(),4096);
    auto unlimit=[](int16_t sample){float x=sample/30000.f;return x/(1-std::abs(x));};
    double bed_power=0,residual=0;
    for(size_t i=256;i<mpcm.size();++i){
        assert(std::abs(int(mpcm[i]))<30000);
        const float b=unlimit(bpcm[i]),actual=unlimit(mpcm[i])-unlimit(epcm[i]);
        bed_power+=b*b;residual+=actual*actual;
    }
    assert(residual<bed_power*.6&&residual>bed_power*.02);
    std::cout<<"SHOWTIME original 16-bar soundtrack / stereo / adaptive energy / impact ducking PASS\n";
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
    // Every projected target resolves to the same body region. Outside the
    // dummy, leave the last selected point unchanged.
    for(int i=0;i<TargetCount;++i){
        V hit=screen_point(target_view(),base.target_point(Target(i)),1280,582);
        assert(pick_target(base,target_view(),1280,582,hit.x,hit.y,TargetTorso)==Target(i));
        View v=angle_view(base.target_point(Target(i)));
        for(float yaw:{-.78f,0.f,.78f})for(float pitch:{-.5f,.12f,.85f}){
            V tip=screen_point(v,base.target_point(Target(i)),1280,582);
            V tail=screen_point(v,base.target_point(Target(i))-Robot::direction(yaw,pitch)*1.84f,1280,582);
            assert(tip.y>0&&tip.y<582&&tail.y>0&&tail.y<582&&tail.x>0&&tail.x<1280);
        }
    }
    assert(pick_target(base,target_view(),1280,582,0,0,TargetNeck)==TargetNeck);
    std::cout<<"Nine touch target projections and target-specific arrow framing PASS\n";
    // Distinct impact points alter actual linear/angular impulse & travel.
    std::set<int> outcomes;
    for(int i=0;i<TargetCount;++i){
        Robot r;r.reset();r.launch(0,.12f,.75f,Target(i));
        assert(r.launched_target==Target(i));
        while(r.running)r.step();
        outcomes.insert(r.score);assert(r.ground_score<=GROUND_SCORE_CAP);
    }
    assert(outcomes.size()>=5);
    // A real three-revolution descent, not a canned animation or points bonus.
    auto triple=run(.1f,0.f,.85f);
    assert(triple.flips>=3&&triple.stair_steps>=3);
    std::cout<<"Three-flip descent PASS: "<<triple.flips<<" flips / "<<triple.stair_steps<<" stairs / "<<triple.score<<" points\n";
    for(int t=0;t<TargetCount;++t)for(float y:{-.7f,0.f,.7f})
        for(float p:{-.5f,.12f,.85f})for(float f:{.1f,.55f,1.f}){
            Robot r;r.reset();r.launch(y,p,f,Target(t));
            while(r.running){
                r.step();
                for(auto& n:r.nodes)assert(std::isfinite(n.p.x)&&std::isfinite(n.p.y)&&std::isfinite(n.p.z));
                for(auto& l:r.links)if(l.visible)
                    max_stretch=std::max(max_stretch,std::abs(length(r.nodes[l.a].p-r.nodes[l.b].p)-l.distance));
            }
            assert(r.finished&&r.ground_score<=GROUND_SCORE_CAP);
            assert(r.score==r.ground_score+r.stair_score);
            if(!r.stair_steps)assert(r.score<=GROUND_SCORE_CAP);
        }
    assert(max_stretch<.08f);
    std::cout<<"243 impact-specific stress cases PASS: max stretch "<<max_stretch<<" m\n";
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
    // the whole standing dummy and the complete ARENA V2 rim must fit.
    const V oz=unit(overview.at-overview.eye),ox=unit(cross({0,1,0},oz)),oy=cross(oz,ox);
    const auto visible=[&](V point){
        V q=point-overview.eye;
        assert(dot(q,oz)>.05f);
        float f=.5f*overview.focal/36.f;
        assert(std::abs(f*dot(q,oy)/dot(q,oz))<.495f);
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
    for(int k=0;k<360;++k)for(float h:{-.54f,.69f}){
        const float angle=k*TAU/360;
        visible({ARENA_RADIUS*std::cos(angle),h,ARENA_CENTER_Z+ARENA_RADIUS*std::sin(angle)});
    }
    // 72 orbit headings at three elevations: whole rim and dummy stay in frame.
    OverviewOrbit orbit_control;
    assert(length(orbit_control.view().eye-overview.eye)<.00001f);
    V fixed=overview.at+unit(V{overview.eye.x,0,overview.eye.z-overview.at.z})*4.f;
    auto project=[](View v,V p){V z=unit(v.at-v.eye),x=unit(cross({0,1,0},z)),y=cross(z,x),q=p-v.eye;
        return V{v.focal/72*dot(q,x)/dot(q,z),-v.focal/72*dot(q,y)/dot(q,z),0};};
    orbit_control.drag(50,0);
    assert(project(orbit_control.view(),fixed).x>project(overview,fixed).x);
    orbit_control.drag(-50,25);
    assert(project(orbit_control.view(),fixed).y>project(overview,fixed).y);
    orbit_control.drag(100000,100000);assert(std::abs(orbit_control.yaw)<=TAU*.5f&&orbit_control.tilt<=.27f);
    orbit_control.drag(-100000,-100000);assert(std::abs(orbit_control.yaw)<=TAU*.5f&&orbit_control.tilt>=-.15f);
    for(int k=0;k<72;++k)for(float tilt:{-.15f,0.f,.27f}){
        OverviewOrbit o{(k-36)*TAU/72,tilt};View v=o.view();
        auto fit=[&](V p){V q=project(v,p);assert(std::abs(q.x)<.80f&&std::abs(q.y)<.495f);};
        for(int i=0;i<360;++i)for(float h:{-.54f,.69f})fit({ARENA_RADIUS*std::cos(i*TAU/360),h,ARENA_CENTER_Z+ARENA_RADIUS*std::sin(i*TAU/360)});
        for(const auto& n:base.nodes)fit(n.p+V{0,n.radius,0});
        assert(length(aim_flight(0,v).eye-v.eye)<.0001f);
        assert(length(aim_flight(1,v).eye-aim_view().eye)<.0001f);
        assert(length(return_view(result,1,v).eye-v.eye)<.0001f);
    }
    std::cout<<"OVERVIEW orbit 216 camera compositions / drag axes / wrap / clamp / flight endpoints PASS\n";
    const auto start=arena_lights(0),later=arena_lights(.75f),low=arena_lights(2.25f);
    assert(later.outer_angle>start.outer_angle&&later.middle_angle<start.middle_angle);
    assert(later.inner_angle<start.inner_angle&&later.pulse>.999f&&low.pulse<.001f);
    const auto end_lights=arena_lights(ARENA_CYCLE_SECONDS);
    for(float a:{end_lights.outer_angle,end_lights.middle_angle,end_lights.inner_angle})
        assert(std::abs(std::sin(a))<.00001f&&std::cos(a)>.99999f);
    assert(std::abs(end_lights.pulse-start.pulse)<.00001f);
    assert(std::abs(advance_arena_phase(35.9f,.2f)-.1f)<.00001f);
    auto middle=return_view(result,.5f);
    assert(length(middle.eye-beginning.eye)>.5f&&length(middle.eye-end.eye)>.5f);
    const auto crane=aim_flight(.5f);
    assert(length(crane.eye-view_between(overview_view(),aim_view(),.5f).eye)>2.f);
    assert(length(aim_flight(0).eye-overview_view().eye)<.00001f);
    assert(length(aim_flight(1).eye-aim_view().eye)<.00001f);
    auto follow_a=tracking_view(a,0),follow_b=tracking_view(a,1);
    assert(length(follow_a.eye-follow_b.eye)>4.f);
    auto orbit=cinema_result_view(a,1,2);
    assert(length(orbit.eye-cinematic.eye)>.2f&&length(orbit.at-cinematic.at)<.001f);
    Showtime fx;fx.idle=true;fx.aim=true;fx.time=.8f;fx.power=1;fx.charge=.7f;
    Robot posed=display_pose(base,fx);
    assert(length(posed.nodes[Head].p-base.nodes[Head].p)>.04f);
    assert(length(posed.nodes[LFoot].p-base.nodes[LFoot].p)<.00001f);
    assert(base.nodes[Head].p.y==TOP+1.95f&&base.score==0&&base.ticks==0);
    fx.hit({0,TOP-.30f,.3f},.9f,true,true);
    assert(fx.treads[0]>.9f&&fx.waves[0].life>0&&fx.waves[0].fracture);
    fx.advance(1.f);assert(fx.waves[0].life==0&&fx.treads[0]==0);
    std::cout<<"SHOWTIME crane / follow orbit / planted-foot pose / local hit decay PASS\n";
    Renderer renderer;
    std::vector<uint16_t> image(640*360);
    // Actual FENIX output: the same camera and immobile dummy in both themes,
    // with clearly moving, pulsing red/blue pixels and deterministic stills.
    for(bool dark:{false,true}){
        auto render=[&](float phase){
            assert(renderer.draw(image.data(),640,360,640,base,overview_view(),0,.12f,false,dark,nullptr,phase));
        };
        render(.75f);
        const auto first=image;
        assert(std::set<uint16_t>(image.begin(),image.end()).size()>12);
        render(.75f);assert(image==first);
        render(1.45f);
        unsigned changed=0,red=0,blue=0;
        for(size_t i=0;i<image.size();++i){
            changed+=image[i]!=first[i];
            unsigned r=(image[i]>>11)*2,g=(image[i]>>5)&63,b=(image[i]&31)*2;
            red+=r>g+18&&r>b+18;blue+=b>r+18&&b>g+5;
        }
        assert(changed>3500&&red>500&&blue>500);
        render(2.25f);
        assert(image!=first);
        std::cout<<"ARENA "<<(dark?"dark":"light")<<": "<<changed
            <<" moving pixels, "<<red<<" red, "<<blue<<" blue PASS\n";
    }
    fx.hit({0,TOP-.30f,.3f},1,true,true);
    for(bool dark_theme:{false,true}){
        assert(renderer.draw(image.data(),640,360,640,base,aim_view(),0,.12f,true,dark_theme,nullptr,1));
        auto no_fx=image;
        assert(renderer.draw(image.data(),640,360,640,base,aim_view(),0,.12f,true,dark_theme,nullptr,1,&fx));
        unsigned changes=0;for(size_t i=0;i<image.size();++i)changes+=image[i]!=no_fx[i];
        assert(changes>500);
        std::cout<<"SHOWTIME "<<(dark_theme?"dark":"light")<<" presentation-only pixels "<<changes<<" PASS\n";
    }
    // Same frame, camera and phase: a physical impact produces visible tread
    // lighting and a local shock wave, not a mere ring phase change.
    fx.idle=false;fx.aim=false;fx.charge=0;
    assert(renderer.draw(image.data(),640,360,640,a,result,0,0,false,true,nullptr,1));
    auto still=image;
    assert(renderer.draw(image.data(),640,360,640,a,result,0,0,false,true,nullptr,1,&fx));
    assert(image!=still);
    assert(renderer.draw(image.data(),640,360,640,base,overview_view(),0,.12f,false,true,nullptr,2.25f));
    auto dark=image;
    assert(renderer.draw(image.data(),640,360,640,base,overview_view(),0,.12f,false,false,nullptr,2.25f));
    assert(image!=dark);
    assert(renderer.draw(image.data(),640,360,640,base,aim_view(),.4f,.1f,true,true));
    assert(renderer.draw(image.data(),640,360,640,a,result,0,0,false,true));
    std::cout<<"GRAVITOM physics/FENIX FAST PASS; deterministic score "<<a.score<<", impacts "<<a.hits<<", final Z "<<a.nodes[0].p.z<<"\n";
}
