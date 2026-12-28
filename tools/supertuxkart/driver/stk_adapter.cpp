// Use the original FENIX submission code; add a separate target for STK's minimap.
#include "stk_quality_adapter.inc"
#include "stk_adapter.h"

namespace {
struct SavedSurface {
    int w=0,h=0;
    unsigned submissions=0;
    uint16_t clear_color=0;
    std::vector<uint16_t> color;
    std::vector<float> depth;
} screen;
}

bool stk_fenix_begin_target(int w,int h)
{
    if(screen.w||w<1||h<1||w>2048||h>2048)return false;
    std::vector<uint16_t> color(size_t(w)*h);
    std::vector<float> depth(size_t(w)*h,std::numeric_limits<float>::max());
    screen.w=width;screen.h=height;screen.clear_color=clear;screen.submissions=submitted;
    screen.color.swap(pixels);screen.depth.swap(depths);
    pixels.swap(color);depths.swap(depth);width=w;height=h;submitted=0;
    return true;
}

void stk_fenix_load_target(const uint32_t* argb,size_t count)
{
    if(!screen.w||!argb||count!=pixels.size())return;
    for(size_t i=0;i<count;++i) {
        const auto p=argb[i];
        pixels[i]=uint16_t(((p>>19)&31)<<11|((p>>10)&63)<<5|((p>>3)&31));
    }
}

void stk_fenix_end_target(uint32_t* argb,size_t count,uint8_t clear_alpha)
{
    if(!screen.w)return;
    if(argb&&count==pixels.size())for(size_t i=0;i<count;++i) {
        const auto p=pixels[i];
        // FENIX uses RGB565. Preserve clear alpha when no geometry touched a pixel.
        const bool touched=p!=clear||depths[i]<std::numeric_limits<float>::max();
        const uint32_t alpha=touched?255:clear_alpha;
        argb[i]=(alpha<<24)|(((p>>11)*255/31)<<16)|((((p>>5)&63)*255/63)<<8)|((p&31)*255/31);
    }
    pixels.swap(screen.color);depths.swap(screen.depth);
    width=screen.w;height=screen.h;clear=screen.clear_color;submitted=screen.submissions;
    screen=SavedSurface{};
}

extern "C"
#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void stk_fenix_set_quality(int mode)
{
    qrequested=std::clamp(mode,0,2);
}

int stk_fenix_quality_mode(){return qmode;}
STKQualityStats stk_fenix_quality_stats(){return qstats;}

void stk_fenix_quality_begin()
{
    if(qmode!=qrequested){qprev.ready=false;qnext.ready=false;}
    qmode=qrequested;qstats={};qdraw={};qnext.ready=false;qaa_done=false;
}

void stk_fenix_quality_draw(const STKQualityDraw& draw)
{
    qdraw=draw;
    if(!qmode||screen.w){qdraw.enabled=false;return;}
    if(!qdraw.enabled)return;
    std::copy_n(draw.world,16,qworld.begin());
    std::copy_n(draw.texture_matrix,16,qtex2.begin());
    quv2={2,GL_FLOAT,GLsizei(draw.stride),draw.uv2,0};
    if(draw.cast_shadow&&!qnext.ready)
        qnext.begin({draw.camera[0],draw.camera[1],draw.camera[2]},
                    {draw.sun[0],draw.sun[1],draw.sun[2]});
}

void stk_fenix_quality_before_gui()
{
    qdraw.enabled=false;
    if(qmode==2&&!screen.w&&!qaa_done&&qnext.ready) {
        fenix::quality::edge_aa(pixels.data(),depths.data(),width,height);
        qaa_done=true;++qstats.aa;
    }
}

void stk_fenix_quality_end()
{
    stk_fenix_quality_before_gui();
    if(qmode&&qnext.ready)std::swap(qprev,qnext);
    else qprev.ready=false;
}
