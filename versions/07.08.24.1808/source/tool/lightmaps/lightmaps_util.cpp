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
#include "errors/error_report.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "physics/collision_bsp.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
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
#include "architect/h2alang/h2alang.h"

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
void unit_square_from_real_euler_angles2d(real_euler_angles2d const *angles, real *u, real *v);
void random_point_in_sphere(real_point3d const *center, real radius, real_point3d *point);
void hemisphere_vector_from_angles(real_vector3d const *normal, real_euler_angles2d const *angles, real_vector3d *vector);
void select_incident_radiosity(real_point3d const *point, real_vector3d const *normal, std::vector<real_vector3d, c_lightmap_allocator<real_vector3d > > *incident_radiosities, real_vector3d *incident_radiosity);
unsigned long compress_real_vector3d_to_int32_clamp(real_vector3d const *v);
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

/* nothing uses it any more, so the program shows neither its name nor what it holds;
   only the element size, 12, is known, and that it is none of real_point3d, real_vector3d and real_rgb_radiance */
static std::vector<real_rgb_color, c_lightmap_allocator<real_rgb_color > > g_lightmaps_unused_colors;

/* the light of a bump map never comes from the side alone; the name is a guess */
static real const k_minimum_incident_radiosity_scale = 0.4f;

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

/* the opposite of unit_square_to_real_euler_angles2d; nobody calls it, the name is a guess */
void unit_square_from_real_euler_angles2d(real_euler_angles2d const *angles, real *u, real *v)
{
	match_assert(THIS_FILE, 105, angles);

	*u = cosine(angles->pitch) * cosine(angles->pitch);
	*v = (angles->yaw + _pi) / (2.0f * _pi);
}

/* nobody calls it; the name is from the strings */
void random_point_in_sphere(real_point3d const *center, real radius, real_point3d *point)
{
	for (;;)
	{
		point->x = _real_random(get_random_seed_address(), "lightmap-point-in-sphere", THIS_FILE, 188) * radius;
		point->y = _real_random(get_random_seed_address(), "lightmap-point-in-sphere", THIS_FILE, 189) * radius;
		point->z = _real_random(get_random_seed_address(), "lightmap-point-in-sphere", THIS_FILE, 190) * radius;
		if (magnitude3d((real_vector3d const *)point) <= radius)
		{
			break;
		}
	}
	add_vectors3d((real_vector3d const *)center, (real_vector3d const *)point, (real_vector3d *)point);
}

/* The angles are those above a floor; the name is a guess. */
void hemisphere_vector_from_angles(real_vector3d const *normal, real_euler_angles2d const *angles, real_vector3d *vector)
{
	real_vector3d local_direction;
	real_matrix3x3 basis;

	vector3d_from_euler_angles2d(&local_direction, angles);
	local_direction.k = PIN(local_direction.k, 0.0f, 1.0f);
	compute_basis_from_normal(normal, &basis);
	matrix3x3_transform_vector(&basis, &local_direction, vector);
}

void random_diffuse_vector(real_vector3d const *normal, real_vector3d *vector)
{
	real u = _real_random(get_random_seed_address(), "lightmap-diffuse-vector", THIS_FILE, 264);
	word angle = _random(get_random_seed_address(), "lightmap-diffuse-vector", THIS_FILE, 265);

	diffuse_vector_from_random_values(u, (short)(angle + SHORT_MIN), normal, vector);
}

void diffuse_vector_from_random_values(real u, short angle, real_vector3d const *normal, real_vector3d *vector)
{
	real radius = square_root(u);
	real height = square_root(1.0f - u);
	real sine_yaw;
	real cosine_yaw;
	real_vector3d local_direction;
	real_matrix3x3 basis;

	sine_table_lookup(angle, sine_yaw, cosine_yaw);
	local_direction.i = cosine_yaw * radius;
	local_direction.j = sine_yaw * radius;
	local_direction.k = height;
	compute_basis_from_normal(normal, &basis);
	matrix3x3_transform_vector(&basis, &local_direction, vector);
}

/* the cluster of a point, also if it is a little outside of the structure; nobody calls it, the name is a guess */
long lightmap_cluster_index_from_point(real_point3d const *point)
{
	long cluster_index = NONE;
	location search_location;

	scenario_location_from_point(&search_location, point);
	cluster_index = search_location.cluster_index;
	if (cluster_index == NONE)
	{
		long test_leaf_index;

		if (collision_bsp_find_leaf_for_sphere(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 309, global_structure_bsp_get())->collision_bsp, 0, collision_bsp const), point, 0.01f, &test_leaf_index))
		{
			cluster_index = scenario_cluster_index_from_leaf_index(test_leaf_index);
		}
	}

	return cluster_index;
}

void compute_basis_from_normal(real_vector3d const *normal, real_matrix3x3 *basis)
{
	real_vector3d const *up = normal;
	real_vector3d forward;

	if (_realcmp(fabs(dot_product3d(up, global_forward3d)), 1.0f, 0.1f))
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

void jittered_vector_in_cone(real_vector3d const *vector, real angle, real_vector3d *result)
{
	real_matrix3x3 basis;
	real_euler_angles2d jittered_vector_angles;
	real_vector3d jittered_vector;
	real distance = square_root(_real_random(get_random_seed_address(), "lightmap-jittered-pitch", THIS_FILE, 375));
	real pitch = distance * angle;
	real yaw = _real_random_range(get_random_seed_address(), "lightmap-jittered-yaw", THIS_FILE, 377, -_pi, _pi);

	compute_basis_from_normal(vector, &basis);
	set_real_euler_angles2d(&jittered_vector_angles, 0.5f * _pi - pitch, yaw);
	vector3d_from_euler_angles2d(&jittered_vector, &jittered_vector_angles);
	matrix3x3_transform_vector(&basis, &jittered_vector, result);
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

void lightmap_add_light(c_lightmap_light *light)
{
	long light_index = global_lightmap_control.lights.size();

	global_lightmap_control.lights.push_back(light);
}

void lightmap_hit_get_reflectance(s_nu_grid_hit const *hit, real_linear_rgb_color *reflectance, real lod)
{
	unsigned long pixel = k_default_diffuse_pixel;
	real_rgb_color gamma_color;
	bitmap_data const *diffuse_texture = NULL;

	if (lightmap_hit_get_diffuse_map(hit, &diffuse_texture))
	{
		pixel = bitmap_2d_get_pixel(diffuse_texture, &hit->texcoord, lod);
	}

	pixel32_to_real_rgb_color(pixel, &gamma_color);
	color_degamma(&gamma_color, reflectance);
}

/* the brightest lights first */
bool compare_lights_by_luminance(long a, long b, void const *data)
{
	c_lightmap_light const *light_a = (c_lightmap_light const *)a;
	c_lightmap_light const *light_b = (c_lightmap_light const *)b;
	real luminance_a = light_a->get_power() * light_a->get_luminance();
	real luminance_b = light_b->get_power() * light_b->get_luminance();

	return luminance_a < luminance_b;
}

/* Divides the lights among photon maps, so that no map has lights that are much darker than others. */
void build_light_transport_managers()
{
	real maximum_luminance_ratio = 0.1f;
	real minimum_luminance = 0.01f;
	real search_distance_scale = (real)sqrt(1.0f / global_lightmap_control.radiance_estimate_scale);

	qsort_4byte(&global_lightmap_control.lights[0], global_lightmap_control.lights.size(), compare_lights_by_luminance, NULL);

	long manager_index = 0;
	c_light_transport_manager *current_manager = match_new(THIS_FILE, 692, c_light_transport_manager)(manager_index++);
	real maximum_luminance = 0.0f;
	long light_index;
	long light_count = global_lightmap_control.lights.size();
	long const maximum_light_count = k_maximum_lights_per_light_transport_manager;
	long manager_light_count = 0;

	for (light_index = 0; light_index < light_count; light_index++)
	{
		c_lightmap_light *light = global_lightmap_control.lights[light_index];
		real luminance = light->get_power() * light->get_luminance();

		if (luminance > minimum_luminance && luminance / maximum_luminance_ratio < maximum_luminance || manager_light_count >= maximum_light_count)
		{
			global_lightmap_control.light_transport_managers.push_back(current_manager);
			current_manager = match_new(THIS_FILE, 710, c_light_transport_manager)(manager_index++);
			manager_light_count = 0;
			maximum_luminance = 0.0f;
		}
		current_manager->add_light(light);
		manager_light_count++;
		maximum_luminance = MAX(maximum_luminance, luminance);
	}
	global_lightmap_control.light_transport_managers.push_back(current_manager);
	global_lightmap_control.lights.clear();

	long manager_count = global_lightmap_control.light_transport_managers.size();

	for (long index = 0; index < manager_count; index++)
	{
		long light_count = global_lightmap_control.light_transport_managers[index]->m_lights.size();
		long light_index;
		real fraction = 1.0f - (real)index / MAX(manager_count - 1, 1);
		real search_distance = (global_lightmap_control.search_distance_upper_bound - global_lightmap_control.search_distance_lower_bound) * fraction + global_lightmap_control.search_distance_lower_bound;

		global_lightmap_control.light_transport_managers[index]->set_radiance_estimate(search_distance_scale * search_distance, global_lightmap_control.radiance_estimate_minimum_photon_count, global_lightmap_control.radiance_estimate_photon_count);
		global_lightmap_control.light_transport_managers[index]->assign_photon_counts(global_lightmap_control.photon_count / manager_count);
		for (light_index = 0; light_index < light_count; light_index++)
		{
			c_lightmap_light *light = global_lightmap_control.light_transport_managers[index]->m_lights[light_index];

			if (false)
			{
				light->add_to_error_report(light_index, search_distance_scale * search_distance);
			}
		}
	}

	error(_error_silent, c_string_resource(3825).c_str(), global_lightmap_control.light_transport_managers.size());
}

void sky_radiance_along_vector(long sky_index, real_vector3d const *vector, real_rgb_radiance *radiance, bool sharp)
{
	if (sky_index == NONE)
	{
		radiance->red = 0.0f;
		radiance->green = 0.0f;
		radiance->blue = 0.0f;
	}
	else if (sky_index >= 0 && sky_index < global_lightmap_control.sky_cube_maps.size() && global_lightmap_control.sky_cube_maps[sky_index])
	{
		unsigned long pixel = bitmap_cube_map_get_pixel(global_lightmap_control.sky_cube_maps[sky_index], vector, sharp ? 1.0f : 0.5f);
		real_rgb_color gamma_color;
		real_linear_rgb_color linear_color;

		pixel32_to_real_rgb_color(pixel, &gamma_color);
		color_degamma(&gamma_color, &linear_color);
		linear_color.red = linear_color.red * 0.5f * global_lightmap_control.sky_cube_map_scales[sky_index];
		linear_color.green = linear_color.green * 0.5f * global_lightmap_control.sky_cube_map_scales[sky_index];
		linear_color.blue = linear_color.blue * 0.5f * global_lightmap_control.sky_cube_map_scales[sky_index];
		color_to_radiance(&linear_color, radiance, global_lightmap_control.input.white_reference, global_lightmap_control.input.black_reference, global_lightmap_control.input.schlick_parameter);
	}
	else
	{
		radiance->red = radiance->green = radiance->blue = 0.0f;
	}
}

/* Adds up the bitmaps of all slaves. A pixel of the lightmaps is made of several pixels of a 32 bit bitmap; in the others each
   pixel is a color, and -1 where there is none. */
long merge_radiance_bitmaps(char const *scenario_name, char const *bsp_name, long slave_count)
{
	bool print_bitmaps = debugging_dialogs_enabled();
	long merged_bitmap_group_index = NONE;
	long slave_index;

	for (slave_index = 0; slave_index < slave_count; slave_index++)
	{
		char lightmap_radiance_bitmap_path[1024];

		csnzprintf(lightmap_radiance_bitmap_path, sizeof(lightmap_radiance_bitmap_path), "%s_%s_lightmap_radiance_bitmaps_%d", scenario_name, bsp_name, slave_index);
		if (!tag_exists(BITMAP_GROUP_TAG, lightmap_radiance_bitmap_path))
		{
			error(_error_log, c_string_resource(3826).c_str(), c_string_converter(lightmap_radiance_bitmap_path).get_wide());
			exit(-1);
		}
	}

	char merged_bitmap_path[1024];

	csnzprintf(merged_bitmap_path, sizeof(merged_bitmap_path), "%s_%s_lightmap_merged_bitmap", scenario_name, bsp_name);
	merged_bitmap_group_index = tag_new(BITMAP_GROUP_TAG, merged_bitmap_path);
	bitmap_group_get(merged_bitmap_group_index)->type = 4;

	if (merged_bitmap_group_index != NONE)
	{
		bitmap_group *merged_bitmap_group = bitmap_group_get(merged_bitmap_group_index);

		for (slave_index = 0; slave_index < slave_count; slave_index++)
		{
			char lightmap_radiance_bitmap_path[1024];
			long slave_bitmap_group_index = NONE;
			bitmap_group *slave_bitmap_group;
			long bitmap_index;
			bool bitmaps_match = true;

			lightmap_progress_update(slave_index, slave_count);
			csnzprintf(lightmap_radiance_bitmap_path, sizeof(lightmap_radiance_bitmap_path), "%s_%s_lightmap_radiance_bitmaps_%d", scenario_name, bsp_name, slave_index);
			slave_bitmap_group_index = tag_load(BITMAP_GROUP_TAG, lightmap_radiance_bitmap_path, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));
			if (slave_bitmap_group_index != NONE)
			{
				slave_bitmap_group = bitmap_group_get(slave_bitmap_group_index);
				if (slave_index == 0)
				{
					for (bitmap_index = 0; bitmap_index < slave_bitmap_group->bitmaps.count; bitmap_index++)
					{
						bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 871, slave_bitmap_group)->bitmaps, bitmap_index, bitmap_data);
						long new_bitmap_index = bitmap_group_add_bitmap_without_pixels(merged_bitmap_group, bitmap->width, bitmap->height, bitmap->depth, bitmap->type, bitmap->format, 0);

						if (print_bitmaps)
						{
							error(_error_silent, c_string_resource(3827).c_str(), bitmap_index, bitmap->width, bitmap->height);
						}
						match_assert(THIS_FILE, 879, new_bitmap_index==bitmap_index);
					}
					if (!bitmap_group_allocate_pixels(merged_bitmap_group))
					{
						wprintf(c_string_resource(3796).c_str());
						exit(-1);
					}
				}
				else if (slave_bitmap_group->bitmaps.count != merged_bitmap_group->bitmaps.count)
				{
					error(_error_silent, c_string_resource(3828).c_str(), slave_index, slave_bitmap_group->bitmaps.count, merged_bitmap_group->bitmaps.count);
					bitmaps_match = false;
					exit(-1);
				}

				if (bitmaps_match)
				{
					for (bitmap_index = 0; bitmap_index < slave_bitmap_group->bitmaps.count; bitmap_index++)
					{
						bitmap_data *slave_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 900, slave_bitmap_group)->bitmaps, bitmap_index, bitmap_data);
						bitmap_data *merged_bitmap = NULL;

						merged_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 903, merged_bitmap_group)->bitmaps, bitmap_index, bitmap_data);
						if (slave_bitmap->width == merged_bitmap->width && slave_bitmap->height == merged_bitmap->height)
						{
							if (slave_bitmap->format == _bitmap_format_x8r8g8b8)
							{
								long pixels_size = merged_bitmap->width * sizeof(pixel32) * merged_bitmap->height;
								long pixel_count = pixels_size / sizeof(c_incident_radiosity_summer);
								long pixel_index = 0;
								c_incident_radiosity_summer const *slave_pixels = (c_incident_radiosity_summer const *)bitmap_2d_address(slave_bitmap, 0, 0, 0);
								c_incident_radiosity_summer *merged_pixels = (c_incident_radiosity_summer *)bitmap_2d_address(merged_bitmap, 0, 0, 0);

								for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
								{
									merged_pixels[pixel_index].add(&slave_pixels[pixel_index]);
								}
							}
							else if (slave_bitmap->format == _bitmap_format_a8r8g8b8)
							{
								long pixels_size = merged_bitmap->width * sizeof(pixel32) * merged_bitmap->height;
								long pixel_count = pixels_size / sizeof(c_lightmap_color_summer);
								long pixel_index = 0;
								c_lightmap_color_summer const *slave_pixels = (c_lightmap_color_summer const *)bitmap_2d_address(slave_bitmap, 0, 0, 0);
								c_lightmap_color_summer *merged_pixels = (c_lightmap_color_summer *)bitmap_2d_address(merged_bitmap, 0, 0, 0);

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
										real_rgb_radiance summed_radiance;
										real_rgb_radiance bitmap_radiance;
										bool unused = true;

										summed_radiance.red = summed_radiance.green = summed_radiance.blue = 0.0f;
										if (false)
										{
											word const *half_pixel = (word const *)bitmap_2d_address(slave_bitmap, (short)x, (short)y, 0);

											bitmap_radiance.red = half_to_real(half_pixel[0]);
											bitmap_radiance.green = half_to_real(half_pixel[1]);
											bitmap_radiance.blue = half_to_real(half_pixel[2]);
										}
										else
										{
											bitmap_radiance = *(real_rgb_radiance const *)bitmap_2d_address(slave_bitmap, (short)x, (short)y, 0);
										}

										real_rgb_radiance *merged_radiance = (real_rgb_radiance *)bitmap_2d_address(merged_bitmap, (short)x, (short)y, 0);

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
						else
						{
							error(_error_silent, c_string_resource(3829).c_str(), slave_index, bitmap_index, slave_bitmap->width, slave_bitmap->height, merged_bitmap->width, merged_bitmap->height);
						}
					}
				}
				tag_unload(slave_bitmap_group_index);
				slave_bitmap_group_index = NONE;
			}
			else
			{
				error(_error_silent, c_string_resource(3830).c_str(), slave_index, c_string_converter(lightmap_radiance_bitmap_path).get_wide());
				exit(-1);
			}
		}
	}

	return merged_bitmap_group_index;
}

/* What comes from all directions above a point, without the light sources themselves. */
void monte_carlo_radiance_estimate(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, real_rgb_radiance *radiance, real_vector3d *mean_direction, real_vector3d *incident_direction)
{
	real unused = 0.25f;
	real sample_scale = 1.0f / (global_lightmap_control.monte_carlo_theta_sample_count * global_lightmap_control.monte_carlo_phi_sample_count);
	long phi_index;
	long theta_index;
	long unused_count = 0;
	real maximum_luminance;
	real_vector3d primary_light_direction;
	long sample_count;

	*mean_direction = *global_zero_vector3d;
	*incident_direction = *global_zero_vector3d;
	maximum_luminance = 0.0f;
	primary_light_direction = *global_zero_vector3d;
	sample_count = 0;
	radiance->red = radiance->green = radiance->blue = 0.0f;

	for (phi_index = 0; phi_index < global_lightmap_control.monte_carlo_phi_sample_count; phi_index++)
	{
		for (theta_index = 0; theta_index < global_lightmap_control.monte_carlo_theta_sample_count; theta_index++)
		{
			real_euler_angles2d sample_angles;
			real_vector3d cast_direction;
			s_nu_grid_ray ray_info;
			s_nu_grid_hit hit_info;
			real_linear_rgb_color tint_color;
			bool found_hit;
			real_rgb_radiance sample_radiance;
			bool found_radiance = false;

			unit_square_to_real_euler_angles2d(real_random_stratified(theta_index, global_lightmap_control.monte_carlo_theta_sample_count), real_random_stratified(phi_index, global_lightmap_control.monte_carlo_phi_sample_count), &sample_angles);
			hemisphere_vector_from_angles(normal, &sample_angles, &cast_direction);
			lightmap_ray_new(point, &cast_direction, true, false, &ray_info);
			found_hit = lightmap_test_ray_with_transmission(ray_origin, &ray_info, &hit_info, &tint_color);
			global_lightmap_statistics.indirect_radiance_raytest_count += 1.0;
			if (found_hit && hit_info.type != _nu_grid_hit_type_sky)
			{
				real_rgb_radiance world_radiance;

				if (lightmap_hit_get_indirect_illumination(&hit_info, &world_radiance))
				{
					sample_radiance.red = world_radiance.red * tint_color.red;
					sample_radiance.green = world_radiance.green * tint_color.green;
					sample_radiance.blue = world_radiance.blue * tint_color.blue;
					found_radiance = true;
				}
			}
			else if (found_hit && hit_info.type == _nu_grid_hit_type_sky)
			{
				real_rgb_radiance sky_color;
				long sky_index = lightmap_hit_get_sky_index(&hit_info);

				sky_radiance_along_vector(sky_index, &cast_direction, &sky_color, false);
				sample_radiance.red = sky_color.red * tint_color.red;
				sample_radiance.green = sky_color.green * tint_color.green;
				sample_radiance.blue = sky_color.blue * tint_color.blue;
				found_radiance = true;
			}

			if (found_radiance)
			{
				real_xyz_radiance sample_radiance_xyz;
				real_vector3d temp;

				rgb_radiance_to_xyz(&sample_radiance, &sample_radiance_xyz);
				scale_vector3d(&cast_direction, sample_radiance_xyz.y, &temp);
				add_vectors3d(&temp, mean_direction, mean_direction);
				if (sample_radiance_xyz.y > maximum_luminance)
				{
					maximum_luminance = sample_radiance_xyz.y;
					primary_light_direction = cast_direction;
				}
				radiance->red += sample_radiance.red * sample_scale;
				radiance->green += sample_radiance.green * sample_scale;
				radiance->blue += sample_radiance.blue * sample_scale;
				sample_count++;
			}
		}
	}

	normalize3d(mean_direction);
	scale_vector3d(&primary_light_direction, maximum_luminance, incident_direction);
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
			long bitmap_group_index = cubemap->bitmap.index;

			if (bitmap_group_index == NONE)
			{
				if (false)
				{
					match_report_warning(THIS_FILE, 1150)(global_lightmap_control.error_report, "light generation", "sky tag requested global illumination but no cubemap was specified");
				}
			}
			else
			{
				bitmap_group *group = bitmap_group_get(bitmap_group_index);

				global_lightmap_control.sky_cube_maps.push_back(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1159, group)->bitmaps, 0, bitmap_data));
				global_lightmap_control.sky_cube_map_scales.push_back(cubemap->power_scale == 0.0f ? 1.0f : cubemap->power_scale);
				has_cube_map = true;
				lightmap_add_sky_cube_map_lights(sky_index, !TEST_FLAG(sky->flags, 2));
			}
		}

		if (!global_lightmap_control.disable_sky_lights)
		{
			c_lightmap_geometry *geometry = global_lightmap_control.world_proxy->m_structure_proxy->m_parameterized_geometry->m_intermediate_geometry;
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

							if (TEST_FLAG(radiosity->flags, 2) || TEST_FLAG(radiosity->flags, 3))
							{
								c_sun_lightmap_light *lightmap_sky_light = match_new(THIS_FILE, 1194, c_sun_lightmap_light);
								real_euler_angles2d sun_vector_angles = sky_light->direction;
								real_vector3d sun_vector;
								real diameter = radiosity->diameter;
								real_linear_rgb_color sun_color;
								real power = radiosity->power == 0.0f ? 1.0f : radiosity->power;
								real_rgb_radiance sun_radiance;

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
									lightmap_add_light(lightmap_sky_light);
									global_lightmap_control.sun_lights.push_back(lightmap_sky_light);
								}
								else
								{
									match_delete(THIS_FILE, 1231, lightmap_sky_light);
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
		global_lightmap_control.sky_cube_maps.push_back(NULL);
		global_lightmap_control.sky_cube_map_scales.push_back(0.0f);
	}
}

/* A hundred lights in random directions for every part of the sky that shows this sky. */
void lightmap_add_sky_cube_map_lights(long sky_index, bool only_from_above)
{
	c_lightmap_geometry *geometry = global_lightmap_control.world_proxy->m_structure_proxy->m_parameterized_geometry->m_intermediate_geometry;
	long sky_region_count = geometry->m_sky_region_to_sky_index.size();

	for (long sky_region_index = 0; sky_region_index < sky_region_count; sky_region_index++)
	{
		bool checkerboard = geometry->m_sky_region_is_checkerboard[sky_region_index];

		if (geometry->m_sky_region_to_sky_index[sky_region_index] == sky_index)
		{
			long const light_count = k_lights_per_sky_region;
			real light_size = 0.02f;

			for (long light_index = 0; light_index < light_count; light_index++)
			{
				c_sky_lightmap_light *light = match_new(THIS_FILE, 1275, c_sky_lightmap_light);
				real_vector3d random_sky_vector;
				real_vector3d cubemap_sample_direction;
				real_rgb_radiance cubemap_sample;

				cubemap_sample.red = cubemap_sample.blue = 0.5f;
				cubemap_sample.green = 1.0f;
				light->m_checkerboard = checkerboard;
				do
				{
					random_sky_vector.i = _real_random_range(get_random_seed_address(), "lightmap-sky", THIS_FILE, 1288, -1.0f, 1.0f);
					random_sky_vector.j = _real_random_range(get_random_seed_address(), "lightmap-sky", THIS_FILE, 1289, -1.0f, 1.0f);
					random_sky_vector.k = _real_random_range(get_random_seed_address(), "lightmap-sky", THIS_FILE, 1290, -1.0f, 1.0f);
				}
				while (magnitude_squared3d(&random_sky_vector) > 1.0f);
				normalize3d(&random_sky_vector);
				if (only_from_above)
				{
					random_sky_vector.k = -fabs(random_sky_vector.k);
				}
				negate_vector3d(&random_sky_vector, &cubemap_sample_direction);
				sky_radiance_along_vector(sky_index, &cubemap_sample_direction, &cubemap_sample, false);
				if (light->submit_sky(sky_region_index, &random_sky_vector, &cubemap_sample, light_size))
				{
					lightmap_add_light(light);
				}
				else
				{
					match_delete(THIS_FILE, 1311, light);
				}
			}
		}
	}
}

/* Most of the light that comes to a point: the mean of the samples, as far as it stands out from an even light. */
void select_incident_radiosity(real_point3d const *point, real_vector3d const *normal, std::vector<real_vector3d, c_lightmap_allocator<real_vector3d > > *incident_radiosities, real_vector3d *incident_radiosity)
{
	static bool add_debug_report = true;
	static long debug_report_index;
	std::vector<real_vector3d, c_lightmap_allocator<real_vector3d > > &samples = *incident_radiosities;
	std::vector<real, c_lightmap_allocator<real > > sample_magnitudes;
	long sample_count = incident_radiosities->size();
	bool found_direction = false;
	real_argb_color const *debug_color = global_real_argb_green;

	if (add_debug_report && (global_lightmap_control.unknown104 || global_lightmap_control.unknown105))
	{
		add_debug_report = false;
		debug_report_index = match_report_silent(THIS_FILE, 1339)(global_lightmap_control.error_report, "irv", "irv");
	}
	sample_magnitudes.resize(sample_count);
	if (sample_count > 0)
	{
		real cone_angle = k_degrees_to_radians * 15.0f;
		real_vector3d average_sample_direction = *global_zero_vector3d;
		real total_magnitude = 0.0f;
		real cone_magnitude = 0.0f;
		long sample_index;

		for (sample_index = 0; sample_index < sample_count; sample_index++)
		{
			add_vectors3d(&average_sample_direction, &samples[sample_index], &average_sample_direction);
			sample_magnitudes[sample_index] = normalize3d(&samples[sample_index]);
			total_magnitude += sample_magnitudes[sample_index];
			if (global_lightmap_control.unknown105)
			{
				real_argb_color color;

				color.alpha = 1.0f;
				color.red = color.green = color.blue = MIN(sample_magnitudes[sample_index], 1.0f);
				wprintf(c_string_resource(3831).c_str());
				global_lightmap_control.error_report->add_vector(debug_report_index, point, &samples[sample_index], 1.0f, &color);
			}
		}
		normalize3d(&average_sample_direction);
		for (sample_index = 0; sample_index < sample_count; sample_index++)
		{
			real angle = angle_between_normals3d(&average_sample_direction, &samples[sample_index]);

			if (angle <= cone_angle)
			{
				cone_magnitude += sample_magnitudes[sample_index];
			}
		}

		if (total_magnitude > 0.0f)
		{
			/* what an even light would give the cone */
			real cone_solid_angle = (1.0f - cos(cone_angle)) * k_2pi;
			real hemisphere_solid_angle = k_2pi;
			real even_magnitude;
			real cosine = dot_product3d(&average_sample_direction, normal);
			real even_scale = cosine * (0.5f * _pi);

			even_magnitude = even_scale * total_magnitude * cone_solid_angle / hemisphere_solid_angle;

			real fraction = (cone_magnitude - even_magnitude) / (total_magnitude - even_magnitude);

			if (fraction > 0.0f)
			{
				real minimum_strength = 0.1f;
				real strength = pow(fraction, 0.2f);
				real scale = strength + minimum_strength;
				real_vector3d incident_radiosity_vector;

				scale = PIN(scale, k_minimum_incident_radiosity_scale, 1.0f);
				if (strength < 0.5f)
				{
					real_vector3d other_term;

					scale_vector3d(&average_sample_direction, (0.5f - strength) / 0.5f, &incident_radiosity_vector);
					scale_vector3d(normal, strength / 0.5f, &other_term);
					add_vectors3d(&incident_radiosity_vector, &other_term, &incident_radiosity_vector);
					normalize3d(&incident_radiosity_vector);
					debug_color = global_real_argb_blue;
				}
				else
				{
					incident_radiosity_vector = average_sample_direction;
					debug_color = global_real_argb_cyan;
				}
				scale_vector3d(&incident_radiosity_vector, scale, incident_radiosity);
				found_direction = true;
			}
		}
	}

	if (!found_direction)
	{
		*incident_radiosity = *normal;
		scale_vector3d(incident_radiosity, k_minimum_incident_radiosity_scale, incident_radiosity);
	}
	if (global_lightmap_control.unknown104)
	{
		global_lightmap_control.error_report->add_vector(debug_report_index, point, incident_radiosity, 1.0f, debug_color);
	}
}

/* nobody calls it; the name is a guess */
void lightmap_compress_vector(real_vector3d const *vector, unsigned long *compressed_vector)
{
	*compressed_vector = compress_real_vector3d_to_int32_clamp(vector);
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
	if (true)
	{
		radiance_to_color(radiance, color, global_lightmap_control.output.white_reference, global_lightmap_control.output.black_reference, global_lightmap_control.output.schlick_parameter);
	}
	else
	{
		real_xyz_radiance radiance_xyz;

		rgb_radiance_to_xyz(radiance, &radiance_xyz);
		if (radiance_xyz.x + radiance_xyz.y + radiance_xyz.z > 0.0f)
		{
			scale_xyz_radiance(&radiance_xyz, 10.0f);
		}
		xyz_radiance_to_rgb(&radiance_xyz, (real_rgb_radiance *)color);
	}
}

bool lightmap_ray_origin_from_point(real_point3d const *point, s_nu_grid_ray_origin *ray_origin)
{
	return global_lightmap_control.nu_grid->get_ray_origin(point, ray_origin, false);
}

bool lightmap_ray_new(real_point3d const *point, real_vector3d const *vector, bool infinite, bool ignore_sky, s_nu_grid_ray *ray)
{
	ray->minimum_distance = 0.0f;
	ray->maximum_distance = 1.0f;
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
	real ray_offset = LIGHTMAP_RAY_OFFSET;
	real_vector3d origin_to_hit;
	real_point3d saved_origin = *point;
	bool front_side = dot_product3d(vector, hit_normal) < 0.0f;

	point_from_line3d(hit_point, hit_normal, ray_offset * (front_side ? -2.0f : 2.0f), new_point);
	if (infinite)
	{
		*new_vector = *vector;
	}
	else
	{
		vector_from_points3d(&saved_origin, new_point, &origin_to_hit);
		subtract_vectors3d(vector, &origin_to_hit, new_vector);
	}

	return true;
}

/* Goes through what lets light pass, and collects its color. */
bool lightmap_test_ray_with_transmission(s_nu_grid_ray_origin const *ray_origin, s_nu_grid_ray const *ray, s_nu_grid_hit *hit, real_linear_rgb_color *transmission)
{
	bool finished = false;
	bool result;
	s_nu_grid_ray ray_info = *ray;
	long const maximum_hit_count = k_maximum_transparent_hit_count;
	long hit_count = 0;

	transmission->red = transmission->green = transmission->blue = 1.0f;

	while (!finished)
	{
		finished = true;
		result = lightmap_test_ray(ray_origin, &ray_info, hit);
		ray_origin = NULL;
		if (result)
		{
			c_lightmap_geometry *geometry = lightmap_hit_get_geometry(hit);

			if (geometry)
			{
				c_lightmap_mesh_triangle const *triangle = &geometry->m_mesh_triangles[hit->triangle_index];

				switch (hit->type)
				{
				case _nu_grid_hit_type_alpha_tested:
				{
					c_lightmap_material const *material = &geometry->m_materials[triangle->m_material_index];

					if (material->passes_alpha_test(&hit->texcoord))
					{
					}
					else
					{
						finished = false;
					}
					break;
				}
				case _nu_grid_hit_type_transparent:
				{
					c_lightmap_material const *material = &geometry->m_materials[triangle->m_material_index];
					real_linear_rgb_color local_color_scale;

					material->get_transmission(&hit->texcoord, &local_color_scale);
					transmission->red *= local_color_scale.red;
					transmission->green *= local_color_scale.green;
					transmission->blue *= local_color_scale.blue;
					finished = false;
				}
				}
			}
			else
			{
				match_vassert(THIS_FILE, 1688, false, "hit info had no lightmap geometry!");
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
		}
		if (++hit_count > maximum_hit_count)
		{
			result = false;
			finished = true;
			transmission->red = transmission->green = transmission->blue = 0.0f;
		}
	}

	return result;
}

bool lightmap_test_ray(s_nu_grid_ray_origin const *ray_origin, s_nu_grid_ray *ray, s_nu_grid_hit *hit)
{
	bool result;

	if (ray_origin)
	{
		result = global_lightmap_control.nu_grid->test_ray_from_origin(ray_origin, ray, hit);
	}
	else
	{
		result = global_lightmap_control.nu_grid->test_ray(ray, hit);
	}

	return result;
}

/* the light that the surface sends on */
bool lightmap_hit_get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance)
{
	bool result = false;

	if (hit->element)
	{
		i_nug_owner *proxy = hit->element->get_owner();

		if (proxy)
		{
			proxy->get_indirect_illumination(hit, radiance);
			result = true;
		}
		else
		{
			wprintf(c_string_resource(3832).c_str());
		}
	}
	else
	{
		wprintf(c_string_resource(3833).c_str());
	}

	return result;
}

bool lightmap_hit_is_unrasterized(s_nu_grid_hit const *hit)
{
	bool result = false;

	if (!global_lightmap_control.all_clusters_lit && hit->type == _nu_grid_hit_type_opaque && hit->element)
	{
		result = hit->element->get_owner()->is_unrasterized(hit);
	}

	return result;
}

/* nobody calls it */
bool lightmap_hit_is_unlit(s_nu_grid_hit const *hit)
{
	bool result = false;

	if (!global_lightmap_control.all_clusters_lit && hit->type == _nu_grid_hit_type_opaque && hit->element)
	{
		result = hit->element->get_owner()->is_unlit(hit);
	}

	return result;
}

bool lightmap_hit_get_diffuse_map(s_nu_grid_hit const *hit, bitmap_data const **diffuse_map)
{
	bool result = false;
	c_lightmap_geometry *geometry = lightmap_hit_get_geometry(hit);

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
	c_lightmap_geometry *geometry = lightmap_hit_get_geometry(hit);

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

	if (compute_default_scale)
	{
		default_scale = pow(global_lightmap_control.diffuse_map_scale, 2.2f);
		compute_default_scale = false;
	}

	real result = default_scale;
	c_lightmap_geometry *geometry = lightmap_hit_get_geometry(hit);

	if (geometry)
	{
		result = geometry->get_triangle_lightmap_diffuse_scale(hit->triangle_index);
	}

	return result;
}

long lightmap_hit_get_sky_index(s_nu_grid_hit const *hit)
{
	long result = NONE;
	c_lightmap_geometry *geometry = lightmap_hit_get_geometry(hit);

	if (geometry)
	{
		long sky_region_index = geometry->m_triangles[hit->triangle_index].m_sky_region_index;

		result = geometry->m_sky_region_to_sky_index[sky_region_index];
	}

	return result;
}

c_lightmap_geometry *lightmap_hit_get_geometry(s_nu_grid_hit const *hit)
{
	c_lightmap_geometry *lightmap_geometry = NULL;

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

c_lightmap_material const *lightmap_hit_get_material(s_nu_grid_hit const *hit)
{
	c_lightmap_geometry *geometry = lightmap_hit_get_geometry(hit);
	c_lightmap_material const *material = NULL;

	if (geometry)
	{
		c_lightmap_mesh_triangle const *triangle = &geometry->m_mesh_triangles[hit->triangle_index];

		if (triangle->m_material_index != NONE)
		{
			material = &geometry->m_materials[triangle->m_material_index];
		}
	}

	return material;
}

void plucker_coordinates_from_points(real_point3d const *v0, real_point3d const *v1, s_plucker_coordinates *plucker_coordinates)
{
	match_assert(THIS_FILE, 1928, v0);
	match_assert(THIS_FILE, 1929, v1);
	match_assert(THIS_FILE, 1930, plucker_coordinates);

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
		result = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1949, global_lightmap_control.unlit_clusters), cluster_index);
	}

	return result;
}

bool lightmap_cluster_is_unrasterized(long cluster_index)
{
	bool result = true;

	if (cluster_index >= 0 && cluster_index < k_lightmap_cluster_count)
	{
		result = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1962, global_lightmap_control.unrasterized_clusters), cluster_index);
	}

	return result;
}

/* empty and without a caller; the name is a guess */
void lightmap_report_memory_begin()
{
}

void lightmap_report_memory_usage(char const *description, long size, long depth)
{
}
