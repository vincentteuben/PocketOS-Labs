// The existing Neverball engine, FENIX CPU adapter, and native service bridge.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "guest_worker.h"
#include <jni.h>
#include <SDL.h>
#include <string>
namespace {
labs_android::GuestWorker worker;
uint16_t held=0;
uint32_t old_pointer=0;
constexpr SDL_Keycode keys[]={SDLK_UP,SDLK_DOWN,SDLK_LEFT,SDLK_RIGHT,
    SDLK_UNKNOWN,SDLK_UNKNOWN,SDLK_RETURN,SDLK_ESCAPE,SDLK_q,SDLK_e,SDLK_c,SDLK_SPACE};
std::string str(JNIEnv* env,jstring s){
    const char* p=env->GetStringUTFChars(s,nullptr);if(!p)return {};
    std::string r(p);env->ReleaseStringUTFChars(s,p);return r;
}
}
extern "C" int neverball_main(int,char**);
extern "C" int nb_android_step(){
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
        int x=int(pointer&2047u)*640/1280,y=int((pointer>>11)&2047u)*480/720;
        int oldx=int(old_pointer&2047u)*640/1280,oldy=int((old_pointer>>11)&2047u)*480/720;
        if(down||was){
            SDL_Event e{};
            e.type=SDL_MOUSEMOTION;e.motion.x=x;e.motion.y=y;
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
extern "C" void nb_android_present(const uint16_t* pixels,int width,int height){
    worker.channel.publish(pixels,width,height,width);
}
extern "C" JNIEXPORT jint JNICALL Java_org_pocketos_labs_nativeapp_NeverballService_runEngine(
    JNIEnv* env,jclass,jstring channel,jstring game,jstring directory){
    auto path=str(env,channel),data=str(env,game),dir=str(env,directory);
    if(!worker.channel.open(path.c_str())||chdir(dir.c_str())!=0)return 2;
    worker.wait_active();
    setenv("HOME",dir.c_str(),1);
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_VIDEODRIVER,"dummy");
    // Neverball scans the isolated data directory for the operator's base ZIP.
    auto slash=data.find_last_of('/');
    if(slash==std::string::npos)return 2;
    auto folder=data.substr(0,slash);
    char name[]="neverball",option[]="--data";
    char* argv[]={name,option,folder.data(),nullptr};
    return neverball_main(3,argv);
}
