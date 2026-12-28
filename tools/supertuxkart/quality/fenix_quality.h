#pragma once

// Optional RGB565 quality pipeline. No GPU or additional full-size color buffer.
// The original FENIX rasterizer remains the FAST implementation.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>
#include <utility>

namespace fenix::quality {

struct RGBA { float r=1,g=1,b=1,a=1; };
using Vec3 = std::array<float,3>;
inline float clamp(float x,float low=0.f,float high=1.f)
{return !(x>low)?low:x<high?x:high;}
inline float dot(Vec3 a,Vec3 b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
inline Vec3 cross(Vec3 a,Vec3 b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
inline Vec3 unit(Vec3 a)
{
    const float d=std::sqrt(dot(a,a));
    return d>1e-8f&&std::isfinite(d)?Vec3{a[0]/d,a[1]/d,a[2]/d}:Vec3{0,1,0};
}
inline RGBA unpack(uint16_t c,uint8_t a=255)
{return {float(c>>11)/31,float((c>>5)&63)/63,float(c&31)/31,float(a)/255};}
inline uint16_t pack(RGBA c)
{
    return uint16_t((unsigned(clamp(c.r)*31+.5f)<<11)|
                    (unsigned(clamp(c.g)*63+.5f)<<5)|unsigned(clamp(c.b)*31+.5f));
}
inline RGBA mix(RGBA a,RGBA b,float t)
{return {a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t,a.a+(b.a-a.a)*t};}

struct Image {
    const uint16_t* pixels=nullptr;
    const uint8_t* alpha=nullptr;
    int w=0,h=0;
};
struct Level {
    int w=0,h=0;
    std::vector<uint16_t> pixels;
    std::vector<uint8_t> alpha;
    Image view() const{return {pixels.data(),alpha.empty()?nullptr:alpha.data(),w,h};}
};

inline std::vector<Level> mip_chain(Image src)
{
    std::vector<Level> chain;
    if(!src.pixels||src.w<=0||src.h<=0)return chain;
    while(src.w>1||src.h>1) {
        Level dst;
        dst.w=std::max(1,src.w/2);dst.h=std::max(1,src.h/2);
        dst.pixels.resize(size_t(dst.w)*dst.h);
        if(src.alpha)dst.alpha.resize(dst.pixels.size());
        for(int y=0;y<dst.h;++y)for(int x=0;x<dst.w;++x) {
            // NPOT: include all source texels, not just the even-sized part.
            const int x0=x*src.w/dst.w,x1=(x+1)*src.w/dst.w;
            const int y0=y*src.h/dst.h,y1=(y+1)*src.h/dst.h;
            float r=0,g=0,b=0,a=0;
            int n=0;
            for(int j=y0;j<y1;++j)for(int i=x0;i<x1;++i) {
                const size_t k=size_t(j)*src.w+i;
                auto c=unpack(src.pixels[k],src.alpha?src.alpha[k]:255);
                r+=c.r*c.a;g+=c.g*c.a;b+=c.b*c.a;a+=c.a;++n;
            }
            const auto k=size_t(y)*dst.w+x;
            const float norm=a>0?1/a:0;
            dst.pixels[k]=pack({r*norm,g*norm,b*norm});
            if(src.alpha)dst.alpha[k]=uint8_t(clamp(a/n)*255+.5f);
        }
        chain.push_back(std::move(dst));src=chain.back().view();
    }
    return chain;
}

struct Texture {
    Image base;
    const std::vector<Level>* mips=nullptr;
    bool repeat_u=false,repeat_v=false;
};
inline RGBA texel(Image im,int x,int y)
{
    const size_t i=size_t(y)*im.w+x;
    return unpack(im.pixels[i],im.alpha?im.alpha[i]:255);
}
inline int wrap(int x,int n,bool repeat)
{
    if(!repeat)return std::clamp(x,0,n-1);
    x%=n;return x<0?x+n:x;
}
// Once UVs are normalized, each edge tap is at most one texel outside.
inline int edge_index(int x,int n,bool repeat)
{return x<0?(repeat?n-1:0):x>=n?(repeat?0:n-1):x;}
struct Taps {size_t a,b,c,d;float x,y;};
inline Taps taps(Image im,float u,float v,bool ru,bool rv)
{
    u=ru&&std::isfinite(u)?u-std::floor(u):clamp(u);
    v=rv&&std::isfinite(v)?v-std::floor(v):clamp(v);
    const float x=u*im.w-.5f,y=v*im.h-.5f;
    const int ix=int(std::floor(x)),iy=int(std::floor(y));
    const int x0=edge_index(ix,im.w,ru),x1=edge_index(ix+1,im.w,ru);
    const size_t y0=size_t(edge_index(iy,im.h,rv))*im.w,y1=size_t(edge_index(iy+1,im.h,rv))*im.w;
    return {y0+x0,y0+x1,y1+x0,y1+x1,x-ix,y-iy};
}
inline float interpolate(float a,float b,float c,float d,const Taps& t)
{
    const float top=a+(b-a)*t.x,bottom=c+(d-c)*t.x;
    return top+(bottom-top)*t.y;
}
inline RGBA bilinear(Image im,float u,float v,bool ru,bool rv)
{
    if(!im.pixels||im.w<=0||im.h<=0)return {};
    const auto t=taps(im,u,v,ru,rv);
    const auto a=im.pixels[t.a],b=im.pixels[t.b],c=im.pixels[t.c],d=im.pixels[t.d];
    // Interpolate the native 5/6-bit channels, normalize only once per channel.
    return {interpolate(a>>11,b>>11,c>>11,d>>11,t)*(1.f/31),
            interpolate((a>>5)&63,(b>>5)&63,(c>>5)&63,(d>>5)&63,t)*(1.f/63),
            interpolate(a&31,b&31,c&31,d&31,t)*(1.f/31),
            im.alpha?interpolate(im.alpha[t.a],im.alpha[t.b],im.alpha[t.c],im.alpha[t.d],t)*(1.f/255):1.f};
}
inline float alpha_bilinear(const Texture& tex,float u,float v)
{
    const auto im=tex.base;
    if(!im.alpha||im.w<=0||im.h<=0)return 1.f;
    const auto t=taps(im,u,v,tex.repeat_u,tex.repeat_v);
    return interpolate(im.alpha[t.a],im.alpha[t.b],im.alpha[t.c],im.alpha[t.d],t)*(1.f/255);
}
inline Image lod(const Texture& tex,float footprint)
{
    if(!tex.mips||tex.mips->empty()||!(footprint>=1.414214f))return tex.base;
    // Nearest mip level; bilinear within that level. Avoid per-fragment log2.
    size_t i=0;
    while(footprint>=2.828428f&&i+1<tex.mips->size()){footprint*=.5f;++i;}
    return (*tex.mips)[i].view();
}
inline RGBA sample(const Texture& tex,float u,float v,float footprint=1.f)
{return bilinear(lod(tex,footprint),u,v,tex.repeat_u,tex.repeat_v);}

enum class Combine { None, Modulate, Add, Alpha, Modulate2, Modulate4 };
inline RGBA combine(RGBA a,RGBA b,Combine mode,float weight)
{
    switch(mode) {
    case Combine::Modulate:a.r*=b.r;a.g*=b.g;a.b*=b.b;break;
    case Combine::Modulate2:a.r*=2*b.r;a.g*=2*b.g;a.b*=2*b.b;break;
    case Combine::Modulate4:a.r*=4*b.r;a.g*=4*b.g;a.b*=4*b.b;break;
    case Combine::Add:a.r+=b.r;a.g+=b.g;a.b+=b.b;break;
    case Combine::Alpha:
        a=mix(a,{b.r,b.g,b.b,a.a},clamp(weight*b.a));break;
    default:break;
    }
    return a;
}

// Local directional shadow map, rasterized from the same world triangles.
// Double buffered: the previous complete map is read while the next is built.
struct ShadowMap {
    static constexpr int size=256;
    static constexpr float span=80.f;
    Vec3 center{},right{},up{},sun{};
    std::vector<float> depth;
    bool ready=false;
    void begin(Vec3 at,Vec3 light)
    {
        sun=unit(light);center=at;
        right=unit(cross(std::abs(sun[1])>.9f?Vec3{0,0,1}:Vec3{0,1,0},sun));
        up=cross(sun,right);
        depth.assign(size_t(size)*size,-std::numeric_limits<float>::max());
        ready=true;
    }
    Vec3 project(Vec3 p) const
    {
        Vec3 d{p[0]-center[0],p[1]-center[1],p[2]-center[2]};
        return {(dot(right,d)/span+.5f)*size,(dot(up,d)/span+.5f)*size,dot(sun,d)};
    }
    bool insert(Vec3 p0,Vec3 p1,Vec3 p2,const Texture* cutout=nullptr,
                std::array<float,6> uv={})
    {
        if(!ready)return false;
        const auto a=project(p0),b=project(p1),c=project(p2);
        const float det=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1]);
        if(!std::isfinite(det)||std::abs(det)<1e-5f)return false;
        const float minx=std::min({a[0],b[0],c[0]}),maxx=std::max({a[0],b[0],c[0]});
        const float miny=std::min({a[1],b[1],c[1]}),maxy=std::max({a[1],b[1],c[1]});
        if(maxx<0||maxy<0||minx>=size||miny>=size||!std::isfinite(minx+maxx+miny+maxy))return false;
        const int x0=int(clamp(minx,0,size-1)),x1=int(clamp(maxx,0,size-1));
        const int y0=int(clamp(miny,0,size-1)),y1=int(clamp(maxy,0,size-1));
        const float inv=1/det;
        for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x) {
            const float u=((b[1]-c[1])*(x+.5f-c[0])+(c[0]-b[0])*(y+.5f-c[1]))*inv;
            const float v=((c[1]-a[1])*(x+.5f-c[0])+(a[0]-c[0])*(y+.5f-c[1]))*inv;
            const float w=1-u-v;
            if(u<0||v<0||w<0)continue;
            auto& d=depth[size_t(y)*size+x];
            const float candidate=u*a[2]+v*b[2]+w*c[2];
            if(candidate<=d)continue;
            if(cutout&&alpha_bilinear(*cutout,u*uv[0]+v*uv[2]+w*uv[4],
                u*uv[1]+v*uv[3]+w*uv[5])<.5f)continue;
            d=candidate;
        }
        return true;
    }
    float visibility(Vec3 world) const
    {
        return visibility_projected(project(world));
    }
    float visibility_projected(Vec3 p) const
    {
        if(!ready)return 1.f;
        if(!std::isfinite(p[0]+p[1]+p[2])||p[0]<1||p[1]<1||p[0]>=size-1||p[1]>=size-1)return 1.f;
        const int x=int(p[0]),y=int(p[1]);unsigned hits=0;
        // Approximately one texel of bias avoids self-shadowing on slopes.
        constexpr float bias=.50f;
        for(int j=-1;j<=0;++j)for(int i=-1;i<=0;++i)
            hits+=depth[size_t(y+j)*size+x+i]>p[2]+bias;
        return 1.f-.38f*hits/4.f;
    }
};

struct Attribute {
    RGBA color;
    float u2=0,v2=0;
    Vec3 world{};
};
struct Triangle {
    Attribute vertices[3];
    Texture textures[2];
    Combine combine=Combine::None;
    const ShadowMap* shadow=nullptr;
    float shadow_weight=1.f;
    bool affine=false,soft_cutout=false;
    bool fog=false;
    float fog_start=20,fog_end=160,fog_max=.5f;
    RGBA fog_color{.1f,.2f,.3f,1};
};

// Optional post-AA on high-contrast color/depth edges (three rows of scratch).
// The caller passes only the framebuffer, no RGB888 intermediate.
inline void edge_aa(uint16_t* pixels,const float* depth,int w,int h)
{
    if(!pixels||!depth||w<3||h<3)return;
    std::vector<uint16_t> prev(w),row(w),next(w);
    std::copy_n(pixels,w,prev.begin());std::copy_n(pixels+w,w,row.begin());
    auto luma=[](uint16_t p){return (p>>11)*2+((p>>5)&63)*3+(p&31);};
    for(int y=1;y<h-1;++y) {
        std::copy_n(pixels+size_t(y+1)*w,w,next.begin());
        for(int x=1;x<w-1;++x) {
            const size_t i=size_t(y)*w+x;const float z=depth[i];
            if(!(z<std::numeric_limits<float>::max()))continue;
            // Reject planar interiors before doing any color analysis.
            const float threshold=std::max(.08f,z*.05f);
            const bool edge_x=!(std::abs(depth[i-1]-depth[i+1])<threshold);
            const bool edge_y=!(std::abs(depth[i-w]-depth[i+w])<threshold);
            if(!edge_x&&!edge_y)continue;
            const int dx=std::abs(luma(row[x-1])-luma(row[x+1]));
            const int dy=std::abs(luma(prev[x])-luma(next[x]));
            if(std::max(dx,dy)<42)continue;
            if(!(dx>dy?edge_x:edge_y))continue;
            const auto c=row[x],a=dx>dy?row[x-1]:prev[x],b=dx>dy?row[x+1]:next[x];
            // Same 70/15/15 kernel in native RGB565, no float conversion.
            auto channel=[&](int shift,int mask){
                return (14*((c>>shift)&mask)+3*((a>>shift)&mask)+3*((b>>shift)&mask)+10)/20;
            };
            pixels[i]=uint16_t((channel(11,31)<<11)|(channel(5,63)<<5)|channel(0,31));
        }
        prev.swap(row);row.swap(next);
    }
}
}
