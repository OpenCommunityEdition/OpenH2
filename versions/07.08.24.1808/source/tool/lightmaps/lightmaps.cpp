/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/architect_directories.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/targa_file.h"
#include "cseries/cseries_windows.h"
#include "cseries/progress.h"
#include "cseries/track_memory.h"
#include "errors/error_report.h"
#include "game/game.h"
#include "game/game_options.h"
#include "geometry/geometry_definitions_new.h"
#include "main/main_game.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "math/spherical_harmonics.h"
#include "memory/array.h"
#include "memory/data.h"
#include "objects/lights.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/lightmaps/light_transport_manager.h"
#include "tool/lightmaps/lightmap_datum.h"
#include "tool/lightmaps/lightmap_light.h"
#include "tool/lightmaps/lightmap_proxy.h"
#include "tool/lightmaps/lightmap_render_model.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"
#include "tool/lightmaps/nu_grid.h"
#include "tool/lightmaps/photon_map.h"
#include "tool/tool.h"
#include "architect/h2alang/h2alang.h"

#include <direct.h>
#include <map>
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\lightmaps.cpp"

#define k_lightmap_random_seed 0xCAFEBEEF
#define k_light_probe_surface_offset 0.001f
#define k_light_probe_sample_point_tolerance 0.001f

/* the average radiance that the cube map of a light probe is scaled to */
#define k_light_probe_average_radiance 0.3f

enum
{
	k_maximum_lightmap_bitmap_size = 1024,
	k_light_probe_cube_map_dimension = 128,
	k_light_probe_harmonics_order = 3,
	k_light_probe_coefficient_count = k_light_probe_harmonics_order * k_light_probe_harmonics_order,
	k_light_probe_theta_sample_count = 3,
	k_light_probe_phi_sample_count = 6,
	k_expected_incident_sample_count = 1000
};

enum
{
	_light_probe_keep_coefficients_bit = 1
};

/* ---------- types */

struct s_lightmap_quality_setting
{
	wchar_t const *name;
	byte pixel_sample_count;
	long monte_carlo_theta_sample_count;
	bool store_direct_photons;
	long photon_count;
	bool hidden;
	real radiance_estimate_scale;
	bool checkerboard;
};

/* What somebody entered for a light probe by hand is kept when the lightmaps are made again. */
struct s_saved_light_probe
{
	real_point3d sample_point;
	real_rgb_color color_tint;
	real_vector3d bump_direction;
	real_vector3d rotation_axis;
	real rotation_speed;
	long procedural_override;
	real_vector3d procedural_parameter0;
	real_vector4d procedural_parameter1;
	real red_coefficients[k_light_probe_coefficient_count];
	real green_coefficients[k_light_probe_coefficient_count];
	real blue_coefficients[k_light_probe_coefficient_count];
	word flags;
	word pad;
};

/* A cube map with radiances, laid out as a cross in one bitmap, and an iterator over its pixels. */
class c_hdr_cube_map
{
public:
	enum
	{
		k_face_count = 6
	};

	c_hdr_cube_map(long dimension);

	void begin()
	{
		m_face_index = NONE;
		m_u_index = NONE;
		m_v_index = NONE;
	}

	bool next();
	void get_vector(real_vector3d *vector) const;

	/* pixels near a corner of the cube cover less of the sphere */
	real get_solid_angle() const;
	long get_pixel_index() const;
	long get_pixel_count() const;
	void write(char const *filename);
	void set_pixel(real_rgb_radiance const *radiance);
	void get_pixel(real_rgb_radiance *radiance);

	long m_dimension;
	std::vector<real_rgb_radiance, c_lightmap_allocator<real_rgb_radiance > > m_pixels;
	real_vector3d m_face_normals[k_face_count];
	real_vector3d m_face_axes[k_face_count];
	point2d m_face_positions[k_face_count];
	long m_face_index;
	long m_u_index;
	long m_v_index;
	real m_u;
	real m_v;
	real_vector3d m_other_face_axis;
};

/* What the pictures of the photon maps show; the names are a guess. */
struct s_photon_picture_data
{
	long manager_index;
	real pixel_size;
};

typedef unsigned long (*lightmap_picture_shader)(s_nu_grid_ray const *ray_info, real_matrix4x3 const *camera_matrix, void const *data);

struct s_structure_bsp_marker
{
	char name[32];
	real_quaternion rotation;
	real_point3d position;
};

/* the points of a structure that get light probes */
struct scenario_structure_bsp_lighting
{
	tag_reference structure_bsp;
	tag_block lighting_points;                       /* real_point3d */
};

/* ---------- prototypes */

void radiance_to_pixel_color(real_rgb_radiance const *radiance, real_rgb_color *color);
void radiance_to_output_color(real_rgb_radiance const *radiance, real_linear_rgb_color *color);
void select_incident_radiosity(real_point3d const *point, real_vector3d const *normal, std::vector<real_vector3d, c_lightmap_allocator<real_vector3d > > *incident_radiosities, real_vector3d *incident_radiosity);

static void set_lightmap_quality(wchar_t const *quality_setting);
static void render_lightmaps(wchar_t *scenario_name, wchar_t *bsp_name);
static void get_parameters_from_structure_lightmap(structure_lightmap const *lightmap);
static bool load_scenario(wchar_t const *scenario_name);
static bool lightmap_tags_are_read_only();
static void build_all_sky_lights();
static void shrink_output_bitmaps();
static void lightmap_render_photon_pictures(char const *camera_name);
static void lightmap_render_picture(long dimension, char const *camera_name, char const *filename, lightmap_picture_shader shader, void const *data);
static void lightmap_trace_picture(long dimension, real_matrix4x3 const *camera_matrix, char const *filename, lightmap_picture_shader shader, void const *data);
static void lightmap_render_indirect_picture(char const *camera_name);
static void lightmap_render_diffuse_picture(char const *camera_name);
void save_light_probes();
void compute_light_probes();
static void compute_light_probe(real_point3d const *point, real (&red_coefficients)[k_light_probe_coefficient_count], real (&green_coefficients)[k_light_probe_coefficient_count], real (&blue_coefficients)[k_light_probe_coefficient_count], real_vector3d *mean_direction, real_rgb_radiance *mean_radiance, long unused, char const *name);
void print_lightmap_statistics();
void compute_unlit_clusters();
static void mark_visible_clusters(real_point3d const *point, bool only_potentially_visible);
static void delete_unneeded_tags();
static bool vertex_buffer_new(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count, long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long flags);
static bool vertex_buffer_is_prebuilt(void);
static void vertex_buffer_delete(rasterizer_vertex_buffer *vertex_buffer);
static bool vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *data_size);
static bool vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer);

/* ---------- globals */

s_lightmap_statistics global_lightmap_statistics;
s_lightmap_control global_lightmap_control;

static s_lightmap_quality_setting g_quality_settings[] =
{
	{L"checkerboard", 1, 1, false, 10000, false, 1.0f, true},
	{L"draft_low", 1, NONE, true, 5000000, false, 1.0f, false},
	{L"draft_medium", 2, NONE, true, 10000000, false, 2.0f, false},
	{L"draft_high", 2, NONE, true, 1500000, false, 3.5f, false},
	{L"draft_super", 2, NONE, true, 20000000, false, 4.0f, false},
	{L"direct_only", 1, 0, false, 100000, true, 1.0f, false},
	{L"low", 1, 3, false, 5000000, false, 1.0f, false},
	{L"medium", 2, 5, false, 10000000, false, 2.0f, false},
	{L"high", 2, 8, false, 15000000, false, 4.0f, false},
	{L"super", 4, 8, false, 20000000, false, 4.0f, false}
};

/* tool draws nothing, so it needs no vertex buffers */
geometry_vertex_buffer_interface const lightmap_vertex_buffer_interface =
{
	vertex_buffer_is_prebuilt,
	vertex_buffer_new,
	vertex_buffer_delete,
	vertex_buffer_lock,
	vertex_buffer_unlock
};

/* nothing uses these two any more, so the program shows neither their names nor what they hold;
   only the element size, 12, is known */
static std::vector<real_point3d, c_lightmap_allocator<real_point3d > > g_lightmaps_unused_points0;
static std::vector<real_point3d, c_lightmap_allocator<real_point3d > > g_lightmaps_unused_points1;
static array_template<s_saved_light_probe> saved_light_probes;

/* ---------- code */

void initialize_lightmap_globals(bool verbose)
{
	global_lightmap_control.photon_count = 0;
	global_lightmap_control.monte_carlo_theta_sample_count = 0;
	global_lightmap_control.monte_carlo_phi_sample_count = 0;
	global_lightmap_control.pixel_sample_count = 1;
	global_lightmap_control.input.white_reference = 1.0f;
	global_lightmap_control.output.white_reference = 1.0f;
	global_lightmap_control.input.black_reference = 0.0f;
	global_lightmap_control.output.black_reference = 0.0f;
	global_lightmap_control.input.schlick_parameter = 4.5f;
	global_lightmap_control.output.schlick_parameter = 4.5f;
	global_lightmap_control.global_diffuse_reflection = 0.95f;
	global_lightmap_control.search_distance_lower_bound = 1.0f;
	global_lightmap_control.search_distance_upper_bound = 1.0f;
	global_lightmap_control.radiance_estimate_photon_count = 250;
	global_lightmap_control.radiance_estimate_minimum_photon_count = 5;
	global_lightmap_control.diffuse_map_scale = 1.5f;
	global_lightmap_control.unknown68 = 0.0f;
	global_lightmap_control.unknown64 = 1;
	global_lightmap_control.unknown94 = 0;
	global_lightmap_control.store_direct_photons = false;
	global_lightmap_control.error_report = match_new(THIS_FILE, 204, error_report_state)(verbose);
	global_lightmap_control.disable_scenario_lights = false;
	global_lightmap_control.disable_glowing_surfaces = false;
	global_lightmap_control.disable_sky_lights = false;
	global_lightmap_control.disable_scenery = false;
	global_lightmap_control.unknown104 = false;
	global_lightmap_control.unknown105 = false;
	global_lightmap_control.add_debug_points = false;
	global_lightmap_control.show_photons = false;
	global_lightmap_control.checkerboard = false;
	global_lightmap_control.slave_index = NONE;
	global_lightmap_control.slave_count = 0;
	global_lightmap_control.light_probes_only = false;
	csmemset(global_lightmap_control.unlit_clusters, 0, sizeof(global_lightmap_control.unlit_clusters));
	csmemset(global_lightmap_control.unrasterized_clusters, 0, sizeof(global_lightmap_control.unrasterized_clusters));
	csmemset(&global_lightmap_statistics, 0, sizeof(global_lightmap_statistics));
	global_lightmap_control.sun_distance = 2048.0f;
	global_lightmap_control.all_clusters_lit = false;
	global_lightmap_control.smooth_palettes_with_neighbors = false;
}

void generate_lightmaps_merge(wchar_t **arguments)
{
	wchar_t const *scenario_name = arguments[0];
	wchar_t const *bsp_name = arguments[1];
	long slave_count = _wtoi(arguments[2]);
	bool verbose = false;

	initialize_lightmap_globals(verbose);
	global_lightmap_control.role = _lightmap_role_merge;
	global_lightmap_control.slave_count = slave_count;
	render_lightmaps(arguments[0], arguments[1]);
}

void generate_lightmaps_slave(wchar_t **arguments)
{
	long slave_index = _wtoi(arguments[3]);
	long slave_count = _wtoi(arguments[4]);
	bool verbose = false;

	initialize_lightmap_globals(verbose);
	set_lightmap_quality(arguments[2]);
	global_lightmap_control.role = _lightmap_role_slave;
	if (slave_count < 2)
	{
		error(_error_log, c_string_resource(3781).c_str());
		exit(0);
	}
	if (slave_index < 0 || slave_index >= slave_count)
	{
		error(_error_log, c_string_resource(3782).c_str());
		exit(0);
	}
	global_lightmap_control.slave_index = slave_index;
	global_lightmap_control.slave_count = slave_count;
	render_lightmaps(arguments[0], arguments[1]);
}

void generate_lightmaps(wchar_t **arguments)
{
	bool verbose = true;

	initialize_lightmap_globals(verbose);
	set_lightmap_quality(arguments[2]);
	global_lightmap_control.role = _lightmap_role_none;
	render_lightmaps(arguments[0], arguments[1]);
}

void generate_light_probes(wchar_t **arguments)
{
	initialize_lightmap_globals(false);
	set_lightmap_quality(arguments[2]);
	global_lightmap_control.role = _lightmap_role_none;
	global_lightmap_control.light_probes_only = true;
	render_lightmaps(arguments[0], arguments[1]);
}

void generate_lightmaps_debug(wchar_t **arguments)
{
	bool verbose = false;

	initialize_lightmap_globals(verbose);
	set_lightmap_quality(arguments[2]);
	global_lightmap_control.role = _lightmap_role_none;
	global_lightmap_control.slave_index = NONE;
	render_lightmaps(arguments[0], arguments[1]);
}

static bool vertex_buffer_is_prebuilt(void)
{
	return true;
}

static bool vertex_buffer_new(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count, long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long flags)
{
	return true;
}

static void vertex_buffer_delete(rasterizer_vertex_buffer *vertex_buffer)
{
}

static bool vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *data_size)
{
	return true;
}

static bool vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer)
{
	return true;
}

static void render_lightmaps(wchar_t *scenario_name, wchar_t *bsp_name)
{
	bool rendered_anything = false;
	wchar_t lightmap_tag_path[1024];
	wchar_t lightmap_truecolor_bitmap_path[1024];
	wchar_t data_path[260];
	wchar_t base_path[260];

	geometry_vertex_buffer_interface_set(&lightmap_vertex_buffer_interface);
	c_compressed_euler_angles2d::build_table();
	wprintf(
		c_string_resource(3783).c_str(),
		c_string_converter(bsp_name).get_wide(),
		c_string_converter(scenario_name).get_wide(),
		global_lightmap_control.photon_count,
		global_lightmap_control.monte_carlo_theta_sample_count == NONE ? 0 : global_lightmap_control.monte_carlo_theta_sample_count * global_lightmap_control.monte_carlo_phi_sample_count * global_lightmap_control.pixel_sample_count * global_lightmap_control.pixel_sample_count);

	wchar_t *data_directory;

	architect_set_override_directory(scenario_name);
	if (PathIsRelativeW(scenario_name))
	{
		wchar_t *current_directory = new wchar_t[260];

		current_directory = _wgetcwd(NULL, 0);
		data_directory = wcsstr(current_directory, L"\\data\\");
		if (data_directory)
		{
			long base_length = wcslen(scenario_name) - wcslen(data_directory);

			wcsncpy_s(base_path, NUMBEROF(base_path), current_directory, base_length);
			architect_set_root_directory(base_path);
		}
		else
		{
			architect_set_root_directory(current_directory);
		}
		if (!wcsstr(scenario_name, L"\\data\\"))
		{
			csnzprintf(data_path, NUMBEROF(data_path), L"%s%s", L"data\\", scenario_name);
		}
		else
		{
			csnzprintf(data_path, NUMBEROF(data_path), L"%s", scenario_name);
		}
	}
	else
	{
		data_directory = wcsstr(scenario_name, L"\\data\\");
		if (data_directory)
		{
			long base_length = wcslen(scenario_name) - wcslen(data_directory);

			wcsncpy_s(base_path, NUMBEROF(base_path), scenario_name, base_length);
			architect_set_root_directory(base_path);
		}
		csnzprintf(data_path, NUMBEROF(data_path), L"%s", scenario_name);
	}

	global_lightmap_control.log.begin(scenario_name, bsp_name);
	global_lightmap_control.log.update("start");
	if (load_scenario(scenario_name))
	{
		scenario *scenario = global_scenario_get();
		short structure_bsp_index;
		bool lightmap_references_changed = false;
		std::map<int, char *> bsp_reference_index_to_lightmap_tag_name;

		global_lightmap_control.smooth_palettes_with_neighbors = TEST_FLAG(scenario->flags, 6);
		for (structure_bsp_index = 0; structure_bsp_index < global_scenario_get()->structure_bsp_references.count; structure_bsp_index++)
		{
			char const *this_bsp_name = tag_name_strip_path(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 491, scenario)->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference const)->structure_bsp.name);

			if (this_bsp_name)
			{
				wchar_t this_bsp_name_wide[260];

				if (!MultiByteToWideChar(CP_UTF8, 0, this_bsp_name, -1, this_bsp_name_wide, NUMBEROF(this_bsp_name_wide)))
				{
					match_assert(THIS_FILE, 498, false);
				}
				if (!_wcsicmp(bsp_name, L"all") || !wcscmp(this_bsp_name_wide, bsp_name))
				{
					long merged_bitmap_group_index = NONE;
					long unused = 0;

					global_lightmap_control.structure_bsp_reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 506, scenario)->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference const);
					global_lightmap_control.world_proxy = match_new(THIS_FILE, 507, c_world_proxy);
					csnzprintf(lightmap_tag_path, NUMBEROF(lightmap_tag_path), L"%s_%s_lightmap", scenario_name, this_bsp_name_wide);
					if (!scenario_switch_structure_bsp(structure_bsp_index))
					{
						wprintf(c_string_resource(3785).c_str(), structure_bsp_index);
						exit(-1);
					}
					if (!global_structure_bsp_get()->surface_references.count)
					{
						error(_error_log, c_string_resource(3786).c_str(), c_string_converter(tag_get_name(global_lightmap_control.structure_bsp_reference->structure_bsp.index)).get_wide());
						match_vassert(THIS_FILE, 520, false, "halt()");
					}
					wprintf(c_string_resource(3787).c_str(), c_string_converter(tag_get_name(global_lightmap_control.structure_bsp_reference->structure_bsp.index)).get_wide());

					if (!global_lightmap_control.light_probes_only)
					{
						if (global_lightmap_control.slave_index == NONE)
						{
							wchar_t lightmap_bitmap_path[1024];

							csnzprintf(lightmap_bitmap_path, NUMBEROF(lightmap_bitmap_path), L"%s_%s_lightmap_bitmaps", scenario_name, this_bsp_name_wide);
							csnzprintf(lightmap_truecolor_bitmap_path, NUMBEROF(lightmap_truecolor_bitmap_path), L"%s_%s_lightmap_truecolor_bitmaps", scenario_name, this_bsp_name_wide);

							bool loaded = global_lightmap_control.output_bitmap_group.load_and_nuke(c_string_converter(lightmap_bitmap_path).get_utf8());

							if (!loaded)
							{
								wprintf(c_string_resource(3788).c_str());
								exit(-1);
							}
							loaded = global_lightmap_control.editable_bitmap_group.load_and_nuke(c_string_converter(lightmap_truecolor_bitmap_path).get_utf8());
							if (!loaded)
							{
								wprintf(c_string_resource(3789).c_str());
								exit(-1);
							}
						}
						else
						{
							wchar_t lightmap_radiance_bitmap_path[1024];

							csnzprintf(lightmap_radiance_bitmap_path, NUMBEROF(lightmap_radiance_bitmap_path), L"%s_%s_lightmap_radiance_bitmaps_%d", scenario_name, this_bsp_name_wide, global_lightmap_control.slave_index);

							bool created = global_lightmap_control.radiance_bitmap_group.create_new(c_string_converter(lightmap_radiance_bitmap_path).get_utf8());

							if (!created)
							{
								wprintf(c_string_resource(3790).c_str());
								exit(-1);
							}
							global_lightmap_control.radiance_bitmap_group.get()->type = 4;
						}
					}
					else
					{
						wchar_t lightmap_bitmap_path[1024];

						csnzprintf(lightmap_bitmap_path, NUMBEROF(lightmap_bitmap_path), L"%s_%s_lightmap_bitmaps", scenario_name, this_bsp_name_wide);

						bool loaded = global_lightmap_control.output_bitmap_group.load(c_string_converter(lightmap_bitmap_path).get_utf8(), FLAG(_tag_load_for_editing_bit));

						if (!loaded)
						{
							wprintf(c_string_resource(3791).c_str(), c_string_converter(lightmap_bitmap_path).get_wide());
							exit(0);
						}
					}

					if (global_lightmap_control.editable_structure_lightmap.reload(c_string_converter(lightmap_tag_path).get_utf8(), FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit)))
					{
						tag_block_resize(&global_lightmap_control.editable_structure_lightmap.get()->errors, 0);
						save_light_probes();
						if (global_lightmap_control.role != _lightmap_role_merge && !global_lightmap_control.light_probes_only)
						{
							tag_block_resize(&global_lightmap_control.editable_structure_lightmap.get()->groups, 0);
						}
					}
					else
					{
						bool created = global_lightmap_control.editable_structure_lightmap.create_new(c_string_converter(lightmap_tag_path).get_utf8());

						match_vassert(THIS_FILE, 598, created, "global_lightmap_control.editable_structure_lightmap.create_new(lightmap_tag_path) failed");
					}

					get_parameters_from_structure_lightmap(global_lightmap_control.editable_structure_lightmap.get());
					compute_unlit_clusters();
					if (lightmap_tags_are_read_only())
					{
						error(_error_silent, c_string_resource(3792).c_str());
					}
					else
					{
						tag_block_resize(&global_lightmap_control.editable_structure_lightmap.get()->groups, 1);
						random_seed_allow_use();
						set_random_seed(k_lightmap_random_seed);
						global_lightmap_control.log.update("loading scenario");

						if (global_lightmap_control.role == _lightmap_role_merge)
						{
							lightmap_progress_new(c_string_resource(5143).c_str());

							char scenario_path_char[260];

							if (!WideCharToMultiByte(CP_UTF8, 0, scenario_name, -1, scenario_path_char, sizeof(scenario_path_char), NULL, NULL))
							{
								match_assert(THIS_FILE, 626, false);
							}
							merged_bitmap_group_index = merge_radiance_bitmaps(scenario_path_char, this_bsp_name, global_lightmap_control.slave_count);
							lightmap_progress_done();
						}

						add_structure_to_world_proxy(global_lightmap_control.world_proxy);
						lightmap_progress_new(c_string_resource(5144).c_str());
						gather_lights();
						lightmap_progress_done();

						wprintf(c_string_resource(3793).c_str());
						if (!global_lightmap_control.disable_scenery)
						{
							long scenery_count = global_scenario_get()->scenery.count;

							for (long scenery_object_index = 0; scenery_object_index < scenery_count; scenery_object_index++)
							{
								add_scenery_object_to_world_proxy(scenery_object_index, global_lightmap_control.world_proxy);
							}
							delete_unwanted_device_objects();
						}
						wprintf(c_string_resource(3794).c_str());

						global_lightmap_control.world_proxy->m_structure_proxy->m_grid->build(true);
						global_lightmap_control.nu_grid = global_lightmap_control.world_proxy->m_structure_proxy->m_grid;
						if (false)
						{
							real_point3d test_points[] =
							{
								{61.88f, -16.68f, 4.08f},
								{61.66f, -16.87f, 4.08f},
								{61.78f, -16.4f, 4.08f}
							};

							for (long point_index = 0; point_index < 3; point_index++)
							{
								s_nu_grid_ray ray_info;

								if (lightmap_ray_new(&test_points[point_index], global_down3d, false, true, &ray_info))
								{
									s_nu_grid_hit hit_info;

									if (lightmap_test_ray(NULL, &ray_info, &hit_info))
									{
										long hit_count = 0;

										hit_count++;
									}
								}
							}
						}
						build_all_sky_lights();
						if (global_lightmap_control.lights.empty())
						{
							error(_error_log, c_string_resource(3795).c_str());
							exit(0);
						}
						global_lightmap_control.log.update("processing geometry");
						delete_unneeded_tags();
						if (false)
						{
							lightmap_render_diffuse_picture("rt_b");
						}

						if (global_lightmap_control.role != _lightmap_role_merge)
						{
							build_light_transport_managers();

							long manager_count = global_lightmap_control.light_transport_managers.size();

							for (long manager_index = 0; manager_index < manager_count; manager_index++)
							{
								char buff[80];

								csnzprintf(buff, sizeof(buff), "(manager %d of %d)", manager_index + 1, manager_count);
								global_lightmap_control.light_transport_managers[manager_index]->cast_photons(buff);
							}
							global_lightmap_control.world_proxy->prepare_photon_maps();
							global_lightmap_control.log.update("casting photons");
						}
						if (false)
						{
							lightmap_render_photon_pictures("rt_a");
						}

						if (global_lightmap_control.role != _lightmap_role_merge)
						{
							global_lightmap_control.world_proxy->compute_indirect_illumination_entries();
							global_lightmap_control.log.update("computing r.e. entries");
						}

						global_lightmap_control.world_proxy->prepare_rasterization();
						if (false)
						{
							lightmap_render_indirect_picture("rt_a");
							lightmap_render_indirect_picture("rt_b");
						}
						if (global_lightmap_control.role == _lightmap_role_none || global_lightmap_control.role == _lightmap_role_slave && global_lightmap_control.slave_index == 0 || global_lightmap_control.light_probes_only)
						{
							compute_light_probes();
						}

						if (!global_lightmap_control.light_probes_only)
						{
							lightmap_progress_new(c_string_resource(5145).c_str());
							global_lightmap_control.world_proxy->rasterize();
							global_lightmap_control.world_proxy->finish_rasterization();
							lightmap_progress_done();
							global_lightmap_control.log.update("rasterizing");
						}

						if (global_lightmap_control.role == _lightmap_role_slave)
						{
							global_lightmap_control.world_proxy->create_radiance_bitmaps(global_lightmap_control.radiance_bitmap_group.get_tag_index());
							if (!bitmap_group_allocate_pixels(global_lightmap_control.radiance_bitmap_group.get()))
							{
								wprintf(c_string_resource(3796).c_str());
								exit(-1);
							}
							global_lightmap_control.world_proxy->write_radiance_bitmaps(global_lightmap_control.radiance_bitmap_group.get_tag_index());
						}
						else if (global_lightmap_control.role == _lightmap_role_merge)
						{
							long bitmap_index = 0;

							match_assert(THIS_FILE, 804, merged_bitmap_group_index!=NONE);
							global_lightmap_control.world_proxy->read_radiance_bitmaps(merged_bitmap_group_index, &bitmap_index);
							tag_unload(merged_bitmap_group_index);
						}

						if (!global_lightmap_control.light_probes_only)
						{
							global_lightmap_control.world_proxy->write_truecolor_bitmaps(global_lightmap_control.editable_bitmap_group.get_tag_index());
							if (global_lightmap_control.role != _lightmap_role_slave)
							{
								shrink_output_bitmaps();
								global_lightmap_control.world_proxy->fill_invalid_vertices();
								global_lightmap_control.world_proxy->palettize();
							}
						}

						lightmap_progress_new(c_string_resource(5146).c_str());
						if (!global_lightmap_control.light_probes_only)
						{
							global_lightmap_control.world_proxy->write_to_tag(global_lightmap_control.editable_structure_lightmap.get_tag_index());
						}
						global_lightmap_control.error_report->write_to_tag(false, &global_lightmap_control.editable_structure_lightmap.get()->errors);
						lightmap_progress_done();

						if (!global_lightmap_control.light_probes_only)
						{
							structure_bsp const *structure = global_structure_bsp_get();
							long structure_checksum = structure->import_info_checksum;
							structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&global_lightmap_control.editable_structure_lightmap.get()->groups, 0, structure_lightmap_group);

							group->structure_checksum = structure_checksum;
						}
						random_seed_disallow_use();

						if (global_lightmap_control.role != _lightmap_role_slave)
						{
							global_lightmap_control.editable_bitmap_group.save();
							wcscpy_s(lightmap_truecolor_bitmap_path, NUMBEROF(lightmap_truecolor_bitmap_path), c_string_converter(tag_get_name(global_lightmap_control.editable_bitmap_group.get_tag_index())).get_wide());

							structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&global_lightmap_control.editable_structure_lightmap.get()->groups, 0, structure_lightmap_group);
							wchar_t *relative_path = wcsstr(lightmap_truecolor_bitmap_path, L"scenarios\\");

							tag_reference_set(&group->bitmap_group, BITMAP_GROUP_TAG, c_string_converter(relative_path).get_utf8());
							if (global_lightmap_control.role == _lightmap_role_merge)
							{
								wprintf(c_string_resource(3797).c_str());
							}
						}
						else
						{
							global_lightmap_control.radiance_bitmap_group.save();
						}
						global_lightmap_control.editable_structure_lightmap.save();
						rendered_anything = true;

						if (wcscmp(lightmap_tag_path, c_string_converter(global_lightmap_control.structure_bsp_reference->structure_lightmap.name).get_wide()) != 0)
						{
							lightmap_references_changed = true;
							bsp_reference_index_to_lightmap_tag_name[structure_bsp_index] = (char *)match_malloc(THIS_FILE, 896, 256);
							if (bsp_reference_index_to_lightmap_tag_name[structure_bsp_index])
							{
								wchar_t *relative_path = wcsstr(lightmap_tag_path, L"scenarios\\");

								csstrnzcpy(bsp_reference_index_to_lightmap_tag_name[structure_bsp_index], c_string_converter(relative_path).get_utf8(), 256);
							}
						}
						debug_dump_out_of_memory("lightmaps.cpp", 833);

						dispose_light_transport_managers();
						match_delete(THIS_FILE, 911, global_lightmap_control.world_proxy);
					}
				}
			}
		}

		if (lightmap_references_changed)
		{
			if (tool_can_save_tag(global_scenario_index, true))
			{
				tag_orphan(global_scenario_index);

				long scenario_index;
				struct scenario *editable_scenario;
				char scenario_path_char[260];

				if (!WideCharToMultiByte(CP_UTF8, 0, scenario_name, -1, scenario_path_char, sizeof(scenario_path_char), NULL, NULL))
				{
					match_assert(THIS_FILE, 928, false);
				}
				scenario_index = tag_load(SCENARIO_GROUP_TAG, scenario_path_char, 0);
				editable_scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
				for (structure_bsp_index = 0; structure_bsp_index < editable_scenario->structure_bsp_references.count; structure_bsp_index++)
				{
					if (bsp_reference_index_to_lightmap_tag_name.find(structure_bsp_index) != bsp_reference_index_to_lightmap_tag_name.end())
					{
						scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 937, editable_scenario)->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);

						tag_reference_set(&reference->structure_lightmap, STRUCTURE_LIGHTMAP_TAG, bsp_reference_index_to_lightmap_tag_name[structure_bsp_index]);
						debug_free(bsp_reference_index_to_lightmap_tag_name[structure_bsp_index], THIS_FILE, 940);
					}
				}
				tag_save(scenario_index);
			}
			else
			{
				error(_error_silent, c_string_resource(3798).c_str());
				error(_error_silent, c_string_resource(3799).c_str());
			}
		}
	}

	if (rendered_anything)
	{
		global_lightmap_control.log.end();
	}

	print_lightmap_statistics();
}

static void get_parameters_from_structure_lightmap(structure_lightmap const *lightmap)
{
	global_lightmap_control.search_distance_lower_bound = lightmap->search_distance_lower_bound == 0.0f ? 1.0f : lightmap->search_distance_lower_bound;
	global_lightmap_control.search_distance_upper_bound = lightmap->search_distance_upper_bound == 0.0f ? 1.0f : lightmap->search_distance_upper_bound;
	global_lightmap_control.luminels_per_world_unit = lightmap->luminels_per_world_unit == 0.0f ? 3.0f : lightmap->luminels_per_world_unit;
	global_lightmap_control.output.white_reference = lightmap->output_white_reference == 0.0f ? 1.0f : lightmap->output_white_reference;
	global_lightmap_control.output.black_reference = lightmap->output_black_reference == 0.0f ? 0.0f : lightmap->output_black_reference;
	global_lightmap_control.output.schlick_parameter = lightmap->output_schlick_parameter == 0.0f ? 4.5f : lightmap->output_schlick_parameter;
	global_lightmap_control.diffuse_map_scale = lightmap->diffuse_map_scale == 0.0f ? 1.5f : lightmap->diffuse_map_scale;
	global_lightmap_control.sun_scale = lightmap->sun_scale == 0.0f ? 100.0f : lightmap->sun_scale;
	global_lightmap_control.sky_scale = lightmap->sky_scale == 0.0f ? 1.0f : lightmap->sky_scale;
	global_lightmap_control.indirect_scale = lightmap->indirect_scale == 0.0f ? 1.0f : lightmap->indirect_scale;
	global_lightmap_control.prt_scale = lightmap->prt_scale == 0.0f ? 1.0f : lightmap->prt_scale;
	global_lightmap_control.surface_light_scale = lightmap->surface_light_scale == 0.0f ? 1.0f : lightmap->surface_light_scale;
	global_lightmap_control.scenario_light_scale = lightmap->scenario_light_scale == 0.0f ? 1.0f : lightmap->scenario_light_scale;
}

static bool load_scenario(wchar_t const *scenario_name)
{
	bool loaded = false;
	game_options options;

	game_initialize();
	tag_set_progress_callback(NULL);
	game_options_new(&options);
	options.game_mode = _game_mode_tool;
	csstrnzcpy(options.scenario_path, scenario_name, NUMBEROF(options.scenario_path));
	tag_set_progress_callback(NULL);
	if (main_game_load_map(&options))
	{
		game_initialize_for_new_map(&options);
		game_create_objects();
		loaded = true;
	}

	return loaded;
}

static bool lightmap_tags_are_read_only()
{
	bool read_only = true;

	if (global_lightmap_control.slave_index == NONE)
	{
		read_only = !tool_can_save_tag(global_lightmap_control.output_bitmap_group.get_tag_index(), false) || !tool_can_save_tag(global_lightmap_control.editable_structure_lightmap.get_tag_index(), false);
	}
	else
	{
		read_only = !tool_can_save_tag(global_lightmap_control.radiance_bitmap_group.get_tag_index(), false) || !tool_can_save_tag(global_lightmap_control.editable_structure_lightmap.get_tag_index(), false);
	}

	return read_only;
}

/* The photons near a point, seen as directions; the name is a guess. */
void incident_radiosity_estimate(i_nug_owner *proxy, real_point3d const *point, real_vector3d const *normal, real_vector3d *incident_radiosity)
{
	std::vector<real_vector3d, c_lightmap_allocator<real_vector3d > > collected_samples;

	collected_samples.reserve(k_expected_incident_sample_count);

	long manager_count = global_lightmap_control.light_transport_managers.size();

	for (long manager_index = 0; manager_index < manager_count; manager_index++)
	{
		global_lightmap_control.light_transport_managers[manager_index]->incident_radiosity_estimate(proxy, point, normal, &collected_samples);
	}
	select_incident_radiosity(point, normal, &collected_samples, incident_radiosity);
}

/* nobody calls it; the name is a guess */
void get_no_radiance(long unused0, long unused1, real_rgb_radiance *radiance)
{
	radiance->red = radiance->green = radiance->blue = 0.0f;
}

/* Casts a few rays from the point: from inside of the geometry they hit the backs of triangles. */
bool lightmap_point_is_outside_geometry(real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal)
{
	real surface_offset = 0.001f;
	long const ray_count = 7;
	real_point3d offset_point;
	long back_count = 0;
	long front_count = 0;

	if (global_lightmap_control.role != _lightmap_role_merge)
	{
		point_from_line3d(point, geometric_normal, surface_offset, &offset_point);
		for (long ray_index = 0; ray_index < ray_count; ray_index++)
		{
			real_vector3d cast_direction;
			s_nu_grid_ray ray_info;
			s_nu_grid_hit hit_info;
			real_linear_rgb_color garbage;

			random_diffuse_vector(geometric_normal, &cast_direction);
			lightmap_ray_new(&offset_point, &cast_direction, true, false, &ray_info);
			if (lightmap_test_ray_with_transmission(NULL, &ray_info, &hit_info, &garbage))
			{
				real cosine = dot_product3d(&cast_direction, &hit_info.geometric_normal);

				if (cosine > 0.0f)
				{
					front_count++;
				}
				else
				{
					back_count++;
				}
			}
			else
			{
				front_count++;
			}
		}
	}

	return front_count <= 1;
}

/* The light that a point on a surface sends on, and the direction from which most of it comes. */
void compute_light_value(long triangle_index, real_point3d const *point, real_vector3d const *normal, real_vector3d const *geometric_normal, real_rgb_radiance *result, bool unused, real_vector3d *incident_direction)
{
	real surface_offset = k_light_probe_surface_offset;
	real_rgb_radiance out_radiance;
	real_point3d offset_point;
	s_nu_grid_ray_origin ray_origin;
	real luminel_size = 1.0f / (global_lightmap_control.pixel_sample_count * global_lightmap_control.luminels_per_world_unit);

	*incident_direction = *global_zero_vector3d;
	out_radiance.red = out_radiance.green = out_radiance.blue = 0.0f;
	point_from_line3d(point, geometric_normal, surface_offset, &offset_point);
	global_lightmap_statistics.compute_light_value_count += 1.0;

	if (global_lightmap_control.add_debug_points)
	{
		static bool add_debug_report = true;
		static long debug_report_index;

		if (add_debug_report)
		{
			add_debug_report = false;
			debug_report_index = match_report_silent(THIS_FILE, 1102)(global_lightmap_control.error_report, "test", "test");
		}
		wprintf(c_string_resource(3800).c_str());
		global_lightmap_control.error_report->add_vertex(debug_report_index, point, 0.01f, global_real_argb_blue);
	}

	if (false)
	{
		out_radiance.red = 1.0f;
		set_real_vector3d(incident_direction, 0.0f, 0.0f, 1.0f);
	}
	else if (global_lightmap_control.role != _lightmap_role_merge)
	{
		if (lightmap_ray_origin_from_point(&offset_point, &ray_origin))
		{
			if (global_lightmap_control.monte_carlo_theta_sample_count >= 0)
			{
				real_vector3d average_scaled_indirect_radiance_vector = *global_zero_vector3d;
				real_vector3d biggest_scaled_direct_radiance_vector = *global_zero_vector3d;
				real maximum_magnitude = 0.0f;
				long manager_count = global_lightmap_control.light_transport_managers.size();

				for (long manager_index = 0; manager_index < manager_count; manager_index++)
				{
					real_rgb_radiance direct_radiance;
					real_vector3d light_direction_scaled_by_radiance;

					if (global_lightmap_control.current_proxy)
					{
						global_lightmap_control.light_transport_managers[manager_index]->direct_radiance_at_point(global_lightmap_control.current_proxy, triangle_index, &offset_point, normal, geometric_normal, &ray_origin, &direct_radiance, &light_direction_scaled_by_radiance);

						real magnitude = magnitude3d(&light_direction_scaled_by_radiance);

						if (magnitude > maximum_magnitude)
						{
							maximum_magnitude = magnitude;
							biggest_scaled_direct_radiance_vector = light_direction_scaled_by_radiance;
						}
					}
					else
					{
						wprintf(c_string_resource(3801).c_str());
						exit(1);
					}
					out_radiance.red += direct_radiance.red * global_lightmap_control.global_diffuse_reflection;
					out_radiance.green += direct_radiance.green * global_lightmap_control.global_diffuse_reflection;
					out_radiance.blue += direct_radiance.blue * global_lightmap_control.global_diffuse_reflection;
				}

				if (global_lightmap_control.monte_carlo_theta_sample_count > 0)
				{
					real_rgb_radiance indirect_incoming_radiance;
					real_vector3d light_direction_scaled_by_radiance;
					real_xyz_radiance indirect_incoming_radiance_xyz;

					monte_carlo_radiance_estimate(&offset_point, normal, geometric_normal, &ray_origin, &indirect_incoming_radiance, &average_scaled_indirect_radiance_vector, &light_direction_scaled_by_radiance);
					rgb_radiance_to_xyz(&indirect_incoming_radiance, &indirect_incoming_radiance_xyz);
					scale_vector3d(&average_scaled_indirect_radiance_vector, indirect_incoming_radiance_xyz.y, &average_scaled_indirect_radiance_vector);

					real magnitude = magnitude3d(&light_direction_scaled_by_radiance);

					if (magnitude > maximum_magnitude)
					{
						maximum_magnitude = magnitude;
						biggest_scaled_direct_radiance_vector = light_direction_scaled_by_radiance;
					}
					out_radiance.red += global_lightmap_control.global_diffuse_reflection * indirect_incoming_radiance.red;
					out_radiance.green += global_lightmap_control.global_diffuse_reflection * indirect_incoming_radiance.green;
					out_radiance.blue += global_lightmap_control.global_diffuse_reflection * indirect_incoming_radiance.blue;
				}

				real indirect_magnitude = normalize3d(&average_scaled_indirect_radiance_vector);
				real direct_magnitude = normalize3d(&biggest_scaled_direct_radiance_vector);
				real_vector3d local_incident_radiosity_vector;
				real direction_scale;

				if (indirect_magnitude > direct_magnitude)
				{
					direction_scale = 0.5f;
					local_incident_radiosity_vector = average_scaled_indirect_radiance_vector;
				}
				else
				{
					/* the more one light stands out, the harder are the shadows of a bump map */
					direction_scale = MIN(0.5f, FLOOR(direct_magnitude, 0.001f) / FLOOR(indirect_magnitude, 0.001f)) + 0.5f;
					local_incident_radiosity_vector = biggest_scaled_direct_radiance_vector;
				}
				scale_vector3d(&local_incident_radiosity_vector, direction_scale, incident_direction);
				if (false)
				{
					static bool add_debug_report = true;
					static long debug_report_index;

					if (add_debug_report)
					{
						add_debug_report = false;
						debug_report_index = match_report_silent(THIS_FILE, 1229)(global_lightmap_control.error_report, "test", "test");
					}
					global_lightmap_control.error_report->add_vector(debug_report_index, point, &local_incident_radiosity_vector, direction_scale * 0.1f, global_real_argb_blue);
				}
			}
			else
			{
				long manager_count = global_lightmap_control.light_transport_managers.size();

				for (long manager_index = 0; manager_index < manager_count; manager_index++)
				{
					real_rgb_radiance incoming_radiance;

					if (global_lightmap_control.current_proxy)
					{
						global_lightmap_control.light_transport_managers[manager_index]->indirect_radiance_estimate(global_lightmap_control.current_proxy, &offset_point, normal, &incoming_radiance);
					}
					else
					{
						wprintf(c_string_resource(3801).c_str());
						exit(1);
					}
					out_radiance.red += global_lightmap_control.global_diffuse_reflection * incoming_radiance.red;
					out_radiance.green += global_lightmap_control.global_diffuse_reflection * incoming_radiance.green;
					out_radiance.blue += global_lightmap_control.global_diffuse_reflection * incoming_radiance.blue;
				}
			}
		}
	}

	*result = out_radiance;
}

void gather_lights()
{
	if (!global_lightmap_control.disable_scenario_lights)
	{
		for (long light_index = lights_iterate_first_index(); light_index != NONE; light_index = lights_iterate_next_index(light_index))
		{
			light_datum const *light = light_get(light_index);
			bool light_is_static = false;

			if (light->scenario_light_index != NONE)
			{
				light_is_static = true;
			}
			else if (light->object_attachment_index != NONE)
			{
				object_datum const *object = object_get(light->attached_object_index);

				if (object->object.object_identifier.get_type() == _object_type_scenery)
				{
					light_is_static = true;
				}
			}
			if (light_is_static)
			{
				c_point_light_lightmap_light *lightmap_light = match_new(THIS_FILE, 1314, c_point_light_lightmap_light);

				if (lightmap_light->submit_scenario_light(light_index))
				{
					lightmap_add_light(lightmap_light);
				}
				else
				{
					match_delete(THIS_FILE, 1323, lightmap_light);
				}
			}
		}
	}

	build_structure_lights();

	long scenery_count = global_scenario_get()->scenery.count;

	for (long scenery_object_index = 0; scenery_object_index < scenery_count; scenery_object_index++)
	{
		build_scenery_object_lights(scenery_object_index);
	}
}

static void build_all_sky_lights()
{
	long sky_count = global_scenario_get()->sky_references.count;

	for (long sky_index = 0; sky_index < sky_count; sky_index++)
	{
		build_sky_lights(sky_index, TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1354, global_scenario_get())->sky_references, sky_index, tag_reference const)->index);
	}
}

/* The programs cannot use a bitmap that is larger than this. */
static void shrink_output_bitmaps()
{
	bitmap_group *editable_group = global_lightmap_control.editable_bitmap_group.get();

	for (long bitmap_index = 0; bitmap_index < editable_group->bitmaps.count; bitmap_index++)
	{
		bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1368, editable_group)->bitmaps, bitmap_index, bitmap_data const);

		if (MAX(bitmap->width, bitmap->height) > k_maximum_lightmap_bitmap_size)
		{
			short scale = MAX(bitmap->width, bitmap->height) / k_maximum_lightmap_bitmap_size;

			error(_error_silent, c_string_resource(3802).c_str());

			bitmap_data *shrunken_bitmap = bitmap_shrink(bitmap, scale, 0, 2.2f, false, false);

			bitmap_group_remove_bitmap(editable_group, bitmap_index);
			bitmap_group_insert_bitmap(editable_group, bitmap_index, shrunken_bitmap);
			bitmap_delete(shrunken_bitmap);
		}
	}
}

void dispose_light_transport_managers()
{
	long manager_count = global_lightmap_control.light_transport_managers.size();

	for (long manager_index = 0; manager_index < manager_count; manager_index++)
	{
		match_delete(THIS_FILE, 1404, global_lightmap_control.light_transport_managers[manager_index]);
	}
	global_lightmap_control.light_transport_managers.clear();
}

static void set_lightmap_quality(wchar_t const *quality_setting)
{
	unsigned long setting_index;

	for (setting_index = 0; setting_index < NUMBEROF(g_quality_settings); setting_index++)
	{
		if (wcscmp(g_quality_settings[setting_index].name, quality_setting) == 0)
		{
			break;
		}
	}

	if (setting_index == NUMBEROF(g_quality_settings))
	{
		error(_error_silent, c_string_resource(3803).c_str());
		for (setting_index = 0; setting_index < NUMBEROF(g_quality_settings); setting_index++)
		{
			wprintf(c_string_resource(3804).c_str(), c_string_converter(g_quality_settings[setting_index].name).get_wide());
		}
		exit(-1);
	}

	global_lightmap_control.photon_count = g_quality_settings[setting_index].photon_count;
	global_lightmap_control.monte_carlo_theta_sample_count = g_quality_settings[setting_index].monte_carlo_theta_sample_count;
	global_lightmap_control.monte_carlo_phi_sample_count = global_lightmap_control.monte_carlo_theta_sample_count * 2;
	global_lightmap_control.pixel_sample_count = g_quality_settings[setting_index].pixel_sample_count;
	global_lightmap_control.store_direct_photons = g_quality_settings[setting_index].store_direct_photons;
	global_lightmap_control.radiance_estimate_scale = g_quality_settings[setting_index].radiance_estimate_scale;
	if (g_quality_settings[setting_index].checkerboard)
	{
		global_lightmap_control.checkerboard = true;
	}
}

bool lightmap_quality_setting_is_valid(wchar_t const *quality_setting, bool show_hidden)
{
	bool valid = false;
	unsigned long setting_index = 0;

	match_assert(THIS_FILE, 1472, quality_setting);
	for (setting_index = 0; setting_index < NUMBEROF(g_quality_settings); setting_index++)
	{
		if (wcscmp(g_quality_settings[setting_index].name, quality_setting) == 0)
		{
			if (!show_hidden && g_quality_settings[setting_index].hidden)
			{
			}
			else
			{
				valid = true;
				break;
			}
		}
	}

	return valid;
}

void lightmap_print_quality_settings(bool show_hidden)
{
	unsigned long setting_index = 0;

	for (setting_index = 0; setting_index < NUMBEROF(g_quality_settings); setting_index++)
	{
		if (!show_hidden && g_quality_settings[setting_index].hidden)
		{
		}
		else
		{
			wprintf(c_string_resource(3804).c_str(), c_string_converter(g_quality_settings[setting_index].name).get_wide());
		}
	}
}

/* What follows renders the scene from a camera point into a targa file, one color for each kind of thing that can go wrong. Only blocks that are switched off call it.
Names of the functions are a guess after the names of the files and the strings. */

/* the photons near the point; white stripes are the edges of the triangles */
static unsigned long lightmap_shade_photons(s_nu_grid_ray const *ray_info, real_matrix4x3 const *camera_matrix, void const *data)
{
	s_photon_picture_data const *picture_data = (s_photon_picture_data const *)data;
	long manager_index = picture_data->manager_index;
	real_linear_rgb_color primary_scale;
	s_nu_grid_hit hit_info;
	unsigned long result = 0;

	if (lightmap_test_ray_with_transmission(NULL, ray_info, &hit_info, &primary_scale))
	{
		real_point3d offset_position;
		real pixel_size;
		real_vector3d origin_to_hit;
		real distance;
		real_rgb_radiance radiance;
		i_nug_owner *proxy;
		bool near_edge;
		real_rgb_color rgb_color;

		vector_from_points3d(&ray_info->position, &hit_info.position, &origin_to_hit);
		distance = dot_product3d(&origin_to_hit, &camera_matrix->forward);
		pixel_size = fabs(distance) * picture_data->pixel_size;
		point_from_line3d(&hit_info.position, &hit_info.geometric_normal, 0.005f, &offset_position);
		radiance.red = 0.0f;
		radiance.green = 0.0f;
		radiance.blue = 0.0f;
		proxy = hit_info.element ? hit_info.element->get_owner() : NULL;
		global_lightmap_control.light_transport_managers[manager_index]->nearby_radiance_estimate(proxy, &offset_position, &hit_info.normal, pixel_size * 6.0f, &radiance);
		near_edge = hit_info.u < 0.01f || hit_info.v < 0.01f || hit_info.u + hit_info.v > 0.99f;
		if (near_edge)
		{
			radiance.green += 0.25f;
		}
		match_assert(THIS_FILE, 1660, radiance.red>=0.f && radiance.green>=0.f && radiance.blue>=0.f);
		radiance_to_pixel_color(&radiance, &rgb_color);
		result = real_rgb_color_to_pixel32(&rgb_color);
	}

	return result;
}

static unsigned long lightmap_shade_diffuse(s_nu_grid_ray const *ray_info, real_matrix4x3 const *camera_matrix, void const *data)
{
	real_linear_rgb_color primary_scale;
	s_nu_grid_hit hit_info;
	unsigned long result = 0;

	if (lightmap_test_ray_with_transmission(NULL, ray_info, &hit_info, &primary_scale))
	{
		real_linear_rgb_color linear_color;
		real_rgb_color color;

		lightmap_hit_get_reflectance(&hit_info, &linear_color, 1.0f);
		color_regamma(&linear_color, &color);
		color.red *= primary_scale.red;
		color.green *= primary_scale.green;
		color.blue *= primary_scale.blue;
		result = real_rgb_color_to_pixel32(&color);
	}

	return result;
}

static unsigned long lightmap_shade_indirect(s_nu_grid_ray const *ray_info, real_matrix4x3 const *camera_matrix, void const *data)
{
	real_linear_rgb_color primary_scale;
	s_nu_grid_hit hit_info;
	unsigned long result = 0;

	if (lightmap_test_ray_with_transmission(NULL, ray_info, &hit_info, &primary_scale))
	{
		real_rgb_radiance radiance;
		real_rgb_color color;

		lightmap_hit_get_indirect_illumination(&hit_info, &radiance);
		radiance_to_output_color(&radiance, (real_linear_rgb_color *)&color);
		color.red = PIN(color.red * 0.5, 0.0, 1.0);
		color.green = PIN(color.green * 0.5, 0.0, 1.0);
		color.blue = PIN(color.blue * 0.5, 0.0, 1.0);
		result = real_rgb_color_to_pixel32(&color);
	}

	return result;
}

/* red: no photons there; nobody calls it */
unsigned long lightmap_shade_photon_acceptance(s_nu_grid_ray const *ray_info, real_matrix4x3 const *camera_matrix, void const *data)
{
	real_linear_rgb_color primary_scale;
	s_nu_grid_hit hit_info;
	unsigned long result = 0;

	if (lightmap_test_ray_with_transmission(NULL, ray_info, &hit_info, &primary_scale))
	{
		bool dislikes_photons;
		real_linear_rgb_color linear_color;
		real_rgb_color color;

		dislikes_photons = lightmap_hit_dislikes_photons(&hit_info);
		lightmap_hit_get_reflectance(&hit_info, &linear_color, 1.0f);
		linear_color.red = linear_color.red * 0.5f + 0.5f;
		linear_color.green = linear_color.green * 0.5f + 0.5f;
		linear_color.blue = linear_color.blue * 0.5f + 0.5f;
		color_regamma(&linear_color, &color);
		if (dislikes_photons)
		{
			color.green *= 0.3f;
			color.blue *= 0.3f;
		}
		else
		{
			color.red *= 0.3f;
			color.blue *= 0.3f;
		}
		result = real_rgb_color_to_pixel32(&color);
	}

	return result;
}

static void lightmap_render_photon_pictures(char const *camera_name)
{
	long const dimension = 600;
	real const pixel_size = 0.75f / dimension;
	long manager_count = global_lightmap_control.light_transport_managers.size();

	for (long manager_index = 0; manager_index < manager_count; manager_index++)
	{
		s_photon_picture_data data;
		char filename[20];

		data.manager_index = manager_index;
		data.pixel_size = pixel_size;
		sprintf_s(filename, sizeof(filename), "%s_%d.tga", camera_name, manager_index);
		lightmap_render_picture(dimension, camera_name, filename, lightmap_shade_photons, &data);
	}
}

static void lightmap_render_picture(long dimension, char const *camera_name, char const *filename, lightmap_picture_shader shader, void const *data)
{
	scenario *scenario = global_scenario_get();
	long camera_count = scenario->cutscene_camera_points.count;
	long camera_index;

	for (camera_index = 0; camera_index < camera_count; camera_index++)
	{
		scenario_cutscene_camera_point const *camera_point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1581, scenario)->cutscene_camera_points, camera_index, scenario_cutscene_camera_point const);

		if (strcmp(camera_name, camera_point->name) == 0)
		{
			break;
		}
	}

	if (camera_index != camera_count)
	{
		scenario_cutscene_camera_point const *camera_point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1589, scenario)->cutscene_camera_points, camera_index, scenario_cutscene_camera_point const);
		real_vector3d up;
		real_vector3d forward;
		real_matrix4x3 camera_matrix;

		vectors3d_from_euler_angles3d(&forward, &up, &camera_point->orientation);
		matrix4x3_from_point_and_vectors(&camera_matrix, &camera_point->position, &forward, &up);
		lightmap_trace_picture(dimension, &camera_matrix, filename, shader, data);
	}
	else
	{
		error(_error_log, c_string_resource(3807).c_str(), c_string_converter(camera_name).get_wide());
	}
}

static void lightmap_trace_picture(long dimension, real_matrix4x3 const *camera_matrix, char const *filename, lightmap_picture_shader shader, void const *data)
{
	long width = dimension;
	long height = dimension;
	bitmap_data *bitmap = bitmap_2d_new((short)width, (short)height, 0, _bitmap_format_a8r8g8b8, 0);

	wprintf(c_string_resource(3805).c_str(), c_string_converter(filename).get_wide());
	for (long y = 0; y < height; y++)
	{
		for (long x = 0; x < width; x++)
		{
			real_vector3d view_plane_point;
			real_vector3d worldspace_vector;
			s_nu_grid_ray ray_info;
			unsigned long pixel = 0;
			real pixel_size = 0.75f / dimension;

			set_real_vector3d(&view_plane_point, 1.0f, 1.0f - 2.0f * x / width, 1.0f - 2.0f * y / height);
			normalize3d(&view_plane_point);
			matrix4x3_transform_vector(camera_matrix, &view_plane_point, &worldspace_vector);
			lightmap_ray_new(&camera_matrix->position, &worldspace_vector, true, true, &ray_info);
			pixel = shader(&ray_info, camera_matrix, data);
			*(unsigned long *)bitmap_2d_address(bitmap, (short)x, (short)(height - y - 1), 0) = pixel;
		}
		wprintf(c_string_resource(3806).c_str());
	}

	s_file_reference reference;

	file_reference_create_from_path(&reference, filename, false);
	targa_export(&reference, bitmap);
	bitmap_delete(bitmap);
	wprintf(c_string_resource(2856).c_str());
}

static void lightmap_render_indirect_picture(char const *camera_name)
{
	long const dimension = 800;
	char filename[20];

	sprintf_s(filename, sizeof(filename), "%s_re.tga", camera_name);
	lightmap_render_picture(dimension, camera_name, filename, lightmap_shade_indirect, NULL);
}

static void lightmap_render_diffuse_picture(char const *camera_name)
{
	long const dimension = 800;
	char filename[20];

	sprintf_s(filename, sizeof(filename), "%s_diffuse.tga", camera_name);
	lightmap_render_picture(dimension, camera_name, filename, lightmap_shade_diffuse, NULL);
}

void save_light_probes()
{
	structure_lightmap_group const *group = TAG_BLOCK_GET_ELEMENT(&global_lightmap_control.editable_structure_lightmap.get()->groups, 0, structure_lightmap_group const);

	saved_light_probes.clear();
	if (group->lighting_environments.count > 0)
	{
		structure_lightmap_lighting_environment const *first_probe = TAG_BLOCK_GET_ELEMENT(&group->lighting_environments, 0, structure_lightmap_lighting_environment const);

		for (long probe_index = 0; probe_index < group->lighting_environments.count; probe_index++)
		{
			s_saved_light_probe info;

			csmemset(&info, 0, sizeof(info));

			structure_lightmap_lighting_environment const *probe = TAG_BLOCK_GET_ELEMENT(&group->lighting_environments, probe_index, structure_lightmap_lighting_environment const);

			info.sample_point = probe->sample_point;
			info.color_tint = probe->color_tint;
			info.bump_direction = probe->bump_direction;
			info.rotation_axis = probe->rotation_axis;
			info.rotation_speed = probe->rotation_speed;
			info.procedural_override = probe->procedural_override;
			info.procedural_parameter0 = probe->procedural_parameter0;
			info.procedural_parameter1 = probe->procedural_parameter1;
			info.flags = probe->flags;
			csmemcpy(info.red_coefficients, probe->red_coefficients, sizeof(info.red_coefficients));
			csmemcpy(info.green_coefficients, probe->green_coefficients, sizeof(info.green_coefficients));
			csmemcpy(info.blue_coefficients, probe->blue_coefficients, sizeof(info.blue_coefficients));
			saved_light_probes.add_element(&info);
		}
	}
}

void compute_light_probes()
{
	structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&global_lightmap_control.editable_structure_lightmap.get()->groups, 0, structure_lightmap_group);

	{
		long instance_count = global_lightmap_control.world_proxy->m_instanced_geometries.size();

		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			c_poop_instance_proxy *instance = global_lightmap_control.world_proxy->m_instanced_geometries[instance_index];

			if (instance && instance->m_only_for_light_probes)
			{
				instance->m_grid_element->set_active(true);
			}
		}
	}
	if (global_lightmap_control.light_probes_only)
	{
		tag_block_resize(&group->lighting_environments, 0);
	}

	long lighting_count = global_scenario_get()->structure_bsp_lighting.count;
	long lighting_index;

	for (lighting_index = 0; lighting_index < lighting_count; lighting_index++)
	{
		scenario_structure_bsp_lighting const *lighting = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2266, global_scenario_get())->structure_bsp_lighting, lighting_index, scenario_structure_bsp_lighting const);

		if (strcmp(global_lightmap_control.structure_bsp_reference->structure_bsp.name, lighting->structure_bsp.name) == 0)
		{
			break;
		}
	}

	if (lighting_index != lighting_count)
	{
		scenario_structure_bsp_lighting const *lighting = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2274, global_scenario_get())->structure_bsp_lighting, lighting_index, scenario_structure_bsp_lighting const);
		long point_count = lighting->lighting_points.count;

		for (long point_index = 0; point_index < point_count; point_index++)
		{
			real_point3d const *point = TAG_BLOCK_GET_ELEMENT(&lighting->lighting_points, point_index, real_point3d const);
			char name[80];

			sprintf_s(name, sizeof(name), "probe_%d", point_index);
			tag_block_add_element(&group->lighting_environments);

			structure_lightmap_lighting_environment *probe = TAG_BLOCK_GET_ELEMENT(&group->lighting_environments, point_index, structure_lightmap_lighting_environment);

			probe->sample_point = *point;
			probe->specular_bitmap_index = NONE;

			bool procedural = false;
			bool keep_coefficients = false;

			for (long saved_probe_index = 0; saved_probe_index < saved_light_probes.count; saved_probe_index++)
			{
				s_saved_light_probe info = saved_light_probes.element(saved_probe_index);

				if (distance3d(&info.sample_point, &probe->sample_point) < k_light_probe_sample_point_tolerance)
				{
					probe->color_tint = info.color_tint;
					probe->bump_direction = info.bump_direction;
					probe->rotation_axis = info.rotation_axis;
					probe->rotation_speed = info.rotation_speed;
					probe->procedural_override = (short)info.procedural_override;
					probe->procedural_parameter0 = info.procedural_parameter0;
					probe->procedural_parameter1 = info.procedural_parameter1;
					probe->flags = info.flags;
					if (probe->procedural_override)
					{
						procedural = true;
					}
					if (TEST_FLAG(probe->flags, _light_probe_keep_coefficients_bit))
					{
						keep_coefficients = true;
						csmemcpy(probe->red_coefficients, info.red_coefficients, sizeof(probe->red_coefficients));
						csmemcpy(probe->green_coefficients, info.green_coefficients, sizeof(probe->green_coefficients));
						csmemcpy(probe->blue_coefficients, info.blue_coefficients, sizeof(probe->blue_coefficients));
					}
				}
			}

			if (!procedural && !keep_coefficients)
			{
				compute_light_probe(point, probe->red_coefficients, probe->green_coefficients, probe->blue_coefficients, &probe->mean_incoming_light_direction, (real_rgb_radiance *)&probe->incoming_light_intensity, 0, name);
			}
		}
	}

	{
		long instance_count = global_lightmap_control.world_proxy->m_instanced_geometries.size();

		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			c_poop_instance_proxy *instance = global_lightmap_control.world_proxy->m_instanced_geometries[instance_index];

			if (instance && instance->m_only_for_light_probes)
			{
				instance->m_grid_element->set_active(false);
			}
		}
	}
}

/* Renders what a point sees into a cube map and finds the spherical harmonics that come closest to it. */
static void compute_light_probe(real_point3d const *point, real (&red_coefficients)[k_light_probe_coefficient_count], real (&green_coefficients)[k_light_probe_coefficient_count], real (&blue_coefficients)[k_light_probe_coefficient_count], real_vector3d *mean_direction, real_rgb_radiance *mean_radiance, long unused, char const *name)
{
	bool const write_cube_map = true;
	long const cube_map_dimension = k_light_probe_cube_map_dimension;
	s_nu_grid_ray_origin ray_origin;
	real_rgb_radiance zero_radiance = {0.0f, 0.0f, 0.0f};
	real total_solid_angle = 0.0f;
	real total_brightness = 0.0f;
	real average_brightness = 0.0f;
	long pixel_count = 0;
	long theta_sample_count = global_lightmap_control.monte_carlo_theta_sample_count;
	long phi_sample_count = global_lightmap_control.monte_carlo_phi_sample_count;

	global_lightmap_control.monte_carlo_theta_sample_count = k_light_probe_theta_sample_count;
	global_lightmap_control.monte_carlo_phi_sample_count = k_light_probe_phi_sample_count;
	csmemset(red_coefficients, 0, k_light_probe_coefficient_count * sizeof(real));
	csmemset(green_coefficients, 0, k_light_probe_coefficient_count * sizeof(real));
	csmemset(blue_coefficients, 0, k_light_probe_coefficient_count * sizeof(real));
	set_real_vector3d(mean_direction, 0.0f, 0.0f, 0.0f);
	mean_radiance->red = mean_radiance->green = mean_radiance->blue = 0.0f;

	if (lightmap_ray_origin_from_point(point, &ray_origin))
	{
		wchar_t buff[256];
		c_hdr_cube_map cubemap(cube_map_dimension);

		cubemap.begin();
		swprintf_s(buff, NUMBEROF(buff), c_string_resource(5129).c_str(), c_string_converter(name).get_wide());
		lightmap_progress_new(buff);
		while (cubemap.next())
		{
			long pixel_index = cubemap.get_pixel_index();
			if (pixel_index % 10 == 0)
			{
				lightmap_progress_update(pixel_index, cubemap.get_pixel_count());
			}

			real_vector3d sample_vector;
			s_nu_grid_ray ray_info;
			s_nu_grid_hit hit_info;
			real_linear_rgb_color tint_color;
			real_rgb_radiance radiance;
			long unused_count = 0;

			cubemap.get_vector(&sample_vector);
			lightmap_ray_new(point, &sample_vector, true, false, &ray_info);
			if (lightmap_test_ray_with_transmission(&ray_origin, &ray_info, &hit_info, &tint_color))
			{
				if (hit_info.type != _nu_grid_hit_type_sky)
				{
					if (!global_lightmap_control.checkerboard)
					{
						real_point3d cast_point;

						point_from_line3d(&hit_info.position, &hit_info.geometric_normal, k_light_probe_surface_offset, &cast_point);
						global_lightmap_control.current_proxy = hit_info.element->get_owner();
						{
							real_vector3d garbage;

							compute_light_value(hit_info.triangle_index, &cast_point, &hit_info.normal, &hit_info.geometric_normal, &radiance, false, &garbage);
						}

						real_linear_rgb_color diffuse_reflectance;
						real_xyz_radiance radiance_xyz;

						lightmap_hit_get_reflectance(&hit_info, &diffuse_reflectance, 0.5f);
						scale_reflectance(&diffuse_reflectance, lightmap_hit_get_diffuse_scale(&hit_info));
						diffuse_reflectance.red *= global_lightmap_control.global_diffuse_reflection;
						diffuse_reflectance.green *= global_lightmap_control.global_diffuse_reflection;
						diffuse_reflectance.blue *= global_lightmap_control.global_diffuse_reflection;
						radiance.red *= diffuse_reflectance.red;
						radiance.green *= diffuse_reflectance.green;
						radiance.blue *= diffuse_reflectance.blue;
						global_lightmap_control.current_proxy = NULL;
						rgb_radiance_to_xyz(&radiance, &radiance_xyz);
						if (radiance_xyz.x + radiance_xyz.y + radiance_xyz.z > 0.0f)
						{
							scale_xyz_radiance(&radiance_xyz, global_lightmap_control.indirect_scale);
						}
						xyz_radiance_to_rgb(&radiance_xyz, &radiance);

						/* and the lights themselves, which are in no lightmap */
						long manager_count = global_lightmap_control.light_transport_managers.size();
						for (long manager_index = 0; manager_index < manager_count; manager_index++)
						{
							real_rgb_radiance local_radiance;

							global_lightmap_control.light_transport_managers[manager_index]->prt_radiance_along_ray(&ray_info, &hit_info, &local_radiance);
							radiance.red += local_radiance.red;
							radiance.green += local_radiance.green;
							radiance.blue += local_radiance.blue;
						}
					}
					else
					{
						radiance.red = radiance.green = radiance.blue = 0.0f;
					}
				}
				else
				{
					long sun_light_count = global_lightmap_control.sun_lights.size();
					long sun_light_index;
					real_xyz_radiance radiance_xyz;

					sky_radiance_along_vector(lightmap_hit_get_sky_index(&hit_info), &sample_vector, &radiance, true);
					rgb_radiance_to_xyz(&radiance, &radiance_xyz);
					if (radiance_xyz.x + radiance_xyz.y + radiance_xyz.z > 0.0f)
					{
						scale_xyz_radiance(&radiance_xyz, global_lightmap_control.sky_scale);
					}
					xyz_radiance_to_rgb(&radiance_xyz, &radiance);
					for (sun_light_index = 0; sun_light_index < sun_light_count; sun_light_index++)
					{
						real_rgb_radiance sun_radiance;

						global_lightmap_control.sun_lights[sun_light_index]->prt_radiance_along_ray(&ray_info, &hit_info, &sun_radiance);
						radiance.red += sun_radiance.red;
						radiance.green += sun_radiance.green;
						radiance.blue += sun_radiance.blue;
					}
				}
			}
			else
			{
				radiance.red = radiance.green = radiance.blue = 0.0f;
			}

			cubemap.set_pixel(&radiance);
			total_brightness += radiance.red * 0.3f + radiance.green * 0.59f + radiance.blue * 0.11f;
			pixel_count++;
		}
		lightmap_progress_done();

		average_brightness = total_brightness / pixel_count;
		real exposure = average_brightness > 0.0001f ? k_light_probe_average_radiance / average_brightness : 0.0f;

		cubemap.begin();
		swprintf_s(buff, NUMBEROF(buff), c_string_resource(5130).c_str(), c_string_converter(name).get_wide());
		lightmap_progress_new(buff);
		while (cubemap.next())
		{
			long pixel_index = cubemap.get_pixel_index();
			if (pixel_index % 10 == 0)
			{
				lightmap_progress_update(pixel_index, cubemap.get_pixel_count());
			}

			real_vector3d sample_vector;
			real_rgb_radiance radiance;
			real_xyz_radiance radiance_xyz;

			cubemap.get_vector(&sample_vector);
			cubemap.get_pixel(&radiance);
			rgb_radiance_to_xyz(&radiance, &radiance_xyz);
			if (radiance_xyz.x + radiance_xyz.y + radiance_xyz.z > 0.0f)
			{
				scale_xyz_radiance(&radiance_xyz, exposure);
			}
			xyz_radiance_to_rgb(&radiance_xyz, &radiance);
			cubemap.set_pixel(&radiance);

			real solid_angle = cubemap.get_solid_angle();
			real local_coefficients[k_light_probe_coefficient_count];
			long coefficient_index;

			total_solid_angle += solid_angle;
			{
				real_vector3d sample_light_vector = sample_vector;
				real_xyz_radiance local_radiance_xyz;

				rgb_radiance_to_xyz(&radiance, &local_radiance_xyz);
				scale_vector3d(&sample_light_vector, solid_angle * local_radiance_xyz.y, &sample_light_vector);
				add_vectors3d(mean_direction, &sample_light_vector, mean_direction);
			}
			mean_radiance->red += radiance.red * solid_angle;
			mean_radiance->green += radiance.green * solid_angle;
			mean_radiance->blue += radiance.blue * solid_angle;

			/* the game's third axis is the second of the harmonics */
			std::swap(sample_vector.j, sample_vector.k);
			sh_eval_direction(local_coefficients, k_light_probe_harmonics_order, &sample_vector);
			for (coefficient_index = 0; coefficient_index < k_light_probe_coefficient_count; coefficient_index++)
			{
				red_coefficients[coefficient_index] += local_coefficients[coefficient_index] * solid_angle * radiance.red;
				green_coefficients[coefficient_index] += local_coefficients[coefficient_index] * solid_angle * radiance.green;
				blue_coefficients[coefficient_index] += local_coefficients[coefficient_index] * solid_angle * radiance.blue;
			}
		}
		lightmap_progress_done();

		for (long coefficient_index = 0; coefficient_index < k_light_probe_coefficient_count; coefficient_index++)
		{
			red_coefficients[coefficient_index] *= 4.0f * _pi / total_solid_angle;
			green_coefficients[coefficient_index] *= 4.0f * _pi / total_solid_angle;
			blue_coefficients[coefficient_index] *= 4.0f * _pi / total_solid_angle;
		}
		mean_radiance->red /= total_solid_angle;
		mean_radiance->green /= total_solid_angle;
		mean_radiance->blue /= total_solid_angle;

		{
			real temp[k_light_probe_coefficient_count];
			real_matrix3x3 mat;

			csmemset(&mat, 0, sizeof(mat));
			mat.forward.i = 1.0f;
			mat.left.k = 1.0f;
			mat.up.j = 1.0f;
			sh_scale(temp, k_light_probe_harmonics_order, red_coefficients, 1.0f);
			sh_rotate(red_coefficients, k_light_probe_harmonics_order, &mat, temp);
			sh_scale(temp, k_light_probe_harmonics_order, green_coefficients, 1.0f);
			sh_rotate(green_coefficients, k_light_probe_harmonics_order, &mat, temp);
			sh_scale(temp, k_light_probe_harmonics_order, blue_coefficients, 1.0f);
			sh_rotate(blue_coefficients, k_light_probe_harmonics_order, &mat, temp);
		}

		if (normalize3d(mean_direction) == 0.0f)
		{
			set_real_vector3d(mean_direction, 0.0f, 0.0f, 1.0f);
		}

		if (write_cube_map)
		{
			char filename[80];

			sprintf_s(filename, sizeof(filename), "%s.float", name);
			cubemap.write(filename);
		}
	}

	global_lightmap_control.monte_carlo_theta_sample_count = theta_sample_count;
	global_lightmap_control.monte_carlo_phi_sample_count = phi_sample_count;
}

c_hdr_cube_map::c_hdr_cube_map(long dimension) :
	m_dimension(dimension),
	m_pixels(dimension * 3 * (dimension * 4))
{
	set_real_vector3d(&m_face_normals[0], 0.0f, 0.0f, 1.0f);
	set_real_vector3d(&m_face_normals[1], -1.0f, 0.0f, 0.0f);
	set_real_vector3d(&m_face_normals[2], 0.0f, 1.0f, 0.0f);
	set_real_vector3d(&m_face_normals[3], 1.0f, 0.0f, 0.0f);
	set_real_vector3d(&m_face_normals[4], 0.0f, 0.0f, -1.0f);
	set_real_vector3d(&m_face_normals[5], 0.0f, -1.0f, 0.0f);
	set_real_vector3d(&m_face_axes[0], 0.0f, -1.0f, 0.0f);
	set_real_vector3d(&m_face_axes[1], 0.0f, 0.0f, 1.0f);
	set_real_vector3d(&m_face_axes[2], 0.0f, 0.0f, 1.0f);
	set_real_vector3d(&m_face_axes[3], 0.0f, 0.0f, 1.0f);
	set_real_vector3d(&m_face_axes[4], 0.0f, 1.0f, 0.0f);
	set_real_vector3d(&m_face_axes[5], 0.0f, 0.0f, -1.0f);
	set_point2d(&m_face_positions[0], m_dimension, 0);
	set_point2d(&m_face_positions[1], 0, m_dimension);
	set_point2d(&m_face_positions[2], m_dimension, m_dimension);
	set_point2d(&m_face_positions[3], 2 * m_dimension, m_dimension);
	set_point2d(&m_face_positions[4], m_dimension, 2 * m_dimension);
	set_point2d(&m_face_positions[5], m_dimension, 3 * m_dimension);
}

/* Goes on to the next pixel; false behind the last one. */
bool c_hdr_cube_map::next()
{
	bool done = false;

	if (m_face_index == NONE)
	{
		m_face_index = 0;
		m_u_index = 0;
		m_v_index = 0;
		m_u = 2.0f * ((m_u_index + 0.5f) / m_dimension) - 1.0f;
		m_v = 2.0f * ((m_v_index + 0.5f) / m_dimension) - 1.0f;
		cross_product3d(&m_face_normals[m_face_index], &m_face_axes[m_face_index], &m_other_face_axis);
		normalize3d(&m_other_face_axis);
	}
	else
	{
		m_u_index++;
		if (m_u_index == m_dimension)
		{
			m_u_index = 0;
			m_v_index++;
			if (m_v_index == m_dimension)
			{
				m_v_index = 0;
				m_face_index++;
				if (m_face_index == k_face_count)
				{
					done = true;
				}

				/* behind the last face this reads the axes, as the original does */
				cross_product3d(&m_face_normals[m_face_index], &m_face_axes[m_face_index], &m_other_face_axis);
				normalize3d(&m_other_face_axis);
			}
			m_v = 2.0f * ((m_v_index + 0.5f) / m_dimension) - 1.0f;
		}
		m_u = 2.0f * ((m_u_index + 0.5f) / m_dimension) - 1.0f;
	}

	return !done;
}

void c_hdr_cube_map::get_vector(real_vector3d *vector) const
{
	real u = 2.0f * (m_u_index / (real)(m_dimension - 1)) - 1.0f;
	real v = 2.0f * (m_v_index / (real)(m_dimension - 1)) - 1.0f;

	switch (m_face_index)
	{
	case 0:
		vector->i = u;
		vector->j = v;
		vector->k = 1.0f;
		break;
	case 3:
		vector->i = 1.0f;
		vector->j = -u;
		vector->k = -v;
		break;
	case 2:
		vector->i = u;
		vector->j = 1.0f;
		vector->k = -v;
		break;
	case 5:
		vector->i = u;
		vector->j = -1.0f;
		vector->k = v;
		break;
	case 4:
		vector->i = u;
		vector->j = -v;
		vector->k = -1.0f;
		break;
	case 1:
		vector->i = -1.0f;
		vector->j = u;
		vector->k = -v;
		break;
	}
	normalize3d(vector);
}

real c_hdr_cube_map::get_solid_angle() const
{
	real u = 2.0f * (m_u_index / (real)(m_dimension - 1)) - 1.0f;
	real v = 2.0f * (m_v_index / (real)(m_dimension - 1)) - 1.0f;

	return 4.0f / ((1.0f + u * u + v * v) * sqrtf(1.0f + u * u + v * v));
}

long c_hdr_cube_map::get_pixel_index() const
{
	return m_dimension * m_dimension * m_face_index + m_dimension * m_v_index + m_u_index;
}

long c_hdr_cube_map::get_pixel_count() const
{
	return m_dimension * m_dimension * k_face_count;
}

void c_hdr_cube_map::write(char const *filename)
{
	FILE *fp = NULL;

	if (!fopen_s(&fp, filename, "wb"))
	{
		fwrite(&m_pixels[0], sizeof(real_rgb_radiance), m_pixels.size(), fp);
		fclose(fp);
	}
}

void c_hdr_cube_map::set_pixel(real_rgb_radiance const *radiance)
{
	long bitmap_index = (m_face_positions[m_face_index].y + m_v_index) * m_dimension * 3 + m_face_positions[m_face_index].x + m_u_index;

	m_pixels[bitmap_index] = *radiance;
}

void c_hdr_cube_map::get_pixel(real_rgb_radiance *radiance)
{
	long bitmap_index = (m_face_positions[m_face_index].y + m_v_index) * m_dimension * 3 + m_face_positions[m_face_index].x + m_u_index;

	*radiance = m_pixels[bitmap_index];
}

void print_lightmap_statistics()
{
	double total_raytest_count = 1.0 + global_lightmap_statistics.photon_raytest_count + global_lightmap_statistics.find_photons_raytest_count + global_lightmap_statistics.sun_raytest_count + global_lightmap_statistics.point_light_raytest_count + global_lightmap_statistics.surface_light_raytest_count + global_lightmap_statistics.indirect_radiance_raytest_count;
	double raytest_count = 1.0 + global_lightmap_statistics.sun_raytest_count + global_lightmap_statistics.point_light_raytest_count + global_lightmap_statistics.surface_light_raytest_count + global_lightmap_statistics.indirect_radiance_raytest_count;

	error(_error_silent, c_string_resource(3809).c_str());
	error(_error_silent, c_string_resource(3810).c_str(), global_lightmap_statistics.photon_count);

	double photon_percentage = 100.0 * global_lightmap_statistics.photon_raytest_count / total_raytest_count;
	error(_error_silent, c_string_resource(3811).c_str(), (real)global_lightmap_statistics.photon_raytest_count, (real)photon_percentage);
	error(_error_silent, c_string_resource(3812).c_str(), (real)global_lightmap_statistics.find_photons_count);

	double find_photons_percentage = 100.0 * global_lightmap_statistics.find_photons_raytest_count / total_raytest_count;
	error(_error_silent, c_string_resource(3813).c_str(), (real)global_lightmap_statistics.find_photons_raytest_count, (real)find_photons_percentage);
	error(_error_silent, c_string_resource(3814).c_str(), (real)global_lightmap_statistics.compute_light_value_count);
	error(_error_silent, c_string_resource(3815).c_str(), (real)global_lightmap_statistics.sun_test_count);

	double sun_percentage = 100.0 * global_lightmap_statistics.sun_raytest_count / raytest_count;
	error(_error_silent, c_string_resource(3816).c_str(), (real)global_lightmap_statistics.sun_raytest_count, (real)sun_percentage);
	error(_error_silent, c_string_resource(3817).c_str(), (real)global_lightmap_statistics.point_light_test_count);

	double point_light_percentage = 100.0 * global_lightmap_statistics.point_light_raytest_count / raytest_count;
	error(_error_silent, c_string_resource(3818).c_str(), (real)global_lightmap_statistics.point_light_raytest_count, (real)point_light_percentage);
	error(_error_silent, c_string_resource(3819).c_str(), (real)global_lightmap_statistics.surface_light_test_count);

	double surface_light_percentage = 100.0 * global_lightmap_statistics.surface_light_raytest_count / raytest_count;
	error(_error_silent, c_string_resource(3820).c_str(), (real)global_lightmap_statistics.surface_light_raytest_count, (real)surface_light_percentage);

	double indirect_radiance_percentage = 100.0 * global_lightmap_statistics.indirect_radiance_raytest_count / raytest_count;
	error(_error_silent, c_string_resource(3821).c_str(), (real)global_lightmap_statistics.indirect_radiance_raytest_count, (real)indirect_radiance_percentage);
}

/* Markers in the structure can restrict the lightmaps to the clusters around them. */
void compute_unlit_clusters()
{
	structure_bsp *structure = global_structure_bsp_get();
	long cull_marker_count = 0;
	long marker_count = structure->markers.count;

	csmemset(global_lightmap_control.unlit_clusters, NONE, sizeof(global_lightmap_control.unlit_clusters));
	csmemset(global_lightmap_control.unrasterized_clusters, NONE, sizeof(global_lightmap_control.unrasterized_clusters));
	global_lightmap_control.all_clusters_lit = false;

	for (long marker_index = 0; marker_index < marker_count; marker_index++)
	{
		s_structure_bsp_marker const *marker = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3154, structure)->markers, marker_index, s_structure_bsp_marker const);

		if (strcmp(marker->name, "lightmap_cull_pvs") == 0)
		{
			mark_visible_clusters(&marker->position, true);
			cull_marker_count++;
		}
		else if (strcmp(marker->name, "lightmap_cull") == 0)
		{
			mark_visible_clusters(&marker->position, false);
			cull_marker_count++;
		}
	}

	if (false)
	{
		real_point3d temp_point = {23.51f, -70.85f, 4.32f};

		mark_visible_clusters(&temp_point, false);
		cull_marker_count++;
	}

	if (!cull_marker_count && !global_lightmap_control.checkerboard)
	{
		csmemset(global_lightmap_control.unlit_clusters, 0, sizeof(global_lightmap_control.unlit_clusters));
		csmemset(global_lightmap_control.unrasterized_clusters, 0, sizeof(global_lightmap_control.unrasterized_clusters));
		global_lightmap_control.all_clusters_lit = true;
	}
}

/* The clusters that a marker can see get lightmaps; the cluster of the marker always gets light. */
static void mark_visible_clusters(real_point3d const *point, bool only_potentially_visible)
{
	structure_bsp const *structure = global_structure_bsp_get();
	location point_location;

	scenario_location_from_point(&point_location, point);
	if (point_location.cluster_index == NONE)
	{
		wprintf(c_string_resource(3822).c_str());
	}
	else
	{
		unsigned long *pvs = structure_bsp_get_cluster_pvs(structure, point_location.cluster_index);
		long cluster_count = structure->clusters.count;

		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 3207, global_lightmap_control.unrasterized_clusters), point_location.cluster_index, false);
		for (long cluster_index = 0; cluster_index < cluster_count; cluster_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 3211, pvs), cluster_index))
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 3213, global_lightmap_control.unlit_clusters), cluster_index, false);
				if (only_potentially_visible)
				{
					BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 3217, global_lightmap_control.unrasterized_clusters), cluster_index, false);
				}
			}
		}
	}
}

static void delete_unneeded_tags()
{
	wprintf(c_string_resource(3823).c_str());

	unsigned long tags_to_delete[] = {'effe', 'wphi', 'unhi', 'part', 'pmov', 'snd!', 'lsnd', 'phmo'};
	long const group_tag_count = NUMBEROF(tags_to_delete);

	for (long group_index = 0; group_index < group_tag_count; group_index++)
	{
		tag_iterator iterator;

		tag_iterator_new(&iterator, tags_to_delete[group_index]);

		long tag_index = tag_iterator_next(&iterator);

		while (tag_index != NONE)
		{
			tag_unload(tag_index);
			tag_index = tag_iterator_next(&iterator);
		}
	}
	wprintf(c_string_resource(2856).c_str());
}
