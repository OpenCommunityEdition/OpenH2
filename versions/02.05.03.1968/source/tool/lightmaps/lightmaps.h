#ifndef __LIGHTMAPS_H__
#define __LIGHTMAPS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"

#include <vector>

/* ---------- types */

struct bitmap_data;
class c_lightmap_datum;
class c_lightmap_light;
class c_photon_map_group;
class c_sample_octree;
class error_report_state;

struct s_lightmap_control
{
	long photon_count;
	long monte_carlo_theta_sample_count;                       /* NONE: no monte carlo, the photon maps are shown directly */
	long monte_carlo_phi_sample_count;
	real global_diffuse_reflection;
	real radiance_estimate_search_distance;
	byte pixel_sample_count;                                   /* in each direction */
	real luminels_per_world_unit;
	long radiance_estimate_photon_count;
	long minimum_photon_count_per_light;
	long radiance_estimate_minimum_photon_count;
	long unknown_28;
	long unknown_2c;
	long truecolor_bitmap_group_index;
	long bitmap_group_index;
	long structure_lightmap_index;
	c_lightmap_light *current_light;
	c_sample_octree *sample_octree;
	long unknown_44;
	bool store_direct_photons;
	c_photon_map_group *photon_maps;
	bitmap_data *sky_cube_map;
	error_report_state *error_report;
	std::vector<c_lightmap_light *> lights;
	std::vector<c_lightmap_datum *> lightmap_data;
	real power_per_photon;
	bool disable_scenario_lights;
	bool disable_glowing_surfaces;
	bool disable_sky_suns;
	bool disable_scenery;
};

/* ---------- prototypes */

void generate_lightmaps(char **arguments);
void compute_light_value(real_point3d const *point, real_vector3d const *normal, real_vector3d const *shading_normal, real_rgb_color *color);
void indirect_radiance_estimate(real_point3d const *point, real_vector3d const *normal, real_vector3d const *shading_normal, real_rgb_color *radiance);
void compute_dynamic_direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_rgb_color *radiance);
void compute_incident_radiosity_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d *incident_direction, real *incident_intensity);
void assign_photon_counts();

/* ---------- globals */

extern s_lightmap_control global_lightmap_control;
extern real_point3d g_relevant_point;

#endif // __LIGHTMAPS_H__
