#include "mcc/vista.h"

/* the original has no iterator debugging: no call of _Debug_pointer, and predicates that cannot compare the other way round */
#define _HAS_ITERATOR_DEBUGGING 0

/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/progress.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/players.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery_definitions.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\object_placement.cpp"

enum
{
	k_maximum_scenario_object_datum_count = 5176
};

enum
{
	k_campaign_objects_use_player_appearance = false
};

enum
{
	_object_mask_has_permutation = _object_mask_unit | _object_mask_weapon | FLAG(_object_type_scenery) | _object_mask_crate,
	_object_mask_bsp_policy_always_placed = _object_mask_unit | _object_mask_item | _object_mask_crate | _object_mask_creature,
	_object_mask_persistent_state_always = _object_mask_bsp_policy_always_placed | _object_mask_machine | _object_mask_control,
	_object_mask_can_have_persistent_state = FLAG(_object_type_scenery)
};

/* scenario_object_can_be_placed_in_active_bsp */
enum
{
	_scenario_object_placement_include_not_automatically_placed_bit = 0
};

/* ---------- macros */

#define MAKE_BSP_INDEX_KEY(low, high) (((low) & 0xFFFF) | (((high) << 16) & 0xFFFF0000))

/* ---------- types */

struct s_object_placement_globals
{
	short placed_structure_bsp_index;
};

/* ---------- prototypes */

s_scenario_object *find_scenario_object(e_object_type object_type, long scenario_datum_index);
bool object_inside_bsp_transition(long object_index, long bsp_index_key);
bool scenario_object_managed_by_script(s_scenario_object const *scenario_object);

bool object_definition_has_persistent_state(e_object_type object_type, long object_definition_index);
bool scenario_object_is_placed_globally(s_scenario_object const *scenario_object);
bool scenario_object_has_persistent_state(s_scenario_object const *scenario_object);
bool valid_object_creation_position(long object_definition_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real scale);

/* ---------- globals */

s_object_placement_globals *object_placement_globals;

static long const g_maximum_scenario_object_datum_counts[NUMBER_OF_OBJECT_TYPES] =
{
	128,
	256,
	128,
	256,
	0,
	0,
	2000,
	400,
	100,
	500,
	256,
	1024,
	128
};

/* ---------- code */

void object_placement_initialize(void)
{
	object_placement_globals = (s_object_placement_globals *)game_state_malloc("object placement globals", NULL, sizeof(s_object_placement_globals));
	match_malloc_assert(THIS_FILE, 101, object_placement_globals);
}

void object_placement_initialize_for_new_map(void)
{
	object_placement_globals->placed_structure_bsp_index = NONE;
}

void object_placement_initialize_for_new_structure_bsp(void)
{
	match_assert(THIS_FILE, 131, global_structure_bsp_index==object_placement_globals->placed_structure_bsp_index);

	progress_new("placing objects on bsp");

	if (!cinematic_in_progress() || !cinematic_suppressing_bsp_object_creation())
	{
		object_placement_create_bsp_objects();
	}
	progress_done();
}

void object_placement_reset_from_teleport(long object_index)
{
	object_datum *object = object_get(object_index);

#ifdef DEBUG
	{
		s_scenario_object *scenario_object = object->object.object_identifier.is_scenario_object()
			? find_scenario_object(object->object.object_identifier.get_type(), object->object.scenario_datum_index)
			: NULL;

		match_assert(THIS_FILE, 263, !object->object.object_identifier.is_scenario_object() || scenario_object!=NULL);
	}
#endif

	bool object_was_in_limbo = object->object.flags.test(_object_in_limbo_bit);
	bool object_should_reconnect = object->object.flags.test(_object_reconnect_to_map_bit);

	if (object_was_in_limbo && object_should_reconnect)
	{
		object_set_in_limbo(object_index, false);
		object->object.flags.set(_object_reconnect_to_map_bit, false);
		object->object.structure_bsp_index = (char)global_structure_bsp_index_get();
	}
}

__declspec(noinline) s_scenario_object *find_scenario_object(e_object_type object_type, long scenario_datum_index)
{
	s_scenario_object *scenario_object = NULL;
	object_type_definition *definition = object_type_definition_get(object_type);

	if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
	{
		long scenario_datum_element_size;
		tag_block *scenario_datums = scenario_get_object_type_scenario_datums(global_scenario_get(), object_type, &scenario_datum_element_size);

		if (IN_RANGE(scenario_datum_index, 0, scenario_datums->count - 1))
		{
			scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, scenario_datum_index, scenario_datum_element_size);
		}
	}

	return scenario_object;
}

long object_placement_bsp_index_key_from_bsp_indices(long first_bsp_index, long second_bsp_index)
{
	long min_bsp_index = MIN(first_bsp_index, second_bsp_index);
	long max_bsp_index = MAX(first_bsp_index, second_bsp_index);

	return MAKE_BSP_INDEX_KEY(min_bsp_index, max_bsp_index);
}

bool object_inside_bsp_transition(long object_index, long bsp_index_key);

/* The operands are the wrong way round for std::upper_bound. */

bool object_placement_inside_structure_bsp(e_object_type object_type, s_scenario_object const *scenario_object)
{
	bool inside_bsp = false;

	match_assert(THIS_FILE, 870, scenario_object);

	if (global_structure_bsp_index_get() != NONE && object_type != NONE && scenario_object->header.palette_entry_index != NONE)
	{
		scenario *scenario = global_scenario_get();
		tag_block *scenario_palette = scenario_get_object_type_scenario_palette(scenario, object_type);
		scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(scenario_palette, scenario_object->header.palette_entry_index, scenario_object_palette_entry);
		match_assert(THIS_FILE, 880, palette_entry);

		if (palette_entry->reference.index != NONE)
		{
			real_vector3d forward;
			real_vector3d up;

			vectors3d_from_euler_angles3d(&forward, &up, &scenario_object->object.rotation);
			inside_bsp = valid_object_creation_position(palette_entry->reference.index, &scenario_object->object.position, &forward, &up, scenario_object_get_scale(scenario_object));
		}
	}

	return inside_bsp;
}

void object_placement_create_global_objects(long game_mode, bool test_object_existence_before_creation)
{
	scenario *scenario = global_scenario_get();

	for (e_object_type object_type = _object_type_biped; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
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
				bool can_place_object = scenario_object_is_placed_globally(scenario_object);

				if (test_object_existence_before_creation)
				{
					long object_index = scenario_object->object.object_identifier.find_object_index();

					if (object_index != NONE)
					{
						can_place_object = false;
					}
				}

				if (can_place_object)
				{
					object_new_from_scenario(object_type, scenario_datum_index, scenario_object, scenario_palette, true);
					objects_garbage_collection();
				}
			}
		}
	}
}

void object_placement_create_bsp_objects(void);

tag_block *scenario_get_object_type_scenario_datums(scenario *scenario, e_object_type object_type, long *size)
{
	long placement_tag_block_element_size;
	long placement_tag_block_offset;

	object_type_get_placement_tag_block(object_type, &placement_tag_block_offset, &placement_tag_block_element_size);
	match_assert(THIS_FILE, 1110, placement_tag_block_offset!=NONE);
	match_assert(THIS_FILE, 1111, placement_tag_block_offset>=0 && placement_tag_block_offset<=sizeof(struct scenario)+sizeof(struct tag_block));

	if (size != NULL)
	{
		*size = placement_tag_block_element_size;
	}

	return (tag_block *)((byte *)scenario + placement_tag_block_offset);
}

tag_block *scenario_get_object_type_scenario_palette(scenario *scenario, e_object_type object_type)
{
	long palette_tag_block_offset = object_type_get_palette_tag_block_offset(object_type);

	match_assert(THIS_FILE, 1124, palette_tag_block_offset!=NONE);
	match_assert(THIS_FILE, 1125, palette_tag_block_offset>=0 && palette_tag_block_offset<=sizeof(struct scenario)+sizeof(struct tag_block));
	match_assert(THIS_FILE, 1127, scenario);

	return (tag_block *)((byte *)scenario + palette_tag_block_offset);
}

scenario_object_palette_entry *scenario_object_get_palette_entry(scenario *scenario, s_scenario_object const *scenario_object)
{
	match_assert(THIS_FILE, 1136, scenario_object);

	scenario_object_palette_entry *palette_entry = NULL;

	if (scenario_object->header.palette_entry_index != NONE)
	{
		long palette_index = scenario_object->header.palette_entry_index;
		e_object_type object_type = scenario_object->object.object_identifier.get_type();

		if (IN_RANGE(object_type, 0, NUMBER_OF_OBJECT_TYPES - 1))
		{
			object_type_definition *type_definition = object_type_definition_get(object_type);

			if (type_definition->palette_tag_block_offset != NONE)
			{
				tag_block *palette = scenario_get_object_type_scenario_palette(scenario, object_type);

				if (IN_RANGE(palette_index, 0, palette->count - 1))
				{
					palette_entry = TAG_BLOCK_GET_ELEMENT(palette, palette_index, scenario_object_palette_entry);
				}
			}
		}
	}

	return palette_entry;
}

object_definition *scenario_object_get_object_definition(scenario *scenario, s_scenario_object const *scenario_object)
{
	object_definition *object_definition = NULL;
	scenario_object_palette_entry *palette_entry = scenario_object_get_palette_entry(scenario, scenario_object);

	if (palette_entry != NULL && palette_entry->reference.index != NONE)
	{
		object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, palette_entry->reference.index);
	}

	return object_definition;
}

bool scenario_object_managed_by_script(s_scenario_object const *scenario_object)
{
	match_assert(THIS_FILE, 1243, scenario_object);

	return scenario_object->header.name_index != NONE;
}

__declspec(noinline) bool object_definition_has_persistent_state(e_object_type object_type, long object_definition_index)
{
	match_assert(THIS_FILE, 1217, object_definition_index!=NONE);

	bool persistent_state = TEST_MASK(FLAG(object_type), _object_mask_persistent_state_always);

	if (!persistent_state && TEST_MASK(FLAG(object_type), _object_mask_can_have_persistent_state))
	{
		object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_definition_index);

		if (object_definition != NULL)
		{
			long model_definition_index = object_definition->object.model.index;

			if (model_definition_index != NONE)
			{
				s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, model_definition_index);

				persistent_state = model_definition->damage_info.count > 0;
			}
		}
	}

	return persistent_state;
}

bool scenario_object_is_placed_globally(s_scenario_object const *scenario_object)
{
	bool object_is_placed_at_startup = !scenario_object->object.placement_flags.test(_scenario_object_placement_not_automatic_bit);
	bool object_is_persistent = scenario_object_has_persistent_state(scenario_object);
	bool global_placement = scenario_object_managed_by_script(scenario_object)
		|| get_runtime_object_placement_policy(scenario_object) != _object_bsp_placement_policy_only_on_origin_bsp;

	return object_is_placed_at_startup && (object_is_persistent || global_placement);
}

__declspec(noinline) bool scenario_object_has_persistent_state(s_scenario_object const *scenario_object)
{
	match_assert(THIS_FILE, 1252, scenario_object);

	bool persistent_state = false;

	if (scenario_object_managed_by_script(scenario_object))
	{
		persistent_state = true;
	}
	else
	{
		e_object_type object_type = scenario_object->object.object_identifier.get_type();
		scenario_object_palette_entry *palette_entry = scenario_object_get_palette_entry(global_scenario_get(), scenario_object);

		if (palette_entry != NULL && palette_entry->reference.index != NONE)
		{
			long object_definition_index = palette_entry->reference.index;

			persistent_state = object_definition_has_persistent_state(object_type, object_definition_index);
		}
	}

	return persistent_state;
}

__declspec(noinline) e_object_bsp_placement_policy get_runtime_object_placement_policy(s_scenario_object const *scenario_object)
{
	match_assert(THIS_FILE, 1304, scenario_object);

	e_object_bsp_placement_policy runtime_policy = _object_bsp_placement_policy_never;

	switch (scenario_object->object.bsp_placement_policy)
	{
	case _scenario_object_bsp_placement_default:
		switch (scenario_object->object.object_identifier.get_source())
		{
		case _object_source_structure_object:
			runtime_policy = _object_bsp_placement_policy_only_on_origin_bsp;
			break;
		case _object_source_editor:
			runtime_policy = scenario_object->object.object_identifier.get_origin_bsp() != NONE
				&& !TEST_MASK(FLAG(scenario_object->object.object_identifier.get_type()), _object_mask_bsp_policy_always_placed)
				? _object_bsp_placement_policy_only_on_origin_bsp
				: _object_bsp_placement_policy_always;
			break;
		default:
			match_vassert(THIS_FILE, 1327, false, "invalid scenario object source for runtime bsp policy");
			break;
		}
		break;
	case _scenario_object_bsp_placement_always:
		runtime_policy = _object_bsp_placement_policy_always;
		break;
	case _scenario_object_bsp_placement_manual_flags:
		runtime_policy = _object_bsp_placement_policy_manual_bsp_flags;
		break;
	}

	return runtime_policy;
}

bool valid_object_creation_position(long object_definition_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real scale)
{
	match_assert(THIS_FILE, 1357, object_definition_index!=NONE);
	match_assert(THIS_FILE, 1358, position);
	match_assert(THIS_FILE, 1359, forward);
	match_assert(THIS_FILE, 1360, up);

	bool inside_bsp = scenario_leaf_index_from_point(position) != NONE;

	if (!inside_bsp)
	{
		object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_definition_index);
		real_matrix4x3 root_node_matrix = *global_identity4x3;

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

			if (model_definition->render_model.index != NONE)
			{
				render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model_definition->render_model.index);
				real_orientation root_node_orientation;

				render_model_definition_get_node_orientation(render_model, 0, &root_node_orientation);
				matrix4x3_from_orientation(&root_node_matrix, &root_node_orientation);
			}
		}

		real_matrix4x3 matrix;
		real_point3d bounding_sphere_center;

		matrix4x3_from_point_and_vectors(&matrix, position, forward, up);
		matrix4x3_multiply(&matrix, &root_node_matrix, &matrix);
		matrix4x3_transform_point(&matrix, &object_definition->object.bounding_offset, &bounding_sphere_center);

		if (scenario_leaf_index_from_point(&bounding_sphere_center) != NONE)
		{
			inside_bsp = true;
		}
	}

	return inside_bsp;
}

__declspec(noinline) real scenario_object_get_scale(s_scenario_object const *scenario_object)
{
	match_assert(THIS_FILE, 1406, scenario_object);

	return scenario_object->object.scale > 0.0f ? scenario_object->object.scale : 1.0f;
}

void object_placement_dispose(void)
{
}

void object_placement_dispose_from_old_map(void)
{
}

void object_placement_dispose_from_old_structure_bsp(void)
{
}
