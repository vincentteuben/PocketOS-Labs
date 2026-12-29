// GRAVITOM - a native PocketOS FENIX arcade app
#include "gravitom.h"
#include "render.h"
#include "sound.h"
#include "replay.h"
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
bool initialized=false,streaming=false,drag=false,slider=false,orbit_drag=false,theme_dark=false;
const char* reaction="";
ReplaySave tape;
bool replaying=false,replay_touch=false;
int previous_force=MAX_FORCE;
unsigned record_count=0;
float overview_idle=0,key_repeat=0,power_repeat=0;
int target_axis=0,power_axis=0;
uint32_t keys[3]{};
constexpr float ATTRACT_SECONDS=5.f;
constexpr const char* KEY_NAMES[]={"primary_count","secondary_count","reset_count"};

View idle_view(){
    OverviewOrbit o=orbit;
    o.yaw+=TAU*ease(std::min(1.f,overview_idle/ATTRACT_SECONDS));
    return o.view();
}
void activity(){overview_idle=0;}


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
    return state==Overview?idle_view():overview;
}
void reset_round(){
    if(replaying)force=previous_force;
    replaying=false;activity();overview=orbit.view();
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
    overview=current_view();activity();state=Aiming;aim_step=1;angle_blend=0;drag=slider=orbit_drag=false;sfx(Cue::Whoosh);
}
void return_to_overview(){
    if(state!=Result)return;
    flight_from=current_view();overview=orbit.view();
    state=Returning;flight=0;drag=slider=orbit_drag=false;clear_effects();
    sfx(Cue::Whoosh);
}
void launch(){
    if(!can_aim())return;
    state=Launching;drag=slider=orbit_drag=false;sfx(Cue::Charge,force*.01f);
}
void primary(){
    if(replaying){reset_round();return;}
    if(state==Overview)enter_aim();
    else if(state==Result)return_to_overview();
    else if(can_select())confirm_target();
    else launch();
}
void replay_start(){
    previous_force=force;reset_round();replaying=true;
    yaw=tape.yaw;pitch=tape.pitch;force=int(tape.force);target=Target(tape.target);
    state=Launching;blend=0;
}
void read_keys(PocketOSAppContext& c){
    for(int i=0;i<3;++i)keys[i]=uint32_t(c.service_int("INPUT",KEY_NAMES[i]));
}
void keyboard(PocketOSAppContext& c,float dt){
    bool pressed[3]{};
    for(int i=0;i<3;++i){
        auto count=uint32_t(c.service_int("INPUT",KEY_NAMES[i]));
        pressed[i]=count!=keys[i];keys[i]=count;
    }
    float x=c.service_float("INPUT","move_x"),y=c.service_float("INPUT","move_y");
    float power=c.service_float("INPUT","look_y");
    bool moving=std::abs(x)>.2f||std::abs(y)>.2f||std::abs(power)>.2f;
    if(replaying&&(moving||pressed[0]||pressed[1]||pressed[2])){reset_round();return;}
    if(pressed[2]){reset_round();return;}
    if(pressed[1])c.service_set_bool("THEME","toggle",true);
    if(pressed[0]){primary();activity();return;}
    if(moving||pressed[1])activity();
    if(state==Overview&&moving){orbit.drag(x*dt*240,y*dt*180);overview=orbit.view();}
    if(can_select()){
        int axis=std::abs(x)>.2f?(x>0?1:-1):std::abs(y)>.2f?(y>0?1:-1):0;
        key_repeat-=dt;
        if(axis&&(axis!=target_axis||key_repeat<=0)){
            target=Target((int(target)+axis+TargetCount)%TargetCount);key_repeat=.24f;
        }
        target_axis=axis;
    }else target_axis=0;
    if(can_aim()){
        drag_arrow(yaw,pitch,x*dt*150,y*dt*150);
        int axis=power>.2f?1:power<-.2f?-1:0;
        power_repeat-=dt;
        if(axis&&(axis!=power_axis||power_repeat<=0)){
            force=std::clamp(force+axis*5,MIN_FORCE,MAX_FORCE);power_repeat=.11f;
        }
        power_axis=axis;
    }else power_axis=0;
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
void headline(PocketOSAppContext& c,int x,int y,int height,uint16_t color,const char* text){
    while(height>18&&c.text_width_at_height(text,Size::Normal,height)>c.width()-24)--height;
    int tw=c.text_width_at_height(text,Size::Normal,height);
    x=std::clamp(x-tw/2,8,int(c.width())-tw-8);
    const uint16_t outline=theme_dark||color==0xfd40||color==0xff00?0x0000:0xffff;
    for(int dx:{-2,2})for(int dy:{-2,2})c.text_at_height(x+dx,y+dy,Size::Normal,height,outline,text);
    c.text_at_height(x,y,Size::Normal,height,color,text);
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
        // Floating typography, not a HUD window. Follow the dummy's
        // projected centre and leave the body visible beneath the score.
        const char* title=show.record?"NEW HIGH SCORE!":body.stair_steps==0?"MISSED THE STAIRS!":body.stair_steps==1?"GLANCING BLOW!":body.stair_breaks>=3?"STAIR SLAM!":"WIPEOUT!";
        const View view=current_view();
        const V p=screen_point(view,result_view(body).at,w,y-62);
        int cx=int(p.x),top=y;
        for(const auto& n:body.nodes){
            V q=screen_point(view,n.p,w,y-62);
            top=std::min(top,int(q.y+62-n.radius*(y-62)*view.focal/(72*q.z)));
        }
        int score_h=std::clamp((top-130),62,120);
        int sy=std::clamp(top-score_h-45,112,std::max(112,y-score_h-44));
        int shown=int(body.score*ease(std::min(1.f,closeup*1.7f))+.5f);
        std::snprintf(score,sizeof(score),"%05d",shown);
        headline(c,cx,sy-43,34,show.record?0xfd40:overlay,title);
        headline(c,cx,sy,score_h,show.record?0xff00:overlay,score);
        std::snprintf(status,sizeof(status),"%d steps / %d flips / %d damage",body.stair_steps,body.flips,body.damaged);
        headline(c,cx,sy+score_h+5,22,overlay,status);
        if(!show.record)c.text_at_height(w-c.text_width_at_height(record,Size::Normal,24)-18,76,Size::Normal,24,overlay,record);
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
            c.text_at_height(20,y+8,Size::Small,22,ink(c),"1/2   TAP / ARROWS");
            c.text_at_height(20,y+37,Size::Normal,26,c.theme_color(Theme::AccentBright),target_name(target));
        }else if(can_aim()){
            const int x=power_x(c),width=power_width(c);
            if(w>=1000){
                c.text_at_height(20,y+10,Size::Small,19,ink(c),"2/2   DRAG / ARROWS");
                c.text_at_height(20,y+38,Size::Small,20,c.theme_color(Theme::AccentBright),target_name(target));
            }
            c.text_at_height(x,y+6,Size::Small,18,ink(c),"FORCE  - / +");
            c.fill_rect(x-5,y+32,width+10,26,12,c.theme_color(Theme::Background));
            c.gui_progress(x,y+38,width,float(force-MIN_FORCE)/(MAX_FORCE-MIN_FORCE),c.theme_color(Theme::AccentBright),true);
            char percent[16];std::snprintf(percent,sizeof(percent),"%d%%",force);
            c.text_at_height(x+width+12,y+30,Size::Small,21,ink(c),percent);
        }
    }
    if(replaying)headline(c,w/2,y-36,24,overlay,tape.score==tape.best?"HIGH SCORE REPLAY":"BEST RECORDED REPLAY");
    const char* action=replaying?"PLAY":state==Overview?"AIM":state==Result?"TRY AGAIN":state==Returning?"RETURNING":
        state==Running?"IMPACT":state==Launching?"DISMOUNTING":can_select()?"ANGLE":can_aim()?"DISMOUNT":"AIMING";
    button(c,w-244,y+9,232,58,action,replaying||state==Overview||can_select()||can_aim()||state==Result);
}

void init(PocketOSAppContext& c){
    if(!initialized){
        reset_round();initialized=true;
        ReplaySave s;size_t bytes=0;
        if(c.read_file(SAVE_PATH,&s,sizeof(s),bytes))tape=decode_replay(&s,bytes);
        best=int(tape.best);
    }
    streaming=c.stream_pcm([](void*,int16_t* out,size_t frames){sound.render(out,frames);},nullptr);
    c.set_core_mode(PocketOSCoreMode::NoBrakes);
    last=c.millis();accum=0;activity();read_keys(c);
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
    overview_idle=state==Overview&&!orbit_drag?std::min(ATTRACT_SECONDS,overview_idle+dt):0;
    keyboard(c,dt);
    if(state==Overview&&overview_idle>=ATTRACT_SECONDS&&tape.playable())replay_start();
    show.advance(dt);
    if(state==Returning){
        flight=std::min(1.f,flight+dt/1.35f);blend=flight;
        if(flight>=1.f)reset_round();
    }else if(state==Result){
        closeup=std::min(1.f,closeup+dt/1.75f);if(closeup>=1.f)result_age+=dt;
        if(replaying&&result_age>=3.5f)return_to_overview();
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
            const bool record=!replaying&&body.score>best;
            sfx(record?Cue::Record:Cue::Finale,1.f);
            if(record){show.record=true;best=body.score;++record_count;}
            if(!replaying&&(record||body.score>int(tape.score))){
                tape.best=uint32_t(best);tape.score=uint32_t(body.score);
                tape.yaw=yaw;tape.pitch=pitch;tape.force=uint32_t(force);tape.target=uint32_t(body.launched_target);
                c.write_file(SAVE_PATH,&tape,sizeof(tape));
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
    // A replay consumes the first interaction; never launch a new attempt
    // from the same finger release that interrupted the attract loop.
    if(replay_touch){
        if(e.type==PocketOSEventType::DragEnd)replay_touch=false;
        return true;
    }
    if(replaying&&(e.type==PocketOSEventType::Tap||e.type==PocketOSEventType::DragStart)){
        replay_touch=e.type==PocketOSEventType::DragStart;reset_round();c.invalidate();return true;
    }
    const bool overview_action=state==Overview&&e.type==PocketOSEventType::Tap&&e.y>=y&&e.x>=w-244;
    if(!overview_action&&(e.type==PocketOSEventType::Tap||e.type==PocketOSEventType::DragStart||e.type==PocketOSEventType::Drag))activity();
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
            primary();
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
bool is_replay(){return replaying;}
int replay_score(){return int(tape.score);}
unsigned record_celebrations(){return record_count;}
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
