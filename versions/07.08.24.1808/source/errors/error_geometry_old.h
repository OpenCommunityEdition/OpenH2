#ifndef __ERROR_GEOMETRY_OLD_H__
#define __ERROR_GEOMETRY_OLD_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_argb_color;
struct real_matrix4x3;
union real_point3d;

/* ---------- prototypes */

void error_geometry_initialize(void);
void error_geometry_dispose(void);
void error_geometry_set_name(char const *name);
void error_geometry_set_transform(real_matrix4x3 const *matrix);
void error_geometry_set_scale(real scale);
void error_geometry_point(real_point3d const *point, real_argb_color const *color);
void error_geometry_point_list(long point_count, real_point3d const *points, real_argb_color const *colors);
void error_geometry_named_point_list(char const *name, long point_count, real_point3d const *points, real_argb_color const *colors);
void error_geometry_line(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color);
void error_geometry_line_list(long line_count, real_point3d const *points, real_argb_color const *colors);
void error_geometry_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color);
void error_geometry_polygon(long point_count, real_point3d const *points, real_argb_color const *color);
void error_geometry_named_polygon(char const *name, long point_count, real_point3d const *points, real_argb_color const *color);
void error_geometry_polygon_list(long polygon_count, long const *point_counts, real_point3d const *points, real_argb_color const *colors);
void error_geometry_comment(char const *format, ...);

#endif // __ERROR_GEOMETRY_OLD_H__
