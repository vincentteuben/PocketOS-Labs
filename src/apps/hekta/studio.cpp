// HEKTA Studio - PocketGUI multi-feature CAD workspace.
#include "studio.h"
#include "falcon.h"
#include "examples.h"
#include "studio_render.h"
#include "graphics/rgb565_display.h"
#include "graphics/rasta/include/rasta.h"
#include "graphics/kehmra/include/kehmra.h"
#include <cstdio>

namespace hekta::studio {
namespace {
using namespace cad;
using Color=PocketOSThemeColor;
using Size=PocketOSTextSize;
using pocketos_graphics::RGB565Display;
using pocketos_graphics::native::Rasta;
using pocketos_graphics::native::Kehmra;
using pocketos_graphics::native::KehmraPaint;
constexpr int LEFT=212, RIGHT=270, TOP=126, FOOT=76, PAGE=10;
enum Tool { SelectTool, PointTool, LineTool, GuideTool, TriangleTool, SquareTool, RectTool, CircleTool, LoopTool };
struct Box {int x,y,w,h;bool has(int px,int py)const{return px>=x&&px<x+w&&py>=y&&py<y+h;}};
Doc doc;
falcon::Viewer viewer;
bool inspecting=false;
Box fit_ship(int w){return {w-314,8,142,46};}

View view;
bool enabled=true, solid=false, dirty=false, reload=true, open_file=false, save_file=false;
bool dragging=false, dark=true, gallery=false;
int selected_sketch=-1,selected_body=-1,list_page=0,edit_field=-1,travel=0;
Tool tool=SelectTool;
P start{},cursor{},origin{};
float sketch_scale=4.f, pitch=.18f,yaw=-.32f,zoom=1.f;
std::vector<P> loop;
const char* status="Select a drawing tool. Drag on the 2D grid, or open Examples.";
std::string title="Untitled";
struct History { Doc doc;std::string title;bool solid,dirty;int sketch,body; };
std::vector<History> undo;
struct Thumbnail { int w=0,h=0;std::vector<uint16_t> pixels; };
std::array<Thumbnail,examples::COUNT> thumbs;
std::array<uint16_t,MaterialCount> thumb_colors{};
bool thumb_dark=false;

bool has_sketch(){return selected_sketch>=0&&size_t(selected_sketch)<doc.sketches.size();}
bool has_body(){return selected_body>=0&&size_t(selected_body)<doc.bodies.size();}
Box viewport(PocketOSAppContext& c){return {LEFT,TOP,int(c.width())-LEFT-RIGHT,int(c.height())-TOP-FOOT};}
Box tool_box(int i){return {8+i*97,65,91,48};}
Box header(int i){return {466+i*113,8,105,46};}
Box property(PocketOSAppContext& c,int row,int column=0,int columns=1){
    int w=(RIGHT-24)/columns;return {int(c.width())-RIGHT+12+column*w,184+row*47,w-4,42};
}
Box list_box(int idx){return {10,TOP+65+idx*45,LEFT-20,40};}
Box swatch(PocketOSAppContext& c,int i){return {int(c.width())-RIGHT+12+(i%2)*123,541+(i/2)*21,119,21};}
void label(PocketOSAppContext& c,int x,int y,const char* s,int h=18,bool soft=false){
    c.text_at_height(x,y,Size::Small,h,c.theme_color(soft?Color::TextMuted:Color::Text),s);
}
void button(PocketOSAppContext& c,Box b,const char* s,bool on=false){
    c.gui_button(b.x,b.y,b.w,b.h,"",false,on);
    int h=22;while(h>12&&c.text_width_at_height(s,Size::Small,h)>b.w-8)--h;
    int w=c.text_width_at_height(s,Size::Small,h);
    c.text_at_height(b.x+(b.w-w)/2,b.y+(b.h-h)/2,Size::Small,h,on?uint16_t(0xffff):c.theme_color(Color::Text),s);
}
std::string num(float n){char s[48];std::snprintf(s,sizeof(s),"%.5g",double(n));return s;}
std::string prop(const char* label,float v){return std::string(label)+": "+num(v);}
std::array<uint16_t,MaterialCount> palette(PocketOSAppContext& c){
    return {c.theme_color(Color::Surface),c.theme_color(Color::Text),c.theme_color(Color::TextMuted),
        c.theme_color(Color::Accent),c.theme_color(Color::AccentBright),c.theme_color(Color::Background),
        0xfd24,0xc96a,0x4d29,0xffff,0x259f,0xbe39,0x08c4,0xef9e};
}
void remember(){if(undo.size()==16)undo.erase(undo.begin());undo.push_back({doc,title,solid,dirty,selected_sketch,selected_body});}
void changed(const char* info){dirty=true;reload=true;status=info;}
void choose_sketch(int i){selected_sketch=i;list_page=i<0?0:i/PAGE;}
void choose_body(int i){
    selected_body=i;
    if(has_body())selected_sketch=doc.bodies[i].sketch;
    list_page=i<0?0:i/PAGE;
}
void switch_mode(bool next){solid=next;dragging=false;loop.clear();tool=SelectTool;
    list_page=std::max(0,(solid?selected_body:selected_sketch)/PAGE);}
void fit(){
    pitch=.18f;yaw=-.32f;zoom=1;
    if(doc.sketches.empty()){origin={};sketch_scale=4;return;}
    std::vector<P> p;
    for(auto& s:doc.sketches){auto b=sketch_bounds(s);p.push_back({b.x0,b.y0});p.push_back({b.x1,b.y1});}
    auto b=bounds(p);origin=b.center();sketch_scale=std::clamp(370.f/std::max({b.x1-b.x0,b.y1-b.y0,60.f}),.02f,8.f);
}
// The whole native workspace becomes a gallery; a click loads real CAD features.
Box example_box(int i,int w,int h){
    int cell_w=(w-32)/4,cell_h=(h-108)/3;
    return {16+(i%4)*cell_w,72+(i/4)*cell_h,cell_w-12,cell_h-12};
}
Box gallery_close(int w){return {w-158,8,142,46};}
void load_example(int i){
    if(i<0||i>=examples::COUNT)return;
    const auto& e=examples::catalog[i];auto next=e.make();
    if(!valid(next)||next.bodies.empty()){status="Invalid example.";return;}
    viewer={};remember();doc=std::move(next);gallery=false;title=e.name;
    switch_mode(true);choose_body(i==0?14:0);fit();yaw=e.yaw;pitch=e.pitch;
    changed("Example loaded. Edit the source sketches, bodies and materials.");
}
void restore(){
    if(undo.empty())return;
    auto old=std::move(undo.back());undo.pop_back();
    doc=std::move(old.doc);title=std::move(old.title);dirty=old.dirty;
    switch_mode(old.solid);choose_body(old.body);choose_sketch(old.sketch);
    list_page=std::max(0,(solid?selected_body:selected_sketch)/PAGE);
    fit();reload=true;status="Undo restored the previous drawing.";
}
P map(P p,int w,int h){return {w*.5f+(p.x-origin.x)*sketch_scale,h*.5f-(p.y-origin.y)*sketch_scale};}
float grid_step(){float step=5;while(step*sketch_scale<20)step*=2;while(step*sketch_scale>55)step*=.5f;return step;}
P to_world(Box b,int x,int y){
    const float step=grid_step();
    P q{origin.x+(x-b.x-b.w*.5f)/sketch_scale,origin.y+(b.y+b.h*.5f-y)/sketch_scale};
    // Snap to endpoints first, then the engineering grid.
    for(auto& s:doc.sketches)for(auto p:s.points)if(len(p-q)*sketch_scale<9)return p;
    return {std::round(q.x/step)*step,std::round(q.y/step)*step};
}
void add_sketch(Sketch s){
    if(!valid(s)||doc.sketches.size()>=MAX_SKETCHES){status="Invalid or full sketch. Use a larger, convex profile.";return;}
    remember();int i=add(doc,std::move(s));choose_sketch(i);changed("Sketch created. Edit its dimensions or Extrude.");
}
void close_loop(){
    if(loop.size()>=3){Sketch s;s.kind=Loop;s.points=loop;if(valid(s)){add_sketch(s);loop.clear();tool=SelectTool;}else status="Loop must be a non-crossing convex profile.";return;}
    if(!has_sketch()||doc.sketches[selected_sketch].kind!=Line){status="Draw three or more Loop points, then Close; or select connected lines.";return;}
    std::vector<P> p=doc.sketches[selected_sketch].points;std::vector<bool> used(doc.sketches.size());used[selected_sketch]=true;
    for(int k=0;k<MAX_POINTS-1;++k){
        if(p.size()>3&&len(p.front()-p.back())<.05f){p.pop_back();Sketch s{Loop,p,5};add_sketch(s);return;}
        bool found=false;for(size_t i=0;i<doc.sketches.size();++i){
            auto& s=doc.sketches[i];if(used[i]||s.kind!=Line)continue;
            if(len(s.points[0]-p.back())<.05f){p.push_back(s.points[1]);found=true;}
            else if(len(s.points[1]-p.back())<.05f){p.push_back(s.points[0]);found=true;}
            if(found){used[i]=true;break;}
        }if(!found)break;
    }status="Connected lines do not form a closed convex profile.";
}
void extrude_selected(){
    if(!has_sketch())return;
    if(doc.sketches[selected_sketch].kind==Guide){status="Construction lines are references, not solids.";return;}
    Doc next=doc;int i=extrude(next,selected_sketch);
    if(i<0){status="Cannot extrude this profile.";return;}
    remember();doc=std::move(next);solid=true;choose_body(i);tool=SelectTool;changed("Extruded. Set depth, finish, placement and material.");
}
void remove(){
    if(solid&&has_body()){remember();doc.bodies.erase(doc.bodies.begin()+selected_body);choose_body(std::min(selected_body,int(doc.bodies.size())-1));changed("Body removed; source sketch retained.");}
    else if(!solid&&has_sketch()){
        if(std::any_of(doc.bodies.begin(),doc.bodies.end(),[](Body b){return b.sketch==selected_sketch;})){status="Remove dependent bodies before deleting this sketch.";return;}
        remember();doc.sketches.erase(doc.sketches.begin()+selected_sketch);for(auto& b:doc.bodies)if(b.sketch>selected_sketch)--b.sketch;
        choose_sketch(std::min(selected_sketch,int(doc.sketches.size())-1));changed("Sketch removed.");
    }
}
void duplicate(){
    if(solid&&has_body()&&doc.bodies.size()<MAX_BODIES){
        remember();auto b=doc.bodies[selected_body];b.x=std::clamp(b.x+25,-LIMIT,LIMIT);doc.bodies.push_back(b);choose_body(int(doc.bodies.size())-1);changed("Linked body copied; adjust its placement.");
    } else if(!solid&&has_sketch()){auto s=doc.sketches[selected_sketch];for(auto& p:s.points)p.x+=10;add_sketch(s);}
}
void finish(Finish f){
    if(!has_body())return;
    remember();auto& b=doc.bodies[selected_body];b.finish=f;
    if(f==Sharp)b.radius=0;
    else if(b.radius<.1f){auto r=bounds(profile(doc.sketches[b.sketch]));b.radius=std::max(.1f,std::min({(r.x1-r.x0)*.15f,(r.y1-r.y0)*.15f,b.depth*.2f}));}
    changed(f==Round?"Rounded corners and rims.":f==Bevel?"Bevelled cap edges.":"Sharp extrusion.");
}
float field_value(int i){
    if(!solid&&has_sketch()){
        auto& s=doc.sketches[selected_sketch];auto b=sketch_bounds(s);auto c=b.center();
        const float values[]={b.x1-b.x0,b.y1-b.y0,c.x,c.y,s.thickness};return i<5?values[i]:0;
    }
    if(solid&&has_body()){
        auto& b=doc.bodies[selected_body];const float values[]={b.depth,b.radius,b.x,b.y,b.z,b.rx,b.ry,b.rz};return i<8?values[i]:0;
    }return 0;
}
void edit(PocketOSAppContext& c,int i){
    edit_field=i;auto value=num(field_value(i));if(!c.begin_text_edit(350,180,580,60,value.c_str(),"Numeric parameter",32))edit_field=-1;
}
void apply_edit(PocketOSAppContext& c){
    if(edit_field<0)return;
    const auto* raw=c.text_edit_value();std::istringstream s(raw?raw:"");s.imbue(std::locale::classic());float v;
    int i=edit_field;edit_field=-1;
    if(!(s>>v)||!bounded(v)){status="Enter a finite numeric value.";return;}s>>std::ws;if(!s.eof()){status="Enter a numeric value only.";return;}
    Doc next=doc;
    if(!solid&&has_sketch()){if(!edit_sketch(next.sketches[selected_sketch],i,v)){status="Invalid sketch dimension.";return;}}
    else if(solid&&has_body()){
        auto& b=next.bodies[selected_body];float* fields[]={&b.depth,&b.radius,&b.x,&b.y,&b.z,&b.rx,&b.ry,&b.rz};
        if(i<0||i>=8)return;
        *fields[i]=v;if(i==1&&v>0&&b.finish==Sharp)b.finish=Bevel;
    }else return;
    if(!valid(next)){status="Value outside supported bounds.";return;}
    remember();doc=std::move(next);changed("Parameter updated; dependent geometry rebuilt.");
}

struct Frame {Box box;int w,h;std::array<uint16_t,MaterialCount> colors;};
bool gallery_frame(const Frame& f,uint16_t* pixels){
    const bool recolor=thumb_colors!=f.colors||thumb_dark!=dark;
    std::fill_n(pixels,size_t(f.w)*f.h,f.colors[Background]);
    for(int i=0;i<examples::COUNT;++i){
        auto b=example_box(i,f.w,f.h);auto& t=thumbs[i];
        const int w=b.w-12,h=b.h-52;
        if(w<=0||h<=0)return false;
        if(recolor||t.w!=w||t.h!=h||t.pixels.empty()){
            const auto& e=examples::catalog[i];View preview;
            t.w=w;t.h=h;t.pixels.resize(size_t(w)*h);
            if(!preview.rebuild(e.make())||!preview.draw(t.pixels.data(),w,h,w,dark,e.yaw,e.pitch,i==1?.95f:1.13f,f.colors)){
                t.pixels.clear();return false;
            }
        }
        auto* out=pixels+(b.y+6)*f.w+b.x+6;
        for(int y=0;y<h;++y)std::copy_n(t.pixels.data()+size_t(y)*w,w,out+size_t(y)*f.w);
    }
    auto ship=example_box(examples::COUNT,f.w,f.h);
    if(!viewer.draw(pixels+(ship.y+6)*f.w+ship.x+6,ship.w-12,ship.h-52,f.w))return false;
    thumb_colors=f.colors;thumb_dark=dark;return true;
}
bool frame(void* data,uint16_t* pixels){
    auto f=*static_cast<Frame*>(data);auto b=f.box;
    if(inspecting){
        std::fill_n(pixels,size_t(f.w)*62,f.colors[Background]);
        return viewer.draw(pixels+62*f.w,f.w,f.h-62,f.w);
    }
    if(gallery)return gallery_frame(f,pixels);
    std::fill_n(pixels,size_t(f.w)*f.h,uint16_t(dark?0x18e6:0xe73c));auto* out=pixels+b.y*f.w+b.x;
    if(solid){if(reload){if(!view.rebuild(doc))return false;reload=false;}return view.draw(out,b.w,b.h,f.w,dark,yaw,pitch,zoom,f.colors);}
    RGB565Display display(out,size_t(f.w)*b.h,b.w,b.h,f.w);if(!display.valid())return false;
    Rasta raster(display);raster.clear(dark?0x10c4:0xf79e);
    const float step=grid_step()*sketch_scale;P axis=map({0,0},b.w,b.h);
    const uint16_t grid=dark?0x2947:0xdedc;
    for(float x=std::fmod(axis.x,step);x<b.w;x+=step)display.fill_rect(int(x),0,1,b.h,grid);
    for(float y=std::fmod(axis.y,step);y<b.h;y+=step)display.fill_rect(0,int(y),b.w,1,grid);
    display.fill_rect(int(axis.x),0,1,b.h,0x4a9b);display.fill_rect(0,int(axis.y),b.w,1,0xd36c);
    RGB565Display rgba(out,size_t(f.w)*b.h,b.w,b.h,f.w,true);Kehmra vector(rgba);
    auto draw=[&](const Sketch& s,bool selected){
        std::vector<P> p=s.kind==Circle?profile(s):s.points;
        if(p.empty())return;
        for(auto& q:p)q=map(q,b.w,b.h);
        uint16_t color=selected?0x5d5f:dark?0xbdf7:0x4208;
        if(s.kind==Point){display.fill_rect(int(p[0].x)-4,int(p[0].y)-4,9,9,color);return;}
        if(s.kind==Guide){auto a=p[0],v=p[1]-a;int n=std::clamp(int(len(v)/10),1,512);
            for(int i=0;i<n;i+=2){auto x=a+v*(float(i)/n),y=a+v*(float(std::min(i+1,n))/n);raster.line(int(x.x),int(x.y),int(y.x),int(y.y),color);}return;}
        KehmraPaint paint;paint.stroke=selected?0x65baffff:dark?0xc0ced9ff:0x354858ff;paint.stroke_width=selected?3.f:1.75f;
        paint.fill=selected&&s.kind!=Line?0x3d87c830:0;
        vector.begin_path();vector.move_to(p.front().x,p.front().y);for(size_t i=1;i<p.size();++i)vector.line_to(p[i].x,p[i].y);
        if(s.kind!=Line)vector.close_path();
        vector.draw_path(paint);
        if(selected)for(auto q:p)display.fill_rect(int(q.x)-2,int(q.y)-2,5,5,color);
    };
    for(size_t i=0;i<doc.sketches.size();++i)if(int(i)!=selected_sketch)draw(doc.sketches[i],false);
    if(has_sketch())draw(doc.sketches[selected_sketch],true);
    if(dragging&&tool>=LineTool&&tool<=CircleTool&&travel>=4){
        Sketch s=shape(Kind(tool-1),start,cursor);if(valid(s))draw(s,true);
    }
    if(!loop.empty()){
        for(size_t i=0;i<loop.size();++i){auto a=map(loop[i],b.w,b.h);display.fill_rect(int(a.x)-3,int(a.y)-3,7,7,0x5d5f);
            if(i){auto v=map(loop[i-1],b.w,b.h);raster.line(int(v.x),int(v.y),int(a.x),int(a.y),0x5d5f);}}
    }
    return true;
}
void dimension_labels(PocketOSAppContext& c,Box b){
    if(!has_sketch())return;
    auto box=sketch_bounds(doc.sketches[selected_sketch]);auto a=map({box.x0,box.y1},b.w,b.h),d=map({box.x1,box.y0},b.w,b.h);
    int x=b.x+int(a.x),y=b.y+int(a.y),w=int(d.x-a.x),h=int(d.y-a.y);uint16_t color=c.theme_color(Color::TextMuted);
    if(w>12&&x>=b.x+10&&x+w<b.x+b.w-10&&y>b.y+50){
        c.line(x,y-5,x,y-28,color);c.line(x+w,y-5,x+w,y-28,color);c.line(x,y-20,x+w,y-20,color);
        auto s=num(box.x1-box.x0)+" mm";int tw=c.text_width_at_height(s.c_str(),Size::Small,16);
        c.fill_rect(x+w/2-tw/2-4,y-29,tw+8,19,3,c.theme_color(Color::Surface));label(c,x+w/2-tw/2,y-27,s.c_str(),16);
    }
    if(h>12&&x>b.x+75&&y>=b.y+5&&y+h<b.y+b.h-5){
        c.line(x-4,y,x-30,y,color);c.line(x-4,y+h,x-30,y+h,color);c.line(x-21,y,x-21,y+h,color);
        auto s=num(box.y1-box.y0)+" mm";label(c,x-71,y+h/2-8,s.c_str(),15);
    }
}
void draw_ui(PocketOSAppContext& c){
    Box b=viewport(c);
    dark=c.service_bool("THEME","dark",true);
    Frame f{b,int(c.width()),int(c.height()),palette(c)};
    if(!c.draw_rgb565_frame(c.width(),c.height(),frame,&f,true))return;
    auto panel=c.theme_color(Color::Surface),line=c.theme_color(Color::TextMuted);
    if(inspecting){
        c.fill_rect(0,0,c.width(),62,0,panel);
        label(c,16,15,"Falcon",30);
        label(c,165,21,"Drag to orbit  /  Pinch to zoom",18,true);
        button(c,fit_ship(c.width()),"Fit");
        button(c,gallery_close(c.width()),"Examples");
        return;
    }
    if(gallery){
        c.fill_rect(0,0,c.width(),62,0,panel);
        label(c,16,15,"HEKTA / Examples",30);button(c,gallery_close(c.width()),"Back");
        for(int i=0;i<examples::COUNT;++i){
            auto g=example_box(i,c.width(),c.height());
            c.fill_rect(g.x,g.y+g.h-46,g.w,46,3,panel);
            label(c,g.x+12,g.y+g.h-44,examples::catalog[i].name,22);
            label(c,g.x+12,g.y+g.h-20,examples::catalog[i].description,15,true);
        }
        auto g=example_box(examples::COUNT,c.width(),c.height());
        c.fill_rect(g.x,g.y+g.h-46,g.w,46,3,panel);
        label(c,g.x+12,g.y+g.h-44,"Falcon",22);
        label(c,g.x+12,g.y+g.h-20,"FENIX  /  3D viewer",15,true);
        label(c,18,c.height()-22,"Undo restores your drawing. Falcon opens in a separate viewer.",16,true);
        return;
    }
    c.fill_rect(0,0,c.width(),TOP,0,panel);c.fill_rect(0,TOP,LEFT,b.h,0,panel);
    c.fill_rect(b.x+b.w,TOP,RIGHT,b.h,0,panel);c.fill_rect(0,c.height()-FOOT,c.width(),FOOT,0,panel);
    c.line(0,TOP-1,c.width()-1,TOP-1,line);c.line(LEFT-1,TOP,LEFT-1,TOP+b.h,line);c.line(b.x+b.w,TOP,b.x+b.w,TOP+b.h,line);
    label(c,16,15,"HEKTA",32);label(c,150,22,(title+(dirty?" *":"")).c_str(),19,true);
    const char* headers[]={"New","Examples","Classic","Open","Save","Theme","HOME"};
    for(int i=0;i<7;++i)button(c,header(i),headers[i]);
    const char* tools[]={"Select","Point","Line","Guide","Triangle","Square","Rectangle","Circle","Loop","Close","2D","3D","Undo"};
    for(int i=0;i<13;++i)button(c,tool_box(i),tools[i],(!solid&&i==int(tool))||(i==10&&!solid)||(i==11&&solid));
    label(c,15,TOP+13,solid?"BODIES":"SKETCHES",18,true);
    size_t n=solid?doc.bodies.size():doc.sketches.size();
    label(c,15,TOP+40,(std::to_string(n)+" features").c_str(),20);
    for(int j=0;j<PAGE;++j){int i=list_page*PAGE+j;if(i>=int(n))break;
        std::string name=std::to_string(i+1)+"  "+(solid?std::string(KIND_NAMES[doc.sketches[doc.bodies[i].sketch].kind]):KIND_NAMES[doc.sketches[i].kind]);
        if(solid)name+=" body";
        button(c,list_box(j),name.c_str(),i==(solid?selected_body:selected_sketch));
    }
    button(c,{10,TOP+525,90,40},"Previous");button(c,{106,TOP+525,96,40},"Next");
    label(c,b.x+15,b.y+12,solid?"FENIX / 3D":"FRONT / XY",18,true);
    if(!solid)dimension_labels(c,b);
    if(solid&&doc.bodies.empty())label(c,b.x+45,b.y+90,"Create a sketch and extrude it.",24,true);
    const int x=c.width()-RIGHT+12;
    label(c,x,TOP+13,"PROPERTIES",18,true);
    if(!solid&&has_sketch()){
        auto& s=doc.sketches[selected_sketch];label(c,x,TOP+39,KIND_NAMES[s.kind],24);
        const char* fields[]={"Width","Height","Center X","Center Y","Thickness"};
        for(int i=0;i<5;++i)button(c,property(c,i),prop(fields[i],field_value(i)).c_str());
        button(c,property(c,6),"Extrude",true);
        button(c,property(c,7),"Duplicate");button(c,property(c,8),"Delete");
        if(s.kind==Guide)label(c,x,632,"Guide: reference only",17,true);
        else if(s.kind==Line||s.kind==Point)label(c,x,632,"Thickness creates solid",17,true);
        else label(c,x,632,"Closed profile",17,true);
    }else if(solid&&has_body()){
        auto& q=doc.bodies[selected_body];label(c,x,TOP+39,("Body "+std::to_string(selected_body+1)).c_str(),24);
        button(c,property(c,0),prop("Depth",q.depth).c_str());
        button(c,property(c,1),prop("Radius",q.radius).c_str());
        button(c,property(c,2,0,3),"Sharp",q.finish==Sharp);button(c,property(c,2,1,3),"Bevel",q.finish==Bevel);button(c,property(c,2,2,3),"Round",q.finish==Round);
        label(c,x,322,("Effective: "+num(safe_radius(doc.sketches[q.sketch],q))+" mm").c_str(),16,true);
        const char* fields[]={"X","Y","Z","Rx","Ry","Rz"};
        for(int i=0;i<6;++i)button(c,property(c,4+i/2,i%2,2),prop(fields[i],field_value(i+2)).c_str());
        label(c,x,517,"MATERIAL / THEME",17,true);
        const auto colors=palette(c);
        for(int i=0;i<MaterialCount;++i){
            auto s=swatch(c,i);bool chosen=q.material==i;
            c.gui_button(s.x,s.y,s.w,s.h,"",false,chosen);
            c.fill_rect(s.x+4,s.y+3,14,14,2,colors[i]);
            c.text_at_height(s.x+23,s.y+2,Size::Small,17,chosen?uint16_t(0xffff):c.theme_color(Color::Text),MATERIAL_NAMES[i]);
        }
        button(c,{x,694,119,28},"Duplicate");button(c,{x+123,694,119,28},"Delete");
    }else label(c,x,TOP+46,solid?"Select a body":"Select or draw a sketch",17,true);
    const int y=c.height()-FOOT+6;
    button(c,{12,y,92,42},"Fit");button(c,{112,y,92,42},"Zoom +");button(c,{212,y,92,42},"Zoom -");
    label(c,324,y+10,solid?("Triangles: "+std::to_string(view.triangles())).c_str():("Grid: "+num(grid_step())+" mm").c_str(),19);
    label(c,12,c.height()-22,status,15,true);
    label(c,c.width()-238,c.height()-22,"CPU / RGB565 / PocketOS",15,true);
}
int pick_sketch(P p){
    float best=12.f/sketch_scale;int hit=-1,inside=-1;
    for(size_t i=0;i<doc.sketches.size();++i){const auto& s=doc.sketches[i];auto pts=s.kind==Circle?profile(s):s.points;float distance=1e9f;
        if(pts.size()==1)distance=len(p-pts[0]);
        else for(size_t j=0;j<pts.size()-(s.kind==Line||s.kind==Guide?1:0);++j){P a=pts[j],v=pts[(j+1)%pts.size()]-a;float d=v.x*v.x+v.y*v.y;float t=d>0?std::clamp(((p.x-a.x)*v.x+(p.y-a.y)*v.y)/d,0.f,1.f):0.f;distance=std::min(distance,len(p-(a+v*t)));}
        if(distance<best){best=distance;hit=int(i);}
        if(s.kind!=Point&&s.kind!=Line&&s.kind!=Guide){auto poly=profile(s);bool in=true;
            for(size_t j=0;j<poly.size();++j)if(cross(poly[(j+1)%poly.size()]-poly[j],p-poly[j])<0){in=false;break;}
            if(in)inside=int(i);}
    }return hit<0?inside:hit;
}
void tap(PocketOSAppContext& c,int x,int y){
    auto b=viewport(c);
    if(gallery){
        if(gallery_close(c.width()).has(x,y)){gallery=false;viewer={};return;}
        if(example_box(examples::COUNT,c.width(),c.height()).has(x,y)){
            gallery=false;inspecting=true;viewer.camera={};return;
        }
        for(int i=0;i<examples::COUNT;++i)if(example_box(i,c.width(),c.height()).has(x,y)){load_example(i);return;}
        return;
    }
    for(int i=0;i<7;++i)if(header(i).has(x,y)){
        switch(i){
        case 0:remember();doc={};choose_sketch(-1);choose_body(-1);switch_mode(false);title="Untitled";fit();changed("New blank sketch.");break;
        case 1:gallery=true;break;
        case 2:enabled=false;break;
        case 3:open_file=true;break;
        case 4:save_file=true;break;
        case 5:c.service_set_bool("THEME","toggle",true);break;
        case 6:c.launch_app("LAUNCHER");break;
        }return;
    }
    for(int i=0;i<13;++i)if(tool_box(i).has(x,y)){
        if(i<=8){if(solid)switch_mode(false);tool=Tool(i);if(tool!=LoopTool)loop.clear();status=tool==PointTool?"Tap the grid to create a point.":tool==LoopTool?"Tap vertices; Close makes a convex loop.":"Drag on the grid to draw; Select picks a profile.";}
        else if(i==9)close_loop();
        else if(i==10)switch_mode(false);
        else if(i==11)switch_mode(true);
        else restore();
        return;
    }
    if(x<LEFT&&y>=TOP){
        for(int j=0;j<PAGE;++j)if(list_box(j).has(x,y)){int i=list_page*PAGE+j;if(solid&&i<int(doc.bodies.size()))choose_body(i);else if(!solid&&i<int(doc.sketches.size()))choose_sketch(i);return;}
        if(y>=TOP+525&&y<TOP+565){int n=solid?doc.bodies.size():doc.sketches.size();list_page=std::clamp(list_page+(x<106?-1:1),0,std::max(0,(n-1)/PAGE));return;}
    }
    if(y>=c.height()-FOOT&&y<c.height()-FOOT+48&&x<304){
        if(x<104)fit();else if(x<204){zoom=std::min(2.5f,zoom*1.2f);sketch_scale=std::min(100.f,sketch_scale*1.2f);}
        else{zoom=std::max(.35f,zoom/1.2f);sketch_scale=std::max(.005f,sketch_scale/1.2f);}return;
    }
    if(x>=b.x+b.w){
        if(!solid&&has_sketch()){
            for(int i=0;i<5;++i)if(property(c,i).has(x,y)){edit(c,i);return;}
            if(property(c,6).has(x,y))extrude_selected();else if(property(c,7).has(x,y))duplicate();else if(property(c,8).has(x,y))remove();
        }else if(solid&&has_body()){
            if(property(c,0).has(x,y))edit(c,0);else if(property(c,1).has(x,y))edit(c,1);
            else for(int i=0;i<3;++i)if(property(c,2,i,3).has(x,y)){finish(Finish(i));return;}
            for(int i=0;i<6;++i)if(property(c,4+i/2,i%2,2).has(x,y)){edit(c,i+2);return;}
            for(int i=0;i<MaterialCount;++i)if(swatch(c,i).has(x,y)){remember();doc.bodies[selected_body].material=Material(i);changed("Material applied.");return;}
            if(y>=694&&y<722){if(x<c.width()-RIGHT+135)duplicate();else remove();}
        }return;
    }
    if(!b.has(x,y))return;
    if(solid){choose_body(view.pick(x-b.x,y-b.y));return;}
    P p=to_world(b,x,y);
    if(tool==PointTool)add_sketch(shape(Point,p,p));
    else if(tool==LoopTool){if(loop.size()>=3&&len(p-loop.front())<.05f)close_loop();else if(loop.size()<MAX_POINTS&&(loop.empty()||len(p-loop.back())>.05f))loop.push_back(p);}
    else if(tool==SelectTool)choose_sketch(pick_sketch(p));
}
} // namespace

bool viewing_falcon(){return inspecting;}
void falcon_zoom(float ratio){if(inspecting)viewer.camera.change(0,0,ratio);}
bool active(){return enabled;}
void activate(bool v){enabled=v;if(!v){gallery=inspecting=false;viewer={};}}
const Doc& document(){return doc;}
bool import_document(const std::string& data){
    Doc next;if(!cad::load(data,next))return false;
    remember();doc=std::move(next);enabled=true;gallery=inspecting=false;viewer={};title="Imported project";dirty=false;reload=true;
    choose_sketch(doc.sketches.empty()?-1:0);choose_body(doc.bodies.empty()?-1:0);switch_mode(!doc.bodies.empty());fit();status="Project loaded.";return true;
}
std::string export_document(){return cad::save(doc);}
bool take_open(){bool v=open_file;open_file=false;return v;}
bool take_save(){bool v=save_file;save_file=false;return v;}
void saved(){dirty=false;status="Project saved locally.";}
int mode(){return solid?1:0;}
int selected(){return solid?selected_body:selected_sketch;}
size_t triangles(){return view.triangles();}
int texture_size(){return view.texture_size();}
void update(PocketOSAppContext& c){if(!c.hidden())draw_ui(c);}
bool event(PocketOSAppContext& c,const PocketOSEvent& e){
    auto b=viewport(c);
    if(inspecting){
        if(e.type==PocketOSEventType::Tap){
            if(gallery_close(c.width()).has(e.x,e.y)){inspecting=false;gallery=true;viewer.camera={};}
            else if(fit_ship(c.width()).has(e.x,e.y))viewer.camera={};
        }else if(e.type==PocketOSEventType::Drag)viewer.camera.change(e.dx,e.dy,1);
        c.invalidate();return true;
    }
    if(gallery){if(e.type==PocketOSEventType::Tap){tap(c,e.x,e.y);c.invalidate();}return true;}
    switch(e.type){
    case PocketOSEventType::TextSubmit:apply_edit(c);break;
    case PocketOSEventType::TextCancel:edit_field=-1;break;
    case PocketOSEventType::DragStart:if(!b.has(e.x,e.y))return false;dragging=true;start=cursor=to_world(b,e.x,e.y);travel=0;break;
    case PocketOSEventType::Drag:
        if(!dragging)return false;
        travel+=std::abs(e.dx)+std::abs(e.dy);
        if(solid){yaw-=e.dx*.008f;pitch=std::clamp(pitch-e.dy*.008f,-1.45f,1.45f);}
        else cursor=to_world(b,e.x,e.y);
        break;
    case PocketOSEventType::SwipeLeft:case PocketOSEventType::SwipeRight:case PocketOSEventType::SwipeUp:case PocketOSEventType::SwipeDown:return dragging;
    case PocketOSEventType::DragEnd:if(!dragging)return false;dragging=false;
        if(!solid&&tool>=LineTool&&tool<=CircleTool&&travel>=6){cursor=to_world(b,e.x,e.y);add_sketch(shape(Kind(tool-1),start,cursor));}break;
    case PocketOSEventType::Tap:tap(c,e.x,e.y);break;
    default:return false;
    }
    c.invalidate();return true;
}
}
