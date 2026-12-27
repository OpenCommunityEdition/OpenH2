#ifndef __RASTERIZER_DX9_FULLSCREEN_PASSES_H__
#define __RASTERIZER_DX9_FULLSCREEN_PASSES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* What the get register callbacks are asked for. The color comes after the last texture. */
enum e_fullscreen_quad_register
{
	_fullscreen_quad_position_register = 0,
	_fullscreen_quad_texture0_register
};

/* ---------- forward declarations */

union real_point2d;
union real_rectangle2d;
union real_vector2d;
union real_vector4d;

/* ---------- types */

typedef bool (*fullscreen_quad_callback)(void *data);
typedef bool (*fullscreen_quad_get_register_callback)(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);

/* ---------- prototypes */

void rasterizer_fullscreen_quad_draw(real_rectangle2d const *bounds, fullscreen_quad_callback begin_callback, fullscreen_quad_get_register_callback get_register_callback, fullscreen_quad_callback end_callback, void *callback_data, short texture_stages, bool set_vertex_shader);
void rasterizer_fullscreen_quad_draw2(long rasterizer_target, long framebuffer_blend_function, long color_write_enable, bool z_enable, bool z_write_enable, real z, unsigned long const *color, long stage_count, bool target_bounds);
void rasterizer_fullscreen_quad_draw2_with_zoom(long rasterizer_target, long framebuffer_blend_function, long color_write_enable, bool z_enable, bool z_write_enable, real z, real zoom_amounts[], real zoom_inner_radius, real zoom_outer_radius, bool target_bounds, fullscreen_quad_get_register_callback get_register_callback);
void rasterizer_fullscreen_quad_color_blend_with_render_target(long rasterizer_target, unsigned long color, long framebuffer_blend_function, unsigned long blend_color);
void rasterizer_fullscreen_quad_copy_target_to_backbuffer(long rasterizer_target);
void rasterizer_fullscreen_quad_copy_center_to_sun_glow(real_vector2d const *size);
void rasterizer_fullscreen_quad_copy_rendertarget(long source_rasterizer_target, long destination_rasterizer_target);
void rasterizer_fullscreen_quad_set_position(real_rectangle2d const *bounds, real_point2d const *location, real z, real_vector4d *output);
void rasterizer_fullscreen_quad_set_fullscreen_texture(real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output);

#endif // __RASTERIZER_DX9_FULLSCREEN_PASSES_H__
