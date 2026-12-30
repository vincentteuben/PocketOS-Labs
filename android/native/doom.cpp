// PocketOS Labs - Android service adapter for the existing pinned C engine.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "guest_worker.h"
#include "doomgeneric.h"
#include "doomkeys.h"
#include <jni.h>
#include <array>
#include <algorithm>
#include <cstdio>
#include <string>

namespace {
labs_android::GuestWorker worker;
std::array<uint16_t,320*200> frame{};
uint16_t held=0, requested=0;
constexpr unsigned char keys[]={KEY_UPARROW,KEY_DOWNARROW,KEY_LEFTARROW,KEY_RIGHTARROW,
    KEY_FIRE,KEY_USE,KEY_ENTER,KEY_ESCAPE,KEY_STRAFE_L,KEY_STRAFE_R,'1','2','3','4','5','6'};
std::string str(JNIEnv* env,jstring s){
    const char* p=env->GetStringUTFChars(s,nullptr);if(!p)return {};
    std::string r(p);env->ReleaseStringUTFChars(s,p);return r;
}
}
extern "C" {
void DG_Init(){}
void DG_DrawFrame(){
    if(!DG_ScreenBuffer)return;
    for(size_t i=0;i<frame.size();++i){
        uint32_t p=DG_ScreenBuffer[i];
        frame[i]=uint16_t(((p>>8)&0xf800)|((p>>5)&0x07e0)|((p>>3)&0x001f));
    }
    worker.channel.publish(frame.data(),320,200,320);
}
void DG_SleepMs(uint32_t ms){
    worker.wait_active();
    std::this_thread::sleep_for(std::chrono::milliseconds(std::min(ms,50u)));
}
uint32_t DG_GetTicksMs(){return worker.ticks();}
int DG_GetKey(int* pressed,unsigned char* key){
    if(held==requested)requested=worker.wait_active();
    for(unsigned i=0;i<sizeof(keys);++i){
        const auto mask=uint16_t(1u<<i);
        if(!((requested^held)&mask))continue;
        held^=mask;*pressed=bool(held&mask);*key=keys[i];return 1;
    }
    return 0;
}
void DG_SetWindowTitle(const char*){}
JNIEXPORT jint JNICALL Java_org_pocketos_labs_nativeapp_DoomService_runEngine(
    JNIEnv* env,jclass,jstring channel,jstring game,jstring directory){
    auto path=str(env,channel),wad=str(env,game),dir=str(env,directory);
    if(!worker.channel.open(path.c_str())||chdir(dir.c_str())!=0)return 2;
    worker.wait_active();
    char name[]="doom",iwad[]="-iwad",nomusic[]="-nomusic",nosound[]="-nosound",
        config[]="-config",nullpath[]="/dev/null";
    char* argv[]={name,iwad,wad.data(),nomusic,nosound,config,nullpath,nullptr};
    doomgeneric_Create(7,argv);
    for(;;){worker.wait_active();doomgeneric_Tick();}
}
}
