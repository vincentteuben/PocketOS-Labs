//
//  #   # ##### #   # #####  ###
//  #   # #     #  #    #   #   #
//  ##### ####  ###     #   #####
//  #   # #     #  #    #   #   #
//  #   # ##### #   #   #   #   #
//
//  PocketOS Labs - HEKTA - native PocketGUI CAD
//

// Includes
#include "hekta.h"
#include "render.h"
#include "studio.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

namespace hekta {
namespace {

using Size = PocketOSTextSize;
enum Mode { Sketch, Extrude, Solid, Material };
enum Edit { NoEdit, Width, Height, Distance };
enum Tool { Select, Rectangle };
struct Box {
    int x,y,w,h;
    bool contains( int px, int py ) const { return px>=x && px<x+w && py>=y && py<y+h; }
};

Document doc, before_preview;
std::vector<Document> history;
Renderer renderer;
Mode mode = Sketch;
Tool tool = Select;
Edit editing = NoEdit;
bool dirty = false, open_file = false, save_file = false;
bool dragging = false, dark = true;
int selected = Base, start_x = 0, start_y = 0, travel = 0;
float pitch = .42f, yaw = -.68f, zoom = 1.f;
const char* message = "Tap Rectangle and drag on the grid, or edit the dimensions.";

constexpr int LEFT = 220, RIGHT = 270, TOP = 126, FOOT = 82;
constexpr int MAX_UNDO = 32;

Box canvas( PocketOSAppContext& c ) {
    return {LEFT,TOP,std::max(1,int(c.width())-LEFT-RIGHT),std::max(1,int(c.height())-TOP-FOOT)};
}

Box inspector( PocketOSAppContext& c ) {
    return {int(c.width())-RIGHT+12,TOP+50,RIGHT-24,0};
}

float sketch_scale( const Box& b ) {
    // A fixed engineering scale at 40 mm; large values always fit.
    return std::min({6.f*zoom, .65f*b.w/std::max(40.f,doc.width+2*std::abs(doc.cx())),
        .65f*b.h/std::max(40.f,doc.h()+2*std::abs(doc.cz()))});
}

void remember() {
    if ( history.size() == MAX_UNDO ) history.erase( history.begin() );
    history.push_back( doc );
    dirty = true;
}

void resume_mode() {
    mode = doc.extruded ? Solid : Sketch;
    selected = doc.material>=0 ? doc.material : Base;
    editing = NoEdit;
}

void undo() {
    if ( mode == Extrude ) { doc = before_preview; resume_mode(); return; }
    if ( mode == Material ) { mode = Solid; return; }
    if ( history.empty() ) return;
    doc = history.back();
    history.pop_back();
    dirty = true;
    resume_mode();
}

void start_extrude() {
    if ( !doc.sketch ) { message = "Draw a closed rectangle first."; return; }
    if ( mode != Extrude ) before_preview = doc;
    mode = Extrude;
    selected = Base;
    message = "Set the distance, then commit the extrusion.";
}

void start_material() {
    if ( !doc.extruded ) { message = "Commit an extrusion first."; return; }
    if ( mode == Extrude ) doc = before_preview;
    mode = Material;
    if ( selected < 0 ) selected = Base;
    message = "Select a face in 3D, then apply the SVG crown.";
}

void commit() {
    if ( mode == Extrude ) {
        const Document next = doc;
        doc = before_preview;
        remember();
        doc = next;
        doc.extruded = true;
        mode = Solid;
        message = "Extrusion committed. Select a face or edit the sketch again.";
    } else if ( mode == Material && selected >= 0 ) {
        remember();
        doc.material = selected;
        mode = Solid;
        message = "Vector crown attached to the semantic face.";
    }
}

void back_to_sketch() {
    if ( mode == Extrude ) doc = before_preview;
    mode = Sketch;
    tool = Select;
    message = "Edit the sketch. Committed downstream features will regenerate.";
}

uint16_t ink( PocketOSAppContext& c ) { return c.theme_color( PocketOSThemeColor::Text ); }
uint16_t muted( PocketOSAppContext& c ) { return c.theme_color( PocketOSThemeColor::TextMuted ); }
uint16_t surface( PocketOSAppContext& c ) { return c.theme_color( PocketOSThemeColor::Surface ); }
uint16_t accent( PocketOSAppContext& c ) { return c.theme_color( PocketOSThemeColor::AccentBright ); }

void label( PocketOSAppContext& c, int x, int y, const char* text, int height=19, bool soft=false ) {
    c.text_at_height( x,y,Size::Small,height,soft ? muted(c) : ink(c),text );
}

void button( PocketOSAppContext& c, Box b, const char* name, bool on=false ) {
    c.gui_button( b.x,b.y,b.w,b.h,"",false,on );
    int height=23;
    while (height>12 && c.text_width_at_height(name,Size::Small,height)>b.w-10) --height;
    const int width=c.text_width_at_height(name,Size::Small,height);
    c.text_at_height(b.x+(b.w-width)/2,b.y+(b.h-height)/2,Size::Small,height,
        on ? uint16_t(0xffff) : ink(c),name);
}

Box top_button( int index ) { return {12+index*110,64,104,50}; }
Box property( PocketOSAppContext& c, int index ) {
    auto b=inspector(c);
    return {b.x,b.y+48+index*65,b.w,46};
}
Box commit_button( PocketOSAppContext& c ) { return {int(c.width())-RIGHT+12,int(c.height())-FOOT-62,RIGHT-24,52}; }

std::string number( float v ) {
    char text[48];
    std::snprintf( text,sizeof(text),"%.5g",double(v) );
    return text;
}

void edit( PocketOSAppContext& c, Edit field ) {
    editing = field;
    const auto value=number(field==Width ? doc.width : field==Height ? doc.h() : doc.d());
    if ( !c.begin_text_edit( 350,180,580,60,value.c_str(),"Millimetres",32 ) ) {
        editing = NoEdit;
        message = "Cannot open the numeric editor.";
    }
}

void enter_dimension( PocketOSAppContext& c ) {
    const auto s=c.text_edit_value();
    float v;
    if ( !s || !parse_dimension(s,v) ) { message="Enter a number from 0.1 to 10000 mm."; editing=NoEdit; return; }
    if ( mode!=Extrude ) remember();
    if ( editing==Width ) doc.width=v;
    if ( editing==Height ) { doc.equal=false; doc.height=v; }
    if ( editing==Distance ) { doc.linked=false; doc.distance=v; }
    editing=NoEdit;
    message="Parameter updated. All dependent features follow.";
}


// Write the whole Core frame and render directly into the viewport's stride.
struct Scene {
    Box b;
    int w,h;
};

bool frame( void* user, uint16_t* pixels ) {
    auto& scene=*static_cast<Scene*>(user);
    std::fill_n( pixels,size_t(scene.w)*scene.h,dark ? 0x18e6 : 0xe73c );
    const Box b=scene.b;
    auto* viewport=pixels+b.y*scene.w+b.x;
    if ( mode==Sketch )
        return renderer.sketch( viewport,b.w,b.h,doc,sketch_scale(b),dark,scene.w );

    auto shown=doc;
    shown.extruded=true;
    if ( mode==Material && selected>=0 ) shown.material=selected;
    return renderer.solid( viewport,b.w,b.h,shown,pitch,yaw,zoom,selected,mode==Extrude,dark,scene.w );
}

void dimension_lines( PocketOSAppContext& c, Box b ) {
    if ( !doc.sketch ) return;
    const auto factor=sketch_scale(b);
    const int x=int(b.x+b.w*.5f+(doc.cx()-doc.width/2)*factor);
    const int y=int(b.y+b.h*.5f-(doc.cz()+doc.h()/2)*factor);
    const int w=int(doc.width*factor), h=int(doc.h()*factor);
    const uint16_t col=muted(c);
    if ( y>b.y+65 && x>=b.x+10 && x+w<b.x+b.w-10 ) {
        c.line(x,y-7,x,y-37,col);
        c.line(x+w,y-7,x+w,y-37,col);
        c.line(x,y-30,x+w,y-30,col);
        const auto text=number(doc.width)+" mm";
        const int center=x+w/2;
        c.fill_rect(center-52,y-43,104,25,5,surface(c));
        label(c,center-c.text_width_at_height(text.c_str(),Size::Small,17)/2,y-39,text.c_str(),17);
    }
    if ( x>b.x+96 && y>=b.y && y+h<b.y+b.h ) {
        c.line(x-6,y,x-33,y,col);
        c.line(x-6,y+h,x-33,y+h,col);
        c.line(x-25,y,x-25,y+h,col);
        auto text=number(doc.h())+" mm";
        const int mid=y+h/2;
        c.fill_rect(x-96,mid-13,92,25,5,surface(c));
        label(c,x-91,mid-9,text.c_str(),17);
    }
    for ( int i : {0,1} ) for ( int j : {0,1} )
        if ( b.contains(x+i*w,y+j*h) ) c.fill_rect(x+i*w-3,y+j*h-3,7,7,1,accent(c));
}

void init( PocketOSAppContext& c ) {
#ifdef POCKETOS_LABS_ALLINONE
    (void)c; // Honor the shared Silk theme, including on first launch.
#else
    static bool first=true;
    if ( first && !c.service_bool("THEME","dark") ) c.service_set_bool("THEME","toggle",true);
    first=false;
#endif
}

void update( PocketOSAppContext& c ) {
    if (studio::active()) { studio::update(c); return; }
    if ( c.hidden() ) return;
    dark=c.service_bool( "THEME","dark",true );
    auto b=canvas(c);
    Scene scene{b,c.width(),c.height()};
    if ( !c.draw_rgb565_frame( c.width(),c.height(),frame,&scene,true ) ) return;

    const auto panel=surface(c), col=muted(c);
    c.fill_rect(0,0,c.width(),TOP,0,panel);
    c.fill_rect(0,TOP,LEFT,b.h,0,panel);
    c.fill_rect(b.x+b.w,TOP,RIGHT,b.h,0,panel);
    c.fill_rect(0,c.height()-FOOT,c.width(),FOOT,0,panel);
    c.line(0,TOP-1,c.width()-1,TOP-1,col);
    c.line(LEFT-1,TOP,LEFT-1,TOP+b.h,col);
    c.line(b.x+b.w,TOP,b.x+b.w,TOP+b.h,col);
    label(c,18,16,"HEKTA",32);
    label(c,149,25,dirty ? "Crown cube.hekta  *" : "Crown cube.hekta",19,true);
    button(c,{int(c.width())-562,8,112,46},"Studio");
    button(c,{int(c.width())-442,8,102,46},"Open");
    button(c,{int(c.width())-334,8,102,46},"Save");
    button(c,{int(c.width())-226,8,102,46},"Theme");
    button(c,{int(c.width())-118,8,104,46},"HOME");

    const char* tools[]={"Select","Rectangle","2D Sketch","Extrude","Material","3D Body","Undo","New","Fit","Zoom +","Zoom -"};
    for ( int i=0;i<11;++i ) {
        const bool active=(i==0 && tool==Select && mode==Sketch)||(i==1 && tool==Rectangle && mode==Sketch)||
            (i==2 && mode==Sketch)||(i==3 && mode==Extrude)||(i==4 && mode==Material)||(i==5 && mode==Solid);
        button(c,top_button(i),tools[i],active);
    }

    label(c,16,TOP+15,"MODEL",16,true);
    label(c,16,TOP+52,"Crown cube",23);
    button(c,{12,TOP+88,196,45},doc.sketch ? "Sketch 001" : "New sketch",mode==Sketch);
    if ( doc.extruded || mode==Extrude ) button(c,{12,TOP+140,196,45},"Extrude 001",mode==Extrude);
    if ( doc.extruded ) button(c,{12,TOP+192,196,45},"Body 001",mode==Solid);
    if ( doc.material>=0 || mode==Material ) button(c,{12,TOP+244,196,45},"Material 001",mode==Material);
    c.line(14,TOP+306,LEFT-14,TOP+306,col);
    label(c,16,TOP+323,"PARAMETERS",16,true);
    label(c,16,TOP+356,("side = "+number(doc.width)+" mm").c_str());
    label(c,16,TOP+388,doc.equal ? "height = side" : ("height = "+number(doc.h())).c_str());
    label(c,16,TOP+420,doc.linked ? "depth = side" : ("depth = "+number(doc.d())).c_str());
    label(c,16,TOP+470,"ASSET",16,true);
    label(c,16,TOP+496,"Crown.svg",22);
    label(c,16,TOP+528,"KEHMRA vector",17,true);

    label(c,b.x+18,b.y+14,mode==Sketch ? "FRONT / XZ" : "FENIX / 3D",19,true);
    if ( mode==Sketch ) dimension_lines(c,b);
    auto p=inspector(c);
    label(c,p.x,TOP+16,"PROPERTIES",16,true);
    label(c,p.x,p.y,mode==Sketch?"Sketch 001":mode==Extrude?"Extrude 001":mode==Material?"Material 001":"Body 001",27);
    if ( mode==Sketch ) {
        button(c,property(c,0),("Width: "+number(doc.width)+" mm").c_str());
        button(c,property(c,1),("Height: "+number(doc.h())+" mm").c_str());
        button(c,property(c,2),doc.equal?"Equal sides: ON":"Equal sides: OFF",doc.equal);
        button(c,property(c,3),doc.centered?"Centered: ON":"Centered: OFF",doc.centered);
        label(c,p.x,p.y+324,"Horizontal / vertical",17,true);
        label(c,p.x,p.y+352,doc.sketch?"Fully constrained":"No profile",19);
        button(c,commit_button(c),"Finish / Extrude",true);
    } else if ( mode==Extrude ) {
        button(c,property(c,0),("Depth: "+number(doc.d())+" mm").c_str());
        button(c,property(c,1),doc.linked?"Depth = side: ON":"Depth = side: OFF",doc.linked);
        button(c,property(c,2),"Cancel");
        label(c,p.x,p.y+259,"Source: Sketch 001",19);
        label(c,p.x,p.y+290,"Direction: normal (+Y)",17,true);
        button(c,commit_button(c),"Commit extrusion",true);
    } else {
        const char* face=selected>=0?FACE_NAMES[selected]:"None";
        label(c,p.x,p.y+56,"Selection",17,true);
        label(c,p.x,p.y+82,face,19);
        label(c,p.x,p.y+122,("Volume: "+number(doc.volume())+" mm3").c_str(),17);
        label(c,p.x,p.y+165,"Vector texture",17,true);
        label(c,p.x,p.y+192,"PocketOS crown.svg",20);
        label(c,p.x,p.y+224,("Raster: "+std::to_string(renderer.texture_size())+" px").c_str(),19);
        label(c,p.x,p.y+256,"UV / fit to face",17,true);
        button(c,property(c,5),"Select original face",selected==Base);
        button(c,commit_button(c),mode==Material?"Apply material":"Material",true);
    }

    const int y=c.height()-FOOT+6;
    label(c,16,y+11,"FEATURE HISTORY",15,true);
    button(c,{187,y,190,42},"Sketch 001",mode==Sketch);
    button(c,{389,y,190,42},"Extrude 001",mode==Extrude);
    button(c,{591,y,190,42},"Material 001",mode==Material);
    label(c,15,c.height()-25,message,15,true);
    label(c,c.width()-245,c.height()-25,"RGB565 / PocketOS Labs",15,true);
}


void tap( PocketOSAppContext& c, int x, int y ) {
    const auto b=canvas(c);
    if ( y<58 ) {
        if ( x>=c.width()-118 ) { c.launch_app("LAUNCHER"); return; }
        if ( x>=c.width()-226 ) { c.service_set_bool("THEME","toggle",true); return; }
        if ( x>=c.width()-334 ) { save_file=true; return; }
        if ( x>=c.width()-442 ) { open_file=true; return; }
        if ( x>=c.width()-562 ) { studio::activate(true); return; }
    }
    for ( int i=0;i<11;++i ) if ( top_button(i).contains(x,y) ) {
        switch ( i ) {
        case 0: tool=Select; break;
        case 1: back_to_sketch(); tool=Rectangle; message="Drag from one corner to another."; break;
        case 2: back_to_sketch(); break;
        case 3: start_extrude(); break;
        case 4: start_material(); break;
        case 5: if (doc.extruded) { if(mode==Extrude) doc=before_preview; mode=Solid; } break;
        case 6: undo(); break;
        case 7: if(mode==Extrude) doc=before_preview; remember(); doc={}; doc.sketch=false; mode=Sketch; tool=Rectangle; break;
        case 8: pitch=.42f; yaw=-.68f; zoom=1; break;
        case 9: zoom=std::min(2.f,zoom*1.2f); break;
        case 10: zoom=std::max(.45f,zoom/1.2f); break;
        }
        return;
    }
    if ( x<LEFT ) {
        if ( y>=TOP+88 && y<TOP+133 ) back_to_sketch();
        if ( y>=TOP+140 && y<TOP+185 ) start_extrude();
        if ( doc.extruded && y>=TOP+192 && y<TOP+237 ) { if(mode==Extrude) doc=before_preview; mode=Solid; }
        if ( doc.extruded && y>=TOP+244 && y<TOP+289 ) start_material();
        return;
    }
    if ( y>=c.height()-FOOT && y<c.height()-FOOT+48 ) {
        if ( x>=187 && x<377 ) back_to_sketch();
        else if ( x>=389 && x<579 ) start_extrude();
        else if ( x>=591 && x<781 ) start_material();
        return;
    }
    if ( commit_button(c).contains(x,y) ) {
        if (mode==Sketch) start_extrude();
        else if (mode==Solid) start_material();
        else commit();
        return;
    }
    if ( mode==Sketch && doc.sketch ) {
        if ( property(c,0).contains(x,y) ) edit(c,Width);
        else if (property(c,1).contains(x,y)) edit(c,Height);
        else if (property(c,2).contains(x,y)) { remember(); doc.height=doc.h(); doc.equal=!doc.equal; }
        else if (property(c,3).contains(x,y)) { remember(); doc.x=doc.cx(); doc.z=doc.cz(); doc.centered=!doc.centered; }
    } else if ( mode==Extrude ) {
        if (property(c,0).contains(x,y)) edit(c,Distance);
        else if (property(c,1).contains(x,y)) { doc.distance=doc.d(); doc.linked=!doc.linked; }
        else if (property(c,2).contains(x,y)) { doc=before_preview; resume_mode(); }
    } else if ( mode==Material || mode==Solid ) {
        if (property(c,5).contains(x,y)) selected=Base;
        else if (b.contains(x,y)) selected=renderer.pick(x-b.x,y-b.y);
    }
}

bool event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if (studio::active()) return studio::event(c,e);
    const auto b=canvas(c);
    switch ( e.type ) {
    case PocketOSEventType::TextSubmit: enter_dimension(c); break;
    case PocketOSEventType::TextCancel: editing=NoEdit; break;
    case PocketOSEventType::DragStart:
        if (!b.contains(e.x,e.y)) return false;
        dragging=true; start_x=e.x; start_y=e.y; travel=0;
        break;
    case PocketOSEventType::Drag:
        if (!dragging) return false;
        travel+=std::abs(e.dx)+std::abs(e.dy);
        if (mode!=Sketch) {
            // Grab the body: screen-space motion follows the finger, not the camera.
            yaw-=e.dx*.008f;
            pitch=std::clamp(pitch-e.dy*.008f,-1.45f,1.45f);
        }
        break;
    case PocketOSEventType::SwipeLeft:
    case PocketOSEventType::SwipeRight:
    case PocketOSEventType::SwipeUp:
    case PocketOSEventType::SwipeDown:
        return dragging;
    case PocketOSEventType::DragEnd:
        if (!dragging) return false;
        dragging=false;
        if (mode==Sketch && tool==Rectangle && travel>=8) {
            const float s=sketch_scale(b);
            const float w=std::abs(e.x-start_x)/s, h=std::abs(e.y-start_y)/s;
            if (dimension(w)&&dimension(h)) {
                remember();
                doc.width=std::max(.1f,std::round(w*10)/10);
                doc.height=std::max(.1f,std::round(h*10)/10);
                doc.x=std::clamp(((e.x+start_x)*.5f-b.x-b.w*.5f)/s,-10000.f,10000.f);
                doc.z=std::clamp((b.y+b.h*.5f-(e.y+start_y)*.5f)/s,-10000.f,10000.f);
                doc.centered=false;
                doc.equal=false;
                doc.sketch=true;
                message="Rectangle created. Tap Equal sides for a square.";
            }
        }
        break;
    case PocketOSEventType::Tap:
        tap(c,e.x,e.y);
        break;
    default: return false;
    }
    c.invalidate();
    return true;
}
} // namespace


const Document& document() { return doc; }
bool import_document( const std::string& value ) {
    if (studio::import_document(value)) return true;
    Document next;
    if (!load(value,next)) return false;
    studio::activate(false);
    remember(); doc=next; dirty=false; resume_mode(); message="Project loaded.";
    return true;
}
std::string export_document() { return studio::active()?studio::export_document():save(mode==Extrude?before_preview:doc); }
bool take_open() { const bool value=open_file; open_file=false; return studio::take_open()||value; }
bool take_save() { const bool value=save_file; save_file=false; return studio::take_save()||value; }
void saved() { if(studio::active())studio::saved();else { dirty=false; message="Project saved to the device."; } }
int stage() { return mode; }
int texture_resolution() { return renderer.texture_size(); }
int selection() { return selected; }
float orbit_pitch() { return pitch; }
float orbit_yaw() { return yaw; }
} // namespace hekta


PocketOSApp pocket_os_hekta_app() {
    PocketOSApp app{};
    std::memcpy(app.id,"HEKTA",6);
    app.description="Parametric CAD / FENIX";
    app.init=hekta::init;
    app.update=hekta::update;
    app.event=hekta::event;
    app.accent=0x5d5f;
    app.favourite=true;
    app.fullscreen=true;
    app.manifest.display_name="HEKTA";
    app.manifest.required_capabilities=PocketOSCapabilityVideo|PocketOSCapabilityTouch;
    return app;
}
