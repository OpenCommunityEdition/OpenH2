/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "ai/ai_mission_dialogue.h"
#endif
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "data_mining/data_mining.h"
#include "devices/devices.h"
#include "effects/contrails.h"
#include "effects/decals.h"
#include "effects/effects.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_ctf.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_juggernaut.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_engine_scoring.h"
#include "game/game_engine_spawning.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/player_control.h"
#include "game/players.h"
#include "hs/object_lists.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/hud.h"
#include "interface/new_hud.h"
#include "interface/new_hud_draw.h"
#include "interface/new_hud_waypoints.h"
#ifndef TAG_BUILD
#include "interface/user_interface.h"
#endif
#include "interface/user_interface_automation.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_text.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "items/projectile_definitions.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#ifndef TAG_BUILD
#include "main/level_definitions.h"
#endif
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#ifndef TAG_BUILD
#include "networking/logic/network_session_interface.h"
#endif
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#ifndef TAG_BUILD
#include "networking/online/online_strings.h"
#endif
#include "networking/online/voice_xbox.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_reporting.h"
#include "objects/lights.h"
#include "objects/object_placement.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_text.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_objects.h"
#include "saved_games/game_state.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_engine_player.h"
#include "simulation/game_interface/simulation_game_object_constants.h"
#include "simulation/simulation.h"
#include "sound/game_sound.h"
#ifndef TAG_BUILD
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_definitions.h"
#endif
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "..\\game\\game_engine.cpp"

enum e_netgame_equipment_classification
{
	_netgame_equipment_classification_weapon = 0,
	_netgame_equipment_classification_primary_light_land_vehicle,
	_netgame_equipment_classification_secondary_light_land_vehicle,
	_netgame_equipment_classification_primary_heavy_land_vehicle,
	_netgame_equipment_classification_primary_flying_vehicle,
	_netgame_equipment_classification_secondary_heavy_land_vehicle,
	_netgame_equipment_classification_primary_turret_vehicle,
	_netgame_equipment_classification_secondary_turret_vehicle,
	_netgame_equipment_classification_grenade,
	_netgame_equipment_classification_powerup,
	k_number_of_netgame_equipment_classifications
};

enum e_netgame_equipment_flags
{
	_netgame_equipment_levitate_bit = 0,
	_netgame_equipment_destroy_existing_on_new_spawn_bit
};

enum e_netgame_equipment_respawn_timer_starts
{
	_respawn_timer_starts_on_pick_up = 0,
	_respawn_timer_starts_on_body_depletion
};

enum e_score_emblem_type
{
	_score_emblem_type_alive = 0,
	_score_emblem_type_dead,
	_score_emblem_type_inactive
};

enum
{
	_game_engine_all = 12,
	_game_engine_all_non_team,
	_game_engine_all_normal
};

enum
{
	k_maximum_round_index = 31
};

/* the character of the round time in the texts, see user_interface_text.cpp */
static e_utf32 const k_round_time_left_utf_character = (e_utf32)0xe423;

/* ---------- types */

struct s_player_state_data
{
	long current_state_index;
	long current_state_timer;
	long current_state_response_index;
};

struct s_user_talker_data
{
	c_static_array<short, k_maximum_players> talking_ticks;
};

struct s_local_game_engine_globals
{
	c_static_array<byte, k_number_of_users> scoreboard_fade_ticks;
	byte round_or_game_over_timer;
	c_static_array<real, k_number_of_users> scoreboard_scroll_offsets;
	c_static_array<s_player_state_data, k_number_of_users> user_player_state_data;
	c_static_array<s_user_talker_data, k_number_of_users> user_talker_data;
};

struct s_score_data
{
#ifndef TAG_BUILD
	static long const k_title_string_size = 80;
	static long const k_name_string_size = 20;
	static long const k_header_string_size = 20;
	static long const k_score_string_size = 6;
	static long const k_netstat_string_size = 2;

	template<long k_string_length>
	struct s_block
	{
		rectangle2d bounds;
		bool centered;
		rectangle2d text_bounds;
		real_argb_color background_color;
		real_argb_color text_color;
		long player_index;
		union
		{
			wchar_t text[k_string_length];
			word emblem_type;
			word bar_count;
		};
		bool valid;
	};

	struct s_team_row
	{
		s_block<k_score_string_size> place;
		s_block<k_name_string_size> name;
		s_block<k_score_string_size> rounds;
		s_block<k_score_string_size> score;
	};

	struct s_player_row
	{
		s_block<k_score_string_size> place;
		s_block<k_score_string_size> emblem;
		s_block<k_name_string_size> name;
		s_block<k_score_string_size> rounds;
		s_block<k_score_string_size> score;
		s_block<k_netstat_string_size> netstats;
		bool local_player;
	};

#endif
	long title_separation;
	long block_separation;
	long row_height;
	long place_width;
	long emblem_width;
	long wins_width;
	long score_width;
	long netstat_width;
	long width_total;
	bool show_score;
	bool show_team_rounds;
	bool show_player_rounds;
#ifndef TAG_BUILD
	s_block<k_title_string_size> title;
	s_block<k_header_string_size> header_place;
	s_block<k_header_string_size> header_name;
	s_block<k_header_string_size> header_rounds;
	s_block<k_header_string_size> header_score;
	s_block<k_header_string_size> header_netstats;
	s_team_row team_rows[k_multiplayer_team_count];
	long team_row_count;
	s_player_row player_rows[k_maximum_players];
	long player_row_count;
#endif
};

/* ---------- prototypes */

static void game_engine_build_allowable_team_designators(void);
static bool game_engine_validate_team_designator_for_new_map(long team_designator);
void game_engine_build_teams(void);
static void game_engine_build_initial_teams(void);
void game_engine_player_connecting_to_game(long player_index, bool connecting);
static void game_engine_recompute_active_teams(void);
static void game_engine_initialize_for_new_game(void);
static void game_engine_initialize_for_new_round(void);
static void game_engine_reset_player_unit_timers_for_new_round(void);
static void game_engine_count_initial_players(void);
static void game_engine_initialize_state(void);
void game_engine_game_ending(void);
real linear_to_non_linear_alpha(real alpha);
long players_in_game(void);
bool game_engine_player_is_playing(long player_index);
bool team_has_players(long team_index);
bool game_engine_should_end_round(long *winner_index, bool *end_game_instead_of_round);
static void get_living_or_connecting_team_count(long *living_or_connecting_player_index, long *input_living_team_count, long *input_playing_team_count);
static void game_engine_build_lighting(void);
bool game_engine_are_teams_tied(void);
bool game_engine_are_players_tied(void);
void get_postgame_hilite_colors(real_argb_color *normal, real_argb_color *column_hilite, real_argb_color *winner);
static void get_selected_color(real_argb_color *selected_color);
static void game_engine_draw_name_on_player(long player_index, real alpha);
static real game_engine_get_player_name_alpha(long player_index, long other_player_index);
void game_engine_garbage_collect_for_round_switch(void);
static bool game_engine_vehicle_has_passengers(long vehicle_index);
void game_engine_update_player_always_invis(long player_index);
long game_engine_choose_winner_index(void);
void game_engine_end_game_external(void);
static void game_engine_recompute_team_score(long team_index, long player_adjustment);
static void game_engine_end_round_internal(bool suppress_round_end_message);
void game_engine_end_game(void);
static void game_engine_update_player(long player_index);
static void game_engine_update_player_no_shield(long player_index);
static void game_engine_update_test_end_round(void);
static void game_engine_update_team(long team_index);
static void game_engine_update_time(void);
static void game_engine_update_player_speeds(void);
static void game_engine_update_after_game_update_state(void);
static void game_engine_update_score_and_standing(void);
static short game_engine_get_next_shot_id(void);
static void game_engine_inherit_respawn_timer(long dead_player_index, long current_respawn_time, long minimum_respawn_time);
bool game_engine_player_is_out_to_force_even_teams(long player_index);
void game_engine_reset_player_respawn_timers(void);
void game_engine_reset_stats_for_round_switch(void);
static s_multiplayer_weapon_tracker *game_engine_multiplayer_weapon_get_internal(long weapon_index);
static void game_engine_multiplayer_weapon_drop_internal(long weapon_index, long unit_index);
#ifdef DEBUG
static void game_engine_multiplayer_weapons_verify(void);
#else
#define game_engine_multiplayer_weapons_verify() ((void)0)
#endif
void game_engine_rasterize_message(wchar_t const *message, real alpha, real_point2d const *position);
bool game_engine_scoring_allowed(void);
static long weapon_definition_index_to_list_index(long definition_index);
static long list_index_to_weapon_definition_index(long list_index);
static void game_engine_update_player_states(void);
static void game_engine_update_player_netdebug_state(void);
static long game_engine_get_player_state_index(long player_index);
static void game_engine_get_winning_status(long player_index, bool *winning, bool *tied);
static bool game_engine_player_is_nearby(real_point3d const *point, real distance);
void game_engine_set_desired_state(long state_index);
static bool game_engine_test_trait(long player_index, long trait);
long in_game_score_get_header_name_width(s_score_data *score_data);
long in_game_score_get_team_name_width(s_score_data *score_data);
long in_game_score_get_player_name_width(s_score_data *score_data);
static void game_engine_rasterize_in_game_score(long player_index, real alpha);
#ifndef TAG_BUILD
static void in_game_score_render_outline(s_score_data const *score_data, s_score_data::s_player_row const *player_row);
static void build_in_game_score_data(long player_index, s_score_data *score_data, real alpha);
static void game_engine_generate_title_string(long player_index, long string_length, wchar_t *string);
static void build_rectangle_from_origin_and_offset(point2d const *origin, long x, long y, long width, long height, rectangle2d *rectangle);
static void build_team_row(point2d const *origin, real alpha, wchar_t const *team_name, long place, long rounds, long score, real_rgb_color const *team_color, bool inactive, s_score_data::s_team_row *team_row, s_score_data *score_data);
static void build_player_row(point2d const *origin, real alpha, long player_index, wchar_t const *player_name, long place, long rounds, long score, bool left_game, bool dead, bool no_team, real_rgb_color const *player_color, bool dimmed, s_score_data::s_player_row *player_row, s_score_data *score_data);
static real alpha_to_row_alpha(real alpha, long row_index, long row_count);
#endif
void seconds_to_unicode_time_string(long seconds, c_static_wchar_string<512> *buffer);
static void game_engine_predict_resources(void);
static bool game_engine_nearby_player_running_towards_object(long object_index);
bool game_engine_is_team_designator_valid(long team_designator);
long game_engine_next_valid_team(long team_index);
long game_engine_round_time_get(void);
long game_engine_compare_scores(long score_a, long score_b);
long game_engine_compare_players(long player_index_a, long player_index_b, bool full_compare);
long game_engine_compare_teams(long team_index_a, long team_index_b, bool full_compare);
void game_engine_get_in_game_string(string_id string, c_static_wchar_string<512> *text);
static void game_engine_update_player_target(long player_index);
static long game_engine_get_time_left_in_ticks(bool inside_update);
void update_player_waypoint_data(long player_index);
long game_engine_object_get_emblem_player(long object_index);
static real game_engine_get_user_fade_to_black_amount(long user_index);
static real game_engine_get_scoreboard_alpha(long user_index);
static void game_engine_update_talkers(void);
static void game_engine_update_performance_throttles(long player_count);

/* ---------- globals */

s_game_engine_globals *game_engine_globals;
s_local_game_engine_globals local_game_engine_globals;
real_point3d global_invalid_dead_point = { 0.0f, 0.0f, 500.0f };
static short game_engine_next_shot_id = 42;

static real const k_item_garbage_collection_seconds[k_garbage_collect_speed_count] = { 30.0f, 30.0f };
static real const k_dead_biped_garbage_collection_rest_seconds[k_garbage_collect_speed_count] = { 30.0f, 5.0f };
static real const k_dead_biped_garbage_collection_seconds[k_garbage_collect_speed_count] = { 90.0f, 15.0f };
static real const k_vehicle_garbage_collection_rest_seconds[k_garbage_collect_speed_count] = { 15.0f, 5.0f };
static real const k_vehicle_garbage_collection_seconds[k_garbage_collect_speed_count] = { 90.0f, 10.0f };
static real const k_default_spawn_time = 30.0f;
static real const k_minimum_respawn_seconds = 1.0f;
static real const k_waypoint_action_seconds = 0.5f;
static real const k_scoreboard_fade_seconds = 0.25f;

/* ---------- code */

void game_engine_initialize(void)
{
	game_engine_globals = (s_game_engine_globals *)game_state_malloc("game engine globals", NULL, sizeof(s_game_engine_globals));
	csmemset(game_engine_globals, 0, sizeof(s_game_engine_globals));
	csmemset(&spawn_zone_globals, 0, sizeof(spawn_zone_globals));
	game_engine_globals->game_engine_index = NONE;
}

void game_engine_dispose(void)
{
}

void game_engine_initialize_for_new_map(void)
{
	csmemset(game_engine_globals, 0, sizeof(s_game_engine_globals));
	csmemset(&local_game_engine_globals, 0, sizeof(local_game_engine_globals));

	match_assert(THIS_FILE, 291, current_game_variant()->game_engine_index>=0 && current_game_variant()->game_engine_index<k_number_of_game_engine_types);
	game_engine_globals->game_engine_index = current_game_variant()->game_engine_index;
	game_engine_globals->simulation_entity_index = NONE;
	game_engine_globals->statborg_simulation_entity_index = NONE;
	csmemset(&game_engine_globals->player_simulation_entity_indices[0], NONE, sizeof(game_engine_globals->player_simulation_entity_indices));
	csmemset(&game_engine_globals->team_designator_to_team_index[0], NONE, sizeof(game_engine_globals->team_designator_to_team_index));

	c_game_statborg *statborg = game_engine_get_statborg();
	if (statborg)
	{
		statborg->stats_initialize_for_new_map();
	}

	if (current_game_engine())
	{
		s_game_globals *globals = scenario_get_game_globals();
		bool fail = false;

		if (globals->multiplayer_globals.index == NONE)
		{
			fail = true;
		}
		else
		{
			s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
			if (multiplayer_globals->runtime.count == 0)
			{
				fail = true;
			}
		}

		if (fail)
		{
			error(_error_silent, "oops, you started a multiplayer game on a campaign scenario");
			error(_error_silent, "to fix this either remove the 'game_multiplayer' from your");
			error(_error_silent, "init.txt or change the scenario type from solo to multiplayer");
			game_engine_globals->game_engine_index = _game_engine_type_none;
		}
	}

	if (current_game_engine())
	{
		game_engine_build_spawn_zone_globals();
		game_engine_initialize_teleporters();
		game_engine_intialize_queued_sounds();
		game_engine_verify_current_map();
		game_engine_globals->candy_monitor_manager.initialize_for_new_map();

		if (!current_game_engine()->initialize_for_new_map())
		{
			error(_error_category_multiplayer, _error_silent, "failed to initialize custom game engine for new map, reverting to default game engine");
			game_engine_globals->game_engine_index = NONE;
		}

		game_engine_build_allowable_team_designators();
		game_engine_build_teams();
		game_engine_count_initial_players();
		game_engine_predict_resources();
	}

	if (game_engine_get_statborg())
	{
		game_engine_get_statborg()->stats_start();
	}

	for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
	{
		long player_index = player_index_from_user_index(user_index);
		if (player_index != NONE)
		{
			local_game_engine_globals.user_player_state_data[user_index].current_state_index = NONE;
		}
	}
}

/* the name is a guess */
static void game_engine_count_initial_players(void)
{
	if (game_is_authoritative() && current_game_engine() && !game_engine_has_teams())
	{
		long initial_player_count = 0;
		game_options const *options = game_options_get();

		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (options->players[player_index].valid)
			{
				initial_player_count++;
			}
		}

		game_engine_globals->initial_team_or_player_count = (short)initial_player_count;
	}
}

void game_engine_build_valid_team_mapping(void)
{
	long team_count = 0;
	long valid_team_count = 0;

	match_assert(THIS_FILE, 430, current_game_engine());
	match_assert(THIS_FILE, 431, game_engine_has_teams());
	match_assert(THIS_FILE, 432, game_is_authoritative());

	long next_unassigned_team;
	long primary_team_index = current_game_engine()->get_primary_team_index();
	if (primary_team_index != NONE)
	{
		match_assert(THIS_FILE, 439, primary_team_index>=0 && primary_team_index<k_multiplayer_team_count);
		next_unassigned_team = primary_team_index;
	}
	else
	{
		next_unassigned_team = 0;
	}

	game_engine_globals->valid_team_designators = 0;
	game_engine_globals->valid_teams = 0;
	csmemset(&game_engine_globals->team_designator_to_team_index[0], NONE, sizeof(game_engine_globals->team_designator_to_team_index));

	for (; team_count < k_multiplayer_team_count; next_unassigned_team++, team_count++)
	{
		if (next_unassigned_team == k_multiplayer_team_count)
		{
			next_unassigned_team = 0;
		}

		if (TEST_FLAG(game_engine_globals->initial_teams, next_unassigned_team))
		{
			long next_available_designator;
			for (next_available_designator = 0; next_available_designator < k_multiplayer_team_designator_count; next_available_designator++)
			{
				if (TEST_FLAG(game_engine_globals->allowable_team_designators, next_available_designator) && !TEST_FLAG(game_engine_globals->valid_team_designators, next_available_designator))
				{
					break;
				}
			}

			if (next_available_designator != k_multiplayer_team_designator_count)
			{
				SET_FLAG(game_engine_globals->valid_team_designators, next_available_designator, true);
				SET_FLAG(game_engine_globals->valid_teams, next_unassigned_team, true);
				game_engine_globals->team_designator_to_team_index[next_available_designator] = (short)next_unassigned_team;
				valid_team_count++;
			}
			else
			{
				error(_error_silent, "No team designator for designator index %d", next_available_designator);
			}
		}
	}

	match_assert(THIS_FILE, 493, (game_engine_globals->valid_teams & ~game_engine_globals->initial_teams) == 0);
	match_assert(THIS_FILE, 494, (game_engine_globals->valid_team_designators & ~game_engine_globals->allowable_team_designators) == 0);

	if (valid_team_count < 2)
	{
		error(_error_category_multiplayer, _error_silent, "### ERROR game engine found %d valid teams (teams are not setup properly?): initial-teams/allowable-designators 0x%02X/0x%02X primary #%d valid teams/designators 0x%02X/0x%02X",
			game_engine_globals->initial_teams,
			game_engine_globals->allowable_team_designators,
			primary_team_index,
			game_engine_globals->valid_teams,
			game_engine_globals->valid_team_designators);
	}

	game_engine_handle_new_team_mapping();
	simulation_action_game_engine_globals_update(FLAG(_simulation_game_engine_update_team_mapping_bit));
}

static void game_engine_build_allowable_team_designators(void)
{
	if (current_game_engine() && game_engine_has_teams())
	{
		word allowable_team_designators = 0;

		for (long team_designator_index = 0; team_designator_index < k_multiplayer_team_count; team_designator_index++)
		{
			bool valid = game_engine_validate_team_designator_for_new_map(team_designator_index);
			if (valid && !TEST_FLAG(allowable_team_designators, team_designator_index))
			{
				SET_FLAG(allowable_team_designators, team_designator_index, true);
			}
		}

		if (allowable_team_designators == 0)
		{
			error(_error_category_multiplayer, _error_log, "no teams are valid on this map!  this is very bad!!!");
		}

		game_engine_globals->allowable_team_designators = allowable_team_designators;
	}
}

static bool game_engine_validate_team_designator_for_new_map(long team_designator)
{
	bool valid = true;

	match_assert(THIS_FILE, 613, game_engine_has_teams());

	if (current_game_engine())
	{
		valid = valid && current_game_engine()->validate_team_designator_for_new_map(team_designator);
	}

	return valid;
}

void game_engine_build_teams(void)
{
	if (game_is_authoritative() && current_game_engine() && game_engine_has_teams())
	{
		if (game_engine_globals->initial_teams == 0)
		{
			game_engine_build_initial_teams();
		}

		game_engine_build_valid_team_mapping();
		game_engine_recompute_active_teams();
	}
}

static void game_engine_build_initial_teams(void)
{
	word initial_teams = 0;
	long initial_team_count = 0;

	match_assert(THIS_FILE, 522, current_game_engine());
	match_assert(THIS_FILE, 523, game_engine_has_teams());
	match_assert(THIS_FILE, 524, game_is_authoritative());

	game_options const *options = game_options_get();
	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (options->players[player_index].valid)
		{
			short team_index = options->players[player_index].configuration.team_index;
			if (team_index != NONE)
			{
				match_assert(THIS_FILE, 539, team_index>=0 && team_index<k_multiplayer_team_count);
				if (!TEST_FLAG(initial_teams, team_index))
				{
					SET_FLAG(initial_teams, team_index, true);
					initial_team_count++;
				}
			}
		}
	}

	game_engine_globals->initial_team_or_player_count = (short)initial_team_count;

	{
		long maximum_team_count = current_game_variant()->maximum_allowable_teams;
		if (maximum_team_count == 0)
		{
			maximum_team_count = k_multiplayer_team_count;
		}

		{
			long allowable_team_designator_count = 0;
			long allowable_team_designator_index;

			for (allowable_team_designator_index = 0; allowable_team_designator_index < k_multiplayer_team_count; allowable_team_designator_index++)
			{
				if (TEST_FLAG(game_engine_globals->allowable_team_designators, allowable_team_designator_index))
				{
					allowable_team_designator_count++;
				}
			}

			maximum_team_count = MIN(maximum_team_count, allowable_team_designator_count);
		}

		if (initial_team_count >= 0 && initial_team_count < maximum_team_count)
		{
			for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
			{
				if (!TEST_FLAG(initial_teams, team_index))
				{
					SET_FLAG(initial_teams, team_index, true);
					if (++initial_team_count == maximum_team_count)
					{
						break;
					}
				}
			}

			match_assert(THIS_FILE, 594, initial_team_count==maximum_team_count);
		}
	}

	game_engine_globals->initial_teams = initial_teams;
	simulation_action_game_engine_globals_update(FLAG(_simulation_game_engine_update_team_mapping_bit));
}

void game_engine_handle_new_team_mapping(void)
{
	NETWORK_EVENT(_network_event_level_message, ("game_engine:players: team mapping changed, updating all player teams"));

	players_validate_configuration();
}

word game_engine_get_available_teams(void)
{
	word available_teams = 0;

	if (current_game_engine() && game_engine_has_teams())
	{
		available_teams = game_engine_globals->valid_teams;
	}

	return available_teams;
}

void game_engine_dispose_from_old_map(void)
{
	if (current_game_engine())
	{
		current_game_engine()->dispose_from_old_map();
		game_engine_globals->game_engine_index = NONE;
	}
}

void game_engine_player_added(long player_index)
{
	if (current_game_engine())
	{
		long const k_player_added_message_grace_period = 1;
		long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

		if (game_is_authoritative() && game_engine_has_teams())
		{
			game_engine_recompute_active_teams();
		}

		current_game_engine()->player_added(player_index);
		game_engine_get_statborg()->player_added(player_index);

		if (game_ticks_to_seconds((real)game_time_get()) > k_player_added_message_grace_period)
		{
			s_game_engine_event_data event_data;

			game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_player_joined, &event_data);
			game_engine_set_event_cause_player_and_team(player_index, &event_data);
			game_engine_handle_event(&event_data);
		}

		if (game_is_authoritative())
		{
			player_datum *player = player_get(player_index);
			player->multiplayer.remaining_lives = current_game_variant()->lives_per_round == 0 ? NONE : current_game_variant()->lives_per_round;
			simulation_action_game_engine_player_update((short)player_absolute_index, FLAG(_simulation_game_engine_player_update_lives_remaining_bit));
		}

		{
			player_datum *player = player_get(player_index);
			if (player->user_index != NONE)
			{
				game_engine_globals->fade_to_black_amount[player->user_index] = 1.0f;
				SET_FLAG(game_engine_globals->fade_to_black_cache_latch, player->user_index, true);
			}
		}

		game_results_notify_player_indices_changed();
		game_results_statistic_set(player_absolute_index, NONE, _game_results_statistic_games_played, 1);
	}
}

void game_engine_player_activated(long player_index)
{
	if (current_game_engine())
	{
		current_game_engine()->player_activated(player_index);
	}
}

void game_engine_player_left(long player_index)
{
	if (current_game_engine())
	{
		if (game_is_authoritative() && game_engine_has_teams())
		{
			game_engine_recompute_active_teams();
		}

		current_game_engine()->player_left(player_index);
		game_engine_get_statborg()->player_left(player_index);

		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_player_quit, &event_data);
		game_engine_set_event_cause_player_and_team(player_index, &event_data);
		game_engine_handle_event(&event_data);

		game_results_notify_player_indices_changed();
		simulation_action_game_engine_player_update((short)player_index, FLAG(_simulation_game_engine_player_update_active_in_game_bit));
	}
}

void game_engine_player_rejoined(long player_index)
{
	if (current_game_engine())
	{
		long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

		if (game_is_authoritative() && game_engine_has_teams())
		{
			game_engine_recompute_active_teams();
		}

		current_game_engine()->player_rejoined(player_index);
		game_engine_get_statborg()->player_rejoined(player_index);

		{
			s_game_engine_event_data event_data;

			game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_player_rejoined, &event_data);
			game_engine_set_event_cause_player_and_team(player_index, &event_data);
			game_engine_send_event(&event_data);
		}

		game_results_notify_player_indices_changed();
		game_results_statistic_set(player_absolute_index, NONE, _game_results_statistic_games_played, 1);
	}
}

void game_engine_player_deleted(long player_index)
{
	if (current_game_engine())
	{
#ifndef TAG_BUILD
		long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

#endif
		game_engine_get_statborg()->player_deleted(player_index);
		simulation_action_game_engine_player_update((short)absolute_player_index, MASK(k_simulation_game_engine_player_update_flag_count));
		game_results_notify_player_indices_changed();
	}
}

void game_engine_player_indices_swapped(long player_absolute_index_a, long player_absolute_index_b)
{
	if (current_game_engine())
	{
		game_engine_get_statborg()->player_indices_swapped(player_absolute_index_a, player_absolute_index_b);
	}
}

void game_engine_player_changed_indices(long player_old_index, long player_new_index)
{
	if (current_game_engine())
	{
#ifndef TAG_BUILD
		long old_absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_old_index);
		long new_absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_new_index);

#endif
		game_engine_get_statborg()->player_changed_indices(player_old_index, player_new_index);
		current_game_engine()->player_changed_indices(player_old_index, player_new_index);
		simulation_action_game_engine_player_update((short)old_absolute_player_index, MASK(k_simulation_game_engine_player_update_flag_count));
		simulation_action_game_engine_player_update((short)new_absolute_player_index, MASK(k_simulation_game_engine_player_update_flag_count));
		game_results_notify_player_indices_changed();
	}
}

void game_engine_player_connecting_to_game(long player_index, bool connecting)
{
}

void game_engine_player_prepare_to_change_team(long player_index, short team_index)
{
	if (current_game_engine() && game_engine_has_teams() && !game_is_predicted())
	{
		player_datum *player = player_get(player_index);
		if (team_index != player->configuration.team_index && player->unit_index != NONE)
		{
			random_seed_allow_use();
			object_kill_instantly(player->unit_index, false, true, true, NULL);
			random_seed_disallow_use();

			if (player->unit_index != NONE)
			{
				error(_error_silent, "### ERROR killed player 0x%08X but failed to detach from unit 0x%08X %s", player_index, player->unit_index, object_describe(player->unit_index));
				player_set_unit_index(player_index, NONE);
				player->respawn_timer = 2 * game_tick_rate();
			}
		}
	}
}

void game_engine_player_changed_names(long player_index, wchar_t const *old_name, wchar_t const *new_name)
{
}

static void game_engine_recompute_active_teams(void)
{
	long previous_active_teams = game_engine_globals->active_teams;
	long previous_ever_active_teams = game_engine_globals->ever_active_teams;
	long current_active_teams = 0;
	long ever_active_teams = 0;

	match_assert(THIS_FILE, 1072, game_is_authoritative());
	match_assert(THIS_FILE, 1073, game_engine_has_teams());

	c_data_iterator<player_datum> player_iterator;
	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		long team_index = player_iterator.get_datum()->configuration.team_index;
		if (team_index != NONE)
		{
			SET_FLAG(ever_active_teams, team_index, true);
			if (!TEST_FLAG(player_iterator.get_datum()->flags, _player_left_game_bit))
			{
				SET_FLAG(current_active_teams, player_iterator.get_datum()->configuration.team_index, true);
			}
		}
	}

	if (current_active_teams != previous_active_teams || ever_active_teams != previous_ever_active_teams)
	{
		long new_active_teams = current_active_teams & ~game_engine_globals->active_teams;

		game_engine_globals->active_teams = (word)current_active_teams;
		game_engine_globals->ever_active_teams |= ever_active_teams;
		simulation_action_game_engine_globals_update(FLAG(_simulation_game_engine_update_team_mapping_bit));
		game_results_notify_active_teams_changed();

		for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
		{
			if (TEST_FLAG(new_active_teams, team_index))
			{
				game_results_statistic_set(NONE, team_index, _game_results_statistic_games_played, 1);
			}
		}
	}
}

void game_engine_player_changed_teams(long player_index, short old_team_index, short new_team_index)
{
	if (current_game_engine() && game_engine_has_teams())
	{
		game_engine_get_statborg()->player_changed_teams(player_index, old_team_index, new_team_index);
		current_game_engine()->player_changed_teams(player_index);

		if (game_is_authoritative())
		{
			game_engine_recompute_active_teams();
		}

		if (game_time_get() > 1)
		{
			s_game_engine_event_data event_data;

			game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_player_switched_team, &event_data);
			game_engine_set_event_cause_player_and_team(player_index, &event_data);
			event_data.effect_team_index = new_team_index;
			game_engine_send_event(&event_data);
		}
		else
		{
			error(_error_silent, "Changed to team %d without sending event", new_team_index);
		}
	}
}

void game_engine_player_changed_handicap_levels(long player_index, short old_handicap_level, short new_handicap_level)
{
	if (current_game_engine() && !game_is_predicted() && old_handicap_level != new_handicap_level)
	{
		if (old_handicap_level > new_handicap_level)
		{
			player_datum *player = player_get(player_index);
			if (player->unit_index != NONE)
			{
				unit_datum *unit = unit_get(player->unit_index);
				if (unit->object.shield_stun_ticks == 0)
				{
					unit->object.shield_stun_ticks = 1;
				}
			}
		}
		else
		{
			player_datum *player = player_get(player_index);
			if (player->unit_index != NONE)
			{
				unit_datum *unit = unit_get(player->unit_index);
				real new_shield_level = game_engine_get_player_value(player_index, _player_value_shield_vitality);
				if (unit->object.shield_vitality >= new_shield_level)
				{
					unit->object.shield_vitality = new_shield_level;
					simulation_action_object_update(player->unit_index, FLAG(_simulation_object_update_shield_vitality_bit));
				}
			}
		}
	}
}

void game_engine_user_has_new_unit_index(long user_index)
{
	long player_index = player_index_from_user_index(user_index);

	game_engine_globals->fade_to_black_amount[user_index] = 1.0f;
	SET_FLAG(game_engine_globals->fade_to_black_cache_latch, user_index, true);

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		player->respawn_timer_seconds = current_game_variant()->respawn_time;
	}
}

void game_engine_game_starting(void)
{
	if (current_game_engine())
	{
		if (data_mine_tracking_event(_event_multiplayer_game_start) && game_is_authoritative())
		{
			data_mine_insert_multiplayer_game_options(true, current_game_variant());
		}

		if (game_is_authoritative())
		{
			game_engine_initialize_for_new_game();
			game_engine_initialize_for_new_round();
		}

		for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
		{
			game_engine_globals->fade_to_black_amount[user_index] = 1.0f;
			SET_FLAG(game_engine_globals->fade_to_black_cache_latch, user_index, true);
		}

		game_engine_initialize_state();
		if (game_is_predicted())
		{
			game_engine_client_respond_to_new_state(game_engine_globals->current_state);
		}

#ifndef TAG_BUILD
		simulation_action_game_engine_globals_create();
		simulation_action_game_statborg_create();
		for (long player_absolute_index = 0; player_absolute_index < k_maximum_players; player_absolute_index++)
		{
			simulation_action_game_engine_player_create((short)player_absolute_index);
		}
#endif

		current_game_engine()->game_starting();
		game_engine_build_lighting();
	}
}

static void game_engine_initialize_for_new_game(void)
{
	if (current_game_engine())
	{
	}
}

static void game_engine_initialize_for_new_round(void)
{
	if (current_game_engine())
	{
		game_engine_scoring_initialize_for_new_round();
		game_engine_globals->round_timer_in_seconds = (short)current_game_variant()->round_time_limit;

		if (game_engine_globals->round_index > 0)
		{
			game_engine_garbage_collect_for_round_switch();
		}

		if (!game_is_predicted())
		{
			game_engine_reset_player_respawn_timers();
			game_engine_globals->candy_monitor_manager.initialize_for_new_round();
			game_engine_reset_stats_for_round_switch();
		}

		if (game_is_authoritative() && game_results_get_game_recording())
		{
			game_results_set_recording_pause(false);
		}

		game_engine_reset_player_unit_timers_for_new_round();
		current_game_engine()->initialize_for_new_round();
	}
}

static void game_engine_reset_player_unit_timers_for_new_round(void)
{
	c_player_in_game_iterator player_iterator;
	player_iterator.begin();
	while (player_iterator.next())
	{
		player_iterator.get_datum()->multiplayer.without_unit_timer = 0;
		player_iterator.get_datum()->multiplayer.with_unit_timer = NONE;
	}
}

static void game_engine_initialize_state(void)
{
	game_engine_globals->current_state = _game_engine_state_in_round;
	game_engine_globals->desired_state = _game_engine_state_in_round;
}

void game_engine_game_ending(void)
{
	if (current_game_engine())
	{
		current_game_engine()->game_ending();
#ifndef TAG_BUILD
		simulation_action_game_engine_globals_delete();
		simulation_action_game_statborg_delete();
		for (long player_absolute_index = 0; player_absolute_index < k_maximum_players; player_absolute_index++)
		{
			simulation_action_game_engine_player_delete((short)player_absolute_index);
		}
#endif
	}
}

long game_engine_get_player_score(long player_index)
{
	long result = 0;

	c_game_statborg *statborg = game_engine_get_statborg();

	if (statborg)
	{
		result = statborg->get_player_stat(player_index, _statborg_entry_round_score);
	}

	return result;
}

long game_engine_get_player_kills(long player_index)
{
	long result = 0;

	c_game_statborg *statborg = game_engine_get_statborg();

	if (statborg)
	{
		result = statborg->get_player_stat(player_index, _statborg_entry_kills);
	}

	return result;
}

long game_engine_get_player_deaths(long player_index)
{
	long result = 0;

	c_game_statborg *statborg = game_engine_get_statborg();

	if (statborg)
	{
		result = statborg->get_player_stat(player_index, _statborg_entry_deaths);
	}

	return result;
}

long game_engine_get_player_assists(long player_index)
{
	long result = 0;

	c_game_statborg *statborg = game_engine_get_statborg();

	if (statborg)
	{
		result = statborg->get_player_stat(player_index, _statborg_entry_assists);
	}

	return result;
}

long game_engine_get_team_score(long team_index)
{
	long score = NONE;

	if (game_engine_get_statborg() && game_engine_has_teams() && game_engine_is_team_ever_active(team_index))
	{
		score = match_assert_return(THIS_FILE, 1381, game_engine_get_statborg())->get_team_stat(team_index, _statborg_entry_round_score);
	}

	return score;
}

void game_engine_get_timer(long *timer_type, long *timer_seconds)
{
	match_assert(THIS_FILE, 1391, timer_type);
	match_assert(THIS_FILE, 1392, timer_seconds);

	if (current_game_variant()->round_time_limit != 0)
	{
		*timer_type = _game_engine_timer_remaining;
		*timer_seconds = MAX(game_engine_globals->round_timer_in_seconds, 0);
	}
	else
	{
		*timer_type = _game_engine_timer_elapsed;
		*timer_seconds = MAX(game_engine_globals->round_timer_in_seconds, 0);
	}

	match_assert(THIS_FILE, 1405, *timer_type>=0&&*timer_type<k_game_engine_timer_count);
	match_assert(THIS_FILE, 1406, *timer_seconds>=0);
}

real game_engine_get_player_value(long player_index, long value_type)
{
#ifndef TAG_BUILD
	player_datum *player = player_get(player_index);
#endif
	real value = 1.0f;

	switch (value_type)
	{
	case _player_value_shield_vitality:
	{
#ifdef TAG_BUILD
		if (current_game_variant()->game_engine_index == _game_engine_type_juggernaut)
#else
		if (current_game_variant()->game_engine_index == _game_engine_type_juggernaut && player_is_juggernaut(player_index))
#endif
		{
			if (TEST_FLAG(current_game_variant()->game_engine_variant.juggernaut.flags, _juggernaut_variant_overshields_bit))
			{
				value = 3.0f;
			}
			else
			{
				switch (current_game_variant()->shield_setting)
				{
				case _game_variant_shield_setting_normal_shields:
					value = 1.0f;
					break;
				case _game_variant_shield_setting_no_shields:
					value = 0.0f;
					break;
				case _game_variant_shield_setting_overshields:
					value = 1.0f;
					break;
				}
			}
		}
		else
		{
			switch (current_game_variant()->shield_setting)
			{
			case _game_variant_shield_setting_normal_shields:
				value = 1.0f;
				break;
			case _game_variant_shield_setting_no_shields:
				value = 0.0f;
				break;
			case _game_variant_shield_setting_overshields:
				value = 3.0f;
				break;
			}
		}

#ifndef TAG_BUILD
		switch (player->configuration.handicap_level)
		{
		case _user_interface_controller_handicap_none:
			value *= 1.0f;
			break;
		case _user_interface_controller_handicap_minor:
			value *= 0.75f;
			break;
		case _user_interface_controller_handicap_moderate:
			value *= 0.5f;
			break;
		case _user_interface_controller_handicap_severe:
			value *= 0.25f;
			break;
		}
#endif
		break;
	}
	}

	return value;
}

bool game_engine_team_designator_is_valid(long team_designator)
{
	return TEST_FLAG(game_engine_globals->valid_team_designators, team_designator);
}

short game_engine_team_designator_to_team_index(long team_designator)
{
	return game_engine_globals->team_designator_to_team_index[team_designator];
}

short game_engine_team_index_to_team_designator(long team_index)
{
	long team_designator;
	for (team_designator = 0; team_designator < k_multiplayer_team_designator_count; team_designator++)
	{
		if (game_engine_is_team_designator_valid(team_designator) && game_engine_team_designator_to_team_index(team_designator) == team_index)
		{
			break;
		}
	}

	if (team_designator == k_multiplayer_team_designator_count)
	{
		team_designator = NONE;
	}

	return (short)team_designator;
}

real linear_to_non_linear_alpha(real alpha)
{
	real non_linear_alpha = pow(alpha, 1.9f);
	return non_linear_alpha;
}

long players_in_game(void)
{
	long count = 0;

	c_player_in_game_iterator player_iterator;
	player_iterator.begin();
	while (player_iterator.next())
	{
		count++;
	}

	return count;
}

bool game_engine_player_is_playing(long player_index)
{
	player_datum *player = player_get(player_index);
	bool player_is_playing = false;

	if (TEST_FLAG(player->flags, _player_active_in_game_bit) && !TEST_FLAG(player->flags, _player_left_game_bit))
	{
		if (player->configuration.team_index == NONE)
		{
		}
		else if (player->unit_index != NONE)
		{
			player_is_playing = true;
		}
		else if (!TEST_FLAG(player->flags, _player_sitting_out_bit) && !game_engine_player_is_out_of_lives(player_index))
		{
			player_is_playing = true;
		}
	}

	return player_is_playing;
}

bool team_has_players(long team_index)
{
	c_player_in_game_iterator player_iterator;
	bool result = false;

	player_iterator.begin();
	while (player_iterator.next())
	{
		if (game_engine_player_is_playing(player_iterator.get_index()))
		{
			player_datum *player = player_iterator.get_datum();

			match_assert(THIS_FILE, 1571, player->configuration.team_index!=NONE);

			if (player->configuration.team_index == team_index)
			{
				result = true;
				break;
			}
		}
	}

	return result;
}

bool game_engine_should_end_round(long *winner_index, bool *end_game_instead_of_round)
{
	bool end_round = false;
	bool end_game = false;

	if (current_game_engine())
	{
		long playing_player_index = NONE;
		long initial_team_or_player_count = game_engine_globals->initial_team_or_player_count;
		long living_team_count;
		long playing_team_count;

		get_living_or_connecting_team_count(&playing_player_index, &living_team_count, &playing_team_count);

		if (initial_team_or_player_count > 1)
		{
			end_round = living_team_count < 2;
			end_game = playing_team_count < 2;
		}
		else if (!game_is_dedicated())
		{
			end_round = living_team_count <= 0;
			end_game = playing_team_count <= 0;
		}

		if (end_round && living_team_count == 1 && playing_player_index != NONE)
		{
			if (game_engine_has_teams())
			{
				*winner_index = player_get(playing_player_index)->configuration.team_index;
				if (!end_game &&
					(current_game_variant()->game_engine_index == _game_engine_type_ctf || current_game_variant()->game_engine_index == _game_engine_type_assault) &&
					current_game_variant()->game_engine_variant.ctf.game_type == _ctf_variant_game_type_single_flag &&
					game_engine_globals->ctf_globals.defensive_team_index == *winner_index)
				{
					*winner_index = NONE;
				}
			}
			else
			{
				*winner_index = playing_player_index;
			}
		}
	}

	if (end_game_instead_of_round)
	{
		*end_game_instead_of_round = end_game;
	}

	return end_round;
}

static void get_living_or_connecting_team_count(long *living_or_connecting_player_index, long *input_living_team_count, long *input_playing_team_count)
{
	c_data_iterator<player_datum> player_iterator;
	unsigned long living_team_mask = 0;
	unsigned long playing_team_mask = 0;
	long living_team_count = 0;
	long playing_team_count = 0;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();
		long player_team_index = player_iterator.get_datum()->configuration.team_index;

		if (!TEST_FLAG(player->flags, _player_left_game_bit) && player_team_index >= 0 && player_team_index < k_maximum_teams && player_team_index != NONE)
		{
			if (!TEST_FLAG(playing_team_mask, player_team_index))
			{
				SET_FLAG(playing_team_mask, player_team_index, true);
				playing_team_count++;
			}

			if (game_engine_player_is_playing(player_iterator.get_index()) ||
				!TEST_FLAG(player->flags, _player_left_game_bit) && !TEST_FLAG(player->flags, _player_active_in_game_bit))
			{
				*living_or_connecting_player_index = player_iterator.get_index();

				if (!TEST_FLAG(living_team_mask, player_team_index))
				{
					SET_FLAG(living_team_mask, player_team_index, true);
					living_team_count++;
				}
			}
		}
	}

	if (input_playing_team_count)
	{
		*input_playing_team_count = playing_team_count;
	}

	if (input_living_team_count)
	{
		*input_living_team_count = living_team_count;
	}
}

static void game_engine_build_lighting(void)
{
	long player_count = 0;
	long team_count = 0;

	c_player_in_game_iterator player_iterator;
	player_iterator.begin();
	while (player_iterator.next())
	{
		player_count++;
	}

	/* an original bug: nothing counts the teams, so dynamic lighting is only turned off from seven players, never from five with three teams */
	if (player_count > 4 && team_count > 2 || player_count > 6)
	{
		SET_FLAG(game_engine_globals->flags, _game_engine_dynamic_lighting_disabled_bit, true);
	}

	if (player_count >= 5)
	{
		SET_FLAG(game_engine_globals->flags, _game_engine_reduced_lighting_bit, true);
	}

	if (player_count >= 9)
	{
		SET_FLAG(game_engine_globals->flags, _game_engine_minimal_lighting_bit, true);
	}
}

long game_engine_get_player_place(long player_index)
{
	long scoring_type = game_is_finished() != false;
	long compound_rank = game_engine_scoring_get_player_compound_rank(player_index, scoring_type, NONE);

	return compound_rank / 2;
}

long game_engine_get_team_place(long team_index)
{
	long scoring_type = game_is_finished() != false;
	long compound_rank = game_engine_scoring_get_team_compound_rank(team_index, scoring_type);

	return compound_rank / 2;
}

bool game_engine_are_teams_tied(void)
{
	bool teams_are_tied = true;

	for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
	{
		if (game_engine_is_team_ever_active(team_index) && game_engine_get_team_place(team_index) > 0)
		{
			teams_are_tied = false;
			break;
		}
	}

	return teams_are_tied;
}

bool game_engine_are_players_tied(void)
{
	long player_count = 0;
	bool players_are_tied = true;

	c_player_in_game_iterator player_iterator;
	player_iterator.begin();
	while (player_iterator.next())
	{
		player_count++;
		if (game_engine_get_player_place(player_iterator.get_index()) > 0)
		{
			players_are_tied = false;
			break;
		}
	}

	if (player_count == 1)
	{
		players_are_tied = false;
	}

	return players_are_tied;
}

void game_engine_get_place_string(long place, c_static_wchar_string<512> *string)
{
	string_id const place_string_ids[k_maximum_players] =
	{
		_string_id_mp_1st_place,
		_string_id_mp_2nd_place,
		_string_id_mp_3rd_place,
		_string_id_mp_4th_place,
		_string_id_mp_5th_place,
		_string_id_mp_6th_place,
		_string_id_mp_7th_place,
		_string_id_mp_8th_place,
		_string_id_mp_9th_place,
		_string_id_mp_10th_place,
		_string_id_mp_11th_place,
		_string_id_mp_12th_place,
		_string_id_mp_13th_place,
		_string_id_mp_14th_place,
		_string_id_mp_15th_place,
		_string_id_mp_16th_place
	};
	string_id place_string_id = _string_id_empty_string;

	if (place >= 0 && place < k_maximum_players)
	{
		place_string_id = place_string_ids[place];
	}

	game_engine_get_universal_string(place_string_id, string);
}

void game_engine_get_score_string(long score, c_static_wchar_string<512> *string)
{
	match_assert(THIS_FILE, 1927, string != NULL);

	switch (current_game_variant()->game_engine_index)
	{
	case _game_engine_type_oddball:
	case _game_engine_type_king:
	case _game_engine_type_territories:
		seconds_to_unicode_time_string(score, string);
		break;
	default:
		string->print(L"%d", score);
		break;
	}
}

void get_postgame_hilite_colors(real_argb_color *normal, real_argb_color *column_hilite, real_argb_color *winner)
{
	normal->red = 0.45882353f;
	normal->green = 0.72941178f;
	normal->blue = 1.0f;
	normal->alpha = 1.0f;

	column_hilite->red = 1.0f;
	column_hilite->green = 1.0f;
	column_hilite->blue = 0.0f;
	column_hilite->alpha = 1.0f;

	get_selected_color(winner);
}

static void get_selected_color(real_argb_color *selected_color)
{
	selected_color->red = 0.98000002f;
	selected_color->green = 0.95999998f;
	selected_color->blue = 0.95999998f;
	selected_color->alpha = 1.0f;
}

bool game_engine_hud_should_render(long player_index)
{
	player_datum *player = player_get(player_index);
	bool should_render = true;

	if (current_game_engine() && game_engine_get_scoreboard_alpha(player->user_index) >= 1.0f)
	{
		should_render = false;
	}

	return should_render;
}

real game_engine_hud_get_fade(long user_index)
{
	real fade = 1.0f;

	if (current_game_engine())
	{
		fade = 1.0f - game_engine_get_scoreboard_alpha(user_index);
	}

	return fade;
}

void game_engine_render(void)
{
	long player_index = player_index_from_user_index(render.user_index);

#ifdef TAG_BUILD
	if (player_index != NONE && current_game_engine())
#else
	if (player_index != NONE && current_game_engine() && !hud_rendering_disabled())
#endif
	{
		current_game_engine()->render(player_index);
		game_results_render();
	}
}

void game_engine_render_before_ui(void)
{
	current_game_engine();
}

bool game_engine_suppress_render_scene(void)
{
	return false;
}

void game_engine_render_ui(void)
{
#ifdef TAG_BUILD
	if (current_game_engine())
#else
	if (current_game_engine() && !hud_rendering_disabled())
#endif
	{
		long user_index = render.user_index;
		long player_index = player_index_from_user_index(user_index);

		if (user_index != NONE)
		{
			match_assert(THIS_FILE, 2244, user_index>=0 && user_index<k_number_of_users);

			if (TEST_FLAG(game_engine_globals->fade_to_black_cache_latch, user_index))
			{
				long pending_block_count = geometry_cache_get_structure_block_pending_count();

				if (pending_block_count > 0)
				{
					long maximum_failure_count = game_seconds_to_ticks_round(3.0f);

					console_printf("missing %d blocks", pending_block_count);
					game_engine_globals->fade_to_black_cache_latch_failure_count[user_index]++;
					if (game_engine_globals->fade_to_black_cache_latch_failure_count[user_index] > maximum_failure_count)
					{
						console_printf("too many block failures, bailing!");
						SET_FLAG(game_engine_globals->fade_to_black_cache_latch, user_index, false);
					}
				}
				else
				{
					SET_FLAG(game_engine_globals->fade_to_black_cache_latch, user_index, false);
				}
			}
			else
			{
				game_engine_globals->fade_to_black_cache_latch_failure_count[user_index] = 0;
			}
		}

		if (player_index != NONE)
		{
			c_player_with_unit_iterator player_iterator;
			player_iterator.begin();
			while (player_iterator.next())
			{
				if (player_iterator.get_index() != player_index)
				{
					real name_alpha = game_engine_get_player_name_alpha(player_index, player_iterator.get_index());

					if (name_alpha > 0.0f)
					{
						game_engine_draw_name_on_player(player_iterator.get_index(), name_alpha);
					}
				}
			}
		}

		{
			real fade_to_black_amount = game_engine_get_user_fade_to_black_amount(user_index);

			if (fade_to_black_amount > 0.0f)
			{
				real_argb_color box_color;
				rectangle2d box;

				box_color.rgb = *global_real_rgb_black;
				box_color.alpha = fade_to_black_amount;
				set_rectangle2d(&box, 0, 0, rectangle2d_width(&render.camera.viewport_bounds), rectangle2d_height(&render.camera.viewport_bounds));
				rasterizer_screen_box_begin();
				rasterizer_screen_box_draw(&box, &box_color);
				rasterizer_screen_box_end();
			}
		}

		if (player_index != NONE)
		{
			real scoreboard_alpha = game_engine_get_scoreboard_alpha(user_index);

			scoreboard_alpha = PIN(scoreboard_alpha, 0.0f, 1.0f);
			if (scoreboard_alpha > 0.0f)
			{
				real non_linear_alpha = linear_to_non_linear_alpha(scoreboard_alpha);

				game_engine_rasterize_in_game_score(player_index, non_linear_alpha);
			}
		}
	}
}

static void game_engine_draw_name_on_player(long player_index, real alpha)
{
	player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);

	if (player && player->unit_index != NONE)
	{
		real_point3d center;
		real_point2d screen_pos;
		real_point3d view_point;

		unit_get_head_position(player->unit_index, &center);
		center.z += 0.050000001f;
		matrix4x3_transform_point(&render.projection.world_to_view, &center, &view_point);
		if (render_camera_view_to_screen(&render.camera, &render.projection, NULL, &view_point, &screen_pos))
		{
			c_static_wchar_string<512> name;

			name.set(player->configuration.name);
#ifndef TAG_BUILD
			user_interface_parse_normal_string(&name);
#endif
			game_engine_rasterize_message(name.get_string(), alpha, &screen_pos);
		}
	}
}

static real game_engine_get_player_name_alpha(long player_index, long other_player_index)
{
	real name_alpha = 0.0f;
	player_datum *player = player_get(player_index);
	player_datum *other_player = player_get(other_player_index);

	if (other_player->unit_index != NONE)
	{
		if (player->unit_index == NONE && player->multiplayer.without_unit_timer != NONE)
		{
			real death_fade = 1.0f - (real)player->multiplayer.without_unit_timer / (real)game_tick_rate();

			death_fade = PIN(death_fade, 0.0f, 1.0f);
			name_alpha = linear_to_non_linear_alpha(death_fade);
		}
		else
		{
			if (player->multiplayer.player_display_index == other_player_index)
			{
				long const k_maximum_target_ticks = 256;
				real target_time = (real)MIN(k_maximum_target_ticks, player->multiplayer.player_display_count);
				real target_fade = target_time / 256.0f;

				name_alpha = linear_to_non_linear_alpha(target_fade);
			}

			if (player->multiplayer.in_vehicle_timer != NONE &&
				player->unit_index != NONE &&
				object_get_ultimate_parent(player->unit_index) == object_get_ultimate_parent(other_player->unit_index))
			{
				real vehicle_fade = (real)player->multiplayer.in_vehicle_timer / (real)game_tick_rate();

				vehicle_fade = PIN(vehicle_fade, 0.0f, 1.0f);
				name_alpha = linear_to_non_linear_alpha(vehicle_fade);
			}
		}

		if (name_alpha > 0.0f)
		{
			unit_datum *unit = unit_get(other_player->unit_index);

			name_alpha *= 1.0f - PIN(unit->unit.active_camouflage, 0.0f, 1.0f);
		}
	}

	return name_alpha;
}

void game_engine_garbage_collect(void)
{
	if (!game_is_predicted())
	{
		c_object_iterator<object_datum> object_iterator;
		long current_time = game_time_get();
		long speed = game_engine_globals->garbage_collect_speed;
		object_iterator.begin(_object_mask_unit | _object_mask_item | _object_mask_crate, 0);
		while (object_iterator.next())
		{
			if (DATUM_INDEX_TO_ABSOLUTE_INDEX(object_iterator.get_index()) % 30 == game_time_get() % 30)
			{
				object_datum *object = object_iterator.get_datum();
				e_object_type object_type = object->object.object_identifier.get_type();
				bool should_delete = false;

				if (TEST_FLAG(_object_mask_item, object_type))
				{
					item_datum *item = (item_datum *)object;
					long item_multiplayer_type = _weapon_multiplayer_type_none;
					bool item_is_usable = true;

					if (TEST_FLAG(_object_mask_weapon, item->object.object_identifier.get_type()))
					{
						item_multiplayer_type = weapon_get_multiplayer_type(object_iterator.get_index());
						item_is_usable = weapon_can_be_fired(object_iterator.get_index());
					}

					if (item_multiplayer_type == _weapon_multiplayer_type_none)
					{
						if (item->object.multiplayer_spawn_monitor_index != NONE && !item->item.flags.test(_item_ever_in_unit_inventory_bit) && item_is_usable)
						{
						}
						else if (game_engine_nearby_player_running_towards_object(object_iterator.get_index()) && item_is_usable)
						{
						}
						else if (item->item.flags.test(_item_in_unit_inventory_bit))
						{
						}
						else if (game_ticks_to_seconds((real)(current_time - item->item.last_relevant_time)) < k_item_garbage_collection_seconds[speed])
						{
						}
						else
						{
							should_delete = true;
						}
					}
					else
					{
						if (!current_game_engine()->should_purge_multiplayer_item(object_iterator.get_index()))
						{
						}
						else if (game_engine_nearby_player_running_towards_object(object_iterator.get_index()))
						{
						}
						else
						{
							should_delete = true;
						}
					}
				}
				else if (TEST_FLAG(_object_mask_biped, object_type))
				{
					unit_datum *unit = (unit_datum *)object;

					if (!unit->object.damage_flags.test(_object_dead_bit))
					{
					}
					else if (game_ticks_to_seconds((real)(current_time - unit->object.last_motion_time)) < k_dead_biped_garbage_collection_rest_seconds[speed] &&
						game_ticks_to_seconds((real)(current_time - unit->unit.time_of_death)) < k_dead_biped_garbage_collection_seconds[speed])
					{
					}
					else
					{
						should_delete = true;
					}
				}
				else if (TEST_FLAG(_object_mask_crate, object_type) || TEST_FLAG(_object_mask_vehicle, object_type))
				{
					if (!object->object.flags.test(_object_garbage_bit))
					{
					}
					else if (current_time < object->object.recycling_time)
					{
					}
					else if (game_ticks_to_seconds((real)(current_time - object->object.last_motion_time)) < k_vehicle_garbage_collection_rest_seconds[speed] &&
						game_ticks_to_seconds((real)(current_time - object->object.recycling_time)) < k_vehicle_garbage_collection_seconds[speed])
					{
					}
					else
					{
						should_delete = true;
					}
				}
				else
				{
					match_unreachable(THIS_FILE, 2456);
				}

				if (should_delete)
				{
					object_set_at_rest(object_iterator.get_index(), false);
					object_delete(object_iterator.get_index());
				}
			}
		}
	}
}

bool game_engine_allows_weapons_disabling_vehicle_usage(void)
{
	bool result = false;

	if (current_game_variant()->game_engine_index == _game_engine_type_ctf || current_game_variant()->game_engine_index == _game_engine_type_assault)
	{
		result = !TEST_FLAG(current_game_variant()->game_engine_variant.ctf.flags, _ctf_variant_driving_gunning_with_flag_bit);
	}
	else if (current_game_variant()->game_engine_index == _game_engine_type_oddball)
	{
		result = !TEST_FLAG(current_game_variant()->game_engine_variant.oddball.flags, _oddball_variant_driving_gunning_with_ball_bit);
	}

	return result;
}

bool game_engine_disables_must_be_readied_bit(void)
{
	return !game_engine_allows_weapons_disabling_vehicle_usage();
}

bool game_engine_player_has_infinite_ammo(long player_index)
{
	bool has_infinite_ammo = false;

	if (current_game_engine() &&
		current_game_variant()->game_engine_index == _game_engine_type_juggernaut &&
#ifndef TAG_BUILD
		player_is_juggernaut(player_index) &&
#endif
		TEST_FLAG(current_game_variant()->game_engine_variant.juggernaut.flags, _juggernaut_variant_infinite_ammo_bit))
	{
		has_infinite_ammo = true;
	}

	return has_infinite_ammo;
}

void game_engine_garbage_collect_for_round_switch(void)
{
	bool reset_all_persistent_state = false;

	if (current_game_variant()->game_engine_flags.test(_game_engine_rounds_reset_map_bit))
	{
		reset_all_persistent_state = true;
	}

	if (!game_is_predicted())
	{
		{
			c_player_with_unit_iterator player_iterator;
			player_iterator.begin();
			while (player_iterator.next())
			{
				player_datum *player = player_iterator.get_datum();

				object_delete_immediately(player->unit_index);
				match_assert(THIS_FILE, 2536, player->unit_index==NONE);
			}
		}

		{
			c_object_iterator<object_datum> object_iterator;
			unsigned long object_mask = _object_mask_all;
			if (!reset_all_persistent_state)
			{
				object_mask &= ~(FLAG(_object_type_scenery) | _object_mask_device | FLAG(_object_type_sound_scenery));
			}

			object_iterator.begin(object_mask, 0);
			while (object_iterator.next())
			{
				long ultimate_parent_index = object_get_ultimate_parent(object_iterator.get_index());
				object_datum *object = object_iterator.get_datum();
				bool should_delete = true;
				e_object_type object_type = object->object.object_identifier.get_type();

				if (object->object.multiplayer_spawn_monitor_index != NONE || object_get(ultimate_parent_index)->object.multiplayer_spawn_monitor_index != NONE)
				{
					should_delete = reset_all_persistent_state;
				}
				else
				{
					switch (object_type)
					{
					case _object_type_weapon:
						should_delete = weapon_get_multiplayer_type(object_iterator.get_index()) == _weapon_multiplayer_type_none;
						break;
					case _object_type_crate:
						should_delete = reset_all_persistent_state || object->object.flags.test(_object_garbage_bit);
						break;
					}
				}

				if (should_delete)
				{
					object_delete_immediately(object_iterator.get_index());
				}
			}
		}
	}
	else if (game_is_predicted() && reset_all_persistent_state)
	{
		c_object_iterator<object_datum> object_iterator;
		unsigned long object_mask = _object_mask_all;
		object_iterator.begin(object_mask, 0);
		while (object_iterator.next())
		{
			object_datum *object = object_iterator.get_datum();

			if (object->object.parent_object_index == NONE && object->object.simulation_entity_index == NONE)
			{
				object_delete_immediately(object_iterator.get_index());
			}
		}
	}

	if (reset_all_persistent_state)
	{
		decals_reset();
		breakable_surfaces_reset();
		contrails_reset();
		effects_reset();
		device_groups_reset();
		lights_delete_all();
		game_sound_reset_at_round_finish();
		game_create_objects();
		object_placement_create_bsp_objects();
	}
}

long game_engine_get_type(void)
{
	long type = NONE;

	if (game_engine_running())
	{
		type = current_game_engine()->get_type();
	}

	return type;
}

long match_game_type(long game_engine_type, long game_type_count, short const *game_type)
{
	long matched_game_type_index = NONE;
	long game_type_index;

	if (game_engine_running())
	{
		for (game_type_index = 0; game_type_index < game_type_count; game_type_index++)
		{
			bool this_game_type_is_valid = game_type[game_type_index] == game_engine_type;

			if ((game_engine_type == _game_engine_type_assault || game_engine_type == _game_engine_type_ctf) &&
				(game_type[game_type_index] == _game_engine_type_assault || game_type[game_type_index] == _game_engine_type_ctf))
			{
				this_game_type_is_valid = true;
			}

			if (game_type[game_type_index] == _game_engine_all)
			{
				this_game_type_is_valid |= true;
			}
			else if (game_type[game_type_index] == _game_engine_all_non_team)
			{
				this_game_type_is_valid |= game_engine_type != _game_engine_type_ctf && game_engine_type != _game_engine_type_assault;
			}
			else if (game_type[game_type_index] == _game_engine_all_normal)
			{
				this_game_type_is_valid |= game_engine_type != _game_engine_type_ctf && game_engine_type != _game_engine_type_assault;
			}

			if (this_game_type_is_valid)
			{
				matched_game_type_index = game_type_index;
				break;
			}
		}
	}
	else
	{
		for (game_type_index = 0; game_type_index < game_type_count; game_type_index++)
		{
			if (game_type[game_type_index] == _game_engine_type_none)
			{
				matched_game_type_index = game_type_index;
				break;
			}
		}
	}

	return matched_game_type_index;
}

long c_candy_monitor_manager::get_remapped_light_land_vehicle_from_setting_index(long definition_index, char setting_index, string_id *variant_name)
{
	long remapped_vehicle_index = definition_index;
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2706, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

	switch (setting_index)
	{
	case _game_variant_light_land_vehicle_map_default:
		break;
	case _game_variant_light_land_vehicle_warthog:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2714, runtime_data)->vehicles, _vehicle_list_warthog, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_light_land_vehicle_gauss_warthog:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2719, runtime_data)->vehicles, _vehicle_list_warthog, tag_reference)->index;
		*variant_name = _string_id_gauss;
		break;
	case _game_variant_light_land_vehicle_ghost:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2724, runtime_data)->vehicles, _vehicle_list_ghost, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_light_land_vehicle_unused4:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2729, runtime_data)->vehicles, _vehicle_list_unused6, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_light_land_vehicle_spectre:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2734, runtime_data)->vehicles, _vehicle_list_spectre, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_light_land_vehicle_random:
		do
		{
			remapped_vehicle_index = get_remapped_light_land_vehicle_from_setting_index(definition_index, (char)_random_range(get_random_seed_address(), "random land vehicle", THIS_FILE, 2741, _game_variant_light_land_vehicle_warthog, _game_variant_light_land_vehicle_random), variant_name);
		}
		while (remapped_vehicle_index == NONE);
		break;
	case _game_variant_light_land_vehicle_none:
		remapped_vehicle_index = NONE;
		break;
	}

	return remapped_vehicle_index;
}

long c_candy_monitor_manager::get_remapped_heavy_land_vehicle_from_setting_index(long definition_index, char setting_index, string_id *variant_name)
{
	long remapped_vehicle_index = definition_index;
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2761, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

	switch (setting_index)
	{
	case _game_variant_heavy_land_vehicle_map_default:
		break;
	case _game_variant_heavy_land_vehicle_scorpion:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2769, runtime_data)->vehicles, _vehicle_list_scorpion, tag_reference)->index;
		*variant_name = _string_id_multiplayer;
		break;
	case _game_variant_heavy_land_vehicle_wraith:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2774, runtime_data)->vehicles, _vehicle_list_wraith, tag_reference)->index;
		*variant_name = _string_id_multiplayer;
		break;
	case _game_variant_heavy_land_vehicle_random:
		do
		{
			remapped_vehicle_index = get_remapped_heavy_land_vehicle_from_setting_index(definition_index, (char)_random_range(get_random_seed_address(), "random heavy land vehicle", THIS_FILE, 2781, _game_variant_heavy_land_vehicle_scorpion, _game_variant_heavy_land_vehicle_random), variant_name);
		}
		while (remapped_vehicle_index == NONE);
		break;
	case _game_variant_heavy_land_vehicle_none:
		remapped_vehicle_index = NONE;
		break;
	}

	return remapped_vehicle_index;
}

long c_candy_monitor_manager::get_remapped_flying_vehicle_from_setting_index(long definition_index, char setting_index, string_id *variant_name)
{
	long remapped_vehicle_index = definition_index;
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2801, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

	switch (setting_index)
	{
	case _game_variant_flying_vehicle_map_default:
		break;
	case _game_variant_flying_vehicle_on:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2810, runtime_data)->vehicles, _vehicle_list_banshee, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_flying_vehicle_unused2:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2815, runtime_data)->vehicles, _vehicle_list_banshee, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_flying_vehicle_random:
		do
		{
			remapped_vehicle_index = get_remapped_flying_vehicle_from_setting_index(definition_index, (char)_random_range(get_random_seed_address(), "random flying vehicle", THIS_FILE, 2822, _game_variant_flying_vehicle_on, _game_variant_flying_vehicle_random), variant_name);
		}
		while (remapped_vehicle_index == NONE);
		break;
	case _game_variant_flying_vehicle_none:
		remapped_vehicle_index = NONE;
		break;
	}

	return remapped_vehicle_index;
}

long c_candy_monitor_manager::get_remapped_turret_vehicle_from_setting_index(long definition_index, char setting_index, string_id *variant_name)
{
	long remapped_vehicle_index = definition_index;
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2842, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

	switch (setting_index)
	{
	case _game_variant_turret_vehicle_map_default:
		break;
	case _game_variant_turret_vehicle_machine_gun:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2850, runtime_data)->vehicles, _vehicle_list_machine_gun_turret, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_turret_vehicle_unused2:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2855, runtime_data)->vehicles, _vehicle_list_unused9, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_turret_vehicle_unused3:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2860, runtime_data)->vehicles, _vehicle_list_unused8, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_turret_vehicle_needler_turret:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2865, runtime_data)->vehicles, _vehicle_list_needler_turret, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_turret_vehicle_random:
		do
		{
			remapped_vehicle_index = get_remapped_turret_vehicle_from_setting_index(definition_index, (char)_random_range(get_random_seed_address(), "random turret vehicle", THIS_FILE, 2872, _game_variant_turret_vehicle_machine_gun, _game_variant_turret_vehicle_random), variant_name);
		}
		while (remapped_vehicle_index == NONE);
		break;
	case _game_variant_turret_vehicle_none:
		remapped_vehicle_index = NONE;
		break;
	}

	return remapped_vehicle_index;
}

long c_candy_monitor_manager::remap_vehicle_definition_by_classification(long definition_index, char classification, string_id *variant_name)
{
	long remapped_definition_index = definition_index;

	switch (classification)
	{
	case _netgame_equipment_classification_primary_light_land_vehicle:
		remapped_definition_index = get_remapped_light_land_vehicle_from_setting_index(definition_index, current_game_variant()->primary_light_land_vehicle, variant_name);
		break;
	case _netgame_equipment_classification_secondary_light_land_vehicle:
		remapped_definition_index = get_remapped_light_land_vehicle_from_setting_index(definition_index, current_game_variant()->secondary_light_land_vehicle, variant_name);
		break;
	case _netgame_equipment_classification_primary_heavy_land_vehicle:
		remapped_definition_index = get_remapped_heavy_land_vehicle_from_setting_index(definition_index, current_game_variant()->primary_heavy_land_vehicle, variant_name);
		break;
	case _netgame_equipment_classification_primary_flying_vehicle:
		remapped_definition_index = get_remapped_flying_vehicle_from_setting_index(definition_index, current_game_variant()->primary_flying_vehicle, variant_name);
		break;
	case _netgame_equipment_classification_secondary_heavy_land_vehicle:
		remapped_definition_index = get_remapped_heavy_land_vehicle_from_setting_index(definition_index, current_game_variant()->secondary_heavy_land_vehicle, variant_name);
		break;
	case _netgame_equipment_classification_primary_turret_vehicle:
		remapped_definition_index = get_remapped_turret_vehicle_from_setting_index(definition_index, current_game_variant()->primary_turret_vehicle, variant_name);
		break;
	case _netgame_equipment_classification_secondary_turret_vehicle:
		remapped_definition_index = get_remapped_turret_vehicle_from_setting_index(definition_index, current_game_variant()->secondary_turret_vehicle, variant_name);
		break;
	default:
		match_unreachable(THIS_FILE, 2922);
		break;
	}

	return remapped_definition_index;
}

long c_candy_monitor_manager::remap_equipment_definition_index(long definition_index)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2934, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
	long remapped_equipment_definition_index = definition_index;

	if (definition_index == TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2937, runtime_data)->grenades, _unit_grenade_human_fragmentation, tag_reference)->index &&
		!current_game_variant()->game_engine_flags.test(_game_engine_grenades_on_map_bit))
	{
		remapped_equipment_definition_index = NONE;
	}
	else if (definition_index == TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2942, runtime_data)->grenades, _unit_grenade_covenant_plasma, tag_reference)->index &&
		!current_game_variant()->game_engine_flags.test(_game_engine_grenades_on_map_bit))
	{
		remapped_equipment_definition_index = NONE;
	}
	else if (definition_index == TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2947, runtime_data)->powerups, _powerup_list_active_camouflage, tag_reference)->index &&
		!current_game_variant()->game_engine_flags.test(_game_engine_active_camo_on_map_bit))
	{
		remapped_equipment_definition_index = NONE;
	}
	else if (definition_index == TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2952, runtime_data)->powerups, _powerup_list_overshield, tag_reference)->index &&
		(!current_game_variant()->game_engine_flags.test(_game_engine_overshields_on_map_bit) || current_game_variant()->shield_setting == _game_variant_shield_setting_no_shields))
	{
		remapped_equipment_definition_index = NONE;
	}

	return remapped_equipment_definition_index;
}

long c_candy_monitor_manager::remap_weapon_definition_index(long definition_index)
{
	long remapped_weapon_index = definition_index;
	long list_index = weapon_definition_index_to_list_index(definition_index);

	if (list_index != NONE)
	{
		long weapon_set = current_game_variant()->weapon_set;

		if (weapon_set == _game_variant_weapon_set_random_set)
		{
			long random_weapon_set_count = _game_variant_weapon_set_random_set - _game_variant_weapon_set_rockets;
			unsigned __int64 game_instance_high = game_options_get()->game_instance >> 32;
			unsigned __int64 game_instance_folded = (game_options_get()->game_instance ^ game_instance_high) & 0xffffffff;
			unsigned long seed = (unsigned long)game_instance_folded;

			weapon_set = _random(&seed, NULL, THIS_FILE, 2979) % random_weapon_set_count + _game_variant_weapon_set_rockets;
		}

		switch (weapon_set)
		{
		case _game_variant_weapon_set_map_default:
			break;
		case _game_variant_weapon_set_none:
			list_index = NONE;
			break;
		case _game_variant_weapon_set_rockets:
			list_index = _weapon_list_rocket_launcher;
			break;
		case _game_variant_weapon_set_shotguns:
			list_index = _weapon_list_shotgun;
			break;
		case _game_variant_weapon_set_swords:
			list_index = _weapon_list_energy_sword;
			break;
		case _game_variant_weapon_set_brute_shots:
			list_index = _weapon_list_brute_shot;
			break;
		case _game_variant_weapon_set_halo_classic:
			switch (list_index)
			{
			case _weapon_list_smg:
				list_index = _weapon_list_magnum;
				break;
			case _weapon_list_brute_plasma_rifle:
				list_index = _weapon_list_plasma_rifle;
				break;
			case _weapon_list_carbine:
				list_index = _weapon_list_battle_rifle;
				break;
			case _weapon_list_disintegrator:
				list_index = _weapon_list_shotgun;
				break;
			case _weapon_list_brute_shot:
				list_index = _weapon_list_rocket_launcher;
				break;
			case _weapon_list_beam_rifle:
				list_index = _weapon_list_sniper_rifle;
				break;
			case _weapon_list_energy_sword:
				list_index = _weapon_list_shotgun;
				break;
			case _weapon_list_fuel_rod_gun:
				list_index = _weapon_list_rocket_launcher;
				break;
			case _weapon_list_sentinel_beam:
				list_index = _weapon_list_plasma_rifle;
				break;
			}
			break;
		case _game_variant_weapon_set_new_classic:
			switch (list_index)
			{
			case _weapon_list_magnum:
			case _weapon_list_plasma_pistol:
			case _weapon_list_needler:
				list_index = _weapon_list_smg;
				break;
			case _weapon_list_shotgun:
				list_index = _weapon_list_energy_sword;
				break;
			case _weapon_list_battle_rifle:
			case _weapon_list_plasma_rifle:
			case _weapon_list_brute_plasma_rifle:
				list_index = _weapon_list_carbine;
				break;
			case _weapon_list_sniper_rifle:
				list_index = _weapon_list_beam_rifle;
				break;
			case _weapon_list_rocket_launcher:
				list_index = _weapon_list_brute_shot;
				break;
			}
			break;
		case _game_variant_weapon_set_heavy_weapons:
			switch (list_index)
			{
			case _weapon_list_magnum:
			case _weapon_list_smg:
			case _weapon_list_shotgun:
			case _weapon_list_battle_rifle:
			case _weapon_list_needler:
			case _weapon_list_beam_rifle:
				list_index = _weapon_list_rocket_launcher;
				break;
			case _weapon_list_sniper_rifle:
			case _weapon_list_plasma_pistol:
			case _weapon_list_plasma_rifle:
			case _weapon_list_brute_plasma_rifle:
			case _weapon_list_carbine:
			case _weapon_list_disintegrator:
			case _weapon_list_energy_sword:
			case _weapon_list_sentinel_beam:
				list_index = _weapon_list_brute_shot;
				break;
			}
			break;
		case _game_variant_weapon_set_all_duals:
			switch (list_index)
			{
			case _weapon_list_shotgun:
				list_index = _weapon_list_magnum;
				break;
			case _weapon_list_battle_rifle:
				list_index = _weapon_list_smg;
				break;
			case _weapon_list_sniper_rifle:
				list_index = _weapon_list_magnum;
				break;
			case _weapon_list_rocket_launcher:
				list_index = _weapon_list_needler;
				break;
			case _weapon_list_carbine:
				list_index = _weapon_list_plasma_rifle;
				break;
			case _weapon_list_disintegrator:
				list_index = _weapon_list_plasma_pistol;
				break;
			case _weapon_list_brute_shot:
				list_index = _weapon_list_needler;
				break;
			case _weapon_list_beam_rifle:
				list_index = _weapon_list_brute_plasma_rifle;
				break;
			case _weapon_list_energy_sword:
				list_index = _weapon_list_plasma_pistol;
				break;
			case _weapon_list_fuel_rod_gun:
				list_index = _weapon_list_plasma_pistol;
				break;
			case _weapon_list_sentinel_beam:
				list_index = _weapon_list_plasma_rifle;
				break;
			}
			break;
		case _game_variant_weapon_set_no_duals:
			switch (list_index)
			{
			case _weapon_list_magnum:
				list_index = _weapon_list_battle_rifle;
				break;
			case _weapon_list_smg:
				list_index = _weapon_list_battle_rifle;
				break;
			case _weapon_list_plasma_pistol:
				list_index = _weapon_list_shotgun;
				break;
			case _weapon_list_plasma_rifle:
				list_index = _weapon_list_carbine;
				break;
			case _weapon_list_brute_plasma_rifle:
				list_index = _weapon_list_carbine;
				break;
			case _weapon_list_needler:
				list_index = _weapon_list_carbine;
				break;
			}
			break;
		case _game_variant_weapon_set_rifles:
			switch (list_index)
			{
			case _weapon_list_magnum:
			case _weapon_list_smg:
			case _weapon_list_shotgun:
			case _weapon_list_battle_rifle:
			case _weapon_list_rocket_launcher:
				list_index = _weapon_list_battle_rifle;
				break;
			case _weapon_list_plasma_pistol:
			case _weapon_list_plasma_rifle:
			case _weapon_list_brute_plasma_rifle:
			case _weapon_list_needler:
			case _weapon_list_carbine:
			case _weapon_list_disintegrator:
			case _weapon_list_brute_shot:
			case _weapon_list_energy_sword:
			case _weapon_list_fuel_rod_gun:
				list_index = _weapon_list_carbine;
				break;
			}
			break;
		case _game_variant_weapon_set_sniping:
			switch (list_index)
			{
			case _weapon_list_magnum:
			case _weapon_list_smg:
			case _weapon_list_shotgun:
			case _weapon_list_battle_rifle:
			case _weapon_list_sniper_rifle:
			case _weapon_list_rocket_launcher:
				list_index = _weapon_list_sniper_rifle;
				break;
			case _weapon_list_plasma_pistol:
			case _weapon_list_plasma_rifle:
			case _weapon_list_brute_plasma_rifle:
			case _weapon_list_needler:
			case _weapon_list_carbine:
			case _weapon_list_disintegrator:
			case _weapon_list_brute_shot:
			case _weapon_list_beam_rifle:
			case _weapon_list_energy_sword:
			case _weapon_list_fuel_rod_gun:
			case _weapon_list_sentinel_beam:
				list_index = _weapon_list_beam_rifle;
				break;
			}
			break;
		case _game_variant_weapon_set_no_sniping:
			switch (list_index)
			{
			case _weapon_list_sniper_rifle:
				list_index = _weapon_list_battle_rifle;
				break;
			case _weapon_list_beam_rifle:
				list_index = _weapon_list_carbine;
				break;
			}
			break;
		case _game_variant_weapon_set_pistols:
			switch (list_index)
			{
			case _weapon_list_magnum:
			case _weapon_list_smg:
			case _weapon_list_shotgun:
			case _weapon_list_battle_rifle:
			case _weapon_list_sniper_rifle:
			case _weapon_list_rocket_launcher:
				list_index = _weapon_list_magnum;
				break;
			case _weapon_list_plasma_pistol:
			case _weapon_list_plasma_rifle:
			case _weapon_list_brute_plasma_rifle:
			case _weapon_list_needler:
			case _weapon_list_carbine:
			case _weapon_list_disintegrator:
			case _weapon_list_brute_shot:
			case _weapon_list_beam_rifle:
			case _weapon_list_energy_sword:
			case _weapon_list_fuel_rod_gun:
			case _weapon_list_sentinel_beam:
				list_index = _weapon_list_plasma_pistol;
				break;
			}
			break;
		case _game_variant_weapon_set_plasma:
			switch (list_index)
			{
			case _weapon_list_magnum:
				list_index = _weapon_list_plasma_pistol;
				break;
			case _weapon_list_smg:
				list_index = _weapon_list_plasma_rifle;
				break;
			case _weapon_list_shotgun:
				list_index = _weapon_list_plasma_rifle;
				break;
			case _weapon_list_battle_rifle:
				list_index = _weapon_list_plasma_rifle;
				break;
			case _weapon_list_sniper_rifle:
				list_index = _weapon_list_brute_plasma_rifle;
				break;
			case _weapon_list_rocket_launcher:
				list_index = _weapon_list_brute_plasma_rifle;
				break;
			case _weapon_list_needler:
				list_index = _weapon_list_plasma_rifle;
				break;
			case _weapon_list_carbine:
				list_index = _weapon_list_plasma_rifle;
				break;
			case _weapon_list_disintegrator:
				list_index = _weapon_list_plasma_rifle;
				break;
			case _weapon_list_brute_shot:
				list_index = _weapon_list_brute_plasma_rifle;
				break;
			case _weapon_list_beam_rifle:
				list_index = _weapon_list_plasma_rifle;
				break;
			case _weapon_list_energy_sword:
				list_index = _weapon_list_brute_plasma_rifle;
				break;
			case _weapon_list_fuel_rod_gun:
				list_index = _weapon_list_brute_plasma_rifle;
				break;
			case _weapon_list_sentinel_beam:
				list_index = _weapon_list_plasma_rifle;
				break;
			}
			break;
		case _game_variant_weapon_set_human:
			switch (list_index)
			{
			case _weapon_list_plasma_pistol:
				list_index = _weapon_list_magnum;
				break;
			case _weapon_list_plasma_rifle:
				list_index = _weapon_list_battle_rifle;
				break;
			case _weapon_list_brute_plasma_rifle:
				list_index = _weapon_list_battle_rifle;
				break;
			case _weapon_list_needler:
				list_index = _weapon_list_smg;
				break;
			case _weapon_list_carbine:
				list_index = _weapon_list_battle_rifle;
				break;
			case _weapon_list_disintegrator:
				list_index = _weapon_list_smg;
				break;
			case _weapon_list_brute_shot:
				list_index = _weapon_list_rocket_launcher;
				break;
			case _weapon_list_beam_rifle:
				list_index = _weapon_list_sniper_rifle;
				break;
			case _weapon_list_energy_sword:
				list_index = _weapon_list_shotgun;
				break;
			case _weapon_list_fuel_rod_gun:
				list_index = _weapon_list_rocket_launcher;
				break;
			case _weapon_list_sentinel_beam:
				list_index = _weapon_list_battle_rifle;
				break;
			}
			break;
		case _game_variant_weapon_set_covenant:
			switch (list_index)
			{
			case _weapon_list_magnum:
				list_index = _weapon_list_plasma_pistol;
				break;
			case _weapon_list_smg:
				list_index = _weapon_list_needler;
				break;
			case _weapon_list_shotgun:
				list_index = _weapon_list_needler;
				break;
			case _weapon_list_battle_rifle:
				list_index = _weapon_list_carbine;
				break;
			case _weapon_list_sniper_rifle:
				list_index = _weapon_list_beam_rifle;
				break;
			case _weapon_list_rocket_launcher:
				list_index = _weapon_list_brute_shot;
				break;
			case _weapon_list_sentinel_beam:
				list_index = _weapon_list_plasma_rifle;
				break;
			}
			break;
		case _game_variant_weapon_set_unused18:
			switch (list_index)
			{
			case _weapon_list_magnum:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_smg:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_shotgun:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_battle_rifle:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_sniper_rifle:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_rocket_launcher:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_plasma_pistol:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_plasma_rifle:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_brute_plasma_rifle:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_needler:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_carbine:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_disintegrator:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_brute_shot:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_beam_rifle:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_energy_sword:
				list_index = _weapon_list_sentinel_beam;
				break;
			case _weapon_list_fuel_rod_gun:
				list_index = _weapon_list_sentinel_beam;
				break;
			}
			break;
		}

		remapped_weapon_index = list_index_to_weapon_definition_index(list_index);
	}

	return remapped_weapon_index;
}

void c_candy_monitor_manager::create_object(long monitor_index)
{
	scenario *scenario = global_scenario_get();
	scenario_netgame_equipment *netgame_equipment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3277, scenario)->netgame_equipment, monitor_index, scenario_netgame_equipment);
	s_candy_monitor *monitor = &m_candy_monitors[monitor_index];
	long original_definition_index = NONE;
	long object_definition_index = NONE;
	string_id variant_name = _string_id_empty_string;

	match_assert(THIS_FILE, 3284, netgame_equipment);

	if (netgame_equipment->item_vehicle_collection.index != NONE)
	{
		switch (netgame_equipment->item_vehicle_collection.group_tag)
		{
		case ITEM_COLLECTION_DEFINITION_TAG:
			original_definition_index = random_item(netgame_equipment->item_vehicle_collection.index, &variant_name);
			break;
		case VEHICLE_COLLECTION_DEFINITION_TAG:
			original_definition_index = random_vehicle(netgame_equipment->item_vehicle_collection.index, &variant_name);
			break;
		}
	}

	if (netgame_equipment->classification >= _netgame_equipment_classification_primary_light_land_vehicle && netgame_equipment->classification <= _netgame_equipment_classification_secondary_turret_vehicle)
	{
		object_definition_index = remap_vehicle_definition_by_classification(original_definition_index, netgame_equipment->classification, &variant_name);
	}
	else if (netgame_equipment->classification == _netgame_equipment_classification_grenade || netgame_equipment->classification == _netgame_equipment_classification_powerup)
	{
		object_definition_index = remap_equipment_definition_index(original_definition_index);
	}
	else if (netgame_equipment->classification == _netgame_equipment_classification_weapon)
	{
		object_definition_index = remap_weapon_definition_index(original_definition_index);
	}
	else
	{
		object_definition_index = original_definition_index;
	}

	if (object_definition_index != NONE)
	{
		object_placement_data placement_data;

		object_placement_data_new(&placement_data, object_definition_index, NONE, NULL);
		placement_data.variant_name = variant_name;
		placement_data.position = netgame_equipment->position;
		vectors3d_from_euler_angles3d(&placement_data.forward, &placement_data.up, &netgame_equipment->orientation);

		if (monitor->spawned_object_index != NONE)
		{
			detach_object(monitor_index, monitor->spawned_object_index);
		}

		monitor->spawned_object_index = object_new(&placement_data);
		monitor->respawn_seconds = 0;
		monitor->abandoned_seconds = 0;

		if (monitor->spawned_object_index != NONE)
		{
			object_datum *spawned_object = object_get(monitor->spawned_object_index);

			spawned_object->object.multiplayer_spawn_monitor_index = monitor_index;
			if (TEST_FLAG(netgame_equipment->flags, _netgame_equipment_levitate_bit) && object_definition_index == original_definition_index)
			{
				object_set_at_rest(monitor->spawned_object_index, true);
			}
			simulation_action_object_create(monitor->spawned_object_index);
		}
	}
}

long c_candy_monitor_manager::get_spawn_time_in_seconds(long monitor_index)
{
	scenario *scenario = global_scenario_get();
	scenario_netgame_equipment *equipment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3364, scenario)->netgame_equipment, monitor_index, scenario_netgame_equipment);
	real respawn_time = k_default_spawn_time;

	match_assert(THIS_FILE, 3368, !game_is_predicted());

	if (equipment->spawn_time != 0)
	{
		respawn_time = (real)equipment->spawn_time;
	}
	else
	{
		switch (equipment->item_vehicle_collection.group_tag)
		{
		case ITEM_COLLECTION_DEFINITION_TAG:
			if (equipment->item_vehicle_collection.index != NONE)
			{
				item_collection_definition *item_collection = (item_collection_definition *)tag_get(ITEM_COLLECTION_DEFINITION_TAG, equipment->item_vehicle_collection.index);
				if (item_collection->spawn_time != 0)
				{
					respawn_time = (real)item_collection->spawn_time;
				}
			}
			break;
		case VEHICLE_COLLECTION_DEFINITION_TAG:
			if (equipment->item_vehicle_collection.index != NONE)
			{
				vehicle_collection_definition *vehicle_collection = (vehicle_collection_definition *)tag_get(VEHICLE_COLLECTION_DEFINITION_TAG, equipment->item_vehicle_collection.index);
				if (vehicle_collection->spawn_time != 0)
				{
					respawn_time = (real)vehicle_collection->spawn_time;
				}
			}
			break;
		}
	}

	return real_to_long_round(respawn_time);
}

void c_candy_monitor_manager::initialize_for_new_map()
{
	if (!game_is_predicted())
	{
		scenario *scenario = global_scenario_get();
		short monitor_index;

		csmemset(&m_candy_monitors[0], 0, sizeof(m_candy_monitors));
		for (monitor_index = 0; monitor_index < scenario->netgame_equipment.count; monitor_index++)
		{
			m_candy_monitors[monitor_index].spawned_object_index = NONE;
		}
	}
}

void c_candy_monitor_manager::initialize_for_new_round()
{
	if (!game_is_predicted())
	{
		scenario *scenario = global_scenario_get();

		if (current_game_variant()->game_engine_flags.test(_game_engine_rounds_reset_map_bit) || game_engine_globals->round_index == 0)
		{
			for (short monitor_index = 0; monitor_index < scenario->netgame_equipment.count; monitor_index++)
			{
				s_candy_monitor *monitor = &m_candy_monitors[monitor_index];

				if (monitor->spawned_object_index != NONE)
				{
					object_delete(monitor->spawned_object_index);
					monitor->spawned_object_index = NONE;
				}
				monitor->respawn_seconds = 1;
				monitor->abandoned_seconds = 0;
			}
		}
	}
}

void c_candy_monitor_manager::promote_to_simulation_authority()
{
	scenario *scenario = global_scenario_get();
	c_object_iterator<object_datum> candy_iterator;

	match_assert(THIS_FILE, 3470, !game_is_predicted());

	initialize_for_new_map();
	candy_iterator.begin(_object_mask_vehicle | _object_mask_item, 0);
	while (candy_iterator.next())
	{
		object_datum *object = candy_iterator.get_datum();
		long monitor_index = object->object.multiplayer_spawn_monitor_index;

		if (monitor_index >= 0 && monitor_index < scenario->netgame_equipment.count)
		{
			s_candy_monitor *monitor = &m_candy_monitors[monitor_index];

			if (monitor->spawned_object_index != NONE)
			{
				detach_object(monitor_index, monitor->spawned_object_index);
			}
			monitor->respawn_seconds = 0;
			monitor->spawned_object_index = candy_iterator.get_index();
		}
		else
		{
			object->object.multiplayer_spawn_monitor_index = NONE;
		}
	}
}

void c_candy_monitor_manager::update()
{
	if (!game_is_predicted())
	{
		s_game_globals *game_globals = scenario_get_game_globals();
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
		s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3514, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
		s_multiplayer_constants *multiplayer_constants = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3515, runtime_data)->multiplayer_constants, 0, s_multiplayer_constants);
		scenario *scenario = global_scenario_get();
		short netgame_equipment_index;
		long tick_count = game_tick_rate();

		for (netgame_equipment_index = 0; netgame_equipment_index < scenario->netgame_equipment.count; netgame_equipment_index++)
		{
			scenario_netgame_equipment *equipment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3522, scenario)->netgame_equipment, netgame_equipment_index, scenario_netgame_equipment);

			if (netgame_equipment_index % tick_count == game_time_get() % tick_count &&
				match_game_type(game_engine_get_type(), NUMBEROF(equipment->game_types), equipment->game_types) != NONE)
			{
				s_candy_monitor *monitor = &m_candy_monitors[netgame_equipment_index];
				object_datum *spawned_object = NULL;

				if (monitor->spawned_object_index != NONE)
				{
					spawned_object = object_get(monitor->spawned_object_index);
					match_assert(THIS_FILE, 3534, spawned_object->object.multiplayer_spawn_monitor_index==netgame_equipment_index);
				}

				if (monitor->spawned_object_index != NONE &&
					spawned_object->object.object_identifier.get_type() == _object_type_vehicle &&
					equipment->respawn_on_empty_time != 0 &&
					current_game_variant()->vehicle_respawn_setting != _game_variant_respawn_setting_no_respawn)
				{
					if (!game_engine_vehicle_has_passengers(monitor->spawned_object_index) &&
						distance_squared3d(&spawned_object->object.bounding_sphere_center, &equipment->position) > 100.0f &&
						!game_engine_player_is_nearby(&spawned_object->object.bounding_sphere_center, multiplayer_constants->vehicle_nearby_player_distance))
					{
						monitor->abandoned_seconds++;
					}
					else
					{
						monitor->abandoned_seconds = 0;
					}

					if (monitor->abandoned_seconds > equipment->respawn_on_empty_time)
					{
						monitor->respawn_seconds = 1;
					}
				}

				if (monitor->respawn_seconds == 0)
				{
					bool respawn = false;

					if (monitor->spawned_object_index == NONE)
					{
						respawn = true;
					}
					else
					{
						switch (equipment->respawn_timer_starts)
						{
						case _respawn_timer_starts_on_pick_up:
							if (TEST_FLAG(_object_mask_item, spawned_object->object.object_identifier.get_type()) &&
								(((item_datum *)spawned_object)->item.flags.test(_item_in_unit_inventory_bit) || ((item_datum *)spawned_object)->item.flags.test(_item_hidden_in_unit_inventory_bit)))
							{
								respawn = true;
							}
							else if (distance_squared3d(&equipment->position, &spawned_object->object.bounding_sphere_center) > 1.0f)
							{
								respawn = true;
							}
							break;
						case _respawn_timer_starts_on_body_depletion:
							if (spawned_object->object.damage_flags.test(_object_dead_bit))
							{
								respawn = true;
							}
							break;
						}
					}

					if (respawn)
					{
						long spawn_time_in_seconds = get_spawn_time_in_seconds(netgame_equipment_index);

						if (equipment->classification == _netgame_equipment_classification_weapon)
						{
							switch (current_game_variant()->weapon_respawn_setting)
							{
							case _game_variant_respawn_setting_map_default:
								break;
							case _game_variant_respawn_setting_no_respawn:
								spawn_time_in_seconds = NONE;
								break;
							case _game_variant_respawn_setting_half:
								spawn_time_in_seconds >>= 1;
								break;
							case _game_variant_respawn_setting_double:
								spawn_time_in_seconds <<= 1;
								break;
							}
						}
						else if (equipment->classification >= _netgame_equipment_classification_primary_light_land_vehicle && equipment->classification <= _netgame_equipment_classification_secondary_turret_vehicle)
						{
							switch (current_game_variant()->vehicle_respawn_setting)
							{
							case _game_variant_respawn_setting_map_default:
								break;
							case _game_variant_respawn_setting_no_respawn:
								spawn_time_in_seconds = NONE;
								break;
							case _game_variant_respawn_setting_half:
								spawn_time_in_seconds >>= 1;
								break;
							case _game_variant_respawn_setting_double:
								spawn_time_in_seconds <<= 1;
								break;
							}
						}
						monitor->respawn_seconds = (short)spawn_time_in_seconds;
					}
				}

				if (monitor->respawn_seconds > 0 && --monitor->respawn_seconds == 0)
				{
					bool destroy = false;
					bool create = true;

					if (monitor->spawned_object_index != NONE && TEST_FLAG(equipment->flags, _netgame_equipment_destroy_existing_on_new_spawn_bit))
					{
						if (spawned_object->object.object_identifier.get_type() == _object_type_weapon)
						{
							item_datum *weapon = (item_datum *)spawned_object;

							if (weapon->item.flags.test(_item_in_unit_inventory_bit))
							{
								destroy = false;
							}
						}
						else if (spawned_object->object.object_identifier.get_type() == _object_type_vehicle &&
							(game_engine_vehicle_has_passengers(monitor->spawned_object_index) || game_engine_player_is_nearby(&spawned_object->object.bounding_sphere_center, multiplayer_constants->vehicle_nearby_player_distance)))
						{
							monitor->respawn_seconds = 1;
							destroy = false;
							create = false;
						}
						else
						{
							destroy = true;
						}
					}

					if (destroy)
					{
						object_destroy(monitor->spawned_object_index);
					}
					if (create)
					{
						create_object(netgame_equipment_index);
					}
				}
			}
		}
	}
}

static bool game_engine_vehicle_has_passengers(long vehicle_index)
{
	object_datum *vehicle = (object_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);
	vehicle_definition *vehicle_definition = (::vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
	long seat_index;

	match_assert(THIS_FILE, 1875, vehicle_definition);

	for (seat_index = 0; seat_index < vehicle_definition->unit.seats.count; seat_index++)
	{
		if (unit_seat_filled(vehicle_index, (short)seat_index))
		{
			break;
		}
	}

	return seat_index != vehicle_definition->unit.seats.count;
}

void c_candy_monitor_manager::detach_object(long monitor_index, long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 3723, object->object.multiplayer_spawn_monitor_index==monitor_index);

	if (game_is_predicted())
	{
	}
	else
	{
		scenario *scenario = global_scenario_get();

		match_assert(THIS_FILE, 3735, monitor_index>=0 && monitor_index<scenario->netgame_equipment.count);
		match_assert(THIS_FILE, 3738, m_candy_monitors[monitor_index].spawned_object_index==object_index);

		m_candy_monitors[monitor_index].spawned_object_index = NONE;
	}

	object->object.multiplayer_spawn_monitor_index = NONE;
}

bool c_candy_monitor_manager::object_is_monitored(long object_index)
{
	scenario *scenario = global_scenario_get();
	short monitor_index;
	bool monitored = false;

	match_assert(THIS_FILE, 3754, !game_is_predicted());

	for (monitor_index = 0; monitor_index < scenario->netgame_equipment.count; monitor_index++)
	{
		scenario_netgame_equipment *equipment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3758, scenario)->netgame_equipment, monitor_index, scenario_netgame_equipment);

		if (match_game_type(game_engine_get_type(), NUMBEROF(equipment->game_types), equipment->game_types) != NONE)
		{
			s_candy_monitor *monitor = &m_candy_monitors[monitor_index];

			if (monitor->spawned_object_index != NONE && monitor->spawned_object_index == object_index)
			{
				monitored = true;
				break;
			}
		}
	}

	return monitored;
}

long game_engine_get_spawn_monitor_count(void)
{
	scenario *scenario = global_scenario_get();

	return scenario->netgame_equipment.count;
}

void game_engine_spawn_monitor_detach(long monitor_index, long object_index)
{
	game_engine_globals->candy_monitor_manager.detach_object(monitor_index, object_index);
}

void game_engine_update_player_always_invis(long player_index)
{
	if (game_engine_running() && game_engine_test_trait(player_index, _game_trait_invisible))
	{
		player_datum *player = player_get(player_index);
		if (player->unit_index != NONE)
		{
			player_handle_powerup_minor(player_index, _player_powerup_active_camouflage, game_seconds_to_ticks_round(0.5f));
		}
	}
}

bool game_engine_in_round(void)
{
	bool in_round = false;

	if (current_game_engine() && game_engine_globals->current_state == _game_engine_state_in_round && (game_is_predicted() || game_engine_globals->desired_state == _game_engine_state_in_round))
	{
		in_round = true;
	}

	return in_round;
}

long game_engine_choose_winner_index(void)
{
	long winner_index = NONE;
	s_game_engine_score_list list;

	game_engine_scoring_build_score_list(&list, _game_engine_scoring_type_in_round, false);
	if (game_engine_has_teams())
	{
		if (list.team_count == 0)
		{
			match_assert(THIS_FILE, 3860, game_is_dedicated());
			winner_index = NONE;
		}
		else if (list.team_compound_ranks[0] == 0)
		{
			winner_index = list.team_indices[0];
		}
		else
		{
			winner_index = NONE;
		}
	}
	else
	{
		if (list.player_count == 0)
		{
			match_assert(THIS_FILE, 3879, game_is_dedicated());
			winner_index = NONE;
		}
		else if (list.player_compound_ranks[0] == 0)
		{
			winner_index = list.player_indices[0];
		}
		else
		{
			winner_index = NONE;
		}
	}

	return winner_index;
}

void game_engine_end_game_external(void)
{
	game_engine_end_game();
}

void game_engine_end_round_with_winner(long winner_index, bool end_game)
{
	long winner_rounds_won_count = 0;

	match_assert(THIS_FILE, 3910, game_is_authoritative());

	if (winner_index != NONE)
	{
		if (game_engine_has_teams())
		{
			match_assert(THIS_FILE, 3918, winner_index>=0 && winner_index<k_multiplayer_team_count);
			game_engine_get_statborg()->adjust_team_stat(winner_index, _statborg_entry_rounds_won, 1, _game_results_statistic_rounds_won);

			c_player_in_game_iterator player_iterator;
			player_iterator.begin();
			while (player_iterator.next())
			{
				if (player_iterator.get_datum()->configuration.team_index == winner_index)
				{
					game_engine_get_statborg()->adjust_player_stat(player_iterator.get_index(), _statborg_entry_rounds_won, 1, _game_results_statistic_rounds_won, false);
				}
			}

			winner_rounds_won_count = game_engine_get_statborg()->get_team_stat(winner_index, _statborg_entry_rounds_won);
		}
		else
		{
			player_datum *player = (player_datum *)datum_try_and_get(player_data, winner_index);
			if (player)
			{
				game_engine_get_statborg()->adjust_player_stat(winner_index, _statborg_entry_rounds_won, 1, _game_results_statistic_rounds_won, false);
				winner_rounds_won_count = game_engine_get_statborg()->get_player_stat(winner_index, _statborg_entry_rounds_won);
			}
		}
	}

	{
		long round_setting = current_game_variant()->round_setting;
		if (round_setting == _game_variant_round_setting_1_round && game_engine_globals->round_index >= 0 ||
			round_setting == _game_variant_round_setting_2_rounds && game_engine_globals->round_index >= 1 ||
			round_setting == _game_variant_round_setting_4_rounds && game_engine_globals->round_index >= 3 ||
			round_setting == _game_variant_round_setting_6_rounds && game_engine_globals->round_index >= 5 ||
			round_setting == _game_variant_round_setting_best_of_3 && winner_index != NONE && winner_rounds_won_count >= 2 ||
			round_setting == _game_variant_round_setting_best_of_5 && winner_index != NONE && winner_rounds_won_count >= 3 ||
			round_setting == _game_variant_round_setting_best_of_7 && winner_index != NONE && winner_rounds_won_count >= 4)
		{
			end_game = true;
		}
	}

	if (game_engine_globals->round_index >= k_maximum_round_index)
	{
		end_game = true;
	}

	if (end_game)
	{
		game_engine_end_round_internal(true);
		game_engine_end_game();
	}
	else
	{
		game_engine_end_round_internal(false);
	}

	game_engine_scoring_update_leaders_make_dirty();
}

bool game_engine_adjust_player_score(long player_index, long score_adjustment)
{
	match_assert(THIS_FILE, 4084, game_is_authoritative());

	bool success = false;
	if (game_engine_in_round())
	{
		if (player_index != NONE)
		{
			c_game_statborg *statborg = game_engine_get_statborg();
			long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
			player_datum *player = player_get(player_index);

			statborg->adjust_player_stat(absolute_player_index, _statborg_entry_round_score, (short)score_adjustment, NONE, false);
			success = true;

			if (game_engine_has_teams() && player->configuration.team_index != NONE)
			{
				game_engine_recompute_team_score(player->configuration.team_index, score_adjustment);
			}
			else if (!game_engine_has_teams() && score_adjustment > 0 && current_game_variant()->score_to_win_round &&
				statborg->get_player_stat(player_index, _statborg_entry_round_score) >= current_game_variant()->score_to_win_round)
			{
				game_engine_end_round_with_winner(player_index, false);
			}

			game_engine_scoring_update_leaders_make_dirty();
		}
		else
		{
			error(_error_category_multiplayer, _error_silent, "game_engine_adjust_score: no player index?!");
		}
	}

	return success;
}

static void game_engine_recompute_team_score(long team_index, long player_adjustment)
{
	c_game_statborg *statborg = game_engine_get_statborg();
	match_assert(THIS_FILE, 3994, statborg);
	long old_team_score = statborg->get_team_stat(team_index, _statborg_entry_round_score);
	long new_team_score = LONG_MIN;

	if (current_game_variant()->team_score_setting == _game_variant_team_score_setting_sum)
	{
		new_team_score = old_team_score + player_adjustment;
	}
	else
	{
		c_player_in_game_iterator player_iterator;
		player_iterator.begin();
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			if (player->configuration.team_index == team_index)
			{
				long player_score = statborg->get_player_stat(player_iterator.get_index(), _statborg_entry_round_score);
				if (new_team_score == LONG_MIN)
				{
					new_team_score = player_score;
				}
				else
				{
					switch (current_game_variant()->team_score_setting)
					{
					case _game_variant_team_score_setting_minimum:
						new_team_score = MIN(new_team_score, player_score);
						break;
					case _game_variant_team_score_setting_maximum:
						new_team_score = MAX(new_team_score, player_score);
						break;
					}
				}
			}
		}

		new_team_score = MAX(new_team_score, old_team_score);
	}

	if (new_team_score != old_team_score)
	{
		statborg->adjust_team_stat(team_index, _statborg_entry_round_score, new_team_score - old_team_score, NONE);

		switch (current_game_variant()->game_engine_index)
		{
		case _game_engine_type_ctf:
			game_results_statistic_increment(NONE, team_index, _game_results_statistic_ctf_flag_scores, new_team_score - old_team_score);
			break;
		case _game_engine_type_slayer:
			break;
		case _game_engine_type_oddball:
			game_results_statistic_increment(NONE, team_index, _game_results_statistic_oddball_time_with_ball, new_team_score - old_team_score);
			break;
		case _game_engine_type_king:
			break;
		case _game_engine_type_juggernaut:
			break;
		case _game_engine_type_territories:
			break;
		case _game_engine_type_assault:
			game_results_statistic_increment(NONE, team_index, _game_results_statistic_ctf_bomb_scores, new_team_score - old_team_score);
			break;
		}
	}

	if (new_team_score > old_team_score && current_game_variant()->score_to_win_round && new_team_score >= current_game_variant()->score_to_win_round)
	{
		game_engine_end_round_with_winner(team_index, false);
	}
}

void game_engine_adjust_player_results_statistic(long player_index, bool pass_to_team, long statistic, long score_adjustment)
{
	player_datum *player = player_get(player_index);
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	game_results_statistic_increment(absolute_player_index, pass_to_team ? player->configuration.team_index : NONE, (e_game_results_statistic)statistic, score_adjustment);
}

static void game_engine_end_round_internal(bool suppress_round_end_message)
{
	game_engine_set_desired_state(_game_engine_state_post_round);

	if (!game_is_predicted() && !game_is_finished() && !suppress_round_end_message)
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_round_over, &event_data);
		game_engine_send_event(&event_data);
	}
}

void game_engine_end_game(void)
{
	if (!game_is_finished())
	{
		if (data_mine_tracking_event(_event_multiplayer_game_finish) && game_is_authoritative())
		{
			data_mine_insert_multiplayer_game_options(false, current_game_variant());
		}

		if (data_mine_tracking_event(_event_multiplayer_statistics) && game_is_authoritative())
		{
			game_engine_scoring_send_to_data_mine();
		}

		if (game_is_authoritative())
		{
			game_finish();
		}
	}
}

static void game_engine_update_performance_throttles(long player_count)
{
	game_engine_globals->garbage_collect_speed = player_count > 8 ? _garbage_collect_speed_fast : _garbage_collect_speed_normal;
	game_engine_globals->performance_flags.set(_game_engine_restrict_object_creation_from_effects_bit, player_count > 8);
}

void game_engine_update(void)
{
	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_game_engine);

	if (current_game_engine())
	{
		game_engine_update_time();
		game_engine_update_multiplayer_sound();
		game_engine_garbage_collect();
		game_engine_globals->candy_monitor_manager.update();
		game_engine_multiplayer_weapons_verify();
		game_engine_update_talkers();
		if (!game_is_predicted())
		{
			game_engine_update_teleporters();
		}

		long player_count = 0;
		c_player_in_game_iterator player_iterator;
		player_iterator.begin();
		while (player_iterator.next())
		{
			player_count++;
			game_engine_update_player_no_shield(player_iterator.get_index());
			game_engine_update_player_always_invis(player_iterator.get_index());
			game_engine_update_player(player_iterator.get_index());
			game_engine_update_player_target(player_iterator.get_index());
			current_game_engine()->player_update(player_iterator.get_index());
			update_player_waypoint_data(player_iterator.get_index());
		}

		game_engine_update_performance_throttles(player_count);

		if (game_engine_has_teams())
		{
			for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
			{
				if (game_engine_is_team_active(team_index))
				{
					game_engine_update_team(team_index);
				}
			}
		}

		current_game_engine()->update();

		if (!game_is_predicted())
		{
			game_engine_update_player_speeds();
			game_engine_update_test_end_round();
			game_engine_scoring_update_leaders();
		}

		game_engine_update_player_states();
		game_engine_update_player_netdebug_state();
		game_engine_update_player_sitting_out();

		if (game_engine_in_round())
		{
			game_engine_globals->out_of_round_timer = 0;
		}
		else
		{
			game_engine_globals->out_of_round_timer++;
		}

		for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
		{
			long const k_fade_delay_seconds = 4;
			real const fade_in_rate = 1.0f;
			long player_index = player_index_from_user_index(user_index);

			if (player_index != NONE)
			{
				player_datum *player = player_get(player_index);

				if (game_engine_globals->out_of_round_timer > game_tick_rate() * k_fade_delay_seconds)
				{
					game_engine_globals->fade_to_black_amount[user_index] = _tmpl_MIN<real>(1.0f, fade_in_rate / game_tick_rate() + game_engine_globals->fade_to_black_amount[user_index]);
				}
				else if (player->unit_index == NONE && player->respawn_timer_seconds <= 0 && game_engine_player_is_playing(player_index))
				{
					game_engine_globals->fade_to_black_amount[user_index] = _tmpl_MIN<real>(1.0f, fade_in_rate / game_tick_rate() + game_engine_globals->fade_to_black_amount[user_index]);
				}
				else if (!TEST_FLAG(game_engine_globals->fade_to_black_cache_latch, user_index) && player->unit_index != NONE ||
					player->unit_index == NONE && !game_engine_player_is_playing(player_index) && game_engine_round_time_get() > game_tick_rate())
				{
					if (game_time_get() > game_seconds_to_ticks_round(1.5f))
					{
						real const fade_out_rate = 3.0f;
						game_engine_globals->fade_to_black_amount[user_index] = _tmpl_MAX<real>(0.0f, game_engine_globals->fade_to_black_amount[user_index] - fade_out_rate / game_tick_rate());
					}
				}
			}
		}
	}

	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_game_engine);
}

static void game_engine_update_player(long player_index)
{
	player_datum *player = player_get(player_index);

	if (player->recently_spawned_timer > 0)
	{
		player->recently_spawned_timer--;
	}

	if (!game_is_predicted() && player->unit_index != NONE && game_engine_in_round())
	{
		if (game_time_get() % game_tick_rate() == 0)
		{
			game_results_statistic_increment(DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index), NONE, _game_results_statistic_seconds_alive, 1);
		}
#ifndef TAG_BUILD
		if (game_time_get() % game_seconds_integer_to_ticks(5) == 0)
		{
			simulation_action_object_force_update(player->unit_index, FLAG(_simulation_object_update_position_bit));
		}
#endif
	}

	if (player->unit_index != NONE)
	{
		unit_datum *unit = unit_get(player->unit_index);
		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			if (player->multiplayer.in_vehicle_timer == NONE)
			{
				player->multiplayer.in_vehicle_timer = 2 * game_tick_rate();
			}
			else if (player->multiplayer.in_vehicle_timer > 0)
			{
				player->multiplayer.in_vehicle_timer--;
			}
		}
		else
		{
			player->multiplayer.in_vehicle_timer = NONE;
		}
	}

	if (player->unit_index != NONE)
	{
		if (player->multiplayer.without_unit_timer != NONE && game_is_predicted())
		{
			player->spawn_count++;
		}
		player->multiplayer.without_unit_timer = NONE;

		if (player->multiplayer.with_unit_timer == NONE)
		{
			player->multiplayer.with_unit_timer = 0;
			if (!game_is_predicted())
			{
				player->multiplayer.last_betrayer_player_index = NONE;
				simulation_action_game_engine_player_update(DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index), FLAG(_simulation_game_engine_player_update_last_betrayer_bit));
			}
		}
		else if (player->multiplayer.with_unit_timer < 127)
		{
			player->multiplayer.with_unit_timer++;
		}
	}
	else
	{
		if (player->multiplayer.without_unit_timer == NONE)
		{
			player->multiplayer.without_unit_timer = game_tick_rate();
		}
		else if (player->multiplayer.without_unit_timer > 0)
		{
			player->multiplayer.without_unit_timer--;
		}
		player->multiplayer.with_unit_timer = NONE;
	}

	if (player->user_index != NONE && player->controller_index != k_no_controller)
	{
		e_controller_index controller_index = player->controller_index;

		match_assert(THIS_FILE, 4333, NULL!=current_game_engine());
		match_assert(THIS_FILE, 4334, controller_index>=0 && controller_index<k_number_of_controllers);

		gamepad_state const *gamepad_state = input_get_gamepad_state((short)controller_index);
		long minimum_game_time = 3 * game_tick_rate();
		bool force_scoreboard = input_abstraction_get_button_frames(controller_index, _extended_button_scoreboard) > 0;
		bool not_alive = false;

		if (player->unit_index == NONE)
		{
			not_alive = true;
		}
		else
		{
			unit_datum *unit = unit_get(player->unit_index);
			if (unit->object.body_vitality < 0.0f)
			{
				not_alive = true;
			}
		}

		long maximum_ticks = game_tick_rate();
		if (!game_engine_in_round())
		{
			local_game_engine_globals.round_or_game_over_timer = MIN(local_game_engine_globals.round_or_game_over_timer + 1, maximum_ticks);
		}
		else
		{
			local_game_engine_globals.round_or_game_over_timer = 0;
		}

		long garbage_player_index;
		if ((force_scoreboard ||
			local_game_engine_globals.round_or_game_over_timer == maximum_ticks ||
			player->unit_index == NONE &&
			player->respawn_timer_seconds <= 1 &&
			!TEST_FLAG(player->flags, _player_sitting_out_bit) &&
			!game_engine_player_is_out_of_lives(player_index) &&
			game_time_get() > minimum_game_time &&
			TEST_FLAG(player->flags, _player_active_in_game_bit)) &&
			!game_engine_player_is_dead_and_betrayed_by_griefer(player_index, &garbage_player_index))
		{
			long fade_ticks = game_seconds_to_ticks_round(k_scoreboard_fade_seconds);
			local_game_engine_globals.scoreboard_fade_ticks[player->user_index] = MIN(local_game_engine_globals.scoreboard_fade_ticks[player->user_index] + 1, fade_ticks);

			if (gamepad_state)
			{
				real scroll = (real)-gamepad_state->sticks[_gamepad_stick_right].y / 32767.0f;
				real scroll_rate = 240.0f / game_tick_rate();
				local_game_engine_globals.scoreboard_scroll_offsets[player->user_index] += scroll * scroll_rate;
			}
		}
		else
		{
			local_game_engine_globals.scoreboard_fade_ticks[player->user_index] = MAX(local_game_engine_globals.scoreboard_fade_ticks[player->user_index] - 1, 0);
		}
	}
}

static void game_engine_update_player_no_shield(long player_index)
{
	if (!game_engine_player_has_shield(player_index))
	{
		player_datum *player = player_get(player_index);
		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);
			unit->object.shield_vitality = 0.0f;
		}
	}
}

static void game_engine_update_test_end_round(void)
{
	long winner_index = NONE;
	bool end_game_instead_of_round = false;

	if (game_engine_in_round() && game_engine_should_end_round(&winner_index, &end_game_instead_of_round))
	{
		game_engine_end_round_with_winner(winner_index, end_game_instead_of_round);
	}
}

static void game_engine_update_team(long team_index)
{
	if (!game_is_predicted() && game_engine_in_round() && game_time_get() % game_tick_rate() == 0)
	{
		c_player_in_game_iterator player_iterator;
		player_iterator.begin();
		while (player_iterator.next())
		{
			if (player_iterator.get_datum()->configuration.team_index == team_index && player_iterator.get_datum()->unit_index != NONE)
			{
				game_results_statistic_increment(NONE, team_index, _game_results_statistic_seconds_alive, 1);
				break;
			}
		}
	}
}

static void game_engine_update_time(void)
{
	if (game_engine_in_round() && !game_is_predicted())
	{
#ifndef TAG_BUILD
		long automation_length_in_seconds = user_interface_get_automation_desired_network_game_length_seconds();
#endif
		long time_limit_in_seconds = current_game_variant()->round_time_limit;

#ifndef TAG_BUILD
		if (automation_length_in_seconds)
		{
			time_limit_in_seconds = automation_length_in_seconds;
		}
#endif

		if (time_limit_in_seconds)
		{
			long time_left_in_ticks = game_engine_get_time_left_in_ticks(true);
			long time_left_in_seconds = real_to_long_chop(game_ticks_to_seconds((real)time_left_in_ticks));

			if (time_left_in_seconds != game_engine_globals->round_timer_in_seconds)
			{
				long time_message = NONE;

				game_engine_globals->round_timer_in_seconds = (short)time_left_in_seconds;
				simulation_action_game_engine_globals_update(FLAG(_simulation_game_engine_update_round_timer_bit));

				if (time_left_in_seconds == 1800)
				{
					time_message = _game_engine_general_event_30_minutes_left;
				}
				else if (time_left_in_seconds == 900)
				{
					time_message = _game_engine_general_event_15_minutes_left;
				}
				else if (time_left_in_seconds == 300)
				{
					time_message = _game_engine_general_event_5_minutes_left;
				}
				else if (time_left_in_seconds == 60)
				{
					time_message = _game_engine_general_event_1_minute_left;
				}
				else if (time_left_in_seconds == 30)
				{
					time_message = _game_engine_general_event_30_seconds_left;
				}
				else if (time_left_in_seconds == 10)
				{
					time_message = _game_engine_general_event_10_seconds_left;
				}

				if (time_message != NONE)
				{
					s_game_engine_event_data event_data;

					game_engine_initialize_event(_game_engine_event_type_general, time_message, &event_data);
					game_engine_send_event(&event_data);
				}
			}

			if (time_left_in_ticks <= 0)
			{
				s_game_engine_event_data event_data;

				game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_time_expired, &event_data);
				game_engine_send_event(&event_data);

				match_assert(THIS_FILE, 4479, game_is_authoritative());

#ifdef TAG_BUILD
				game_engine_end_round_with_winner(game_engine_choose_winner_index(), false);
#else
				if (!automation_length_in_seconds)
				{
					game_engine_end_round_with_winner(game_engine_choose_winner_index(), false);
				}
				else
				{
					if (user_interface_get_automation_mode() == _automation_mode_matchmaking)
					{
						for (long player_absolute_index = 0; player_absolute_index < k_maximum_players; player_absolute_index++)
						{
							player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, player_absolute_index);

							if (player)
							{
								long player_index = BUILD_DATUM_INDEX(player->identifier, player_absolute_index);

								game_engine_adjust_player_score(player_index, _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 4501, 0, 5));
							}
						}
					}

					game_engine_end_game();
				}
#endif
			}
		}
		else
		{
			long time_elapsed_in_ticks = game_engine_round_time_get();
			long time_elapsed_in_seconds = real_to_long_chop(game_ticks_to_seconds((real)time_elapsed_in_ticks));

			time_elapsed_in_seconds = MIN(time_elapsed_in_seconds, SHORT_MAX);
			if (time_elapsed_in_seconds != game_engine_globals->round_timer_in_seconds)
			{
				game_engine_globals->round_timer_in_seconds = (short)time_elapsed_in_seconds;
				simulation_action_game_engine_globals_update(FLAG(_simulation_game_engine_update_round_timer_bit));
			}
		}
	}
}

static void game_engine_update_player_speeds(void)
{
	c_player_with_unit_iterator player_iterator;

	player_iterator.begin();
	while (player_iterator.next())
	{
		long player_index = player_iterator.get_index();
		player_datum *player = player_iterator.get_datum();
		real current_speed = player->multiplayer.speed_multiplier;
		real desired_speed = 1.0f;

		if (current_game_engine())
		{
			desired_speed = current_game_engine()->get_desired_player_speed(player_index);
		}

		if (current_speed != desired_speed)
		{
#ifndef TAG_BUILD
			long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
#endif
			real new_speed = 1.0f;

			if (current_speed > desired_speed)
			{
				new_speed = desired_speed;
			}
			else
			{
				real speed_change = 0.15f / game_tick_rate();
				new_speed = PIN(current_speed + speed_change, 0.0f, desired_speed);
			}

			player->multiplayer.speed_multiplier = new_speed;
			simulation_action_game_engine_player_update((short)absolute_player_index, FLAG(_simulation_game_engine_player_update_speed_multiplier_bit));
		}
	}
}

void game_engine_update_after_game(void)
{
	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_game_engine);

	if (current_game_engine() && game_is_authoritative())
	{
		if (!game_is_finished())
		{
			switch (game_engine_globals->current_state)
			{
			case _game_engine_state_invalid:
				error(_error_silent, "game is in 'invalid' state??");
				break;
			case _game_engine_state_in_round:
				break;
			case _game_engine_state_post_round:
				game_engine_globals->game_engine_state_timer--;
				if (game_engine_globals->game_engine_state_timer <= 0)
				{
					if (game_engine_globals->round_index < k_maximum_round_index)
					{
						game_engine_set_desired_state(_game_engine_state_between_rounds);
					}
					else
					{
						error(_error_silent, "game engine exceeded maximum rounds, bailing!");
						game_engine_end_game();
					}
				}
				break;
			case _game_engine_state_between_rounds:
				game_engine_globals->game_engine_state_timer--;
				if (game_engine_globals->game_engine_state_timer <= 0)
				{
					game_engine_set_desired_state(_game_engine_state_in_round);
					game_engine_scoring_update_leaders_make_dirty();
				}
				break;
			}

			game_engine_update_after_game_update_state();
		}
		else if (game_is_finished() && !game_engine_globals->game_engine_has_handled_game_end)
		{
			s_game_engine_event_data event_data;

			game_engine_globals->game_engine_has_handled_game_end = true;
			simulation_action_game_engine_globals_update(FLAG(_simulation_game_engine_update_game_finished_bit));

			if (game_engine_globals->current_state == _game_engine_state_in_round)
			{
				if (game_engine_globals->desired_state == _game_engine_state_in_round)
				{
					game_engine_end_round_with_winner(game_engine_choose_winner_index(), false);
				}
				if (game_engine_globals->desired_state != _game_engine_state_in_round)
				{
					game_engine_update_after_game_update_state();
				}
			}

			game_engine_reset_stats_for_round_switch();
			game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_game_over, &event_data);
			game_engine_send_event(&event_data);

			if (game_results_get_game_recording() && !game_results_get_game_finalized())
			{
				match_assert(THIS_FILE, 4986, game_results_get_game_started());

				if (game_engine_get_statborg())
				{
					game_engine_get_statborg()->stats_pause();
					game_engine_get_statborg()->stats_finalize_for_game_end();
				}

				game_results_set_recording_pause(false);
				game_engine_update_score_and_standing();
				game_results_set_game_finished();
				game_results_set_recording_pause(true);
				game_results_finalize();
			}
		}
	}

	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_game_engine);
}

static void game_engine_update_after_game_update_state(void)
{
	if (game_engine_globals->desired_state != game_engine_globals->current_state)
	{
		c_game_statborg *statborg;

		switch (game_engine_globals->desired_state)
		{
		case _game_engine_state_invalid:
			break;
		case _game_engine_state_in_round:
			game_engine_initialize_for_new_round();
			statborg = game_engine_get_statborg();
			if (statborg)
			{
				statborg->stats_start();
			}
			game_engine_globals->round_start_time = game_time_get();
			if (game_is_authoritative())
			{
				c_player_in_game_iterator player_iterator;

				player_iterator.begin();
				while (player_iterator.next())
				{
					player_datum *player = player_iterator.get_datum();
#ifndef TAG_BUILD
					long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index());
#endif

					player->multiplayer.remaining_lives = current_game_variant()->lives_per_round == 0 ? NONE : current_game_variant()->lives_per_round;
					simulation_action_game_engine_player_update((short)absolute_player_index, FLAG(_simulation_game_engine_player_update_lives_remaining_bit));
					SET_FLAG(player->flags, _player_initial_spawn_bit, true);
				}
			}
			break;
		case _game_engine_state_post_round:
		{
			c_game_statborg *statborg = game_engine_get_statborg();

			if (statborg)
			{
				statborg->stats_pause();
			}
			if (game_is_authoritative() && game_results_get_game_recording())
			{
				game_results_set_recording_pause(true);
			}
			game_engine_globals->game_engine_state_timer = game_seconds_integer_to_ticks(5);
			break;
		}
		case _game_engine_state_between_rounds:
			match_assert(THIS_FILE, 4776, game_engine_globals->round_index<k_maximum_round_index);
			game_engine_globals->round_index++;
			simulation_action_game_engine_globals_update(FLAG(_simulation_game_engine_update_current_round_bit));
			game_engine_globals->game_engine_state_timer = game_seconds_integer_to_ticks(1);
			break;
		}

		current_game_engine()->prepare_for_new_state(game_engine_globals->desired_state);
		game_engine_globals->current_state = (short)game_engine_globals->desired_state;
		simulation_action_game_engine_globals_update(FLAG(_simulation_game_engine_update_current_state_bit));
	}
}

static void game_engine_update_score_and_standing(void)
{
	if (game_engine_has_teams())
	{
		bool teams_are_tied = game_engine_are_teams_tied();
		word handled_teams = 0;

		for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
		{
			player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, absolute_player_index);
			if (player && player->configuration.team_index != NONE)
			{
				long player_index = BUILD_DATUM_INDEX(player->identifier, absolute_player_index);
				c_game_statborg *gs = game_engine_get_statborg();
				match_assert(THIS_FILE, 4816, gs);
				long player_score = 0;
				if (gs)
				{
					player_score = gs->get_player_stat(player_index, _statborg_entry_total_score);
				}
				long player_standing = game_engine_get_player_place(player_index);

				game_results_set_final_player_score_and_standing(absolute_player_index, player_score, player_standing);
				if (!TEST_FLAG(player->flags, _player_left_game_bit))
				{
					long player_team_index = player->configuration.team_index;
					if (player_team_index != NONE)
					{
						match_assert(THIS_FILE, 4830, game_engine_is_team_active(player_team_index));
						game_results_statistic_set(absolute_player_index, player->configuration.team_index, _game_results_statistic_games_completed, 1);
						if (!teams_are_tied && game_engine_get_team_place(player_team_index) == 0)
						{
							game_results_statistic_set(absolute_player_index, player->configuration.team_index, _game_results_statistic_games_won, 1);
						}
					}
				}

				if (player->configuration.team_index != NONE && !TEST_FLAG(handled_teams, player->configuration.team_index))
				{
					long team_score = game_engine_get_statborg()->get_team_stat(player->configuration.team_index, _statborg_entry_total_score);
					long team_standing = game_engine_get_team_place(player->configuration.team_index);

					game_results_set_final_team_score_and_standing(player->configuration.team_index, team_score, team_standing);
					SET_FLAG(handled_teams, player->configuration.team_index, true);
				}
			}
		}
	}
	else
	{
		bool players_are_tied = game_engine_are_players_tied();

		for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
		{
			player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, absolute_player_index);
			if (player && player->configuration.team_index != NONE)
			{
				long player_index = BUILD_DATUM_INDEX(player->identifier, absolute_player_index);
				long player_score = game_engine_get_statborg()->get_player_stat(player_index, _statborg_entry_total_score);
				long player_standing = game_engine_get_player_place(player_index);

				game_results_set_final_player_score_and_standing(absolute_player_index, player_score, player_standing);
				if (!TEST_FLAG(player->flags, _player_left_game_bit))
				{
					game_results_statistic_set(absolute_player_index, NONE, _game_results_statistic_games_completed, 1);
					if (!players_are_tied && game_engine_get_player_place(player_index) == 0)
					{
						game_results_statistic_set(absolute_player_index, NONE, _game_results_statistic_games_won, 1);
					}
				}
			}
		}
	}
}

void game_engine_client_respond_to_new_state(long new_state)
{
	switch (new_state)
	{
	case _game_engine_state_invalid:
		break;
	case _game_engine_state_in_round:
		game_engine_globals->round_start_time = game_time_get();
		game_engine_reset_player_unit_timers_for_new_round();
		if (current_game_engine() && current_game_variant()->game_engine_index == _game_engine_type_king)
		{
			current_game_engine()->initialize_for_new_round();
		}
		break;
	case _game_engine_state_post_round:
		break;
	case _game_engine_state_between_rounds:
		game_engine_garbage_collect_for_round_switch();
		break;
	}
}

bool game_engine_allow_weapon_pickup(long player_index, long weapon_index)
{
	bool allow = true;

	if (current_game_engine())
	{
		allow = current_game_engine()->allow_weapon_pickup(player_index, weapon_index);
	}

	return allow;
}

void game_engine_player_damaged_player(long attacking_player_index, long damaged_player_index, bool friendly_fire)
{
	if (!datum_try_and_get(player_data, attacking_player_index))
	{
		attacking_player_index = NONE;
	}
	if (!datum_try_and_get(player_data, damaged_player_index))
	{
		damaged_player_index = NONE;
	}

	if (damaged_player_index != NONE)
	{
		game_engine_set_player_waypoint_action(damaged_player_index, _player_waypoint_action_taking_damage);
	}

	if (current_game_engine() && damaged_player_index != NONE)
	{
		current_game_engine()->player_damaged_player(attacking_player_index, damaged_player_index, friendly_fire);
	}
}

void game_engine_player_fired_weapon(long firing_player_index)
{
	game_engine_set_player_waypoint_action(firing_player_index, _player_waypoint_action_firing);
}

short game_engine_notify_shot_fired(long player_index, byte damage_reporting_info)
{
	short shot_id = NONE;

	if (current_game_engine() && player_index != NONE)
	{
		long maximum_age = game_tick_rate() * 60;
		player_datum *player = player_get(player_index);
		long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
		long replaced_shot_index = 0;
		long oldest_shot_age = 0;
		long current_time = game_time_get();
		long shot_index;

		for (shot_index = 0; shot_index < k_shot_entries_per_player; shot_index++)
		{
			long age = current_time - player->shot_info[shot_index].game_time;

			if (player->shot_info[shot_index].shot_id == NONE)
			{
				replaced_shot_index = shot_index;
				break;
			}
			else if (age > maximum_age)
			{
				replaced_shot_index = shot_index;
				break;
			}
			else if (age > oldest_shot_age)
			{
				replaced_shot_index = shot_index;
				oldest_shot_age = age;
			}
		}

		shot_id = game_engine_get_next_shot_id();
		player->shot_info[replaced_shot_index].shot_id = shot_id;
		player->shot_info[replaced_shot_index].damage_reporting_info = damage_reporting_info;
		player->shot_info[replaced_shot_index].game_time = current_time;

		e_game_results_tracked_damage_type damage_type = game_results_tracked_damage_type_from_damage_reporting_info(damage_reporting_info);
		game_results_damage_statistic_increment(player_absolute_index, _game_results_damage_statistic_shots_fired, damage_type, 1);
	}

	return shot_id;
}

static short game_engine_get_next_shot_id(void)
{
	return game_engine_next_shot_id++;
}

void game_engine_notify_shot_hit_player(long shooting_player_index, long shot_player_index, short shot_id)
{
	player_datum *shooting_player = (player_datum *)datum_try_and_get(player_data, shooting_player_index);
	player_datum *shot_player = player_get(shot_player_index);

	if (shot_id != NONE && shooting_player && current_game_engine() && game_engine_team_is_enemy(shot_player->configuration.team_index, shooting_player->configuration.team_index))
	{
		for (long index = 0; index < k_shot_entries_per_player; index++)
		{
			if (shooting_player->shot_info[index].shot_id == shot_id)
			{
				e_game_results_tracked_damage_type damage_type = game_results_tracked_damage_type_from_damage_reporting_info(shooting_player->shot_info[index].damage_reporting_info);
				long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(shooting_player_index);

				game_results_damage_statistic_increment(absolute_player_index, _game_results_damage_statistic_shots_hit, damage_type, 1);
				shooting_player->shot_info[index].shot_id = NONE;
			}
		}
	}
}

void game_engine_player_killed(long killing_player_index, long dead_player_index, bool friendly_fire, byte damage_reporting_info)
{
	match_assert(THIS_FILE, 5193, killing_player_index==NONE || player_try_and_get(killing_player_index)!=NULL);
	match_assert(THIS_FILE, 5194, player_try_and_get(dead_player_index)!=NULL);

	if (current_game_engine())
	{
		short absolute_dead_player_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(dead_player_index);
		player_datum *dead_player = player_get(dead_player_index);
		long kill_announcement = NONE;
		long damage_reporting_type = damage_reporting_info_get_type(damage_reporting_info);
		long damage_reporting_modifier = damage_reporting_info_get_modifier(damage_reporting_info);
		bool killed_by_melee = damage_reporting_type == _damage_reporting_type_melee ||
			damage_reporting_type == _damage_reporting_type_ball ||
			damage_reporting_type == _damage_reporting_type_bomb ||
			damage_reporting_type == _damage_reporting_type_flag ||
			damage_reporting_type == _damage_reporting_type_energy_blade;

		dead_player->multiplayer.time_of_death = game_engine_round_time_get();

		if (killing_player_index != NONE)
		{
			bool two_party_kill = killing_player_index != dead_player_index;
			bool killer_is_enemy = game_engine_team_is_enemy(player_get(killing_player_index)->configuration.team_index, dead_player->configuration.team_index);

			if (!two_party_kill)
			{
				dead_player->respawn_penalty += game_seconds_to_ticks_round(current_game_variant()->suicide_penalty);
			}
			else if (!killer_is_enemy && dead_player->respawn_timer == 0)
			{
				player_get(killing_player_index)->respawn_penalty += game_seconds_to_ticks_round(current_game_variant()->betrayal_penalty);
			}
		}

		if (game_is_multiplayer() && game_is_authoritative() && game_engine_in_round() && dead_player->multiplayer.remaining_lives != NONE)
		{
			dead_player->multiplayer.remaining_lives = MAX(dead_player->multiplayer.remaining_lives - 1, 0);
			simulation_action_game_engine_player_update(absolute_dead_player_index, FLAG(_simulation_game_engine_player_update_lives_remaining_bit));
		}

		{
			s_player_waypoint_data *waypoint_data = &game_engine_globals->player_waypoint_data[absolute_dead_player_index];
			long respawn_time_in_ticks = game_seconds_to_ticks_round(current_game_variant()->respawn_time);
			long second_ticks = game_seconds_to_ticks_round(k_minimum_respawn_seconds);
			long minimum_respawn_delay = MAX(dead_player->respawn_penalty, second_ticks);
			long respawn_delay = MAX(dead_player->respawn_penalty + respawn_time_in_ticks, second_ticks);
			long team_respawn_setting = _game_variant_team_respawn_setting_none;

			if (game_engine_has_teams())
			{
				team_respawn_setting = current_game_variant()->team_respawn_setting;
			}

			switch (team_respawn_setting)
			{
			case _game_variant_team_respawn_setting_inheritance:
				game_engine_inherit_respawn_timer(dead_player_index, respawn_delay, minimum_respawn_delay);
				break;
			case _game_variant_team_respawn_setting_cycling:
			{
				long round_time = game_engine_round_time_get();
				long respawn_wave_time = round_time / respawn_time_in_ticks * respawn_time_in_ticks + respawn_time_in_ticks;

				while (respawn_wave_time < round_time + minimum_respawn_delay)
				{
					respawn_wave_time += respawn_time_in_ticks;
				}

				dead_player->respawn_timer = respawn_wave_time - round_time;
			}
			break;
			case _game_variant_team_respawn_setting_none:
				dead_player->respawn_timer = respawn_delay;
				break;
			}

			dead_player->respawn_penalty = 0;
			if (dead_player->unit_index != NONE)
			{
				waypoint_data->last_living_location_valid = true;
				unit_get_head_position(dead_player->unit_index, &waypoint_data->last_living_location);
			}
			else
			{
				waypoint_data->last_living_location_valid = false;
				waypoint_data->last_living_location = global_invalid_dead_point;
			}

			waypoint_data->total_time_to_respawn_in_ticks = (short)dead_player->respawn_timer;
			waypoint_data->current_time_to_respawn_in_ticks = (short)dead_player->respawn_timer;
			simulation_action_game_engine_player_update(absolute_dead_player_index, FLAG(_simulation_game_engine_player_update_respawn_timer_and_dead_location_bit));
		}

		{
			long general_event_index = NONE;
			long override_event_index;

			if (damage_reporting_type == _damage_reporting_type_teleporter)
			{
			}
			else if (TEST_FLAG(dead_player->flags, _player_left_game_bit))
			{
				general_event_index = _game_engine_general_event_player_quit;
			}
			else if (killing_player_index == NONE)
			{
				if (damage_reporting_type == _damage_reporting_type_falling_damage)
				{
					general_event_index = _game_engine_general_event_killed_by_falling;
				}
				else if (damage_reporting_type == _damage_reporting_type_bomb_explosion)
				{
				}
				else
				{
					general_event_index = _game_engine_general_event_killed_by_unknown;
				}
			}
			else if (killing_player_index == dead_player_index)
			{
				if (damage_reporting_type == _damage_reporting_type_falling_damage)
				{
					general_event_index = _game_engine_general_event_killed_by_falling;
				}
				else
				{
					general_event_index = _game_engine_general_event_suicide;
				}
			}
			else if (friendly_fire)
			{
				general_event_index = _game_engine_general_event_kill_teammate;
			}
			else
			{
				if (killed_by_melee && damage_reporting_modifier == _damage_reporting_modifier_silent_melee_or_attached_damage)
				{
					general_event_index = _game_engine_general_event_kill_stealth_melee;
					kill_announcement = _kill_announcement_assassination;
				}
				else if (killed_by_melee)
				{
					general_event_index = _game_engine_general_event_kill_melee;
					kill_announcement = _kill_announcement_assassination;
				}
				else if (damage_reporting_type == _damage_reporting_type_collision_damage || damage_reporting_modifier == _damage_reporting_modifier_collision_damage)
				{
					general_event_index = _game_engine_general_event_kill_collision;
					kill_announcement = _kill_announcement_splatter;
				}
				else if (damage_reporting_type == _damage_reporting_type_plasma_grenade && damage_reporting_modifier == _damage_reporting_modifier_silent_melee_or_attached_damage)
				{
					general_event_index = _game_engine_general_event_kill_sticky_grenade;
					kill_announcement = _kill_announcement_stick;
				}
				else if (damage_reporting_type == _damage_reporting_type_sniper_rifle || damage_reporting_type == _damage_reporting_type_beam_rifle)
				{
					general_event_index = _game_engine_general_event_kill_sniper;
				}
				else
				{
					general_event_index = _game_engine_general_event_kill;
				}

				if (damage_reporting_modifier == _damage_reporting_modifier_headshot)
				{
					kill_announcement = _kill_announcement_headshot;
				}
			}

			override_event_index = current_game_engine()->player_killed_player_get_kill_message(killing_player_index, dead_player_index, friendly_fire);
			if (override_event_index != NONE)
			{
				general_event_index = override_event_index;
			}

			if (general_event_index != NONE)
			{
				s_game_engine_event_data event_data;

				game_engine_initialize_event(_game_engine_event_type_general, general_event_index, &event_data);
				if (killing_player_index != NONE)
				{
					game_engine_set_event_cause_player_and_team(killing_player_index, &event_data);
				}
				game_engine_set_event_effect_player_and_team(dead_player_index, &event_data);
				game_engine_send_event(&event_data);
			}
		}

		/* new in 2007: three events in the place of those of the race, which does not exist */
		if (killing_player_index != NONE && killing_player_index != dead_player_index && !friendly_fire)
		{
			long weapon_index = unit_inventory_get_weapon(player_get(dead_player_index)->unit_index, unit_get(player_get(dead_player_index)->unit_index)->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]);

			if (weapon_index != NONE)
			{
				weapon_datum *weapon = weapon_get(weapon_index);

				if (weapon)
				{
					weapon_definition *weapon_def = weapon_definition_get(weapon->definition_index);

					/* an original bug: without a definition the second name is still read */
					if ((weapon_def && weapon_def->weapon.weapon_class_name == _string_id_sword) || weapon_def->weapon.weapon_name == _string_id_sword)
					{
						s_game_engine_event_data event_data;

						game_engine_initialize_event(_game_engine_event_type_race, 0, &event_data);
						if (killing_player_index != NONE)
						{
							game_engine_set_event_cause_player_and_team(killing_player_index, &event_data);
						}
						game_engine_set_event_effect_player_and_team(dead_player_index, &event_data);
						game_engine_send_event(&event_data);
					}
				}
			}

			if (game_engine_get_statborg()->get_player_energy_blade_kills_in_a_row(dead_player_index) >= 5)
			{
				s_game_engine_event_data event_data;

				game_engine_initialize_event(_game_engine_event_type_race, 1, &event_data);
				if (killing_player_index != NONE)
				{
					game_engine_set_event_cause_player_and_team(killing_player_index, &event_data);
				}
				game_engine_set_event_effect_player_and_team(dead_player_index, &event_data);
				game_engine_send_event(&event_data);
			}

			if (unit_is_in_flying_vehicle(player_get(dead_player_index)->unit_index))
			{
				switch (damage_reporting_info_get_type(damage_reporting_info))
				{
				case _damage_reporting_type_rocket_launcher:
				case _damage_reporting_type_frag_grenade:
				case _damage_reporting_type_plasma_grenade:
				{
					s_game_engine_event_data event_data;

					game_engine_initialize_event(_game_engine_event_type_race, 2, &event_data);
					if (killing_player_index != NONE)
					{
						game_engine_set_event_cause_player_and_team(killing_player_index, &event_data);
					}
					game_engine_set_event_effect_player_and_team(dead_player_index, &event_data);
					game_engine_send_event(&event_data);
					break;
				}
				}
			}
		}

		if (killing_player_index != NONE && killing_player_index != dead_player_index && !friendly_fire)
		{
			long killing_player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(killing_player_index);
			long flavor_event_index = NONE;
			long killer_multiple_kills = game_engine_get_statborg()->get_player_multiple_kills(killing_player_index);
			long killer_kills_in_a_row = game_engine_get_statborg()->get_player_kills_in_a_row(killing_player_index);
			long dead_player_kills_in_a_row = game_engine_get_statborg()->get_player_kills_in_a_row(dead_player_index);

			if (killer_multiple_kills >= 7)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_multiple_kill_7_or_more, 1);
			}
			else if (killer_multiple_kills == 6)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_multiple_kill_6, 1);
			}
			else if (killer_multiple_kills == 5)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_multiple_kill_5, 1);
			}
			else if (killer_multiple_kills == 4)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_multiple_kill_4, 1);
			}
			else if (killer_multiple_kills == 3)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_multiple_kill_3, 1);
			}
			else if (killer_multiple_kills == 2)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_multiple_kill_2, 1);
			}

			if (killer_kills_in_a_row == 5)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_5_kills_in_a_row, 1);
			}
			if (killer_kills_in_a_row == 10)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_10_kills_in_a_row, 1);
			}
			if (killer_kills_in_a_row == 15)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_15_kills_in_a_row, 1);
			}
			if (killer_kills_in_a_row == 20)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_20_kills_in_a_row, 1);
			}
			if (killer_kills_in_a_row == 25)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_25_kills_in_a_row, 1);
			}

			if (damage_reporting_type == _damage_reporting_type_sniper_rifle || damage_reporting_type == _damage_reporting_type_beam_rifle)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_sniper_kill, 1);
			}
			if (damage_reporting_type == _damage_reporting_type_collision_damage || damage_reporting_modifier == _damage_reporting_modifier_collision_damage)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_collision_kill, 1);
			}
			if (damage_reporting_type == _damage_reporting_type_plasma_grenade && damage_reporting_modifier == _damage_reporting_modifier_silent_melee_or_attached_damage)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_grenade_stick, 1);
			}

			if (killed_by_melee && damage_reporting_modifier == _damage_reporting_modifier_silent_melee_or_attached_damage)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_stealth_kill, 1);
			}
			else if (killed_by_melee)
			{
				game_results_medal_increment(killing_player_absolute_index, _game_results_medal_bash_kill, 1);
			}

			if (killer_multiple_kills >= 7)
			{
				flavor_event_index = _game_engine_flavor_event_multikill_7;
				kill_announcement = _kill_announcement_killimanjaro;
			}
			else if (killer_multiple_kills == 6)
			{
				flavor_event_index = _game_engine_flavor_event_multikill_6;
				kill_announcement = _kill_announcement_killtrocity;
			}
			else if (killer_multiple_kills == 5)
			{
				flavor_event_index = _game_engine_flavor_event_multikill_5;
				kill_announcement = _kill_announcement_kill_frenzy;
			}
			else if (killer_multiple_kills == 4)
			{
				flavor_event_index = _game_engine_flavor_event_multikill_4;
				kill_announcement = _kill_announcement_killtacular;
			}
			else if (killer_multiple_kills == 3)
			{
				flavor_event_index = _game_engine_flavor_event_multikill_3;
				kill_announcement = _kill_announcement_triple_kill;
			}
			else if (killer_multiple_kills == 2)
			{
				flavor_event_index = _game_engine_flavor_event_multikill_2;
				kill_announcement = _kill_announcement_double_kill;
			}
			else if (killer_kills_in_a_row == 5)
			{
				flavor_event_index = _game_engine_flavor_event_5_kills_in_a_row;
				kill_announcement = _kill_announcement_killing_spree;
			}
			else if (killer_kills_in_a_row == 10)
			{
				flavor_event_index = _game_engine_flavor_event_10_kills_in_a_row;
				kill_announcement = _kill_announcement_running_riot;
			}
			else if (killer_kills_in_a_row == 15)
			{
				flavor_event_index = _game_engine_flavor_event_15_kills_in_a_row;
				kill_announcement = _kill_announcement_rampage;
			}
			else if (killer_kills_in_a_row == 20)
			{
				flavor_event_index = _game_engine_flavor_event_20_kills_in_a_row;
				kill_announcement = _kill_announcement_berserker;
			}
			else if (killer_kills_in_a_row > 20 && killer_kills_in_a_row % 5 == 0)
			{
				flavor_event_index = _game_engine_flavor_event_25_kills_in_a_row;
				kill_announcement = _kill_announcement_overkill;
			}
			else if (dead_player_kills_in_a_row >= 5)
			{
				flavor_event_index = _game_engine_flavor_event_killjoy;
			}

			if (flavor_event_index != NONE)
			{
				s_game_engine_event_data event_data;

				game_engine_initialize_event(_game_engine_event_type_flavor, flavor_event_index, &event_data);
				game_engine_set_event_cause_player_and_team(killing_player_index, &event_data);
				game_engine_set_event_effect_player_and_team(dead_player_index, &event_data);
				game_engine_send_event(&event_data);
			}
		}

		current_game_engine()->player_killed_player(killing_player_index, dead_player_index, friendly_fire, kill_announcement);
	}
}

static void game_engine_inherit_respawn_timer(long dead_player_index, long current_respawn_time, long minimum_respawn_time)
{
	player_datum *dead_player = player_get(dead_player_index);
	c_player_in_game_iterator player_iterator;

	player_iterator.begin();
	while (player_iterator.next())
	{
		player_datum *other_player = player_iterator.get_datum();

		if (other_player->respawn_timer > 0 &&
			!current_game_engine()->team_is_enemy(other_player->configuration.team_index, dead_player->configuration.team_index) &&
			other_player->respawn_timer >= minimum_respawn_time &&
			other_player->respawn_timer < current_respawn_time)
		{
			current_respawn_time = other_player->respawn_timer;
		}
	}

	dead_player->respawn_timer = current_respawn_time;
}

bool game_engine_player_is_out(long player_index)
{
	player_datum *player = player_get(player_index);
	bool player_is_out = false;

	match_assert(THIS_FILE, 5632, !game_is_predicted());

	if (current_game_variant()->maximum_living_players > 0 && player->unit_index == NONE)
	{
		c_player_in_game_iterator player_iterator;
		long living_player_count = 0;

		player_is_out = true;
		player_iterator.begin();
		while (player_iterator.next())
		{
			player_datum *other_player = player_iterator.get_datum();

			if ((!game_engine_has_teams() || player->configuration.team_index == other_player->configuration.team_index) &&
				other_player->unit_index != NONE &&
				other_player != player)
			{
				living_player_count++;
			}
		}

		if (current_game_variant()->maximum_living_players > living_player_count)
		{
			long open_spawn_count = current_game_variant()->maximum_living_players - living_player_count;
			long waiting_player_count = 0;

			player_iterator.begin();
			while (player_iterator.next())
			{
				player_datum *other_player = player_iterator.get_datum();

				if ((!game_engine_has_teams() || player->configuration.team_index == other_player->configuration.team_index) &&
					other_player->unit_index == NONE &&
					other_player != player)
				{
					if (game_engine_player_is_out_of_lives(player_iterator.get_index()) ||
						other_player->multiplayer.time_of_death > player->multiplayer.time_of_death ||
						other_player->multiplayer.time_of_death == player->multiplayer.time_of_death && DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index) < DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index()))
					{
					}
					else
					{
						waiting_player_count++;
					}
				}
			}

			if (waiting_player_count < open_spawn_count)
			{
				player_is_out = false;
			}
		}
		else if (current_game_variant()->maximum_living_players < living_player_count)
		{
			error(_error_silent, "too many spawned players!");
		}
	}

	return player_is_out;
}

bool game_engine_player_is_out_to_force_even_teams(long player_index)
{
	player_datum *player = player_get(player_index);
	bool player_is_out = false;

	match_assert(THIS_FILE, 5706, !game_is_predicted());

	if (current_game_variant()->game_engine_flags.test(_game_engine_force_even_teams_bit) && game_engine_has_teams() && player->unit_index == NONE)
	{
		char team_player_counts[k_multiplayer_team_count];
		c_player_in_game_iterator player_iterator;
		long team_index;

		player_is_out = true;
		csmemset(team_player_counts, 0, sizeof(team_player_counts));
		player_iterator.begin();
		while (player_iterator.next())
		{
			player_datum *other_player = player_iterator.get_datum();

			if (other_player->configuration.team_index != NONE &&
				(other_player->unit_index != NONE || !game_engine_player_is_out_of_lives(player_iterator.get_index()) && !game_engine_player_is_out(player_iterator.get_index())))
			{
				team_player_counts[other_player->configuration.team_index]++;
			}
		}

		long smallest_team_size = k_maximum_players;
		for (team_index = 0; team_index < k_multiplayer_team_count; team_index++)
		{
			if (game_engine_is_team_active(team_index))
			{
				smallest_team_size = MIN(smallest_team_size, team_player_counts[team_index]);
			}
		}

		smallest_team_size = MAX(smallest_team_size, 2);
		if (smallest_team_size < team_player_counts[player->configuration.team_index])
		{
			long living_player_count = 0;
			long waiting_player_count = 0;

			player_iterator.begin();
			while (player_iterator.next())
			{
				player_datum *other_player = player_iterator.get_datum();

				if (player->configuration.team_index == other_player->configuration.team_index && other_player != player)
				{
					if (other_player->unit_index == NONE && game_engine_player_is_out_of_lives(player_iterator.get_index()))
					{
					}
					else if (other_player->unit_index != NONE)
					{
						living_player_count++;
					}
					else if (other_player->multiplayer.time_of_death > player->multiplayer.time_of_death ||
						other_player->multiplayer.time_of_death == player->multiplayer.time_of_death && DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index) < DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index()))
					{
					}
					else
					{
						waiting_player_count++;
					}
				}
			}

			long open_spawn_count = smallest_team_size - living_player_count;
			if (open_spawn_count > 0 && waiting_player_count < open_spawn_count)
			{
				player_is_out = false;
			}
		}
		else
		{
			player_is_out = false;
		}
	}

	return player_is_out;
}

bool game_engine_player_is_out_of_lives(long player_index)
{
	bool out_of_lives = false;

	if (current_game_variant()->lives_per_round > 0)
	{
		player_datum *player = player_get(player_index);
		if (player->unit_index == NONE && player->multiplayer.remaining_lives == 0)
		{
			out_of_lives = true;
		}
	}

	return out_of_lives;
}

bool game_engine_team_is_out_of_lives(long team_index)
{
	bool out_of_lives = false;

	if (game_engine_has_teams() && current_game_variant()->lives_per_round > 0)
	{
		c_player_in_game_iterator player_iterator;

		out_of_lives = true;
		player_iterator.begin();
		while (player_iterator.next())
		{
			if (player_iterator.get_datum()->configuration.team_index == team_index)
			{
				if (player_iterator.get_datum()->unit_index == NONE)
				{
					if (player_iterator.get_datum()->multiplayer.remaining_lives != 0)
					{
						out_of_lives = false;
						break;
					}
				}
				else
				{
					out_of_lives = false;
					break;
				}
			}
		}
	}

	return out_of_lives;
}

void game_engine_reset_player_respawn_timers(void)
{
	c_player_in_game_iterator player_iterator;

	player_iterator.begin();
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();
		long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index());
		s_player_waypoint_data *waypoint = &game_engine_globals->player_waypoint_data[absolute_player_index];

		player->respawn_timer = 0;
		waypoint->last_living_location_valid = false;
		simulation_action_game_engine_player_update((short)absolute_player_index, FLAG(_simulation_game_engine_player_update_respawn_timer_and_dead_location_bit));
	}
}

void game_engine_reset_stats_for_round_switch(void)
{
	c_game_statborg *statborg = game_engine_get_statborg();
	if (statborg)
	{
		game_engine_get_statborg()->stats_reset_for_round_switch();
	}

	game_engine_scoring_update_leaders_make_dirty();
}

bool game_engine_should_spawn_player(long player_index)
{
	bool should_spawn_player = true;

	match_assert(THIS_FILE, 5913, game_is_authoritative());

	if (current_game_engine())
	{
		player_datum *player = player_get(player_index);

		if (!game_engine_player_is_playing(player_index))
		{
			should_spawn_player = false;
		}
		else if (!game_engine_in_round())
		{
			should_spawn_player = false;
		}
		else
		{
			if (player->respawn_timer > 0)
			{
				if (player->respawn_timer == game_seconds_integer_to_ticks(3) ||
					player->respawn_timer == game_seconds_integer_to_ticks(2) ||
					player->respawn_timer == game_seconds_integer_to_ticks(1))
				{
					s_game_engine_event_data event_data;

					game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_respawn_tick, &event_data);
					event_data.cause_player_index = player_index;
					event_data.audience_player_index = player_index;
					game_engine_send_event(&event_data);
				}
				else if (player->respawn_timer == 1)
				{
					s_game_engine_event_data event_data;

					game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_respawn_final_tick, &event_data);
					event_data.cause_player_index = player_index;
					event_data.audience_player_index = player_index;
					game_engine_send_event(&event_data);
				}

				player->respawn_timer--;
				player->respawn_timer_seconds = player->respawn_timer / game_tick_rate();
				player->respawn_timer_seconds = PIN(player->respawn_timer_seconds, 0, 1023);
				simulation_action_game_engine_player_update((short)DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index), FLAG(_simulation_game_engine_player_update_respawn_timer_bit));
			}

			should_spawn_player = player->respawn_timer == 0;
		}

		if (should_spawn_player && game_engine_round_time_get() > 3 && game_engine_round_time_get() % 32 != DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index) % 32)
		{
			should_spawn_player = false;
		}
	}

	return should_spawn_player;
}

bool game_engine_running(void)
{
	bool result = current_game_engine() != NULL;

	return result;
}

real game_engine_get_damage_multiplier(long attacker_player_index, long defender_player_index)
{
	real multiplier = 1.0f;

	if (current_game_engine() && attacker_player_index != defender_player_index)
	{
		multiplier = 1.0f;

#ifndef TAG_BUILD
		if (attacker_player_index != NONE)
		{
			player_datum *attacker = player_get(attacker_player_index);

			switch (attacker->configuration.handicap_level)
			{
			case _user_interface_controller_handicap_none:
				multiplier *= 1.0f;
				break;
			case _user_interface_controller_handicap_minor:
				multiplier *= 0.75f;
				break;
			case _user_interface_controller_handicap_moderate:
				multiplier *= 0.5f;
				break;
			case _user_interface_controller_handicap_severe:
				multiplier *= 0.25f;
				break;
			}
		}

#endif
		if (attacker_player_index != NONE && defender_player_index != NONE)
		{
			if (game_engine_test_trait(attacker_player_index, _game_trait_extra_damage))
			{
				multiplier *= 1.5f;
			}

			if (game_engine_test_trait(defender_player_index, _game_trait_damage_resistant))
			{
				multiplier *= 0.5f;
			}

			if (player_get(defender_player_index)->recently_spawned_timer > 0)
			{
				multiplier *= 0.1f;
			}

			if (!current_game_variant()->game_engine_flags.test(_game_engine_friendly_fire_bit) &&
				!game_engine_team_is_enemy(player_get(attacker_player_index)->configuration.team_index, player_get(defender_player_index)->configuration.team_index))
			{
				multiplier = 0.0f;
			}
		}
	}

	return multiplier;
}

bool game_engine_team_is_enemy(short our_team, short other_team)
{
	bool enemy = false;

	if (current_game_engine())
	{
		enemy = current_game_engine()->team_is_enemy(our_team, other_team);
	}

	return enemy;
}

#ifdef TAG_BUILD
void game_engine_handle_tag_changes(void)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	long multiplayer_globals_index = game_globals->multiplayer_globals.index;

	if (multiplayer_globals_index != NONE && tag_is_orphan(multiplayer_globals_index))
	{
		game_engine_build_spawn_zone_globals();
	}
}
#endif

void game_engine_multiplayer_weapon_register(long weapon_index, short multiplayer_weapon_identifier)
{
	if (current_game_engine())
	{
		weapon_datum *weapon = weapon_get(weapon_index);

		match_assert(THIS_FILE, 6069, multiplayer_weapon_identifier>=0 && multiplayer_weapon_identifier<k_multiplayer_maximum_weapon_identifiers);
		match_vassert(THIS_FILE, 6070, !weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit), "!TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_tracking_bit)");
		match_assert(THIS_FILE, 6071, weapon->weapon.multiplayer_weapon_identifier==NONE);

		if (game_engine_globals->multiplayer_weapon_count < NUMBEROF(game_engine_globals->multiplayer_weapons))
		{
			s_multiplayer_weapon_tracker *tracker;
			long tracker_index = game_engine_globals->multiplayer_weapon_count++;
			tracker = &game_engine_globals->multiplayer_weapons[tracker_index];

			weapon->weapon.flags.set(_weapon_multiplayer_tracking_bit, true);
			weapon->weapon.multiplayer_weapon_identifier = multiplayer_weapon_identifier;
			simulation_action_object_update(weapon_index, FLAG(_simulation_weapon_update_multiplayer_weapon_identifier_bit));

			tracker->weapon_index = weapon_index;
			tracker->multiplayer_weapon_identifier = multiplayer_weapon_identifier;
			tracker->owner_unit_index = NONE;
			tracker->owner_player_index = NONE;
			current_game_engine()->multiplayer_weapon_register(weapon_index);

			if (weapon->item.inventory_unit_index != NONE)
			{
				game_engine_multiplayer_weapon_picked_up(weapon_index, weapon->item.inventory_unit_index);
			}
		}
		else
		{
			error(_error_silent, "game_engine_multiplayer_weapon_register: unable to register %s #%d, overflowed max count (%d)",
				object_describe(weapon_index), weapon->weapon.multiplayer_weapon_identifier, NUMBEROF(game_engine_globals->multiplayer_weapons));
		}
	}
}

void game_engine_multiplayer_weapon_deregister(long weapon_index)
{
	if (current_game_engine())
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		s_multiplayer_weapon_tracker *tracker = game_engine_multiplayer_weapon_get_internal(weapon_index);
		long tracker_index;

		match_assert(THIS_FILE, 6121, tracker);
		if (tracker->owner_unit_index != NONE)
		{
			game_engine_multiplayer_weapon_drop_internal(weapon_index, weapon->item.inventory_unit_index);
		}
		match_vassert(THIS_FILE, 6128, !weapon->weapon.flags.test(_weapon_multiplayer_inventory_flag), "!TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag)");
		match_assert(THIS_FILE, 6129, tracker->owner_unit_index==NONE);
		match_assert(THIS_FILE, 6130, tracker->owner_player_index==NONE);

		current_game_engine()->multiplayer_weapon_deregister(weapon_index);
		weapon->weapon.flags.set(_weapon_multiplayer_tracking_bit, false);
		weapon->weapon.multiplayer_weapon_identifier = NONE;
		simulation_action_object_update(weapon_index, FLAG(_simulation_weapon_update_multiplayer_weapon_identifier_bit));

		tracker_index = tracker - &game_engine_globals->multiplayer_weapons[0];
		match_assert(THIS_FILE, 6146, tracker_index>=0 && tracker_index<game_engine_globals->multiplayer_weapon_count && tracker_index<NUMBEROF(game_engine_globals->multiplayer_weapons));
		if (tracker_index < game_engine_globals->multiplayer_weapon_count - 1)
		{
			game_engine_globals->multiplayer_weapons[tracker_index] = game_engine_globals->multiplayer_weapons[game_engine_globals->multiplayer_weapon_count - 1];
		}
		game_engine_globals->multiplayer_weapon_count--;
	}
}

void game_engine_multiplayer_weapon_picked_up(long weapon_index, long unit_index)
{
	if (current_game_engine())
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		unit_datum *unit = unit_get(unit_index);
		s_multiplayer_weapon_tracker *tracker = game_engine_multiplayer_weapon_get_internal(weapon_index);

		match_vassert(THIS_FILE, 6170, weapon->item.flags.test(_item_in_unit_inventory_bit), "TEST_FLAG(weapon->item.flags, _item_in_unit_inventory_bit)");
		match_assert(THIS_FILE, 6171, weapon->item.inventory_unit_index==unit_index);
		match_vassert(THIS_FILE, 6174, !weapon->weapon.flags.test(_weapon_multiplayer_inventory_flag), "!TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag)");
		match_assert(THIS_FILE, 6175, tracker->owner_unit_index==NONE);
		match_assert(THIS_FILE, 6176, tracker->owner_player_index==NONE);

		tracker->owner_unit_index = unit_index;
		tracker->owner_player_index = unit->unit.player_index;
		weapon->weapon.flags.set(_weapon_multiplayer_inventory_flag, true);
		current_game_engine()->multiplayer_weapon_picked_up(weapon_index, unit_index);
	}
}

void game_engine_multiplayer_weapon_dropped(long weapon_index, long unit_index)
{
	if (current_game_engine())
	{
		weapon_datum *weapon = weapon_get(weapon_index);

		match_vassert(THIS_FILE, 6201, !weapon->item.flags.test(_item_in_unit_inventory_bit), "!TEST_FLAG(weapon->item.flags, _item_in_unit_inventory_bit)");
		match_assert(THIS_FILE, 6202, weapon->item.inventory_unit_index==NONE);
		game_engine_multiplayer_weapon_drop_internal(weapon_index, unit_index);
	}
}

void game_engine_multiplayer_weapon_handle_player_change(long weapon_index)
{
	if (current_game_engine())
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		s_multiplayer_weapon_tracker *tracker = game_engine_multiplayer_weapon_get_internal(weapon_index);

		match_assert(THIS_FILE, 6221, tracker->owner_unit_index==weapon->item.inventory_unit_index);
		if (tracker->owner_unit_index != NONE)
		{
			unit_datum *unit = unit_get(tracker->owner_unit_index);

			tracker->owner_player_index = unit->unit.player_index;
		}
	}
}

void game_engine_multiplayer_weapon_reset(long weapon_index, real_point3d const *position)
{
	if (current_game_engine())
	{
		weapon_datum *weapon = weapon_get(weapon_index);

		match_vassert(THIS_FILE, 6241, weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit), "TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_tracking_bit)");
		match_assert(THIS_FILE, 6242, weapon->weapon.multiplayer_weapon_identifier>=0 && weapon->weapon.multiplayer_weapon_identifier<k_multiplayer_maximum_weapon_identifiers);
		if (weapon->weapon.flags.test(_weapon_multiplayer_inventory_flag))
		{
			match_assert(THIS_FILE, 6248, weapon->item.inventory_unit_index!=NONE);
			unit_force_drop_weapon(weapon->item.inventory_unit_index, weapon_index, true);
		}
		match_vassert(THIS_FILE, 6253, !weapon->weapon.flags.test(_weapon_multiplayer_inventory_flag), "!TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag)");
		match_assert(THIS_FILE, 6254, weapon->item.inventory_unit_index==NONE);
		match_assert(THIS_FILE, 6255, weapon->object.parent_object_index==NONE);

		object_set_position(weapon_index, position, global_forward3d, global_up3d, NULL);
		object_reset(weapon_index);
		render_object_invalidate_render_state(weapon_index);
		weapon->item.last_relevant_time = NONE;
		weapon->item.ignore_object_index = NONE;
	}
}

static s_multiplayer_weapon_tracker *game_engine_multiplayer_weapon_get_internal(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	s_multiplayer_weapon_tracker *tracker = NULL;

	match_assert(THIS_FILE, 6279, current_game_engine());
	match_vassert(THIS_FILE, 6282, weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit), "TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_tracking_bit)");
	match_assert(THIS_FILE, 6283, weapon->weapon.multiplayer_weapon_identifier>=0 && weapon->weapon.multiplayer_weapon_identifier<k_multiplayer_maximum_weapon_identifiers);
	for (long tracker_index = 0; tracker_index < game_engine_globals->multiplayer_weapon_count; tracker_index++)
	{
		if (game_engine_globals->multiplayer_weapons[tracker_index].weapon_index == weapon_index)
		{
			match_assert(THIS_FILE, 6290, tracker==NULL);
			tracker = &game_engine_globals->multiplayer_weapons[tracker_index];
			match_assert(THIS_FILE, 6294, tracker->multiplayer_weapon_identifier==weapon->weapon.multiplayer_weapon_identifier);
		}
	}
	match_assert(THIS_FILE, 6299, tracker!=NULL);

	return tracker;
}

s_multiplayer_weapon_tracker const *game_engine_multiplayer_weapon_get(short multiplayer_weapon_identifier)
{
	s_multiplayer_weapon_tracker *tracker = NULL;

	if (current_game_engine())
	{
		for (long tracker_index = 0; tracker_index < game_engine_globals->multiplayer_weapon_count; tracker_index++)
		{
			if (game_engine_globals->multiplayer_weapons[tracker_index].multiplayer_weapon_identifier == multiplayer_weapon_identifier)
			{
				tracker = &game_engine_globals->multiplayer_weapons[tracker_index];
				match_assert(THIS_FILE, 6319, tracker->weapon_index!=NONE);
				break;
			}
		}
	}

	return tracker;
}

static void game_engine_multiplayer_weapon_drop_internal(long weapon_index, long unit_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	s_multiplayer_weapon_tracker *tracker = game_engine_multiplayer_weapon_get_internal(weapon_index);

	match_assert(THIS_FILE, 6335, current_game_engine());
	match_vassert(THIS_FILE, 6342, weapon->weapon.flags.test(_weapon_multiplayer_inventory_flag), "TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag)");
	match_assert(THIS_FILE, 6343, tracker->owner_unit_index!=NONE);
	match_assert(THIS_FILE, 6344, tracker->owner_unit_index==unit_index);

	weapon->weapon.flags.set(_weapon_multiplayer_inventory_flag, false);
	tracker->owner_unit_index = NONE;
	tracker->owner_player_index = NONE;
	current_game_engine()->multiplayer_weapon_dropped(weapon_index, unit_index);
}

void game_engine_multiplayer_weapons_delete_all(void)
{
	long weapon_indices[k_maximum_multiplayer_weapons];
	long weapon_count = 0;

	for (long tracker_index = 0; tracker_index < game_engine_globals->multiplayer_weapon_count; tracker_index++)
	{
		match_assert(THIS_FILE, 6370, weapon_count<NUMBEROF(weapon_indices));
		weapon_indices[weapon_count++] = game_engine_globals->multiplayer_weapons[tracker_index].weapon_index;
	}

	for (long weapon_num = 0; weapon_num < weapon_count; weapon_num++)
	{
		game_engine_multiplayer_weapon_deregister(weapon_indices[weapon_num]);
		object_delete(weapon_indices[weapon_num]);
	}
}

#ifdef DEBUG
static void game_engine_multiplayer_weapons_verify(void)
{
	c_object_iterator<weapon_datum> iterator;

	iterator.begin(_object_mask_weapon, 0);
	while (iterator.next())
	{
		weapon_datum *weapon = iterator.get_datum();

		if (weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit))
		{
			s_multiplayer_weapon_tracker *tracker = game_engine_multiplayer_weapon_get_internal(iterator.get_index());

			match_assert(THIS_FILE, 6406, tracker->weapon_index==iterator.get_index());
			match_assert(THIS_FILE, 6407, tracker->multiplayer_weapon_identifier==weapon->weapon.multiplayer_weapon_identifier);
			match_assert(THIS_FILE, 6408, tracker->owner_unit_index==weapon->item.inventory_unit_index);
			if (tracker->owner_unit_index == NONE)
			{
				match_assert(THIS_FILE, 6411, tracker->owner_player_index==NONE);
			}
			else
			{
				match_assert(THIS_FILE, 6415, tracker->owner_player_index==unit_get(tracker->owner_unit_index)->unit.player_index);
			}
		}
	}

	for (long tracker_index = 0; tracker_index < game_engine_globals->multiplayer_weapon_count; tracker_index++)
	{
		weapon_datum *weapon = weapon_get(game_engine_globals->multiplayer_weapons[tracker_index].weapon_index);

		match_vassert(THIS_FILE, 6429, weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit), "TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_tracking_bit)");
	}
}
#endif

void game_engine_rasterize_message(wchar_t const *message, real alpha, real_point2d const *position)
{
	bool split_screen = render_globals.player_window_count > 1;
	e_font_id font = split_screen ? _split_screen_hud_message_font : _full_screen_hud_message_font;
	real_argb_color color;
	real_argb_color shadow_color;
	rectangle2d bounds = render.camera.window_bounds;
	short line_height = font_get_line_height(font);
	real_point2d local_location;

#ifdef TAG_BUILD
	color.rgb.red = 1.0f;
	color.rgb.green = 1.0f;
	color.rgb.blue = 1.0f;
	color.alpha = alpha;
	shadow_color.rgb = *global_real_rgb_black;
	shadow_color.alpha = alpha;
#else
	color.rgb = *default_hud_color(render.user_index);
	color.alpha = get_global_hud_fade(render.user_index) * alpha;
	shadow_color.rgb = *global_real_rgb_black;
	shadow_color.alpha = get_global_hud_fade(render.user_index) * alpha;
#endif

	local_location.x = position->x - render.camera.viewport_bounds.x0;
	local_location.y = position->y - render.camera.viewport_bounds.y0;
	bounds.x0 = (short)(local_location.x - 300.0f);
	bounds.x1 = (short)(local_location.x + 300.0f);
	bounds.y0 = (short)(local_location.y - line_height);
	bounds.y1 = (short)local_location.y;

	draw_string_set_draw_mode(font, _text_style_plain, _text_justification_center, 0, &color, &shadow_color);
	draw_string_set_color(&color);
	rasterizer_draw_wchar_string_lite(&bounds, message);
	draw_string_reset_state();
}

bool game_engine_scoring_allowed(void)
{
	bool can_score = false;

	if (!game_is_predicted())
	{
		if (game_engine_globals->current_state == _game_engine_state_in_round && game_engine_globals->desired_state == _game_engine_state_in_round)
		{
			can_score = true;
		}
	}
	else
	{
		error(_error_category_multiplayer, _error_silent, "game_engine_scoring_allowed called on a client! not allowed!!");
	}

	return can_score;
}

long game_engine_get_game_object_list(void)
{
	long object_list_index = object_list_new();

	if (object_list_index != NONE && current_game_engine())
	{
		for (long tracker_index = 0; tracker_index < game_engine_globals->multiplayer_weapon_count; tracker_index++)
		{
			match_assert(THIS_FILE, 6537, game_engine_globals->multiplayer_weapons[tracker_index].weapon_index!=NONE);
			object_list_add(object_list_index, game_engine_globals->multiplayer_weapons[tracker_index].weapon_index);
		}
	}

	return object_list_index;
}

void game_engine_handle_deleted_object(long object_index)
{
	object_datum *object = object_get(object_index);

	if (TEST_FLAG(_object_mask_weapon, object->object.object_identifier.get_type()))
	{
		weapon_datum *weapon = (weapon_datum *)object;

		if (weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit))
		{
			game_engine_multiplayer_weapon_deregister(object_index);
		}
	}
}

void game_engine_unit_entered_vehicle(long unit_index, long vehicle_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (game_is_multiplayer() && !game_is_predicted() && unit->unit.player_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		unit_datum *parent = unit_get(vehicle_index);
		unit_definition *parent_def = unit_definition_get(parent->definition_index);
		unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6577, parent_def)->unit.seats, unit->unit.parent_seat_index, unit_seat);

		if (parent_seat->flags.test(_unit_seat_boarding_bit))
		{
			s_game_engine_event_data event_data;

			game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_boarded_vehicle, &event_data);
			game_engine_set_event_cause_player_and_team(unit->unit.player_index, &event_data);
			game_engine_send_event(&event_data);
			game_results_medal_increment(DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index), _game_results_medal_boarded_vehicle, 1);
		}
	}
}

void game_engine_player_nearby_item(long player_index, long item_index)
{
	if (current_game_engine())
	{
		item_datum *item = item_get(item_index);

		if (TEST_FLAG(_object_mask_weapon, item->object.object_identifier.get_type()))
		{
			struct weapon_definition *weapon_definition = weapon_definition_get(item->definition_index);
			match_assert(THIS_FILE, 6602, weapon_definition);

			if (weapon_definition->weapon.multiplayer_weapon_type != _weapon_multiplayer_type_none)
			{
				current_game_engine()->player_nearby_multiplayer_weapon(player_index, item_index);
			}
			else
			{
				item_mark_relevance(item_index);
			}
		}
	}
}

void game_engine_add_starting_equipment(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	long frag_grenade_maximum_count;
	long plasma_grenade_maximum_count;
	long frag_count;
	long plasma_count;

	{
		s_game_globals_grenade *frag_grenade = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), grenades, _unit_grenade_human_fragmentation, s_game_globals_grenade);
		s_game_globals_grenade *plasma_grenade = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), grenades, _unit_grenade_covenant_plasma, s_game_globals_grenade);

		frag_grenade_maximum_count = frag_grenade == NULL ? 0 : frag_grenade->maximum_count;
		plasma_grenade_maximum_count = plasma_grenade == NULL ? 0 : plasma_grenade->maximum_count;
	}

	if (TEST_FLAG(game_engine_globals->flags, _game_engine_minimal_lighting_bit))
	{
		frag_grenade_maximum_count = 1;
		plasma_grenade_maximum_count = 1;
	}
	else
	{
		frag_grenade_maximum_count = 2;
		plasma_grenade_maximum_count = 2;
	}

	frag_count = frag_grenade_maximum_count;
	plasma_count = 0;
	handle_scenario_default_starting_equipment(unit_index, &frag_count, &plasma_count);
	if (!current_game_variant()->game_engine_flags.test(_game_engine_starting_grenades_bit))
	{
		frag_count = 0;
		plasma_count = 0;
	}

	switch (current_game_variant()->weapon_set)
	{
	case _game_variant_weapon_set_plasma:
	case _game_variant_weapon_set_covenant:
		plasma_count += frag_count;
		frag_count = 0;
		break;
	case _game_variant_weapon_set_human:
		frag_count += plasma_count;
		plasma_count = 0;
		break;
	}

	frag_count = MIN(frag_count, frag_grenade_maximum_count);
	plasma_count = MIN(plasma_count, plasma_grenade_maximum_count);
	unit->unit.grenade_counts[_unit_grenade_human_fragmentation] = (char)frag_count;
	unit->unit.grenade_counts[_unit_grenade_covenant_plasma] = (char)plasma_count;
	simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_grenade_counts_bit));
}

void game_engine_render_nav_points(long user_index)
{
	if (current_game_engine() && user_index != NONE)
	{
		current_game_engine()->render_nav_points(user_index);
	}
}

void game_engine_parse_utf_character(e_utf32 character, wchar_t *buffer, long size)
{
	switch (character)
	{
	case k_round_time_left_utf_character:
	{
		c_static_wchar_string<512> text;
		long time_left_in_seconds = game_engine_globals->round_timer_in_seconds > 0 ? game_engine_globals->round_timer_in_seconds : 0;

		seconds_to_unicode_time_string(time_left_in_seconds, &text);
		usnzprintf(buffer, size, L"%s", text.get_string());
	}
	break;
	default:
		usnzprintf(buffer, size, L"invalid game engine character");
		break;
	}
}

bool game_engine_has_teams(void)
{
	bool has_teams = false;

	if (game_engine_running())
	{
		has_teams = current_game_variant()->game_engine_flags.test(_game_engine_teams_enabled_bit);
	}

	return has_teams;
}

bool game_engine_hud_should_render_team_indicators(void)
{
	bool should_render = false;

	if (game_engine_running())
	{
	}

	return should_render;
}

bool game_engine_player_has_shield(long player_index)
{
	bool result = true;

	if (game_engine_running())
	{
		if (player_index != NONE)
		{
#ifdef TAG_BUILD
			if (current_game_variant()->game_engine_index == _game_engine_type_juggernaut)
#else
			if (current_game_variant()->game_engine_index == _game_engine_type_juggernaut && player_is_juggernaut(player_index))
#endif
			{
				if (TEST_FLAG(current_game_variant()->game_engine_variant.juggernaut.flags, _juggernaut_variant_overshields_bit))
				{
					result = true;
				}
				else
				{
					result = current_game_variant()->shield_setting != _game_variant_shield_setting_no_shields;
				}
			}
			else
			{
				result = current_game_variant()->shield_setting != _game_variant_shield_setting_no_shields;
			}
		}
	}

	return result;
}

static long weapon_definition_index_to_list_index(long definition_index)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6794, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
	long list_index = NONE;

	match_assert(THIS_FILE, 6797, runtime_data);

	if (runtime_data->weapons.count > 0)
	{
		for (long weapon_index = 0; weapon_index < runtime_data->weapons.count; weapon_index++)
		{
			tag_reference *element = TAG_BLOCK_GET_ELEMENT(&runtime_data->weapons, weapon_index, tag_reference);
			long weapon_definition_index = element->index;

			if (definition_index == weapon_definition_index)
			{
				list_index = weapon_index;
				break;
			}
		}
	}

	return list_index;
}

static long list_index_to_weapon_definition_index(long list_index)
{
	long definition_index = NONE;

	if (list_index != NONE)
	{
		s_game_globals *game_globals = scenario_get_game_globals();

		definition_index = game_globals_get_weapon(game_globals, list_index);
	}

	return definition_index;
}

static void game_engine_update_player_states(void)
{
	for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
	{
		long player_index = player_index_from_user_index(user_index);

		if (player_index != NONE)
		{
			long current_player_state = game_engine_get_player_state_index(player_index);

			if (current_player_state != local_game_engine_globals.user_player_state_data[user_index].current_state_index)
			{
				s_game_globals *globals = scenario_get_game_globals();
				s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
				s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6850, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
				long response_index;

				local_game_engine_globals.user_player_state_data[user_index].current_state_index = current_player_state;
				local_game_engine_globals.user_player_state_data[user_index].current_state_timer = 0;
				local_game_engine_globals.user_player_state_data[user_index].current_state_response_index = NONE;
				match_assert(THIS_FILE, 6859, runtime_data);
				for (response_index = 0; response_index < runtime_data->status_responses.count; response_index++)
				{
					s_game_engine_status_response *response = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6862, runtime_data)->status_responses, response_index, s_game_engine_status_response);

					if (response->state == current_player_state)
					{
						local_game_engine_globals.user_player_state_data[user_index].current_state_response_index = response_index;
						break;
					}
				}
			}
		}
	}
}

static void game_engine_update_player_netdebug_state(void)
{
	if (game_is_authoritative() && game_time_get() >= game_engine_globals->last_netdebug_update_time + game_seconds_integer_to_ticks(3))
	{
#ifndef TAG_BUILD
		for (long player_absolute_index = 0; player_absolute_index < k_maximum_players; player_absolute_index++)
		{
			simulation_action_game_engine_player_update((short)player_absolute_index, FLAG(_simulation_game_engine_player_update_network_debug_bit));
		}
#endif
		game_engine_globals->last_netdebug_update_time = game_time_get();
	}
}

void game_engine_update_player_sitting_out(void)
{
	if (game_is_authoritative())
	{
		c_player_in_game_iterator player_iterator;

		player_iterator.begin();
		while (player_iterator.next())
		{
			long player_index = player_iterator.get_index();
			player_datum *player = player_iterator.get_datum();
			bool out = false;

			if (game_engine_player_is_out(player_index) || game_engine_player_is_out_to_force_even_teams(player_index))
			{
				out = true;
			}

			if (out != TEST_FLAG(player->flags, _player_sitting_out_bit))
			{
				SET_FLAG(player->flags, _player_sitting_out_bit, out);
				simulation_action_game_engine_player_update((short)DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index), FLAG(_simulation_game_engine_player_update_sitting_out_bit));
			}
		}
	}
}

static long game_engine_get_player_state_index(long player_index)
{
	bool state_is_overridable = false;
	long state_index = current_game_engine()->get_player_state_index(player_index, &state_is_overridable);

	if (state_is_overridable || state_index == NONE)
	{
		if (game_is_finished())
		{
			bool winning;
			bool tied_for_win;

			game_engine_get_winning_status(player_index, &winning, &tied_for_win);
			if (winning && !tied_for_win)
			{
				state_index = _game_engine_status_game_over_won;
			}
			else if (winning && tied_for_win)
			{
				state_index = _game_engine_status_game_over_tied;
			}
			else
			{
				state_index = _game_engine_status_game_over_lost;
			}
		}
		else
		{
			player_datum *player = player_get(player_index);
			long time_left_in_seconds = game_engine_globals->round_timer_in_seconds;

			if (player->unit_index == NONE)
			{
				if (player->configuration.team_index == NONE)
				{
					state_index = _game_engine_status_observing;
				}
				else if (game_engine_player_is_out_of_lives(player_index))
				{
					state_index = _game_engine_status_out_of_lives;
				}
				else if (TEST_FLAG(player->flags, _player_sitting_out_bit))
				{
					state_index = _game_engine_status_sitting_out;
				}
				else if (player->respawn_timer >= 0)
				{
					state_index = _game_engine_status_respawning_soon;
				}
			}
			else if (player->multiplayer.with_unit_timer < game_seconds_integer_to_ticks(3) && current_game_variant()->lives_per_round != 0)
			{
				long lives_remaining = player->multiplayer.remaining_lives;

				if (lives_remaining == 1)
				{
					state_index = _game_engine_limited_lives_left_final;
				}
				else if (lives_remaining == 2)
				{
					state_index = _game_engine_limited_lives_left_single;
				}
				else
				{
					state_index = _game_engine_limited_lives_left_multiple;
				}
			}
			else if (game_engine_round_time_get() < game_seconds_integer_to_ticks(3))
			{
				state_index = _game_engine_status_recently_started;
			}
			else if (time_left_in_seconds != NONE && time_left_in_seconds != 0 && time_left_in_seconds < 5)
			{
				state_index = _game_engine_status_switching_sides_soon;
			}
			else if (state_index == NONE)
			{
				bool winning;
				bool tied_for_win;
				bool score_is_unlimited = current_game_variant()->score_to_win_round == 0;

				game_engine_get_winning_status(player_index, &winning, &tied_for_win);
				if (winning && !tied_for_win)
				{
					state_index = score_is_unlimited ? _game_engine_status_playing_winning_unlimited : _game_engine_status_playing_winning;
				}
				else if (winning && tied_for_win)
				{
					state_index = score_is_unlimited ? _game_engine_status_playing_tied_unlimited : _game_engine_status_playing_tied;
				}
				else
				{
					state_index = score_is_unlimited ? _game_engine_status_playing_losing_unlimited : _game_engine_status_playing_losing;
				}
			}
		}
	}

	return state_index;
}

static void game_engine_get_winning_status(long player_index, bool *winning, bool *tied)
{
	player_datum *player = player_get(player_index);
	bool player_is_winning = true;
	bool player_is_tied = false;

	if (game_engine_has_teams())
	{
		long player_team_score = game_engine_get_team_score(player->configuration.team_index);

		for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
		{
			if (team_index != player->configuration.team_index && game_engine_is_team_ever_active(team_index))
			{
				long other_team_score = game_engine_get_team_score(team_index);
				long comparison = game_engine_compare_scores(player_team_score, other_team_score);

				if (comparison == 0)
				{
					player_is_tied = true;
				}
				if (comparison > 0)
				{
					player_is_winning = false;
					break;
				}
			}
		}
	}
	else
	{
		long current_player_score = game_engine_get_player_score(player_index);
		c_player_in_game_iterator player_iterator;

		player_iterator.begin();
		while (player_iterator.next())
		{
			if (player_iterator.get_index() != player_index)
			{
				long other_player_score = game_engine_get_player_score(player_iterator.get_index());
				long comparison = game_engine_compare_scores(current_player_score, other_player_score);

				if (comparison == 0)
				{
					player_is_tied = true;
				}
				if (comparison > 0)
				{
					player_is_winning = false;
					break;
				}
			}
		}
	}

	if (player_is_winning)
	{
		*winning = player_is_winning;
		*tied = player_is_tied;
	}
	else
	{
		*winning = false;
		*tied = false;
	}
}

static bool game_engine_player_is_nearby(real_point3d const *point, real distance)
{
	c_player_with_unit_iterator player_iterator;
	real squared_distance = distance * distance;
	bool player_nearby = false;

	player_iterator.begin();
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();
		unit_datum *unit = unit_get(player->unit_index);

		if (distance_squared3d(&unit->object.bounding_sphere_center, point) < squared_distance)
		{
			player_nearby = true;
			break;
		}
	}

	return player_nearby;
}

bool game_engine_hud_get_state_message(long player_index, wchar_t *buffer, long buffer_length, bool for_hud_rendering)
{
	player_datum *player = player_get(player_index);
	long user_index = player->user_index;
	bool result = false;

	if (current_game_engine())
	{
		if (game_engine_globals->current_state == _game_engine_state_in_round)
		{
			if (local_game_engine_globals.user_player_state_data[user_index].current_state_index != NONE &&
				local_game_engine_globals.user_player_state_data[user_index].current_state_response_index != NONE)
			{
				s_game_globals *globals = scenario_get_game_globals();
				s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
				s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7071, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
				s_game_engine_status_response *response = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7072, runtime_data)->status_responses, local_game_engine_globals.user_player_state_data[user_index].current_state_response_index, s_game_engine_status_response);
				string_id state_message = game_engine_has_teams() ? response->team_message : response->ffa_message;
				bool should_render = true;

				if (for_hud_rendering)
				{
					long state_index = local_game_engine_globals.user_player_state_data[user_index].current_state_index;

					if (state_index == _game_engine_status_playing_winning_unlimited || state_index == _game_engine_status_playing_winning || state_index == _game_engine_status_playing_tied_unlimited || state_index == _game_engine_status_playing_tied || state_index == _game_engine_status_playing_losing_unlimited || state_index == _game_engine_status_playing_losing)
					{
						should_render = false;
					}
				}

				if (should_render && state_message != _string_id_invalid && state_message != _string_id_empty_string)
				{
					c_static_wchar_string<512> raw_string;

					string_list_get_normal_string(runtime_data->multiplayer_text.index, state_message, &raw_string);
					build_multiplayer_string(raw_string, NULL, buffer_length, buffer);
					result = true;
				}
				else
				{
					buffer[0] = 0;
				}
			}
			else
			{
				buffer[0] = 0;
			}
		}
		else if (game_is_finished())
		{
			c_static_wchar_string<512> temp;

			game_engine_get_universal_string(_string_id_mp_game_over, &temp);
			usnzprintf(buffer, buffer_length, temp.get_string());
			result = true;
		}
		else if (game_engine_globals->current_state == _game_engine_state_post_round)
		{
			c_static_wchar_string<512> temp;

			game_engine_get_universal_string(_string_id_mp_round_over, &temp);
			usnzprintf(buffer, buffer_length, temp.get_string());
			result = true;
		}
		else if (game_engine_globals->current_state == _game_engine_state_between_rounds)
		{
			c_static_wchar_string<512> temp;

			game_engine_get_universal_string(_string_id_mp_waiting_for_next_round, &temp);
			usnzprintf(buffer, buffer_length, temp.get_string());
			result = true;
		}
	}

	return result;
}

bool game_engine_get_change_colors(s_player_appearance *appearance, short team_index, real_rgb_color *colors)
{
	long team_index_override = NONE;
#ifndef TAG_BUILD
	bool custom_colors_used = team_index == NONE;
#endif
	bool game_engine_active = false;

	/* the trailing false is needed for the match */
	if (game_engine_running() || appearance->emblem_info.flags.test(_emblem_info_flag_always_visible) || false)
	{
		if (game_engine_has_teams() && team_index >= 0 && team_index < k_multiplayer_team_count)
		{
			team_index_override = team_index;
		}
		game_engine_active = true;
	}
#ifndef TAG_BUILD

	network_get_player_colors((short)team_index_override, custom_colors_used, appearance, colors);
#endif

	return game_engine_active;
}

bool game_engine_get_hud_interface_state(long user_index, game_engine_interface_state *state_data)
{
	c_game_statborg *statborg = game_engine_get_statborg();
	long player_index = player_index_from_user_index(user_index);
	bool success = true;

	csmemset(state_data, 0, sizeof(game_engine_interface_state));
	if (player_index != NONE && statborg)
	{
		bool round_based = false;
		player_datum *local_player = player_get(player_index);

		if (current_game_variant()->score_to_win_round == 1)
		{
			round_based = true;
		}

		if (local_player->configuration.team_index != NONE)
		{
			s_game_variant const *game_variant = current_game_variant();
#ifndef TAG_BUILD
			bool name_is_acceptable = false;

			if (!TEST_FLAG(game_variant->flags, _game_variant_built_in_bit) &&
				network_session_class_is_online(network_squad_session_get_session_class()) &&
				(!online_string_verify(game_variant->name, &name_is_acceptable) || !name_is_acceptable))
			{
				online_strings_censor_variant_name(state_data->variant_name_string, NUMBEROF(state_data->variant_name_string));
			}
			else
#endif
			{
				usnzprintf(state_data->variant_name_string, NUMBEROF(state_data->variant_name_string), L"%s", game_variant->name);
			}
			if (current_game_engine())
			{
				switch (current_game_engine()->get_type())
				{
				case _game_engine_type_ctf:
					state_data->game_engine_type = _game_engine_interface_type_ctf;
					break;
				case _game_engine_type_assault:
					state_data->game_engine_type = _game_engine_interface_type_assault;
					break;
				default:
					state_data->game_engine_type = _game_engine_interface_type_normal;
					break;
				}
			}
			else
			{
				state_data->game_engine_type = _game_engine_interface_type_none;
			}

			if (current_game_variant()->round_time_limit == 0)
			{
				state_data->timed_game = false;
			}
			else
			{
				state_data->timed_game = true;
				game_engine_parse_utf_character(k_round_time_left_utf_character, state_data->time_left_string, NUMBEROF(state_data->time_left_string));
			}

			if (round_based)
			{
				switch (current_game_variant()->round_setting)
				{
				case _game_variant_round_setting_1_round:
					state_data->score_max = 1;
					break;
				case _game_variant_round_setting_2_rounds:
					state_data->score_max = 2;
					break;
				case _game_variant_round_setting_4_rounds:
					state_data->score_max = 4;
					break;
				case _game_variant_round_setting_6_rounds:
					state_data->score_max = 6;
					break;
				case _game_variant_round_setting_best_of_3:
					state_data->score_max = 2;
					break;
				case _game_variant_round_setting_best_of_5:
					state_data->score_max = 3;
					break;
				case _game_variant_round_setting_best_of_7:
					state_data->score_max = 4;
					break;
				default:
					match_unreachable(THIS_FILE, 7262);
				}
			}
			else
			{
				state_data->score_max = current_game_variant()->score_to_win_round;
			}

			state_data->has_teams = game_engine_has_teams();
			if (state_data->has_teams)
			{
				long team_score = statborg->get_team_stat(local_player->configuration.team_index, round_based ? _statborg_entry_rounds_won : _statborg_entry_round_score);
				long best_other_team_index = NONE;
				long best_opponent_score = -32768;
				long other_team_index;

				state_data->friendly_player_index = NONE;
				state_data->enemy_player_index = NONE;
				for (other_team_index = 0; other_team_index < k_multiplayer_team_count; other_team_index++)
				{
					if (other_team_index != local_player->configuration.team_index && game_engine_is_team_active(other_team_index))
					{
						long other_team_score = statborg->get_team_stat(other_team_index, round_based ? _statborg_entry_rounds_won : _statborg_entry_round_score);

						if (other_team_score > best_opponent_score)
						{
							best_other_team_index = other_team_index;
							best_opponent_score = other_team_score;
						}
					}
				}

				if (best_other_team_index != NONE)
				{
					c_static_wchar_string<512> score_string;

					game_engine_get_score_string(best_opponent_score, &score_string);
					ustrnzcpy(state_data->enemy_score_string, score_string, NUMBEROF(state_data->enemy_score_string));
#ifdef TAG_BUILD
					state_data->enemy_color = *global_real_rgb_blue;
#else
					state_data->enemy_color = network_get_team_color((short)best_other_team_index);
#endif
					state_data->enemy_score = best_opponent_score;
					state_data->friendly_over_enemy = team_score > best_opponent_score;
					state_data->enemy_score_available = true;
				}
				else
				{
					state_data->enemy_score_available = false;
					state_data->friendly_over_enemy = true;
				}

				{
					c_static_wchar_string<512> score_string;

					game_engine_get_score_string(team_score, &score_string);
					ustrnzcpy(state_data->friendly_score_string, score_string, NUMBEROF(state_data->friendly_score_string));
				}
				state_data->friendly_score = team_score;
#ifdef TAG_BUILD
				state_data->friendly_color = *global_real_rgb_green;
#else
				state_data->friendly_color = network_get_team_color(local_player->configuration.team_index);
#endif
			}
			else
			{
				long player_score = statborg->get_player_stat(player_index, round_based ? _statborg_entry_rounds_won : _statborg_entry_round_score);
				c_player_in_game_iterator player_iterator;
				long best_other_player_index = NONE;
				long best_opponent_score = -32768;

				state_data->friendly_player_index = player_index;
				player_iterator.begin();
				while (player_iterator.next())
				{
					if (player_iterator.get_index() != player_index)
					{
						long other_player_score = statborg->get_player_stat(player_iterator.get_index(), round_based ? _statborg_entry_rounds_won : _statborg_entry_round_score);

						if (other_player_score > best_opponent_score)
						{
							best_other_player_index = player_iterator.get_index();
							best_opponent_score = other_player_score;
						}
					}
				}

				if (best_other_player_index != NONE)
				{
					c_static_wchar_string<512> score_string;
#ifndef TAG_BUILD
					player_datum *other_player = player_get(best_other_player_index);
					real_rgb_color colors[4];
#endif

					game_engine_get_score_string(best_opponent_score, &score_string);
					ustrnzcpy(state_data->enemy_score_string, score_string, NUMBEROF(state_data->enemy_score_string));
#ifdef TAG_BUILD
					state_data->enemy_color = *global_real_rgb_yellow;
#else
					network_get_player_colors(state_data->has_teams ? other_player->configuration.team_index : NONE, false, &other_player->configuration.appearance, colors);
					state_data->enemy_color = colors[0];
#endif
					state_data->enemy_score = best_opponent_score;
					state_data->enemy_player_index = best_other_player_index;
					state_data->friendly_over_enemy = player_score > best_opponent_score;
					state_data->enemy_score_available = true;
				}
				else
				{
					state_data->enemy_score_available = false;
					state_data->friendly_over_enemy = true;
				}

				{
					c_static_wchar_string<512> score_string;
#ifndef TAG_BUILD
					real_rgb_color colors[4];
#endif

					game_engine_get_score_string(player_score, &score_string);
					ustrnzcpy(state_data->friendly_score_string, score_string, NUMBEROF(state_data->friendly_score_string));
					state_data->friendly_score = player_score;
#ifdef TAG_BUILD
					state_data->friendly_color = *global_real_rgb_grey;
#else
					network_get_player_colors(state_data->has_teams ? local_player->configuration.team_index : NONE, false, &local_player->configuration.appearance, colors);
					state_data->friendly_color = colors[0];
#endif
				}
			}

			if (!round_based && state_data->score_max == 0)
			{
				state_data->score_max = MAX(1, MAX(state_data->enemy_score, state_data->friendly_score));
			}

			if (current_game_variant()->game_engine_index == _game_engine_type_territories)
			{
				s_territories_globals *territories_globals = &game_engine_globals->territories_globals;
				long territory_index;
				word player_flags = 0;

				state_data->territory_count = 0;
				{
					c_player_in_game_iterator player_iterator;

					player_iterator.begin();
					while (player_iterator.next())
					{
						SET_FLAG(player_flags, DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index()), true);
					}
				}

				for (territory_index = 0; territory_index < territories_globals->territory_count; territory_index++)
				{
					if (territories_globals->netpoint_indices[territory_index] != NONE)
					{
						long territory_player_index;

						if (territories_globals->controller_player_indices[territory_index] != NONE)
						{
							player_datum *controller = player_get(territories_globals->controller_player_indices[territory_index]);
							real_rgb_color team_color = *global_real_rgb_grey;
							byte progress = 0;

							if (controller->configuration.team_index != NONE)
							{
								game_engine_get_team_color(controller->configuration.team_index, &team_color);
							}

							for (territory_player_index = 0; territory_player_index < k_maximum_territory_players; territory_player_index++)
							{
								s_territories_player_data *territory_player = &territories_globals->players[territory_player_index];

								if (TEST_FLAG(player_flags, territory_player_index) && territory_player->territory_index == territory_index)
								{
									progress = MAX(progress, territory_player->progress);
								}
							}

							state_data->territory_colors[state_data->territory_count] = real_rgb_color_to_pixel32(&team_color);
							state_data->territory_thetas[state_data->territory_count] = 1.0f - progress / 63.0f;
						}
						else
						{
							byte leading_progress = 0;
							long leading_player_index = NONE;

							for (territory_player_index = 0; territory_player_index < k_maximum_territory_players; territory_player_index++)
							{
								s_territories_player_data *territory_player = &territories_globals->players[territory_player_index];

								if (TEST_FLAG(player_flags, territory_player_index) && territory_player->territory_index == territory_index && territory_player->progress > leading_progress)
								{
									leading_player_index = territory_player_index;
									leading_progress = territory_player->progress;
								}
							}

							if (leading_player_index != NONE)
							{
								player_datum *best_player = (player_datum *)datum_try_and_get_absolute(player_data, leading_player_index);
								real_rgb_color team_color = *global_real_rgb_grey;

								if (best_player->configuration.team_index != NONE)
								{
									game_engine_get_team_color(best_player->configuration.team_index, &team_color);
								}

								state_data->territory_colors[state_data->territory_count] = real_rgb_color_to_pixel32(&team_color);
								state_data->territory_thetas[state_data->territory_count] = leading_progress / 63.0f;
							}
							else
							{
								state_data->territory_colors[state_data->territory_count] = 0;
								state_data->territory_thetas[state_data->territory_count] = 0.0f;
							}
						}

						state_data->territory_count++;
					}
				}
			}
			else
			{
				state_data->territory_count = 0;
			}
		}
		else
		{
			success = false;
		}

		if (local_player->unit_index != NONE)
		{
			long weapon_index = unit_get_current_primary_weapon(local_player->unit_index);

			if (game_engine_weapon_is_bomb(weapon_index))
			{
#ifdef TAG_BUILD
				real arming_theta = 0.0f;
#else
				real arming_theta = ctf_bomb_get_arming_theta(weapon_index);
#endif

				if (arming_theta > 0.0f)
				{
					state_data->arming_meter_available = true;
					state_data->arming_meter_fraction = arming_theta;
				}
			}
			else if (current_game_variant()->game_engine_index == _game_engine_type_territories)
			{
				long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

				if (game_engine_globals->territories_globals.players[absolute_player_index].progress != 0 &&
					game_engine_globals->territories_globals.players[absolute_player_index].territory_index != NONE)
				{
					state_data->arming_meter_available = true;
					state_data->arming_meter_fraction = game_engine_globals->territories_globals.players[absolute_player_index].progress / 63.0f;
				}
			}
		}
	}
	else
	{
		success = false;
	}

	return success;
}

void game_engine_get_team_color(long team_index, real_rgb_color *color)
{
#ifdef TAG_BUILD
	*color = *global_real_rgb_white;
#else
	*color = network_get_team_color((short)team_index);
#endif
}

void game_engine_set_desired_state(long state_index)
{
	if (game_is_authoritative())
	{
		match_assert(THIS_FILE, 7590, state_index>=0 && state_index<k_game_engine_state_count);

		game_engine_globals->desired_state = state_index;
	}
	else
	{
		match_vassert(THIS_FILE, 7596, false, "client tried to call game_engine_set_desired_state");
	}
}

void game_engine_player_depower_active_camo(long player_index)
{
	match_assert(THIS_FILE, 7605, !game_is_predicted());

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			if (unit->unit.flags.test(_unit_active_camouflaged_bit))
			{
				unit->unit.active_camouflage = MIN(unit->unit.active_camouflage, 0.5f);
				simulation_action_object_update(player->unit_index, FLAG(_simulation_unit_update_active_camouflage_bit));
			}
		}
	}
}

bool game_engine_hud_should_render_motion_sensor(long player_index)
{
	bool draw_motion_sensor = true;

	if (game_engine_running())
	{
#ifdef TAG_BUILD
		if (current_game_variant()->game_engine_index == _game_engine_type_juggernaut)
#else
		if (current_game_variant()->game_engine_index == _game_engine_type_juggernaut && player_is_juggernaut(player_index))
#endif
		{
			draw_motion_sensor = TEST_FLAG(current_game_variant()->game_engine_variant.juggernaut.flags, _juggernaut_variant_motion_sensor_bit);
		}
		else
		{
			draw_motion_sensor = current_game_variant()->game_engine_flags.test(_game_engine_motion_sensor_bit);
		}
	}

	return draw_motion_sensor;
}

static bool game_engine_test_trait(long player_index, long trait)
{
	bool result = false;

	if (game_engine_running() && !result)
	{
		result = current_game_engine()->test_trait(player_index, trait);
	}

	return result;
}

#ifndef TAG_BUILD
template<long k_string_length>
static void in_game_score_build_block(s_score_data::s_block<k_string_length> *block, wchar_t const *string, long string_length, rectangle2d const *bounds, real_argb_color const *background_color, real_argb_color const *text_color, bool centered)
{
	rectangle2d block_bounds = *bounds;
	block_bounds.x1 -= 1;
	block_bounds.y1 -= 1;
	block->bounds = block_bounds;
	block->background_color = *background_color;
	block->text_color = *text_color;
	ustrnzcpy(block->text, string, string_length);
	block->centered = centered;
	block->valid = true;
	block->text_bounds = block_bounds;
	block->text_bounds.y0 -= 1;
	block->text_bounds.x0 += 2;
	block->text_bounds.x1 -= 2;
}

template<long k_string_length>
static void in_game_score_render_block_emblem(s_score_data::s_block<k_string_length> *block)
{
	s_game_globals *game_globals = scenario_get_game_globals();

	if (game_globals && game_globals->multiplayer_globals.index != NONE && block->valid)
	{
		rectangle2d bounds = block->bounds;
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
		s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7936, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

		bounds.x0 += render.camera.viewport_bounds.x0;
		bounds.x1 += render.camera.viewport_bounds.x0;
		bounds.y0 += render.camera.viewport_bounds.y0;
		bounds.y1 += render.camera.viewport_bounds.y0;
		if (block->emblem_type == _score_emblem_type_alive)
		{
			new_hud_draw_emblem_in_rect(&bounds, match_assert_return(THIS_FILE, 7947, runtime_data)->scoreboard_emblem_shader.index, runtime_data->scoreboard_emblem_bitmap.index, 0, block->player_index, block->text_color.alpha);
		}
		else if (block->emblem_type == _score_emblem_type_dead)
		{
			new_hud_draw_emblem_in_rect(&bounds, match_assert_return(THIS_FILE, 7952, runtime_data)->scoreboard_dead_emblem_shader.index, runtime_data->scoreboard_dead_emblem_bitmap.index, 0, block->player_index, block->text_color.alpha);
		}
	}
}

template<long k_string_length>
static void in_game_score_render_block_back(s_score_data::s_block<k_string_length> *block)
{
	if (block->valid)
	{
		rasterizer_screen_box_draw(&block->bounds, &block->background_color);
	}
}

template<long k_string_length>
static void in_game_score_render_block_netstats(s_score_data::s_block<k_string_length> *block)
{
	if (block->valid)
	{
		long segment_index;
		long bar_count = PIN(block->bar_count, 1, 6);
		real_argb_color back_color = *global_real_argb_black;
		rectangle2d back_rect;

		back_rect.x0 = block->bounds.x0 + 1;
		back_rect.x1 = block->bounds.x1 - 1;
		back_rect.y0 = block->bounds.y1 - 18;
		back_rect.y1 = block->bounds.y1 - 1;
		back_color.alpha = block->text_color.alpha;
		rasterizer_screen_box_draw(&back_rect, &back_color);

		rectangle2d bar_rect;
		real_argb_color bar_color;

		bar_rect.x0 = block->bounds.x0 + 1;
		bar_rect.x1 = block->bounds.x1 - 1;
		bar_rect.y0 = block->bounds.y1 - 3;
		bar_rect.y1 = block->bounds.y1 - 1;
		if (bar_count >= 4)
		{
			bar_color = *global_real_argb_green;
		}
		else if (bar_count >= 2)
		{
			bar_color = *global_real_argb_yellow;
		}
		else
		{
			bar_color = *global_real_argb_red;
		}
		bar_color.alpha = block->text_color.alpha;
		for (segment_index = 0; segment_index < bar_count; segment_index++)
		{
			rasterizer_screen_box_draw(&bar_rect, &bar_color);
			bar_rect.y0 -= 3;
			bar_rect.y1 -= 3;
		}
	}
}

template<long k_string_length>
static void in_game_score_render_block_text(s_score_data::s_block<k_string_length> *block)
{
	if (block->valid)
	{
		draw_string_set_format(_text_style_plain, block->centered ? _text_justification_center : _text_justification_left, 0);
		draw_string_set_color(&block->text_color);
		rasterizer_draw_wchar_string_lite(&block->text_bounds, block->text);
	}
}
#endif

/* the name is a guess */
void in_game_score_initialize_widths(s_score_data *score_data, real scale)
{
	score_data->title_separation = (long)(scale * 4.0f);
	score_data->block_separation = (long)(scale * 21.0f);
	score_data->row_height = (long)(scale * 40.0f);
	score_data->place_width = (long)(scale * 50.0f);
	score_data->emblem_width = (long)(scale * 40.0f);
	score_data->wins_width = (long)(scale * 100.0f);
	score_data->score_width = (long)(scale * 108.0f);
	score_data->netstat_width = (long)(scale * 14.0f);
	score_data->width_total = (long)(scale * 690.0f);
}

long in_game_score_get_header_name_width(s_score_data *score_data)
{
	long width = score_data->width_total - score_data->netstat_width - score_data->place_width - (score_data->show_score ? score_data->score_width : 0) - (score_data->show_team_rounds || score_data->show_player_rounds ? score_data->wins_width : 0);

	return width;
}

long in_game_score_get_team_name_width(s_score_data *score_data)
{
	long width = score_data->width_total - score_data->netstat_width - score_data->place_width - (score_data->show_score ? score_data->score_width : 0) - (score_data->show_team_rounds ? score_data->wins_width : 0);

	return width;
}

long in_game_score_get_player_name_width(s_score_data *score_data)
{
	long width = score_data->width_total - score_data->netstat_width - score_data->place_width - (score_data->show_score ? score_data->score_width : 0) - score_data->emblem_width - (score_data->show_player_rounds ? score_data->wins_width : 0);

	return width;
}

static void game_engine_rasterize_in_game_score(long player_index, real alpha)
{
#ifndef TAG_BUILD
	s_score_data score_data;

	in_game_score_initialize_widths(&score_data, new_hud_screen_scale);
	build_in_game_score_data(player_index, &score_data, alpha);
	for (long player_row_index = 0; player_row_index < score_data.player_row_count; player_row_index++)
	{
		in_game_score_render_block_emblem(&score_data.player_rows[player_row_index].emblem);
	}

	rasterizer_screen_box_begin();
	in_game_score_render_block_back(&score_data.header_place);
	in_game_score_render_block_back(&score_data.header_name);
	in_game_score_render_block_back(&score_data.header_rounds);
	in_game_score_render_block_back(&score_data.header_score);
	in_game_score_render_block_back(&score_data.header_netstats);
	for (long team_row_index = 0; team_row_index < score_data.team_row_count; team_row_index++)
	{
		in_game_score_render_block_back(&score_data.team_rows[team_row_index].place);
		in_game_score_render_block_back(&score_data.team_rows[team_row_index].name);
		in_game_score_render_block_back(&score_data.team_rows[team_row_index].rounds);
		in_game_score_render_block_back(&score_data.team_rows[team_row_index].score);
	}
	for (long player_row_index = 0; player_row_index < score_data.player_row_count; player_row_index++)
	{
		if (score_data.player_rows[player_row_index].emblem.emblem_type == _score_emblem_type_inactive)
		{
			in_game_score_render_block_back(&score_data.player_rows[player_row_index].emblem);
		}
		in_game_score_render_block_back(&score_data.player_rows[player_row_index].place);
		in_game_score_render_block_back(&score_data.player_rows[player_row_index].name);
		in_game_score_render_block_back(&score_data.player_rows[player_row_index].rounds);
		in_game_score_render_block_back(&score_data.player_rows[player_row_index].score);
		in_game_score_render_block_back(&score_data.player_rows[player_row_index].netstats);
		in_game_score_render_block_netstats(&score_data.player_rows[player_row_index].netstats);
		if (score_data.player_rows[player_row_index].local_player)
		{
			in_game_score_render_outline(&score_data, &score_data.player_rows[player_row_index]);
		}
	}
	rasterizer_screen_box_end();

	draw_string_set_draw_mode(_full_screen_hud_message_font, _text_style_plain, _text_justification_left, 0, global_real_argb_white, global_real_argb_black);
	in_game_score_render_block_text(&score_data.title);
	in_game_score_render_block_text(&score_data.header_place);
	in_game_score_render_block_text(&score_data.header_name);
	in_game_score_render_block_text(&score_data.header_rounds);
	in_game_score_render_block_text(&score_data.header_score);
	for (long team_row_index = 0; team_row_index < score_data.team_row_count; team_row_index++)
	{
		in_game_score_render_block_text(&score_data.team_rows[team_row_index].place);
		in_game_score_render_block_text(&score_data.team_rows[team_row_index].name);
		in_game_score_render_block_text(&score_data.team_rows[team_row_index].rounds);
		in_game_score_render_block_text(&score_data.team_rows[team_row_index].score);
	}
	for (long player_row_index = 0; player_row_index < score_data.player_row_count; player_row_index++)
	{
		in_game_score_render_block_text(&score_data.player_rows[player_row_index].place);
		in_game_score_render_block_text(&score_data.player_rows[player_row_index].name);
		in_game_score_render_block_text(&score_data.player_rows[player_row_index].rounds);
		in_game_score_render_block_text(&score_data.player_rows[player_row_index].score);
	}
#endif
}
#ifndef TAG_BUILD

static void in_game_score_render_outline(s_score_data const *score_data, s_score_data::s_player_row const *player_row)
{
	rectangle2d outline = player_row->name.bounds;
	real_argb_color color = player_row->name.text_color;
	real pulse = sin(game_time_get() * _pi / game_tick_rate()) * 0.5f + 0.5f;
	rectangle2d edge_bounds;

	color.alpha *= pulse;
	outline.x0 -= score_data->place_width + score_data->emblem_width;
	outline.x1 += (player_row->rounds.valid ? score_data->wins_width : 0) + (player_row->score.valid ? score_data->score_width : 0) + (player_row->netstats.valid ? score_data->netstat_width : 0);
	set_rectangle2d(&edge_bounds, outline.x0, outline.y0 - 1, outline.x1, outline.y0);
	rasterizer_screen_box_draw(&edge_bounds, &color);
	set_rectangle2d(&edge_bounds, outline.x1, outline.y0 - 1, outline.x1 + 1, outline.y1 + 1);
	rasterizer_screen_box_draw(&edge_bounds, &color);
	set_rectangle2d(&edge_bounds, outline.x0, outline.y1, outline.x1, outline.y1 + 1);
	rasterizer_screen_box_draw(&edge_bounds, &color);
	set_rectangle2d(&edge_bounds, outline.x0 - 1, outline.y0 - 1, outline.x0, outline.y1 + 1);
	rasterizer_screen_box_draw(&edge_bounds, &color);
}

static void build_in_game_score_data(long player_index, s_score_data *score_data, real alpha)
{
	player_datum *player = player_get(player_index);
	c_game_statborg *stat_borg = game_engine_get_statborg();
	long total_height = 0;
	long rows = 0;
	long fade_index = 0;
	long final_scores = game_is_finished() != false;
	s_game_engine_score_list score_list;
	point2d screen_origin;

	game_engine_scoring_build_score_list(&score_list, final_scores, true);
	rows = score_list.team_count + score_list.player_count + 2;
	total_height = score_data->row_height + score_data->title_separation + score_data->row_height + score_list.team_count * score_data->row_height + (score_list.team_count ? score_data->block_separation : 0) + score_list.player_count * score_data->row_height;

	if (game_is_finished())
	{
		score_data->show_score = true;
		if (current_game_variant()->round_setting)
		{
			score_data->show_team_rounds = true;
			score_data->show_player_rounds = !game_engine_has_teams();
		}
		else
		{
			score_data->show_team_rounds = false;
			score_data->show_player_rounds = false;
		}
	}
	else
	{
		if (current_game_variant()->score_to_win_round == 1)
		{
			score_data->show_score = false;
		}
		else
		{
			score_data->show_score = true;
		}
		if (current_game_variant()->round_setting)
		{
			score_data->show_team_rounds = true;
			score_data->show_player_rounds = !game_engine_has_teams();
		}
		else
		{
			score_data->show_team_rounds = false;
			score_data->show_player_rounds = false;
		}
	}

	screen_origin.x = 0;
	screen_origin.y = 0;

	long width = rectangle2d_width(&render.camera.window_bounds);
	long height = rectangle2d_height(&render.camera.window_bounds);

	height = (long)(height - new_hud_safe_area_offset * 2.0f);
	width = (long)(width - new_hud_safe_area_offset * 2.0f);

	screen_origin.x = render.camera.window_bounds.x0 - render.camera.viewport_bounds.x0 + width / 2 - score_data->width_total / 2;
	if (total_height < height)
	{
		local_game_engine_globals.scoreboard_scroll_offsets[player->user_index] = 0.0f;
	}
	else
	{
		local_game_engine_globals.scoreboard_scroll_offsets[player->user_index] = PIN(local_game_engine_globals.scoreboard_scroll_offsets[player->user_index], 0.0f, (real)(total_height - height));
	}
	screen_origin.y = render.camera.window_bounds.y0 - render.camera.viewport_bounds.y0 - (long)local_game_engine_globals.scoreboard_scroll_offsets[player->user_index];
	screen_origin.y += new_hud_safe_area_offset;

	point2d current_point = screen_origin;
	real_argb_color black_color;

	black_color.alpha = 0.0f;
	black_color.red = 0.0f;
	black_color.green = 0.0f;
	black_color.blue = 0.0f;

	{
		real_argb_color text_color;
		wchar_t title_string[s_score_data::k_title_string_size];
		rectangle2d block_rectangle;

		text_color.alpha = alpha_to_row_alpha(alpha, fade_index++, rows);
		text_color.red = 1.0f;
		text_color.green = 1.0f;
		text_color.blue = 1.0f;
		game_engine_generate_title_string(player_index, NUMBEROF(title_string), title_string);
		build_rectangle_from_origin_and_offset(&current_point, 0, 0, score_data->width_total, score_data->row_height, &block_rectangle);
		in_game_score_build_block(&score_data->title, title_string, s_score_data::k_title_string_size, &block_rectangle, &black_color, &text_color, false);
	}

	current_point.y += score_data->row_height + score_data->title_separation;

	{
		rectangle2d block_rectangle;
		real header_alpha = alpha_to_row_alpha(alpha, fade_index++, rows);
		real_argb_color header_color;
		real_argb_color text_color;

		header_color.alpha = header_alpha;
		header_color.red = 0.125f;
		header_color.green = 0.125f;
		header_color.blue = 0.125f;
		text_color.alpha = header_alpha;
		text_color.red = 1.0f;
		text_color.green = 1.0f;
		text_color.blue = 1.0f;

		long header_name_width = in_game_score_get_header_name_width(score_data);
		long column_width = score_data->show_team_rounds || score_data->show_player_rounds ? score_data->wins_width : 0;
		long score_width = score_data->show_score ? score_data->score_width : 0;
		c_static_wchar_string<512> column_name;

		build_rectangle_from_origin_and_offset(&current_point, 0, 0, score_data->place_width, score_data->row_height, &block_rectangle);
		in_game_score_build_block(&score_data->header_place, L"", s_score_data::k_header_string_size, &block_rectangle, &header_color, &text_color, false);
		build_rectangle_from_origin_and_offset(&current_point, score_data->place_width, 0, header_name_width, score_data->row_height, &block_rectangle);
		game_engine_get_universal_string(_string_id_mp_name, &column_name);
		in_game_score_build_block(&score_data->header_name, column_name.get_string(), s_score_data::k_header_string_size, &block_rectangle, &header_color, &text_color, false);
		if (column_width)
		{
			build_rectangle_from_origin_and_offset(&current_point, header_name_width + score_data->place_width, 0, column_width, score_data->row_height, &block_rectangle);
			game_engine_get_universal_string(_string_id_mp_wins, &column_name);
			in_game_score_build_block(&score_data->header_rounds, column_name.get_string(), s_score_data::k_header_string_size, &block_rectangle, &header_color, &text_color, true);
		}
		else
		{
			score_data->header_rounds.valid = false;
		}
		if (score_width)
		{
			build_rectangle_from_origin_and_offset(&current_point, header_name_width + column_width + score_data->place_width, 0, score_width, score_data->row_height, &block_rectangle);
			game_engine_get_universal_string(_string_id_mp_score, &column_name);
			in_game_score_build_block(&score_data->header_score, column_name.get_string(), s_score_data::k_header_string_size, &block_rectangle, &header_color, &text_color, true);
		}
		else
		{
			score_data->header_score.valid = false;
		}
		score_data->header_netstats.valid = false;
	}

	for (long team_row_index = 0; team_row_index < score_list.team_count; team_row_index++)
	{
		long team_index = score_list.team_indices[team_row_index];
		real team_alpha = alpha_to_row_alpha(alpha, fade_index++, rows);
		c_static_wchar_string<512> team_name;
		real_rgb_color team_color;

		game_engine_get_team_name(team_index, &team_name);
		current_point.y += score_data->row_height;
		game_engine_get_team_color(team_index, &team_color);
		build_team_row(&current_point, team_alpha, team_name, score_list.team_compound_ranks[team_row_index] / 2 + 1, stat_borg->get_team_stat(team_index, _statborg_entry_rounds_won), game_is_finished() ? stat_borg->get_team_stat(team_index, _statborg_entry_total_score) : stat_borg->get_team_stat(team_index, _statborg_entry_round_score), &team_color, !game_engine_is_team_active(team_index), &score_data->team_rows[team_row_index], score_data);
	}
	score_data->team_row_count = score_list.team_count;
	if (score_data->team_row_count != 0)
	{
		current_point.y += score_data->block_separation;
	}

	for (long player_row_index = 0; player_row_index < score_list.player_count; player_row_index++)
	{
		long other_player_index = score_list.player_indices[player_row_index];
		player_datum *other_player = player_get(other_player_index);
		real row_alpha = alpha_to_row_alpha(alpha, fade_index++, rows);
		long player_place = score_list.player_compound_ranks[player_row_index] / 2 + 1;
		bool greyed_out = false;
		real_rgb_color player_color;

		if (game_engine_has_teams() && other_player->configuration.team_index != NONE)
		{
			for (long team_row_index = 0; team_row_index < score_list.team_count; team_row_index++)
			{
				if (other_player->configuration.team_index == score_list.team_indices[team_row_index])
				{
					player_place = score_list.team_compound_ranks[team_row_index] / 2 + 1;
					break;
				}
			}
		}

		{
			real_rgb_color player_colors[4];

			network_get_player_colors(game_engine_has_teams() ? other_player->configuration.team_index : NONE, other_player->configuration.team_index == NONE, &other_player->configuration.appearance, player_colors);
			player_color = player_colors[0];
		}

		if (TEST_FLAG(other_player->flags, _player_left_game_bit) ||
			!TEST_FLAG(other_player->flags, _player_active_in_game_bit) ||
			game_engine_player_is_out_of_lives(other_player_index) ||
			other_player->configuration.team_index == NONE)
		{
			greyed_out = true;
		}
		current_point.y += score_data->row_height;
		build_player_row(&current_point, row_alpha, other_player_index, other_player->configuration.name, player_place, stat_borg->get_player_stat(other_player_index, _statborg_entry_rounds_won), game_is_finished() ? stat_borg->get_player_stat(other_player_index, _statborg_entry_total_score) : stat_borg->get_player_stat(other_player_index, _statborg_entry_round_score), TEST_FLAG(other_player->flags, _player_left_game_bit), other_player->configuration.team_index != NONE && other_player->unit_index == NONE && !TEST_FLAG(other_player->flags, _player_left_game_bit), other_player->configuration.team_index == NONE, &player_color, greyed_out, &score_data->player_rows[player_row_index], score_data);
		score_data->player_rows[player_row_index].local_player = other_player_index == player_index;
	}
	score_data->player_row_count = score_list.player_count;
}

static void game_engine_generate_title_string(long player_index, long string_length, wchar_t *string)
{
	if (!game_engine_hud_get_state_message(player_index, string, string_length, false))
	{
		string[0] = 0;
	}
}

static void build_rectangle_from_origin_and_offset(point2d const *origin, long x, long y, long width, long height, rectangle2d *rectangle)
{
	rectangle->x0 = origin->x + x;
	rectangle->y0 = origin->y + y;
	rectangle->x1 = rectangle->x0 + width;
	rectangle->y1 = rectangle->y0 + height;
}

static void build_team_row(point2d const *origin, real alpha, wchar_t const *team_name, long place, long rounds, long score, real_rgb_color const *team_color, bool inactive, s_score_data::s_team_row *team_row, s_score_data *score_data)
{
	c_static_wchar_string<s_score_data::k_title_string_size> number_string;
	c_static_wchar_string<512> score_string;
	long name_width = in_game_score_get_team_name_width(score_data);
	long column_width = score_data->show_team_rounds ? score_data->wins_width : 0;
	long score_width = score_data->show_score ? score_data->score_width : 0;
	real_argb_color block_color;
	real_argb_color text_color;
	rectangle2d block_rectangle;

	block_color.alpha = alpha * 0.25f;
	block_color.red = team_color->red;
	block_color.green = team_color->green;
	block_color.blue = team_color->blue;
	text_color.alpha = alpha * 1.0f;
	text_color.red = team_color->red * 0.3f + 0.7f;
	text_color.green = team_color->green * 0.3f + 0.7f;
	text_color.blue = team_color->blue * 0.3f + 0.7f;
	if (inactive)
	{
		text_color.red *= 0.4f;
		text_color.green *= 0.4f;
		text_color.blue *= 0.4f;
	}

	number_string.print(L"%d", place);
	build_rectangle_from_origin_and_offset(origin, 0, 0, score_data->place_width, score_data->row_height, &block_rectangle);
	in_game_score_build_block(&team_row->place, number_string, s_score_data::k_score_string_size, &block_rectangle, &block_color, &text_color, true);
	build_rectangle_from_origin_and_offset(origin, score_data->place_width, 0, name_width, score_data->row_height, &block_rectangle);
	in_game_score_build_block(&team_row->name, team_name, s_score_data::k_name_string_size, &block_rectangle, &block_color, &text_color, false);
	if (column_width)
	{
		number_string.print(L"%d", rounds);
		build_rectangle_from_origin_and_offset(origin, name_width + score_data->place_width, 0, column_width, score_data->row_height, &block_rectangle);
		in_game_score_build_block(&team_row->rounds, number_string, s_score_data::k_score_string_size, &block_rectangle, &block_color, &text_color, true);
	}
	else
	{
		team_row->rounds.valid = false;
	}
	if (score_width)
	{
		game_engine_get_score_string(score, &score_string);
		build_rectangle_from_origin_and_offset(origin, name_width + column_width + score_data->place_width, 0, score_width, score_data->row_height, &block_rectangle);
		in_game_score_build_block(&team_row->score, score_string, s_score_data::k_score_string_size, &block_rectangle, &block_color, &text_color, true);
	}
	else
	{
		team_row->score.valid = false;
	}
}

static void build_player_row(point2d const *origin, real alpha, long player_index, wchar_t const *player_name, long place, long rounds, long score, bool left_game, bool dead, bool no_team, real_rgb_color const *player_color, bool dimmed, s_score_data::s_player_row *player_row, s_score_data *score_data)
{
	c_static_wchar_string<s_score_data::k_title_string_size> number_string;
	c_static_wchar_string<512> player_score_string;
	long name_width = in_game_score_get_player_name_width(score_data);
	long column_width = score_data->show_player_rounds ? score_data->wins_width : 0;
	long score_width = score_data->show_score ? score_data->score_width : 0;
	real_argb_color block_color;
	real_argb_color text_color;
	rectangle2d block_rectangle;

	block_color.alpha = alpha * 0.25f;
	block_color.red = player_color->red;
	block_color.green = player_color->green;
	block_color.blue = player_color->blue;
	text_color.alpha = alpha * 1.0f;
	text_color.red = player_color->red * 0.3f + 0.7f;
	text_color.green = player_color->green * 0.3f + 0.7f;
	text_color.blue = player_color->blue * 0.3f + 0.7f;
	if (dimmed)
	{
		text_color.red *= 0.4f;
		text_color.green *= 0.4f;
		text_color.blue *= 0.4f;
	}

	if (!no_team)
	{
		number_string.print(L"%d", place);
		build_rectangle_from_origin_and_offset(origin, 0, 0, score_data->place_width, score_data->row_height, &block_rectangle);
		in_game_score_build_block(&player_row->place, number_string, s_score_data::k_score_string_size, &block_rectangle, &block_color, &text_color, true);
	}
	else
	{
		player_row->place.valid = false;
	}
	if (!no_team)
	{
		build_rectangle_from_origin_and_offset(origin, score_data->place_width, 0, score_data->emblem_width, score_data->row_height, &block_rectangle);
		in_game_score_build_block(&player_row->emblem, L"", 1, &block_rectangle, &block_color, &text_color, false);
		if (dead && game_engine_in_round())
		{
			player_row->emblem.emblem_type = _score_emblem_type_dead;
		}
		else if (!dimmed)
		{
			player_row->emblem.emblem_type = _score_emblem_type_alive;
		}
		else
		{
			player_row->emblem.emblem_type = _score_emblem_type_inactive;
		}
		player_row->emblem.player_index = player_index;
		player_row->emblem.text_color.alpha = alpha;
	}
	else
	{
		player_row->emblem.valid = false;
	}

	c_static_wchar_string<512> player_name_string;

	player_name_string.set(player_name);
	user_interface_parse_normal_string(&player_name_string);
	build_rectangle_from_origin_and_offset(origin, score_data->place_width + score_data->emblem_width, 0, name_width, score_data->row_height, &block_rectangle);
	in_game_score_build_block(&player_row->name, player_name_string.get_string(), s_score_data::k_name_string_size, &block_rectangle, &block_color, &text_color, false);
	if (column_width && !no_team)
	{
		number_string.print(L"%d", rounds);
		build_rectangle_from_origin_and_offset(origin, name_width + (score_data->place_width + score_data->emblem_width), 0, column_width, score_data->row_height, &block_rectangle);
		in_game_score_build_block(&player_row->rounds, number_string, s_score_data::k_score_string_size, &block_rectangle, &block_color, &text_color, true);
	}
	else
	{
		player_row->rounds.valid = false;
	}
	if (score_width && !no_team)
	{
		game_engine_get_score_string(score, &player_score_string);
		build_rectangle_from_origin_and_offset(origin, name_width + column_width + (score_data->place_width + score_data->emblem_width), 0, score_width, score_data->row_height, &block_rectangle);
		in_game_score_build_block(&player_row->score, player_score_string, s_score_data::k_score_string_size, &block_rectangle, &block_color, &text_color, true);
	}
	else
	{
		player_row->score.valid = false;
	}
	player_row->netstats.valid = false;
	if (!left_game)
	{
		long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
		s_simulation_player_netdebug_data const *netdebug_data = &game_engine_globals->player_netdebug_data[player_absolute_index];
		long filled_bar_count = 1;

		match_assert(THIS_FILE, 8193, player_absolute_index>=0 && player_absolute_index<k_maximum_players);
		if (simulation_format_player_netdebug_data(player_index, netdebug_data, &filled_bar_count))
		{
			build_rectangle_from_origin_and_offset(origin, score_data->place_width + score_data->emblem_width + name_width + column_width + score_width, 0, score_data->netstat_width, score_data->row_height, &block_rectangle);
			in_game_score_build_block(&player_row->netstats, L"", s_score_data::k_netstat_string_size, &block_rectangle, &block_color, &text_color, true);
			player_row->netstats.bar_count = (word)filled_bar_count;
			player_row->netstats.text_color.alpha = alpha;
		}
	}
}

static real alpha_to_row_alpha(real alpha, long row_index, long row_count)
{
	real row_fraction = (real)row_index / (real)row_count;

	return PIN((alpha - row_fraction * 0.5f) * 2.0f, 0.0f, 1.0f);
}
#endif

bool game_engine_hud_should_render_messages(long player_index)
{
	bool result = true;

	if (game_engine_running() && player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->user_index != NONE && game_engine_get_scoreboard_alpha(player->user_index) >= 1.0f)
		{
			result = false;
		}
	}

	return result;
}

void seconds_to_unicode_time_string(long seconds, c_static_wchar_string<512> *buffer)
{
	long minutes = seconds / 60;
	long seconds_remaining = seconds - minutes * 60;
	c_static_wchar_string<512> minutes_buffer;
	c_static_wchar_string<512> seconds_buffer;

	if (minutes == 0)
	{
		minutes_buffer.print(L" ");
	}
	else
	{
		minutes_buffer.print(L"%d", minutes);
	}
	if (seconds_remaining <= 9)
	{
		seconds_buffer.print(L"0%d", seconds_remaining);
	}
	else
	{
		seconds_buffer.print(L"%d", seconds_remaining);
	}
	buffer->print(L"%s:%s", minutes_buffer.get_string(), seconds_buffer.get_string());
}

long game_engine_variant_get_simulation_protocol(s_game_variant const *variant)
{
	long protocol = 1;

	match_assert(THIS_FILE, 8724, variant);

	switch (variant->game_engine_index)
	{
	case _game_engine_type_ctf:
	case _game_engine_type_slayer:
	case _game_engine_type_oddball:
	case _game_engine_type_king:
	case _game_engine_type_juggernaut:
	case _game_engine_type_territories:
	case _game_engine_type_assault:
		protocol = 2;
		break;
	}

	return protocol;
}

void game_engine_player_configuration_cleanup(long player_index, s_player_configuration *configuration)
{
	match_assert(THIS_FILE, 8746, configuration);

	if (game_engine_has_teams() && configuration->team_index != NONE && !TEST_FLAG(game_engine_globals->valid_teams, configuration->team_index))
	{
		if (game_is_authoritative())
		{
			error(_error_category_multiplayer, _error_silent, "player configuration had invalid team index %d (valid_teams 0x%04X), setting to observer", configuration->team_index, game_engine_globals->valid_teams);
		}

		NETWORK_EVENT(_network_event_level_message, ("game_engine:players: %s player 0x%08X configuration had invalid team index %d (valid_teams 0x%04X), setting to observer", game_is_authoritative() ? "authority" : "client", player_index, configuration->team_index, game_engine_globals->valid_teams));

		configuration->team_index = NONE;
	}
}

static void game_engine_predict_resources(void)
{
}

bool game_engine_allow_dynamic_lighting(void)
{
	bool allow_dynamic_light = true;

	if (game_engine_running())
	{
		allow_dynamic_light = !TEST_FLAG(game_engine_globals->flags, _game_engine_dynamic_lighting_disabled_bit);
	}

	return allow_dynamic_light;
}

static bool game_engine_nearby_player_running_towards_object(long object_index)
{
	bool nearby_player_running_towards_object = false;
	c_player_with_unit_iterator player_iterator;
	real_point3d object_position;

	object_get_origin(object_index, &object_position);

	player_iterator.begin();
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();
		unit_datum *unit = unit_get(player->unit_index);
		real_point3d unit_position;
		real_vector3d unit_velocity = unit->object.translational_velocity;
		real_vector3d unit_to_object;

		object_get_origin(player->unit_index, &unit_position);
		vector_from_points3d(&unit_position, &object_position, &unit_to_object);
		unit_velocity.k = 0.0f;
		unit_to_object.k = 0.0f;

		if (magnitude_squared3d(&unit_to_object) < 100.0f && magnitude_squared3d(&unit_velocity) > 2.25f)
		{
			real angle = angle_between_vectors3d(&unit_velocity, &unit_to_object);
			if (angle < k_degrees_to_radians * 15.0f)
			{
				nearby_player_running_towards_object = true;
				break;
			}
		}
	}

	return nearby_player_running_towards_object;
}

bool game_engine_is_team_valid(long team_index)
{
	bool is_team_valid = false;

	if (team_index >= 0 && team_index < k_multiplayer_team_count)
	{
		is_team_valid = TEST_FLAG(game_engine_globals->valid_teams, team_index);
	}

	return is_team_valid;
}

bool game_engine_is_team_active(long team_index)
{
	bool is_team_active = false;

	if (game_engine_has_teams() && team_index >= 0 && team_index < k_multiplayer_team_count)
	{
		is_team_active = TEST_FLAG(game_engine_globals->active_teams, team_index);

#ifdef DEBUG
		if (game_is_authoritative())
		{
			c_player_in_game_iterator player_iterator;
			bool team_is_really_active = false;

			player_iterator.begin();
			while (player_iterator.next())
			{
				if (player_iterator.get_datum()->configuration.team_index == team_index)
				{
					team_is_really_active = true;
					break;
				}
			}

			match_assert(THIS_FILE, 8953, is_team_active==team_is_really_active);
		}
#endif
	}

	return is_team_active;
}

bool game_engine_is_team_ever_active(long team_index)
{
	bool is_team_ever_active = false;

	if (game_engine_has_teams() && team_index >= 0 && team_index < k_multiplayer_team_count)
	{
		is_team_ever_active = TEST_FLAG(game_engine_globals->ever_active_teams, team_index);
	}

	return is_team_ever_active;
}

bool game_engine_is_team_designator_valid(long team_designator)
{
	bool is_team_designator_valid = false;

	if (team_designator >= 0 && team_designator < k_multiplayer_team_designator_count)
	{
		is_team_designator_valid = TEST_FLAG(game_engine_globals->valid_team_designators, team_designator);
	}

	return is_team_designator_valid;
}

long game_engine_next_valid_team(long team_index)
{
	long next_team_index = NONE;
	long team_count;

	for (team_count = 0; team_count < k_multiplayer_team_count - 1; team_count++)
	{
		team_index++;
		if (team_index == k_multiplayer_team_count)
		{
			team_index = 0;
		}

		if (game_engine_is_team_valid(team_index))
		{
			next_team_index = team_index;
			break;
		}
	}

	return next_team_index;
}

long game_engine_next_active_team(long input_team_index)
{
	long next_team_index = NONE;

	for (long team_count = 0; team_count < k_multiplayer_team_count - 1; team_count++)
	{
		input_team_index++;
		if (input_team_index == k_multiplayer_team_count)
		{
			input_team_index = 0;
		}

		if (TEST_FLAG(game_engine_globals->active_teams, input_team_index))
		{
			next_team_index = input_team_index;
			break;
		}
	}

	return next_team_index;
}

long game_engine_round_time_get(void)
{
	return _tmpl_MAX<long>(0, game_time_get() - game_engine_globals->round_start_time);
}

long game_engine_compare_scores(long score_a, long score_b)
{
	return score_b - score_a;
}

long game_engine_compare_players(long player_index_a, long player_index_b, bool full_compare)
{
	c_game_statborg *statborg = game_engine_get_statborg();
	player_datum *player_a = player_get(player_index_a);
	player_datum *player_b = player_get(player_index_b);
	long compare_result = 0;

	if (!game_engine_has_teams())
	{
		compare_result = !TEST_FLAG(player_b->flags, _player_left_game_bit) - !TEST_FLAG(player_a->flags, _player_left_game_bit);
	}

	if (compare_result == 0 &&
		(compare_result = TEST_FLAG(player_b->flags, _player_active_in_game_bit) - TEST_FLAG(player_a->flags, _player_active_in_game_bit)) == 0 &&
		(compare_result = !game_engine_player_is_out_of_lives(player_index_b) - !game_engine_player_is_out_of_lives(player_index_a)) == 0 &&
		(compare_result = (player_b->configuration.team_index != NONE) - (player_a->configuration.team_index != NONE)) == 0 &&
		player_a->configuration.team_index != NONE)
	{
		compare_result = game_engine_has_teams() ? game_engine_compare_teams(player_a->configuration.team_index, player_b->configuration.team_index, full_compare) : 0;
		if (compare_result == 0)
		{
			match_assert(THIS_FILE, 9093, statborg);

			if (!game_is_finished())
			{
				if ((compare_result = statborg->get_player_stat(player_index_b, _statborg_entry_round_score) - statborg->get_player_stat(player_index_a, _statborg_entry_round_score)) == 0)
				{
					compare_result = statborg->get_player_stat(player_index_b, _statborg_entry_rounds_won) - statborg->get_player_stat(player_index_a, _statborg_entry_rounds_won);
				}
			}
			else
			{
				if ((compare_result = statborg->get_player_stat(player_index_b, _statborg_entry_rounds_won) - statborg->get_player_stat(player_index_a, _statborg_entry_rounds_won)) == 0)
				{
					compare_result = statborg->get_player_stat(player_index_b, _statborg_entry_total_score) - statborg->get_player_stat(player_index_a, _statborg_entry_total_score);
				}
			}

			if (full_compare && compare_result == 0)
			{
				if ((compare_result = statborg->get_player_stat(player_index_b, _statborg_entry_kills) - statborg->get_player_stat(player_index_a, _statborg_entry_kills)) == 0 &&
					(compare_result = statborg->get_player_stat(player_index_a, _statborg_entry_deaths) - statborg->get_player_stat(player_index_b, _statborg_entry_deaths)) == 0)
				{
					compare_result = statborg->get_player_stat(player_index_b, _statborg_entry_assists) - statborg->get_player_stat(player_index_a, _statborg_entry_assists);
				}
			}
		}
	}

	return compare_result;
}

long game_engine_compare_teams(long team_index_a, long team_index_b, bool full_compare)
{
	long compare_result = 0;

	if ((compare_result = (game_engine_is_team_active(team_index_b) != false) - (game_engine_is_team_active(team_index_a) != false)) == 0)
	{
		c_game_statborg *statborg = game_engine_get_statborg();

		match_assert(THIS_FILE, 9161, statborg);

		if (!game_is_finished())
		{
			if ((compare_result = statborg->get_team_stat(team_index_b, _statborg_entry_round_score) - statborg->get_team_stat(team_index_a, _statborg_entry_round_score)) == 0)
			{
				compare_result = statborg->get_team_stat(team_index_b, _statborg_entry_rounds_won) - statborg->get_team_stat(team_index_a, _statborg_entry_rounds_won);
			}
		}
		else
		{
			if ((compare_result = statborg->get_team_stat(team_index_b, _statborg_entry_rounds_won) - statborg->get_team_stat(team_index_a, _statborg_entry_rounds_won)) == 0)
			{
				compare_result = statborg->get_team_stat(team_index_b, _statborg_entry_total_score) - statborg->get_team_stat(team_index_a, _statborg_entry_total_score);
			}
		}

		if (compare_result == 0 && full_compare)
		{
			if ((compare_result = statborg->get_team_stat(team_index_b, _statborg_entry_kills) - statborg->get_team_stat(team_index_a, _statborg_entry_kills)) == 0 &&
				(compare_result = statborg->get_team_stat(team_index_a, _statborg_entry_deaths) - statborg->get_team_stat(team_index_b, _statborg_entry_deaths)) == 0)
			{
				compare_result = statborg->get_team_stat(team_index_b, _statborg_entry_assists) - statborg->get_team_stat(team_index_a, _statborg_entry_assists);
			}
		}
	}

	return compare_result;
}

void game_engine_get_in_game_string(string_id string, c_static_wchar_string<512> *text)
{
	s_game_globals *globals = scenario_try_and_get_game_globals();

	if (globals && globals->multiplayer_globals.index != NONE)
	{
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
		s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 9222, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
		match_assert(THIS_FILE, 9223, runtime_data);

		if (runtime_data->multiplayer_text.index != NONE)
		{
			string_list_get_normal_string(runtime_data->multiplayer_text.index, string, text);
		}
	}
}

void game_engine_get_universal_string(string_id string, c_static_wchar_string<512> *text)
{
	s_game_globals *globals = scenario_try_and_get_game_globals();

	if (globals && globals->multiplayer_globals.index != NONE)
	{
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
		s_multiplayer_universal_globals_definition *universal_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 9244, multiplayer_globals)->universal, 0, s_multiplayer_universal_globals_definition);
		match_assert(THIS_FILE, 9246, universal_data);

		if (universal_data->multiplayer_text.index != NONE)
		{
			string_list_get_normal_string(universal_data->multiplayer_text.index, string, text);
		}
	}
}

static void game_engine_update_player_target(long player_index)
{
	player_datum *player = player_get(player_index);
	long target_player_index = NONE;
	long const k_full_alpha_display_count = 256;
	real const k_alpha_in_time = 0.25f;
	real const k_alpha_out_time = 1.0f;
	long const k_alpha_in_display_count_velocity = real_to_long_round(k_full_alpha_display_count / game_seconds_to_ticks_real(k_alpha_in_time));
	long const k_alpha_out_display_count_velocity = real_to_long_round(k_full_alpha_display_count / game_seconds_to_ticks_real(k_alpha_out_time));

	if (player->user_index != NONE)
	{
		target_player_index = player_control_get_target_player_index(player->user_index);
	}

	if (target_player_index != NONE)
	{
		player_datum *target_player = player_get(target_player_index);
		unit_datum *target_player_unit = unit_get(target_player->unit_index);

		match_assert(THIS_FILE, 9279, target_player_unit->unit.player_index==target_player_index);
	}

	if (player->multiplayer.player_display_index != target_player_index)
	{
		if (player->multiplayer.player_display_count > 0 && target_player_index == NONE)
		{
			player->multiplayer.player_display_count = MAX(player->multiplayer.player_display_count - k_alpha_out_display_count_velocity, 0);
		}
		else if (player->multiplayer.player_display_count > 0 && target_player_index != NONE)
		{
			player->multiplayer.player_display_count = MAX(player->multiplayer.player_display_count - k_alpha_in_display_count_velocity, 0);
		}

		if (player->multiplayer.player_display_count == 0)
		{
			player->multiplayer.player_display_index = target_player_index;
		}
	}
	else
	{
		player->multiplayer.player_display_count = MIN(player->multiplayer.player_display_count + k_alpha_in_display_count_velocity, k_full_alpha_display_count);
	}
}

void game_engine_render_debug(void)
{
	game_engine_render_spawn_points();
}

void game_engine_globals_set_simulation_entity(long entity_index)
{
	match_assert(THIS_FILE, 9334, current_game_engine());

	game_engine_globals->simulation_entity_index = entity_index;
}

long game_engine_globals_get_simulation_entity(void)
{
	long entity_index = NONE;

	if (current_game_engine())
	{
		entity_index = game_engine_globals->simulation_entity_index;
	}

	return entity_index;
}

void game_engine_globals_set_statborg_simulation_entity(long entity_index)
{
	match_assert(THIS_FILE, 9356, current_game_engine());

	game_engine_globals->statborg_simulation_entity_index = entity_index;
}

long game_engine_globals_get_statborg_simulation_entity(void)
{
	long entity_index = NONE;

	if (current_game_engine())
	{
		entity_index = game_engine_globals->statborg_simulation_entity_index;
	}

	return entity_index;
}

void game_engine_globals_set_player_entity(short absolute_player_index, long entity_index)
{
	match_assert(THIS_FILE, 9379, current_game_engine());
	match_assert(THIS_FILE, 9380, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	game_engine_globals->player_simulation_entity_indices[absolute_player_index] = entity_index;
}

long game_engine_globals_get_player_entity(short absolute_player_index)
{
	long entity_index = NONE;

	match_assert(THIS_FILE, 9392, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	if (current_game_engine())
	{
		entity_index = game_engine_globals->player_simulation_entity_indices[absolute_player_index];
	}

	return entity_index;
}

long game_engine_globals_get_simulation_entity_type(void)
{
	long entity_type = NONE;

	if (current_game_engine())
	{
		entity_type = current_game_engine()->get_simulation_entity_type();
	}

	return entity_type;
}

void game_engine_globals_build_simulation_baseline(long state_data_size, void *state_data)
{
	match_assert(THIS_FILE, 9419, current_game_engine());

	current_game_engine()->build_simulation_baseline(state_data_size, state_data);
}

void game_engine_globals_build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data)
{
	match_assert(THIS_FILE, 9430, current_game_engine());

	current_game_engine()->build_simulation_update(update_mask, state_data_size, state_data);
}

bool game_engine_globals_apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data)
{
	match_assert(THIS_FILE, 9443, current_game_engine());

	bool update_success = current_game_engine()->apply_simulation_update(update_mask, state_data_size, state_data);
	return update_success;
}

void game_engine_globals_build_player_baseline(short player_absolute_index, long state_data_size, void *state_data)
{
	match_assert(THIS_FILE, 9454, current_game_engine());

	current_game_engine()->build_player_baseline(player_absolute_index, state_data_size, state_data);
}

void game_engine_globals_build_player_update(short player_absolute_index, unsigned long *update_mask, long state_data_size, void *state_data)
{
	match_assert(THIS_FILE, 9466, current_game_engine());

	current_game_engine()->build_player_update(player_absolute_index, update_mask, state_data_size, state_data);
}

bool game_engine_globals_apply_player_update(short player_absolute_index, unsigned long update_mask, long state_data_size, void const *state_data)
{
	match_assert(THIS_FILE, 9480, current_game_engine());

	bool update_success = current_game_engine()->apply_player_update(player_absolute_index, update_mask, state_data_size, state_data);
	return update_success;
}

c_game_statborg *game_engine_get_statborg(void)
{
	c_game_statborg *result = NULL;

	if (current_game_engine())
	{
		result = &game_engine_globals->stats;
	}

	return result;
}

void game_engine_globals_build_statborg_baseline(long state_data_size, void *state_data)
{
	match_assert(THIS_FILE, 9503, current_game_engine());

	game_engine_get_statborg()->build_statborg_baseline(state_data_size, state_data);
}

void game_engine_globals_build_statborg_update(unsigned long *update_mask, long state_data_size, void *state_data)
{
	match_assert(THIS_FILE, 9514, current_game_engine());

	c_game_statborg *statborg = game_engine_get_statborg();

	match_assert(THIS_FILE, 9516, statborg);

	statborg->build_statborg_update(update_mask, state_data_size, state_data);
}

bool game_engine_globals_apply_statborg_update(unsigned long update_mask, long state_data_size, void const *state_data)
{
	match_assert(THIS_FILE, 9530, current_game_engine());

	bool update_success = game_engine_get_statborg()->apply_statborg_update(update_mask, state_data_size, state_data);

	return update_success;
}

void game_engine_promote_to_simulation_authority(void)
{
	long player_absolute_index;

	match_assert(THIS_FILE, 9540, current_game_engine());

	game_engine_globals->candy_monitor_manager.promote_to_simulation_authority();
	game_engine_build_teams();
	game_engine_update_player_speeds();
	current_game_engine()->promote_to_simulation_authority();

#ifdef TAG_BUILD
	game_engine_globals_get_simulation_entity();
#else
	if (game_engine_globals_get_simulation_entity() == NONE)
	{
		simulation_action_game_engine_globals_create();
	}
#endif

	for (player_absolute_index = 0; player_absolute_index < k_maximum_players; player_absolute_index++)
	{
#ifdef TAG_BUILD
		game_engine_globals_get_player_entity((short)player_absolute_index);
#else
		if (game_engine_globals_get_player_entity((short)player_absolute_index) == NONE)
		{
			simulation_action_game_engine_player_create((short)player_absolute_index);
		}
#endif
	}

#ifdef TAG_BUILD
	game_engine_globals_get_statborg_simulation_entity();
#else
	if (game_engine_globals_get_statborg_simulation_entity() == NONE)
	{
		simulation_action_game_statborg_create();
	}
#endif

	if (game_engine_in_round())
	{
		long round_time_limit_in_seconds = current_game_variant()->round_time_limit;

		if (round_time_limit_in_seconds != 0)
		{
			long round_timer_in_seconds = game_engine_globals->round_timer_in_seconds;
			long elapsed_time_in_seconds = round_time_limit_in_seconds - round_timer_in_seconds;
			long elapsed_time_in_ticks = FLOOR(elapsed_time_in_seconds, 1) * game_tick_rate();

			game_engine_globals->round_start_time = game_time_get() - elapsed_time_in_ticks;
		}
	}

	if (game_engine_in_round())
	{
		c_player_in_game_iterator iterator;

		iterator.begin();
		while (iterator.next())
		{
			if (iterator.get_datum()->unit_index == NONE)
			{
				long new_player_respawn_time_in_ticks = _tmpl_MAX<long>(game_tick_rate(), iterator.get_datum()->respawn_timer_seconds * game_tick_rate());

				iterator.get_datum()->respawn_timer = new_player_respawn_time_in_ticks;
			}
		}
	}

	if (game_engine_in_round())
	{
		if (game_engine_has_teams())
		{
			for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
			{
				if (game_engine_is_team_active(team_index) &&
					current_game_variant()->score_to_win_round != 0 &&
					game_engine_get_team_score(team_index) >= current_game_variant()->score_to_win_round)
				{
					game_engine_end_round_with_winner(team_index, false);
				}
			}
		}
		else
		{
			c_player_in_game_iterator iterator;

			iterator.begin();
			while (iterator.next())
			{
				if (current_game_variant()->score_to_win_round != 0 &&
					game_engine_get_player_score(iterator.get_index()) >= current_game_variant()->score_to_win_round)
				{
					game_engine_end_round_with_winner(iterator.get_index(), false);
				}
			}
		}
	}
}

void game_engine_detach_from_simulation(void)
{
	game_engine_globals->simulation_entity_index = NONE;
	game_engine_globals->statborg_simulation_entity_index = NONE;
	game_engine_globals->player_simulation_entity_indices.set_all(NONE);
}

static long game_engine_get_time_left_in_ticks(bool inside_update)
{
	static bool sudden_death_event_sent = false;
	bool force_time_limit = false;
	long time_limit_in_seconds = current_game_variant()->round_time_limit;

#ifndef TAG_BUILD
	if (user_interface_get_automation_desired_network_game_length_seconds())
	{
		force_time_limit = true;
		time_limit_in_seconds = user_interface_get_automation_desired_network_game_length_seconds();
	}

#endif
	long time_left_in_ticks = game_seconds_integer_to_ticks(time_limit_in_seconds) - game_engine_round_time_get();
	time_left_in_ticks = FLOOR(time_left_in_ticks, 0);
	long original_time_in_ticks = time_left_in_ticks;

	time_left_in_ticks = current_game_engine()->get_time_left_in_ticks(time_left_in_ticks, inside_update, !force_time_limit);

	if (inside_update)
	{
		if (time_left_in_ticks != original_time_in_ticks)
		{
			if (!sudden_death_event_sent)
			{
				s_game_engine_event_data event_data;

				game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_sudden_death, &event_data);
				game_engine_send_event(&event_data);
				sudden_death_event_sent = true;
			}
		}
		else
		{
			sudden_death_event_sent = false;
		}
	}

	match_assert(THIS_FILE, 9719, time_left_in_ticks>=0);

	return time_left_in_ticks;
}

bool game_engine_build_player_nav_point(long player_index, s_waypoint_arrow_draw_data *arrow_data)
{
#ifdef TAG_BUILD
	return false;
#else
	player_datum *player = player_get(player_index);
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	s_player_waypoint_data *waypoint_data = &game_engine_globals->player_waypoint_data[absolute_player_index];
	bool success = true;
	bool split_screen = render_globals.player_window_count > 1;
	e_font_id font = split_screen ? _split_screen_hud_message_font : _full_screen_hud_message_font;
	short line_height = (short)font_get_line_height(font);

	arrow_data->force_full_alpha = false;
	arrow_data->draw_border = false;
	arrow_data->arrow_index = 1;
	arrow_data->height_offset = 0.05f;
	arrow_data->distance_height_offset_cap = 0.0f;
	arrow_data->screen_y_offset = (real)line_height;
	arrow_data->object_index = player->unit_index;
	arrow_data->alpha = 1.0f;
	arrow_data->theta = 1.0f;
	arrow_data->icon_count = 1;
	arrow_data->icons[0].waypoint_index = _waypoint_icon_player;
	arrow_data->icons[0].primary_color = *global_real_rgb_black;
	arrow_data->icons[0].secondary_color = *global_real_rgb_black;
	arrow_data->icons[0].theta = 0.0f;
	arrow_data->icons[0].player_index = player_index;

	if (player->unit_index != NONE)
	{
		arrow_data->force_full_alpha = waypoint_data->current_waypoint_action != _player_waypoint_action_none;
		unit_get_head_position(player->unit_index, &arrow_data->position);
		arrow_data->primary_color = *default_hud_color(render.user_index);

		if (voice_lifecycle_in_game() && voice_player_is_talking(DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)))
		{
			arrow_data->draw_border = true;
			arrow_data->secondary_color = *global_real_rgb_white;
		}
		else
		{
			switch (waypoint_data->current_waypoint_action)
			{
			case _player_waypoint_action_none:
				arrow_data->secondary_color = *default_hud_color(render.user_index);
				break;
			case _player_waypoint_action_firing:
				arrow_data->draw_border = true;
				arrow_data->secondary_color = *global_real_rgb_yellow;
				break;
			case _player_waypoint_action_talking:
				arrow_data->draw_border = true;
				arrow_data->secondary_color = *global_real_rgb_white;
				break;
			case _player_waypoint_action_taking_damage:
				arrow_data->draw_border = true;
				arrow_data->secondary_color = *global_real_rgb_red;
				break;
			case _player_waypoint_action_ack_positive:
				arrow_data->draw_border = true;
				arrow_data->secondary_color = *global_real_rgb_blue;
				break;
			case _player_waypoint_action_ack_negative:
				arrow_data->draw_border = true;
				arrow_data->secondary_color = *global_real_rgb_grey;
				break;
			default:
				arrow_data->draw_border = true;
				arrow_data->secondary_color = *global_real_rgb_red;
				break;
			}
		}
	}
	else if (waypoint_data->last_living_location_valid && waypoint_data->total_time_to_respawn_in_ticks)
	{
		arrow_data->position = waypoint_data->last_living_location;
		arrow_data->primary_color = *global_real_rgb_red;
		arrow_data->secondary_color = *global_real_rgb_red;
		arrow_data->theta = 1.0f - (real)waypoint_data->current_time_to_respawn_in_ticks / (real)waypoint_data->total_time_to_respawn_in_ticks;
		arrow_data->icons[0].waypoint_index = _waypoint_icon_dead_player;
		arrow_data->icons[0].primary_color = *global_real_rgb_red;
		arrow_data->icons[0].secondary_color = *global_real_rgb_red;
	}
	else
	{
		success = false;
	}

	return success;
#endif
}

void game_engine_set_player_waypoint_action(long player_index, char action)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	s_player_waypoint_data *waypoint = &game_engine_globals->player_waypoint_data[absolute_player_index];

	if (!game_is_predicted())
	{
#ifndef TAG_BUILD
		long old_action = waypoint->current_waypoint_action;

#endif
		if (action == _player_waypoint_action_none)
		{
			waypoint->current_waypoint_action = action;
			waypoint->current_waypoint_action_timer = 0;
			waypoint->next_waypoint_action = _player_waypoint_action_none;
		}
		else if (waypoint->current_waypoint_action == _player_waypoint_action_none)
		{
			waypoint->current_waypoint_action = action;
			waypoint->current_waypoint_action_timer = (char)game_seconds_to_ticks_round(k_waypoint_action_seconds);
		}
		else
		{
			if (action != waypoint->current_waypoint_action)
			{
				if (action != waypoint->next_waypoint_action)
				{
					if (waypoint->next_waypoint_action == _player_waypoint_action_none)
					{
						waypoint->next_waypoint_action = action;
					}
					else if (waypoint->current_waypoint_action != _player_waypoint_action_taking_damage)
					{
						waypoint->current_waypoint_action = waypoint->next_waypoint_action;
						waypoint->current_waypoint_action_timer = (char)game_seconds_to_ticks_round(k_waypoint_action_seconds);
						waypoint->next_waypoint_action = action;
					}
					else
					{
						waypoint->next_waypoint_action = action;
					}
				}
			}
			else if (action == _player_waypoint_action_taking_damage || waypoint->next_waypoint_action != _player_waypoint_action_taking_damage)
			{
				waypoint->current_waypoint_action_timer = (char)game_seconds_to_ticks_round(k_waypoint_action_seconds);
			}
		}

#ifndef TAG_BUILD
		if (old_action != waypoint->current_waypoint_action)
		{
			simulation_action_game_engine_player_update(absolute_player_index, FLAG(_simulation_game_engine_player_update_waypoint_action_bit));
		}
#endif
	}
}

void update_player_waypoint_data(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	s_player_waypoint_data *waypoint = &game_engine_globals->player_waypoint_data[absolute_player_index];

	if (!game_is_predicted())
	{
#ifndef TAG_BUILD
		long old_action = waypoint->current_waypoint_action;

#endif
		if (waypoint->current_waypoint_action_timer)
		{
			waypoint->current_waypoint_action_timer--;
			if (!waypoint->current_waypoint_action_timer)
			{
				if (waypoint->next_waypoint_action)
				{
					waypoint->current_waypoint_action = waypoint->next_waypoint_action;
					waypoint->current_waypoint_action_timer = (char)game_seconds_to_ticks_round(k_waypoint_action_seconds);
					waypoint->next_waypoint_action = _player_waypoint_action_none;
				}
				else
				{
					waypoint->current_waypoint_action = _player_waypoint_action_none;
					waypoint->current_waypoint_action_timer = 0;
				}
			}
		}

#ifdef TAG_BUILD
		if (waypoint->current_waypoint_action)
#else
		if (old_action != waypoint->current_waypoint_action)
#endif
		{
			simulation_action_game_engine_player_update(absolute_player_index, FLAG(_simulation_game_engine_player_update_waypoint_action_bit));
		}
	}

	if (waypoint->total_time_to_respawn_in_ticks)
	{
		waypoint->current_time_to_respawn_in_ticks = MAX(waypoint->current_time_to_respawn_in_ticks - 1, 0);
		if (!waypoint->current_time_to_respawn_in_ticks)
		{
			waypoint->last_living_location_valid = false;
			waypoint->total_time_to_respawn_in_ticks = 0;
			waypoint->current_time_to_respawn_in_ticks = 0;
		}
	}
}

long game_engine_object_get_emblem_player(long object_index)
{
	long player_index = NONE;

	player_index = player_index_from_unit_index(object_index);
	if (player_index == NONE && TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_biped))
	{
		unit_datum *unit = unit_get(object_index);

		if (unit->unit.last_player_index != NONE && datum_try_and_get(player_data, unit->unit.last_player_index))
		{
			player_index = unit->unit.last_player_index;
		}
	}

	if (player_index == NONE && current_game_engine())
	{
		player_index = current_game_engine()->object_get_emblem_player(object_index);
	}

	return player_index;
}

bool game_engine_weapon_is_bomb(long weapon_index)
{
	bool is_bomb = false;

	if (current_game_variant()->game_engine_index == _game_engine_type_assault && weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_def = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 9993, weapon_def);

		if (weapon_def->weapon.multiplayer_weapon_type == _weapon_multiplayer_type_ctf_flag)
		{
			is_bomb = true;
		}
	}

	return is_bomb;
}

real game_engine_bomb_get_arming_theta(long weapon_index)
{
	real result = 0.0f;

	if (current_game_variant()->game_engine_index == _game_engine_type_assault)
	{
#ifdef TAG_BUILD
		return result;
#else
		return ctf_bomb_get_arming_theta(weapon_index);
#endif
	}

	return result;
}

bool game_engine_game_object_has_fallen_too_far(long object_index)
{
	scenario *current_scenario = global_scenario_get();
	bool fallen_too_far = false;

	if (current_scenario->spawn_data.count > 0)
	{
		s_scenario_spawn_data *spawn_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10029, current_scenario)->spawn_data, 0, s_scenario_spawn_data);

		if (spawn_data->game_object_reset_height != 0.0f && object_index != 0)
		{
			real_point3d position;

			item_get_position_even_if_in_inventory(object_index, &position);
			if (position.z < spawn_data->game_object_reset_height)
			{
				fallen_too_far = true;
			}
		}
	}

	return fallen_too_far;
}

void game_engine_respond_to_betrayal(long dead_player_index, long killing_player_index)
{
	player_datum *dead_player = player_get(dead_player_index);
#ifndef TAG_BUILD
	long absolute_dead_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(dead_player_index);
#endif

	if (dead_player->multiplayer.last_betrayer_player_index == NONE)
	{
		dead_player->multiplayer.last_betrayer_player_index = killing_player_index;
		simulation_action_game_engine_player_update(absolute_dead_player_index, FLAG(_simulation_game_engine_player_update_last_betrayer_bit));
	}
}

bool game_engine_player_is_dead_and_betrayed_by_griefer(long player_index, long *griefer_player_index)
{
	bool found_griefer = false;
	bool dead_and_betrayed_by_griefer = false;
	player_datum *player = player_get(player_index);

	if (player->unit_index == NONE && player->multiplayer.last_betrayer_player_index != NONE)
	{
		player_datum *betraying_player = (player_datum *)datum_try_and_get(player_data, player->multiplayer.last_betrayer_player_index);

		if (betraying_player && betraying_player->configuration.is_griefer && betraying_player->user_index == NONE && !TEST_FLAG(betraying_player->flags, _player_left_game_bit))
		{
			long grief_ticks = game_tick_rate() * 10;

			found_griefer = true;
			if (!TEST_FLAG(player->flags, _player_betrayed_by_griefer_bit))
			{
				SET_FLAG(player->flags, _player_betrayed_by_griefer_bit, true);
				player->time_of_betrayal = game_time_get();
			}

			if (game_time_get() - player->time_of_betrayal < grief_ticks)
			{
				*griefer_player_index = player->multiplayer.last_betrayer_player_index;
				dead_and_betrayed_by_griefer = true;
			}
		}
	}

	if (!found_griefer)
	{
		SET_FLAG(player->flags, _player_betrayed_by_griefer_bit, false);
		player->time_of_betrayal = 0;
	}

	return dead_and_betrayed_by_griefer;
}

void game_engine_boot_player(long booted_player_index)
{
	player_datum *booted_player = NULL;

	match_assert(THIS_FILE, 10125, !game_is_predicted());
	match_assert(THIS_FILE, 10126, booted_player_index != NONE);

	booted_player = (player_datum *)datum_try_and_get(player_data, booted_player_index);
	if (booted_player)
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_player_booted_player, &event_data);
		game_engine_set_event_effect_player_and_team(booted_player_index, &event_data);
		game_engine_send_event(&event_data);
#ifndef TAG_BUILD
		simulation_boot_machine(&booted_player->machine_identifier, true);
#endif
	}
}

static real game_engine_get_user_fade_to_black_amount(long user_index)
{
	real fade_to_black_amount;

	if (user_index == NONE)
	{
		fade_to_black_amount = 1.0f;
	}
	else
	{
		match_assert(THIS_FILE, 10157, user_index>=0 && user_index<k_number_of_users);

		fade_to_black_amount = game_engine_globals->fade_to_black_amount[user_index];
	}

	return fade_to_black_amount;
}

static real game_engine_get_scoreboard_alpha(long user_index)
{
	real alpha = game_ticks_to_seconds((real)local_game_engine_globals.scoreboard_fade_ticks[user_index]) / k_scoreboard_fade_seconds;

	alpha = PIN(alpha, 0.0f, 1.0f);

	return alpha;
}

static void game_engine_update_talkers(void)
{
	word handled_users = 0;
	long user_index;

	for (user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
	{
		long player_index = player_index_from_user_index(user_index);

		if (player_index != NONE)
		{
			word handled_players = 0;
			long player_num;
			c_player_in_game_iterator player_iterator;

			player_iterator.begin();
			while (player_iterator.next())
			{
				if (player_iterator.get_index() != player_index && player_iterator.get_datum()->user_index == NONE)
				{
					long other_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index());
#ifdef TAG_BUILD
					bool other_player_is_talking_to_us = false;
#else
					bool other_player_is_talking_to_us = voice_local_player_hears_remote_talking_player(DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index), other_player_index);
#endif

					if (other_player_is_talking_to_us)
					{
						local_game_engine_globals.user_talker_data[user_index].talking_ticks[other_player_index]++;
						SET_FLAG(handled_players, other_player_index, true);
					}
				}
			}

			for (player_num = 0; player_num < k_maximum_players; player_num++)
			{
				if (!TEST_FLAG(handled_players, player_num))
				{
					local_game_engine_globals.user_talker_data[user_index].talking_ticks[player_num] = 0;
				}
			}

			SET_FLAG(handled_users, user_index, true);
		}
	}

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (!TEST_FLAG(handled_users, user_index))
		{
			local_game_engine_globals.user_talker_data[user_index].talking_ticks.set_all(0);
		}
	}
}

long game_engine_get_current_talker(long user_index)
{
	long most_recent_player_index = NONE;
	short most_recent_player_ticks = SHORT_MAX;
	short const minimum_talking_ticks = 4;
	c_player_in_game_iterator player_iterator;

	player_iterator.begin();
	while (player_iterator.next())
	{
		long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index());
		long talking_ticks = local_game_engine_globals.user_talker_data[user_index].talking_ticks[absolute_player_index];

		if (talking_ticks >= minimum_talking_ticks && talking_ticks < most_recent_player_ticks)
		{
			most_recent_player_ticks = (short)talking_ticks;
			most_recent_player_index = player_iterator.get_index();
		}
	}

	return most_recent_player_index;
}

bool game_engine_hud_should_not_fade_messages(long user_index)
{
	bool result = false;

	if (current_game_engine())
	{
		result = TEST_FLAG(game_engine_globals->fade_to_black_cache_latch, user_index);
	}

	return result;
}

bool game_engine_restricts_object_creation_from_effects(void)
{
	bool result = false;

	if (current_game_engine())
	{
		result = game_engine_globals->performance_flags.test(_game_engine_restrict_object_creation_from_effects_bit);
	}

	return result;
}

/* The weapons, grenades and one vehicle of the multiplayer get other values than the tags have (the changes of the later title updates of the Xbox).
The name of the function is a guess. */
void game_engine_fix_multiplayer_tags(void)
{
	scenario *scenario = global_scenario_get();

	if (scenario->type == _scenario_type_multiplayer)
	{
		s_game_globals *globals = scenario_get_game_globals();
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
		s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10296, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
		long const k_fucked_tag_count = 13;
		long fixed_tag_count = 0;

		{
			long weapon_definition_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10310, runtime_data)->weapons, 3, tag_reference)->index;

			if (weapon_definition_index != NONE)
			{
				weapon_definition *weapon_def = weapon_definition_get(weapon_definition_index);

				if (weapon_def->weapon.barrels.count > 0)
				{
					weapon_barrel_definition *barrel_def = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10318, weapon_def)->weapon.barrels, 0, weapon_barrel_definition);

					match_assert(THIS_FILE, 10320, barrel_def->projectile_error_angle_lower_bound==0.0052359877f);
					match_assert(THIS_FILE, 10321, barrel_def->projectile_error_angle_upper_bound==0.010471975f);

					barrel_def->projectile_error_angle_lower_bound = k_degrees_to_radians * 0.1f;
					barrel_def->projectile_error_angle_upper_bound = k_degrees_to_radians * 0.1f;
					fixed_tag_count++;
				}
			}
		}

		{
			long weapon_definition_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10342, runtime_data)->weapons, 12, tag_reference)->index;

			if (weapon_definition_index != NONE)
			{
				weapon_definition *weapon_def = weapon_definition_get(weapon_definition_index);
				long damage_definition_index = weapon_def->weapon.melee_damage_parameters.combo_damage_effects[0].damage_effect.index;

				if (damage_definition_index != NONE)
				{
					s_damage_effect_definition *damage_def = damage_effect_definition_get(damage_definition_index);

					match_assert(THIS_FILE, 10353, damage_def->damage.damage_minimum==70.0f);
					match_assert(THIS_FILE, 10354, damage_def->damage.damage_lower_bound==70.0f);
					match_assert(THIS_FILE, 10355, damage_def->damage.damage_upper_bound==70.0f);

					damage_def->damage.damage_minimum = 90.0f;
					damage_def->damage.damage_lower_bound = 120.0f;
					damage_def->damage.damage_upper_bound = 120.0f;
					fixed_tag_count++;
				}
			}
		}

		{
			long weapon_definition_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10377, runtime_data)->weapons, 5, tag_reference)->index;

			if (weapon_definition_index != NONE)
			{
				weapon_definition *weapon_def = weapon_definition_get(weapon_definition_index);
				long damage_definition_index = weapon_def->weapon.melee_damage_parameters.combo_damage_effects[0].damage_effect.index;

				if (damage_definition_index != NONE)
				{
					s_damage_effect_definition *damage_def = damage_effect_definition_get(damage_definition_index);

					match_assert(THIS_FILE, 10388, damage_def->damage.damage_minimum==40.0f);
					match_assert(THIS_FILE, 10389, damage_def->damage.damage_lower_bound==120.0f);
					match_assert(THIS_FILE, 10390, damage_def->damage.damage_upper_bound==120.0f);

					damage_def->damage.damage_minimum = 55.0f;
					damage_def->damage.damage_lower_bound = 90.0f;
					damage_def->damage.damage_upper_bound = 90.0f;
					fixed_tag_count++;
				}
			}
		}

		{
			long weapon_definition_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10412, runtime_data)->weapons, 1, tag_reference)->index;

			if (weapon_definition_index != NONE)
			{
				weapon_definition *weapon_def = weapon_definition_get(weapon_definition_index);
				long damage_definition_index = weapon_def->weapon.melee_damage_parameters.combo_damage_effects[0].damage_effect.index;

				if (damage_definition_index != NONE)
				{
					s_damage_effect_definition *damage_def = damage_effect_definition_get(damage_definition_index);

					match_assert(THIS_FILE, 10423, damage_def->damage.damage_minimum==20.0f);
					match_assert(THIS_FILE, 10424, damage_def->damage.damage_lower_bound==60.0f);
					match_assert(THIS_FILE, 10425, damage_def->damage.damage_upper_bound==60.0f);

					damage_def->damage.damage_minimum = 55.0f;
					damage_def->damage.damage_lower_bound = 75.0f;
					damage_def->damage.damage_upper_bound = 75.0f;
					fixed_tag_count++;
				}
			}
		}

		{
			s_game_globals_grenade *grenade_data = GAME_GLOBALS_GET_BLOCK_ELEMENT(globals, grenades, 0, s_game_globals_grenade);
			match_assert(THIS_FILE, 10457, grenade_data);
			long projectile_definition_index = grenade_data->projectile.index;

			if (projectile_definition_index != NONE)
			{
				projectile_definition *projectile_def = projectile_definition_get(projectile_definition_index);
				long damage_definition_index = projectile_def->projectile.detonation_damage.index;

				if (damage_definition_index != NONE)
				{
					s_damage_effect_definition *damage_def = damage_effect_definition_get(damage_definition_index);

					match_assert(THIS_FILE, 10470, damage_def->falloff_radius==0.75f);
					match_assert(THIS_FILE, 10471, damage_def->cutoff_radius==1.75f);
					match_assert(THIS_FILE, 10472, damage_def->damage.damage_minimum==50.0f);
					match_assert(THIS_FILE, 10473, damage_def->damage.damage_lower_bound==150.0f);
					match_assert(THIS_FILE, 10474, damage_def->damage.damage_upper_bound==150.0f);
					match_assert(THIS_FILE, 10475, damage_def->damage.rider_direct_damage_scale==1.0f);
					match_assert(THIS_FILE, 10476, damage_def->damage.rider_maximum_transfer_damage_scale==0.5f);
					match_assert(THIS_FILE, 10477, damage_def->damage.rider_minimum_transfer_damage_scale==0.5f);

					damage_def->falloff_radius = 0.5f;
					damage_def->cutoff_radius = 1.75f;
					damage_def->damage.damage_minimum = 50.0f;
					damage_def->damage.damage_lower_bound = 160.0f;
					damage_def->damage.damage_upper_bound = 160.0f;
					damage_def->damage.rider_direct_damage_scale = 1.5f;
					damage_def->damage.rider_maximum_transfer_damage_scale = 0.75f;
					damage_def->damage.rider_minimum_transfer_damage_scale = 0.75f;
					fixed_tag_count++;
				}
			}
		}

		{
			s_game_globals_grenade *grenade_data = GAME_GLOBALS_GET_BLOCK_ELEMENT(globals, grenades, 0, s_game_globals_grenade);
			long projectile_definition_index = grenade_data->projectile.index;

			if (projectile_definition_index != NONE)
			{
				projectile_definition *projectile_def = projectile_definition_get(projectile_definition_index);

				match_assert(THIS_FILE, 10510, projectile_def->projectile.arming_time==1.5f);

				projectile_def->projectile.arming_time = 1.3f;
				fixed_tag_count++;
			}
		}

		{
			s_game_globals_grenade *grenade_data = GAME_GLOBALS_GET_BLOCK_ELEMENT(globals, grenades, 1, s_game_globals_grenade);
			long projectile_definition_index = grenade_data->projectile.index;

			if (projectile_definition_index != NONE)
			{
				projectile_definition *projectile_def = projectile_definition_get(projectile_definition_index);
				long damage_definition_index = projectile_def->projectile.detonation_damage.index;

				if (damage_definition_index != NONE)
				{
					s_damage_effect_definition *damage_def = damage_effect_definition_get(damage_definition_index);

					match_assert(THIS_FILE, 10549, damage_def->falloff_radius==0.75f);
					match_assert(THIS_FILE, 10550, damage_def->cutoff_radius==1.5f);
					match_assert(THIS_FILE, 10551, damage_def->damage.damage_minimum==50.0f);
					match_assert(THIS_FILE, 10552, damage_def->damage.damage_lower_bound==120.0f);
					match_assert(THIS_FILE, 10553, damage_def->damage.damage_upper_bound==120.0f);
					match_assert(THIS_FILE, 10554, damage_def->damage.rider_direct_damage_scale==1.0f);
					match_assert(THIS_FILE, 10555, damage_def->damage.rider_maximum_transfer_damage_scale==0.5f);
					match_assert(THIS_FILE, 10556, damage_def->damage.rider_minimum_transfer_damage_scale==0.5f);

					damage_def->falloff_radius = 0.5f;
					damage_def->cutoff_radius = 1.75f;
					damage_def->damage.damage_minimum = 50.0f;
					damage_def->damage.damage_lower_bound = 200.0f;
					damage_def->damage.damage_upper_bound = 200.0f;
					damage_def->damage.rider_direct_damage_scale = 1.5f;
					damage_def->damage.rider_maximum_transfer_damage_scale = 0.75f;
					damage_def->damage.rider_minimum_transfer_damage_scale = 0.75f;
					fixed_tag_count++;
				}
			}
		}

		{
			s_game_globals_grenade *grenade_data = GAME_GLOBALS_GET_BLOCK_ELEMENT(globals, grenades, 1, s_game_globals_grenade);
			long projectile_definition_index = grenade_data->projectile.index;

			if (projectile_definition_index != NONE)
			{
				projectile_definition *projectile_def = projectile_definition_get(projectile_definition_index);

				match_assert(THIS_FILE, 10590, projectile_def->projectile.arming_time==1.5f);
				match_assert(THIS_FILE, 10591, projectile_def->projectile.detonation_minimum_time==1.5f);
				match_assert(THIS_FILE, 10592, projectile_def->projectile.detonation_maximum_time==1.5f);

				projectile_def->projectile.arming_time = 1.3f;
				projectile_def->projectile.detonation_minimum_time = 0.9f;
				projectile_def->projectile.detonation_maximum_time = 0.9f;
				fixed_tag_count++;
			}
		}

		{
			long weapon_definition_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10612, runtime_data)->weapons, 0, tag_reference)->index;

			if (weapon_definition_index != NONE)
			{
				weapon_definition *weapon_def = weapon_definition_get(weapon_definition_index);
				weapon_barrel_definition *barrel_def = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10617, weapon_def)->weapon.barrels, 0, weapon_barrel_definition);
				long projectile_definition_index = barrel_def->projectile.index;

				if (projectile_definition_index != NONE)
				{
					projectile_definition *projectile_def = projectile_definition_get(projectile_definition_index);
					long damage_definition_index = projectile_def->projectile.impact_damage.index;

					if (damage_definition_index != NONE)
					{
						s_damage_effect_definition *damage_def = damage_effect_definition_get(damage_definition_index);

						match_assert(THIS_FILE, 10629, damage_def->damage.damage_minimum==8.0f);
						match_assert(THIS_FILE, 10630, damage_def->damage.damage_lower_bound==8.0f);
						match_assert(THIS_FILE, 10631, damage_def->damage.damage_upper_bound==8.0f);

						damage_def->damage.damage_minimum = 5.5f;
						damage_def->damage.damage_lower_bound = 5.5f;
						damage_def->damage.damage_upper_bound = 5.5f;
						fixed_tag_count++;
					}
				}
			}
		}

		{
			long weapon_definition_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10651, runtime_data)->weapons, 7, tag_reference)->index;

			if (weapon_definition_index != NONE)
			{
				weapon_definition *weapon_def = weapon_definition_get(weapon_definition_index);
				weapon_barrel_definition *weapon_barrel_def = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10656, weapon_def)->weapon.barrels, 0, weapon_barrel_definition);

				match_assert(THIS_FILE, 10658, weapon_barrel_def->dual_weapon_damage_scale==0.75f);

				weapon_barrel_def->dual_weapon_damage_scale = 0.7f;
				fixed_tag_count++;
			}
		}

		{
			long weapon_definition_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10674, runtime_data)->weapons, 1, tag_reference)->index;

			if (weapon_definition_index != NONE)
			{
				weapon_definition *weapon_def = weapon_definition_get(weapon_definition_index);
				weapon_barrel_definition *barrel_def = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10679, weapon_def)->weapon.barrels, 0, weapon_barrel_definition);
				long projectile_definition_index = barrel_def->projectile.index;

				if (projectile_definition_index != NONE)
				{
					projectile_definition *projectile_def = projectile_definition_get(projectile_definition_index);
					long damage_definition_index = projectile_def->projectile.impact_damage.index;

					if (damage_definition_index != NONE)
					{
						s_damage_effect_definition *damage_def = damage_effect_definition_get(damage_definition_index);

						match_assert(THIS_FILE, 10691, damage_def->damage.damage_lower_bound==4.75f);
						match_assert(THIS_FILE, 10692, damage_def->damage.damage_upper_bound==4.75f);

						damage_def->damage.damage_lower_bound = 4.625f;
						damage_def->damage.damage_upper_bound = 4.625f;
						fixed_tag_count++;
					}
				}
			}
		}

		{
			long weapon_definition_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10713, runtime_data)->weapons, 12, tag_reference)->index;

			if (weapon_definition_index != NONE)
			{
				weapon_definition *weapon_def = weapon_definition_get(weapon_definition_index);
				weapon_barrel_definition *barrel_def = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10718, weapon_def)->weapon.barrels, 0, weapon_barrel_definition);
				long projectile_definition_index = barrel_def->projectile.index;

				if (projectile_definition_index != NONE)
				{
					projectile_definition *projectile_def = projectile_definition_get(projectile_definition_index);
					long damage_definition_index = projectile_def->projectile.detonation_damage.index;

					if (damage_definition_index != NONE)
					{
						s_damage_effect_definition *damage_def = damage_effect_definition_get(damage_definition_index);

						match_assert(THIS_FILE, 10730, damage_def->damage.damage_minimum==25.0f);
						match_assert(THIS_FILE, 10731, damage_def->damage.damage_lower_bound==50.0f);
						match_assert(THIS_FILE, 10732, damage_def->damage.damage_upper_bound==50.0f);

						damage_def->damage.damage_minimum = 30.0f;
						damage_def->damage.damage_lower_bound = 60.0f;
						damage_def->damage.damage_upper_bound = 60.0f;
						fixed_tag_count++;
					}
				}
			}
		}

		{
			long vehicle_definition_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10746, runtime_data)->vehicles, 7, tag_reference)->index;

			if (vehicle_definition_index != NONE)
			{
				vehicle_definition *vehicle_def = vehicle_definition_get(vehicle_definition_index);

				match_assert(THIS_FILE, 10752, vehicle_def->object.bounding_radius==0.42f);

				vehicle_def->object.bounding_radius = 0.5f;
				fixed_tag_count++;
			}
		}

		match_assert(THIS_FILE, 10760, k_fucked_tag_count==fixed_tag_count);
	}
#ifndef TAG_BUILD
	else if (scenario->type == _scenario_type_solo)
	{
		s_campaign_runtime_level_definition const *campaign_map = levels_get_selected_campaign_map();

		if (campaign_map)
		{
			if (csstricmp(campaign_map->scenario_file, "scenarios\\solo\\07a_highcharity\\07a_highcharity") == 0)
			{
				long const k_line_count = 5;
				long const line_indices[k_line_count] = { 28, 29, 38, 39, 40 };
				ai_scenario_mission_dialogue *scenario_mission_dialogue = TAG_BLOCK_GET_ELEMENT(&scenario->ai_mission_dialogue, 0, ai_scenario_mission_dialogue);

				if (scenario_mission_dialogue && scenario_mission_dialogue->mission_dialogue.index != NONE)
				{
					ai_mission_dialogue *mission_dialogue = (ai_mission_dialogue *)tag_get(MISSION_DIALOGUE_DEFINITION_TAG, scenario_mission_dialogue->mission_dialogue.index);

					match_assert(THIS_FILE, 10800, mission_dialogue);
					for (long line_num = 0; line_num < k_line_count; line_num++)
					{
						mission_dialogue_line *line = TAG_BLOCK_GET_ELEMENT(&mission_dialogue->lines, line_indices[line_num], mission_dialogue_line);

						if (line)
						{
							mission_dialogue_variant *variant = TAG_BLOCK_GET_ELEMENT(&line->variants, 0, mission_dialogue_variant);

							if (variant && variant->sound.index != NONE)
							{
								sound_definition *sound = sound_definition_get(variant->sound.index);
								long pitch_range_count;

								match_assert(THIS_FILE, 10811, sound);
								pitch_range_count = sound_definition_get_pitch_range_count(sound);
								for (long pitch_range_index = 0; pitch_range_index < pitch_range_count; pitch_range_index++)
								{
									s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, pitch_range_index);

									if (pitch_range)
									{
										long permutation_count = sound_pitch_range_get_permutation_count(pitch_range);

										for (long permutation_index = 0; permutation_index < permutation_count; permutation_index++)
										{
											s_sound_permutation *sound_permutation = sound_pitch_range_get_permutation(pitch_range, permutation_index);

											if (sound_permutation)
											{
												match_assert(THIS_FILE, 10825, sound_permutation->encoded_gain_db==0);
												sound_permutation->encoded_gain_db = -2;
											}
										}
									}
								}
							}
						}
					}
				}
			}
			else if (csstricmp(campaign_map->scenario_file, "scenarios\\solo\\07b_forerunnership\\07b_forerunnership") == 0)
			{
				ai_scenario_mission_dialogue *scenario_mission_dialogue = TAG_BLOCK_GET_ELEMENT(&scenario->ai_mission_dialogue, 0, ai_scenario_mission_dialogue);

				if (scenario_mission_dialogue && scenario_mission_dialogue->mission_dialogue.index != NONE)
				{
					ai_mission_dialogue *mission_dialogue = (ai_mission_dialogue *)tag_get(MISSION_DIALOGUE_DEFINITION_TAG, scenario_mission_dialogue->mission_dialogue.index);

					match_assert(THIS_FILE, 10844, mission_dialogue);
					mission_dialogue_line *line = TAG_BLOCK_GET_ELEMENT(&mission_dialogue->lines, 32, mission_dialogue_line);

					if (line)
					{
						mission_dialogue_variant *variant = TAG_BLOCK_GET_ELEMENT(&line->variants, 0, mission_dialogue_variant);

						if (variant && variant->sound.index != NONE)
						{
							sound_definition *sound = sound_definition_get(variant->sound.index);
							long pitch_range_count;

							match_assert(THIS_FILE, 10853, sound);
							pitch_range_count = sound_definition_get_pitch_range_count(sound);
							for (long pitch_range_index = 0; pitch_range_index < pitch_range_count; pitch_range_index++)
							{
								s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, pitch_range_index);

								if (pitch_range)
								{
									long permutation_count = sound_pitch_range_get_permutation_count(pitch_range);

									for (long permutation_index = 0; permutation_index < permutation_count; permutation_index++)
									{
										s_sound_permutation *sound_permutation = sound_pitch_range_get_permutation(pitch_range, permutation_index);

										if (sound_permutation)
										{
											match_assert(THIS_FILE, 10867, sound_permutation->encoded_gain_db==0);
											sound_permutation->encoded_gain_db = -2;
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}
#endif
}
