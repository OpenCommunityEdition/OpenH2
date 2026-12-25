/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "data_mining/data_mining.h"
#include "geometry/geometry_definitions_new.h"
#include "memory/static_arrays.h"
#include "models/render_model_definitions.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_section_visibility.h"
#include "render/render_visible_geometry.h"
#include "render/shader_extern_info.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "visibility/visibility_collection.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\render\\render_visible_geometry.cpp"

enum
{
	k_maximum_render_visible_sections = 850,
	k_maximum_section_extern_shaders = 192
};

unsigned long const k_render_visible_section_lightmap_instance_none = MASK(k_packed_lightmap_instance_bit_count);
unsigned long const k_render_visible_section_model_group_none = MASK(k_packed_model_group_bit_count);
unsigned long const k_render_visible_section_section_index_none = MASK(k_packed_section_bit_count);

/* ---------- types */

struct s_render_visible_model_group_info
{
	real zsort_key;
	real_point3d center;
	real_rectangle2d screen_extents;
	long type;
};

struct s_render_visible_globals
{
	c_static_array<s_render_visible_section, k_maximum_render_visible_sections> render_visible_sections;
	long render_visible_section_count;
	long camera_section_count;
	c_visibility_collection *visibility_collection;
	c_static_array<byte, k_maximum_render_visible_sections> section_screen_pixels_div_4;
	c_static_array<byte, k_maximum_render_visible_sections> section_extern_shader_index_indices;
	c_static_array<long, k_maximum_section_extern_shaders> section_extern_shader_indices;
	long section_extern_shader_count;
	c_static_array<s_render_visible_model_group_info, k_maximum_model_groups> model_group_info;
	long model_group_count;
};

/* ---------- prototypes */

static unsigned long render_visible_geometry_get_lighting_model(long render_model_index, long lightmap_instance_index, long object_index);

/* ---------- globals */

s_render_visible_globals g_render_visible_globals;
bool debug_visible_section_info = false;
bool g_debug_model_groups_merge_nothing = false;
bool g_debug_model_groups_merge_everything = false;

/* ---------- code */

void render_visible_geometry_visibility_frame_begin(c_visibility_collection *collection)
{
	g_render_visible_globals.visibility_collection = collection;
}

void render_visible_geometry_sections_reset(void)
{
	match_assert(THIS_FILE, 100, g_render_visible_globals.visibility_collection!=NULL);

	if (g_render_visible_globals.visibility_collection->get_collection_type() == _visibility_collection_type_camera)
	{
		s_render_visible_model_group_info model_group_info;

		g_render_visible_globals.camera_section_count = 0;
		g_render_visible_globals.render_visible_section_count = 0;
		g_render_visible_globals.section_extern_shader_count = 0;
		csmemset(&model_group_info, 0, sizeof(model_group_info));
		g_render_visible_globals.model_group_info.set_all(model_group_info);
		g_render_visible_globals.model_group_count = 0;
	}
	else
	{
		g_render_visible_globals.render_visible_section_count = g_render_visible_globals.camera_section_count;
	}

	if (debug_visible_section_info)
	{
		char string[256];

		sprintf(
			string,
			"cleared %s",
			g_render_visible_globals.visibility_collection->get_collection_type() == _visibility_collection_type_camera ? "camera" :
				g_render_visible_globals.visibility_collection->get_collection_type() == _visibility_collection_type_light ? "dynamic light" : "lightmap shadow");
		display_debug_string(string);
	}
}

void render_visible_geometry_create_sections_from_visibility(bool render_attached_objects)
{
	match_assert(THIS_FILE, 132, g_render_visible_globals.visibility_collection);

	g_render_visible_globals.visibility_collection->create_render_visible_sections_from_items(render_attached_objects);
}

short render_visible_geometry_add_section(
	long flags,
	long render_model_index,
	unsigned long section_index,
	long skinning_memory_index,
	unsigned long skinning_matrix_count,
	short lightmap_instance_index,
	unsigned long region_index,
	shader_extern_info *extern_info,
	short region_cluster_memory,
	byte alpha,
	real_matrix4x3 const *world_transform,
	long effect_shader_index,
	real screen_pixels,
	long model_group_index,
	long model_group_type,
	bool merge_nothing,
	bool merge_everything,
	bool effect_is_active_camouflage,
	real active_camouflage_amount,
	real effect_amount,
	real zsort_key,
	word model_zsort_offset_enum,
	real_point3d const *center,
	real radius)
{
	static long maximum_section_usage = 300;
	static bool warned_about_extern_shaders = false;

	long array_index = g_render_visible_globals.render_visible_section_count++;

	if (array_index < k_maximum_render_visible_sections && section_index != NONE)
	{
		s_render_visible_section *section = render_visible_geometry_get_section(array_index);
		geometry_section *geometry_section;

		match_assert(THIS_FILE, 177, section_index<1<<k_packed_section_bit_count);
		match_assert(THIS_FILE, 178, lightmap_instance_index<1<<k_packed_lightmap_instance_bit_count);
		match_assert(THIS_FILE, 179, region_index<1<<k_packed_model_region_bit_count);
		match_assert(THIS_FILE, 180, model_group_index<1<<k_packed_model_group_bit_count);
		match_assert(THIS_FILE, 181, model_zsort_offset_enum<1<<k_packed_zsort_enum_bit_count);

		if (array_index > maximum_section_usage)
		{
			maximum_section_usage = array_index + 100;
			data_mine_insert_memory_usage("SECTION LIST", array_index);
#ifdef DEBUG
			error(_error_silent, "render section usage hit %d", array_index);
#endif
		}

		section->flags = flags;
		section->geometry_index = render_model_index;
		section->section_index = section_index;
		section->skinning_memory_index = skinning_memory_index;
		section->skinning_matrix_count = skinning_matrix_count;
		section->lightmap_instance_index = lightmap_instance_index;
		section->region_index = region_index;
		section->extern_info = extern_info;
		section->alpha = alpha;
		section->world_transform = world_transform;
		section->model_group_index = model_group_index;
		section->model_zsort_offset_enum = model_zsort_offset_enum;

		if (section->model_group_index != k_render_visible_section_model_group_none)
		{
			g_render_visible_globals.model_group_count = MAX(g_render_visible_globals.model_group_count, section->model_group_index + 1);
			match_vassert(THIS_FILE, 214, g_render_visible_globals.model_group_count<=NUMBEROF(g_render_visible_globals.model_group_info), "too many groups - see render_visible_geometry.cpp and talk to Bernie or Ben");
			g_render_visible_globals.model_group_info[section->model_group_index].type = model_group_type;
		}

		if (section->model_group_index != k_render_visible_section_model_group_none && effect_shader_index != NONE)
		{
			s_render_visible_model_group_info *model_group_info = &g_render_visible_globals.model_group_info[section->model_group_index];

			model_group_info->zsort_key = zsort_key;
			model_group_info->center = *center;
			model_group_info->type = model_group_type;

			if (!merge_nothing && !g_debug_model_groups_merge_nothing)
			{
				if (!merge_everything && !g_debug_model_groups_merge_everything)
				{
					render_camera_world_sphere_to_screen_extents(&render.camera, &render.projection, center, radius, &model_group_info->screen_extents);
				}
				else
				{
					model_group_info->screen_extents.x0 = k_real_max;
					model_group_info->screen_extents.y0 = k_real_max;
					model_group_info->screen_extents.x1 = k_real_min;
					model_group_info->screen_extents.y1 = k_real_min;
				}
			}
			else
			{
				model_group_info->screen_extents.x0 = k_real_min;
				model_group_info->screen_extents.y0 = k_real_min;
				model_group_info->screen_extents.x1 = k_real_max;
				model_group_info->screen_extents.y1 = k_real_max;
			}
		}

		match_assert(THIS_FILE, 258, region_cluster_memory>=NONE && region_cluster_memory<k_maximum_region_memory_items);
		match_assert(THIS_FILE, 260, region_cluster_memory==NONE || TEST_BIT(flags, _render_visible_section_has_subpart_visibilty_bit));
		match_assert(THIS_FILE, 262, !(region_cluster_memory==NONE && TEST_BIT(flags, _render_visible_section_has_subpart_visibilty_bit)));

		section->visibility_region_cluster_memory = region_cluster_memory;
		g_render_visible_globals.section_extern_shader_index_indices[array_index] = (byte)NONE;

		if (effect_shader_index != NONE)
		{
			if (g_render_visible_globals.section_extern_shader_count < k_maximum_section_extern_shaders)
			{
				g_render_visible_globals.section_extern_shader_index_indices[array_index] = g_render_visible_globals.section_extern_shader_count;
				g_render_visible_globals.section_extern_shader_indices[g_render_visible_globals.section_extern_shader_count] = effect_shader_index;
				g_render_visible_globals.section_extern_shader_count++;
			}
			else if (!warned_about_extern_shaders)
			{
				error(_error_silent, "ran out of section extern shader overrides. tell ben");
				warned_about_extern_shaders = true;
			}
		}

		g_render_visible_globals.section_screen_pixels_div_4[array_index] = PIN(real_to_long_floor(screen_pixels * 0.25f), 0, UNSIGNED_CHAR_MAX);

		if (section->extern_info && effect_shader_index != NONE)
		{
			if (effect_is_active_camouflage)
			{
				section->extern_info->active_camo_amount = PIN((long)(active_camouflage_amount * 256.0f), 0, UNSIGNED_CHAR_MAX);
			}
			else
			{
				section->extern_info->effect_amount = PIN((long)(effect_amount * 256.0f), 0, UNSIGNED_CHAR_MAX);
			}
		}

		{
			geometry_section_info *section_info = render_visible_geometry_get_geometry_section_info(array_index, TEST_BIT(flags, _render_visible_section_instanced_geometry_bit));

			section->geometry_classification = section_info->geometry_classification;
		}

		section->lighting_model = render_visible_geometry_get_lighting_model(section->geometry_index, section->lightmap_instance_index, section->extern_info ? section->extern_info->context : NONE);
		geometry_section = render_visible_geometry_get_geometry_section(array_index, TEST_BIT(section->flags, _render_visible_section_instanced_geometry_bit), section->geometry_index == NONE);

		if (geometry_section)
		{
			if (g_render_visible_globals.visibility_collection->get_collection_type() == _visibility_collection_type_camera)
			{
				g_render_visible_globals.camera_section_count++;
			}

			if (TEST_BIT(section->flags, _render_visible_section_has_subpart_visibilty_bit))
			{
				bool is_instance = TEST_BIT(section->flags, _render_visible_section_instanced_geometry_bit);
				geometry_section_info *section_info = render_visible_geometry_get_geometry_section_info(array_index, is_instance);
				c_visibility_collection *visibility_collection = g_render_visible_globals.visibility_collection;

				section->subpart_visible_bitvector = NULL;

				if (section_info->total_subpart_count > 0)
				{
					section->subpart_visible_bitvector = visibility_collection->get_subpart_bitvector_space(section_info->total_subpart_count);
				}

				if (!section->subpart_visible_bitvector)
				{
					section->flags &= ~FLAG(_render_visible_section_has_subpart_visibilty_bit);
					section->flags |= FLAG(_render_visible_section_visible_bit);
				}
			}

			if (debug_visible_section_info)
			{
				char string[256];

				sprintf(string, "Added %d, model %d, sec %d", array_index, section->geometry_index, section->section_index);
				display_debug_string(string);
			}

#ifdef DEBUG
			if (geometry_section)
			{
				render_part_info part_info;

				for (long part_index = 0; part_index < geometry_section->parts.count; part_index++)
				{
					render_visible_geometry_get_geometry_section_part_info(array_index, part_index, section->region_index, &part_info);
				}
			}
#endif
		}
		else
		{
			array_index = NONE;
			g_render_visible_globals.render_visible_section_count--;
		}
	}
	else
	{
		array_index = NONE;
		g_render_visible_globals.render_visible_section_count--;
	}

	return array_index;
}

s_render_visible_section *render_visible_geometry_get_section(short array_index)
{
	match_assert(THIS_FILE, 387, array_index>=0 && array_index<g_render_visible_globals.render_visible_section_count);

	return &g_render_visible_globals.render_visible_sections[array_index];
}

c_visibility_collection *render_section_visibility_get_collection(void)
{
	return g_render_visible_globals.visibility_collection;
}

long render_section_visibility_get_model_group_count(void)
{
	return g_render_visible_globals.model_group_count;
}

void render_section_visibility_set_model_group_count(long model_group_count)
{
	g_render_visible_globals.model_group_count = model_group_count;
}

long render_section_visibility_get_model_group_type(long model_group_index)
{
	match_assert(THIS_FILE, 413, model_group_index>=0 && model_group_index<g_render_visible_globals.model_group_count);

	s_render_visible_model_group_info const *info = &g_render_visible_globals.model_group_info[model_group_index];

	return info->type;
}

void render_section_visibility_get_model_group_info(long model_group_index, real *zsort_key, real_point3d *center, real_rectangle2d *screen_extents)
{
	s_render_visible_model_group_info const *info = &g_render_visible_globals.model_group_info[model_group_index];

	match_assert(THIS_FILE, 428, model_group_index>=0 && model_group_index<g_render_visible_globals.model_group_count);
	match_assert(THIS_FILE, 429, g_render_visible_globals.model_group_count<=NUMBEROF(g_render_visible_globals.model_group_info));

	if (zsort_key)
	{
		*zsort_key = info->zsort_key;
	}

	if (center)
	{
		*center = info->center;
	}

	if (screen_extents)
	{
		*screen_extents = info->screen_extents;
	}
}

structure_cluster *render_visible_section_is_structure(short array_index)
{
	s_render_visible_section *section = render_visible_geometry_get_section(array_index);

	if (section->geometry_index == NONE && !TEST_BIT(section->flags, _render_visible_section_instanced_geometry_bit))
	{
		return TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->clusters, section->section_index, structure_cluster);
	}

	return NULL;
}

static unsigned long render_visible_geometry_get_lighting_model(long render_model_index, long lightmap_instance_index, long object_index)
{
	long lighting_model = _lighting_model_dynamic;

	if (rasterizer_lightmaps_available())
	{
		structure_lightmap *lightmap = global_structure_lightmap_get();
		structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

		if (render_model_index != NONE)
		{
			if (lightmap_instance_index != k_render_visible_section_lightmap_instance_none)
			{
				render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
				structure_lightmap_scenery_object_info *object_info = TAG_BLOCK_GET_ELEMENT(&group->scenery_object_infos, lightmap_instance_index, structure_lightmap_scenery_object_info);

				if (render_model->runtime_import_info_checksum == object_info->render_model_checksum)
				{
					structure_lightmap_bucket_reference *bucket_reference = NULL;
					structure_lightmap_geometry_bucket *bucket;

					bucket_reference = TAG_BLOCK_GET_ELEMENT(&group->scenery_object_bucket_references, lightmap_instance_index, structure_lightmap_bucket_reference);
					bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, bucket_reference->bucket_index, structure_lightmap_geometry_bucket);

					if (geometry_cache_block_load(&bucket->block_info))
					{
						lighting_model = _lighting_model_vertex;
					}
				}
			}
			else
			{
				lighting_model = _lighting_model_light_probe;
			}
		}
		else
		{
			if (lightmap_instance_index != k_render_visible_section_lightmap_instance_none)
			{
				structure_lightmap_bucket_reference *bucket_reference = NULL;
				structure_lightmap_geometry_bucket *bucket;

				bucket_reference = TAG_BLOCK_GET_ELEMENT(&group->instance_bucket_references, lightmap_instance_index, structure_lightmap_bucket_reference);
				bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, bucket_reference->bucket_index, structure_lightmap_geometry_bucket);

				if (geometry_cache_block_load(&bucket->block_info))
				{
					structure_bsp *bsp = global_structure_bsp_get();
					structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&bsp->instanced_geometry_instances, lightmap_instance_index, structure_instanced_geometry_instance);

					if (instance->lightmapping_policy)
					{
						lighting_model = _lighting_model_vertex;
					}
					else
					{
						lighting_model = _lighting_model_lightmap;
					}
				}
			}
			else
			{
				lighting_model = _lighting_model_lightmap;
			}
		}
	}
	else if (render_model_index != NONE && object_index != NONE)
	{
		object_datum *object = object_try_and_get(object_index);

		if (object && object->object.flags.test(_object_uses_cinematic_lighting_bit))
		{
			lighting_model = _lighting_model_light_probe;
		}
	}

	return lighting_model;
}

unsigned short render_visible_geometry_get_section_count_private(e_collection_type collection_type)
{
	if (collection_type == _visibility_collection_type_camera)
	{
		return g_render_visible_globals.camera_section_count;
	}
	else
	{
		return g_render_visible_globals.render_visible_section_count;
	}
}

c_visibility_collection *render_visible_geometry_get_visibility_collection_private(void)
{
	return g_render_visible_globals.visibility_collection;
}

unsigned long *render_visible_geometry_region_cluster_bitvector_get_private(short array_index)
{
	s_render_visible_section *section = render_visible_geometry_get_section(array_index);

	return g_render_visible_globals.visibility_collection->render_visible_geometry_region_cluster_bitvector_get(section->visibility_region_cluster_memory);
}

long render_visible_geometry_get_section_effect_private(short array_index)
{
	long shader_index = NONE;
	byte shader_index_index;

	match_assert(THIS_FILE, 570, array_index>=0 && array_index<g_render_visible_globals.render_visible_section_count);

	shader_index_index = g_render_visible_globals.section_extern_shader_index_indices[array_index];

	if (shader_index_index != (byte)NONE)
	{
		match_assert(THIS_FILE, 576, shader_index_index>=0 && shader_index_index<g_render_visible_globals.section_extern_shader_count);
		shader_index = g_render_visible_globals.section_extern_shader_indices[shader_index_index];
	}

	return shader_index;
}

unsigned short render_visible_geometry_get_light_section_start_private(void)
{
	return g_render_visible_globals.camera_section_count;
}

byte render_visible_geometry_get_section_screen_pixels_div_4_private(long array_index)
{
	match_assert(THIS_FILE, 592, array_index>=0 && array_index<g_render_visible_globals.render_visible_section_count);

	return g_render_visible_globals.section_screen_pixels_div_4[array_index];
}

void render_section_visibility_append_lit_sections(s_render_visible_section const *sections, long section_count)
{
	g_render_visible_globals.render_visible_section_count = g_render_visible_globals.camera_section_count;
	csmemcpy(&g_render_visible_globals.render_visible_sections[g_render_visible_globals.camera_section_count], sections, section_count * sizeof(s_render_visible_section));
	g_render_visible_globals.render_visible_section_count += section_count;
}

long render_section_visibility_get_camera_sections_last_count(void)
{
	return g_render_visible_globals.camera_section_count;
}
