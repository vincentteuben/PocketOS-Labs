#include "../../src/gravitom_host/host.h"
#include "../../src/apps/gravitom/gravitom.h"
#include "../../src/apps/gravitom/render.h"
#include "../../src/apps/gravitom/replay.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace gravitom_host;
namespace {
uint32_t now=0;
void ticks(unsigned ms){
    for(auto end=now+ms;now<end;now+=34)step(now);
}
void tap(int x,int y){touch(x,y,true);ticks(150);touch(x,y,false);ticks(500);}
// Verify live animation in a stable state without accidentally counting
// changes to the HUD, camera, selected force or robot pose.
void animated(){
    const auto phase=gravitom::arena_animation_phase();
    const auto mode=gravitom::mode(),score=gravitom::robot().score,physics=gravitom::robot().ticks;
    std::vector<uint16_t> before(pixels()+1280*140,pixels()+1280*630);
    ticks(750);
    unsigned changed=0;
    for(size_t i=0;i<before.size();++i)changed+=before[i]!=pixels()[1280*140+i];
    const auto elapsed=gravitom::advance_arena_phase(gravitom::arena_animation_phase()-phase+gravitom::ARENA_CYCLE_SECONDS,0);
    assert(elapsed>.70f&&elapsed<.82f);
    assert(changed>1500&&gravitom::mode()==mode&&gravitom::robot().score==score&&gravitom::robot().ticks==physics);
}
void shot(const char* name){
    std::ofstream out(std::string("build/gravitom/")+name+".ppm",std::ios::binary);
    out<<"P6\n1280 720\n255\n";
    for(size_t i=0;i<1280*720;++i){
        uint16_t v=pixels()[i];char rgb[]={char((v>>11)*255/31),char(((v>>5)&63)*255/63),char((v&31)*255/31)};
        out.write(rgb,3);
    }
}
}
int main(){
    const uint8_t old[]={ 'G','R','V','2',0x39,0x30,0,0 };
    auto migrated=gravitom::decode_replay(old,sizeof(old));
    assert(migrated.best==12345&&!migrated.playable());
    assert(start());ticks(8000);assert(home_state()==0&&frames()>0&&ready());
    assert(gravitom::mode()==0&&gravitom::camera()<.01f);
    // Before any tap, the native PocketOS stream must carry music, not silence.
    bool music=false,stereo=false;
    for(int i=0;i<16;++i){auto p=pull();for(unsigned j=0;j<BLOCK*2;j+=2){
        music|=std::abs(int(p[j]))>100;stereo|=p[j]!=p[j+1];
    }}
    assert(music&&stereo);
    shot("overview-light");animated();
    tap(1210,31);ticks(1000);shot("overview-dark");animated();
    assert(gravitom::mode()==0&&gravitom::camera()<.01f);
    // Real Silk touch path: horizontal and vertical drags are content gestures.
    touch(640,350,true);ticks(170);touch(830,400,true);ticks(150);touch(830,400,false);ticks(300);
    assert(gravitom::mode()==0&&home_state()==0&&gravitom::overview_yaw()>1.f&&gravitom::overview_tilt()>.15f);
    touch(640,350,true);ticks(170);touch(640,315,true);ticks(150);touch(640,315,false);ticks(300);
    assert(gravitom::mode()==0&&home_state()==0&&gravitom::overview_tilt()<.1f);
    const float orbit_yaw=gravitom::overview_yaw(),orbit_tilt=gravitom::overview_tilt();
    assert(gravitom::direction_yaw()==0&&gravitom::direction_pitch()==.12f&&gravitom::robot().ticks==0);
    shot("overview-orbit");
    tap(70,680);tap(225,680);tap(318,680);
    assert(gravitom::mode()==0&&gravitom::robot().score==0&&gravitom::launch_force()==100);
    tap(1145,680);
    assert(gravitom::mode()==1&&gravitom::camera()>0&&gravitom::camera()<.99f);
    ticks(1000);
    assert(gravitom::mode()==1&&gravitom::camera()>.99f&&gravitom::robot().ticks==0);
    assert(gravitom::aim_phase()==1&&gravitom::selected_target()==gravitom::TargetTorso);
    // Tap the real projected head, neck, torso and all six limb markers.
    for(int i=0;i<gravitom::TargetCount;++i){
        auto p=gravitom::screen_point(gravitom::target_view(),gravitom::robot().target_point(gravitom::Target(i)),1280,582);
        tap(int(p.x),int(p.y)+62);
        assert(gravitom::selected_target()==i&&gravitom::aim_phase()==1&&gravitom::robot().ticks==0);
    }
    auto head=gravitom::screen_point(gravitom::target_view(),gravitom::robot().target_point(gravitom::TargetHead),1280,582);
    tap(int(head.x),int(head.y)+62);shot("aim-target");
    tap(1145,680);ticks(400);
    assert(gravitom::aim_phase()==2&&gravitom::selected_target()==gravitom::TargetHead);
    float before=gravitom::direction_yaw(),pitch_before=gravitom::direction_pitch();
    tap(318,680);assert(gravitom::launch_force()==10);
    tap(954,680);assert(gravitom::launch_force()==100);
    touch(500,680,true);ticks(170);touch(778,680,true);ticks(150);touch(778,680,false);ticks(300);
    assert(gravitom::launch_force()==75&&gravitom::mode()==1);
    assert(gravitom::direction_yaw()==before&&gravitom::direction_pitch()==pitch_before);
    touch(640,350,true);ticks(170);touch(675,340,true);ticks(150);touch(675,340,false);ticks(300);
    assert(gravitom::direction_yaw()<before&&gravitom::direction_pitch()<pitch_before);
    shot("aim");animated();
    auto reference=gravitom::robot();
    reference.launch(gravitom::direction_yaw(),gravitom::direction_pitch(),gravitom::launch_force()*.01f,gravitom::Target(gravitom::selected_target()));
    for(int i=0;i<1100&&reference.running;++i)reference.step();
    assert(reference.finished);
    tap(1145,680);ticks(800);assert(gravitom::mode()==3&&gravitom::camera()<.01f);
    bool pcm=false;
    for(int i=0;i<420&&gravitom::mode()!=4;++i){ticks(34);auto p=pull();for(unsigned j=0;j<BLOCK*2;++j)pcm|=p[j]!=0;}
    assert(pcm&&gravitom::robot().hits>0&&gravitom::robot().finished&&gravitom::high_score()>0);
    assert(gravitom::robot().score==reference.score&&gravitom::robot().ticks==reference.ticks&&gravitom::robot().flips==reference.flips);
    assert(gravitom::robot().launched_target==gravitom::TargetHead);
    assert(gravitom::robot().nodes[gravitom::Pelvis].p.z==reference.nodes[gravitom::Pelvis].p.z);
    std::cout<<"AIM force 10/100/75%, isolated drag and actual launch impulse PASS ("<<reference.score<<" points)\n";
    ticks(2300);
    assert(gravitom::mode()==4&&gravitom::result_camera()>.99f&&gravitom::camera_focus_error()<.01f);
    assert(save_size()==28&&save_data()[3]=='3'&&gravitom::record_celebrations()==1&&gravitom::replay_score()==reference.score);
    assert(gravitom::robot().ground_score<=gravitom::GROUND_SCORE_CAP&&gravitom::robot().stair_hits>0);
    shot("result");animated();
    tap(1210,31);ticks(400);shot("result-light");animated();
    tap(1210,31);ticks(400);
    const int score=gravitom::robot().score;
    tap(225,680);tap(318,680);assert(gravitom::mode()==4&&gravitom::robot().score==score&&gravitom::launch_force()==75);
    assert(toggle_home());ticks(1000);assert(home_state()==1);shot("home");
    auto silent=pull();for(unsigned i=0;i<BLOCK*2;++i)assert(silent[i]==0);
    assert(toggle_home());ticks(1000);assert(home_state()==0&&gravitom::robot().score==score);
    auto resumed=pull();assert(std::any_of(resumed,resumed+BLOCK*2,[](int16_t v){return v!=0;}));
    const auto return_phase=gravitom::arena_animation_phase();
    tap(1145,680);
    assert(gravitom::mode()==5&&gravitom::robot().score==score&&gravitom::camera()>0&&gravitom::camera()<1);
    shot("returning");
    ticks(1500);
    assert(gravitom::mode()==0&&gravitom::camera()<.01f&&gravitom::robot().score==0);
    const auto delta=gravitom::advance_arena_phase(gravitom::arena_animation_phase()-return_phase+gravitom::ARENA_CYCLE_SECONDS,0);
    assert(delta>2.0f&&delta<2.3f);
    assert(gravitom::high_score()>=score);
    assert(gravitom::robot().nodes[gravitom::Head].p.y>gravitom::TOP+1.9f);
    ticks(1300);
    assert(gravitom::mode()==0&&gravitom::camera()<.01f&&gravitom::robot().ticks==0);
    assert(gravitom::overview_yaw()==orbit_yaw&&gravitom::overview_tilt()==orbit_tilt);
    shot("retry-overview");animated();
    tap(1145,680);ticks(1000);
    assert(gravitom::mode()==1&&gravitom::camera()>.99f&&gravitom::robot().ticks==0);
    assert(gravitom::launch_force()==75&&gravitom::aim_phase()==1&&gravitom::selected_target()==gravitom::TargetTorso);
    shot("retry-aim");animated();
    // A complete second run without touching the screen.
    auto key=[](Key k){press(k);ticks(100);};
    for(int i=0;i<gravitom::TargetCount;++i){
        int previous=gravitom::selected_target();
        axes(1,0,0,0);ticks(70);axes(0,0,0,0);ticks(70);
        assert(gravitom::selected_target()==(previous+1)%gravitom::TargetCount);
    }
    key(Key::Primary);ticks(600);assert(gravitom::aim_phase()==2);
    axes(1,-1,0,-1);ticks(350);axes(0,0,0,0);ticks(100);
    assert(gravitom::direction_yaw()<0&&gravitom::direction_pitch()<.12f&&gravitom::launch_force()<75);
    key(Key::Reset);assert(gravitom::mode()==0);
    const int tuned_force=gravitom::launch_force();
    const unsigned revision=save_revision(),celebrations=gravitom::record_celebrations();
    ticks(5300);assert(gravitom::is_replay()&&gravitom::mode()==3);
    for(int i=0;i<480&&gravitom::mode()!=4;++i)ticks(34);
    assert(gravitom::is_replay()&&gravitom::mode()==4&&gravitom::robot().score==reference.score&&gravitom::robot().ticks==reference.ticks);
    assert(save_revision()==revision&&gravitom::record_celebrations()==celebrations);
    shot("replay-result");
    key(Key::Primary);assert(!gravitom::is_replay()&&gravitom::mode()==0&&gravitom::launch_force()==tuned_force);
    key(Key::Primary);ticks(1200);assert(gravitom::aim_phase()==1);
    key(Key::Primary);ticks(600);assert(gravitom::aim_phase()==2);
    key(Key::Primary);ticks(600);assert(gravitom::mode()==3);
    for(int i=0;i<480&&gravitom::mode()!=4;++i)ticks(34);
    assert(gravitom::mode()==4);
    key(Key::Primary);ticks(1500);assert(gravitom::mode()==0);
    std::cout<<"Keyboard complete round, deterministic high-score replay, cancellation and V2 migration PASS\n";
    std::cout<<"GRAVITOM real PocketOS / soundtrack and SFX / silent HOME / resume / touch / camera / score / Silk HOME PASS\n";
}
