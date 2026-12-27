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

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\lightmap_render_model.cpp"

enum
{
	k_maximum_render_model_sections = 256,
	k_render_model_grid_dimension = 7
};

#define k_lightmap_random_seed 0xCAFEBEEF

/* ---------- globals */

/* the sections that have been lit already: levels of detail can share them */
static unsigned long lightmapped_sections[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_render_model_sections)];

/* ---------- code */

void initialize_render_model_lightmap_globals()
{
	initialize_lightmap_globals(false);
	csmemset(lightmapped_sections, 0, sizeof(lightmapped_sections));
	global_lightmap_control.photon_count = 50000;
	global_lightmap_control.monte_carlo_theta_sample_count = 8;
	global_lightmap_control.monte_carlo_phi_sample_count = 16;
	global_lightmap_control.luminels_per_world_unit = 16.0f;
	global_lightmap_control.pixel_sample_count = 2;
	global_lightmap_control.store_direct_photons = false;
	global_lightmap_control.radiance_estimate_scale = 1.0f;
	global_lightmap_control.sun_distance = 10.0f;
}

bool c_lightmap_editable_bitmap_group::load_and_nuke(char const *name)
{
	m_tag_index = tag_loaded(BITMAP_GROUP_TAG, name);
	if (m_tag_index != NONE)
	{
		tag_orphan(m_tag_index);
	}
	m_tag_index = tag_new(BITMAP_GROUP_TAG, name);

	return m_tag_index != NONE;
}

static bool create_render_model_lightmap_bitmap_groups(char const *render_model_name)
{
	char lightmap_bitmap_path[1024];
	char lightmap_truecolor_bitmap_path[1024];
	bool success;

	csnzprintf(lightmap_bitmap_path, sizeof(lightmap_bitmap_path), "%s_lightmap_bitmaps", render_model_name);
	csnzprintf(lightmap_truecolor_bitmap_path, sizeof(lightmap_truecolor_bitmap_path), "%s_lightmap_truecolor_bitmaps", render_model_name);

	success = global_lightmap_control.output_bitmap_group.load_and_nuke(lightmap_bitmap_path);
	match_vassert(THIS_FILE, 176, success, "global_lightmap_control.output_bitmap_group.load_and_nuke(lightmap_bitmap_path) failed");
	success = global_lightmap_control.editable_bitmap_group.load_and_nuke(lightmap_truecolor_bitmap_path);
	match_vassert(THIS_FILE, 178, success, "global_lightmap_control.editable_bitmap_group.load_and_nuke(lightmap_truecolor_bitmap_path) failed");

	return success;
}

inline render_model_permutation const *get_first_permutation(tag_block const *regions, long region_index)
{
	render_model_region const *region = TAG_BLOCK_GET_ELEMENT(regions, region_index, render_model_region const);

	return TAG_BLOCK_GET_ELEMENT(&region->permutations, 0, render_model_permutation const);
}

inline render_model_section *get_section(long render_model_index, long section_index)
{
	render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);

	return TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
}

/* Returns false if every section of this level of detail has been lit with another one. */
static bool import_render_model(long render_model_index, long level_of_detail, c_world_proxy *world_proxy)
{
	render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
	c_lightmap_intermediate_geometry *geometry = match_new(THIS_FILE, 265, c_lightmap_intermediate_geometry);
	tag_block const *materials = &render_model->materials;
	tag_block const *regions;
	bool found_new_section;
	long region_count;
	long region_index;

	geometry->add_materials(materials);
	found_new_section = false;
	regions = &render_model->regions;
	region_count = regions->count;
	lightmap_progress_new("importing render model for LOD");
	for (region_index = 0; region_index < region_count; region_index++)
	{
		long section_index = get_first_permutation(regions, region_index)->section_indices[level_of_detail];
		render_model_section *section;
		render_model_section_data const *section_data;
		unsigned long mask = FLAG(section_index & (LONG_BITS - 1));
		unsigned long word = lightmapped_sections[section_index >> LONG_BITS_BITS];

		if (!(word & mask))
		{
			found_new_section = true;
			lightmapped_sections[section_index >> LONG_BITS_BITS] |= mask;
		}

		section = get_section(render_model_index, section_index);
		section_data = render_model_section_get_cached_section_data(section);
		section->flags.set(_render_model_section_geometry_postprocessed_bit, false);
		geometry->add_section(&section_data->section, section_index, global_identity4x3, false, false, false);
		lightmap_progress_update(region_index, region_count);
	}
	lightmap_progress_done();

	if (found_new_section)
	{
		geometry->finish_building(NULL, NONE);
		world_proxy->m_structure_proxy->m_grid = match_new(THIS_FILE, 312, c_nug)(k_render_model_grid_dimension);
		world_proxy->m_structure_proxy->m_grid->add_geometry(geometry, NONE, false);

		c_nug *grid = world_proxy->m_structure_proxy->m_grid;

		grid->m_owner = world_proxy->m_structure_proxy;
		world_proxy->m_structure_proxy->m_intermediate_geometry = geometry;

		long region_count = regions->count;

		for (region_index = 0; region_index < region_count; region_index++)
		{
			long section_index = get_first_permutation(regions, region_index)->section_indices[level_of_detail];
			render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section const);
			c_render_model_section_proxy *section_proxy;

			render_model_section_get_cached_section_data(section);
			section_proxy = match_new(THIS_FILE, 337, c_render_model_section_proxy);
			section_proxy->m_section_index = section_index;
			world_proxy->m_structure_proxy->m_render_model_sections.push_back(section_proxy);
			world_proxy->m_structure_proxy->m_render_model_section_vertices.push_back(match_new(THIS_FILE, 342, c_lightmap_vector<s_rasterized_vertex>));
		}

		for (region_index = 0; region_index < region_count; region_index++)
		{
			render_model_region const *region = TAG_BLOCK_GET_ELEMENT(regions, region_index, render_model_region const);
render_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, 0, render_model_permutation const);
long section_index = permutation->section_indices[level_of_detail];
			render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section const);
			render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);

			find_glowy_surfaces_in_section(&section_data->section, materials, global_identity4x3, false);
		}
	}

	return found_new_section;
}

static void write_to_render_model(long render_model_index)
{
	render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
	c_structure_proxy const *proxy = global_lightmap_control.world_proxy->m_structure_proxy;
	long section_proxy_count = proxy->m_render_model_sections.size();

	for (long section_proxy_index = 0; section_proxy_index < section_proxy_count; section_proxy_index++)
	{
		c_render_model_section_proxy const *section_proxy = proxy->m_render_model_sections[section_proxy_index];
		std::vector<s_rasterized_vertex, c_lightmap_allocator<s_rasterized_vertex > > const *lightmap_vertices = proxy->m_render_model_section_vertices[section_proxy_index];

		if (section_proxy && lightmap_vertices)
		{
			render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_proxy->m_section_index, render_model_section);
			render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);
			geometry_vertex *raw_vertices = (geometry_vertex *)section_data->section.raw_vertices.address;
			long lightmap_vertex_count = lightmap_vertices->size();
			long raw_vertex_count;

			section->section_info.section_lighting_flags |= FLAG(1) | FLAG(2);
			raw_vertex_count = section_data->section.raw_vertices.count;
			for (long raw_vertex_index = 0; raw_vertex_index < raw_vertex_count; raw_vertex_index++)
			{
				*(real_rgb_color *)raw_vertices[raw_vertex_index].primary_lightmap_color = *global_real_rgb_black;
				raw_vertices[raw_vertex_index].primary_lightmap_incident_direction = *global_zero_vector3d;
			}

			for (long lightmap_vertex_index = 0; lightmap_vertex_index < lightmap_vertex_count; lightmap_vertex_index++)
			{
				s_rasterized_vertex const *rasterized_vertex = &(*lightmap_vertices)[lightmap_vertex_index];
				c_lightmap_intermediate_vertex const *lightmap_vertex = &proxy->m_intermediate_geometry->m_intermediate_vertices[rasterized_vertex->vertex_index];

				match_assert(THIS_FILE, 446, lightmap_vertex->m_section_index==section_proxy->m_section_index);
				*(real_rgb_color *)raw_vertices[lightmap_vertex->m_section_vertex_index].primary_lightmap_color = rasterized_vertex->color;
				raw_vertices[lightmap_vertex->m_section_vertex_index].primary_lightmap_incident_direction = rasterized_vertex->incident_direction;
			}
		}
	}
}

void render_render_model_level_of_detail_lightmaps(long source_index, long render_model_index, long level_of_detail)
{
	global_lightmap_control.world_proxy = match_new(THIS_FILE, 189, c_world_proxy);

	if (import_render_model(source_index, level_of_detail, global_lightmap_control.world_proxy))
	{
		long manager_count;

		global_lightmap_control.world_proxy->m_structure_proxy->m_grid->build(false);
		global_lightmap_control.nu_grid = global_lightmap_control.world_proxy->m_structure_proxy->m_grid;
		build_light_transport_managers();
		manager_count = global_lightmap_control.light_transport_managers.size();
		for (long manager_index = 0; manager_index < manager_count; manager_index++)
		{
			char buff[80];

			csnzprintf(buff, sizeof(buff), "(manager %d of %d)", manager_index + 1, manager_count);
			global_lightmap_control.light_transport_managers[manager_index]->cast_photons(buff);
		}
		global_lightmap_control.world_proxy->prepare_photon_maps();
		global_lightmap_control.world_proxy->compute_indirect_illumination_entries();
		printf("done computing r.e. entries\n");
		global_lightmap_control.world_proxy->prepare_rasterization();
		printf("done computing i.i. entries\n");
		lightmap_progress_new("rasterizing");
		global_lightmap_control.world_proxy->rasterize();
		lightmap_progress_done();
		printf("done rasterizing\n");
		write_to_render_model(render_model_index);
	}

	match_delete(THIS_FILE, 253, global_lightmap_control.world_proxy);
}

void render_render_model_lightmaps(char const *name)
{
	long source_index;
	long render_model_index;

	printf("lightmapping render model %s...\n", name);
	c_compressed_euler_angles2d::build_table();
	geometry_vertex_buffer_interface_set(&lightmap_vertex_buffer_interface);
	game_state_initialize();
	random_math_initialize();
	initialize_render_model_lightmap_globals();
	random_seed_allow_use();
	set_random_seed(k_lightmap_random_seed);

	source_index = tag_load(RENDER_MODEL_DEFINITION_TAG, name, 0);
	tag_orphan(source_index);
	render_model_index = tag_load(RENDER_MODEL_DEFINITION_TAG, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
	if (render_model_index != NONE && create_render_model_lightmap_bitmap_groups(name))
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
			printf("ERROR: tags can't be saved (sure you checked them out]\n");
		}
	}
	else
	{
		printf("ERROR: couldn't load render model %s (or bitmap)\n", name);
	}
}

void generate_render_model_lightmaps(char **arguments)
{
	render_render_model_lightmaps(arguments[0]);
}
