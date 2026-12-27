#ifndef __OLD_RENDER_DEBUG_H__
#define __OLD_RENDER_DEBUG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_argb_color;
struct real_matrix4x3;
struct real_plane3d;
union real_point2d;
union real_point3d;
struct real_quaternion;
union real_rectangle2d;
union real_rectangle3d;
union real_vector2d;
union real_vector3d;
struct structure_cluster;
struct structure_cluster_data;

/* ---------- prototypes */

void OLD_render_debug_point2d(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *point, real size, real_argb_color const *color, real offset);
void OLD_render_debug_line2d(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *p0, real_point2d const *p1, real_argb_color const *color, real offset);
void OLD_render_debug_vector2d(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *point, real_vector2d const *vector, real size, real_argb_color const *color, real offset);
void OLD_render_debug_circle(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *center, real radius, real_argb_color const *color, real offset);
void OLD_render_debug_point(bool immediate, real_point3d const *point, real size, real_argb_color const *color);
void OLD_render_debug_line(bool immediate, real_point3d const *point0, real_point3d const *point1, real_argb_color const *color);
void OLD_render_debug_line_shaded(bool immediate, real_point3d const *point0, real_point3d const *point1, real_argb_color const *color0, real_argb_color const *color1);
void OLD_render_debug_line_unclipped(bool immediate, real_point3d const *point0, real_point3d const *point1, real_argb_color const *color);
void OLD_render_debug_vector(bool immediate, real_point3d const *point, real_vector3d const *vector, real size, real_argb_color const *color);
void OLD_render_debug_tick(bool immediate, real_point3d const *point, real_vector3d const *tick_vector, real tick_size, real_argb_color const *color);
void OLD_render_debug_line_offset(bool immediate, real_point3d const *p0, real_point3d const *p1, real_argb_color const *color, real offset);
void OLD_render_debug_vectors(bool immediate, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real size);
void OLD_render_debug_quaternion(bool immediate, real_point3d const *position, real_quaternion const *rotation, real size);
void OLD_render_debug_matrix(bool immediate, real_matrix4x3 const *matrix, real size);
void OLD_render_debug_triangle(bool immediate, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_argb_color const *color);
void OLD_render_debug_quadrilateral(bool immediate, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_point3d const *point3, real_argb_color const *color);
void OLD_render_debug_sphere(bool immediate, real_point3d const *center, real radius, real_argb_color const *color);
void OLD_render_debug_cylinder(bool immediate, real_point3d const *base, real_vector3d const *height, real width, real_argb_color const *color);
void OLD_render_debug_pill(bool immediate, real_point3d const *base, real_vector3d const *height, real width, real_argb_color const *color);
void OLD_render_debug_box2d_outline(bool immediate, real_rectangle2d const *bounds, real_argb_color const *color);
void OLD_render_debug_box(bool immediate, real_rectangle3d const *bounds, real_argb_color const *color);
void OLD_render_debug_box_oriented(bool immediate, real_rectangle3d const *bounds, real_matrix4x3 const *matrix, real_argb_color const *color);
void OLD_render_debug_box_outline(bool immediate, real_rectangle3d const *bounds, real_argb_color const *color);
void OLD_render_debug_box_outline_oriented(bool immediate, real_rectangle3d const *bounds, real_matrix4x3 const *matrix, real_argb_color const *color);
void OLD_render_debug_box_outline_unclipped(bool immediate, real_rectangle3d const *bounds, real_argb_color const *color);
void OLD_render_debug_polygon(real_point3d const *points, short point_count, real_argb_color const *color);
void OLD_render_debug_polygon_edges(real_point3d const *points, short point_count, real_argb_color const *color);
void OLD_render_debug_k_graph(real_point3d const *points, short point_count, real_argb_color const *color);
void OLD_render_debug_string(char const *string);
void OLD_render_debug_string_at_point(real_point3d const *point, char const *string, real_argb_color const *color);
void render_debug(void);
void render_debug_draw_subcluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long subcluster_index, real_argb_color const *color, bool outline);

/* ---------- globals */

extern bool debug_structure_automatic;
extern long debug_leaf0_index;
extern long debug_leaf1_index;
extern long debug_leaf_connection_index;
extern long debug_cluster_index;
extern bool debug_vector_palette;
extern bool debug_permanent_decals;
extern bool debug_input;
extern bool debug_bsp;
extern bool debug_structure_surface_references;
extern bool debug_subclusters;
extern bool debug_structure;
extern bool debug_player;
extern bool debug_tangent_space;
extern bool debug_camera;

#endif // __OLD_RENDER_DEBUG_H__
