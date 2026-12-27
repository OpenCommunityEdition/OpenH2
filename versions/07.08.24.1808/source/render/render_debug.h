#ifndef __RENDER_DEBUG_H__
#define __RENDER_DEBUG_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- forward declarations */

union real_argb_color;
union real_point3d;
union real_rectangle3d;
union real_vector3d;
struct real_matrix4x3;
struct collision_result;
struct real_matrix3x3;
struct real_plane3d;
union real_point2d;
struct real_quaternion;
union real_rectangle2d;
union real_vector2d;

/* ---------- prototypes */

void render_debug_initialize(void);
void render_debug_begin(bool render_game_tick_cache);
void render_debug_end(bool render_game_tick_cache);
bool render_debug_active(void);
void render_debug_group_begin(real_point3d const *centroid);
void render_debug_group_end(void);
void render_debug_notify_game_tick_begin(void);
void render_debug_notify_game_tick_end(void);
real_argb_color const *render_debug_random_color(real_argb_color *color);
void render_debug_point2d(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *point, real size, real_argb_color const *color, real offset);
void render_debug_line2d(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *p0, real_point2d const *p1, real_argb_color const *color, real offset);
void render_debug_vector2d(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *point, real_vector2d const *vector, real size, real_argb_color const *color, real offset);
void render_debug_line_shaded(bool immediate, real_point3d const *point0, real_point3d const *point1, real_argb_color const *color0, real_argb_color const *color1);
void render_debug_line_unclipped(bool immediate, real_point3d const *point0, real_point3d const *point1, real_argb_color const *color);
void render_debug_line_non_occluded(bool immediate, real_point3d const *point0, real_point3d const *point1, real_argb_color const *color);
void render_debug_tick(bool immediate, real_point3d const *point, real_vector3d const *tick_vector, real tick_size, real_argb_color const *color);
void render_debug_line_offset(bool immediate, real_point3d const *p0, real_point3d const *p1, real_argb_color const *color, real offset);
void render_debug_vectors(bool immediate, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real size);
void render_debug_quaternion(bool immediate, real_point3d const *position, real_quaternion const *rotation, real size);
void render_debug_matrix3x3(bool immediate, real_matrix3x3 const *matrix, real_point3d const *position, real size);
void render_debug_triangle_outline(bool immediate, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_argb_color const *color);
void render_debug_quadrilateral(bool immediate, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_point3d const *point3, real_argb_color const *color);
void render_debug_box2d_outline(bool immediate, real_rectangle2d const *bounds, real_argb_color const *color);
void render_debug_box(bool immediate, real_rectangle3d const *bounds, real_argb_color const *color);
void render_debug_box_outline_unclipped(bool immediate, real_rectangle3d const *bounds, real_argb_color const *color);
void render_debug_k_graph(real_point3d const *points, short point_count, real_argb_color const *color);
void render_debug_point(bool immediate, real_point3d const *point, real size, real_argb_color const *color);
void render_debug_triangle(bool immediate, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_argb_color const *color);
void render_debug_box_outline(bool immediate, real_rectangle3d const *bounds, real_argb_color const *color);
void render_debug_string_at_point(real_point3d const *point, char const *string, real_argb_color const *color);
void render_debug_string_at_point(real_point3d const *point, wchar_t const *string, real_argb_color const *color);
void render_debug_line(bool immediate, real_point3d const *point0, real_point3d const *point1, real_argb_color const *color);
void render_debug_circle(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *center, real radius, real_argb_color const *color, real offset);
void render_debug_circle(bool immediate, real_point3d const *center, real_vector3d const *normal, real radius, real_argb_color const *color);
void render_debug_string(char const *string);
void render_debug_vector(bool immediate, real_point3d const *point, real_vector3d const *vector, real size, real_argb_color const *color);
void render_debug_box_outline_oriented(bool immediate, real_rectangle3d const *bounds, real_matrix4x3 const *matrix, real_argb_color const *color);
void render_debug_polygon_edges(real_point3d const *points, short point_count, real_argb_color const *color);
real_argb_color const *render_debug_unique_color(long index, real_argb_color *color);
void render_debug_sphere(bool immediate, real_point3d const *center, real radius, real_argb_color const *color);
void render_debug_matrix(bool immediate, real_matrix4x3 const *matrix, real size);
void render_debug_pill(bool immediate, real_point3d const *base, real_vector3d const *height, real width, real_argb_color const *color);
void render_debug_cone_outline(bool immediate, real_point3d const *origin, real_vector3d const *center, real length_along_edge, real cone_angle, real_argb_color const *color);
void render_debug_box_oriented(bool immediate, real_rectangle3d const *bounds, real_matrix4x3 const *matrix, real_argb_color const *color);
void render_debug_spray(void (*collision_proc)(collision_result *, void *), long collision_flags, long x_count, long y_count, void *context);
void render_debug_polygon(real_point3d const *points, short point_count, real_argb_color const *color);
void render_debug_cylinder(bool immediate, real_point3d const *base, real_vector3d const *height, real width, real_argb_color const *color);

#endif // __RENDER_DEBUG_H__
