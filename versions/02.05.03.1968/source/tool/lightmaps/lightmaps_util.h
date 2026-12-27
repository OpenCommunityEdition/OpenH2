#ifndef __LIGHTMAPS_UTIL_H__
#define __LIGHTMAPS_UTIL_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/collisions.h"

/* ---------- prototypes */

real real_random_stratified(long stratum_index, long stratum_count);
void unit_square_to_real_euler_angles2d(real u, real v, real_euler_angles2d *angles);
bool lightmap_test_vector(real_point3d const *point, real_vector3d const *vector, bool infinite, real_point3d *out_point, real_vector3d *out_normal, bool *out_hit_sky, short *out_cluster_index);
bool lightmap_test_vector_ignore_sky(real_point3d const *point, real_vector3d const *vector, bool infinite, bool allow_backfacing, real_point3d *out_point, real_vector3d *out_normal, collision_result *out_collision);
bool lightmap_line_of_sight(bool sky_is_visible, real_point3d const *point, real_vector3d const *vector, real_rgb_color *tint_color, real *distance);
long robust_cluster_index_at_point(real_point3d const *point);
void compute_basis_from_normal(real_vector3d const *normal, real_matrix3x3 *basis);
void jittered_vector_by_degrees(real_vector3d const *vector, real degrees, real_vector3d *jittered_vector);
real luminance_to_brightness(real luminance);
void radiance_to_color(real_rgb_color const *radiance, real_rgb_color *color);
void color_to_radiance(real_rgb_color const *color, real_rgb_color *radiance);
real normalize_photon_power(real_rgb_color *power);
void tint_radiance(real_rgb_color const *tint_color, real_rgb_color *radiance);
void vector_from_euler_angles_and_normal(real_vector3d const *normal, real_euler_angles2d const *angles, real_vector3d *vector);
void random_diffuse_vector(real_vector3d const *normal, real_vector3d *vector);

#endif // __LIGHTMAPS_UTIL_H__
