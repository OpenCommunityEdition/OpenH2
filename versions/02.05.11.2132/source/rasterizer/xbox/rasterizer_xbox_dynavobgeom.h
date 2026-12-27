#ifndef __RASTERIZER_XBOX_DYNAVOBGEOM_H__
#define __RASTERIZER_XBOX_DYNAVOBGEOM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct bitmap_data;
struct rasterizer_dynamic_screen_geometry_parameters;
struct render_animation;
struct shader;
union real_point3d;

/* ---------- prototypes */

void rasterizer_dynamic_unlit_geometry_draw(shader const *shader, bitmap_data const *primary_map, render_animation const *animation, long dynamic_triangle_buffer_index, long dynamic_vertex_buffer_index, long triangle_count, real_point3d const *centroid, unsigned long geometry_flags);
void rasterizer_dynamic_unlit_geometry_draw_stopgate(shader const *shader, long primary_map_tag_index, long primary_map_bitmap_index, render_animation const *animation, long dynamic_vertex_buffer_index, long vertex_count, real_point3d const *centroid, unsigned long geometry_flags, short sprite_orientation);
#ifndef _XBOX
void rasterizer_dynamic_unlit_geometry_draw_in_the_worst_possible_way(bitmap_data const *primary_map, long dynamic_vertex_buffer_index, long vertex_count, real_point3d const *centroid, unsigned long geometry_flags);
#endif
void rasterizer_dynamic_screen_geometry_add_multitexture_params_to_base(rasterizer_dynamic_screen_geometry_parameters *base, rasterizer_dynamic_screen_geometry_parameters const *multitex_params);
void rasterizer_dynamic_unlit_geometry_draw_in_the_worst_possible_way(bitmap_data const *primary_map, long dynamic_vertex_buffer_index, long vertex_count, real_point3d const *centroid, unsigned long geometry_flags);
bool screen_quad_build_vertices(void *data, unsigned long size, void *context);

#endif // __RASTERIZER_XBOX_DYNAVOBGEOM_H__
