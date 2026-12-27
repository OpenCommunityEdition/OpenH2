/* ---------- headers */

#include "cache/cache_files.h"
#ifdef TAG_BUILD
#include "editor/editor_stubs.h"
#endif
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/players.h"
#include "math/color_math.h"
#ifdef TAG_BUILD
#include "math/random_math.h"
#endif
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#ifdef TAG_BUILD
#include "memory/wrapped_arrays.h"
#endif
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

#ifdef TAG_BUILD
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "scenario/scenario_constants.h"
#endif

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\objects\\object_placement.cpp"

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

#ifdef TAG_BUILD
/* where the scenario places the object with this identifier */
struct s_scenario_object_lookup
{
	c_object_identifier object_identifier;
	long scenario_datum_index;
	long name_index;
	s_scenario_object *scenario_object;
	bool reconnected;
};
#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
static void object_placement_set_in_limbo(long object_index, bool in_limbo);
static bool scenario_object_lookup_sort(s_scenario_object_lookup const *a, s_scenario_object_lookup const *b);
static bool scenario_object_lookup_compare(s_scenario_object_lookup const &lookup, c_object_identifier const &object_identifier);
static void object_placement_reconnect_to_map_internal(void);
void havok_shapes_clear_mopp_object_index_array();
#endif

static s_scenario_object *find_scenario_object(e_object_type object_type, long scenario_datum_index);
static void object_placement_deactivate(long object_index);
static bool object_exists_in_new_structure_bsp(long object_index, s_scenario_object const *scenario_object, short old_structure_bsp_index, short new_structure_bsp_index);
static bool test_object_bsp_placement(long object_index, short old_structure_bsp_index, short new_structure_bsp_index);
static bool object_inside_bsp_transition(long object_index, long bsp_index_key);
static bool object_bsp_index_key_compare_lower_bound(s_scenario_bsp_switch_transition_volume const &transition_volume, long bsp_index_key);
static bool object_bsp_index_key_compare_upper_bound(long bsp_index_key, s_scenario_bsp_switch_transition_volume const &transition_volume);
static bool scenario_object_managed_by_script(s_scenario_object const *scenario_object);
static bool object_datum_has_persistent_state(long object_index);
static bool object_definition_has_persistent_state(e_object_type object_type, long object_definition_index);
static bool scenario_object_is_placed_globally(s_scenario_object const *scenario_object);
static bool scenario_object_has_persistent_state(s_scenario_object const *scenario_object);
static bool valid_object_creation_position(long object_definition_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real scale);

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

#ifdef TAG_BUILD
/* objects of the structure whose position is locked in the editor are made anew when the scenario changes; a guess, nobody sets it */
bool object_placement_recreate_locked_objects;
#endif

/* ---------- code */

void object_placement_initialize(void)
{
	object_placement_globals = (s_object_placement_globals *)game_state_malloc("object placement globals", NULL, sizeof(s_object_placement_globals));
	match_assert(THIS_FILE, 99, object_placement_globals);
}

void object_placement_dispose(void)
{
}

void object_placement_initialize_for_new_map(void)
{
	object_placement_globals->placed_structure_bsp_index = NONE;
}

void object_placement_dispose_from_old_map(void)
{
}

void object_placement_initialize_for_new_structure_bsp(void)
{
	match_assert(THIS_FILE, 129, global_structure_bsp_index==object_placement_globals->placed_structure_bsp_index);

	progress_new("placing objects on bsp");
#ifdef TAG_BUILD
	havok_shapes_clear_mopp_object_index_array();
	object_placement_reconnect_to_map_internal();
#endif

	if (!cinematic_in_progress() || !cinematic_suppressing_bsp_object_creation())
	{
		object_placement_create_bsp_objects();
	}
	progress_done();
}

void object_placement_dispose_from_old_structure_bsp(void)
{
}

void object_placement_prepare_to_switch_structure_bsp(short new_structure_bsp_index)
{
	short old_structure_bsp_index = object_placement_globals->placed_structure_bsp_index;

	match_assert(THIS_FILE, 161, old_structure_bsp_index==NONE || (old_structure_bsp_index>=0 && old_structure_bsp_index<global_scenario_get()->structure_bsp_references.count));
	match_assert(THIS_FILE, 162, new_structure_bsp_index==NONE || (new_structure_bsp_index>=0 && new_structure_bsp_index<global_scenario_get()->structure_bsp_references.count));

	if (old_structure_bsp_index != new_structure_bsp_index)
	{
		c_object_iterator<object_datum> iterator;

		iterator.begin(0, 0);
		while (iterator.next())
		{
			object_datum *object = iterator.get_datum();

			if (object->object.parent_object_index == NONE && object->object.object_identifier.get_source() != _object_source_none)
			{
				long object_index = iterator.get_index();
				s_scenario_object *scenario_object = object->object.object_identifier.is_scenario_object()
					? find_scenario_object(object->object.object_identifier.get_type(), object->object.scenario_datum_index)
					: NULL;

				match_assert(THIS_FILE, 186, !object->object.object_identifier.is_scenario_object() || scenario_object!=NULL);

				bool object_was_in_limbo = object->object.flags.test(_object_in_limbo_bit);
				bool object_should_reconnect = object->object.flags.test(_object_reconnect_to_map_bit);
				bool object_should_exist = object_exists_in_new_structure_bsp(object_index, scenario_object, old_structure_bsp_index, new_structure_bsp_index);

				if (object_is_or_contains_player(object_index))
				{
					object_should_exist = true;
				}

				if (object_was_in_limbo)
				{
					if (object_should_exist && object_should_reconnect)
					{
						object_set_in_limbo(object_index, false);
						object->object.flags.set(_object_reconnect_to_map_bit, false);
					}
				}
				else if (!object_should_exist)
				{
					object_placement_deactivate(object_index);
				}

				if (object_should_exist && new_structure_bsp_index != NONE)
				{
					object->object.structure_bsp_index = (char)new_structure_bsp_index;
				}
			}
		}
	}

	object_placement_globals->placed_structure_bsp_index = new_structure_bsp_index;
}

void object_placement_restore(long game_state_flags)
{
#ifdef TAG_BUILD
	object_placement_reconnect_to_map();
#endif
}

void object_placement_reset_from_teleport(long object_index)
{
	object_datum *object = object_get(object_index);

#ifdef DEBUG
	{
		s_scenario_object *scenario_object = object->object.object_identifier.is_scenario_object()
			? find_scenario_object(object->object.object_identifier.get_type(), object->object.scenario_datum_index)
			: NULL;

		match_assert(THIS_FILE, 257, !object->object.object_identifier.is_scenario_object() || scenario_object!=NULL);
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

bool object_placement_data_new_from_scenario_object(e_object_type object_type, long scenario_datum_index, s_scenario_object const *scenario_object, tag_block *palette, bool force_physically_simulated_objects_at_rest, object_placement_data *out_placement_data)
{
	bool success = false;

	match_assert(THIS_FILE, 288, out_placement_data);

	bool can_place_object = !scenario_object->object.placement_flags.test(_scenario_object_placement_never_bit);
	object_type_definition *type_definition = object_type_definition_get(object_type);

	if (object_type == _object_type_scenery && game_is_multiplayer())
	{
		s_scenario_scenery const *scenario_scenery = (s_scenario_scenery const *)scenario_object;
		long game_engine_index = game_options_get()->game_variant.game_engine_index;

		if (scenario_scenery->scenery.game_engine_flags != 0
			&& scenario_scenery->scenery.game_engine_flags != MASK(k_scenario_scenery_game_engine_flags_count))
		{
			switch (game_engine_index)
			{
			case _game_engine_type_ctf:
				can_place_object = TEST_FLAG(scenario_scenery->scenery.game_engine_flags, _scenario_scenery_ctf_bit);
				break;
			case _game_engine_type_slayer:
				can_place_object = TEST_FLAG(scenario_scenery->scenery.game_engine_flags, _scenario_scenery_slayer_bit);
				break;
			case _game_engine_type_oddball:
				can_place_object = TEST_FLAG(scenario_scenery->scenery.game_engine_flags, _scenario_scenery_oddball_bit);
				break;
			case _game_engine_type_king:
				can_place_object = TEST_FLAG(scenario_scenery->scenery.game_engine_flags, _scenario_scenery_king_bit);
				break;
			case _game_engine_type_juggernaut:
				can_place_object = TEST_FLAG(scenario_scenery->scenery.game_engine_flags, _scenario_scenery_juggernaut_bit);
				break;
			case _game_engine_type_territories:
				can_place_object = TEST_FLAG(scenario_scenery->scenery.game_engine_flags, _scenario_scenery_territories_bit);
				break;
			case _game_engine_type_assault:
				can_place_object = TEST_FLAG(scenario_scenery->scenery.game_engine_flags, _scenario_scenery_assault_bit);
				break;
			}
		}
	}

	if (can_place_object
		&& type_definition != NULL
		&& scenario_object->header.palette_entry_index != NONE
		&& IN_RANGE(scenario_object->header.palette_entry_index, 0, palette->count - 1))
	{
		match_vassert(THIS_FILE, 328, type_definition->palette_tag_block_definition==palette->definition, "object type passed to object_placement_data_new_from_scenario_object doesn't match the palette");
		scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(palette, scenario_object->header.palette_entry_index, scenario_object_palette_entry);

		if (palette_entry->reference.index != NONE)
		{
			object_placement_data_new(out_placement_data, palette_entry->reference.index, NONE, NULL);

			out_placement_data->position = scenario_object->object.position;
			out_placement_data->scale = scenario_object_get_scale(scenario_object);
			vectors3d_from_euler_angles3d(&out_placement_data->forward, &out_placement_data->up, &scenario_object->object.rotation);
			out_placement_data->bsp_placement_policy = get_runtime_object_placement_policy(scenario_object);
			success = true;

			if (TEST_MASK(FLAG(object_type), _object_mask_has_permutation)
				&& type_definition->placement_tag_block_element_size >= sizeof(s_scenario_object_with_permutation))
			{
				s_scenario_object_with_permutation const *permuted_object = (s_scenario_object_with_permutation const *)scenario_object;

				out_placement_data->variant_name = permuted_object->permutation.variant_name;
				out_placement_data->change_color_override_mask = permuted_object->permutation.active_change_color_flags;
				for (long color_index = 0; color_index < k_scenario_object_change_color_count; color_index++)
				{
					pixel32_to_real_rgb_color(permuted_object->permutation.change_colors[color_index], &out_placement_data->change_color_overrides[color_index]);
				}

				if (game_is_campaign() && k_campaign_objects_use_player_appearance)
				{
					long player_index = NONE;

					for (long user_index = players_first_active_user(); user_index != NONE && player_index == NONE; user_index = players_next_active_user(user_index))
					{
						long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;

						if (unit_index != NONE)
						{
							object_datum *object = object_get(unit_index);

							if (!object->object.damage_flags.test(_object_dead_bit))
							{
								player_index = player_index_from_user_index(user_index);
							}
						}
					}

					if (player_index == NONE)
					{
						player_index = player_index_from_user_index(players_first_active_user());
					}

					if (player_index != NONE)
					{
						player_setup_object_appearance(player_index, out_placement_data);
					}
				}
			}
		}

		{
			c_object_identifier const *identifier = &scenario_object->object.object_identifier;

			match_assert(THIS_FILE, 403, identifier->get_type()==object_type);
			match_assert(THIS_FILE, 404, identifier->is_scenario_object());
			out_placement_data->object_identifier = *identifier;
		}

		if (force_physically_simulated_objects_at_rest
			&& TEST_MASK(FLAG(scenario_object->object.object_identifier.get_type()), _object_mask_physically_simulated))
		{
			SET_FLAG(out_placement_data->flags, _new_object_at_rest_bit, true);
		}
		else
		{
			SET_FLAG(out_placement_data->flags, _new_object_at_rest_bit, scenario_object->object.placement_flags.test(_scenario_object_placement_create_at_rest_bit));
		}

		out_placement_data->scenario_datum_index = scenario_datum_index;
	}

	return success;
}

static s_scenario_object *find_scenario_object(e_object_type object_type, long scenario_datum_index)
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

static void object_placement_deactivate(long object_index)
{
	if (object_datum_has_persistent_state(object_index))
	{
		object_datum *object = object_get(object_index);

		object_set_in_limbo(object_index, true);
		object->object.flags.set(_object_reconnect_to_map_bit, true);
	}
	else if (simulation_query_object_is_predicted(object_index))
	{
	}
	else
	{
		object_delete_immediately(object_index);
	}
}

static bool object_exists_in_new_structure_bsp(long object_index, s_scenario_object const *scenario_object, short old_structure_bsp_index, short new_structure_bsp_index)
{
	bool object_exists = false;
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 815, !scenario_object || object->object.object_identifier.is_equal(&scenario_object->object.object_identifier));

	switch (object->object.bsp_placement_policy)
	{
	case _object_bsp_placement_policy_always:
		object_exists = test_object_bsp_placement(object_index, old_structure_bsp_index, new_structure_bsp_index);
		break;
	case _object_bsp_placement_policy_only_on_origin_bsp:
		match_assert(THIS_FILE, 824, scenario_object);
		object_exists = new_structure_bsp_index == scenario_object->object.object_identifier.get_origin_bsp();
		break;
	case _object_bsp_placement_policy_manual_bsp_flags:
		match_assert(THIS_FILE, 829, scenario_object);
		object_exists = TEST_FLAG(scenario_object->object.manual_bsp_flags, new_structure_bsp_index);
		break;
	case _object_bsp_placement_policy_never:
		object_exists = false;
		break;
	default:
		match_vassert(THIS_FILE, 838, false, "invalid object bsp placement policy");
		break;
	}

	return object_exists;
}

static bool test_object_bsp_placement(long object_index, short old_structure_bsp_index, short new_structure_bsp_index)
{
	bool result = false;

	if (new_structure_bsp_index != NONE)
	{
		object_datum *object = object_get(object_index);
		short first_bsp_index = old_structure_bsp_index != object->object.structure_bsp_index ? object->object.structure_bsp_index : old_structure_bsp_index;
		short second_bsp_index = new_structure_bsp_index;
		long bsp_pair_key = object_placement_bsp_index_key_from_bsp_indices(first_bsp_index, second_bsp_index);

		result = object->object.structure_bsp_index == second_bsp_index
			|| object->object.structure_bsp_index == NONE
			|| object_inside_bsp_transition(object_index, bsp_pair_key);
	}

	return result;
}

static bool object_inside_bsp_transition(long object_index, long bsp_index_key)
{
	bool found_transition_volume = false;
	bool inside_transition = false;
	scenario *scenario = global_scenario_get();

	if (scenario->bsp_switch_transition_volumes.count > 0)
	{
		s_scenario_bsp_switch_transition_volume const *transition_volumes = TAG_BLOCK_GET_RANGE(&scenario->bsp_switch_transition_volumes, 0, scenario->bsp_switch_transition_volumes.count, s_scenario_bsp_switch_transition_volume);
		s_scenario_bsp_switch_transition_volume const *transition_volumes_end = transition_volumes + scenario->bsp_switch_transition_volumes.count;
		s_scenario_bsp_switch_transition_volume const *first_matching_transition_volume = std::lower_bound(transition_volumes, transition_volumes_end, bsp_index_key, object_bsp_index_key_compare_lower_bound);
		s_scenario_bsp_switch_transition_volume const *last_matching_volume = std::upper_bound(transition_volumes, transition_volumes_end, bsp_index_key, object_bsp_index_key_compare_upper_bound);

		for (s_scenario_bsp_switch_transition_volume const *transition_volume = first_matching_transition_volume; !inside_transition && transition_volume < last_matching_volume; transition_volume++)
		{
			if (transition_volume->trigger_volume_index != NONE)
			{
				found_transition_volume = true;
				inside_transition = scenario_trigger_volume_test_object(transition_volume->trigger_volume_index, object_index);
			}
		}
	}

	if (!found_transition_volume)
	{
		inside_transition = true;
	}

	return inside_transition;
}

static bool object_bsp_index_key_compare_lower_bound(s_scenario_bsp_switch_transition_volume const &transition_volume, long bsp_index_key)
{
	return transition_volume.bsp_index_key < bsp_index_key;
}

/* The operands are the wrong way round for std::upper_bound. */
static bool object_bsp_index_key_compare_upper_bound(long bsp_index_key, s_scenario_bsp_switch_transition_volume const &transition_volume)
{
	return transition_volume.bsp_index_key < bsp_index_key;
}

bool object_placement_inside_structure_bsp(e_object_type object_type, s_scenario_object const *scenario_object)
{
	bool inside_bsp = false;

	match_assert(THIS_FILE, 850, scenario_object);

	if (global_structure_bsp_index_get() != NONE && object_type != NONE && scenario_object->header.palette_entry_index != NONE)
	{
		scenario *scenario = global_scenario_get();
		tag_block *scenario_palette = scenario_get_object_type_scenario_palette(scenario, object_type);
		scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(scenario_palette, scenario_object->header.palette_entry_index, scenario_object_palette_entry);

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

void object_placement_create_bsp_objects(void)
{
	scenario *scenario = global_scenario_get();
	c_static_flags<k_maximum_scenario_object_datum_count> processed_scenario_object_flags(k_maximum_scenario_object_datum_count, 0);
	c_static_array<long, NUMBER_OF_OBJECT_TYPES> scenario_object_offsets;

	{
		long next_scenario_flag_offset = 0;

		for (e_object_type object_type = _object_type_biped; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
		{
			object_type_definition *definition = object_type_definition_get(object_type);

			if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
			{
				scenario_object_offsets[object_type] = next_scenario_flag_offset;
				next_scenario_flag_offset += g_maximum_scenario_object_datum_counts[object_type];
			}
			else
			{
				scenario_object_offsets[object_type] = NONE;
			}
		}
		match_assert(THIS_FILE, 951, next_scenario_flag_offset==k_maximum_scenario_object_datum_count);
	}

	{
		c_object_iterator<object_datum> iterator;

		iterator.begin(0, 0);
		while (iterator.next())
		{
			object_datum *object = iterator.get_datum();

			if (object->object.object_identifier.is_scenario_object())
			{
				match_assert(THIS_FILE, 964, object->object.scenario_datum_index!=NONE);

				e_object_type type = object->object.object_identifier.get_type();
				long placement_index = object->object.scenario_datum_index;
				long scenario_flag_offset = scenario_object_offsets[type];
#ifdef DEBUG
				s_scenario_object *scenario_object = find_scenario_object(type, placement_index);

				match_assert(THIS_FILE, 973, scenario_object);
				match_assert(THIS_FILE, 974, object->object.object_identifier.is_equal(&scenario_object->object.object_identifier));
#endif
				match_assert(THIS_FILE, 975, scenario_flag_offset!=NONE);
				processed_scenario_object_flags.set(scenario_flag_offset + placement_index, true);
			}
		}
	}

	for (e_object_type object_type = _object_type_biped; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
	{
		object_type_definition *definition = object_type_definition_get(object_type);

		if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
		{
			long scenario_datum_element_size;
			tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
			tag_block *scenario_palette = scenario_get_object_type_scenario_palette(scenario, object_type);
			long scenario_flag_offset = scenario_object_offsets[object_type];

			match_assert(THIS_FILE, 997, scenario_flag_offset!=NONE);
			objects_memory_compact();

			for (long scenario_datum_index = 0; scenario_datum_index < scenario_datums->count; scenario_datum_index++)
			{
				if (!processed_scenario_object_flags.test(scenario_flag_offset + scenario_datum_index))
				{
					s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, scenario_datum_index, scenario_datum_element_size);

					if (!scenario_object_managed_by_script(scenario_object))
					{
						bool object_is_persistent = scenario_object_has_persistent_state(scenario_object);
						bool can_place_object = !object_is_persistent && scenario_object_can_be_placed_in_active_bsp(object_type, scenario_object, 0);

						if (can_place_object)
						{
							object_new_from_scenario(object_type, scenario_datum_index, scenario_object, scenario_palette, true);
							objects_garbage_collection();
						}
					}
				}
			}
		}
	}
}

tag_block *scenario_get_object_type_scenario_datums(scenario *scenario, e_object_type object_type, long *size)
{
	long placement_tag_block_offset;
	long placement_tag_block_element_size;

	object_type_get_placement_tag_block(object_type, &placement_tag_block_offset, &placement_tag_block_element_size);
	match_assert(THIS_FILE, 1089, placement_tag_block_offset!=NONE);
	match_assert(THIS_FILE, 1090, placement_tag_block_offset>=0 && placement_tag_block_offset<=sizeof(struct scenario)+sizeof(struct tag_block));

	if (size != NULL)
	{
		*size = placement_tag_block_element_size;
	}

	return (tag_block *)((byte *)scenario + placement_tag_block_offset);
}

tag_block *scenario_get_object_type_scenario_palette(scenario *scenario, e_object_type object_type)
{
	long palette_tag_block_offset = object_type_get_palette_tag_block_offset(object_type);

	match_assert(THIS_FILE, 1103, palette_tag_block_offset!=NONE);
	match_assert(THIS_FILE, 1104, palette_tag_block_offset>=0 && palette_tag_block_offset<=sizeof(struct scenario)+sizeof(struct tag_block));

	return (tag_block *)((byte *)scenario + palette_tag_block_offset);
}

scenario_object_palette_entry *scenario_object_get_palette_entry(scenario *scenario, s_scenario_object const *scenario_object)
{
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

bool scenario_object_can_be_placed_in_active_bsp(e_object_type object_type, s_scenario_object const *scenario_object, unsigned long flags)
{
	match_assert(THIS_FILE, 1160, scenario_object);

	bool result = false;
	bool automatic_placement = !scenario_object->object.placement_flags.test(_scenario_object_placement_not_automatic_bit);
	bool include_not_automatically_placed = TEST_FLAG(flags, _scenario_object_placement_include_not_automatically_placed_bit);

	if (automatic_placement || include_not_automatically_placed)
	{
		if (scenario_object->object.bsp_placement_policy != _scenario_object_bsp_placement_manual_flags)
		{
			short origin_bsp_index = scenario_object->object.object_identifier.get_origin_bsp();
			bool in_active_bsp = origin_bsp_index == NONE || origin_bsp_index == global_structure_bsp_index_get();
			bool is_global = scenario_object_managed_by_script(scenario_object) || scenario_object_is_placed_globally(scenario_object);

			result = in_active_bsp || is_global;
		}
		else
		{
			result = TEST_FLAG(scenario_object->object.manual_bsp_flags, global_structure_bsp_index_get());
		}
	}

	return result;
}

static bool scenario_object_managed_by_script(s_scenario_object const *scenario_object)
{
	match_assert(THIS_FILE, 1218, scenario_object);

	return scenario_object->header.name_index != NONE;
}

static bool object_datum_has_persistent_state(long object_index)
{
	object_datum *object = object_get(object_index);
	bool persistent_object = object->object.name_index != NONE
		|| object_definition_has_persistent_state(object->object.object_identifier.get_type(), object->definition_index);

	return persistent_object;
}

static bool object_definition_has_persistent_state(e_object_type object_type, long object_definition_index)
{
	match_assert(THIS_FILE, 1192, object_definition_index!=NONE);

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

static bool scenario_object_is_placed_globally(s_scenario_object const *scenario_object)
{
	bool object_is_placed_at_startup = !scenario_object->object.placement_flags.test(_scenario_object_placement_not_automatic_bit);
	bool object_is_persistent = scenario_object_has_persistent_state(scenario_object);
	bool global_placement = scenario_object_managed_by_script(scenario_object)
		|| get_runtime_object_placement_policy(scenario_object) != _object_bsp_placement_policy_only_on_origin_bsp;

	return object_is_placed_at_startup && (object_is_persistent || global_placement);
}

static bool scenario_object_has_persistent_state(s_scenario_object const *scenario_object)
{
	match_assert(THIS_FILE, 1227, scenario_object);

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

e_object_bsp_placement_policy get_runtime_object_placement_policy(s_scenario_object const *scenario_object)
{
	match_assert(THIS_FILE, 1279, scenario_object);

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
			match_vassert(THIS_FILE, 1302, false, "invalid scenario object source for runtime bsp policy");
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

bool simulation_scenario_object_is_placed_globally(s_scenario_object const *scenario_object)
{
	return scenario_object_is_placed_globally(scenario_object);
}

static bool valid_object_creation_position(long object_definition_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real scale)
{
	match_assert(THIS_FILE, 1332, object_definition_index!=NONE);
	match_assert(THIS_FILE, 1333, position);
	match_assert(THIS_FILE, 1334, forward);
	match_assert(THIS_FILE, 1335, up);

	bool inside_bsp = scenario_leaf_index_from_point(position) != NONE;

	if (!inside_bsp)
	{
		object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_definition_index);
		real_matrix4x3 root_node_matrix = *global_identity4x3;
		real_matrix4x3 matrix;
		real_point3d bounding_sphere_center;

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

real scenario_object_get_scale(s_scenario_object const *scenario_object)
{
	match_assert(THIS_FILE, 1381, scenario_object);

	return scenario_object->object.scale > 0.0f ? scenario_object->object.scale : 1.0f;
}

#ifdef TAG_BUILD

static void object_placement_set_in_limbo(long object_index, bool in_limbo)
{
	if (object_get(object_index)->object.parent_object_index == NONE)
	{
		object_set_in_limbo(object_index, in_limbo);
	}
}

static bool scenario_object_lookup_sort(s_scenario_object_lookup const *a, s_scenario_object_lookup const *b)
{
	return csmemcmp(&b->object_identifier, &a->object_identifier, sizeof(c_object_identifier)) < 0;
}

static bool scenario_object_lookup_compare(s_scenario_object_lookup const &lookup, c_object_identifier const &object_identifier)
{
	return csmemcmp(&lookup.object_identifier, &object_identifier, sizeof(c_object_identifier)) < 0;
}

void scenario_placement_postprocess_object_names(scenario *scenario, bool for_editing)
{
	if (!for_editing)
	{
		for (e_object_type object_type = _object_type_biped; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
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
					short name_index = scenario_object->header.name_index;

					if (name_index != NONE)
					{
						if (scenario_object->header.name_index >= 0 && scenario_object->header.name_index < scenario->object_names.count)
						{
							scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&scenario->object_names, name_index, scenario_object_name);

							object_name->runtime_object_type = object_type;
							object_name->runtime_scenario_datum_index = scenario_datum_index;
						}
						else
						{
							error(_error_silent, "scenario_placement_postprocess_object_names: object type %d, datum #%d has invalid name index #%d not in [0, %d)",
								object_type, object_type, scenario_datum_index, name_index, scenario->object_names.count);
							scenario_object->header.name_index = NONE;
						}
					}
				}
			}
		}
	}
}

/* The editor has moved, added or deleted elements of the placements of a type of object. */
void object_placement_reindex_scenario_datums(e_object_type object_type, long *old_to_new_index_map, long index_count)
{
	c_object_iterator<object_datum> iterator;

	match_assert(THIS_FILE, 454, old_to_new_index_map);
	match_assert(THIS_FILE, 455, IN_RANGE(object_type, _object_type_first, k_object_types_count-1));

	c_wrapped_array<long> old_scenario_datum_index_map(old_to_new_index_map, index_count);

	iterator.begin(FLAG(object_type), 0);

	while (iterator.next())
	{
		object_datum *object = iterator.get_datum();
		if (object->object.object_identifier.is_scenario_object())
		{
			short *scenario_datum_index = &object->object.scenario_datum_index;

			match_assert(THIS_FILE, 466, object->object.scenario_datum_index!=NONE);

			object_type_unplace(iterator.get_index());
			*scenario_datum_index = (short)old_scenario_datum_index_map[*scenario_datum_index];

			if (*scenario_datum_index == NONE)
			{
				object_delete_immediately(iterator.get_index());
			}
			else
			{
				object_type_place(iterator.get_index(), find_scenario_object(object_type, *scenario_datum_index));
			}
		}
	}
}

/* The same for the names of the objects. */
void object_placement_reindex_object_names(long *old_to_new_index_map, long index_count)
{
	c_static_array<long, MAXIMUM_OBJECT_NAMES_PER_SCENARIO> named_object_indices;
	c_object_iterator<object_datum> iterator;
	long name_count;
	long name_index;

	match_assert(THIS_FILE, 489, old_to_new_index_map);

	c_wrapped_array<long> old_scenario_name_index_map(old_to_new_index_map, index_count);

	iterator.begin(0, 0);
	name_count = global_scenario_get()->object_names.count;
	named_object_indices.set_all(NONE);

	while (iterator.next())
	{
		object_datum *object = iterator.get_datum();
		if (object->object.name_index != NONE)
		{
			object->object.name_index = (short)old_scenario_name_index_map[object->object.name_index];
		}

		if (object->object.name_index != NONE && IN_RANGE(object->object.name_index, 0, name_count - 1))
		{
			named_object_indices[object->object.name_index] = iterator.get_index();
		}
	}

	for (name_index = 0; name_index < name_count; name_index++)
	{
		object_set_object_index_for_name_index((short)name_index, named_object_indices[name_index]);
	}
}

static void object_placement_reconnect_to_map_internal(void)
{
	scenario *scenario = global_scenario_get();
	long max_scenario_object_datum_count = 0;
	c_static_stack<s_scenario_object_lookup, k_maximum_scenario_object_datum_count> object_id_key_list;
	c_static_flags<k_maximum_scenario_object_datum_count> connected_object_id_keys;
	s_scenario_object_lookup *lookups_end;

	connected_object_id_keys.clear();

	for (e_object_type object_type = _object_type_biped; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
	{
		object_type_definition *definition = object_type_definition_get(object_type);

		if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
		{
			long scenario_datum_element_size;
			tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
			long scenario_datum_index;

			max_scenario_object_datum_count += scenario_datums->definition->maximum_element_count;

			for (scenario_datum_index = 0; scenario_datum_index < scenario_datums->count; scenario_datum_index++)
			{
				s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, scenario_datum_index, scenario_datum_element_size);
				s_scenario_object_lookup key;

				key.object_identifier = scenario_object->object.object_identifier;
				key.scenario_datum_index = scenario_datum_index;
				key.name_index = scenario_object->header.name_index;
				key.scenario_object = scenario_object;
				key.reconnected = false;
				object_id_key_list.push_back(key);
			}
		}
	}

	match_assert(THIS_FILE, 1454, max_scenario_object_datum_count==k_maximum_scenario_object_datum_count);

	qsort_elements(object_id_key_list.get_elements(), object_id_key_list.count(), sizeof(s_scenario_object_lookup), (sort_elements_compare_function)scenario_object_lookup_sort, NULL);
	lookups_end = object_id_key_list.get_elements() + object_id_key_list.count();

	{
		c_object_iterator<object_datum> iterator;

		iterator.begin(0, 0);

		while (iterator.next())
		{
			object_datum *object = iterator.get_datum();
			if (object->object.object_identifier.is_scenario_object())
			{
				s_scenario_object_lookup *key;
				bool reconnected = false;

				match_assert(THIS_FILE, 1472, object->object.scenario_datum_index!=NONE);

				key = std::lower_bound(object_id_key_list.get_elements(), lookups_end, object->object.object_identifier, scenario_object_lookup_compare);
				match_assert(THIS_FILE, 1474, key);

				if (key != lookups_end)
				{
					scenario_object_palette_entry *palette_entry = scenario_object_get_palette_entry(scenario, key->scenario_object);
					bool recreate = object_placement_recreate_locked_objects
						&& key->scenario_object->object.placement_flags.test(_scenario_object_placement_editor_lock_position_and_rotation_bit)
						&& object->object.object_identifier.get_source() == _object_source_structure_object;

					if (key->object_identifier.is_equal(&object->object.object_identifier)
						&& !recreate
						&& palette_entry
						&& palette_entry->reference.index == object->definition_index)
					{
						object->object.scenario_datum_index = (short)key->scenario_datum_index;
						object->object.name_index = (short)key->name_index;
						connected_object_id_keys.set(key - object_id_key_list.get_elements(), true);
						reconnected = true;
					}
				}

				if (!reconnected)
				{
					object->object.scenario_datum_index = NONE;
					object->object.object_identifier.clear_for_deletion();
					object_delete_immediately(iterator.get_index());
				}
			}
		}
	}

	if (game_in_editor())
	{
		long lookup_index;

		for (lookup_index = 0; lookup_index < object_id_key_list.count(); lookup_index++)
		{
			s_scenario_object_lookup *lookup = object_id_key_list.get(lookup_index);

			if (!connected_object_id_keys.test(lookup_index))
			{
				e_object_type object_type = lookup->object_identifier.get_type();
				object_type_definition *definition = object_type_definition_get(object_type);

				if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
				{
					long scenario_datum_element_size;
					tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
					tag_block *scenario_palette = scenario_get_object_type_scenario_palette(scenario, object_type);
					s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, lookup->scenario_datum_index, scenario_datum_element_size);
					bool automatic = !scenario_object->object.placement_flags.test(_scenario_object_placement_not_automatic_bit);
					bool persistent_state = scenario_object_has_persistent_state(scenario_object);
					bool always_placed = scenario_object->header.name_index != NONE || get_runtime_object_placement_policy(scenario_object) != _object_bsp_placement_policy_only_on_origin_bsp;

					bool place = automatic && (persistent_state || always_placed);

					if (place)
					{
						object_new_from_scenario(object_type, lookup->scenario_datum_index, scenario_object, scenario_palette, true);
						connected_object_id_keys.set(lookup_index, true);
					}
				}
			}
		}
	}
}

/* The scenario has been changed or loaded again. */
void object_placement_reconnect_to_map(void)
{
	random_seed_allow_use();
	object_placement_reconnect_to_map_internal();
	random_seed_disallow_use();
}

/* Makes the object like its placement in the scenario; creates or deletes it if it has to. */
long object_placement_synchronize_object(long object_index, e_object_type object_type, long scenario_datum_index, bool include_not_automatically_placed)
{
	if (global_structure_bsp_index_get() != NONE)
	{
		scenario *scenario = global_scenario_get();
		long scenario_datum_size;
		tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_size);
		tag_block *scenario_palette = scenario_get_object_type_scenario_palette(scenario, object_type);

		random_seed_allow_use();

		if (scenario_datum_index >= 0 && scenario_datum_index < scenario_datums->count)
		{
			s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, scenario_datum_index, scenario_datum_size);
			object_datum *object = object_try_and_get(object_index);
			long definition_index = NONE;
			bool placed_globally = scenario_object_is_placed_globally(scenario_object);
			bool can_be_placed = scenario_object_can_be_placed_in_active_bsp(object_type, scenario_object, include_not_automatically_placed ? FLAG(_scenario_object_placement_include_not_automatically_placed_bit) : 0);
			object_placement_data placement_data;
			bool place;

			if (scenario_object->header.palette_entry_index >= 0 && scenario_object->header.palette_entry_index < scenario_palette->count)
			{
				definition_index = TAG_BLOCK_GET_ELEMENT(scenario_palette, scenario_object->header.palette_entry_index, scenario_object_palette_entry)->reference.index;
			}

			place = can_be_placed
				&& object_placement_inside_structure_bsp(object_type, scenario_object)
				&& object_placement_data_new_from_scenario_object(object_type, scenario_datum_index, scenario_object, scenario_palette, false, &placement_data);

			if (object
				&& definition_index != NONE
				&& object->definition_index == definition_index
				&& (!place || object_get_variant_index(object_index) == object_lookup_variant_index_from_name(object_index, placement_data.variant_name))
				&& object->object.object_identifier.is_equal(&scenario_object->object.object_identifier))
			{
				if (place)
				{
					object_placement_set_in_limbo(object_index, false);
					object_type_adjust_placement(&placement_data);
					object_type_unplace(object_index);
					object_reinitialize_from_placement(object_index, &placement_data);
					object_type_place(object_index, scenario_object);
				}
				else if (!placed_globally && !can_be_placed)
				{
					object_delete(object_index);
					object_index = NONE;
				}
				else
				{
					object_placement_set_in_limbo(object_index, true);
				}
			}
			else
			{
				if (object)
				{
					object_delete(object_index);
				}

				object_index = NONE;

				if (place)
				{
					object_index = object_new(&placement_data);

					if (object_index != NONE)
					{
						object_type_place(object_index, scenario_object);
					}
				}
			}

			if (object_index != NONE)
			{
				object = object_get(object_index);

				if (place && object->object.parent_object_index == NONE)
				{
					object_set_position_in_editor(object_index, &placement_data.position, &placement_data.forward, &placement_data.up, NULL);
					object_set_velocities(object_index, global_zero_vector3d, global_zero_vector3d);
				}

				object->object.name_index = scenario_object->header.name_index;
				object->object.scenario_datum_index = (short)scenario_datum_index;

				if (!(fabs(object->object.scale - scenario_object->object.scale) < k_real_epsilon))
				{
					object_set_scale(object_index, scenario_object->object.scale, 0.0f);
				}

				if (!TEST_FLAG(object_header_get(object_index)->flags, _object_header_being_deleted_bit)
					&& !object_exists_in_new_structure_bsp(object_index, scenario_object, NONE, global_structure_bsp_index_get()))
				{
					object_placement_set_in_limbo(object_index, true);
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

		random_seed_disallow_use();
	}

	return object_index;
}

void object_placement_synchronize_in_game(e_object_type object_type, long scenario_datum_index)
{
	s_scenario_object *scenario_object = find_scenario_object(object_type, scenario_datum_index);

	if (scenario_object)
	{
		long object_index = scenario_object->object.object_identifier.find_object_index();

		object_placement_synchronize_object(object_index, object_type, scenario_datum_index, true);
	}
}

#endif // TAG_BUILD
