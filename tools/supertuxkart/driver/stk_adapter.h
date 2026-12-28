#pragma once

#include <cstddef>
#include <cstdint>

// STK-only isolated render surfaces. The Neverball adapter stays unchanged.
bool stk_fenix_begin_target(int w,int h);
void stk_fenix_load_target(const uint32_t* argb,size_t count);
void stk_fenix_end_target(uint32_t* argb,size_t count,uint8_t clear_alpha);

// Profiles: 0 = original FAST, 1 = QUALITY, 2 = QUALITY + edge AA.
struct STKQualityStats {
    unsigned triangles=0,filtered=0,lit=0,casters=0,receivers=0,multitextured=0,fogged=0,aa=0;
};
enum class STKCombine : unsigned { None, Modulate, Add, Alpha, Modulate2, Modulate4 };
struct STKQualityDraw {
    bool enabled=false,lit=false,cast_shadow=false,receive_shadow=false,soft_cutout=false;
    bool fog=false,repeat2u=true,repeat2v=true;
    unsigned texture2=0;
    STKCombine combine=STKCombine::None;
    float world[16]{},texture_matrix[16]{},camera[3]{},sun[3]{0,1,0};
    const float* uv2=nullptr;
    unsigned stride=0;
    float shadow_weight=1.f;
    float fog_start=20,fog_end=160,fog_color[3]{.1f,.2f,.3f};
};
extern "C" void stk_fenix_set_quality(int mode);
int stk_fenix_quality_mode();
void stk_fenix_quality_begin();
void stk_fenix_quality_draw(const STKQualityDraw&);
void stk_fenix_quality_before_gui();
void stk_fenix_quality_end();
STKQualityStats stk_fenix_quality_stats();
