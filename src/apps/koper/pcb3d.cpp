// RIZZISTA - FENIX 3D preview of the current Dushi Board, never an editor.
#include "pcb3d.h"
#include "studio.h"
#include "ink.h"

#include <algorithm>
#include <iterator>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstdio>

namespace pocketos::koper {
namespace {
using V = fenix::vertex_3d_t;
constexpr size_t MAX_FACES = 120000;
constexpr float PI = 3.14159265359f;
// Materials are a small RGB565-lighting atlas. FENIX perspective-correctly
// interpolates the light coordinate; the original renderer and Core stay pinned.
enum Mat : unsigned { Mask, Edge, Gold, BackCopper, FrontCopper, Chip, Resistor, Red, Blue, Capacitor,
    Metal, Black, Mark, Brown, BandRed, Orange, Yellow, Green, BandBlue, Violet, Gray, Silk, Stripe, Notch, Count };
struct Material { uint32_t rgb; float shine, power; };
constexpr Material MATERIALS[] = {
    {0xc42e3c,.12f,12}, {0xb79058,.10f,8}, {0xf5bd4b,.92f,14}, {0x397de2,.32f,12},
    {0xe94e4a,.30f,12}, {0x34363b,.24f,18}, {0xdfb57b,.27f,18}, {0xe01a26,1.f,30},
    {0x235baa,.35f,20}, {0xdf9439,.38f,22}, {0xb8c3ce,1.f,12}, {0x22252c,.18f,18},
    {0xd4d8dc,.12f,10}, {0x713619,.22f,12}, {0xc52625,.22f,14}, {0xec8121,.22f,12},
    {0xf1cd32,.22f,12}, {0x278653,.22f,12}, {0x2757ac,.22f,12}, {0x8744a0,.22f,12},
    {0x777e84,.18f,12}, {0xf5f2e7,.08f,8}, {0xb0b6bd,.25f,16}, {0x16181d,.08f,12}
};
static_assert(std::size(MATERIALS)==Count);
constexpr int RAMP=128, ATLAS_H=2*Count;
constexpr float DEFAULT_DISTANCE=3.4f, DEFAULT_YAW=-.23f, DEFAULT_PITCH=.62f, DEFAULT_ROLL=.14f;
float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
V add(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
V sub(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
V mul(V a,float b){return {a.x*b,a.y*b,a.z*b};}
V normal(V v){
    const float l=std::sqrt(dot(v,v));
    return l>1e-8f&&std::isfinite(l)?mul(v,1/l):V{0,0,-1};
}
V cross3(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
uint16_t rgb(float r,float g,float b){
    return uint16_t((unsigned(std::clamp(r,0.f,255.f)*31/255+.5f)<<11) |
                    (unsigned(std::clamp(g,0.f,255.f)*63/255+.5f)<<5) |
                    unsigned(std::clamp(b,0.f,255.f)*31/255+.5f));
}
float texrow(unsigned mat){return (2.f*mat+.75f)/(ATLAS_H-1);}
unsigned texmat(float row){return std::min(unsigned(Count)-1,unsigned(row*(ATLAS_H-1))/2);}
struct Rotation {
    float cx,sx,cy,sy,cz,sz;
    Rotation(float pitch,float yaw,float roll):cx(std::cos(pitch)),sx(std::sin(pitch)),cy(std::cos(yaw)),sy(std::sin(yaw)),cz(std::cos(roll)),sz(std::sin(roll)){}
    V operator()(V v)const {
        const float y=v.y*cx-v.z*sx,z=v.y*sx+v.z*cx,x=v.x*cy+z*sy;
        return {x*cz-y*sz,x*sz+y*cz,-v.x*sy+z*cy};
    }
};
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
    const float row=texrow(material);
    const V face{n.x/len,n.y/len,n.z/len};
    faces_.push_back({{a,{.5f,row}},{b,{.5f,row}},{c,{.5f,row}},face});
    normals_.push_back({face,face,face});
}
void Pcb3D::smooth_tri(V a,V b,V c,unsigned mat,V na,V nb,V nc){
    const size_t count=faces_.size();
    tri(a,b,c,mat);
    if(faces_.size()==count)return;
    // The vertex order in tri() is reflected from KiCad to FENIX.
    na.y=-na.y;nb.y=-nb.y;nc.y=-nc.y;
    normals_.back()={normal(na),normal(nc),normal(nb)};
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
    rod({at.x,at.y,z0},{at.x,at.y,z1},r,r,m);
}

// Continuous lathe: rounded shoulders share analytic normals even when their
// material changes (e.g. at a resistor band). No hidden caps between rings.
void Pcb3D::profile(V a,V b,const std::vector<Ring>& rings,int stripe,float stripe_angle){
    if(rings.size()<2)return;
    const V d=sub(b,a);
    const float length=std::sqrt(dot(d,d));
    if(!std::isfinite(length)||length<.0001f)return;
    const V n=mul(d,1/length);
    const float xy=std::hypot(n.x,n.y);
    const V u=xy>.0001f?V{-n.y/xy,n.x/xy,0}:V{1,0,0};
    const V v=cross3(n,u);
    const auto world=[&](V p){return V{(p.x-center_.x)*scale_,(p.y-center_.y)*scale_,p.z*scale_};};
    const auto radial=[&](float t){return add(mul(u,std::cos(t)),mul(v,std::sin(t)));};
    const auto center=[&](size_t k){return add(a,mul(d,rings[k].t));};
    const auto loc=[&](size_t k,float t){return world(add(center(k),mul(radial(t),rings[k].r)));};
    const auto norm=[&](size_t k,float t){
        const auto& lo=rings[k?k-1:k];const auto& hi=rings[std::min(k+1,rings.size()-1)];
        const float slope=(hi.r-lo.r)/std::max(.0001f,(hi.t-lo.t)*length);
        return normal(sub(radial(t),mul(n,slope)));
    };
    const int N=rings.size()>2?40:(std::max(rings.front().r,rings.back().r)<.4f?12:24);
    for(int i=0;i<N;i++){
        const float t=2*PI*i/N,s=2*PI*(i+1)/N;
        for(size_t k=0;k+1<rings.size();k++){
            const auto a0=loc(k,t),a1=loc(k,s),b0=loc(k+1,t),b1=loc(k+1,s);
            const auto na=norm(k,t),nb=norm(k,s),nc=norm(k+1,s),nd=norm(k+1,t);
            unsigned mat=rings[k].mat;
            if(stripe>=0&&rings[k].stripe&&std::cos((t+s)*.5f-stripe_angle)>.89f)mat=unsigned(stripe);
            smooth_tri(a0,a1,b1,mat,na,nb,nc);
            smooth_tri(a0,b1,b0,mat,na,nc,nd);
        }
        tri(world(center(0)),loc(0,s),loc(0,t),rings.front().mat);
        const size_t last=rings.size()-1;
        tri(world(center(last)),loc(last,t),loc(last,s),rings.back().mat);
    }
}
void Pcb3D::rod(V a,V b,float r0,float r1,unsigned material){
    if(r0<=0||r1<=0||!std::isfinite(r0)||!std::isfinite(r1))return;
    profile(a,b,{{0,r0,material},{1,r1,material}});
}

// An actual narrow rectangular strip follows the bent DIP lead centreline.
// Use four bevelled corners so the polished metal has a visible edge highlight.
void Pcb3D::ribbon(const std::vector<V>& path,Point across,float width,float thickness,unsigned material){
    if(path.size()<2)return;
    const V u=normal({across.x,across.y,0});
    const auto world=[&](V p){return V{(p.x-center_.x)*scale_,(p.y-center_.y)*scale_,p.z*scale_};};
    std::vector<std::array<V,8>> section;
    for(size_t i=0;i<path.size();i++){
        const V axis=normal(sub(path[std::min(i+1,path.size()-1)],path[i?i-1:i]));
        const V v=normal(cross3(axis,u));
        const float w=width*.5f,h=thickness*.5f,e=std::min(h*.5f,w*.2f);
        const Point corners[]={{-w+e,-h},{w-e,-h},{w,-h+e},{w,h-e},{w-e,h},{-w+e,h},{-w,h-e},{-w,-h+e}};
        std::array<V,8> ring{};
        for(int k=0;k<8;k++)ring[k]=world(add(path[i],add(mul(u,corners[k].x),mul(v,corners[k].y))));
        section.push_back(ring);
    }
    for(size_t i=0;i+1<section.size();i++)for(int k=0;k<8;k++){
        const int next=(k+1)%8;
        quad(section[i][k],section[i][next],section[i+1][next],section[i+1][k],material);
    }
    for(int k=1;k+1<8;k++){
        tri(section.front()[0],section.front()[k+1],section.front()[k],material);
        tri(section.back()[0],section.back()[k],section.back()[k+1],material);
    }
}

// 2D system glyphs become actual flat mesh quads on silk or package surfaces.
void Pcb3D::marking(const std::string& value,Point at,float width,float height,float angle,float z,unsigned material,bool mirror){
    if(value.empty()||value.size()>48||!valid(at)||!std::isfinite(width)||!std::isfinite(height)||width<=0||height<=0||width>42||height>7.5f)return;
    constexpr float dpi=16;
    const int w=int(std::clamp(width*dpi+6,8.f,672.f)),h=int(std::clamp(height*dpi+6,8.f,128.f));
    Ink ink;ink.resize(w,h);
    ink.text(value,{w/2.f,h/2.f},height*dpi,width*dpi,0,mirror,.13f*dpi);
    const float co=std::cos(angle),si=std::sin(angle);
    const auto point=[&](float x,float y){return V{(at.x+co*x+si*y-center_.x)*scale_,(at.y-si*x+co*y-center_.y)*scale_,z*scale_};};
    for(int iy=0;iy<h;iy++)for(int ix=0;ix<w;){
        if(faces_.size()>=MAX_FACES){simplified_=true;return;}
        if(ink.mask()[size_t(iy)*w+ix]<128){++ix;continue;}
        const int start=ix;while(ix<w&&ink.mask()[size_t(iy)*w+ix]>=128)++ix;
        const float x0=(start-w/2.f)/dpi,x1=(ix-w/2.f)/dpi,y=(iy-h/2.f)/dpi;
        if(z<0)quad(point(x0,y+1/dpi),point(x1,y+1/dpi),point(x1,y),point(x0,y),material);
        else quad(point(x0,y),point(x1,y),point(x1,y+1/dpi),point(x0,y+1/dpi),material);
    }
}

// DIP mould: 45 degree chamfers, recessed end notch, gently bevelled corners.
// Local Y is the long axis; rotate by ninety degrees for transposed footprints.
void Pcb3D::bevel(Point at,float w,float h,float angle,float surface,float sign,bool rows_x,bool notch_positive){
    if(!rows_x){std::swap(w,h);angle+=PI/2;notch_positive=!notch_positive;}
    const float co=std::cos(angle),si=std::sin(angle);
    const auto pos=[&](Point p,float z){return V{(at.x+co*p.x-si*p.y-center_.x)*scale_,(at.y+si*p.x+co*p.y-center_.y)*scale_,(surface+sign*z)*scale_};};
    // Convex perimeter with the slot on the pin-1 end. Matching rings make the
    // top chamfer a continuous surface; the slot narrows towards its floor.
    const auto outline=[&](float inset,float cut){
        const float x=w*.5f-inset,y=h*.5f-inset,c=.28f;
        const float r=std::min(.82f,x*.34f);
        std::vector<Point> p={{-x+c,-y},{x-c,-y},{x,-y+c},{x,y-c},{x-c,y},{-x+c,y},{-x,y-c},{-x,-y+c}};
        // Notch is a semicircle along the short end. Put it in positive Y
        // and reflect all points for the opposite pin-1 orientation.
        std::vector<Point> q;
        for(size_t i=0;i<p.size();i++){
            q.push_back(p[i]);
            if(i==4)for(int j=0;j<=12;j++){const float t=PI*j/12;q.push_back({r*std::cos(t),y-cut*std::sin(t)});}
        }
        if(!notch_positive){for(auto& pt:q)pt.y=-pt.y;std::reverse(q.begin(),q.end());}
        return q;
    };
    const float inset[]={.25f,0,0,.32f};
    const float levels[]={.45f,.68f,2.7f,3.05f};
    const float depth[]={0,0,.48f,.65f};
    const auto face=[&](V a,V b,V c,V d,unsigned mat){if(sign<0)quad(d,c,b,a,mat);else quad(a,b,c,d,mat);};
    for(int j=0;j<3;j++){
        const auto a=outline(inset[j],depth[j]),b=outline(inset[j+1],depth[j+1]);
        for(size_t k=0;k<a.size();k++){
            size_t n=(k+1)%a.size();
            face(pos(a[k],levels[j]),pos(a[n],levels[j]),pos(b[n],levels[j+1]),pos(b[k],levels[j+1]),Chip);
        }
    }
    const auto top=outline(inset[3],depth[3]);
    for(size_t k=0;k<top.size();k++){
        const size_t n=(k+1)%top.size();
        if(sign<0)tri(pos({0,0},levels[3]),pos(top[n],levels[3]),pos(top[k],levels[3]),Black);
        else tri(pos({0,0},levels[3]),pos(top[k],levels[3]),pos(top[n],levels[3]),Black);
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
            // Bent leads have rounded elbows instead of straight intersecting tubes.
            const auto wire=[&](Point pad,float end,float toward){
                const float bend=std::min(.5f,(span-length)*.20f);
                const Point p1{pad.x+toward*(b.x-a.x)/span*bend*.25f,pad.y+toward*(b.y-a.y)/span*bend*.25f};
                const Point p2{pad.x+toward*(b.x-a.x)/span*bend,pad.y+toward*(b.y-a.y)/span*bend};
                rod(v(pad,0),v(pad,h-bend),.255f,.255f,Metal);
                rod(v(pad,h-bend),v(p1,h-bend*.35f),.255f,.255f,Metal);
                rod(v(p1,h-bend*.35f),v(p2,h),.255f,.255f,Metal);
                rod(v(p2,h),v(at(end),h),.255f,.255f,Metal);
            };
            wire(a,-length/2,1);wire(b,length/2,-1);
            const unsigned material=type=='R'?Resistor:Black;
            const auto color=bands(part.value);
            // The profile is continuous at the paint stripes. This is a true
            // lathed body, including softened ceramic ends and gold tolerance band.
            const std::vector<Ring> rings={
                {0,r*.54f,material},{.035f,r*.76f,material},{.075f,r*.93f,material},{.12f,r,material},
                {.18f,r,type=='R'?color[0]:Metal},{.24f,r,material},
                {.31f,r,type=='R'?color[1]:Black},{.37f,r,material},
                {.44f,r,type=='R'?color[2]:Black},{.51f,r,material},
                {.79f,r,type=='R'?color[3]:Black},{.85f,r,material},
                {.88f,r,material},{.925f,r*.93f,material},{.965f,r*.76f,material},{1,r*.54f,material}
            };
            profile(v(at(-length/2),h),v(at(length/2),h),rings);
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
        const auto pin1=std::find_if(pads.begin(),pads.end(),[](const Pad* p){return p->number=="1";});
        Point pin_local=local.center();
        if(pin1!=pads.end()){
            const float dx=(*pin1)->at.x-part.at.x,dy=(*pin1)->at.y-part.at.y;
            pin_local={co*dx+si*dy,-si*dx+co*dy};
        }
        const bool notch_positive=rows_x?pin_local.y>local.center().y:pin_local.x>local.center().x;
        bevel(center,w,h,angle,surface,sign,rows_x,notch_positive);
        for(auto p:pads){
            const float x=p->at.x-part.at.x,y=p->at.y-part.at.y;
            Point q{co*x+si*y,-si*x+co*y},in=q;
            if(rows_x)in.x=local.center().x+(q.x<local.center().x?-w/2:w/2);
            else in.y=local.center().y+(q.y<local.center().y?-h/2:h/2);
            const Point edge=world(in),outer=p->at;
            const auto along=[&](float t){return Point{edge.x+(outer.x-edge.x)*t,edge.y+(outer.y-edge.y)*t};};
            const Point across=rows_x?Point{-si,co}:Point{co,si};
            ribbon({v(along(-.12f),2.28f),v(along(.20f),2.28f),v(along(.62f),2.09f),
                v(along(.89f),1.72f),v(outer,1.22f),v(outer,.07f)},across,.60f,.20f,Metal);
        }
        // Actual package value, not a hard-coded NE555 decoration.
        if(!part.value.empty()){
            const float mw=std::min(w,h)*.82f,mh=std::min(.9f,mw/float(std::max<size_t>(3,part.value.size()))*1.35f);
            marking(part.value,center,mw,mh,-angle+(rows_x?0:PI/2),z(3.065f),Mark,part.back);
        }
        if(pin1!=pads.end()){
            const Point mark{center.x+((*pin1)->at.x-center.x)*.58f,center.y+((*pin1)->at.y-center.y)*.58f};
            stack(mark,3.051f,3.065f,.29f,.29f,Notch);
        }
        ++detailed_;return;
    }
    if(led&&pads.size()==2){
        for(auto p:pads)lead(p->at,1.15f);
        const float r=std::clamp(std::min(part.box.width(),part.box.height())*.38f,1.4f,3.f);
        // A moulded epoxy lens: flange, cylindrical skirt and a smoothly
        // sampled spherical dome. Specular highlights follow the orbit.
        const float h=2.7f+r,base=.6f;
        std::vector<Ring> rings={{0,r*1.05f,Red},{.035f,r*1.12f,Red},{.10f,r*1.12f,Red},
            {.13f,r,Red},{(2.7f-base)/(h-base),r,Red}};
        for(int i=1;i<=12;i++){
            const float t=PI*.5f*i/12;
            rings.push_back({(2.7f+r*std::sin(t)-base)/(h-base),std::max(.015f,r*std::cos(t)),Red});
        }
        profile(v(center,base),v(center,h),rings);
        ++detailed_;return;
    }
    if(radial&&pads.size()>=2){
        for(auto p:pads)lead(p->at,.7f);
        const float r=std::clamp(std::min(part.box.width(),part.box.height())*.36f,1.5f,6.f);
        const float height=std::clamp(r*3.1f,5.f,15.f);
        const Point pol=pads[1]->at;
        // Real rolled aluminium rims, a recessed vented lid, satin sleeve
        // and a polarity strip pointing toward the second (negative) pad.
        const float stripe_angle=std::atan2((pol.y-center.y)*sign,pol.x-center.x);
        profile(v(center,.6f),v(center,height),{
            {0,r*.84f,Metal},{.025f,r*.96f,Metal},{.055f,r,Black},
            {.10f,r,Black,true},{.85f,r,Black,true},{.91f,r,Black},
            {.95f,r*.97f,Metal},{.985f,r*.91f,Metal},{1,r*.89f,Metal}
        },Stripe,stripe_angle);
        // Engraved X inside the aluminium crown (real surface marks).
        body(center,r*1.35f,.14f,height,height+.025f,angle+PI/4,Gray);
        body(center,.14f,r*1.35f,height,height+.025f,angle+PI/4,Gray);
        ++detailed_;return;
    }
    if(disc&&pads.size()==2){
        for(auto p:pads)lead(p->at,2.7f);
        const float span=std::hypot(pads[0]->at.x-pads[1]->at.x,pads[0]->at.y-pads[1]->at.y);
        if(span>.1f){
            const Point normal{-(pads[1]->at.y-pads[0]->at.y)/span,(pads[1]->at.x-pads[0]->at.x)/span};
            const auto across=[&](float t){return Point{center.x+normal.x*t,center.y+normal.y*t};};
            const float r=std::clamp(span*.55f,1.7f,3.8f),height=r+1.15f;
            profile(v(across(-.95f),height),v(across(.95f),height),{
                {0,r*.48f,Capacitor},{.08f,r*.75f,Capacitor},{.20f,r*.92f,Capacitor},
                {.40f,r,Capacitor},{.60f,r,Capacitor},{.80f,r*.92f,Capacitor},
                {.92f,r*.75f,Capacitor},{1,r*.48f,Capacitor}});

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
    faces_.clear(); normals_.clear(); detailed_=0; simplified_=false; dirty_=true; reset();
    const auto extent=board.size.empty()?board.extent:board.size;
    if(extent.empty()||!std::isfinite(extent.width())||!std::isfinite(extent.height())||extent.width()<=0||extent.height()<=0)return false;
    center_=extent.center(); scale_=2.5f/std::max(extent.width(),extent.height());
    width_mm_=extent.width();height_mm_=extent.height();title_=board.title;
    const float thick=std::clamp(board.thickness>0?board.thickness:1.6f,.2f,10.f);
    // FENIX's camera is on negative Z; front copper and packages are there.
    const float z=-thick/2, bottom=thick/2;
    ground_z_=(bottom+.25f)*scale_;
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
            if(!ear){faces_.clear();normals_.clear();simplified_=true;break;}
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
        // All printed labels come from the KiCad board, as before.
        for(const auto& label:layer.texts)
            marking(label.value,label.at,label.width,label.height,label.angle,side,Silk,label.mirrored);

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
void Pcb3D::reset(){
    yaw_=DEFAULT_YAW;pitch_=DEFAULT_PITCH;distance_=DEFAULT_DISTANCE;
    front_=components_=copper_=silk_=mask_=true;fit_pending_=dirty_=true;
}
namespace {
void grid_line(uint16_t* pixels,int w,int h,Point a,Point b,uint16_t color){
    // Clip first: ground lines close to the camera can project far offscreen.
    const float dx=b.x-a.x,dy=b.y-a.y;
    float lo=0,hi=1;
    const auto clip=[&](float p,float q){
        if(std::abs(p)<1e-6f)return q>=0;
        const float t=q/p;
        if(p<0)lo=std::max(lo,t);else hi=std::min(hi,t);
        return lo<=hi;
    };
    if(!clip(-dx,a.x)||!clip(dx,w-1-a.x)||!clip(-dy,a.y)||!clip(dy,h-1-a.y))return;
    const int x0=int(std::lround(a.x+lo*dx)),y0=int(std::lround(a.y+lo*dy));
    const int x1=int(std::lround(a.x+hi*dx)),y1=int(std::lround(a.y+hi*dy));
    const int n=std::max(std::abs(x1-x0),std::abs(y1-y0));
    if(n==0)return;
    for(int i=0;i<=n;i++){
        const int x=x0+(x1-x0)*i/n,y=y0+(y1-y0)*i/n;
        if(x>=0&&x<w&&y>=0&&y<h)pixels[size_t(y)*w+x]=color;
    }
}
}
bool Pcb3D::render(int w,int h,uint16_t ground,uint16_t* pixels){
    if(!pixels||w<=0||h<=0||size_t(w)*h>1000000||faces_.empty()||normals_.size()!=faces_.size())return false;
    const size_t count=size_t(w)*h;
    const float roll=std::abs(std::sin(pitch_))>.001f?DEFAULT_ROLL:0;
    const Rotation rotate(pitch_,yaw_,roll);

    // Fit the real mesh, including its tallest packages, to the actual viewport.
    // The focal length remains fixed during orbit; therefore dragging does not
    // unexpectedly zoom. The Fit control and presets explicitly reframe.
    if(fit_pending_||fit_w_!=w||fit_h_!=h){
        camera_offset_={};
        float xmax=.01f,ymax=.01f;
        // Correct for the perspective foreshortening of the front/back edges.
        // Centre their projected bounds rather than the unprojected board.
        for(int step=0;step<3;step++){
            float lx=1e10f,ly=1e10f,hx=-1e10f,hy=-1e10f;
            for(const auto& f:faces_)for(V p:{f.v0.pos,f.v1.pos,f.v2.pos}){
                const auto v=rotate(p);
                const float depth=std::max(.15f,v.z+DEFAULT_DISTANCE);
                const float x=(v.x-camera_offset_.x)/depth,y=(v.y-camera_offset_.y)/depth;
                lx=std::min(lx,x);hx=std::max(hx,x);ly=std::min(ly,y);hy=std::max(hy,y);
            }
            if(step<2){
                camera_offset_.x+=(lx+hx)*.5f*DEFAULT_DISTANCE;
                camera_offset_.y+=(ly+hy)*.5f*DEFAULT_DISTANCE;
            }
            xmax=std::max({.01f,std::abs(lx),std::abs(hx)});
            ymax=std::max({.01f,std::abs(ly),std::abs(hy)});
        }
        const float margin=.44f;
        const float focal_pixels=std::min(w*margin/xmax,h*margin/ymax);
        focal_=std::clamp(focal_pixels*72.f/h,10.f,200.f);
        fit_w_=w;fit_h_=h;fit_pending_=false;
    }

    // Neutral studio ground and perspective grid, bright in Light, quiet in Dark.
    const bool light=ground>0x8000;
    const uint16_t backdrop=mix(ground,light?rgb(199,207,219):rgb(5,20,34),light?155:75);
    const uint16_t grid=mix(backdrop,light?rgb(119,135,156):rgb(56,83,106),light?62:86);
    std::fill(pixels,pixels+count,backdrop);depth_.resize(count);
    fenix::camera_t cam;cam.pos={camera_offset_.x,camera_offset_.y,-distance_};cam.focal_length=focal_;
    const float fp=.5f*h*cam.focal_length/cam.sensor_height;
    const auto grid_segment=[&](V a,V b){
        a=rotate(a);b=rotate(b);a.z+=distance_;b.z+=distance_;
        a.x-=camera_offset_.x;b.x-=camera_offset_.x;a.y-=camera_offset_.y;b.y-=camera_offset_.y;
        constexpr float near=.15f;
        if(a.z<near&&b.z<near)return;
        if(a.z<near)a=add(a,mul(sub(b,a),(near-a.z)/(b.z-a.z)));
        if(b.z<near)b=add(b,mul(sub(a,b),(near-b.z)/(a.z-b.z)));
        const Point x{w*.5f+fp*a.x/a.z,h*.5f-fp*a.y/a.z};
        const Point y{w*.5f+fp*b.x/b.z,h*.5f-fp*b.y/b.z};
        grid_line(pixels,w,h,x,y,grid);
    };
    for(int i=-24;i<=24;i++){
        const float t=i*.24f,far=5.76f;
        grid_segment({t,-far,ground_z_},{t,far,ground_z_});
        grid_segment({-far,t,ground_z_},{far,t,ground_z_});
    }

    // A material row contains its shade ramp, from dark diffuse to white glint.
    // Per-vertex light is interpolated by the unmodified FENIX texture rasterizer.
    std::array<uint16_t,RAMP*ATLAS_H> palette{};
    for(unsigned m=0;m<Count;m++){
        const auto color=MATERIALS[(!mask_&&m==Mask)?Edge:m].rgb;
        const float r=float((color>>16)&255),g=float((color>>8)&255),b=float(color&255);
        for(int x=0;x<RAMP;x++){
            const float t=float(x)/(RAMP-1);
            const float diffuse=std::min(1.f,t/.72f);
            const float shine=std::max(0.f,(t-.72f)/.28f);
            const uint16_t c=rgb(r*diffuse+(255-r*diffuse)*shine,g*diffuse+(255-g*diffuse)*shine,b*diffuse+(255-b*diffuse)*shine);
            palette[size_t(2*m)*RAMP+x]=c;palette[size_t(2*m+1)*RAMP+x]=c;
        }
    }
    const V key=normal({-.43f,.64f,-1}),fill=normal({.78f,.15f,-.5f});
    const V half_key=normal(add(key,{0,0,-1})),half_fill=normal(add(fill,{0,0,-1}));
    for(size_t i=0;i<faces_.size();i++){
        auto& f=faces_[i];
        const unsigned m=texmat(f.v0.tc.v);
        const auto mat=MATERIALS[(!mask_&&m==Mask)?Edge:m];
        const auto shade=[&](V n){
            n=rotate(n);
            const float diffuse=.44f+.43f*std::max(0.f,dot(n,key))+.18f*std::max(0.f,dot(n,fill));
            const float spec=std::max(std::pow(std::max(0.f,dot(n,half_key)),mat.power),
                .40f*std::pow(std::max(0.f,dot(n,half_fill)),mat.power*.75f));
            return std::clamp(.72f*diffuse+.43f*mat.shine*spec,0.f,1.f);
        };
        f.v0.tc.u=shade(normals_[i][0]);f.v1.tc.u=shade(normals_[i][1]);f.v2.tc.u=shade(normals_[i][2]);
    }
    fenix::surface_t surf{pixels,count,w,h,w};
    fenix::texture_t texture{palette.data(),palette.size(),RAMP,ATLAS_H};
    fenix::config_t cfg;cfg.backface_culling=false;cfg.flat_shading=false;cfg.perspective_step=2;
    fenix::model_t model{0,faces_.data(),{}};model.trans.rotate={pitch_,yaw_,roll};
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

    // Contact shadows from the rendered depth itself. The exterior soft shadow
    // is a separable blur of the actual silhouette; no guessed component shapes
    // or overpainting of board markings. Reused buffers are bounded by viewport.
    shadow_.assign(count,0);blur_.resize(count);
    const int shift_x=std::max(2,w/190),shift_y=std::max(3,h/68);
    const auto covered=[&](int x,int y){return x>=0&&x<w&&y>=0&&y<h&&depth_[size_t(y)*w+x]<1e20f;};
    for(int y=0;y<h;y++)for(int x=0;x<w;x++)if(covered(x-shift_x,y-shift_y))shadow_[size_t(y)*w+x]=255;
    const int radius=std::clamp(std::min(w,h)/70,3,13),span=2*radius+1;
    for(int y=0;y<h;y++){
        int sum=0;for(int x=0;x<=radius&&x<w;x++)sum+=shadow_[size_t(y)*w+x];
        for(int x=0;x<w;x++){
            blur_[size_t(y)*w+x]=uint8_t(sum/span);
            if(x-radius>=0)sum-=shadow_[size_t(y)*w+x-radius];
            if(x+radius+1<w)sum+=shadow_[size_t(y)*w+x+radius+1];
        }
    }
    for(int x=0;x<w;x++){
        int sum=0;for(int y=0;y<=radius&&y<h;y++)sum+=blur_[size_t(y)*w+x];
        for(int y=0;y<h;y++){
            const size_t k=size_t(y)*w+x;
            if(!covered(x,y))pixels[k]=mix(pixels[k],0,sum/span*(light?108:144)/255);
            if(y-radius>=0)sum-=blur_[size_t(y-radius)*w+x];
            if(y+radius+1<h)sum+=blur_[size_t(y+radius+1)*w+x];
        }
    }
    if(components_){
        const int sample=std::max(2,std::min(w,h)/115);
        const Point offsets[]={{-1,-1},{0,-1},{-1,0},{-2,-1},{-1,-2},{1,-1}};
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            const size_t k=size_t(y)*w+x;
            if(!covered(x,y))continue;
            int occlusion=0;
            for(const auto o:offsets){
                const int ix=x+int(o.x)*sample,iy=y+int(o.y)*sample;
                if(!covered(ix,iy))continue;
                const float delta=depth_[k]-depth_[size_t(iy)*w+ix];
                if(delta>.038f&&delta<.8f)++occlusion;
            }
            if(occlusion)pixels[k]=mix(pixels[k],0,occlusion*9);
        }
    }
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
Button viewer_preset(PocketOSAppContext& c,int i){
    return {c.width()-VIEW_PANEL+12,VIEW_TOP+341+i*45,VIEW_PANEL-24,40};
}
bool panel_presets(PocketOSAppContext& c){return inspector(c)&&c.height()>=690;}
void layer_row(PocketOSAppContext& c,const Button& b,const char* label,bool on){
    const auto stroke=c.theme_color(Color::TextMuted),ink=c.theme_color(Color::Text);
    const int size=27,x=b.x+8,y=b.y+(b.h-size)/2;
    c.fill_rect(x,y,size,size,4,on?c.theme_color(Color::AccentBright):stroke);
    if(!on)c.fill_rect(x+2,y+2,size-4,size-4,3,c.theme_color(Color::Surface));
    else {
        for(int i=0;i<3;i++){c.line(x+5,y+13+i,x+11,y+19+i,0xffff);c.line(x+11,y+19+i,x+22,y+7+i,0xffff);}
    }
    c.text(x+size+12,b.y+(b.h-c.text_height(Size::Small))/2,Size::Small,ink,label);
}

}

void Pcb3D::draw(PocketOSAppContext& c){
    c.clear(c.theme_color(Color::Background));
    const auto bg=c.theme_color(Color::Background),ink=c.theme_color(Color::Text),faint=c.theme_color(Color::TextMuted),surface_color=c.theme_color(Color::Surface);
    const int panel=inspector(c)?VIEW_PANEL:0,top=VIEW_TOP,foot=VIEW_STATUS+(panel?0:VIEW_MOBILE);
    const int area_w=c.width()-panel,area_h=c.height()-top-foot;
    const float ratio=std::min({1.f,1152.f/float(std::max(area_w,area_h)),std::sqrt(950000.f/std::max(1.f,float(area_w)*area_h))});
    const int w=std::max(1,int(area_w*ratio)),h=std::max(1,int(area_h*ratio));
    if(dirty_||cached_ground_!=bg||cached_w_!=w||cached_h_!=h){
        image_.resize(size_t(w)*h);render(w,h,bg,image_.data());
        cached_ground_=bg;cached_w_=w;cached_h_=h;dirty_=false;
    }
    const PocketOSSurface surface{PocketOSSurfaceFormat::RGB565,uint16_t(w),uint16_t(h),image_.size()*sizeof(uint16_t),image_.data()};
    c.draw_image_scaled(PocketOSImage{PocketOSImageType::RGB565,&surface},0,top,area_w,area_h);
    c.fill_rect(0,0,c.width(),top,0,surface_color);
    c.gui_button(12,10,110,52,"PCB");
    const std::string header=title_.empty()?"RIZZISTA / FENIX 3D":"RIZZISTA / "+title_+" / 3D";
    c.text(140,20,Size::Normal,ink,fitted(c,header,Size::Normal,c.width()-265).c_str());
    studio_button(c,{c.width()-112,10,100,52},c.service_bool("THEME","dark")?"Light":"Dark");
    const char* tools[]={"Fit","Top","Bottom","Iso","-","+"};
    for(int i=0;i<6;i++)studio_button(c,viewer_tool(c,i),tools[i]);
    if(panel){
        c.fill_rect(area_w,top,panel,area_h,0,surface_color);
        c.fill_rect(area_w,top,1,area_h,0,faint);
        c.text(area_w+16,top+18,Size::Normal,ink,"VIEW");
        const int y=top+310;
        c.fill_rect(area_w+12,y-8,panel-24,1,0,faint);
        if(panel_presets(c)){
            c.text(area_w+16,y,Size::Small,ink,"View presets");
            const char* names[]={"Top","Bottom","Isometric"};
            const bool active[]={std::abs(pitch_)<.01f,std::abs(std::abs(pitch_)-PI)<.01f,std::abs(pitch_-DEFAULT_PITCH)<.01f&&std::abs(yaw_-DEFAULT_YAW)<.01f};
            for(int i=0;i<3;i++)studio_button(c,viewer_preset(c,i),names[i],false,active[i]);
        }else c.text(area_w+16,y,Size::Small,ink,(std::to_string(detailed_)+" detailed packages").c_str());
    }else c.fill_rect(0,c.height()-foot,c.width(),VIEW_MOBILE,0,surface_color);
    const char* compact[]={"Parts","Silk","Mask","Copper"};
    const char* full[]={"Components","Silkscreen","Solder mask","Copper"};
    const bool visible[]={components_,silk_,mask_,copper_};
    for(int i=0;i<4;i++){
        if(panel)layer_row(c,viewer_layer(c,i),full[i],visible[i]);
        else studio_button(c,viewer_layer(c,i),compact[i],false,visible[i]);
    }
    // Axis gizmo follows the actual FENIX rotation, at the lower-left like
    // Eline's CAD reference. Z points away from the top of the PCB.
    const Rotation rotate(pitch_,yaw_,std::abs(std::sin(pitch_))>.001f?DEFAULT_ROLL:0.f);
    const auto axis=[&](V v,const char* label,uint16_t color){
        const auto p=rotate(v);const int ax=56,ay=top+area_h-54;
        const int ex=ax+int(35*p.x),ey=ay-int(35*p.y);
        c.line(ax,ay,ex,ey,color);c.line(ax+1,ay,ex+1,ey,color);
        c.fill_rect(ex-2,ey-2,5,5,1,color);
        c.text(ex+4,ey-10,Size::Small,color,label);
    };
    axis({1,0,0},"X",0xF800);axis({0,-1,0},"Y",0x07A0);axis({0,0,-1},"Z",0x299F);
    const auto mm=[](float v){char label[40];std::snprintf(label,sizeof(label),"%.1f",double(v));return std::string(label);};
    const std::string size=mm(width_mm_)+" x "+mm(height_mm_)+" mm";
    const std::string view=std::abs(pitch_)<.01f?"Top":std::abs(std::abs(pitch_)-PI)<.01f?"Bottom":"Perspective";
    studio_status(c,(size+" | "+view+(simplified_?" | Approx. packages":" | Drag to orbit")).c_str());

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
        case 0:distance_=DEFAULT_DISTANCE;fit_pending_=dirty_=true;break;
        case 1:pitch_=yaw_=0;front_=true;distance_=DEFAULT_DISTANCE;fit_pending_=dirty_=true;break;
        case 2:pitch_=PI;yaw_=0;front_=false;distance_=DEFAULT_DISTANCE;fit_pending_=dirty_=true;break;
        case 3:yaw_=DEFAULT_YAW;pitch_=DEFAULT_PITCH;front_=true;distance_=DEFAULT_DISTANCE;fit_pending_=dirty_=true;break;
        case 4:zoom(.8f);break;
        case 5:zoom(1.25f);break;
        }
        return true;
    }
    if(panel_presets(c))for(int i=0;i<3;i++)if(viewer_preset(c,i).contains(e.x,e.y)){
        pitch_=i==0?0:i==1?PI:DEFAULT_PITCH;
        yaw_=i==2?DEFAULT_YAW:0;front_=i!=1;
        distance_=DEFAULT_DISTANCE;fit_pending_=dirty_=true;return true;
    }
    for(int i=0;i<4;i++)if(viewer_layer(c,i).contains(e.x,e.y)){
        switch(i){case 0:components_=!components_;break;case 1:silk_=!silk_;break;case 2:mask_=!mask_;break;case 3:copper_=!copper_;break;}
        dirty_=true;return true;
    }
    return true;
}
}
