#ifndef __RASTERIZER_XBOX_DEBUG_H__
#define __RASTERIZER_XBOX_DEBUG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_rectangle2d;

/* ---------- prototypes */

void rasterizer_debug_draw_meter(real_rectangle2d const *bounds, real warning_value, real maximum_value, real value, char const *label);
bool rasterizer_debug_initialize(void);
bool rasterizer_debug_active(void);
void rasterizer_debug_dispose(void);
void rasterizer_decal_depth_bias(real depth_bias);
void rasterizer_decal_depth_bias_slope_scale(real slope_scale);
void rasterizer_hud_ten_foot(short hud_size);
void rasterizer_blur(short bloom_quality);

/* ---------- globals */

extern bool render_debug_use_sorted_cache;

#endif // __RASTERIZER_XBOX_DEBUG_H__
