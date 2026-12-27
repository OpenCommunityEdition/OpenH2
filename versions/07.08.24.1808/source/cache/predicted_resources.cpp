/* ---------- headers */

#include "cseries/cseries.h"

/* first: the winsock2.h in it does not like a windows.h before it */
#include "cseries/system_headers.h"

#ifdef TAG_BUILD
#include "architect/h2alang/h2alang.h"
#endif
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cache/predicted_resources.h"
#include "cache/sound_cache.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_system_memory.h"
#include "cutscene/cinematics.h"
#include "effects/effect_definitions.h"
#include "effects/particle_definitions.h"
#include "effects/particle_model_definitions.h"
#include "effects/particle_system_definitions.h"
#include "geometry/geometry_definitions_new.h"
#include "items/weapon_definitions.h"
#include "main/console.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "rasterizer/rasterizer.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "shaders/shader_definitions.h"
#include "sound/sound_cache_file_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\cache\\predicted_resources.cpp"

enum
{
	_predicted_resource_precache_all = 0,
	_predicted_resource_precache_low,
	_predicted_resource_precache_important,

	/* Everything but the instanced geometry. */
	_predicted_resource_precache_no_instances,
	k_number_of_predicted_resource_precache_modes
};

enum
{
	k_prediction_ticks_ahead = 55,
	k_maximum_predicted_cluster_materials = 1024
};

/* ---------- prototypes */

#ifdef TAG_BUILD
static bool predicted_resources_should_predict_object_type(long type);
#endif
#ifndef TAG_BUILD
static bool predicted_resources_precache(tag_block *predicted_resources, short precache_mode);
static bool predicted_resources_cluster_geometry_precache(long structure_bsp_index, long cluster_index);
static bool predicted_resources_cluster_instanced_geometry_precache(long structure_bsp_index, long instance_index);
static bool predicted_resources_lightmap_cluster_bitmap_precache(long lightmap_index, long cluster_index);
static bool predicted_resources_lightmap_instance_bitmap_precache(long lightmap_index, long instance_index);
static bool predicted_resources_lightmap_geometry_object_bucket_precache(long lightmap_index, long bucket_reference_index);
static bool predicted_resources_lightmap_geometry_instance_bucket_precache(long lightmap_index, long bucket_reference_index);
static bool predicted_resources_render_model_geometry_precache(long render_model_index, short precache_mode);
static bool predicted_resources_sound_precache(long sound_definition_index);
#endif

/* ---------- globals */

#ifdef TAG_BUILD

TAG_ENUM(predicted_resource_type_enum, k_number_of_predicted_resource_types)
{
	"bitmap",
	"sound",
	"render model geometry",
	"cluster geometry",
	"cluster instanced geometry",
	"lightmap geometry object buckets",
	"lightmap geometry instance buckets",
	"lightmap cluster bitmaps",
	"lightmap instance bitmaps"
};

GLOBAL_TAG_BLOCK(predicted_resource_block, 2048, sizeof(struct predicted_resource), NULL, NULL, NULL)
{
	{ _field_enum, "type", &predicted_resource_type_enum },
	{ _field_short_integer, "resource index" },
	{ _field_long_integer, "tag index" },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

geometry_block_info *c_prediction_stats::m_requested_geometry_blocks_last_frame[k_maximum_requested_geometry_blocks];
geometry_block_info *c_prediction_stats::m_requested_geometry_blocks[k_maximum_requested_geometry_blocks];
bool c_prediction_stats::m_status_flags[k_number_of_predicted_resource_types];
prediction_statistic c_prediction_stats::m_stats[k_number_of_predicted_resource_types];
bool c_prediction_stats::m_display_stats = false;
bool c_prediction_stats::m_generate_prediction_scripts = false;
string_id c_prediction_stats::m_last_animation_name = _string_id_empty_string;
real c_prediction_stats::m_last_animation_time = -1.0f;
long c_prediction_stats::m_num_of_requested_geometry_blocks = 0;
long c_prediction_stats::m_num_of_requested_geometry_blocks_last_frame = 0;
cinematic_geometry_prediction_entry *c_prediction_stats::m_cinematic_prediction_scripts_buffer = NULL;
long c_prediction_stats::m_num_of_cinematic_prediction_entries = 0;
s_status_line c_prediction_stats::m_status_lines[k_number_of_predicted_resource_types];

static string_id g_script_animation_name = _string_id_empty_string;
static long g_script_structure_bsp_index = NONE;
static long g_script_last_tick = 0;
static long g_script_sleep_ticks = 0;

/* ---------- code */

#ifdef TAG_BUILD
void predicted_resources_clear(tag_block *predicted_resources)
{
	tag_block_resize(predicted_resources, 0);
}

void predicted_resources_add_resource(tag_block *predicted_resources, short type, long tag_index, short resource_index)
{
	bool found = false;

	switch (type)
	{
	case _predicted_resource_bitmap:
	{
		bitmap_group *bitmap_group = bitmap_group_get(tag_index);
		match_assert(THIS_FILE, 137, bitmap_group && resource_index>=0 && resource_index<bitmap_group->bitmaps.count);
		break;
	}
	case _predicted_resource_sound:
	{
		tag_get(SOUND_DEFINITION_TAG, tag_index);
		error(_error_delayed, "[ps] %s, %x", tag_get_name(tag_index), predicted_resources->offset_from_base_address);
		match_assert(THIS_FILE, 144, resource_index==NONE);
		break;
	}
	case _predicted_resource_render_model_geometry:
		match_assert(THIS_FILE, 150, tag_index!=NONE);
		match_assert(THIS_FILE, 151, resource_index==NONE);
		break;
	case _predicted_resource_cluster_geometry:
	{
		structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);
		match_assert(THIS_FILE, 158, structure && resource_index>=0 && resource_index<structure->clusters.count);
		break;
	}
	case _predicted_resource_cluster_instanced_geometry:
		break;
	case _predicted_resource_lightmap_geometry_object_buckets:
		break;
	case _predicted_resource_lightmap_geometry_instance_buckets:
		break;
	case _predicted_resource_lightmap_cluster_bitmaps:
		break;
	case _predicted_resource_lightmap_instance_bitmaps:
		break;
	default:
		match_halt(THIS_FILE, 188);
		break;
	}

	for (short index = 0; index < predicted_resources->count; index++)
	{
		predicted_resource *resource = TAG_BLOCK_GET_ELEMENT(predicted_resources, index, predicted_resource);

		if (tag_index == resource->tag_index && resource_index == resource->resource_index && type == resource->type)
		{
			found = true;
			break;
		}
	}

	if (!found)
	{
		short new_index = (short)tag_block_add_element(predicted_resources);

		if (new_index != NONE)
		{
			predicted_resource *resource = TAG_BLOCK_GET_ELEMENT(predicted_resources, new_index, predicted_resource);

			resource->type = type;
			resource->tag_index = tag_index;
			resource->resource_index = resource_index;
		}
		else
		{
			error(_error_silent, c_string_resource(2621).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(tag_group_get(tag_get_group_tag(tag_index))->name).get_wide());
		}
	}
}

void predicted_resources_add_resoures_from_object_index(tag_block *predicted_resources, long object_index, bool only_predictable_types)
{
	object_datum *object = object_get(object_index);

	if (!only_predictable_types || predicted_resources_should_predict_object_type(object->object.object_identifier.get_type()))
	{
		object_definition *object_definition = object_definition_get(object->definition_index);

		match_assert(THIS_FILE, 493, object_definition);

		predicted_resources_add_resources_from_model_tag(predicted_resources, object_definition->object.model.index, true, true);

		if (rasterizer_lightmaps_available() && object_get_type(object_index) == _object_type_scenery)
		{
			scenery_datum *scenery = scenery_get(object_index);

			if (scenery->scenery.lightmap_object_index != NONE)
			{
				s_model_definition *model = model_definition_get(object_definition->object.model.index);

				predicted_resources_add_resource(predicted_resources, _predicted_resource_lightmap_geometry_object_buckets, model->render_model.index, (short)scenery->scenery.lightmap_object_index);
			}
		}
	}
}

static bool predicted_resources_should_predict_object_type(long type)
{
	bool should_predict = false;

	switch (type)
	{
	case _object_type_scenery:
	case _object_type_machine:
	case _object_type_control:
	case _object_type_light_fixture:
		should_predict = true;
		break;
	}

	return should_predict;
}

long predicted_resources_size(tag_block *predicted_resources)
{
	long size = 0;
	long index;

	for (index = 0; index < predicted_resources->count; index++)
	{
		predicted_resource *resource = TAG_BLOCK_GET_ELEMENT(predicted_resources, index, predicted_resource);
		long type = resource->type;
	}

	return size;
}

void predicted_resources_add_resources_from_model_tag(tag_block *predicted_resources, long model_index, bool add_geometry, bool add_bitmaps)
{
	match_assert(THIS_FILE, 265, predicted_resources);

	if (model_index != NONE)
	{
		s_model_definition *model = model_definition_get(model_index);

		match_assert(THIS_FILE, 270, model);

		predicted_resources_add_resources_from_render_model_tag(predicted_resources, model->render_model.index, add_geometry, add_bitmaps);
	}
}

void predicted_resources_add_resources_from_render_model_tag(tag_block *predicted_resources, long render_model_index, bool add_geometry, bool add_bitmaps)
{
	match_assert(THIS_FILE, 284, predicted_resources);

	if (render_model_index != NONE)
	{
		render_model_definition *render_model = render_model_definition_get(render_model_index);

		if (add_geometry)
		{
			predicted_resources_add_resource(predicted_resources, _predicted_resource_render_model_geometry, render_model_index, NONE);
		}

		if (add_bitmaps)
		{
			long material_index;

			match_assert(THIS_FILE, 299, render_model);

			for (material_index = 0; material_index < render_model->materials.count; material_index++)
			{
				geometry_material *material = TAG_BLOCK_GET_ELEMENT(&render_model->materials, material_index, geometry_material);

				predicted_resources_add_resources_from_shader_tag(predicted_resources, material->shader.index);
			}
		}
	}
}

void predicted_resources_add_resources_from_shader_tag(tag_block *predicted_resources, long shader_index)
{
	match_assert(THIS_FILE, 316, predicted_resources);

	if (shader_index != NONE)
	{
		/* the original asks twice, too */
		if (shader_index != NONE)
		{
			s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, shader_index);
			s_shader_postprocess_definition_new *postprocess_definition = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);
			long postprocess_bitmap_index;

			for (postprocess_bitmap_index = 0; postprocess_bitmap_index < postprocess_definition->bitmaps.count; postprocess_bitmap_index++)
			{
				s_shader_postprocess_bitmap_new const *postprocess_bitmap = postprocess_definition->get_bitmap(postprocess_bitmap_index);

				if (postprocess_bitmap->bitmap_group_index != NONE)
				{
					bitmap_group *bitmap_group = bitmap_group_get(postprocess_bitmap->bitmap_group_index);
					long bitmap_index;

					for (bitmap_index = 0; bitmap_index < bitmap_group->bitmaps.count; bitmap_index++)
					{
						predicted_resources_add_resource(predicted_resources, _predicted_resource_bitmap, postprocess_bitmap->bitmap_group_index, (short)bitmap_index);
					}
				}
			}
		}
	}
}

void predicted_resources_add_resources_from_effect_tag(tag_block *predicted_resources, long effect_index)
{
	match_assert(THIS_FILE, 349, predicted_resources);

	if (effect_index != NONE)
	{
		if (tag_get_group_tag(effect_index) == SOUND_DEFINITION_TAG)
		{
			predicted_resources_add_resource(predicted_resources, _predicted_resource_sound, effect_index, NONE);
		}
		else
		{
			effect_definition *effect = effect_definition_get(effect_index);
			short event_index;

			match_assert(THIS_FILE, 362, effect);

			for (event_index = 0; event_index < effect->events.count; event_index++)
			{
				effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&effect->events, event_index, effect_event_definition);
				short particle_system_index;
				short part_index;

				for (particle_system_index = 0; particle_system_index < event->particle_systems.count; particle_system_index++)
				{
					c_particle_system_definition *particle_system = TAG_BLOCK_GET_ELEMENT(&event->particle_systems, particle_system_index, c_particle_system_definition);

					predicted_resources_add_resources_from_particle_tag(predicted_resources, particle_system->get_particle_definition_index());
				}

				for (part_index = 0; part_index < event->parts.count; part_index++)
				{
					effect_part_definition *part = TAG_BLOCK_GET_ELEMENT(&event->parts, part_index, effect_part_definition);

					if (part->reference.group_tag == SOUND_DEFINITION_TAG)
					{
						predicted_resources_add_resource(predicted_resources, _predicted_resource_sound, part->reference.index, NONE);
					}
				}
			}
		}
	}
}

void predicted_resources_add_resources_from_particle_tag(tag_block *predicted_resources, long particle_index)
{
	match_assert(THIS_FILE, 400, predicted_resources);

	if (particle_index != NONE)
	{
		switch (tag_get_group_tag(particle_index))
		{
		case PARTICLE_DEFINITION_TAG:
		{
			c_particle_definition const *particle = c_particle_definition::get(particle_index);
			tag_block const *shader_parameters = particle->get_shader_parameters();
			long parameter_index;

			for (parameter_index = 0; parameter_index < shader_parameters->count; parameter_index++)
			{
				s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(shader_parameters, parameter_index, s_shader_parameter const);

				if (parameter->bitmap.index != NONE)
				{
					predicted_resources_add_resource(predicted_resources, _predicted_resource_bitmap, parameter->bitmap.index, 0);
				}
			}
			break;
		}
		case PARTICLE_MODEL_DEFINITION_TAG:
		{
			c_particle_model_definition const *particle_def = c_particle_model_definition::get(particle_index);

			match_assert(THIS_FILE, 426, particle_def);

			if (particle_def->get_shader_index() != NONE)
			{
				predicted_resources_add_resources_from_shader_tag(predicted_resources, particle_def->get_shader_index());
			}
			break;
		}
		}
	}
}

void predicted_resources_add_resources_from_weapon_tag(tag_block *predicted_resources, long weapon_index)
{
	match_assert(THIS_FILE, 444, predicted_resources);

	if (weapon_index != NONE)
	{
		weapon_definition *weapon_definition = weapon_definition_get(weapon_index);

		match_assert(THIS_FILE, 449, weapon_definition);

		if (weapon_definition->weapon.zoom_in_sound.index != NONE)
		{
			predicted_resources_add_resource(predicted_resources, _predicted_resource_sound, weapon_definition->weapon.zoom_in_sound.index, NONE);
		}
		if (weapon_definition->weapon.zoom_out_sound.index != NONE)
		{
			predicted_resources_add_resource(predicted_resources, _predicted_resource_sound, weapon_definition->weapon.zoom_out_sound.index, NONE);
		}
	}
}

void predicted_resources_add_resources_from_cluster(tag_block *predicted_resources, long structure_bsp_index, long structure_bsp_block_index, long cluster_index)
{
	long state;
	long object_index;
	bool material_already_added[k_maximum_predicted_cluster_materials];
	structure_bsp *structure;
	structure_cluster *cluster;
	long instance_reference_index;

	csmemset(material_already_added, 0, sizeof(material_already_added));

	predicted_resources_add_resource(predicted_resources, _predicted_resource_cluster_geometry, structure_bsp_index, (short)cluster_index);
	if (rasterizer_lightmaps_available())
	{
		predicted_resources_add_resource(predicted_resources, _predicted_resource_lightmap_cluster_bitmaps, structure_bsp_index, (short)cluster_index);
	}

	for (object_index = cluster_get_first_noncollideable_object(&state, cluster_index); object_index != NONE; object_index = cluster_get_next_noncollideable_object(&state))
	{
		predicted_resources_add_resoures_from_object_index(predicted_resources, object_index, true);
	}
	for (object_index = cluster_get_first_collideable_object(&state, cluster_index); object_index != NONE; object_index = cluster_get_next_collideable_object(&state))
	{
		predicted_resources_add_resoures_from_object_index(predicted_resources, object_index, true);
	}

	structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);
	cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 550, structure)->clusters, cluster_index, structure_cluster);

	for (instance_reference_index = 0; instance_reference_index < cluster->instanced_geometry_indices.count; instance_reference_index++)
	{
		long instance_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 553, cluster)->instanced_geometry_indices, instance_reference_index, short);

		if (rasterizer_lightmaps_available())
		{
			predicted_resources_add_resource(predicted_resources, _predicted_resource_lightmap_geometry_instance_buckets, structure_bsp_index, (short)instance_index);
			predicted_resources_add_resource(predicted_resources, _predicted_resource_lightmap_instance_bitmaps, structure_bsp_index, (short)instance_index);
		}
		predicted_resources_add_resource(predicted_resources, _predicted_resource_cluster_instanced_geometry, structure_bsp_index, (short)instance_index);
	}

	geometry_section *section = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 570, cluster)->cluster_data, 0, geometry_section);
	for (long part_index = 0; part_index < section->parts.count; part_index++)
	{
		geometry_part *part = TAG_BLOCK_GET_ELEMENT(&section->parts, part_index, geometry_part);

		if (part->material_index != NONE && !material_already_added[part->material_index])
		{
			geometry_material *material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 576, structure)->materials, part->material_index, geometry_material);

			if (material->shader.index != NONE)
			{
				predicted_resources_add_resources_from_shader_tag(predicted_resources, material->shader.index);
			}
			material_already_added[part->material_index] = true;
		}
	}
}
#endif

#ifndef TAG_BUILD
long hs_get_prediction_ticks_ahead(void)
{
	return k_prediction_ticks_ahead;
}

void hs_predict_model_section(long render_model_index, long section_index)
{
	static long last_render_model_index = NONE;

	if (render_model_index != NONE)
	{
		render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);

		if (section_index == NONE)
		{
			for (long index = 0; index < render_model->sections.count; index++)
			{
				render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, index, render_model_section);

				geometry_cache_predict(&section->block_info);
			}
		}
		else if (IN_RANGE(section_index, 0, render_model->sections.count - 1))
		{
			render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

			geometry_cache_predict(&section->block_info);
		}

		if (last_render_model_index != render_model_index)
		{
			last_render_model_index = render_model_index;

			for (long material_index = 0; material_index < render_model->materials.count; material_index++)
			{
				geometry_material *material = TAG_BLOCK_GET_ELEMENT(&render_model->materials, material_index, geometry_material);

				if (material->shader.index != NONE)
				{
					s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
					s_shader_postprocess_definition_new *postprocess_def = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

					match_assert(THIS_FILE, 644, postprocess_def);

					for (long bitmap_index = 0; bitmap_index < postprocess_def->bitmaps.count; bitmap_index++)
					{
						s_shader_postprocess_bitmap_new const *postprocess_bitmap = postprocess_def->get_bitmap(bitmap_index);

						if (postprocess_bitmap->bitmap_group_index != NONE)
						{
							bitmap_group *group = bitmap_group_get(postprocess_bitmap->bitmap_group_index);

							for (long bitmap_data_index = 0; bitmap_data_index < group->bitmaps.count; bitmap_data_index++)
							{
								bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_data_index, bitmap_data);

								if (bitmap)
								{
									texture_cache_bitmap_high_resolution_important_precache(bitmap);
								}
							}
						}
					}
				}
			}

			if (render_model->prt_info.count > 0)
			{
				prt_info *prt = TAG_BLOCK_GET_ELEMENT(&render_model->prt_info, 0, prt_info);

				geometry_cache_predict(&prt->block_info);
			}
		}
	}
}

void hs_predict_structure_section(short structure_bsp_index, long section_index, bool is_instance)
{
	if (structure_bsp_index == global_structure_bsp_index_get())
	{
		structure_bsp *structure = global_structure_bsp_get();

		if (section_index != NONE)
		{
			if (!is_instance)
			{
				if (IN_RANGE(section_index, 0, structure->clusters.count - 1))
				{
					structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 689, structure)->clusters, section_index, structure_cluster);

					predicted_resources_precache(&cluster->predicted_resources, _predicted_resource_precache_no_instances);
				}
			}
			else if (IN_RANGE(section_index, 0, structure->instanced_geometry_definitions.count - 1))
			{
				structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, section_index, structure_instanced_geometry_definition);

				geometry_cache_predict(&definition->block_info);
			}
		}
	}
	else
	{
		error(_error_silent, "can only predict the current structure bsp (current: %d, predicting: %d)", global_structure_bsp_index_get(), structure_bsp_index);
	}
}

void hs_predict_lightmap_bucket(short structure_bsp_index, long bucket_index)
{
	if (structure_bsp_index == global_structure_bsp_index_get())
	{
		structure_lightmap *lightmap = global_structure_lightmap_get();
		structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

		match_assert(THIS_FILE, 717, bucket_index == NONE || group);

		if (bucket_index != NONE)
		{
			if (IN_RANGE(bucket_index, 0, group->geometry_buckets.count - 1))
			{
				lightmap_vertex_buffer_bucket *bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, bucket_index, lightmap_vertex_buffer_bucket);

				geometry_cache_predict(&bucket->block_info);
			}
		}
	}
	else
	{
		error(_error_silent, "can only predict the current structure lightmap (current: %d, predicting: %d)", global_structure_bsp_index_get(), structure_bsp_index);
	}
}

void hs_predict_bitmap(long tag_index, long bitmap_index)
{
	if (tag_index != NONE)
	{
		texture_cache_predict(TAG_BLOCK_GET_ELEMENT(&_assert_return(bitmap_group_get(tag_index), "((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((tag_index))))", THIS_FILE, 739)->bitmaps, bitmap_index, bitmap_data));
	}
}

#ifndef TAG_BUILD
bool predicted_resources_precache_all(tag_block *predicted_resources)
{
	return predicted_resources_precache(predicted_resources, _predicted_resource_precache_all);
}

bool predicted_resources_precache_low(tag_block *predicted_resources)
{
	return predicted_resources_precache(predicted_resources, _predicted_resource_precache_low);
}

bool predicted_resources_precache_important(tag_block *predicted_resources)
{
	return predicted_resources_precache(predicted_resources, _predicted_resource_precache_important);
}

/* Nothing calls it: the name is ours. */
bool predicted_resources_precache_no_instances(tag_block *predicted_resources)
{
	return predicted_resources_precache(predicted_resources, _predicted_resource_precache_no_instances);
}
#endif

static bool predicted_resources_precache(tag_block *predicted_resources, short precache_mode)
{
	bool result = true;

	match_assert(THIS_FILE, 773, precache_mode>=0 && precache_mode<k_number_of_predicted_resource_precache_modes);

	for (long resource_index = 0; resource_index < predicted_resources->count; resource_index++)
	{
		struct predicted_resource *predicted_resource = TAG_BLOCK_GET_ELEMENT(predicted_resources, resource_index, struct predicted_resource);
		bool resource_cached = true;
		long predicted_resource_type = predicted_resource->type;

		switch (predicted_resource_type)
		{
		case _predicted_resource_bitmap:
			if (precache_mode != _predicted_resource_precache_low)
			{
				if (precache_mode == _predicted_resource_precache_important)
				{
					texture_cache_bitmap_high_resolution_important_precache(
						TAG_BLOCK_GET_ELEMENT(&_assert_return(bitmap_group_get(predicted_resource->tag_index), "((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((predicted_resource->tag_index))))", THIS_FILE, 788)->bitmaps, predicted_resource->resource_index, bitmap_data));
				}
				else
				{
					texture_cache_predict(TAG_BLOCK_GET_ELEMENT(&_assert_return(bitmap_group_get(predicted_resource->tag_index), "((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((predicted_resource->tag_index))))", THIS_FILE, 792)->bitmaps, predicted_resource->resource_index, bitmap_data));
				}
			}
			break;
		case _predicted_resource_sound:
			resource_cached = predicted_resources_sound_precache(predicted_resource->tag_index);
			break;
		case _predicted_resource_cluster_geometry:
			resource_cached = predicted_resources_cluster_geometry_precache(predicted_resource->tag_index, predicted_resource->resource_index);
			break;
		case _predicted_resource_cluster_instanced_geometry:
			if (precache_mode != _predicted_resource_precache_no_instances)
			{
				resource_cached = predicted_resources_cluster_instanced_geometry_precache(predicted_resource->tag_index, predicted_resource->resource_index);
			}
			break;
		case _predicted_resource_lightmap_cluster_bitmaps:
			if (precache_mode != _predicted_resource_precache_low)
			{
				resource_cached = predicted_resources_lightmap_cluster_bitmap_precache(predicted_resource->tag_index, predicted_resource->resource_index);
			}
			break;
		case _predicted_resource_lightmap_instance_bitmaps:
			if (precache_mode != _predicted_resource_precache_low)
			{
				resource_cached = predicted_resources_lightmap_instance_bitmap_precache(predicted_resource->tag_index, predicted_resource->resource_index);
			}
			break;
		case _predicted_resource_lightmap_geometry_object_buckets:
			resource_cached = predicted_resources_lightmap_geometry_object_bucket_precache(predicted_resource->tag_index, predicted_resource->resource_index);
			break;
		case _predicted_resource_lightmap_geometry_instance_buckets:
			resource_cached = predicted_resources_lightmap_geometry_instance_bucket_precache(predicted_resource->tag_index, predicted_resource->resource_index);
			break;
		case _predicted_resource_render_model_geometry:
			resource_cached = predicted_resources_render_model_geometry_precache(predicted_resource->tag_index, precache_mode);
			break;
		}

		c_prediction_stats::stats_add_predicted_resource(predicted_resource->type);

		result = result && resource_cached;
	}

	return result;
}

static bool predicted_resources_cluster_geometry_precache(long structure_bsp_index, long cluster_index)
{
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);
	structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 846, structure)->clusters, cluster_index, structure_cluster);

	return geometry_cache_predict(&cluster->block_info);
}

static bool predicted_resources_cluster_instanced_geometry_precache(long structure_bsp_index, long instance_index)
{
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);
	structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instance_index, structure_instanced_geometry_instance);

	match_assert(THIS_FILE, 857, instance);

	structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);

	match_assert(THIS_FILE, 859, definition);

	return geometry_cache_predict(&definition->block_info);
}

static bool predicted_resources_lightmap_cluster_bitmap_precache(long lightmap_index, long cluster_index)
{
	bool result = true;

	if (rasterizer_lightmaps_available())
	{
		structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&global_structure_lightmap_get()->groups, 0, structure_lightmap_group);
		lightmap_geometry_render_info *render_info = TAG_BLOCK_GET_ELEMENT(&group->cluster_render_infos, cluster_index, lightmap_geometry_render_info);

		match_assert(THIS_FILE, 874, render_info);

		long bitmap_index = render_info->bitmap_index;

		if (bitmap_index != NONE)
		{
			result = texture_cache_predict(TAG_BLOCK_GET_ELEMENT(&_assert_return(bitmap_group_get(group->bitmap_group.index), "((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((group->lightmap.index))))", THIS_FILE, 879)->bitmaps, bitmap_index, bitmap_data));
		}
	}

	return result;
}

static bool predicted_resources_lightmap_instance_bitmap_precache(long lightmap_index, long instance_index)
{
	bool result = true;

	if (rasterizer_lightmaps_available())
	{
		structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&global_structure_lightmap_get()->groups, 0, structure_lightmap_group);
		lightmap_geometry_render_info *render_info = TAG_BLOCK_GET_ELEMENT(&group->instance_render_infos, instance_index, lightmap_geometry_render_info);
		long bitmap_index = render_info->bitmap_index;

		if (bitmap_index != NONE)
		{
			result = texture_cache_predict(TAG_BLOCK_GET_ELEMENT(&_assert_return(bitmap_group_get(group->bitmap_group.index), "((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((group->lightmap.index))))", THIS_FILE, 899)->bitmaps, bitmap_index, bitmap_data));
		}
	}

	return result;
}

static bool predicted_resources_lightmap_geometry_object_bucket_precache(long lightmap_index, long bucket_reference_index)
{
	bool result = true;

	if (rasterizer_lightmaps_available())
	{
		structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&global_structure_lightmap_get()->groups, 0, structure_lightmap_group);
		lightmap_bucket_reference *bucket_reference = TAG_BLOCK_GET_ELEMENT(&group->scenery_object_bucket_references, bucket_reference_index, lightmap_bucket_reference);
		lightmap_vertex_buffer_bucket *bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, bucket_reference->bucket_index, lightmap_vertex_buffer_bucket);

		result = geometry_cache_predict(&bucket->block_info);
	}

	return result;
}

static bool predicted_resources_lightmap_geometry_instance_bucket_precache(long lightmap_index, long bucket_reference_index)
{
	bool result = true;

	if (rasterizer_lightmaps_available())
	{
		structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&global_structure_lightmap_get()->groups, 0, structure_lightmap_group);
		lightmap_bucket_reference *bucket_reference = TAG_BLOCK_GET_ELEMENT(&group->instance_bucket_references, bucket_reference_index, lightmap_bucket_reference);
		lightmap_vertex_buffer_bucket *bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, bucket_reference->bucket_index, lightmap_vertex_buffer_bucket);

		result = geometry_cache_predict(&bucket->block_info);
	}

	return result;
}

static bool predicted_resources_render_model_geometry_precache(long render_model_index, short precache_mode)
{
	bool result = true;
	render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);

	if (precache_mode != _predicted_resource_precache_low)
	{
		for (long section_index = 0; section_index < render_model->sections.count; section_index++)
		{
			render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
			bool section_cached = geometry_cache_predict(&section->block_info);

			result = result && section_cached;
		}
	}
	else
	{
		for (long region_index = 0; region_index < render_model->regions.count; region_index++)
		{
			render_model_region *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);

			for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
			{
				render_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, render_model_permutation);
				long super_low_section_index = permutation->section_indices[0];

				match_assert(THIS_FILE, 971, super_low_section_index>=0 && super_low_section_index<render_model->sections.count);

				render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, super_low_section_index, render_model_section);
				bool section_cached = geometry_cache_predict(&section->block_info);

				result = result && section_cached;
			}
		}
	}

	return result;
}

static bool predicted_resources_sound_precache(long sound_definition_index)
{
	bool result = true;
	sound_definition *sound = (sound_definition *)tag_get(SOUND_DEFINITION_TAG, sound_definition_index);

	for (long pitch_range_index = 0, pitch_range_count = sound_definition_get_pitch_range_count(sound); pitch_range_index < pitch_range_count; pitch_range_index++)
	{
		s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, pitch_range_index);

		for (long permutation_index = 0, permutation_count = sound_pitch_range_get_permutation_count(pitch_range); permutation_index < permutation_count; permutation_index++)
		{
			unsigned long entry_flags = sound_cache_sound_predict(sound_definition_index, sound_permutation_get_chunk(sound_pitch_range_get_permutation(pitch_range, permutation_index), 0));

			result = result && (entry_flags & FLAG(_sound_cache_entry_available_bit));
		}
	}

	return result;
}
#endif

void predicted_resources_initialize(void)
{
	c_prediction_stats::stats_initialize();
}

void predicted_resources_dispose(void)
{
}

void predicted_resources_initialize_for_new_map(void)
{
	c_prediction_stats::initialze_for_script_generation();
}

void predicted_resources_dispose_from_old_map(void)
{
}

void predicted_resources_initialize_for_new_structure_bsp(void)
{
#ifdef TAG_BUILD
	scenario *scenario = global_scenario_get();
	structure_bsp *structure = global_structure_bsp_get();
	short cluster_index;
	long structure_bsp_index = NONE;

	structure_bsp_index = global_structure_bsp_index_get();

	for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1060, structure)->clusters, cluster_index, structure_cluster);

		predicted_resources_clear(&cluster->predicted_resources);

		if (cluster->scenario_sky_palette_index >= 0 && cluster->scenario_sky_palette_index < scenario->sky_references.count)
		{
			tag_reference *sky_reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1069, scenario)->sky_references, cluster->scenario_sky_palette_index, tag_reference);

			if (sky_reference->index != NONE)
			{
				s_sky_definition *sky = (s_sky_definition *)tag_get(SKY_DEFINITION_TAG, sky_reference->index);

				predicted_resources_add_resources_from_render_model_tag(&cluster->predicted_resources, sky->render_model.index, true, false);
			}
		}

		predicted_resources_add_resources_from_cluster(&cluster->predicted_resources, global_structure_bsp_tag_index_get(), structure_bsp_index, cluster_index);
	}
#endif
}

void predicted_resources_dispose_from_old_structure_bsp(void)
{
}

void predicted_resources_predict_item_bitmaps(tag_block const *item_bitmaps)
{
	for (long item_index = 0; item_index < item_bitmaps->count; item_index++)
	{
		tag_reference *reference = TAG_BLOCK_GET_ELEMENT(item_bitmaps, item_index, tag_reference);

		if (reference->index != NONE)
		{
			bitmap_group *group = bitmap_group_get(reference->index);

			match_assert(THIS_FILE, 1110, group);

			for (long bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
			{
				bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1114, group)->bitmaps, bitmap_index, bitmap_data);

				texture_cache_bitmap_precache(bitmap, 0.0f);
				c_prediction_stats::stats_add_predicted_resource(_predicted_resource_bitmap);
			}
		}
	}
}

void c_prediction_stats::display_stats()
{
	if (m_display_stats)
	{
		csmemset(m_status_flags, true, sizeof(m_status_flags));

		char resource_strings[k_number_of_predicted_resource_types][64] =
		{
			"bitmap",
			"sound",
			"render_model_geometry",
			"cluster_geometry",
			"instanced_geometry",
			"object_buckets",
			"instance_buckets",
			"lightmap_cluster_bitmaps",
			"lightmap_instance_bitmaps"
		};

		for (long type = 0; type < k_number_of_predicted_resource_types; type++)
		{
			m_status_lines[type].text.print(
				"%s::p#:%ld(%ld) m#:%ld(%ld): o#:%ld(%ld)\n",
				resource_strings[type],
				m_stats[type].predicted_count,
				m_stats[type].maximum_predicted_count,
				m_stats[type].missed_count,
				m_stats[type].maximum_missed_count,
				m_stats[type].other_count,
				m_stats[type].maximum_other_count);
		}
	}
	else
	{
		csmemset(m_status_flags, false, sizeof(m_status_flags));
	}

	stats_clear();
}

bool find_cache_block(geometry_block_info *block_info, long *render_model_index, long *section_index, bool *is_instance, long *lightmap_bucket_index)
{
	match_assert(THIS_FILE, 1191, section_index);
	match_assert(THIS_FILE, 1192, render_model_index);
	match_assert(THIS_FILE, 1193, is_instance);
	match_assert(THIS_FILE, 1194, lightmap_bucket_index);

	*section_index = NONE;
	*render_model_index = NONE;
	*is_instance = false;
	*lightmap_bucket_index = NONE;

	long owner_tag_index = block_info->owner_tag_index;
	unsigned long group_tag = tag_get_group_tag(owner_tag_index);

	switch (group_tag)
	{
	case STRUCTURE_BSP_TAG:
	{
		if (owner_tag_index == global_structure_bsp_tag_index_get())
		{
			structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, owner_tag_index);

			match_assert(THIS_FILE, 1210, structure);

			for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
			{
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1214, structure)->clusters, cluster_index, structure_cluster);

				if (&cluster->block_info == block_info)
				{
					*section_index = cluster_index;
					*render_model_index = NONE;
					*is_instance = false;
					*lightmap_bucket_index = NONE;
					return true;
				}
			}

			for (long definition_index = 0; definition_index < structure->instanced_geometry_definitions.count; definition_index++)
			{
				structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition);

				if (&definition->block_info == block_info)
				{
					*section_index = definition_index;
					*render_model_index = NONE;
					*is_instance = true;
					*lightmap_bucket_index = NONE;
					return true;
				}
			}
		}
		break;
	}
	break;
	case RENDER_MODEL_DEFINITION_TAG:
	{
		render_model_definition *render_model_definition = (struct render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, owner_tag_index);

		match_assert(THIS_FILE, 1245, render_model_definition);

		for (long model_section_index = 0; model_section_index < render_model_definition->sections.count; model_section_index++)
		{
			render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model_definition->sections, model_section_index, render_model_section);

			if (&section->block_info == block_info)
			{
				*section_index = model_section_index;
				*render_model_index = owner_tag_index;
				*is_instance = false;
				*lightmap_bucket_index = NONE;
				return true;
			}
		}
		break;
	}
	}

	return false;
}

void c_prediction_stats::update_cinematic_stats(string_id animation_name, real animation_time)
{
	if (m_generate_prediction_scripts && cinematic_in_progress())
	{
		if (!m_cinematic_prediction_scripts_buffer)
		{
			m_cinematic_prediction_scripts_buffer = (cinematic_geometry_prediction_entry *)system_malloc(k_maximum_cinematic_prediction_entries * sizeof(cinematic_geometry_prediction_entry));
		}

		if (animation_name != m_last_animation_name || animation_time != m_last_animation_time)
		{
			long new_block_count = 0;

			for (long block_index = 0; block_index < m_num_of_requested_geometry_blocks; block_index++)
			{
				bool found = false;

				for (long last_frame_block_index = 0; last_frame_block_index < m_num_of_requested_geometry_blocks_last_frame; last_frame_block_index++)
				{
					if (m_requested_geometry_blocks_last_frame[last_frame_block_index] == m_requested_geometry_blocks[block_index])
					{
						found = true;
						break;
					}
				}

				if (!found)
				{
					new_block_count++;

					char const *tag_name = tag_get_name_safe(m_requested_geometry_blocks[block_index]->owner_tag_index);

					if (tag_name)
					{
						long section_index;
						long render_model_index;
						long bucket_index;
						bool is_instance;

						if (find_cache_block(m_requested_geometry_blocks[block_index], &render_model_index, &section_index, &is_instance, &bucket_index))
						{
							if (VALID_INDEX(m_num_of_cinematic_prediction_entries, k_maximum_cinematic_prediction_entries))
							{
								cinematic_geometry_prediction_entry *entry = &m_cinematic_prediction_scripts_buffer[m_num_of_cinematic_prediction_entries];

								entry->block_info = m_requested_geometry_blocks[block_index];
								entry->animation_name = animation_name;
								entry->tick = (long)(animation_time * 30.0f);
								csstrnzcpy(entry->tag_name, tag_name, sizeof(entry->tag_name));
								entry->section_index = section_index;
								entry->is_instance = is_instance;
								entry->lightmap_bucket_index = bucket_index;
								entry->render_model_index = render_model_index;
								m_num_of_cinematic_prediction_entries++;
							}
						}
					}
				}
			}
		}

		csmemcpy(m_requested_geometry_blocks_last_frame, m_requested_geometry_blocks, m_num_of_requested_geometry_blocks * sizeof(m_requested_geometry_blocks[0]));
		m_num_of_requested_geometry_blocks_last_frame = m_num_of_requested_geometry_blocks;
		m_num_of_requested_geometry_blocks = 0;
		m_last_animation_name = animation_name;
		m_last_animation_time = animation_time;
	}

	stats_clear();
}

#ifdef TAG_BUILD
void c_prediction_stats::generate_cinematic_prediction_scripts()
{
	if (m_cinematic_prediction_scripts_buffer && m_generate_prediction_scripts)
	{
		for (long entry_index = 0; entry_index < m_num_of_cinematic_prediction_entries; entry_index++)
		{
			cinematic_geometry_prediction_entry *entry = &m_cinematic_prediction_scripts_buffer[entry_index];

			if (entry->animation_name != g_script_animation_name || global_structure_bsp_index_get() != g_script_structure_bsp_index)
			{
				if (g_script_animation_name != _string_id_empty_string)
				{
					error(_error_immediate, c_string_resource(2624).c_str());
					error(_error_immediate, L"");
				}

#ifdef TAG_BUILD
				error(_error_immediate, c_string_resource(2625).c_str(), c_string_converter(string_id_get_string_const(entry->animation_name)).get_wide());
#else
				error(_error_immediate, "(script dormant %s_predict ", string_id_get_string_const(entry->animation_name));
#endif
				g_script_animation_name = entry->animation_name;
				g_script_structure_bsp_index = global_structure_bsp_index_get();
				g_script_last_tick = 0;
				g_script_sleep_ticks = 0;
			}

			if (entry->tick != g_script_last_tick)
			{
				if (g_script_last_tick != 0)
				{
					error(_error_immediate, L"");
				}

				long sleep_ticks = entry->tick - g_script_sleep_ticks;

				g_script_sleep_ticks += sleep_ticks;
#ifdef TAG_BUILD
				error(_error_immediate, c_string_resource(2626).c_str(), sleep_ticks);
#else
				error(_error_immediate, "\t(sleep %ld)", sleep_ticks);
#endif
				g_script_last_tick = entry->tick;
			}

			if (entry->render_model_index != NONE)
			{
#ifdef TAG_BUILD
				error(_error_immediate, c_string_resource(2627).c_str(), c_string_converter(entry->tag_name).get_wide(), entry->section_index);
#else
				error(_error_immediate, "\t(predict_model_section %s %ld)", entry->tag_name, entry->section_index);
#endif
			}
			else if (entry->lightmap_bucket_index != NONE)
			{
			}
			else if (entry->is_instance)
			{
#ifdef TAG_BUILD
				error(_error_immediate, c_string_resource(2629).c_str(), c_string_converter(entry->tag_name).get_wide(), entry->section_index, 1);
#else
				error(_error_immediate, "\t(predict_structure_section %s %ld %ld)", entry->tag_name, entry->section_index, 1);
#endif
			}
			else if (entry->section_index != NONE)
			{
#ifdef TAG_BUILD
				error(_error_immediate, c_string_resource(2629).c_str(), c_string_converter(entry->tag_name).get_wide(), entry->section_index, 0);
#else
				error(_error_immediate, "\t(predict_structure_section %s %ld %ld)", entry->tag_name, entry->section_index, 0);
#endif
			}
		}

		error(_error_immediate, L"");
		error(_error_immediate, c_string_resource(2624).c_str());
		m_num_of_cinematic_prediction_entries = 0;
	}

	if (m_cinematic_prediction_scripts_buffer)
	{
		system_free(m_cinematic_prediction_scripts_buffer);
		m_cinematic_prediction_scripts_buffer = NULL;
	}
}
#else
void c_prediction_stats::generate_cinematic_prediction_scripts()
{
	if (m_cinematic_prediction_scripts_buffer && m_generate_prediction_scripts)
	{
		for (long entry_index = 0; entry_index < m_num_of_cinematic_prediction_entries; entry_index++)
		{
			cinematic_geometry_prediction_entry *entry = &m_cinematic_prediction_scripts_buffer[entry_index];

			if (entry->animation_name != g_script_animation_name || global_structure_bsp_index_get() != g_script_structure_bsp_index)
			{
				if (g_script_animation_name != _string_id_empty_string)
				{
					error(_error_immediate, ")");
					error(_error_immediate, "");
				}

				error(_error_immediate, "(script dormant %s_predict ", string_id_get_string_const(entry->animation_name));
				g_script_animation_name = entry->animation_name;
				g_script_structure_bsp_index = global_structure_bsp_index_get();
				g_script_last_tick = 0;
				g_script_sleep_ticks = 0;
			}

			if (entry->tick != g_script_last_tick)
			{
				if (g_script_last_tick != 0)
				{
					error(_error_immediate, "");
				}

				long sleep_ticks = entry->tick - g_script_sleep_ticks;

				g_script_sleep_ticks += sleep_ticks;
				error(_error_immediate, "\t(sleep %ld)", sleep_ticks);
				g_script_last_tick = entry->tick;
			}

			if (entry->render_model_index != NONE)
			{
				error(_error_immediate, "\t(predict_model_section %s %ld)", entry->tag_name, entry->section_index);
			}
			else if (entry->lightmap_bucket_index != NONE)
			{
			}
			else if (entry->is_instance)
			{
				error(_error_immediate, "\t(predict_structure_section %s %ld %ld)", entry->tag_name, entry->section_index, 1);
			}
			else if (entry->section_index != NONE)
			{
				error(_error_immediate, "\t(predict_structure_section %s %ld %ld)", entry->tag_name, entry->section_index, 0);
			}
		}

		error(_error_immediate, "");
		error(_error_immediate, ")");
		m_num_of_cinematic_prediction_entries = 0;
	}

	if (m_cinematic_prediction_scripts_buffer)
	{
		system_free(m_cinematic_prediction_scripts_buffer);
		m_cinematic_prediction_scripts_buffer = NULL;
	}
}
#endif

void c_prediction_stats::add_requrested_geometry_blocks(geometry_block_info *block_info)
{
	bool found = false;

	for (long block_index = 0; block_index < m_num_of_requested_geometry_blocks; block_index++)
	{
		if (m_requested_geometry_blocks[block_index] == block_info)
		{
			found = true;
			break;
		}
	}

	if (!found && m_num_of_requested_geometry_blocks < k_maximum_requested_geometry_blocks)
	{
		m_requested_geometry_blocks[m_num_of_requested_geometry_blocks] = block_info;
		m_num_of_requested_geometry_blocks++;
	}
}

void c_prediction_stats::initialze_for_script_generation()
{
	if (m_generate_prediction_scripts)
	{
		g_script_animation_name = _string_id_empty_string;
		g_script_last_tick = 0;
		g_script_sleep_ticks = 0;
		g_script_structure_bsp_index = NONE;
		m_last_animation_name = _string_id_empty_string;
		m_last_animation_time = -1.0f;
		m_num_of_requested_geometry_blocks = 0;
		m_num_of_requested_geometry_blocks_last_frame = 0;
		m_cinematic_prediction_scripts_buffer = NULL;
		m_num_of_cinematic_prediction_entries = 0;
	}
}
