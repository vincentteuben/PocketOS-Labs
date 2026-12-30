// PocketOS Labs - isolated STK/FENIX native guest.
#include "guest_worker.h"
#include <jni.h>
#include <SDL.h>
#include <algorithm>
#include <string>
#include <vector>

namespace {
labs_android::GuestWorker worker;
uint16_t held=0;
uint32_t old_pointer=0;
int frame_w=640,frame_h=480;
std::vector<uint16_t> fitted;
constexpr SDL_Keycode keys[]={SDLK_UP,SDLK_DOWN,SDLK_LEFT,SDLK_RIGHT,
    SDLK_UNKNOWN,SDLK_UNKNOWN,SDLK_RETURN,SDLK_ESCAPE,SDLK_n,SDLK_b,SDLK_v,SDLK_SPACE};
std::string str(JNIEnv* env,jstring s){
    if(!s)return {};
    const char* p=env->GetStringUTFChars(s,nullptr);if(!p)return {};
    std::string r(p);env->ReleaseStringUTFChars(s,p);return r;
}
}
int android_main(int,char**);
extern "C" int pocketos_stk_guest_step(){
    uint32_t before=SDL_GetTicks();
    uint16_t now=worker.wait_active();
    bool resumed=SDL_GetTicks()-before>20;
    for(unsigned i=0;i<sizeof(keys)/sizeof(*keys);++i){
        if(!((held^now)&(1u<<i))||keys[i]==SDLK_UNKNOWN)continue;
        SDL_Event e{};
        e.type=now&(1u<<i)?SDL_KEYDOWN:SDL_KEYUP;
        e.key.state=e.type==SDL_KEYDOWN?SDL_PRESSED:SDL_RELEASED;
        e.key.keysym.sym=keys[i];
        e.key.keysym.scancode=SDL_GetScancodeFromKey(keys[i]);
        SDL_PushEvent(&e);
    }
    held=now;
    const uint32_t pointer=worker.channel.pointer();
    if(pointer!=old_pointer){
        bool down=bool(pointer&(1u<<22)),was=bool(old_pointer&(1u<<22));
        int x=int(pointer&2047u)*frame_w/1280,y=int((pointer>>11)&2047u)*frame_h/720;
        int oldx=int(old_pointer&2047u)*frame_w/1280,oldy=int((old_pointer>>11)&2047u)*frame_h/720;
        if(down||was){
            SDL_Event e{};e.type=SDL_MOUSEMOTION;e.motion.x=x;e.motion.y=y;
            e.motion.xrel=was&&down&&!resumed?x-oldx:0;e.motion.yrel=was&&down&&!resumed?y-oldy:0;
            e.motion.state=down?SDL_BUTTON_LMASK:0;SDL_PushEvent(&e);
        }
        if(down!=was){
            SDL_Event e{};e.type=down?SDL_MOUSEBUTTONDOWN:SDL_MOUSEBUTTONUP;
            e.button.state=down?SDL_PRESSED:SDL_RELEASED;e.button.button=SDL_BUTTON_LEFT;
            e.button.x=x;e.button.y=y;SDL_PushEvent(&e);
        }
        old_pointer=pointer;
    }
    SDL_Delay(1);
    return resumed;
}
extern "C" void pocketos_stk_guest_present(const uint16_t* pixels,int w,int h){
    if(!pixels||w<1||h<1||w>2048||h>2048)return;
    frame_w=w;frame_h=h;
    constexpr int W=labs_android::GuestWidth,H=labs_android::GuestHeight;
    if(w<=W&&h<=H){worker.channel.publish(pixels,w,h,w);return;}
    const int dw=std::min(W,w),dh=std::min(H,h);
    fitted.resize(size_t(dw)*dh);
    for(int y=0;y<dh;++y)for(int x=0;x<dw;++x)
        fitted[size_t(y)*dw+x]=pixels[size_t(y*h/dh)*w+x*w/dw];
    worker.channel.publish(fitted.data(),dw,dh,dw);
}
extern "C" JNIEXPORT jint JNICALL Java_org_pocketos_labs_nativeapp_StkService_runEngine(
    JNIEnv* env,jclass,jstring channel,jstring data,jstring directory){
    auto path=str(env,channel),root=str(env,data),dir=str(env,directory);
    if(root.empty()||dir.empty()||!worker.channel.open(path.c_str())||chdir(dir.c_str())!=0)return 2;
    worker.wait_active();
    setenv("HOME",dir.c_str(),1);
    setenv("USER","Player",1);
    setenv("SUPERTUXKART_DATADIR",root.c_str(),1);
    setenv("SUPERTUXKART_SAVEDIR",dir.c_str(),1);
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_VIDEODRIVER,"dummy");
    SDL_SetHint(SDL_HINT_AUDIODRIVER,"dummy");
    char name[]="supertuxkart",size[]="--screensize=640x480",win[]="--windowed",mute[]="--no-sound";
    char* argv[]={name,size,win,mute,nullptr};
    return android_main(4,argv);
}
