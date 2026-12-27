/*
LIGHTMAPS_UTIL.CPP

Rays, colors and random directions for the lightmapper, and the merging of what its slaves made.
*/

/* ---------- headers */

#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "cseries/track_memory.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_tags.h"
#include "scenario/sky_definitions.h"
#include "tool/lightmaps/light_transport_manager.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmap_light.h"
#include "tool/lightmaps/lightmap_proxy.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"
#include "tool/lightmaps/nu_grid.h"
#include "tool/lightmaps/sine_table.h"
#include "bitmaps/half_to_real.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\lightmaps_util.cpp"

#define MINIMUM_RADIANCE_SCALE 0.0001f
#define LIGHTMAP_RAY_OFFSET 0.005f
#define LIGHTMAP_INFINITE_DISTANCE 2048.0f

enum
{
	k_maximum_transparent_hit_count = 32,
	k_lightmap_cluster_count = k_lightmap_cluster_bit_vector_size * LONG_BITS,
	k_default_diffuse_pixel = 0xC0C0C0,
	k_lights_per_sky_region = 100,
	k_maximum_lights_per_light_transport_manager = 0x3FFF
};

/* ---------- prototypes/CSERIES */

bool debugging_dialogs_enabled(void);

/* ---------- prototypes/BITMAP_GROUP.CPP */

short bitmap_group_add_bitmap_without_pixels(bitmap_group *group, short width, short height, short depth, long type, long format, short mipmap_count);
bool bitmap_group_allocate_pixels(bitmap_group *group);

/* ---------- prototypes */

void unit_square_to_real_euler_angles2d(real u, real v, real_euler_angles2d *angles);
void radiance_to_output_color(real_rgb_radiance const *radiance, real_linear_rgb_color *color);
void diffuse_vector_from_random_values(real u, short angle, real_vector3d const *normal, real_vector3d *vector);
bool lightmap_hit_get_diffuse_map(s_nu_grid_hit const *hit, bitmap_data const **diffuse_map);
void sky_radiance_along_vector(long sky_index, real_vector3d const *vector, real_rgb_radiance *radiance, bool sharp);
long lightmap_hit_get_sky_index(s_nu_grid_hit const *hit);
long merge_radiance_bitmaps(char const *scenario_name, char const *bsp_name, long slave_count);
bool compare_lights_by_luminance(long a, long b, void const *data);
void lightmap_add_sky_cube_map_lights(long sky_index, bool only_from_above);
void build_sky_lights(long sky_index, long sky_definition_index);
void monte_carlo_radiance_estimate(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, real_rgb_radiance *radiance, real_vector3d *mean_direction, real_vector3d *incident_direction);

/* ---------- globals */

/* nothing uses it any more, so the program shows neither its name nor what it holds */
static std::vector<c_lightmap_light *, c_lightmap_allocator<c_lightmap_light * > > g_lightmaps_util_lights;

/* ---------- code */

real real_random_stratified(long stratum_index, long stratum_count)
{
	real random = _real_random(get_random_seed_address(), "lightmap-stratified", THIS_FILE, 76);

	return (random + stratum_index) / stratum_count;
}

void unit_square_to_real_euler_angles2d(real u, real v, real_euler_angles2d *angles)
{
	match_assert(THIS_FILE, 89, u>=0.0f && u<=1.0f);
	match_assert(THIS_FILE, 90, v>=0.0f && v<=1.0f);

	angles->pitch = arccosine(square_root(u));
	angles->yaw = v * (2.0f * _pi) - _pi;
}

void compute_basis_from_normal(real_vector3d const *normal, real_matrix3x3 *basis)
{
	real_vector3d const *up = normal;
	real_vector3d forward;

	if (_realcmp(fabs(dot_product3d(global_forward3d, up)), 1.0f, 0.1f))
	{
		cross_product3d(up, global_right3d, &forward);
	}
	else
	{
		cross_product3d(up, global_forward3d, &forward);
	}

	normalize3d(&forward);
	matrix3x3_from_forward_and_up(basis, &forward, up);
}

/* Scales the radiance to full brightness and returns the scale that was taken out. */
real normalize_photon_power(real_rgb_radiance *radiance)
{
	real_xyz_radiance xyz_photon_power;
	real scale;

	rgb_radiance_to_xyz(radiance, &xyz_photon_power);
	scale = xyz_photon_power.y / brightness_to_luminance(1.0f, 1.0f, 0.0f, 1.0f);

	if (scale < MINIMUM_RADIANCE_SCALE)
	{
		radiance->red = radiance->green = radiance->blue = 0.0f;
	}
	else
	{
		scale_xyz_radiance(&xyz_photon_power, 1.0f / scale);
		xyz_radiance_to_rgb(&xyz_photon_power, radiance);
	}

	return scale;
}

void tint_radiance(real_linear_rgb_color const *tint_color, real_rgb_radiance *radiance)
{
	real_linear_rgb_color tinted_color;

	radiance_to_color(radiance, &tinted_color, global_lightmap_control.input.white_reference, global_lightmap_control.input.black_reference, global_lightmap_control.input.schlick_parameter);
	tinted_color.red *= tint_color->red;
	tinted_color.green *= tint_color->green;
	tinted_color.blue *= tint_color->blue;
	color_to_radiance(&tinted_color, radiance, global_lightmap_control.input.white_reference, global_lightmap_control.input.black_reference, global_lightmap_control.input.schlick_parameter);
}

void scale_reflectance(real_linear_rgb_color *reflectance, real scale)
{
	real_xyz_radiance converted_reflectance;

	rgb_radiance_to_xyz((real_rgb_radiance const *)reflectance, &converted_reflectance);

	if (converted_reflectance.y != 0.0f)
	{
		scale = MIN(scale, 1.0f / converted_reflectance.y);
		scale_xyz_radiance(&converted_reflectance, scale);
		xyz_radiance_to_rgb(&converted_reflectance, (real_rgb_radiance *)reflectance);
		reflectance->red = PIN(reflectance->red, 0.0f, 1.0f);
		reflectance->green = PIN(reflectance->green, 0.0f, 1.0f);
		reflectance->blue = PIN(reflectance->blue, 0.0f, 1.0f);
	}
}

void radiance_to_output_color(real_rgb_radiance const *radiance, real_linear_rgb_color *color)
{
	radiance_to_color(radiance, color, global_lightmap_control.output.white_reference, global_lightmap_control.output.black_reference, global_lightmap_control.output.schlick_parameter);
}

void diffuse_vector_from_random_values(real u, short angle, real_vector3d const *normal, real_vector3d *vector)
{
	real radius = square_root(u);
	real sine_yaw;
	real cosine_yaw;
	real_vector3d local_direction;
	real_matrix3x3 basis;

	sine_table_lookup(angle, sine_yaw, cosine_yaw);
	local_direction.i = cosine_yaw * radius;
	local_direction.j = sine_yaw * radius;
	local_direction.k = square_root(1.0f - u);

	compute_basis_from_normal(normal, &basis);
	matrix3x3_transform_vector(&basis, &local_direction, vector);
}

void random_diffuse_vector(real_vector3d const *normal, real_vector3d *vector)
{
	real u = _real_random(get_random_seed_address(), "lightmap-diffuse-vector", THIS_FILE, 264);
	word angle = _random(get_random_seed_address(), "lightmap-diffuse-vector", THIS_FILE, 265);

	diffuse_vector_from_random_values(u, (short)(angle + SHORT_MIN), normal, vector);
}

void jittered_vector_in_cone(real_vector3d const *vector, real angle, real_vector3d *jittered_vector)
{
	real yaw;
	real pitch;
	real_matrix3x3 basis;
	real_euler_angles2d jittered_vector_angles;
	real_vector3d local_vector;

	pitch = _real_random(get_random_seed_address(), "lightmap-jittered-pitch", THIS_FILE, 375);
	yaw = (_real_random_range(get_random_seed_address(), "lightmap-jittered-yaw", THIS_FILE, 377, -_pi, _pi));

	compute_basis_from_normal(vector, &basis);
	jittered_vector_angles.pitch = 0.5f * _pi - square_root(pitch) * angle;
	jittered_vector_angles.yaw = yaw;
	vector3d_from_euler_angles2d(&local_vector, &jittered_vector_angles);
	matrix3x3_transform_vector(&basis, &local_vector, jittered_vector);
}

/* ---------- code: rays */

bool lightmap_ray_origin_from_point(real_point3d const *point, s_nu_grid_ray_origin *ray_origin)
{
	return global_lightmap_control.nu_grid->get_ray_origin(point, ray_origin, false);
}

bool lightmap_ray_new(real_point3d const *point, real_vector3d const *vector, bool infinite, bool ignore_sky, s_nu_grid_ray *ray)
{
	ray->maximum_distance = 1.0f;
	ray->minimum_distance = 0.0f;
	ray->position = *point;
	ray->direction = *vector;
	ray->ignore_sky = ignore_sky;
	ray->sky_region_index = NONE;
	ray->any_hit = false;

	if (infinite)
	{
		ray->maximum_distance = LIGHTMAP_INFINITE_DISTANCE;
		normalize3d(&ray->direction);
	}
	else
	{
		ray->maximum_distance = normalize3d(&ray->direction);
	}

	return true;
}

bool lightmap_sky_ray_new(real_point3d const *point, real_vector3d const *vector, long sky_region_index, s_nu_grid_ray *ray)
{
	ray->minimum_distance = 0.0f;
	ray->maximum_distance = LIGHTMAP_INFINITE_DISTANCE;
	ray->position = *point;
	ray->direction = *vector;
	ray->ignore_sky = false;
	ray->any_hit = false;
	ray->sky_region_index = sky_region_index;
	normalize3d(&ray->direction);

	return true;
}

/* Goes on a little behind the point that was hit. */
bool lightmap_continue_ray(real_point3d const *point, real_vector3d const *vector, real_point3d const *hit_point, real_vector3d const *hit_normal, real_point3d *new_point, real_vector3d *new_vector, bool infinite)
{
	real_point3d saved_origin = *point;
	real side = dot_product3d(vector, hit_normal) < 0.0f ? -2.0f : 2.0f;

	point_from_line3d(hit_point, hit_normal, side * LIGHTMAP_RAY_OFFSET, new_point);

	if (infinite)
	{
		*new_vector = *vector;
	}
	else
	{
		real_point3d origin_to_hit;
		origin_to_hit.x = new_point->x - saved_origin.x;
		origin_to_hit.y = new_point->y - saved_origin.y;
		origin_to_hit.z = new_point->z - saved_origin.z;
		new_vector->i = vector->i - origin_to_hit.x;
		new_vector->j = vector->j - origin_to_hit.y;
		new_vector->k = vector->k - origin_to_hit.z;
	}

	return true;
}

bool lightmap_test_ray(s_nu_grid_ray_origin const *ray_origin, s_nu_grid_ray *ray, s_nu_grid_hit *hit)
{
	if (ray_origin)
	{
		return global_lightmap_control.nu_grid->test_ray_from_origin(ray_origin, ray, hit);
	}
	else
	{
		return global_lightmap_control.nu_grid->test_ray(ray, hit);
	}
}

/* ---------- code: hits */

bool lightmap_hit_is_unrasterized(s_nu_grid_hit const *hit)
{
	bool result = false;

	if (!global_lightmap_control.all_clusters_lit && hit->type == _nu_grid_hit_type_opaque && hit->element)
	{
		result = hit->element->get_owner()->is_unrasterized(hit);
	}

	return result;
}

c_lightmap_intermediate_geometry const *lightmap_hit_get_geometry(s_nu_grid_hit const *hit)
{
	c_lightmap_intermediate_geometry const *lightmap_geometry = NULL;

	if (hit->element)
	{
		i_nug_owner *proxy = hit->element->get_owner();

		if (proxy)
		{
			proxy->get_geometry(hit, &lightmap_geometry);
		}
	}

	return lightmap_geometry;
}

bool lightmap_hit_get_diffuse_map(s_nu_grid_hit const *hit, bitmap_data const **diffuse_map)
{
	bool result = false;
	c_lightmap_intermediate_geometry const *geometry = lightmap_hit_get_geometry(hit);

	if (geometry)
	{
		bitmap_data const *bitmap = geometry->get_triangle_diffuse_map(hit->triangle_index);

		if (bitmap)
		{
			*diffuse_map = bitmap;
			result = true;
		}
	}

	return result;
}

bool lightmap_hit_dislikes_photons(s_nu_grid_hit const *hit)
{
	bool result = false;
	c_lightmap_intermediate_geometry const *geometry = lightmap_hit_get_geometry(hit);

	if (geometry)
	{
		result = geometry->triangle_dislikes_photons(hit->triangle_index);
	}

	return result;
}

real lightmap_hit_get_diffuse_scale(s_nu_grid_hit const *hit)
{
	static bool compute_default_scale = true;
	static real default_scale;
	real result;
	c_lightmap_intermediate_geometry const *geometry;

	if (compute_default_scale)
	{
		default_scale = (real)pow((double)global_lightmap_control.diffuse_map_scale, 2.2000000476837158);
		compute_default_scale = false;
	}

	result = default_scale;
	geometry = lightmap_hit_get_geometry(hit);

	if (geometry)
	{
		result = geometry->get_triangle_lightmap_diffuse_scale(hit->triangle_index);
	}

	return result;
}

void lightmap_hit_get_reflectance(s_nu_grid_hit const *hit, real_linear_rgb_color *reflectance, real lod)
{
	unsigned long pixel = k_default_diffuse_pixel;
	bitmap_data const *diffuse_texture = NULL;
	real_rgb_color gamma_color;

	if (lightmap_hit_get_diffuse_map(hit, &diffuse_texture))
	{
		pixel = bitmap_2d_get_pixel(diffuse_texture, &hit->texcoord, lod);
	}

	pixel32_to_real_rgb_color(pixel, &gamma_color);
	color_degamma(&gamma_color, reflectance);
}

c_lightmap_material const *lightmap_hit_get_material(s_nu_grid_hit const *hit)
{
	c_lightmap_intermediate_geometry const *geometry = lightmap_hit_get_geometry(hit);
	c_lightmap_material const *material = NULL;

	if (geometry)
	{
		short material_index = geometry->m_mesh_triangles[hit->triangle_index].m_material_index;

		if (material_index != NONE)
		{
			material = &geometry->m_materials[material_index];
		}
	}

	return material;
}

long lightmap_hit_get_sky_index(s_nu_grid_hit const *hit)
{
	long result = NONE;
	c_lightmap_intermediate_geometry const *geometry = lightmap_hit_get_geometry(hit);

	if (geometry)
	{
		result = geometry->m_sky_region_to_sky_index[geometry->m_triangles[hit->triangle_index].m_sky_region_index];
	}

	return result;
}

void sky_radiance_along_vector(long sky_index, real_vector3d const *vector, real_rgb_radiance *radiance, bool sharp)
{
	if (sky_index != NONE && sky_index >= 0 && sky_index < global_lightmap_control.sky_cube_maps.size() && global_lightmap_control.sky_cube_maps[sky_index])
	{
		unsigned long pixel = bitmap_cube_map_get_pixel(global_lightmap_control.sky_cube_maps[sky_index], vector, sharp ? 1.0f : 0.5f);
		real_rgb_color gamma_color;
		real_linear_rgb_color linear_color;

		pixel32_to_real_rgb_color(pixel, &gamma_color);
		color_degamma(&gamma_color, &linear_color);
		linear_color.red *= global_lightmap_control.sky_cube_map_scales[sky_index] * 0.5f;
		linear_color.green *= global_lightmap_control.sky_cube_map_scales[sky_index] * 0.5f;
		linear_color.blue *= global_lightmap_control.sky_cube_map_scales[sky_index] * 0.5f;
		color_to_radiance(&linear_color, radiance, global_lightmap_control.input.white_reference, global_lightmap_control.input.black_reference, global_lightmap_control.input.schlick_parameter);
	}
	else
	{
		radiance->red = radiance->green = radiance->blue = 0.0f;
	}
}

/* ---------- code: light */

void lightmap_add_light(c_lightmap_light *light)
{
	global_lightmap_control.lights.push_back(light);
}

/* What comes from all directions above a point, without the light sources themselves. */
void monte_carlo_radiance_estimate(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, real_rgb_radiance *radiance, real_vector3d *mean_direction, real_vector3d *incident_direction)
{
	real sample_scale = 1.0f / (global_lightmap_control.monte_carlo_theta_sample_count * global_lightmap_control.monte_carlo_phi_sample_count);
	real maximum_luminance = 0.0f;
	real_vector3d primary_light_direction;

	*mean_direction = *global_zero_vector3d;
	*incident_direction = *global_zero_vector3d;
	primary_light_direction = *global_zero_vector3d;
	radiance->red = radiance->green = radiance->blue = 0.0f;

	for (long phi_index = 0; phi_index < global_lightmap_control.monte_carlo_phi_sample_count; phi_index++)
	{
		for (long theta_index = 0; theta_index < global_lightmap_control.monte_carlo_theta_sample_count; theta_index++)
		{
			real_euler_angles2d sample_angles;
			real_vector3d local_direction;
			real_vector3d cast_direction;
			real_matrix3x3 basis;
			s_nu_grid_ray ray_info;
			s_nu_grid_hit hit_info;
			real_linear_rgb_color tint_color;
			bool found_hit;

			unit_square_to_real_euler_angles2d(real_random_stratified(theta_index, global_lightmap_control.monte_carlo_theta_sample_count), real_random_stratified(phi_index, global_lightmap_control.monte_carlo_phi_sample_count), &sample_angles);
			vector3d_from_euler_angles2d(&local_direction, &sample_angles);
			local_direction.k = PIN(local_direction.k, 0.0f, 1.0f);
			compute_basis_from_normal(normal, &basis);
			matrix3x3_transform_vector(&basis, &local_direction, &cast_direction);

			lightmap_ray_new(point, &cast_direction, true, false, &ray_info);
			found_hit = lightmap_test_ray_with_transmission(ray_origin, &ray_info, &hit_info, &tint_color);
			global_lightmap_statistics.indirect_radiance_raytest_count += 1.0;

			if (found_hit)
			{
				real_rgb_radiance sample_radiance;
				real_xyz_radiance sample_radiance_xyz;
				real_vector3d temp;

				if (hit_info.type != _nu_grid_hit_type_sky)
				{
					if (hit_info.element)
					{
						i_nug_owner *proxy = hit_info.element->get_owner();

						if (proxy)
						{
							real_rgb_radiance world_radiance;

							proxy->get_indirect_illumination(&hit_info, &world_radiance);
							sample_radiance.red = world_radiance.red * tint_color.red;
							sample_radiance.green = world_radiance.green * tint_color.green;
							sample_radiance.blue = world_radiance.blue * tint_color.blue;
						}
						else
						{
							printf("no owner!\n");
							continue;
						}
					}
					else
					{
						printf("no nug element\n");
						continue;
					}
				}
				else
				{
					real_rgb_radiance sky_color;

					sky_radiance_along_vector(lightmap_hit_get_sky_index(&hit_info), &cast_direction, &sky_color, false);
					sample_radiance.red = (tint_color.red * sky_color.red);
					sample_radiance.green = (tint_color.green * sky_color.green);
					sample_radiance.blue = (tint_color.blue * sky_color.blue);
				}

				rgb_radiance_to_xyz(&sample_radiance, &sample_radiance_xyz);
				scale_vector3d(&cast_direction, sample_radiance_xyz.y, &temp);
				add_vectors3d(mean_direction, &temp, mean_direction);

				if (sample_radiance_xyz.y > maximum_luminance)
				{
					maximum_luminance = sample_radiance_xyz.y;
					primary_light_direction = cast_direction;
				}

				radiance->red += sample_radiance.red * sample_scale;
				radiance->green += sample_radiance.green * sample_scale;
				radiance->blue += sample_radiance.blue * sample_scale;
			}
		}
	}

	normalize3d(mean_direction);
	scale_vector3d(&primary_light_direction, maximum_luminance, incident_direction);
}

/* the brightest lights first */
bool compare_lights_by_luminance(long a, long b, void const *data)
{
	c_lightmap_light const *light_a = (c_lightmap_light const *)a;
	c_lightmap_light const *light_b = (c_lightmap_light const *)b;
	real power_a = light_a->m_power;
	real luminance_a = light_a->get_luminance() * power_a;
	real power_b = light_b->m_power;
	real luminance_b = light_b->get_luminance() * power_b;

	return luminance_b > luminance_a;
}

/* Divides the lights among photon maps, so that no map has lights that are much darker than others. */
void build_light_transport_managers()
{
	real search_distance_scale = square_root(1.0f / global_lightmap_control.radiance_estimate_scale);
	long manager_index;
	long manager_count;
	long manager_light_count;
	real maximum_luminance;
	long light_count;
	c_light_transport_manager *current_manager;

	qsort_4byte(&*global_lightmap_control.lights.begin(), global_lightmap_control.lights.size(), compare_lights_by_luminance, NULL);

	manager_index = 0;
	current_manager = match_new(THIS_FILE, 690, c_light_transport_manager)(manager_index++);
	maximum_luminance = 0.0f;
	light_count = global_lightmap_control.lights.size();
	manager_light_count = 0;

	for (long light_index = 0; light_index < light_count; light_index++)
	{
		c_lightmap_light *light = global_lightmap_control.lights[light_index];
		real power = light->m_power;
		real luminance = light->get_luminance() * power;

		if (luminance > 0.01f && luminance * 10.0f < maximum_luminance || manager_light_count >= k_maximum_lights_per_light_transport_manager)
		{
			global_lightmap_control.light_transport_managers.push_back(current_manager);
			current_manager = match_new(THIS_FILE, 708, c_light_transport_manager)(manager_index++);
			manager_light_count = 0;
			maximum_luminance = 0.0f;
		}

		current_manager->add_light(light);
		manager_light_count++;
		maximum_luminance = MAX(maximum_luminance, luminance);
	}

	global_lightmap_control.light_transport_managers.push_back(current_manager);
	global_lightmap_control.lights.clear();

	manager_count = global_lightmap_control.light_transport_managers.size();

	for (long index = 0; index < manager_count; index++)
	{
		real power = 0.0f;
		long light_count = global_lightmap_control.light_transport_managers[index]->m_lights.size();

		for (long light_index = 0; light_index < light_count; light_index++)
		{
			c_lightmap_light *light = global_lightmap_control.light_transport_managers[index]->m_lights[light_index];

			power += light->m_power;
		}

		real fraction = 1.0f - (real)index / MAX(manager_count - 1, 1);

		current_manager = global_lightmap_control.light_transport_managers[index];
		current_manager->set_radiance_estimate((fraction * (global_lightmap_control.search_distance_upper_bound - global_lightmap_control.search_distance_lower_bound) + global_lightmap_control.search_distance_lower_bound) * search_distance_scale, global_lightmap_control.radiance_estimate_minimum_photon_count, global_lightmap_control.radiance_estimate_photon_count);
		global_lightmap_control.light_transport_managers[index]->assign_photon_counts(global_lightmap_control.photon_count / manager_count);
	}

	error(_error_silent, "built %d light managers", global_lightmap_control.light_transport_managers.size());
}

/* ---------- code: bitmaps */

/* Adds up the bitmaps of all slaves. A pixel of the lightmaps is made of several pixels of a 32 bit bitmap; in the others each
   pixel is a color, and -1 where there is none. */
long merge_radiance_bitmaps(char const *scenario_name, char const *bsp_name, long slave_count)
{
	bool print_bitmaps = debugging_dialogs_enabled();
	char lightmap_radiance_bitmap_path[1024];
	long merged_bitmap_group_index;
	bitmap_group *merged_bitmap_group;
	long slave_index;

	for (slave_index = 0; slave_index < slave_count; slave_index++)
	{
		csnzprintf(lightmap_radiance_bitmap_path, sizeof(lightmap_radiance_bitmap_path), "%s_%s_lightmap_radiance_bitmaps_%d", scenario_name, bsp_name, slave_index);

		if (!tag_exists(BITMAP_GROUP_TAG, lightmap_radiance_bitmap_path))
		{
			error(_error_log, "### ERROR: missing radiance bitmaps: %s", lightmap_radiance_bitmap_path);
			exit(-1);
		}
	}

	csnzprintf(lightmap_radiance_bitmap_path, sizeof(lightmap_radiance_bitmap_path), "%s_%s_lightmap_merged_bitmap", scenario_name, bsp_name);
	merged_bitmap_group_index = tag_new(BITMAP_GROUP_TAG, lightmap_radiance_bitmap_path);
	((bitmap_group *)tag_get(BITMAP_GROUP_TAG, merged_bitmap_group_index))->type = 4;

	if (merged_bitmap_group_index != NONE)
	{
		merged_bitmap_group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, merged_bitmap_group_index);

		for (slave_index = 0; slave_index < slave_count; slave_index++)
		{
			long slave_bitmap_group_index;
			bitmap_group *slave_bitmap_group;
			long bitmap_index;

			lightmap_progress_update(slave_index, slave_count);

			csnzprintf(lightmap_radiance_bitmap_path, sizeof(lightmap_radiance_bitmap_path), "%s_%s_lightmap_radiance_bitmaps_%d", scenario_name, bsp_name, slave_index);
			slave_bitmap_group_index = tag_load(BITMAP_GROUP_TAG, lightmap_radiance_bitmap_path, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));

			if (slave_bitmap_group_index != NONE)
			{
				slave_bitmap_group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, slave_bitmap_group_index);

				if (slave_index == 0)
				{
					for (bitmap_index = 0; bitmap_index < slave_bitmap_group->bitmaps.count; bitmap_index++)
					{
						bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&slave_bitmap_group->bitmaps, bitmap_index, bitmap_data);
						long new_bitmap_index = bitmap_group_add_bitmap_without_pixels(merged_bitmap_group, bitmap->width, bitmap->height, bitmap->depth, bitmap->type, bitmap->format, 0);

						if (print_bitmaps)
						{
							error(_error_silent, "bitmap %d created: %dx%d", bitmap_index, bitmap->width, bitmap->height);
						}

						match_assert(THIS_FILE, 877, new_bitmap_index==bitmap_index);
					}

					if (!bitmap_group_allocate_pixels(merged_bitmap_group))
					{
						printf("ERROR: lightmapper ran out of memory!  you sick bastard!\n");
						exit(-1);
					}
				}
				else if (slave_bitmap_group->bitmaps.count != merged_bitmap_group->bitmaps.count)
				{
					error(_error_silent, "slave #%d bitmap group has %d!=%d bitmaps!", slave_index, slave_bitmap_group->bitmaps.count, merged_bitmap_group->bitmaps.count);
					exit(-1);
				}

				for (bitmap_index = 0; bitmap_index < slave_bitmap_group->bitmaps.count; bitmap_index++)
				{
					bitmap_data const *slave_bitmap = TAG_BLOCK_GET_ELEMENT(&slave_bitmap_group->bitmaps, bitmap_index, bitmap_data);
					bitmap_data const *merged_bitmap = TAG_BLOCK_GET_ELEMENT(&merged_bitmap_group->bitmaps, bitmap_index, bitmap_data);

					if (slave_bitmap->width != merged_bitmap->width || slave_bitmap->height != merged_bitmap->height)
					{
						error(_error_silent, "slave #%d bitmap %d is %dx%d!=%dx%d!", slave_index, bitmap_index, slave_bitmap->width, slave_bitmap->height, merged_bitmap->width, merged_bitmap->height);
					}
					else if (slave_bitmap->format == _bitmap_format_x8r8g8b8)
					{
						long pixels_size = merged_bitmap->width * sizeof(pixel32) * merged_bitmap->height;
						long pixel_count = pixels_size / sizeof(s_vertex_incident_light);
						long pixel_index = 0;
						s_vertex_incident_light const *slave_pixels = (s_vertex_incident_light const *)bitmap_2d_address(slave_bitmap, 0, 0, 0);
						s_vertex_incident_light *merged_pixels = (s_vertex_incident_light *)bitmap_2d_address(merged_bitmap, 0, 0, 0);

						for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
						{
							merged_pixels[pixel_index].add(&slave_pixels[pixel_index]);
						}
					}
					else if (slave_bitmap->format == _bitmap_format_a8r8g8b8)
					{
						long pixels_size = merged_bitmap->width * sizeof(pixel32) * merged_bitmap->height;
						long pixel_count = pixels_size / sizeof(s_vertex_radiance);
						long pixel_index = 0;
						s_vertex_radiance const *slave_pixels = (s_vertex_radiance const *)bitmap_2d_address(slave_bitmap, 0, 0, 0);
						s_vertex_radiance *merged_pixels = (s_vertex_radiance *)bitmap_2d_address(merged_bitmap, 0, 0, 0);

						for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
						{
							merged_pixels[pixel_index].add(&slave_pixels[pixel_index]);
						}
					}
					else
					{
						for (long y = 0; y < slave_bitmap->height; y++)
						{
							for (long x = 0; x < slave_bitmap->width; x++)
							{
								real_rgb_radiance bitmap_radiance;
								real_rgb_radiance summed_radiance;

								summed_radiance.red = summed_radiance.green = summed_radiance.blue = 0.0f;

								/* Nothing of this branch is left in the program, but half_to_real in the object and the order of two operands above are from
									it. It and the unused sum are as in the unoptimized tool of Halo 2 Vista, which shows a constant condition, not its name. */
								if (false)
								{
									word const *half_pixel = (word const *)bitmap_2d_address(slave_bitmap, x, y, 0);

									bitmap_radiance.red = half_to_real(half_pixel[0]);
									bitmap_radiance.green = half_to_real(half_pixel[1]);
									bitmap_radiance.blue = half_to_real(half_pixel[2]);
								}
								else
								{
									bitmap_radiance = *(real_rgb_radiance const *)bitmap_2d_address(slave_bitmap, x, y, 0);
								}

								real_rgb_radiance *merged_radiance = (real_rgb_radiance *)bitmap_2d_address(merged_bitmap, x, y, 0);

								if (bitmap_radiance.red == -1.0f)
								{
									if (slave_index == 0)
									{
										merged_radiance->red = -1.0f;
										merged_radiance->green = -1.0f;
										merged_radiance->blue = -1.0f;
									}
								}
								else
								{
									if (slave_index == 0)
									{
										merged_radiance->red = 0.0f;
										merged_radiance->green = 0.0f;
										merged_radiance->blue = 0.0f;
									}

									merged_radiance->red += bitmap_radiance.red;
									merged_radiance->green += bitmap_radiance.green;
									merged_radiance->blue += bitmap_radiance.blue;
								}
							}
						}
					}
				}

				tag_unload(slave_bitmap_group_index);
			}
			else
			{
				error(_error_silent, "slave #%d bitmap '%s' failed to load!", slave_index, lightmap_radiance_bitmap_path);
				exit(-1);
			}
		}
	}

	return merged_bitmap_group_index;
}

/* The light of a sky: its cube map, and its suns. */
void build_sky_lights(long sky_index, long sky_definition_index)
{
	bool has_cube_map = false;

	if (sky_definition_index != NONE)
	{
		s_sky_definition *sky = (s_sky_definition *)tag_get(SKY_DEFINITION_TAG, sky_definition_index);

		if (!TEST_FLAG(sky->flags, 3) && sky->cubemaps.count > 0)
		{
			s_sky_cubemap *cubemap = TAG_BLOCK_GET_ELEMENT(&sky->cubemaps, 0, s_sky_cubemap);

			if (cubemap->bitmap.index != NONE)
			{
				bitmap_group *group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, cubemap->bitmap.index);

				global_lightmap_control.sky_cube_maps.push_back(TAG_BLOCK_GET_ELEMENT(&group->bitmaps, 0, bitmap_data));
				global_lightmap_control.sky_cube_map_scales.push_back(cubemap->power_scale == 0.0f ? 1.0f : cubemap->power_scale);
				has_cube_map = true;
				lightmap_add_sky_cube_map_lights(sky_index, !TEST_FLAG(sky->flags, 2));
			}
		}

		if (!global_lightmap_control.disable_sky_lights)
		{
			c_lightmap_intermediate_geometry const *geometry = global_lightmap_control.world_proxy->m_structure_proxy->m_parameterized_geometry->m_intermediate_geometry;
			long sky_region_count = geometry->m_sky_region_to_sky_index.size();

			for (long sky_region_index = 0; sky_region_index < sky_region_count; sky_region_index++)
			{
				bool checkerboard = geometry->m_sky_region_is_checkerboard[sky_region_index];

				if (geometry->m_sky_region_to_sky_index[sky_region_index] == sky_index)
				{
					long light_count = sky->lights.count;

					for (long light_index = 0; light_index < light_count; light_index++)
					{
						s_sky_light *sky_light = TAG_BLOCK_GET_ELEMENT(&sky->lights, light_index, s_sky_light);

						if (sky_light->radiosity.count > 0)
						{
							s_sky_radiosity_light *radiosity = TAG_BLOCK_GET_ELEMENT(&sky_light->radiosity, 0, s_sky_radiosity_light);

							if (radiosity->flags & (FLAG(2) | FLAG(3)))
							{
								c_sun_lightmap_light *lightmap_sky_light = match_new(THIS_FILE, 1192, c_sun_lightmap_light);
								real_euler_angles2d sun_vector_angles = sky_light->direction;
								real diameter = radiosity->diameter;
								real power = radiosity->power == 0.0f ? 1.0f : radiosity->power;
								real_linear_rgb_color sun_color;
								real_rgb_radiance sun_radiance;
								real_vector3d sun_vector;

								lightmap_sky_light->m_checkerboard = checkerboard;
								color_degamma(&radiosity->color, &sun_color);
								color_to_radiance(&sun_color, &sun_radiance, global_lightmap_control.input.white_reference, global_lightmap_control.input.black_reference, global_lightmap_control.input.schlick_parameter);
								sun_radiance.red *= power;
								sun_radiance.green *= power;
								sun_radiance.blue *= power;
								sun_vector_angles.yaw += sky->global_sky_rotation;
								vector3d_from_euler_angles2d(&sun_vector, &sun_vector_angles);
								negate_vector3d(&sun_vector, &sun_vector);

								if (lightmap_sky_light->submit_sky_sun(sky_region_index, &sun_vector, &sun_radiance, diameter, TEST_FLAG(radiosity->flags, 2), TEST_FLAG(radiosity->flags, 3)))
								{
									global_lightmap_control.lights.push_back(lightmap_sky_light);
									global_lightmap_control.sun_lights.push_back(lightmap_sky_light);
								}
								else
								{
									match_delete(THIS_FILE, 1229, lightmap_sky_light);
								}
							}
						}
					}
				}
			}
		}
	}

	if (!has_cube_map)
	{
		s_lightmap_control *control = &global_lightmap_control;

		control->sky_cube_maps.push_back(NULL);
		control->sky_cube_map_scales.push_back(0.0f);
	}
}

/* A hundred lights in random directions for every part of the sky that shows this sky. */
void lightmap_add_sky_cube_map_lights(long sky_index, bool only_from_above)
{
	c_lightmap_intermediate_geometry const *geometry = global_lightmap_control.world_proxy->m_structure_proxy->m_parameterized_geometry->m_intermediate_geometry;
	long sky_region_count = geometry->m_sky_region_to_sky_index.size();

	for (long sky_region_index = 0; sky_region_index < sky_region_count; sky_region_index++)
	{
		bool checkerboard = geometry->m_sky_region_is_checkerboard[sky_region_index];

		if (geometry->m_sky_region_to_sky_index[sky_region_index] == sky_index)
		{
			for (long light_index = 0; light_index < k_lights_per_sky_region; light_index++)
			{
				c_sky_lightmap_light *light = match_new(THIS_FILE, 1273, c_sky_lightmap_light);
				real_rgb_radiance cubemap_sample;
				real_vector3d random_sky_vector;
				real_vector3d cubemap_sample_direction;

				cubemap_sample.red = cubemap_sample.blue = 0.5f;
				cubemap_sample.green = 1.0f;
				light->m_checkerboard = checkerboard;

				do
				{
					random_sky_vector.i = _real_random_range(get_random_seed_address(), "lightmap-sky", THIS_FILE, 1286, -1.0f, 1.0f);
					random_sky_vector.j = _real_random_range(get_random_seed_address(), "lightmap-sky", THIS_FILE, 1287, -1.0f, 1.0f);
					random_sky_vector.k = _real_random_range(get_random_seed_address(), "lightmap-sky", THIS_FILE, 1288, -1.0f, 1.0f);
				}
				while (magnitude_squared3d(&random_sky_vector) > 1.0f);

				normalize3d(&random_sky_vector);

				if (only_from_above)
				{
					random_sky_vector.k = -fabs(random_sky_vector.k);
				}

				negate_vector3d(&random_sky_vector, &cubemap_sample_direction);
				sky_radiance_along_vector(sky_index, &cubemap_sample_direction, &cubemap_sample, false);

				if (light->submit_sky(sky_region_index, &random_sky_vector, &cubemap_sample, 0.02f))
				{
					global_lightmap_control.lights.push_back(light);
				}
				else
				{
					light->~c_sky_lightmap_light();
					debug_free(light, THIS_FILE, 1309);
				}
			}
		}
	}
}

/* Goes through what lets light pass, and collects its color. */
bool lightmap_test_ray_with_transmission(s_nu_grid_ray_origin const *ray_origin, s_nu_grid_ray const *ray, s_nu_grid_hit *hit, real_linear_rgb_color *transmission)
{
	s_nu_grid_ray ray_info = *ray;
	long hit_count = 0;
	bool finished;
	bool result;

	transmission->red = transmission->green = transmission->blue = 1.0f;

	do
	{
		finished = true;
		result = lightmap_test_ray(ray_origin, &ray_info, hit);
		ray_origin = NULL;

		if (result)
		{
			c_lightmap_intermediate_geometry const *geometry = lightmap_hit_get_geometry(hit);

			if (geometry)
			{
				c_lightmap_mesh_triangle const *triangle = &geometry->m_mesh_triangles[hit->triangle_index];
				switch (hit->type)
				{
				case _nu_grid_hit_type_alpha_tested:
					if (!geometry->m_materials[triangle->m_material_index].passes_alpha_test(&hit->texcoord))
					{
						finished = false;
					}
					break;
				case _nu_grid_hit_type_transparent:
				{
					real_linear_rgb_color local_color_scale;

					c_lightmap_material const &material = geometry->m_materials[triangle->m_material_index];

					material.get_transmission(&hit->texcoord, &local_color_scale);
					transmission->red *= local_color_scale.red;
					transmission->green *= local_color_scale.green;
					transmission->blue *= local_color_scale.blue;
					finished = false;
					break;
				}
				}
			}
			else
			{
				match_vassert(THIS_FILE, 1686, false, "hit info had no lightmap geometry!");
			}
		}

		if (!finished)
		{
			real_vector3d old_direction;
			real_vector3d new_direction;

			scale_vector3d(&ray_info.direction, ray_info.maximum_distance, &old_direction);
			lightmap_continue_ray(&ray_info.position, &old_direction, &hit->position, &hit->geometric_normal, &ray_info.position, &new_direction, false);
			ray_info.direction = new_direction;
			ray_info.maximum_distance = normalize3d(&ray_info.direction);
		}

		if (++hit_count > k_maximum_transparent_hit_count)
		{
			result = false;
			transmission->red = transmission->green = transmission->blue = 0.0f;
			break;
		}
	}
	while (!finished);

	return result;
}

/* ---------- code: geometry */

void plucker_coordinates_from_points(real_point3d const *v0, real_point3d const *v1, s_plucker_coordinates *plucker_coordinates)
{
	match_assert(THIS_FILE, 1926, v0);
	match_assert(THIS_FILE, 1927, v1);
	match_assert(THIS_FILE, 1928, plucker_coordinates);

	plucker_coordinates->elements[0] = v0->x * v1->y - v1->x * v0->y;
	plucker_coordinates->elements[1] = v0->x * v1->z - v1->x * v0->z;
	plucker_coordinates->elements[2] = v0->x - v1->x;
	plucker_coordinates->elements[3] = v0->y * v1->z - v1->y * v0->z;
	plucker_coordinates->elements[4] = v0->z - v1->z;
	plucker_coordinates->elements[5] = v1->y - v0->y;
}

bool lightmap_cluster_is_unlit(long cluster_index)
{
	bool result = true;

	if (cluster_index >= 0 && cluster_index < k_lightmap_cluster_count)
	{
		result = BIT_VECTOR_TEST_FLAG(global_lightmap_control.unlit_clusters, cluster_index);
	}

	return result;
}

bool lightmap_cluster_is_unrasterized(long cluster_index)
{
	bool result = true;

	if (cluster_index >= 0 && cluster_index < k_lightmap_cluster_count)
	{
		result = BIT_VECTOR_TEST_FLAG(global_lightmap_control.unrasterized_clusters, cluster_index);
	}

	return result;
}
