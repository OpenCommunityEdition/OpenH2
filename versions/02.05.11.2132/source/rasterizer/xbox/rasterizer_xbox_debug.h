#ifndef __RASTERIZER_XBOX_DEBUG_H__
#define __RASTERIZER_XBOX_DEBUG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union point2d;
union real_point3d;
union real_rgb_color;

/* ---------- prototypes */

bool rasterizer_debug_initialize(void);
void rasterizer_debug_dispose(void);
void rasterizer_debug_drawing_begin(bool opaque, long z_bias);
void rasterizer_debug_drawing_end(void);
void rasterizer_debug_immediate_begin(void);
void rasterizer_debug_immediate_line(real_point3d const *p0, real_point3d const *p1, real_rgb_color const *color0, real_rgb_color const *color1);
void rasterizer_debug_immediate_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_rgb_color const *color0, real_rgb_color const *color1, real_rgb_color const *color2);
void rasterizer_debug_immediate_end(void);
void rasterizer_debug_immediate_dispose(void);
void rasterizer_debug_immediate_begin_screenspace(void);
void rasterizer_debug_immediate_line_screenspace(point2d const *p0, point2d const *p1, real_rgb_color const *color0, real_rgb_color const *color1);
void rasterizer_debug_immediate_linestrip_screenspace(point2d const *points, short point_count, real_rgb_color const *color);
void rasterizer_debug_immediate_quad_screenspace(point2d const *points, real_rgb_color const *colors, long color_count);
void rasterizer_debug_immediate_end_screenspace(void);

/* ---------- globals */

extern bool global_inside_debug_block;

#endif // __RASTERIZER_XBOX_DEBUG_H__
