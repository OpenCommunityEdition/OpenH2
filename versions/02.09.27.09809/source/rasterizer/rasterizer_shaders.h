#ifndef __RASTERIZER_SHADERS_H__
#define __RASTERIZER_SHADERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"

/* ---------- prototypes */

real rasterizer_get_shader_value_extern(long extern_index);
void rasterizer_get_shader_color_extern(long extern_index, real_rgb_color *color);
long rasterizer_get_shader_switch_extern(long extern_index, unsigned long available_layer_flags);

#endif // __RASTERIZER_SHADERS_H__
