#ifndef __RASTERIZER_H__
#define __RASTERIZER_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	k_maximum_dynamic_screen_geometry_maps = 3
};

/* ---------- forward declarations */

struct bitmap_data;
struct rasterizer_meter_parameters;

/* ---------- types */

struct dynamic_screen_vertex
{
	real_point2d position;
	real_point2d texcoord;
	pixel32 color;
};

struct rasterizer_meter_parameters
{
	pixel32 gradient_min_color;
	pixel32 gradient_max_color;
	pixel32 background_color;
	pixel32 flash_color;
	bool flash_color_is_negative;
	bool tint_mode_2;
	pixel32 tint_color;
	real gradient;
};

struct rasterizer_dynamic_screen_geometry_parameters
{
	rasterizer_meter_parameters const *meter_parameters;
	real_vector2d const *offset;
	bool map_anchor_screen[k_maximum_dynamic_screen_geometry_maps];
	bitmap_data const *map[k_maximum_dynamic_screen_geometry_maps];
	bool map_wrapped[k_maximum_dynamic_screen_geometry_maps];
	real_point2d *map_offset[k_maximum_dynamic_screen_geometry_maps];
	real_vector2d map_scale[k_maximum_dynamic_screen_geometry_maps];
	real_vector2d map_texture_scale[k_maximum_dynamic_screen_geometry_maps];
	real_rgb_color const *map_tint[k_maximum_dynamic_screen_geometry_maps][2];
	real_argb_color plasma_fade;
	bool doing_plasma_effect;
	real const *map_fade[k_maximum_dynamic_screen_geometry_maps];
	short map0_to_1_blend_function;
	short map1_to_2_blend_function;
	short framebuffer_blend_function;
	bool point_sampled;
	bool use_shader;
};

/* ---------- prototypes */

bool rasterizer_lightmaps_available(void);

/* ---------- inline code */

inline void rasterizer_progress_bar_display(real progress)
{
}

#endif // __RASTERIZER_H__
