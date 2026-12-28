#include "../../src/gravitom_host/host.h"
#include "../../src/apps/gravitom/gravitom.h"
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
    assert(start());ticks(8000);assert(home_state()==0&&frames()>0&&ready());
    assert(gravitom::mode()==0&&gravitom::camera()<.01f);
    shot("overview-light");
    tap(1210,31);ticks(1000);shot("overview-dark");
    assert(gravitom::mode()==0&&gravitom::camera()<.01f);
    tap(70,680);tap(225,680);tap(318,680);
    assert(gravitom::mode()==0&&gravitom::robot().score==0&&gravitom::launch_force()==100);
    tap(1145,680);
    assert(gravitom::mode()==1&&gravitom::camera()>0&&gravitom::camera()<.99f);
    ticks(1000);
    assert(gravitom::mode()==1&&gravitom::camera()>.99f&&gravitom::robot().ticks==0);
    float before=gravitom::direction_yaw(),pitch_before=gravitom::direction_pitch();
    tap(318,680);assert(gravitom::launch_force()==10);
    tap(954,680);assert(gravitom::launch_force()==100);
    touch(500,680,true);ticks(170);touch(778,680,true);ticks(150);touch(778,680,false);ticks(300);
    assert(gravitom::launch_force()==75&&gravitom::mode()==1);
    assert(gravitom::direction_yaw()==before&&gravitom::direction_pitch()==pitch_before);
    touch(640,350,true);ticks(170);touch(675,340,true);ticks(150);touch(675,340,false);ticks(300);
    assert(gravitom::direction_yaw()<before&&gravitom::direction_pitch()<pitch_before);
    shot("aim");
    auto reference=gravitom::robot();
    reference.launch(gravitom::direction_yaw(),gravitom::direction_pitch(),gravitom::launch_force()*.01f);
    for(int i=0;i<1100&&reference.running;++i)reference.step();
    assert(reference.finished);
    tap(1145,680);ticks(800);assert(gravitom::mode()==3&&gravitom::camera()<.01f);
    bool pcm=false;
    for(int i=0;i<420&&gravitom::mode()!=4;++i){ticks(34);auto p=pull();for(unsigned j=0;j<BLOCK*2;++j)pcm|=p[j]!=0;}
    assert(pcm&&gravitom::robot().hits>0&&gravitom::robot().finished&&gravitom::high_score()>0);
    assert(gravitom::robot().score==reference.score&&gravitom::robot().ticks==reference.ticks);
    assert(gravitom::robot().nodes[gravitom::Pelvis].p.z==reference.nodes[gravitom::Pelvis].p.z);
    std::cout<<"AIM force 10/100/75%, isolated drag and actual launch impulse PASS ("<<reference.score<<" points)\n";
    ticks(2300);
    assert(gravitom::mode()==4&&gravitom::result_camera()>.99f&&gravitom::camera_focus_error()<.01f);
    assert(save_size()==8&&save_data()[3]=='2');
    assert(gravitom::robot().ground_score<=gravitom::GROUND_SCORE_CAP&&gravitom::robot().stair_hits>0);
    shot("result");
    tap(1210,31);ticks(400);shot("result-light");
    tap(1210,31);ticks(400);
    const int score=gravitom::robot().score;
    tap(225,680);tap(318,680);assert(gravitom::mode()==4&&gravitom::robot().score==score&&gravitom::launch_force()==75);
    assert(toggle_home());ticks(1000);assert(home_state()==1);shot("home");
    assert(toggle_home());ticks(1000);assert(home_state()==0&&gravitom::robot().score==score);
    tap(1145,680);
    assert(gravitom::mode()==5&&gravitom::robot().score==score&&gravitom::camera()>0&&gravitom::camera()<1);
    shot("returning");
    ticks(1500);
    assert(gravitom::mode()==0&&gravitom::camera()<.01f&&gravitom::robot().score==0);
    assert(gravitom::high_score()>=score);
    assert(gravitom::robot().nodes[gravitom::Head].p.y>gravitom::TOP+1.9f);
    ticks(1300);
    assert(gravitom::mode()==0&&gravitom::camera()<.01f&&gravitom::robot().ticks==0);
    shot("retry-overview");
    tap(1145,680);ticks(1000);
    assert(gravitom::mode()==1&&gravitom::camera()>.99f&&gravitom::robot().ticks==0);
    assert(gravitom::launch_force()==75);
    shot("retry-aim");
    std::cout<<"GRAVITOM real PocketOS / touch / camera / PCM / score / Silk HOME PASS\n";
}
