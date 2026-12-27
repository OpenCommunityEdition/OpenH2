#ifndef __PATH_OBSTACLES_H__
#define __PATH_OBSTACLES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- forward declarations */

struct obstacles;
struct obstacles_test_pill_result;
union real_point3d;
union real_vector3d;

/* ---------- prototypes */

void obstacles_new(obstacles *obstacles);
bool obstacles_add_disc(obstacles *obstacles, long object_index, short flags, real_point3d const *center, real radius);
void obstacles_get_discs_in_sphere(obstacles *obstacles, real_point3d const *center, real radius, real_vector3d const *movement_direction, long ignore_source_object_index, long ignore_target_object_index);
short obstacles_test_circle(obstacles const *obstacles, short ignore_disc_index, real_point2d const *center, real radius);
bool obstacles_test_pill(obstacles const *obstacles, short ignore_disc_index, real_point2d const *point, real_vector2d const *direction, real radius, real distance, bool ignore_optional, obstacles_test_pill_result *result);
void obstacles_disc_tangents(obstacles const *obstacles, short disc_index, real_point2d const *point, real radius, real_vector2d *right_direction, real_vector2d *left_direction, real *tangent_distance);
void obstacles_recompute(obstacles *obstacles, real radius);
void render_debug_obstacles(obstacles const *obstacles, real radius);
void obstacles_disc_neighborhood(obstacles const *obstacles, real radius, short seed_disc_index, unsigned char *disc_flags);

#endif // __PATH_OBSTACLES_H__
