#ifndef __RASTERIZER_SHADERS_H__
#define __RASTERIZER_SHADERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "tag_files/string_ids.h"

/* ---------- prototypes */

/* The value or color that the game supplies for a parameter of a shader. Type is an e_shader_value_extern or an e_shader_color_extern. */
bool rasterizer_shader_get_value_override(long type, string_id function_name, real *value);
bool rasterizer_shader_get_color_override(long type, bool keep_vectors, real_rgb_color *color);

#endif // __RASTERIZER_SHADERS_H__
