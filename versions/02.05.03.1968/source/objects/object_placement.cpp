/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "cutscene/cinematics.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "scenario/scenario.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\objects\\object_placement.cpp"

enum
{
	_object_mask_has_permutation = _object_mask_unit | _object_mask_weapon | _object_mask_scenery,
	_object_mask_placed_on_bsp_switch = _object_mask_scenery | _object_mask_light_fixture
};

/* ---------- prototypes */

#ifdef TAG_BUILD
static bool valid_object_placement(object_placement_data const *data);
static void object_placement_determine_bsp_attachment(void);
#endif

/* ---------- code */

void object_placement_initialize(void)
{
}

void object_placement_dispose(void)
{
}

void object_placement_initialize_for_new_map(void)
{
}

void object_placement_dispose_from_old_map(void)
{
}

void object_placement_initialize_for_new_structure_bsp(void)
{
#ifdef TAG_BUILD
	object_placement_determine_bsp_attachment();
#endif

	if (!game_in_editor() && (!cinematic_in_progress() || !cinematic_globals->cinematic_suppress_bsp_object_creation))
	{
		scenario *scenario = global_scenario_get();
		short object_type;

		for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
		{
			if (TEST_FLAG(_object_mask_placed_on_bsp_switch, object_type))
			{
				object_type_definition *definition = object_type_definition_get(object_type);

				if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
				{
					long scenario_datum_element_size;
					tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
					tag_block *scenario_palette = scenario_get_object_type_scenario_palette(scenario, object_type);
					short scenario_datum_index;

					objects_memory_compact();

					for (scenario_datum_index = 0; scenario_datum_index < scenario_datums->count; scenario_datum_index++)
					{
						s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, scenario_datum_index, scenario_datum_element_size);

						if ((scenario_object->header.name_index == NONE || object_index_from_name_index(scenario_object->header.name_index) == NONE)
							&& !TEST_FLAG(scenario_object->object.placement_flags, _scenario_object_placement_not_automatic_bit)
							&& TEST_FLAG(scenario_object->object.manual_bsp_flags, global_structure_bsp_index))
						{
							long object_index = object_new_from_scenario(object_type, scenario_datum_index, scenario_object, scenario_palette);

							if (global_structure_lightmap_get() && object_type == _object_type_scenery && object_index != NONE)
							{
								structure_lightmap *lightmap = global_structure_lightmap_get();
								structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

								for (long lightmap_object_index = 0; lightmap_object_index < group->scenery_objects.count; lightmap_object_index++)
								{
									structure_lightmap_scenery_object *lightmap_object = TAG_BLOCK_GET_ELEMENT(&group->scenery_objects, lightmap_object_index, structure_lightmap_scenery_object);

									if (lightmap_object->scenario_datum_index == scenario_datum_index)
									{
										scenery_datum *scenery = scenery_get(object_index);

										scenery->scenery.lightmap_object_index = lightmap_object_index;
										break;
									}
								}
							}

							objects_garbage_collection();
						}
					}
				}
			}
		}
	}
}

void object_placement_dispose_from_old_structure_bsp(void)
{
	c_object_iterator<object_datum> iterator;

	iterator.begin(_object_mask_placed_on_bsp_switch, 0);
	while (iterator.next())
	{
		object_datum *object = iterator.get_datum();

		if (object->object.name_index == NONE)
		{
			object_delete(iterator.get_index());
		}
	}
}

bool object_placement_data_new_from_scenario_object(short object_type, s_scenario_object const *scenario_object, tag_block *palette, object_placement_data *out_placement_data)
{
	bool success = false;

	match_assert(THIS_FILE, 156, out_placement_data);

	object_type_definition *type_definition = object_type_definition_get(object_type);

	if (type_definition != NULL
		&& scenario_object->header.palette_entry_index != NONE
		&& IN_RANGE(scenario_object->header.palette_entry_index, 0, palette->count - 1))
	{
#ifdef TAG_BUILD
		match_vassert(THIS_FILE, 167, type_definition->palette_tag_block_definition == palette->definition,
			"object type passed to object_placement_data_new_from_scenario_object doesn't match the palette");
#endif

		scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(palette, scenario_object->header.palette_entry_index, scenario_object_palette_entry);

		if (palette_entry->reference.index != NONE)
		{
			object_placement_data_new(out_placement_data, palette_entry->reference.index, NONE);

			out_placement_data->position = scenario_object->object.position;
			out_placement_data->scale = scenario_object->object.scale;
			vectors3d_from_euler_angles3d(&out_placement_data->forward, &out_placement_data->up, &scenario_object->object.rotation);
			SET_FLAG(out_placement_data->flags, _new_object_mirrored_bit, TEST_FLAG(scenario_object->object.transform_flags, _scenario_object_transform_mirrored_bit));
			success = true;

			if (TEST_FLAG(_object_mask_has_permutation, object_type)
				&& type_definition->placement_tag_block_element_size >= sizeof(s_scenario_object_with_permutation))
			{
				s_scenario_object_with_permutation const *permuted_object = (s_scenario_object_with_permutation const *)scenario_object;

				out_placement_data->variant_name = permuted_object->permutation.variant_name;
			}
		}
	}

	return success;
}

#ifdef TAG_BUILD

static bool valid_object_placement(object_placement_data const *data)
{
	bool valid = true;

	if (global_structure_bsp_index != NONE)
	{
		object_definition *definition = object_definition_get(data->definition_index);
		real_matrix4x3 matrix;
		real_point3d bounding_sphere_center;

		matrix4x3_from_point_and_vectors(&matrix, &data->position, &data->forward, &data->up);
		matrix4x3_transform_point(&matrix, &definition->object.bounding_offset, &bounding_sphere_center);
		valid = scenario_leaf_index_from_point(&data->position) != NONE || scenario_leaf_index_from_point(&bounding_sphere_center) != NONE;
	}

	return valid;
}

long object_placement_synchronize_in_editor(long object_index, short object_type, long scenario_datum_index)
{
	scenario *scenario = global_scenario_get();
	long scenario_datum_element_size;
	tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
	tag_block *scenario_palette = scenario_get_object_type_scenario_palette(scenario, object_type);

	global_random_seed_allow_use();

	if (scenario_datum_index >= 0 && scenario_datum_index < scenario_datums->count)
	{
		s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, scenario_datum_index, scenario_datum_element_size);
		object_datum *object = object_try_and_get(object_index);
		long definition_index = NONE;
		object_placement_data data;
		bool valid;

		if (scenario_object->header.palette_entry_index >= 0 && scenario_object->header.palette_entry_index < scenario_palette->count)
		{
			definition_index = TAG_BLOCK_GET_ELEMENT(scenario_palette, scenario_object->header.palette_entry_index, scenario_object_palette_entry)->reference.index;
		}

		valid = object_placement_data_new_from_scenario_object(object_type, scenario_object, scenario_palette, &data) && valid_object_placement(&data);

		if (object != NULL)
		{
			if (definition_index != NONE
				&& object->definition_index == definition_index
				&& object_get_variant_index(object_index) == object_lookup_variant_index_from_name(object_index, data.variant_name))
			{
				if (!valid)
				{
					object_delete(object_index);
					object_index = NONE;
				}
			}
			else
			{
				object_delete(object_index);
				object = NULL;
			}
		}

		if (object == NULL)
		{
			object_index = NONE;

			if (definition_index != NONE && valid)
			{
				object_index = object_new(&data);

				if (object_index != NONE)
				{
					object_type_place(object_index, scenario_object);
				}
			}
		}

		if (object_index != NONE)
		{
			object_definition *definition;
			real_matrix4x3 matrix;
			real_point3d position;

			object = object_get(object_index);
			definition = object_definition_get(object->definition_index);
			matrix4x3_rotation_from_angles(&matrix, scenario_object->object.rotation.yaw, scenario_object->object.rotation.pitch, scenario_object->object.rotation.roll);
			match_assert_valid_real_matrix4x3(THIS_FILE, 299, &matrix);
			position = scenario_object->object.position;

			if (definition->object.model.index != NONE)
			{
				s_model_definition *model = model_definition_get(definition->object.model.index);

				if (model->physics.index != NONE)
				{
					position.z += object->object.bounding_sphere_radius * 0.5f;
				}
			}

			object_set_position(object_index, &position, &matrix.forward, &matrix.up);
			object->object.name_index = scenario_object->header.name_index;
			object->object.scenario_datum_index = scenario_datum_index;

			if (!realcmp(object->object.scale, scenario_object->object.scale))
			{
				object_set_scale(object_index, scenario_object->object.scale, 0);
			}
		}

		if (scenario_object->header.name_index != NONE)
		{
			scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, scenario_object->header.name_index, scenario_object_name);

			object_name->runtime_object_type = object_type;
			object_name->runtime_scenario_datum_index = (short)scenario_datum_index;
			object_set_object_index_for_name_index(scenario_object->header.name_index, object_index);
		}
	}

	global_random_seed_disallow_use();

	return object_index;
}

void object_placement_synchronize_in_game(short object_type, long scenario_datum_index)
{
	c_object_iterator<object_datum> iterator;
	long object_index;

	iterator.begin(FLAG(object_type), 0);
	object_index = NONE;

	while (iterator.next())
	{
		object_datum *object = iterator.get_datum();

		if (object->object.type == object_type && object->object.scenario_datum_index == scenario_datum_index)
		{
			object_index = iterator.get_index();
			break;
		}
	}

	object_placement_synchronize_in_editor(object_index, object_type, scenario_datum_index);
}

#endif

bool object_placement_inside_structure_bsp(short object_type, s_scenario_object const *scenario_object)
{
	bool inside_bsp = false;

	match_assert(THIS_FILE, 372, scenario_object);

	if (global_structure_bsp_index_get() != NONE && object_type != NONE && scenario_object->header.palette_entry_index != NONE)
	{
		scenario *scenario = global_scenario_get();
		tag_block *scenario_palette = scenario_get_object_type_scenario_palette(scenario, object_type);
		scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(scenario_palette, scenario_object->header.palette_entry_index, scenario_object_palette_entry);

		if (palette_entry->reference.index != NONE)
		{
			object_definition *object_definition = object_definition_get(palette_entry->reference.index);
			real_matrix4x3 matrix;
			real_point3d bounding_sphere_center;

			matrix4x3_rotation_from_angles(&matrix, scenario_object->object.rotation.yaw, scenario_object->object.rotation.pitch, scenario_object->object.rotation.roll);
			matrix.position = scenario_object->object.position;
			matrix4x3_transform_point(&matrix, &object_definition->object.bounding_offset, &bounding_sphere_center);

			if (scenario_leaf_index_from_point(&scenario_object->object.position) != NONE || scenario_leaf_index_from_point(&bounding_sphere_center) != NONE)
			{
				inside_bsp = true;
			}
		}
	}

	return inside_bsp;
}

#ifdef TAG_BUILD

/* Every object that has a name is found through the name. */
void scenario_placement_postprocess_object_names(scenario *scenario, bool for_editing)
{
	if (!for_editing)
	{
		short object_type;

		for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
		{
			object_type_definition *definition = object_type_definition_get(object_type);

			if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
			{
				long scenario_datum_element_size;
				tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
				short scenario_datum_index;

				for (scenario_datum_index = 0; scenario_datum_index < scenario_datums->count; scenario_datum_index++)
				{
					s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, scenario_datum_index, scenario_datum_element_size);

					if (scenario_object->header.name_index != NONE)
					{
						if (scenario_object->header.name_index >= 0 && scenario_object->header.name_index < scenario->object_names.count)
						{
							scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&scenario->object_names, scenario_object->header.name_index, scenario_object_name);

							object_name->runtime_object_type = object_type;
							object_name->runtime_scenario_datum_index = scenario_datum_index;
						}
						else
						{
							/* the object type is passed twice */
							error(_error_silent, "scenario_placement_postprocess_object_names: object type %d, datum #%d has invalid name index #%d not in [0, %d)",
								object_type, object_type, scenario_datum_index, scenario_object->header.name_index, scenario->object_names.count);
							scenario_object->header.name_index = NONE;
						}
					}
				}
			}
		}
	}
}

static void object_placement_determine_bsp_attachment(void)
{
	if (!game_in_editor() && global_structure_bsp_index != NONE)
	{
		scenario *scenario = global_scenario_get();
		short object_type;

		for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
		{
			if (TEST_FLAG(_object_mask_placed_on_bsp_switch, object_type))
			{
				object_type_definition *definition = object_type_definition_get(object_type);

				if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
				{
					long scenario_datum_element_size;
					tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
					short scenario_datum_index;

					for (scenario_datum_index = 0; scenario_datum_index < scenario_datums->count; scenario_datum_index++)
					{
						s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, scenario_datum_index, scenario_datum_element_size);

						SET_FLAG(scenario_object->object.manual_bsp_flags, global_structure_bsp_index, object_placement_inside_structure_bsp(object_type, scenario_object));
					}
				}
			}
		}
	}
}

#endif

void object_placement_create_objects(long game_mode)
{
	if (game_mode != _game_mode_editor)
	{
		scenario *scenario = global_scenario_get();
		short object_type;

		for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
		{
			if (!TEST_FLAG(_object_mask_placed_on_bsp_switch, object_type))
			{
				object_type_definition *definition = object_type_definition_get(object_type);

				if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
				{
					long scenario_datum_element_size;
					tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
					tag_block *scenario_palette = scenario_get_object_type_scenario_palette(scenario, object_type);
					short scenario_datum_index;

					for (scenario_datum_index = 0; scenario_datum_index < scenario_datums->count; scenario_datum_index++)
					{
						s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, scenario_datum_index, scenario_datum_element_size);

						if (!TEST_FLAG(scenario_object->object.placement_flags, _scenario_object_placement_not_automatic_bit))
						{
							object_new_from_scenario(object_type, scenario_datum_index, scenario_object, scenario_palette);
							objects_garbage_collection();
						}
					}
				}
			}
		}
	}
}

tag_block *scenario_get_object_type_scenario_datums(scenario *scenario, short object_type, long *size)
{
	long placement_tag_block_offset;
	long placement_tag_block_element_size;

	object_type_get_placement_tag_block(object_type, &placement_tag_block_offset, &placement_tag_block_element_size);
	match_assert(THIS_FILE, 505, placement_tag_block_offset!=NONE);
	match_assert(THIS_FILE, 506, placement_tag_block_offset>=0 && placement_tag_block_offset<=sizeof(struct scenario)+sizeof(struct tag_block));

	if (size != NULL)
	{
		*size = placement_tag_block_element_size;
	}

	return (tag_block *)((byte *)scenario + placement_tag_block_offset);
}

tag_block *scenario_get_object_type_scenario_palette(scenario *scenario, short object_type)
{
	long palette_tag_block_offset = object_type_get_palette_tag_block_offset(object_type);

	match_assert(THIS_FILE, 519, palette_tag_block_offset!=NONE);
	match_assert(THIS_FILE, 520, palette_tag_block_offset>=0 && palette_tag_block_offset<=sizeof(struct scenario)+sizeof(struct tag_block));

	return (tag_block *)((byte *)scenario + palette_tag_block_offset);
}

#ifdef TAG_BUILD

s_scenario_object *object_get_scenario_object(long object_index)
{
	s_scenario_object *scenario_object = NULL;
	object_datum *object = object_get(object_index);

	if (object->object.scenario_datum_index != NONE && object_type_definition_get(object->object.type)->placement_tag_block_offset != NONE)
	{
		long scenario_datum_element_size = 0;
		tag_block *scenario_datums = scenario_get_object_type_scenario_datums(global_scenario_get(), object->object.type, &scenario_datum_element_size);

		scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, object->object.scenario_datum_index, scenario_datum_element_size);
	}

	return scenario_object;
}

#endif
