#ifndef __LIGHTMAP_LIGHT_H__
#define __LIGHTMAP_LIGHT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/lights.h"
#include "structures/structure_bsp_definitions.h"

#include <vector>

/* ---------- constants */

#define LIGHTMAP_LIGHT_H "..\\..\\source\\tool\\lightmaps\\lightmap_light.h"

enum
{
	k_sky_relevance_u_samples = 10,
	k_sky_relevance_v_samples = 10,
	k_sky_relevance_sample_count = k_sky_relevance_u_samples * k_sky_relevance_v_samples,

	k_lightmap_light_maximum_vertices = 0x3FFF
};

/* ---------- types */

struct bitmap_data;

struct s_lightmap_light_vertex
{
	real_point3d position;
	real_vector3d normal;
	real_point2d texcoord;
};

struct s_lightmap_light_triangle
{
	long vertex_indices[3];
	real area;
	real probability;
	real cumulative_probability;
};

/* Something that casts photons and light into the structure. */
class c_lightmap_light
{
public:
	c_lightmap_light()
	{
		csmemset(m_visible_clusters, 0, sizeof(m_visible_clusters));
		m_casts_dynamic_direct_light = false;
	}

	virtual ~c_lightmap_light()
	{
	}

	virtual void direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, long cluster_index, real_rgb_color *radiance) = 0;
	virtual bool get_random_cast_info(real_point3d *point, real_vector3d *direction, real_rgb_color *power) = 0;

	virtual void dynamic_direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, long cluster_index, real_rgb_color *radiance)
	{
		match_unreachable(LIGHTMAP_LIGHT_H, 106);
	}

	void light_sees_cluster(long cluster_index);

	long m_photon_count;
	real m_power;
	unsigned long m_visible_clusters[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
	bool m_casts_dynamic_direct_light;
	bool m_casts_direct_light;
	bool m_casts_photons;
};

/* A light that was placed in the scenario. */
class c_point_light_lightmap_light : public c_lightmap_light
{
public:
	virtual void direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, long cluster_index, real_rgb_color *radiance);
	virtual bool get_random_cast_info(real_point3d *point, real_vector3d *direction, real_rgb_color *power);
	virtual void dynamic_direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, long cluster_index, real_rgb_color *radiance);

	bool submit_scenario_light(long light_index);

private:
	void light_tint_color_along_vector(real_vector3d const *vector, real_rgb_color *tint_color);
	void internal_direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, long cluster_index, bool use_normal, real_rgb_color *radiance);

	point_light const *m_light;
	light_definition const *m_definition;
	light_geometry m_geometry;
	real_plane3d m_near_plane;
	real_rgb_color m_radiance;
	real_rgb_color m_photon_power;
};

/* A connected piece of a surface that glows. */
class c_surface_lightmap_light : public c_lightmap_light
{
public:
	virtual void direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, long cluster_index, real_rgb_color *radiance);
	virtual bool get_random_cast_info(real_point3d *point, real_vector3d *direction, real_rgb_color *power);

	void begin_glowing_material(long bitmap_group_index, real power, real_rgb_color *color);
	void add_triangle(long surface_index, long index0, long index1, long index2);
	void end_glowing_material();

	void add_vertex(long index, real_point3d const *position, real_vector3d const *normal, real_point2d const *texcoord)
	{
		s_lightmap_light_vertex vertex;

		vertex.position = *position;
		vertex.normal = *normal;
		vertex.texcoord = *texcoord;
		m_vertex_indices[index] = m_vertices.size();
		m_vertices.push_back(vertex);
	}

private:
	void get_tint_color_from_texcoord(real_point2d const *texcoord, real_rgb_color *tint_color);
	real approximate_solid_angle(real_point3d const *point);
	void stratified_random_point_on_surface(long sample_index, long sample_count, real_point3d *point, real_vector3d *normal, real_point2d *texcoord);

	std::vector<s_lightmap_light_vertex> m_vertices;
	std::vector<s_lightmap_light_triangle> m_triangles;
	std::vector<long> m_vertex_indices;
	real m_area;
	real m_bounding_radius;
	real_point3d m_center;
	real m_emissive_power;
	bitmap_data const *m_bitmap;
	real_rgb_color m_color;
	bool m_use_color;
	real m_radiance;
};

/* A quad outside of the level, as large as the level seen from its direction. */
class c_giant_quad_lightmap_light : public c_lightmap_light
{
public:
	virtual bool get_random_cast_info(real_point3d *point, real_vector3d *direction, real_rgb_color *power);

protected:
	void mark_sky_relevance(long u_index, long v_index);
	bool test_sky_relevance(long u_index, long v_index);
	real compute_relevant_area();

	unsigned long m_sky_relevance[BIT_VECTOR_SIZE_IN_LONGS(k_sky_relevance_sample_count)];
	real_vector3d m_direction;
	real_point3d m_quad[4];
	real_rgb_color m_radiance;
	real_rgb_color m_photon_power;
	real m_area;
};

class c_sky_lightmap_light : public c_giant_quad_lightmap_light
{
public:
	virtual void direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, long cluster_index, real_rgb_color *radiance);

	bool submit_sky(real_vector3d const *direction, real_rgb_color const *radiance, real solid_angle);
};

class c_sun_lightmap_light : public c_giant_quad_lightmap_light
{
public:
	virtual void direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, long cluster_index, real_rgb_color *radiance);

	bool submit_sky_sun(real_vector3d const *direction, real_rgb_color const *radiance, real angular_radius, bool casts_direct_light, bool casts_photons);

private:
	real m_angular_radius;
};

/* Collects the triangles of a glowing material and makes a light of each connected piece. */
class c_lightmap_light_glowing_surface_builder
{
public:
	void begin_glowing_material(long bitmap_group_index, real power, real_rgb_color *color);
	void add_vertex(long index, real_point3d const *position, real_vector3d const *normal, real_point2d const *texcoord);
	void add_triangle(long surface_index, long index0, long index1, long index2);
	void end_glowing_material();
	void build_lights();

private:
	std::vector<s_lightmap_light_vertex> m_vertices;
	std::vector<s_lightmap_light_triangle> m_triangles;
	std::vector<long> m_vertex_indices;
	long m_bitmap_group_index;
	real m_emissive_power;
	real_rgb_color m_color;
};

#endif // __LIGHTMAP_LIGHT_H__
