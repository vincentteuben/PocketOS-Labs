// PocketOS Labs - Android service adapter for the existing Intenseflow port.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "guest_worker.h"
#include "bridge.h"
#include <SDL3/SDL.h>
#include <jni.h>
#include <array>
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include <set>
#include <cctype>
extern "C" {
#include "blast.h"
}
namespace {
labs_android::GuestWorker worker;
uint16_t held=0;
uint32_t last_yield=0,last_mix=0,remainder=0;
std::array<int16_t,2048*2> pcm{};
bool mixing=false;
void mix(){
    uint32_t now=worker.ticks(),ms=std::min(now-last_mix,46u);
    if(ms<5||mixing)return;
    last_mix=now;
    uint32_t samples=ms*44100+remainder;
    unsigned frames=samples/1000;remainder=samples%1000;
    mixing=true;
    int n=wolf_mix_audio(pcm.data(),int(frames));
    mixing=false;
    if(n>0&&n<=int(frames))worker.channel.audio_write(pcm.data(),n);
}
constexpr uint32_t keys[]={SDLK_UP,SDLK_DOWN,SDLK_LEFT,SDLK_RIGHT,SDLK_SPACE,SDLK_E,
    SDLK_RETURN,SDLK_ESCAPE,SDLK_Q,SDLK_R,SDLK_1,SDLK_2,SDLK_3,SDLK_4,SDLK_5,SDLK_6};
std::string str(JNIEnv* env,jstring s){
    const char* p=env->GetStringUTFChars(s,nullptr);if(!p)return {};
    std::string r(p);env->ReleaseStringUTFChars(s,p);return r;
}
struct Input {const uint8_t* p;unsigned size;};
unsigned input(void* arg,unsigned char** p){
    auto& in=*static_cast<Input*>(arg);*p=const_cast<uint8_t*>(in.p);
    unsigned n=in.size;in.size=0;return n;
}
struct Output {FILE* f;size_t left;};
int output(void* arg,unsigned char* p,unsigned n){
    auto& out=*static_cast<Output*>(arg);
    if(n>out.left)return 1;
    out.left-=n;return fwrite(p,1,n,out.f)!=n;
}
bool unpack(const std::string& path){
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    auto size=in.tellg();if(size<58||size>16*1024*1024)return false;
    std::vector<uint8_t> data(static_cast<size_t>(size));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(data.data()),size))return false;
    const std::set<std::string> required={"audiohed.wl1","audiot.wl1","gamemaps.wl1",
        "maphead.wl1","vgadict.wl1","vgagraph.wl1","vgahead.wl1","vswap.wl1"};
    std::set<std::string> found;
    size_t at=0x3a,remaining=32*1024*1024;
    for(unsigned count=0;at+0xa8<=data.size()&&count<128;++count){
        char name[17]{};memcpy(name,data.data()+at,16);
        for(char* c=name;*c;++c)*c=char(std::tolower(static_cast<unsigned char>(*c)));
        const uint8_t* p=data.data()+at+0x88;
        const uint32_t packed=uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);
        at+=0xa8;if(packed>data.size()-at)return false;
        std::string filename(name);
        bool safe=filename.size()>4&&filename.substr(filename.size()-4)==".wl1";
        for(size_t i=0;safe&&i<filename.size()-4;++i)
            safe=std::isalnum(static_cast<unsigned char>(filename[i]))||filename[i]=='_';
        if(safe){
            if(!found.insert(name).second)return false;
            FILE* f=fopen(name,"wb");if(!f)return false;
            Input src{data.data()+at,packed};Output dst{f,std::min<size_t>(remaining,8*1024*1024)};
            size_t budget=dst.left;int error=blast(input,&src,output,&dst,nullptr,nullptr);
            bool closed=fclose(f)==0;
            if(error||!closed||budget==dst.left)return false;
            remaining-=budget-dst.left;
        }
        at+=packed;
    }
    return std::includes(found.begin(),found.end(),required.begin(),required.end());
}
}
uint32_t wolf_ticks(){return worker.ticks();}
bool wolf_slice_used(){return wolf_ticks()-last_yield>12;}
void wolf_yield(){
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    uint16_t now=worker.wait_active();
    for(unsigned i=0;i<sizeof(keys)/sizeof(*keys);++i)if((held^now)&(1u<<i))
        wolf_push_key(keys[i],bool(now&(1u<<i)));
    held=now;last_yield=wolf_ticks();mix();
}
void wolf_present(const uint16_t* pixels,int stride){
    worker.channel.publish(pixels,WOLF_WIDTH,WOLF_HEIGHT,stride);
}
extern "C" [[noreturn]] void wolf_exit(int code){std::exit(code);}
extern "C" JNIEXPORT jint JNICALL Java_org_pocketos_labs_nativeapp_WolfService_runEngine(
    JNIEnv* env,jclass,jstring channel,jstring game,jstring directory){
    auto path=str(env,channel),shr=str(env,game),dir=str(env,directory);
    if(!worker.channel.open(path.c_str())||chdir(dir.c_str())!=0||!unpack(shr))return 2;
    mkdir("save",0700);
    worker.wait_active();
    char name[]="wolf3d",mode[]="--game",wl1[]="wl1",config[]="--configdir",save[]="save";
    char* argv[]={name,mode,wl1,config,save,nullptr};
    wolf_set_default_keys();return wolf_engine_main(5,argv);
}
