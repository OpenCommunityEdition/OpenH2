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

#define THIS_FILE "..\\simulation\\game_interface\\simulation_game_action.cpp"

static bool const k_simulation_object_interpolation_enabled = true;

/* ---------- prototypes */

bool simulation_query_predictive_control(long object_index, long query_type, long *out_player_index);
static void simulation_action_object_create_build_entity_types(long object_index, bool top_level, long maximum_entity_count, long *out_entity_count, long *out_entity_types, long *out_entity_object_indices);

static bool simulation_object_get_interpolation_data(long object_index, s_simulation_object_interploation_data *interpolation_data_out);
static void simulation_object_set_interpolation_data(long object_index, s_simulation_object_interploation_data const *interpolation_data);
static void simulation_update_object_interpolated_position(long object_index, s_simulation_object_interploation_data *interpolation_data);
static void simulation_update_object_interpolated_orientation(long object_index, s_simulation_object_interploation_data *interpolation_data);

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

	match_assert(THIS_FILE, 200, out_exclude_player_index);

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

void simulation_action_game_engine_globals_create()
{
	c_simulation_world *world = simulation_get_world();

	if (world->is_distributed() && world->is_authority())
	{
		match_assert(THIS_FILE, 236, game_engine_globals_get_simulation_entity()==NONE);
	}

	long entity_type = simulation_entity_type_from_game_engine();
	if (entity_type != NONE)
	{
		long entity_index = simulation_entity_create(entity_type, NONE);
		if (entity_index != NONE)
		{
			c_simulation_world *world = simulation_get_world();
			c_simulation_entity_database *entity_database = world->get_entity_database();

			game_engine_globals_set_simulation_entity(entity_index);
			entity_database->entity_capture_creation_data(entity_index);
		}
	}
}

void simulation_action_game_engine_globals_update(unsigned long flags)
{
	long entity_index = game_engine_globals_get_simulation_entity();
	if (entity_index != NONE)
	{
		simulation_entity_update(entity_index, NONE, flags);
	}
}

void simulation_action_game_engine_globals_delete()
{
	long entity_index = game_engine_globals_get_simulation_entity();
	if (entity_index != NONE)
	{
		simulation_entity_delete(entity_index, NONE);
		game_engine_globals_set_simulation_entity(NONE);
	}
}

void simulation_action_game_statborg_create()
{
	long entity_index = simulation_entity_create(_simulation_entity_type_game_statborg, NONE);
	if (entity_index != NONE)
	{
		c_simulation_world *world = simulation_get_world();
		c_simulation_entity_database *entity_database = world->get_entity_database();

		game_engine_globals_set_statborg_simulation_entity(entity_index);
		entity_database->entity_capture_creation_data(entity_index);
	}
}

void simulation_action_game_statborg_update(unsigned long flags)
{
	long entity_index = game_engine_globals_get_statborg_simulation_entity();
	if (entity_index != NONE)
	{
		simulation_entity_update(entity_index, NONE, flags);
	}
}

void simulation_action_game_statborg_delete()
{
	long entity_index = game_engine_globals_get_statborg_simulation_entity();
	if (entity_index != NONE)
	{
		simulation_entity_delete(entity_index, NONE);
		game_engine_globals_set_statborg_simulation_entity(NONE);
	}
}

void simulation_action_game_engine_player_create(short player_absolute_index)
{
	c_simulation_world *world = simulation_get_world();

	if (world->is_distributed() && world->is_authority())
	{
		match_assert(THIS_FILE, 351, game_engine_globals_get_player_entity(player_absolute_index)==NONE);
	}

	long entity_index = simulation_entity_create(_simulation_entity_type_game_engine_player, NONE);
	if (entity_index != NONE)
	{
		c_simulation_entity_database *entity_database = world->get_entity_database();

		game_engine_globals_set_player_entity(player_absolute_index, entity_index);
		entity_database->entity_capture_creation_data(entity_index);
	}
}

void simulation_action_game_engine_player_update(short player_absolute_index, unsigned long flags)
{
	long entity_index = game_engine_globals_get_player_entity(player_absolute_index);
	if (entity_index != NONE)
	{
		simulation_entity_update(entity_index, NONE, flags);
	}
}

void simulation_action_game_engine_player_delete(short player_absolute_index)
{
	long entity_index = game_engine_globals_get_player_entity(player_absolute_index);
	if (entity_index != NONE)
	{
		simulation_entity_delete(entity_index, NONE);
		game_engine_globals_set_player_entity(player_absolute_index, NONE);
	}
}

void simulation_action_object_create(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 408, object->object.simulation_entity_index==NONE);

	if (game_is_distributed() && game_is_server())
	{
		long entity_count = 0;
		long entity_types[4];
		long entity_object_indices[4];

		simulation_action_object_create_build_entity_types(object_index, true, NUMBEROF(entity_object_indices), &entity_count, entity_types, entity_object_indices);
		match_assert(THIS_FILE, 421, entity_count<=NUMBEROF(entity_object_indices));

		if (entity_count == 1)
		{
			long entity_index = simulation_entity_create(entity_types[0], entity_object_indices[0]);
			if (entity_index != NONE)
			{
				c_simulation_world *world = simulation_get_world();
				c_simulation_entity_database *entity_database = world->get_entity_database();
				object_datum *entity_object = object_get(entity_object_indices[0]);
				object_header_datum *object_header = DATUM_GET(object_header_data, entity_object_indices[0], object_header_datum);

				match_assert(THIS_FILE, 442, !TEST_BIT(object_header->flags, _object_header_being_deleted_bit));

				object_attach_simulation_entity(entity_object_indices[0], entity_index);

				NETWORK_EVENT(_network_event_level_status, ("simulation:objects: %s '%s' index 0x%08X created entity type %d/%s index 0x%8X", object_type_get_name(entity_object->object.object_identifier.get_type()), tag_name_strip_path(tag_get_name(entity_object->definition_index)), entity_object_indices[0], entity_types[0], simulation_entity_type_get_name(entity_types[0]), entity_index));

				entity_database->entity_capture_creation_data(entity_index);
			}
		}
		else if (entity_count > 1)
		{
			long entity_indices[4];

			if (simulation_entity_create_collection(entity_count, entity_types, entity_object_indices, entity_indices))
			{
				c_simulation_world *world = simulation_get_world();
				c_simulation_entity_database *entity_database = world->get_entity_database();
				long entity_index;

				for (entity_index = 0; entity_index < entity_count; entity_index++)
				{
					object_header_datum *object_header = DATUM_GET(object_header_data, entity_object_indices[entity_index], object_header_datum);

					match_assert(THIS_FILE, 472, !TEST_BIT(object_header->flags, _object_header_being_deleted_bit));

					object_attach_simulation_entity(entity_object_indices[entity_index], entity_indices[entity_index]);
					entity_database->entity_capture_creation_data(entity_indices[entity_index]);
				}

				{
					object_datum *object = object_get(object_index);
					char description[1024];

					csnzprintf(description, sizeof(description), "count %d type/index", entity_count);
					for (entity_index = 0; entity_index < entity_count; entity_index++)
					{
						csnzappendf(description, sizeof(description), " %d/%s/0x%08X", entity_types[entity_index], simulation_entity_type_get_name(entity_types[entity_index]), entity_indices[entity_index]);
					}

					NETWORK_EVENT(_network_event_level_status, ("simulation:objects: %s '%s' index 0x%08X created entity collection (%s)", object_type_get_name(object->object.object_identifier.get_type()), tag_name_strip_path(tag_get_name(object->definition_index)), object_index, description));
				}
			}
		}
	}
}

static void simulation_action_object_create_build_entity_types(long object_index, bool top_level, long maximum_entity_count, long *out_entity_count, long *out_entity_types, long *out_entity_object_indices)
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

void simulation_action_object_update(long object_index, unsigned long flags)
{
	object_datum *object = object_get(object_index);
	if (object->object.simulation_entity_index != NONE)
	{
		simulation_entity_update(object->object.simulation_entity_index, object_index, flags);
	}
}

/* The name is a guess: only the callee differs from simulation_action_object_update. */
void simulation_action_object_force_update(long object_index, unsigned long flags)
{
	object_datum *object = object_get(object_index);
	if (object->object.simulation_entity_index != NONE)
	{
		simulation_entity_force_update(object->object.simulation_entity_index, object_index, flags);
	}
}

void simulation_action_object_delete(long object_index)
{
	object_datum *object = object_get(object_index);
	long entity_index = object->object.simulation_entity_index;

	if (entity_index != NONE)
	{
		simulation_entity_delete(entity_index, object_index);
		object_detach_simulation_entity(object_index, entity_index);
	}
}

void simulation_action_object_detach_from_entity_and_delete(long object_index)
{
	object_datum *object = object_get(object_index);
	long entity_index = object->object.simulation_entity_index;

	match_assert(THIS_FILE, 613, game_is_predicted());

	if (entity_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:objects: attempting to detatch and delete an object that is not attached to an entity, [0x%08X]", object_index));
	}
	else
	{
		object_detach_simulation_entity(object_index, entity_index);
		simulation_entity_object_detatch(entity_index);
		object_delete(object_index);
	}
}

void simulation_action_actor_create(long unit_index)
{
	if (game_is_distributed() && game_is_server())
	{
		c_simulation_world *world = simulation_get_world();
		unit_datum *unit = unit_get(unit_index);

		match_assert(THIS_FILE, 647, unit->unit.simulation_actor_index==NONE);
		match_assert(THIS_FILE, 648, unit->object.simulation_entity_index==NONE);

		unit->unit.simulation_actor_index = world->create_actor(NONE, unit_index);
		unit_set_actively_controlled(unit_index, true);
		simulation_action_object_create(unit_index);
		simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_control_bit));
	}
}

void simulation_action_actor_died(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.simulation_actor_index != NONE)
	{
		c_simulation_world *world = simulation_get_world();

		match_assert(THIS_FILE, 670, world->is_distributed());

		world->delete_actor(unit->unit.simulation_actor_index);
		unit->unit.simulation_actor_index = NONE;
		unit_set_actively_controlled(unit_index, false);
		simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_control_bit));
	}
}

void simulation_action_multiplayer_event(s_game_engine_event_data *in_event_data)
{
	if (game_is_distributed() && game_is_server())
	{
		s_game_engine_event_data event_data = *in_event_data;

		if (event_data.audience_player_index != NONE)
		{
			event_data.audience_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(event_data.audience_player_index);
		}
		if (event_data.cause_player_index != NONE)
		{
			event_data.cause_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(event_data.cause_player_index);
		}
		if (event_data.effect_player_index != NONE)
		{
			event_data.effect_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(event_data.effect_player_index);
		}

		simulation_event_generate(_simulation_event_type_game_engine, 0, NULL, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_game_engine].cancel_timer_milliseconds);
	}
}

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

void simulation_action_weapon_fire(long weapon_index, long barrel_index, long impact_object_index, long predicted_impact_node_index, real_point3d *predicted_impact_position)
{
	match_assert(THIS_FILE, 745, predicted_impact_position);

	if (game_is_distributed())
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

		match_assert(THIS_FILE, 751, weapon_definition);

		weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.barrels, barrel_index, weapon_barrel_definition);

		match_assert(THIS_FILE, 752, barrel_definition);
		match_assert(THIS_FILE, 754, predicted_impact_position);

		if (barrel_definition->barrel_prediction_type == _barrel_prediction_type_continuous)
		{
			// continuous barrels do not generate fire events
		}
		else
		{
			long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
			long owner_unit_inventory_index = weapon_get_owner_unit_inventory_index(weapon_index);
			long reference_object_indices[2] = { NONE, NONE };
			long predictive_query_index = NONE;
			long exclude_player_index = NONE;
			long gunner_unit_index = NONE;

			if (owner_unit_index != NONE && owner_unit_inventory_index >= 0 && owner_unit_inventory_index < k_maximum_weapons_per_unit)
			{
				unit_datum *owner_unit = unit_get(owner_unit_index);

				reference_object_indices[0] = owner_unit_index;
				gunner_unit_index = owner_unit->unit.weapon_control_unit_index != NONE ? owner_unit->unit.weapon_control_unit_index : owner_unit_index;
			}
			else if (owner_unit_index == NONE && owner_unit_inventory_index == NONE)
			{
				reference_object_indices[0] = weapon_index;
			}

			predictive_query_index = reference_object_indices[0];
			if (object_get_type(reference_object_indices[0]) == _object_type_vehicle)
			{
				unit_datum *unit = unit_get(reference_object_indices[0]);
				long unit_weapon_control_unit_index = unit->unit.weapon_control_unit_index;
				long player_index = NONE;

				if (unit_weapon_control_unit_index != NONE)
				{
					player_index = unit_get(unit_weapon_control_unit_index)->unit.player_index;
				}

				if (player_index == NONE)
				{
					predictive_query_index = vehicle_get_ultimate_parent(reference_object_indices[0]);
				}
			}

			if (predictive_query_index != NONE && simulation_query_predictive_event(predictive_query_index, _simulation_query_control_weapon, &exclude_player_index))
			{
				s_simulation_weapon_fire_event_data event_data;

				csmemset(&event_data, 0, sizeof(event_data));
				event_data.unit_inventory_index = owner_unit_inventory_index;
				event_data.weapon_definition_index = weapon->definition_index;
				event_data.barrel_index = barrel_index;
				event_data.predicted_aim_assist.primary_autoaim_level = 0.0f;
				event_data.predicted_aim_assist.secondary_autoaim_level = 0.0f;
				event_data.predicted_aim_assist.entity_index = NONE;
				event_data.predicted_aim_assist.model_target_index = NONE;
				event_data.aiming_vector = *global_forward3d;

				if (impact_object_index != NONE)
				{
					match_assert(THIS_FILE, 835, predicted_impact_node_index != NONE);

					reference_object_indices[1] = impact_object_index;
					event_data.impact_node_index = (short)predicted_impact_node_index;
					event_data.impact_position = *predicted_impact_position;
					event_data.projectile_impact_valid = true;
				}

				if (gunner_unit_index != NONE)
				{
					unit_datum *gunner_unit = unit_get(gunner_unit_index);
					s_aim_assist_targeting_result *aim_assist = &gunner_unit->unit.aim_assist_data;

					simulation_game_build_predicted_aim_assist(aim_assist, &event_data.predicted_aim_assist);
					unit_get_aiming_vector(gunner_unit_index, &event_data.aiming_vector);
				}

				if (barrel_definition->flags.test(_weapon_barrel_fires_locked_projectiles_bit) && weapon->weapon.tracked_object_index != NONE)
				{
					long tracked_entity_index = NONE;

					if (game_is_predicted())
					{
						tracked_entity_index = simulation_object_get_predictive_entity(weapon->weapon.tracked_object_index);
					}
					else
					{
						tracked_entity_index = simulation_object_get_authoritative_entity(weapon->weapon.tracked_object_index);
					}

					if (tracked_entity_index == NONE)
					{
						NETWORK_EVENT(_network_event_level_error, ("simulation:action: weapon fire event with a lock on object (%s) that has no simulation entity!", object_describe(weapon->weapon.tracked_object_index)));
					}
					else
					{
						match_assert(THIS_FILE, 875, weapon->weapon.tracked_model_target_index != NONE);

						event_data.tracked_entity_index = tracked_entity_index;
						event_data.tracked_model_target_index = weapon->weapon.tracked_model_target_index;
						event_data.tracked_projectile_data_valid = true;
					}
				}

				simulation_event_generate(_simulation_event_type_weapon_fire, NUMBEROF(reference_object_indices), reference_object_indices, exclude_player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_weapon_fire].cancel_timer_milliseconds);

				NETWORK_EVENT(_network_event_level_verbose, ("simulation:weapon: weapon-fire generate %s %s 0x%08X player 0x%08X p-autoaim %.2f s-autoaim %.2f at entity 0x%08X", game_is_predicted() ? "predicted" : "authority", tag_name_strip_path(tag_get_name(weapon->definition_index)), reference_object_indices[0], exclude_player_index, event_data.predicted_aim_assist.primary_autoaim_level, event_data.predicted_aim_assist.secondary_autoaim_level, event_data.predicted_aim_assist.entity_index));
			}
		}
	}
}

void simulation_action_weapon_effect(long weapon_index, real_point3d const *position, long effect_type)
{
	match_assert(THIS_FILE, 902, weapon_index != NONE);
	match_assert(THIS_FILE, 903, position);
	match_assert(THIS_FILE, 904, IN_RANGE(effect_type, 0, k_simulation_weapon_effect_type_count-1));

	if (game_is_distributed() && game_is_server())
	{
		weapon_datum *weapon = weapon_get(weapon_index);

		if (weapon->object.simulation_entity_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:weapon: attempting to create weapon-effect event with a weapon that has no entity backing 0x%08X (%s)", weapon_index, object_describe(weapon_index)));
		}
		else if (weapon_get_multiplayer_type(weapon_index) != _weapon_multiplayer_type_ctf_flag)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:weapon: attempting to create weapon-effect event with a weapon that is not a flag/bomb 0x%08X (%s)", weapon_index, object_describe(weapon_index)));
		}
		else
		{
			long object_reference_indices[1] = { weapon_index };
			s_simulation_weapon_effect_event_data event_data = { 0 };

			event_data.position = *position;
			event_data.effect_type = effect_type;

			simulation_event_generate(_simulation_event_type_weapon_effect, NUMBEROF(object_reference_indices), object_reference_indices, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_weapon_effect].cancel_timer_milliseconds);
		}
	}
}

void simulation_action_damage_aftermath(long object_index, s_damage_aftermath_result_data const *result_data)
{
	if (game_is_distributed() && game_is_server())
	{
		object_datum *object = object_get(object_index);
		struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		s_damage_effect_definition *damage_effect_definition = (s_damage_effect_definition *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, result_data->damage_definition_index);
		e_object_type object_type = object_get_type(object_index);
		long target_player_index = NONE;
		bool important_damage = false;

		if (FLAG(object_type) & _object_mask_unit)
		{
			unit_datum *unit = (unit_datum *)object;
			target_player_index = unit->unit.player_index;
		}

		// only units and crates react to damage
		if ((FLAG(object_type) & _object_mask_unit) || (FLAG(object_type) & _object_mask_crate))
		{
			match_assert(THIS_FILE, 964, object_definition);

			if (object_definition->object.acceleration_scale * damage_effect_definition->damage.instantaneous_acceleration > 0.0001f)
			{
				important_damage = true;
			}
			else if ((FLAG(object_type) & _object_mask_unit) && !object->object.damage_flags.test(_object_dead_bit) && (result_data->body_damage > 0.0f || result_data->shield_damage > 0.0f))
			{
				important_damage = true;
			}
			else if (target_player_index != NONE && result_data->damage_owner.damage_owner_player_index != NONE && result_data->damage_owner.damage_owner_player_index != target_player_index)
			{
				important_damage = true;
			}
		}

		if (important_damage)
		{
			long entity_index = simulation_object_get_authoritative_entity(object_index);
			if (entity_index != NONE)
			{
				long reference_object_indices[2];
				s_simulation_damage_aftermath_event_data event_data;

				reference_object_indices[0] = object_index;
				if (result_data->damage_owner.damage_owner_object_index != NONE && object_try_and_get_and_verify_type(result_data->damage_owner.damage_owner_object_index, _object_mask_all))
				{
					reference_object_indices[1] = result_data->damage_owner.damage_owner_object_index;
				}
				else
				{
					reference_object_indices[1] = NONE;
				}

				csmemset(&event_data, 0, sizeof(event_data));
				event_data.damage_definition_index = result_data->damage_definition_index;
				event_data.damage_owner_player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(result_data->damage_owner.damage_owner_player_index);
				event_data.direction = result_data->direction;
				if (normalize3d(&event_data.direction) > 0.0001f)
				{
					event_data.direction_valid = true;
				}

				if (result_data->scale < k_damage_aftermath_scale_minimum || result_data->scale > k_damage_aftermath_scale_maximum)
				{
					error(_error_silent, "### simulation_action_damage_aftermath():scale (%f) out of expected range (%f to %f)", result_data->scale, k_damage_aftermath_scale_minimum, k_damage_aftermath_scale_maximum);
				}
				event_data.scale = PIN(result_data->scale, k_damage_aftermath_scale_minimum, k_damage_aftermath_scale_maximum);

				if (result_data->shake_scale < k_damage_aftermath_scale_minimum || result_data->shake_scale > k_damage_aftermath_scale_maximum)
				{
					error(_error_silent, "### simulation_action_damage_aftermath():shake scale (%f) out of expected range (%f to %f)", result_data->shake_scale, k_damage_aftermath_scale_minimum, k_damage_aftermath_scale_maximum);
				}
				event_data.shake_scale = PIN(result_data->shake_scale, k_damage_aftermath_scale_minimum, k_damage_aftermath_scale_maximum);

				event_data.result_flags = result_data->flags;
				event_data.ping_type = result_data->ping_type;

				if (result_data->body_damage < k_damage_aftermath_body_damage_minimum || result_data->body_damage > k_damage_aftermath_body_damage_maximum)
				{
					error(_error_silent, "### simulation_action_damage_aftermath(): body damage (%f) out of expected range (%f to %f)", result_data->body_damage, k_damage_aftermath_body_damage_minimum, k_damage_aftermath_body_damage_maximum);
				}
				event_data.body_damage = PIN(result_data->body_damage, k_damage_aftermath_body_damage_minimum, k_damage_aftermath_body_damage_maximum);

				if (result_data->shield_damage < k_damage_aftermath_shield_damage_minimum || result_data->shield_damage > k_damage_aftermath_shield_damage_maximum)
				{
					error(_error_silent, "### simulation_action_damage_aftermath(): shield damage (%f) out of expected range (%f to %f)", result_data->shield_damage, k_damage_aftermath_shield_damage_minimum, k_damage_aftermath_shield_damage_maximum);
				}
				event_data.shield_damage = PIN(result_data->shield_damage, k_damage_aftermath_shield_damage_minimum, k_damage_aftermath_shield_damage_maximum);

				event_data.body_part = result_data->body_part;
				event_data.node_index = result_data->node_index;
				event_data.damage_reporting_info = result_data->damage_reporting_info;

				simulation_event_generate(_simulation_event_type_damage_aftermath, NUMBEROF(reference_object_indices), reference_object_indices, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_damage_aftermath].cancel_timer_milliseconds);
			}
		}
	}
}

void simulation_action_damage_section_response(long object_index, long damage_section_index, long response_index, e_damage_section_response_type response_type)
{
	if (game_is_distributed() && game_is_server())
	{
		long entity_index = simulation_object_get_authoritative_entity(object_index);
		if (entity_index != NONE)
		{
			s_simulation_damage_section_response_data event_data = { 0 };
			long reference_object_index = object_index;

			event_data.damage_section_index = damage_section_index;
			event_data.response_index = response_index;
			event_data.response_type = response_type;

			simulation_event_generate(_simulation_event_type_damage_section_response, 1, &reference_object_index, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_damage_section_response].cancel_timer_milliseconds);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: damage section on [%s] fired without an entity index", object_index == NONE ? "NONE" : object_describe(object_index)));
		}
	}
}

void simulation_action_projectile_attached(long projectile_index, long parent_object_index, short parent_node_index, real_point3d const *position, location const *location)
{
	if (game_is_distributed() && game_is_server())
	{
		projectile_datum *projectile = projectile_get(projectile_index);
		if (projectile->object.simulation_entity_index != NONE)
		{
			s_simulation_projectile_attached_event_data event_data = { 0 };
			long reference_object_indices[2];

			match_assert(THIS_FILE, 1127, position);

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

			simulation_event_generate(_simulation_event_type_projectile_attached, NUMBEROF(reference_object_indices), reference_object_indices, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_projectile_attached].cancel_timer_milliseconds);
		}
	}
}

void simulation_action_projectile_detonate(long projectile_index, unsigned long effect_flags, c_global_material_type const *hit_material_type, real_vector3d const *hit_normal)
{
	if (game_is_distributed() && game_is_server())
	{
		projectile_datum *projectile = projectile_get(projectile_index);
		if (projectile->object.simulation_entity_index != NONE)
		{
			s_simulation_projectile_effect_event_data event_data;
			real_vector3d dummy_up;

			csmemset(&event_data, 0, sizeof(event_data));
			event_data.projectile_definition_index = projectile->definition_index;
			object_get_origin(projectile_index, &event_data.position);
			object_get_orientation(projectile_index, &event_data.forward, &dummy_up);
			event_data.projectile_effect_flags = effect_flags;
			if (TEST_BIT(effect_flags, _simulation_projectile_effect_material_response_bit))
			{
				match_assert(THIS_FILE, 1186, hit_material_type);
				match_assert(THIS_FILE, 1187, hit_normal);

				event_data.material_type = *hit_material_type;
				event_data.material_normal = *hit_normal;
			}

			simulation_event_generate(_simulation_event_type_projectile_effect, 0, NULL, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_projectile_effect].cancel_timer_milliseconds);
		}
	}
}

void simulation_action_projectile_impact(bool detonation_timer_started, long projectile_index, real material_effect_scale, real material_effect_error, real_vector3d const *impact_direction_normal, collision_result const *collision)
{
	if (game_is_distributed() && game_is_server())
	{
		projectile_datum *projectile = NULL;

		match_assert(THIS_FILE, 1217, projectile_index != NONE);
		match_assert(THIS_FILE, 1218, impact_direction_normal);
		match_assert(THIS_FILE, 1219, collision);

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

				simulation_event_generate(_simulation_event_type_projectile_object_impact_effect, 1, &reference_object_index, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_projectile_object_impact_effect].cancel_timer_milliseconds);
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

				simulation_event_generate(_simulation_event_type_projectile_impact_effect, 0, NULL, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_projectile_impact_effect].cancel_timer_milliseconds);
			}
		}
	}
}

void simulation_action_breakable_surface_damage(long instanced_geometry_instance_index, long breakable_surface_index, s_damage_data const *damage_data, long seed_surface_index)
{
	if (game_is_distributed() && game_is_server())
	{
		s_simulation_breakable_surface_damage_event_data event_data = { 0 };
		real_vector3d zero_direction;

		csmemset(&zero_direction, 0, sizeof(zero_direction));

		event_data.instanced_geometry_instance_index = instanced_geometry_instance_index;
		event_data.breakable_surface_index = breakable_surface_index;
		event_data.seed_surface_index = seed_surface_index;
		event_data.damage_definition_index = damage_data->definition_index;

		if (csmemcmp(&damage_data->direction, global_up3d, sizeof(real_vector3d)) == 0 || csmemcmp(&damage_data->direction, &zero_direction, sizeof(real_vector3d)) == 0)
		{
			event_data.default_direction = true;
		}
		else
		{
			event_data.direction = damage_data->direction;
		}

		event_data.epicenter = damage_data->epicenter;
		event_data.location = damage_data->location;

		simulation_event_generate(_simulation_event_type_breakable_surface_damage, 0, NULL, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_breakable_surface_damage].cancel_timer_milliseconds);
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

			match_assert(THIS_FILE, 1335, item_definition);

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

void simulation_action_unit_exit_vehicle(long unit_index)
{
	if (game_is_distributed() && game_is_server())
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			long reference_object_index[2];
			s_simulation_unit_exit_vehicle_event_data event_data;

			reference_object_index[0] = unit_index;
			reference_object_index[1] = unit->object.parent_object_index;
			event_data.parent_seat_index = unit->unit.parent_seat_index;

			simulation_event_generate(_simulation_event_type_unit_exit_vehicle, 2, reference_object_index, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_exit_vehicle].cancel_timer_milliseconds);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: attempting to generate an exit-vehicle event for unit not in a vehicle or bad seat index"));
		}
	}
}

void simulation_action_unit_board_vehicle(long unit_index)
{
	if (game_is_distributed() && game_is_server())
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			long reference_object_index[2];
			s_simulation_unit_board_vehicle_event_data event_data;

			reference_object_index[0] = unit_index;
			reference_object_index[1] = unit->object.parent_object_index;
			event_data.boarding_seat_index = unit->unit.parent_seat_index;

			simulation_event_generate(_simulation_event_type_unit_board_vehicle, 2, reference_object_index, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_board_vehicle].cancel_timer_milliseconds);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: attempting to generate a board-vehicle event for unit not in a vehicle or bad seat index"));
		}
	}
}

void simulation_action_unit_grenade_initiate(long unit_index)
{
	if (game_is_distributed())
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->unit.current_grenade_index >= 0 && unit->unit.current_grenade_index < k_unit_grenade_types_count)
		{
			long exclude_player_index;

			if (simulation_query_predictive_event(unit_index, _simulation_query_control_weapon, &exclude_player_index))
			{
				s_simulation_unit_grenade_initiate_event_data event_data;

				event_data.grenade_type = unit->unit.current_grenade_index;

				simulation_event_generate(_simulation_event_type_unit_grenade_initiate, 1, &unit_index, exclude_player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_grenade_initiate].cancel_timer_milliseconds);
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
	if (game_is_distributed())
	{
		long exclude_player_index;

		if (simulation_query_predictive_event(unit_index, _simulation_query_control_weapon, &exclude_player_index))
		{
			long reference_object_indices[2];
			s_simulation_unit_melee_initiate_event_data event_data;

			reference_object_indices[0] = unit_index;
			reference_object_indices[1] = target_object_index;
			event_data.player_melee_type = (short)player_melee_type;

			simulation_event_generate(_simulation_event_type_unit_melee_initiate, 2, reference_object_indices, exclude_player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_melee_initiate].cancel_timer_milliseconds);
		}
	}
}

void simulation_action_unit_reload(long unit_index)
{
	if (game_is_distributed())
	{
		long exclude_player_index;

		if (simulation_query_predictive_event(unit_index, _simulation_query_control_weapon, &exclude_player_index))
		{
			simulation_event_generate(_simulation_event_type_weapon_reload, 1, &unit_index, exclude_player_index, 0, NULL, g_network_configuration.simulation.events[_simulation_event_type_weapon_reload].cancel_timer_milliseconds);
		}
	}
}

void simulation_action_breakable_surface_group_create(long group_index)
{
	if (game_is_distributed() && !game_is_predicted())
	{
		long entity_index = NONE;

		match_assert(THIS_FILE, 1628, group_index != NONE);
		match_assert(THIS_FILE, 1629, breakable_surface_group_get_entity_index(group_index) == NONE);

		entity_index = simulation_entity_create(_simulation_entity_type_breakable_surface_group, group_index);
		if (entity_index != NONE)
		{
			c_simulation_world *world = simulation_get_world();
			c_simulation_entity_database *entity_database = world->get_entity_database();

			entity_database->entity_capture_creation_data(entity_index);
			breakable_surface_group_set_entity_index(group_index, entity_index);
		}
	}
}

void simulation_action_breakable_surface_update(long instanced_geometry_instance_index, long breakable_surface_index)
{
	if (game_is_distributed() && !game_is_predicted())
	{
		long entity_index = breakable_surface_group_get_entity_index(instanced_geometry_instance_index, breakable_surface_index);

		if (entity_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:entities: breakable surface indicies 0x%08x and 0x%08x invalid entity index", instanced_geometry_instance_index, breakable_surface_index));
		}
		else
		{
			long group_index = breakable_surface_group_get_index(instanced_geometry_instance_index, breakable_surface_index);
			simulation_entity_update(entity_index, group_index, FLAG(_simulation_breakable_surface_group_update_bit));
		}
	}
}

void simulation_request_pickup_ammo(long unit_index, long weapon_index, long item_index)
{
}

void simulation_request_pickup_equipment(long unit_index, long equipment_index)
{
}

void simulation_request_pickup_powerup(long unit_index, long equipment_index)
{
}

void simulation_request_pickup_weapon(long unit_index, long weapon_index, short add_weapon_mode)
{
	if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_weapon))
	{
		unit_datum *unit = unit_get(unit_index);
		long reference_object_indices[2];
		s_simulation_weapon_pickup_event_data event_data;

		reference_object_indices[0] = unit_index;
		reference_object_indices[1] = weapon_index;
		event_data.current_weapon_set = unit->unit.current_weapon_set;
		event_data.unit_add_weapon_mode = (e_weapon_addition_method)add_weapon_mode;

		simulation_event_generate(_simulation_event_type_weapon_pickup, 2, reference_object_indices, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_weapon_pickup].cancel_timer_milliseconds);
	}
}

void simulation_request_put_away_weapon(long unit_index, short weapon_set_index)
{
	match_assert(THIS_FILE, 1724, weapon_set_index>=0 && weapon_set_index<k_unit_weapon_set_count);

	if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_weapon))
	{
		unit_datum *unit = unit_get(unit_index);
		long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			s_simulation_weapon_put_away_event_data event_data;

			match_assert(THIS_FILE, 1736, unit->unit.current_weapon_set.weapon_indices[weapon_set_index]>=0 && unit->unit.current_weapon_set.weapon_indices[weapon_set_index]<k_maximum_weapons_per_unit);

			event_data.unit_weapon_set_index = weapon_set_index;
			event_data.unit_inventory_index = unit->unit.current_weapon_set.weapon_indices[weapon_set_index];
			event_data.weapon_definition_index = weapon->definition_index;

			simulation_event_generate(_simulation_event_type_weapon_put_away, 1, &unit_index, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_weapon_put_away].cancel_timer_milliseconds);
		}
	}
}

void simulation_request_drop_weapon(long unit_index, short weapon_set_index)
{
	match_assert(THIS_FILE, 1754, weapon_set_index>=0 && weapon_set_index<k_unit_weapon_set_count);

	if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_weapon))
	{
		unit_datum *unit = unit_get(unit_index);
		long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			s_simulation_weapon_drop_event_data event_data;

			match_assert(THIS_FILE, 1766, unit->unit.current_weapon_set.weapon_indices[weapon_set_index]>=0 && unit->unit.current_weapon_set.weapon_indices[weapon_set_index]<k_maximum_weapons_per_unit);

			event_data.unit_weapon_set_index = weapon_set_index;
			event_data.unit_inventory_index = unit->unit.current_weapon_set.weapon_indices[weapon_set_index];
			event_data.weapon_definition_index = weapon->definition_index;

			simulation_event_generate(_simulation_event_type_weapon_drop, 1, &unit_index, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_weapon_drop].cancel_timer_milliseconds);
		}
	}
}

void simulation_request_flip_vehicle(long unit_index, long vehicle_index)
{
	if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_motion))
	{
		long reference_object_indices[2];

		reference_object_indices[0] = vehicle_index;
		reference_object_indices[1] = unit_index;

		simulation_event_generate(_simulation_event_type_vehicle_flip, 2, reference_object_indices, NONE, 0, NULL, g_network_configuration.simulation.events[_simulation_event_type_vehicle_flip].cancel_timer_milliseconds);
	}
}

void simulation_request_vehicle_trick(long vehicle_index, e_vehicle_trick_type vehicle_trick_type)
{
	long exclude_player_index = NONE;

	if (simulation_query_predictive_event(vehicle_index, _simulation_query_control_motion, &exclude_player_index))
	{
		s_simulation_vehicle_trick_event_data event_data;

		event_data.vehicle_trick_type = vehicle_trick_type;

		simulation_event_generate(_simulation_event_type_vehicle_trick, 1, &vehicle_index, exclude_player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_vehicle_trick].cancel_timer_milliseconds);
	}
}

void simulation_request_touch_device(long unit_index, long device_index)
{
	if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_motion))
	{
		long reference_object_indices[2];

		reference_object_indices[0] = device_index;
		reference_object_indices[1] = unit_index;

		simulation_event_generate(_simulation_event_type_device_touch, 2, reference_object_indices, NONE, 0, NULL, g_network_configuration.simulation.events[_simulation_event_type_device_touch].cancel_timer_milliseconds);
	}
}

void simulation_request_unit_grenade_release(long unit_index, short grenade_type, real_point3d const *aiming_origin, real_vector3d const *aiming_vector)
{
	match_assert(THIS_FILE, 1834, grenade_type>=0 && grenade_type<k_unit_grenade_types_count);
	match_assert(THIS_FILE, 1835, aiming_origin);
	match_assert(THIS_FILE, 1836, aiming_vector);
	match_assert_valid_real_point3d(THIS_FILE, 1837, aiming_origin);
	match_assert_valid_real_normal3d(THIS_FILE, 1838, aiming_vector);

	if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_weapon))
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->unit.current_grenade_index >= 0 && unit->unit.current_grenade_index < k_unit_grenade_types_count)
		{
			s_simulation_unit_grenade_release_event_data event_data;

			event_data.grenade_type = grenade_type;
			event_data.aiming_origin = *aiming_origin;
			event_data.aiming_vector = *aiming_vector;
			simulation_event_generate(_simulation_event_type_unit_grenade_release, 1, &unit_index, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_grenade_release].cancel_timer_milliseconds);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit requested to release invalid grenade (%d)", unit->unit.current_grenade_index));
		}
	}
}

void simulation_request_unit_melee_damage(long unit_index, long damage_definition_index, s_unit_player_melee_damage_target const *damage_target)
{
	match_assert(THIS_FILE, 1869, damage_target);
	match_assert(THIS_FILE, 1870, damage_target->object_index!=NONE || damage_target->breakable_surface_index!=NONE);

	if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_weapon) &&
		(damage_target->object_index != NONE || damage_target->surface_index != NONE))
	{
		bool target_has_no_simulation_entity = false;

		if (damage_target->object_index != NONE)
		{
			object_datum *object = object_get(damage_target->object_index);
			target_has_no_simulation_entity = object->object.simulation_entity_index == NONE;
		}

		if (!target_has_no_simulation_entity)
		{
			s_simulation_unit_melee_damage_event_data event_data;
			long reference_object_indices[2];

			reference_object_indices[0] = unit_index;
			reference_object_indices[1] = damage_target->object_index;
			csmemset(&event_data, 0, sizeof(event_data));
			event_data.damage_definition_index = damage_definition_index;
			event_data.breakable_surface_index = damage_target->breakable_surface_index;
			event_data.instanced_geometry_instance_index = damage_target->instanced_geometry_instance_index;
			event_data.surface_index = damage_target->surface_index;
			event_data.global_material_type = damage_target->global_material_type;
			event_data.scale = damage_target->scale;
			event_data.damage_reporting_info = damage_target->damage_reporting_info;
			simulation_event_generate(_simulation_event_type_unit_melee_damage, NUMBEROF(reference_object_indices), reference_object_indices, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_melee_damage].cancel_timer_milliseconds);
		}
	}
}

void simulation_request_unit_enter_vehicle(long unit_index, long vehicle_index, short seat_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 1923, unit->object.parent_object_index==NONE);

	if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_motion))
	{
		long reference_object_indices[2];
		s_simulation_unit_enter_vehicle_event_data event_data;

		reference_object_indices[0] = unit_index;
		reference_object_indices[1] = vehicle_index;
		event_data.parent_seat_index = seat_index;
		simulation_event_generate(_simulation_event_type_unit_enter_vehicle, NUMBEROF(reference_object_indices), reference_object_indices, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_enter_vehicle].cancel_timer_milliseconds);
	}
}

void simulation_request_unit_exit_vehicle(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 1947, unit->object.parent_object_index!=NONE);
	match_assert(THIS_FILE, 1948, unit->unit.parent_seat_index!=NONE);

	if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_motion))
	{
		long reference_object_indices[2];
		s_simulation_unit_exit_vehicle_event_data event_data;

		reference_object_indices[0] = unit_index;
		reference_object_indices[1] = unit->object.parent_object_index;
		event_data.parent_seat_index = unit->unit.parent_seat_index;
		simulation_event_generate(_simulation_event_type_unit_exit_vehicle, NUMBEROF(reference_object_indices), reference_object_indices, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_exit_vehicle].cancel_timer_milliseconds);
	}
}

void simulation_request_player_boot(long booted_player_index, long booting_player_index)
{
	s_game_engine_request_boot_player_event_data event_data = { 0 };

	match_assert(THIS_FILE, 1967, booted_player_index != NONE);
	match_assert(THIS_FILE, 1968, booting_player_index != NONE);

	event_data.booted_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(booted_player_index);
	event_data.booting_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(booting_player_index);
	simulation_event_generate(_simulation_event_type_game_engine_request_boot_player, 0, NULL, NONE, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_game_engine_request_boot_player].cancel_timer_milliseconds);
}

bool simulation_request_player_attach(long unit_index, long player_index)
{
	unit_datum *unit = unit_get(unit_index);
	player_datum *player = player_get(player_index);
	bool success = false;

	match_assert(THIS_FILE, 1991, game_is_predicted());
	match_assert(THIS_FILE, 1992, unit->unit.player_index==NONE);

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

		match_assert(THIS_FILE, 2040, game_is_predicted());
		match_assert(THIS_FILE, 2041, player->unit_index==unit_index);
		match_assert(THIS_FILE, 2042, !TEST_BIT(player->flags, _player_left_game_bit));
	}

	NETWORK_EVENT(_network_event_level_status, ("simulation:control: unit 0x%08x detaching player 0x%08x", unit_index, unit->unit.player_index));

	player_died(unit->unit.player_index);
}

bool simulation_request_actor_create(long unit_index, long simulation_actor_index)
{
	c_simulation_world *world = simulation_get_world();
	unit_datum *unit = unit_get(unit_index);
	bool success = false;

	match_assert(THIS_FILE, 2066, game_is_predicted());
	match_assert(THIS_FILE, 2067, unit->unit.simulation_actor_index==NONE);
	match_assert(THIS_FILE, 2068, simulation_actor_index>=0 && simulation_actor_index<k_network_maximum_actors_per_simulation);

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

		match_assert(THIS_FILE, 2088, new_actor_index==simulation_actor_index);

		unit->unit.simulation_actor_index = new_actor_index;
		unit_set_actively_controlled(unit_index, true);

		NETWORK_EVENT(_network_event_level_status, ("simulation:control: unit 0x%08x created new actor %d", unit_index, new_actor_index));

		success = true;
	}

	return success;
}

void simulation_request_actor_delete(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 2109, game_is_predicted());
	match_assert(THIS_FILE, 2110, unit->unit.simulation_actor_index!=NONE);

	simulation_action_actor_died(unit_index);
}

void simulation_update_object_interpolation(long object_index)
{
	object_datum *object = NULL;

	match_assert(THIS_FILE, 2126, object_index != NONE);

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
			match_assert(THIS_FILE, 2145, interpolation_data_exists);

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

	match_assert(THIS_FILE, 2181, object_index != NONE);

	if (object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit))
	{
		s_simulation_object_interploation_data interpolation_data = {0};
		bool interpolation_data_exists = simulation_object_get_interpolation_data(object_index, &interpolation_data);

		match_assert(THIS_FILE, 2190, interpolation_data_exists);

		object->object.simulation_flags.set(_object_simulation_requires_interpolation_bit, false);
		interpolation_data.flags = 0;
		simulation_object_set_interpolation_data(object_index, &interpolation_data);
	}
}

void simulation_set_object_position_for_interpolation(long object_index, real_point3d const *position)
{
	s_simulation_object_interploation_data interpolation_data = {0};

	match_assert(THIS_FILE, 2206, object_index != NONE);
	match_assert(THIS_FILE, 2207, position);

	if (k_simulation_object_interpolation_enabled && simulation_object_get_interpolation_data(object_index, &interpolation_data))
	{
		object_datum *object = object_get(object_index);

		match_assert(THIS_FILE, 2214, object->object.parent_object_index == NONE);

		object->object.simulation_flags.set(_object_simulation_requires_interpolation_bit, true);
		SET_BIT(interpolation_data.flags, _simulation_object_interpolation_relative_position_valid_bit, true);
		interpolation_data.relative_position = *position;
		simulation_object_set_interpolation_data(object_index, &interpolation_data);
	}
}

void simulation_set_object_orientation_for_interpolation(long object_index, real_vector3d const *forward, real_vector3d const *up)
{
	s_simulation_object_interploation_data interpolation_data = {0};

	match_assert(THIS_FILE, 2232, object_index != NONE);
	match_assert(THIS_FILE, 2233, forward);
	match_assert(THIS_FILE, 2234, up);

	if (k_simulation_object_interpolation_enabled && simulation_object_get_interpolation_data(object_index, &interpolation_data))
	{
		object_datum *object = object_get(object_index);

		match_assert(THIS_FILE, 2241, object->object.parent_object_index == NONE);

		object->object.simulation_flags.set(_object_simulation_requires_interpolation_bit, true);
		SET_BIT(interpolation_data.flags, _simulation_object_interpolation_orientation_valid_bit, true);
		interpolation_data.forward = *forward;
		interpolation_data.up = *up;
		simulation_object_set_interpolation_data(object_index, &interpolation_data);
	}
}

bool simulation_get_object_interpolation_matrix(long object_index, real_matrix4x3 *in_interpolation_delta)
{
	bool object_has_simulation_interpolation_matrix = false;

	match_assert(THIS_FILE, 2257, in_interpolation_delta);

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		if (object->object.simulation_entity_index != NONE && object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit))
		{
			bool position_exists = false;
			bool orientation_exists = false;

			object_has_simulation_interpolation_matrix = true;

			if (simulation_get_object_interpolated_position(object_index, &in_interpolation_delta->position))
			{
				position_exists = true;
			}
			if (simulation_get_object_interpolated_orientation(object_index, &in_interpolation_delta->forward, &in_interpolation_delta->up))
			{
				cross_product3d(&in_interpolation_delta->up, &in_interpolation_delta->forward, &in_interpolation_delta->left);
				orientation_exists = true;
			}
		}
	}

	return object_has_simulation_interpolation_matrix;
}

static bool simulation_object_get_interpolation_data(long object_index, s_simulation_object_interploation_data *interpolation_data_out)
{
	bool interpolation_data_exists = false;
	c_simulation_world *world = simulation_get_world();

	match_assert(THIS_FILE, 2293, object_index != NONE);
	match_assert(THIS_FILE, 2294, interpolation_data_out);

	if (world->is_distributed())
	{
		object_datum *object = object_get(object_index);

		if (object->object.simulation_entity_index != NONE)
		{
			c_simulation_entity_database *entity_database = world->get_entity_database();
			c_simulation_type_collection *type_collection = simulation_get_type_collection();
			s_simulation_entity *entity = entity_database->entity_get(object->object.simulation_entity_index);

			if (entity->exists_in_gameworld)
			{
				c_simulation_object_entity_definition *entity_definition = (c_simulation_object_entity_definition *)type_collection->get_entity_definition(entity->entity_type);

				if (entity_definition->get_object_interpolation_data(entity->state_data_size, entity->state_data, interpolation_data_out))
				{
					interpolation_data_exists = true;

					if (interpolation_data_out->flags != 0)
					{
						match_assert(THIS_FILE, 2319, object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit));
					}
				}
			}
		}
	}

	return interpolation_data_exists;
}

bool simulation_get_object_interpolated_position(long object_index, real_point3d *position_out)
{
	bool success = false;
	object_datum *object = NULL;

	match_assert(THIS_FILE, 2336, object_index != NONE);
	match_assert(THIS_FILE, 2337, position_out);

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

	match_assert(THIS_FILE, 2366, object_index != NONE);
	match_assert(THIS_FILE, 2367, forward_out);
	match_assert(THIS_FILE, 2368, up_out);

	object = object_get(object_index);
	if (k_simulation_object_interpolation_enabled && object->object.parent_object_index == NONE && object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit))
	{
		s_simulation_object_interploation_data interpolation_data = {0};

		if (simulation_object_get_interpolation_data(object_index, &interpolation_data) && TEST_BIT(interpolation_data.flags, _simulation_object_interpolation_orientation_valid_bit))
		{
			match_assert_valid_real_vector3d_axes2(THIS_FILE, 2381, &interpolation_data.forward, &interpolation_data.up);

			*forward_out = interpolation_data.forward;
			*up_out = interpolation_data.up;
			success = true;
		}
	}

	return success;
}

static void simulation_object_set_interpolation_data(long object_index, s_simulation_object_interploation_data const *interpolation_data)
{
	c_simulation_world *world = simulation_get_world();

	match_assert(THIS_FILE, 2400, object_index != NONE);
	match_assert(THIS_FILE, 2401, interpolation_data);

	if (world->is_distributed())
	{
		object_datum *object = object_get(object_index);

		if (object->object.simulation_entity_index != NONE)
		{
			c_simulation_entity_database *entity_database = world->get_entity_database();
			c_simulation_type_collection *type_collection = simulation_get_type_collection();
			s_simulation_entity *entity = entity_database->entity_get(object->object.simulation_entity_index);

			if (entity->exists_in_gameworld)
			{
				c_simulation_object_entity_definition *entity_definition = (c_simulation_object_entity_definition *)type_collection->get_entity_definition(entity->entity_type);

				if (interpolation_data->flags != 0)
				{
					match_assert(THIS_FILE, 2421, object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit));
				}

				entity_definition->set_object_interpolation_data(entity->state_data_size, entity->state_data, interpolation_data);
			}
		}
	}
}

static void simulation_update_object_interpolated_position(long object_index, s_simulation_object_interploation_data *interpolation_data)
{
	match_assert(THIS_FILE, 2436, object_index != NONE);
	match_assert(THIS_FILE, 2437, interpolation_data);
	match_assert(THIS_FILE, 2438, TEST_BIT(interpolation_data->flags, _simulation_object_interpolation_relative_position_valid_bit));

	if (k_simulation_object_interpolation_enabled)
	{
		object_datum *object = object_get(object_index);
		real delta_magnitude = 0.0f;

		match_assert(THIS_FILE, 2446, object->object.parent_object_index == NONE);
		match_assert(THIS_FILE, 2447, object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit));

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

static void simulation_update_object_interpolated_orientation(long object_index, s_simulation_object_interploation_data *interpolation_data)
{
	match_assert(THIS_FILE, 2471, object_index != NONE);
	match_assert(THIS_FILE, 2472, interpolation_data);
	match_assert(THIS_FILE, 2473, TEST_BIT(interpolation_data->flags, _simulation_object_interpolation_orientation_valid_bit));

	if (k_simulation_object_interpolation_enabled)
	{
		object_datum *object = object_get(object_index);
		real last_orientation_angle = 0.0f;
		real current_orientation_angle = 0.0f;
		real angle_delta = 0.0f;

		match_assert(THIS_FILE, 2488, object->object.parent_object_index == NONE);
		match_assert(THIS_FILE, 2489, object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit));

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
