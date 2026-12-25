#ifndef __RASTERIZER_LIGHT_VOLUMES_H__
#define __RASTERIZER_LIGHT_VOLUMES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"

/* ---------- types */

/* What rasterizer_light_volume_draw draws. */
struct s_light_volume_render_func_data
{
	long object_index;
	long definition_index;
	real_point3d position;
	real_vector3d direction;
	real_vector3d up;
	real scale;
	real brightness;
	real_rgb_color color;
};

struct s_light_volume_sprite
{
	real_point3d position;
	real_vector2d scale;
	pixel32 color;
};

/* ---------- prototypes */

void rasterizer_light_volume_draw(byte *render_data);
void rasterizer_light_volume_start(void);
void rasterizer_light_volume_stop(void);
bool rasterizer_light_volume_draw_sprites(s_light_volume_sprite const *sprites, long sprite_count, long bitmap_index, long sequence_index, real cos_theta, real sin_theta, bool perspective_midpoints, bool perspective_correct, bool fuzzy);

#endif // __RASTERIZER_LIGHT_VOLUMES_H__
