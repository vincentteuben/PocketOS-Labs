// RIZZISTA - FENIX 3D preview of the current Dushi Board, never an editor.
#include "pcb3d.h"

#include <algorithm>
#include <iterator>
#include <array>
#include <cmath>

namespace pocketos::koper {
namespace {
using V = fenix::vertex_3d_t;
constexpr size_t MAX_FACES = 120000;
constexpr float PI = 3.14159265359f;
constexpr uint16_t MATERIALS[] = { 0x3467, 0x1B85, 0xD5A5, 0xAEBC, 0xEEA8, 0x2125, 0xB554, 0xD1A5, 0x4C77, 0xF5A0 };
enum Mat : unsigned { Mask, Edge, Gold, BackCopper, FrontCopper, Chip, Resistor, Red, Blue, Capacitor };
float cross( Point a, Point b, Point c ) { return ( b.x-a.x )*( c.y-a.y )-( b.y-a.y )*( c.x-a.x ); }
bool valid( Point p ) { return std::isfinite(p.x) && std::isfinite(p.y); }
bool in_tri( Point a, Point b, Point c, Point p, float sign ) {
    return sign*cross(a,b,p)>=0 && sign*cross(b,c,p)>=0 && sign*cross(c,a,p)>=0;
}
}

void Pcb3D::tri( V a, V b, V c, unsigned material ) {
    if ( faces_.size() >= MAX_FACES ) { simplified_ = true; return; }
    const V u{b.x-a.x,b.y-a.y,b.z-a.z}, v{c.x-a.x,c.y-a.y,c.z-a.z};
    const V n{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
    const float len=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);
    if ( !std::isfinite(len) || len<1e-10f ) return;
    const float uv=float(material)/float(std::size(MATERIALS)-1);
    faces_.push_back({{a,{uv,0}},{b,{uv,0}},{c,{uv,0}},{n.x/len,n.y/len,n.z/len}});
}
void Pcb3D::quad(V a,V b,V c,V d,unsigned m) { tri(a,b,c,m); tri(a,c,d,m); }

void Pcb3D::box(Point at,float w,float h,float z0,float z1,float angle,unsigned m) {
    if(!valid(at) || !std::isfinite(w) || !std::isfinite(h) || w<=0 || h<=0) return;
    const float co=std::cos(angle), si=std::sin(angle);
    V a[4],b[4];
    const Point corners[]={{-w/2,-h/2},{w/2,-h/2},{w/2,h/2},{-w/2,h/2}};
    for(int i=0;i<4;i++){
        const auto p=corners[i];
        const float x=(at.x+co*p.x-si*p.y-center_.x)*scale_, y=(at.y+si*p.x+co*p.y-center_.y)*scale_;
        a[i]={x,y,z0*scale_}; b[i]={x,y,z1*scale_};
    }
    quad(a[0],a[1],a[2],a[3],m); quad(b[3],b[2],b[1],b[0],m);
    for(int i=0;i<4;i++){const int j=(i+1)%4;quad(a[i],b[i],b[j],a[j],m);}
}
void Pcb3D::track(Point a,Point b,float width,float z,unsigned m){
    const float len=std::hypot(b.x-a.x,b.y-a.y);
    box({(a.x+b.x)/2,(a.y+b.y)/2},len+width,width,z,z+.025f,std::atan2(b.y-a.y,b.x-a.x),m);
}
void Pcb3D::cylinder(Point at,float r,float z0,float z1,unsigned m){
    if(!valid(at)||r<=0||!std::isfinite(r))return;
    constexpr int N=12;
    const auto v=[&](float x,float y,float z){return V{(x-center_.x)*scale_,(y-center_.y)*scale_,z*scale_};};
    const auto lo=v(at.x,at.y,z0),hi=v(at.x,at.y,z1);
    for(int i=0;i<N;i++){
        const float t=2*PI*i/N,s=2*PI*(i+1)/N;
        const Point a{at.x+r*std::cos(t),at.y+r*std::sin(t)},b{at.x+r*std::cos(s),at.y+r*std::sin(s)};
        const auto a0=v(a.x,a.y,z0),b0=v(b.x,b.y,z0),a1=v(a.x,a.y,z1),b1=v(b.x,b.y,z1);
        tri(lo,b0,a0,m);tri(hi,a1,b1,m);quad(a0,b0,b1,a1,m);
    }
}
bool Pcb3D::open(const Board& board){
    faces_.clear(); simplified_=false; dirty_=true; reset();
    const auto extent=board.size.empty()?board.extent:board.size;
    if(extent.empty()||!std::isfinite(extent.width())||!std::isfinite(extent.height())||extent.width()<=0||extent.height()<=0)return false;
    center_=extent.center(); scale_=2.5f/std::max(extent.width(),extent.height());
    const float thick=std::clamp(board.thickness>0?board.thickness:1.6f,.2f,10.f);
    // FENIX's camera is on negative Z; front copper and packages are there.
    const float z=-thick/2, bottom=thick/2;
    const auto v=[&](Point p,float h){return V{(p.x-center_.x)*scale_,(p.y-center_.y)*scale_,h*scale_};};
    if(board.outline.size()==1 && board.outline[0].size()>=3 && board.outline[0].size()<=512){
        auto poly=board.outline[0];
        if(poly.front().x==poly.back().x&&poly.front().y==poly.back().y)poly.pop_back();
        float area=0; for(size_t i=0;i<poly.size();i++){auto a=poly[i],b=poly[(i+1)%poly.size()];area+=a.x*b.y-b.x*a.y;}
        const float sign=area>=0?1.f:-1.f;
        for(size_t i=0;i<poly.size();i++){auto a=poly[i],b=poly[(i+1)%poly.size()];quad(v(a,z),v(b,z),v(b,bottom),v(a,bottom),Edge);}
        while(poly.size()>2){
            bool ear=false;
            for(size_t i=0;i<poly.size();i++){
                size_t p=(i+poly.size()-1)%poly.size(),n=(i+1)%poly.size();
                if(sign*cross(poly[p],poly[i],poly[n])<=.00001f)continue;
                bool contains=false;for(size_t k=0;k<poly.size();k++)if(k!=p&&k!=i&&k!=n&&in_tri(poly[p],poly[i],poly[n],poly[k],sign)){contains=true;break;}
                if(contains)continue;
                tri(v(poly[p],z),v(poly[i],z),v(poly[n],z),Mask);
                tri(v(poly[n],bottom),v(poly[i],bottom),v(poly[p],bottom),Mask);
                poly.erase(poly.begin()+i);ear=true;break;
            }
            if(!ear){faces_.clear();simplified_=true;break;}
        }
    } else simplified_=true;
    if(faces_.empty()){box(center_,extent.width(),extent.height(),z,bottom,0,Mask);simplified_=true;}
    board_faces_=faces_.size();
    parts_=int(board.parts.size());tracks_=int(board.tracks.size());vias_=int(board.vias.size());
    const int front=board.layer("F.Cu"),back=board.layer("B.Cu");
    for(const auto& t:board.tracks){
        if(t.layer!=front&&t.layer!=back)continue;
        track(t.a,t.b,t.width,t.layer==front?z-.07f:bottom+.045f,t.layer==front?FrontCopper:BackCopper);
        if(faces_.size()>=MAX_FACES)break;
    }
    for(const auto& pad:board.pads){
        if(faces_.size()>=MAX_FACES)break;
        const bool backside=pad.part>=0&&size_t(pad.part)<board.parts.size()&&board.parts[size_t(pad.part)].back;
        const float a=backside?bottom+.025f:z-.09f;
        cylinder(pad.at,.52f,a,a+.045f,Gold);
        if(pad.through)cylinder(pad.at,.52f,backside?z-.09f:bottom+.025f,backside?z-.045f:bottom+.07f,Gold);
    }
    for(const auto& via:board.vias){
        if(faces_.size()>=MAX_FACES)break;
        cylinder(via.at,via.size/2,z-.09f,z-.045f,Gold);
        cylinder(via.at,via.size/2,bottom+.025f,bottom+.07f,Gold);
    }
    copper_faces_=faces_.size();
    for(const auto& part:board.parts){
        if(faces_.size()>=MAX_FACES)break;
        if(part.dnp||part.box.empty()||!valid(part.at))continue;
        const auto& ref=part.reference;
        const char type=ref.empty()?'?':ref[0];
        float w=std::clamp(part.box.width()*.72f,.7f,25.f),h=std::clamp(part.box.height()*.72f,.7f,25.f);
        const float height=type=='C'?3.5f:type=='D'?3.f:type=='U'?2.8f:1.7f;
        const unsigned mat=type=='R'?Resistor:type=='C'?Capacitor:type=='D'?Red:type=='J'?Blue:Chip;
        const float surface=part.back?bottom+.1f:z-.1f;
        const float outer=part.back?surface+height:surface-height;
        if(type=='C'||type=='D') cylinder(part.box.center(),std::min(w,h)/2,std::min(surface,outer),std::max(surface,outer),mat);
        else box(part.box.center(),w,h,std::min(surface,outer),std::max(surface,outer),0,mat);
    }
    return !faces_.empty();
}
void Pcb3D::rotate(float dx,float dy){yaw_=std::fmod(yaw_+dx*.008f,2*PI);pitch_=std::clamp(pitch_+dy*.008f,-PI,PI);dirty_=true;}
void Pcb3D::zoom(float f){if(std::isfinite(f)&&f>0){distance_=std::clamp(distance_/f,2.1f,9.f);dirty_=true;}}
void Pcb3D::reset(){yaw_=-.37f;pitch_=.72f;distance_=3.8f;front_=true;components_=true;copper_=true;dirty_=true;}
bool Pcb3D::render(int w,int h,uint16_t ground,uint16_t* pixels){
    if(!pixels||w<=0||h<=0||size_t(w)*h>1000000||faces_.empty())return false;
    const size_t count=size_t(w)*h;
    std::fill(pixels,pixels+count,ground);depth_.resize(count);
    fenix::surface_t surf{pixels,count,w,h,w};
    fenix::texture_t texture{MATERIALS,std::size(MATERIALS),int(std::size(MATERIALS)),1};
    fenix::camera_t cam;cam.pos={0,0,-distance_};cam.focal_length=62;
    fenix::config_t cfg;cfg.backface_culling=false;cfg.ambient=.64f;cfg.light={-.4f,-.5f,-1.f};
    fenix::model_t model{0,faces_.data(),{}};model.trans.rotate={pitch_,yaw_,.10f};
    const auto section=[&](size_t begin,size_t end){
        if(end<=begin)return true;
        model.triangles=faces_.data()+begin;model.nof_triangles=uint32_t(end-begin);
        const bool ok=fenix::fenix3d_render_model(cfg,surf,model,&texture,cam,depth_.data(),depth_.size());
        cfg.clear_depth=false;return ok;
    };
    bool ok=section(0,board_faces_);
    if(copper_)ok=section(board_faces_,copper_faces_)&&ok;
    if(components_)ok=section(copper_faces_,faces_.size())&&ok;
    return ok;
}
void Pcb3D::draw(PocketOSAppContext& c){
    c.clear(c.theme_color(Color::Background));
    const auto bg=c.theme_color(Color::Background),ink=c.theme_color(Color::Text),faint=c.theme_color(Color::TextMuted);
    const int panel=c.width()>=900?260:0, top=72, foot=92, area_w=c.width()-panel, area_h=c.height()-top-foot;
    const float ratio=std::min(1.f,640.f/float(std::max(area_w,area_h)));
    const int w=std::max(1,int(area_w*ratio)),h=std::max(1,int(area_h*ratio));
    if(dirty_||cached_ground_!=bg||cached_w_!=w||cached_h_!=h){
        image_.resize(size_t(w)*h);render(w,h,bg,image_.data());
        cached_ground_=bg;cached_w_=w;cached_h_=h;dirty_=false;
    }
    const PocketOSSurface surface{PocketOSSurfaceFormat::RGB565,uint16_t(w),uint16_t(h),image_.size()*sizeof(uint16_t),image_.data()};
    c.draw_image_scaled(PocketOSImage{PocketOSImageType::RGB565,&surface},0,top,area_w,area_h);
    c.fill_rect(0,0,c.width(),top,0,c.theme_color(Color::Surface));
    c.gui_button(12,10,110,52,"PCB");
    c.text(140,20,Size::Normal,ink,"RIZZISTA  /  FENIX 3D");
    c.gui_button(c.width()-112,10,100,52,c.service_bool("THEME","dark")?"Light":"Dark");
    if(panel){
        c.gui_panel(area_w+4,top+8,panel-12,area_h-16,12);
        c.text(area_w+20,top+26,Size::Normal,ink,"Board");
        c.text(area_w+20,top+78,Size::Small,faint,(std::to_string(parts_)+" parts").c_str());
        c.text(area_w+20,top+112,Size::Small,faint,(std::to_string(tracks_)+" tracks").c_str());
        c.text(area_w+20,top+146,Size::Small,faint,(std::to_string(vias_)+" vias").c_str());
        c.text(area_w+20,top+204,Size::Small,faint,"Approx. packages");
    }
    const char* words[]={"Fit","Flip","Parts","Copper","-","+"};
    const int cell=c.width()/6;
    for(int i=0;i<6;i++)c.gui_button(i*cell+5,c.height()-foot+8,cell-10,52,words[i],false,(i==2&&components_)||(i==3&&copper_));
    c.text(12,c.height()-27,Size::Small,faint,simplified_?"Simplified geometry | drag to orbit":"Footprint-based preview | drag to orbit");
}
bool Pcb3D::event(PocketOSAppContext& c,const PocketOSEvent& e){
    using T=PocketOSEventType;
    if(e.type==T::Drag&&e.y>72&&e.y<c.height()-92){rotate(e.dx,e.dy);return true;}
    if(e.type==T::KeyEscape)return false;
    if(e.type!=T::Tap)return true;
    if(e.y<72&&e.x<132)return false;
    if(e.y<72&&e.x>=c.width()-120){c.service_set_bool("THEME","toggle",true);return true;}
    if(e.y>=c.height()-92){
        int i=std::clamp(e.x/(c.width()/6),0,5);
        switch(i){case 0:reset();break;case 1:front_=!front_;pitch_=front_?.72f:PI+.72f;dirty_=true;break;
        case 2:components_=!components_;dirty_=true;break;case 3:copper_=!copper_;dirty_=true;break;
        case 4:zoom(.8f);break;case 5:zoom(1.25f);break;}
    }
    return true;
}
}
