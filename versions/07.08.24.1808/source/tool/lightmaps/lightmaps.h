#ifndef __LIGHTMAPS_H__
#define __LIGHTMAPS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/architect_directories.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/progress.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "bitmaps/bitmap_group.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/lightmaps/lightmap_memory.h"
#include "tool/lightmaps/nu_grid.h"
#include "tool/lightmaps/lightmaps_util.h"
#include "architect/h2alang/h2alang.h"

#include <shlwapi.h>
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
struct structure_lightmap;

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

/* Tags that the lightmapper writes. */
class c_lightmap_editable_bitmap_group
{
public:
	c_lightmap_editable_bitmap_group()
	{
		m_tag_index = NONE;
	}

	bitmap_group *get() const
	{
		return bitmap_group_get(m_tag_index);
	}

	long get_tag_index() const
	{
		return m_tag_index;
	}

	void save()
	{
		tag_save(m_tag_index);
	}

	bool load_and_nuke(char const *name)
	{
		m_tag_index = tag_loaded(BITMAP_GROUP_TAG, name);
		if (m_tag_index != NONE)
		{
			tag_orphan(m_tag_index);
		}

		return create_new(name);
	}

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

	long m_tag_index;
};

class c_lightmap_editable_structure_lightmap
{
public:
	c_lightmap_editable_structure_lightmap()
	{
		m_tag_index = NONE;
	}

	structure_lightmap *get() const
	{
		return (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, m_tag_index);
	}

	long get_tag_index() const
	{
		return m_tag_index;
	}

	bool create_new(char const *name)
	{
		m_tag_index = tag_new(STRUCTURE_LIGHTMAP_TAG, name);

		return m_tag_index != NONE;
	}

	/* also if the tag is loaded already */
	bool reload(char const *name, unsigned long flags)
	{
		m_tag_index = tag_loaded(STRUCTURE_LIGHTMAP_TAG, name);
		if (m_tag_index != NONE)
		{
			tag_orphan(m_tag_index);
		}

		return load(name, flags);
	}

	void save()
	{
		tag_save(m_tag_index);
	}

	bool load(char const *name, unsigned long flags)
	{
		m_tag_index = tag_load(STRUCTURE_LIGHTMAP_TAG, name, flags);

		return m_tag_index != NONE;
	}

	long m_tag_index;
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

	void begin(wchar_t const *scenario_name, wchar_t const *bsp_name)
	{
		s_system_memory_information mem_info;
		char date_time_buff[1024];
		char log_path[260];

		if (PathIsRelativeW(scenario_name))
		{
			architect_get_root_directory(log_path, sizeof(log_path));
			/* bsp_name is wide, %s is not */
			sprintf_s(log_path, sizeof(log_path), "%s\\tags\\%s_%s_%s", log_path, c_string_converter(scenario_name).get_utf8(), bsp_name, "lightmap.log");
		}
		else
		{
			sprintf_s(log_path, sizeof(log_path), "%s_%s_%s", c_string_converter(scenario_name).get_utf8(), bsp_name, "lightmap.log");
		}
		fopen_s(&m_log_file, log_path, "w+");
		if (!m_log_file)
		{
			wprintf_s(c_string_resource(5148).c_str());
			exit(1);
		}
		m_start_time = system_milliseconds();
		m_last_update_time = m_start_time;
		system_get_date_and_time(date_time_buff, sizeof(date_time_buff), false);
		fprintf(m_log_file, "Lightmap job started at %s\n", date_time_buff);
		error(_error_silent, c_string_resource(3824).c_str(), c_string_converter(date_time_buff).get_wide());
		system_memory_information_get(&mem_info);
		m_initial_memory_used = mem_info.total - mem_info.free;
	}

	void update(char const *update_text)
	{
		update(update_text, false);
	}

	void update(char const *update_text, bool finished)
	{
		s_system_memory_information mem_info;
		char relative_delta[1024];
		char absolute_delta[1024];
		char memory_string[1024];
		char status_string[1024];
		unsigned long time = system_milliseconds();

		match_assert("e:\\h2v\\main\\source\\h2tool\\lightmaps\\lightmaps.h", 193, m_log_file);
		system_memory_information_get(&mem_info);
		write_time(m_last_update_time, time, relative_delta, sizeof(relative_delta));
		write_time(m_start_time, time, absolute_delta, sizeof(absolute_delta));
		m_last_update_time = time;
		csnzprintf(memory_string, sizeof(memory_string), "  - mem (used= %.2fMB, free= %.2fMB)", (mem_info.total - mem_info.free - m_initial_memory_used) / (1024.0f * 1024.0f), mem_info.free / (1024.0f * 1024.0f));
		if (finished)
		{
			csnzprintf(status_string, sizeof(status_string), "Finished! (total time: %s)", absolute_delta);
		}
		else
		{
			match_assert("e:\\h2v\\main\\source\\h2tool\\lightmaps\\lightmaps.h", 215, update_text);
			csnzprintf(status_string, sizeof(status_string), "Finished %s in %s (%s total)", update_text, relative_delta, absolute_delta);
		}
		fprintf(m_log_file, "%s\r\n", status_string);
		fprintf(m_log_file, "%s\r\n", memory_string);
		error(_error_silent, c_string_resource(2869).c_str(), c_string_converter(status_string).get_wide());
		error(_error_silent, c_string_resource(2869).c_str(), c_string_converter(memory_string).get_wide());
	}

	void write_time(unsigned long start_time, unsigned long end_time, char *write_location, long maximum_length)
	{
		unsigned long total_seconds = (end_time - start_time) / 1000;
		unsigned long total_minutes = total_seconds / 60;
		unsigned long hours = total_minutes / 60;
		unsigned long seconds = total_seconds - total_minutes * 60;
		unsigned long minutes = total_minutes - hours * 60;

		match_assert("e:\\h2v\\main\\source\\h2tool\\lightmaps\\lightmaps.h", 176, write_location);
		csnzprintf(write_location, maximum_length, "%.2d:%.2d:%.2d [h:m:s]", hours, minutes, seconds);
	}

	void end()
	{
		update("", true);
		fflush(m_log_file);
		fclose(m_log_file);
		m_log_file = NULL;
	}

	FILE *m_log_file;
	unsigned long m_start_time;
	unsigned long m_last_update_time;
	unsigned long m_initial_memory_used;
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
	real unknown68;
	real radiance_estimate_scale;
	c_lightmap_editable_bitmap_group editable_bitmap_group;
	c_lightmap_editable_bitmap_group output_bitmap_group;
	c_lightmap_editable_bitmap_group radiance_bitmap_group;
	c_lightmap_editable_structure_lightmap editable_structure_lightmap;
	long role;                                                 /* e_lightmap_role */
	c_lightmap_log log;
	long unknown94;
	bool store_direct_photons;
	std::vector<bitmap_data *, c_lightmap_allocator<bitmap_data * > > sky_cube_maps;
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
	long unlit_clusters[k_lightmap_cluster_bit_vector_size];
	long unrasterized_clusters[k_lightmap_cluster_bit_vector_size];
	bool all_clusters_lit;

	real sun_distance;
	i_nug_owner *current_proxy;
	bool smooth_palettes_with_neighbors;
};

/* ---------- prototypes */

void initialize_lightmap_globals(bool verbose);
bool lightmap_quality_setting_is_valid(wchar_t const *quality_setting, bool show_hidden);
void lightmap_print_quality_settings(bool show_hidden);
void gather_lights();
void dispose_light_transport_managers();

void generate_lightmaps(wchar_t **arguments);
void generate_lightmaps_merge(wchar_t **arguments);
void generate_lightmaps_slave(wchar_t **arguments);
void generate_light_probes(wchar_t **arguments);
void generate_lightmaps_debug(wchar_t **arguments);
void generate_render_model_lightmaps(wchar_t **arguments);

bool lightmap_point_is_outside_geometry(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal);
void incident_radiosity_estimate(class i_nug_owner *proxy, real_point3d const *point, real_vector3d const *normal, real_vector3d *incident_radiosity);
void compute_light_value(long triangle_index, real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, real_rgb_radiance *result, bool unused, real_vector3d *incident_direction);

/* ---------- globals */

extern s_lightmap_statistics global_lightmap_statistics;
extern s_lightmap_control global_lightmap_control;
extern geometry_vertex_buffer_interface const lightmap_vertex_buffer_interface;

/* ---------- inline code */

/* true with the given probability */
inline bool lightmap_roulette(real probability)
{
	real random_value = _real_random(get_random_seed_address(), "lightmap-roulette", "e:\\h2v\\main\\source\\h2tool\\lightmaps\\lightmaps.h", 80);
	bool result;

	if (random_value < probability)
	{
		result = true;
	}
	else
	{
		result = false;
	}

	return result;
}

/* A slave and the merging machine have nobody who watches. */
inline void lightmap_progress_new(wchar_t const *description)
{
	if (global_lightmap_control.role != _lightmap_role_merge && global_lightmap_control.role != _lightmap_role_slave)
	{
		progress_new(description);
	}
}

inline void lightmap_progress_update(long current_amount, long total_amount)
{
	if (global_lightmap_control.role != _lightmap_role_merge && global_lightmap_control.role != _lightmap_role_slave)
	{
		progress_update(current_amount, total_amount);
	}
}

inline void lightmap_progress_done()
{
	if (global_lightmap_control.role != _lightmap_role_merge && global_lightmap_control.role != _lightmap_role_slave)
	{
		progress_done();
	}
}

/* Its sign tells on which side the two lines pass each other. */
inline real plucker_coordinates_product(s_plucker_coordinates const *plucker_coordinates_a, s_plucker_coordinates const *plucker_coordinates_b)
{
	match_assert("e:\\h2v\\main\\source\\h2tool\\lightmaps\\lightmaps.h", 512, plucker_coordinates_a);
	match_assert("e:\\h2v\\main\\source\\h2tool\\lightmaps\\lightmaps.h", 513, plucker_coordinates_b);

	return plucker_coordinates_a->elements[0] * plucker_coordinates_b->elements[4]
		+ plucker_coordinates_a->elements[1] * plucker_coordinates_b->elements[5]
		+ plucker_coordinates_a->elements[2] * plucker_coordinates_b->elements[3]
		+ plucker_coordinates_a->elements[3] * plucker_coordinates_b->elements[2]
		+ plucker_coordinates_a->elements[4] * plucker_coordinates_b->elements[0]
		+ plucker_coordinates_a->elements[5] * plucker_coordinates_b->elements[1];
}

#endif // __LIGHTMAPS_H__
