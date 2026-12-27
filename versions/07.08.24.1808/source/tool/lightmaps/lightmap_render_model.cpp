/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/debug_memory.h"
#include "cseries/track_memory.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/lightmaps/light_transport_manager.h"
#include "tool/lightmaps/lightmap_datum.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmap_proxy.h"
#include "tool/lightmaps/lightmap_render_model.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"
#include "tool/lightmaps/nu_grid.h"
#include "tool/lightmaps/photon_map.h"
#include "tool/tool.h"
#include "architect/h2alang/h2alang.h"

#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\lightmap_render_model.cpp"

enum
{
	k_maximum_render_model_sections = 256,
	k_render_model_grid_dimension = 7
};

#define k_lightmap_random_seed 0xCAFEBEEF

/* ---------- prototypes */

static void initialize_render_model_lightmap_globals();
static bool create_render_model_lightmap_bitmap_groups(char const *render_model_name);
static void render_render_model_level_of_detail_lightmaps(long source_index, long render_model_index, long level_of_detail);
static bool import_render_model(long render_model_index, long level_of_detail, c_world_proxy *world_proxy);
static void import_render_model_section(long render_model_index, long section_index, c_lightmap_geometry *geometry);
static void write_to_render_model(long render_model_index);

/* ---------- globals */

static struct
{
	/* the sections that have been lit already: levels of detail can share them */
	long lightmapped_sections[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_render_model_sections)];
} lightmap_render_model_globals;

/* ---------- code */

void render_render_model_lightmaps(wchar_t const *name)
{
	long render_model_index = NONE;
	char name_char[260];
	long source_index;

	wprintf(c_string_resource(3855).c_str(), c_string_converter(name).get_wide());
	c_compressed_euler_angles2d::build_table();
	geometry_vertex_buffer_interface_set(&lightmap_vertex_buffer_interface);
	game_state_initialize();
	random_math_initialize();
	initialize_render_model_lightmap_globals();
	random_seed_allow_use();
	set_random_seed(k_lightmap_random_seed);
	if (!WideCharToMultiByte(CP_UTF8, 0, name, -1, name_char, sizeof(name_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 111, false);
	}

	source_index = tag_load(RENDER_MODEL_DEFINITION_TAG, name_char, 0);
	tag_orphan(source_index);
	render_model_index = tag_load(RENDER_MODEL_DEFINITION_TAG, name_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
	if (render_model_index != NONE && create_render_model_lightmap_bitmap_groups((char const *)name))
	{
		if (tool_can_save_tag(render_model_index, true))
		{
			for (long level_of_detail = 5; level_of_detail >= 0; level_of_detail--)
			{
				render_render_model_level_of_detail_lightmaps(source_index, render_model_index, level_of_detail);
			}
			tag_save(render_model_index);
		}
		else
		{
			wprintf(c_string_resource(3856).c_str());
		}
	}
	else
	{
		wprintf(c_string_resource(3857).c_str(), c_string_converter(name).get_wide());
	}
}

void generate_render_model_lightmaps(wchar_t **arguments)
{
	render_render_model_lightmaps(arguments[0]);
}

static void initialize_render_model_lightmap_globals()
{
	initialize_lightmap_globals(false);
	csmemset(lightmap_render_model_globals.lightmapped_sections, 0, sizeof(lightmap_render_model_globals.lightmapped_sections));
	global_lightmap_control.photon_count = 50000;
	global_lightmap_control.monte_carlo_theta_sample_count = 8;
	global_lightmap_control.monte_carlo_phi_sample_count = 16;
	global_lightmap_control.luminels_per_world_unit = 16.0f;
	global_lightmap_control.pixel_sample_count = 2;
	global_lightmap_control.store_direct_photons = false;
	global_lightmap_control.radiance_estimate_scale = 1.0f;
	global_lightmap_control.sun_distance = 10.0f;
}

static bool create_render_model_lightmap_bitmap_groups(char const *render_model_name)
{
	char lightmap_bitmap_path[1024];
	char lightmap_truecolor_bitmap_path[1024];
	bool success;

	csnzprintf(lightmap_bitmap_path, sizeof(lightmap_bitmap_path), "%s_lightmap_bitmaps", render_model_name);
	csnzprintf(lightmap_truecolor_bitmap_path, sizeof(lightmap_truecolor_bitmap_path), "%s_lightmap_truecolor_bitmaps", render_model_name);

	success = global_lightmap_control.output_bitmap_group.load_and_nuke(lightmap_bitmap_path);
	match_vassert(THIS_FILE, 182, success, "global_lightmap_control.output_bitmap_group.load_and_nuke(lightmap_bitmap_path) failed");
	success = global_lightmap_control.editable_bitmap_group.load_and_nuke(lightmap_truecolor_bitmap_path);
	match_vassert(THIS_FILE, 184, success, "global_lightmap_control.editable_bitmap_group.load_and_nuke(lightmap_truecolor_bitmap_path) failed");

	return success;
}

static void render_render_model_level_of_detail_lightmaps(long source_index, long render_model_index, long level_of_detail)
{
	global_lightmap_control.world_proxy = match_new(THIS_FILE, 195, c_world_proxy);

	bool found_new_section = true;

	found_new_section = import_render_model(source_index, level_of_detail, global_lightmap_control.world_proxy);
	if (found_new_section)
	{
		global_lightmap_control.world_proxy->m_structure_proxy->m_grid->build(false);
		global_lightmap_control.nu_grid = global_lightmap_control.world_proxy->m_structure_proxy->m_grid;
		build_light_transport_managers();

		long manager_count = global_lightmap_control.light_transport_managers.size();

		for (long manager_index = 0; manager_index < manager_count; manager_index++)
		{
			char buff[80];

			csnzprintf(buff, sizeof(buff), "(manager %d of %d)", manager_index + 1, manager_count);
			global_lightmap_control.light_transport_managers[manager_index]->cast_photons(buff);
		}
		global_lightmap_control.world_proxy->prepare_photon_maps();
		global_lightmap_control.world_proxy->compute_indirect_illumination_entries();
		wprintf(c_string_resource(3858).c_str());
		global_lightmap_control.world_proxy->prepare_rasterization();
		wprintf(c_string_resource(3859).c_str());
		lightmap_progress_new(c_string_resource(5145).c_str());
		global_lightmap_control.world_proxy->rasterize();
		lightmap_progress_done();
		wprintf(c_string_resource(3860).c_str());
		write_to_render_model(render_model_index);
	}

	match_delete(THIS_FILE, 259, global_lightmap_control.world_proxy);
}

/* Returns false if every section of this level of detail has been lit with another one. */
static bool import_render_model(long render_model_index, long level_of_detail, c_world_proxy *world_proxy)
{
	render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
	c_lightmap_geometry *geometry = match_new(THIS_FILE, 271, c_lightmap_geometry);
	bool result = true;
	bool found_new_section;

	geometry->add_materials(&render_model->materials);
	found_new_section = false;

	long region_count = render_model->regions.count;

	lightmap_progress_new(c_string_resource(4972).c_str());
	for (long region_index = 0; region_index < region_count; region_index++)
	{
		render_model_region const *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region const);
		render_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, 0, render_model_permutation const);
		long section_index = permutation->section_indices[level_of_detail];

		if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 293, lightmap_render_model_globals.lightmapped_sections), section_index))
		{
			found_new_section = true;
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 296, lightmap_render_model_globals.lightmapped_sections), section_index, true);
		}
		import_render_model_section(render_model_index, section_index, geometry);
		lightmap_progress_update(region_index, region_count);
	}
	result = found_new_section;
	lightmap_progress_done();

	if (result)
	{
		geometry->finish_building(NULL, NONE);
		world_proxy->m_structure_proxy->m_grid = match_new(THIS_FILE, 318, c_nug)(k_render_model_grid_dimension);
		world_proxy->m_structure_proxy->m_grid->add_geometry(geometry, NONE, false);
		world_proxy->m_structure_proxy->m_grid->set_owner(world_proxy->m_structure_proxy);
		world_proxy->m_structure_proxy->m_intermediate_geometry = geometry;

		long region_count = render_model->regions.count;
		long region_index;

		for (region_index = 0; region_index < region_count; region_index++)
		{
			render_model_region const *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region const);
			render_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, 0, render_model_permutation const);
			long section_index = permutation->section_indices[level_of_detail];
			render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section const);
			render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);
			c_render_model_section_proxy *render_model_section_proxy = match_new(THIS_FILE, 343, c_render_model_section_proxy);

			render_model_section_proxy->m_section_index = section_index;
			world_proxy->m_structure_proxy->m_render_model_sections.push_back(render_model_section_proxy);
			world_proxy->m_structure_proxy->m_render_model_section_vertices.push_back(match_new(THIS_FILE, 348, s_scenario_object_section_data));
		}
		for (region_index = 0; region_index < region_count; region_index++)
		{
			render_model_region const *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region const);
			render_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, 0, render_model_permutation const);
			long section_index = permutation->section_indices[level_of_detail];
			render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section const);
			render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);
			geometry_vertex const *raw_vertices = (geometry_vertex const *)tag_block_get_address(&section_data->section.raw_vertices);

			find_glowy_surfaces_in_section(&section_data->section, &render_model->materials, global_identity4x3, false);
		}
	}

	return result;
}

static void import_render_model_section(long render_model_index, long section_index, c_lightmap_geometry *geometry)
{
	render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
	render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
	render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);
	geometry_vertex const *raw_vertices = (geometry_vertex const *)tag_block_get_address(&section_data->section.raw_vertices);

	section->flags.set(_render_model_section_geometry_postprocessed_bit, false);
	geometry->add_section(&section_data->section, section_index, global_identity4x3, false, false, false);
}

static void write_to_render_model(long render_model_index)
{
	render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
	c_structure_proxy *proxy = global_lightmap_control.world_proxy->m_structure_proxy;
	long section_proxy_count = proxy->m_render_model_sections.size();

	for (long section_proxy_index = 0; section_proxy_index < section_proxy_count; section_proxy_index++)
	{
		c_render_model_section_proxy *section_proxy = proxy->m_render_model_sections[section_proxy_index];
		s_scenario_object_section_data *lightmap_vertices = proxy->m_render_model_section_vertices[section_proxy_index];

		if (section_proxy && lightmap_vertices)
		{
			render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_proxy->m_section_index, render_model_section);
			render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);
			geometry_vertex *raw_vertices = (geometry_vertex *)tag_block_get_address(&section_data->section.raw_vertices);
			long lightmap_vertex_count = lightmap_vertices->size();
			long lightmap_vertex_index;

			SET_FLAG(section->section_info.section_lighting_flags, 2, true);
			SET_FLAG(section->section_info.section_lighting_flags, _geometry_section_has_lightmap_incident_radiosity_bit, true);

			long raw_vertex_count = section_data->section.raw_vertices.count;

			for (long raw_vertex_index = 0; raw_vertex_index < raw_vertex_count; raw_vertex_index++)
			{
				geometry_vertex *raw_vertex = &raw_vertices[raw_vertex_index];

				*(real_rgb_color *)raw_vertex->primary_lightmap_color = *global_real_rgb_black;
				raw_vertex->primary_lightmap_incident_direction = *global_zero_vector3d;
			}
			for (lightmap_vertex_index = 0; lightmap_vertex_index < lightmap_vertex_count; lightmap_vertex_index++)
			{
				s_per_vertex_lightmap_data const *rasterized_vertex = &(*lightmap_vertices)[lightmap_vertex_index];
				c_lightmap_vertex const *lightmap_vertex = &proxy->m_intermediate_geometry->m_intermediate_vertices[rasterized_vertex->vertex_index];

				match_assert(THIS_FILE, 452, lightmap_vertex->m_section_index==section_proxy->m_section_index);
				*(real_rgb_color *)raw_vertices[lightmap_vertex->m_section_vertex_index].primary_lightmap_color = rasterized_vertex->color;
				raw_vertices[lightmap_vertex->m_section_vertex_index].primary_lightmap_incident_direction = rasterized_vertex->incident_direction;
			}
		}
	}
}
