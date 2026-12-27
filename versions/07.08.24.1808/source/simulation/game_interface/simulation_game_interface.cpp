/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/aim_assist.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/motion_sensor.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "networking/network_configuration.h"
#include "networking/replication/replication_encoding.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_damage.h"
#include "simulation/game_interface/simulation_game_device_machines.h"
#include "simulation/game_interface/simulation_game_engine_ctf.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_engine_juggernaut.h"
#include "simulation/game_interface/simulation_game_engine_king.h"
#include "simulation/game_interface/simulation_game_engine_oddball.h"
#include "simulation/game_interface/simulation_game_engine_player.h"
#include "simulation/game_interface/simulation_game_engine_slayer.h"
#include "simulation/game_interface/simulation_game_engine_territories.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_generics.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_items.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_projectiles.h"
#include "simulation/game_interface/simulation_game_statborg.h"
#include "simulation/game_interface/simulation_game_turrets.h"
#include "simulation/game_interface/simulation_game_units.h"
#include "simulation/game_interface/simulation_game_vehicles.h"
#include "simulation/game_interface/simulation_game_weapons.h"
#include "simulation/simulation.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_world.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_control.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\simulation\\game_interface\\simulation_game_interface.cpp"

/* ---------- prototypes */

static void simulation_game_build_predicted_weapon(long unit_index, s_aim_assist_targeting_result const *aim_assist_targeting, s_player_motion *motion);

static void get_ultimate_parent_weapon_indicies(long unit_index, long *weapon_indices);
static void get_ultimate_parent_weapon_control_weapon_indicies(long unit_index, long *weapon_indices);

/* ---------- public code */

void simulation_game_register_types(
	c_simulation_type_collection *type_collection,
	long *entity_type_count,
	long *event_type_count)
{
	match_assert(THIS_FILE, 56, entity_type_count);
	match_assert(THIS_FILE, 57, event_type_count);

	type_collection->register_entity_definition(_simulation_entity_type_slayer_engine_globals, &g_simulation_slayer_engine_globals_definition);
	type_collection->register_entity_definition(_simulation_entity_type_ctf_engine_globals, &g_simulation_ctf_engine_globals_definition);
	type_collection->register_entity_definition(_simulation_entity_type_oddball_engine_globals, &g_simulation_oddball_engine_globals_definition);
	type_collection->register_entity_definition(_simulation_entity_type_king_engine_globals, &g_simulation_king_engine_globals_definition);
	type_collection->register_entity_definition(_simulation_entity_type_territories_engine_globals, &g_simulation_territories_engine_globals_definition);
	type_collection->register_entity_definition(_simulation_entity_type_juggernaut_engine_globals, &g_simulation_juggernaut_engine_globals_definition);
	type_collection->register_entity_definition(_simulation_entity_type_game_engine_player, &g_simulation_game_engine_player_entity_definition);
	type_collection->register_entity_definition(_simulation_entity_type_game_statborg, &g_simulation_game_statborg_entity_definition);
	type_collection->register_entity_definition(_simulation_entity_type_breakable_surface_group, &g_simulation_breakable_surface_group_entity_definition);
	type_collection->register_entity_definition(_simulation_entity_type_unit, &g_simulation_unit_entity_definition);
	type_collection->register_entity_definition(_simulation_entity_type_item, &g_simulation_item_entity_definition);
	type_collection->register_entity_definition(_simulation_entity_type_generic, &g_simulation_generic_entity_definition);
	type_collection->register_entity_definition(_simulation_entity_type_vehicle, &g_simulation_vehicle_entity_definition);
	type_collection->register_entity_definition(_simulation_entity_type_projectile, &g_simulation_projectile_entity_definition);
	type_collection->register_entity_definition(_simulation_entity_type_weapon, &g_simulation_weapon_entity_definition);
	type_collection->register_entity_definition(_simulation_entity_type_parented_vehicle, &g_simulation_turret_entity_definition);
	type_collection->register_entity_definition(_simulation_entity_type_device, &g_simulation_device_entity_definition);

	type_collection->register_event_definition(_simulation_event_type_damage_aftermath, &g_simulation_damage_aftermath_event_definition);
	type_collection->register_event_definition(_simulation_event_type_damage_section_response, &g_simulation_damage_section_response_event_definition);
	type_collection->register_event_definition(_simulation_event_type_projectile_attached, &g_simulation_projectile_attached_event_definition);
	type_collection->register_event_definition(_simulation_event_type_projectile_effect, &g_simulation_projectile_effect_event_definition);
	type_collection->register_event_definition(_simulation_event_type_projectile_impact_effect, &g_simulation_projectile_impact_effect_event_definition);
	type_collection->register_event_definition(_simulation_event_type_projectile_object_impact_effect, &g_simulation_projectile_object_impact_effect_event_definition);
	type_collection->register_event_definition(_simulation_event_type_game_engine, &g_simulation_game_engine_event_definition);
	type_collection->register_event_definition(_simulation_event_type_unit_board_vehicle, &g_simulation_unit_board_vehicle_event_definition);
	type_collection->register_event_definition(_simulation_event_type_unit_pickup, &g_simulation_unit_pickup_event_definition);
	type_collection->register_event_definition(_simulation_event_type_breakable_surface_damage, &g_simulation_breakable_surface_damage_event_definition);
	type_collection->register_event_definition(_simulation_event_type_weapon_effect, &g_simulation_weapon_effect_event_definition);
	type_collection->register_event_definition(_simulation_event_type_unit_exit_vehicle, &g_simulation_unit_exit_vehicle_event_definition);
	type_collection->register_event_definition(_simulation_event_type_weapon_fire, &g_simulation_weapon_fire_event_definition);
	type_collection->register_event_definition(_simulation_event_type_weapon_reload, &g_simulation_weapon_reload_event_definition);
	type_collection->register_event_definition(_simulation_event_type_unit_grenade_initiate, &g_simulation_unit_grenade_initiate_event_definition);
	type_collection->register_event_definition(_simulation_event_type_unit_melee_initiate, &g_simulation_unit_melee_initiate_event_definition);
	type_collection->register_event_definition(_simulation_event_type_weapon_pickup, &g_simulation_weapon_pickup_event_definition);
	type_collection->register_event_definition(_simulation_event_type_weapon_put_away, &g_simulation_weapon_put_away_event_definition);
	type_collection->register_event_definition(_simulation_event_type_weapon_drop, &g_simulation_weapon_drop_event_definition);
	type_collection->register_event_definition(_simulation_event_type_vehicle_flip, &g_simulation_vehicle_flip_event_definition);
	type_collection->register_event_definition(_simulation_event_type_vehicle_trick, &g_simulation_vehicle_trick_event_definition);
	type_collection->register_event_definition(_simulation_event_type_device_touch, &g_simulation_device_touch_event_definition);
	type_collection->register_event_definition(_simulation_event_type_unit_grenade_release, &g_simulation_unit_grenade_release_event_definition);
	type_collection->register_event_definition(_simulation_event_type_unit_melee_damage, &g_simulation_unit_melee_damage_event_definition);
	type_collection->register_event_definition(_simulation_event_type_unit_enter_vehicle, &g_simulation_unit_enter_vehicle_event_definition);
	type_collection->register_event_definition(_simulation_event_type_game_engine_request_boot_player, &g_simulation_game_engine_request_boot_player_event_definition);

	*entity_type_count = k_simulation_entity_type_count;
	*event_type_count = k_simulation_event_type_count;
}

void simulation_game_build_motion_data_from_action(
	player_action const *action,
	long unit_index,
	s_player_motion *motion)
{
	match_assert(THIS_FILE, 131, action);
	match_assert(THIS_FILE, 132, motion);
	match_assert(THIS_FILE, 133, player_action_valid(action));

	csmemset(motion, 0, sizeof(*motion));

	motion->desired_facing_angles = action->desired_facing_angles;
	motion->throttle = action->throttle;

	SET_BIT(motion->motion_flags, _player_motion_crouch_bit, TEST_BIT(action->control_flags, _unit_control_crouch_modifier_bit));
	SET_BIT(motion->motion_flags, _player_motion_jump_bit, TEST_BIT(action->control_flags, _unit_control_jump_bit));
	SET_BIT(motion->motion_flags, _player_motion_boost_bit, TEST_BIT(action->control_flags, _unit_control_boost_bit));
	SET_BIT(motion->motion_flags, _player_motion_e_brake_bit, TEST_BIT(action->control_flags, _unit_control_e_brake_bit));

	if (unit_index != NONE)
	{
		unit_datum const *unit = unit_get(unit_index);
		motion->weapon_set = unit->unit.current_weapon_set;
		motion->zoom_level = unit->unit.current_zoom_level;
		motion->player_velocity_exceeds_motion_sensor_threshold = motion_sensor_object_velocity_exceeds_threshold(unit_index);
	}
	else
	{
		motion->weapon_set.set_identifier = NONE;
		motion->weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
		motion->weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
		motion->zoom_level = NONE;
	}

	if (action->desired_weapon_set.set_identifier == motion->weapon_set.set_identifier)
	{
		motion->weapon_set = action->desired_weapon_set;
	}

	if (action->desired_zoom_level != NONE)
	{
		motion->zoom_level = action->desired_zoom_level;
	}

	if (motion->weapon_set.weapon_indices[_unit_weapon_set_primary] != NONE && motion->weapon_set.weapon_indices[_unit_weapon_set_primary] == motion->weapon_set.weapon_indices[_unit_weapon_set_secondary])
	{
		motion->weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
	}

	simulation_game_build_predicted_weapon(unit_index, &action->aim_assist_data, motion);

	match_assert(THIS_FILE, 179, player_motion_valid(motion));
}

void simulation_game_build_motion_data_from_control(
	unit_control_data const *control,
	long unit_index,
	s_player_motion *motion)
{
	unit_datum const *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 192, control);
	match_assert(THIS_FILE, 193, motion);

	unit_control_verify(control);

	csmemset(motion, 0, sizeof(*motion));

	euler_angles2d_from_vector3d(&motion->desired_facing_angles, &control->aiming_vector);

	if (motion->desired_facing_angles.yaw < 0.0f)
	{
		motion->desired_facing_angles.yaw += 2.0f * _pi;
	}

	motion->throttle = *(real_vector2d const *)&control->throttle;

	SET_BIT(motion->motion_flags, _player_motion_crouch_bit, TEST_BIT(control->control_flags, _unit_control_crouch_modifier_bit));
	SET_BIT(motion->motion_flags, _player_motion_jump_bit, TEST_BIT(control->control_flags, _unit_control_jump_bit));
	SET_BIT(motion->motion_flags, _player_motion_boost_bit, TEST_BIT(control->control_flags, _unit_control_boost_bit));
	SET_BIT(motion->motion_flags, _player_motion_e_brake_bit, TEST_BIT(control->control_flags, _unit_control_e_brake_bit));

	motion->weapon_set = unit->unit.current_weapon_set;

	if (control->weapon_set.set_identifier == motion->weapon_set.set_identifier)
	{
		motion->weapon_set = control->weapon_set;
	}

	motion->zoom_level = control->zoom_level;

	simulation_game_build_predicted_weapon(unit_index, (s_aim_assist_targeting_result const *)control->aim_assist_data, motion);

	match_assert(THIS_FILE, 222, player_motion_valid(motion));
}

void simulation_game_reconstruct_simulated_action(
	s_player_motion const *motion,
	player_action *action)
{
	match_assert(THIS_FILE, 232, motion);
	match_assert(THIS_FILE, 233, action);
	match_assert(THIS_FILE, 235, player_motion_valid(motion));

	player_action_clear(action);

	action->desired_facing_angles = motion->desired_facing_angles;
	action->throttle = motion->throttle;

	SET_BIT(action->control_flags, _unit_control_crouch_modifier_bit, TEST_BIT(motion->motion_flags, _player_motion_crouch_bit));
	SET_BIT(action->control_flags, _unit_control_jump_bit, TEST_BIT(motion->motion_flags, _player_motion_jump_bit));
	SET_BIT(action->control_flags, _unit_control_boost_bit, TEST_BIT(motion->motion_flags, _player_motion_boost_bit));
	SET_BIT(action->control_flags, _unit_control_e_brake_bit, TEST_BIT(motion->motion_flags, _player_motion_e_brake_bit));

	action->desired_weapon_set = motion->weapon_set;
	action->desired_zoom_level = motion->zoom_level;

	SET_BIT(action->control_flags, _unit_control_primary_weapon_predicted_primary_trigger_bit, motion->predicted_weapon_fire[_unit_weapon_set_primary][_weapon_trigger_primary]);
	SET_BIT(action->control_flags, _unit_control_primary_weapon_predicted_secondary_trigger_bit, motion->predicted_weapon_fire[_unit_weapon_set_primary][_weapon_trigger_secondary]);
	SET_BIT(action->control_flags, _unit_control_secondary_weapon_predicted_primary_trigger_bit, motion->predicted_weapon_fire[_unit_weapon_set_secondary][_weapon_trigger_primary]);
	SET_BIT(action->control_flags, _unit_control_secondary_weapon_predicted_secondary_trigger_bit, motion->predicted_weapon_fire[_unit_weapon_set_secondary][_weapon_trigger_secondary]);

	simulation_game_reconstruct_predicted_aim_assist(&motion->predicted_aim_assist, &action->aim_assist_data);

	SET_BIT_64(action->control_flags, _unit_control_primary_weapon_empty_click_bit, motion->weapon_fire_empty[_unit_weapon_set_primary]);
	SET_BIT_64(action->control_flags, _unit_control_secondary_weapon_empty_click_bit, motion->weapon_fire_empty[_unit_weapon_set_secondary]);

	action->player_velocity_exceeds_motion_sensor_threshold = motion->player_velocity_exceeds_motion_sensor_threshold;

	match_assert(THIS_FILE, 265, player_action_valid(action));
}

void simulation_game_reconstruct_simulated_control(
	s_player_motion const *motion,
	unit_control_data *control)
{
	match_assert(THIS_FILE, 275, motion);
	match_assert(THIS_FILE, 276, control);
	match_assert(THIS_FILE, 278, player_motion_valid(motion));

	unit_control_clear(control);

	vector3d_from_euler_angles2d(&control->aiming_vector, &motion->desired_facing_angles);
	control->facing_vector = control->aiming_vector;
	control->looking_vector = control->aiming_vector;

	*(real_vector2d *)&control->throttle = motion->throttle;
	control->throttle.k = 0.0f;

	SET_BIT(control->control_flags, _unit_control_crouch_modifier_bit, TEST_BIT(motion->motion_flags, _player_motion_crouch_bit));
	SET_BIT(control->control_flags, _unit_control_jump_bit, TEST_BIT(motion->motion_flags, _player_motion_jump_bit));
	SET_BIT(control->control_flags, _unit_control_boost_bit, TEST_BIT(motion->motion_flags, _player_motion_boost_bit));
	SET_BIT(control->control_flags, _unit_control_e_brake_bit, TEST_BIT(motion->motion_flags, _player_motion_e_brake_bit));

	control->weapon_set = motion->weapon_set;
	control->zoom_level = motion->zoom_level;

	SET_BIT(control->control_flags, _unit_control_primary_weapon_predicted_primary_trigger_bit, motion->predicted_weapon_fire[_unit_weapon_set_primary][_weapon_trigger_primary]);
	SET_BIT(control->control_flags, _unit_control_primary_weapon_predicted_secondary_trigger_bit, motion->predicted_weapon_fire[_unit_weapon_set_primary][_weapon_trigger_secondary]);
	SET_BIT(control->control_flags, _unit_control_secondary_weapon_predicted_primary_trigger_bit, motion->predicted_weapon_fire[_unit_weapon_set_secondary][_weapon_trigger_primary]);
	SET_BIT(control->control_flags, _unit_control_secondary_weapon_predicted_secondary_trigger_bit, motion->predicted_weapon_fire[_unit_weapon_set_secondary][_weapon_trigger_secondary]);

	simulation_game_reconstruct_predicted_aim_assist(&motion->predicted_aim_assist, (s_aim_assist_targeting_result *)control->aim_assist_data);

	unit_control_verify(control);
}

bool simulation_game_build_player_prediction(
	long player_index,
	s_player_prediction *player_prediction)
{
	player_datum const *player = player_get(player_index);
	long predicted_object_index = NONE;
	bool success = false;

	match_assert(THIS_FILE, 321, player_prediction);

	if (player->unit_index != NONE)
	{
		unit_datum const *unit = unit_get(player->unit_index);

		if (unit->object.parent_object_index != NONE)
		{
			object_datum const *parent_object = object_get(unit->object.parent_object_index);

			if (TEST_BIT(_object_mask_unit, parent_object->object.object_identifier.get_type()) && player->unit_index == ((unit_datum const *)parent_object)->unit.motion_control_unit_index)
			{
				predicted_object_index = unit->object.parent_object_index;
			}
		}
		else
		{
			predicted_object_index = player->unit_index;
		}
	}

	if (predicted_object_index != NONE)
	{
		long predicted_entity_index = simulation_object_get_predictive_entity(predicted_object_index);

		if (predicted_entity_index != NONE)
		{
			csmemset(player_prediction, 0, sizeof(*player_prediction));

			player_prediction->predicted_entity_index = predicted_entity_index;
			object_get_origin(predicted_object_index, &player_prediction->position);
			object_get_orientation(predicted_object_index, &player_prediction->forward, &player_prediction->up);
			object_get_velocities(predicted_object_index, &player_prediction->translational_velocity, &player_prediction->angular_velocity);

			match_assert(THIS_FILE, 359, player_prediction_valid(player_prediction));

			success = true;
		}
	}

	return success;
}

void simulation_game_process_player_prediction(
	long player_index,
	s_player_prediction const *player_prediction)
{
	match_assert(THIS_FILE, 374, player_prediction);
	match_assert(THIS_FILE, 375, player_prediction_valid(player_prediction));

	long predicted_object_index = simulation_object_get_replicated_object_from_entity(player_prediction->predicted_entity_index);

	if (predicted_object_index != NONE)
	{
		object_datum const *object = object_get(predicted_object_index);
		bool apply_prediction = false;

		if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
		{
			unit_datum const *unit = (unit_datum const *)object;

			if (unit->unit.player_index == player_index && !unit->object.damage_flags.test(_object_dead_bit))
			{
				apply_prediction = true;
			}
			else if (unit->unit.motion_control_unit_index != NONE)
			{
				unit_datum const *driver_unit = unit_get(unit->unit.motion_control_unit_index);

				if (driver_unit->unit.player_index == player_index)
				{
					apply_prediction = true;
				}
			}
		}

		apply_prediction = apply_prediction && object->object.parent_object_index == NONE;

		if (apply_prediction)
		{
			simulation_action_apply_predicted_object(predicted_object_index, &player_prediction->position, &player_prediction->forward, &player_prediction->up, &player_prediction->translational_velocity, &player_prediction->angular_velocity);
		}
	}
}

void simulation_game_calculate_control_relevance(
	long unit_index,
	s_simulation_view_telemetry_data const *telemetry_data,
	real *relevance,
	long *transmission_period)
{
	s_simulation_control_relevance const *simulation_control_relevance = &g_network_configuration.simulation.control_relevance;
	real_point3d unit_position;

	match_assert(THIS_FILE, 435, relevance);
	match_assert(THIS_FILE, 436, transmission_period);

	object_get_origin(unit_index, &unit_position);

	*relevance = simulation_calculate_position_relevance(&unit_position, simulation_control_relevance->zero_relevance_distance, telemetry_data);
	*transmission_period = simulation_calculate_transmission_period(*relevance, simulation_control_relevance->max_relevance, simulation_control_relevance->min_relevance, simulation_control_relevance->min_period, simulation_control_relevance->max_period);
}

void simulation_game_build_predicted_aim_assist(
	s_aim_assist_targeting_result const *aim_assist_targeting,
	s_player_predicted_aim_assist *predicted_aim_assist)
{
	c_simulation_world *world = simulation_get_world();

	match_assert(THIS_FILE, 454, aim_assist_targeting);
	match_assert(THIS_FILE, 455, predicted_aim_assist);
	match_assert(THIS_FILE, 456, world);
	match_assert(THIS_FILE, 457, world->is_distributed());

	if (!g_simulation_disable_replicated_aim_assist &&
		(aim_assist_targeting->primary_autoaim_level > 0.0f || aim_assist_targeting->secondary_autoaim_level > 0.0f) &&
		aim_assist_targeting->object_index != NONE &&
		object_try_and_get_and_verify_type(aim_assist_targeting->object_index, _object_mask_all))
	{
		long entity_index;

		if (world->is_authority())
		{
			entity_index = simulation_object_get_authoritative_entity(aim_assist_targeting->object_index);
		}
		else
		{
			entity_index = simulation_object_get_predictive_entity(aim_assist_targeting->object_index);
		}

		if (entity_index != NONE)
		{
			predicted_aim_assist->entity_index = entity_index;
			predicted_aim_assist->model_target_index = aim_assist_targeting->model_target_index;
			predicted_aim_assist->primary_autoaim_level = aim_assist_targeting->primary_autoaim_level;
			predicted_aim_assist->secondary_autoaim_level = aim_assist_targeting->secondary_autoaim_level;
		}
	}
}

void simulation_game_reconstruct_predicted_aim_assist(
	s_player_predicted_aim_assist const *predicted_aim_assist,
	s_aim_assist_targeting_result *aim_assist_targeting)
{
	match_assert(THIS_FILE, 503, predicted_aim_assist);
	match_assert(THIS_FILE, 504, aim_assist_targeting);

#ifdef DEBUG
	c_simulation_world *world = simulation_get_world();

	match_assert(THIS_FILE, 511, world);
	match_assert(THIS_FILE, 512, world->is_distributed());
#endif

	if (!g_simulation_disable_replicated_aim_assist &&
		(predicted_aim_assist->primary_autoaim_level > 0.0f || predicted_aim_assist->secondary_autoaim_level > 0.0f) &&
		predicted_aim_assist->entity_index != NONE)
	{
		long aim_assist_object_index = simulation_object_get_replicated_object_from_entity(predicted_aim_assist->entity_index);

		if (aim_assist_object_index != NONE)
		{
			aim_assist_targeting->object_index = aim_assist_object_index;
			aim_assist_targeting->model_target_index = predicted_aim_assist->model_target_index;
			aim_assist_targeting->primary_autoaim_level = predicted_aim_assist->primary_autoaim_level;
			aim_assist_targeting->secondary_autoaim_level = predicted_aim_assist->secondary_autoaim_level;
		}
	}
}

/* ---------- private code */

static void get_ultimate_parent_weapon_indicies(
	long unit_index,
	long *weapon_indices)
{
	long ultimate_parent_object_index = object_get_ultimate_parent(unit_index);

	match_assert(THIS_FILE, 549, unit_index != NONE);

	if (ultimate_parent_object_index != NONE)
	{
		object_datum const *ultimate_parent_object = object_get(ultimate_parent_object_index);

		if (TEST_BIT(_object_mask_unit, ultimate_parent_object->object.object_identifier.get_type()))
		{
			unit_datum const *ultimate_parent_unit = unit_get(ultimate_parent_object_index);

			if (ultimate_parent_unit->unit.weapon_control_unit_index == unit_index)
			{
				weapon_indices[_unit_weapon_set_primary] = unit_get_current_primary_weapon(ultimate_parent_object_index);
				weapon_indices[_unit_weapon_set_secondary] = unit_get_current_secondary_weapon(ultimate_parent_object_index);
			}
		}
	}
}

static void get_ultimate_parent_weapon_control_weapon_indicies(
	long unit_index,
	long *weapon_indices)
{
	long ultimate_parent_object_index = object_get_ultimate_parent(unit_index);

	if (ultimate_parent_object_index != NONE)
	{
		object_datum const *ultimate_parent_object = object_get(ultimate_parent_object_index);
		long current_child_object_index = ultimate_parent_object->object.first_child_object_index;

		while (current_child_object_index != NONE)
		{
			object_datum const *current_child_object = object_get(current_child_object_index);

			if (TEST_BIT(_object_mask_unit, current_child_object->object.object_identifier.get_type()))
			{
				unit_datum const *current_child_unit = unit_get(current_child_object_index);

				if (current_child_unit->unit.weapon_control_unit_index != NONE)
				{
					long weapon_control_unit_index = unit_get_ultimate_weapon_control_unit_index(current_child_object_index);

					if (weapon_control_unit_index == unit_index)
					{
						if (weapon_indices[_unit_weapon_set_primary] == NONE)
						{
							weapon_indices[_unit_weapon_set_primary] = unit_get_current_primary_weapon(current_child_object_index);
						}

						if (weapon_indices[_unit_weapon_set_secondary] == NONE)
						{
							weapon_indices[_unit_weapon_set_secondary] = unit_get_current_secondary_weapon(current_child_object_index);
						}
					}
				}
			}

			current_child_object_index = current_child_object->object.next_object_index;
		}
	}
}

static void simulation_game_build_predicted_weapon(
	long unit_index,
	s_aim_assist_targeting_result const *aim_assist_targeting,
	s_player_motion *motion)
{
	match_assert(THIS_FILE, 620, aim_assist_targeting);
	match_assert(THIS_FILE, 621, motion);

	motion->predicted_aim_assist.entity_index = NONE;
	motion->predicted_aim_assist.model_target_index = NONE;
	motion->predicted_aim_assist.primary_autoaim_level = 0.0f;
	motion->predicted_aim_assist.secondary_autoaim_level = 0.0f;
	motion->predicted_weapon_fire[_unit_weapon_set_primary][_weapon_trigger_primary] = false;
	motion->predicted_weapon_fire[_unit_weapon_set_primary][_weapon_trigger_secondary] = false;
	motion->predicted_weapon_fire[_unit_weapon_set_secondary][_weapon_trigger_primary] = false;
	motion->predicted_weapon_fire[_unit_weapon_set_secondary][_weapon_trigger_secondary] = false;
	motion->weapon_fire_empty[_unit_weapon_set_primary] = false;
	motion->weapon_fire_empty[_unit_weapon_set_secondary] = false;
	motion->predicted_aim_assist_valid = false;

	if (unit_index != NONE)
	{
		long weapon_indices[k_unit_weapon_set_count];

		weapon_indices[_unit_weapon_set_primary] = unit_get_current_primary_weapon(unit_index);
		weapon_indices[_unit_weapon_set_secondary] = unit_get_current_secondary_weapon(unit_index);

		if (weapon_indices[_unit_weapon_set_primary] == NONE && weapon_indices[_unit_weapon_set_secondary] == NONE)
		{
			get_ultimate_parent_weapon_indicies(unit_index, weapon_indices);

			if (weapon_indices[_unit_weapon_set_primary] == NONE && weapon_indices[_unit_weapon_set_secondary] == NONE)
			{
				get_ultimate_parent_weapon_control_weapon_indicies(unit_index, weapon_indices);
			}
		}

		for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
		{
			if (weapon_indices[weapon_set_index] != NONE)
			{
				weapon_datum *weapon = weapon_get(weapon_indices[weapon_set_index]);
				struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

				match_assert(THIS_FILE, 666, weapon_definition);

				if (weapon_definition->weapon.triggers.count > 0)
				{
					for (long trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
					{
						weapon_trigger *trigger = &weapon->weapon.triggers[trigger_index];
						weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.triggers, trigger_index, weapon_trigger_definition);
						long barrel_index = trigger_definition->primary_barrel_index;

						if (IN_RANGE(barrel_index, 0, weapon_definition->weapon.barrels.count - 1))
						{
							weapon_datum *firing_weapon = weapon_get(weapon_indices[weapon_set_index]);
							weapon_barrel *primary_barrel = &firing_weapon->weapon.barrels[barrel_index];

							if (TEST_BIT(primary_barrel->flags, _weapon_barrel_did_firing_effect_this_burst_bit))
							{
								SET_BIT(primary_barrel->flags, _weapon_barrel_did_firing_effect_this_burst_bit, false);
								motion->weapon_fire_empty[weapon_set_index] = true;
							}
						}

						switch (trigger_definition->trigger_prediction_type)
						{
						case _trigger_prediction_type_spew:
							if (TEST_BIT(trigger->flags, _weapon_trigger_spewing_bit) && trigger_definition->primary_barrel_index != NONE)
							{
								weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.barrels, trigger_definition->primary_barrel_index, weapon_barrel_definition);

								if (barrel_definition->barrel_prediction_type == _barrel_prediction_type_continuous)
								{
									motion->predicted_weapon_fire[weapon_set_index][trigger_index] = true;
									motion->predicted_aim_assist_valid = true;
								}
							}
							break;
						case _trigger_prediction_type_charge:
							if (trigger->state == _trigger_state_charging || trigger->state == _trigger_state_charged)
							{
								motion->predicted_weapon_fire[weapon_set_index][trigger_index] = true;
							}
							break;
						}
					}
				}
			}
		}

		if (motion->predicted_aim_assist_valid)
		{
			simulation_game_build_predicted_aim_assist(aim_assist_targeting, &motion->predicted_aim_assist);
		}
	}
}
