/* ---------- headers */

/* The original was compiled with a precompiled header. Its contents are not known; the optimizer orders two calls here by the number of declarations
   it has seen, and these bring enough of them. */
#ifdef _XBOX
#include "cseries/system_headers.h"
#include <xonline.h>
#include <string>
#endif

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "achievements/achievement_manager.h"
#endif
#include "ai/ai.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "data_mining/data_mining.h"
#include "devices/device_controls.h"
#include "devices/devices.h"
#include "editor/editor_stubs.h"
#include "effects/effects.h"
#include "effects/player_effects.h"
#include "game/aim_assist.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_spawning.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/game_grief.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "game/multiplayer_game_hopper.h"
#include "game/player_control.h"
#include "game/player_training.h"
#include "game/players.h"
#include "input/input_xbox.h"
#include "interface/first_person_weapons.h"
#include "interface/hud.h"
#include "interface/motion_sensor.h"
#include "interface/new_hud.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_utilities.h"
#include "items/equipment.h"
#include "items/items.h"
#include "items/projectile_definitions.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_game.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_reporting.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "render/render_visibility_collection.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "saved_games/game_state_procs.h"
#include "saved_games/game_variant.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_player.h"
#include "simulation/game_interface/simulation_game_units.h"
#include "simulation/simulation.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "simulation/simulation.h"
#include "simulation/simulation_update.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/unicode.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "..\\game\\players.cpp"

static real const k_player_coop_respawn_time = 3.0f;
static real const k_player_maximum_tracking_time = 5.0f;
static real const k_player_telefrag_time = 3.0f;
static real const k_player_movement_facing_change_scale = 0.1f;
static real const k_minimum_dash_range = 0.9f;
static real const k_maximum_time_player_unit_in_illegal_position = 0.5f;
static real const k_examine_nearby_object_bonus = 0.3f;
static real const k_examine_nearby_object_multiplayer_bonus = 0.1f;
static real const k_sword_exploit_timer_length = 1.1f;
static real const k_ejection_vehicle_ban_time = 2.0f;

enum
{
	k_maximum_player_handicap = 3
};

enum
{
	k_player_action_primary_mask =
		FLAG(_player_action_primary_press_bit) |
		FLAG(_player_action_primary_held_bit) |
		FLAG(_player_action_primary_initiate_bit) |
		FLAG(_player_action_primary_release_bit),

	k_player_action_secondary_mask =
		FLAG(_player_action_secondary_press_bit) |
		FLAG(_player_action_secondary_held_bit) |
		FLAG(_player_action_secondary_initiate_bit) |
		FLAG(_player_action_secondary_release_bit)
};

enum
{
	_remap_pass_match_identifier = 0,
	_remap_pass_match_controller,
	_remap_pass_match_local,
	_remap_pass_match_any,
	k_number_of_remap_passes,

	k_number_of_remap_controller_passes = 3,
	k_number_of_remap_user_passes = 2
};

unsigned __int64 const k_unit_control_latch_mask =
	FLAG_64(_unit_control_vision_mode_bit) |
	FLAG_64(_unit_control_use_equipment_bit) |
	FLAG_64(_unit_control_melee_attack_bit) |
	FLAG_64(_unit_control_melee_lunge_bit) |
	FLAG_64(_unit_control_primary_weapon_power_toggle_bit) |
	FLAG_64(_unit_control_secondary_weapon_power_toggle_bit) |
	FLAG_64(_unit_control_throw_grenade_bit) |
	FLAG_64(_unit_control_reload_bit);

/* ---------- types */

struct players_global_data
{
	long players_in_game_count;
	bool all_dead;
	bool any_dead;
	bool input_inhibited;
	bool input_mostly_inhibited;
	short player_user_count;
	short player_controller_count;
	long player_user_mapping[k_number_of_users];
	long player_controller_mapping[k_number_of_controllers];
	unsigned long machine_valid_mask;
	s_machine_identifier machine_identifiers[k_maximum_machines];
	bool local_machine_exists;
	s_machine_identifier local_machine_identifier;
	long local_machine_index;
	short respawn_failure_reason;
	bool coop_respawn_desired;
	bool coop_respawn_forced;
	long coop_respawn_timer;
	short bsp_switch_trigger_volume_index;
	short bsp_switch_check_recursive_ticks;
	long bsp_switch_player_index;
	long pseudo_killed_unit_index;
	unsigned long combined_pvs[16];
	unsigned long combined_pvs_local[16];
};

/* ---------- prototypes */

static void player_submit_actions(long player_index, long unit_index, player_action *action);
static void player_submit_control(long player_index, long unit_index, player_action *action);
static void player_build_facing_vector_from_throttle(long player_index, real_vector3d const *desired_aiming_vector, real_vector2d const *desired_throttle, real_vector3d *out_facing_vector, real_vector3d *out_throttle);
static void player_build_axes_from_desired_facing(real_vector3d const *desired_facing_vector, real_vector3d const *current_facing_vector, real_vector3d *axes);
static bool player_should_rotate_facing(long player_index);
static void player_suppress_control(long player_index, long unit_index);
static void player_examine_nearby_objects(long player_index);
static void player_examine_nearby_item(long player_index, long item_index);
static bool player_should_auto_pickup_weapon(long player_index, long weapon_index);
static void player_consider_vehicle_interaction(long player_index, long vehicle_index, s_player_action_context *result);
static bool player_evaluate_interaction(long player_index, s_player_interaction const *interaction, s_player_interaction *current_interaction);
static void player_consider_biped_interaction(long player_index, long biped_index, s_player_action_context *result);
static void player_consider_control_interaction(long player_index, long control_index, s_player_action_context *result);
static void player_consider_weapon_interaction(long player_index, long weapon_index, s_player_action_context *result);
static bool player_try_to_swap_weapons(long player_index, unsigned long action_flags, bool primary_weapon, s_player_interaction const *interaction);
static bool player_try_to_put_away_weapon(long player_index, unsigned long action_flags, bool primary_weapon);
static bool player_try_to_drop_weapon(long player_index, unsigned long action_flags, bool primary_weapon);
static bool player_handle_interaction_press(long player_index, unsigned long action_flags, s_player_interaction const *interaction);
static bool player_handle_interaction_held(long player_index, unsigned long action_flags, s_player_interaction const *interaction);
static void player_handle_powerup_equipment(long player_index, long equipment_index);
static void player_set_user(long player_index, long user_index);
static void player_set_controller(long player_index, e_controller_index controller_index);
#ifdef DEBUG
static void players_verify(void);
#else
#define players_verify() ((void)0)
#endif
static void players_remap_local_machine(s_machine_identifier const *local_machine_identifier, game_player_options const *local_players);
static e_player_character_type player_remap_character_type(e_player_character_type character_type);
static void players_coop_desire_respawn(void);
static void players_coop_update_respawn(void);
static void player_mostly_input_inhibit(long player_index, player_action *action);
static void players_update_activation(void);
static void player_validate_configuration(long player_index, s_player_configuration *configuration_data);
static void player_reset(long player_index, bool initial_creation, game_player_options const *options);
static void player_teleport_on_bsp_switch(long player_index, long source_unit_index, real_point3d const *position, real_point3d const *vehicle_position);
static bool player_teleport_internal(long player_index, long source_unit_index, real_point3d const *position, bool play_coop_spawn_effect);
static void player_pseudo_kill(long player_index, long source_unit_index);
static void player_user_mapping_reset(void);
static void player_leave_game_internal(long player_index);
static void player_update_powerups(long player_index);
static void player_powerup_on(long player_index, short powerup_type);
static void player_powerup_additional(long player_index, short powerup_type);
static void player_powerup_off(long player_index, short powerup_type);
static void players_death_status_update(void);
static void players_store_persistent_weapon(long weapon_index, s_persistent_campaign_weapon *campaign_weapon);
static long players_build_weapon_from_persistent_campaign_data(s_persistent_campaign_weapon const *campaign_weapon, long unit_index, bool *invalid_weapon_found);
static void player_predict_spawn(long player_index);
static void find_player_character_unit_and_variant_info(long player_index, long *out_unit_definition_index, string_id *out_unit_variant_name);
static void player_prepare_action(long player_index, player_action *action);

/* ---------- globals */

s_data_array *player_data;
players_global_data *players_globals;
long override_player_character_type = NONE;

static profile_section profile_section_players_update_before_game = { "players_update_before_game", NONE, true };
static profile_section profile_section_players_update_after_game = { "players_update_after_game", NONE, true };

static profile_section profile_section_player_died = { "player_died", NONE, true };
static profile_section profile_section_player_find_action_context = { "player_find_action_context", NONE, true };
static profile_section profile_section_player_predict_spawn = { "player_predict_spawn", NONE, true };

bool disable_player_rotation = false;
bool debug_render_player_teleport;
bool debug_render_players;
real player_rotation_scale = k_player_movement_facing_change_scale;

/* ---------- code */

void players_initialize(void)
{
	player_data = data_new("players", k_maximum_players, sizeof(player_datum), 0, THIS_FILE, 271, g_gamestate_allocation);
	players_globals = (players_global_data *)game_state_malloc("players globals", NULL, sizeof(players_global_data));

	player_user_mapping_reset();
}

void players_dispose(void)
{
	if (player_data != NULL)
	{
		player_data = NULL;
	}

	if (players_globals != NULL)
	{
		players_globals = NULL;
	}
}

void players_initialize_for_new_map(void)
{
	if (main_game_reset_in_progress())
	{
		/* the players survive a reset */
	}
	else
	{
#ifndef TAG_BUILD
		match_assert(THIS_FILE, 309, !simulation_reset_in_progress());
#endif

		csmemset(players_globals, 0, sizeof(players_global_data));
		player_user_mapping_reset();
		players_globals->bsp_switch_trigger_volume_index = NONE;
		players_globals->pseudo_killed_unit_index = NONE;
		players_globals->respawn_failure_reason = _player_respawn_failure_none;
		data_make_valid(player_data);
		players_verify();
#ifndef TAG_BUILD
		ai_players_reset();
#endif
		players_globals->local_machine_index = NONE;
	}
}

void players_dispose_from_old_map(void)
{
	if (main_game_reset_in_progress())
	{
		/* the players survive a reset */
	}
	else
	{
#ifndef TAG_BUILD
		match_assert(THIS_FILE, 346, !simulation_reset_in_progress());
#endif

		data_make_invalid(player_data);
#ifndef TAG_BUILD
		ai_players_reset();
#endif
		players_globals->players_in_game_count = 0;
		player_user_mapping_reset();
		players_verify();
	}
}

void players_initialize_for_new_structure_bsp(void)
{
}

void players_dispose_from_old_structure_bsp(void)
{
}

void players_initialize_for_saved_game(long game_state_proc_flags)
{
#ifndef TAG_BUILD
	if (TEST_BIT(game_state_proc_flags, _rebuild_players_bit))
	{
		s_machine_identifier local_machine_identifier;
		long local_player_count;
		game_player_options local_players[k_maximum_players];

		user_interface_build_local_machine_and_players(&local_machine_identifier, &local_player_count, local_players);
		players_remap_local_machine(&local_machine_identifier, local_players);
	}
#endif
}

void player_positions_initialize(void)
{
}

void player_positions_dispose(void)
{
}

void player_positions_initialize_for_new_map(void)
{
}

void player_positions_dispose_from_old_map(void)
{
}

void player_positions_initialize_for_new_structure_bsp(void)
{
	if (players_globals->bsp_switch_trigger_volume_index != NONE)
	{
		scenario const *scenario = global_scenario_get();
		scenario_bsp_switch_trigger_volume *trigger = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 430, scenario)->bsp_switch_trigger_volumes, players_globals->bsp_switch_trigger_volume_index, scenario_bsp_switch_trigger_volume);
		player_datum const *switching_player = player_get(players_globals->bsp_switch_player_index);

		match_assert(THIS_FILE, 433, trigger);

		if (trigger->cutscene_flag_indices[1] != NONE)
		{
			real_vector3d offset;
			real_point3d const *destination = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 441, scenario)->cutscene_flags, trigger->cutscene_flag_indices[1], scenario_cutscene_flag)->position;
			real_point3d const *source;

			if (trigger->cutscene_flag_indices[0] != NONE)
			{
				source = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 446, scenario)->cutscene_flags, trigger->cutscene_flag_indices[0], scenario_cutscene_flag)->position;
			}
			else
			{
				scenario_trigger_volume *trigger_volume = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 450, scenario)->trigger_volumes, trigger->trigger_volume_index, scenario_trigger_volume);

				match_assert(THIS_FILE, 453, trigger_volume && trigger_volume->object_name_index==NONE);
				source = &trigger_volume->position;
			}

			vector_from_points3d(source, destination, &offset);
			object_marker_begin();

			{
				c_data_iterator<player_datum> player_iterator;
				player_iterator.begin(player_data);
				while (player_iterator.next())
				{
					player_datum *player = player_iterator.get_datum();

					if (player->unit_index != NONE)
					{
						long object_index = object_get_ultimate_parent(player->unit_index);

						if (object_mark(object_index))
						{
							real_point3d origin;

							object_get_origin(object_index, &origin);
							point_from_line3d(&origin, &offset, 1.0f, &origin);
							object_set_position(object_index, &origin, NULL, NULL, NULL);
						}
					}
				}
			}

			object_marker_end();
		}

		if (players_globals->players_in_game_count > 1)
		{
			bool use_good_point = false;
			bool use_good_vehicle_point = false;
			real_point3d safe_point;
			real_point3d vehicle_garage_point;

			if (trigger->cutscene_flag_indices[2] != NONE)
			{
				scenario_cutscene_flag *cutscene_flag = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 500, scenario)->cutscene_flags, trigger->cutscene_flag_indices[2], scenario_cutscene_flag);
				real offset = 0.0f;
				real_point3d test_point = cutscene_flag->position;

				/* an original bug: neither offset nor point changes, so a flag inside of a wall makes this loop endless */
				while (offset < 0.3f)
				{
					if (!collision_test_point(FLAG(_collision_test_structure_bit) | FLAG(_collision_test_instanced_geometry_bit) | FLAG(_collision_test_front_facing_surfaces_bit), &test_point, NONE, NONE))
					{
						use_good_point = true;
						safe_point = test_point;
						break;
					}
				}
			}

			if (trigger->cutscene_flag_indices[3] != NONE)
			{
				scenario_cutscene_flag *cutscene_flag = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 519, scenario)->cutscene_flags, trigger->cutscene_flag_indices[3], scenario_cutscene_flag);
				match_assert(THIS_FILE, 520, cutscene_flag);
				real offset = 0.0f;
				real_point3d test_point = cutscene_flag->position;

				/* an original bug: neither offset nor point changes, so a flag inside of a wall makes this loop endless */
				while (offset < 0.3f)
				{
					if (!collision_test_point(FLAG(_collision_test_structure_bit) | FLAG(_collision_test_instanced_geometry_bit) | FLAG(_collision_test_front_facing_surfaces_bit), &test_point, NONE, NONE))
					{
						use_good_vehicle_point = true;
						vehicle_garage_point = test_point;
						vehicle_garage_point.z += 1.0f;
						break;
					}
				}
			}

			{
				real_point3d biped_position;
				real height;
				real width;

				biped_get_physics_pill(switching_player->unit_index, &biped_position, &height, &width);

				if (use_good_point)
				{
					safe_point.z += width;
				}
				else if (!collision_test_point(FLAG(_collision_test_structure_bit) | FLAG(_collision_test_instanced_geometry_bit) | FLAG(_collision_test_front_facing_surfaces_bit), &biped_position, NONE, NONE))
				{
					safe_point = biped_position;
					use_good_point = true;
				}
			}

			if (use_good_point)
			{
				c_data_iterator<player_datum> player_iterator;
				player_iterator.begin(player_data);
				while (player_iterator.next())
				{
					long player_index = player_iterator.get_index();

					if (player_index != players_globals->bsp_switch_player_index)
					{
#ifndef TAG_BUILD
						ai_handle_player_bsp_teleport(player_index, global_structure_bsp_index_get());
#endif
						player_teleport_on_bsp_switch(player_index, switching_player->unit_index, &safe_point, use_good_vehicle_point ? &vehicle_garage_point : NULL);
					}
				}
			}
			else
			{
				error(_error_silent, "### WARNING couldn't find a safe point in the bsp to teleport to");
			}
		}

		players_globals->bsp_switch_trigger_volume_index = NONE;
	}

	{
		c_data_iterator<player_datum> player_iterator;
		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			player->cluster_index = NONE;
		}
	}

	players_death_status_update();
}

void player_positions_dispose_from_old_structure_bsp(void)
{
}

void player_positions_detach_from_map(void)
{
}

void players_detach_from_map(void)
{
	c_data_iterator<player_datum> player_iterator;
	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (!TEST_BIT(player->flags, _player_left_game_bit))
		{
			game_player_options player_options;

			csmemset(&player_options, 0, sizeof(player_options));
			player_options.valid = true;
			player_options.machine_identifier = player->machine_identifier;
			player_options.user_index = player->machine_user_index;
			player_options.controller_index = player->machine_controller_index;
			player_options.player_identifier = player->player_identifier;
			player_options.configuration = player->desired_configuration;

			player_left_game(player_iterator.get_index());
			player_rejoined_game(player_iterator.get_index(), &player_options);
		}

#ifndef TAG_BUILD
		if (simulation_reset_in_progress())
		{
			/* the simulation decides where the player goes */
		}
		else
#endif
		{
			SET_BIT(player->flags, _player_initial_spawn_bit, true);
		}
	}
}

long player_new(long player_array_index, game_player_options const *options)
{
	match_assert(THIS_FILE, 675, player_array_index>=0 && player_array_index<k_maximum_players);
	match_assert(THIS_FILE, 677, options);
	match_assert(THIS_FILE, 678, options->valid);

	players_verify();

	long player_index = datum_new_at_absolute_index(player_data, player_array_index);

	if (player_index != NONE)
	{
		player_reset(player_index, true, options);
		player_get(player_index)->spawn_count = 0;

		if (!options->player_left_game)
		{
			players_globals->players_in_game_count += 1;
#ifndef TAG_BUILD
			simulation_player_joined_game(player_index);
			ai_player_state_create(player_index);
#endif
			game_engine_player_added(player_index);
		}

		players_verify();
	}
	else
	{
		error(_error_silent, "### ERROR player_new() failed at index #%d", player_index);
	}

	return player_index;
}

void player_set_configuration(long player_index, s_player_configuration const *configuration_data)
{
	player_datum *player = player_get(player_index);
	s_player_configuration previous_desired_configuration;
	s_player_configuration previous_configuration;
	s_player_configuration clean_configuration_data;

	match_assert(THIS_FILE, 825, configuration_data);

	previous_desired_configuration = player->desired_configuration;
	previous_configuration = player->configuration;

	player->desired_configuration = *configuration_data;

	clean_configuration_data = *configuration_data;
	player_validate_configuration(player_index, &clean_configuration_data);
	game_engine_player_prepare_to_change_team(player_index, clean_configuration_data.team_index);
	player->configuration = clean_configuration_data;

	NETWORK_EVENT(_network_event_level_message, ("game:players: player 0x%08X set configuration (team previous desired/actual %d/%d new desired/actual %d/%d)",
		player_index,
		previous_desired_configuration.team_index,
		previous_configuration.team_index,
		player->desired_configuration.team_index,
		player->configuration.team_index));

	if (ustrncmp(previous_configuration.name, player->configuration.name, NUMBEROF(previous_configuration.name)) != 0)
	{
		game_engine_player_changed_names(player_index, previous_configuration.name, player->configuration.name);
	}

	if (previous_configuration.team_index != player->configuration.team_index)
	{
		game_engine_player_changed_teams(player_index, previous_configuration.team_index, player->configuration.team_index);
	}

	if (previous_configuration.handicap_level != player->configuration.handicap_level)
	{
		game_engine_player_changed_handicap_levels(player_index, previous_configuration.handicap_level, player->configuration.handicap_level);
	}

	if (player->unit_index != NONE)
	{
		player_copy_object_appearance(player_index, player->unit_index);
	}
}

static void player_validate_configuration(long player_index, s_player_configuration *configuration_data)
{
	scenario const *scenario = global_scenario_get();
	s_game_globals *globals = scenario_get_game_globals();

	if (game_is_campaign())
	{
		long player_character_type = _player_character_type_masterchief;

		for (long starting_location_index = 0; starting_location_index < scenario->players.count; starting_location_index++)
		{
			scenario_player *starting_location = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 735, scenario)->players, starting_location_index, scenario_player);

			if (starting_location->campaign_player_type != NONE)
			{
				player_character_type = starting_location->campaign_player_type;
				break;
			}
		}

		configuration_data->team_index = _campaign_team_player;
		configuration_data->appearance.player_character_type = (e_player_character_type)player_character_type;
	}
	else if (game_is_multiplayer())
	{
		e_player_character_type player_character_type;

		switch (configuration_data->appearance.player_character_type)
		{
		case _player_character_type_dervish:
		case _player_character_type_elite:
			player_character_type = _player_character_type_elite;
			break;
		default:
			player_character_type = _player_character_type_spartan;
			break;
		}

		configuration_data->appearance.player_character_type = player_character_type;
	}

	if (override_player_character_type >= 0 && override_player_character_type < k_player_character_type_count)
	{
		configuration_data->appearance.player_character_type = (e_player_character_type)override_player_character_type;
	}

	if (configuration_data->appearance.player_character_type != NONE)
	{
		configuration_data->appearance.player_character_type = (e_player_character_type)PIN(configuration_data->appearance.player_character_type, 0, globals->player_representation.count - 1);
	}

	if (configuration_data->displayed_skill != NONE)
	{
		configuration_data->displayed_skill = PIN(configuration_data->displayed_skill, 0, k_maximum_player_skill_level);
	}

	if (configuration_data->overall_skill != NONE)
	{
		configuration_data->overall_skill = PIN(configuration_data->overall_skill, 0, k_maximum_player_skill_level);
	}

#ifndef TAG_BUILD
	configuration_data->handicap_level = PIN(configuration_data->handicap_level, 0, k_maximum_player_handicap);
#endif

	if (!IN_RANGE(configuration_data->bungienet_user_role, 0, k_bungienet_user_count - 1))
	{
		configuration_data->bungienet_user_role = _bungienet_user_unknown;
	}

	game_engine_player_configuration_cleanup(player_index, configuration_data);

	match_assert(THIS_FILE, 810, configuration_data->team_index==NONE || (configuration_data->team_index>=0 && configuration_data->team_index<k_maximum_teams));
	match_assert(THIS_FILE, 811, configuration_data->appearance.player_character_type==NONE || (configuration_data->appearance.player_character_type>=0 && configuration_data->appearance.player_character_type<globals->player_representation.count));
}

void player_left_game(long player_index)
{
	player_leave_game_internal(player_index);
	players_verify();
}

void player_rejoined_game(long player_index, game_player_options const *options)
{
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 896, memcmp(&player->player_identifier, &options->player_identifier, sizeof(player->player_identifier))==0);
	match_assert(THIS_FILE, 897, TEST_BIT(player->flags, _player_left_game_bit));
	match_assert(THIS_FILE, 898, player->machine_index==NONE);
	match_assert(THIS_FILE, 899, player->user_index==NONE);
	match_assert(THIS_FILE, 900, player->controller_index==k_no_controller);
	match_assert(THIS_FILE, 901, player->unit_index==NONE);
	match_assert(THIS_FILE, 902, !options->player_left_game);

	player_reset(player_index, false, options);

	players_globals->players_in_game_count += 1;
#ifndef TAG_BUILD
	simulation_player_joined_game(player_index);
#endif
	game_engine_player_rejoined(player_index);
	players_verify();
}

void player_copy_object_appearance(long player_index, long object_index)
{
	player_datum *player = player_get(player_index);
	object_datum *object = object_get(object_index);

	if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit))
	{
		unit_datum *unit = (unit_datum *)object;
		unit->unit.team_index = player->configuration.team_index;
	}

	object->object.emblem_info = player->configuration.appearance.emblem_info;
	if (false)
	{
		object->object.emblem_info.flags.set(_emblem_info_flag_always_visible, true);
	}

	{
		real_rgb_color change_colors[NUMBER_OF_OBJECT_CHANGE_COLORS];

		if (game_engine_get_change_colors(&player->configuration.appearance, player->configuration.team_index, change_colors))
		{
			object_set_base_change_color_by_index(object_index, _object_change_color_primary, &change_colors[_object_change_color_primary]);
			object_set_base_change_color_by_index(object_index, _object_change_color_secondary, &change_colors[_object_change_color_secondary]);
			object_set_base_change_color_by_index(object_index, _object_change_color_tertiary, &change_colors[_object_change_color_tertiary]);
			object_set_base_change_color_by_index(object_index, _object_change_color_quaternary, &change_colors[_object_change_color_quaternary]);
		}
		else
		{
			object_set_initial_change_colors(object_index, 0, NULL);
		}
	}

	if (false)
	{
		object_set_base_change_color_by_index(object_index, _object_change_color_primary, global_real_rgb_black);
		object_set_base_change_color_by_index(object_index, _object_change_color_secondary, global_real_rgb_red);
	}
}

void player_setup_object_appearance(long player_index, object_placement_data *out_placement_data)
{
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 980, out_placement_data);

	out_placement_data->emblem_info = player->configuration.appearance.emblem_info;
	if (false)
	{
		out_placement_data->emblem_info.flags.set(_emblem_info_flag_always_visible, true);
	}

	if (game_engine_get_change_colors(&player->configuration.appearance, player->configuration.team_index, out_placement_data->change_color_overrides))
	{
		out_placement_data->change_color_override_mask |= MASK(NUMBER_OF_OBJECT_CHANGE_COLORS);
	}

	if (false)
	{
		out_placement_data->change_color_override_mask |= FLAG(_object_change_color_primary) | FLAG(_object_change_color_secondary);
		out_placement_data->change_color_overrides[_object_change_color_primary] = *global_real_rgb_black;
		out_placement_data->change_color_overrides[_object_change_color_secondary] = *global_real_rgb_red;
	}
}

static void player_reset(long player_index, bool initial_creation, game_player_options const *options)
{
	player_datum *player = player_get(player_index);
	long machine_index = NONE;

	match_assert(THIS_FILE, 1016, options);
	match_assert(THIS_FILE, 1017, options->valid);

	if (options->player_left_game)
	{
		match_assert(THIS_FILE, 1021, options->user_index==NONE);
		match_assert(THIS_FILE, 1022, options->controller_index==k_no_controller);
		match_assert(THIS_FILE, 1023, memcmp(&options->machine_identifier, g_zero_buffer, sizeof(s_machine_identifier))==0);
	}
	else
	{
		match_assert(THIS_FILE, 1029, options->user_index>=0 && options->user_index<k_number_of_users);
		match_assert(THIS_FILE, 1030, options->controller_index>=0 && options->controller_index<k_number_of_controllers);

		for (long test_machine_index = 0; test_machine_index < k_maximum_machines; test_machine_index++)
		{
			if (TEST_BIT(players_globals->machine_valid_mask, test_machine_index)
				&& memcmp(&options->machine_identifier, &players_globals->machine_identifiers[test_machine_index], sizeof(s_machine_identifier)) == 0)
			{
				machine_index = test_machine_index;
				break;
			}
		}

		match_assert(THIS_FILE, 1044, machine_index!=NONE);
	}

	for (long test_controller_index = 0; test_controller_index < k_number_of_controllers; test_controller_index++)
	{
		match_assert(THIS_FILE, 1052, players_globals->player_controller_mapping[test_controller_index]!=player_index);
	}

	for (long test_user_index = 0; test_user_index < k_number_of_users; test_user_index++)
	{
		match_assert(THIS_FILE, 1057, players_globals->player_user_mapping[test_user_index]!=player_index);
	}

	{
		c_data_iterator<player_datum> iterator;
		iterator.begin(player_data);
		while (iterator.next())
		{
			player_datum *test_player = iterator.get_datum();

			if (iterator.get_index() != player_index)
			{
				match_assert(THIS_FILE, 1075, test_player!=player);
				match_assert(THIS_FILE, 1076, memcmp(&test_player->player_identifier, &options->player_identifier, sizeof(test_player->player_identifier))!=0);
			}
		}
	}

	player->flags = 0;
	SET_BIT(player->flags, _player_initial_spawn_bit, initial_creation);
	player->left_game_time = NONE;
	player->player_identifier = options->player_identifier;
	player->machine_index = (short)machine_index;
	player->machine_identifier = options->machine_identifier;
	player->machine_user_index = options->user_index;
	player->machine_controller_index = options->controller_index;
	player->user_index = NONE;
	player->controller_index = k_no_controller;
	player->unit_index = NONE;
	player->dead_unit_index = NONE;
	player->failed_teleport_unit_index = NONE;
	player->illegal_position_timer = 0;
	player->cluster_index = NONE;
	player->aim_assist_object_index = NONE;
	player->sprint_decay_timer = 0;
	player->sprint_timer = 0;
	player->recently_spawned_timer = 0;
	player->cached_target_object_index = NONE;
	player->cached_target_model_target_index = NONE;
	player->cached_target_untargeted_ticks = 0;
	player->multiplayer.speed_multiplier = 1.0f;
	player->multiplayer.teleporter_index = NONE;
	player->multiplayer.player_display_index = NONE;
	player->multiplayer.last_betrayer_player_index = NONE;
	player->multiplayer.without_unit_timer = 0;
	player->multiplayer.with_unit_timer = NONE;
	player->time_of_betrayal = 0;

	for (long shot_index = 0; shot_index < k_shot_entries_per_player; shot_index++)
	{
		player->shot_info[shot_index].shot_id = NONE;
	}

	player_set_configuration(player_index, &options->configuration);

	if (player->machine_index != NONE && player->machine_index == players_globals->local_machine_index)
	{
		match_assert(THIS_FILE, 1135, players_globals->local_machine_exists);
		match_assert(THIS_FILE, 1136, memcmp(&players_globals->local_machine_identifier, &options->machine_identifier, sizeof(s_machine_identifier))==0);

		player_set_user(player_index, options->user_index);
		player_set_controller(player_index, options->controller_index);
	}

	if (options->player_left_game)
	{
		SET_BIT(player->flags, _player_left_game_bit, true);
		player->left_game_time = game_time_get();
	}

	players_verify();
}

void player_swap(long player1_index, long player2_index)
{
	player_datum *player1 = (player_datum *)datum_try_and_get_absolute(player_data, player1_index);
	player_datum *player2 = (player_datum *)datum_try_and_get_absolute(player_data, player2_index);
	player_datum player1_copy;
	player_datum player2_copy;
	long player1_old_index = NONE;
	long player1_new_index = NONE;
	long player2_old_index = NONE;
	long player2_new_index = NONE;

	match_assert(THIS_FILE, 1172, player1!=NULL || player2!=NULL);

	if (player1 != NULL)
	{
		match_assert(THIS_FILE, 1177, TEST_BIT(player1->flags, _player_left_game_bit));
		match_assert(THIS_FILE, 1178, player1->unit_index==NONE);

		player1_old_index = datum_absolute_index_to_index(player_data, player1_index);
		player1_copy = *player1;
		datum_delete(player_data, player1_old_index);
	}

	if (player2 != NULL)
	{
		match_assert(THIS_FILE, 1187, TEST_BIT(player2->flags, _player_left_game_bit));
		match_assert(THIS_FILE, 1188, player2->unit_index==NONE);

		player2_old_index = datum_absolute_index_to_index(player_data, player2_index);
		player2_copy = *player2;
		datum_delete(player_data, player2_old_index);
	}

	if (player1_old_index != NONE)
	{
		player1_new_index = datum_new_at_absolute_index(player_data, player2_index);
		player1 = player_get(player1_new_index);
		*player1 = player1_copy;
		player1->identifier = (short)DATUM_INDEX_TO_IDENTIFIER(player1_new_index);
	}

	if (player2_old_index != NONE)
	{
		player2_new_index = datum_new_at_absolute_index(player_data, player1_index);
		player2 = player_get(player2_new_index);
		*player2 = player2_copy;
		player2->identifier = (short)DATUM_INDEX_TO_IDENTIFIER(player2_new_index);
	}

	game_engine_player_indices_swapped(player1_index, player2_index);

	if (player1_old_index != NONE)
	{
		game_engine_player_changed_indices(player1_old_index, player1_new_index);
#ifndef TAG_BUILD
		ai_player_state_delete(player1_old_index);
		ai_player_state_create(player1_new_index);
#endif
	}

	if (player2_old_index != NONE)
	{
		game_engine_player_changed_indices(player2_old_index, player2_new_index);
#ifndef TAG_BUILD
		ai_player_state_delete(player2_old_index);
		ai_player_state_create(player2_new_index);
#endif
	}

	players_verify();
}

void player_delete(long player_index)
{
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 1248, TEST_BIT(player->flags, _player_left_game_bit));

#ifndef TAG_BUILD
	ai_player_state_delete(player_index);
#endif
	player_set_unit_index(player_index, NONE);
	player_set_user(player_index, NONE);
	player_set_controller(player_index, k_no_controller);
	datum_delete(player_data, player_index);
	game_engine_player_deleted(player_index);
	objects_handle_deleted_player(player_index);
	players_verify();
}

void players_get_machines(unsigned long *machine_valid_mask, s_machine_identifier *machine_identifiers)
{
	match_assert(THIS_FILE, 1278, machine_valid_mask);
	match_assert(THIS_FILE, 1279, machine_identifiers);

	*machine_valid_mask = players_globals->machine_valid_mask;
	csmemcpy(machine_identifiers, players_globals->machine_identifiers, sizeof(players_globals->machine_identifiers));
}

void players_set_machines(unsigned long new_machine_valid_mask, s_machine_identifier const *new_machine_identifiers)
{
	s_machine_identifier old_machine_identifiers[k_maximum_machines];
	unsigned long old_machine_valid_mask;

	match_assert(THIS_FILE, 1299, VALID_BITS(new_machine_valid_mask, k_maximum_machines));
	match_assert(THIS_FILE, 1300, new_machine_identifiers);

	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		if (TEST_BIT(new_machine_valid_mask, machine_index))
		{
			for (long other_machine_index = 0; other_machine_index < k_maximum_machines; other_machine_index++)
			{
				if (other_machine_index != machine_index && TEST_BIT(new_machine_valid_mask, other_machine_index))
				{
					match_assert(THIS_FILE, 1314, memcmp(&new_machine_identifiers[machine_index], &new_machine_identifiers[other_machine_index], sizeof(struct s_machine_identifier))!=0);
				}
			}
		}
	}

	old_machine_valid_mask = players_globals->machine_valid_mask;
	csmemcpy(old_machine_identifiers, players_globals->machine_identifiers, sizeof(old_machine_identifiers));

	{
		long new_machine_indices[k_maximum_machines];

		csmemset(new_machine_indices, NONE, sizeof(new_machine_indices));

		for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
		{
			if (TEST_BIT(old_machine_valid_mask, machine_index))
			{
				for (long new_machine_index = 0; new_machine_index < k_maximum_machines; new_machine_index++)
				{
					if (TEST_BIT(new_machine_valid_mask, new_machine_index)
						&& memcmp(&new_machine_identifiers[new_machine_index], &old_machine_identifiers[machine_index], sizeof(s_machine_identifier)) == 0)
					{
						new_machine_indices[machine_index] = new_machine_index;
						break;
					}
				}
			}
		}

		{
			c_data_iterator<player_datum> player_iterator;
			player_iterator.begin(player_data);
			while (player_iterator.next())
			{
				player_datum *player = player_iterator.get_datum();

				match_assert(THIS_FILE, 1361, TEST_BIT(player->flags, _player_left_game_bit)==(player->machine_index==NONE));

				if (player->machine_index != NONE)
				{
					long new_machine_index = new_machine_indices[player->machine_index];

					match_assert(THIS_FILE, 1367, player->machine_index>=0 && player->machine_index<k_maximum_machines);
					match_assert(THIS_FILE, 1368, TEST_BIT(old_machine_valid_mask, player->machine_index));
					match_assert(THIS_FILE, 1369, memcmp(&player->machine_identifier, &old_machine_identifiers[player->machine_index], sizeof(player->machine_identifier))==0);

					if (new_machine_index == NONE)
					{
						player_leave_game_internal(player_iterator.get_index());
					}
				}
			}
		}

		players_globals->machine_valid_mask = new_machine_valid_mask;
		csmemcpy(players_globals->machine_identifiers, new_machine_identifiers, sizeof(players_globals->machine_identifiers));

		{
			c_data_iterator<player_datum> player_iterator;
			player_iterator.begin(player_data);
			while (player_iterator.next())
			{
				player_datum *player = player_iterator.get_datum();

				match_assert(THIS_FILE, 1393, TEST_BIT(player->flags, _player_left_game_bit)==(player->machine_index==NONE));

				if (player->machine_index != NONE)
				{
					long new_machine_index = new_machine_indices[player->machine_index];

					match_assert(THIS_FILE, 1399, player->machine_index>=0 && player->machine_index<k_maximum_machines);
					match_assert(THIS_FILE, 1400, TEST_BIT(old_machine_valid_mask, player->machine_index));
					match_assert(THIS_FILE, 1401, memcmp(&player->machine_identifier, &old_machine_identifiers[player->machine_index], sizeof(player->machine_identifier))==0);

					if (new_machine_index != NONE)
					{
						match_assert(THIS_FILE, 1406, new_machine_index>=0 && new_machine_index<k_maximum_machines);
						match_assert(THIS_FILE, 1407, TEST_BIT(players_globals->machine_valid_mask, new_machine_index));
						match_assert(THIS_FILE, 1408, memcmp(&player->machine_identifier, &players_globals->machine_identifiers[new_machine_index], sizeof(player->machine_identifier))==0);

						player->machine_index = (short)new_machine_index;
					}
				}
			}
		}
	}

	if (players_globals->local_machine_exists)
	{
		long new_local_machine_index = NONE;

		for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
		{
			if (TEST_BIT(new_machine_valid_mask, machine_index)
				&& memcmp(&new_machine_identifiers[machine_index], &players_globals->local_machine_identifier, sizeof(s_machine_identifier)) == 0)
			{
				new_local_machine_index = machine_index;
				break;
			}
		}

		if (new_local_machine_index == NONE)
		{
			/* the local machine is not in the game yet, or not any more */
		}
		else if (players_globals->local_machine_index == NONE)
		{
			players_set_local_machine(&players_globals->local_machine_identifier);
		}
		else
		{
			players_globals->local_machine_index = new_local_machine_index;
		}
	}

	players_verify();
}

bool players_get_local_machine(s_machine_identifier *local_machine_identifier)
{
	match_assert(THIS_FILE, 1460, local_machine_identifier);

	if (players_globals->local_machine_exists)
	{
		*local_machine_identifier = players_globals->local_machine_identifier;
	}

	return players_globals->local_machine_exists;
}

void players_set_local_machine(s_machine_identifier const *local_machine_identifier)
{
	bool local_machine_exists = local_machine_identifier != NULL;
	long local_machine_index = NONE;

	if (local_machine_identifier)
	{
		for (long test_machine_index = 0; test_machine_index < k_maximum_machines; test_machine_index++)
		{
			if (TEST_BIT(players_globals->machine_valid_mask, test_machine_index)
				&& csmemcmp(local_machine_identifier, &players_globals->machine_identifiers[test_machine_index], sizeof(s_machine_identifier)) == 0)
			{
				match_assert(THIS_FILE, 1485, local_machine_index==NONE);
				local_machine_index = test_machine_index;
			}
		}
	}

	if (local_machine_exists != players_globals->local_machine_exists
		|| (local_machine_exists && csmemcmp(local_machine_identifier, &players_globals->local_machine_identifier, sizeof(s_machine_identifier)) != 0)
		|| local_machine_index != players_globals->local_machine_index)
	{
		{
			c_data_iterator<player_datum> player_iterator;

			player_iterator.begin(player_data);
			while (player_iterator.next())
			{
				player_set_user(player_iterator.get_index(), NONE);
				player_set_controller(player_iterator.get_index(), k_no_controller);
			}
		}

		match_assert(THIS_FILE, 1509, players_globals->player_user_count==0);
		match_assert(THIS_FILE, 1510, players_globals->player_controller_count==0);

		players_globals->local_machine_exists = local_machine_exists;
		players_globals->local_machine_index = local_machine_index;

		if (local_machine_exists)
		{
			players_globals->local_machine_identifier = *local_machine_identifier;
		}
		else
		{
			csmemset(&players_globals->local_machine_identifier, 0, sizeof(players_globals->local_machine_identifier));
		}

		if (players_globals->local_machine_index != NONE)
		{
			c_data_iterator<player_datum> player_iterator;

			player_iterator.begin(player_data);
			while (player_iterator.next())
			{
				player_datum *player = player_iterator.get_datum();

				if (player->machine_index == players_globals->local_machine_index)
				{
					match_assert(THIS_FILE, 1537, player->machine_user_index>=0 && player->machine_user_index<k_maximum_machines);
					match_assert(THIS_FILE, 1538, player->machine_controller_index>=0 && player->machine_controller_index<k_number_of_controllers);
					match_assert(THIS_FILE, 1539, memcmp(&player->machine_identifier, &players_globals->local_machine_identifier, sizeof(player->machine_identifier))==0);

					player_set_user(player_iterator.get_index(), player->machine_user_index);
					player_set_controller(player_iterator.get_index(), player->machine_controller_index);
				}
			}
		}

		players_verify();
	}
}

s_machine_identifier const *players_get_machine_identifier(long machine_index)
{
	match_assert(THIS_FILE, 1557, machine_index>=0 && machine_index<k_maximum_machines);
	match_assert(THIS_FILE, 1558, TEST_BIT(players_globals->machine_valid_mask, machine_index));

	return &players_globals->machine_identifiers[machine_index];
}

void player_set_unit_index(long player_index, long unit_index)
{
	player_datum *player = player_get(player_index);

	if (player->unit_index != unit_index)
	{
		if (player->unit_index != NONE)
		{
			unit_datum *old_unit = unit_get(player->unit_index);

			if (player->user_index != NONE)
			{
				player_control_set_unit_index(player->user_index, NONE);
#ifndef TAG_BUILD
				first_person_weapon_detach_unit(player->user_index);
#endif
			}

			old_unit->unit.player_index = NONE;
			old_unit->unit.last_player_index = player_index;
			simulation_action_object_update(player->unit_index, FLAG(_simulation_unit_update_control_bit));
			unit_set_actively_controlled(player->unit_index, false);
			player->unit_index = NONE;
		}

#ifndef TAG_BUILD
		if (player->user_index != NONE)
		{
			new_hud_clear_user_last_known_good(player->user_index);
		}
#endif

		player->latched_control_flags = 0;
		player->latched_action_flags = 0;
		player->sprint_timer = 0;
		player->sprint_decay_timer = 0;

		if (unit_index != NONE)
		{
			unit_datum *new_unit = unit_get(unit_index);

			match_assert(THIS_FILE, 1614, new_unit->unit.player_index==NONE);

			new_unit->unit.player_index = player_index;
			new_unit->unit.last_player_index = NONE;
			simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_control_bit));
			unit_set_actively_controlled(unit_index, true);
			player->unit_index = unit_index;
			player->dead_unit_index = NONE;

			if (player->user_index != NONE)
			{
				player_control_set_unit_index(player->user_index, unit_index);
#ifndef TAG_BUILD
				first_person_weapon_new_unit(player->user_index, unit_index, player->configuration.appearance.player_character_type);
#endif
				game_engine_user_has_new_unit_index(player->user_index);
			}

			if (current_game_engine())
			{
				new_unit->object.shield_vitality = game_engine_get_player_value(player_index, _player_value_shield_vitality);
			}
		}

		players_death_status_update();
	}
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

bool player_compute_emblem_function_value(long player_index, string_id function_name, real *function_value)
{
	real result = 0.0f;
	bool success = false;

	if (player_index != NONE)
	{
		player_datum const *player = player_get(player_index);
		s_player_appearance const *player_appearance = &player->configuration.appearance;

		success = player_appearance_compute_emblem_function_value(player_appearance, function_name, &result);
	}

	*function_value = result;

	return success;
}

bool player_appearance_compute_emblem_function_value(s_player_appearance const *player_appearance, string_id function_name, real *function_value)
{
	match_assert(THIS_FILE, 1695, player_appearance);

	real result = 0.0f;
	bool success = false;

	switch (function_name)
	{
	case _string_id_emblem_foreground_index:
		result = (real)player_appearance->emblem_info.foreground_emblem_index / k_number_of_foreground_emblems;
		break;
	case _string_id_emblem_background_index:
		result = (real)player_appearance->emblem_info.background_emblem_index / k_number_of_background_emblems;
		break;
	case _string_id_emblem_toggle_foreground:
		result = player_appearance->emblem_info.flags.test(_emblem_info_flag_alternate_foreground_channel_off) ? 0.0f : 1.0f;
		break;
	case _string_id_emblem_foreground_map_scale_x:
		result = player_appearance->emblem_info.flags.test(_emblem_info_flag_flip_foreground) ? 1.0f : -1.0f;
		break;
	case _string_id_emblem_background_map_scale_x:
		result = player_appearance->emblem_info.flags.test(_emblem_info_flag_flip_background) ? 1.0f : -1.0f;
		break;
	case _string_id_emblem_active:
		result = 1.0f;
		break;
	}

	success = true;
	*function_value = result;

	return success;
}

short players_get_respawn_failure(void)
{
	return players_globals->respawn_failure_reason;
}

void player_interaction_clear(s_player_interaction *interaction)
{
	match_assert(THIS_FILE, 1895, interaction);

	csmemset(interaction, 0, sizeof(*interaction));
	interaction->object_index = NONE;
}

bool player_interaction_valid(s_player_interaction const *interaction)
{
	bool valid = true;

	valid = valid && interaction;
	valid = valid && interaction->type >= 0 && interaction->type < k_player_interaction_count;
	if (valid && interaction->type != _player_interaction_none)
	{
		valid = valid && interaction->object_index != NONE;
	}

	return valid;
}

void player_action_context_clear(s_player_action_context *action_context)
{
	match_assert(THIS_FILE, 1922, action_context);

	csmemset(action_context, 0, sizeof(*action_context));
	player_interaction_clear(&action_context->interaction);
	action_context->melee_target_unit_index = NONE;
}

bool player_action_context_valid(s_player_action_context const *action_context)
{
	bool valid = true;

	valid = valid && action_context;
	valid = valid && player_interaction_valid(&action_context->interaction);

	return valid;
}

void player_action_clear(player_action *action)
{
	s_aim_assist_targeting_result *aim_assist = &action->aim_assist_data;

	match_assert(THIS_FILE, 1947, action);

	csmemset(action, 0, sizeof(*action));
	action->desired_weapon_set.set_identifier = NONE;
	action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
	action->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
	action->desired_grenade_index = NONE;
	action->desired_zoom_level = NONE;
	aim_assist_targeting_clear(aim_assist);
	player_action_context_clear(&action->action_context);
}

bool player_action_valid(player_action const *action)
{
	bool valid = true;

	valid = valid && action;
	valid = valid && VALID_BITS(action->control_flags, k_unit_control_flags_count);
	valid = valid && valid_real(action->desired_facing_angles.pitch);
	valid = valid && valid_real(action->desired_facing_angles.yaw);
	valid = valid && valid_real(action->primary_trigger);
	valid = valid && valid_real(action->secondary_trigger);
	valid = valid && action->primary_trigger >= 0.0f && action->primary_trigger <= 1.0f;
	valid = valid && valid_real_vector2d(&action->throttle);
	valid = valid && action->throttle.i >= -1.0f && action->throttle.i <= 1.0f;
	valid = valid && action->throttle.j >= -1.0f && action->throttle.j <= 1.0f;
	valid = valid
		&& (action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] == NONE
			|| (action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] >= 0
				&& action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] < k_maximum_weapons_per_unit));
	valid = valid
		&& (action->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] == NONE
			|| (action->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] >= 0
				&& action->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] < k_maximum_weapons_per_unit));
	valid = valid
		&& (action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] == NONE
			|| action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] != action->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary]);
	valid = valid
		&& (action->desired_grenade_index == NONE
			|| (action->desired_grenade_index >= 0 && action->desired_grenade_index < k_unit_grenade_types_count));
	valid = valid
		&& (action->desired_zoom_level == NONE
			|| (action->desired_zoom_level >= 0 && action->desired_zoom_level < k_maximum_weapon_zoom_levels));
	valid = valid && VALID_BITS(action->action_flags, k_player_action_flag_count);
	valid = valid && aim_assist_targeting_valid(&action->aim_assist_data);
	valid = valid && player_action_context_valid(&action->action_context);

	return valid;
}

void players_update_before_game(struct simulation_update const *update)
{
	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_players);
	profile_enter(profile_section_players_update_before_game);

	match_assert(THIS_FILE, 2068, update);

	players_verify();
	players_update_activation();

	c_data_iterator<player_datum> player_iterator;
	long multiplayer_player_indices_to_spawn[k_maximum_multiplayer_players];
	long multiplayer_player_indices_count = 0;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			match_assert(THIS_FILE, 2125, unit->unit.player_index==player_iterator.get_index());
		}

		if (!TEST_BIT(player->flags, _player_left_game_bit)
			&& TEST_BIT(player->flags, _player_active_in_game_bit)
			&& player->unit_index == NONE)
		{
			if (game_in_editor())
			{
				/* nobody spawns by himself in the editor */
			}
			else if (game_is_multiplayer())
			{
				if (game_is_authoritative() && game_engine_should_spawn_player(player_iterator.get_index()))
				{
					match_assert(THIS_FILE, 2144, multiplayer_player_indices_count<k_maximum_multiplayer_players);
					multiplayer_player_indices_to_spawn[multiplayer_player_indices_count] = player_iterator.get_index();
					multiplayer_player_indices_count++;
				}
				else
				{
					player_predict_spawn(player_iterator.get_index());
				}
			}
			else if (game_is_campaign())
			{
				if (game_is_predicted())
				{
					/* the server spawns him */
				}
				else if (TEST_BIT(player->flags, _player_initial_spawn_bit))
				{
					player_spawn(player_iterator.get_index());
				}
				else if (game_is_cooperative() && game_coop_allow_respawn())
				{
					players_coop_desire_respawn();
				}
			}
		}
	}

	while (multiplayer_player_indices_count > 0)
	{
		long player_to_spawn_num = 0;

		match_assert(THIS_FILE, 2178, game_is_multiplayer());

		if (multiplayer_player_indices_count > 1)
		{
			player_to_spawn_num = _random(get_random_seed_address(), "spawn-order-permutation", THIS_FILE, 2182) % multiplayer_player_indices_count;
		}

		if (game_engine_should_spawn_player(multiplayer_player_indices_to_spawn[player_to_spawn_num]))
		{
			player_spawn(multiplayer_player_indices_to_spawn[player_to_spawn_num]);
			game_engine_update_player_sitting_out();
		}
		else
		{
			player_datum *player = player_get(multiplayer_player_indices_to_spawn[player_to_spawn_num]);

			if (TEST_BIT(player->flags, _player_initial_spawn_bit))
			{
				player->respawn_timer = game_seconds_to_ticks_round((real)current_game_variant()->respawn_time);
			}
		}

		if (player_to_spawn_num != multiplayer_player_indices_count - 1)
		{
			multiplayer_player_indices_to_spawn[player_to_spawn_num] = multiplayer_player_indices_to_spawn[multiplayer_player_indices_count - 1];
		}
		multiplayer_player_indices_count--;
	}

	players_coop_update_respawn();

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();
		long unit_index = player->unit_index;

		if (unit_index == NONE)
		{
			unit_index = player->dead_unit_index;
		}

		if (unit_index != NONE)
		{
			long parent_object_index = object_get_ultimate_parent(unit_index);
			object_datum *parent_object = object_get(parent_object_index);

			if (parent_object->object.location.cluster_index != NONE)
			{
				player->cluster_index = parent_object->object.location.cluster_index;
			}
		}
	}

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		long player_index = player_iterator.get_index();
		player_datum *player = player_iterator.get_datum();
		player_action const *action = NULL;

		{
			long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

			match_assert(THIS_FILE, 2252, absolute_index>=0 && absolute_index<k_maximum_players);

#ifndef TAG_BUILD
			if (TEST_BIT(update->valid_player_mask, absolute_index) && player_action_valid(&update->player_actions[absolute_index]))
			{
				action = &update->player_actions[absolute_index];
			}
#endif
		}

		if (action && player->unit_index != NONE && unit_controllable(player->unit_index))
		{
			unit_datum *unit = unit_get(player->unit_index);

			if (TEST_BIT(action->action_flags, _player_action_skip_cinematic_bit) && cinematic_can_be_skipped())
			{
				main_skip_cinematic();
			}

			if (!players_globals->input_inhibited)
			{
				player_action current_action = *action;

				if (players_globals->input_mostly_inhibited)
				{
					player_mostly_input_inhibit(player_index, &current_action);
				}

				player_prepare_action(player_index, &current_action);
				player_training_examine_action(player_index, &current_action);
				player_submit_actions(player_index, player->unit_index, &current_action);
				player_submit_control(player_index, player->unit_index, &current_action);
			}
			else if (unit->unit.actor_index != NONE)
			{
				/* an actor controls the unit */
			}
			else
			{
				player_suppress_control(player_index, player->unit_index);
			}
		}
		else if (action && player->user_index != NONE)
		{
			long griefer_player_index;

			if (game_engine_player_is_dead_and_betrayed_by_griefer(player_index, &griefer_player_index) && game_grief_can_eject(player_index))
			{
				if (TEST_BIT(action->action_flags, _player_action_primary_held_bit))
				{
					if (!TEST_BIT(player->flags, _player_griefer_boot_latch_bit) && TEST_BIT(player->flags, _player_griefer_boot_ready_bit))
					{
						SET_BIT(player->flags, _player_griefer_boot_latch_bit, true);
						console_printf("boot!!!");
						game_grief_record_ejection(player_index);
						if (game_is_predicted())
						{
#ifndef TAG_BUILD
							simulation_request_player_boot(griefer_player_index, player_index);
#endif
						}
						else
						{
							game_engine_boot_player(griefer_player_index);
						}
					}
					SET_BIT(player->flags, _player_griefer_boot_ready_bit, false);
				}
				else
				{
					SET_BIT(player->flags, _player_griefer_boot_latch_bit, false);
					SET_BIT(player->flags, _player_griefer_boot_ready_bit, true);
				}
			}
		}
	}

	profile_exit(profile_section_players_update_before_game);
	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_players);
}

static void players_coop_desire_respawn(void)
{
	if (!players_globals->coop_respawn_desired)
	{
		players_globals->coop_respawn_desired = true;
		players_globals->coop_respawn_forced = false;
		players_globals->coop_respawn_timer = game_seconds_to_ticks_round(k_player_coop_respawn_time);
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
		long dangerous_object_index = NONE;

		if (game_in_editor())
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_editor;
		}
		else if (cinematic_in_progress())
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
		else if (any_unit_is_dangerous(&dangerous_object_index))
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_combat;
		}
#ifndef TAG_BUILD
		else if (ai_enemies_attacking_player())
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_enemies;
		}
#endif

		if (players_globals->respawn_failure_reason == _player_respawn_failure_none)
		{
			c_data_iterator<player_datum> player_iterator;
			long safe_unit_index = NONE;
			real_point3d safe_position;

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
							is_airborne = biped_in_airborne_state(player->unit_index);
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

					if (!TEST_BIT(player->flags, _player_left_game_bit)
						&& TEST_BIT(player->flags, _player_active_in_game_bit)
						&& player->unit_index == NONE)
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

static void player_mostly_input_inhibit(long player_index, player_action *action)
{
	player_datum *player = player_get(player_index);
	long control_context = player->user_index;

	if (control_context != NONE)
	{
		real_euler_angles2d desired_facing_angles = action->desired_facing_angles;

		player_action_clear(action);
		action->desired_facing_angles = desired_facing_angles;
	}
}

static void players_update_activation(void)
{
	if (!game_is_predicted())
	{
		c_data_iterator<player_datum> iterator;

		iterator.begin(player_data);
		while (iterator.next())
		{
			player_datum *player = iterator.get_datum();

			if (!TEST_BIT(player->flags, _player_left_game_bit))
			{
#ifdef TAG_BUILD
				bool active_in_game = true;
#else
				bool active_in_game = simulation_get_machine_active_in_game(&player->machine_identifier);
#endif

				if (TEST_BIT(player->flags, _player_active_in_game_bit) != active_in_game)
				{
					SET_BIT(player->flags, _player_active_in_game_bit, active_in_game);
					if (active_in_game)
					{
						game_engine_player_activated(iterator.get_index());
					}
					simulation_action_game_engine_player_update(iterator.get_absolute_index(), FLAG(_simulation_game_engine_player_update_active_in_game_bit));
				}
			}
		}
	}
}

void players_update_after_game(struct simulation_update const *update)
{
	c_data_iterator<player_datum> player_iterator;

	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_players);
	profile_enter(profile_section_players_update_after_game);

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			match_assert(THIS_FILE, 2388, unit->unit.player_index==player_iterator.get_index());
		}

		if (TEST_BIT(player->flags, _player_play_coop_spawn_effect_bit))
		{
			long effect_definition_index = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information)->coop_respawn_effect.index;

			if (player->unit_index && effect_definition_index != NONE)
			{
				effect_new_from_object(effect_definition_index, NULL, player->unit_index, 0.0f, 0.0f, NULL, NULL);
			}
			SET_BIT(player->flags, _player_play_coop_spawn_effect_bit, false);
		}

		if (player->unit_index != NONE && !game_is_predicted())
		{
			bool const should_calculate = (game_time_get() + player_iterator.get_absolute_index()) % 16 == 0 || player->illegal_position_timer;

			player->illegal_position_timer = should_calculate && unit_calculate_is_in_illegal_position(player->unit_index)
				? MIN(player->illegal_position_timer + 1, 254)
				: 0;
			if (player->illegal_position_timer > game_seconds_to_ticks_round(k_maximum_time_player_unit_in_illegal_position))
			{
				error(_error_silent, "player %d went outside of the world.  Now he is dead.", player_iterator.get_absolute_index());
				unit_kill(player->unit_index);
			}
		}
		else
		{
			player->illegal_position_timer = 0;
		}

		if (TEST_BIT(player->flags, _player_blocking_teleporter_bit) && player->unit_index != NONE)
		{
			player->telefrag_timer++;
			if (game_ticks_to_seconds((real)player->telefrag_timer) >= k_player_telefrag_time)
			{
				if (!unit_get(player->unit_index)->object.damage_flags.test(_object_die_act_of_god_bit))
				{
					if (!game_is_predicted())
					{
						{
							s_game_engine_event_data event_data;

							game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_teleporter_telefrag, &event_data);
							event_data.effect_player_index = player_iterator.get_index();
							game_engine_send_event(&event_data);
						}

						{
							s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);
							s_damage_data damage_data;

							damage_data_new(&damage_data, falling_damage->maximum_distance_damage.index);
							damage_data.damage_reporting_info = damage_reporting_info_build(_damage_reporting_type_teleporter, _damage_reporting_modifier_none);
							SET_BIT(damage_data.flags, _damage_kill_instantly_bit, true);
							damage_compute_damage_owner_from_object_index(player->unit_index, &damage_data.damage_owner);
							object_cause_damage_simple(&damage_data, player->unit_index);
						}
					}
					player_telefrag_effect_stop(player_iterator.get_index());
				}
			}
			else
			{
				player_telefrag_effect_start(player->user_index, game_ticks_to_seconds((real)player->telefrag_timer) / k_player_telefrag_time);
			}

			if (!game_is_predicted())
			{
				SET_BIT(player->flags, _player_blocking_teleporter_bit, false);
			}
		}
		else if (player->telefrag_timer > 0)
		{
			player->telefrag_timer--;
			if (player->telefrag_timer == 0)
			{
				simulation_action_game_engine_player_update(DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index()), FLAG(_simulation_game_engine_player_update_blocking_teleporter_bit));
				player_telefrag_effect_stop(player_iterator.get_index());
			}
		}

		if (player->sword_exploit_timer > 0)
		{
			player->sword_exploit_timer--;
		}

		if (player->melee_suppression_timer > 0)
		{
			player->melee_suppression_timer--;
		}

		if (!game_is_predicted() && player->vehicle_ban_timer > 0)
		{
			player->vehicle_ban_timer--;
			if (player->vehicle_ban_timer == 0)
			{
				SET_BIT(player->flags, _player_vehicle_entrance_ban_bit, false);
				simulation_action_game_engine_player_update(DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index()), FLAG(_simulation_game_engine_player_update_vehicle_entrance_ban_bit));
			}
		}

		if (player->unit_index != NONE)
		{
			player_update_powerups(player_iterator.get_index());
		}

		if (player->unit_index != NONE)
		{
			bool inside_map = true;

			{
				long ultimate_parent_object_index = object_get_ultimate_parent(player->unit_index);
				object_datum *ultimate_parent_object = object_get(ultimate_parent_object_index);

				if (ultimate_parent_object->object.flags.test(_object_outside_of_map_bit))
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
					scenario_bsp_switch_trigger_volume *trigger_volume = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2547, scenario)->bsp_switch_trigger_volumes, trigger_volume_index, scenario_bsp_switch_trigger_volume);

					if (trigger_volume->source_bsp_index == global_structure_bsp_index
						&& scenario_trigger_volume_test_object(trigger_volume->trigger_volume_index, player->unit_index))
					{
						if (players_globals->bsp_switch_player_index != NONE && players_globals->bsp_switch_player_index != player_iterator.get_index())
						{
							error(_error_silent, "!!!WARNING!!! teleported player triggering a bsp switch!!!");
						}
						players_globals->bsp_switch_trigger_volume_index = trigger_volume_index;
						players_globals->bsp_switch_check_recursive_ticks = 0;
						players_globals->bsp_switch_player_index = player_iterator.get_index();
						main_switch_structure_bsp(trigger_volume->destination_bsp_index);
					}
				}
			}
		}

		player_examine_nearby_objects(player_iterator.get_index());
		if (player_iterator.get_datum()->user_index != NONE)
		{
			player_training_update_player(player_iterator.get_index());
		}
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
	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_players);
}

bool players_user_is_active(long user_index)
{
	bool active = false;

	if (user_index != NONE)
	{
		match_assert(THIS_FILE, 2603, user_index>=0 && user_index<k_number_of_users);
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

	for (long test_user_index = user_index; test_user_index < k_number_of_users; test_user_index++)
	{
		if (players_globals->player_user_mapping[test_user_index] != NONE)
		{
			next_user_index = test_user_index;
			break;
		}
	}

	return next_user_index;
}

long player_index_from_absolute_player_index(long player_index)
{
	return datum_absolute_index_to_index(player_data, player_index);
}

long player_try_and_get_player_index_from_absolute_player_index(long absolute_player_index)
{
	long player_index = NONE;

	if (datum_try_and_get_absolute(player_data, absolute_player_index))
	{
		player_index = datum_absolute_index_to_index(player_data, absolute_player_index);
	}

	return player_index;
}

long player_index_from_controller_index(e_controller_index controller_index)
{
	long player_index = NONE;

	if (controller_index != NONE)
	{
		match_assert(THIS_FILE, 2681, controller_index>=0 && controller_index<k_number_of_controllers);
		player_index = players_globals->player_controller_mapping[controller_index];
	}

	return player_index;
}

long player_index_from_user_index(long user_index)
{
	long player_index = NONE;

	if (user_index != NONE)
	{
		match_assert(THIS_FILE, 2695, user_index>=0 && user_index<k_number_of_users);
		player_index = players_globals->player_user_mapping[user_index];
	}

	return player_index;
}

long player_index_from_unit_index(long unit_index)
{
	unit_datum const *unit = unit_try_and_get(unit_index);
	long player_index = NONE;

	if (unit)
	{
		player_index = unit->unit.player_index;
	}

	return player_index;
}

void player_died(long player_index)
{
	c_profile_section_scoped profile_scope_player_died(&profile_section_player_died);
#ifndef TAG_BUILD
	s_achievement_event_player_died event;

	achievement_manager::get()->handle_event(&event);

#endif
	player_datum *player = player_get(player_index);

	player->dead_unit_index = player->unit_index;
	player_set_unit_index(player_index, NONE);
	players_death_status_update();
}

bool players_all_are_dead(void)
{
	return players_globals->all_dead;
}

bool players_any_are_dead(void)
{
	return players_globals->any_dead;
}

bool players_any_are_near_death(long *dangerous_object_index)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			if (unit->object.damage_flags.test(_object_shield_depleted_bit))
			{
				*dangerous_object_index = player->unit_index;
				return true;
			}
		}
	}

	return false;
}

bool players_any_are_in_the_air(long *dangerous_object_index)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			{
				long ultimate_parent_object_index = object_get_ultimate_parent(player->unit_index);
				object_datum *ultimate_parent_object = object_get(ultimate_parent_object_index);

				if (ultimate_parent_object->object.flags.test(_object_outside_of_map_bit))
				{
					*dangerous_object_index = player->unit_index;
					return true;
				}
			}

			if (unit->object.parent_object_index == NONE)
			{
				if (unit->object.object_identifier.get_type() == _object_type_biped)
				{
					biped_datum *biped = (biped_datum *)unit;

					if (biped_in_airborne_state(player->unit_index) || biped->biped.flags.test(_biped_airborne_bit))
					{
						*dangerous_object_index = player->unit_index;
						return true;
					}
				}
				else if (unit->object.object_identifier.get_type() == _object_type_vehicle && ((vehicle_datum *)unit)->vehicle.airborne_ticks > 0)
				{
					*dangerous_object_index = player->unit_index;
					return true;
				}
			}
			else
			{
				vehicle_datum *vehicle = vehicle_try_and_get(object_get_root_object(unit->object.parent_object_index));

				if (vehicle)
				{
					vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

					if (vehicle_definition->vehicle.flags.test(_vehicle_kills_riders_at_terminal_velocity_bit) && vehicle->vehicle.airborne_ticks > 0)
					{
						*dangerous_object_index = unit->object.parent_object_index;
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

void player_input_mostly_inhibit(bool inhibit)
{
	players_globals->input_mostly_inhibited = inhibit;
}

static void player_teleport_on_bsp_switch(long player_index, long source_unit_index, real_point3d const *position, real_point3d const *vehicle_position)
{
	player_datum *player = player_get(player_index);

	if (player->unit_index != NONE)
	{
		unit_datum *unit = unit_get(player->unit_index);
		bool success = false;

		if (unit->object.parent_object_index != NONE &&
			object_get_ultimate_parent(unit->object.parent_object_index) != object_get_ultimate_parent(source_unit_index))
		{
			long ultimate_parent_index = object_get_ultimate_parent(player->unit_index);

			if (vehicle_position &&
				TEST_FLAG(_object_mask_vehicle, object_get_type(ultimate_parent_index)) &&
				vehicle_can_be_teleported(ultimate_parent_index) &&
				player_teleport_internal(player_index, NONE, vehicle_position, true))
			{
				success = true;
			}
			else
			{
				unit_action_submit(player->unit_index, _unit_action_vehicle_exit_immediate);
			}
		}

		if (!success && unit->object.parent_object_index == NONE)
		{
			success = player_teleport_internal(player_index, source_unit_index, position, true);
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

static bool player_teleport_internal(long player_index, long source_unit_index, real_point3d const *position, bool play_coop_spawn_effect)
{
	player_datum *player = player_get(player_index);
	long unit_index = player->unit_index;
	biped_datum *biped = biped_get(unit_index);
	bool success = false;
	real const k_minimum_source_distance_for_biped = 0.35f;
	real const k_minimum_source_distance_for_vehicle = 2.0f;
	real const k_default_fix_fudge_factor = 1.0f;

	match_assert(THIS_FILE, 2978, source_unit_index==NONE || game_is_cooperative());

	if (source_unit_index != NONE && object_get_ultimate_parent(source_unit_index) != source_unit_index)
	{
		long ultimate_parent_index = object_get_ultimate_parent(unit_index);
		long source_ultimate_parent_index = object_get_ultimate_parent(source_unit_index);
		object_datum *source_parent_object = object_get(source_ultimate_parent_index);
		bool const parent_is_vehicle = TEST_FLAG(_object_mask_vehicle, object_get_type(ultimate_parent_index));
		real minimum_source_distance = parent_is_vehicle ? k_minimum_source_distance_for_vehicle : k_minimum_source_distance_for_biped;

		match_assert(THIS_FILE, 2990, parent_is_vehicle || biped->object.parent_object_index==NONE);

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
			real safe_width = match_assert_return(THIS_FILE, 3020, biped_definition_get(biped->definition_index))->biped.physics.collision_radius;
			real_matrix4x3 adjustment_matrix;
			real scale = safe_width * 3.0f + source_parent_object->object.bounding_sphere_radius;

			match_assert(THIS_FILE, 3024, magnitude3d(&best_adjustment_vector));
			match_assert(THIS_FILE, 3025, scale);

			negate_vector3d(&best_adjustment_vector, &best_adjustment_vector);
			normalize3d(&best_adjustment_vector);

			matrix4x3_from_point_and_vectors(&adjustment_matrix, &source_parent_object->object.bounding_sphere_center, &best_adjustment_vector, global_up3d);
			adjustment_matrix.scale = scale;

			for (long source_type_iteration = source_unit_index == NONE; !success && source_type_iteration < 2; source_type_iteration++)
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
				long used_source_unit_index = source_type_iteration == 0 ? source_unit_index : NONE;

				for (short weight_index = 0; weight_index < NUMBEROF(adjustment_weights) && !success; weight_index++)
				{
					real_point3d anchor_point;
					short random_direction;

					matrix4x3_transform_point(&adjustment_matrix, &adjustment_weights[weight_index], &anchor_point);
					success = unit_fix_position(ultimate_parent_index, used_source_unit_index, &anchor_point, NULL, minimum_source_distance, k_default_fix_fudge_factor, false);

					if (!success)
					{
						for (random_direction = 0; random_direction < 8 && !success; random_direction++)
						{
							real_point3d new_position;
							real_vector3d random_offset = *global_zero_vector3d;

							_random_direction3d(get_random_seed_address(), "player-teleport-fix", THIS_FILE, 3076, &random_offset);
							point_from_line3d(&anchor_point, &random_offset, safe_width, &new_position);
							success = unit_fix_position(ultimate_parent_index, used_source_unit_index, &new_position, NULL, minimum_source_distance, k_default_fix_fudge_factor, false);
						}
					}
				}
			}
		}
	}
	else
	{
		long ultimate_parent_index = object_get_ultimate_parent(unit_index);

		success = unit_fix_position(ultimate_parent_index, source_unit_index, position, NULL, 0.0f, k_default_fix_fudge_factor, false);
	}

	player->cluster_index = NONE;

	if (success)
	{
		scenario *scenario = global_scenario_get();
		short trigger_volume_index;

		match_assert(THIS_FILE, 3100, player->unit_index!=NONE);

		for (trigger_volume_index = 0; trigger_volume_index < scenario->bsp_switch_trigger_volumes.count; trigger_volume_index++)
		{
			scenario_bsp_switch_trigger_volume *switch_trigger = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3107, scenario)->bsp_switch_trigger_volumes, trigger_volume_index, scenario_bsp_switch_trigger_volume);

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

#ifndef TAG_BUILD
		if (player->user_index != NONE)
		{
			motion_sensor_invalidate(player->user_index);
		}
#endif

		if (source_unit_index != NONE)
		{
			real_vector3d forward = unit_get(source_unit_index)->object.forward;

			biped->unit.desired_facing_vector = forward;
			biped->unit.desired_aiming_vector = forward;
			biped->unit.desired_looking_vector = forward;

			if (player->user_index != NONE)
			{
				player_control_set_facing(player->user_index, &forward);
			}

			if (TEST_FLAG(_object_mask_biped, object_get_type(source_unit_index)) && TEST_FLAG(_object_mask_biped, object_get_type(player->unit_index)))
			{
				real_vector3d source_unit_local_velocity;

				if (object_get_early_mover_local_space_velcotiy(source_unit_index, &source_unit_local_velocity, false))
				{
					biped_datum *destination_biped = biped_get(player->unit_index);
					biped_datum *source_biped = biped_get(source_unit_index);

					destination_biped->object.physics_flags.set(_object_was_in_local_physics_bit, source_biped->object.physics_flags.test(_object_was_in_local_physics_bit));
					destination_biped->object.physics_flags.set(_object_in_local_physics_bit, source_biped->object.physics_flags.test(_object_in_local_physics_bit));
					destination_biped->object.local_physics_space_object_index = source_biped->object.local_physics_space_object_index;
					destination_biped->biped.physics.copy_localized_physics(&source_biped->biped.physics);
					object_set_velocities(player->unit_index, &source_unit_local_velocity, NULL);
				}
			}
		}

		if (play_coop_spawn_effect)
		{
			SET_FLAG(player->flags, _player_play_coop_spawn_effect_bit, true);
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
		real_point3d offset_position;

		if (biped->object.parent_object_index != NONE)
		{
			unit_action_submit(unit_index, _unit_action_vehicle_exit_immediate);
		}

		point_from_line3d(position, global_up3d, (get_havok_constants()->havok_collision_tolerance), &offset_position);
		success = player_teleport_internal(player_index, source_unit_index, &offset_position, false);
	}

	return success;
}

void player_over_shield_screen_effect(long player_index)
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
			screen_flash.screen_flash_color.alpha = alpha;
			screen_flash.screen_flash_color.red = red;
			screen_flash.screen_flash_color.green = green;
			screen_flash.screen_flash_color.blue = blue;
			player_effect_screen_flash(player->user_index, &screen_flash, 1.0f);
		}
	}
}

void player_active_camo_screen_effect(long player_index)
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
			screen_flash.screen_flash_color.alpha = alpha;
			screen_flash.screen_flash_color.red = red;
			screen_flash.screen_flash_color.green = green;
			screen_flash.screen_flash_color.blue = blue;
			player_effect_screen_flash(player->user_index, &screen_flash, 1.0f);
		}
	}
}

void player_health_pack_screen_effect(long player_index)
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
			screen_flash.screen_flash_color.alpha = 1.0f;
			screen_flash.screen_flash_color.red = 0.917647f;
			screen_flash.screen_flash_color.green = 0.917647f;
			screen_flash.screen_flash_color.blue = 0.917647f;
			player_effect_screen_flash(player->user_index, &screen_flash, 1.0f);
		}
	}
}

bool player_active_camouflage_on(void)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			if (unit->unit.active_camouflage == 1.0f)
			{
				return true;
			}
		}
	}

	return false;
}

bool player_flashlight_on(void)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			if (unit->unit.integrated_light_power == 1.0f)
			{
				return true;
			}
		}
	}

	return false;
}

static void player_pseudo_kill(long player_index, long source_unit_index)
{
	player_datum *player = player_get(player_index);

	if (player->unit_index != NONE)
	{
		long unit_index = player->unit_index;
		unit_datum *unit = unit_get(unit_index);

		player_died(player_index);
		match_assert(THIS_FILE, 3380, unit->unit.player_index==NONE);

		object_deactivate(unit_index);
		object_set_hidden(unit_index, true);

		if (source_unit_index != NONE)
		{
			player->dead_unit_index = source_unit_index;
		}

		players_globals->all_dead = false;
		players_globals->any_dead = false;

		if (unit->object.parent_object_index != NONE)
		{
			object_stop_having_parent(unit_index);
		}

		players_globals->pseudo_killed_unit_index = unit_index;
	}
}

long find_best_starting_location_index(long player_index, long unit_definition_index, bool use_seed, bool predicted_spawn)
{
	player_datum *player = player_get(player_index);
	scenario *scenario = global_scenario_get();
	short best_starting_location_index = NONE;
	real best_starting_location_rating = -1000.0f;
	short starting_location_index;
	unsigned long destructively_modified_random_seed;
	s_spawn_influencer_proxy_collection proxy_collection;
	unsigned long const *game_instance_bits = (unsigned long const *)&game_options_get()->game_instance;
	destructively_modified_random_seed = (game_instance_bits[0] ^ game_instance_bits[1] ^ FLAG(DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index))) + player->spawn_count;

	game_engine_populate_spawn_influencer_proxy_collection(player_index, &proxy_collection);

	for (starting_location_index = 0; starting_location_index < scenario->players.count; starting_location_index++)
	{
		scenario_player *starting_location = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3432, scenario)->players, starting_location_index, scenario_player);
		real rating = game_engine_rate_starting_location(player_index, starting_location, use_seed, &destructively_modified_random_seed, &proxy_collection);

		if (rating > best_starting_location_rating && game_engine_validate_starting_location(player_index, unit_definition_index, starting_location))
		{
			best_starting_location_index = starting_location_index;
			best_starting_location_rating = rating;
		}
	}

	if (!predicted_spawn && best_starting_location_index != NONE)
	{
		player->spawn_count++;
	}

	return best_starting_location_index;
}

static void player_predict_spawn(long player_index)
{
	player_datum *player = player_get(player_index);

	if (player->user_index != NONE)
	{
		c_profile_section_scoped profile_scope_player_predict_spawn(&profile_section_player_predict_spawn);
		static unsigned long next_prediction_time = 0;
		unsigned long const k_prediction_interval = 250;
		unsigned long current_time = system_milliseconds();

		if (current_time > next_prediction_time)
		{
			long unit_definition_index = NONE;
			long best_starting_location_index = NONE;

			find_player_character_unit_and_variant_info(player_index, &unit_definition_index, NULL);
			best_starting_location_index = find_best_starting_location_index(player_index, unit_definition_index, false, true);

			if (best_starting_location_index != NONE)
			{
				scenario *scenario = global_scenario_get();
				scenario_player *starting_location = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3508, scenario)->players, best_starting_location_index, scenario_player);
				location location;

				scenario_location_from_point(&location, &starting_location->position);

				if (location.cluster_index != NONE)
				{
					render_visibility_predict_resources_for_cluster(location.cluster_index);
				}
			}

			next_prediction_time = current_time + k_prediction_interval;
		}
	}
}

static void find_player_character_unit_and_variant_info(long player_index, long *out_unit_definition_index, string_id *out_unit_variant_name)
{
	player_datum *player = player_get(player_index);
	s_game_globals *globals = scenario_get_game_globals();
	long unit_definition_index = NONE;
	long unit_variant_name = NONE;
	e_player_character_type player_character_type = (e_player_character_type)PIN(player->configuration.appearance.player_character_type, 0, globals->player_representation.count - 1);

	if (player_character_type >= 0 && player_character_type < globals->player_representation.count)
	{
		s_game_globals_player_representation *player_representation = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_representation, player_character_type, s_game_globals_player_representation);

		unit_definition_index = player_representation->third_person_unit.index;
		unit_variant_name = player_representation->third_person_variant;
	}

	if (out_unit_definition_index)
	{
		*out_unit_definition_index = unit_definition_index;
	}

	if (out_unit_variant_name)
	{
		*out_unit_variant_name = (string_id)unit_variant_name;
	}
}

static void player_user_mapping_reset(void)
{
	players_globals->player_user_count = 0;
	players_globals->player_controller_count = 0;
	csmemset(players_globals->player_user_mapping, NONE, sizeof(players_globals->player_user_mapping));
	csmemset(players_globals->player_controller_mapping, NONE, sizeof(players_globals->player_controller_mapping));
	players_verify();
}

static void player_set_user(long player_index, long user_index)
{
	player_datum *player = player_get(player_index);

	if (player->user_index != user_index)
	{
		if (user_index == NONE)
		{
			match_assert(THIS_FILE, 3551, player->user_index>=0 && player->user_index<k_number_of_users);
			match_assert(THIS_FILE, 3552, players_globals->player_user_mapping[player->user_index]==player_index);

			player_control_set_unit_index(player->user_index, NONE);
#ifndef TAG_BUILD
			first_person_weapon_detach_unit(player->user_index);
#endif

			match_assert(THIS_FILE, 3560, players_globals->player_user_count>0);
			players_globals->player_user_mapping[player->user_index] = NONE;
			players_globals->player_user_count--;
			player->user_index = NONE;
		}
		else
		{
			match_assert(THIS_FILE, 3567, user_index>=0 && user_index<k_number_of_users);
			match_assert(THIS_FILE, 3570, players_globals->player_user_mapping[user_index]==NONE);

			player_set_user(player_index, NONE);

			match_assert(THIS_FILE, 3577, player->user_index==NONE);
			player->user_index = (short)user_index;

			match_assert(THIS_FILE, 3580, players_globals->player_user_count<k_number_of_users);
			players_globals->player_user_mapping[user_index] = player_index;
			players_globals->player_user_count++;

			player_control_set_unit_index(player->user_index, player->unit_index);
#ifndef TAG_BUILD
			first_person_weapon_new_unit(player->user_index, player->unit_index, player->configuration.appearance.player_character_type);
#endif
		}
	}
}

static void player_set_controller(long player_index, e_controller_index controller_index)
{
	player_datum *player = player_get(player_index);

	if (player->controller_index != controller_index)
	{
		if (controller_index == k_no_controller)
		{
			match_assert(THIS_FILE, 3607, player->controller_index>=0 && player->controller_index<k_number_of_controllers);
			match_assert(THIS_FILE, 3608, players_globals->player_controller_mapping[player->controller_index]==player_index);

			match_assert(THIS_FILE, 3610, players_globals->player_controller_count>0);
			players_globals->player_controller_mapping[player->controller_index] = NONE;
			players_globals->player_controller_count--;
			player->controller_index = k_no_controller;
		}
		else
		{
			match_assert(THIS_FILE, 3617, controller_index>=0 && controller_index<k_number_of_controllers);
			match_assert(THIS_FILE, 3620, players_globals->player_controller_mapping[controller_index]==NONE);

			player_set_controller(player_index, k_no_controller);

			match_assert(THIS_FILE, 3627, player->controller_index==k_no_controller);
			player->controller_index = controller_index;

			match_assert(THIS_FILE, 3630, players_globals->player_controller_count<k_number_of_controllers);
			players_globals->player_controller_mapping[controller_index] = player_index;
			players_globals->player_controller_count++;
		}
	}
}

bool player_spawn(long player_index)
{
	player_datum *player = player_get(player_index);
	long stored_unit_index = NONE;
	bool success = false;

	if (!game_is_predicted())
	{
		match_assert(THIS_FILE, 3650, !TEST_BIT(player->flags, _player_left_game_bit));
		match_assert(THIS_FILE, 3651, TEST_BIT(player->flags, _player_active_in_game_bit));
		match_assert(THIS_FILE, 3652, player->unit_index==NONE);
	}

	if (game_is_campaign())
	{
		stored_unit_index = player->failed_teleport_unit_index;
		player->failed_teleport_unit_index = NONE;

		if (stored_unit_index != NONE && unit_get(stored_unit_index)->object.damage_flags.test(_object_dead_bit))
		{
			object_delete(stored_unit_index);
			stored_unit_index = NONE;
		}
	}

	if (stored_unit_index != NONE)
	{
		match_assert(THIS_FILE, 3673, game_is_campaign());
		object_activate(stored_unit_index);
		object_set_hidden(stored_unit_index, false);
		player_set_unit_index(player_index, stored_unit_index);
		success = true;
	}
	else if (game_is_predicted())
	{
		success = true;
	}
	else
	{
		short best_starting_location_index;
		long unit_definition_index = NONE;
		string_id unit_variant_name = _string_id_invalid;

		find_player_character_unit_and_variant_info(player_index, &unit_definition_index, &unit_variant_name);
		best_starting_location_index = (short)find_best_starting_location_index(player_index, unit_definition_index, true, false);

		if (best_starting_location_index != NONE && unit_definition_index != NONE)
		{
			object_placement_data placement_data;
			long unit_index;
			bool psuedo_object_used = false;

			if (players_globals->pseudo_killed_unit_index == NONE || !unit_try_and_get(players_globals->pseudo_killed_unit_index))
			{
				scenario *scenario = global_scenario_get();
				scenario_player *starting_location = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3715, scenario)->players, best_starting_location_index, scenario_player);
				real local_facing;

				object_placement_data_new(&placement_data, unit_definition_index, NONE, NULL);
				placement_data.variant_name = unit_variant_name;
				scenario_player_get_position_and_facing(starting_location, &placement_data.position, &local_facing);
				vector3d_from_angle(&placement_data.forward, local_facing);
				placement_data.up = *global_up3d;
				placement_data.creator_player_index = player_index;
				placement_data.creator_team_index = player->configuration.team_index;
				placement_data.emblem_info = player->configuration.appearance.emblem_info;

				if (false)
				{
					placement_data.emblem_info.flags.set(_emblem_info_flag_always_visible, true);
				}

				{
					real_rgb_color change_colors[NUMBER_OF_OBJECT_CHANGE_COLORS];

					if (game_engine_get_change_colors(&player->configuration.appearance, player->configuration.team_index, change_colors))
					{
						SET_FLAG(placement_data.change_color_override_mask, _object_change_color_primary, true);
						SET_FLAG(placement_data.change_color_override_mask, _object_change_color_secondary, true);
						SET_FLAG(placement_data.change_color_override_mask, _object_change_color_tertiary, true);
						SET_FLAG(placement_data.change_color_override_mask, _object_change_color_quaternary, true);
						csmemcpy(placement_data.change_color_overrides, change_colors, sizeof(change_colors));
					}
				}

				if (false)
				{
					SET_FLAG(placement_data.change_color_override_mask, _object_change_color_primary, true);
					SET_FLAG(placement_data.change_color_override_mask, _object_change_color_secondary, true);
					placement_data.change_color_overrides[_object_change_color_primary] = *global_real_rgb_black;
					placement_data.change_color_overrides[_object_change_color_secondary] = *global_real_rgb_red;
				}

				unit_index = object_new(&placement_data);
			}
			else
			{
				scenario *scenario = global_scenario_get();
				scenario_player *starting_location = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3769, scenario)->players, best_starting_location_index, scenario_player);
				real_point3d position;
				real facing;
				real_vector3d forward;

				scenario_player_get_position_and_facing(starting_location, &position, &facing);
				vector3d_from_angle(&forward, facing);
				object_set_position(players_globals->pseudo_killed_unit_index, &position, &forward, global_up3d, NULL);
				object_set_hidden(players_globals->pseudo_killed_unit_index, false);
				object_activate(players_globals->pseudo_killed_unit_index);
				unit_index = players_globals->pseudo_killed_unit_index;
				players_globals->pseudo_killed_unit_index = NONE;
				psuedo_object_used = true;
			}

			if (unit_index != NONE)
			{
				player_set_unit_index(player_index, unit_index);
				simulation_action_object_create(unit_index);
				simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_control_bit));

				if (game_is_multiplayer())
				{
					game_engine_add_starting_equipment(unit_index);
				}
				else if (!psuedo_object_used)
				{
					scenario *scenario = global_scenario_get();
					bool respawn = !TEST_BIT(player->flags, _player_initial_spawn_bit);
					long starting_profile_index = respawn ? 1 : 0;
					bool player_armed = false;

					starting_profile_index = MIN(starting_profile_index, scenario->starting_profiles.count - 1);

					if (!respawn && TEST_BIT(scenario->flags, _scenario_characters_use_weapons_from_previous_mission_bit))
					{
						s_persistent_campaign_player const *persistent_player = players_get_persistent_campaign_player_from_player_index(player_index);

						if (persistent_player && players_arm_unit_from_persistent_campaign_data(persistent_player, unit_index))
						{
							player_armed = true;
						}
					}

					if (!player_armed && starting_profile_index >= 0 && starting_profile_index < scenario->starting_profiles.count)
					{
						unit_add_starting_profile_equipment(unit_index, (short)starting_profile_index, true, respawn);
					}
				}

				success = true;
			}
		}
	}

	if (success)
	{
		match_assert(THIS_FILE, 3840, player->unit_index!=NONE);

		csmemset(player->powerup_durations, 0, sizeof(player->powerup_durations));
		SET_FLAG(player->flags, _player_griefer_boot_latch_bit, false);
		SET_FLAG(player->flags, _player_griefer_boot_ready_bit, false);
		player->sprint_timer = 0;
		player->sprint_decay_timer = 0;

#ifndef TAG_BUILD
		if (player->user_index != NONE)
		{
			motion_sensor_invalidate(player->user_index);
		}
#endif

		player->recently_spawned_timer = game_seconds_integer_to_ticks(1);

		if (player->user_index != NONE)
		{
			player_effect_screen_flash_stop(player->user_index);
		}

		if (player->user_index != NONE)
		{
			observer_obsolete_position(player->user_index);
		}

		players_death_status_update();
		SET_FLAG(player->flags, _player_initial_spawn_bit, false);
	}

	return success;
}

static void player_prepare_action(long player_index, player_action *action)
{
	player_datum *player = player_get(player_index);

	{
		unsigned long raw_control_flags = action->control_flags;

		action->control_flags &= ~player->latched_control_flags;
		player->latched_control_flags = raw_control_flags & k_unit_control_latch_mask;
	}

	{
		bool primary_press = TEST_BIT(action->action_flags, _player_action_primary_press_bit);
		bool secondary_press = TEST_BIT(action->action_flags, _player_action_secondary_press_bit);
		bool primary_latched = TEST_BIT(player->latched_action_flags, _player_action_primary_press_bit);
		bool secondary_latched = TEST_BIT(player->latched_action_flags, _player_action_secondary_press_bit);

		SET_BIT(action->action_flags, _player_action_primary_initiate_bit, primary_press && !primary_latched);
		SET_BIT(action->action_flags, _player_action_primary_release_bit, !primary_press && primary_latched);
		SET_BIT(player->latched_action_flags, _player_action_primary_press_bit, primary_press);

		SET_BIT(action->action_flags, _player_action_secondary_initiate_bit, secondary_press && !secondary_latched);
		SET_BIT(action->action_flags, _player_action_secondary_release_bit, !secondary_press && secondary_latched);
		SET_BIT(player->latched_action_flags, _player_action_secondary_press_bit, secondary_press);

		if (TEST_BIT(player->flags, _player_action_suppress_primary_bit))
		{
			action->action_flags &= ~k_player_action_primary_mask;
			SET_BIT(player->flags, _player_action_suppress_primary_bit, primary_press);
		}

		if (TEST_BIT(player->flags, _player_action_suppress_secondary_bit))
		{
			action->action_flags &= ~k_player_action_secondary_mask;
			SET_BIT(player->flags, _player_action_suppress_secondary_bit, secondary_press);
		}
	}
}

static void player_submit_actions(long player_index, long unit_index, player_action *action)
{
	player_datum *player = player_get(player_index);
	unit_datum *unit = unit_get(unit_index);

	if (TEST_BIT(action->action_flags, _player_action_primary_initiate_bit)
		&& player_handle_interaction_press(player_index, action->action_flags, &action->action_context.interaction))
	{
		player_suppress_action(player_index, true);
		SET_BIT(action->action_flags, _player_action_primary_initiate_bit, false);
	}

	if (TEST_BIT(action->action_flags, _player_action_primary_held_bit)
		&& player_handle_interaction_held(player_index, action->action_flags, &action->action_context.interaction))
	{
		player_suppress_action(player_index, true);
		SET_BIT(action->action_flags, _player_action_primary_held_bit, false);
	}

	if (TEST_BIT(action->action_flags, _player_action_primary_held_bit)
		&& player_try_to_swap_weapons(player_index, action->action_flags, true, &action->action_context.interaction))
	{
		player_suppress_action(player_index, true);
		SET_BIT(action->action_flags, _player_action_primary_held_bit, false);
	}

	if (TEST_BIT(action->action_flags, _player_action_secondary_held_bit)
		&& player_try_to_swap_weapons(player_index, action->action_flags, false, &action->action_context.interaction))
	{
		player_suppress_action(player_index, false);
		SET_BIT(action->action_flags, _player_action_primary_held_bit, false);
	}

	if (TEST_BIT(action->action_flags, _player_action_secondary_release_bit))
	{
		if (player_try_to_put_away_weapon(player_index, action->action_flags, false)
			|| player_try_to_drop_weapon(player_index, action->action_flags, false))
		{
			player_suppress_action(player_index, false);
			SET_BIT(action->action_flags, _player_action_secondary_release_bit, false);
		}
	}

	if (TEST_BIT(action->action_flags, _player_action_primary_initiate_bit)
		&& (unit_get_current_primary_weapon(unit_index) != NONE || unit_get_current_secondary_weapon(unit_index) != NONE))
	{
		if (TEST_BIT(action->action_flags, _player_action_reload_bit))
		{
			SET_BIT_64(action->control_flags, _unit_control_reload_bit, true);
			simulation_action_unit_reload(unit_index);
		}

		SET_BIT(action->action_flags, _player_action_primary_initiate_bit, false);
	}

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
		unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4037, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

		if (parent_seat->flags.test(_unit_seat_boarding_bit) && !unit_is_in_entering_state(unit_index))
		{
			bool boarded = false;

			if (game_is_predicted())
			{
			}
			else
			{
				boarded = unit_action_submit(unit_index, _unit_action_vehicle_board);
			}

			if (!boarded && TEST_BIT_64(action->control_flags, _unit_control_throw_grenade_bit))
			{
				unit_action_submit(unit_index, _unit_action_grenade);
			}
		}

		if (TEST_BIT(action->action_flags, _player_action_primary_initiate_bit) || TEST_BIT(action->action_flags, _player_action_primary_held_bit))
		{
			bool allow_exit = true;

			if (unit_is_in_entering_state(unit_index))
			{
				real animation_time = unit_animation_get_animation_time(unit_index, NULL);

				if (animation_time < 1.0f)
				{
					allow_exit = false;
				}
			}

			if (allow_exit)
			{
				bool used_action = false;

				if (TEST_BIT(action->action_flags, _player_action_exit_vehicle_bit))
				{
					if (game_is_predicted())
					{
#ifndef TAG_BUILD
						simulation_request_unit_exit_vehicle(unit_index);
#endif
						used_action = true;
					}
					else
					{
						used_action = unit_action_submit(unit_index, _unit_action_vehicle_exit);
					}
				}
				else
				{
					used_action = false;
				}

				if (used_action)
				{
					player_suppress_action(player_index, true);
					SET_BIT(action->action_flags, _player_action_primary_initiate_bit, false);
					SET_BIT(action->action_flags, _player_action_primary_held_bit, false);
				}
			}
		}
	}

	if (TEST_BIT_64(action->control_flags, _unit_control_use_equipment_bit) && unit->unit.equipment_object_index != NONE)
	{
		player_handle_powerup_equipment(player_index, unit->unit.equipment_object_index);
		unit_delete_current_equipment(unit_index);
	}

	if (TEST_BIT_64(action->control_flags, _unit_control_melee_attack_bit) || TEST_BIT_64(action->control_flags, _unit_control_melee_lunge_bit))
	{
		long current_weapon_index = unit_get_current_primary_weapon(unit_index);
		bool attack = false;
		bool dash_attack = false;
		bool set_sword_exploit_timer = false;

		if (TEST_BIT_64(action->control_flags, _unit_control_melee_lunge_bit) && current_weapon_index != NONE)
		{
			if (weapon_is_melee_only(current_weapon_index))
			{
				s_aim_assist_targeting_result *targeting = &unit->unit.aim_assist_data;

				attack = true;

				if (targeting->primary_autoaim_level >= 1.0f
					&& object_try_and_get_unsafe_and_verify_type(targeting->object_index, _object_mask_unit))
				{
					real_point3d player_unit_origin;
					real_point3d target_unit_origin;

					object_get_origin(targeting->object_index, &target_unit_origin);
					object_get_origin(unit_index, &player_unit_origin);

					if (distance_squared3d(&target_unit_origin, &player_unit_origin) > k_minimum_dash_range * k_minimum_dash_range)
					{
						dash_attack = true;
						set_sword_exploit_timer = true;
					}
				}

				if (player->sword_exploit_timer > 0
					|| unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] != unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary])
				{
					attack = false;
					dash_attack = false;
				}
			}
			else if (weapon_melee_attacks_with_primary_trigger(current_weapon_index))
			{
				attack = true;
			}
		}
		else if (TEST_BIT_64(action->control_flags, _unit_control_melee_attack_bit))
		{
			if (player->melee_suppression_timer > 0)
			{
			}
			else if (weapon_is_melee_only(current_weapon_index) && player->sword_exploit_timer > 0)
			{
			}
			else
			{
				attack = true;
			}
		}

		if (attack)
		{
			unit_action_request request;
			long target_unit_index = NONE;

			if (object_try_and_get_unsafe_and_verify_type(action->action_context.melee_target_unit_index, _object_mask_unit))
			{
				target_unit_index = action->action_context.melee_target_unit_index;
			}

			csmemset(&request, 0, sizeof(request));
			request.type = _unit_action_melee_player;
			request.melee_player.melee_player_type = dash_attack ? _unit_melee_player_type_dash : _unit_melee_player_type_strike;
			request.melee_player.target_unit_index = target_unit_index;

			if (unit_action_submit(unit_index, &request) && set_sword_exploit_timer)
			{
				player->sword_exploit_timer = (char)game_seconds_to_ticks_round(k_sword_exploit_timer_length);
			}
		}
	}

	if (unit_get_current_primary_weapon(unit_index) != NONE)
	{
		weapon_datum *weapon = weapon_get(unit_get_current_primary_weapon(unit_index));
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

		if (weapon_definition->weapon.flags.test(_weapon_secondary_trigger_overrides_grenades_bit))
		{
			SET_BIT_64(action->control_flags, _unit_control_throw_grenade_bit, false);
		}
	}

	if (TEST_BIT_64(action->control_flags, _unit_control_throw_grenade_bit))
	{
		unit_action_submit(unit_index, _unit_action_grenade);
	}

	if (unit_is_dual_wielding(unit_index))
	{
		action->desired_weapon_set = unit->unit.desired_weapon_set;
	}
	else
	{
		long weapon_index = unit_get_current_primary_weapon(unit_index);

		if (weapon_index != NONE && weapon_must_be_readied(weapon_index))
		{
			action->desired_weapon_set = unit->unit.desired_weapon_set;

			if (TEST_BIT_64(action->control_flags, _unit_control_primary_weapon_primary_trigger_bit) || TEST_BIT_64(action->control_flags, _unit_control_throw_grenade_bit))
			{
				player_try_to_drop_weapon(player_index, action->action_flags, true);
			}
		}
	}

	if (unit->object.parent_object_index == NONE && !game_is_multiplayer())
	{
		s_game_globals_player_control *player_control = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control);
		bool sprinting = false;
		bool soft_sprint_ding = false;
		bool hard_sprint_ding = false;

		match_assert(THIS_FILE, 4315, player_control);

		long ticks_to_start = game_seconds_to_ticks_round(player_control->sprint_seconds_to_start);
		long ticks_to_full_speed = game_seconds_to_ticks_round(player_control->sprint_seconds_to_full_speed);
		real sprint_decay_rate = player_control->sprint_decay_rate;
		long weapon_index = unit_get_current_primary_weapon(unit_index);
		bool weapon_prevents_sprint = false;

		if (weapon_index != NONE)
		{
			weapon_prevents_sprint = weapon_prevents_sprinting(weapon_index);
		}

		real throttle_angle = atan2(action->throttle.j, action->throttle.i);
		real movement_speed = magnitude2d(&action->throttle);

		if (movement_speed > player_control->sprint_pegged_magnitude
			&& throttle_angle > -player_control->sprint_pegged_angular_threshold * k_degrees_to_radians
			&& throttle_angle < player_control->sprint_pegged_angular_threshold * k_degrees_to_radians)
		{
			sprinting = true;
		}

		real current_decay = player->sprint_decay_timer * sprint_decay_rate;

		if (player->sprint_timer - current_decay < 0.0f)
		{
			player->sprint_timer = 0;
			player->sprint_decay_timer = 0;
		}
		else if (player->sprint_timer - current_decay >= ticks_to_start + ticks_to_full_speed)
		{
			player->sprint_decay_timer = 0;
			player->sprint_timer = (short)(ticks_to_start + ticks_to_full_speed);
		}

		soft_sprint_ding = (action->desired_zoom_level != unit->unit.current_zoom_level)
			| TEST_BIT_64(action->control_flags, _unit_control_reload_bit)
			| TEST_BIT_64(action->control_flags, _unit_control_crouch_modifier_bit)
			| unit_is_soft_pinging(unit_index);

		hard_sprint_ding = TEST_BIT_64(action->control_flags, _unit_control_melee_attack_bit)
			| TEST_BIT_64(action->control_flags, _unit_control_use_equipment_bit)
			| TEST_BIT_64(action->control_flags, _unit_control_primary_weapon_primary_trigger_bit)
			| TEST_BIT_64(action->control_flags, _unit_control_primary_weapon_secondary_trigger_bit)
			| TEST_BIT_64(action->control_flags, _unit_control_throw_grenade_bit)
			| TEST_BIT_64(action->control_flags, _unit_control_crouch_modifier_bit)
			| unit_is_hard_pinging(unit_index)
			| weapon_prevents_sprint;

		if (soft_sprint_ding || hard_sprint_ding)
		{
			long decay_ticks = real_to_long_round(player->sprint_decay_timer * sprint_decay_rate);

			player->sprint_timer = (short)FLOOR(player->sprint_timer - decay_ticks, 0);
			player->sprint_decay_timer = 0;
		}

		if (soft_sprint_ding)
		{
			player->sprint_timer = (short)MIN(player->sprint_timer, ticks_to_start);
		}

		if (hard_sprint_ding)
		{
			player->sprint_timer = 0;
		}

		if (unit->object.object_identifier.get_type() == _object_type_biped && biped_in_airborne_state(unit_index))
		{
		}
		else if (sprinting)
		{
			player->sprint_timer += 1;
		}
		else
		{
			player->sprint_decay_timer += 1;
		}
	}
	else
	{
		player->sprint_timer = 0;
		player->sprint_decay_timer = 0;
	}

	{
		long primary_weapon_index = unit_get_current_primary_weapon(unit_index);
		long secondary_weapon_index = unit_get_current_secondary_weapon(unit_index);
		s_aim_assist_targeting_result *aim_assist = &action->aim_assist_data;

		if ((primary_weapon_index != NONE && weapon_is_tracking(primary_weapon_index))
			|| (secondary_weapon_index != NONE && weapon_is_tracking(secondary_weapon_index)))
		{
			if (aim_assist->object_index != NONE && !TEST_BIT(aim_assist->flags, _aim_assist_targeting_result_cached_bit))
			{
				player->cached_target_object_index = aim_assist->object_index;
				player->cached_target_model_target_index = (short)aim_assist->model_target_index;
				player->cached_target_untargeted_ticks = 0;
			}
			else if (player->cached_target_object_index != NONE)
			{
				player->cached_target_untargeted_ticks++;

				if (game_ticks_to_seconds((real)player->cached_target_untargeted_ticks) > k_player_maximum_tracking_time)
				{
					player->cached_target_object_index = NONE;
					player->cached_target_model_target_index = NONE;
					player->cached_target_untargeted_ticks = 0;
				}
			}
		}
		else
		{
			player->cached_target_object_index = NONE;
			player->cached_target_model_target_index = NONE;
			player->cached_target_untargeted_ticks = 0;
		}
	}
}

static void player_submit_control(long player_index, long unit_index, player_action *action)
{
	unit_control_data control_data;
	real_vector3d aiming_vector;
	real_vector3d facing_vector;
	real_vector3d throttle;

	player_build_aiming_vector_from_facing(player_index, &action->desired_facing_angles, &aiming_vector);
	player_build_facing_vector_from_throttle(player_index, &aiming_vector, &action->throttle, &facing_vector, &throttle);

	unit_control_clear(&control_data);
	control_data.control_flags = action->control_flags;
	control_data.aiming_vector = aiming_vector;
	control_data.looking_vector = aiming_vector;
	control_data.facing_vector = facing_vector;
	control_data.throttle = throttle;
	control_data.primary_trigger = action->primary_trigger;
	control_data.secondary_trigger = action->secondary_trigger;
	control_data.animation_seat = _string_id_combat;
	control_data.weapon_set = action->desired_weapon_set;
	control_data.grenade_index = action->desired_grenade_index;
	control_data.zoom_level = action->desired_zoom_level;
	control_data.aiming_speed = _unit_aiming_speed_alert;
	csmemcpy(control_data.aim_assist_data, &action->aim_assist_data, sizeof(control_data.aim_assist_data));

	{
		unit_datum *unit = unit_get(unit_index);

		unit->unit.flags.set(_unit_velocity_exceeds_motion_sensor_threshold_bit, action->player_velocity_exceeds_motion_sensor_threshold);
	}

	unit_control(unit_index, &control_data);
}

static void player_build_facing_vector_from_throttle(
	long player_index,
	real_vector3d const *desired_aiming_vector,
	real_vector2d const *desired_throttle,
	real_vector3d *out_facing_vector,
	real_vector3d *out_throttle)
{
	player_datum *player = player_get(player_index);
	real_vector3d facing_vector;
	real_vector2d throttle;

	match_assert(THIS_FILE, 4522, desired_aiming_vector);
	match_assert(THIS_FILE, 4523, desired_throttle);
	match_assert(THIS_FILE, 4524, out_facing_vector);
	match_assert(THIS_FILE, 4525, out_throttle);

	facing_vector = *desired_aiming_vector;
	throttle = *desired_throttle;

	if (player_should_rotate_facing(player_index))
	{
		biped_datum *player_biped = biped_get(player->unit_index);
		real_vector3d movement_vector;

		{
			real_vector3d movement_axes[2];

			player_build_axes_from_desired_facing(desired_aiming_vector, &player_biped->object.forward, movement_axes);
			scale_vector3d(&movement_axes[0], desired_throttle->i, &movement_vector);
			point_from_line3d((real_point3d *)&movement_vector, &movement_axes[1], (desired_throttle->j), (real_point3d *)&movement_vector);
		}

		biped_move_calculate_controlled_by_aiming(&movement_vector, desired_aiming_vector, &player_biped->object.forward, NONE, false, &facing_vector, NULL);

		{
			real_vector3d movement_axes[2];

			player_build_axes_from_desired_facing(&facing_vector, &player_biped->object.forward, movement_axes);
			throttle.i = dot_product3d(&movement_vector, &movement_axes[0]);
			throttle.j = dot_product3d(&movement_vector, &movement_axes[1]);
		}

		limit2d(&throttle, 1.0f);
	}

	match_assert_valid_real_normal3d(THIS_FILE, 4568, &facing_vector);
	match_assert_valid_real_vector2d(THIS_FILE, 4569, &throttle);
	match_assert(THIS_FILE, 4570, throttle.i>=-1.0f && throttle.i<=+1.0f);
	match_assert(THIS_FILE, 4571, throttle.j>=-1.0f && throttle.j<=+1.0f);

	*out_facing_vector = facing_vector;
	out_throttle->i = throttle.i;
	out_throttle->j = throttle.j;
	out_throttle->k = 0.0f;
}

static void player_build_axes_from_desired_facing(
	real_vector3d const *desired_facing_vector,
	real_vector3d const *current_facing_vector,
	real_vector3d *axes)
{
	match_assert(THIS_FILE, 4464, desired_facing_vector);
	match_assert(THIS_FILE, 4465, current_facing_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 4466, desired_facing_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 4467, current_facing_vector);

	axes[0] = *desired_facing_vector;
	axes[0].k = 0.0f;

	if (normalize3d(&axes[0]) == 0.0f)
	{
		axes[0] = *current_facing_vector;
		axes[0].k = 0.0f;

		if (normalize3d(&axes[0]) == 0.0f)
		{
			axes[0] = *global_forward3d;
		}
	}

	set_real_vector3d(&axes[1], -axes[0].j, axes[0].i, 0.0f);
}

static bool player_should_rotate_facing(long player_index)
{
	player_datum *player = player_get(player_index);
	bool should_rotate = false;

	if (player->unit_index != NONE && TEST_BIT(_object_mask_biped, object_get_type(player->unit_index)))
	{
		biped_datum *biped = biped_get(player->unit_index);

		should_rotate = biped->object.parent_object_index == NONE
			&& biped_get_movement_type(player->unit_index) == c_character_physics_component::_mode_ground
			&& !biped_in_airborne_state(player->unit_index);
	}

	if (disable_player_rotation)
	{
		should_rotate = false;
	}

	return should_rotate;
}

static void player_suppress_control(long player_index, long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_control_data control_data;

	unit_control_clear(&control_data);
	control_data.facing_vector = unit->unit.desired_facing_vector;
	control_data.aiming_vector = unit->unit.desired_aiming_vector;
	control_data.looking_vector = unit->unit.desired_looking_vector;
	unit_control(unit_index, &control_data);
}

void players_compute_combined_pvs(unsigned long *combined_pvs, bool local_only, long *activation_reason)
{
	structure_bsp *structure_bsp = global_structure_bsp_get();
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);

	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (local_only && player->user_index == NONE)
		{
		}
		else if (player->cluster_index != NONE)
		{
			unsigned long player_active_pvs[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
			long pvs_size_bytes = BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count) * sizeof(unsigned long);

			match_assert(THIS_FILE, 4662, pvs_size_bytes<=sizeof(player_active_pvs));

			structure_bsp_compute_cluster_active_pvs(structure_bsp, player->cluster_index, player_active_pvs, (short)pvs_size_bytes);

			if (activation_reason)
			{
				unsigned long const *player_pvs = structure_bsp_get_cluster_pvs(structure_bsp, player->cluster_index);
				long cluster_index;

				for (cluster_index = 0; cluster_index < structure_bsp->clusters.count; cluster_index++)
				{
					if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4673, combined_pvs), cluster_index) && BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4674, player_pvs), cluster_index))
					{
						if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4676, player_active_pvs), cluster_index))
						{
							activation_reason[cluster_index] = _cluster_activation_reason_player_pvs;
						}
						else
						{
							activation_reason[cluster_index] = _cluster_activation_reason_player_pvs_inactive;
						}
					}
				}
			}

			bit_vector_or(structure_bsp->clusters.count, combined_pvs, player_active_pvs, combined_pvs);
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
			unsigned long accept_type_mask = _object_mask_item | _object_mask_machine | _object_mask_crate;
			long object_indices[16];
			long object_count = objects_in_sphere(
				0,
				accept_type_mask,
				&unit->object.location,
				&unit->object.bounding_sphere_center,
				unit->object.bounding_sphere_radius + k_examine_nearby_object_bonus,
				object_indices,
				NUMBEROF(object_indices));

			for (long index = 0; index < object_count; index++)
			{
				object_datum *object = object_get(object_indices[index]);

				switch (object->object.object_identifier.get_type())
				{
				case _object_type_weapon:
				case _object_type_equipment:
					player_examine_nearby_item(player_index, object_indices[index]);
					break;
				}

				if (object->object.object_identifier.get_type() == _object_type_crate || object->object.object_identifier.get_type() == _object_type_machine)
				{
					long child_object_index = object->object.first_child_object_index;

					while (child_object_index != NONE && object_count < NUMBEROF(object_indices))
					{
						object_datum *child_object = object_get(child_object_index);

						object_indices[object_count] = child_object_index;
						object_count++;
						child_object_index = child_object->object.next_object_index;
					}
				}
			}
		}
	}
}

void player_approve_pickup_weapon(long player_index, long weapon_index, unit_weapon_pickup_result *pickup_result)
{
	player_datum *player = player_get(player_index);
	unit_datum *unit = unit_get(player->unit_index);
	long current_weapon_indices[k_unit_weapon_set_count];
	long desired_weapon_indices[k_unit_weapon_set_count];
	long inventory_weapon_count = 0;

	match_assert(THIS_FILE, 4762, pickup_result);

	for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
	{
		current_weapon_indices[weapon_set_index] = unit_inventory_get_weapon(player->unit_index, unit_get(player->unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);
		desired_weapon_indices[weapon_set_index] = unit_inventory_get_weapon(player->unit_index, unit_get(player->unit_index)->unit.desired_weapon_set.weapon_indices[weapon_set_index]);

		if (current_weapon_indices[weapon_set_index] != NONE && weapon_must_be_readied(current_weapon_indices[weapon_set_index]))
		{
			pickup_result->can_pick_up[weapon_set_index] = false;
			pickup_result->can_swap_for_current[weapon_set_index] = false;
		}
	}

	if (unit->object.parent_object_index != NONE)
	{
		for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
		{
			pickup_result->can_pick_up[weapon_set_index] = false;
			pickup_result->can_swap_for_current[weapon_set_index] = false;
		}
	}

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		long inventory_weapon_index = unit->unit.weapon_object_indices[inventory_index];

		if (inventory_weapon_index != NONE && weapon_counts_towards_inventory_limit(inventory_weapon_index))
		{
			bool weapon_counts = true;

			if (weapon_can_be_dual_wielded(weapon_index)
				&& inventory_weapon_index == current_weapon_indices[_unit_weapon_set_secondary]
				&& inventory_weapon_index == desired_weapon_indices[_unit_weapon_set_secondary])
			{
				weapon_counts = false;
			}

			if (weapon_counts)
			{
				inventory_weapon_count++;
			}
		}
	}

	if (inventory_weapon_count >= 2)
	{
		for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
		{
			if (weapon_set_index == _unit_weapon_set_secondary)
			{
				if (current_weapon_indices[weapon_set_index] != NONE && weapon_counts_towards_inventory_limit(current_weapon_indices[weapon_set_index]))
				{
					pickup_result->can_pick_up[weapon_set_index] = false;
				}
			}
			else if (weapon_counts_towards_inventory_limit(weapon_index))
			{
				pickup_result->can_pick_up[weapon_set_index] = false;

				if (current_weapon_indices[weapon_set_index] != NONE && !weapon_counts_towards_inventory_limit(current_weapon_indices[weapon_set_index]))
				{
					pickup_result->can_swap_for_current[weapon_set_index] = false;
				}
			}
		}
	}
}

static void player_examine_nearby_item(long player_index, long item_index)
{
	player_datum *player = player_get(player_index);

	if (player->unit_index != NONE)
	{
		unit_datum *unit = unit_get(player->unit_index);
		item_datum *item = item_get(item_index);
		bool parent_object_can_have_attached_weapons = false;

		if (item->object.parent_object_index != NONE)
		{
			e_object_type parent_object_type = object_get_type(item->object.parent_object_index);

			parent_object_can_have_attached_weapons = parent_object_type == _object_type_crate || parent_object_type == _object_type_machine;
		}

		if ((item->object.parent_object_index == NONE || parent_object_can_have_attached_weapons)
			&& item->item.ignore_object_index != player->unit_index
			&& distance_squared3d(&unit->object.bounding_sphere_center, &item->object.bounding_sphere_center) < SQR(unit->object.bounding_sphere_radius + k_examine_nearby_object_bonus)
			&& (!game_is_multiplayer() || unit_can_reach_item(player->unit_index, item_index)))
		{
			bool handled = false;

			for (short index = 0; index < k_maximum_weapons_per_unit; index++)
			{
				long primary_weapon_index = unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary];
				long weapon_index = unit->unit.weapon_object_indices[(index + (primary_weapon_index >= 0 ? primary_weapon_index : 0)) % k_maximum_weapons_per_unit];
				short rounds_picked_up;

				if (weapon_index != NONE
					&& weapon_handle_potential_inventory_item(weapon_index, item_index, player->unit_index, player->user_index, &rounds_picked_up))
				{
					if (rounds_picked_up > 0)
					{
						data_mine_insert_equipment_event(_event_sp_game_ammo_pickup, player_index, item_get(item_index)->definition_index);
#ifndef TAG_BUILD
						hud_picked_up_ammunition(player->user_index, weapon_get(weapon_index)->definition_index, rounds_picked_up);
#endif
					}

					break;
				}
			}

			if (!handled)
			{
				equipment_datum *equipment = equipment_try_and_get(item_index);

				if (equipment)
				{
					equipment_definition *equipment_definition = equipment_definition_get(equipment->definition_index);

					if (equipment_definition->equipment.powerup_type == _equipment_powerup_grenade)
					{
						if (unit_add_grenade_to_inventory(player->unit_index, item_index))
						{
							data_mine_insert_equipment_event(_event_sp_game_grenade_pickup, player_index, equipment->definition_index);
#ifndef TAG_BUILD
							hud_picked_up_grenade(player->user_index, equipment->definition_index);
#endif
						}
					}
					else if (equipment_definition->equipment.powerup_type != _equipment_powerup_none)
					{
						long current_equipment_index = unit_get_current_equipment(player->unit_index);

						if (current_equipment_index == NONE)
						{
							if (game_is_predicted())
							{
#ifndef TAG_BUILD
								simulation_request_pickup_powerup(player_index, item_index);
#endif
							}
							else
							{
								player_handle_powerup_equipment(player_index, item_index);
							}
						}
						else
						{
							/* an original bug: this is the definition of the nearby item, not of current_equipment_index */
							::equipment_definition *current_equipment_definition = equipment_definition_get(equipment->definition_index);

							if (equipment_definition->equipment.powerup_type != current_equipment_definition->equipment.powerup_type)
							{
							}
						}
					}
				}
			}

			if (!handled && TEST_BIT(_object_mask_weapon, object_get_type(item_index)))
			{
				unit_weapon_pickup_result pickup_result;

				if (unit_can_pickup_weapon(player->unit_index, item_index, &pickup_result)
					&& pickup_result.can_pick_up[_unit_weapon_set_primary]
					&& player_should_auto_pickup_weapon(player_index, item_index))
				{
					if (game_is_predicted())
					{
#ifndef TAG_BUILD
						simulation_request_pickup_weapon(player->unit_index, item_index, _unit_add_weapon_as_primary_weapon);
#endif
					}
					else
					{
						unit_action_request request;

						csmemset(&request, 0, sizeof(request));
						request.type = _unit_action_weapon_pickup;
						request.weapon_pickup.weapon_index = item_index;
						request.weapon_pickup.add_weapon_mode = _unit_add_weapon_as_primary_weapon;
						unit_action_submit(player->unit_index, &request);
					}
				}
			}

			game_engine_player_nearby_item(player_index, item_index);
		}
	}
}

static bool player_should_auto_pickup_weapon(long player_index, long weapon_index)
{
	player_datum *player = player_get(player_index);
	bool autopickup;

	if (unit_inventory_next_weapon(player->unit_index, NONE, false) == NONE)
	{
		autopickup = true;
	}
	else if (game_is_multiplayer())
	{
		autopickup = false;
	}
	else if (unit_get_current_backpack_weapon(player->unit_index) == NONE && !unit_is_dual_wielding(player->unit_index))
	{
		autopickup = true;
	}
	else
	{
		autopickup = false;
	}

	return autopickup;
}

void player_find_action_context(long player_index, s_player_action_context *out_action_context)
{
	c_profile_section_scoped profile_scope_player_find_action_context(&profile_section_player_find_action_context);
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 5076, out_action_context);

	player_action_context_clear(out_action_context);

	if (player->unit_index != NONE)
	{
		unit_datum *unit = unit_get(player->unit_index);

		if (unit->object.parent_object_index == NONE)
		{
			unsigned long const exclude_type_mask = _object_mask_garbage | _object_mask_projectile | _object_mask_sound_scenery | _object_mask_creature;
			real const maximum_vehicle_radius = 3.0f;
			real const normal_search_radius = unit->object.bounding_sphere_radius + k_examine_nearby_object_bonus + k_examine_nearby_object_multiplayer_bonus;
			real const vehicle_search_radius = normal_search_radius + maximum_vehicle_radius;
			unsigned long object_type_masks[2] = { _object_mask_weapon, ~_object_mask_weapon };
			real search_radii[2] = { normal_search_radius, vehicle_search_radius };

			/* the weapons first, then everything else */
			for (long pass_index = 0; pass_index < NUMBEROF(object_type_masks); pass_index++)
			{
				unsigned long object_type_mask = object_type_masks[pass_index];
				real search_radius = search_radii[pass_index];
				long object_indices[64];
				long object_count = objects_in_sphere(
					0,
					object_type_mask & ~exclude_type_mask,
					&unit->object.location,
					&unit->object.bounding_sphere_center,
					search_radius,
					object_indices,
					NUMBEROF(object_indices));

				for (long index = 0; index < object_count; index++)
				{
					object_datum *object = object_get(object_indices[index]);
					e_object_type object_type = object->object.object_identifier.get_type();

					if (TEST_BIT(exclude_type_mask, object_type))
					{
						continue;
					}
					else if (TEST_BIT(_object_mask_weapon | _object_mask_machine | _object_mask_control, object_type)
						&& !point_in_sphere(&unit->object.bounding_sphere_center, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius + normal_search_radius))
					{
						continue;
					}

					switch (object_type)
					{
					case _object_type_weapon:
						player_consider_weapon_interaction(player_index, object_indices[index], out_action_context);
						break;

					case _object_type_control:
						player_consider_control_interaction(player_index, object_indices[index], out_action_context);
						break;

					case _object_type_vehicle:
						player_consider_vehicle_interaction(player_index, object_indices[index], out_action_context);
						break;

					case _object_type_biped:
						player_consider_biped_interaction(player_index, object_indices[index], out_action_context);
						break;

					default:
					{
						long child_object_index = object->object.first_child_object_index;

						while (child_object_index != NONE && object_count < NUMBEROF(object_indices))
						{
							object_datum *child_object = object_get(child_object_index);

							object_indices[object_count] = child_object_index;
							object_count++;
							child_object_index = child_object->object.next_object_index;
						}

						break;
					}
					}
				}
			}
		}
	}
}

static void player_consider_vehicle_interaction(long player_index, long vehicle_index, s_player_action_context *result)
{
	player_datum *player = player_get(player_index);
	vehicle_datum *vehicle = vehicle_get(vehicle_index);

	if (!vehicle->object.damage_flags.test(_object_dead_bit))
	{
		if (!vehicle_is_flipped(vehicle_index))
		{
			if (!unit_is_overcharging_weapon(player->unit_index) && !TEST_BIT(player->flags, _player_vehicle_entrance_ban_bit))
			{
				long found_unit_index = NONE;
				short found_seat_index = NONE;
				short nearby_seat_result = unit_find_nearby_seat(player->unit_index, vehicle_index, &found_unit_index, &found_seat_index);

				if (nearby_seat_result != _unit_nearby_seat_result_none)
				{
					s_player_interaction interaction;

					match_assert(THIS_FILE, 5255, found_unit_index!=NONE);
					match_assert(THIS_FILE, 5256, found_seat_index!=NONE);

					csmemset(&interaction, 0, sizeof(interaction));

					switch (nearby_seat_result)
					{
					case _unit_nearby_seat_result_empty:
						interaction.type = _player_interaction_enter_vehicle;
						break;
					case _unit_nearby_seat_result_occupied_by_friend:
						interaction.type = _player_interaction_evict_from_vehicle;
						break;
					case _unit_nearby_seat_result_boarding:
						interaction.type = _player_interaction_board_vehicle;
						break;
					}

					interaction.object_index = found_unit_index;
					interaction.seat_index = found_seat_index;
					player_evaluate_interaction(player_index, &interaction, &result->interaction);
				}
			}
		}
		else if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);
			real maximum_distance = 0.2f;

			if (!vehicle->vehicle.flags.test(_vehicle_upending_bit)
				&& vehicle->unit.motion_control_unit_index == NONE
				&& distance_squared3d(&unit->object.bounding_sphere_center, &vehicle->object.bounding_sphere_center) < SQR(vehicle->object.bounding_sphere_radius + unit->object.bounding_sphere_radius + maximum_distance))
			{
				s_player_interaction interaction;

				csmemset(&interaction, 0, sizeof(interaction));
				interaction.type = _player_interaction_flip_vehicle;
				interaction.object_index = vehicle_index;
				player_evaluate_interaction(player_index, &interaction, &result->interaction);
			}
		}
	}
}

static bool player_evaluate_interaction(long player_index, s_player_interaction const *interaction, s_player_interaction *current_interaction)
{
	player_datum *player = player_get(player_index);
	bool success = false;

	match_assert(THIS_FILE, 5195, interaction);
	match_assert(THIS_FILE, 5196, current_interaction);
	match_assert(THIS_FILE, 5197, player_interaction_valid(interaction));
	match_assert(THIS_FILE, 5198, player_interaction_valid(current_interaction));
	match_assert(THIS_FILE, 5199, object_try_and_get(interaction->object_index)!=NULL);
	match_assert(THIS_FILE, 5200, player->unit_index!=NONE);

	if (interaction->type > current_interaction->type)
	{
		success = true;
	}
	else if (interaction->type == current_interaction->type)
	{
		real_point3d unit_origin;
		real_point3d old_object_origin;
		real_point3d new_object_origin;

		object_get_origin(player->unit_index, &unit_origin);
		object_get_origin(current_interaction->object_index, &old_object_origin);
		object_get_origin(interaction->object_index, &new_object_origin);

		success = distance_squared3d(&unit_origin, &new_object_origin) < distance_squared3d(&unit_origin, &old_object_origin);
	}

	if (success)
	{
		*current_interaction = *interaction;
	}

	return success;
}

static void player_consider_biped_interaction(long player_index, long biped_index, s_player_action_context *result)
{
	player_datum const *player = player_get(player_index);
	biped_datum const *biped = biped_get(biped_index);

	if (TEST_BIT(_object_mask_biped, object_get_type(player->unit_index)) && !biped->object.damage_flags.test(_object_dead_bit))
	{
		if (game_team_is_enemy(player->configuration.team_index, biped->unit.team_index))
		{
			result->melee_target_unit_index = biped_calculate_better_melee_target(player->unit_index, biped_index, result->melee_target_unit_index);
		}
		else if (biped_can_trade_weapon_with_player(player_index, biped_index))
		{
			s_player_interaction interaction;

			csmemset(&interaction, 0, sizeof(interaction));
			interaction.type = _player_interaction_trade_weapon;
			interaction.object_index = biped_index;
			player_evaluate_interaction(player_index, &interaction, &result->interaction);
		}
	}
}

static void player_consider_control_interaction(long player_index, long control_index, s_player_action_context *result)
{
	player_datum const *player = player_get(player_index);
	unit_datum const *unit = unit_get(player->unit_index);
	control_datum const *control = control_get(control_index);
	real_point3d camera;

	unit_get_camera_position(player->unit_index, &camera);

	if (fast_vector_intersects_sphere(&camera, &unit->unit.aiming_vector, &control->object.bounding_sphere_center, (control->object.bounding_sphere_radius))
		&& device_frontfacing(control_index, &camera, &unit->unit.aiming_vector)
		&& device_can_change_position(control_index))
	{
		s_player_interaction interaction;

		csmemset(&interaction, 0, sizeof(interaction));
		interaction.type = _player_interaction_touch_device;
		interaction.object_index = control_index;
		player_evaluate_interaction(player_index, &interaction, &result->interaction);
	}
}

static void player_consider_weapon_interaction(long player_index, long weapon_index, s_player_action_context *result)
{
	player_datum const *player = player_get(player_index);
	unit_datum const *unit = unit_get(player->unit_index);
	weapon_datum const *weapon = weapon_get(weapon_index);
	bool multiplayer_weapon = weapon_get_multiplayer_type(weapon_index) != _weapon_multiplayer_type_none;
	real search_distance = unit->object.bounding_sphere_radius + k_examine_nearby_object_bonus + (multiplayer_weapon ? k_examine_nearby_object_multiplayer_bonus : 0.0f);

	if (!weapon->item.flags.test(_item_in_unit_inventory_bit)
		&& weapon->item.ignore_object_index != player->unit_index
		&& distance_squared3d(&unit->object.bounding_sphere_center, &weapon->object.bounding_sphere_center) < search_distance * search_distance)
	{
		unit_weapon_pickup_result pickup_result;

		if (unit_can_pickup_weapon(player->unit_index, weapon_index, &pickup_result))
		{
			s_player_interaction interaction;
			long pick_up_flags = 0;
			s_player_interaction original_interaction;

			if (pickup_result.can_pick_up[_unit_weapon_set_primary])
			{
				SET_FLAG(pick_up_flags, _player_pick_up_weapon_primary_add_bit, true);
			}
			else if (pickup_result.can_swap_for_current[_unit_weapon_set_primary])
			{
				SET_FLAG(pick_up_flags, _player_pick_up_weapon_primary_swap_bit, true);
			}

			if (pickup_result.can_pick_up[_unit_weapon_set_secondary])
			{
				SET_FLAG(pick_up_flags, _player_pick_up_weapon_secondary_add_bit, true);
			}
			else if (pickup_result.can_swap_for_current[_unit_weapon_set_secondary])
			{
				SET_FLAG(pick_up_flags, _player_pick_up_weapon_secondary_swap_bit, true);
			}

			csmemset(&interaction, 0, sizeof(interaction));
			interaction.type = multiplayer_weapon ? _player_interaction_pick_up_multiplayer_weapon : _player_interaction_pick_up_weapon;
			interaction.object_index = weapon_index;
			interaction.pick_up_flags = (byte)pick_up_flags;
			original_interaction = result->interaction;

			if (player_evaluate_interaction(player_index, &interaction, &result->interaction) && game_is_multiplayer() && !unit_can_reach_item(player->unit_index, weapon_index))
			{
				result->interaction = original_interaction;
			}
		}
	}
}

bool player_interaction_exists(long player_index, unsigned long object_type_mask, s_player_interaction const *interaction)
{
	object_datum const *object;
	bool interaction_exists = false;

	match_assert(THIS_FILE, 5445, player_interaction_valid(interaction));

	object = (object_datum const *)object_try_and_get_unsafe_and_verify_type(interaction->object_index, _object_mask_all);
	if (object != NULL)
	{
		interaction_exists = TEST_MASK(FLAG(object_get_type(interaction->object_index)), object_type_mask);
	}

	return interaction_exists;
}

static bool player_try_to_swap_weapons(long player_index, unsigned long action_flags, bool primary_weapon, s_player_interaction const *interaction)
{
	player_datum const *player = player_get(player_index);
	bool handled = false;

	match_assert(THIS_FILE, 5465, player_interaction_valid(interaction));

	if ((interaction->type == _player_interaction_pick_up_weapon || interaction->type == _player_interaction_pick_up_multiplayer_weapon)
		&& player_interaction_exists(player_index, _object_mask_weapon, interaction))
	{
		long weapon_index = interaction->object_index;
		weapon_datum const *weapon = weapon_get(weapon_index);

		if (weapon->item.inventory_unit_index == NONE)
		{
			unit_weapon_pickup_result pickup_result;

			if (unit_can_pickup_weapon(player->unit_index, weapon_index, &pickup_result))
			{
				long add_weapon_mode = NONE;

				if (primary_weapon)
				{
					if (pickup_result.can_pick_up[_unit_weapon_set_primary])
					{
						add_weapon_mode = _unit_add_weapon_as_primary_weapon;
					}
					else if (pickup_result.can_swap_for_current[_unit_weapon_set_primary])
					{
						add_weapon_mode = _unit_add_weapon_swap_for_primary_weapon;
					}
				}
				else
				{
					if (pickup_result.can_pick_up[_unit_weapon_set_secondary])
					{
						add_weapon_mode = _unit_add_weapon_as_secondary_weapon;
					}
					else if (pickup_result.can_swap_for_current[_unit_weapon_set_secondary])
					{
						add_weapon_mode = _unit_add_weapon_swap_for_secondary_weapon;
					}
				}

				if (add_weapon_mode != NONE)
				{
					bool secondary_weapon = !primary_weapon;
					bool primary_requested = TEST_BIT(action_flags, _player_action_pick_up_primary_weapon_bit) && primary_weapon && interaction->type == _player_interaction_pick_up_weapon;
					bool primary_multiplayer_requested = TEST_BIT(action_flags, _player_action_pick_up_primary_multiplayer_weapon_bit) && primary_weapon && interaction->type == _player_interaction_pick_up_multiplayer_weapon;
					bool secondary_requested = TEST_BIT(action_flags, _player_action_pick_up_secondary_weapon_bit) && secondary_weapon && interaction->type == _player_interaction_pick_up_weapon;
					bool secondary_multiplayer_requested = TEST_BIT(action_flags, _player_action_pick_up_secondary_multiplayer_weapon_bit) && secondary_weapon && interaction->type == _player_interaction_pick_up_multiplayer_weapon;

					if (game_is_predicted())
					{
#ifndef TAG_BUILD
						if (primary_requested || primary_multiplayer_requested || secondary_requested || secondary_multiplayer_requested)
						{
							simulation_request_pickup_weapon(player->unit_index, weapon_index, (short)add_weapon_mode);
						}
#endif
						handled = true;
					}
					else
					{
						unit_action_request request;

						if (primary_weapon)
						{
							/* a guess: something that the compiler dropped stood here, the registers show it */
						}
						csmemset(&request, 0, sizeof(request));
						request.type = _unit_action_weapon_pickup;
						request.weapon_pickup.weapon_index = weapon_index;
						request.weapon_pickup.add_weapon_mode = (short)add_weapon_mode;

						if (primary_requested || primary_multiplayer_requested || secondary_requested || secondary_multiplayer_requested)
						{
#ifndef TAG_BUILD
							s_achievement_event_weapon_picked_up event(weapon_index);

							achievement_manager::get()->handle_event(&event);

#endif
							if (unit_action_submit(player->unit_index, &request))
							{
								handled = true;
							}
							else
							{
								error(_error_silent, "### ERROR player_handle_swap_weapons 0x%08X couldn't add weapon %s to inventory", player_index, tag_name_strip_path(tag_get_name(weapon->definition_index)));
							}
						}
						else
						{
							handled = true;
						}
					}
				}
			}
		}
	}

	return handled;
}

static bool player_try_to_put_away_weapon(long player_index, unsigned long action_flags, bool primary_weapon)
{
	player_datum const *player = player_get(player_index);
	bool handled = false;

	if (player->unit_index != NONE)
	{
		long weapon_set_index = primary_weapon ? _unit_weapon_set_primary : _unit_weapon_set_secondary;
		long weapon_index = unit_inventory_get_weapon(player->unit_index, unit_get(player->unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

		if (weapon_index != NONE)
		{
			unit_weapon_pickup_result pickup_result;

			if (unit_can_pickup_weapon(player->unit_index, weapon_index, &pickup_result) && pickup_result.can_pick_up[weapon_set_index])
			{
				if (TEST_BIT(action_flags, _player_action_put_away_weapon_bit) || TEST_BIT(action_flags, _player_action_drop_weapon_bit))
				{
					if (game_is_predicted())
					{
#ifndef TAG_BUILD
						simulation_request_put_away_weapon(player->unit_index, (short)weapon_set_index);
#endif
						handled = true;
					}
					else if (unit_put_away_weapon(player->unit_index, (short)weapon_set_index, false))
					{
						handled = true;
					}
				}
				else
				{
					handled = true;
				}
			}
		}
	}

	return handled;
}

static bool player_try_to_drop_weapon(long player_index, unsigned long action_flags, bool primary_weapon)
{
	player_datum const *player = player_get(player_index);
	bool handled = false;

	if (player->unit_index != NONE)
	{
		long weapon_set_index = primary_weapon ? _unit_weapon_set_primary : _unit_weapon_set_secondary;
		long weapon_index = unit_inventory_get_weapon(player->unit_index, unit_get(player->unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

		if (weapon_index != NONE)
		{
			if (primary_weapon || TEST_BIT(action_flags, _player_action_drop_weapon_bit))
			{
				if (game_is_predicted())
				{
#ifndef TAG_BUILD
					simulation_request_drop_weapon(player->unit_index, (short)weapon_set_index);
#endif
					handled = true;
				}
				else
				{
					handled = unit_action_submit(player->unit_index, primary_weapon ? _unit_action_primary_weapon_drop : _unit_action_secondary_weapon_drop);
				}
			}
			else
			{
				handled = true;
			}
		}
	}

	return handled;
}

static bool player_handle_interaction_press(long player_index, unsigned long action_flags, s_player_interaction const *interaction)
{
	player_datum const *player = player_get(player_index);
	bool handled = false;

	match_assert(THIS_FILE, 5693, player_interaction_valid(interaction));

	switch (interaction->type)
	{
	case _player_interaction_flip_vehicle:
		if (player_interaction_exists(player_index, _object_mask_vehicle, interaction))
		{
			if (TEST_BIT(action_flags, _player_action_flip_vehicle_bit))
			{
				if (game_is_predicted())
				{
#ifndef TAG_BUILD
					simulation_request_flip_vehicle(player->unit_index, interaction->object_index);
#endif
				}
				else
				{
					unit_action_request request;

					request.type = _unit_action_vehicle_flip;
					request.vehicle_flip.flipper_unit_index = player->unit_index;
					unit_action_submit(interaction->object_index, &request);
				}
			}

			handled = true;
		}
		break;
	}

	return handled;
}

static bool player_handle_interaction_held(long player_index, unsigned long action_flags, s_player_interaction const *interaction)
{
	player_datum const *player = player_get(player_index);
	bool handled = false;
	long action_flag = 0;

	match_assert(THIS_FILE, 5742, player_interaction_valid(interaction));

	switch (interaction->type)
	{
	case _player_interaction_touch_device:
		if (player_interaction_exists(player_index, _object_mask_device, interaction))
		{
			if (TEST_BIT(action_flags, _player_action_touch_device_bit))
			{
				if (game_is_predicted())
				{
#ifndef TAG_BUILD
					simulation_request_touch_device(player->unit_index, interaction->object_index);
#endif
					player_training_device_touched(interaction->object_index, player_index);
				}
				else
				{
					device_touched(interaction->object_index, player->unit_index);
					player_training_device_touched(interaction->object_index, player_index);
				}

				player_control_suppress_rotate_weapons(player->user_index);
			}

			handled = true;
		}
		break;

	case _player_interaction_enter_vehicle:
		if (action_flag == 0)
		{
			action_flag = _player_action_enter_vehicle_bit;
		}
		do { } while (0); /* the original has an empty loop here, a macro that says that the case goes on */

	case _player_interaction_board_vehicle:
		if (action_flag == 0)
		{
			action_flag = _player_action_board_vehicle_bit;
		}
		do { } while (0); /* the original has an empty loop here, a macro that says that the case goes on */

	case _player_interaction_evict_from_vehicle:
		if (action_flag == 0)
		{
			action_flag = _player_action_evict_from_vehicle_bit;
		}

		if (player_interaction_exists(player_index, _object_mask_unit, interaction))
		{
			unit_datum const *interaction_unit = unit_get(interaction->object_index);
			unit_definition const *interaction_unit_definition = unit_definition_get(interaction_unit->definition_index);
			match_assert(THIS_FILE, 5790, interaction_unit_definition);
			short seat_index = interaction->seat_index;

			if (seat_index >= 0 && seat_index < interaction_unit_definition->unit.seats.count)
			{
				long occupant_unit_index = NONE;
				bool boarding_seat = false;

				if (unit_can_enter_seat(player->unit_index, interaction->object_index, interaction->seat_index, &occupant_unit_index, &boarding_seat))
				{
					if (TEST_BIT(action_flags, action_flag))
					{
						if (game_is_predicted())
						{
#ifndef TAG_BUILD
							simulation_request_unit_enter_vehicle(player->unit_index, interaction->object_index, seat_index);
#endif
						}
						else
						{
							unit_action_request request;

							request.type = _unit_action_vehicle_enter;
							request.vehicle_enter.vehicle_index = interaction->object_index;
							request.vehicle_enter.seat_index = seat_index;
							request.vehicle_enter.immediate = false;
							request.vehicle_enter.force_entry = false;
							unit_action_submit(player->unit_index, &request);
						}
					}

					handled = true;
				}
				else if (occupant_unit_index != NONE)
				{
#ifndef TAG_BUILD
					if (TEST_BIT(action_flags, action_flag))
					{
						unit_datum const *unit = unit_get(occupant_unit_index);

						if (game_is_predicted())
						{
						}
						else if (unit->unit.actor_index != NONE)
						{
							ai_try_vehicle_eviction(unit->unit.actor_index, player->unit_index, true);
						}
					}

#endif
					handled = true;
				}
			}
			else
			{
				error(_error_silent, "player_handle_interaction_held: player 0x%08X interaction type %d object 0x%08X seat index #%d outside range [0, %d)", player_index, interaction->type, interaction->object_index, seat_index, interaction_unit_definition->unit.seats.count);
			}
		}
		break;

	case _player_interaction_trade_weapon:
		if (TEST_BIT(action_flags, _player_action_trade_weapon_bit))
		{
			if (game_is_predicted())
			{
			}
			else
			{
				unit_action_request request;

				request.type = _unit_action_weapon_trade;
				request.weapon_trade.player_index = player_index;
				handled = unit_action_submit(interaction->object_index, &request);
			}
		}
		break;
	}

	return handled;
}

static void player_handle_powerup_equipment(long player_index, long equipment_index)
{
	player_datum const *player = player_get(player_index);
	equipment_datum const *equipment = equipment_get(equipment_index);
	object_header_datum const *object_header = object_header_get(equipment_index);
	equipment_definition const *equipment_definition = equipment_definition_get(equipment->definition_index);
	match_assert(THIS_FILE, 5899, equipment_definition);
	short powerup_duration = (short)game_seconds_to_ticks_round(equipment_definition->equipment.powerup_duration);
	bool object_being_deleted = false;

	if (TEST_FLAG(object_header->flags, _object_header_being_deleted_bit))
	{
		object_being_deleted = true;
	}

	if (powerup_duration > 0 && !object_being_deleted)
	{
		bool picked_up = false;

		if (equipment_definition->equipment.powerup_type == _equipment_powerup_double_speed)
		{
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
				match_unreachable(THIS_FILE, 5948);
			}

			picked_up = player_handle_powerup(player_index, player_powerup_type, powerup_duration);

			if (picked_up && player_powerup_type == _player_powerup_active_camouflage)
			{
				player_active_camo_screen_effect(player_index);
			}
		}

		if (picked_up)
		{
			long definition_index = equipment_get(equipment_index)->definition_index;

			data_mine_insert_equipment_event(_event_sp_game_equipment_pickup, player_index, definition_index);
#ifndef TAG_BUILD
			hud_picked_up_powerup(player->user_index, definition_index);
#endif
			simulation_action_pickup_powerup(player->unit_index, definition_index);

			if (player->user_index != NONE)
			{
				equipment_handle_pickup(equipment_index);
			}

			object_delete(equipment_index);
		}
	}
}

bool player_handle_powerup(long player_index, short powerup_type, short duration_in_ticks)
{
	player_datum *player = player_get(player_index);
	bool handled = false;

	match_assert(THIS_FILE, 5991, powerup_type>=0 && powerup_type<k_player_powerup_count);

	if (powerup_type == _player_powerup_active_camouflage)
	{
		long unit_index = player->unit_index;
		unit_datum *unit = unit_get(unit_index);

		if (unit->unit.flags.test(_unit_active_camouflaged_bit))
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

	match_assert(THIS_FILE, 6036, powerup_type>=0 && powerup_type<k_player_powerup_count);

	if (player->powerup_durations[powerup_type] == 0)
	{
		player_powerup_on(player_index, powerup_type);
	}

	player->powerup_durations[powerup_type] = MAX(player->powerup_durations[powerup_type], minor_duration);
}

void player_handle_weapon_added(long player_index, short weapon_inventory_index)
{
	player_datum const *player = player_get(player_index);

	if (player->user_index != NONE)
	{
		player_control_handle_weapon_added(player->user_index, weapon_inventory_index);
	}
}

void player_handle_weapon_put_away(long player_index, short weapon_set_index)
{
	player_datum const *player = player_get(player_index);

	if (player->user_index != NONE)
	{
		player_control_handle_weapon_put_away(player->user_index, weapon_set_index);
	}
}

void player_suppress_action(long player_index, bool action_type)
{
	player_datum *player = player_get(player_index);

	if (action_type)
	{
		SET_FLAG(player->flags, _player_action_suppress_primary_bit, true);
	}
	else
	{
		SET_FLAG(player->flags, _player_action_suppress_secondary_bit, true);
		if (player->user_index != NONE)
		{
			player_control_suppress_rotate_weapons(player->user_index);
		}
	}
}

void player_notify_vehicle_ejection_finished(long player_index)
{
	if (!game_is_predicted())
	{
		player_datum *player = player_get(player_index);

		SET_FLAG(player->flags, _player_vehicle_entrance_ban_bit, true);
		player->vehicle_ban_timer = (short)game_seconds_to_ticks_round(k_ejection_vehicle_ban_time);
		simulation_action_game_engine_player_update((short)DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index), FLAG(_simulation_game_engine_player_update_vehicle_entrance_ban_bit));
	}
}

static void player_update_powerups(long player_index)
{
	player_datum *player = player_get(player_index);

	for (short powerup_type = 0; powerup_type < k_player_powerup_count; powerup_type++)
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

	switch (powerup_type)
	{
	case _player_powerup_active_camouflage:
		unit_active_camouflage_enable(player->unit_index, 1.0f, false);
		break;
	}
}

static void player_powerup_additional(long player_index, short powerup_type)
{
	player_datum *player = player_get(player_index);

	switch (powerup_type)
	{
	case _player_powerup_active_camouflage:
		unit_active_camouflage_enable(player->unit_index, 1.0f, true);
		break;
	}
}

static void player_powerup_off(long player_index, short powerup_type)
{
	player_datum *player = player_get(player_index);

	switch (powerup_type)
	{
	case _player_powerup_active_camouflage:
		unit_active_camouflage_disable(player->unit_index, 1.0f);
		break;
	}
}

static void players_death_status_update(void)
{
	c_data_iterator<player_datum> player_iterator;

	players_globals->all_dead = true;
	players_globals->any_dead = false;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum const *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			players_globals->all_dead = false;
		}
		else if (TEST_FLAG(player->flags, _player_initial_spawn_bit))
		{
			players_globals->all_dead = false;
		}
		else
		{
			players_globals->any_dead = true;
		}
	}
}

void players_validate_configuration(void)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		long player_index = player_iterator.get_index();
		player_datum const *player = player_iterator.get_datum();
		s_player_configuration configuration = player->desired_configuration;

		player_set_configuration(player_index, &configuration);
	}
}

void players_build_persistent_player_options(game_options *options)
{
	c_data_iterator<player_datum> iterator;
	long player_count;

	match_assert(THIS_FILE, 6259, options);

	options->machines.machine_valid_mask = players_globals->machine_valid_mask;
	csmemcpy(options->machines.machine_identifiers, players_globals->machine_identifiers, sizeof(options->machines.machine_identifiers));
	options->machines.local_machine_exists = players_globals->local_machine_exists;
	options->machines.local_machine_identifier = players_globals->local_machine_identifier;
	player_count = 0;
	csmemset(options->players, 0, sizeof(options->players));

	iterator.begin(player_data);
	while (iterator.next())
	{
		if (player_count < NUMBEROF(options->players))
		{
			player_datum const *player = iterator.get_datum();
			game_player_options *player_options = &options->players[player_count++];

			player_options->valid = true;
			player_options->player_left_game = TEST_BIT(player->flags, _player_left_game_bit);
			player_options->player_identifier = player->player_identifier;
			player_options->machine_identifier = player->machine_identifier;
			player_options->user_index = player->machine_user_index;
			player_options->controller_index = player->machine_controller_index;
			player_options->configuration = player->configuration;
		}
		else
		{
			break;
		}
	}
}

void players_store_persistent_campaign_data_on_game_won(game_options *options)
{
	c_data_iterator<player_datum> player_iterator;
	bool is_dervish = false;

	match_assert(THIS_FILE, 6361, game_is_campaign());

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		csmemcpy(
			options->players[player_index].campaign_players,
			game_options_get()->players[player_index].campaign_players,
			sizeof(options->players[player_index].campaign_players));
	}

	if (global_scenario_get()->players.count > 0)
	{
		scenario_player const *starting_location = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6375, global_scenario_get())->players, 0, scenario_player);

		if (starting_location->campaign_player_type == _player_character_type_dervish)
		{
			is_dervish = true;
		}
	}

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		s_persistent_campaign_player *campaign_player = NULL;

		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (0 == csmemcmp(&player_iterator.get_datum()->player_identifier, &options->players[player_index].player_identifier, sizeof(s_player_identifier)))
			{
				campaign_player = &options->players[player_index].campaign_players[is_dervish ? 1 : 0];
			}
		}

		if (campaign_player != NULL)
		{
			long unit_index = player_iterator.get_datum()->unit_index;

			if (unit_index != NONE && campaign_player != NULL)
			{
				unit_datum const *unit = unit_get(unit_index);
				long primary_weapon_index = NONE;
				long secondary_weapon_index = NONE;
				long backpack_weapon_index = NONE;

				if (unit->unit.parent_seat_index != NONE)
				{
					for (long loop_index = 0; loop_index < 2; loop_index++)
					{
						long current_time = game_time_get();
						long newest_weapon_time = LONG_MAX;
						long newest_weapon_index = NONE;
						long inventory_index;

						for (inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
						{
							long time_since_last_use = current_time - unit->unit.weapon_last_used_at_game_time[inventory_index];

							if (unit->unit.weapon_object_indices[inventory_index] != NONE
								&& (loop_index == 0 || unit->unit.weapon_object_indices[inventory_index] != primary_weapon_index)
								&& time_since_last_use < newest_weapon_time)
							{
								newest_weapon_time = time_since_last_use;
								newest_weapon_index = unit->unit.weapon_object_indices[inventory_index];
							}
						}

						if (loop_index == 0)
						{
							primary_weapon_index = newest_weapon_index;
						}
						else
						{
							backpack_weapon_index = newest_weapon_index;
						}
					}
				}
				else
				{
					primary_weapon_index = unit_get_current_primary_weapon(unit_index);
					secondary_weapon_index = unit_get_current_secondary_weapon(unit_index);
					backpack_weapon_index = unit_get_current_backpack_weapon(unit_index);
				}

				if (primary_weapon_index != NONE)
				{
					players_store_persistent_weapon(primary_weapon_index, &campaign_player->primary_weapon);
				}
				else
				{
					campaign_player->primary_weapon.damage_reporting_type = _damage_reporting_type_unknown;
				}

				if (secondary_weapon_index != NONE)
				{
					players_store_persistent_weapon(secondary_weapon_index, &campaign_player->secondary_weapon);
				}
				else
				{
					campaign_player->secondary_weapon.damage_reporting_type = _damage_reporting_type_unknown;
				}

				if (backpack_weapon_index != NONE)
				{
					players_store_persistent_weapon(backpack_weapon_index, &campaign_player->backpack_weapon);
				}
				else
				{
					campaign_player->backpack_weapon.damage_reporting_type = _damage_reporting_type_unknown;
				}

				for (long grenade_type = 0; grenade_type < k_unit_grenade_types_count; grenade_type++)
				{
					campaign_player->grenade_counts[grenade_type] = unit->unit.grenade_counts[grenade_type];
				}

				campaign_player->valid = true;
			}
			else
			{
				csmemset(campaign_player, 0, sizeof(*campaign_player));
			}
		}
	}
}

static void players_store_persistent_weapon(long weapon_index, s_persistent_campaign_weapon *campaign_weapon)
{
	weapon_datum const *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_def = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 6310, weapon_def);
	long damage_reporting_type = _damage_reporting_type_unknown;

	if (weapon_def->weapon.barrels.count > 0)
	{
		weapon_barrel_definition const *barrel_def = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6319, weapon_def)->weapon.barrels, 0, weapon_barrel_definition);

		if (barrel_def->projectile.index != NONE)
		{
			projectile_definition const *projectile_def = projectile_definition_get(barrel_def->projectile.index);

			damage_reporting_type = projectile_def->projectile.damage_reporting_type;
		}
		else if (barrel_def->damage_effect.index != NONE)
		{
			damage_reporting_type = barrel_def->damage_effect_reporting_type;
		}
	}

	if (damage_reporting_type == _damage_reporting_type_unknown)
	{
		damage_reporting_type = weapon_def->weapon.melee_damage_reporting_type;
	}

	campaign_weapon->damage_reporting_type = (short)damage_reporting_type;
	campaign_weapon->battery = (short)real_to_long_round((1.0f - weapon->weapon.age) * 100.0f);

	if (weapon_def->weapon.magazines.count > 0)
	{
		weapon_magazine const *magazine = &weapon->weapon.magazines[0];

		campaign_weapon->rounds_inventory = magazine->rounds_inventory;
		campaign_weapon->rounds_loaded = magazine->rounds_loaded;
	}
}

s_persistent_campaign_player const *players_get_persistent_campaign_player_from_player_index(long player_index)
{
	player_datum const *player = player_get(player_index);
	s_persistent_campaign_player const *result = NULL;
	bool is_dervish = false;

	match_assert(THIS_FILE, 6506, game_is_campaign());

	if (global_scenario_get()->players.count > 0)
	{
		scenario_player const *starting_location = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6510, global_scenario_get())->players, 0, scenario_player);

		if (starting_location->campaign_player_type == _player_character_type_dervish)
		{
			is_dervish = true;
		}
	}

	long index = 0;

	for (index = 0; index < k_maximum_players; index++)
	{
		game_player_options const *player_options = &game_options_get()->players[index];

		if (0 == csmemcmp(&player_options->player_identifier, &player->player_identifier, sizeof(player->player_identifier)))
		{
			result = &player_options->campaign_players[is_dervish ? 1 : 0];
			break;
		}
	}

	return result;
}

bool players_arm_unit_from_persistent_campaign_data(s_persistent_campaign_player const *campaign_player, long unit_index)
{
	bool success = false;

	if (campaign_player->valid)
	{
		unit_datum *unit = unit_get(unit_index);

		unit_delete_all_weapons(unit_index);

		bool invalid_weapon_found = false;
		long primary_weapon_index = players_build_weapon_from_persistent_campaign_data(&campaign_player->primary_weapon, unit_index, &invalid_weapon_found);
		long secondary_weapon_index = players_build_weapon_from_persistent_campaign_data(&campaign_player->secondary_weapon, unit_index, &invalid_weapon_found);
		long backpack_weapon_index = players_build_weapon_from_persistent_campaign_data(&campaign_player->backpack_weapon, unit_index, &invalid_weapon_found);

		success = !invalid_weapon_found;

		for (long grenade_type = 0; grenade_type < k_unit_grenade_types_count; grenade_type++)
		{
			unit->unit.grenade_counts[grenade_type] = 0;
			unit->unit.grenade_counts[grenade_type] = campaign_player->grenade_counts[grenade_type];
		}

		if (primary_weapon_index != NONE)
		{
			if (unit_add_weapon_to_inventory(unit_index, primary_weapon_index, _unit_add_weapon_silently))
			{
			}
			else
			{
				object_delete(primary_weapon_index);
				primary_weapon_index = NONE;
				success = false;
			}
		}

		if (backpack_weapon_index != NONE)
		{
			if (unit_add_weapon_to_inventory(unit_index, backpack_weapon_index, _unit_add_weapon_silently))
			{
			}
			else
			{
				object_delete(backpack_weapon_index);
				backpack_weapon_index = NONE;
				success = false;
			}
		}

		if (secondary_weapon_index != NONE)
		{
			if (unit_add_weapon_to_inventory(unit_index, secondary_weapon_index, _unit_add_weapon_as_secondary_weapon_silently))
			{
			}
			else
			{
				object_delete(secondary_weapon_index);
				secondary_weapon_index = NONE;
				success = false;
			}
		}
	}

	return success;
}

static long players_build_weapon_from_persistent_campaign_data(s_persistent_campaign_weapon const *campaign_weapon, long unit_index, bool *invalid_weapon_found)
{
	long definition_index = NONE;
	long weapon_index = NONE;

	if (campaign_weapon->damage_reporting_type != _damage_reporting_type_unknown)
	{
		tag_iterator iterator;

		tag_iterator_new(&iterator, WEAPON_DEFINITION_TAG);

		long this_definition_index = tag_iterator_next(&iterator);
		while (this_definition_index != NONE)
		{
			weapon_definition *weapon_def = weapon_definition_get(this_definition_index);

			if (weapon_def->weapon.barrels.count > 0)
			{
				weapon_barrel_definition const *barrel_def = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6556, weapon_def)->weapon.barrels, 0, weapon_barrel_definition);

				if (barrel_def->projectile.index != NONE)
				{
					projectile_definition const *projectile_def = projectile_definition_get(barrel_def->projectile.index);

					if (campaign_weapon->damage_reporting_type == projectile_def->projectile.damage_reporting_type)
					{
						definition_index = this_definition_index;
						break;
					}
				}
				else if (barrel_def->damage_effect.index != NONE)
				{
					if (campaign_weapon->damage_reporting_type == barrel_def->damage_effect_reporting_type)
					{
						definition_index = this_definition_index;
						break;
					}
				}
			}

			if (campaign_weapon->damage_reporting_type == weapon_def->weapon.melee_damage_reporting_type)
			{
				definition_index = this_definition_index;
				break;
			}

			this_definition_index = tag_iterator_next(&iterator);
		}
	}

	if (definition_index != NONE)
	{
		object_placement_data placement_data;

		object_placement_data_new(&placement_data, definition_index, unit_index, NULL);
		weapon_index = object_new(&placement_data);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			weapon_definition const *weapon_definition = weapon_definition_get(weapon->definition_index);

			if (weapon_definition->weapon.magazines.count > 0)
			{
				weapon_magazine *magazine = &weapon->weapon.magazines[0];

				magazine->rounds_loaded = campaign_weapon->rounds_loaded;
				magazine->rounds_inventory = campaign_weapon->rounds_inventory;
			}

			weapon->weapon.age = 1.0f - campaign_weapon->battery / 100.0f;
		}
		else
		{
			*invalid_weapon_found = true;
		}
	}
	else if (campaign_weapon->damage_reporting_type != _damage_reporting_type_unknown)
	{
		*invalid_weapon_found = true;
	}

	return weapon_index;
}

void players_handle_deleted_object(long object_index)
{
	object_datum const *object = object_get(object_index);

	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();

			if (player->unit_index == object_index)
			{
				player_died(player_iterator.get_index());
			}

			if (player->aim_assist_object_index == object_index)
			{
				player->aim_assist_object_index = NONE;
			}

			if (player->dead_unit_index == object_index)
			{
				player->dead_unit_index = NONE;
			}
		}
	}

	player_control_handle_deleted_object(object_index);
}

void players_debug_render(void)
{
	/* nothing is left of what this did */
	if (debug_render_players)
	{
	}

	if (debug_render_players)
	{
		rectangle2d bounds = render.camera.window_bounds;
		char textstring[2048];
		c_data_iterator<player_datum> player_iterator;

		bounds.x0 += 320;
		csnzprintf(textstring, sizeof(textstring), "a.p.i:team index:name:status|n");

		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			char name[80];
			char const *status = "playing";
			player_datum const *player = player_iterator.get_datum();

			if (TEST_FLAG(player->flags, _player_left_game_bit))
			{
				status = "quit";
			}
			else if (!TEST_FLAG(player->flags, _player_active_in_game_bit))
			{
				status = "connecting";
			}
			else if (player->configuration.is_griefer != 0)
			{
				status = "GRIEFER!";
			}

			wchar_string_to_ascii_string(player->configuration.name, name, NUMBEROF(name));
			csnzappendf(textstring, sizeof(textstring), "%d:%d:%s:%s|n", DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index()), player->configuration.team_index, name, status);
		}

		draw_string_set_font(_terminal_font);
		draw_string_set_format(_text_style_plain, _text_justification_left, 0);
		draw_string_set_color(global_real_argb_white);
		draw_string_set_shadow_color(global_real_argb_black);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, textstring);
	}
}

void test_player_teleport(long user_index, long source_user_index)
{
	long unit_index = player_get_unit_index_from_user_index(user_index);
	long source_unit_index = player_get_unit_index_from_user_index(source_user_index);

	if (unit_index != NONE && source_unit_index != NONE)
	{
		player_teleport_internal(player_index_from_unit_index(unit_index), source_unit_index, &unit_get(source_unit_index)->object.bounding_sphere_center, false);
	}
}

#ifdef DEBUG
bool player_spawn_in_editor(long player_index)
{
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 6838, game_in_editor());

	player_set_configuration(player_index, &player->desired_configuration);
	players_update_activation();

	return player_spawn(player_index);
}
#endif

static void player_leave_game_internal(long player_index)
{
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 6856, !TEST_BIT(player->flags, _player_left_game_bit));

	if (player->unit_index != NONE)
	{
		unit_kill_no_statistics(player->unit_index);
	}

	if (game_is_predicted())
	{
		c_object_iterator<unit_datum> iterator;

		iterator.begin(_object_mask_unit, 0);
		while (iterator.next())
		{
			unit_datum *unit = iterator.get_datum();

			if (unit->unit.predicted_player_index == player_index)
			{
				unit->unit.predicted_player_index = NONE;
			}
		}
	}

	player_set_unit_index(player_index, NONE);
	player->dead_unit_index = NONE;

#ifdef DEBUG
	{
		c_object_iterator<unit_datum> iterator;

		iterator.begin(_object_mask_unit, 0);
		while (iterator.next())
		{
			unit_datum const *unit = iterator.get_datum();

			match_assert(THIS_FILE, 6897, unit->unit.player_index!=player_index);
			match_assert(THIS_FILE, 6898, unit->unit.predicted_player_index!=player_index);
		}
	}
#endif

#ifndef TAG_BUILD
	simulation_player_left_game(player_index);
#endif

	player->machine_index = NONE;
	csmemset(&player->machine_identifier, 0, sizeof(player->machine_identifier));
	player->machine_user_index = NONE;
	player->machine_controller_index = k_no_controller;

	player_set_user(player_index, NONE);
	player_set_controller(player_index, k_no_controller);

	SET_FLAG(player->flags, _player_left_game_bit, true);
	player->left_game_time = game_time_get();
	SET_FLAG(player->flags, _player_active_in_game_bit, false);

	match_assert(THIS_FILE, 6926, players_globals->players_in_game_count>0);
	players_globals->players_in_game_count--;

	game_engine_player_left(player_index);
}

#ifdef DEBUG
static void players_verify(void)
{
	if (game_in_progress())
	{
		match_assert(THIS_FILE, 6942, VALID_BITS(players_globals->machine_valid_mask, k_maximum_machines));

		if (players_globals->players_in_game_count > 0)
		{
			match_assert(THIS_FILE, 6945, players_globals->machine_valid_mask!=0);
		}

		for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
		{
			if (TEST_BIT(players_globals->machine_valid_mask, machine_index))
			{
				for (long other_machine_index = 0; other_machine_index < k_maximum_machines; other_machine_index++)
				{
					if (other_machine_index != machine_index && TEST_BIT(players_globals->machine_valid_mask, other_machine_index))
					{
						match_assert(THIS_FILE, 6963, memcmp(&players_globals->machine_identifiers[machine_index], &players_globals->machine_identifiers[other_machine_index], sizeof(struct s_machine_identifier))!=0);
					}
				}
			}
		}

		if (players_globals->local_machine_exists)
		{
			if (players_globals->local_machine_index != NONE)
			{
				match_assert(THIS_FILE, 6975, players_globals->local_machine_index>=0 && players_globals->local_machine_index<k_maximum_machines);
				match_assert(THIS_FILE, 6976, TEST_BIT(players_globals->machine_valid_mask, players_globals->local_machine_index));
				match_assert(THIS_FILE, 6977, memcmp(&players_globals->machine_identifiers[players_globals->local_machine_index], &players_globals->local_machine_identifier, sizeof(s_machine_identifier))==0);
			}
		}
		else
		{
			match_assert(THIS_FILE, 6982, players_globals->local_machine_index==NONE);
			match_assert(THIS_FILE, 6983, memcmp(&players_globals->local_machine_identifier, g_zero_buffer, sizeof(players_globals->local_machine_identifier))==0);
		}

		{
			unsigned long machine_user_mask[k_maximum_machines];
			unsigned long machine_controller_mask[k_maximum_machines];
			c_data_iterator<player_datum> player_iterator;

			csmemset(machine_user_mask, 0, sizeof(machine_user_mask));
			csmemset(machine_controller_mask, 0, sizeof(machine_controller_mask));

			player_iterator.begin(player_data);
			while (player_iterator.next())
			{
				player_datum *player = player_iterator.get_datum();

				if (TEST_BIT(player->flags, _player_left_game_bit))
				{
					match_assert(THIS_FILE, 7002, player->machine_index==NONE);
					match_assert(THIS_FILE, 7003, memcmp(&player->machine_identifier, g_zero_buffer, sizeof(player->machine_identifier))==0);
					match_assert(THIS_FILE, 7004, player->machine_user_index==NONE);
					match_assert(THIS_FILE, 7005, player->machine_controller_index==k_no_controller);
				}
				else
				{
					match_assert(THIS_FILE, 7010, player->machine_index>=0 && player->machine_index<k_maximum_machines);
					match_assert(THIS_FILE, 7011, TEST_BIT(players_globals->machine_valid_mask, player->machine_index));
					match_assert(THIS_FILE, 7012, memcmp(&player->machine_identifier, &players_globals->machine_identifiers[player->machine_index], sizeof(player->machine_identifier))==0);

					match_assert(THIS_FILE, 7015, player->machine_user_index>=0 && player->machine_user_index<k_number_of_users);
					match_assert(THIS_FILE, 7016, !TEST_BIT(machine_user_mask[player->machine_index], player->machine_user_index));
					SET_BIT(machine_user_mask[player->machine_index], player->machine_user_index, true);

					match_assert(THIS_FILE, 7019, player->machine_controller_index>=0 && player->machine_controller_index<k_number_of_controllers);
					match_assert(THIS_FILE, 7020, !TEST_BIT(machine_controller_mask[player->machine_index], player->machine_controller_index));
					SET_BIT(machine_controller_mask[player->machine_index], player->machine_controller_index, true);

					if (player->user_index != NONE)
					{
						match_assert(THIS_FILE, 7026, player->user_index>=0 && player->user_index<k_number_of_users);
						match_assert(THIS_FILE, 7027, players_globals->player_user_mapping[player->user_index]==player_iterator.get_index());

						match_assert(THIS_FILE, 7029, player->controller_index>=0 && player->controller_index<k_number_of_controllers);
						match_assert(THIS_FILE, 7030, players_globals->player_controller_mapping[player->controller_index]==player_iterator.get_index());

						match_assert(THIS_FILE, 7032, player->user_index==player->machine_user_index);
						match_assert(THIS_FILE, 7033, player->controller_index==player->machine_controller_index);

						match_assert(THIS_FILE, 7035, players_globals->local_machine_exists);
						match_assert(THIS_FILE, 7036, player->machine_index==players_globals->local_machine_index);
						match_assert(THIS_FILE, 7037, memcmp(&player->machine_identifier, &players_globals->local_machine_identifier, sizeof(player->machine_identifier))==0);
					}
					else
					{
						match_assert(THIS_FILE, 7041, player->controller_index==k_no_controller);
						match_assert(THIS_FILE, 7042, player->machine_index!=players_globals->local_machine_index);
					}
				}

				{
					c_data_iterator<player_datum> other_player_iterator;

					other_player_iterator.begin(player_data);
					while (other_player_iterator.next())
					{
						player_datum *other_player = other_player_iterator.get_datum();

						if (other_player_iterator.get_index() != player_iterator.get_index())
						{
							match_assert(THIS_FILE, 7057, memcmp(&player->player_identifier, &other_player->player_identifier, sizeof(player->player_identifier))!=0);
						}
					}
				}
			}
		}

		{
			long user_count = 0;

			for (long user_index = 0; user_index < k_number_of_users; user_index++)
			{
				if (players_globals->player_user_mapping[user_index] != NONE)
				{
					player_datum *player = player_get(players_globals->player_user_mapping[user_index]);

					match_assert(THIS_FILE, 7075, !TEST_BIT(player->flags, _player_left_game_bit));

					match_assert(THIS_FILE, 7077, player->user_index==user_index);
					match_assert(THIS_FILE, 7078, player->controller_index>=0 && player->controller_index<k_number_of_controllers);

					match_assert(THIS_FILE, 7080, players_globals->local_machine_index!=NONE);
					match_assert(THIS_FILE, 7081, player->machine_index==players_globals->local_machine_index);
					match_assert(THIS_FILE, 7082, player->machine_user_index==player->user_index);
					match_assert(THIS_FILE, 7083, player->machine_controller_index==player->controller_index);

					user_count++;
				}
			}
			match_assert(THIS_FILE, 7088, players_globals->player_user_count==user_count);
		}

		{
			long controller_count = 0;

			for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
			{
				if (players_globals->player_controller_mapping[controller_index] != NONE)
				{
					player_datum *player = player_get(players_globals->player_controller_mapping[controller_index]);

					match_assert(THIS_FILE, 7102, !TEST_BIT(player->flags, _player_left_game_bit));

					match_assert(THIS_FILE, 7104, player->controller_index==controller_index);
					match_assert(THIS_FILE, 7105, player->user_index>=0 && player->user_index<k_number_of_users);

					match_assert(THIS_FILE, 7107, players_globals->local_machine_index!=NONE);
					match_assert(THIS_FILE, 7108, player->machine_index==players_globals->local_machine_index);
					match_assert(THIS_FILE, 7109, player->machine_user_index==player->user_index);
					match_assert(THIS_FILE, 7110, player->machine_controller_index==player->controller_index);

					controller_count++;
				}
			}
			match_assert(THIS_FILE, 7115, players_globals->player_controller_count==controller_count);
		}
	}
}
#endif

static void players_remap_local_machine(s_machine_identifier const *local_machine_identifier, game_player_options const *local_players)
{
	long player_to_local_player_table[k_maximum_players];
	long player_to_user_table[k_maximum_players];
	e_controller_index player_to_controller_table[k_maximum_players];

	match_assert(THIS_FILE, 7134, local_machine_identifier);
	match_assert(THIS_FILE, 7135, local_players);

	players_verify();

	{
		unsigned long local_player_used_mask = 0;
		unsigned long local_user_mask = 0;
		unsigned long local_controller_mask = 0;

		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			player_to_local_player_table[player_index] = NONE;
			player_to_user_table[player_index] = NONE;
			player_to_controller_table[player_index] = k_no_controller;
		}

		/* Give the players in the game to the local players, those that fit best first. */
		for (long pass_index = 0; pass_index < k_number_of_remap_passes; pass_index++)
		{
			c_data_iterator<player_datum> player_iterator;

			player_iterator.begin(player_data);
			while (player_iterator.next())
			{
				long player_absolute_index = player_iterator.get_absolute_index();
				player_datum *player = player_iterator.get_datum();

				match_assert(THIS_FILE, 7176, player_absolute_index>=0 && player_absolute_index<k_maximum_players);

				if (player_to_local_player_table[player_absolute_index] == NONE)
				{
					for (long local_player_index = 0; local_player_index < k_maximum_players; local_player_index++)
					{
						game_player_options const *local_player = &local_players[local_player_index];

						if (local_player->valid && !TEST_BIT(local_player_used_mask, local_player_index))
						{
							bool match = false;

							match_assert(THIS_FILE, 7192, local_player->user_index>=0 && local_player->user_index<k_number_of_users);
							match_assert(THIS_FILE, 7193, local_player->controller_index>=0 && local_player->controller_index<k_number_of_controllers);

							switch (pass_index)
							{
							case _remap_pass_match_identifier:
								match = player->user_index != NONE && memcmp(&local_player->player_identifier, &player->player_identifier, sizeof(player->player_identifier)) == 0;
								break;
							case _remap_pass_match_controller:
								match = player->user_index != NONE && local_player->controller_index == player->controller_index;
								break;
							case _remap_pass_match_local:
								match = player->user_index != NONE;
								break;
							default:
								match = true;
								break;
							}

							if (match)
							{
								player_to_local_player_table[player_absolute_index] = local_player_index;
								player_to_user_table[player_absolute_index] = local_player->user_index;
								player_to_controller_table[player_absolute_index] = local_player->controller_index;

								match_assert(THIS_FILE, 7222, !TEST_BIT(local_player_used_mask, local_player_index));
								match_assert(THIS_FILE, 7223, !TEST_BIT(local_user_mask, local_player->user_index));
								match_assert(THIS_FILE, 7224, !TEST_BIT(local_controller_mask, local_player->controller_index));

								SET_BIT(local_player_used_mask, local_player_index, true);
								SET_BIT(local_user_mask, local_player->user_index, true);
								SET_BIT(local_controller_mask, local_player->controller_index, true);

								break;
							}
						}
					}
				}
			}
		}

		/* The players that were local and are left over get the users and controllers that nobody uses. */
		{
			c_data_iterator<player_datum> player_iterator;

			player_iterator.begin(player_data);
			while (player_iterator.next())
			{
				long player_absolute_index = player_iterator.get_absolute_index();
				player_datum *player = player_iterator.get_datum();

				match_assert(THIS_FILE, 7248, player_absolute_index>=0 && player_absolute_index<k_maximum_players);

				if (player_to_local_player_table[player_absolute_index] == NONE && player->user_index != NONE)
				{
					e_controller_index controller_index = k_no_controller;
					long user_index = NONE;
					long pass_index;

					/* its own controller, then any that is connected, then any */
					for (pass_index = 0; pass_index < k_number_of_remap_controller_passes && controller_index == k_no_controller; pass_index++)
					{
						for (e_controller_index test_controller_index = first_controller(); test_controller_index != k_no_controller; test_controller_index = next_controller(test_controller_index))
						{
							if (!TEST_BIT(local_controller_mask, test_controller_index) &&
								(pass_index > 0 || test_controller_index == player->controller_index) &&
								(pass_index > 1 || input_has_gamepad((short)test_controller_index)))
							{
								controller_index = test_controller_index;
								break;
							}
						}
					}
					match_assert(THIS_FILE, 7282, controller_index!=k_no_controller);

					/* its own user, then any */
					for (pass_index = 0; pass_index < k_number_of_remap_user_passes && user_index == NONE; pass_index++)
					{
						for (long test_user_index = 0; test_user_index < k_number_of_users; test_user_index++)
						{
							if (!TEST_BIT(local_user_mask, test_user_index) &&
								(pass_index > 0 || test_user_index == player->user_index))
							{
								user_index = test_user_index;
								break;
							}
						}
					}
					match_assert(THIS_FILE, 7304, user_index!=NONE);

					player_to_user_table[player_absolute_index] = user_index;
					player_to_controller_table[player_absolute_index] = controller_index;

					match_assert(THIS_FILE, 7309, !TEST_BIT(local_user_mask, user_index));
					match_assert(THIS_FILE, 7310, !TEST_BIT(local_controller_mask, controller_index));

					SET_BIT(local_user_mask, user_index, true);
					SET_BIT(local_controller_mask, controller_index, true);
				}
			}
		}
	}

	if (players_globals->local_machine_index != NONE)
	{
		match_assert(THIS_FILE, 7321, players_globals->local_machine_exists);
		match_assert(THIS_FILE, 7322, players_globals->local_machine_index>=0 && players_globals->local_machine_index<k_maximum_machines);
		match_assert(THIS_FILE, 7323, TEST_BIT(players_globals->machine_valid_mask, players_globals->local_machine_index));
		match_assert(THIS_FILE, 7324, memcmp(&players_globals->machine_identifiers[players_globals->local_machine_index], &players_globals->local_machine_identifier, sizeof(players_globals->local_machine_identifier))==0);

		{
			c_data_iterator<player_datum> player_iterator;

			player_iterator.begin(player_data);
			while (player_iterator.next())
			{
				player_datum *player = player_iterator.get_datum();

				if (player->user_index != NONE)
				{
					match_assert(THIS_FILE, 7337, player->machine_index==players_globals->local_machine_index);
					match_assert(THIS_FILE, 7338, memcmp(&player->machine_identifier, &players_globals->local_machine_identifier, sizeof(player->machine_identifier))==0);

					player->machine_identifier = *local_machine_identifier;
				}
			}
		}

		players_globals->local_machine_identifier = *local_machine_identifier;
		players_globals->machine_identifiers[players_globals->local_machine_index] = *local_machine_identifier;
	}
	else
	{
		players_globals->local_machine_exists = true;
		players_globals->local_machine_identifier = *local_machine_identifier;
		players_globals->local_machine_index = 0;

		SET_BIT(players_globals->machine_valid_mask, 0, true);
		players_globals->machine_identifiers[0] = *local_machine_identifier;
	}

	/* Take the users and controllers away from all players that get others. */
	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			long player_index = player_iterator.get_index();
			long player_absolute_index = player_iterator.get_absolute_index();
			player_datum *player = player_iterator.get_datum();

			match_assert(THIS_FILE, 7370, player_absolute_index>=0 && player_absolute_index<k_maximum_players);

			if (player->user_index != NONE)
			{
				match_assert(THIS_FILE, 7374, player_to_user_table[player_absolute_index]>=0 && player_to_user_table[player_absolute_index]<k_number_of_users);
				match_assert(THIS_FILE, 7375, player_to_controller_table[player_absolute_index]>=0 && player_to_controller_table[player_absolute_index]<k_number_of_controllers);

				if (player->user_index == player_to_user_table[player_absolute_index] &&
					player->controller_index == player_to_controller_table[player_absolute_index])
				{
					/* This player keeps what it has. */
				}
				else
				{
					player_set_user(player_index, NONE);
					player_set_controller(player_index, k_no_controller);
					player->machine_user_index = NONE;
					player->machine_controller_index = k_no_controller;
				}
			}
		}
	}

	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			long player_index = player_iterator.get_index();
			long player_absolute_index = player_iterator.get_absolute_index();
			player_datum *player = player_iterator.get_datum();

			match_assert(THIS_FILE, 7407, player_absolute_index>=0 && player_absolute_index<k_maximum_players);

			if (player_to_user_table[player_absolute_index] != NONE)
			{
				match_assert(THIS_FILE, 7410, player_to_user_table[player_absolute_index]>=0 && player_to_user_table[player_absolute_index]<k_number_of_users);
				match_assert(THIS_FILE, 7411, player_to_controller_table[player_absolute_index]>=0 && player_to_controller_table[player_absolute_index]<k_number_of_controllers);

				player->machine_identifier = *local_machine_identifier;
				player->machine_index = (short)players_globals->local_machine_index;

				if (player->user_index != NONE)
				{
					match_assert(THIS_FILE, 7420, player->user_index==player_to_user_table[player_absolute_index]);
					match_assert(THIS_FILE, 7421, player->user_index==player->machine_user_index);
					match_assert(THIS_FILE, 7422, player->controller_index==player_to_controller_table[player_absolute_index]);
					match_assert(THIS_FILE, 7423, player->controller_index==player->machine_controller_index);
				}
				else
				{
					match_assert(THIS_FILE, 7428, player->machine_user_index==NONE);
					match_assert(THIS_FILE, 7429, player->machine_controller_index==k_no_controller);
					match_assert(THIS_FILE, 7430, player->user_index==NONE);
					match_assert(THIS_FILE, 7431, player->controller_index==k_no_controller);

					player->machine_user_index = (short)player_to_user_table[player_absolute_index];
					player->machine_controller_index = player_to_controller_table[player_absolute_index];
					player_set_user(player_index, player->machine_user_index);
					player_set_controller(player_index, player->machine_controller_index);
				}

				user_interface_controller_set_user_index(player->controller_index, player->user_index);
			}
		}
	}

	players_verify();
}

void player_appearance_initialize(s_player_appearance *player_appearance)
{
	csmemset(player_appearance, 0, sizeof(*player_appearance));
}

bool player_appearance_valid(s_player_appearance const *player_appearance)
{
	bool valid = true;

	for (long change_color_index = 0; change_color_index < k_object_change_color_count; change_color_index++)
	{
		valid = valid && player_appearance->change_color_index[change_color_index].in_range();
	}
	valid = valid && player_appearance->player_character_type.in_range();
	valid = valid && player_appearance->emblem_info.foreground_emblem_index >= 0 && player_appearance->emblem_info.foreground_emblem_index < k_number_of_foreground_emblems;
	valid = valid && player_appearance->emblem_info.background_emblem_index >= 0 && player_appearance->emblem_info.background_emblem_index < k_number_of_background_emblems;
	valid = valid && player_appearance->emblem_info.flags.valid();

	return valid;
}

char const *player_identifier_get_string(s_player_identifier const *player_id)
{
	static char player_id_string[3 * sizeof(s_player_identifier) + 1];

	for (long byte_index = 0; byte_index < NUMBEROF(player_id->identifier); byte_index++)
	{
		_snprintf_s(&player_id_string[3 * byte_index], sizeof(player_id_string) - 3 * byte_index, _TRUNCATE, "%02x%c", player_id->identifier[byte_index], byte_index == NUMBEROF(player_id->identifier) - 1 ? '\0' : ':');
	}

	return player_id_string;
}

bool player_identifier_is_guest(s_player_identifier const *player_id)
{
	return false;
}

#ifdef _XBOX
void player_identifier_build_fake(s_player_identifier *player_id, long fake_index)
{
	online_xuid_build_fake((s_xuid *)player_id, fake_index);
}

bool player_identifier_is_fake(s_player_identifier const *player_id)
{
	return online_xuid_is_fake((s_xuid const *)player_id);
}
#endif

char const *clan_identifier_get_string(s_clan_identifier const *clan_id)
{
	static char clan_id_string[3 * sizeof(s_clan_identifier) + 1];

	if (clan_identifier_is_valid(clan_id))
	{
		for (long byte_index = 0; byte_index < NUMBEROF(clan_id->identifier); byte_index++)
		{
			_snprintf_s(&clan_id_string[3 * byte_index], sizeof(clan_id_string) - 3 * byte_index, _TRUNCATE, "%02x%c", clan_id->identifier[byte_index], byte_index == NUMBEROF(clan_id->identifier) - 1 ? '\0' : ':');
		}
	}
	else
	{
		_snprintf_s(clan_id_string, sizeof(clan_id_string), _TRUNCATE, "<clan invalid>");
	}

	return clan_id_string;
}

void clan_identifier_invalidate(s_clan_identifier *clan_id)
{
	csmemset(clan_id, 0, sizeof(*clan_id));
}

bool clan_identifier_is_valid(s_clan_identifier const *clan_id)
{
	return memcmp(clan_id, g_zero_buffer, sizeof(*clan_id)) != 0;
}

void player_configuration_initialize(s_player_configuration *plyr_data)
{
	match_assert(THIS_FILE, 7546, plyr_data);

	csmemset(plyr_data, 0, sizeof(*plyr_data));
	player_appearance_initialize(&plyr_data->appearance);
	clan_identifier_invalidate(&plyr_data->clan);
	plyr_data->team_index = 0;
	plyr_data->displayed_skill = NONE;
	plyr_data->overall_skill = NONE;
#ifndef TAG_BUILD
	plyr_data->handicap_level = 0;
#endif
}

void player_information_initialize(s_player_information *plyr_data)
{
	match_assert(THIS_FILE, 7561, plyr_data);

	csmemset(&plyr_data->identifier, 0, sizeof(plyr_data->identifier));
	player_configuration_initialize(&plyr_data->configuration);
}

void player_set_unlicensed(long user_index)
{
	match_assert(THIS_FILE, 7575, user_index >= 0 && user_index < k_number_of_users);

	long player_index = player_index_from_user_index(user_index);

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player)
		{
			SET_BIT(player->flags, _player_unlicensed_bit, true);
		}
	}
}

/* The campaign's characters have their own versions in multiplayer. */
static e_player_character_type player_remap_character_type(e_player_character_type character_type)
{
	if (game_is_multiplayer())
	{
		if (character_type == _player_character_type_masterchief)
		{
			character_type = _player_character_type_spartan;
		}
		if (character_type == _player_character_type_dervish)
		{
			character_type = _player_character_type_elite;
		}
	}

	return character_type;
}

/* the name is a guess of 22 */
bool player_data_is_valid(void)
{
	return player_data && player_data->valid;
}
