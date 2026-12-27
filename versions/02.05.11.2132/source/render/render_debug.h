#ifndef __RENDER_DEBUG_H__
#define __RENDER_DEBUG_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- forward declarations */

union real_argb_color;
union real_point3d;
union real_vector3d;
struct collision_result;

/* ---------- prototypes */

void render_debug_initialize(void);
void render_debug_begin(void);
void render_debug_end(void);
void render_debug_group_begin(real_point3d const *centroid);
void render_debug_group_end(void);
real_argb_color const *render_debug_random_color(real_argb_color *color);
real_argb_color const *render_debug_unique_color(long index, real_argb_color *color);
void render_debug_vertex(real_point3d const *position, real size, real_argb_color const *color);
void render_debug_vector(real_point3d const *position, real_vector3d const *forward, real length, real_argb_color const *color);
void render_debug_line(real_point3d const *position0, real_point3d const *position1, real_argb_color const *color);
void render_debug_line_shaded(real_point3d const *position0, real_point3d const *position1, real_argb_color const *color0, real_argb_color const *color1);
void render_debug_triangle(real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, real_argb_color const *color);
void render_debug_triangle_outline(real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, real_argb_color const *color);
void render_debug_quadrilateral(real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, real_point3d const *position3, real_argb_color const *color);
void render_debug_quadrilateral_outline(real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, real_point3d const *position3, real_argb_color const *color);
void render_debug_polygon(real_point3d const *positions, long count, real_argb_color const *color);
void render_debug_polygon_outline(real_point3d const *positions, long count, real_argb_color const *color);
void render_debug_comment(char const *text, real_point3d const *position, real_argb_color const *color);
void render_debug_spray(void (*collision_proc)(collision_result *, void *), long collision_flags, long x_count, long y_count, void *context);

#endif // __RENDER_DEBUG_H__
