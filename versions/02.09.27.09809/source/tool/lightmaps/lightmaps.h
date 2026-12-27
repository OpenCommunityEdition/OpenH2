#ifndef __LIGHTMAPS_H__
#define __LIGHTMAPS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/progress.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "bitmaps/bitmap_group.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tool/lightmaps/lightmap_memory.h"
#include "tool/lightmaps/nu_grid.h"
#include "tool/lightmaps/lightmaps_util.h"

#include <stdio.h>

/* ---------- constants */

/* A lightmap can be made by several machines: every slave makes its part, and then the parts are merged. */
enum e_lightmap_role
{
	_lightmap_role_none = 0,
	_lightmap_role_slave,
	_lightmap_role_merge
};

enum
{
	k_lightmap_cluster_bit_vector_size = 16
};

/* ---------- types */

class c_light_transport_manager;
class c_lightmap_light;
class i_nug_owner;
class c_sun_lightmap_light;
class c_world_proxy;
struct bitmap_data;
class error_report_state;
struct scenario_structure_bsp_reference;

/* How often the lightmapper did what. */
struct s_lightmap_statistics
{
	double photon_count;
	double photon_raytest_count;
	double find_photons_count;
	double find_photons_raytest_count;
	double compute_light_value_count;
	double sun_test_count;
	double sun_raytest_count;
	double point_light_test_count;
	double point_light_raytest_count;
	double surface_light_test_count;
	double surface_light_raytest_count;
	double indirect_radiance_raytest_count;
};

struct s_lightmap_output_parameters
{
	real white_reference;
	real black_reference;
	real schlick_parameter;
};

/* A tag that the lightmapper writes. */
class c_lightmap_editable_tag
{
public:
	c_lightmap_editable_tag()
	{
		m_tag_index = NONE;
	}

	long m_tag_index;
};

class c_lightmap_editable_bitmap_group : public c_lightmap_editable_tag
{
public:
	bool load_and_nuke(char const *name);

	bool load(char const *name, unsigned long flags)
	{
		m_tag_index = tag_load(BITMAP_GROUP_TAG, name, flags);

		return m_tag_index != NONE;
	}

	bool create_new(char const *name)
	{
		m_tag_index = tag_new(BITMAP_GROUP_TAG, name);

		return m_tag_index != NONE;
	}
};

class c_lightmap_editable_structure_lightmap : public c_lightmap_editable_tag
{
public:
	bool load(char const *name, unsigned long flags);
	bool create_new(char const *name);
};

/* Tells how long every part of the work took. */
class c_lightmap_log
{
public:
	c_lightmap_log()
	{
		m_log_file = NULL;
	}

	~c_lightmap_log()
	{
		if (m_log_file)
		{
			fclose(m_log_file);
			m_log_file = NULL;
		}
	}

	void begin();
	void end();

	void write_time(unsigned long start_time, unsigned long end_time, char *write_location, long maximum_length)
	{
		unsigned long total_seconds = (end_time - start_time) / 1000;
		unsigned long total_minutes = total_seconds / 60;
		unsigned long hours = total_minutes / 60;
		unsigned long seconds = total_seconds - total_minutes * 60;
		unsigned long minutes = total_minutes - hours * 60;

		match_assert("..\\..\\source\\tool\\lightmaps\\lightmaps.h", 172, write_location);
		csnzprintf(write_location, maximum_length, "%.2d:%.2d:%.2d [h:m:s]", hours, minutes, seconds);
	}

	void update(char const *update_text, bool finished)
	{
		unsigned long time = system_milliseconds();
		s_system_memory_information mem_info;
		char relative_delta[1024];
		char absolute_delta[1024];
		char memory_string[1024];
		char status_string[1024];
		unsigned long memory_used;

		match_assert("..\\..\\source\\tool\\lightmaps\\lightmaps.h", 189, m_log_file);
		system_memory_information_get(&mem_info);
		write_time(m_last_update_time, time, relative_delta, sizeof(relative_delta));
		write_time(m_start_time, time, absolute_delta, sizeof(absolute_delta));
		m_last_update_time = time;
		memory_used = mem_info.total - m_initial_memory_used - mem_info.free;
		csnzprintf(memory_string, sizeof(memory_string), "  - mem (used= %.2fMB, free= %.2fMB)", memory_used * (1.0f / (1024.0f * 1024.0f)), mem_info.free * (1.0f / (1024.0f * 1024.0f)));
		if (finished)
		{
			csnzprintf(status_string, sizeof(status_string), "Finished! (total time: %s)", absolute_delta);
		}
		else
		{
			match_assert("..\\..\\source\\tool\\lightmaps\\lightmaps.h", 211, update_text);
			csnzprintf(status_string, sizeof(status_string), "Finished %s in %s (%s total)", update_text, relative_delta, absolute_delta);
		}
		fprintf(m_log_file, "%s\r\n", status_string);
		fprintf(m_log_file, "%s\r\n", memory_string);
		error(_error_silent, "%s", status_string);
		error(_error_silent, "%s", memory_string);
	}

	FILE *m_log_file;
	unsigned long m_start_time;
	unsigned long m_last_update_time;
	long m_initial_memory_used;
};

struct s_lightmap_control
{
	long photon_count;
	long monte_carlo_theta_sample_count;                       /* NONE: no monte carlo, the photon maps are shown directly */
	long monte_carlo_phi_sample_count;
	bool checkerboard;
	real global_diffuse_reflection;
	real search_distance_lower_bound;
	real search_distance_upper_bound;
	byte pixel_sample_count;                                   /* in each direction */
	real luminels_per_world_unit;
	real diffuse_map_scale;
	bool show_photons;
	real prt_scale;
	real sun_scale;
	real sky_scale;
	real indirect_scale;
	real surface_light_scale;
	real scenario_light_scale;
	s_lightmap_output_parameters input;
	s_lightmap_output_parameters output;
	long radiance_estimate_photon_count;
	long radiance_estimate_minimum_photon_count;
	long unknown64;
	long unknown68;
	real radiance_estimate_scale;
	c_lightmap_editable_bitmap_group editable_bitmap_group;
	c_lightmap_editable_bitmap_group output_bitmap_group;
	c_lightmap_editable_bitmap_group radiance_bitmap_group;
	c_lightmap_editable_structure_lightmap editable_structure_lightmap;
	long role;                                                 /* e_lightmap_role */
	c_lightmap_log log;
	long unknown94;
	bool store_direct_photons;
	std::vector<bitmap_data const *, c_lightmap_allocator<bitmap_data const * > > sky_cube_maps;
	std::vector<real, c_lightmap_allocator<real > > sky_cube_map_scales;
	error_report_state *error_report;
	c_world_proxy *world_proxy;
	c_nug *nu_grid;
	std::vector<c_light_transport_manager *, c_lightmap_allocator<c_light_transport_manager * > > light_transport_managers;
	std::vector<c_sun_lightmap_light *, c_lightmap_allocator<c_sun_lightmap_light * > > sun_lights;
	std::vector<c_lightmap_light *, c_lightmap_allocator<c_lightmap_light * > > lights;
	long unknownf8;
	scenario_structure_bsp_reference const *structure_bsp_reference;
	bool disable_scenario_lights;
	bool disable_glowing_surfaces;
	bool disable_sky_lights;
	bool disable_scenery;
	bool unknown104;
	bool unknown105;
	bool add_debug_points;
	long slave_index;
	long slave_count;
	bool light_probes_only;

	/* set: the markers of the structure leave this cluster out */
	unsigned long unlit_clusters[k_lightmap_cluster_bit_vector_size];
	unsigned long unrasterized_clusters[k_lightmap_cluster_bit_vector_size];
	bool all_clusters_lit;

	real sun_distance;
	i_nug_owner *current_proxy;
	bool smooth_palettes_with_neighbors;
};

/* ---------- prototypes */

void initialize_lightmap_globals(bool verbose);
bool lightmap_quality_setting_is_valid(char const *quality_setting, bool show_hidden);
void lightmap_print_quality_settings(bool show_hidden);
void gather_lights();
long dispose_light_transport_managers();

void generate_lightmaps(char **arguments);
void generate_lightmaps_merge(char **arguments);
void generate_lightmaps_slave(char **arguments);
void generate_light_probes(char **arguments);
void generate_lightmaps_debug(char **arguments);
void generate_render_model_lightmaps(char **arguments);

bool lightmap_point_is_outside_geometry(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal);
void compute_light_value(long triangle_index, real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, real_rgb_radiance *result, bool unused, real_vector3d *incident_direction);

/* ---------- globals */

extern s_lightmap_statistics global_lightmap_statistics;
extern s_lightmap_control global_lightmap_control;
extern geometry_vertex_buffer_interface const lightmap_vertex_buffer_interface;

/* ---------- inline code */

/* true with the given probability */
inline bool lightmap_roulette(real probability)
{
	if (_real_random(get_random_seed_address(), "lightmap-roulette", "..\\..\\source\\tool\\lightmaps\\lightmaps.h", 76) < probability)
	{
		return true;
	}

	return false;
}

/* A slave and the merging machine have nobody who watches. */
inline bool lightmap_progress_is_visible()
{
	return global_lightmap_control.role != _lightmap_role_merge && global_lightmap_control.role != _lightmap_role_slave;
}

inline void lightmap_progress_new(char const *description)
{
	if (lightmap_progress_is_visible())
	{
		progress_new(description);
	}
}

inline void lightmap_progress_update(long current_amount, long total_amount)
{
	if (lightmap_progress_is_visible())
	{
		progress_update(current_amount, total_amount);
	}
}

inline void lightmap_progress_done()
{
	if (lightmap_progress_is_visible())
	{
		progress_done();
	}
}

/* Its sign tells on which side the two lines pass each other. */
inline real plucker_coordinates_product(s_plucker_coordinates const *plucker_coordinates_a, s_plucker_coordinates const *plucker_coordinates_b)
{
	match_assert("c:\\halo2\\source\\tool\\lightmaps\\lightmaps.h", 487, plucker_coordinates_a);
	match_assert("c:\\halo2\\source\\tool\\lightmaps\\lightmaps.h", 488, plucker_coordinates_b);

	return plucker_coordinates_a->elements[0] * plucker_coordinates_b->elements[4]
		+ plucker_coordinates_a->elements[1] * plucker_coordinates_b->elements[5]
		+ plucker_coordinates_a->elements[2] * plucker_coordinates_b->elements[3]
		+ plucker_coordinates_a->elements[3] * plucker_coordinates_b->elements[2]
		+ plucker_coordinates_a->elements[4] * plucker_coordinates_b->elements[0]
		+ plucker_coordinates_a->elements[5] * plucker_coordinates_b->elements[1];
}

#endif // __LIGHTMAPS_H__
