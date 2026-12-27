#ifndef __RASTERIZER_FOG_H__
#define __RASTERIZER_FOG_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"

/* ---------- constants */

/* What rasterizer_fog_amazing_incredible_shit draws; the data it needs depends on it. */
enum e_rasterizer_fog_mode
{
	_rasterizer_fog_mode_light_volumes = 0,
	_rasterizer_fog_mode_atmospheric,             /* s_render_fog */
	_rasterizer_fog_mode_patchy,                  /* s_rasterizer_fog_patchy_data */
	_rasterizer_fog_mode_plates                   /* s_rasterizer_fog_plate_data */
};

/* The pixel shaders of the fog in 2007. Only the name of the last is known, which an assertion has; the others are ours, after where they are used. */
enum
{
	_rasterizer_dx9_fog_shader_atmospheric = 0,
	_rasterizer_dx9_fog_shader_patchy_apply,
	_rasterizer_dx9_fog_shader_patchy_apply_separate_target,
	_rasterizer_dx9_fog_shader_patchy_apply_separate_layers,
	_rasterizer_dx9_fog_shader_patchy_apply_separate_layers_separate_target,
	_rasterizer_dx9_fog_shader_patchy_apply_from_stencil,
	_rasterizer_dx9_fog_shader_patchy_composite,
	_rasterizer_dx9_fog_shader_patchy_composite_separate_layers,
	_rasterizer_dx9_fog_shader_sky_only,
	_NUM_rasterizer_dx9_fog_shaders
};

/* ---------- forward declarations */

union real_vector2d;

/* ---------- types */

struct s_rasterizer_fog_patchy_data
{
	real minimum_density;
	real maximum_density;
	real_rgb_color color;
	bool separate_target;
};

struct s_rasterizer_fog_plate_data
{
	bool enabled;
	real_rgb_color opacity_colors[3];
	real_rgb_color tint_color;
};

/* ---------- prototypes */

bool rasterizer_fog_initialize(void);
bool rasterizer_fog_dispose(void);
bool rasterizer_fog_amazing_incredible_shit(void const *data, real zmin, real zmax, long mode, bool centered_adjustment, bool zmin_adjustment_allowed, bool zmax_adjustment_allowed, real *distance);
void rasterizer_planar_fog_setup(bool enabled);
void rasterizer_fog_draw_fullscreen_atmospheric_fog(void);
void rasterizer_fog_draw_fullscreen_patchy_fog(bool composite, bool from_stencil);
bool rasterizer_ui_progress_draw(void);
#ifndef _XBOX
bool rasterizer_fog_set_pixel_shader(long shader);
#endif
void rasterizer_fullscreen_quad_copy_center_to_sun_glow(real_vector2d const *size);

#endif // __RASTERIZER_FOG_H__
