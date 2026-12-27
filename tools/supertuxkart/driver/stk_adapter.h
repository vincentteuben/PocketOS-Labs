#pragma once

#include <cstddef>
#include <cstdint>

// STK-only isolated render surfaces. The Neverball adapter stays unchanged.
bool stk_fenix_begin_target(int w,int h);
void stk_fenix_load_target(const uint32_t* argb,size_t count);
void stk_fenix_end_target(uint32_t* argb,size_t count,uint8_t clear_alpha);
