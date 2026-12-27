// RIZZISTA - FENIX 3D preview of the current Dushi Board, never an editor.
#include "pcb3d.h"
#include "studio.h"
#include "ink.h"

#include <algorithm>
#include <iterator>
#include <array>
#include <cmath>
#include <cstdlib>

namespace pocketos::koper {
namespace {
using V = fenix::vertex_3d_t;
constexpr size_t MAX_FACES = 120000;
constexpr float PI = 3.14159265359f;
constexpr uint16_t MATERIALS[] = { 0xA8A3, 0xC5AC, 0xFDEB, 0x69BF, 0xDC67, 0x2946, 0xE5B0, 0xEA28, 0x4C77, 0xDD04, 0xC618, 0x10A2, 0x799F, 0x7203, 0xF800, 0xFBE0, 0xFFE0, 0x07A0, 0x001F, 0x981F, 0x8410, 0xFFFF };
enum Mat : unsigned { Mask, Edge, Gold, BackCopper, FrontCopper, Chip, Resistor, Red, Blue, Capacitor, Metal, Black, Mark, Brown, BandRed, Orange, Yellow, Green, BandBlue, Violet, Gray, Silk };
float cross( Point a, Point b, Point c ) { return ( b.x-a.x )*( c.y-a.y )-( b.y-a.y )*( c.x-a.x ); }
bool valid( Point p ) { return std::isfinite(p.x) && std::isfinite(p.y); }
bool in_tri( Point a, Point b, Point c, Point p, float sign ) {
    return sign*cross(a,b,p)>=0 && sign*cross(b,c,p)>=0 && sign*cross(c,a,p)>=0;
}
}

void Pcb3D::tri( V a, V b, V c, unsigned material ) {
    if ( faces_.size() >= MAX_FACES ) { simplified_ = true; return; }
    // KiCad Y points down; FENIX Y points up. Preserve winding under reflection.
    a.y=-a.y;b.y=-b.y;c.y=-c.y;std::swap(b,c);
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
    quad(a[3],a[2],a[1],a[0],m); quad(b[0],b[1],b[2],b[3],m);
    for(int i=0;i<4;i++){const int j=(i+1)%4;quad(a[i],a[j],b[j],b[i],m);}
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
// A tapered tube with real surface normals, in board millimetres. Used for
// wire leads, rounded resistor shoulders, LED domes and capacitor cans.
void Pcb3D::rod(V a,V b,float r0,float r1,unsigned material){
    const V d{b.x-a.x,b.y-a.y,b.z-a.z};
    const float len=std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z);
    if(!std::isfinite(len)||len<.0001f||r0<=0||r1<=0)return;
    const V n{d.x/len,d.y/len,d.z/len};
    const float xy=std::hypot(n.x,n.y);
    const V u=xy>.0001f?V{-n.y/xy,n.x/xy,0}:V{1,0,0};
    const V v{n.y*u.z-n.z*u.y,n.z*u.x-n.x*u.z,n.x*u.y-n.y*u.x};
    const auto at=[&](V p,float r,float t){
        return V{(p.x+r*(u.x*std::cos(t)+v.x*std::sin(t))-center_.x)*scale_,
                 (p.y+r*(u.y*std::cos(t)+v.y*std::sin(t))-center_.y)*scale_,
                 (p.z+r*(u.z*std::cos(t)+v.z*std::sin(t)))*scale_};
    };
    constexpr int N=28;
    for(int i=0;i<N;i++){
        const float t=2*PI*i/N,s=2*PI*(i+1)/N;
        const auto a0=at(a,r0,t),a1=at(a,r0,s),b0=at(b,r1,t),b1=at(b,r1,s);
        quad(a0,a1,b1,b0,material);
        tri(at(a,0,0),a1,a0,material);tri(at(b,0,0),b0,b1,material);
    }
}

namespace {
bool has(const std::string& value,const char* key){return value.find(key)!=std::string::npos;}
std::array<unsigned,4> bands(const std::string& value){
    constexpr unsigned colors[]={Black,Brown,BandRed,Orange,Yellow,Green,BandBlue,Violet,Gray,Silk};
    char* end=nullptr;
    double ohms=std::strtod(value.c_str(),&end);
    if(end==value.c_str()||!std::isfinite(ohms)||ohms<=0)return {Gray,Gray,Gray,Gold};
    if(*end=='k'||*end=='K'||*end=='M'||*end=='R'){
        const char unit=*end++;
        if(*end>='0'&&*end<='9'){
            const char* tail=end;double decimal=0,place=.1;
            while(*tail>='0'&&*tail<='9'){decimal+=(*tail++-'0')*place;place*=.1;}
            ohms+=decimal;
        }
        ohms*=unit=='M'?1e6:unit=='R'?1:1e3;
    }
    if(!std::isfinite(ohms)||ohms<1||ohms>9.9e10)return {Gray,Gray,Gray,Gold};
    const int exponent=int(std::floor(std::log10(ohms)))-1;
    if(exponent < -1 || exponent > 9)return {Gray,Gray,Gray,Gold};
    const int digits=int(std::round(ohms/std::pow(10.,exponent)));
    if(digits<10||digits>99)return {Gray,Gray,Gray,Gold};
    return {colors[digits/10],colors[digits%10],exponent<0?Gold:colors[exponent],Gold};
}
}

void Pcb3D::package(const Part& part,const std::vector<const Pad*>& pads,float surface){
    const float sign=part.back?1.f:-1.f;
    const auto z=[&](float h){return surface+sign*h;};
    const auto v=[&](Point p,float h){return V{p.x,p.y,z(h)};};
    const auto stack=[&](Point p,float lo,float hi,float r0,float r1,unsigned mat){rod(v(p,lo),v(p,hi),r0,r1,mat);};
    const auto body=[&](Point p,float w,float h,float lo,float hi,float angle,unsigned mat){
        box(p,w,h,std::min(z(lo),z(hi)),std::max(z(lo),z(hi)),angle,mat);
    };
    const char type=part.reference.empty()?'?':part.reference[0];
    const auto& lib=part.library;
    const bool axial=has(lib,"R_Axial")||has(lib,"D_Axial")||(type=='R'&&pads.size()==2&&pads[0]->through&&pads[1]->through);
    const bool dip=has(lib,"DIP-");
    const bool led=has(lib,"LED_D")||has(lib,"LED_THT")||has(lib,"LED_5mm");
    const bool radial=has(lib,"CP_Radial")||has(lib,"Electrolytic");
    const bool disc=has(lib,"C_Disc")||has(lib,"Capacitor_P");
    const bool header=has(lib,"PinHeader");
    const float angle=-part.angle*PI/180;
    Point center=part.box.center();
    if(pads.size()==2)center={(pads[0]->at.x+pads[1]->at.x)/2,(pads[0]->at.y+pads[1]->at.y)/2};
    const auto lead=[&](Point p,float height){stack(p,0,height,.26f,.26f,Metal);};
    if(axial&&pads.size()==2){
        const Point a=pads[0]->at,b=pads[1]->at;
        const float span=std::hypot(b.x-a.x,b.y-a.y);
        if(span>2){
            const float length=std::min(6.3f,span*.76f), r=std::min(1.25f,length*.24f);
            const float h=r+.48f;
            const auto at=[&](float t){return Point{center.x+(b.x-a.x)/span*t,center.y+(b.y-a.y)/span*t};};
            lead(a,h);lead(b,h);
            rod(v(a,h),v(at(-length/2),h),.26f,.26f,Metal);
            rod(v(b,h),v(at(length/2),h),.26f,.26f,Metal);
            const auto segment=[&](float a,float b,float r0,float r1,unsigned mat){rod(v(at(a*length),h),v(at(b*length),h),r0*r,r1*r,mat);};
            const unsigned material=type=='R'?Resistor:Black;
            const auto color=bands(part.value);
            segment(-.5f,-.41f,.56f,1,material);
            const float edges[]={-.41f,-.30f,-.23f,-.12f,-.05f,.06f,.13f,.30f,.37f,.41f};
            for(int i=0;i<9;i++)segment(edges[i],edges[i+1],1,1,i%2==1?(type=='R'?color[size_t(i/2)]:i==1?Metal:Black):material);
            segment(.41f,.5f,1,.56f,material);
            ++detailed_;return;
        }
    }
    if(dip&&pads.size()>=4){
        const float co=std::cos(angle),si=std::sin(angle);
        Box local;
        for(auto p:pads){const float x=p->at.x-part.at.x,y=p->at.y-part.at.y;local.add(Point{co*x+si*y,-si*x+co*y});}
        const auto world=[&](Point q){return Point{part.at.x+co*q.x-si*q.y,part.at.y+si*q.x+co*q.y};};
        const auto first=std::find_if(pads.begin(),pads.end(),[](const Pad* p){return p->number=="1";});
        const auto second=std::find_if(pads.begin(),pads.end(),[](const Pad* p){return p->number=="2";});
        bool rows_x=true;
        if(first!=pads.end()&&second!=pads.end()){
            const float dx=(*second)->at.x-(*first)->at.x,dy=(*second)->at.y-(*first)->at.y;
            rows_x=std::abs(-si*dx+co*dy)>std::abs(co*dx+si*dy);
        }
        const float w=std::max(2.f,local.width()+(rows_x?-1.5f:2.f)),h=std::max(2.f,local.height()+(rows_x?2.f:-1.5f));
        center=world(local.center());
        body(center,w,h,.55f,2.7f,angle,Chip);body(center,w-.35f,h-.35f,2.7f,3.05f,angle,Black);
        for(auto p:pads){
            const float x=p->at.x-part.at.x,y=p->at.y-part.at.y;
            Point q{co*x+si*y,-si*x+co*y},in=q;
            if(rows_x)in.x=local.center().x+(q.x<local.center().x?-w/2:w/2);
            else in.y=local.center().y+(q.y<local.center().y?-h/2:h/2);
            lead(p->at,1.3f);rod(v(p->at,1.3f),v(world(in),1.8f),.30f,.30f,Metal);
        }
        const auto pin1=std::find_if(pads.begin(),pads.end(),[](const Pad* p){return p->number=="1";});
        if(pin1!=pads.end()){
            const Point mark{center.x+((*pin1)->at.x-center.x)*.58f,center.y+((*pin1)->at.y-center.y)*.58f};
            stack(mark,3.05f,3.08f,.48f,.48f,Gray);
        }
        ++detailed_;return;
    }
    if(led&&pads.size()==2){
        for(auto p:pads)lead(p->at,1.15f);
        const float r=std::clamp(std::min(part.box.width(),part.box.height())*.38f,1.4f,3.f);
        stack(center,.65f,1.2f,r*1.12f,r*1.12f,Red);
        stack(center,1.2f,3.7f,r,r,Red);
        stack(center,3.7f,4.45f,r,r*.90f,Red);
        stack(center,4.45f,5.1f,r*.90f,r*.60f,Red);
        stack(center,5.1f,5.4f,r*.60f,r*.12f,Red);
        ++detailed_;return;
    }
    if(radial&&pads.size()>=2){
        for(auto p:pads)lead(p->at,.7f);
        const float r=std::clamp(std::min(part.box.width(),part.box.height())*.36f,1.5f,6.f);
        const float height=std::clamp(r*3.1f,5.f,15.f);
        stack(center,.6f,.95f,r*.88f,r,Metal);
        stack(center,.95f,height-.3f,r,r,Black);
        stack(center,height-.3f,height,r,r*.90f,Metal);
        body(center,r*1.35f,.13f,height,height+.025f,angle,Gray);
        body(center,.13f,r*1.35f,height,height+.025f,angle,Gray);
        ++detailed_;return;
    }
    if(disc&&pads.size()==2){
        for(auto p:pads)lead(p->at,2.7f);
        const float span=std::hypot(pads[0]->at.x-pads[1]->at.x,pads[0]->at.y-pads[1]->at.y);
        if(span>.1f){
            const Point normal{-(pads[1]->at.y-pads[0]->at.y)/span,(pads[1]->at.x-pads[0]->at.x)/span};
            const auto across=[&](float t){return Point{center.x+normal.x*t,center.y+normal.y*t};};
            const float r=std::clamp(span*.55f,1.7f,3.8f),height=r+1.15f;
            rod(v(across(-.95f),height),v(across(-.60f),height),r*.78f,r,Capacitor);
            rod(v(across(-.60f),height),v(across(.60f),height),r,r,Capacitor);
            rod(v(across(.60f),height),v(across(.95f),height),r,r*.78f,Capacitor);
        }
        ++detailed_;return;
    }
    if(header&&!pads.empty()){
        for(auto p:pads){body(p->at,2.3f,2.3f,0,2.3f,angle,Chip);body(p->at,.65f,.65f,2.3f,6.f,angle,Gold);}
        ++detailed_;return;
    }
    // A package must never claim a manufacturer-specific form when unknown.
    float w=std::clamp(part.box.width()*.65f,.7f,25.f),h=std::clamp(part.box.height()*.65f,.7f,25.f);
    if(pads.size()==2&&!pads[0]->through&&!pads[1]->through){
        const auto a=pads[0]->at,b=pads[1]->at;
        const float span=std::hypot(b.x-a.x,b.y-a.y);
        if(span>.2f){
            const float rot=std::atan2(b.y-a.y,b.x-a.x);
            body(center,span*.78f,std::clamp(span*.45f,.5f,3.f),.1f,.85f,rot,type=='C'?Capacitor:Chip);
            for(auto p:pads)body(p->at,span*.34f,std::clamp(span*.45f,.5f,3.f),.06f,.85f,rot,Metal);
            ++detailed_;return;
        }
    }
    body(center,w,h,.1f,1.75f,0,Chip);
    for(auto p:pads)if(p->through)lead(p->at,.9f);
    simplified_=true;
}

bool Pcb3D::open(const Board& board){
    faces_.clear(); detailed_=0; simplified_=false; dirty_=true; reset();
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
                if(sign>0){tri(v(poly[n],z),v(poly[i],z),v(poly[p],z),Mask);tri(v(poly[p],bottom),v(poly[i],bottom),v(poly[n],bottom),Mask);}
                else {tri(v(poly[p],z),v(poly[i],z),v(poly[n],z),Mask);tri(v(poly[n],bottom),v(poly[i],bottom),v(poly[p],bottom),Mask);}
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
        float radius=.65f;
        for(const auto& [layer,index]:pad.fills){
            const auto& l=layer<0?board.through:board.layers[size_t(layer)];
            if(index<l.fills.size()){
                const auto& b=l.fills[index].box;
                if(!b.empty())radius=std::clamp(std::min(b.width(),b.height())/2,.25f,8.f);
            }
        }
        const float a=backside?bottom+.025f:z-.09f;
        cylinder(pad.at,radius,a,a+.045f,Gold);
        if(pad.through)cylinder(pad.at,radius,backside?z-.09f:bottom+.025f,backside?z-.045f:bottom+.07f,Gold);
    }
    for(const auto& via:board.vias){
        if(faces_.size()>=MAX_FACES)break;
        cylinder(via.at,via.size/2,z-.09f,z-.045f,Gold);
        cylinder(via.at,via.size/2,bottom+.025f,bottom+.07f,Gold);
    }
    for(const auto& hole:board.holes){
        if(faces_.size()>=MAX_FACES)break;
        const auto& h=hole.drill;
        const Point p{(h.a.x+h.b.x)/2,(h.a.y+h.b.y)/2};
        cylinder(p,h.width/2,z-.13f,z-.11f,Black);
        cylinder(p,h.width/2,bottom+.09f,bottom+.11f,Black);
    }
    copper_faces_=faces_.size();
    for(const auto& layer:board.layers){
        if(layer.kind!=LayerKind::Silk)continue;
        const float side=layer.back?bottom+.045f:z-.12f;
        for(const auto& line:layer.strokes){
            if(faces_.size()>=MAX_FACES)break;
            track(line.a,line.b,std::max(.12f,line.width),side,Silk);
        }
        // Use the very same system glyph rasterizer as the 2D board.
        for(const auto& label:layer.texts){
            if(faces_.size()>=MAX_FACES||label.value.empty()||label.value.size()>48||!std::isfinite(label.height)||!std::isfinite(label.width)||label.height<=0||label.width<=0||label.width>42||label.height>7.5f)continue;
            constexpr float dpi=12;
            const int w=int(std::clamp(label.width*dpi+6,8.f,512.f)),h=int(std::clamp(label.height*dpi+6,8.f,96.f));
            Ink ink;ink.resize(w,h);
            ink.text(label.value,{w/2.f,h/2.f},label.height*dpi,label.width*dpi,0,label.mirrored,label.thickness*dpi);
            const float co=std::cos(label.angle),si=std::sin(label.angle);
            for(int iy=0;iy<h;iy++)for(int ix=0;ix<w;){
                if(ink.mask()[size_t(iy)*w+ix]<128){++ix;continue;}
                const int start=ix;while(ix<w&&ink.mask()[size_t(iy)*w+ix]>=128)++ix;
                const float dx=(float(start+ix)/2-w/2.f)/dpi,dy=(iy+.5f-h/2.f)/dpi;
                box({label.at.x+co*dx+si*dy,label.at.y-si*dx+co*dy},float(ix-start)/dpi,1/dpi,side,side+.02f,-label.angle,Silk);
            }
        }
    }
    silk_faces_=faces_.size();
    std::vector<std::vector<const Pad*>> pins(board.parts.size());
    for(const auto& pad:board.pads)if(pad.part>=0&&size_t(pad.part)<pins.size())pins[size_t(pad.part)].push_back(&pad);
    for(size_t i=0;i<board.parts.size();i++){
        if(faces_.size()>=MAX_FACES)break;
        const auto& part=board.parts[i];
        if(part.dnp||part.box.empty()||!valid(part.at))continue;
        package(part,pins[i],part.back?bottom+.08f:z-.08f);
    }
    return !faces_.empty();
}
void Pcb3D::rotate(float dx,float dy){yaw_=std::fmod(yaw_+dx*.008f,2*PI);pitch_=std::clamp(pitch_+dy*.008f,-PI,PI);dirty_=true;}
void Pcb3D::zoom(float f){if(std::isfinite(f)&&f>0){distance_=std::clamp(distance_/f,2.1f,9.f);dirty_=true;}}
void Pcb3D::reset(){yaw_=-.37f;pitch_=.72f;distance_=3.4f;front_=true;components_=true;copper_=true;silk_=true;mask_=true;dirty_=true;}
bool Pcb3D::render(int w,int h,uint16_t ground,uint16_t* pixels){
    if(!pixels||w<=0||h<=0||size_t(w)*h>1000000||faces_.empty())return false;
    const size_t count=size_t(w)*h;
    std::fill(pixels,pixels+count,ground);depth_.resize(count);
    // Quiet CAD ground grid; it is not part of the PCB mesh.
    const uint16_t grid=mix(ground,ground>0x8000?0:0xffff,25);
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        if((x+y/2)%48==0 || (x-y/2+w)%48==0)pixels[size_t(y)*w+x]=grid;
    }
    fenix::surface_t surf{pixels,count,w,h,w};
    std::array<uint16_t,std::size(MATERIALS)> palette{}; std::copy(std::begin(MATERIALS),std::end(MATERIALS),palette.begin());
    if(!mask_)palette[Mask]=palette[Edge];
    fenix::texture_t texture{palette.data(),palette.size(),int(palette.size()),1};
    fenix::camera_t cam;cam.pos={0,0,-distance_};cam.focal_length=66.f*std::min(1.f,float(w)/float(h));
    fenix::config_t cfg;cfg.backface_culling=false;cfg.ambient=.74f;cfg.light={-.4f,-.5f,-1.f};
    fenix::model_t model{0,faces_.data(),{}};model.trans.rotate={pitch_,yaw_,std::abs(std::sin(pitch_))>.001f?.10f:0.f};
    const auto section=[&](size_t begin,size_t end){
        if(end<=begin)return true;
        model.triangles=faces_.data()+begin;model.nof_triangles=uint32_t(end-begin);
        const bool ok=fenix::fenix3d_render_model(cfg,surf,model,&texture,cam,depth_.data(),depth_.size());
        cfg.clear_depth=false;return ok;
    };
    bool ok=section(0,board_faces_);
    if(copper_)ok=section(board_faces_,copper_faces_)&&ok;
    if(silk_)ok=section(copper_faces_,silk_faces_)&&ok;
    if(components_)ok=section(silk_faces_,faces_.size())&&ok;
    return ok;
}
namespace {
constexpr int VIEW_TOP=132, VIEW_STATUS=32, VIEW_PANEL=260, VIEW_MOBILE=60;
bool inspector(PocketOSAppContext& c){return c.width()>=1000;}
Button viewer_tool(PocketOSAppContext& c,int i){
    const int w=c.width()/6;
    return {i*w+5,HEADER+6,w-10,48};
}
Button viewer_layer(PocketOSAppContext& c,int i){
    if(inspector(c))return {c.width()-VIEW_PANEL+12,VIEW_TOP+70+i*56,VIEW_PANEL-24,48};
    const int w=c.width()/4;
    return {i*w+5,c.height()-VIEW_STATUS-VIEW_MOBILE+6,w-10,48};
}
}

void Pcb3D::draw(PocketOSAppContext& c){
    c.clear(c.theme_color(Color::Background));
    const auto bg=c.theme_color(Color::Background),ink=c.theme_color(Color::Text),faint=c.theme_color(Color::TextMuted),surface_color=c.theme_color(Color::Surface);
    const int panel=inspector(c)?VIEW_PANEL:0,top=VIEW_TOP,foot=VIEW_STATUS+(panel?0:VIEW_MOBILE);
    const int area_w=c.width()-panel,area_h=c.height()-top-foot;
    const float ratio=std::min(1.f,960.f/float(std::max(area_w,area_h)));
    const int w=std::max(1,int(area_w*ratio)),h=std::max(1,int(area_h*ratio));
    if(dirty_||cached_ground_!=bg||cached_w_!=w||cached_h_!=h){
        image_.resize(size_t(w)*h);render(w,h,bg,image_.data());
        cached_ground_=bg;cached_w_=w;cached_h_=h;dirty_=false;
    }
    const PocketOSSurface surface{PocketOSSurfaceFormat::RGB565,uint16_t(w),uint16_t(h),image_.size()*sizeof(uint16_t),image_.data()};
    c.draw_image_scaled(PocketOSImage{PocketOSImageType::RGB565,&surface},0,top,area_w,area_h);
    c.fill_rect(0,0,c.width(),top,0,surface_color);
    c.gui_button(12,10,110,52,"PCB");
    c.text(140,20,Size::Normal,ink,fitted(c,"RIZZISTA / FENIX 3D",Size::Normal,c.width()-265).c_str());
    studio_button(c,{c.width()-112,10,100,52},c.service_bool("THEME","dark")?"Light":"Dark");
    const char* tools[]={"Fit","Top","Bottom","Iso","-","+"};
    for(int i=0;i<6;i++)studio_button(c,viewer_tool(c,i),tools[i]);
    if(panel){
        c.fill_rect(area_w,top,panel,area_h,0,surface_color);
        c.fill_rect(area_w,top,1,area_h,0,faint);
        c.text(area_w+16,top+18,Size::Normal,ink,"Appearance");
        const int y=top+310;
        c.text(area_w+16,y,Size::Small,faint,"BOARD");
        c.text(area_w+16,y+34,Size::Small,ink,(std::to_string(parts_)+" parts").c_str());
        c.text(area_w+16,y+64,Size::Small,ink,(std::to_string(tracks_)+" tracks").c_str());
        c.text(area_w+16,y+94,Size::Small,ink,(std::to_string(vias_)+" vias").c_str());
        if(area_h>480)c.text(area_w+16,y+130,Size::Small,faint,(std::to_string(detailed_)+" detailed packages").c_str());
    }else c.fill_rect(0,c.height()-foot,c.width(),VIEW_MOBILE,0,surface_color);
    const char* layers[]={"Parts","Silk","Mask","Copper"};
    const bool visible[]={components_,silk_,mask_,copper_};
    for(int i=0;i<4;i++)studio_button(c,viewer_layer(c,i),layers[i],false,visible[i]);
    // Axis gizmo follows FENIX's X/Y/Z rotation order.
    const float cx=std::cos(pitch_),sx=std::sin(pitch_),cy=std::cos(yaw_),sy=std::sin(yaw_);
    const auto axis=[&](V v,const char* label,uint16_t color){
        const float y=v.y*cx-v.z*sx,z=v.y*sx+v.z*cx,x=v.x*cy+z*sy;
        const int ax=56,ay=top+57,ex=ax+int(35*(x*.995f-y*.100f)),ey=ay-int(35*(x*.100f+y*.995f));
        c.line(ax,ay,ex,ey,color);c.line(ax+1,ay,ex+1,ey,color);
        c.text(ex+3,ey-10,Size::Small,color,label);
    };
    axis({1,0,0},"X",0xF800);axis({0,-1,0},"Y",0x07A0);axis({0,0,1},"Z",0x299F);
    studio_status(c,simplified_?"3D | Approx. packages | Drag to orbit":"3D | Procedural packages | Drag to orbit");
}
bool Pcb3D::event(PocketOSAppContext& c,const PocketOSEvent& e){
    using T=PocketOSEventType;
    const int panel=inspector(c)?VIEW_PANEL:0,foot=VIEW_STATUS+(panel?0:VIEW_MOBILE);
    if(e.type==T::Drag&&e.y>VIEW_TOP&&e.y<c.height()-foot&&e.x<c.width()-panel){rotate(e.dx,e.dy);return true;}
    if(e.type==T::KeyEscape)return false;
    if(e.type!=T::Tap)return true;
    if(e.y<HEADER&&e.x<132)return false;
    if(e.y<HEADER&&e.x>=c.width()-120){toggle_theme(c);return true;}
    for(int i=0;i<6;i++)if(viewer_tool(c,i).contains(e.x,e.y)){
        switch(i){
        case 0:distance_=3.4f;dirty_=true;break;
        case 1:pitch_=yaw_=0;front_=true;dirty_=true;break;
        case 2:pitch_=PI;yaw_=0;front_=false;dirty_=true;break;
        case 3:yaw_=-.37f;pitch_=.72f;front_=true;dirty_=true;break;
        case 4:zoom(.8f);break;
        case 5:zoom(1.25f);break;
        }
        return true;
    }
    for(int i=0;i<4;i++)if(viewer_layer(c,i).contains(e.x,e.y)){
        switch(i){case 0:components_=!components_;break;case 1:silk_=!silk_;break;case 2:mask_=!mask_;break;case 3:copper_=!copper_;break;}
        dirty_=true;return true;
    }
    return true;
}
}
