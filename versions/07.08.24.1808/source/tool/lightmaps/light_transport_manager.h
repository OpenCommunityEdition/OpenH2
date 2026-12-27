#ifndef __LIGHT_TRANSPORT_MANAGER_H__
#define __LIGHT_TRANSPORT_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "tool/lightmaps/lightmap_memory.h"
#include "tool/lightmaps/nu_grid.h"

/* ---------- types */

class c_lightmap_light;
class i_nug_owner;

/* ---------- classes */

/* Lets the lights that belong together cast their photons, and tells how much light they give to a point. */
class c_light_transport_manager
{
public:
	c_light_transport_manager(long index);
	~c_light_transport_manager();

	void assign_photon_counts(long photon_count);
	void cast_photons(char const *description);
	void indirect_radiance_estimate(i_nug_owner *proxy, real_point3d const *point, real_vector3d const *normal, real_rgb_radiance *radiance);
	void nearby_radiance_estimate(i_nug_owner *proxy, real_point3d const *point, real_vector3d const *normal, real search_distance, real_rgb_radiance *radiance);
	void incident_radiosity_estimate(i_nug_owner *proxy, real_point3d const *point, real_vector3d const *normal, std::vector<real_vector3d, c_lightmap_allocator<real_vector3d > > *incident_radiosities);
	void direct_radiance_at_point(i_nug_owner *proxy, long triangle_index, real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, s_nu_grid_ray_origin const *ray_origin, real_rgb_radiance *radiance, real_vector3d *incident_direction);
	void prt_radiance_along_ray(s_nu_grid_ray const *ray, s_nu_grid_hit const *hit, real_rgb_radiance *radiance);
	void add_light(c_lightmap_light *light);

	void set_radiance_estimate(real search_distance, long minimum_photon_count, long photon_count)
	{
		m_search_distance = search_distance;
		m_radiance_estimate_minimum_photon_count = minimum_photon_count;
		m_radiance_estimate_photon_count = photon_count;
	}

private:
	bool cast_photon(real_point3d const *point, real_vector3d const *vector, real_rgb_radiance const *power, c_lightmap_light *light, long light_index);

public:
	c_lightmap_light *m_current_light;
	long m_photon_count;
	real m_power_per_photon;
	real m_total_power;
	real m_search_distance;
	long m_radiance_estimate_minimum_photon_count;
	long m_radiance_estimate_photon_count;
	std::vector<c_lightmap_light *, c_lightmap_allocator<c_lightmap_light * > > m_lights;
	long m_photon_map_index;
};

#endif // __LIGHT_TRANSPORT_MANAGER_H__
