/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cache/predicted_resources.h"
#include "cache/sound_cache.h"
#include "cache/texture_cache.h"
#include "effects/effect_definitions.h"
#include "effects/old_particle_definitions.h"
#include "items/weapon_definitions.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_models.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "sound/sound_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\cache\\predicted_resources.cpp"

#define SHADER_TAG 'shdr'

/* ---------- prototypes */

#ifdef TAG_BUILD
static long predicted_resources_get_global_scenario_structure_bsp_block_index(structure_bsp *structure);
static bool predicted_resources_should_predict_object_type(long type);
#endif
static void predicted_resources_render_model_geometry_precache(long render_model_index);
static void predicted_resources_cluster_geometry_precache(long structure_bsp_index, long cluster_index);
static void predicted_resources_lightmap_cluster_geometry_precache(long structure_bsp_block_index, long cluster_index);
static void predicted_resources_lightmap_scenery_object_geometry_precache(long structure_bsp_block_index, long object_index);
static void predicted_resources_sound_precache(long sound_definition_index);

/* ---------- definitions */

#ifdef TAG_BUILD
TAG_ENUM(predicted_resource_type_enum, k_number_of_predicted_resource_types)
{
	"bitmap",
	"sound",
	"render model geometry",
	"cluster geometry",
	"cluster lightmap geometry",
	"model lightmap geometry"
};

GLOBAL_TAG_BLOCK(predicted_resource_block, 1024, sizeof(predicted_resource), NULL, NULL, NULL)
{
	{ _field_enum, "type", &predicted_resource_type_enum },
	{ _field_short_integer, "resource index" },
	{ _field_long_integer, "tag index" },
	FIELD_TERMINATOR
};
#endif

/* ---------- code */

#ifdef TAG_BUILD
void predicted_resources_clear(tag_block *predicted_resources)
{
	tag_block_resize(predicted_resources, 0);
}

void predicted_resources_add_resource(tag_block *predicted_resources, short type, long tag_index, short resource_index)
{
	predicted_resource *resource;
	short index;

	switch (type)
	{
	case _predicted_resource_bitmap:
	{
		bitmap_group *bitmap_group = bitmap_group_get(tag_index);

		match_assert(THIS_FILE, 111, resource_index>=0 && resource_index<bitmap_group->bitmaps.count);
		break;
	}
	case _predicted_resource_sound:
	{
		sound_definition *sound = (sound_definition *)tag_get(SOUND_DEFINITION_TAG, tag_index);

		match_assert(THIS_FILE, 117, resource_index==NONE);
		break;
	}
	case _predicted_resource_render_model_geometry:
		match_assert(THIS_FILE, 123, tag_index!=NONE);
		match_assert(THIS_FILE, 124, resource_index==NONE);
		break;
	case _predicted_resource_cluster_geometry:
	{
		structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);

		match_assert(THIS_FILE, 131, resource_index>=0 && resource_index<structure->clusters.count);
		break;
	}
	case _predicted_resource_lightmap_cluster_geometry:
	case _predicted_resource_lightmap_scenery_object_geometry:
		break;
	default:
		match_halt(THIS_FILE, 146);
		break;
	}

	for (index = 0; index < predicted_resources->count; index++)
	{
		resource = TAG_BLOCK_GET_ELEMENT(predicted_resources, index, predicted_resource);

		if (tag_index == resource->tag_index && resource_index == resource->resource_index && type == resource->type)
		{
			return;
		}
	}

	index = (short)tag_block_add_element(predicted_resources);
	resource = TAG_BLOCK_GET_ELEMENT(predicted_resources, index, predicted_resource);
	resource->type = type;
	resource->tag_index = tag_index;
	resource->resource_index = resource_index;
}

void predicted_resources_add_resoures_from_object_index(tag_block *predicted_resources, long object_index)
{
	object_datum *object = object_get(object_index);

	if (predicted_resources_should_predict_object_type(object->object.type))
	{
		object_definition *object_definition = object_definition_get(object->definition_index);
		long structure_bsp_block_index = predicted_resources_get_global_scenario_structure_bsp_block_index(global_structure_bsp_get());
		long lightmap_object_index = rasterizer_model_compute_lightmap_index_from_object(object_index);

		predicted_resources_add_resources_from_model_tag(predicted_resources, object_definition->object.model.index);

		if (lightmap_object_index != NONE)
		{
			predicted_resources_add_resource(predicted_resources, _predicted_resource_lightmap_scenery_object_geometry, structure_bsp_block_index, (short)lightmap_object_index);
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
	short index;

	for (index = 0; index < predicted_resources->count; index++)
	{
		predicted_resource *resource = TAG_BLOCK_GET_ELEMENT(predicted_resources, index, predicted_resource);
	}

	return size;
}

void predicted_resources_add_resources_from_model_tag(tag_block *predicted_resources, long model_index)
{
	match_assert(THIS_FILE, 210, predicted_resources);

	if (model_index != NONE)
	{
		s_model_definition *model = model_definition_get(model_index);

		predicted_resources_add_resources_from_render_model_tag(predicted_resources, model->render_model.index);
	}
}

void predicted_resources_add_resources_from_render_model_tag(tag_block *predicted_resources, long render_model_index)
{
	match_assert(THIS_FILE, 226, predicted_resources);

	if (render_model_index != NONE)
	{
		render_model_definition *render_model = render_model_definition_get(render_model_index);

		predicted_resources_add_resource(predicted_resources, _predicted_resource_render_model_geometry, render_model_index, NONE);
	}
}

void predicted_resources_add_resources_from_shader_tag(tag_block *predicted_resources, long shader_index, short bitmap_index)
{
	match_assert(THIS_FILE, 253, predicted_resources);

	if (shader_index != NONE)
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, tag_group_get(tag_get_group_tag(shader_index))->header_block_definition->current_field_set->field_ptr, tag_get(SHADER_TAG, shader_index));
		tag_field_scan_state_add_field_type(&state, _field_tag_reference);

		while (tag_field_scan(&state))
		{
			tag_reference const *reference = (tag_reference const *)state.address;

			match_assert(THIS_FILE, 267, state.field->type==_field_tag_reference);

			if (reference->index != NONE && reference->group_tag == BITMAP_GROUP_TAG)
			{
				bitmap_group *bitmap_group = bitmap_group_get(reference->index);

				predicted_resources_add_resource(predicted_resources, _predicted_resource_bitmap, reference->index, bitmap_index % bitmap_group->bitmaps.count);
			}
		}
	}
}

void predicted_resources_add_resources_from_cluster(tag_block *predicted_resources, long structure_bsp_index, long structure_bsp_block_index, long cluster_index)
{
	long state;
	long object_index;

	predicted_resources_add_resource(predicted_resources, _predicted_resource_cluster_geometry, structure_bsp_index, (short)cluster_index);
	predicted_resources_add_resource(predicted_resources, _predicted_resource_lightmap_cluster_geometry, structure_bsp_block_index, (short)cluster_index);

	for (object_index = cluster_get_first_noncollideable_object(&state, cluster_index); object_index != NONE; object_index = cluster_get_next_noncollideable_object(&state))
	{
		predicted_resources_add_resoures_from_object_index(predicted_resources, object_index);
	}

	object_index = cluster_get_first_collideable_object(&state, cluster_index);

	while (object_index != NONE)
	{
		predicted_resources_add_resoures_from_object_index(predicted_resources, object_index);
		object_index = cluster_get_next_collideable_object(&state);
	}
}

void predicted_resources_add_resources_from_effect_tag(tag_block *predicted_resources, long effect_index)
{
	match_assert(THIS_FILE, 312, predicted_resources);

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

			for (event_index = 0; event_index < effect->events.count; event_index++)
			{
				effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&effect->events, event_index, effect_event_definition);
				short particles_index;
				short part_index;

				for (particles_index = 0; particles_index < event->particles.count; particles_index++)
				{
					effect_particles_definition *particles = TAG_BLOCK_GET_ELEMENT(&event->particles, particles_index, effect_particles_definition);

					predicted_resources_add_resources_from_particle_tag(predicted_resources, particles->particle.index);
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
	match_assert(THIS_FILE, 362, predicted_resources);

	if (particle_index != NONE)
	{
		old_particle_definition *particle = old_particle_definition_get(particle_index);

		if (particle->bitmap.index != NONE)
		{
			bitmap_group *bitmap_group = bitmap_group_get(particle->bitmap.index);
			short sequence_index;

			for (sequence_index = particle->first_sequence_index;
				sequence_index < particle->first_sequence_index + particle->initial_sequence_count + particle->looping_sequence_count + particle->final_sequence_count;
				sequence_index++)
			{
				if (sequence_index >= 0 && sequence_index < bitmap_group->sequences.count)
				{
					bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, bitmap_group_sequence);
					short sprite_index;

					for (sprite_index = 0; sprite_index < sequence->sprites.count; sprite_index++)
					{
					}
				}
			}
		}
	}
}

void predicted_resources_add_resources_from_weapon_tag(tag_block *predicted_resources, long weapon_index)
{
	match_assert(THIS_FILE, 407, predicted_resources);

	if (weapon_index != NONE)
	{
		weapon_definition *weapon_definition = weapon_definition_get(weapon_index);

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
#endif

void predicted_resources_precache(tag_block *predicted_resources)
{
	short resource_index;

	for (resource_index = 0; resource_index < predicted_resources->count; resource_index++)
	{
		predicted_resource *resource = TAG_BLOCK_GET_ELEMENT(predicted_resources, resource_index, predicted_resource);

		switch (resource->type)
		{
		case _predicted_resource_bitmap:
			texture_cache_bitmap_precache(TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(resource->tag_index)->bitmaps, resource->resource_index, bitmap_data), 0.0f);
			break;
		case _predicted_resource_sound:
			predicted_resources_sound_precache(resource->tag_index);
			break;
		case _predicted_resource_render_model_geometry:
			predicted_resources_render_model_geometry_precache(resource->tag_index);
			break;
		case _predicted_resource_cluster_geometry:
			predicted_resources_cluster_geometry_precache(resource->tag_index, resource->resource_index);
			break;
		case _predicted_resource_lightmap_cluster_geometry:
			predicted_resources_lightmap_cluster_geometry_precache(resource->tag_index, resource->resource_index);
			break;
		case _predicted_resource_lightmap_scenery_object_geometry:
			predicted_resources_lightmap_scenery_object_geometry_precache(resource->tag_index, resource->resource_index);
			break;
		}
	}
}

static void predicted_resources_render_model_geometry_precache(long render_model_index)
{
	render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
	long section_index;

	for (section_index = 0; section_index < render_model->sections.count; section_index++)
	{
		render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

		geometry_cache_predict(&section->block_info);
	}
}

static void predicted_resources_cluster_geometry_precache(long structure_bsp_index, long cluster_index)
{
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);
	structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

	geometry_cache_predict(&cluster->block_info);
}

static void predicted_resources_lightmap_cluster_geometry_precache(long structure_bsp_block_index, long cluster_index)
{
	if (rasterizer_lightmaps_available())
	{
		scenario *scenario = global_scenario_get();
		scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_block_index, scenario_structure_bsp_reference);
		structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, reference->structure_lightmap.index);
		structure_lightmap_group *lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
		structure_lightmap_section *lightmap_cluster = TAG_BLOCK_GET_ELEMENT(&lightmap_group->sections, cluster_index, structure_lightmap_section);

		geometry_cache_predict(&lightmap_cluster->block_info);
	}
}

static void predicted_resources_lightmap_scenery_object_geometry_precache(long structure_bsp_block_index, long object_index)
{
	if (rasterizer_lightmaps_available())
	{
		scenario *scenario = global_scenario_get();
		scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_block_index, scenario_structure_bsp_reference);
		structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, reference->structure_lightmap.index);
		structure_lightmap_group *lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
		structure_lightmap_scenery_object *scenery_object = TAG_BLOCK_GET_ELEMENT(&lightmap_group->scenery_objects, object_index, structure_lightmap_scenery_object);
		long section_index;

		for (section_index = 0; section_index < scenery_object->sections.count; section_index++)
		{
			structure_lightmap_section *section = TAG_BLOCK_GET_ELEMENT(&scenery_object->sections, section_index, structure_lightmap_section);

			geometry_cache_block_precache(&section->block_info);
		}
	}
}

static void predicted_resources_sound_precache(long sound_definition_index)
{
	sound_definition *sound = (sound_definition *)tag_get(SOUND_DEFINITION_TAG, sound_definition_index);
	short pitch_range_index;

	for (pitch_range_index = 0; pitch_range_index < sound->pitch_ranges.count; pitch_range_index++)
	{
		sound_pitch_range *pitch_range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, sound_pitch_range);
		short permutation_index;

		for (permutation_index = 0; permutation_index < pitch_range->actual_permutation_count; permutation_index++)
		{
			_sound_cache_sound_request(TAG_BLOCK_GET_ELEMENT(&pitch_range->permutations, permutation_index, sound_permutation), FLAG(_sound_cache_request_load_bit));
		}
	}
}

void predicted_resources_initialize(void)
{
}

void predicted_resources_dispose(void)
{
}

void predicted_resources_initialize_for_new_map(void)
{
}

void predicted_resources_dispose_from_old_map(void)
{
}

#ifdef TAG_BUILD
static
#endif
long predicted_resources_get_global_scenario_structure_bsp_block_index(structure_bsp *structure)
{
	long result = NONE;
	scenario *scenario = global_scenario_get();
	long block_index;

	for (block_index = 0; block_index < scenario->structure_bsp_references.count; block_index++)
	{
		scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, block_index, scenario_structure_bsp_reference);
		structure_bsp *reference_structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);

		if (structure == reference_structure)
		{
			result = block_index;
			break;
		}
	}

	return result;
}

void predicted_resources_initialize_for_new_structure_bsp(void)
{
#ifdef TAG_BUILD
	scenario *scenario = global_scenario_get();
	structure_bsp *structure = global_structure_bsp_get();
	long structure_bsp_block_index = predicted_resources_get_global_scenario_structure_bsp_block_index(structure);
	short cluster_index;

	for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
		unsigned long *cluster_pvs = structure_bsp_get_cluster_pvs(structure, cluster_index);
		short visible_cluster_index;

		predicted_resources_clear(&cluster->predicted_resources);

		if (cluster->sky_index >= 0 && cluster->sky_index < scenario->sky_references.count)
		{
			tag_reference *sky_reference = TAG_BLOCK_GET_ELEMENT(&scenario->sky_references, cluster->sky_index, tag_reference);

			if (sky_reference->index != NONE)
			{
				predicted_resources_add_resources_from_render_model_tag(&cluster->predicted_resources, sky_definition_get(sky_reference->index)->model.index);
			}
		}

		for (visible_cluster_index = 0; visible_cluster_index < structure->clusters.count; visible_cluster_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(cluster_pvs, visible_cluster_index))
			{
				predicted_resources_add_resources_from_cluster(&cluster->predicted_resources, global_structure_bsp_tag_index_get(), structure_bsp_block_index, visible_cluster_index);
			}
		}
	}
#endif
}

void predicted_resources_dispose_from_old_structure_bsp(void)
{
}
