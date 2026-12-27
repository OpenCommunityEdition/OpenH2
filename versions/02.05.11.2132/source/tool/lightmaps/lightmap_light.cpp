/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "errors/error_report.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "objects/object_lights.h"
#include "physics/collision_bsp_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_lights.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "tool/lightmaps/lightmap_light.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "lightmaps\\lightmap_light.cpp"

#define SOLID_ANGLE_TO_SAMPLE_COUNT(solid_angle) ((solid_angle) * (100.0f / _pi))

/* ---------- prototypes */

static bool collision_edge_is_sky_edge(collision_bsp *bsp, long edge_index);
static real photon_quad_from_vector(real_vector3d const *vector, real_point3d *quad);

/* ---------- code */

void c_lightmap_light::light_sees_cluster(long cluster_index)
{
	if (cluster_index != NONE)
	{
		BIT_VECTOR_SET_FLAG(m_visible_clusters, cluster_index, true);
	}
}

/* ---------- point lights */

void c_point_light_lightmap_light::light_tint_color_along_vector(real_vector3d const *vector, real_rgb_color *tint_color)
{
	*tint_color = *global_real_rgb_white;

	switch (m_geometry.geometry_type)
	{
		case _light_type_spherical:
			break;

		case _light_type_projective:
		case _light_type_pyramid:
			if (!TEST_FLAG(m_definition->flags, _light_animated_gel_bit))
			{
				real_matrix4x3 matrix;
				real_vector3d local_vector;
				real_vector2d center;

				matrix4x3_from_point_and_vectors(&matrix, &m_light->origin, &m_light->state.forward, &m_light->state.up);
				matrix4x3_inverse_transform_vector(&matrix, vector, &local_vector);

				{
					real_vector3d local_origin;

					vector_from_points3d(&m_light->origin, &m_geometry.intermediate.origin, &local_origin);
					matrix4x3_inverse_transform_vector(&matrix, &local_origin, &local_origin);

					if (local_origin.i < -_real_epsilon)
					{
						center.i = (1.0f / local_origin.i) * local_origin.j;
						center.j = (1.0f / local_origin.i) * local_origin.k;
					}
					else
					{
						center.i = 0.0f;
						center.j = 0.0f;
					}
				}

				if (local_vector.i < -_real_epsilon)
				{
					real_vector2d projected;
					real u;
					real v;

					projected.i = (1.0f / local_vector.i) * local_vector.j - center.i;
					projected.j = (1.0f / local_vector.i) * local_vector.k - center.j;

					if (fabs(projected.i) < m_geometry.intermediate.frustum.projection.i && fabs(projected.j) < m_geometry.intermediate.frustum.projection.j)
					{
						u = (projected.i + m_geometry.intermediate.frustum.projection.i) / (2.0f * m_geometry.intermediate.frustum.projection.i);
						v = (projected.j + m_geometry.intermediate.frustum.projection.j) / (2.0f * m_geometry.intermediate.frustum.projection.j);
					}
					else
					{
						u = 0.0f;
						v = 0.0f;
					}

					u = PIN(u, 0.0f, 1.0f);
					v = PIN(v, 0.0f, 1.0f);

					if (m_definition->gel.map.index != NONE)
					{
						bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(m_definition->gel.map.index)->bitmaps, 0, bitmap_data);
						real_point2d texcoord;
						real_rgb_color color;
						unsigned long pixel;

						pixel = bitmap_2d_get_pixel(bitmap, set_real_point2d(&texcoord, ((real)(bitmap->width - 1)) * u / bitmap->width, ((real)(bitmap->height - 1)) * v / bitmap->height), 1.0f);
						pixel32_to_real_rgb_color(pixel, &color);
						tint_color->red *= color.red;
						tint_color->green *= color.green;
						tint_color->blue *= color.blue;
					}
				}
			}
			break;

		default:
			match_unreachable(THIS_FILE, 176);
			break;
	}
}

void c_point_light_lightmap_light::internal_direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, long cluster_index, bool use_normal, real_rgb_color *radiance)
{
	long sample_cluster_index;

	*radiance = *global_real_rgb_black;
	sample_cluster_index = cluster_index;

	if (sample_cluster_index == NONE)
	{
		sample_cluster_index = robust_cluster_index_at_point(point);
	}

	if (sample_cluster_index != NONE && BIT_VECTOR_TEST_FLAG(m_visible_clusters, sample_cluster_index))
	{
		real_point3d origin = *point;
		real_point3d light_point;

		if (m_geometry.geometry_type == _light_type_projective)
		{
			real t;
			real_vector3d near_vector;

			if (!(plane3d_distance_to_point(&m_near_plane, &origin) > _real_epsilon))
			{
				return;
			}

			vector_from_points3d(&origin, &m_geometry.intermediate.origin, &near_vector);
			t = vector_intersect_plane3d(&origin, &near_vector, &m_near_plane);

			if (!(t > _real_epsilon && t < 1.0f - _real_epsilon))
			{
				return;
			}

			point_from_line3d(&origin, &near_vector, t, &light_point);
		}
		else
		{
			light_point = m_light->state.position;
		}

		{
			real_plane3d plane;
			real_vector3d light_vector;

			vector_from_points3d(&origin, &light_point, &light_vector);
			plane3d_from_point_and_normal(&plane, point, geometric_normal);

			if (plane3d_distance_to_point(&plane, &light_point) > -_real_epsilon)
			{
				real_rgb_color occlusion_color;
				real occlusion;

				if (lightmap_line_of_sight(false, &origin, &light_vector, &occlusion_color, &occlusion))
				{
					real_rgb_color tint_color;
					real scale;

					if (light_type_is_spherical((short)m_geometry.geometry_type))
					{
						real_vector3d direction = light_vector;
						real radius = m_light->bounding_radius * (1.0f / 3.0f);
						real cosine = 1.0f;
						real distance = normalize3d(&direction);

						scale = radius * radius * (4.0f * _pi) / (distance * distance * (4.0f * _pi));

						if (use_normal)
						{
							cosine = PIN(dot_product3d(&direction, normal), 0.0f, 1.0f);
						}

						scale *= cosine;
					}
					else
					{
						real cosine = 1.0f;
						real_matrix4x3 matrix;
						real_vector3d local_vector;
						real_vector3d direction;
						real width;
						real falloff_width;

						matrix4x3_from_point_and_vectors(&matrix, &m_light->origin, &m_light->state.forward, &m_light->state.up);
						vector_from_points3d(point, &m_geometry.intermediate.origin, &direction);
						normalize3d(&direction);

						if (use_normal)
						{
							cosine = PIN(dot_product3d(&direction, normal), 0.0f, 1.0f);
						}

						matrix4x3_inverse_transform_vector(&matrix, &light_vector, &local_vector);
						width = 2.0f * ((m_geometry.intermediate.origin_offset - local_vector.i) * m_geometry.intermediate.frustum.projection.i) + m_geometry.intermediate.frustum.size.i;
						falloff_width = 2.0f * ((m_geometry.frustum.falloff_distance + m_geometry.intermediate.origin_offset) * m_geometry.intermediate.frustum.projection.i) + m_geometry.intermediate.frustum.size.i;
						scale = falloff_width * (falloff_width * m_geometry.intermediate.frustum.inverse_aspect) / (width * (width * m_geometry.intermediate.frustum.inverse_aspect)) * cosine;
					}

					radiance->red += scale * m_radiance.red;
					radiance->green += scale * m_radiance.green;
					radiance->blue += scale * m_radiance.blue;
					light_tint_color_along_vector(&light_vector, &tint_color);
					tint_radiance(&tint_color, radiance);
				}
			}
		}
	}
}

void c_point_light_lightmap_light::dynamic_direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, long cluster_index, real_rgb_color *radiance)
{
	internal_direct_radiance_at_point(point, normal, geometric_normal, cluster_index, false, radiance);
}

void c_point_light_lightmap_light::direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, long cluster_index, real_rgb_color *radiance)
{
	internal_direct_radiance_at_point(point, normal, geometric_normal, cluster_index, true, radiance);
}

bool c_point_light_lightmap_light::submit_scenario_light(long light_index)
{
	point_light const *light = light_get(light_index);
	bool casts_direct_light = false;
	bool casts_dynamic_direct_light = false;
	bool casts_photons = false;
	real_rgb_color color;
	real_rgb_color radiance;
	real area;

	match_assert(THIS_FILE, 358, light);

	m_light = light;
	m_definition = light_definition_get(m_light->definition_index);

	switch (m_definition->radiosity.default_lightmap_setting)
	{
		case _light_default_lightmap_setting_dynamic:
			casts_dynamic_direct_light = true;
			casts_direct_light = false;
			casts_photons = false;
			break;

		case _light_default_lightmap_setting_mixed:
			casts_dynamic_direct_light = true;
			casts_direct_light = false;
			casts_photons = true;
			break;

		case _light_default_lightmap_setting_static:
			casts_dynamic_direct_light = false;
			casts_direct_light = true;
			casts_photons = true;
			break;
	}

	if (light->scenario_light_index != NONE)
	{
		s_scenario_light const *scenario_light = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->lights, light->scenario_light_index, s_scenario_light);

		switch (scenario_light->light.lightmap_type)
		{
			case _scenario_light_lightmap_type_dynamic:
				casts_dynamic_direct_light = true;
				casts_direct_light = false;
				casts_photons = false;
				break;

			case _scenario_light_lightmap_type_mixed:
				casts_dynamic_direct_light = true;
				casts_direct_light = false;
				casts_photons = true;
				break;

			case _scenario_light_lightmap_type_static:
				casts_dynamic_direct_light = false;
				casts_direct_light = true;
				casts_photons = true;
				break;
		}
	}

	if (casts_direct_light || casts_photons || casts_dynamic_direct_light)
	{
		m_casts_dynamic_direct_light = casts_dynamic_direct_light;
		m_casts_direct_light = casts_direct_light;
		m_casts_photons = casts_photons;
		light_get_geometry(light_index, &m_geometry);
		light_build_intermediate_geometry(&m_light->state, m_definition, &m_geometry);

		if (light_type_is_spherical((short)m_geometry.geometry_type))
		{
			real radius = m_light->bounding_radius * (1.0f / 3.0f);

			area = radius * radius * (4.0f * _pi);
		}
		else
		{
			real width = 2.0f * (m_geometry.intermediate.frustum.projection.i * m_geometry.frustum.falloff_distance) + m_geometry.intermediate.frustum.size.i;

			area = width * m_geometry.intermediate.frustum.inverse_aspect * width;

			if (m_geometry.geometry_type == _light_type_projective)
			{
				plane3d_from_point_and_normal(&m_near_plane, &m_light->origin, &m_light->state.forward);
			}
		}

		color = m_definition->color.diffuse_upper_bound;
		color.red *= m_definition->color.brightness_upper_bound;
		color.green *= m_definition->color.brightness_upper_bound;
		color.blue *= m_definition->color.brightness_upper_bound;
		color_to_radiance(&color, &radiance);
		m_radiance.red = radiance.red / global_lightmap_control.global_diffuse_reflection;
		m_radiance.green = radiance.green / global_lightmap_control.global_diffuse_reflection;
		m_radiance.blue = radiance.blue / global_lightmap_control.global_diffuse_reflection;
		m_photon_power = m_radiance;
		m_power = normalize_photon_power(&m_photon_power) * area;

	}

	return casts_direct_light || casts_photons;
}

bool c_point_light_lightmap_light::get_random_cast_info(real_point3d *point, real_vector3d *direction, real_rgb_color *power)
{
	real_rgb_color tint_color = *global_real_rgb_white;
	real survival_probability;
	bool survives;

	if (light_type_is_spherical((short)m_geometry.geometry_type))
	{
		*point = m_light->origin;

		do
		{
			direction->i = real_random_range(-1.0f, 1.0f);
			direction->j = real_random_range(-1.0f, 1.0f);
			direction->k = real_random_range(-1.0f, 1.0f);
		}
		while (magnitude_squared3d(direction) > 1.0f);

		normalize3d(direction);
	}
	else
	{
		real u = real_random();
		real v = real_random();
		real near_width = m_geometry.intermediate.frustum.size.i;
		real near_height = m_geometry.intermediate.frustum.size.j;
		real cutoff_distance = m_geometry.frustum.cutoff_distance;
		real far_width = 2.0f * (m_geometry.intermediate.frustum.projection.i * m_geometry.frustum.cutoff_distance) + m_geometry.intermediate.frustum.size.i;
		real far_height = far_width * m_geometry.intermediate.frustum.inverse_aspect;
		real_vector3d skew;
		real_point3d near_point;
		real_point3d far_point;

		if (m_definition->gel.map.index != NONE)
		{
			bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(m_definition->gel.map.index)->bitmaps, 0, bitmap_data);
			real_point2d texcoord;
			unsigned long pixel;

			pixel = bitmap_2d_get_pixel(bitmap, set_real_point2d(&texcoord, (bitmap->width - 1) * u / bitmap->width, (bitmap->height - 1) * v / bitmap->height), 1.0f);
			pixel32_to_real_rgb_color(pixel, &tint_color);
		}

		skew = m_geometry.intermediate.frustum.skew;
		normalize3d(&skew);
		real centered_u = (u - 0.5f);
		real centered_v = (v - 0.5f);
		point_from_line3d(&m_light->state.position, &skew, 0.0f, &near_point);
		point_from_line3d(&m_light->state.position, &skew, cutoff_distance, &far_point);
		point_from_line3d(&near_point, &m_geometry.intermediate.basis_right, (centered_u * near_width), &near_point);
		point_from_line3d(&far_point, &m_geometry.intermediate.basis_right, centered_u * far_width, &far_point);
		point_from_line3d(&near_point, &m_light->state.up, centered_v * near_height, &near_point);
		point_from_line3d(&far_point, &m_light->state.up, centered_v * far_height, &far_point);
		*point = near_point;
		vector_from_points3d(&near_point, &far_point, direction);
		normalize3d(direction);
	}

	*power = m_photon_power;
	tint_radiance(&tint_color, power);
	survival_probability = normalize_photon_power(power);

	survives = real_random() < survival_probability;

	return survives;
}

/* ---------- glowing surfaces */

void c_surface_lightmap_light::begin_glowing_material(long bitmap_group_index, real power, real_rgb_color *color)
{
	m_casts_direct_light = true;
	m_casts_photons = true;
	m_area = 0.0f;
	m_bitmap = NULL;
	m_vertex_indices.resize(k_lightmap_light_maximum_vertices, NONE);
	m_emissive_power = power;
	m_color = *color;
	m_use_color = true;

	if (bitmap_group_index != NONE)
	{
		if (bitmap_group_get(bitmap_group_index)->bitmaps.count > 0)
		{
			bitmap_data const *bitmap = bitmap_group_try_and_get_bitmap(bitmap_group_index, 0);

			if (bitmap->type == _bitmap_type_2d)
			{
				m_bitmap = bitmap;
			}
		}
	}
}

void c_surface_lightmap_light::add_triangle(long surface_index, long index0, long index1, long index2)
{
	s_lightmap_light_triangle triangle;

	index0 = m_vertex_indices[index0];
	index1 = m_vertex_indices[index1];
	index2 = m_vertex_indices[index2];

	match_assert(THIS_FILE, 789, index0!=NONE);
	match_assert(THIS_FILE, 790, index1!=NONE);
	match_assert(THIS_FILE, 791, index2!=NONE);

	triangle.vertex_indices[0] = index0;
	triangle.vertex_indices[1] = index1;
	triangle.vertex_indices[2] = index2;

	{
		real_vector3d edge0;
		real_vector3d edge1;

		vector_from_points3d(&m_vertices[index0].position, &m_vertices[index1].position, &edge0);
		vector_from_points3d(&m_vertices[index0].position, &m_vertices[index2].position, &edge1);
		triangle.area = 0.5f * cross_product_magnitude3d(&edge0, &edge1);
	}

	m_area += triangle.area;
	m_triangles.push_back(triangle);
}

void c_surface_lightmap_light::end_glowing_material()
{
	long triangle_count = m_triangles.size();
	long vertex_count;
	long triangle_index;
	long vertex_index;
	real_rectangle3d bounds;
	real_point3d minimum;
	real_point3d maximum;

	for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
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

	m_radiance = m_emissive_power * 24.0f;
	m_power = m_radiance * m_area;
	error_report_location(_error_report_type_silent, THIS_FILE, 836)(global_lightmap_control.error_report, "light generation", "added a glowy light with %d triangles\n", triangle_count);

	bounds = *global_null_rectangle3d;
	vertex_count = m_vertices.size();

	for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
	{
		s_lightmap_light_vertex const *vertex = &m_vertices[vertex_index];

		real_rectangle3d_enclose_point(&bounds, &vertex->position);
	}

	set_real_point3d(&minimum, bounds.x0, bounds.y0, bounds.z0);
	set_real_point3d(&maximum, bounds.x1, bounds.y1, bounds.z1);
	set_real_point3d(&m_center, (bounds.x1 + bounds.x0) * 0.5f, (bounds.y1 + bounds.y0) * 0.5f, (bounds.z1 + bounds.z0) * 0.5f);
	m_bounding_radius = distance3d(&minimum, &maximum) * 0.5f;
}

void c_surface_lightmap_light::get_tint_color_from_texcoord(real_point2d const *texcoord, real_rgb_color *tint_color)
{
	if (m_bitmap)
	{
		unsigned long pixel = bitmap_2d_get_pixel(m_bitmap, texcoord, 1.0f);

		if (m_use_color)
		{
			real intensity = ((pixel >> 16) & 0xFF) * (1.0f / 255.0f);

			tint_color->red = intensity * m_color.red;
			tint_color->green = intensity * m_color.green;
			tint_color->blue = intensity * m_color.blue;
		}
		else
		{
			pixel32_to_real_rgb_color(pixel, tint_color);
		}
	}
	else if (m_use_color)
	{
		*tint_color = m_color;
	}
	else
	{
		*tint_color = *global_real_rgb_white;
	}
}

real c_surface_lightmap_light::approximate_solid_angle(real_point3d const *point)
{
	real distance = distance3d(point, &m_center);
	real angle = (real)atan2(m_bounding_radius, distance);

	return angle * angle * (8.0f * _pi);
}

void c_surface_lightmap_light::stratified_random_point_on_surface(long sample_index, long sample_count, real_point3d *point, real_vector3d *normal, real_point2d *texcoord)
{
	long triangle_count = m_triangles.size();
	long triangle_index = 0;
	real probability = real_random_stratified(sample_index, sample_count);
	real s;
	real t;

	while (probability > m_triangles[triangle_index].cumulative_probability && triangle_index < triangle_count - 1)
	{
		triangle_index++;
	}

	do
	{
		s = real_random();
		t = real_random();
	}
	while (s + t >= 1.0f);

	shade_vector3d((real_vector3d const *)&m_vertices[m_triangles[triangle_index].vertex_indices[0]].position,
		(real_vector3d const *)&m_vertices[m_triangles[triangle_index].vertex_indices[1]].position,
		(real_vector3d const *)&m_vertices[m_triangles[triangle_index].vertex_indices[2]].position, s, t, (real_vector3d *)point);
	shade_vector3d(&m_vertices[m_triangles[triangle_index].vertex_indices[0]].normal,
		&m_vertices[m_triangles[triangle_index].vertex_indices[1]].normal,
		&m_vertices[m_triangles[triangle_index].vertex_indices[2]].normal, s, t, normal);
	shade_vector2d((real_vector2d const *)&m_vertices[m_triangles[triangle_index].vertex_indices[0]].texcoord,
		(real_vector2d const *)&m_vertices[m_triangles[triangle_index].vertex_indices[1]].texcoord,
		(real_vector2d const *)&m_vertices[m_triangles[triangle_index].vertex_indices[2]].texcoord, s, t, (real_vector2d *)texcoord);
}

void c_surface_lightmap_light::direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, long cluster_index, real_rgb_color *radiance)
{
	*radiance = *global_real_rgb_black;

	if (cluster_index == NONE)
	{
		cluster_index = robust_cluster_index_at_point(point);
	}

	if (cluster_index != NONE && BIT_VECTOR_TEST_FLAG(m_visible_clusters, cluster_index))
	{
		long sample_count = (long)PIN(SOLID_ANGLE_TO_SAMPLE_COUNT(approximate_solid_angle(point)), 2.0f, 80.0f);
		real sample_scale = 1.0f / sample_count;
		long sample_index;

		for (sample_index = 0; sample_index < sample_count; sample_index++)
		{
			real_point3d origin = *point;
			real_point3d light_point;
			real_vector3d light_normal;
			real_point2d light_texcoord;
			real_vector3d light_vector;
			real_plane3d plane;
			real_plane3d light_plane;

			stratified_random_point_on_surface(sample_index, sample_count, &light_point, &light_normal, &light_texcoord);
			vector_from_points3d(&origin, &light_point, &light_vector);
			plane3d_from_point_and_normal(&plane, point, geometric_normal);
			plane3d_from_point_and_normal(&light_plane, &light_point, &light_normal);

			if (!(plane3d_distance_to_point(&plane, &light_point) < 0.0f || plane3d_distance_to_point(&light_plane, point) < 0.0f))
			{
				real_rgb_color occlusion_color;
				real occlusion;

				if (lightmap_line_of_sight(false, &origin, &light_vector, &occlusion_color, &occlusion))
				{
					real_vector3d direction = light_vector;
					real distance = normalize3d(&direction);
					real_vector3d light_direction;
					real_rgb_color sample_radiance;
					real_rgb_color tint_color;
					real cosine;
					real light_cosine;
					real scale;

					negate_vector3d(&direction, &light_direction);
					cosine = dot_product3d(&direction, normal);
					cosine = PIN(cosine, 0.0f, 1.0f);
					light_cosine = dot_product3d(&light_direction, &light_normal);
					light_cosine = PIN(light_cosine, 0.0f, 1.0f);
					scale = m_area * (light_cosine * cosine) / (distance * distance * _pi);
					get_tint_color_from_texcoord(&light_texcoord, &tint_color);
					sample_radiance.red = scale * m_radiance;
					sample_radiance.green = scale * m_radiance;
					sample_radiance.blue = scale * m_radiance;
					tint_radiance(&tint_color, &sample_radiance);
					radiance->red += sample_radiance.red * sample_scale;
					radiance->green += sample_radiance.green * sample_scale;
					radiance->blue += sample_radiance.blue * sample_scale;
				}
			}
		}
	}
}

bool c_surface_lightmap_light::get_random_cast_info(real_point3d *point, real_vector3d *direction, real_rgb_color *power)
{
	real_vector3d normal;
	real_point2d texcoord;
	real_rgb_color tint_color;
	real survival_probability;
	bool survives;

	stratified_random_point_on_surface(0, 1, point, &normal, &texcoord);
	random_diffuse_vector(&normal, direction);
	power->red = 1.0f;
	power->green = 1.0f;
	power->blue = 1.0f;
	get_tint_color_from_texcoord(&texcoord, &tint_color);
	tint_radiance(&tint_color, power);
	survival_probability = normalize_photon_power(power);

	survives = real_random() < survival_probability;

	return survives;
}

/* ---------- giant quads */

void c_giant_quad_lightmap_light::mark_sky_relevance(long u_index, long v_index)
{
	long u;
	long v;

	match_assert(THIS_FILE, 977, u_index>=0 && u_index<k_sky_relevance_u_samples);
	match_assert(THIS_FILE, 978, v_index>=0 && v_index<k_sky_relevance_v_samples);

	for (v = v_index - 1; v < v_index + 2; v++)
	{
		if (v >= 0 && v < k_sky_relevance_v_samples)
		{
			for (u = u_index - 1; u < u_index + 2; u++)
			{
				if (u >= 0 && u < k_sky_relevance_u_samples)
				{
					BIT_VECTOR_SET_FLAG(m_sky_relevance, v * k_sky_relevance_u_samples + u, true);
				}
			}
		}
	}
}

bool c_giant_quad_lightmap_light::test_sky_relevance(long u_index, long v_index)
{
	match_assert(THIS_FILE, 1003, u_index>=0 && u_index<k_sky_relevance_u_samples);
	match_assert(THIS_FILE, 1004, v_index>=0 && v_index<k_sky_relevance_v_samples);

	return BIT_VECTOR_TEST_FLAG(m_sky_relevance, v_index * k_sky_relevance_u_samples + u_index);
}

real c_giant_quad_lightmap_light::compute_relevant_area()
{
	long u_index;
	long v_index;
	long relevant_sample_count;
	real relevant_area;

	for (v_index = 0; v_index < k_sky_relevance_v_samples; v_index++)
	{
		for (u_index = 0; u_index < k_sky_relevance_u_samples; u_index++)
		{
			bool irrelevant = true;
			long attempt_index;

			for (attempt_index = 0; attempt_index < 10; attempt_index++)
			{
				real u = real_random_stratified(u_index, k_sky_relevance_u_samples);
				real v = real_random_stratified(v_index, k_sky_relevance_v_samples);
				real_point3d cast_point;

				shade_vector3d((real_vector3d const *)&m_quad[0], (real_vector3d const *)&m_quad[1], (real_vector3d const *)&m_quad[2], v, u, (real_vector3d *)&cast_point);

				if (lightmap_test_vector_ignore_sky(&cast_point, &m_direction, true, false, NULL, NULL, NULL) && irrelevant)
				{
					mark_sky_relevance(u_index, v_index);
					irrelevant = false;
				}
			}
		}
	}

	relevant_sample_count = 0;

	for (v_index = 0; v_index < k_sky_relevance_v_samples; v_index++)
	{
		for (u_index = 0; u_index < k_sky_relevance_u_samples; u_index++)
		{
			if (test_sky_relevance(u_index, v_index))
			{
				relevant_sample_count++;
			}
		}
	}

	relevant_area = relevant_sample_count * (1.0f / k_sky_relevance_sample_count);
	error_report_location(_error_report_type_silent, THIS_FILE, 1066)(global_lightmap_control.error_report, "light generation", "sky quad relevant area was %f\n", relevant_area);

	return relevant_area;
}

bool c_giant_quad_lightmap_light::get_random_cast_info(real_point3d *point, real_vector3d *direction, real_rgb_color *power)
{
	long u_index;
	long v_index;
	real u;
	real v;
	real survival_probability;
	bool survives;

	do
	{
		u_index = rand() % k_sky_relevance_u_samples;
		v_index = rand() % k_sky_relevance_v_samples;
	}
	while (!test_sky_relevance(u_index, v_index));

	u = real_random_stratified(u_index, k_sky_relevance_u_samples);
	v = real_random_stratified(v_index, k_sky_relevance_v_samples);
	shade_vector3d((real_vector3d const *)&m_quad[0], (real_vector3d const *)&m_quad[2], (real_vector3d const *)&m_quad[1], u, v, (real_vector3d *)point);
	*power = m_photon_power;
	*direction = m_direction;
	survival_probability = normalize_photon_power(power);

	survives = real_random() < survival_probability;

	return survives;
}

/* ---------- skies */

void c_sky_lightmap_light::direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, long cluster_index, real_rgb_color *radiance)
{
	match_vassert(THIS_FILE, 1130, false, "sky lights never cast direct illumination");
}

bool c_sky_lightmap_light::submit_sky(real_vector3d const *direction, real_rgb_color const *radiance, real solid_angle)
{
	bool success = true;
	real area = photon_quad_from_vector(direction, m_quad);
	real relevant_area;

	m_casts_direct_light = global_lightmap_control.store_direct_photons ? true : false;
	m_casts_photons = true;
	m_direction = *direction;
	m_radiance = *radiance;
	m_area = area;
	m_photon_power = m_radiance;
	m_power = normalize_photon_power(&m_photon_power) * m_area * solid_angle;
	csmemset(m_sky_relevance, 0, sizeof(m_sky_relevance));
	relevant_area = compute_relevant_area();

	if (relevant_area <= 0.01f)
	{
		error_report_location(_error_report_type_silent, THIS_FILE, 1179)(global_lightmap_control.error_report, "light generation", "sky light didn't touch enough structure and was discarded\n");
		success = false;
	}
	else
	{
		m_area *= relevant_area;
		m_power *= relevant_area;
	}

	return success;
}

/* ---------- suns */

void c_sun_lightmap_light::direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, long cluster_index, real_rgb_color *radiance)
{
	*radiance = *global_real_rgb_black;

	if (cluster_index == NONE)
	{
		cluster_index = robust_cluster_index_at_point(point);
	}

	if (cluster_index != NONE && BIT_VECTOR_TEST_FLAG(m_visible_clusters, cluster_index))
	{
		long sample_count = (long)PIN(m_angular_radius * (5000.0f / _pi), 1.0f, 5000.0f);
		real sample_scale = (1.0f / sample_count);
		real_vector3d sun_vector;
		long sample_index;

		negate_vector3d(&m_direction, &sun_vector);

		for (sample_index = 0; sample_index < sample_count; sample_index++)
		{
			real_vector3d vector;

			jittered_vector_by_degrees(&sun_vector, m_angular_radius * 57.29578f, &vector);

			if ((dot_product3d(&vector, geometric_normal)) < 0.0f)
			{
				continue;
			}

			if (!lightmap_test_vector_ignore_sky(point, &vector, true, true, NULL, NULL, NULL))
			{
				real cosine = dot_product3d(&vector, normal);

				cosine = PIN(cosine, 0.0f, 1.0f) / m_area;
				radiance->red += cosine * m_photon_power.red * sample_scale * m_power;
				radiance->green += cosine * m_photon_power.green * sample_scale * m_power;
				radiance->blue += cosine * m_photon_power.blue * sample_scale * m_power;
			}
		}
	}
}

bool c_sun_lightmap_light::submit_sky_sun(real_vector3d const *direction, real_rgb_color const *radiance, real angular_radius, bool casts_direct_light, bool casts_photons)
{
	collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->collision_bsp, 0, collision_bsp);
	real_vector3d sun_direction = *direction;
	real area = photon_quad_from_vector(&sun_direction, m_quad);

	m_radiance = *radiance;
	m_casts_direct_light = casts_direct_light;
	m_casts_photons = casts_photons;
	m_direction = sun_direction;
	m_angular_radius = angular_radius;
	m_area = compute_relevant_area() * area;
	m_photon_power = m_radiance;
	m_power = m_area * (normalize_photon_power(&m_photon_power) / global_lightmap_control.global_diffuse_reflection);

	return true;
}

/* ---------- glowing surface builder */

void c_lightmap_light_glowing_surface_builder::begin_glowing_material(long bitmap_group_index, real power, real_rgb_color *color)
{
	m_vertex_indices.resize(k_lightmap_light_maximum_vertices, NONE);
	m_bitmap_group_index = bitmap_group_index;
	m_emissive_power = power;
	m_color = *color;
}

void c_lightmap_light_glowing_surface_builder::add_vertex(long index, real_point3d const *position, real_vector3d const *normal, real_point2d const *texcoord)
{
	s_lightmap_light_vertex vertex;

	vertex.position = *position;
	vertex.normal = *normal;
	vertex.texcoord = *texcoord;
	m_vertex_indices[index] = m_vertices.size();
	m_vertices.push_back(vertex);
}

void c_lightmap_light_glowing_surface_builder::add_triangle(long surface_index, long index0, long index1, long index2)
{
	s_lightmap_light_triangle triangle;

	index0 = m_vertex_indices[index0];
	index1 = m_vertex_indices[index1];
	index2 = m_vertex_indices[index2];

	match_assert(THIS_FILE, 1291, index0!=NONE);
	match_assert(THIS_FILE, 1292, index1!=NONE);
	match_assert(THIS_FILE, 1293, index2!=NONE);

	triangle.vertex_indices[0] = index0;
	triangle.vertex_indices[1] = index1;
	triangle.vertex_indices[2] = index2;
	m_triangles.push_back(triangle);
}

void c_lightmap_light_glowing_surface_builder::end_glowing_material()
{
}

void c_lightmap_light_glowing_surface_builder::build_lights()
{
	long triangle_count = m_triangles.size();
	long vertex_count = m_vertices.size();
	std::vector<bool> triangle_used(triangle_count, false);

	while (true)
	{
		std::vector<bool> vertex_used(vertex_count, false);
		std::vector<long> light_triangles;
		c_surface_lightmap_light *light;
		long light_triangle_count;
		long triangle_index;
		long vertex_index;
		bool found;

		for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			if (!triangle_used[triangle_index])
			{
				break;
			}
		}

		if (triangle_index == m_triangles.size())
		{
			break;
		}

		triangle_used[triangle_index] = true;
		light_triangles.push_back(triangle_index);
		vertex_used[m_triangles[triangle_index].vertex_indices[0]] = true;
		vertex_used[m_triangles[triangle_index].vertex_indices[1]] = true;
		vertex_used[m_triangles[triangle_index].vertex_indices[2]] = true;

		do
		{
			found = false;
			triangle_index = 0;

			while (triangle_index < triangle_count)
			{
				if (!triangle_used[triangle_index])
				{
					s_lightmap_light_triangle const &triangle = m_triangles[triangle_index];

					if (vertex_used[triangle.vertex_indices[0]] || vertex_used[triangle.vertex_indices[1]] || vertex_used[triangle.vertex_indices[2]])
					{
						vertex_used[triangle.vertex_indices[0]] = true;
						vertex_used[triangle.vertex_indices[1]] = true;
						vertex_used[triangle.vertex_indices[2]] = true;
						light_triangles.push_back(triangle_index);
						triangle_used[triangle_index] = true;
						found = true;
					}
				}

				triangle_index++;
			}
		}
		while (found);

		light = new c_surface_lightmap_light;
		light_triangle_count = light_triangles.size();
		light->begin_glowing_material(m_bitmap_group_index, m_emissive_power, &m_color);

		for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
		{
			if (vertex_used[vertex_index])
			{
				light->add_vertex(vertex_index, &m_vertices[vertex_index].position, &m_vertices[vertex_index].normal, &m_vertices[vertex_index].texcoord);
			}
		}

		for (triangle_index = 0; triangle_index < light_triangle_count; triangle_index++)
		{
			long light_triangle_index = light_triangles[triangle_index];

			light->add_triangle(NONE, m_triangles[light_triangle_index].vertex_indices[0], m_triangles[light_triangle_index].vertex_indices[1], m_triangles[light_triangle_index].vertex_indices[2]);
		}

		light->end_glowing_material();
		global_lightmap_control.lights.push_back(light);
	}
}

/* ---------- private code */

static bool collision_edge_is_sky_edge(collision_bsp *bsp, long edge_index)
{
	structure_bsp *structure = global_structure_bsp_get();
	small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
	small_collision_surface const *surface0 = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, edge->surface_indices[0], small_collision_surface);
	small_collision_surface const *surface1 = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, edge->surface_indices[1], small_collision_surface);
	structure_collision_material const *material0 = surface0->material_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&structure->collision_materials, surface0->material_index, structure_collision_material);
	structure_collision_material const *material1 = surface1->material_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&structure->collision_materials, surface1->material_index, structure_collision_material);
	bool sky0 = !material0 || (material0->shader.index == NONE && material0->old_shader.index == NONE);
	bool sky1 = !material1 || (material1->shader.index == NONE && material1->old_shader.index == NONE);

	return sky0 || sky1;
}

static real photon_quad_from_vector(real_vector3d const *vector, real_point3d *quad)
{
	collision_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->collision_bsp, 0, collision_bsp);
	real_rectangle3d basis_level_bounds = *global_null_rectangle3d;
	long edge_count = bsp->edges.count;
	long sky_edge_count = 0;
	real area = 0.0f;
	real const quad_offset = 0.5f;
	real_matrix3x3 basis;
	long edge_index;

	compute_basis_from_normal(vector, &basis);

	for (edge_index = 0; edge_index < edge_count; edge_index++)
	{
		bool sky_edge = collision_edge_is_sky_edge(bsp, edge_index);

		if (sky_edge)
		{
			small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
			word const *vertex_indices = edge->vertex_indices;
			long vertex_index;

			for (vertex_index = 0; vertex_index < 2; vertex_index++)
			{
				small_collision_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, vertex_indices[vertex_index], small_collision_vertex);
				real_point3d basis_point;

				matrix3x3_inverse_transform_vector(&basis, (real_vector3d const *)&vertex->point, (real_vector3d *)&basis_point);
				real_rectangle3d_enclose_point(&basis_level_bounds, &basis_point);
			}

			sky_edge_count++;
		}
	}

	if (sky_edge_count > 0)
	{
		real_point3d basis_quad[4];
		long point_index;

		match_assert(THIS_FILE, 1488, basis_level_bounds.x0<=basis_level_bounds.x1);
		match_assert(THIS_FILE, 1489, basis_level_bounds.y0<=basis_level_bounds.y1);

		set_real_point3d(&basis_quad[0], basis_level_bounds.x0, basis_level_bounds.y0, basis_level_bounds.z0 - quad_offset);
		set_real_point3d(&basis_quad[1], basis_level_bounds.x0, basis_level_bounds.y1, basis_level_bounds.z0 - quad_offset);
		set_real_point3d(&basis_quad[2], basis_level_bounds.x1, basis_level_bounds.y0, basis_level_bounds.z0 - quad_offset);
		set_real_point3d(&basis_quad[3], basis_level_bounds.x1, basis_level_bounds.y1, basis_level_bounds.z0 - quad_offset);

		for (point_index = 0; point_index < 4; point_index++)
		{
			matrix3x3_transform_vector(&basis, (real_vector3d const *)&basis_quad[point_index], (real_vector3d *)&quad[point_index]);
		}

		{
			real_vector3d edge0;
			real_vector3d edge1;

			vector_from_points3d(&quad[0], &quad[2], &edge0);
			vector_from_points3d(&quad[0], &quad[1], &edge1);
			area = cross_product_magnitude3d(&edge0, &edge1);
		}
	}

	return area;
}
