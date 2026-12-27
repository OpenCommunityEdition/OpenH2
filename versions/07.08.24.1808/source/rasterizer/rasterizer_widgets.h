#ifndef __RASTERIZER_WIDGETS_H__
#define __RASTERIZER_WIDGETS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"

/* ---------- constants */

enum e_rasterizer_widget_type
{
	_rasterizer_widget_type_sprite = 0,
	_rasterizer_widget_type_world_space,
	_rasterizer_widget_type_occlusion_test,
	k_rasterizer_widget_type_count
};

enum e_rasterizer_widget_blend_mode
{
	_rasterizer_widget_blend_mode_opaque = 0,
	_rasterizer_widget_blend_mode_alpha_test,
	_rasterizer_widget_blend_mode_alpha_test_vertex_alpha,
	_rasterizer_widget_blend_mode_alpha_test_two_textures,
	_rasterizer_widget_blend_mode_alpha_blend,
	_rasterizer_widget_blend_mode_alpha_blend_two_textures,
	_rasterizer_widget_blend_mode_additive,
	_rasterizer_widget_blend_mode_additive_glow,
	_rasterizer_widget_blend_mode_additive_two_textures,
	k_rasterizer_widget_blend_mode_count
};

enum e_rasterizer_widget_flags
{
	_rasterizer_widget_two_sided_bit = 0,
	_rasterizer_widget_zbuffer_bit,
	_rasterizer_widget_zbuffer_write_bit,
	_rasterizer_widget_no_color_write_bit,
	_rasterizer_widget_color_scale_by_two_bit,
	_rasterizer_widget_color_scale_by_four_bit,
	_rasterizer_widget_alpha_scale_by_two_bit,
	_rasterizer_widget_alpha_scale_by_four_bit,
	k_rasterizer_widget_flags_count
};

enum e_rasterizer_widget_texture_flags
{
	_rasterizer_widget_texture_clamp_bit = 0,
	_rasterizer_widget_texture_point_sample_bit,
	k_rasterizer_widget_texture_flags_count
};

enum e_rasterizer_widget_sample_alpha
{
	_rasterizer_widget_sample_alpha_none = 0,
	_rasterizer_widget_sample_alpha_to_coverage,
	_rasterizer_widget_sample_alpha_to_coverage_and_one,
	k_rasterizer_widget_sample_alpha_count
};

/* ---------- forward declarations */

struct bitmap_data;

/* ---------- prototypes */

void rasterizer_widget_begin(long type, long blend_mode, word flags);
bool rasterizer_widget_set_texture(short stage, long bitmap_group_index, short bitmap_index, long texture_flags);
bool rasterizer_widget_set_texture_direct(short stage, bitmap_data *bitmap, long texture_flags);
void rasterizer_widget_set_texture_border_color(short stage, pixel32 color);
void rasterizer_widget_set_color(real_argb_color const *color);
void rasterizer_widget_set_tint_factor(real tint_factor);
void rasterizer_widget_set_zbuffer_enable(bool zbuffer_enable);
void rasterizer_widget_set_sample_alpha(long sample_alpha_type);
void rasterizer_widget_set_stipple(real stipple_value);
#ifdef TAG_BUILD
void rasterizer_widget_set_alpha_test(long alpha_test_type, real alpha_reference);
#endif
void rasterizer_widget_draw_triangle(real_point3d const *points, real_vector2d const *texcoords, real_vector2d const *secondary_texcoords, pixel32 const *colors);
void rasterizer_widget_draw_quad(real_point3d const *points, real_vector2d const *texcoords, real_vector2d const *secondary_texcoords, pixel32 const *colors);
void rasterizer_widget_end(void);
long rasterizer_widget_submit_occlusion_test(real_point3d const *point, real radius, long index);
long rasterizer_widget_get_occlusion_test_result(long index);
void rasterizer_widget_submit(long object_index, long widget_index, real_point3d const *centroid, void (*render_proc)(long, long), char const *name);

#endif // __RASTERIZER_WIDGETS_H__
