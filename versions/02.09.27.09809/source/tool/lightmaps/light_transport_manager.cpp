/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "cseries/track_memory.h"
#include "errors/error_report.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "tool/lightmaps/light_transport_manager.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmap_light.h"
#include "tool/lightmaps/lightmap_proxy.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"
#include "tool/lightmaps/nu_grid.h"
#include "tool/lightmaps/photon_map.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\light_transport_manager.cpp"

/* so that no photon is reflected for ever */
static real const k_maximum_photon_survival_probability = 0.95f;

#define k_photon_surface_offset 0.005f
#define k_minimum_light_luminance 0.0001f
#define k_minimum_photon_count_per_light 10

enum
{
	/* the photons of a light show what the light sees until their second reflection */
	k_maximum_visible_bounce_count = 1,

	k_maximum_lights_per_manager = 0x4000
};

/* ---------- globals */

static long photon_report_index = NONE;

/* ---------- code */

c_light_transport_manager::c_light_transport_manager(long index)
{
	m_photon_map_index = index;
}

c_light_transport_manager::~c_light_transport_manager()
{
	long light_count = m_lights.size();

	for (long light_index = 0; light_index < light_count; light_index++)
	{
		match_delete(THIS_FILE, 51, m_lights[light_index]);
	}
	m_lights.clear();
}

void c_light_transport_manager::add_light(c_lightmap_light *light)
{
	m_lights.push_back(light);
}

/* Photons only see the front of a surface. */
inline bool lightmap_hit_is_front_facing(s_nu_grid_hit const *hit, real_vector3d const *direction)
{
	return !(hit->geometric_normal.i * direction->i + hit->geometric_normal.j * direction->j + hit->geometric_normal.k * direction->k > 0.0f);
}

/* Follows a photon until it is absorbed or leaves the level. */
bool c_light_transport_manager::cast_photon(real_point3d const *point, real_vector3d const *vector, real_rgb_radiance const *power, c_lightmap_light *light, long light_index)
{
	real_point3d current_cast_point = *point;
	real_vector3d current_cast_direction = *vector;
	bool absorbed = false;
	bool hit_anything = false;
	long bounce_count = 0;
	real_rgb_radiance incoming_color = *power;
	real distance = 0.0f;

	global_lightmap_statistics.photon_count += 1.0;

	while (!absorbed)
	{
		s_nu_grid_ray ray_info;
		s_nu_grid_hit hit_info;

		lightmap_ray_new(&current_cast_point, &current_cast_direction, true, true, &ray_info);
		global_lightmap_statistics.photon_raytest_count += 1.0;
		if (lightmap_test_ray(NULL, &ray_info, &hit_info))
		{
			hit_anything = true;
			if (!lightmap_hit_is_unrasterized(&hit_info))
			{
				bool reflected = false;
				bool transmitted = false;
				bool can_store_photon = false;
				bool store_photon = false;
				c_lightmap_material const *material;
				real_linear_rgb_color passthrough_tint;
				real_point3d next_cast_point;
				real_vector3d next_cast_direction;
				real_rgb_radiance outgoing_color;
				real_rgb_radiance stored_photon_color;
				real_point3d offset_hit_position;

				switch (hit_info.type)
				{
				case _nu_grid_hit_type_opaque:
					if (lightmap_hit_is_front_facing(&hit_info, &ray_info.direction))
					{
						reflected = true;
						can_store_photon = true;
					}
					break;
				case _nu_grid_hit_type_alpha_tested:
					if (lightmap_hit_is_front_facing(&hit_info, &ray_info.direction))
					{
						material = lightmap_hit_get_material(&hit_info);
						if (material)
						{
							if (material->passes_alpha_test(&hit_info.texcoord))
							{
								reflected = true;
								can_store_photon = true;
							}
							else
							{
								transmitted = true;
								passthrough_tint.red = passthrough_tint.green = passthrough_tint.blue = 1.0f;
							}
						}
						else
						{
							match_vassert(THIS_FILE, 277, false, "bad alphatested material");
						}
					}
					break;
				case _nu_grid_hit_type_transparent:
					material = lightmap_hit_get_material(&hit_info);
					if (material)
					{
						material->get_transmission(&hit_info.texcoord, &passthrough_tint);
						transmitted = true;
					}
					else
					{
						match_vassert(THIS_FILE, 294, false, "bad transparent material");
					}
					break;
				case _nu_grid_hit_type_sky:
					match_unreachable(THIS_FILE, 300);
					break;
				}

				point_from_line3d(&hit_info.position, &hit_info.geometric_normal, k_photon_surface_offset, &offset_hit_position);
				if (bounce_count <= k_maximum_visible_bounce_count)
				{
					light->add_visible_point(&offset_hit_position);
				}

				distance += distance3d(&current_cast_point, &offset_hit_position);
				if (lightmap_roulette(light->get_attenuation(distance)))
				{
					if (reflected)
					{
						real_linear_rgb_color diffuse_reflectance;

						lightmap_hit_get_reflectance(&hit_info, &diffuse_reflectance, 0.5f);
						scale_reflectance(&diffuse_reflectance, lightmap_hit_get_diffuse_scale(&hit_info));
						diffuse_reflectance.red *= global_lightmap_control.global_diffuse_reflection;
						diffuse_reflectance.green *= global_lightmap_control.global_diffuse_reflection;
						diffuse_reflectance.blue *= global_lightmap_control.global_diffuse_reflection;
						outgoing_color.red = incoming_color.red * diffuse_reflectance.red;
						outgoing_color.green = incoming_color.green * diffuse_reflectance.green;
						outgoing_color.blue = incoming_color.blue * diffuse_reflectance.blue;
					}
					else if (transmitted)
					{
						outgoing_color.red = incoming_color.red * passthrough_tint.red;
						outgoing_color.green = incoming_color.green * passthrough_tint.green;
						outgoing_color.blue = incoming_color.blue * passthrough_tint.blue;
					}
					else
					{
						outgoing_color = incoming_color;
					}

					real survival_probability = normalize_photon_power(&outgoing_color);

					if (global_lightmap_control.store_direct_photons)
					{
						stored_photon_color = incoming_color;
						if (m_current_light->m_casts_direct_light || bounce_count)
						{
							if (can_store_photon)
							{
								store_photon = true;
							}
						}
						else
						{
							store_photon = false;
						}
					}

					if (lightmap_roulette(MIN(survival_probability, k_maximum_photon_survival_probability)))
					{
						if (reflected)
						{
							real_vector3d diffuse_direction;
							real_euler_angles2d diffuse_direction_angles;

							random_diffuse_vector(&hit_info.normal, &diffuse_direction);
							normalize3d(&diffuse_direction);
							euler_angles2d_from_vector3d(&diffuse_direction_angles, &diffuse_direction);
							next_cast_point = offset_hit_position;
							next_cast_direction = diffuse_direction;
						}
						else if (transmitted)
						{
							lightmap_continue_ray(&current_cast_point, &current_cast_direction, &hit_info.position, &hit_info.geometric_normal, &next_cast_point, &next_cast_direction, true);
						}

						if (!global_lightmap_control.store_direct_photons && can_store_photon)
						{
							stored_photon_color = outgoing_color;
							store_photon = true;
						}
					}
					else
					{
						absorbed = true;
					}

					if (store_photon)
					{
						real_vector3d source_direction;
						real_euler_angles2d source_direction_angles;
						real_euler_angles2d normal_angles;

						negate_vector3d(&current_cast_direction, &source_direction);
						normalize3d(&source_direction);
						euler_angles2d_from_vector3d(&source_direction_angles, &source_direction);
						euler_angles2d_from_vector3d(&normal_angles, &hit_info.normal);

						if (hit_info.element)
						{
							i_nug_owner *proxy = hit_info.element->get_owner();

							if (proxy)
							{
								c_photon_map *photon_map = proxy->get_photon_map(m_photon_map_index);

								photon_map->add_photon(&offset_hit_position, &source_direction_angles, &normal_angles, &stored_photon_color, light_index);
							}
							else
							{
								printf("PHOTON CASTING no owner!\n");
							}
						}
						else
						{
							printf("PHOTON CASTING no element!\n");
						}

						if (photon_report_index != NONE)
						{
							real_argb_color report_color;

							render_debug_unique_color(light_index, &report_color);
							global_lightmap_control.error_report->add_line(photon_report_index, &current_cast_point, &offset_hit_position, &report_color);
						}
					}

					if (!absorbed && (reflected || transmitted))
					{
						current_cast_point = next_cast_point;
						current_cast_direction = next_cast_direction;
						incoming_color = outgoing_color;
						if (reflected)
						{
							light_index = k_photon_no_light_index;
						}
					}

					if (hit_info.type == _nu_grid_hit_type_opaque)
					{
						bounce_count++;
					}
				}
				else
				{
					absorbed = true;
				}
			}
			else
			{
				absorbed = true;
			}
		}
		else
		{
			absorbed = true;
		}

	}

	return hit_anything;
}

void c_light_transport_manager::indirect_radiance_estimate(i_nug_owner *proxy, real_point3d const *point, real_vector3d const *normal, real_rgb_radiance *radiance)
{
	if (proxy)
	{
		c_photon_map *photon_map = proxy->get_photon_map(m_photon_map_index);

		photon_map->radiance_estimate(m_search_distance, m_radiance_estimate_minimum_photon_count, m_radiance_estimate_photon_count, NONE, point, normal, radiance, m_power_per_photon);
	}
	else
	{
		printf("RADIANCE ESTIMATE: no owner!\n");
	}
}

/* Every light gets a share of the photons that is as large as its share of the power. */
void c_light_transport_manager::assign_photon_counts(long photon_count)
{
	long light_count = m_lights.size();
	long light_index;

	m_photon_count = photon_count;
	m_total_power = 0.0f;
	for (light_index = 0; light_index < light_count; light_index++)
	{
		c_lightmap_light const *light = m_lights[light_index];

		m_total_power += light->get_luminance() * light->m_power;
	}

	for (light_index = 0; light_index < light_count; light_index++)
	{
		c_lightmap_light *light = m_lights[light_index];
		real light_photon_count = (light->get_luminance() * light->m_power) / m_total_power * m_photon_count;

		light->m_photon_count = (long)MAX(light_photon_count, k_minimum_photon_count_per_light);
	}
	m_power_per_photon = m_total_power / m_photon_count;
}

void c_light_transport_manager::cast_photons(char const *description)
{
	long light_count = m_lights.size();
	long cast_photon_count = 0;

	for (long light_index = 0; light_index < light_count; light_index++)
	{
		c_lightmap_light *light = m_lights[light_index];

		if (light->get_luminance() > k_minimum_light_luminance && !light->m_checkerboard)
		{
			long light_photon_count = light->m_photon_count;
			long photon_count = (long)(light_photon_count / light->get_luminance());
			long photon_light_index = light->m_casts_direct_light ? light_index : k_photon_no_light_index;
			char textbuf[256];

			m_current_light = light;
			csnzprintf(textbuf, sizeof(textbuf), "casting photons %s (light %d of %d)", description, light_index + 1, light_count);
			lightmap_progress_new(textbuf);
			while (photon_count > 0)
			{
				real_point3d cast_point;
				real_vector3d cast_direction;
				real_rgb_radiance cast_photon_power;

				if (lightmap_progress_is_visible())
				{
					progress_update(cast_photon_count, m_photon_count);
				}
				if (light->get_random_cast_info(&cast_point, &cast_direction, &cast_photon_power))
				{
					cast_photon(&cast_point, &cast_direction, &cast_photon_power, light, photon_light_index);
					cast_photon_count++;
				}
				photon_count--;
			}
			lightmap_progress_done();
			m_current_light = NULL;
		}
	}
}

/* The light that comes to a point directly from the lights. The incident direction is that of the light that gives the most, and as long as it is bright. */
void c_light_transport_manager::direct_radiance_at_point(i_nug_owner *proxy, long triangle_index, real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, real_rgb_radiance *radiance, real_vector3d *incident_direction)
{
	long light_count = m_lights.size();
	real maximum_luminance = 0.0f;
	real_vector3d brightest_vector = *global_zero_vector3d;
	bool dislikes_photons = false;

	if (proxy && triangle_index != NONE)
	{
		c_lightmap_intermediate_geometry const *lightmap_geometry = NULL;

		proxy->get_geometry(NULL, &lightmap_geometry);
		dislikes_photons = lightmap_geometry->triangle_dislikes_photons(triangle_index);
	}

	radiance->red = radiance->green = radiance->blue = 0.0f;

	if (global_lightmap_control.world_proxy->m_structure_proxy->m_sections.size() == 0)
	{
		for (long light_index = 0; light_index < light_count; light_index++)
		{
			c_lightmap_light *light = m_lights[light_index];

			if (light->m_casts_direct_light)
			{
				real_rgb_radiance direct_radiance;
				real_xyz_radiance direct_radiance_xyz;
				real_vector3d light_direction;

				light->direct_radiance_at_point(point, normal, geometric_normal, ray_origin, NONE, &direct_radiance, &light_direction);
				rgb_radiance_to_xyz(&direct_radiance, &direct_radiance_xyz);
				if (direct_radiance_xyz.y > maximum_luminance)
				{
					maximum_luminance = direct_radiance_xyz.y;
					brightest_vector = light_direction;
				}
				radiance->red += direct_radiance.red;
				radiance->green += direct_radiance.green;
				radiance->blue += direct_radiance.blue;
			}
		}
	}
	else
	{
		unsigned long light_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_lights_per_manager)];
		long first_light_index = 0;
		long light_bit_vector_size = BIT_VECTOR_SIZE_IN_LONGS(light_count);

		/* only the lights whose photons are near the point */
		csmemset(light_bitvector, 0, light_bit_vector_size * sizeof(unsigned long));
		if (proxy)
		{
			global_lightmap_control.world_proxy->find_lights_near_point(m_photon_map_index, m_search_distance, point, light_bitvector);
		}
		if (dislikes_photons)
		{
			for (long light_index = 0; light_index < light_count; light_index++)
			{
				if (m_lights[light_index]->is_sun())
				{
					BIT_VECTOR_SET_FLAG(light_bitvector, light_index, true);
				}
			}
		}

		for (long bit_vector_index = 0; bit_vector_index < light_bit_vector_size; bit_vector_index++)
		{
			if (light_bitvector[bit_vector_index])
			{
				for (long bit_index = 0; bit_index < LONG_BITS; bit_index++)
				{
					long light_index = first_light_index + bit_index;

					if (BIT_VECTOR_TEST_FLAG(light_bitvector, light_index))
					{
						c_lightmap_light *light = m_lights[light_index];

						if (light->m_casts_direct_light)
						{
							real_rgb_radiance direct_radiance;
							real_xyz_radiance direct_radiance_xyz;
							real_vector3d light_direction;

							light->direct_radiance_at_point(point, normal, geometric_normal, ray_origin, NONE, &direct_radiance, &light_direction);
							rgb_radiance_to_xyz(&direct_radiance, &direct_radiance_xyz);
							if (direct_radiance_xyz.y > maximum_luminance)
							{
								maximum_luminance = direct_radiance_xyz.y;
								brightest_vector = light_direction;
							}
							radiance->red += direct_radiance.red;
							radiance->green += direct_radiance.green;
							radiance->blue += direct_radiance.blue;
						}
					}
				}
			}
			first_light_index += LONG_BITS;
		}
	}

	scale_vector3d(&brightest_vector, maximum_luminance, incident_direction);
}

void c_light_transport_manager::prt_radiance_along_ray(s_nu_grid_ray const *ray, s_nu_grid_hit const *hit, real_rgb_radiance *radiance)
{
	long light_count = m_lights.size();

	radiance->red = radiance->green = radiance->blue = 0.0f;
	for (long light_index = 0; light_index < light_count; light_index++)
	{
		real_rgb_radiance direct_radiance;

		m_lights[light_index]->prt_radiance_along_ray(ray, hit, &direct_radiance);
		radiance->red += direct_radiance.red;
		radiance->green += direct_radiance.green;
		radiance->blue += direct_radiance.blue;
	}
}
