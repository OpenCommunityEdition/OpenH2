#ifndef __LIGHTMAP_LIGHT_H__
#define __LIGHTMAP_LIGHT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/lights.h"
#include "tool/lightmaps/lightmap_memory.h"
#include "tool/lightmaps/nu_grid.h"

/* ---------- constants */

enum
{
	k_maximum_giant_quad_light_sample_count = 30,
	k_giant_quad_light_relevance_bit_count = k_maximum_giant_quad_light_sample_count * k_maximum_giant_quad_light_sample_count
};

/* ---------- types */

struct bitmap_data;
struct light_definition;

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

/* ---------- classes */

/* Something that casts photons and light into the level. */
class c_lightmap_light
{
public:
	c_lightmap_light()
	{
		m_visible_cell_bounds[0][0] = m_visible_cell_bounds[1][0] = m_visible_cell_bounds[2][0] = 0xFF;
		m_visible_cell_bounds[0][1] = m_visible_cell_bounds[1][1] = m_visible_cell_bounds[2][1] = 0;
		m_casts_dynamic_direct_light = false;
		m_checkerboard = false;
	}

	virtual ~c_lightmap_light()
	{
	}

	virtual bool is_sun() const
	{
		return false;
	}

	virtual real get_luminance() const
	{
		return 1.0f;
	}

	/* how much of the light is left after some way */
	virtual real get_attenuation(real distance) const
	{
		return 1.0f;
	}

	virtual void add_to_error_report(long light_index, real power) = 0;
	virtual void direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, long unused, real_rgb_radiance *radiance, real_vector3d *incident_direction) = 0;
	virtual bool get_random_cast_info(real_point3d *point, real_vector3d *direction, real_rgb_radiance *power) = 0;

	virtual void dynamic_direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, real_rgb_radiance *radiance)
	{
		match_unreachable("e:\\h2v\\main\\source\\h2tool\\lightmaps\\lightmap_light.h", 153);
	}

	virtual void prt_radiance_along_ray(s_nu_grid_ray const *ray, s_nu_grid_hit const *hit, real_rgb_radiance *radiance) = 0;

	virtual void print_relevance()
	{
	}

	real get_power() const
	{
		return m_power;
	}

	long get_photon_count() const
	{
		return m_photon_count;
	}

	bool casts_direct_light() const
	{
		return m_casts_direct_light;
	}

	bool is_checkerboard() const
	{
		return m_checkerboard;
	}

	void add_visible_point(real_point3d const *point);
	bool can_see_ray_origin(real_point3d const *point, s_nu_grid_ray_origin const *ray_origin) const;

	long m_photon_count;
	real m_power;

	/* the cells of the grid that the photons of this light reach */
	byte m_visible_cell_bounds[3][2];

	bool m_casts_dynamic_direct_light;
	bool m_casts_direct_light;
	bool m_casts_indirect_light;

	/* the light is outside of the part of the level that gets lightmaps */
	bool m_checkerboard;
};

/* A light of the level: spherical or a frustum. */
class c_point_light_lightmap_light : public c_lightmap_light
{
public:
	virtual real get_attenuation(real distance) const;
	virtual void add_to_error_report(long light_index, real power);
	virtual void direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, long unused, real_rgb_radiance *radiance, real_vector3d *incident_direction);
	virtual bool get_random_cast_info(real_point3d *point, real_vector3d *direction, real_rgb_radiance *power);

	virtual void dynamic_direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, real_rgb_radiance *radiance);

	virtual void prt_radiance_along_ray(s_nu_grid_ray const *ray, s_nu_grid_hit const *hit, real_rgb_radiance *radiance);

	bool submit_scenario_light(long light_index);

private:
	void light_tint_color_along_vector(real_vector3d const *vector, real_linear_rgb_color *color) const;
	void internal_direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, long unused, bool use_incident_angle, real_rgb_radiance *radiance, real_vector3d *incident_direction) const;

	light_datum const *m_light;
	light_definition const *m_definition;
	light_geometry m_geometry;
	real_plane3d m_frustum_plane;
	real_rgb_radiance m_radiance;
	real_rgb_radiance m_photon_power;
	real m_half_life;
	real m_area;
};

/* A surface that glows. */
class c_surface_lightmap_light : public c_lightmap_light
{
public:
	virtual real get_luminance() const
	{
		return m_luminance;
	}

	virtual real get_attenuation(real distance) const;
	virtual void add_to_error_report(long light_index, real power);
	virtual void direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, long unused, real_rgb_radiance *radiance, real_vector3d *incident_direction);
	virtual bool get_random_cast_info(real_point3d *point, real_vector3d *direction, real_rgb_radiance *power);
	virtual void prt_radiance_along_ray(s_nu_grid_ray const *ray, s_nu_grid_hit const *hit, real_rgb_radiance *radiance);

	void begin_glowing_material(long emissive_map_index, real emissive_power, real_linear_rgb_color const *color, real half_life);
	void add_vertex(long vertex_index, real_point3d const *position, real_vector3d const *normal, real_point2d const *texcoord);
	void add_triangle(long unused, long index0, long index1, long index2);
	bool end_glowing_material();

private:
	void get_color(real_point2d const *texcoord, real_linear_rgb_color *color) const;
	real approximate_solid_angle(real_point3d const *point) const;
	void stratified_random_point_on_surface(long sample_index, long sample_count, real_point3d *point, real_vector3d *normal, real_point2d *texcoord);
	real compute_luminance();

	std::vector<s_lightmap_light_vertex, c_lightmap_allocator<s_lightmap_light_vertex > > m_vertices;
	std::vector<s_lightmap_light_triangle, c_lightmap_allocator<s_lightmap_light_triangle > > m_triangles;
	std::vector<long, c_lightmap_allocator<long > > m_vertex_indices;
	real m_area;
	real m_bounding_radius;
	real_point3d m_center;
	real m_emissive_power;
	bitmap_data const *m_bitmap;
	real_linear_rgb_color m_color;
	bool m_use_color;
	real m_radiance;
	real m_luminance;
	real m_half_life;
	bool m_planar;
	real_plane3d m_plane;
};

/* A quad outside of the level, as large as a region of the sky seen from its direction. */
class c_giant_quad_lightmap_light : public c_lightmap_light
{
public:
	virtual real get_luminance() const
	{
		return m_luminance;
	}

	virtual void add_to_error_report(long light_index, real power);

	virtual bool get_random_cast_info(real_point3d *point, real_vector3d *direction, real_rgb_radiance *power);
	virtual void print_relevance();

protected:
	void mark_sky_relevance(long u_index, long v_index);
	bool test_sky_relevance(long u_index, long v_index);
	long count_relevant_samples();
	real compute_relevant_area();
	real compute_luminance() const;
	void random_point_on_quad(long u_index, long v_index, long u_count, long v_count, real_point3d *point) const;

	long m_sky_relevance_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_giant_quad_light_relevance_bit_count)];
	unsigned long m_unused[BIT_VECTOR_SIZE_IN_LONGS(k_giant_quad_light_relevance_bit_count)];
	real_vector3d m_direction;
	real_point3d m_quad[4];
	real_rgb_radiance m_radiance;
	real_rgb_radiance m_photon_power;
	real m_area;
	real m_luminance;
	long m_sky_region_index;
	word m_relevant_sample_counts[k_maximum_giant_quad_light_sample_count];
	word m_relevant_sample_count;
	long m_u_sample_count;
	long m_v_sample_count;
};

class c_sky_lightmap_light : public c_giant_quad_lightmap_light
{
public:
	virtual void direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, long unused, real_rgb_radiance *radiance, real_vector3d *incident_direction);
	virtual void prt_radiance_along_ray(s_nu_grid_ray const *ray, s_nu_grid_hit const *hit, real_rgb_radiance *radiance);

	bool submit_sky(long sky_region_index, real_vector3d const *direction, real_rgb_radiance const *radiance, real solid_angle);
};

class c_sun_lightmap_light : public c_giant_quad_lightmap_light
{
public:
	virtual bool is_sun() const
	{
		return true;
	}

	virtual void direct_radiance_at_point(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, long unused, real_rgb_radiance *radiance, real_vector3d *incident_direction);
	virtual void prt_radiance_along_ray(s_nu_grid_ray const *ray, s_nu_grid_hit const *hit, real_rgb_radiance *radiance);

	bool submit_sky_sun(long sky_region_index, real_vector3d const *direction, real_rgb_radiance const *radiance, real angular_radius, bool casts_direct_light, bool casts_indirect_light);

	real_vector3d const *get_direction() const
	{
		return &m_direction;
	}

	real get_angular_radius() const
	{
		return m_angular_radius;
	}

private:
	real m_angular_radius;
	long m_sample_count;
};

/* Collects the glowing triangles that have the same shader, and makes a light of every group that is connected. */
class c_lightmap_light_glowing_surface_builder
{
public:
	void begin_glowing_material(long emissive_map_index, real emissive_power, real_linear_rgb_color const *color, real half_life);
	void add_vertex(long vertex_index, real_point3d const *position, real_vector3d const *normal, real_point2d const *texcoord);
	void add_triangle(long unused, long index0, long index1, long index2);
	void end_glowing_material();
	void build_lights(bool checkerboard);

private:
	std::vector<s_lightmap_light_vertex, c_lightmap_allocator<s_lightmap_light_vertex > > m_vertices;
	std::vector<s_lightmap_light_triangle, c_lightmap_allocator<s_lightmap_light_triangle > > m_triangles;
	std::vector<long, c_lightmap_allocator<long > > m_vertex_indices;
	long m_emissive_map_index;
	real m_emissive_power;
	real_linear_rgb_color m_color;
	real m_half_life;
};

#endif // __LIGHTMAP_LIGHT_H__
