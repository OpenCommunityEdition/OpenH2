#ifndef __LIGHTMAPS_UTIL_H__
#define __LIGHTMAPS_UTIL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "tool/lightmaps/nu_grid.h"

/* ---------- types */

struct bitmap_data;
class c_lightmap_geometry;
class c_lightmap_light;
class c_lightmap_material;

/* A line in space: the side on which another line passes it is the sign of a product. */
struct s_plucker_coordinates
{
	real elements[6];
};

/* ---------- prototypes */

real real_random_stratified(long stratum_index, long stratum_count);
real normalize_photon_power(real_rgb_radiance *radiance);
void tint_radiance(real_linear_rgb_color const *tint_color, real_rgb_radiance *radiance);
void compute_basis_from_normal(real_vector3d const *normal, real_matrix3x3 *basis);
void jittered_vector_in_cone(real_vector3d const *vector, real angle, real_vector3d *jittered_vector);
void random_diffuse_vector(real_vector3d const *normal, real_vector3d *vector);
void scale_reflectance(real_linear_rgb_color *reflectance, real scale);

bool lightmap_ray_origin_from_point(real_point3d const *point, s_nu_grid_ray_origin *ray_origin);
bool lightmap_ray_new(real_point3d const *point, real_vector3d const *vector, bool infinite, bool ignore_sky, s_nu_grid_ray *ray);
bool lightmap_sky_ray_new(real_point3d const *point, real_vector3d const *vector, long sky_region_index, s_nu_grid_ray *ray);
bool lightmap_continue_ray(real_point3d const *point, real_vector3d const *vector, real_point3d const *hit_point, real_vector3d const *hit_normal, real_point3d *new_point, real_vector3d *new_vector, bool infinite);
bool lightmap_test_ray(s_nu_grid_ray_origin const *ray_origin, s_nu_grid_ray *ray, s_nu_grid_hit *hit);
bool lightmap_test_ray_with_transmission(s_nu_grid_ray_origin const *ray_origin, s_nu_grid_ray const *ray, s_nu_grid_hit *hit, real_linear_rgb_color *transmission);

bool lightmap_hit_is_unrasterized(s_nu_grid_hit const *hit);
bool lightmap_hit_dislikes_photons(s_nu_grid_hit const *hit);
void lightmap_hit_get_reflectance(s_nu_grid_hit const *hit, real_linear_rgb_color *reflectance, real lod);
bool lightmap_hit_get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance);
real lightmap_hit_get_diffuse_scale(s_nu_grid_hit const *hit);
c_lightmap_material const *lightmap_hit_get_material(s_nu_grid_hit const *hit);
c_lightmap_geometry *lightmap_hit_get_geometry(s_nu_grid_hit const *hit);

void lightmap_add_light(c_lightmap_light *light);
void build_sky_lights(long sky_index, long sky_definition_index);
void build_light_transport_managers();
long merge_radiance_bitmaps(char const *scenario_name, char const *bsp_name, long slave_count);
void monte_carlo_radiance_estimate(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, real_rgb_radiance *radiance, real_vector3d *mean_direction, real_vector3d *incident_direction);
void sky_radiance_along_vector(long sky_index, real_vector3d const *vector, real_rgb_radiance *radiance, bool sharp);
long lightmap_hit_get_sky_index(s_nu_grid_hit const *hit);

void plucker_coordinates_from_points(real_point3d const *v0, real_point3d const *v1, s_plucker_coordinates *plucker_coordinates);

/* true if a marker in the structure takes the cluster out of the lightmaps */
bool lightmap_cluster_is_unlit(long cluster_index);
bool lightmap_cluster_is_unrasterized(long cluster_index);

void lightmap_report_memory_begin();

/* prints nothing in this build */
void lightmap_report_memory_usage(char const *description, long size, long depth);

#endif // __LIGHTMAPS_UTIL_H__
