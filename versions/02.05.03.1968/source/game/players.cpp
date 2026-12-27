/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "devices/device_controls.h"
#include "devices/devices.h"
#include "editor/editor_stubs.h"
#include "effects/effects.h"
#include "effects/player_effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_queues_new.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_messaging.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_utilities.h"
#include "items/equipment.h"
#include "items/items.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/main.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "render/old_render_debug.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\players.cpp"

enum
{
	MAXIMUM_NUMBER_OF_PLAYERS = 16,
	MAXIMUM_NUMBER_OF_TEAMS = 16,
	MAXIMUM_WEAPONS_PER_PLAYER = 2
};

/* ---------- types */

struct team_datum
{
	short identifier;
	short pad;
	long unused[15];
};

struct players_global_data
{
	long player_count;
	short players_are_double_speed_duration;
	short player_user_count;
	short player_controller_count;
	long player_user_mapping[k_number_of_users];
	long player_controller_mapping[k_number_of_controllers];
	bool all_dead;
	bool any_dead;
	bool input_inhibited;
	short respawn_failure_reason;
	bool coop_respawn_desired;
	bool coop_respawn_forced;
	long coop_respawn_timer;
	short bsp_switch_trigger_index;
	short bsp_switch_check_recursive_ticks;
	long bsp_switch_player_index;
	unsigned long combined_pvs[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
	unsigned long combined_pvs_local[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
};

/* ---------- prototypes */

static void players_coop_desire_respawn(void);
static void players_coop_update_respawn(void);
static bool is_player_in_trigger(long unit_index, short switch_trigger_index);
static void player_teleport_on_bsp_switch(long player_index, long source_unit_index, real_point3d const *position);
static bool player_teleport_internal(long player_index, long source_unit_index, real_point3d const *position);
static void player_pseudo_kill(long player_index, long source_unit_index);
static void player_set_user(long player_index, long user_index);
static void player_set_controller(long player_index, char controller_index);
static bool player_spawn(long player_index);
static void player_submit_actions(long player_index, long unit_index, player_action *action);
static void player_submit_control(long player_index, long unit_index, player_action *action);
static void player_suppress_control(long player_index, long unit_index);
static void players_compute_combined_pvs(unsigned long *combined_pvs, bool local_only);
static void player_examine_nearby_objects(long player_index);
static void player_examine_nearby_vehicle(long player_index, long vehicle_index);
static void player_examine_nearby_unit(long player_index, long unit_index);
static void player_examine_nearby_device(long player_index, long device_index);
static void player_examine_nearby_item(long player_index, long item_index);
static void player_reset_action_result(long player_index);
static void player_set_action_result(long player_index, short action_result, long action_object_index, short action_seat_index);
static bool player_handle_weapon_swap(long player_index);
static bool player_handle_action(long player_index);
static void player_handle_powerup_equipment(long player_index, long equipment_index);
static void player_over_shield_screen_effect(long player_index);
static void player_active_camo_screen_effect(long player_index);
static void player_health_pack_screen_effect(long player_index);
static void player_update_powerups(long player_index);
static void player_powerup_on(long player_index, short powerup_type);
static void player_powerup_additional(long player_index, short powerup_type);
static void player_powerup_off(long player_index, short powerup_type);

/* ---------- globals */

s_data_array *player_data;
s_data_array *team_data;
players_global_data *players_globals;

bool debug_render_player_teleport;

/* ---------- code */

void players_initialize(void)
{
	player_data = game_state_data_new("players", MAXIMUM_NUMBER_OF_PLAYERS, sizeof(player_datum));
	team_data = game_state_data_new("teams", MAXIMUM_NUMBER_OF_TEAMS, sizeof(team_datum));
	players_globals = (players_global_data *)game_state_malloc("players globals", NULL, sizeof(players_global_data));
	players_globals->player_user_count = 0;
	players_globals->player_controller_count = 0;
	csmemset(players_globals->player_user_mapping, NONE, sizeof(players_globals->player_user_mapping));
	csmemset(players_globals->player_controller_mapping, NONE, sizeof(players_globals->player_controller_mapping));
}

void players_dispose(void)
{
	if (player_data)
	{
		player_data = NULL;
	}

	if (team_data)
	{
		team_data = NULL;
	}

	if (players_globals)
	{
		players_globals = NULL;
	}
}

void players_initialize_for_new_map(void)
{
	csmemset(players_globals, 0, sizeof(players_global_data));
	players_globals->player_user_count = 0;
	players_globals->player_controller_count = 0;
	csmemset(players_globals->player_user_mapping, NONE, sizeof(players_globals->player_user_mapping));
	csmemset(players_globals->player_controller_mapping, NONE, sizeof(players_globals->player_controller_mapping));
	players_globals->bsp_switch_trigger_index = NONE;
	players_globals->respawn_failure_reason = _player_respawn_failure_none;
	data_make_valid(player_data);
	data_make_valid(team_data);
}

void players_dispose_from_old_map(void)
{
	data_make_invalid(player_data);
	data_make_invalid(team_data);
	players_globals->player_count = 0;
}

void players_initialize_for_new_structure_bsp(void)
{
	if (players_globals->bsp_switch_trigger_index != NONE && players_globals->player_count > 1)
	{
		scenario *scenario = global_scenario_get();
		scenario_bsp_switch_trigger_volume *switch_trigger = TAG_BLOCK_GET_ELEMENT(&scenario->bsp_switch_trigger_volumes, players_globals->bsp_switch_trigger_index, scenario_bsp_switch_trigger_volume);
		long good_player_index = NONE;
		long source_unit_index = NONE;
		bool using_safe_flag = false;
		real_point3d good_point;

		if (switch_trigger->safe_flag_index != NONE)
		{
			real offset = 0.0f;

			good_point = TAG_BLOCK_GET_ELEMENT(&scenario->cutscene_flags, switch_trigger->safe_flag_index, scenario_cutscene_flag)->position;

			while (offset < 0.3f && collision_test_point(FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_ignore_invisible_surfaces_bit) | FLAG(_collision_test_structure_bit) | FLAG(_collision_test_objects_scenery_bit), &good_point, NONE))
			{
				good_point.z += 0.05f;
				offset += 0.05f;
			}

			using_safe_flag = offset < 0.3f;
		}

		{
			c_data_iterator<player_datum> iterator;

			iterator.begin(player_data);
			while (iterator.next())
			{
				player_datum *player = iterator.get_datum();

				if (player->unit_index != NONE && is_player_in_trigger(player->unit_index, players_globals->bsp_switch_trigger_index))
				{
					real_point3d biped_good_point;
					real ignored;
					real width;

					biped_get_physics_pill(player->unit_index, &biped_good_point, &ignored, &width);

					if (scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&biped_good_point)) != NONE)
					{
						if (!using_safe_flag)
						{
							good_point = biped_good_point;
						}
						else
						{
							good_point.z += width;
						}

						good_player_index = iterator.get_index();
						source_unit_index = player->unit_index;
						break;
					}
				}
			}
		}

		if (good_player_index != NONE)
		{
			c_data_iterator<player_datum> iterator;

			iterator.begin(player_data);
			while (iterator.next())
			{
				player_datum *player = iterator.get_datum();

				if (player->unit_index != NONE && player->unit_index != source_unit_index)
				{
					player_teleport_on_bsp_switch(iterator.get_index(), source_unit_index, &good_point);
				}
			}
		}
		else
		{
			match_vwarn(THIS_FILE, 324, false, "no safe player in the bsp found to teleport to");
		}

		players_globals->bsp_switch_trigger_index = NONE;
	}

	{
		c_data_iterator<player_datum> iterator;

		iterator.begin(player_data);
		while (iterator.next())
		{
			player_datum *player = iterator.get_datum();

			player->cluster_index = NONE;
		}
	}
}

void players_dispose_from_old_structure_bsp(void)
{
}

long player_new(long machine_index, long machine_user_index, char machine_controller_index, bool local_player, s_player_configuration const *configuration)
{
	long player_index;

	match_assert(THIS_FILE, 361, machine_index>=0 && machine_index<MAXIMUM_NETWORK_MACHINE_COUNT);
	match_assert(THIS_FILE, 362, machine_user_index>=0 && machine_user_index<k_number_of_users);
	match_assert(THIS_FILE, 363, machine_controller_index>=0 && machine_controller_index<k_number_of_controllers);

	player_index = datum_new(player_data);
	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		player->machine_index = (short)machine_index;
		player->machine_user_index = (short)machine_user_index;
		player->controller_index = k_no_controller;
		player->user_index = NONE;
		player->unit_index = NONE;
		player->dead_unit_index = NONE;
		player->failed_teleport_unit_index = NONE;
		player->cluster_index = NONE;
		player->aim_assist_unit_index = NONE;
		player->multiplayer.speed_multiplier = 1.0f;
		player->quit_out_of_game_time = NONE;
		player->quit_out_of_game = false;
		player_reset_action_result(player_index);

		if (configuration)
		{
			csmemcpy(player->name, configuration->name, sizeof(player->name));
			player->primary_color_index = configuration->primary_color_index;
			player->team_index = configuration->team_index;
		}
		else
		{
			player->team_index = _campaign_team_player;
		}

		if (local_player)
		{
			player_set_user(player_index, machine_user_index);
			player_set_controller(player_index, machine_controller_index);
		}

		players_globals->player_count++;
	}

	return player_index;
}

long player_get_by_machine(long machine_index, long machine_user_index)
{
	c_data_iterator<player_datum> iterator;
	long player_index = NONE;

	iterator.begin(player_data);
	while (iterator.next())
	{
		player_datum *player = iterator.get_datum();

		if (player->machine_index == machine_index && player->machine_user_index == machine_user_index)
		{
			player_index = iterator.get_index();
			break;
		}
	}

	return player_index;
}

void player_delete(long player_index)
{
	match_assert(THIS_FILE, 437, players_globals->player_count > 0);
	datum_delete(player_data, player_index);
	players_globals->player_count--;
}

long players_count(void)
{
	return players_globals->player_count;
}

void player_build_aiming_vector_from_facing(long player_index, real_euler_angles2d const *desired_facing_angles, real_vector3d *aiming_vector)
{
	player_datum const *player = player_get(player_index);

	vector3d_from_euler_angles2d(aiming_vector, desired_facing_angles);
	if (player->unit_index != NONE)
	{
		unit_adjust_first_person_camera(player->unit_index, aiming_vector);
	}
}

short players_get_respawn_failure(void)
{
	return players_globals->respawn_failure_reason;
}

bool player_action_valid(player_action const *action)
{
	bool valid = true;

	valid = valid && action;
	valid = valid && VALID_BITS(action->control_flags, k_unit_control_flags_count);
	valid = valid && valid_real(action->desired_facing_angles.pitch);
	valid = valid && valid_real(action->desired_facing_angles.yaw);
	valid = valid && valid_real(action->primary_trigger);
	valid = valid && action->primary_trigger >= 0.0f && action->primary_trigger <= 1.0f;
	valid = valid && valid_real_vector2d(&action->throttle);
	valid = valid && action->throttle.i >= -1.0f && action->throttle.i <= 1.0f;
	valid = valid && action->throttle.j >= -1.0f && action->throttle.j <= 1.0f;
	valid = valid && (action->desired_weapon_index == NONE || (action->desired_weapon_index >= 0 && action->desired_weapon_index < MAXIMUM_WEAPONS_PER_UNIT));
	valid = valid && (action->desired_grenade_index == NONE || (action->desired_grenade_index >= 0 && action->desired_grenade_index < NUMBER_OF_UNIT_GRENADE_TYPES));
	valid = valid && (action->desired_zoom_level == NONE || (action->desired_zoom_level >= 0 && action->desired_zoom_level < 4));

	return valid;
}

void players_update_before_game(void)
{
	static profile_section profile_section_players_update_before_game = { "players_update_before_game", NONE, true };

	c_data_iterator<player_datum> iterator;
	player_action actions[MAXIMUM_PLAYERS_PER_GAME];

	profile_enter(profile_section_players_update_before_game);

	iterator.begin(player_data);
	while (iterator.next())
	{
		player_datum *player = iterator.get_datum();

		if (player->unit_index == NONE)
		{
			if (game_is_multiplayer())
			{
				if (game_engine_should_spawn_player(iterator.get_index()))
				{
					game_engine_prespawn_player_update(iterator.get_index());
					player_spawn(iterator.get_index());

					if (player->unit_index != NONE)
					{
						game_engine_postspawn_player_update(iterator.get_index());
					}
					else
					{
						player->respawn_timer = 1;
					}
				}
			}
			else if (game_is_campaign())
			{
				if (player->statistics.deaths == 0)
				{
					player_spawn(iterator.get_index());
				}
				else if (game_is_cooperative() && game_coop_allow_respawn())
				{
					players_coop_desire_respawn();
				}
			}
		}
	}

	players_coop_update_respawn();

	update_client_dequeue(actions);

	iterator.begin(player_data);
	while (iterator.next())
	{
		player_datum *player = iterator.get_datum();
		short action_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.get_index());
		player_action *action = &actions[action_index];

		match_assert(THIS_FILE, 708, action_index>=0 && action_index<MAXIMUM_PLAYERS_PER_GAME);
		match_assert(THIS_FILE, 709, player_action_valid(action));

		if (player->unit_index != NONE && unit_controllable(player->unit_index))
		{
			unit_datum *unit = unit_get(player->unit_index);

			if (!players_globals->input_inhibited)
			{
				player_submit_actions(iterator.get_index(), player->unit_index, action);
				player_submit_control(iterator.get_index(), player->unit_index, action);
			}
			else if (unit->unit.swarm_actor_index != NONE || unit->unit.actor_index != NONE)
			{
				/* an actor controls the unit */
			}
			else
			{
				player_suppress_control(iterator.get_index(), player->unit_index);
			}
		}
	}

	players_compute_combined_pvs(players_globals->combined_pvs_local, true);
	players_compute_combined_pvs(players_globals->combined_pvs, false);

	profile_exit(profile_section_players_update_before_game);
}

static void players_coop_desire_respawn(void)
{
	if (!players_globals->coop_respawn_desired)
	{
		players_globals->coop_respawn_desired = true;
		players_globals->coop_respawn_forced = false;
		players_globals->coop_respawn_timer = 3 * TICKS_PER_SECOND;
	}
}

static void players_coop_update_respawn(void)
{
	players_globals->respawn_failure_reason = _player_respawn_failure_none;

	if (players_globals->coop_respawn_timer > 0 && !cinematic_in_progress())
	{
		players_globals->coop_respawn_timer--;
	}

	if (players_globals->coop_respawn_desired)
	{
		if (cinematic_in_progress())
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_cinematic;
		}
		else if (players_globals->coop_respawn_forced)
		{
			/* respawn no matter what */
		}
		else if (players_globals->coop_respawn_timer > 0)
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_waiting;
		}
		else if (game_is_lost())
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_game_lost;
		}
		else if (dangerous_projectiles_near_player() || any_unit_is_dangerous())
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_combat;
		}
		else if (ai_enemies_attacking_player())
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_enemies;
		}

		if (players_globals->respawn_failure_reason == _player_respawn_failure_none)
		{
			c_data_iterator<player_datum> player_iterator;
			real_point3d safe_position;
			long safe_unit_index = NONE;

			player_iterator.begin(player_data);
			while (player_iterator.next())
			{
				player_datum *player = player_iterator.get_datum();

				if (player->unit_index != NONE)
				{
					long parent_unit_index = object_get_ultimate_parent(player->unit_index);
					bool is_airborne = false;

					if (parent_unit_index == player->unit_index)
					{
						biped_datum *biped = biped_try_and_get(player->unit_index);

						if (biped)
						{
							is_airborne = TEST_FLAG(biped->biped.flags, _biped_airborne_bit);
						}
					}
					else
					{
						vehicle_datum *vehicle = vehicle_try_and_get(parent_unit_index);

						if (vehicle)
						{
							is_airborne = vehicle->vehicle.airborne_ticks > 0;
						}
					}

					if (!is_airborne)
					{
						unit_datum *unit = unit_get(player->unit_index);

						safe_unit_index = player->unit_index;
						safe_position = unit->object.bounding_sphere_center;
					}
					else
					{
						players_globals->respawn_failure_reason = _player_respawn_failure_moving;
					}
				}
			}

			if (safe_unit_index != NONE)
			{
				bool failed_to_spawn = false;

				player_iterator.begin(player_data);
				while (player_iterator.next())
				{
					player_datum *player = player_iterator.get_datum();

					if (player->unit_index == NONE)
					{
						bool player_spawned = player_spawn(player_iterator.get_index());

						player_spawned = player_spawned && player_teleport(player_iterator.get_index(), safe_unit_index, &safe_position);
						if (!player_spawned)
						{
							failed_to_spawn = true;
						}
					}
				}

				if (!failed_to_spawn)
				{
					players_globals->coop_respawn_desired = false;
				}
			}
		}
	}
}

void players_update_after_game(void)
{
	static profile_section profile_section_players_update_after_game = { "players_update_after_game", NONE, true };

	c_data_iterator<player_datum> iterator;

	profile_enter(profile_section_players_update_after_game);

	if (players_globals->players_are_double_speed_duration > 0)
	{
		players_globals->players_are_double_speed_duration -= 1;

		if (players_globals->players_are_double_speed_duration == 0)
		{
			game_set_players_are_double_speed(false);
		}
	}

	iterator.begin(player_data);
	while (iterator.next())
	{
		player_datum *player = iterator.get_datum();

		if (!player->is_blocking_teleporter)
		{
			if (player->telefrag_timeout > 0)
			{
				player->telefrag_timeout--;
			}
		}
		else if (player->telefrag_timeout >= 3 * TICKS_PER_SECOND)
		{
			if (player->unit_index != NONE && !TEST_FLAG(unit_get(player->unit_index)->object.damage_flags, _object_die_act_of_god_bit))
			{
				if (player->user_index != NONE)
				{
					wchar_t const *string = user_interface_global_string_get(199);

					hud_print_message(player->user_index, string);
				}

				player_telefrag_effect_stop(iterator.get_index());
				unit_kill(player->unit_index);
			}
		}
		else
		{
			player_telefrag_effect_start(player->user_index, player->telefrag_timeout / (real)(3 * TICKS_PER_SECOND));
		}

		player->is_blocking_teleporter = false;

		if (player->unit_index != NONE)
		{
			player_update_powerups(iterator.get_index());
		}

		if (player->unit_index != NONE)
		{
			bool inside_map = true;

			{
				long ultimate_parent_object_index = object_get_ultimate_parent(player->unit_index);
				object_datum *ultimate_parent_object = object_get(ultimate_parent_object_index);

				if (TEST_FLAG(ultimate_parent_object->object.flags, _object_outside_of_map_bit))
				{
					inside_map = false;
				}
			}

			if (inside_map)
			{
				scenario *scenario = global_scenario_get();
				short trigger_volume_index;

				for (trigger_volume_index = 0; trigger_volume_index < scenario->bsp_switch_trigger_volumes.count; trigger_volume_index++)
				{
					scenario_bsp_switch_trigger_volume *switch_trigger = TAG_BLOCK_GET_ELEMENT(&scenario->bsp_switch_trigger_volumes, trigger_volume_index, scenario_bsp_switch_trigger_volume);

					if (switch_trigger->source_bsp_index == global_structure_bsp_index && scenario_trigger_volume_test_object(switch_trigger->trigger_volume_index, player->unit_index))
					{
						if (players_globals->bsp_switch_player_index != NONE && players_globals->bsp_switch_player_index != iterator.get_index())
						{
							error(_error_silent, "!!!WARNING!!! teleported player triggering a bsp switch!!!");
						}

						players_globals->bsp_switch_check_recursive_ticks = 0;
						players_globals->bsp_switch_player_index = iterator.get_index();
						players_globals->bsp_switch_trigger_index = trigger_volume_index;
						main_switch_structure_bsp(switch_trigger->destination_bsp_index);
					}
				}
			}
		}

		player_reset_action_result(iterator.get_index());
		player_examine_nearby_objects(iterator.get_index());
	}

	if (players_globals->bsp_switch_player_index != NONE)
	{
		players_globals->bsp_switch_check_recursive_ticks++;

		if (players_globals->bsp_switch_check_recursive_ticks > 12)
		{
			players_globals->bsp_switch_player_index = NONE;
			players_globals->bsp_switch_check_recursive_ticks = 0;
		}
	}

	profile_exit(profile_section_players_update_after_game);
}

long players_using_controller_count(void)
{
	return players_globals->player_controller_count;
}

bool players_using_controller(char controller_index)
{
	bool active = false;

	if (controller_index != k_no_controller)
	{
		match_assert(THIS_FILE, 888, controller_index>=0 && controller_index<k_number_of_controllers);
		active = players_globals->player_controller_mapping[controller_index] != NONE;
	}

	return active;
}

char players_first_active_controller(void)
{
	return players_next_active_controller(k_no_controller);
}

char players_next_active_controller(char controller_index)
{
	char next_controller_index = k_no_controller;

	match_assert(THIS_FILE, 908, controller_index==k_no_controller || (controller_index>=0 && controller_index<k_number_of_controllers));

	if (controller_index == k_no_controller)
	{
		controller_index = 0;
	}
	else
	{
		controller_index++;
	}

	for (char test_controller_index = controller_index; test_controller_index < k_number_of_controllers; test_controller_index++)
	{
		if (players_globals->player_controller_mapping[test_controller_index] != NONE)
		{
			next_controller_index = test_controller_index;
			break;
		}
	}

	return next_controller_index;
}

bool players_user_is_active(long user_index)
{
	bool active = false;

	if (user_index != NONE)
	{
		match_assert(THIS_FILE, 945, user_index>=0 && user_index<k_number_of_users);
		active = players_globals->player_user_mapping[user_index] != NONE;
	}

	return active;
}

long players_user_active_count(void)
{
	return players_globals->player_user_count;
}

long players_first_active_user(void)
{
	return players_next_active_user(NONE);
}

long players_next_active_user(long user_index)
{
	long next_user_index = NONE;

	if (user_index == NONE)
	{
		user_index = 0;
	}
	else
	{
		user_index++;
	}

	/* an original bug: looks at the controllers instead of the users */
	for (char test_user_index = (char)user_index; test_user_index < k_number_of_users; test_user_index++)
	{
		if (players_globals->player_controller_mapping[test_user_index] != NONE)
		{
			next_user_index = test_user_index;
			break;
		}
	}

	return next_user_index;
}

long player_index_from_controller_index(char controller_index)
{
	long player_index = NONE;

	if (controller_index != k_no_controller)
	{
		match_assert(THIS_FILE, 1004, controller_index>=0 && controller_index<k_number_of_controllers);
		player_index = players_globals->player_controller_mapping[controller_index];
	}

	return player_index;
}

long player_index_from_user_index(long user_index)
{
	long player_index = NONE;

	if (user_index != NONE)
	{
		match_assert(THIS_FILE, 1018, user_index>=0 && user_index<k_number_of_users);
		player_index = players_globals->player_user_mapping[user_index];
	}

	return player_index;
}

long player_index_from_unit_index(long unit_index)
{
	c_data_iterator<player_datum> iterator;
	long player_index = NONE;

	iterator.begin(player_data);
	while (iterator.next())
	{
		player_datum *player = iterator.get_datum();

		if (player->unit_index == unit_index)
		{
			player_index = iterator.get_index();
		}
	}

	return player_index;
}

void player_died(long player_index)
{
	c_data_iterator<player_datum> iterator;
	player_datum *player = player_get(player_index);

	player->dead_unit_index = player->unit_index;
	player->unit_index = NONE;

	if (player->user_index != NONE)
	{
		player_control_set_unit_index_direct(player->user_index, NONE);
	}

	players_globals->all_dead = true;
	players_globals->any_dead = false;

	iterator.begin(player_data);
	while (iterator.next())
	{
		player = iterator.get_datum();

		if (player->unit_index == NONE)
		{
			players_globals->any_dead = true;
		}
		else
		{
			players_globals->all_dead = false;
		}
	}
}

bool players_all_are_dead(void)
{
	return players_globals->all_dead;
}

bool players_any_are_dead(void)
{
	return players_globals->any_dead;
}

bool players_any_are_in_the_air(void)
{
	c_data_iterator<player_datum> iterator;

	iterator.begin(player_data);
	while (iterator.next())
	{
		player_datum *player = iterator.get_datum();

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			{
				long ultimate_parent_object_index = object_get_ultimate_parent(player->unit_index);
				object_datum *ultimate_parent_object = object_get(ultimate_parent_object_index);

				if (TEST_FLAG(ultimate_parent_object->object.flags, _object_outside_of_map_bit))
				{
					return true;
				}
			}

			if (unit->object.parent_object_index == NONE)
			{
				if (unit->object.type == _object_type_biped)
				{
					if (biped_flying_through_air(player->unit_index))
					{
						return true;
					}
				}
				else if (unit->object.type == _object_type_vehicle)
				{
					if (((vehicle_datum *)unit)->vehicle.airborne_ticks > 2)
					{
						return true;
					}
				}
			}
			else
			{
				vehicle_datum *vehicle = vehicle_try_and_get(unit->object.parent_object_index);

				if (vehicle)
				{
					vehicle_definition *definition = vehicle_definition_get(vehicle->definition_index);

					if (TEST_FLAG(definition->unit.flags, _unit_causes_passenger_dialogue_bit) && vehicle->vehicle.airborne_ticks > 2)
					{
						return true;
					}
				}
			}
		}
	}

	return false;
}

unsigned long const *players_get_combined_pvs_local(void)
{
	return players_globals->combined_pvs_local;
}

unsigned long const *players_get_combined_pvs(void)
{
	return players_globals->combined_pvs;
}

void player_input_enable(bool enable)
{
	players_globals->input_inhibited = !enable;
}

bool player_input_enabled(void)
{
	return !players_globals->input_inhibited;
}

static bool is_player_in_trigger(long unit_index, short switch_trigger_index)
{
	scenario_bsp_switch_trigger_volume *switch_trigger = switch_trigger_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->bsp_switch_trigger_volumes, switch_trigger_index, scenario_bsp_switch_trigger_volume);

	return switch_trigger_index != NONE && scenario_trigger_volume_test_object(switch_trigger->trigger_volume_index, unit_index);
}

static void player_teleport_on_bsp_switch(long player_index, long source_unit_index, real_point3d const *position)
{
	player_datum *player = player_get(player_index);
	long unit_index = player->unit_index;
	biped_datum *biped = biped_try_and_get(unit_index);

	match_assert(THIS_FILE, 1209, player_index!=NONE);
	match_assert(THIS_FILE, 1210, position);

	if (biped)
	{
		short trigger_index = players_globals->bsp_switch_trigger_index;
		scenario_bsp_switch_trigger_volume *switch_trigger = trigger_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->bsp_switch_trigger_volumes, trigger_index, scenario_bsp_switch_trigger_volume);
		bool outside = trigger_index != NONE && !scenario_trigger_volume_test_object(switch_trigger->trigger_volume_index, unit_index);

		if (scenario_leaf_index_from_point(&biped->object.bounding_sphere_center) == NONE || outside)
		{
			bool success = false;

			if (biped->object.parent_object_index != NONE && biped->object.parent_object_index != biped_get(source_unit_index)->object.parent_object_index)
			{
				unit_action_submit(unit_index, _unit_action_vehicle_exit_immediate);
			}

			if (biped->object.parent_object_index == NONE)
			{
				success = player_teleport_internal(player_index, source_unit_index, position);
			}
			else
			{
				success = true;
			}

			if (!success)
			{
				players_globals->coop_respawn_desired = true;
				players_globals->coop_respawn_forced = true;
				players_globals->coop_respawn_timer = 0;
			}
		}
	}
}

static bool player_teleport_internal(long player_index, long source_unit_index, real_point3d const *position)
{
	static real_point3d const adjustment_weights[] =
	{
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.70710677f, -0.70710677f, 0.0f },
		{ 0.70710677f, 0.70710677f, 0.0f },
		{ 0.57735026f, 0.57735026f, 0.57735026f },
		{ 0.57735026f, 0.57735026f, -0.57735026f },
		{ 0.57735026f, -0.57735026f, 0.57735026f },
		{ 0.57735026f, -0.57735026f, -0.57735026f }
	};
	player_datum *player = player_get(player_index);
	long unit_index = player->unit_index;
	biped_datum *biped = biped_get(unit_index);
	bool success = false;

	match_assert(THIS_FILE, 1269, source_unit_index==NONE || game_is_cooperative());

	if (source_unit_index != NONE && object_get_ultimate_parent(source_unit_index) != source_unit_index)
	{
		long source_ultimate_parent_index = object_get_ultimate_parent(source_unit_index);
		object_datum *source_parent_object = object_get(source_ultimate_parent_index);
		real_vector3d best_adjustment_vector = source_parent_object->object.translational_velocity;

		best_adjustment_vector.k = 0.0f;
		source_unit_index = source_ultimate_parent_index;

		if (magnitude_squared3d(&best_adjustment_vector) > 0.0f)
		{
		}
		else if (source_parent_object->object.forward.k < 0.70710677f)
		{
			best_adjustment_vector = source_parent_object->object.forward;
		}
		else
		{
			best_adjustment_vector = source_parent_object->object.up;
		}

		best_adjustment_vector.k = 0.0f;

		{
			real safe_width = biped_definition_get(biped->definition_index)->biped.collision_radius;
			real scale = safe_width * 3.0f + source_parent_object->object.bounding_sphere_radius;
			real_matrix4x3 adjustment_matrix;

			match_assert(THIS_FILE, 1310, magnitude3d(&best_adjustment_vector));
			match_assert(THIS_FILE, 1311, scale);

			negate_vector3d(&best_adjustment_vector, &best_adjustment_vector);
			normalize3d(&best_adjustment_vector);
			matrix4x3_from_point_and_vectors(&adjustment_matrix, &source_parent_object->object.bounding_sphere_center, &best_adjustment_vector, global_up3d);
			adjustment_matrix.scale = scale;

			for (short weight_index = 0; weight_index < NUMBEROF(adjustment_weights) && !success; weight_index++)
			{
				short random_direction;
				real_point3d anchor_point;

				matrix4x3_transform_point(&adjustment_matrix, &adjustment_weights[weight_index], &anchor_point);
				success = biped_fix_position(unit_index, source_unit_index, &anchor_point, NULL, 2.0f, false, false, true);

				if (!success)
				{
					for (random_direction = 0; random_direction < 8 && !success; random_direction++)
					{
						real_vector3d random_offset = *global_zero_vector3d;
						real_point3d new_position;

						_random_direction3d(get_global_random_seed_address(), THIS_FILE, 1358, &random_offset);
						point_from_line3d(&anchor_point, &random_offset, safe_width, &new_position);
						success = biped_fix_position(unit_index, source_unit_index, &new_position, NULL, 2.0f, false, false, true);
					}
				}
			}
		}
	}
	else
	{
		success = biped_fix_position(unit_index, source_unit_index, position, NULL, 2.0f, false, false, true);
	}

	player->cluster_index = NONE;

	if (success)
	{
		scenario *scenario = global_scenario_get();
		short trigger_volume_index;

		match_assert(THIS_FILE, 1379, player->unit_index!=NONE);

		for (trigger_volume_index = 0; trigger_volume_index < scenario->bsp_switch_trigger_volumes.count; trigger_volume_index++)
		{
			scenario_bsp_switch_trigger_volume *switch_trigger = TAG_BLOCK_GET_ELEMENT(&scenario->bsp_switch_trigger_volumes, trigger_volume_index, scenario_bsp_switch_trigger_volume);

			if (switch_trigger->source_bsp_index == global_structure_bsp_index && scenario_trigger_volume_test_object(switch_trigger->trigger_volume_index, player->unit_index))
			{
				success = false;
				break;
			}
		}
	}

	if (success)
	{
		biped->object.translational_velocity = *global_zero_vector3d;

		if (source_unit_index != NONE)
		{
			real_vector3d forward = unit_get(source_unit_index)->object.forward;
			biped_datum *source_biped = biped_try_and_get(source_unit_index);

			if (source_biped && source_biped->biped.elevator_object_index != NONE)
			{
				biped->biped.elevator_object_index = source_biped->biped.elevator_object_index;
				biped->biped.elevator_ticks = source_biped->biped.elevator_ticks;
			}

			biped->unit.desired_facing_vector = forward;
			biped->unit.desired_aiming_vector = forward;
			biped->unit.desired_looking_vector = forward;

			if (player->user_index != NONE)
			{
				player_control_set_facing(player->user_index, &forward);
			}
		}

		if (source_unit_index != NONE)
		{
			long effect_definition_index = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information)->coop_respawn_effect.index;

			if (effect_definition_index != NONE)
			{
				players_compute_combined_pvs(players_globals->combined_pvs_local, true);
				players_compute_combined_pvs(players_globals->combined_pvs, false);
				effect_new_from_object(effect_definition_index, unit_index, unit_index, 0.0f, 0.0f, NULL, NULL);
			}
		}
	}
	else
	{
		error(_error_silent, "couldn't teleport player into a valid location");
		player_pseudo_kill(player_index, source_unit_index);
	}

	return success;
}

bool player_teleport(long player_index, long source_unit_index, real_point3d const *position)
{
	player_datum *player = player_get(player_index);
	long unit_index = player->unit_index;
	biped_datum *biped = biped_try_and_get(unit_index);
	bool success = false;

	if (biped)
	{
		if (biped->object.parent_object_index != NONE)
		{
			unit_action_submit(unit_index, _unit_action_vehicle_exit_immediate);
		}

		success = player_teleport_internal(player_index, source_unit_index, position);
	}

	return success;
}

static void player_pseudo_kill(long player_index, long source_unit_index)
{
	player_datum *player = player_get(player_index);

	if (player->unit_index != NONE)
	{
		long unit_index = player->unit_index;
		unit_datum *unit = unit_get(unit_index);
		long weapon_index = unit_get_current_weapon(unit_index);

		player_died(player_index);
		unit->unit.player_index = NONE;
		object_deactivate(unit_index);
		object_set_hidden(unit_index, true);

		if (weapon_index != NONE)
		{
			object_set_hidden(weapon_index, true);
		}

		if (source_unit_index != NONE)
		{
			player->dead_unit_index = source_unit_index;
		}

		players_globals->all_dead = false;
		players_globals->any_dead = false;
	}
}

void players_remap_user_controllers(void)
{
	if (game_is_campaign() && !game_is_networked())
	{
		char player_controllers[k_number_of_users];
		long user_index;

		for (user_index = 0; user_index < game_coop_player_count(); user_index++)
		{
			player_controllers[user_index] = user_interface_controller_get_controller_for_campaign_player(user_index);

			if (player_controllers[user_index] == k_no_controller)
			{
				if (user_index == 0)
				{
					player_controllers[user_index] = players_first_active_controller();
				}
				else
				{
					player_controllers[user_index] = players_next_active_controller(player_controllers[user_index - 1]);
				}
			}
		}

		for (user_index = 0; user_index < game_coop_player_count(); user_index++)
		{
			char controller_index = player_controllers[user_index];
			long player_index = player_index_from_controller_index(controller_index);

			if (player_index == NONE)
			{
				bool corrected = false;

				for (char old_controller_index = 0; old_controller_index < k_number_of_controllers; old_controller_index++)
				{
					player_index = player_index_from_controller_index(old_controller_index);

					if (player_index != NONE)
					{
						player_set_controller(player_index, controller_index);
						error(_error_silent, "corrected player control #%d -> #%d for restored saved game", old_controller_index, controller_index);
						corrected = true;
						break;
					}
				}

				if (!corrected)
				{
					error(_error_silent, "### WARNING couldn't correct player control #%d for restored saved game, probably won't be able to control the player", controller_index);
					break;
				}
			}
		}
	}
}

void placement_data_set_change_color(object_placement_data *placement_data, real_rgb_color const *color)
{
	for (long change_color_index = 0; change_color_index < NUMBER_OF_OBJECT_CHANGE_COLORS; change_color_index++)
	{
		placement_data->change_colors[change_color_index] = *color;
	}
}

long find_best_starting_location_index(long player_index)
{
	scenario *scenario = global_scenario_get();
	short best_starting_location_index = NONE;
	real best_starting_location_rating = 0.0f;
	short starting_location_index;

	for (starting_location_index = 0; starting_location_index < scenario->players.count; starting_location_index++)
	{
		scenario_player *starting_location = TAG_BLOCK_GET_ELEMENT(&scenario->players, starting_location_index, scenario_player);
		real rating = game_engine_get_starting_location_rating(player_index, starting_location);

		rating *= pow(_real_random_range(get_global_random_seed_address(), THIS_FILE, 1613, 0.0f, 1.0f), 0.5f);

		if (rating > best_starting_location_rating)
		{
			best_starting_location_index = starting_location_index;
			best_starting_location_rating = rating;
		}
	}

	return best_starting_location_index;
}

static void player_set_user(long player_index, long user_index)
{
	long old_player_index;

	match_assert(THIS_FILE, 1631, user_index>=0 && user_index<k_number_of_users);

	old_player_index = players_globals->player_user_mapping[user_index];
	if (old_player_index != player_index)
	{
		if (old_player_index != NONE)
		{
			player_datum *old_player = player_get(old_player_index);

			old_player->user_index = NONE;
			match_assert(THIS_FILE, 1643, players_globals->player_user_count>0);
			players_globals->player_user_mapping[user_index] = NONE;
			players_globals->player_user_count--;
		}

		if (player_index != NONE)
		{
			player_datum *player = player_get(player_index);

			player->user_index = (short)user_index;
			match_assert(THIS_FILE, 1655, players_globals->player_user_count<k_number_of_users);
			players_globals->player_user_mapping[user_index] = player_index;
			players_globals->player_user_count++;
		}
	}
}

static void player_set_controller(long player_index, char controller_index)
{
	long old_player_index;

	match_assert(THIS_FILE, 1670, controller_index>=0 && controller_index<k_number_of_controllers);

	old_player_index = players_globals->player_controller_mapping[controller_index];
	if (old_player_index != player_index)
	{
		if (old_player_index != NONE)
		{
			player_datum *old_player = player_get(old_player_index);

			old_player->controller_index = k_no_controller;
			match_assert(THIS_FILE, 1682, players_globals->player_controller_count>0);
			players_globals->player_controller_mapping[controller_index] = NONE;
			players_globals->player_controller_count--;
		}

		if (player_index != NONE)
		{
			player_datum *player = player_get(player_index);

			player->controller_index = controller_index;
			match_assert(THIS_FILE, 1694, players_globals->player_controller_count<k_number_of_controllers);
			players_globals->player_controller_mapping[controller_index] = player_index;
			players_globals->player_controller_count++;
		}
	}
}

static bool player_spawn(long player_index)
{
	player_datum *player = player_get(player_index);
	long unit_index = NONE;

	match_assert(THIS_FILE, 1709, player->unit_index==NONE);

	if (game_is_campaign())
	{
		unit_index = player->failed_teleport_unit_index;
		player->failed_teleport_unit_index = NONE;

		if (unit_index != NONE && TEST_FLAG(unit_get(unit_index)->object.damage_flags, _object_dead_bit))
		{
			object_delete(unit_index);
			unit_index = NONE;
		}
	}

	if (game_is_campaign() && unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		long weapon_index = unit_get_current_weapon(unit_index);

		object_activate(unit_index);
		object_set_hidden(unit_index, false);

		if (weapon_index != NONE)
		{
			object_set_hidden(weapon_index, false);
		}

		unit->unit.player_index = player_index;
		unit_set_actively_controlled(unit_index, true);
		player->unit_index = unit_index;

		if (player->user_index != NONE)
		{
			player_control_set_unit_index_direct(player->user_index, unit_index);
		}
	}
	else
	{
		short starting_location_index = (short)find_best_starting_location_index(player_index);

		if (starting_location_index != NONE)
		{
			s_game_globals *game_globals = scenario_get_game_globals();
			s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);

			if (player_information->player_unit.index != NONE)
			{
				object_placement_data placement_data;
				scenario_player *starting_location;
				long unit_tag_index;
				long spawned_unit_index;

				{
					scenario *scenario = global_scenario_get();

					starting_location = TAG_BLOCK_GET_ELEMENT(&scenario->players, starting_location_index, scenario_player);
				}

				if (game_is_multiplayer())
				{
					s_game_globals_multiplayer_information *multiplayer_information = TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, s_game_globals_multiplayer_information);

					unit_tag_index = multiplayer_information->player_unit.index;
				}
				else
				{
					unit_tag_index = player_information->player_unit.index;
				}

				object_placement_data_new(&placement_data, unit_tag_index, NONE);
				placement_data.position = starting_location->position;
				vector3d_from_angle(&placement_data.forward, starting_location->facing);
				placement_data.up = *global_up3d;

				{
					real_rgb_color color = game_engine_player_get_change_color(player_index);

					placement_data_set_change_color(&placement_data, &color);
				}

				spawned_unit_index = object_new(&placement_data);

				if (spawned_unit_index != NONE)
				{
					unit_datum *unit = unit_try_and_get(spawned_unit_index);

					if (unit)
					{
						player_datum *spawned_player = player_get(player_index);

						unit->object.owner_player_index = player_index;
						unit->object.owner_team_index = spawned_player->team_index;
						unit->unit.player_index = player_index;
						spawned_player->unit_index = spawned_unit_index;
						unit_set_actively_controlled(spawned_unit_index, true);

						if (spawned_player->user_index != NONE)
						{
							player_control_set_unit_index_direct(spawned_player->user_index, spawned_unit_index);
						}

						if (game_is_multiplayer())
						{
						}
						else
						{
							struct scenario *spawn_scenario = global_scenario_get();

							if (spawn_scenario->starting_profiles.count > 1 && spawned_player->statistics.deaths > 0)
							{
								unit_add_starting_profile_equipment(spawned_player->unit_index, 1, true);
							}
							else if (spawn_scenario->starting_profiles.count > 0)
							{
								unit_add_starting_profile_equipment(spawned_player->unit_index, 0, true);
							}
						}
					}
				}
			}
		}
	}

	csmemset(player->powerup_durations, 0, sizeof(player->powerup_durations));
	player_reset_action_result(player_index);

	if (player->user_index != NONE)
	{
		observer_obsolete_position(player->user_index);
	}

	return player->unit_index != NONE;
}

static void player_submit_actions(long player_index, long unit_index, player_action *action)
{
	player_datum *player = player_get(player_index);
	unit_datum *unit = unit_get(unit_index);

	if (cheat.jetpack && TEST_FLAG(action->control_flags, _unit_control_throw_grenade_bit) && TEST_FLAG(action->control_flags, _unit_control_weapon_primary_trigger_bit))
	{
		SET_FLAG(action->control_flags, _unit_control_cheat_jetpack_bit, true);
		SET_FLAG(action->control_flags, _unit_control_throw_grenade_bit, false);
		SET_FLAG(action->control_flags, _unit_control_weapon_primary_trigger_bit, false);
	}

	if (TEST_FLAG(action->control_flags, _unit_control_throw_grenade_bit))
	{
		unit_action_submit(unit_index, _unit_action_grenade);
		SET_FLAG(action->control_flags, _unit_control_throw_grenade_bit, false);
	}

	if (TEST_FLAG(action->control_flags, _unit_control_action_bit) && unit->object.parent_object_index != NONE)
	{
		object_datum *parent = object_get(unit->object.parent_object_index);

		if (parent->object.type == _object_type_vehicle)
		{
			unit_action_submit(unit_index, _unit_action_vehicle_exit);
			SET_FLAG(action->control_flags, _unit_control_action_bit, false);
		}
	}

	if (TEST_FLAG(action->control_flags, _unit_control_action_bit) && unit->object.parent_object_index == NONE && !player_handle_action(player_index))
	{
		unit_action_submit(unit_index, _unit_action_weapon_primary_reload);
	}

	if (TEST_FLAG(action->control_flags, _unit_control_swap_weapons_bit) && unit->object.parent_object_index == NONE)
	{
		if (!player->swapped_weapons)
		{
			player->swapped_weapons = player_handle_weapon_swap(player_index);
		}
	}
	else
	{
		player->swapped_weapons = false;
	}

	if (TEST_FLAG(action->control_flags, _unit_control_use_equipment_bit) && unit->unit.equipment_object_index != NONE)
	{
		player_handle_powerup_equipment(player_index, unit->unit.equipment_object_index);
		unit_delete_current_equipment(unit_index);
	}

	{
		long weapon_index = unit_get_current_weapon(unit_index);

		if (weapon_index != NONE && weapon_must_be_readied(weapon_index))
		{
			if (TEST_FLAG(action->control_flags, _unit_control_weapon_primary_trigger_bit) || TEST_FLAG(action->control_flags, _unit_control_weapon_secondary_trigger_bit))
			{
				unit_action_submit(unit_index, _unit_action_weapon_drop);
			}

			action->desired_weapon_index = unit->unit.current_weapon_index;
		}
	}
}

static void player_submit_control(long player_index, long unit_index, player_action *action)
{
	unit_control_data control_data;
	real_vector3d aiming_vector;

	player_build_aiming_vector_from_facing(player_index, &action->desired_facing_angles, &aiming_vector);

	control_data.control_flags = action->control_flags;
	control_data.aiming_vector = aiming_vector;
	control_data.looking_vector = aiming_vector;
	control_data.facing_vector = aiming_vector;
	control_data.throttle.i = action->throttle.i;
	control_data.throttle.j = action->throttle.j;
	control_data.throttle.k = 0.0f;
	control_data.primary_trigger = action->primary_trigger;
	control_data.animation_seat = 0x6000086;
	control_data.weapon_index = action->desired_weapon_index;
	control_data.grenade_index = action->desired_grenade_index;
	control_data.zoom_level = action->desired_zoom_level;
	control_data.aiming_speed = _unit_aiming_speed_alert;

	match_assert(THIS_FILE, 1988, (NONE == control_data.weapon_index) || ((control_data.weapon_index >= 0) && (control_data.weapon_index <= MAXIMUM_WEAPONS_PER_UNIT)));
	match_assert(THIS_FILE, 1989, (NONE == control_data.grenade_index) || ((control_data.grenade_index >= 0) && (control_data.grenade_index <= NUMBER_OF_UNIT_GRENADE_TYPES)));
	match_assert(THIS_FILE, 1990, (NONE == control_data.zoom_level) || ((control_data.zoom_level >= 0)));

	unit_control(unit_index, &control_data);
}

static void player_suppress_control(long player_index, long unit_index)
{
	unit_control_data control_data;
	unit_datum *unit = unit_get(unit_index);

	control_data.animation_seat = 0x6000086;
	control_data.aiming_speed = _unit_aiming_speed_alert;
	control_data.control_flags = 0;
	control_data.weapon_index = NONE;
	control_data.grenade_index = NONE;
	control_data.zoom_level = NONE;
	control_data.throttle = *global_zero_vector3d;
	control_data.primary_trigger = 0.0f;
	control_data.facing_vector = unit->unit.desired_facing_vector;
	control_data.aiming_vector = unit->unit.desired_aiming_vector;
	control_data.looking_vector = unit->unit.desired_looking_vector;
	unit_control(unit_index, &control_data);
}

static void players_compute_combined_pvs(unsigned long *combined_pvs, bool local_only)
{
	structure_bsp *structure_bsp = global_structure_bsp_get();

	csmemset(combined_pvs, 0, sizeof(players_globals->combined_pvs));

	if (!game_in_editor())
	{
		c_data_iterator<player_datum> iterator;

		iterator.begin(player_data);
		while (iterator.next())
		{
			player_datum *player = iterator.get_datum();

			if (!local_only || player->user_index != NONE)
			{
				if (player->unit_index != NONE)
				{
					long parent_index = object_get_ultimate_parent(player->unit_index);
					object_datum *parent = object_get(parent_index);

					if (parent->object.location.cluster_index != NONE)
					{
						player->cluster_index = parent->object.location.cluster_index;
					}
				}

				if (player->cluster_index != NONE)
				{
					bit_vector_or(structure_bsp->clusters.count, combined_pvs, structure_bsp_get_cluster_pvs(structure_bsp, player->cluster_index), combined_pvs);
				}
			}
		}
	}
	else
	{
		short cluster_index = (short)scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&observer_get_camera(players_first_active_user())->position));

		if (cluster_index != NONE)
		{
			bit_vector_or(structure_bsp->clusters.count, combined_pvs, structure_bsp_get_cluster_pvs(structure_bsp, cluster_index), combined_pvs);
		}
	}

	{
		short objects_activating_cluster_index = objects_get_activating_cluster_index();

		if (objects_activating_cluster_index != NONE)
		{
			bit_vector_or(structure_bsp->clusters.count, combined_pvs, structure_bsp_get_cluster_pvs(structure_bsp, objects_activating_cluster_index), combined_pvs);
		}
	}
}

static void player_examine_nearby_objects(long player_index)
{
	player_datum *player = player_get(player_index);

	if (player->unit_index != NONE)
	{
		unit_datum *unit = unit_get(player->unit_index);

		if (unit->object.parent_object_index == NONE)
		{
			unsigned long type_flags = _object_mask_biped | _object_mask_vehicle | _object_mask_weapon | _object_mask_equipment | _object_mask_garbage | _object_mask_control;
			long object_indices[16];
			short object_count = objects_in_sphere(0, type_flags, &unit->object.location, &unit->object.bounding_sphere_center, unit->object.bounding_sphere_radius, object_indices, NUMBEROF(object_indices));
			short object_index;

			for (object_index = 0; object_index < object_count; object_index++)
			{
				object_datum *object = object_get(object_indices[object_index]);

				switch (object->object.type)
				{
				case _object_type_biped:
					player_examine_nearby_unit(player_index, object_indices[object_index]);
					break;
				case _object_type_vehicle:
					player_examine_nearby_vehicle(player_index, object_indices[object_index]);
					break;
				case _object_type_weapon:
				case _object_type_equipment:
					player_examine_nearby_item(player_index, object_indices[object_index]);
					break;
				case _object_type_control:
					player_examine_nearby_device(player_index, object_indices[object_index]);
					break;
				}
			}
		}
	}
}

static void player_examine_nearby_vehicle(long player_index, long vehicle_index)
{
	player_datum *player = player_get(player_index);
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	unit_datum *player_unit = unit_get(player->unit_index);

	if (!TEST_FLAG(vehicle->object.damage_flags, _object_dead_bit))
	{
		s_game_globals_player_control *player_control = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control);
		real minimum_flipping_cosine = cosine(_pi / 2.0f - player_control->minimum_vehicle_flipping_angle);

		if (vehicle_get(vehicle_index)->object.up.k > minimum_flipping_cosine)
		{
			if (!unit_overcharged(player->unit_index) && magnitude_squared3d(&unit_get(player->unit_index)->object.translational_velocity) < 0.01f && magnitude_squared3d(&vehicle_get(vehicle_index)->object.angular_velocity) < 0.01f)
			{
				short seat_index = NONE;
				short seat_result = unit_find_nearby_seat(player->unit_index, vehicle_index, &seat_index);

				if (seat_index != NONE)
				{
					real_vector3d unit_aiming_vector;
					real_point3d entrance_point;
					real_point3d seat_point;
					real_vector3d entrance_vector;
					real_vector3d seat_vector;
					bool facing_entrance;
					bool facing_seat;

					unit_get_aiming_vector(player->unit_index, &unit_aiming_vector);
					unit_get_seat_entrance_point(player->unit_index, vehicle_index, seat_index, &entrance_point, &seat_point, NULL);
					subtract_vectors3d((real_vector3d *)&entrance_point, (real_vector3d *)&player_unit->object.bounding_sphere_center, &entrance_vector);
					subtract_vectors3d((real_vector3d *)&seat_point, (real_vector3d *)&player_unit->object.bounding_sphere_center, &seat_vector);
					normalize3d(&entrance_vector);
					normalize3d(&seat_vector);
					facing_entrance = dot_product3d(&unit_aiming_vector, &entrance_vector) > 0.6f;
					facing_seat = dot_product3d(&unit_aiming_vector, &seat_vector) > 0.6f;

					if (facing_entrance || facing_seat)
					{
						switch (seat_result)
						{
						case _unit_nearby_seat_result_empty:
							match_assert(THIS_FILE, 2188, seat_index != NONE);
							player_set_action_result(player_index, _player_action_result_enter_vehicle, vehicle_index, seat_index);
							break;
						case _unit_nearby_seat_result_occupied_by_friend:
							match_assert(THIS_FILE, 2193, seat_index != NONE);
							player_set_action_result(player_index, _player_action_result_evict_from_vehicle, vehicle_index, seat_index);
							break;
						}
					}
				}
			}
		}
		else if (!TEST_FLAG(vehicle->vehicle.flags, _vehicle_upending_bit) && vehicle->unit.driver_object_index == NONE)
		{
			player_set_action_result(player_index, _player_action_result_flip_vehicle, vehicle_index, NONE);
		}
	}
}

static void player_examine_nearby_unit(long player_index, long unit_index)
{
}

static void player_examine_nearby_device(long player_index, long device_index)
{
	player_datum *player = player_get(player_index);
	unit_datum *unit = unit_get(player->unit_index);
	device_datum *device = device_get(device_index);
	real_point3d camera;

	unit_get_camera_position(player->unit_index, &camera);

	if (fast_vector_intersects_sphere(&camera, &unit->unit.aiming_vector, &device->object.bounding_sphere_center, (real)(device->object.bounding_sphere_radius))
		&& device_frontfacing(device_index, &camera, &unit->unit.aiming_vector)
		&& device_can_change_position(device_index))
	{
		player_set_action_result(player_index, _player_action_result_touch_device, device_index, NONE);
	}
}

bool unit_should_autopick_weapon(long unit_index, long weapon_index)
{
	weapon_datum *weapon = weapon_try_and_get(weapon_index);
	weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	long weapon_count = unit_get_weapon_count(unit_index);
	bool should_auto_pickup = false;

	should_auto_pickup = should_auto_pickup || (unit_approve_weapon_pickup(unit_index, weapon_index) && TEST_FLAG(definition->weapon.flags, _weapon_doesnt_count_toward_maximum_bit));
	should_auto_pickup = should_auto_pickup || weapon_count == 0;

	if (game_engine_running())
	{
		should_auto_pickup = should_auto_pickup || game_engine_force_autopickup(unit_index, weapon_index);
	}
	else
	{
		should_auto_pickup = should_auto_pickup || (unit_approve_weapon_pickup(unit_index, weapon_index) && weapon_count < MAXIMUM_WEAPONS_PER_PLAYER);
	}

	return should_auto_pickup;
}

static void player_examine_nearby_item(long player_index, long item_index)
{
	player_datum *player = player_get(player_index);
	unit_datum *unit = unit_get(player->unit_index);
	item_datum *item = item_get(item_index);

	if (item->object.parent_object_index == NONE && item->item.ignore_object_index != player->unit_index)
	{
		bool item_deleted = false;
		short weapon_index;

		for (weapon_index = 0; weapon_index < MAXIMUM_WEAPONS_PER_UNIT; weapon_index++)
		{
			long unit_weapon_index = unit->unit.weapon_object_indices[weapon_index];
			short rounds_picked_up;

			if (unit_weapon_index != NONE && weapon_handle_potential_inventory_item(unit_weapon_index, item_index, player->user_index, &rounds_picked_up))
			{
				if (rounds_picked_up > 0)
				{
					hud_picked_up_ammunition(player->user_index, weapon_get(unit_weapon_index)->definition_index, rounds_picked_up);
				}
				break;
			}
		}

		if (!item_deleted)
		{
			equipment_datum *equipment = equipment_try_and_get(item_index);

			if (equipment)
			{
				equipment_definition *definition = equipment_definition_get(equipment->definition_index);

				if (definition->equipment.powerup_type == _equipment_powerup_grenade)
				{
					if (unit_add_grenade_to_inventory(player->unit_index, item_index))
					{
						hud_picked_up_grenade(player->user_index, equipment->definition_index);
					}
				}
				else if (definition->equipment.powerup_type != _equipment_powerup_none)
				{
					long current_equipment_index = unit_get_current_equipment(player->unit_index);

					if (current_equipment_index == NONE)
					{
						player_handle_powerup_equipment(player_index, item_index);
					}
					else
					{
						equipment_definition *current_definition = equipment_definition_get(equipment->definition_index);

						if (definition->equipment.powerup_type != current_definition->equipment.powerup_type)
						{
							player_set_action_result(player_index, _player_action_result_swap_for_powerup, item_index, NONE);
						}
					}
				}
			}
		}

		if (!item_deleted)
		{
			weapon_datum *weapon = weapon_try_and_get(item_index);

			if (weapon && unit_can_use_weapon(player->unit_index, item_index))
			{
				weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
				bool any_trigger_is_down = TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit) || TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_secondary_trigger_bit);
				long current_weapon_index = unit_get_current_weapon(player->unit_index);
				long weapon_count = unit_get_weapon_count(player->unit_index);
				bool too_full_to_swap_weapons = false;

				if (weapon_count >= MAXIMUM_WEAPONS_PER_PLAYER && current_weapon_index != NONE && !TEST_FLAG(weapon_definition->weapon.flags, _weapon_doesnt_count_toward_maximum_bit))
				{
					weapon_datum *current_weapon = weapon_get(current_weapon_index);
					struct weapon_definition *current_definition = weapon_definition_get(current_weapon->definition_index);

					if (TEST_FLAG(current_definition->weapon.flags, _weapon_doesnt_count_toward_maximum_bit))
					{
						too_full_to_swap_weapons = true;
					}
				}

				if (any_trigger_is_down && TEST_FLAG(weapon_definition->weapon.flags, _weapon_must_be_readied_bit))
				{
				}
				else if (unit_should_autopick_weapon(player->unit_index, item_index))
				{
					if (unit_add_weapon_to_inventory(player->unit_index, item_index, _unit_add_weapon_as_current_weapon))
					{
						hud_picked_up_weapon(player->user_index, weapon_get(item_index)->definition_index);
						player_control_unzoom(player->user_index);
					}
				}
				else if (!too_full_to_swap_weapons && unit_approve_weapon_swap(player->unit_index, item_index))
				{
					weapon_datum *current_weapon = weapon_try_and_get(current_weapon_index);

					if (weapon_count == 1 && current_weapon && current_weapon->definition_index != weapon->definition_index)
					{
						player_set_action_result(player_index, _player_action_result_add_weapon_to_inventory, item_index, NONE);
					}
					else
					{
						player_set_action_result(player_index, _player_action_result_swap_for_weapon, item_index, NONE);
					}
				}
			}
		}
	}
}

static void player_reset_action_result(long player_index)
{
	player_datum *player = player_get(player_index);

	player->action_result = _player_action_result_reload;
	player->action_object_index = NONE;
}

static void player_set_action_result(long player_index, short action_result, long action_object_index, short action_seat_index)
{
	player_datum *player = player_get(player_index);
	bool replace;

	if (action_result == _player_action_result_flip_vehicle)
	{
		replace = true;
	}
	else if (player->action_result == action_result)
	{
		real_point3d *unit_position = &object_get(player->unit_index)->object.position;
		real_point3d *old_position = &object_get(player->action_object_index)->object.position;
		real_point3d *new_position = &object_get(action_object_index)->object.position;

		if (distance3d(unit_position, old_position) > distance3d(unit_position, new_position))
		{
			replace = true;
		}
		else
		{
			replace = false;
		}
	}
	else if (action_result > player->action_result)
	{
		replace = true;
	}
	else
	{
		replace = false;
	}

	if (replace)
	{
		player->action_result = action_result;
		player->action_object_index = action_object_index;
		player->action_seat_index = action_seat_index;
	}
}

static bool player_handle_weapon_swap(long player_index)
{
	player_datum *player = player_get(player_index);
	bool handled = false;

	switch (player->action_result)
	{
	case _player_action_result_add_weapon_to_inventory:
		if (unit_add_weapon_to_inventory(player->unit_index, player->action_object_index, _unit_add_weapon_as_current_weapon))
		{
			hud_picked_up_weapon(player->user_index, weapon_get(player->action_object_index)->definition_index);
		}
		break;
	case _player_action_result_swap_for_weapon:
		if (unit_action_submit(player->unit_index, _unit_action_weapon_drop) && unit_add_weapon_to_inventory(player->unit_index, player->action_object_index, _unit_add_weapon_as_current_weapon))
		{
			hud_picked_up_weapon(player->user_index, weapon_get(player->action_object_index)->definition_index);
			player_control_unzoom(player->user_index);
		}

		handled = true;
		break;
	}

	return handled;
}

static bool player_handle_action(long player_index)
{
	player_datum *player = player_get(player_index);
	bool handled = false;

	switch (player->action_result)
	{
	case _player_action_result_touch_device:
		device_touched(player->action_object_index, player->unit_index);
		handled = true;
		break;
	case _player_action_result_swap_for_powerup:
		unit_drop_current_equipment(player->unit_index);

		if (unit_add_equipment_to_inventory(player->unit_index, player->action_object_index, _unit_add_weapon_normally))
		{
			hud_picked_up_powerup(player->user_index, equipment_get(player->action_object_index)->definition_index);
		}

		handled = true;
		break;
	case _player_action_result_enter_vehicle:
	case _player_action_result_evict_from_vehicle:
	{
		long occupant_unit_index = NONE;

		if (unit_can_enter_seat(player->unit_index, player->action_object_index, player->action_seat_index, &occupant_unit_index))
		{
			unit_action_request request;

			request.type = _unit_action_vehicle_enter;
			request.vehicle_enter.vehicle_index = player->action_object_index;
			request.vehicle_enter.seat_index = player->action_seat_index;
			unit_action_submit(player->unit_index, request);
		}
		else if (occupant_unit_index != NONE)
		{
			unit_datum *occupant_unit = unit_get(occupant_unit_index);

			if (occupant_unit->unit.actor_index != NONE)
			{
				ai_try_vehicle_eviction(occupant_unit->unit.actor_index, player->unit_index, true);
			}
		}
		break;
	}
	case _player_action_result_flip_vehicle:
	{
		unit_datum *unit = unit_get(player->unit_index);
		vehicle_datum *vehicle = vehicle_get(player->action_object_index);

		unit->unit.last_vehicle_index = player->action_object_index;
		unit->unit.game_time_at_last_vehicle_exit = game_time_get();

		if (fabs(vehicle->object.forward.k) > 0.70710677f)
		{
			vehicle->vehicle.upending_type = _vehicle_upending_along_left + (vehicle->object.forward.k < 0.0f ? 1 : 0);
		}
		else
		{
			real_vector3d vector;
			real_matrix4x3 vehicle_matrix;
			real_matrix4x3 player_matrix;

			vector_from_points3d(&object_get_world_matrix(player->unit_index, &player_matrix)->position, &object_get_world_matrix(player->action_object_index, &vehicle_matrix)->position, &vector);
			cross_product3d(global_up3d, &vector, &vector);
			vehicle->vehicle.upending_type = _vehicle_upending_along_back + (dot_product3d(&vector, &vehicle->object.forward) > 0.0f ? 1 : 0);
		}

		SET_FLAG(vehicle->vehicle.flags, _vehicle_upending_bit, true);
		vehicle->vehicle.upending_ticks = 0;
		handled = true;
		break;
	}
	}

	return handled;
}

static void player_handle_powerup_equipment(long player_index, long equipment_index)
{
	player_datum *player = player_get(player_index);
	equipment_datum *equipment = equipment_get(equipment_index);
	equipment_definition *equipment_definition = equipment_definition_get(equipment->definition_index);
	short duration_in_ticks = (short)(equipment_definition->equipment.powerup_duration * TICKS_PER_SECOND);

	if (duration_in_ticks > 0)
	{
		bool picked_up = false;

		if (equipment_definition->equipment.powerup_type == _equipment_powerup_double_speed)
		{
			players_globals->players_are_double_speed_duration += duration_in_ticks;
			game_set_players_are_double_speed(true);
			picked_up = true;
		}
		else if (equipment_definition->equipment.powerup_type == _equipment_powerup_over_shield)
		{
			picked_up = object_double_charge_shield(player->unit_index);

			if (picked_up)
			{
				player_over_shield_screen_effect(player_index);
			}
		}
		else if (equipment_definition->equipment.powerup_type == _equipment_powerup_health)
		{
			picked_up = object_restore_body(player->unit_index);

			if (picked_up)
			{
				player_health_pack_screen_effect(player_index);
			}
		}
		else
		{
			short player_powerup_type;

			switch (equipment_definition->equipment.powerup_type)
			{
			case _equipment_powerup_active_camouflage:
				player_powerup_type = _player_powerup_active_camouflage;
				break;
			case _equipment_powerup_full_spectrum_vision:
				player_powerup_type = _player_powerup_full_spectrum_vision;
				break;
			default:
				match_halt(THIS_FILE, 2826);
				break;
			}

			picked_up = player_handle_powerup(player_index, player_powerup_type, duration_in_ticks);

			if (picked_up && player_powerup_type == _player_powerup_active_camouflage)
			{
				player_active_camo_screen_effect(player_index);
			}
		}

		if (picked_up)
		{
			hud_picked_up_powerup(player->user_index, equipment_get(equipment_index)->definition_index);

			if (player->user_index != NONE)
			{
				equipment_handle_pickup(equipment_index);
			}

			object_delete(equipment_index);
		}
	}
}

static void player_over_shield_screen_effect(long player_index)
{
	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->user_index != NONE)
		{
			static long screen_flash_type = _screen_flash_type_invert;
			static long fade_function = 0;
			static real duration = 2.0f;
			static real max_intensity = 1.0f;
			static real alpha = 0.0f;
			static real red = 0.8f;
			static real green = 0.0f;
			static real blue = 0.8f;
			screen_flash_definition screen_flash = { 0 };

			screen_flash.fade_function = (short)fade_function;
			screen_flash.type = (short)screen_flash_type;
			screen_flash.priority = _screen_flash_high_priority;
			screen_flash.duration = duration;
			screen_flash.max_intensity = max_intensity;
			screen_flash.zero_scale_factor = 0.0f;
			screen_flash.screen_flash_color.alpha = alpha;
			screen_flash.screen_flash_color.red = red;
			screen_flash.screen_flash_color.green = green;
			screen_flash.screen_flash_color.blue = blue;
			player_effect_screen_flash(player->user_index, &screen_flash, 1.0f);
		}
	}
}

static void player_active_camo_screen_effect(long player_index)
{
	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->user_index != NONE)
		{
			static long screen_flash_type = _screen_flash_type_darken;
			static long fade_function = 0;
			static real duration = 2.0f;
			static real max_intensity = 1.0f;
			static real alpha = 0.0f;
			static real red = 0.35f;
			static real green = 0.35f;
			static real blue = 0.0f;
			screen_flash_definition screen_flash = { 0 };

			screen_flash.fade_function = (short)fade_function;
			screen_flash.type = (short)screen_flash_type;
			screen_flash.priority = _screen_flash_high_priority;
			screen_flash.duration = duration;
			screen_flash.max_intensity = max_intensity;
			screen_flash.zero_scale_factor = 0.0f;
			screen_flash.screen_flash_color.alpha = alpha;
			screen_flash.screen_flash_color.red = red;
			screen_flash.screen_flash_color.green = green;
			screen_flash.screen_flash_color.blue = blue;
			player_effect_screen_flash(player->user_index, &screen_flash, 1.0f);
		}
	}
}

static void player_health_pack_screen_effect(long player_index)
{
	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->user_index != NONE)
		{
			screen_flash_definition screen_flash = { 0 };

			screen_flash.fade_function = 1;
			screen_flash.type = _screen_flash_type_tint;
			screen_flash.priority = _screen_flash_high_priority;
			screen_flash.duration = 2.0f;
			screen_flash.max_intensity = 0.5f;
			screen_flash.zero_scale_factor = 0.0f;
			screen_flash.screen_flash_color.alpha = 1.0f;
			screen_flash.screen_flash_color.red = 0.917647f;
			screen_flash.screen_flash_color.green = 0.917647f;
			screen_flash.screen_flash_color.blue = 0.917647f;
			player_effect_screen_flash(player->user_index, &screen_flash, 1.0f);
		}
	}
}

bool player_handle_powerup(long player_index, short powerup_type, short duration_in_ticks)
{
	player_datum *player = player_get(player_index);
	bool handled = false;

	match_assert(THIS_FILE, 2861, powerup_type>=0 && powerup_type<NUMBER_OF_PLAYER_POWERUPS);

	if (powerup_type == _player_powerup_active_camouflage)
	{
		long unit_index = player->unit_index;
		unit_datum *unit = unit_get(unit_index);

		if (TEST_FLAG(unit->unit.flags, _unit_active_camouflaged_bit))
		{
			return false;
		}
	}

	if (player->powerup_durations[powerup_type] == 0)
	{
		player_powerup_on(player_index, powerup_type);
	}
	else if (game_is_multiplayer())
	{
	}
	else
	{
		player_powerup_additional(player_index, powerup_type);
	}

	player->powerup_durations[powerup_type] += duration_in_ticks;
	handled = true;

	return handled;
}

void player_handle_powerup_minor(long player_index, short powerup_type, short minor_duration)
{
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 2906, powerup_type>=0 && powerup_type<NUMBER_OF_PLAYER_POWERUPS);

	if (player->powerup_durations[powerup_type] == 0)
	{
		player_powerup_on(player_index, powerup_type);
	}

	player->powerup_durations[powerup_type] = MAX(player->powerup_durations[powerup_type], minor_duration);
}

static void player_update_powerups(long player_index)
{
	player_datum *player = player_get(player_index);

	for (short powerup_type = 0; powerup_type < NUMBER_OF_PLAYER_POWERUPS; powerup_type++)
	{
		if (player->powerup_durations[powerup_type] > 0)
		{
			player->powerup_durations[powerup_type] -= 1;

			if (player->powerup_durations[powerup_type] == 0)
			{
				player_powerup_off(player_index, powerup_type);
			}
		}
	}
}

static void player_powerup_on(long player_index, short powerup_type)
{
	player_datum *player = player_get(player_index);
	unit_datum *unit = unit_get(player->unit_index);

	switch (powerup_type)
	{
	case _player_powerup_active_camouflage:
		SET_FLAG(unit->unit.flags, _unit_active_camouflaged_bit, true);
		unit->unit.cause_for_camo_regrowth = 0;
		break;
	}
}

static void player_powerup_additional(long player_index, short powerup_type)
{
	player_datum *player = player_get(player_index);
	unit_datum *unit = unit_get(player->unit_index);

	switch (powerup_type)
	{
	case _player_powerup_active_camouflage:
		SET_FLAG(unit->unit.flags, _unit_super_camouflaged_bit, true);
		break;
	}
}

static void player_powerup_off(long player_index, short powerup_type)
{
	player_datum *player = player_get(player_index);
	unit_datum *unit = unit_get(player->unit_index);

	switch (powerup_type)
	{
	case _player_powerup_active_camouflage:
		SET_FLAG(unit->unit.flags, _unit_active_camouflaged_bit, false);
		break;
	}
}

void players_handle_deleted_object(long object_index)
{
	object_datum *object = object_get(object_index);

	if (TEST_FLAG(_object_mask_unit, object->object.type))
	{
		c_data_iterator<player_datum> iterator;

		iterator.begin(player_data);
		while (iterator.next())
		{
			player_datum *player = iterator.get_datum();

			if (player->unit_index == object_index)
			{
				player_died(iterator.get_index());
			}
		}
	}
}

void players_debug_render(void)
{
	if (debug_render_player_teleport)
	{
		c_data_iterator<player_datum> iterator;

		iterator.begin(player_data);
		while (iterator.next())
		{
			player_datum *player = iterator.get_datum();
			long unit_index = player->unit_index;

			if (unit_index != NONE)
			{
				unit_datum *unit = unit_get(unit_index);
				real_point3d good_point;
				real ignored;

				biped_get_physics_pill(unit_index, &good_point, &ignored, &ignored);

				if (biped_fix_position(NONE, unit_index, &good_point, &good_point, 2.0f, false, true, true))
				{
					biped_definition *biped_definition = biped_definition_get(unit->definition_index);
					real_point3d base;
					real width;
					real height;
					real_vector3d height_vector;
					collision_result collision;

					biped_get_physics_pill(unit_index, &base, &height, &width);
					good_point.z += biped_definition->biped.collision_radius;
					scale_vector3d(global_up3d, height, &height_vector);

					if (collision_test_pill(FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_ignore_invisible_surfaces_bit) | FLAG(_collision_test_structure_bit) | FLAG(_collision_test_objects_scenery_bit), &good_point, &height_vector, width, unit_index, &collision))
					{
						OLD_render_debug_pill(false, &good_point, &height_vector, width, global_real_argb_red);
					}
					else
					{
						OLD_render_debug_pill(false, &good_point, &height_vector, width, global_real_argb_green);
					}
				}
			}
		}
	}
}

void test_player_teleport(long user_index, long source_user_index)
{
	long unit_index = USER_GET_UNIT_INDEX(user_index);
	long source_unit_index = USER_GET_UNIT_INDEX(source_user_index);

	if (unit_index != NONE && source_unit_index != NONE)
	{
		player_teleport_internal(player_index_from_unit_index(unit_index), source_unit_index, &unit_get(source_unit_index)->object.bounding_sphere_center);
	}
}
