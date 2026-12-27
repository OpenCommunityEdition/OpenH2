#ifndef __RASTERIZER_SCREEN_EFFECTS_H__
#define __RASTERIZER_SCREEN_EFFECTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- types */

struct s_rasterizer_screen_effect_vertex
{
	real_point2d position;
	real_point2d texcoord;
};

/* ---------- prototypes */

/* returns the target that has the image */
long rasterizer_screen_effect_draw(long shader_index, real const input_values[], long width, long height, s_rasterizer_screen_effect_vertex const *mesh_vertices);
real rasterizer_screen_effect_get_input_value(long index);

#endif // __RASTERIZER_SCREEN_EFFECTS_H__
