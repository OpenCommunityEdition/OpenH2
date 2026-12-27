#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/behavior.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/players.h"
#include "items/item_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/collisions.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_damage.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_projectiles.h"
#include "simulation/game_interface/simulation_game_units.h"
#include "simulation/game_interface/simulation_game_weapons.h"
#include "simulation/simulation.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_world.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "units/unit_internal.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_action.cpp"

static bool const k_simulation_object_interpolation_enabled = true;

/* ---------- prototypes */

long simulation_gamestate_entity_get_simulation_entity_index(long gamestate_index);

bool simulation_query_predictive_control(long object_index, long query_type, long *out_player_index);
void simulation_action_object_create_build_entity_types(long object_index, bool top_level, long maximum_entity_count, long *out_entity_count, long *out_entity_types, long *out_entity_object_indices);

bool simulation_object_get_interpolation_data(long object_index, s_simulation_object_interploation_data *interpolation_data_out);
void simulation_object_set_interpolation_data(long object_index, s_simulation_object_interploation_data const *interpolation_data);
void simulation_update_object_interpolated_position(long object_index, s_simulation_object_interploation_data *interpolation_data);
void simulation_update_object_interpolated_orientation(long object_index, s_simulation_object_interploation_data *interpolation_data);

/* ---------- globals */

static real const k_orientation_interpolation_threshold = 0.0001f;
static real const k_position_delta_scale = 0.45f;
static real const k_orientation_interpolation_scale = 0.35f;
static real const k_position_delta_snap = 0.05f;

/* ---------- code */

bool simulation_query_object_placement(object_placement_data const *placement_data)
{
	bool place_object;

	if (placement_data->definition_index == NONE)
	{
		place_object = false;
	}
	else if (game_is_predicted())
	{
		long entity_type = simulation_entity_type_from_object_creation(placement_data->definition_index, true);
		place_object = entity_type == NONE;
	}
	else
	{
		place_object = true;
	}

	return place_object;
}

bool simulation_query_object_is_predicted(long object_index)
{
	bool predicted = false;

	if (game_is_predicted())
	{
		object_datum *object = object_get(object_index);
		predicted = object->object.simulation_entity_index != NONE;
	}

	return predicted;
}

bool simulation_query_local_predictive_control(long object_index, long query_type)
{
	bool local_control = false;

	if (game_is_predicted())
	{
		long player_index;

		if (simulation_query_predictive_control(object_index, query_type, &player_index))
		{
			player_datum *player = player_get(player_index);
			local_control = player->user_index != NONE;
		}
	}

	return local_control;
}

bool simulation_query_predictive_control(long object_index, long query_type, long *out_player_index)
{
	long player_index = NONE;

	if (game_is_distributed())
	{
		object_datum *object = object_get(object_index);

		if (FLAG(object->object.object_identifier.get_type()) & _object_mask_unit)
		{
			unit_datum *unit = (unit_datum *)object;
			player_index = unit->unit.player_index;

			switch (query_type)
			{
			case _simulation_query_control_motion:
				if (player_index == NONE && unit->unit.motion_control_unit_index != NONE)
				{
					unit_datum *motion_control_unit = unit_get(unit->unit.motion_control_unit_index);
					player_index = motion_control_unit->unit.player_index;
				}
				break;

			case _simulation_query_control_weapon:
				if (player_index == NONE && unit->unit.weapon_control_unit_index != NONE)
				{
					unit_datum *weapon_control_unit = unit_get(unit->unit.weapon_control_unit_index);
					player_index = weapon_control_unit->unit.player_index;
				}
				break;
			}
		}
	}

	if (out_player_index)
	{
		*out_player_index = player_index;
	}

	return player_index != NONE;
}

bool simulation_query_predictive_event(long object_index, long query_type, long *out_exclude_player_index)
{
	bool generate_event;

	match_assert(THIS_FILE, 201, out_exclude_player_index);

	if (game_is_authoritative())
	{
		generate_event = true;
		simulation_query_predictive_control(object_index, query_type, out_exclude_player_index);
	}
	else
	{
		generate_event = simulation_query_local_predictive_control(object_index, query_type);
		*out_exclude_player_index = NONE;
	}

	return generate_event;
}

void simulation_action_object_create_build_entity_types(long object_index, bool top_level, long maximum_entity_count, long *out_entity_count, long *out_entity_types, long *out_entity_object_indices)
{
	object_datum *object = object_get(object_index);
	object_header_datum *object_header = DATUM_GET(object_header_data, object_index, object_header_datum);

	if (!TEST_BIT(object_header->flags, _object_header_being_deleted_bit) && object->object.simulation_entity_index == NONE)
	{
		long entity_type = simulation_entity_type_from_object_creation(object->definition_index, top_level);
		if (entity_type != NONE && VALID_INDEX(*out_entity_count, maximum_entity_count))
		{
			out_entity_types[*out_entity_count] = entity_type;
			out_entity_object_indices[*out_entity_count] = object_index;
			(*out_entity_count)++;

			long child_object_index = object->object.first_child_object_index;
			while (child_object_index != NONE)
			{
				object_datum *child_object = object_get(child_object_index);
				if (child_object->object.flags.test(_object_created_with_parent_bit))
				{
					simulation_action_object_create_build_entity_types(child_object_index, false, maximum_entity_count, out_entity_count, out_entity_types, out_entity_object_indices);
				}
				child_object_index = child_object->object.next_object_index;
			}
		}
	}
}

void simulation_action_object_update(long object_index, unsigned long flags);

/* The name is a guess: only the callee differs from simulation_action_object_update. */

void simulation_action_weapon_state_update(long weapon_index)
{
	if (game_is_distributed() && game_is_server())
	{
		long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
		long owner_unit_inventory_index = weapon_get_owner_unit_inventory_index(weapon_index);

		if (owner_unit_index != NONE && owner_unit_inventory_index >= 0 && owner_unit_inventory_index < k_maximum_weapons_per_unit)
		{
			simulation_action_object_update(owner_unit_index, FLAG(_simulation_unit_update_first_weapon_state_bit + owner_unit_inventory_index));
		}
	}
}

void simulation_action_pickup_ammo(long unit_index, long item_definition_index, long weapon_definition_index, long ammo_count)
{
	if (unit_index != NONE && item_definition_index != NONE && weapon_definition_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		if (unit->unit.player_index != NONE)
		{
			struct item_definition *item_definition = item_definition_get(item_definition_index);

			match_assert(THIS_FILE, 1555, item_definition);

			long reference_object_index = unit_index;
			s_simulation_unit_pickup_event_data event_data = { 0 };

			if (FLAG(item_definition->object.type) & _object_mask_weapon)
			{
				event_data.definition_index = item_definition_index;
			}
			else
			{
				event_data.definition_index = weapon_definition_index;
			}
			event_data.pickup_type = _simulation_unit_pickup_type_ammo;
			event_data.count = (short)ammo_count;

			simulation_event_generate_exclusive(_simulation_event_type_unit_pickup, 1, &reference_object_index, unit->unit.player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_pickup].cancel_timer_milliseconds);
		}
	}
}

void simulation_action_pickup_equipment(long unit_index, long equipment_index)
{
	if (unit_index != NONE && equipment_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		if (unit->unit.player_index != NONE)
		{
			long reference_object_index = unit_index;
			s_simulation_unit_pickup_event_data event_data = { 0 };

			event_data.definition_index = equipment_index;
			event_data.pickup_type = _simulation_unit_pickup_type_grenade;

			simulation_event_generate_exclusive(_simulation_event_type_unit_pickup, 1, &reference_object_index, unit->unit.player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_pickup].cancel_timer_milliseconds);
		}
	}
}

void simulation_action_pickup_powerup(long unit_index, long equipment_index)
{
	if (unit_index != NONE && equipment_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		if (unit->unit.player_index != NONE)
		{
			long reference_object_index = unit_index;
			s_simulation_unit_pickup_event_data event_data = { 0 };

			event_data.definition_index = equipment_index;
			event_data.pickup_type = _simulation_unit_pickup_type_powerup;

			simulation_event_generate_exclusive(_simulation_event_type_unit_pickup, 1, &reference_object_index, unit->unit.player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_pickup].cancel_timer_milliseconds);
		}
	}
}

void simulation_action_pickup_weapon(long unit_index, long weapon_definition_index)
{
	if (unit_index != NONE && weapon_definition_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		if (unit->unit.player_index != NONE)
		{
			long reference_object_index = unit_index;
			s_simulation_unit_pickup_event_data event_data = { 0 };

			event_data.definition_index = weapon_definition_index;
			event_data.pickup_type = _simulation_unit_pickup_type_weapon;

			simulation_event_generate_exclusive(_simulation_event_type_unit_pickup, 1, &reference_object_index, unit->unit.player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_pickup].cancel_timer_milliseconds);
		}
	}
}

void simulation_action_teleporter_blocked(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		if (unit->unit.player_index != NONE)
		{
			long reference_object_index = unit_index;
			s_simulation_unit_pickup_event_data event_data = { 0 };

			event_data.definition_index = NONE;
			event_data.pickup_type = _simulation_unit_pickup_type_teleporter_blocked;

			simulation_event_generate_exclusive(_simulation_event_type_unit_pickup, 1, &reference_object_index, unit->unit.player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_pickup].cancel_timer_milliseconds);
		}
	}
}

void simulation_action_apply_predicted_object(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity)
{
	long update_result = simulation_evaluate_position_update(object_index, _position_update_context_predicted, position, forward, up, translational_velocity, angular_velocity);
	simulation_apply_position_update(object_index, _position_update_context_predicted, update_result, position, forward, up, translational_velocity, angular_velocity);
}

void simulation_update_object_interpolation(long object_index)
{
	object_datum *object = NULL;

	match_assert(THIS_FILE, 2361, object_index != NONE);

	object = object_get(object_index);
	if (object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit))
	{
		if (object->object.parent_object_index != NONE)
		{
			simulation_disable_object_interpolation(object_index);
		}
		else
		{
			bool update_interpolation_data = false;
			bool interpolation_data_exists = false;
			s_simulation_object_interploation_data interpolation_data = {0};

			interpolation_data_exists = simulation_object_get_interpolation_data(object_index, &interpolation_data);
			match_assert(THIS_FILE, 2380, interpolation_data_exists);

			if (TEST_BIT(interpolation_data.flags, _simulation_object_interpolation_relative_position_valid_bit))
			{
				simulation_update_object_interpolated_position(object_index, &interpolation_data);
				update_interpolation_data = true;
			}
			if (TEST_BIT(interpolation_data.flags, _simulation_object_interpolation_orientation_valid_bit))
			{
				simulation_update_object_interpolated_orientation(object_index, &interpolation_data);
				update_interpolation_data = true;
			}
			if (update_interpolation_data)
			{
				simulation_object_set_interpolation_data(object_index, &interpolation_data);
			}
			if (!update_interpolation_data || interpolation_data.flags == 0)
			{
				object->object.simulation_flags.set(_object_simulation_requires_interpolation_bit, false);
			}
		}
	}
}

void simulation_disable_object_interpolation(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 2416, object_index != NONE);

	if (object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit))
	{
		s_simulation_object_interploation_data interpolation_data = {0};
		bool interpolation_data_exists = simulation_object_get_interpolation_data(object_index, &interpolation_data);

		match_assert(THIS_FILE, 2425, interpolation_data_exists);

		object->object.simulation_flags.set(_object_simulation_requires_interpolation_bit, false);
		interpolation_data.flags = 0;
		simulation_object_set_interpolation_data(object_index, &interpolation_data);
	}
}

void simulation_set_object_position_for_interpolation(long object_index, real_point3d const *position)
{
	s_simulation_object_interploation_data interpolation_data = {0};

	match_assert(THIS_FILE, 2441, object_index != NONE);
	match_assert(THIS_FILE, 2442, position);

	if (k_simulation_object_interpolation_enabled && simulation_object_get_interpolation_data(object_index, &interpolation_data))
	{
		object_datum *object = object_get(object_index);

		match_assert(THIS_FILE, 2449, object->object.parent_object_index == NONE);

		object->object.simulation_flags.set(_object_simulation_requires_interpolation_bit, true);
		SET_BIT(interpolation_data.flags, _simulation_object_interpolation_relative_position_valid_bit, true);
		interpolation_data.relative_position = *position;
		simulation_object_set_interpolation_data(object_index, &interpolation_data);
	}
}

void simulation_set_object_orientation_for_interpolation(long object_index, real_vector3d const *forward, real_vector3d const *up)
{
	s_simulation_object_interploation_data interpolation_data = {0};

	match_assert(THIS_FILE, 2467, object_index != NONE);
	match_assert(THIS_FILE, 2468, forward);
	match_assert(THIS_FILE, 2469, up);

	if (k_simulation_object_interpolation_enabled && simulation_object_get_interpolation_data(object_index, &interpolation_data))
	{
		object_datum *object = object_get(object_index);

		match_assert(THIS_FILE, 2476, object->object.parent_object_index == NONE);

		object->object.simulation_flags.set(_object_simulation_requires_interpolation_bit, true);
		SET_BIT(interpolation_data.flags, _simulation_object_interpolation_orientation_valid_bit, true);
		interpolation_data.forward = *forward;
		interpolation_data.up = *up;
		simulation_object_set_interpolation_data(object_index, &interpolation_data);
	}
}

bool simulation_get_object_interpolated_position(long object_index, real_point3d *position_out)
{
	bool success = false;
	object_datum *object = NULL;

	match_assert(THIS_FILE, 2571, object_index != NONE);
	match_assert(THIS_FILE, 2572, position_out);

	object = object_get(object_index);
	if (k_simulation_object_interpolation_enabled && object->object.parent_object_index == NONE && object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit))
	{
		s_simulation_object_interploation_data interpolation_data = {0};

		if (simulation_object_get_interpolation_data(object_index, &interpolation_data) && TEST_BIT(interpolation_data.flags, _simulation_object_interpolation_relative_position_valid_bit))
		{
			*position_out = interpolation_data.relative_position;
			success = true;
		}
	}

	return success;
}

bool simulation_get_object_interpolated_orientation(long object_index, real_vector3d *forward_out, real_vector3d *up_out)
{
	bool success = false;
	object_datum *object = NULL;

	match_assert(THIS_FILE, 2601, object_index != NONE);
	match_assert(THIS_FILE, 2602, forward_out);
	match_assert(THIS_FILE, 2603, up_out);

	object = object_get(object_index);
	if (k_simulation_object_interpolation_enabled && object->object.parent_object_index == NONE && object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit))
	{
		s_simulation_object_interploation_data interpolation_data = {0};

		if (simulation_object_get_interpolation_data(object_index, &interpolation_data) && TEST_BIT(interpolation_data.flags, _simulation_object_interpolation_orientation_valid_bit))
		{
			match_assert_valid_real_vector3d_axes2(THIS_FILE, 2616, &interpolation_data.forward, &interpolation_data.up);

			*forward_out = interpolation_data.forward;
			*up_out = interpolation_data.up;
			success = true;
		}
	}

	return success;
}

void simulation_update_object_interpolated_position(long object_index, s_simulation_object_interploation_data *interpolation_data)
{
	match_assert(THIS_FILE, 2671, object_index != NONE);
	match_assert(THIS_FILE, 2672, interpolation_data);
	match_assert(THIS_FILE, 2673, TEST_BIT(interpolation_data->flags, _simulation_object_interpolation_relative_position_valid_bit));

	if (k_simulation_object_interpolation_enabled)
	{
		object_datum *object = object_get(object_index);
		real delta_magnitude = 0.0f;

		match_assert(THIS_FILE, 2681, object->object.parent_object_index == NONE);
		match_assert(THIS_FILE, 2682, object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit));

		real_vector3d position_delta;
		vector_from_points3d(&interpolation_data->relative_position, &object->object.relative_position, &position_delta);
		delta_magnitude = magnitude3d(&position_delta);

		if (delta_magnitude > k_position_delta_snap)
		{
			points_interpolate(&interpolation_data->relative_position, &object->object.relative_position, k_position_delta_scale, &interpolation_data->relative_position);
		}
		else
		{
			interpolation_data->relative_position = object->object.relative_position;
			SET_BIT(interpolation_data->flags, _simulation_object_interpolation_relative_position_valid_bit, false);
		}
	}
}

void simulation_update_object_interpolated_orientation(long object_index, s_simulation_object_interploation_data *interpolation_data)
{
	match_assert(THIS_FILE, 2706, object_index != NONE);
	match_assert(THIS_FILE, 2707, interpolation_data);
	match_assert(THIS_FILE, 2708, TEST_BIT(interpolation_data->flags, _simulation_object_interpolation_orientation_valid_bit));

	if (k_simulation_object_interpolation_enabled)
	{
		object_datum *object = object_get(object_index);
		real last_orientation_angle = 0.0f;
		real current_orientation_angle = 0.0f;
		real angle_delta = 0.0f;

		match_assert(THIS_FILE, 2723, object->object.parent_object_index == NONE);
		match_assert(THIS_FILE, 2724, object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit));

		real_matrix3x3 last_orientation_matrix;
		real_matrix3x3 current_orientation_matrix;
		real_quaternion last_quat;
		real_quaternion current_quat;
		real_vector3d last_orientation_vector;
		real_vector3d current_orientation_vector;

		matrix3x3_from_forward_and_up(&last_orientation_matrix, &interpolation_data->forward, &interpolation_data->up);
		matrix3x3_from_forward_and_up(&current_orientation_matrix, &object->object.forward, &object->object.up);
		matrix3x3_rotation_to_quaternion(&last_orientation_matrix, &last_quat);
		matrix3x3_rotation_to_quaternion(&current_orientation_matrix, &current_quat);
		quaternion_to_angle_and_vector(&last_quat, &last_orientation_angle, &last_orientation_vector);
		quaternion_to_angle_and_vector(&current_quat, &current_orientation_angle, &current_orientation_vector);

		angle_delta = current_orientation_angle - last_orientation_angle;
		if (angle_delta > k_orientation_interpolation_threshold)
		{
			real_quaternion result;
			real_matrix3x3 rotation_matrix;

			quaternions_interpolate_and_normalize(&last_quat, &current_quat, k_orientation_interpolation_scale, &result);
			matrix3x3_rotation_from_quaternion(&rotation_matrix, &result);
			interpolation_data->forward = rotation_matrix.forward;
			interpolation_data->up = rotation_matrix.up;
		}
		else
		{
			interpolation_data->forward = object->object.forward;
			interpolation_data->up = object->object.up;
			SET_BIT(interpolation_data->flags, _simulation_object_interpolation_orientation_valid_bit, false);
		}
	}
}

bool simulation_request_player_attach(long unit_index, long player_index)
{
	unit_datum *unit = unit_get(unit_index);
	player_datum *player = player_get(player_index);
	bool success = false;

	match_assert(THIS_FILE, 2226, game_is_predicted());
	match_assert(THIS_FILE, 2227, unit->unit.player_index==NONE);

	if (TEST_BIT(player->flags, _player_left_game_bit))
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:control: unit 0x%08x unable to attach to player 0x%08x (left game)", unit_index, player_index));
	}
	else if (player->unit_index != NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:control: unit 0x%08x unable to attach to player 0x%08x (already controlling unit 0x%08x)", unit_index, player_index, player->unit_index));
	}
	else
	{
		if (unit->unit.simulation_actor_index != NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:control: unit 0x%08x must delete actor %d in order to attach to player 0x%08x", unit_index, unit->unit.simulation_actor_index, player_index));

			simulation_request_actor_delete(unit_index);
		}

		player_set_unit_index(player_index, unit_index);
		player_spawn(player_index);

		NETWORK_EVENT(_network_event_level_status, ("simulation:control: unit 0x%08x attached to player 0x%08x and marked as spawned", unit_index, player_index));

		success = true;
	}

	return success;
}

void simulation_request_player_detach(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	{
		player_datum *player = player_get(unit->unit.player_index);

		match_assert(THIS_FILE, 2275, game_is_predicted());
		match_assert(THIS_FILE, 2276, player->unit_index==unit_index);
		match_assert(THIS_FILE, 2277, !TEST_BIT(player->flags, _player_left_game_bit));
	}

	NETWORK_EVENT(_network_event_level_status, ("simulation:control: unit 0x%08x detaching player 0x%08x", unit_index, unit->unit.player_index));

	player_died(unit->unit.player_index);
}

bool simulation_request_actor_create(long unit_index, long simulation_actor_index)
{
	c_simulation_world *world = simulation_get_world();
	unit_datum *unit = unit_get(unit_index);
	bool success = false;

	match_assert(THIS_FILE, 2301, game_is_predicted());
	match_assert(THIS_FILE, 2302, unit->unit.simulation_actor_index==NONE);
	match_assert(THIS_FILE, 2303, simulation_actor_index>=0 && simulation_actor_index<k_network_maximum_actors_per_simulation);

	if (unit->unit.player_index != NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:control: unit 0x%08X unable to create actor %d because it has a player 0x%08x", unit_index, simulation_actor_index, unit->unit.player_index));
	}
	else if (world->actor_exists(simulation_actor_index))
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:control: unit 0x%08X unable to create actor %d that already exists", unit_index, simulation_actor_index));
	}
	else
	{
		long new_actor_index = world->create_actor(simulation_actor_index, unit_index);
		unit_datum *unit = unit_get(unit_index);

		match_assert(THIS_FILE, 2323, new_actor_index==simulation_actor_index);

		unit->unit.simulation_actor_index = new_actor_index;
		unit_set_actively_controlled(unit_index, true);

		NETWORK_EVENT(_network_event_level_status, ("simulation:control: unit 0x%08x created new actor %d", unit_index, new_actor_index));

		success = true;
	}

	return success;
}

void simulation_action_damage_section_response(long object_index, long damage_section_index, long response_index, e_damage_section_response_type response_type)
{
	if (game_is_distributed() && game_is_server() && !game_is_playback())
	{
		long entity_index = simulation_object_get_authoritative_entity(object_index);
		if (entity_index != NONE)
		{
			s_simulation_damage_section_response_data event_data = { 0 };
			long reference_object_index = object_index;

			event_data.damage_section_index = damage_section_index;
			event_data.response_index = response_index;
			event_data.response_type = response_type;

			simulation_event_generate(_simulation_event_type_damage_section_response, 1, &reference_object_index, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_damage_section_response].cancel_timer_milliseconds, NONE);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: damage section on [%s] fired without an entity index", object_index == NONE ? "NONE" : object_describe(object_index)));
		}
	}
}

void simulation_action_projectile_attached(long projectile_index, long parent_object_index, short parent_node_index, real_point3d const *position, location const *location)
{
	if (game_is_distributed() && game_is_server() && !game_is_playback())
	{
		projectile_datum *projectile = projectile_get(projectile_index);
		if (projectile->object.simulation_entity_index != NONE)
		{
			s_simulation_projectile_attached_event_data event_data = { 0 };
			long reference_object_indices[2];

			match_assert(THIS_FILE, 1347, position);

			reference_object_indices[0] = projectile_index;
			reference_object_indices[1] = parent_object_index;
			event_data.parent_node_index = parent_node_index;
			event_data.position = *position;
			event_data.attached_to_object = parent_object_index != NONE;
			if (location)
			{
				event_data.location = *location;
			}
			else
			{
				scenario_location_clear(&event_data.location);
			}

			simulation_event_generate(_simulation_event_type_projectile_attached, NUMBEROF(reference_object_indices), reference_object_indices, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_projectile_attached].cancel_timer_milliseconds, NONE);
		}
	}
}

void simulation_action_projectile_impact(bool detonation_timer_started, long projectile_index, real material_effect_scale, real material_effect_error, real_vector3d const *impact_direction_normal, collision_result const *collision)
{
	if (game_is_distributed() && game_is_server() && !game_is_playback())
	{
		projectile_datum *projectile = NULL;

		match_assert(THIS_FILE, 1437, projectile_index != NONE);
		match_assert(THIS_FILE, 1438, impact_direction_normal);
		match_assert(THIS_FILE, 1439, collision);

		projectile = projectile_get(projectile_index);
		if (projectile->object.simulation_entity_index != NONE)
		{
			bool collision_result_object = false;

			if (collision->type == _collision_result_object && collision->object_index != NONE)
			{
				object_datum *collision_object = object_get(collision->object_index);
				if (collision_object->object.simulation_entity_index != NONE)
				{
					collision_result_object = true;
				}
			}

			if (collision_result_object)
			{
				s_simulation_projectile_object_impact_effect_event_data event_data = { 0 };
				long reference_object_index = collision->object_index;

				event_data.impact_effect_event_data.projectile_definition_index = projectile->definition_index;
				event_data.impact_effect_event_data.material_effect_scale = material_effect_scale;
				event_data.impact_effect_event_data.material_effect_error = material_effect_error;
				event_data.impact_effect_event_data.impact_direction_normal = *impact_direction_normal;
				event_data.impact_effect_event_data.collision_plane_normal = collision->plane.n;
				event_data.impact_effect_event_data.collision_point = collision->point;
				event_data.impact_effect_event_data.material_type = collision->global_material_type;
				event_data.collision_node_index = collision->node_index;
				event_data.detonation_timer_started = detonation_timer_started;

				simulation_event_generate(_simulation_event_type_projectile_object_impact_effect, 1, &reference_object_index, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_projectile_object_impact_effect].cancel_timer_milliseconds, NONE);
			}
			else
			{
				s_simulation_projectile_impact_effect_event_data event_data = { 0 };

				event_data.projectile_definition_index = projectile->definition_index;
				event_data.material_effect_scale = material_effect_scale;
				event_data.material_effect_error = material_effect_error;
				event_data.impact_direction_normal = *impact_direction_normal;
				event_data.collision_plane_normal = collision->plane.n;
				event_data.collision_point = collision->point;
				event_data.material_type = collision->global_material_type;

				simulation_event_generate(_simulation_event_type_projectile_impact_effect, 0, NULL, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_projectile_impact_effect].cancel_timer_milliseconds, NONE);
			}
		}
	}
}

void simulation_action_unit_exit_vehicle(long unit_index)
{
	if (game_is_distributed() && game_is_server() && !game_is_playback())
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			long reference_object_index[2];
			s_simulation_unit_exit_vehicle_event_data event_data;

			reference_object_index[0] = unit_index;
			reference_object_index[1] = unit->object.parent_object_index;
			event_data.parent_seat_index = unit->unit.parent_seat_index;

			simulation_event_generate(_simulation_event_type_unit_exit_vehicle, 2, reference_object_index, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_exit_vehicle].cancel_timer_milliseconds, NONE);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: attempting to generate an exit-vehicle event for unit not in a vehicle or bad seat index"));
		}
	}
}

void simulation_action_unit_board_vehicle(long unit_index)
{
	if (game_is_distributed() && game_is_server() && !game_is_playback())
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			long reference_object_index[2];
			s_simulation_unit_board_vehicle_event_data event_data;

			reference_object_index[0] = unit_index;
			reference_object_index[1] = unit->object.parent_object_index;
			event_data.boarding_seat_index = unit->unit.parent_seat_index;

			simulation_event_generate(_simulation_event_type_unit_board_vehicle, 2, reference_object_index, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_board_vehicle].cancel_timer_milliseconds, NONE);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: attempting to generate a board-vehicle event for unit not in a vehicle or bad seat index"));
		}
	}
}

void simulation_action_unit_grenade_initiate(long unit_index)
{
	if (game_is_distributed() && !game_is_playback())
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->unit.current_grenade_index >= 0 && unit->unit.current_grenade_index < k_unit_grenade_types_count)
		{
			long exclude_player_index;

			if (simulation_query_predictive_event(unit_index, _simulation_query_control_weapon, &exclude_player_index))
			{
				s_simulation_unit_grenade_initiate_event_data event_data;

				event_data.grenade_type = unit->unit.current_grenade_index;

				simulation_event_generate(_simulation_event_type_unit_grenade_initiate, 1, &unit_index, exclude_player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_grenade_initiate].cancel_timer_milliseconds, NONE);
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit requested to throw invalid grenade (%d)", unit->unit.current_grenade_index));
		}
	}
}

void simulation_action_unit_melee_initiate(long unit_index, long target_object_index, long player_melee_type)
{
	if (game_is_distributed() && !game_is_playback())
	{
		long exclude_player_index;

		if (simulation_query_predictive_event(unit_index, _simulation_query_control_weapon, &exclude_player_index))
		{
			long reference_object_indices[2];
			s_simulation_unit_melee_initiate_event_data event_data;

			reference_object_indices[0] = unit_index;
			reference_object_indices[1] = target_object_index;
			event_data.player_melee_type = (short)player_melee_type;

			simulation_event_generate(_simulation_event_type_unit_melee_initiate, 2, reference_object_indices, exclude_player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_melee_initiate].cancel_timer_milliseconds, NONE);
		}
	}
}

void simulation_action_unit_reload(long unit_index)
{
	if (game_is_distributed() && !game_is_playback())
	{
		long exclude_player_index;

		if (simulation_query_predictive_event(unit_index, _simulation_query_control_weapon, &exclude_player_index))
		{
			simulation_event_generate(_simulation_event_type_weapon_reload, 1, &unit_index, exclude_player_index, 0, NULL, g_network_configuration.simulation.events[_simulation_event_type_weapon_reload].cancel_timer_milliseconds, NONE);
		}
	}
}

void simulation_request_put_away_weapon(long unit_index, short weapon_set_index)
{
	match_assert(THIS_FILE, 1959, weapon_set_index>=0 && weapon_set_index<k_unit_weapon_set_count);

	if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_weapon))
	{
		unit_datum *unit = unit_get(unit_index);
		long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			s_simulation_weapon_put_away_event_data event_data;

			match_assert(THIS_FILE, 1971, unit->unit.current_weapon_set.weapon_indices[weapon_set_index]>=0 && unit->unit.current_weapon_set.weapon_indices[weapon_set_index]<k_maximum_weapons_per_unit);

			event_data.unit_weapon_set_index = weapon_set_index;
			event_data.unit_inventory_index = unit->unit.current_weapon_set.weapon_indices[weapon_set_index];
			event_data.weapon_definition_index = weapon->definition_index;

			simulation_event_generate(_simulation_event_type_weapon_put_away, 1, &unit_index, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_weapon_put_away].cancel_timer_milliseconds, NONE);
		}
	}
}

void simulation_request_drop_weapon(long unit_index, short weapon_set_index)
{
	match_assert(THIS_FILE, 1989, weapon_set_index>=0 && weapon_set_index<k_unit_weapon_set_count);

	if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_weapon))
	{
		unit_datum *unit = unit_get(unit_index);
		long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			s_simulation_weapon_drop_event_data event_data;

			match_assert(THIS_FILE, 2001, unit->unit.current_weapon_set.weapon_indices[weapon_set_index]>=0 && unit->unit.current_weapon_set.weapon_indices[weapon_set_index]<k_maximum_weapons_per_unit);

			event_data.unit_weapon_set_index = weapon_set_index;
			event_data.unit_inventory_index = unit->unit.current_weapon_set.weapon_indices[weapon_set_index];
			event_data.weapon_definition_index = weapon->definition_index;

			simulation_event_generate(_simulation_event_type_weapon_drop, 1, &unit_index, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_weapon_drop].cancel_timer_milliseconds, NONE);
		}
	}
}

void simulation_request_vehicle_trick(long vehicle_index, e_vehicle_trick_type vehicle_trick_type)
{
	long exclude_player_index = NONE;

	if (simulation_query_predictive_event(vehicle_index, _simulation_query_control_motion, &exclude_player_index))
	{
		s_simulation_vehicle_trick_event_data event_data;

		event_data.vehicle_trick_type = vehicle_trick_type;

		simulation_event_generate(_simulation_event_type_vehicle_trick, 1, &vehicle_index, exclude_player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_vehicle_trick].cancel_timer_milliseconds, NONE);
	}
}

void simulation_request_touch_device(long unit_index, long device_index)
{
	if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_motion))
	{
		long reference_object_indices[2];

		reference_object_indices[0] = device_index;
		reference_object_indices[1] = unit_index;

		simulation_event_generate(_simulation_event_type_device_touch, 2, reference_object_indices, NONE, 0, NULL, g_network_configuration.simulation.events[_simulation_event_type_device_touch].cancel_timer_milliseconds, NONE);
	}
}

void simulation_request_unit_enter_vehicle(long unit_index, long vehicle_index, short seat_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 2158, unit->object.parent_object_index==NONE);

	if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_motion))
	{
		long reference_object_indices[2];
		s_simulation_unit_enter_vehicle_event_data event_data;

		reference_object_indices[0] = unit_index;
		reference_object_indices[1] = vehicle_index;
		event_data.parent_seat_index = seat_index;
		simulation_event_generate(_simulation_event_type_unit_enter_vehicle, NUMBEROF(reference_object_indices), reference_object_indices, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_enter_vehicle].cancel_timer_milliseconds, NONE);
	}
}

void simulation_request_unit_exit_vehicle(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 2182, unit->object.parent_object_index!=NONE);
	match_assert(THIS_FILE, 2183, unit->unit.parent_seat_index!=NONE);

	if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_motion))
	{
		long reference_object_indices[2];
		s_simulation_unit_exit_vehicle_event_data event_data;

		reference_object_indices[0] = unit_index;
		reference_object_indices[1] = unit->object.parent_object_index;
		event_data.parent_seat_index = unit->unit.parent_seat_index;
		simulation_event_generate(_simulation_event_type_unit_exit_vehicle, NUMBEROF(reference_object_indices), reference_object_indices, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_exit_vehicle].cancel_timer_milliseconds, NONE);
	}
}

void simulation_request_player_boot(long booted_player_index, long booting_player_index)
{
	s_game_engine_request_boot_player_event_data event_data = { 0 };

	match_assert(THIS_FILE, 2202, booted_player_index != NONE);
	match_assert(THIS_FILE, 2203, booting_player_index != NONE);

	event_data.booted_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(booted_player_index);
	event_data.booting_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(booting_player_index);
	simulation_event_generate(_simulation_event_type_game_engine_request_boot_player, 0, NULL, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_game_engine_request_boot_player].cancel_timer_milliseconds, NONE);
}

void simulation_action_object_update(long object_index, unsigned long flags)
{
	if (game_is_distributed() && game_is_server() && !game_is_playback())
	{
		object_datum *object = object_get(object_index);
		long gamestate_index = object->object.simulation_entity_index;
		if (gamestate_index != NONE)
		{
			long entity_index = simulation_gamestate_entity_get_simulation_entity_index(gamestate_index);
			if (entity_index != NONE)
			{
				simulation_entity_update(entity_index, object_index, flags);
			}
		}
	}
}

void simulation_action_actor_died(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.simulation_actor_index != NONE)
	{
		c_simulation_world *world = simulation_get_world();

		match_assert(THIS_FILE, 854, world->is_distributed());

		world->delete_actor(unit->unit.simulation_actor_index);
		unit->unit.simulation_actor_index = NONE;
		unit_set_actively_controlled(unit_index, false);
		simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_control_bit));
	}
}

void simulation_request_actor_delete(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 2344, game_is_predicted());
	match_assert(THIS_FILE, 2345, unit->unit.simulation_actor_index!=NONE);

	simulation_action_actor_died(unit_index);
}
