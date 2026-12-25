#ifndef __RASTERIZER_DEBUG_H__
#define __RASTERIZER_DEBUG_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/integer_math.h"

/* ---------- constants */

/* What the cache of debug primitives is sorted by. */
enum
{
	_rasterizer_debug_line = 0,
	_rasterizer_debug_triangle,
	_rasterizer_debug_string
};

/* ---------- forward declarations */

struct geometry_compression_info;
struct geometry_section;
struct structure_cluster_data;

/* ---------- prototypes */

void rasterizer_debug_begin(bool depth_buffer);
void rasterizer_debug_end(void);
void rasterizer_debug_begin_screenspace(void);
void rasterizer_debug_line_screenspace(point2d const *point0, point2d const *point1, real_argb_color const *color0, real_argb_color const *color1);
void rasterizer_debug_end_screenspace(void);
void rasterizer_debug_linestrip_screenspace(point2d const *points, short point_count, real_argb_color const *color);
bool rasterizer_debug_get_cluster_vertex_position(structure_cluster_data const *cluster_data, long vertex_index, real_point3d *position);
void rasterizer_get_geometry_section_vertex(geometry_section const *section, geometry_compression_info const *info, long vertex_buffer_position_index, real_point3d *point, long *node_index);
void rasterizer_debug_quad_screenspace(point2d const *points, real_argb_color const *colors, long color_count);
void rasterizer_debug_string_get(char *buffer, long buffer_size);
void rasterizer_debug_cached_type_begin(long type);
void rasterizer_debug_cached_type_end(long type);
void rasterizer_debug_line(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color0, real_argb_color const *color1);
void rasterizer_debug_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color0, real_argb_color const *color1, real_argb_color const *color2);
void rasterizer_debug_string_append(char const *string);
void rasterizer_debug_display_bitmap(char const *name);
void rasterizer_test_screen_set(long screen, real parameter0, real parameter1);
void rasterizer_test_screen_supablur_set(real parameter0, real parameter1, real parameter2, real parameter3, real parameter4);
void rasterizer_test_screen_off(void);
void rasterizer_f2(real f0, real f1);
void rasterizer_f3(real f0, real f1, real f2);
void rasterizer_f4(real f0, real f1, real f2, real f3);
void rasterizer_f5(real f0, real f1, real f2, real f3, real f4);
void rasterizer_f6(real f0, real f1, real f2, real f3, real f4, real f5);
void rasterizer_solid_model_color(real red, real green, real blue, real alpha);
void rasterizer_solid_structure_color(real red, real green, real blue, real alpha);
void rasterizer_solid_structure_instanced_geometry_color(real red, real green, real blue, real alpha);
void rasterizer_solid_sky_color(real red, real green, real blue, real alpha);
void rasterizer_solid_decorator_color(real red, real green, real blue, real alpha);
void rasterizer_solid_decorator_model_color(real red, real green, real blue, real alpha);
void rasterizer_solid_decorator_decal_color(real red, real green, real blue, real alpha);
void rasterizer_solid_decorator_sprite_color(real red, real green, real blue, real alpha);
void rasterizer_debug_string_reset(void);

#endif // __RASTERIZER_DEBUG_H__
