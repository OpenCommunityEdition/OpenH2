/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/object_scripting.h"
#include "items/items.h"
#include "objects/objects.h"
#include "physics/havok.h"
#include "saved_games/game_state.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\objects\\object_scripting.cpp"

enum
{
	k_maximum_object_function_variables = 32
};

/* ---------- types */

struct s_object_function_variable
{
	string_id function_variable_string;
	real old_value;
	real new_value;
	long new_value_set_time;
	long interpolation_time;
};

struct s_object_scripting_state
{
	s_object_function_variable variables[k_maximum_object_function_variables];
	long variable_owner_indexes[k_maximum_object_function_variables];
	bool map_initialized;
};

/* ---------- prototypes */

static bool object_scripting_get_function_variable(long object_index, string_id function_variable_string, real *value, long *result_variable_index);

/* ---------- globals */

s_object_scripting_state *g_object_scripting_state;

/* ---------- code */

void object_scripting_initialize(void)
{
	match_assert(THIS_FILE, 49, g_object_scripting_state==NULL);

	g_object_scripting_state = (s_object_scripting_state *)game_state_malloc("object scripting", NULL, sizeof(s_object_scripting_state));
	g_object_scripting_state->map_initialized = false;
}

void object_scripting_dispose(void)
{
	match_assert(THIS_FILE, 60, g_object_scripting_state!=NULL);

	g_object_scripting_state = NULL;
}

void object_scripting_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 70, g_object_scripting_state!=NULL);
	match_assert(THIS_FILE, 71, !g_object_scripting_state->map_initialized);

	for (long variable_index = 0; variable_index < NUMBEROF(g_object_scripting_state->variable_owner_indexes); variable_index++)
	{
		g_object_scripting_state->variable_owner_indexes[variable_index] = NONE;
	}

	g_object_scripting_state->map_initialized = true;
}

void object_scripting_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 86, g_object_scripting_state!=NULL);
	match_assert(THIS_FILE, 87, g_object_scripting_state->map_initialized);

	g_object_scripting_state->map_initialized = false;
}

bool object_scripting_get_function_variable(long object_index, string_id function_variable_string, real *value)
{
	object_datum const *object = object_get(object_index);

	bool found = false;
	if (object->object.physics_flags.test(_object_has_scripted_function_variables_bit))
	{
		long variable_index;
		found = object_scripting_get_function_variable(object_index, function_variable_string, value, &variable_index);
	}

	return found;
}

static bool object_scripting_get_function_variable(long object_index, string_id function_variable_string, real *value, long *result_variable_index)
{
	match_assert(THIS_FILE, 118, g_object_scripting_state!=NULL);
	match_assert(THIS_FILE, 119, g_object_scripting_state->map_initialized);
	match_assert(THIS_FILE, 120, value!=NULL);
	match_assert(THIS_FILE, 121, result_variable_index!=NULL);

	bool found = false;

	*result_variable_index = NONE;

	if (object_index != NONE)
	{
		for (long variable_index = 0; variable_index < NUMBEROF(g_object_scripting_state->variables); variable_index++)
		{
			if (g_object_scripting_state->variable_owner_indexes[variable_index] == object_index
				&& g_object_scripting_state->variables[variable_index].function_variable_string == function_variable_string)
			{
				real const old_value = g_object_scripting_state->variables[variable_index].old_value;
				real const new_value = g_object_scripting_state->variables[variable_index].new_value;
				long const new_value_set_time = g_object_scripting_state->variables[variable_index].new_value_set_time;
				long const interpolation_time = g_object_scripting_state->variables[variable_index].interpolation_time;
				long const difference = game_time_get() - new_value_set_time;

				if (difference >= interpolation_time || interpolation_time == 0)
				{
					*value = new_value;
				}
				else
				{
					real const fraction = (real)difference / (real)interpolation_time;

					*value = (new_value - old_value) * fraction + old_value;
				}

				*result_variable_index = variable_index;
				found = true;
				break;
			}
		}
	}

	return found;
}

void object_scripting_set_function_variable(long object_index, string_id function_variable_string, real value, real interpolation_time_in_ticks)
{
#ifdef OPENH2_NATIVE
	/* port: the script's object must still belong to this map. */
	if (!g_object_scripting_state || !g_object_scripting_state->map_initialized ||
		!object_try_and_get_unsafe_and_verify_type(object_index, _object_mask_all))
		return;
#endif
	match_assert(THIS_FILE, 169, g_object_scripting_state!=NULL);
	match_assert(THIS_FILE, 170, g_object_scripting_state->map_initialized);

	real const k_ticks_per_second_in_ntsc = 30.0f;
	real interpolation_time = interpolation_time_in_ticks / k_ticks_per_second_in_ntsc;

	if (object_index != NONE && function_variable_string != _string_id_empty_string && function_variable_string != _string_id_invalid)
	{
		real temp_old_value;
		long working_variable_index = NONE;
		real old_value = object_scripting_get_function_variable(object_index, function_variable_string, &temp_old_value, &working_variable_index) ? temp_old_value : value;

		if (working_variable_index == NONE)
		{
			long oldest_variable_set_time = LONG_MAX;
			long oldest_variable_index = NONE;

			for (long variable_index = 0; variable_index < NUMBEROF(g_object_scripting_state->variables); variable_index++)
			{
				if (g_object_scripting_state->variable_owner_indexes[variable_index] == NONE)
				{
					working_variable_index = variable_index;
					break;
				}

				if (g_object_scripting_state->variables[variable_index].new_value_set_time < oldest_variable_set_time)
				{
					oldest_variable_set_time = g_object_scripting_state->variables[variable_index].new_value_set_time;
					oldest_variable_index = variable_index;
				}
			}

			if (working_variable_index == NONE)
			{
#ifdef OPENH2_NATIVE
				/* port: keep the current owners if there is no replacement slot. */
				if (oldest_variable_index == NONE)
					return;
#endif
				working_variable_index = oldest_variable_index;
				error(_error_category_objects, _error_silent, "ran out of object scripting function variables.  Had to throw one out to make room for vairiable for object %s", object_describe(object_index));
			}
		}

		match_assert(THIS_FILE, 215, IN_RANGE(working_variable_index, 0, static_cast<long>(NUMBEROF(g_object_scripting_state->variables))-1));

		{
			object_datum *object = object_get(object_index);

			g_object_scripting_state->variable_owner_indexes[working_variable_index] = object_index;
			g_object_scripting_state->variables[working_variable_index].function_variable_string = function_variable_string;
			g_object_scripting_state->variables[working_variable_index].old_value = old_value;
			g_object_scripting_state->variables[working_variable_index].new_value = value;
			g_object_scripting_state->variables[working_variable_index].new_value_set_time = game_time_get();
			g_object_scripting_state->variables[working_variable_index].interpolation_time = game_seconds_to_ticks_round(MAX(0.0f, interpolation_time));

			object->object.physics_flags.set(_object_has_scripted_function_variables_bit, true);
		}
	}
}

void object_scripting_clear_function_variable(long object_index, string_id function_variable_string)
{
	match_assert(THIS_FILE, 239, g_object_scripting_state!=NULL);
	match_assert(THIS_FILE, 240, g_object_scripting_state->map_initialized);

	if (object_index != NONE && function_variable_string != _string_id_empty_string && function_variable_string != _string_id_invalid)
	{
		for (long variable_index = 0; variable_index < NUMBEROF(g_object_scripting_state->variables); variable_index++)
		{
			if (g_object_scripting_state->variable_owner_indexes[variable_index] == object_index
				&& g_object_scripting_state->variables[variable_index].function_variable_string == function_variable_string)
			{
				g_object_scripting_state->variable_owner_indexes[variable_index] = NONE;
			}
		}
	}
}

void object_scripting_clear_all_function_variables(long object_index)
{
	match_assert(THIS_FILE, 264, g_object_scripting_state!=NULL);
	match_assert(THIS_FILE, 265, g_object_scripting_state->map_initialized);

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		if (object->object.physics_flags.test(_object_has_scripted_function_variables_bit))
		{
			for (long variable_index = 0; variable_index < NUMBEROF(g_object_scripting_state->variables); variable_index++)
			{
				if (g_object_scripting_state->variable_owner_indexes[variable_index] == object_index)
				{
					g_object_scripting_state->variable_owner_indexes[variable_index] = NONE;
				}
			}

			object->object.physics_flags.set(_object_has_scripted_function_variables_bit, false);
		}
	}
}

void object_scripting_dynamic_simulation_disable(long object_index, bool dynamic_simulation_disabled)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		bool const old_dynamic_simualtion_disabled = object->object.physics_flags.test(_object_dynamic_simulation_disabled_bit);

		object->object.physics_flags.set(_object_dynamic_simulation_disabled_bit, dynamic_simulation_disabled);

		if (old_dynamic_simualtion_disabled != dynamic_simulation_disabled)
		{
			havok_object_rebuild(object_index);
		}
	}
}

void object_scripting_set_phantom_power(long object_index, bool phantom_power_on)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		object->object.physics_flags.set(_object_physics_phantom_power_on_bit, phantom_power_on);
	}
}

void object_scripting_wake_physics(long object_index)
{
	if (object_index != NONE)
	{
		object_set_at_rest(object_index, false);
	}
}

real object_scripting_get_health(long object_index)
{
	object_datum const *object = (object_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_all);

	real health = -1.0f;
	if (object != NULL)
	{
		health = object->object.damage_flags.test(_object_dead_bit) ? 0.0f : object->object.body_vitality;
	}

	return health;
}

real object_scripting_get_shield(long object_index)
{
	object_datum const *object = (object_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_all);

	real shield = -1.0f;
	if (object != NULL)
	{
		shield = object->object.damage_flags.test(_object_dead_bit) ? 0.0f : object->object.shield_vitality;
	}

	return shield;
}

void object_scripting_set_shield_effect(long object_index, real shield_value, real shield_time)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		if (shield_value == 0.0f && shield_time == 0.0f)
		{
			object->object.damage_flags.set(_object_shield_damage_scripted_bit, false);
			object->object.current_shield_damage = 0.0f;
			object->object.recent_shield_damage = 0.0f;
			object->object.shield_damage_decay_timer = NONE;
		}
		else
		{
			long decay_timer = game_seconds_to_ticks_round(shield_time);

			object->object.shield_damage_decay_timer = (char)MIN(decay_timer, CHAR_MAX);

			if (object->object.shield_damage_decay_timer == 0)
			{
				object->object.current_shield_damage = shield_value;
				object->object.recent_shield_damage = 0.0f;
			}
			else
			{
				object->object.recent_shield_damage = (shield_value - object->object.current_shield_damage) / (real)object->object.shield_damage_decay_timer;
			}

			object->object.damage_flags.set(_object_shield_damage_scripted_bit, true);
		}
	}
}

void object_scripting_set_physics(long object_index, bool physics_enabled)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		object->object.physics_flags.set(_object_disable_physics_bit, !physics_enabled);
	}
}

long object_scripting_get_parent(long object_index)
{
	long parent_object_index = NONE;
	if (object_index != NONE)
	{
		object_datum const *object = object_get(object_index);

		parent_object_index = object->object.parent_object_index;
	}

	return parent_object_index;
}

long object_at_marker(long parent_object_index, string_id parent_marker_name_id)
{
	if (parent_object_index != NONE)
	{
		object_datum const *parent_object = object_get(parent_object_index);
		object_marker parent_marker;
		long child_object_index = parent_object->object.first_child_object_index;

		object_get_markers_by_string_id(parent_object_index, parent_marker_name_id, &parent_marker, 1);

		while (child_object_index != NONE)
		{
			object_datum const *child_object = object_get(child_object_index);

			if (child_object->object.parent_node_index == parent_marker.node_index
				&& distance3d(&parent_marker.node_matrix.position, &child_object->object.relative_position) < 1.0f)
			{
				return child_object_index;
			}

			child_object_index = child_object->object.next_object_index;
		}
	}

	return NONE;
}

void objects_scripting_attach(long parent_object_index, string_id parent_marker_name_id, long child_object_index, string_id child_marker_name_id)
{
	if (parent_object_index != NONE && child_object_index != NONE)
	{
		object_datum const *child_object = object_get(child_object_index);

		if (child_object->object.parent_object_index == NONE
			&& !(TEST_BIT(_object_mask_item, child_object->object.object_identifier.get_type())
				&& ((item_datum const *)child_object)->item.flags.test(_item_in_unit_inventory_bit)))
		{
			object_attach_to_marker(parent_object_index, parent_marker_name_id, child_object_index, child_marker_name_id);
		}
	}
}

void objects_scripting_detach(long parent_object_index, long child_object_index)
{
	if (parent_object_index != NONE && child_object_index != NONE)
	{
		object_datum const *child_object = object_get(child_object_index);

		if (child_object->object.parent_object_index == parent_object_index)
		{
			object_detach(child_object_index);
		}
	}
}

void objects_scripting_set_scale(long object_index, real scale, short interpolation_hs_tick_count)
{
	if (object_index != NONE)
	{
		object_datum const *object = object_get(object_index);
		long child_object_index = object->object.first_child_object_index;
		real interpolation_time = hs_ticks_to_seconds(interpolation_hs_tick_count);

		object_set_scale(object_index, scale, interpolation_time);

		while (child_object_index != NONE)
		{
			object_datum const *child_object = object_get(child_object_index);

			objects_scripting_set_scale(child_object_index, scale, interpolation_hs_tick_count);

			child_object_index = child_object->object.next_object_index;
		}
	}
}

void object_scripting_set_velocity(long object_index, real i)
{
	object_scripting_set_velocity2(object_index, i, 0.0f, 0.0f);
}

void object_scripting_set_velocity2(long object_index, real i, real j, real k)
{
	if (object_index != NONE)
	{
		object_datum const *object = object_get(object_index);
		real_vector3d translational_velocity;
		real_vector3d forward;
		real_vector3d left;
		real_vector3d up;

		cross_product3d(&object->object.up, &object->object.forward, &left);
		scale_vector3d(&object->object.forward, i, &forward);
		scale_vector3d(&left, j, &left);
		scale_vector3d(&object->object.up, k, &up);
		add_vectors3d(&forward, &left, &translational_velocity);
		add_vectors3d(&translational_velocity, &up, &translational_velocity);

		object_set_velocities(object_index, &translational_velocity, NULL);
	}
}

void object_scripting_set_deleted_when_deactivated(long object_index)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		object->object.flags.set(_object_deleted_when_deactivated_bit, true);
	}
}

void object_scripting_copy_player_appearance(long object_index, long player_num)
{
	/* switched off in this build */
	if (object_index != NONE && false)
	{
		long player_index = NONE;
		long player_count = 0;
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			if (player_count == player_num)
			{
				player_index = player_iterator.get_index();
			}

			player_count++;
		}

		if (player_index != NONE)
		{
			player_copy_object_appearance(player_index, object_index);
		}
		else
		{
			error(_error_silent, "couldn't copy appearance for player #%d (only found %d players)", player_num, player_count);
		}
	}
}
