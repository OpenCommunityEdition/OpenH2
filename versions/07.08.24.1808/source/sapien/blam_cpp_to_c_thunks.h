#ifndef __BLAM_CPP_TO_C_THUNKS_H__
#define __BLAM_CPP_TO_C_THUNKS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- prototypes */

/* The size of the game view in pixels. */
SIZE get_render_screen_dimensions();
/* Projects a point into a window of the size `dimensions`. */
bool render_transform_point(real_point2d const *dimensions, real_point3d const *point, real_point2d *result);

/* Nothing calls these but hack_vectors_interpolate: the names of the others are formed like its name. */
bool hack_fast_vector_intersects_sphere(real_point3d const *point, real_vector3d const *vector, real_point3d const *center, real radius);
bool hack_random_boolean();
unsigned short hack_random();
short hack_random_range(short lower_bound, short upper_bound);
void hack_vectors_interpolate(real_vector3d const *a, real_vector3d const *b, real t, real_vector3d *result);
void hack_normals_interpolate(real_vector3d const *a, real_vector3d const *b, real t, real_vector3d *result);

#endif // __BLAM_CPP_TO_C_THUNKS_H__
