#ifndef __RASTERIZER_DEBUG_H__
#define __RASTERIZER_DEBUG_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"

/* ---------- forward declarations */

struct structure_cluster;
struct structure_cluster_data;

/* ---------- prototypes */

void rasterizer_debug_display_bitmap(char const *name);
long rasterizer_debug_new_primitive(long *count);
bool rasterizer_debug_initialize(void);
void rasterizer_debug_begin(void);
void rasterizer_debug_end(void);
void rasterizer_debug_dispose(void);
void rasterizer_debug_line(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color);
void rasterizer_debug_line_shaded(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color0, real_argb_color const *color1);
void rasterizer_debug_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color);
void rasterizer_debug_triangle_shaded(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color0, real_argb_color const *color1, real_argb_color const *color2);
void rasterizer_debug_immediate_point(real_point3d const *point, real size, real_rgb_color const *color);
void rasterizer_debug_immediate_vector(real_point3d const *point, real_vector3d const *vector, real scale, real_rgb_color const *color);
bool rasterizer_debug_copy_vertices(void *data, unsigned long size, void *context);
void rasterizer_debug_draw(void);
bool rasterizer_debug_get_cluster_vertex_position(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long vertex_index, real_point3d *position);
bool rasterizer_debug_get_cluster_vertex_normal(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long vertex_index, real_vector3d *normal);
bool rasterizer_debug_get_cluster_texture_coordinate(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long vertex_index, real_point2d *texcoord);
bool rasterizer_debug_get_cluster_lightmap_texture_coordinate(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long vertex_index, real_point2d *texcoord);
bool rasterizer_debug_get_cluster_incident_radiosity(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long vertex_index, long *incident_radiosity);
bool rasterizer_debug_get_cluster_fake_direct_illumination(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long vertex_index, unsigned long *fake_direct_color);

#endif // __RASTERIZER_DEBUG_H__
