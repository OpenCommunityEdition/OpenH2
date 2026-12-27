/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/track_memory.h"
#include "errors/error_report.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "physics/collision_bsp_definitions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_lights.h"
#include "structures/structure_bsp_definitions.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmap_light.h"
#include "tool/lightmaps/lightmap_proxy.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"
#include "tool/lightmaps/nu_grid.h"
#include "tool/lightmaps/parametrized_geometry.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\lightmap_light.cpp"

/* how far from a light's surface its photons and the rays to it begin */
#define k_light_surface_offset 0.001f

#define k_light_plane_epsilon 0.0001f
#define k_natural_log_of_half -0.693f

#define k_radiance_per_emissive_power 24.0f

#define k_minimum_area_light_sample_count 2
#define k_maximum_area_light_sample_count 256

#define k_minimum_sun_sample_count 1

enum
{
	k_maximum_area_light_vertex_count = 0x7FFF,
	k_luminance_sample_count = 1000,
	k_giant_quad_light_relevance_test_count = 10
};

/* ---------- prototypes */

static void shade_point2d(real_point2d const *v0, real_point2d const *v1, real_point2d const *v2, real s, real t, real_point2d *result);
static real photon_quad_from_vector(long sky_region_index, real_vector3d const *direction, real_point3d *quad);
static real get_radiance_per_emissive_power();

/* ---------- code */

void c_lightmap_light::add_visible_point(real_point3d const *point)
{
	s_nu_grid_ray_origin ray_origin;

	if (lightmap_ray_origin_from_point(point, &ray_origin))
	{
		long cell_indices[3];

		nug_designator_get_coordinates(ray_origin.nug_designator, &cell_indices[0], &cell_indices[1], &cell_indices[2]);
		for (long axis = 0; axis < 3; axis++)
		{
			m_visible_cell_bounds[axis][0] = MIN(m_visible_cell_bounds[axis][0], cell_indices[axis]);
			m_visible_cell_bounds[axis][1] = MAX(m_visible_cell_bounds[axis][1], cell_indices[axis]);
		}
	}
}

bool c_lightmap_light::can_see_ray_origin(real_point3d const *point, s_nu_grid_ray_origin const *ray_origin) const
{
	bool visible = true;
	long cell_indices[3];

	nug_designator_get_coordinates(ray_origin->nug_designator, &cell_indices[0], &cell_indices[1], &cell_indices[2]);
	for (long axis = 0; axis < 3; axis++)
	{
		if (cell_indices[axis] < m_visible_cell_bounds[axis][0] || cell_indices[axis] > m_visible_cell_bounds[axis][1])
		{
			visible = false;
			break;
		}
	}

	return visible;
}

/* What the gel of a frustum lets through in a direction. */
void c_point_light_lightmap_light::light_tint_color_along_vector(real_vector3d const *vector, real_linear_rgb_color *color) const
{
	color->red = color->green = color->blue = 1.0f;

	switch (m_geometry.geometry_type)
	{
	case _light_type_spherical:
		break;
	case _light_type_projective:
	case _light_type_pyramid:
		if (!TEST_FLAG(m_definition->flags, _light_animated_gel_bit))
		{
			real const epsilon = -k_light_plane_epsilon;
			real_matrix4x3 light_transform;
			real_vector3d transformed_vector;
			real_point2d projected_point;
			real_point2d projected_center;
			real_vector3d center_to_source;

			matrix4x3_from_point_and_vectors(&light_transform, &m_light->origin, &m_light->state.forward, &m_light->state.up);
			matrix4x3_inverse_transform_vector(&light_transform, vector, &transformed_vector);
			vector_from_points3d(&m_light->origin, &m_geometry.intermediate.origin, &center_to_source);
			matrix4x3_inverse_transform_vector(&light_transform, &center_to_source, &center_to_source);

			if (center_to_source.i < epsilon)
			{
				projected_center.x = center_to_source.j / center_to_source.i;
				projected_center.y = center_to_source.k / center_to_source.i;
			}
			else
			{
				set_real_point2d(&projected_center, 0.0f, 0.0f);
			}

			if (transformed_vector.i < epsilon)
			{
				real u;
				real v;

				projected_point.x = transformed_vector.j / transformed_vector.i - projected_center.x;
				projected_point.y = transformed_vector.k / transformed_vector.i - projected_center.y;

				if (fabs(projected_point.x) < m_geometry.intermediate.frustum.projection.i && fabs(projected_point.y) < m_geometry.intermediate.frustum.projection.j)
				{
					u = (projected_point.x + m_geometry.intermediate.frustum.projection.i) / (2.0f * m_geometry.intermediate.frustum.projection.i);
					v = (projected_point.y + m_geometry.intermediate.frustum.projection.j) / (2.0f * m_geometry.intermediate.frustum.projection.j);
				}
				else
				{
					u = -1.0f;
					v = -1.0f;
				}

				if (u >= 0.0f && u < 1.0f && v >= 0.0f && v < 1.0f)
				{
					if (m_definition->gel.map.index != NONE)
					{
						unsigned long pixel;
						real_point2d gel_point;
						real_rgb_color gamma_gel_color;
						real_linear_rgb_color linear_gel_color;
						bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&_assert_return(bitmap_group_get(m_definition->gel.map.index), "((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((m_definition->gel.map.index))))", THIS_FILE, 174)->bitmaps, 0, bitmap_data const);
						real aspect_ratio = (real)bitmap->width / bitmap->height; // never read

						set_real_point2d(&gel_point, (bitmap->width - 1) * u / bitmap->width, (bitmap->height - 1) * v / bitmap->height);
						pixel = bitmap_2d_get_pixel(bitmap, &gel_point, 1.0f);
						pixel32_to_real_rgb_color(pixel, &gamma_gel_color);
						color_degamma(&gamma_gel_color, &linear_gel_color);
						color->red *= linear_gel_color.red;
						color->green *= linear_gel_color.green;
						color->blue *= linear_gel_color.blue;
					}
				}
				else
				{
					color->red = color->green = color->blue = 0.0f;
				}
			}
		}
		break;
	default:
		match_unreachable(THIS_FILE, 204);
		break;
	}
}

void c_point_light_lightmap_light::internal_direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, long unused, bool use_incident_angle, real_rgb_radiance *radiance, real_vector3d *incident_direction) const
{
	radiance->red = radiance->green = radiance->blue = 0.0f;
	*incident_direction = *global_zero_vector3d;
	global_lightmap_statistics.point_light_test_count += 1.0;

	if (!ray_origin || can_see_ray_origin(point, ray_origin))
	{
		real_point3d light_location;
		bool lit = true;

		if (m_geometry.geometry_type == _light_type_projective)
		{
			if (plane3d_distance_to_point(&m_frustum_plane, point) > k_light_plane_epsilon)
			{
				real_vector3d point_to_light;
				real t;

				vector_from_points3d(point, &m_geometry.intermediate.origin, &point_to_light);
				t = vector_intersect_plane3d(point, &point_to_light, &m_frustum_plane);
				if (t > k_light_plane_epsilon && t < 1.0f - k_light_plane_epsilon)
				{
					point_from_line3d(point, &point_to_light, t, &light_location);
				}
				else
				{
					lit = false;
				}
			}
			else
			{
				lit = false;
			}
		}
		else
		{
			light_location = m_light->state.position;
		}

		if (lit)
		{
			real_plane3d world_plane;
			real_vector3d cast_direction;
			s_nu_grid_ray ray_info;
			s_nu_grid_hit hit_info;
			real_linear_rgb_color tint_color;

			vector_from_points3d(point, &light_location, &cast_direction);
			plane3d_from_point_and_normal(&world_plane, point, geometric_normal);
			lightmap_ray_new(point, &cast_direction, false, false, &ray_info);

			if (plane3d_distance_to_point(&world_plane, &light_location) > -k_light_plane_epsilon
				&& (global_lightmap_statistics.point_light_raytest_count += 1.0) != 0.0
				&& !lightmap_test_ray_with_transmission(ray_origin, &ray_info, &hit_info, &tint_color))
			{
				real intensity;
				real_linear_rgb_color light_tint_color;

				if (light_type_is_spherical((short)m_geometry.geometry_type))
				{
					real_vector3d normalized_direction = cast_direction;
					real distance;
					real cosine = 1.0f;
					real irradiance;

					distance = normalize3d(&normalized_direction);
					irradiance = (4.0f * _pi * m_area * m_area) / (4.0f * _pi * distance * distance);
					*incident_direction = normalized_direction;
					if (use_incident_angle)
					{
						cosine = PIN(dot_product3d(&normalized_direction, normal), 0.0f, 1.0f);
					}
					intensity = cosine * irradiance * get_attenuation(distance);
				}
				else
				{
					real_vector3d lambertian_direction;
					real_matrix4x3 light_transform;
					real_vector3d transformed_vector;
					real cosine = 1.0f;
					real width;
					real height;
					real irradiance;

					matrix4x3_from_point_and_vectors(&light_transform, &m_light->origin, &m_light->state.forward, &m_light->state.up);
					vector_from_points3d(point, &m_geometry.intermediate.origin, &lambertian_direction);
					normalize3d(&lambertian_direction);
					if (use_incident_angle)
					{
						cosine = PIN(dot_product3d(&lambertian_direction, normal), 0.0f, 1.0f);
					}
					*incident_direction = lambertian_direction;
					matrix4x3_inverse_transform_vector(&light_transform, &cast_direction, &transformed_vector);
					width = m_geometry.intermediate.frustum.projection.i * 2.0f * (-transformed_vector.i + m_geometry.intermediate.origin_offset) + m_geometry.intermediate.frustum.size.i;
					height = m_geometry.intermediate.frustum.inverse_aspect * width;
					irradiance = (double)m_area / (width * height); // the cast is a guess: without it the operands are read in another order
					intensity = cosine * irradiance * get_attenuation(-transformed_vector.i);
				}

				radiance->red += m_radiance.red * intensity * tint_color.red;
				radiance->green += m_radiance.green * intensity * tint_color.green;
				radiance->blue += m_radiance.blue * intensity * tint_color.blue;
				light_tint_color_along_vector(&cast_direction, &light_tint_color);
				tint_radiance(&light_tint_color, radiance);
			}
		}
	}
}

void c_point_light_lightmap_light::dynamic_direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, real_rgb_radiance *radiance)
{
}

void c_point_light_lightmap_light::direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, long unused, real_rgb_radiance *radiance, real_vector3d *incident_direction)
{
	internal_direct_radiance_at_point(point, normal, geometric_normal, ray_origin, unused, true, radiance, incident_direction);
}

/* Returns false if the light is only for objects. */
bool c_point_light_lightmap_light::submit_scenario_light(long light_index)
{
	bool unused = true; // never read
	light_datum const *light = light_get(light_index);
	bool casts_direct_light = false;
	bool casts_dynamic_direct_light = false;
	bool casts_indirect_light = false;
	real definition_half_life;
	real scenario_half_life;
	real definition_scale;
	real scenario_scale;

	match_assert(THIS_FILE, 400, light);

	m_light = light;
	m_definition = light_definition_get(m_light->definition_index);
	definition_half_life = m_definition->radiosity.lightmap_half_life;
	definition_scale = m_definition->radiosity.lightmap_light_scale == 0.0f ? 1.0f : m_definition->radiosity.lightmap_light_scale;

	switch (m_definition->radiosity.default_lightmap_setting)
	{
	case _light_default_lightmap_setting_dynamic:
		casts_dynamic_direct_light = true;
		casts_direct_light = false;
		casts_indirect_light = false;
		break;
	case _light_default_lightmap_setting_mixed:
		casts_dynamic_direct_light = true;
		casts_direct_light = false;
		casts_indirect_light = true;
		break;
	case _light_default_lightmap_setting_static:
		casts_dynamic_direct_light = false;
		casts_direct_light = true;
		casts_indirect_light = true;
		break;
	}

	if (light->scenario_light_index != NONE)
	{
		s_scenario_light const *scenario_light = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 430, global_scenario_get())->lights, light->scenario_light_index, s_scenario_light const);

		scenario_half_life = scenario_light->light.lightmap_half_life;
		scenario_scale = scenario_light->light.lightmap_light_scale == 0.0f ? 1.0f : scenario_light->light.lightmap_light_scale;

		switch (scenario_light->light.lightmap_type)
		{
		case 0:
			/* leaves it to the definition */
			break;
		case _scenario_light_lightmap_type_dynamic:
			casts_dynamic_direct_light = true;
			casts_direct_light = false;
			casts_indirect_light = false;
			break;
		case _scenario_light_lightmap_type_mixed:
			casts_dynamic_direct_light = true;
			casts_direct_light = false;
			casts_indirect_light = true;
			break;
		case _scenario_light_lightmap_type_static:
			casts_dynamic_direct_light = false;
			casts_direct_light = true;
			casts_indirect_light = true;
			break;
		}
	}
	else
	{
		scenario_half_life = 0.0f;
		scenario_scale = 1.0f;
	}

	if (casts_direct_light || casts_indirect_light || casts_dynamic_direct_light)
	{
		real surface_area;
		long scenario_light_index = light->scenario_light_index; // never read
		real_rgb_color gamma_light_color;
		real_linear_rgb_color linear_light_color;
		real_rgb_radiance light_radiance;
		real photon_power;
		real scale = definition_scale * scenario_scale;

		m_casts_dynamic_direct_light = casts_dynamic_direct_light;
		m_casts_direct_light = casts_direct_light;
		m_casts_indirect_light = casts_indirect_light;
		light_get_geometry(light_index, &m_geometry);
		light_build_intermediate_geometry(&m_light->state, m_definition, &m_geometry);

		if (scenario_half_life == 0.0f && definition_half_life == 0.0f)
		{
			m_half_life = 0.0f;
		}
		else if (scenario_half_life == 0.0f)
		{
			m_half_life = definition_half_life;
		}
		else if (definition_half_life == 0.0f)
		{
			m_half_life = scenario_half_life;
		}
		else
		{
			m_half_life = MIN(scenario_half_life, definition_half_life);
		}

		if (light_type_is_spherical((short)m_geometry.geometry_type))
		{
			real const radius_scale = 0.1f;

			/* for a sphere this is its radius */
			m_area = m_light->bounding_radius * radius_scale;
			surface_area = m_area * m_area * (4.0f * _pi);
		}
		else
		{
			real const distance_scale = 0.1f;
			real distance = (m_geometry.frustum.falloff_distance + m_geometry.frustum.cutoff_distance) / 2.0f;
			real width = m_geometry.intermediate.frustum.projection.i * 2.0f * distance * distance_scale + m_geometry.intermediate.frustum.size.i;
			real height = m_geometry.intermediate.frustum.inverse_aspect * width;

			surface_area = width * height;
			m_area = surface_area;
			if (m_geometry.geometry_type == _light_type_projective)
			{
				plane3d_from_point_and_normal(&m_frustum_plane, &m_light->origin, &m_light->state.forward);
			}
		}

		gamma_light_color = m_definition->color.diffuse_upper_bound;
		color_degamma(&gamma_light_color, &linear_light_color);
		linear_light_color.red *= scale * m_definition->color.brightness_upper_bound;
		linear_light_color.green *= scale * m_definition->color.brightness_upper_bound;
		linear_light_color.blue *= scale * m_definition->color.brightness_upper_bound;
		color_to_radiance(&linear_light_color, &light_radiance, global_lightmap_control.input.white_reference, global_lightmap_control.input.black_reference, global_lightmap_control.input.schlick_parameter);
		m_radiance.red = light_radiance.red / global_lightmap_control.global_diffuse_reflection;
		m_radiance.green = light_radiance.green / global_lightmap_control.global_diffuse_reflection;
		m_radiance.blue = light_radiance.blue / global_lightmap_control.global_diffuse_reflection;
		m_photon_power = m_radiance;
		photon_power = normalize_photon_power(&m_photon_power);
		m_power = surface_area * photon_power;
	}

	return casts_direct_light || casts_indirect_light;
}

void c_point_light_lightmap_light::add_to_error_report(long light_index, real power)
{
	long report_index = match_report_silent(THIS_FILE, 560)(global_lightmap_control.error_report, "omni/frustum lights", "omni/frustum light %d (%3.3f)", light_index, power);
	real_argb_color temp_color;

	global_lightmap_control.error_report->set_report_flags(report_index, FLAG(2) | FLAG(3));
	global_lightmap_control.error_report->add_vertex(report_index, &m_light->state.position, 1.0f, render_debug_unique_color(light_index, &temp_color));
}

void c_point_light_lightmap_light::prt_radiance_along_ray(s_nu_grid_ray const *ray, s_nu_grid_hit const *hit, real_rgb_radiance *radiance)
{
	real const maximum_distance = 0.1f;
	real_vector3d origin_to_hit;
	real hit_distance;

	radiance->red = radiance->green = radiance->blue = 0.0f;
	vector_from_points3d(&ray->position, &hit->position, &origin_to_hit);
	hit_distance = magnitude3d(&origin_to_hit); // never read
	if (point_to_line_distance3d(&m_light->state.position, &ray->position, &origin_to_hit) < maximum_distance)
	{
		real_vector3d garbage;

		normalize3d(&origin_to_hit);
		internal_direct_radiance_at_point(&ray->position, &origin_to_hit, &origin_to_hit, NULL, NONE, false, radiance, &garbage);
		radiance->red *= global_lightmap_control.scenario_light_scale;
		radiance->green *= global_lightmap_control.scenario_light_scale;
		radiance->blue *= global_lightmap_control.scenario_light_scale;
	}
}

real c_point_light_lightmap_light::get_attenuation(real distance) const
{
	real attenuation = 1.0f;

	if (m_half_life != 0.0f)
	{
		real const natural_log_of_half = k_natural_log_of_half;

		attenuation = exp(natural_log_of_half * distance / m_half_life);
	}

	return attenuation;
}

bool c_point_light_lightmap_light::get_random_cast_info(real_point3d *point, real_vector3d *direction, real_rgb_radiance *power)
{
	bool result = true;
	real probability;
	real_linear_rgb_color tint_color;

	tint_color.red = tint_color.green = tint_color.blue = 1.0f;
	if (light_type_is_spherical((short)m_geometry.geometry_type))
	{
		*point = m_light->origin;
		do
		{
			direction->i = _real_random_range(get_random_seed_address(), "lightmap-point-light", THIS_FILE, 635, -1.0f, 1.0f);
			direction->j = _real_random_range(get_random_seed_address(), "lightmap-point-light", THIS_FILE, 636, -1.0f, 1.0f);
			direction->k = _real_random_range(get_random_seed_address(), "lightmap-point-light", THIS_FILE, 637, -1.0f, 1.0f);
		}
		while (magnitude_squared3d(direction) > 1.0f);
		normalize3d(direction);
	}
	else
	{
		real u = _real_random(get_random_seed_address(), "lightmap-frustum", THIS_FILE, 645);
		real v = _real_random(get_random_seed_address(), "lightmap-frustum", THIS_FILE, 646);
		bitmap_data const *bitmap = NULL;
		real aspect_ratio = 1.0f; // never read
		real_vector3d unit_skew_vector;
		real near_distance = 0.0f;
		real near_width = m_geometry.intermediate.frustum.size.i;
		real near_height = m_geometry.intermediate.frustum.size.j;
		real cutoff_distance = m_geometry.frustum.cutoff_distance;
		real cutoff_width = m_geometry.intermediate.frustum.projection.i * 2.0f * m_geometry.frustum.cutoff_distance + m_geometry.intermediate.frustum.size.i;
		real cutoff_height = m_geometry.intermediate.frustum.inverse_aspect * cutoff_width;
		real_point3d near_v;
		real_point3d cutoff_v;

		if (m_definition->gel.map.index != NONE)
		{
			unsigned long pixel;
			real_rgb_color gamma_gel_color;
			real_point2d gel_point;

			bitmap = TAG_BLOCK_GET_ELEMENT(&_assert_return(bitmap_group_get(m_definition->gel.map.index), "((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((m_definition->gel.map.index))))", THIS_FILE, 665)->bitmaps, 0, bitmap_data const);
			aspect_ratio = (real)bitmap->width / bitmap->height;
			set_real_point2d(&gel_point, (bitmap->width - 1) * u / bitmap->width, (bitmap->height - 1) * v / bitmap->height);
			pixel = bitmap_2d_get_pixel(bitmap, &gel_point, 1.0f);
			pixel32_to_real_rgb_color(pixel, &gamma_gel_color);
			color_degamma(&gamma_gel_color, &tint_color);
		}

		/* from a point of the near rectangle to the same point of the far one */
		unit_skew_vector = m_geometry.intermediate.frustum.skew;
		normalize3d(&unit_skew_vector);

		real horizontal_offset = u - 0.5f;
		real vertical_offset = v - 0.5f;

		point_from_line3d(&m_light->state.position, &unit_skew_vector, near_distance, &near_v);
		point_from_line3d(&m_light->state.position, &unit_skew_vector, cutoff_distance, &cutoff_v);
		point_from_line3d(&near_v, &m_geometry.intermediate.basis_right, horizontal_offset * near_width, &near_v);
		point_from_line3d(&cutoff_v, &m_geometry.intermediate.basis_right, horizontal_offset * cutoff_width, &cutoff_v);
		point_from_line3d(&near_v, &m_light->state.up, vertical_offset * near_height, &near_v);
		point_from_line3d(&cutoff_v, &m_light->state.up, vertical_offset * cutoff_height, &cutoff_v);
		*point = near_v;
		vector_from_points3d(&near_v, &cutoff_v, direction);
		normalize3d(direction);
	}

	*power = m_photon_power;
	tint_radiance(&tint_color, power);
	probability = normalize_photon_power(power);
	result = lightmap_roulette(probability);

	return result;
}

void c_surface_lightmap_light::get_color(real_point2d const *texcoord, real_linear_rgb_color *color) const
{
	if (m_bitmap)
	{
		unsigned long pixel = bitmap_2d_get_pixel(m_bitmap, texcoord, 1.0f);

		if (m_use_color)
		{
			real intensity = ((pixel >> 16) & 0xFF) / 255.0f;

			color->red = intensity * m_color.red;
			color->green = intensity * m_color.green;
			color->blue = intensity * m_color.blue;
		}
		else
		{
			real_rgb_color gamma_tint_color;

			pixel32_to_real_rgb_color(pixel, &gamma_tint_color);
			color_degamma(&gamma_tint_color, color);
		}
	}
	else
	{
		if (m_use_color)
		{
			*color = m_color;
		}
		else
		{
			color->red = color->green = color->blue = 1.0f;
		}
	}
}

void c_surface_lightmap_light::add_to_error_report(long light_index, real power)
{
	char buff[800];
	long report_index;
	real_argb_color temp_color;
	long triangle_index;
	long triangle_count;

	sprintf_s(buff, sizeof(buff), "surface lights (%3.3f)", power);
	report_index = match_report_silent(THIS_FILE, 766)(global_lightmap_control.error_report, buff, "surface light %d (3.3f)", light_index);
	global_lightmap_control.error_report->set_report_flags(report_index, FLAG(2) | FLAG(3));
	render_debug_unique_color(light_index, &temp_color);

	triangle_count = m_triangles.size();
	for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		s_lightmap_light_triangle const *triangle = &m_triangles[triangle_index];

		global_lightmap_control.error_report->add_triangle_outline(report_index, &m_vertices[triangle->vertex_indices[0]].position, &m_vertices[triangle->vertex_indices[1]].position, &m_vertices[triangle->vertex_indices[2]].position, &temp_color);
		for (long corner = 0; corner < 3; corner++)
		{
			/* always the first vertex, as the original does it */
			global_lightmap_control.error_report->add_vector(report_index, &m_vertices[triangle->vertex_indices[0]].position, &m_vertices[triangle->vertex_indices[0]].normal, 0.1f, &temp_color);
		}
	}
}

void c_surface_lightmap_light::prt_radiance_along_ray(s_nu_grid_ray const *ray, s_nu_grid_hit const *hit, real_rgb_radiance *radiance)
{
	real_vector3d origin_to_hit;
	real distance;

	radiance->red = radiance->green = radiance->blue = 0.0f;
	vector_from_points3d(&ray->position, &hit->position, &origin_to_hit);
	distance = magnitude3d(&origin_to_hit);
	if (point_to_line_distance3d(&m_center, &ray->position, &origin_to_hit) < m_bounding_radius)
	{
		long triangle_count = m_triangles.size();

		for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			real u;
			real v;
			real t;
			s_lightmap_light_triangle const *triangle = &m_triangles[triangle_index];

			if (vector_intersects_triangle3d(&ray->position, &origin_to_hit, &m_vertices[triangle->vertex_indices[0]].position, &m_vertices[triangle->vertex_indices[1]].position, &m_vertices[triangle->vertex_indices[2]].position, &t, &u, &v))
			{
				real_point2d texcoord;
				real_vector3d normal;
				real_linear_rgb_color tint_color;
				real_vector3d inverse_normalized_direction;
				real_rgb_radiance sample_radiance;

				shade_point2d(&m_vertices[triangle->vertex_indices[0]].texcoord, &m_vertices[triangle->vertex_indices[1]].texcoord, &m_vertices[triangle->vertex_indices[2]].texcoord, u, v, &texcoord);
				shade_vector3d(&m_vertices[triangle->vertex_indices[0]].normal, &m_vertices[triangle->vertex_indices[1]].normal, &m_vertices[triangle->vertex_indices[2]].normal, u, v, &normal);
				negate_vector3d(&origin_to_hit, &inverse_normalized_direction);
				normalize3d(&inverse_normalized_direction);

				real cosine = 1.0f;
				real light_cosine = PIN(dot_product3d(&inverse_normalized_direction, &normal), 0.0f, 1.0f);
				real scale = get_attenuation(distance) * global_lightmap_control.surface_light_scale * m_area * (cosine * light_cosine) / (_pi * distance * distance);

				get_color(&texcoord, &tint_color);
				sample_radiance.red = m_radiance * scale * tint_color.red;
				sample_radiance.green = m_radiance * scale * tint_color.green;
				sample_radiance.blue = m_radiance * scale * tint_color.blue;
				tint_radiance(&tint_color, &sample_radiance);
				radiance->red += sample_radiance.red;
				radiance->green += sample_radiance.green;
				radiance->blue += sample_radiance.blue;
				break;
			}
		}
	}
}

static void shade_point2d(real_point2d const *v0, real_point2d const *v1, real_point2d const *v2, real s, real t, real_point2d *result)
{
	result->x = shade_scalar(v0->x, v1->x, v2->x, s, t);
	result->y = shade_scalar(v0->y, v1->y, v2->y, s, t);
}

void c_surface_lightmap_light::direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, long unused, real_rgb_radiance *radiance, real_vector3d *incident_direction)
{
	long visible_sample_count = 0;

	radiance->red = radiance->green = radiance->blue = 0.0f;
	*incident_direction = *global_zero_vector3d;
	global_lightmap_statistics.surface_light_test_count += 1.0;

	if (can_see_ray_origin(point, ray_origin) && (!m_planar || plane3d_distance_to_point(&m_plane, point) > k_light_plane_epsilon))
	{
		long const samples_per_hemisphere = 400;
		real emissive_power = PIN(m_emissive_power, 0.5f, 16.0f);
		long sample_count = (long)PIN(approximate_solid_angle(point) / (2.0f * _pi) * samples_per_hemisphere * emissive_power, k_minimum_area_light_sample_count, k_maximum_area_light_sample_count);
		real inverse_sample_count = 1.0f / sample_count;

		for (long sample_index = 0; sample_index < sample_count; sample_index++)
		{
			real_point3d light_point;
			real_vector3d light_normal;
			real_point2d light_texcoord;
			real_vector3d cast_direction;
			real_plane3d world_plane;
			real_plane3d light_plane;
			real surface_offset = k_light_surface_offset;
			s_nu_grid_ray ray_info;
			s_nu_grid_hit hit_info;
			real_linear_rgb_color tint_color;

			stratified_random_point_on_surface(sample_index, sample_count, &light_point, &light_normal, &light_texcoord);
			point_from_line3d(&light_point, &light_normal, surface_offset, &light_point);
			vector_from_points3d(point, &light_point, &cast_direction);
			plane3d_from_point_and_normal(&world_plane, point, geometric_normal);
			plane3d_from_point_and_normal(&light_plane, &light_point, &light_normal);
			lightmap_ray_new(point, &cast_direction, false, false, &ray_info);
			ray_info.any_hit = true;

			if (plane3d_distance_to_point(&world_plane, &light_point) < 0.0f
				|| plane3d_distance_to_point(&light_plane, point) < 0.0f
				|| (global_lightmap_statistics.surface_light_raytest_count += 1.0) == 0.0
				|| lightmap_test_ray_with_transmission(ray_origin, &ray_info, &hit_info, &tint_color))
			{
				/* not lit from there */
			}
			else
			{
				real_vector3d normalized_direction = cast_direction;
				real_vector3d inverse_normalized_direction;
				real distance = normalize3d(&normalized_direction);

				add_vectors3d(&normalized_direction, incident_direction, incident_direction);
				visible_sample_count++;
				if (distance != 0.0f)
				{
					real cosine;
					real light_cosine;
					real scale;
					real_linear_rgb_color light_tint_color;
					real_rgb_radiance sample_radiance;

					negate_vector3d(&normalized_direction, &inverse_normalized_direction);
					cosine = PIN(dot_product3d(&normalized_direction, normal), 0.0f, 1.0f);
					light_cosine = PIN(dot_product3d(&inverse_normalized_direction, &light_normal), 0.0f, 1.0f);
					scale = get_attenuation(distance) * m_area * (cosine * light_cosine) / (_pi * distance * distance);
					get_color(&light_texcoord, &light_tint_color);
					sample_radiance.red = m_radiance * scale * tint_color.red;
					sample_radiance.green = m_radiance * scale * tint_color.green;
					sample_radiance.blue = m_radiance * scale * tint_color.blue;
					tint_radiance(&light_tint_color, &sample_radiance);
					radiance->red += sample_radiance.red * inverse_sample_count;
					radiance->green += sample_radiance.green * inverse_sample_count;
					radiance->blue += sample_radiance.blue * inverse_sample_count;
				}
			}
		}
	}

	if (visible_sample_count)
	{
		normalize3d(incident_direction);
	}
}

real c_surface_lightmap_light::get_attenuation(real distance) const
{
	real attenuation = 1.0f;

	if (m_half_life != 0.0f)
	{
		real const natural_log_of_half = k_natural_log_of_half;

		attenuation = exp(natural_log_of_half * distance / m_half_life);
	}

	return attenuation;
}

/* The average of what the bitmap leaves of white light. */
real c_surface_lightmap_light::compute_luminance()
{
	long const sample_count = k_luminance_sample_count;
	long sample_index;
	real luminance = 0.0f;

	for (sample_index = 0; sample_index < sample_count; sample_index++)
	{
		real_point3d point;
		real_vector3d normal;
		real_point2d texcoord;
		real_linear_rgb_color tint_color;
		real_rgb_radiance sample_power;

		sample_power.red = sample_power.green = sample_power.blue = 1.0f;
		stratified_random_point_on_surface(sample_index, sample_count, &point, &normal, &texcoord);
		get_color(&texcoord, &tint_color);
		tint_radiance(&tint_color, &sample_power);
		luminance += normalize_photon_power(&sample_power);
	}

	return luminance / sample_count;
}

bool c_surface_lightmap_light::get_random_cast_info(real_point3d *point, real_vector3d *direction, real_rgb_radiance *power)
{
	bool result = true;
	real surface_offset = k_light_surface_offset;
	real_vector3d cast_normal;
	real_point2d cast_texcoord;
	real probability;
	real_linear_rgb_color tint_color;

	stratified_random_point_on_surface(0, 1, point, &cast_normal, &cast_texcoord);
	random_diffuse_vector(&cast_normal, direction);
	point_from_line3d(point, &cast_normal, surface_offset, point);
	power->red = 1.0f;
	power->green = 1.0f;
	power->blue = 1.0f;
	get_color(&cast_texcoord, &tint_color);
	tint_radiance(&tint_color, power);
	probability = normalize_photon_power(power);
	result = lightmap_roulette(probability);

	return result;
}

void c_surface_lightmap_light::begin_glowing_material(long emissive_map_index, real emissive_power, real_linear_rgb_color const *color, real half_life)
{
	m_casts_direct_light = true;
	m_casts_indirect_light = true;
	m_area = 0.0f;
	m_bitmap = NULL;
	m_vertex_indices.resize(k_maximum_area_light_vertex_count, NONE);
	m_emissive_power = emissive_power;
	m_color = *color;
	m_use_color = true;
	m_half_life = half_life;
	if (emissive_map_index != NONE)
	{
		bitmap_group const *bitmap_group = bitmap_group_get(emissive_map_index);

		if (bitmap_group->bitmaps.count > 0)
		{
			bitmap_data const *bitmap = bitmap_group_try_and_get_bitmap(emissive_map_index, 0);

			if (bitmap->type == _bitmap_type_2d)
			{
				m_bitmap = bitmap;
			}
		}
	}
}

void c_surface_lightmap_light::add_vertex(long vertex_index, real_point3d const *position, real_vector3d const *normal, real_point2d const *texcoord)
{
	s_lightmap_light_vertex vertex;

	vertex.position = *position;
	vertex.normal = *normal;
	vertex.texcoord = *texcoord;
	m_vertex_indices[vertex_index] = m_vertices.size();
	m_vertices.push_back(vertex);
}

void c_surface_lightmap_light::add_triangle(long unused, long index0, long index1, long index2)
{
	s_lightmap_light_triangle triangle;
	real_vector3d edge01;
	real_vector3d edge02;
	real_vector3d cross;

	index0 = m_vertex_indices[index0];
	index1 = m_vertex_indices[index1];
	index2 = m_vertex_indices[index2];

	match_assert(THIS_FILE, 1138, index0!=NONE);
	match_assert(THIS_FILE, 1139, index1!=NONE);
	match_assert(THIS_FILE, 1140, index2!=NONE);

	triangle.vertex_indices[0] = index0;
	triangle.vertex_indices[1] = index1;
	triangle.vertex_indices[2] = index2;
	vector_from_points3d(&m_vertices[index0].position, &m_vertices[index1].position, &edge01);
	vector_from_points3d(&m_vertices[index0].position, &m_vertices[index2].position, &edge02);
	cross_product3d(&edge01, &edge02, &cross);
	triangle.area = magnitude3d(&cross) / 2.0f;
	m_area += triangle.area;
	m_triangles.push_back(triangle);
}

/* Returns false if the surface gives no light. */
bool c_surface_lightmap_light::end_glowing_material()
{
	long triangle_count = m_triangles.size();

	if (m_area < k_light_plane_epsilon)
	{
		return false;
	}

	for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		s_lightmap_light_triangle *triangle = &m_triangles[triangle_index];

		triangle->probability = triangle->area / m_area;
		if (triangle_index > 0)
		{
			triangle->cumulative_probability = triangle->probability + m_triangles[triangle_index - 1].cumulative_probability;
		}
		else
		{
			triangle->cumulative_probability = triangle->probability;
		}
	}

	m_radiance = get_radiance_per_emissive_power() * m_emissive_power;
	m_power = 1.0f * m_radiance * m_area;

	if (false)
	{
		match_report_silent(THIS_FILE, 1191)(global_lightmap_control.error_report, "light generation", "added a glowy light with %d triangles\n", triangle_count);
	}

	{
		real_rectangle3d material_box = *global_null_rectangle3d;
		long vertex_count = m_vertices.size();
		long vertex_index;
		real_point3d min;
		real_point3d max;

		for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
		{
			real_rectangle3d_enclose_point(&material_box, &m_vertices[vertex_index].position);
		}
		set_real_point3d(&min, material_box.x0, material_box.y0, material_box.z0);
		set_real_point3d(&max, material_box.x1, material_box.y1, material_box.z1);
		set_real_point3d(&m_center, (material_box.x0 + material_box.x1) / 2.0f, (material_box.y0 + material_box.y1) / 2.0f, (material_box.z0 + material_box.z1) / 2.0f);
		m_bounding_radius = distance3d(&min, &max) / 2.0f;
	}

	m_luminance = compute_luminance();

	{
		s_lightmap_light_triangle const *triangle = &m_triangles[0];
		long vertex_count = m_vertices.size();

		m_planar = true;
		plane3d_from_points(&m_plane, &m_vertices[triangle->vertex_indices[0]].position, &m_vertices[triangle->vertex_indices[1]].position, &m_vertices[triangle->vertex_indices[2]].position);
		for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
		{
			real const tolerance = 0.001f;

			if (fabs(plane3d_distance_to_point(&m_plane, &m_vertices[vertex_index].position)) > tolerance)
			{
				m_planar = false;
				break;
			}
		}
	}

	return m_luminance > 0.0f;
}

/* Returns false if no light comes through this region of the sky. */
bool c_sun_lightmap_light::submit_sky_sun(long sky_region_index, real_vector3d const *direction, real_rgb_radiance const *radiance, real angular_radius, bool casts_direct_light, bool casts_indirect_light)
{
	collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1252, global_structure_bsp_get())->collision_bsp, 0, collision_bsp const);
	real_vector3d sun_vector = *direction;
	real quad_area;
	bool success = false;

	quad_area = photon_quad_from_vector(sky_region_index, &sun_vector, m_quad);
	if (quad_area > 0.0f)
	{
		m_radiance = *radiance;
		m_casts_direct_light = casts_direct_light;
		m_casts_indirect_light = casts_indirect_light;
		m_direction = sun_vector;
		m_angular_radius = angular_radius;
		m_sky_region_index = sky_region_index;
		csmemset(m_sky_relevance_bitvector, 0, sizeof(m_sky_relevance_bitvector));
		m_area = compute_relevant_area() * quad_area;
		m_photon_power = m_radiance;

		real photon_power = normalize_photon_power(&m_photon_power);

		photon_power /= global_lightmap_control.global_diffuse_reflection;
		m_power = m_area * photon_power;

		long const samples_per_half_circle = 5000;

		m_sample_count = (long)PIN(m_angular_radius / _pi * samples_per_half_circle, (double)k_minimum_sun_sample_count, (double)samples_per_half_circle);
		if (m_area > k_light_plane_epsilon)
		{
			success = true;
		}
	}

	m_luminance = c_giant_quad_lightmap_light::compute_luminance();

	return success;
}

void c_sun_lightmap_light::prt_radiance_along_ray(s_nu_grid_ray const *ray, s_nu_grid_hit const *hit, real_rgb_radiance *radiance)
{
	real_vector3d negated_sun_direction;
	real_vector3d direction = ray->direction;

	radiance->red = radiance->green = radiance->blue = 0.0f;
	if (hit->type == _nu_grid_hit_type_sky)
	{
		c_lightmap_geometry *geometry = lightmap_hit_get_geometry(hit);

		if (geometry)
		{
			long sky_region_index = geometry->m_triangles[hit->triangle_index].m_sky_region_index;

			if (sky_region_index == m_sky_region_index)
			{
				real cosine;

				negate_vector3d(&m_direction, &negated_sun_direction);
				normalize3d(&direction);
				cosine = dot_product3d(&negated_sun_direction, &direction);
				if (acos(cosine) < m_angular_radius)
				{
					real scale = global_lightmap_control.sun_scale;
					real_xyz_radiance sky_radiance_xyz;

					rgb_radiance_to_xyz(&m_radiance, &sky_radiance_xyz);
					scale_xyz_radiance(&sky_radiance_xyz, scale);
					xyz_radiance_to_rgb(&sky_radiance_xyz, radiance);
				}
			}
		}
	}
}

void c_surface_lightmap_light::stratified_random_point_on_surface(long sample_index, long sample_count, real_point3d *point, real_vector3d *normal, real_point2d *texcoord)
{
	long triangle_count = m_triangles.size();
	long triangle_index = 0;
	real probability = real_random_stratified(sample_index, sample_count);
	real u;
	real v;

	while (probability > m_triangles[triangle_index].cumulative_probability && triangle_index < triangle_count - 1)
	{
		triangle_index++;
	}

	do
	{
		u = _real_random(get_random_seed_address(), "lightmap-surface", THIS_FILE, 1375);
		v = _real_random(get_random_seed_address(), "lightmap-surface", THIS_FILE, 1376);
	}
	while (u + v >= 1.0f);

	shade_vector3d(
		(real_vector3d const *)&m_vertices[m_triangles[triangle_index].vertex_indices[0]].position,
		(real_vector3d const *)&m_vertices[m_triangles[triangle_index].vertex_indices[1]].position,
		(real_vector3d const *)&m_vertices[m_triangles[triangle_index].vertex_indices[2]].position,
		u,
		v,
		(real_vector3d *)point);
	shade_vector3d(
		&m_vertices[m_triangles[triangle_index].vertex_indices[0]].normal,
		&m_vertices[m_triangles[triangle_index].vertex_indices[1]].normal,
		&m_vertices[m_triangles[triangle_index].vertex_indices[2]].normal,
		u,
		v,
		normal);

	shade_point2d(
		&m_vertices[m_triangles[triangle_index].vertex_indices[0]].texcoord,
		&m_vertices[m_triangles[triangle_index].vertex_indices[1]].texcoord,
		&m_vertices[m_triangles[triangle_index].vertex_indices[2]].texcoord,
		u,
		v,
		texcoord);
}

real c_surface_lightmap_light::approximate_solid_angle(real_point3d const *point) const
{
	real solid_angle = 0.0f;
	real distance = distance3d(point, &m_center);
	real radius = m_bounding_radius;
	real angle = atan2(radius, distance);

	solid_angle = 8.0f * _pi * angle * angle;

	return solid_angle;
}

void c_giant_quad_lightmap_light::mark_sky_relevance(long u_index, long v_index)
{
	match_assert(THIS_FILE, 1425, u_index>=0 && u_index<m_u_sample_count);
	match_assert(THIS_FILE, 1426, v_index>=0 && v_index<m_v_sample_count);

	for (long v = v_index - 1; v < v_index + 2; v++)
	{
		if (v >= 0 && v < m_v_sample_count)
		{
			for (long u = u_index - 1; u < u_index + 2; u++)
			{
				if (u >= 0 && u < m_u_sample_count)
				{
					BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1438, m_sky_relevance_bitvector), v * m_u_sample_count + u, true);
				}
			}
		}
	}
}

void c_giant_quad_lightmap_light::add_to_error_report(long light_index, real power)
{
	bool unused = false; // never read

	if (false)
	{
		long report_index = match_report_silent(THIS_FILE, 1456)(global_lightmap_control.error_report, "giant quad lights", "giant quad light %d", light_index);
		real_argb_color temp_color;
		real_point3d reordered_vertices[4];

		render_debug_unique_color(light_index, &temp_color);
		reordered_vertices[0] = m_quad[0];
		reordered_vertices[1] = m_quad[2];
		reordered_vertices[2] = m_quad[3];
		reordered_vertices[3] = m_quad[1];
		global_lightmap_control.error_report->add_polygon_outline(report_index, reordered_vertices, 4, &temp_color);
	}
}

void c_giant_quad_lightmap_light::print_relevance()
{
	wprintf(c_string_resource(3845).c_str());
	for (long v_index = 0; v_index < m_v_sample_count; v_index++)
	{
		for (long u_index = 0; u_index < m_u_sample_count; u_index++)
		{
			wprintf(c_string_resource(3846).c_str(), test_sky_relevance(u_index, v_index) != 0);
		}
		wprintf(c_string_resource(2870).c_str());
	}
	wprintf(c_string_resource(3845).c_str());
}

bool c_giant_quad_lightmap_light::test_sky_relevance(long u_index, long v_index)
{
	match_assert(THIS_FILE, 1510, u_index>=0 && u_index<m_u_sample_count);
	match_assert(THIS_FILE, 1511, v_index>=0 && v_index<m_v_sample_count);

	return BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1513, m_sky_relevance_bitvector), v_index * m_u_sample_count + u_index);
}

long c_giant_quad_lightmap_light::count_relevant_samples()
{
	long relevant_sample_count = 0;

	for (long v_index = 0; v_index < m_v_sample_count; v_index++)
	{
		long u_index;
		long row_sample_count = 0;

		for (u_index = 0; u_index < m_u_sample_count; u_index++)
		{
			if (test_sky_relevance(u_index, v_index))
			{
				relevant_sample_count++;
				row_sample_count++;
			}
		}
		m_relevant_sample_counts[v_index] = (word)row_sample_count;
	}
	m_relevant_sample_count = (word)relevant_sample_count;

	return relevant_sample_count;
}

/* Finds the part of the quad from which light reaches the level. */
real c_giant_quad_lightmap_light::compute_relevant_area()
{
	real relevant_area;
	long v_index;

	csmemset(m_relevant_sample_counts, 0, sizeof(m_relevant_sample_counts));

	real const samples_per_world_unit = 0.5f;
	real u_length = distance3d(&m_quad[0], &m_quad[2]);
	real v_length = distance3d(&m_quad[0], &m_quad[1]);
	real u_sample_count = u_length * samples_per_world_unit;
	real v_sample_count = v_length * samples_per_world_unit;

	m_u_sample_count = PIN((long)u_sample_count, 1, k_maximum_giant_quad_light_sample_count);
	m_v_sample_count = PIN((long)v_sample_count, 1, k_maximum_giant_quad_light_sample_count);

	for (v_index = 0; v_index < m_v_sample_count; v_index++)
	{
		for (long u_index = 0; u_index < m_u_sample_count; u_index++)
		{
			long test_index;
			bool relevance_unknown = true;

			for (test_index = 0; test_index < k_giant_quad_light_relevance_test_count; test_index++)
			{
				real_point3d cast_point;
				s_nu_grid_ray ray_info;
				s_nu_grid_hit hit_info;

				random_point_on_quad(u_index, v_index, m_u_sample_count, m_v_sample_count, &cast_point);
				lightmap_ray_new(&cast_point, &m_direction, true, true, &ray_info);
				if (lightmap_test_ray(NULL, &ray_info, &hit_info)
					&& dot_product3d(&hit_info.geometric_normal, &m_direction) < 0.0f
					&& !lightmap_hit_dislikes_photons(&hit_info)
					&& relevance_unknown)
				{
					mark_sky_relevance(u_index, v_index);
					relevance_unknown = false;
				}
			}
		}
	}

	relevant_area = (real)count_relevant_samples() / (m_u_sample_count * m_v_sample_count);
	if (false)
	{
		match_report_silent(THIS_FILE, 1602)(global_lightmap_control.error_report, "light generation", "sky quad relevant area was %f\n", relevant_area);
	}

	return relevant_area;
}

real c_giant_quad_lightmap_light::compute_luminance() const
{
	real_rgb_radiance sky_radiance = m_photon_power;

	return normalize_photon_power(&sky_radiance);
}

bool c_giant_quad_lightmap_light::get_random_cast_info(real_point3d *point, real_vector3d *direction, real_rgb_radiance *power)
{
	bool success = true;
	real probability;
	long u_index;
	long v_index;
	long unused = 0; // never read
	long sample = _random_range(get_random_seed_address(), "quad-get-cast-info", THIS_FILE, 1634, 0, m_relevant_sample_count);
	real_point3d initial_cast_point;
	s_nu_grid_ray ray_info;
	s_nu_grid_hit hit_info;

	for (v_index = 0; v_index < m_v_sample_count; v_index++)
	{
		if (m_relevant_sample_counts[v_index] > sample)
		{
			break;
		}
		sample -= m_relevant_sample_counts[v_index];
	}

	for (u_index = 0; u_index < m_u_sample_count; u_index++)
	{
		if (test_sky_relevance(u_index, v_index) && sample-- == 0)
		{
			break;
		}
	}

	random_point_on_quad(u_index, v_index, m_u_sample_count, m_v_sample_count, &initial_cast_point);

	/* the photons begin where the light comes through the sky */
	lightmap_sky_ray_new(&initial_cast_point, &m_direction, m_sky_region_index, &ray_info);
	if (lightmap_test_ray(NULL, &ray_info, &hit_info))
	{
		*point = hit_info.position;
	}
	else
	{
		success = false;
	}

	*power = m_photon_power;
	*direction = m_direction;
	probability = normalize_photon_power(power);
	success = success && lightmap_roulette(probability);

	return success;
}

void c_giant_quad_lightmap_light::random_point_on_quad(long u_index, long v_index, long u_count, long v_count, real_point3d *point) const
{
	real u = real_random_stratified(u_index, u_count);
	real v = real_random_stratified(v_index, v_count);

	shade_vector3d((real_vector3d const *)&m_quad[0], (real_vector3d const *)&m_quad[2], (real_vector3d const *)&m_quad[1], u, v, (real_vector3d *)point);
}

void c_sky_lightmap_light::direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, long unused, real_rgb_radiance *radiance, real_vector3d *incident_direction)
{
	match_vassert(THIS_FILE, 1724, false, "sky lights never cast direct illumination");
}

void c_sky_lightmap_light::prt_radiance_along_ray(s_nu_grid_ray const *ray, s_nu_grid_hit const *hit, real_rgb_radiance *radiance)
{
	radiance->red = radiance->green = radiance->blue = 0.0f;
}

bool c_sky_lightmap_light::submit_sky(long sky_region_index, real_vector3d const *direction, real_rgb_radiance const *radiance, real solid_angle)
{
	bool success = false;
	real quad_area = photon_quad_from_vector(sky_region_index, direction, m_quad);

	if (quad_area > 0.0f)
	{
		real photon_power;
		real relevant_area;

		if (global_lightmap_control.store_direct_photons)
		{
			m_casts_direct_light = true;
		}
		else
		{
			m_casts_direct_light = false;
		}
		m_casts_indirect_light = true;
		m_direction = *direction;
		m_radiance = *radiance;
		m_area = quad_area;
		m_sky_region_index = sky_region_index;
		m_photon_power = m_radiance;
		photon_power = normalize_photon_power(&m_photon_power);
		m_power = photon_power * solid_angle * m_area;
		csmemset(m_sky_relevance_bitvector, 0, sizeof(m_sky_relevance_bitvector));
		relevant_area = compute_relevant_area();
		if (!valid_real(relevant_area))
		{
			error(_error_log, c_string_resource(3847).c_str());
			success = false;
		}
		else if (relevant_area <= 0.01f)
		{
			if (false)
			{
				match_report_silent(THIS_FILE, 1791)(global_lightmap_control.error_report, "light generation", "sky light didn't touch enough structure and was discarded\n");
			}
			success = false;
		}
		else
		{
			m_area *= relevant_area;
			m_power *= relevant_area;
			success = true;
		}
	}

	m_luminance = c_giant_quad_lightmap_light::compute_luminance();

	return success;
}

void c_sun_lightmap_light::direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, long unused, real_rgb_radiance *radiance, real_vector3d *incident_direction)
{
	long visible_sample_count;

	radiance->red = radiance->green = radiance->blue = 0.0f;
	*incident_direction = *global_zero_vector3d;
	visible_sample_count = 0;
	if (can_see_ray_origin(point, ray_origin))
	{
		real_vector3d negated_sun_direction;
		long sample_index;
		long sample_count = m_sample_count;
		real inverse_sample_count = 1.0f / sample_count;

		negate_vector3d(&m_direction, &negated_sun_direction);
		global_lightmap_statistics.sun_test_count += 1.0;
		for (sample_index = 0; sample_index < sample_count; sample_index++)
		{
			s_nu_grid_ray ray_info;
			s_nu_grid_hit hit_info;
			real_linear_rgb_color tint_color;
			real_vector3d jittered_negated_sun_direction;

			jittered_vector_in_cone(&negated_sun_direction, m_angular_radius, &jittered_negated_sun_direction);
			lightmap_ray_new(point, &jittered_negated_sun_direction, true, false, &ray_info);
			if (dot_product3d(&jittered_negated_sun_direction, geometric_normal) < 0.0f)
			{
				/* not lit from there */
			}
			else
			{
				global_lightmap_statistics.sun_raytest_count += 1.0;
				if (global_lightmap_statistics.sun_raytest_count && lightmap_test_ray_with_transmission(ray_origin, &ray_info, &hit_info, &tint_color))
				{
					if (hit_info.type != _nu_grid_hit_type_sky)
					{
						/* not lit from there */
					}
					else
					{
						real_vector3d normalized_direction = jittered_negated_sun_direction;
						real cosine;
						real scale;

						normalize3d(&normalized_direction);
						cosine = PIN(dot_product3d(&jittered_negated_sun_direction, normal), 0.0f, 1.0f);
						scale = cosine / m_area;
						add_vectors3d(&jittered_negated_sun_direction, incident_direction, incident_direction);
						visible_sample_count++;
						radiance->red += inverse_sample_count * m_power * scale * m_photon_power.red * tint_color.red;
						radiance->green += inverse_sample_count * m_power * scale * m_photon_power.green * tint_color.green;
						radiance->blue += inverse_sample_count * m_power * scale * m_photon_power.blue * tint_color.blue;
					}
				}
			}
		}
	}

	if (visible_sample_count)
	{
		normalize3d(incident_direction);
	}
}

void c_lightmap_light_glowing_surface_builder::begin_glowing_material(long emissive_map_index, real emissive_power, real_linear_rgb_color const *color, real half_life)
{
	m_vertex_indices.resize(k_maximum_area_light_vertex_count, NONE);
	m_emissive_map_index = emissive_map_index;
	m_emissive_power = emissive_power;
	m_color = *color;
	m_half_life = half_life;
}

void c_lightmap_light_glowing_surface_builder::add_vertex(long vertex_index, real_point3d const *position, real_vector3d const *normal, real_point2d const *texcoord)
{
	if (m_vertex_indices[vertex_index] == NONE)
	{
		s_lightmap_light_vertex vertex;

		vertex.position = *position;
		vertex.normal = *normal;
		vertex.texcoord = *texcoord;
		m_vertex_indices[vertex_index] = m_vertices.size();
		m_vertices.push_back(vertex);
	}
}

void c_lightmap_light_glowing_surface_builder::add_triangle(long unused, long index0, long index1, long index2)
{
	s_lightmap_light_triangle triangle;

	index0 = m_vertex_indices[index0];
	index1 = m_vertex_indices[index1];
	index2 = m_vertex_indices[index2];

	match_assert(THIS_FILE, 1937, index0!=NONE);
	match_assert(THIS_FILE, 1938, index1!=NONE);
	match_assert(THIS_FILE, 1939, index2!=NONE);

	triangle.vertex_indices[0] = index0;
	triangle.vertex_indices[1] = index1;
	triangle.vertex_indices[2] = index2;
	m_triangles.push_back(triangle);
}

void c_lightmap_light_glowing_surface_builder::end_glowing_material()
{
}

/* Every group of triangles that are connected by their vertices becomes a light. */
void c_lightmap_light_glowing_surface_builder::build_lights(bool checkerboard)
{
	long triangle_count = m_triangles.size();
	long vertex_count = m_vertices.size();
	std::vector<bool, c_lightmap_allocator<bool> > visited_triangles(triangle_count, false);

	while (true)
	{
		std::vector<bool, c_lightmap_allocator<bool> > touched_vertices(vertex_count, false);
		std::vector<long, c_lightmap_allocator<long> > material_triangles;
		long start_triangle_index;

		for (start_triangle_index = 0; start_triangle_index < triangle_count; start_triangle_index++)
		{
			if (!visited_triangles[start_triangle_index])
			{
				break;
			}
		}

		if (start_triangle_index == m_triangles.size())
		{
			break;
		}

		visited_triangles[start_triangle_index] = true;
		material_triangles.push_back(start_triangle_index);
		touched_vertices[m_triangles[start_triangle_index].vertex_indices[0]] = true;
		touched_vertices[m_triangles[start_triangle_index].vertex_indices[1]] = true;
		touched_vertices[m_triangles[start_triangle_index].vertex_indices[2]] = true;

		while (true)
		{
			long triangle_index;
			bool found_triangle = false;

			for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
			{
				if (!visited_triangles[triangle_index])
				{
					s_lightmap_light_triangle const *triangle = &m_triangles[triangle_index];

					if (touched_vertices[triangle->vertex_indices[0]] || touched_vertices[triangle->vertex_indices[1]] || touched_vertices[triangle->vertex_indices[2]])
					{
						touched_vertices[triangle->vertex_indices[0]] = true;
						touched_vertices[triangle->vertex_indices[1]] = true;
						touched_vertices[triangle->vertex_indices[2]] = true;
						material_triangles.push_back(triangle_index);
						visited_triangles[triangle_index] = true;
						found_triangle = true;
					}
				}
			}

			if (!found_triangle)
			{
				break;
			}
		}

		c_surface_lightmap_light *light = match_new(THIS_FILE, 2035, c_surface_lightmap_light);
		long vertex_index;
		long light_triangle_num;
		long light_triangle_count = material_triangles.size();

		light->m_checkerboard = checkerboard;
		light->begin_glowing_material(m_emissive_map_index, m_emissive_power, &m_color, m_half_life);
		for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
		{
			if (touched_vertices[vertex_index])
			{
				light->add_vertex(vertex_index, &m_vertices[vertex_index].position, &m_vertices[vertex_index].normal, &m_vertices[vertex_index].texcoord);
			}
		}
		for (light_triangle_num = 0; light_triangle_num < light_triangle_count; light_triangle_num++)
		{
			long triangle_index = material_triangles[light_triangle_num];

			light->add_triangle(NONE, m_triangles[triangle_index].vertex_indices[0], m_triangles[triangle_index].vertex_indices[1], m_triangles[triangle_index].vertex_indices[2]);
		}

		if (light->end_glowing_material())
		{
			lightmap_add_light(light);
		}
		else
		{
			match_delete(THIS_FILE, 2077, light);
		}
	}
}

/* Returns the area of the quad, and zero if the region has no triangles. */
static real photon_quad_from_vector(long sky_region_index, real_vector3d const *direction, real_point3d *quad)
{
	c_lightmap_geometry *geometry = global_lightmap_control.world_proxy->m_structure_proxy->m_parameterized_geometry->m_intermediate_geometry;
	real_matrix3x3 basis;
	real_rectangle3d basis_level_bounds = *global_null_rectangle3d;
	real area = 0.0f;
	long sky_triangle_count = 0;
	long triangle_count = geometry->m_triangles.size();

	csmemset(quad, 0, 4 * sizeof(real_point3d));
	compute_basis_from_normal(direction, &basis);
	for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		c_lightmap_triangle const *triangle = &geometry->m_triangles[triangle_index];
		c_lightmap_mesh_triangle const *mesh_triangle = &geometry->m_mesh_triangles[triangle_index];

		if (triangle->m_sky_region_index == sky_region_index)
		{
			sky_triangle_count++;
			for (long corner = 0; corner < k_vertices_per_triangle_count; corner++)
			{
				real_vector3d transformed_point;

				matrix3x3_inverse_transform_vector(&basis, (real_vector3d const *)&geometry->m_vertices[mesh_triangle->m_vertex_indices[corner]].m_position, &transformed_point);
				real_rectangle3d_enclose_point(&basis_level_bounds, (real_point3d const *)&transformed_point);
			}
		}
	}

	if (sky_triangle_count > 0)
	{
		real_point3d basis_relative_quad_corners[4];
		long corner;
		real_vector3d edge_top;
		real_vector3d edge_left;
		real_vector3d cross;

		match_assert(THIS_FILE, 2149, basis_level_bounds.x0<=basis_level_bounds.x1);
		match_assert(THIS_FILE, 2150, basis_level_bounds.y0<=basis_level_bounds.y1);

		set_real_point3d(&basis_relative_quad_corners[0], basis_level_bounds.x0, basis_level_bounds.y0, basis_level_bounds.z0 - 0.5f);
		set_real_point3d(&basis_relative_quad_corners[1], basis_level_bounds.x0, basis_level_bounds.y1, basis_level_bounds.z0 - 0.5f);
		set_real_point3d(&basis_relative_quad_corners[2], basis_level_bounds.x1, basis_level_bounds.y0, basis_level_bounds.z0 - 0.5f);
		set_real_point3d(&basis_relative_quad_corners[3], basis_level_bounds.x1, basis_level_bounds.y1, basis_level_bounds.z0 - 0.5f);
		for (corner = 0; corner < 4; corner++)
		{
			matrix3x3_transform_vector(&basis, (real_vector3d const *)&basis_relative_quad_corners[corner], (real_vector3d *)&quad[corner]);
		}

		vector_from_points3d(&quad[0], &quad[2], &edge_top);
		vector_from_points3d(&quad[0], &quad[1], &edge_left);
		cross_product3d(&edge_top, &edge_left, &cross);
		area = magnitude3d(&cross);
	}

	return area;
}

/* the radiance of a surface whose emissive power is 1 */
static real get_radiance_per_emissive_power()
{
	real radiance = global_lightmap_control.input.white_reference * k_radiance_per_emissive_power;

	return radiance;
}
