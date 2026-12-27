// PocketOS Labs - real Silk launcher host for Neverball.
#include "pocketos/internal.h"
#include "apps/launcher/runtime.h"
#include "apps/launcher/layout.h"
#include "apps/hello_world/runtime.h"
#include "apps/theme/runtime.h"
#include "apps/fountain/runtime.h"
#include <emscripten.h>
#include <array>
#include <cstring>
#include <memory>
#include <deque>

namespace {
constexpr int W=640,H=480;
std::array<uint16_t,W*H> frame{},presented{};
std::unique_ptr<PocketOS> os;
double epoch=0;
struct Touch {int x,y;bool down;};
std::deque<Touch> touches;
Touch current{};
bool home=false;
bool init(void*,PocketOSPlatformState* state){
    state->video_ready=true;state->touch_ready=true;state->buttons_ready=true;
    return true;
}
void update(void*,PocketOSPlatformState* state){
    if(!touches.empty()){current=touches.front();touches.pop_front();}
    state->touch_x=current.x;state->touch_y=current.y;state->touching=current.down;
    if(home){home=false;pocketos::S(os.get())->silk.home(*os);}
}
uint16_t* buffer(void*,size_t* capacity){*capacity=frame.size();return frame.data();}
void blit(void*,int x,int y,int w,int h,const uint16_t* pixels,int stride){
    if(x<0||y<0||w<1||h<1||x+w>W||y+h>H)return;
    for(int row=0;row<h;++row)std::memcpy(presented.data()+(y+row)*W+x,pixels+row*stride,size_t(w)*2);
}
void app(PocketOSAppContext& c){
    c.clear(c.theme_color(PocketOSThemeColor::Background));
    c.center_text("NEVERBALL",H/2-20,PocketOSTextSize::Normal,c.theme_color(PocketOSThemeColor::Text));
}
}

PocketOSApp* pocket_os_default_apps(size_t& count){
    static PocketOSApp apps[]={pocket_os_launcher_app(),{},pocket_os_hello_world_app(),pocket_os_fountain_app(),pocket_os_theme_app()};
    auto& game=apps[1];
    std::memcpy(game.id,"NEVERBALL",10);
    game.description="Neverball FENIX";
    game.fullscreen=true;game.update=app;game.accent=0x5D67;
    game.manifest.display_name="Neverball";
    game.manifest.required_capabilities=PocketOSCapabilityVideo;
    count=sizeof(apps)/sizeof(apps[0]);
    return apps;
}
PocketOSPlatform pocket_os_platform_default(){return {};}
PocketOSPlatform pocket_os_platform_null(){return {};}

extern "C" {
EMSCRIPTEN_KEEPALIVE int nb_shell_start(){
    if(os)return 1;
    epoch=emscripten_get_now();
    PocketOSPlatform p{};
    p.video_width=W;p.video_height=H;p.video_format=PocketOSPixelFormat::RGB565;
    p.init=init;p.update=update;
    p.millis=[](void*){return uint32_t(emscripten_get_now()-epoch);};
    p.micros=[](void*){return uint32_t((emscripten_get_now()-epoch)*1000);};
    p.video_framebuffer=buffer;p.video_blit_rgb565=blit;
    os=std::make_unique<PocketOS>(p);
    if(!os->init())return 0;
    os->set_target_fps(60);return 1;
}
EMSCRIPTEN_KEEPALIVE void nb_shell_home(){home=true;}
EMSCRIPTEN_KEEPALIVE void nb_shell_touch(int x,int y,int down){if(touches.size()<64)touches.push_back({x,y,down!=0});}
EMSCRIPTEN_KEEPALIVE void nb_shell_step(){if(os)os->loop();}
EMSCRIPTEN_KEEPALIVE const uint16_t* nb_shell_pixels(){return presented.data();}
EMSCRIPTEN_KEEPALIVE int nb_shell_tile_x(){pocketos_launcher::Layout l(W,H,5);return l.x(0)+l.tile_width/2;}
EMSCRIPTEN_KEEPALIVE int nb_shell_tile_y(){pocketos_launcher::Layout l(W,H,5);return l.y(0)+l.tile_height/2;}
EMSCRIPTEN_KEEPALIVE int nb_shell_mode(){
    if(!os)return 0;
    auto* s=pocketos::S(os.get());
    if(s->boot_active||s->silk.transition_active())return 0;
    const char* id=s->apps[s->current_app].id;
    return std::strcmp(id,"NEVERBALL")==0?2:std::strcmp(id,"LAUNCHER")==0?1:3;
}
}
