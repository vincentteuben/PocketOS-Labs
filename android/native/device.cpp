// PocketOS Labs - Android RGB565 device
// Android supplies the device; all application execution stays in the pinned C++ Core.
#include "host.h"
#include "deck.h"
#include "store.h"
#include "guest_channel.h"
#include <jni.h>
#include <android/bitmap.h>
#include <android/log.h>
#include <array>
#include <map>
#include <string>
#include <vector>

namespace {
using namespace labs_android;
constexpr int Width=1280, Height=720;
constexpr const char* Tag="PocketOSLabsNative";
bool started=false, visible_deck=true, physical=false, boot_logged=false;
uint32_t logical_ms=0;
uint64_t last_ms=0, last_tick=0, last_save=0;
Profile current=Profile::None;
Deck deck;
Pad hardware{};
std::map<int,int> contacts;
std::map<int,int> edge_start;
std::array<bool,232> held_keys{};
std::vector<uint32_t> revisions;
std::string root;
std::string last_app;
int guestPointer=-1;
std::array<GuestChannel,5> guests;
std::array<uint32_t,5> guest_sequence{};
std::array<int,5> guest_width{0,320,320,640,640}, guest_height{0,200,200,480,480};
uint16_t kart_keys=0;
void pause_guests(){for(int i=1;i<=4;++i){guests[i].pointer(0);guests[i].command(0);guests[i].audio_clear();}}
void guest_frame() {
    int selected=allinone_external_id();
    for(int id=1;id<=4;++id) {
        if(!guests[id])continue;
        guests[id].command(id==selected?GuestActive|allinone_guest_mask()|(id==4?kart_keys:0):0);
        if(id!=selected){guests[id].pointer(0);guests[id].audio_clear();}
        if(id==selected)guests[id].receive(guest_sequence[id],[&](const uint16_t* p,int w,int h){
            if(!guest_sequence[id])
                __android_log_print(ANDROID_LOG_INFO,Tag,"GUEST FRAME %d %dx%d",id,w,h);
            guest_width[id]=w;guest_height[id]=h;
            allinone_external_frame(id,p,w,h);
        });
    }
}

std::string str(JNIEnv* env,jstring s) {
    if(!s) return {};
    const char* p=env->GetStringUTFChars(s,nullptr);
    if(!p) return {};
    std::string result(p); env->ReleaseStringUTFChars(s,p); return result;
}
void log(const char* message) { __android_log_print(ANDROID_LOG_INFO,Tag,"%s",message); }
void save() {
    for(int i=0;i<allinone_file_count();++i) {
        const auto revision=allinone_file_revision(i);
        if(revision==revisions[size_t(i)]) continue;
        if(atomic_write(file_name(root,allinone_file_path(i)),allinone_file_data(i),allinone_file_size(i)))
            revisions[size_t(i)]=revision;
        else __android_log_print(ANDROID_LOG_WARN,Tag,"Save failed: %s",allinone_file_path(i));
    }
}
void cancel() {
    deck.clear();contacts.clear();edge_start.clear();held_keys.fill(false);
    hardware={};physical=false;guestPointer=-1;guests[3].pointer(0);guests[4].pointer(0);kart_keys=0;allinone_cancel();
}
void update_profile() {
    const auto p=allinone_game_ready()?profile(allinone_active()):Profile::None;
    if(p!=current) {
        deck.clear();held_keys.fill(false);
        for(auto it=contacts.begin();it!=contacts.end();) {
            if(it->second==1||it->second==2) it=contacts.erase(it);
            else ++it;
        }
        current=p;
    }
}
void apply_pad() {
    Pad keys{};
    if(current==Profile::Casibari||current==Profile::Gravitom) {
        auto key=[](int a,int b){return int(held_keys[a]||held_keys[b]);};
        keys.lx=Limit*(key(79,7)-key(80,4));
        keys.ly=Limit*(key(82,26)-key(81,22));
        if(current==Profile::Gravitom)
            keys.ry=Limit*(int(held_keys[46]||held_keys[8]||held_keys[14])-
                          int(held_keys[45]||held_keys[20]||held_keys[12]));
        if(held_keys[44]||held_keys[40])keys.buttons|=A;
        if(held_keys[21])keys.buttons|=Y;
        if(held_keys[current==Profile::Gravitom?23:8])keys.buttons|=B;
    }
    if(current==Profile::Classic||current==Profile::Fenix||current==Profile::Kart) {
        auto key=[](int a,int b){return int(held_keys[a]||held_keys[b]);};
        keys.ly=Limit*(key(82,26)-key(81,22));
        keys.rx=Limit*(key(79,7)-key(80,4));
        keys.lx=Limit*(int(held_keys[21])-int(held_keys[20]));
        if(current==Profile::Fenix||current==Profile::Kart){
            keys.lx=keys.rx;keys.rx=0;
            if(held_keys[20])keys.buttons|=L1;
            if(held_keys[8])keys.buttons|=R1;
        }
        if(current==Profile::Kart){
            if(held_keys[17])keys.buttons|=L1; // N: nitro
            if(held_keys[25])keys.buttons|=X; // V: drift
            if(held_keys[5])keys.buttons|=Y; // B: look back
        }
        if(held_keys[44])keys.buttons|=R1;
        if(held_keys[8])keys.buttons|=X;
        if(held_keys[40])keys.buttons|=A;
        if(held_keys[41])keys.buttons|=Start;
    }
    auto p=deck.sample(current,logical_ms,merge(hardware,keys));
    kart_keys=current==Profile::Kart?kart_extra(p):0;
    allinone_gamepad(physical || current!=Profile::None,p.buttons,p.lx,p.ly,p.rx,p.ry,p.lt,p.rt);
}
uint16_t shade(uint16_t c) { return uint16_t((c&0xf7de)>>1); }
void rect(uint16_t* dst,int stride,int x,int y,int w,int h,bool held) {
    for(int row=y;row<y+h;++row) for(int col=x;col<x+w;++col) {
        auto& p=dst[row*stride+col];
        const bool border=row<y+2||row>=y+h-2||col<x+2||col>=x+w-2;
        p=border?(held?0xffe0:0xffff):(held?uint16_t(0x6300):shade(p));
    }
}
// Minimal 5x7 pixel glyphs for the native control legends.
const char* glyph(char c) {
    switch(c) {
    case 'A':return "01110100011000111111100011000110001";
    case 'B':return "11110100011000111110100011000111110";
    case 'C':return "01111100001000010000100001000001111";
    case 'F':return "11111100001000011110100001000010000";
    case 'S':return "01111100001000001110000010000111110";
    case 'E':return "11111100001000011110100001000011111";
    case 'I':return "11111001000010000100001000010011111";
    case 'J':return "00111000100001000010000101001001100";
    case 'K':return "10001100101010011000101001001010001";
    case 'M':return "10001110111010110101100011000110001";
    case 'N':return "10001110011010110011100011000110001";
    case 'O':return "01110100011000110001100011000101110";
    case 'P':return "11110100011000111110100001000010000";
    case 'R':return "11110100011000111110101001001010001";
    case 'T':return "11111001000010000100001000010000100";
    case 'U':return "10001100011000110001100011000101110";
    case 'V':return "10001100011000110001100010101000100";
    case 'X':return "10001100010101000100010101000110001";
    case 'Y':return "10001100010101000100001000010000100";
    case 'D':return "11110100011000110001100011000111110";
    case '<':return "00010001000100010000010000010000010";
    case '>':return "01000001000001000001000100010001000";
    case '^':return "00100011101010100100001000010000100";
    case '-':return "00000000000000011111000000000000000";
    case '+':return "00000001000010011111001000010000000";
    default:return "00000000000000000000000000000000000";
    }
}
void legend(uint16_t* dst,int stride,const Button& b) {
    constexpr int s=3;
    int x=b.x+(b.w-int(std::strlen(b.label))*6*s+s)/2;
    const int y=b.y+(b.h-7*s)/2;
    for(const char* c=b.label;*c;++c,x+=6*s) {
        auto* bits=glyph(*c);
        for(int r=0;r<7;++r) for(int col=0;col<5;++col) if(bits[r*5+col]=='1')
            for(int dy=0;dy<s;++dy) for(int dx=0;dx<s;++dx)
                dst[(y+r*s+dy)*stride+x+col*s+dx]=0xffff;
    }
}
constexpr Button Toggle={1216,12,52,48,"D",{}};
void overlay(uint16_t* dst,int stride) {
    if(current==Profile::None) return;
    rect(dst,stride,Toggle.x,Toggle.y,Toggle.w,Toggle.h,visible_deck);
    legend(dst,stride,Toggle);
    if(!visible_deck) return;
    const uint32_t mask=deck.held(logical_ms);
    for(int i=0;i<8;++i) {
        auto* b=button(current,i);
        if(!b) continue;
        rect(dst,stride,b->x,b->y,b->w,b->h,mask&(1u<<i));legend(dst,stride,*b);
    }
}
jbyteArray bytes(JNIEnv* env,const char* data,size_t n) {
    if(n>8*1024*1024 || (n && !data)) return nullptr;
    auto arr=env->NewByteArray(jsize(n));
    if(arr && n) env->SetByteArrayRegion(arr,0,jsize(n),reinterpret_cast<const jbyte*>(data));
    return arr;
}
}

#define JNI(name) Java_org_pocketos_labs_nativeapp_MainActivity_##name
extern "C" JNIEXPORT jboolean JNICALL JNI(nativeStart)(JNIEnv* env,jclass,jstring dir,jint low,jint high) {
    if(started) return true;
    root=str(env,dir);
    if(root.empty()) return false;
    revisions.resize(size_t(allinone_file_count()));
    for(int i=0;i<allinone_file_count();++i) {
        std::vector<uint8_t> data;
        if(read_file(file_name(root,allinone_file_path(i)),data))
            allinone_file_write(allinone_file_path(i),data.data(),data.size());
        revisions[size_t(i)]=allinone_file_revision(i);
    }
    started=allinone_start(uint32_t(low),uint32_t(high))!=0;
    if(started) {
        for(int i=1;i<=4;++i) allinone_external_status(i,"Select your game data");
        log("CORE INIT PASS (native C++)");
    }
    return started;
}
extern "C" JNIEXPORT jboolean JNICALL JNI(nativeFrame)(JNIEnv* env,jclass,jobject bitmap,jlong time) {
    if(!started) return false;
    uint64_t now=uint64_t(time);
    if(!last_ms) last_ms=now;
    logical_ms+=uint32_t(std::min<uint64_t>(now-last_ms,50));
    last_ms=now;
    if(logical_ms-last_tick<33) return false;
    last_tick=logical_ms;
    update_profile();apply_pad();
    guest_frame();
    allinone_step(logical_ms);
    update_profile();
    if(logical_ms-last_save>=1000) {save();last_save=logical_ms;}
    if(allinone_booted() && !boot_logged) {
        boot_logged=true;
        __android_log_print(ANDROID_LOG_INFO,Tag,"SILK READY: %s apps=%d boot=%u",
                            allinone_active(),allinone_app_count(),allinone_boot_count());
        for(int i=0;i<allinone_app_count();++i) {
            const char* id=allinone_app_id(i);
            if(!std::strcmp(id,"LAUNCHER"))continue;
            int page=allinone_tile_page(i);
            const bool guest=!std::strcmp(id,"DOOM")||!std::strcmp(id,"WOLF3D")||!std::strcmp(id,"NEVERBALL")||!std::strcmp(id,"STK");
            __android_log_print(ANDROID_LOG_INFO,Tag,"%s TILE %s %d %d %d %d %d",
                guest?"GUEST":"NATIVE",id,allinone_tile_x(i),allinone_tile_y(i),page,allinone_tile_page_x(page),allinone_tile_page_y());
        }
    }
    if(last_app!=allinone_active()) {
        last_app=allinone_active();
        __android_log_print(ANDROID_LOG_INFO,Tag,"APP %s",last_app.c_str());
    }
    AndroidBitmapInfo info{};
    if(AndroidBitmap_getInfo(env,bitmap,&info)!=ANDROID_BITMAP_RESULT_SUCCESS ||
       info.width!=Width || info.height!=Height || info.format!=ANDROID_BITMAP_FORMAT_RGB_565 ||
       info.stride<Width*2) return false;
    void* memory=nullptr;
    if(AndroidBitmap_lockPixels(env,bitmap,&memory)!=ANDROID_BITMAP_RESULT_SUCCESS) return false;
    auto* out=static_cast<uint16_t*>(memory);
    const auto* in=allinone_pixels();
    for(int y=0;y<Height;++y) std::memcpy(out+y*(info.stride/2),in+y*Width,Width*2);
    overlay(out,info.stride/2);
    AndroidBitmap_unlockPixels(env,bitmap);
    return true;
}
extern "C" JNIEXPORT void JNICALL JNI(nativePause)(JNIEnv*,jclass) {
    if(!started) return;
    cancel();pause_guests();last_ms=0;save();
}
extern "C" JNIEXPORT void JNICALL JNI(nativeCancel)(JNIEnv*,jclass) {if(started)cancel();}
extern "C" JNIEXPORT void JNICALL JNI(nativeHome)(JNIEnv*,jclass) {if(started){cancel();allinone_home();}}
extern "C" JNIEXPORT void JNICALL JNI(nativePulse)(JNIEnv*,jclass) {if(started){cancel();allinone_pulse();}}
extern "C" JNIEXPORT void JNICALL JNI(nativeTouch)(JNIEnv*,jclass,jint id,jint x,jint y,jint action) {
    if(!started) return;
    update_profile();
    if(action==0) {
        if(y<16||y>=Height-16) {
            contacts[id]=y<16?3:4;edge_start[id]=y;return;
        }
        if(current!=Profile::None && Toggle.contains(x,y)) {
            visible_deck=!visible_deck;deck.clear();contacts[id]=2;return;
        }
        const int key=visible_deck?hit(current,x,y):-1;
        if(key>=0 && deck.down(id,key,logical_ms)) {contacts[id]=1;return;}
        contacts[id]=0;
    }
    auto it=contacts.find(id);
    if(it==contacts.end()) return;
    if(it->second==0){
        allinone_finger(uint32_t(id+1),x,y,action!=2);
        if(current==Profile::Fenix||current==Profile::Kart){
            const int guest=current==Profile::Kart?4:3;
            if(action==0&&guestPointer<0)guestPointer=id;
            if(guestPointer==id){
                guests[guest].pointer(guest_pointer(x,y,guest_width[guest],guest_height[guest],action!=2));
                if(action==2)guestPointer=-1;
            }
        }
    }
    else if(it->second==1 && action==2) deck.up(id,logical_ms);
    else if(action==2 && (it->second==3||it->second==4)) {
        const int mode=it->second,delta=y-edge_start[id];
        edge_start.erase(id);
        if((mode==3&&delta>15)||(mode==4&&delta<-15)) {
            cancel();if(mode==3)allinone_pulse();else allinone_home();return;
        }
    }
    if(action==2) contacts.erase(it);
}
extern "C" JNIEXPORT void JNICALL JNI(nativePad)(JNIEnv*,jclass,jboolean connected,jint buttons,jint lx,jint ly,jint rx,jint ry,jint lt,jint rt) {
    physical=connected;hardware=connected?Pad{uint32_t(buttons),lx,ly,rx,ry,lt,rt}:Pad{};
}
extern "C" JNIEXPORT jboolean JNICALL JNI(nativeKey)(JNIEnv*,jclass,jint hid,jint code,jboolean down) {
    if(!started) return false;
    if(allinone_editing()) {
        if(down && code>0) allinone_key(code);
        return code>0;
    }
    if(hid && (!std::strcmp(allinone_active(),"YUANA") || !std::strcmp(allinone_active(),"HELLYARD"))) {
        allinone_hid(hid,down);return true;
    }
    if(hid>0&&hid<int(held_keys.size())) {
        const bool repeat=held_keys[hid]==bool(down);
        held_keys[hid]=down;
        if(current==Profile::Gravitom||current==Profile::Casibari||current==Profile::Classic||current==Profile::Fenix||current==Profile::Kart) return true;
        if(down&&!repeat) {
            int nav=0;
            switch(hid) {case 80:nav=8;break;case 79:nav=9;break;case 82:nav=10;break;
            case 81:nav=11;break;case 40:case 44:nav=12;break;case 41:nav=15;break;}
            if(nav) {allinone_nav(nav);return true;}
        }
    }
    return false;
}
extern "C" JNIEXPORT void JNICALL JNI(nativeKeyboard)(JNIEnv*,jclass,jboolean available) {if(started) allinone_keyboard(available);}
extern "C" JNIEXPORT jint JNICALL JNI(nativeAudioFrames)(JNIEnv*,jclass) {return allinone_audio_frames();}
extern "C" JNIEXPORT jint JNICALL JNI(nativeAudioRate)(JNIEnv*,jclass) {return allinone_audio_rate();}
extern "C" JNIEXPORT void JNICALL JNI(nativeAudio)(JNIEnv* env,jclass,jshortArray arr) {
    if(!started || !arr) return;
    const int n=allinone_audio_frames()*2;
    if(env->GetArrayLength(arr)!=n)return;
    const int guest=allinone_external_id();
    if(guest>=1&&guest<=2) {
        std::array<int16_t,GuestAudioFrames*2> pcm{};
        if(n/2<=GuestAudioFrames){
            guests[guest].audio_read(pcm.data(),n/2);
            const int volume=allinone_volume();
            for(int i=0;i<n;++i)pcm[i]=int16_t(int32_t(pcm[i])*volume/100);
            env->SetShortArrayRegion(arr,0,n,pcm.data());return;
        }
    }
    env->SetShortArrayRegion(arr,0,n,allinone_audio());
}
extern "C" JNIEXPORT jint JNICALL JNI(nativeHektaRequest)(JNIEnv*,jclass) {
    if(std::strcmp(allinone_active(),"HEKTA")) return 0;
    if(allinone_hekta_take_open()) return 1;
    return allinone_hekta_take_save()?2:0;
}
extern "C" JNIEXPORT jbyteArray JNICALL JNI(nativeHektaExport)(JNIEnv* env,jclass) {
    const char* text=allinone_hekta_export();return bytes(env,text,std::strlen(text));
}
extern "C" JNIEXPORT jboolean JNICALL JNI(nativeHektaImport)(JNIEnv* env,jclass,jbyteArray arr) {
    if(!arr || env->GetArrayLength(arr)>8*1024*1024) return false;
    std::vector<char> data(size_t(env->GetArrayLength(arr)));
    env->GetByteArrayRegion(arr,0,jsize(data.size()),reinterpret_cast<jbyte*>(data.data()));
    return allinone_hekta_import(data.data(),int(data.size()))!=0;
}
extern "C" JNIEXPORT void JNICALL JNI(nativeHektaSaved)(JNIEnv*,jclass) {allinone_hekta_saved();}
extern "C" JNIEXPORT jboolean JNICALL JNI(nativeKoperRequest)(JNIEnv*,jclass) {return allinone_koper_request()!=0;}
extern "C" JNIEXPORT void JNICALL JNI(nativeKoperClear)(JNIEnv*,jclass) {allinone_koper_clear();}
extern "C" JNIEXPORT jboolean JNICALL JNI(nativeKoperAdd)(JNIEnv* env,jclass,jstring name,jbyteArray arr) {
    const auto n=str(env,name);
    if(!arr || env->GetArrayLength(arr)>8*1024*1024) return false;
    std::vector<char> data(size_t(env->GetArrayLength(arr)));
    env->GetByteArrayRegion(arr,0,jsize(data.size()),reinterpret_cast<jbyte*>(data.data()));
    return allinone_koper_add(n.c_str(),data.data(),data.size())!=0;
}
extern "C" JNIEXPORT void JNICALL JNI(nativeKoperPublish)(JNIEnv*,jclass) {allinone_koper_publish();}
extern "C" JNIEXPORT jint JNICALL JNI(nativeKoperSaveCount)(JNIEnv*,jclass) {return allinone_koper_take_save();}
extern "C" JNIEXPORT jstring JNICALL JNI(nativeKoperSaveName)(JNIEnv* env,jclass,jint i) {
    const char* name=allinone_koper_save_name(i);return name?env->NewStringUTF(name):nullptr;
}
extern "C" JNIEXPORT jbyteArray JNICALL JNI(nativeKoperSaveData)(JNIEnv* env,jclass,jint i) {
    return bytes(env,allinone_koper_save_data(i),size_t(allinone_koper_save_size(i)));
}
extern "C" JNIEXPORT void JNICALL JNI(nativeKoperFinish)(JNIEnv* env,jclass,jboolean saved,jstring message) {
    allinone_koper_finish_save(saved,str(env,message).c_str());
}

extern "C" JNIEXPORT jint JNICALL JNI(nativeGuestId)(JNIEnv*,jclass) {return started?allinone_external_id():0;}
extern "C" JNIEXPORT jstring JNICALL JNI(nativeGuestOpen)(JNIEnv* env,jclass,jint id) {
    if(id<1||id>4)return nullptr;
    guests[id].command(GuestStop);
    auto path=guests[id].create(root);guest_sequence[id]=0;
    allinone_external_status(id,path.empty()?"Engine transport failed":"Starting native engine");
    return path.empty()?nullptr:env->NewStringUTF(path.c_str());
}
extern "C" JNIEXPORT void JNICALL JNI(nativeGuestClose)(JNIEnv* env,jclass,jint id,jstring message) {
    if(id<1||id>4)return;
    guests[id].command(GuestStop);guests[id].close();
    allinone_external_status(id,str(env,message).c_str());
}

extern "C" JNIEXPORT jboolean JNICALL JNI(nativeGuestHasFrame)(JNIEnv*,jclass,jint id) {
    return id>=1&&id<=4&&guest_sequence[id]!=0;
}
