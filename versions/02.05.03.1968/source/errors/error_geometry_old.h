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
void error_geometry_named_point_list(char const *name, long point_count, real_point3d const *points, real_argb_color const *colors);
void error_geometry_line_list(long line_count, real_point3d const *points, real_argb_color const *colors);

#endif // __ERROR_GEOMETRY_OLD_H__
