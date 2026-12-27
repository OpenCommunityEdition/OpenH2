#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_interface.cpp"

/* ---------- public code */

void simulation_game_reconstruct_simulated_action(
	s_player_motion const *motion,
	player_action *action)
{
	match_assert(THIS_FILE, 242, motion);
	match_assert(THIS_FILE, 243, action);
	match_assert(THIS_FILE, 245, player_motion_valid(motion));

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

	match_assert(THIS_FILE, 275, player_action_valid(action));
}

void simulation_game_reconstruct_simulated_control(
	s_player_motion const *motion,
	unit_control_data *control)
{
	match_assert(THIS_FILE, 285, motion);
	match_assert(THIS_FILE, 286, control);
	match_assert(THIS_FILE, 288, player_motion_valid(motion));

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

void simulation_game_calculate_control_relevance(
	long unit_index,
	s_simulation_view_telemetry_data const *telemetry_data,
	real *relevance,
	long *transmission_period)
{
	s_simulation_control_relevance const *simulation_control_relevance = &g_network_configuration.simulation.control_relevance;
	real_point3d unit_position;

	match_assert(THIS_FILE, 464, relevance);
	match_assert(THIS_FILE, 465, transmission_period);

	object_get_origin(unit_index, &unit_position);

	*relevance = simulation_calculate_position_relevance(&unit_position, simulation_control_relevance->zero_relevance_distance, telemetry_data);
	*transmission_period = simulation_calculate_transmission_period(*relevance, simulation_control_relevance->max_relevance, simulation_control_relevance->min_relevance, simulation_control_relevance->min_period, simulation_control_relevance->max_period);
}

void simulation_game_reconstruct_predicted_aim_assist(
	s_player_predicted_aim_assist const *predicted_aim_assist,
	s_aim_assist_targeting_result *aim_assist_targeting);

void simulation_game_build_predicted_aim_assist(
	s_aim_assist_targeting_result const *aim_assist_targeting,
	s_player_predicted_aim_assist *predicted_aim_assist)
{
	c_simulation_world *world = simulation_get_world();

	match_assert(THIS_FILE, 483, aim_assist_targeting);
	match_assert(THIS_FILE, 484, predicted_aim_assist);
	match_assert(THIS_FILE, 485, world);
	match_assert(THIS_FILE, 486, world->is_distributed());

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
	match_assert(THIS_FILE, 532, predicted_aim_assist);
	match_assert(THIS_FILE, 533, aim_assist_targeting);

#ifdef DEBUG
	c_simulation_world *world = simulation_get_world();

	match_assert(THIS_FILE, 540, world);
	match_assert(THIS_FILE, 541, world->is_distributed());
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

void simulation_game_resolve_player_prediction(s_player_prediction *player_prediction)
{
	match_assert(THIS_FILE, 381, player_prediction);
	match_assert(THIS_FILE, 382, player_prediction_valid(player_prediction));

	player_prediction->predicted_gamestate_index = simulation_entity_get_gamestate_index(player_prediction->predicted_entity_index);
}

long simulation_gamestate_entity_get_object_index(long gamestate_index);

void simulation_game_process_player_prediction(
	long player_index,
	s_player_prediction const *player_prediction)
{
	match_assert(THIS_FILE, 399, player_index != NONE);
	match_assert(THIS_FILE, 400, player_prediction);
	match_assert(THIS_FILE, 401, player_prediction_valid(player_prediction));

	if (player_prediction->predicted_gamestate_index == NONE)
		return;

	long predicted_object_index = simulation_gamestate_entity_get_object_index(player_prediction->predicted_gamestate_index);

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
