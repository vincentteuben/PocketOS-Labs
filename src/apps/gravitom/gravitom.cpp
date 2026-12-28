// GRAVITOM - a native PocketOS FENIX arcade app
#include "gravitom.h"
#include "render.h"
#include "pocketos/game.h"
#include "pocketos/resource.h"
#include "../casibari/sound.h"
#include <cstdio>
#include <cstring>

namespace gravitom {
namespace {
using Theme=PocketOSThemeColor;
using Size=PocketOSTextSize;
enum Mode { Ready,Aiming,Launching,Running,Result,Returning };
Robot body;
Renderer renderer;
casibari::Sound sound; // Reuse the Labs PCM effect synth, not its music.
pocketos::game::World sparks;
std::array<pocketos::game::EntityId,8> spark_ids{};
Mode state=Ready;
float blend=0,closeup=0,flight=0,yaw=0,pitch=.12f,force=.7f,accum=0,flash=0;
View flight_from=overview_view();
uint32_t last=0;
int best=0;
bool initialized=false,streaming=false,drag=false,slider=false,theme_dark=false;
struct Save { char tag[4]; uint32_t score; };
int foot(PocketOSAppContext& c){return c.height()-76;}
uint16_t ink(PocketOSAppContext& c){return c.theme_color(Theme::Text);}
void sfx(casibari::Sfx s){if(streaming)sound.play(s);}
View current_view(){
    if(state==Returning)return return_view(flight_from,flight);
    if(state==Result)return view_between(overview_view(),result_view(body),closeup);
    return view_between(overview_view(),aim_view(),blend);
}
void reset_round(float starting_blend) {
    body.reset();state=Aiming;blend=starting_blend;closeup=flight=accum=0;
    yaw=0;pitch=.12f;sparks.clear();flash=0;drag=slider=false;
}
bool can_aim(){return state==Aiming&&blend>=.999f;}
void return_to_aim(){
    if(state==Returning)return;
    if(state==Aiming){reset_round(blend);return;}
    flight_from=current_view();
    state=Returning;flight=0;drag=slider=false;flash=0;sparks.clear();
    sfx(casibari::Sfx::Select);
}
void launch(){
    if(!can_aim())return;
    state=Launching;drag=slider=false;
}
void impact(PocketOSAppContext& c){
    sfx(body.impact.force>4.5f?casibari::Sfx::Thud:casibari::Sfx::Clink);
    flash=.55f;sparks.clear();
    for(unsigned i=0;i<spark_ids.size();++i){
        spark_ids[i]=sparks.create();
        auto* e=sparks.get(spark_ids[i]);
        if(e){float a=i*6.2831853f/spark_ids.size();
            e->transform={float(c.width()-105),110,1,0};
            e->velocity={std::cos(a)*125,std::sin(a)*95};}
    }
}
bool scene(void* user,uint16_t* pixels){
    auto& c=*static_cast<PocketOSAppContext*>(user);
    int w=c.width(),h=c.height(),top=62,bottom=foot(c);
    // FENIX writes directly into the Core-owned RGB565 surface.
    std::fill_n(pixels,size_t(w)*h,c.theme_color(Theme::Background));
    return renderer.draw(pixels+size_t(w)*top,w,bottom-top,w,body,current_view(),yaw,pitch,
        state==Aiming,theme_dark);
}
void button(PocketOSAppContext& c,int x,int y,int w,int h,const char* text,bool selected=false){
    c.gui_button(x,y,w,h,"",false,selected);
    int height=24;
    while(height>12&&c.text_width_at_height(text,Size::Small,height)>w-10)--height;
    int tw=c.text_width_at_height(text,Size::Small,height);
    c.text_at_height(x+(w-tw)/2,y+(h-height)/2,Size::Small,height,selected?0xffff:ink(c),text);
}
void draw(PocketOSAppContext& c){
    if(c.hidden())return;
    c.draw_rgb565_frame(c.width(),c.height(),scene,&c,true);
    int w=c.width(),y=foot(c);
    c.fill_rect(0,0,w,62,0,c.theme_color(Theme::Background));
    c.fill_rect(0,y,w,76,0,c.theme_color(Theme::Surface));
    button(c,10,7,82,48,"HOME");
    c.text_at_height(110,16,Size::Normal,30,ink(c),"GRAVITOM");
    c.text_at_height(w-234,21,Size::Small,22,ink(c),"FENIX");
    button(c,w-124,7,114,48,theme_dark?"LIGHT":"DARK");
    char score[48],record[48],status[64];
    std::snprintf(score,sizeof(score),"SCORE  %05d",body.score);
    std::snprintf(record,sizeof(record),"BEST  %05d",best);
    uint16_t overlay=theme_dark?0xffff:0x0010;
    if(state==Result){
        // Keep the centre of the frame free for the fallen robot.
        const int panel_w=std::min(350,w/3);
        c.fill_rect(12,74,panel_w,152,12,c.theme_color(Theme::Surface));
        c.text_at_height(25,84,Size::Small,22,ink(c),"FINAL SCORE");
        std::snprintf(score,sizeof(score),"%05d",body.score);
        int score_h=64;
        while(score_h>26&&c.text_width_at_height(score,Size::Normal,score_h)>panel_w-26)--score_h;
        c.text_at_height(25,112,Size::Normal,score_h,ink(c),score);
        std::snprintf(status,sizeof(status),"%d impacts / %d damaged",body.hits,body.damaged);
        c.text_at_height(25,187,Size::Small,19,ink(c),status);
        c.text_at_height(w-c.text_width_at_height(record,Size::Normal,28)-18,76,Size::Normal,28,overlay,record);
    }else if(state==Returning){
        c.text_at_height(18,76,Size::Normal,26,overlay,"Returning to start...");
    }else{
        c.text_at_height(18,76,Size::Normal,28,overlay,score);
        c.text_at_height(w-c.text_width_at_height(record,Size::Normal,28)-18,76,Size::Normal,28,overlay,record);
        const char* message=state==Aiming?(can_aim()?"Drag arrow to aim  |  Set force  |  Dismount":"Moving into aim position..."):
            state==Launching?"Returning to overview...":"Impact test in progress";
        c.text_at_height(18,118,Size::Small,20,overlay,message);
        if(body.hits>0){
            std::snprintf(status,sizeof(status),"IMPACTS %d  /  DAMAGED PARTS %d",body.hits,body.damaged);
            c.text_at_height(18,145,Size::Small,19,overlay,status);
        }
    }
    if(flash>0){
        for(auto id:spark_ids)if(auto* e=sparks.get(id))
            c.fill_circle(int(e->transform.x),int(e->transform.y),2+int(flash*5),0xfda0);
    }
    int launch_x=w-244,force_x=318,force_w=std::max(40,launch_x-force_x-82);
    button(c,10,y+9,138,58,"AIM",state==Aiming);
    button(c,160,y+9,138,58,"RESET");
    c.text_at_height(force_x,y+6,Size::Small,18,ink(c),"FORCE");
    c.fill_rect(force_x-5,y+32,force_w+10,26,12,c.theme_color(Theme::Background));
    c.gui_progress(force_x,y+38,force_w,force,c.theme_color(Theme::AccentBright),true);
    char percent[16];std::snprintf(percent,sizeof(percent),"%d%%",int(force*100+.5f));
    c.text_at_height(force_x+force_w+12,y+30,Size::Small,21,ink(c),percent);
    button(c,launch_x,y+9,232,58,state==Running?"RUNNING":state==Result?"TRY AGAIN":state==Returning?"RETURNING":"DISMOUNT",can_aim()||state==Result);
}
void init(PocketOSAppContext& c){
    if(!initialized){
        reset_round(0);initialized=true;
        Save s{};size_t bytes=0;
        if(c.read_file(SAVE_PATH,&s,sizeof(s),bytes)&&bytes==sizeof(s)&&!std::memcmp(s.tag,"GRV1",4)&&s.score<=10000000)best=int(s.score);
    }
    streaming=c.stream_pcm([](void*,int16_t* out,size_t frames){sound.render(out,frames);},nullptr);
    c.set_core_mode(PocketOSCoreMode::NoBrakes);
    last=c.millis();accum=0;
}
void exit(PocketOSAppContext& c){
    if(streaming)c.stream_pcm(nullptr,nullptr);
    streaming=false;drag=slider=false;
    c.set_core_mode(PocketOSCoreMode::SleepyCore);
}
void update(PocketOSAppContext& c){
    const auto now=c.millis();
    float dt=std::min(.10f,float(now-last)/1000);last=now;
    theme_dark=c.service_bool("THEME","dark");
    if(state==Returning){
        flight=std::min(1.f,flight+dt/1.35f);
        blend=flight;
        if(flight>=1.f)reset_round(1);
    }else if(state==Result){
        closeup=std::min(1.f,closeup+dt/1.10f);
    }else{
        const float target=state==Aiming?1.f:0.f;
        float move=dt*2.7f;
        blend+=std::clamp(target-blend,-move,move);
    }
    if(state==Launching&&blend<=.001f){
        body.launch(yaw,pitch,force);sfx(casibari::Sfx::Push);state=Running;accum=0;
    }
    if(state==Running){
        accum+=dt;
        for(int i=0;i<12&&accum>=DT;++i){
            body.step();accum-=DT;
            if(body.impact.force>0)impact(c);
        }
        if(body.finished){
            state=Result;closeup=0;
            if(body.score>best){
                best=body.score;Save s{{'G','R','V','1'},uint32_t(best)};
                c.write_file(SAVE_PATH,&s,sizeof(s));
            }
        }
    }
    flash=std::max(0.f,flash-dt);sparks.update(dt);
    draw(c);c.invalidate();
}
void power(PocketOSAppContext& c,int x){
    int width=std::max(40,int(c.width())-244-318-82);
    force=std::clamp(float(x-318)/width,.10f,1.f);
}
bool event(PocketOSAppContext& c,const PocketOSEvent& e){
    int y=foot(c),w=c.width();
    switch(e.type){
    case PocketOSEventType::Tap:
        if(e.y<62){
            if(e.x<100)c.launch_app("LAUNCHER");
            else if(e.x>w-126)c.service_set_bool("THEME","toggle",true);
        }else if(e.y>=y){
            if(e.x<148){if(state==Result)return_to_aim();}
            else if(e.x<308)return_to_aim();
            else if(e.x>=w-244){if(state==Result)return_to_aim();else launch();}
            else if(can_aim())power(c,e.x);
        }
        break;
    case PocketOSEventType::DragStart:
        if(!can_aim())return false;
        if(e.y>=y&&e.x>=318&&e.x<w-244){slider=true;power(c,e.x);}
        else if(e.y>62&&e.y<y){drag=true;}
        else return false;
        break;
    case PocketOSEventType::Drag:
        if(slider)power(c,e.x);
        else if(drag){drag_arrow(yaw,pitch,e.dx,e.dy);}
        else return false;
        break;
    case PocketOSEventType::DragEnd: drag=slider=false;break;
    case PocketOSEventType::SwipeLeft:case PocketOSEventType::SwipeRight:
    case PocketOSEventType::SwipeUp:case PocketOSEventType::SwipeDown:return drag||slider;
    default:return false;
    }
    c.invalidate();return true;
}
}
const Robot& robot(){return body;}
int mode(){return state;}
float camera(){return blend;}
float result_camera(){return closeup;}
float camera_focus_error(){return length(current_view().at-result_view(body).at);}
float direction_yaw(){return yaw;}
float direction_pitch(){return pitch;}
int high_score(){return best;}
PocketOSApp descriptor(){
    PocketOSApp app{};
    std::memcpy(app.id,"GRAVITOM",9);app.description="Articulated FENIX impact test";
    app.icon=pocket_os_app_icon("FLAPPY");app.init=init;app.update=update;app.exit=exit;app.event=event;
    app.accent=0x259f;app.favourite=true;app.fullscreen=true;
    app.permissions=PocketOSPermissionStorageRead|PocketOSPermissionStorageWrite;
    app.manifest.display_name="GRAVITOM";
    app.manifest.required_capabilities=PocketOSCapabilityVideo|PocketOSCapabilityTouch;
    app.manifest.optional_capabilities=PocketOSCapabilityAudioOut|PocketOSCapabilityStorage;
    return app;
}
}
