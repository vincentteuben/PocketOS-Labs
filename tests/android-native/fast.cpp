#include "../../android/native/deck.h"
#include "../../android/native/store.h"
#include "../../android/native/guest_channel.h"
#include "../../android/native/doom_audio.h"
#include <cassert>
#include <sys/wait.h>
#include <iostream>

using namespace labs_android;
int main() {
    Deck deck;
    assert(profile("CASIBARI")==Profile::Casibari && profile("RIDDIM")==Profile::None);
    auto p=Profile::Gravitom;
    assert(hit(p,90,520)==0 && hit(p,0,0)==-1);
    assert(deck.down(1,0,10)); assert(deck.down(2,2,10));
    assert(deck.sample(p,20).ly==0);
    assert(deck.up(2,20)); assert(deck.sample(p,90).ly==0);
    assert(deck.sample(p,96).ly==Limit);
    deck.clear(); assert(deck.sample(p,100).ly==0);
    assert(deck.down(3,4,0)); assert(deck.sample(p,1).ry==-Limit);
    deck.clear(); assert(deck.down(3,5,0)); assert(deck.sample(p,1).ry==Limit);
    deck.clear(); assert(deck.down(4,2,0)); assert(deck.sample(Profile::Yuana,1).buttons==Down);
    deck.clear(); assert(deck.down(3,4,0)); assert(deck.down(4,5,0));
    assert(deck.sample(Profile::Casibari,1,{Y}).buttons==(X|A|Y));
    deck.clear(); assert(deck.sample(p,1,{0,Limit}).lx==Limit);
    deck.clear();
    assert(profile("DOOM")==Profile::Classic && profile("WOLF3D")==Profile::Classic);
    assert(deck.down(1,1,1) && deck.down(2,4,1));
    auto classic=deck.sample(Profile::Classic,10);
    assert(classic.rx==-Limit && classic.buttons==R1 && classic.lx==0);
    assert(profile("STK")==Profile::Kart);
    assert(kart_extra({L1|R1|X|Y})==0x0f00);
    // 640x480 content is centered inside the 1280x720 Core.
    auto pointer=guest_pointer(160,0,640,480,true);
    assert((pointer&2047u)==0 && (pointer&(1u<<22)));
    pointer=guest_pointer(640,360,640,480,false);
    assert((pointer&2047u)==640 && ((pointer>>11)&2047u)==360);
    DmxMixer mixer;
    // Synthetic fixture, not an actual game asset.
    uint8_t dmx[48]{3,0,0x44,0xac,40,0,0,0};
    for(int i=24;i<32;++i)dmx[i]=160;
    assert(!mixer.start(0,dmx,12,127,128));
    assert(mixer.start(0,dmx,sizeof(dmx),127,128));
    int16_t block[18]{};
    mixer.render(block,9);
    assert(block[0]>0 && block[1]>0 && block[16]==0 && !mixer.playing(0));
    char tmp[]="/tmp/labs-android-XXXXXX";
    const std::string root=mkdtemp(tmp);
    auto path=file_name(root,"apps/score");
    assert(path!=file_name(root,"apps_score"));
    const uint8_t data[]={1,2,3};
    assert(atomic_write(path,data,3));
    std::vector<uint8_t> out;
    assert(read_file(path,out) && out==std::vector<uint8_t>({1,2,3}));
    assert(!atomic_write(path,data,3,2)); assert(read_file(path,out) && out.size()==3);
    assert(!read_file(path,out,2));
    assert(atomic_write(path,nullptr,0)); assert(read_file(path,out) && out.empty());
    unlink(path.c_str());
    GuestChannel host;
    auto session=host.create(root);assert(!session.empty());
    host.command(GuestActive|17);
    host.pointer(0x401234);
    pid_t pid=fork();assert(pid>=0);
    if(pid==0){
        GuestChannel worker;assert(worker.open(session.c_str()));
        assert(worker.command()==(GuestActive|17));
        assert(worker.pointer()==0x401234);
        constexpr uint16_t pixels[]={0x1234,0xabcd,0,0xffff};
        assert(!worker.publish(pixels,641,1,641));
        assert(worker.publish(pixels,2,2,2));
        int16_t pcm[]={10,-10,20,-20};
        assert(worker.audio_write(pcm,2));
        _exit(0);
    }
    int status=0;assert(waitpid(pid,&status,0)==pid && WIFEXITED(status) && WEXITSTATUS(status)==0);
    uint32_t sequence=0;
    assert(host.receive(sequence,[](const uint16_t* p,int w,int h){
        assert(w==2&&h==2&&p[0]==0x1234&&p[3]==0xffff);
    }));
    assert(!host.receive(sequence,[](const uint16_t*,int,int){}));
    int16_t pcm[6]{};
    assert(host.audio_read(pcm,3)==2 && pcm[0]==10 && pcm[3]==-20 && pcm[4]==0);
    assert(host.audio_read(pcm,3)==0 && pcm[0]==0);
    host.command(GuestStop);host.close();
    assert(rmdir(root.c_str())==0);
    std::cout<<"PASS Android native touch deck, private storage and cross-process RGB565\n";
}
