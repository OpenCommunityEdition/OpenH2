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

/* ---------- globals */

extern bool render_debug_use_sorted_cache;

#endif // __RASTERIZER_XBOX_DEBUG_H__
