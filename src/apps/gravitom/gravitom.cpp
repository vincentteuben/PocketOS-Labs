// GRAVITOM - a native PocketOS FENIX arcade app
#include "gravitom.h"
#include "render.h"
#include "sound.h"
#include "pocketos/resource.h"
#include <cstdio>
#include <cstring>

namespace gravitom {
namespace {
using Theme=PocketOSThemeColor;
using Size=PocketOSTextSize;
enum Mode { Overview,Aiming,Launching,Running,Result,Returning };
Robot body;
Renderer renderer;
Sound sound;
Particles sparks{};
Showtime show{};
Mode state=Overview;
int aim_step=0;
Target target=TargetTorso;
float angle_blend=0;
View angle_destination=aim_view();
OverviewOrbit orbit;
View overview=overview_view();
constexpr int MIN_FORCE=10, MAX_FORCE=100;
int force=MAX_FORCE; // Keep a player's tuning between attempts.
float blend=0,closeup=0,flight=0,yaw=0,pitch=.12f,accum=0,flash=0;
float slow=0,slow_cooldown=0,voice_cooldown=0,hit_cooldown=0,cinema_time=0;
// The arena clock is presentation-only and never resets on TRY AGAIN.
float arena_phase=0,result_age=0;
View flight_from=overview_view(),running_view=overview_view(),result_from=overview_view();
uint32_t last=0;
unsigned particle_cursor=0;
int best=0;
uint32_t primary=0;
bool direction_neutral=true;
float force_fraction=0;
bool initialized=false,streaming=false,drag=false,slider=false,orbit_drag=false,theme_dark=false;
const char* reaction="";
struct Save { char tag[4]; uint32_t score; };

int foot(PocketOSAppContext& c){return c.height()-76;}
int power_x(PocketOSAppContext& c){return c.width()>=1000?318:24;}
int power_width(PocketOSAppContext& c){return std::max(40,int(c.width())-244-power_x(c)-82);}
bool power_hit(PocketOSAppContext& c,int x,int y){
    return y>=foot(c)&&x>=power_x(c)-12&&x<c.width()-244;
}
void set_power(PocketOSAppContext& c,int x){
    const float position=std::clamp(float(x-power_x(c))/power_width(c),0.f,1.f);
    force=MIN_FORCE+int(position*(MAX_FORCE-MIN_FORCE)+.5f);
}
uint16_t ink(PocketOSAppContext& c){return c.theme_color(Theme::Text);}
void sfx(Cue cue,float strength=.7f){if(streaming)sound.play(cue,strength);}
void clear_effects(){
    show={};result_age=0;sparks={};particle_cursor=0;flash=slow=slow_cooldown=voice_cooldown=hit_cooldown=cinema_time=0;reaction="";
}
View current_view(){
    if(state==Returning)return return_view(flight_from,flight,overview);
    if(state==Result)return view_between(result_from,cinema_result_view(body,closeup,result_age),closeup);
    if(state==Running){
        View view=running_view;
        // A damped camera jolt on actual impact; never affects the physics.
        float amount=flash*.39f;
        view.eye.x+=std::sin(cinema_time*57)*amount;
        view.eye.y+=std::cos(cinema_time*71)*amount;
        view.focal+=7*std::min(1.f,flash*2);
        return view;
    }
    if(state==Aiming&&aim_step==1)return aim_flight(blend,overview,target_view());
    if(state==Aiming&&aim_step==2&&angle_blend<1.f)return view_between(target_view(),angle_destination,angle_blend);
    if(state==Aiming||state==Launching)return aim_flight(blend,overview,angle_destination);
    return overview;
}
void reset_round(){
    body.reset();state=Overview;blend=0;closeup=flight=accum=0;
    yaw=0;pitch=.12f;aim_step=0;target=TargetTorso;angle_blend=0;clear_effects();drag=slider=orbit_drag=false;
}
bool can_select(){return state==Aiming&&aim_step==1&&blend>=.999f;}
bool can_aim(){return state==Aiming&&aim_step==2&&blend>=.999f&&angle_blend>=.999f;}
void select_target(PocketOSAppContext& c,int x,int y){
    target=pick_target(display_pose(body,show),current_view(),c.width(),foot(c)-62,float(x),float(y-62),target);
}
void confirm_target(){
    if(!can_select())return;
    aim_step=2;angle_blend=0;angle_destination=angle_view(body.target_point(target));
    sfx(Cue::Whoosh,.35f);
}
void enter_aim(){
    if(state!=Overview)return;
    state=Aiming;aim_step=1;angle_blend=0;drag=slider=orbit_drag=false;sfx(Cue::Whoosh);
}
void return_to_overview(){
    if(state!=Result)return;
    flight_from=current_view();
    state=Returning;flight=0;drag=slider=orbit_drag=false;clear_effects();
    sfx(Cue::Whoosh);
}
void launch(){
    if(!can_aim())return;
    state=Launching;drag=slider=orbit_drag=false;sfx(Cue::Charge,force*.01f);
}
void impact(){
    const auto& hit=body.impact;
    const bool hard=hit.force>4.5f||hit.fracture;
    const float strength=std::clamp(hit.force/8.f,.20f,1.f);
    if(hit.fracture)sfx(Cue::Crack,strength);
    if(hit_cooldown<=0){sfx(hit.stair?Cue::Step:Cue::Hit,strength);hit_cooldown=.09f;}
    show.hit(hit.p,strength,hit.fracture,hit.stair);
    if(hard&&voice_cooldown<=0){
        reaction=hit.fracture?"CRACK!  OUCH!":"OOH!";
        sfx(hit.fracture?Cue::Ouch:Cue::Ah,strength);
        voice_cooldown=.65f;
    }else if(!hard&&flash<=0)reaction=hit.stair?"THUD!":"";
    flash=std::max(flash,hard?.48f:.19f);
    if(hard&&slow_cooldown<=0){slow=.22f;slow_cooldown=.75f;}
    const unsigned count=hit.fracture?16:7;
    for(unsigned i=0;i<count;++i){
        float a=float(i)*6.2831853f/count+cinema_time;
        float speed=1.6f+.13f*std::min(hit.force,9.f);
        sparks[particle_cursor++%sparks.size()]={hit.p,{std::cos(a)*speed,1.3f+float(i%3)*.65f,std::sin(a)*speed},.38f+float(i%3)*.07f};
    }
}
bool scene(void* user,uint16_t* pixels){
    auto& c=*static_cast<PocketOSAppContext*>(user);
    int w=c.width(),h=c.height(),top=62,bottom=foot(c);
    // FENIX writes directly into the Core-owned RGB565 surface.
    std::fill_n(pixels,size_t(w)*h,c.theme_color(Theme::Background));
    return renderer.draw(pixels+size_t(w)*top,w,bottom-top,w,body,current_view(),yaw,pitch,(state==Aiming&&aim_step==2),theme_dark,&sparks,arena_phase,&show);
}
void button(PocketOSAppContext& c,int x,int y,int w,int h,const char* text,bool selected=false){
    c.gui_button(x,y,w,h,"",false,selected);
    int height=24;
    while(height>12&&c.text_width_at_height(text,Size::Small,height)>w-10)--height;
    int tw=c.text_width_at_height(text,Size::Small,height);
    c.text_at_height(x+(w-tw)/2,y+(h-height)/2,Size::Small,height,selected?0xffff:ink(c),text);
}
void centered(PocketOSAppContext& c,int y,int height,uint16_t color,const char* text){
    while(height>18&&c.text_width_at_height(text,Size::Normal,height)>c.width()-24)--height;
    int tw=c.text_width_at_height(text,Size::Normal,height);
    c.text_at_height((c.width()-tw)/2,y,Size::Normal,height,color,text);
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
    std::snprintf(record,sizeof(record),show.record&&state==Result?"NEW BEST  %05d":"BEST  %05d",best);
    uint16_t overlay=theme_dark?0xffff:0x0010;
    if(state==Result){
        // Original arcade reveal: letterbox, title slam and animated score.
        // Leave the actual 3D dummy centre-frame and the sole action below.
        const char* title=body.stair_steps==0?"MISSED THE STAIRS!":body.stair_steps==1?"GLANCING BLOW!":body.stair_breaks>=3?"STAIR SLAM!":"WIPEOUT!";
        c.fill_rect(0,62,w,70,0,0x1082);
        centered(c,73,42+int(14*(1-ease(std::min(1.f,closeup*3)))),0xffff,title);
        const int panel_w=std::min(350,w/3);
        c.fill_rect(12,145,panel_w,178,12,c.theme_color(Theme::Surface));
        c.text_at_height(25,154,Size::Small,22,ink(c),"FINAL SCORE");
        const int shown=int(body.score*ease(std::min(1.f,closeup*1.7f))+.5f);
        std::snprintf(score,sizeof(score),"%05d",shown);
        int score_h=64+int(10*std::sin(3.14159265f*std::min(1.f,closeup*1.6f)));
        while(score_h>26&&c.text_width_at_height(score,Size::Normal,score_h)>panel_w-26)--score_h;
        c.text_at_height(25,182,Size::Normal,score_h,ink(c),score);
        std::snprintf(status,sizeof(status),"%d steps / %d flips / %d damage",body.stair_steps,body.flips,body.damaged);
        int status_h=21;
        while(status_h>12&&c.text_width_at_height(status,Size::Small,status_h)>panel_w-26)--status_h;
        c.text_at_height(25,256,Size::Small,status_h,ink(c),status);
        c.text_at_height(25,285,Size::Small,20,ink(c),record);
    }else if(state==Running){
        std::snprintf(score,sizeof(score),"%05d",body.score);
        c.text_at_height(18,76,Size::Normal,38,overlay,score);
        std::snprintf(status,sizeof(status),"%d STEPS  /  %d FLIPS",body.stair_steps,body.flips);
        c.text_at_height(18,120,Size::Small,20,overlay,status);
        if(flash>0&&*reaction){
            // Short impact title; accent colour is readable in either theme.
            int width=c.text_width_at_height(reaction,Size::Normal,32)+32;
            c.fill_rect((w-width)/2,72,width,46,8,0x1082);
            centered(c,79,32,0xff45,reaction);
        }
    }else if(state==Overview||state==Aiming){
        c.text_at_height(w-c.text_width_at_height(record,Size::Normal,28)-18,76,Size::Normal,28,overlay,record);
        if(can_select()){
            // Screen-space hit markers use the exact FENIX perspective and
            // animated pose. No guessed screen coordinates or DOM overlays.
            Robot pose=display_pose(body,show);
            for(int i=0;i<TargetCount;++i){
                V p=screen_point(current_view(),pose.target_point(Target(i)),w,y-62);
                int px=int(p.x+.5f),py=int(p.y+.5f)+62;
                bool selected=target==Target(i);int radius=selected?13:8;
                c.fill_rect(px-radius,py-radius,radius*2,radius*2,radius,selected?0xffff:0x1082);
                c.fill_rect(px-radius+3,py-radius+3,radius*2-6,radius*2-6,radius-3,selected?c.theme_color(Theme::AccentBright):0xffff);
            }
            c.text_at_height(20,y+8,Size::Small,22,ink(c),"1/2   TAP THE BODY");
            c.text_at_height(20,y+37,Size::Normal,26,c.theme_color(Theme::AccentBright),target_name(target));
        }else if(can_aim()){
            const int x=power_x(c),width=power_width(c);
            if(w>=1000){
                c.text_at_height(20,y+10,Size::Small,19,ink(c),"2/2   DRAG ARROW");
                c.text_at_height(20,y+38,Size::Small,20,c.theme_color(Theme::AccentBright),target_name(target));
            }
            c.text_at_height(x,y+6,Size::Small,18,ink(c),"FORCE");
            c.fill_rect(x-5,y+32,width+10,26,12,c.theme_color(Theme::Background));
            c.gui_progress(x,y+38,width,float(force-MIN_FORCE)/(MAX_FORCE-MIN_FORCE),c.theme_color(Theme::AccentBright),true);
            char percent[16];std::snprintf(percent,sizeof(percent),"%d%%",force);
            c.text_at_height(x+width+12,y+30,Size::Small,21,ink(c),percent);
        }
    }
    const char* action=state==Overview?"AIM":state==Result?"TRY AGAIN":state==Returning?"RETURNING":
        state==Running?"IMPACT":state==Launching?"DISMOUNTING":can_select()?"ANGLE":can_aim()?"DISMOUNT":"AIMING";
    button(c,w-244,y+9,232,58,action,state==Overview||can_select()||can_aim()||state==Result);
}

void init(PocketOSAppContext& c){
    if(!initialized){
        reset_round();initialized=true;
        Save s{};size_t bytes=0;
        // Scoring changed: never compare a V1 record earned by a floor exploit.
        if(c.read_file(SAVE_PATH,&s,sizeof(s),bytes)&&bytes==sizeof(s)&&!std::memcmp(s.tag,"GRV2",4)&&s.score<=10000000)best=int(s.score);
    }
    streaming=c.stream_pcm([](void*,int16_t* out,size_t frames){sound.render(out,frames);},nullptr);
    c.set_core_mode(PocketOSCoreMode::NoBrakes);
    last=c.millis();accum=0;
    primary=uint32_t(c.service_int("INPUT","primary_count"));direction_neutral=true;force_fraction=0;
}
void exit(PocketOSAppContext& c){
    if(streaming)c.stream_pcm(nullptr,nullptr);
    streaming=false;drag=slider=orbit_drag=false;
    c.set_core_mode(PocketOSCoreMode::SleepyCore);
}
void update(PocketOSAppContext& c){
    const auto now=c.millis();
    float dt=std::min(.10f,float(now-last)/1000);last=now;
    theme_dark=c.service_bool("THEME","dark");cinema_time+=dt;arena_phase=advance_arena_phase(arena_phase,dt);
    // PocketOS INPUT: gamepad and keys follow the same two-stage state machine
    // as direct touch, including the deliberate camera transitions.
    const float mx=c.service_float("INPUT","move_x"),my=c.service_float("INPUT","move_y");
    const auto action=uint32_t(c.service_int("INPUT","primary_count"));
    const bool next=action!=primary;primary=action;
    const bool direction=std::abs(mx)>.5f||std::abs(my)>.5f;
    if(state==Overview&&direction){orbit.drag(mx*170*dt,my*170*dt);overview=orbit.view();}
    if(can_select()&&direction&&direction_neutral){
        const int offset=std::abs(mx)>std::abs(my)?(mx>0?1:-1):(my>0?1:-1);
        target=Target((int(target)+offset+TargetCount)%TargetCount);
    }
    direction_neutral=!direction;
    if(can_aim()){
        drag_arrow(yaw,pitch,mx*170*dt,my*170*dt);
        force_fraction-=c.service_float("INPUT","look_y")*60*dt;
        const int delta=int(force_fraction);force_fraction-=delta;force=std::clamp(force+delta,MIN_FORCE,MAX_FORCE);
    }
    if(next){
        if(state==Overview)enter_aim();
        else if(state==Result)return_to_overview();
        else if(can_select())confirm_target();
        else if(can_aim())launch();
    }
    show.advance(dt);
    if(state==Returning){
        flight=std::min(1.f,flight+dt/1.35f);blend=flight;
        if(flight>=1.f)reset_round();
    }else if(state==Result){
        closeup=std::min(1.f,closeup+dt/1.75f);if(closeup>=1.f)result_age+=dt;
    }else{
        const float target=state==Aiming?1.f:0.f;
        // The overview waits for a new press; the aim flight is deliberate.
        float move=dt*(state==Aiming?1.1f:2.7f);blend+=std::clamp(target-blend,-move,move);
    }
    if(state==Aiming&&aim_step==2)angle_blend=std::min(1.f,angle_blend+dt*2.7f);
    if(state==Launching&&blend<=.001f){
        show.hit(body.target_point(target),force*.01f,false,false);
        body.launch(yaw,pitch,force*.01f,target);sfx(Cue::Launch,force*.01f);sfx(Cue::Ooh);
        state=Running;running_view=overview;accum=0;voice_cooldown=.45f;
    }
    if(state==Running){
        // Presentation-only slow motion: fixed 120 Hz physics steps, unchanged
        // collision/score determinism for the same launch.
        accum+=dt*(slow>0?.36f:1.f);
        for(int i=0;i<12&&accum>=DT;++i){
            body.step();accum-=DT;
            if(body.impact.force>0)impact();
        }
        View target=tracking_view(body,std::min(1.f,body.ticks/300.f));
        const float follow=1-std::exp(-dt*2.8f);
        running_view={mix(running_view.eye,target.eye,follow),mix(running_view.at,target.at,follow),
            running_view.focal+(target.focal-running_view.focal)*follow};
        if(body.finished){
            result_from=current_view();state=Result;closeup=0;flash=slow=0;
            sfx(Cue::Finale);
            if(body.score>best){
                show.record=true;sfx(Cue::Record);best=body.score;Save s{{'G','R','V','2'},uint32_t(best)};
                c.write_file(SAVE_PATH,&s,sizeof(s));
            }
        }
    }
    flash=std::max(0.f,flash-dt);slow=std::max(0.f,slow-dt);
    slow_cooldown=std::max(0.f,slow_cooldown-dt);voice_cooldown=std::max(0.f,voice_cooldown-dt);
    hit_cooldown=std::max(0.f,hit_cooldown-dt);
    for(auto& particle:sparks)if(particle.life>0){
        particle.life=std::max(0.f,particle.life-dt);
        particle.velocity.y-=5.8f*dt;particle.p+=particle.velocity*dt;
    }
    // Derived presentation parameters: no gameplay state changed.
    show.time=arena_phase;show.power=force*.01f;
    show.idle=state==Overview||state==Aiming||state==Launching;
    show.target=target;show.aim=can_aim();show.charge=state==Launching?std::sin(3.14159265f*blend):0;
    show.impact_flash=std::min(1.f,flash*2.f);
    show.finale=state==Result?closeup*1.75f+result_age:0;
    sound.set_scene(state==Running||state==Launching?MusicScene::Action:state==Aiming?MusicScene::Aim:
        state==Result?MusicScene::Result:MusicScene::Arena);
    draw(c);c.invalidate();
}
bool event(PocketOSAppContext& c,const PocketOSEvent& e){
    int y=foot(c),w=c.width();
    switch(e.type){
    case PocketOSEventType::Tap:
        // Silk sends Tap before DragEnd. A captured slider finger can never
        // release on the DISMOUNT button and accidentally start the round.
        if(slider){if(can_aim())set_power(c,e.x);break;}
        if(drag||orbit_drag)break;
        if(e.y<62){
            if(e.x<100)c.launch_app("LAUNCHER");
            else if(e.x>w-126)c.service_set_bool("THEME","toggle",true);
        }else if(e.y>=y&&e.x>=w-244){
            if(state==Overview)enter_aim();
            else if(state==Result)return_to_overview();
            else if(can_select())confirm_target();
            else launch();
        }else if(can_select()&&e.y>62&&e.y<y)select_target(c,e.x,e.y);
        else if(can_aim()&&power_hit(c,e.x,e.y))set_power(c,e.x);
        break;
    case PocketOSEventType::DragStart:
        if(state==Overview&&e.y>62&&e.y<y){orbit_drag=true;break;}
        if(!can_aim())return false;
        if(power_hit(c,e.x,e.y)){slider=true;set_power(c,e.x);}
        else if(e.y>62&&e.y<y)drag=true;
        else return false;
        break;
    case PocketOSEventType::Drag:
        if(state==Overview&&orbit_drag){orbit.drag(e.dx,e.dy);overview=orbit.view();break;}
        if(!can_aim())return false;
        if(slider)set_power(c,e.x);
        else if(drag)drag_arrow(yaw,pitch,e.dx,e.dy);
        else return false;
        break;
    case PocketOSEventType::DragEnd:drag=slider=orbit_drag=false;break;
    case PocketOSEventType::SwipeLeft:case PocketOSEventType::SwipeRight:
    case PocketOSEventType::SwipeUp:case PocketOSEventType::SwipeDown:return drag||slider||orbit_drag;
    default:return false;
    }
    c.invalidate();return true;
}
}
const Robot& robot(){return body;}
int mode(){return state;}
float arena_animation_phase(){return arena_phase;}
float camera(){return blend;}
float result_camera(){return closeup;}
float camera_focus_error(){return length(current_view().at-result_view(body).at);}
float overview_yaw(){return orbit.yaw;}
float overview_tilt(){return orbit.tilt;}
int aim_phase(){return state==Aiming?(can_select()?1:can_aim()?2:0):0;}
int selected_target(){return int(target);}
float direction_yaw(){return yaw;}
float direction_pitch(){return pitch;}
int launch_force(){return force;}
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
