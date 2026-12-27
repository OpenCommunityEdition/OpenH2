#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_mission_dialogue.h"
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
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_text.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "items/projectile_definitions.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/online/online_strings.h"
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
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_definitions.h"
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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine.cpp"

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

	long title_separation;
	long block_separation;
	long row_height;
	long place_width;
	long emblem_width;
	long wins_width;
	long score_width;
	byte unknown1C[4];
	long netstat_width;
	long width_total;
	bool show_score;
	bool show_team_rounds;
	bool show_player_rounds;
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
};

/* ---------- prototypes */

void game_engine_build_allowable_team_designators(void);
bool game_engine_validate_team_designator_for_new_map(long team_designator);
void game_engine_build_teams(void);
static void game_engine_build_initial_teams(void);
void game_engine_player_connecting_to_game(long player_index, bool connecting);
static void game_engine_recompute_active_teams(void);
void game_engine_initialize_for_new_game(void);
void game_engine_initialize_for_new_round(void);
static void game_engine_reset_player_unit_timers_for_new_round(void);
void game_engine_count_initial_players(void);
void game_engine_initialize_state(void);
void game_engine_game_ending(void);
real linear_to_non_linear_alpha(real alpha);
long players_in_game(void);
bool game_engine_player_is_playing(long player_index);
bool team_has_players(long team_index);
bool game_engine_should_end_round(long *winner_index, bool *end_game_instead_of_round);
void get_living_or_connecting_team_count(long *living_or_connecting_player_index, long *input_living_team_count, long *input_playing_team_count);
void game_engine_build_lighting(void);
bool game_engine_are_teams_tied(void);
bool game_engine_are_players_tied(void);
void get_postgame_hilite_colors(real_argb_color *normal, real_argb_color *column_hilite, real_argb_color *winner);
static void get_selected_color(real_argb_color *selected_color);
void game_engine_draw_name_on_player(long player_index, real alpha);
real game_engine_get_player_name_alpha(long player_index, long other_player_index);
void game_engine_garbage_collect_for_round_switch(void);
bool game_engine_vehicle_has_passengers(long vehicle_index);
void game_engine_update_player_always_invis(long player_index);
long game_engine_choose_winner_index(void);
void game_engine_end_game_external(void);
void game_engine_recompute_team_score(long team_index, long player_adjustment);
void game_engine_end_round_internal(bool suppress_round_end_message);
void game_engine_end_game(void);
void game_engine_update_player(long player_index);
void game_engine_update_player_no_shield(long player_index);
void game_engine_update_test_end_round(void);
void game_engine_update_team(long team_index);
void game_engine_update_time(void);
void game_engine_update_player_speeds(void);
void game_engine_update_after_game_update_state(void);
void game_engine_update_score_and_standing(void);
short game_engine_get_next_shot_id(void);
void game_engine_inherit_respawn_timer(long dead_player_index, long current_respawn_time, long minimum_respawn_time);
bool game_engine_player_is_out_to_force_even_teams(long player_index);
void game_engine_reset_player_respawn_timers(void);
void game_engine_reset_stats_for_round_switch(void);
static s_multiplayer_weapon_tracker *game_engine_multiplayer_weapon_get_internal(long weapon_index);
void game_engine_multiplayer_weapon_drop_internal(long weapon_index, long unit_index);
#ifdef DEBUG
void game_engine_multiplayer_weapons_verify(void);
#else
#define game_engine_multiplayer_weapons_verify() ((void)0)
#endif
void game_engine_rasterize_message(wchar_t const *message, real alpha, real_point2d const *position);
bool game_engine_scoring_allowed(void);
long weapon_definition_index_to_list_index(long definition_index);
long list_index_to_weapon_definition_index(long list_index);
void game_engine_update_player_states(void);
void game_engine_update_player_netdebug_state(void);
long game_engine_get_player_state_index(long player_index);
void game_engine_get_winning_status(long player_index, bool *winning, bool *tied);
bool game_engine_player_is_nearby(real_point3d const *point, real distance);
void game_engine_set_desired_state(long state_index);
bool game_engine_test_trait(long player_index, long trait);
long in_game_score_get_header_name_width(s_score_data *score_data);
long in_game_score_get_team_name_width(s_score_data *score_data);
long in_game_score_get_player_name_width(s_score_data *score_data);
void game_engine_rasterize_in_game_score(long player_index, real alpha);
void in_game_score_render_outline(s_score_data const *score_data, s_score_data::s_player_row const *player_row);
void build_in_game_score_data(long player_index, s_score_data *score_data, real alpha);
void game_engine_generate_title_string(long player_index, long string_length, wchar_t *string);
void build_rectangle_from_origin_and_offset(point2d const *origin, long x, long y, long width, long height, rectangle2d *rectangle);
void build_team_row(point2d const *origin, real alpha, wchar_t const *team_name, long place, long rounds, long score, real_rgb_color const *team_color, bool inactive, s_score_data::s_team_row *team_row, s_score_data *score_data);
void build_player_row(point2d const *origin, real alpha, long player_index, wchar_t const *player_name, long place, long rounds, long score, bool left_game, bool dead, bool no_team, real_rgb_color const *player_color, bool dimmed, s_score_data::s_player_row *player_row, s_score_data *score_data);
real alpha_to_row_alpha(real alpha, long row_index, long row_count);
void seconds_to_unicode_time_string(long seconds, c_static_wchar_string<512> *buffer);
void game_engine_predict_resources(void);
bool game_engine_nearby_player_running_towards_object(long object_index);
bool game_engine_is_team_designator_valid(long team_designator);
long game_engine_next_valid_team(long team_index);
long game_engine_round_time_get(void);
long game_engine_compare_scores(long score_a, long score_b);
long game_engine_compare_players(long player_index_a, long player_index_b, bool full_compare);
long game_engine_compare_teams(long team_index_a, long team_index_b, bool full_compare);
void game_engine_get_in_game_string(string_id string, c_static_wchar_string<512> *text);
void game_engine_update_player_target(long player_index);
long game_engine_get_time_left_in_ticks(bool inside_update);
void update_player_waypoint_data(long player_index);
long game_engine_object_get_emblem_player(long object_index);
real game_engine_get_user_fade_to_black_amount(long user_index);
static real game_engine_get_scoreboard_alpha(long user_index);
void game_engine_update_talkers(void);
void game_engine_update_performance_throttles(long player_count);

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

void game_engine_initialize(void);

void game_engine_dispose(void);

void game_engine_initialize_for_new_map(void);

/* the name is a guess */
void game_engine_count_initial_players(void);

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

void game_engine_build_allowable_team_designators(void);

bool game_engine_validate_team_designator_for_new_map(long team_designator);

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

void game_engine_dispose_from_old_map(void);

void game_engine_player_added(long player_index);

void game_engine_player_activated(long player_index)
{
	if (current_game_engine())
	{
		current_game_engine()->player_activated(player_index);
	}
}

void game_engine_player_left(long player_index);

void game_engine_player_rejoined(long player_index);

void game_engine_player_deleted(long player_index);

void game_engine_player_indices_swapped(long player_absolute_index_a, long player_absolute_index_b);

void game_engine_player_changed_indices(long player_old_index, long player_new_index);

void game_engine_player_connecting_to_game(long player_index, bool connecting);

void game_engine_player_prepare_to_change_team(long player_index, short team_index);

void game_engine_player_changed_names(long player_index, wchar_t const *old_name, wchar_t const *new_name);

static void game_engine_recompute_active_teams(void)
{
	long previous_active_teams = game_engine_globals->active_teams;
	long previous_ever_active_teams = game_engine_globals->ever_active_teams;
	long current_active_teams = 0;
	long ever_active_teams = 0;

	match_assert(THIS_FILE, 1143, game_is_authoritative());
	match_assert(THIS_FILE, 1144, game_engine_has_teams());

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

void game_engine_player_changed_teams(long player_index, short old_team_index, short new_team_index);

void game_engine_player_changed_handicap_levels(long player_index, short old_handicap_level, short new_handicap_level);

void game_engine_user_has_new_unit_index(long user_index);

void game_engine_game_starting(void);

void game_engine_initialize_for_new_game(void);

void game_engine_initialize_for_new_round(void);

__declspec(noinline) static void game_engine_reset_player_unit_timers_for_new_round(void)
{
	c_player_in_game_iterator player_iterator;
	player_iterator.begin();
	while (player_iterator.next())
	{
		player_iterator.get_datum()->multiplayer.without_unit_timer = 0;
		player_iterator.get_datum()->multiplayer.with_unit_timer = NONE;
	}
}

void game_engine_initialize_state(void);

void game_engine_game_ending(void)
{
	if (current_game_engine())
	{
		current_game_engine()->game_ending();
		simulation_action_game_engine_globals_delete();
		simulation_action_game_statborg_delete();
		for (long player_absolute_index = 0; player_absolute_index < k_maximum_players; player_absolute_index++)
		{
			simulation_action_game_engine_player_delete((short)player_absolute_index);
		}
	}
}

long game_engine_get_player_score(long player_index);

long game_engine_get_player_kills(long player_index);

long game_engine_get_player_deaths(long player_index);

long game_engine_get_player_assists(long player_index);

long game_engine_get_team_score(long team_index);

void game_engine_get_timer(long *timer_type, long *timer_seconds)
{
	match_assert(THIS_FILE, 1463, timer_type);
	match_assert(THIS_FILE, 1464, timer_seconds);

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

	match_assert(THIS_FILE, 1477, *timer_type>=0&&*timer_type<k_game_engine_timer_count);
	match_assert(THIS_FILE, 1478, *timer_seconds>=0);
}

real game_engine_get_player_value(long player_index, long value_type);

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

real linear_to_non_linear_alpha(real alpha);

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

bool game_engine_player_is_playing(long player_index);

bool team_has_players(long team_index);

bool game_engine_should_end_round(long *winner_index, bool *end_game_instead_of_round);

void get_living_or_connecting_team_count(long *living_or_connecting_player_index, long *input_living_team_count, long *input_playing_team_count);

void game_engine_build_lighting(void);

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
	match_assert(THIS_FILE, 2020, string != NULL);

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

bool game_engine_hud_should_render(long player_index);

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

	if (player_index != NONE && current_game_engine() && !hud_rendering_disabled())
	{
		current_game_engine()->render(player_index);
		game_results_render();
	}
}

void game_engine_render_before_ui(void);

bool game_engine_suppress_render_scene(void);

void game_engine_render_ui(void);

void game_engine_draw_name_on_player(long player_index, real alpha);

real game_engine_get_player_name_alpha(long player_index, long other_player_index);

void game_engine_garbage_collect(void);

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

bool game_engine_player_has_infinite_ammo(long player_index);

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
				match_assert(THIS_FILE, 2748, player->unit_index==NONE);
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

long match_game_type(long game_engine_type, long game_type_count, short const *game_type);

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
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2988, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

	switch (setting_index)
	{
	case _game_variant_heavy_land_vehicle_map_default:
		break;
	case _game_variant_heavy_land_vehicle_scorpion:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2996, runtime_data)->vehicles, _vehicle_list_scorpion, tag_reference)->index;
		*variant_name = _string_id_multiplayer;
		break;
	case _game_variant_heavy_land_vehicle_wraith:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3001, runtime_data)->vehicles, _vehicle_list_wraith, tag_reference)->index;
		*variant_name = _string_id_multiplayer;
		break;
	case _game_variant_heavy_land_vehicle_random:
		do
		{
			remapped_vehicle_index = get_remapped_heavy_land_vehicle_from_setting_index(definition_index, (char)_random_range(get_random_seed_address(), "random heavy land vehicle", THIS_FILE, 3008, _game_variant_heavy_land_vehicle_scorpion, _game_variant_heavy_land_vehicle_random), variant_name);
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
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3028, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

	switch (setting_index)
	{
	case _game_variant_flying_vehicle_map_default:
		break;
	case _game_variant_flying_vehicle_on:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3037, runtime_data)->vehicles, _vehicle_list_banshee, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_flying_vehicle_unused2:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3042, runtime_data)->vehicles, _vehicle_list_banshee, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_flying_vehicle_random:
		do
		{
			remapped_vehicle_index = get_remapped_flying_vehicle_from_setting_index(definition_index, (char)_random_range(get_random_seed_address(), "random flying vehicle", THIS_FILE, 3049, _game_variant_flying_vehicle_on, _game_variant_flying_vehicle_random), variant_name);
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
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3069, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

	switch (setting_index)
	{
	case _game_variant_turret_vehicle_map_default:
		break;
	case _game_variant_turret_vehicle_machine_gun:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3077, runtime_data)->vehicles, _vehicle_list_machine_gun_turret, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_turret_vehicle_unused2:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3082, runtime_data)->vehicles, _vehicle_list_unused9, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_turret_vehicle_unused3:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3087, runtime_data)->vehicles, _vehicle_list_unused8, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_turret_vehicle_needler_turret:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3092, runtime_data)->vehicles, _vehicle_list_needler_turret, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_turret_vehicle_random:
		do
		{
			remapped_vehicle_index = get_remapped_turret_vehicle_from_setting_index(definition_index, (char)_random_range(get_random_seed_address(), "random turret vehicle", THIS_FILE, 3099, _game_variant_turret_vehicle_machine_gun, _game_variant_turret_vehicle_random), variant_name);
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
		match_unreachable(THIS_FILE, 3149);
		break;
	}

	return remapped_definition_index;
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

bool game_engine_vehicle_has_passengers(long vehicle_index);

long game_engine_get_spawn_monitor_count(void);

void game_engine_spawn_monitor_detach(long monitor_index, long object_index);

void game_engine_update_player_always_invis(long player_index);

bool game_engine_in_round(void);

long game_engine_choose_winner_index(void);

void game_engine_end_game_external(void);

void game_engine_end_round_with_winner(long winner_index, bool end_game);

bool game_engine_adjust_player_score(long player_index, long score_adjustment);

void game_engine_recompute_team_score(long team_index, long player_adjustment);

void game_engine_adjust_player_results_statistic(long player_index, bool pass_to_team, long statistic, long score_adjustment);

void game_engine_end_round_internal(bool suppress_round_end_message);

void game_engine_end_game(void);

void game_engine_update_performance_throttles(long player_count);

void game_engine_update(void);

void game_engine_update_player(long player_index);

void game_engine_update_player_no_shield(long player_index);

void game_engine_update_test_end_round(void);

void game_engine_update_team(long team_index);

void game_engine_update_time(void);

void game_engine_update_player_speeds(void);

void game_engine_update_after_game(void);

void game_engine_update_after_game_update_state(void);

void game_engine_update_score_and_standing(void);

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

void game_engine_player_damaged_player(long attacking_player_index, long damaged_player_index, bool friendly_fire);

void game_engine_player_fired_weapon(long firing_player_index);

short game_engine_notify_shot_fired(long player_index, byte damage_reporting_info);

short game_engine_get_next_shot_id(void);

void game_engine_notify_shot_hit_player(long shooting_player_index, long shot_player_index, short shot_id);

void game_engine_player_killed(long killing_player_index, long dead_player_index, bool friendly_fire, byte damage_reporting_info);

void game_engine_inherit_respawn_timer(long dead_player_index, long current_respawn_time, long minimum_respawn_time);

bool game_engine_player_is_out(long player_index);

bool game_engine_player_is_out_to_force_even_teams(long player_index);

bool game_engine_player_is_out_of_lives(long player_index);

bool game_engine_team_is_out_of_lives(long team_index);

void game_engine_reset_player_respawn_timers(void);

void game_engine_reset_stats_for_round_switch(void);

bool game_engine_should_spawn_player(long player_index);

bool game_engine_running(void)
{
	bool result = current_game_engine() != NULL;

	return result;
}

real game_engine_get_damage_multiplier(long attacker_player_index, long defender_player_index);

__declspec(noinline) bool game_engine_team_is_enemy(short our_team, short other_team)
{
	bool enemy = false;

	if (current_game_engine())
	{
		enemy = current_game_engine()->team_is_enemy(our_team, other_team);
	}

	return enemy;
}

void game_engine_multiplayer_weapon_register(long weapon_index, short multiplayer_weapon_identifier);

void game_engine_multiplayer_weapon_deregister(long weapon_index)
{
	if (current_game_engine())
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		s_multiplayer_weapon_tracker *tracker = game_engine_multiplayer_weapon_get_internal(weapon_index);
		long tracker_index;

		match_assert(THIS_FILE, 7166, tracker);
		if (tracker->owner_unit_index != NONE)
		{
			game_engine_multiplayer_weapon_drop_internal(weapon_index, weapon->item.inventory_unit_index);
		}
		match_vassert(THIS_FILE, 7173, !weapon->weapon.flags.test(_weapon_multiplayer_inventory_flag), "!TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag)");
		match_assert(THIS_FILE, 7174, tracker->owner_unit_index==NONE);
		match_assert(THIS_FILE, 7175, tracker->owner_player_index==NONE);

		current_game_engine()->multiplayer_weapon_deregister(weapon_index);
		weapon->weapon.flags.set(_weapon_multiplayer_tracking_bit, false);
		weapon->weapon.multiplayer_weapon_identifier = NONE;
		simulation_action_object_update(weapon_index, FLAG(_simulation_weapon_update_multiplayer_weapon_identifier_bit));

		tracker_index = tracker - &game_engine_globals->multiplayer_weapons[0];
		match_assert(THIS_FILE, 7191, tracker_index>=0 && tracker_index<game_engine_globals->multiplayer_weapon_count && tracker_index<NUMBEROF(game_engine_globals->multiplayer_weapons));
		if (tracker_index < game_engine_globals->multiplayer_weapon_count - 1)
		{
			game_engine_globals->multiplayer_weapons[tracker_index] = game_engine_globals->multiplayer_weapons[game_engine_globals->multiplayer_weapon_count - 1];
		}
		game_engine_globals->multiplayer_weapon_count--;
	}
}

void game_engine_multiplayer_weapon_picked_up(long weapon_index, long unit_index);

void game_engine_multiplayer_weapon_dropped(long weapon_index, long unit_index)
{
	if (current_game_engine())
	{
		weapon_datum *weapon = weapon_get(weapon_index);

		match_vassert(THIS_FILE, 7246, !weapon->item.flags.test(_item_in_unit_inventory_bit), "!TEST_FLAG(weapon->item.flags, _item_in_unit_inventory_bit)");
		match_assert(THIS_FILE, 7247, weapon->item.inventory_unit_index==NONE);
		game_engine_multiplayer_weapon_drop_internal(weapon_index, unit_index);
	}
}

void game_engine_multiplayer_weapon_handle_player_change(long weapon_index)
{
	if (current_game_engine())
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		s_multiplayer_weapon_tracker *tracker = game_engine_multiplayer_weapon_get_internal(weapon_index);

		match_assert(THIS_FILE, 7266, tracker->owner_unit_index==weapon->item.inventory_unit_index);
		if (tracker->owner_unit_index != NONE)
		{
			unit_datum *unit = unit_get(tracker->owner_unit_index);

			tracker->owner_player_index = unit->unit.player_index;
		}
	}
}

void game_engine_multiplayer_weapon_reset(long weapon_index, real_point3d const *position);

static s_multiplayer_weapon_tracker *game_engine_multiplayer_weapon_get_internal(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	s_multiplayer_weapon_tracker *tracker = NULL;

	match_assert(THIS_FILE, 7324, current_game_engine());
	match_vassert(THIS_FILE, 7327, weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit), "TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_tracking_bit)");
	match_assert(THIS_FILE, 7328, weapon->weapon.multiplayer_weapon_identifier>=0 && weapon->weapon.multiplayer_weapon_identifier<k_multiplayer_maximum_weapon_identifiers);
	for (long tracker_index = 0; tracker_index < game_engine_globals->multiplayer_weapon_count; tracker_index++)
	{
		if (game_engine_globals->multiplayer_weapons[tracker_index].weapon_index == weapon_index)
		{
			match_assert(THIS_FILE, 7335, tracker==NULL);
			tracker = &game_engine_globals->multiplayer_weapons[tracker_index];
			match_assert(THIS_FILE, 7339, tracker->multiplayer_weapon_identifier==weapon->weapon.multiplayer_weapon_identifier);
		}
	}
	match_assert(THIS_FILE, 7344, tracker!=NULL);

	return tracker;
}

s_multiplayer_weapon_tracker const *game_engine_multiplayer_weapon_get(short multiplayer_weapon_identifier);

void game_engine_multiplayer_weapon_drop_internal(long weapon_index, long unit_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	s_multiplayer_weapon_tracker *tracker = game_engine_multiplayer_weapon_get_internal(weapon_index);

	match_assert(THIS_FILE, 7380, current_game_engine());
	match_vassert(THIS_FILE, 7387, weapon->weapon.flags.test(_weapon_multiplayer_inventory_flag), "TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag)");
	match_assert(THIS_FILE, 7388, tracker->owner_unit_index!=NONE);
	match_assert(THIS_FILE, 7389, tracker->owner_unit_index==unit_index);

	weapon->weapon.flags.set(_weapon_multiplayer_inventory_flag, false);
	tracker->owner_unit_index = NONE;
	tracker->owner_player_index = NONE;
	current_game_engine()->multiplayer_weapon_dropped(weapon_index, unit_index);
}

void game_engine_multiplayer_weapons_delete_all(void);

#ifdef DEBUG
void game_engine_multiplayer_weapons_verify(void);
#endif

void game_engine_rasterize_message(wchar_t const *message, real alpha, real_point2d const *position);

bool game_engine_scoring_allowed(void);

long game_engine_get_game_object_list(void);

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

void game_engine_unit_entered_vehicle(long unit_index, long vehicle_index);

void game_engine_player_nearby_item(long player_index, long item_index);

void game_engine_add_starting_equipment(long unit_index);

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

bool game_engine_player_has_shield(long player_index);

long weapon_definition_index_to_list_index(long definition_index);

long list_index_to_weapon_definition_index(long list_index);

void game_engine_update_player_states(void);

void game_engine_update_player_netdebug_state(void);

void game_engine_update_player_sitting_out(void);

long game_engine_get_player_state_index(long player_index);

void game_engine_get_winning_status(long player_index, bool *winning, bool *tied);

bool game_engine_player_is_nearby(real_point3d const *point, real distance);

bool game_engine_hud_get_state_message(long player_index, wchar_t *buffer, long buffer_length, bool for_hud_rendering);

bool game_engine_get_change_colors(s_player_appearance *appearance, short team_index, real_rgb_color *colors)
{
	long team_index_override = NONE;
	bool custom_colors_used = team_index == NONE;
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

	network_get_player_colors((short)team_index_override, custom_colors_used, appearance, colors);

	return game_engine_active;
}

bool game_engine_get_hud_interface_state(long user_index, game_engine_interface_state *state_data);

void game_engine_get_team_color(long team_index, real_rgb_color *color)
{
	*color = network_get_team_color((short)team_index);
}

void game_engine_set_desired_state(long state_index);

void game_engine_player_depower_active_camo(long player_index);

bool game_engine_hud_should_render_motion_sensor(long player_index);

bool game_engine_test_trait(long player_index, long trait)
{
	bool result = false;

	if (game_engine_running() && !result)
	{
		result = current_game_engine()->test_trait(player_index, trait);
	}

	return result;
}

template<long k_string_length>
void in_game_score_build_block(s_score_data::s_block<k_string_length> *block, wchar_t const *string, long string_length, rectangle2d const *bounds, real_argb_color const *background_color, real_argb_color const *text_color, bool centered);

template<long k_string_length>
void in_game_score_render_block_emblem(s_score_data::s_block<k_string_length> *block);

template<long k_string_length>
void in_game_score_render_block_back(s_score_data::s_block<k_string_length> *block);

template<long k_string_length>
void in_game_score_render_block_netstats(s_score_data::s_block<k_string_length> *block);

template<long k_string_length>
void in_game_score_render_block_text(s_score_data::s_block<k_string_length> *block);

/* the name is a guess */
void in_game_score_initialize_widths(s_score_data *score_data, real scale);

long in_game_score_get_header_name_width(s_score_data *score_data);

long in_game_score_get_team_name_width(s_score_data *score_data);

long in_game_score_get_player_name_width(s_score_data *score_data);

void game_engine_rasterize_in_game_score(long player_index, real alpha);

void in_game_score_render_outline(s_score_data const *score_data, s_score_data::s_player_row const *player_row);

void build_in_game_score_data(long player_index, s_score_data *score_data, real alpha);

void game_engine_generate_title_string(long player_index, long string_length, wchar_t *string);

void build_rectangle_from_origin_and_offset(point2d const *origin, long x, long y, long width, long height, rectangle2d *rectangle);

void build_team_row(point2d const *origin, real alpha, wchar_t const *team_name, long place, long rounds, long score, real_rgb_color const *team_color, bool inactive, s_score_data::s_team_row *team_row, s_score_data *score_data);

void build_player_row(point2d const *origin, real alpha, long player_index, wchar_t const *player_name, long place, long rounds, long score, bool left_game, bool dead, bool no_team, real_rgb_color const *player_color, bool dimmed, s_score_data::s_player_row *player_row, s_score_data *score_data);

real alpha_to_row_alpha(real alpha, long row_index, long row_count);

bool game_engine_hud_should_render_messages(long player_index);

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

long game_engine_variant_get_simulation_protocol(s_game_variant const *variant);

void game_engine_player_configuration_cleanup(long player_index, s_player_configuration *configuration);

void game_engine_predict_resources(void);

bool game_engine_allow_dynamic_lighting(void)
{
	bool allow_dynamic_light = true;

	if (game_engine_running())
	{
		allow_dynamic_light = !TEST_FLAG(game_engine_globals->flags, _game_engine_dynamic_lighting_disabled_bit);
	}

	return allow_dynamic_light;
}

bool game_engine_nearby_player_running_towards_object(long object_index);

bool game_engine_is_team_valid(long team_index)
{
	bool is_team_valid = false;

	if (team_index >= 0 && team_index < k_multiplayer_team_count)
	{
		is_team_valid = TEST_FLAG(game_engine_globals->valid_teams, team_index);
	}

	return is_team_valid;
}

bool game_engine_is_team_active(long team_index);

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

long game_engine_compare_scores(long score_a, long score_b);

long game_engine_compare_players(long player_index_a, long player_index_b, bool full_compare);

long game_engine_compare_teams(long team_index_a, long team_index_b, bool full_compare);

void game_engine_get_in_game_string(string_id string, c_static_wchar_string<512> *text);

void game_engine_get_universal_string(string_id string, c_static_wchar_string<512> *text)
{
	s_game_globals *globals = scenario_try_and_get_game_globals();

	if (globals && globals->multiplayer_globals.index != NONE)
	{
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
		s_multiplayer_universal_globals_definition *universal_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10541, multiplayer_globals)->universal, 0, s_multiplayer_universal_globals_definition);
		match_assert(THIS_FILE, 10543, universal_data);

		if (universal_data->multiplayer_text.index != NONE)
		{
			string_list_get_normal_string(universal_data->multiplayer_text.index, string, text);
		}
	}
}

void game_engine_update_player_target(long player_index);

void game_engine_render_debug(void);

void game_engine_globals_set_simulation_entity(long entity_index)
{
	match_assert(THIS_FILE, 10631, current_game_engine());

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
	match_assert(THIS_FILE, 10653, current_game_engine());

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
	match_assert(THIS_FILE, 10676, current_game_engine());
	match_assert(THIS_FILE, 10677, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	game_engine_globals->player_simulation_entity_indices[absolute_player_index] = entity_index;
}

long game_engine_globals_get_player_entity(short absolute_player_index);

long game_engine_globals_get_simulation_entity_type(void);

void game_engine_globals_build_simulation_baseline(long state_data_size, void *state_data);

void game_engine_globals_build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data);

bool game_engine_globals_apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data);

void game_engine_globals_build_player_baseline(short player_absolute_index, long state_data_size, void *state_data);

void game_engine_globals_build_player_update(short player_absolute_index, unsigned long *update_mask, long state_data_size, void *state_data);

bool game_engine_globals_apply_player_update(short player_absolute_index, unsigned long update_mask, long state_data_size, void const *state_data);

c_game_statborg *game_engine_get_statborg(void);

void game_engine_globals_build_statborg_baseline(long state_data_size, void *state_data);

void game_engine_globals_build_statborg_update(unsigned long *update_mask, long state_data_size, void *state_data);

bool game_engine_globals_apply_statborg_update(unsigned long update_mask, long state_data_size, void const *state_data);

void game_engine_promote_to_simulation_authority(void);

void game_engine_detach_from_simulation(void)
{
	game_engine_globals->simulation_entity_index = NONE;
	game_engine_globals->statborg_simulation_entity_index = NONE;
	game_engine_globals->player_simulation_entity_indices.set_all(NONE);
}

long game_engine_get_time_left_in_ticks(bool inside_update);

bool game_engine_build_player_nav_point(long player_index, s_waypoint_arrow_draw_data *arrow_data);

void game_engine_set_player_waypoint_action(long player_index, char action);

void update_player_waypoint_data(long player_index);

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

bool game_engine_weapon_is_bomb(long weapon_index);

real game_engine_bomb_get_arming_theta(long weapon_index)
{
	real result = 0.0f;

	if (current_game_variant()->game_engine_index == _game_engine_type_assault)
	{
		return ctf_bomb_get_arming_theta(weapon_index);
	}

	return result;
}

bool game_engine_game_object_has_fallen_too_far(long object_index);

void game_engine_respond_to_betrayal(long dead_player_index, long killing_player_index);

bool game_engine_player_is_dead_and_betrayed_by_griefer(long player_index, long *griefer_player_index);

void game_engine_boot_player(long booted_player_index);

real game_engine_get_user_fade_to_black_amount(long user_index);

static real game_engine_get_scoreboard_alpha(long user_index)
{
	real alpha = game_ticks_to_seconds((real)local_game_engine_globals.scoreboard_fade_ticks[user_index]) / k_scoreboard_fade_seconds;

	alpha = PIN(alpha, 0.0f, 1.0f);

	return alpha;
}

void game_engine_update_talkers(void);

long game_engine_get_current_talker(long user_index);

bool game_engine_hud_should_not_fade_messages(long user_index)
{
	bool result = false;

	if (current_game_engine())
	{
		result = TEST_FLAG(game_engine_globals->fade_to_black_cache_latch, user_index);
	}

	return result;
}

bool game_engine_restricts_object_creation_from_effects(void);

/* The weapons, grenades and one vehicle of the multiplayer get other values than the tags have (the changes of the later title updates of the Xbox).
The name of the function is a guess. */
void game_engine_fix_multiplayer_tags(void);

void game_engine_end_round_with_winner(long winner_index, bool end_game);
void game_engine_recompute_team_score(long team_index, long player_adjustment);
short game_engine_get_next_shot_id(void);
bool game_engine_player_is_out_to_force_even_teams(long player_index);
bool game_engine_player_is_out_of_lives(long player_index);
long game_engine_compare_scores(long score_a, long score_b);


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

void game_engine_player_indices_swapped(long player_absolute_index_a, long player_absolute_index_b)
{
	if (current_game_engine())
	{
		game_engine_get_statborg()->player_indices_swapped(player_absolute_index_a, player_absolute_index_b);
	}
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
		score = match_assert_return(THIS_FILE, 1453, game_engine_get_statborg())->get_team_stat(team_index, _statborg_entry_round_score);
	}

	return score;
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

			match_assert(THIS_FILE, 1666, player->configuration.team_index!=NONE);

			if (player->configuration.team_index == team_index)
			{
				result = true;
				break;
			}
		}
	}

	return result;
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

bool game_engine_adjust_player_score(long player_index, long score_adjustment)
{
	match_assert(THIS_FILE, 4402, game_is_authoritative());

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

void game_engine_adjust_player_results_statistic(long player_index, bool pass_to_team, long statistic, long score_adjustment)
{
	player_datum *player = player_get(player_index);
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	game_results_statistic_increment(absolute_player_index, pass_to_team ? player->configuration.team_index : NONE, (e_game_results_statistic)statistic, score_adjustment);
}

void game_engine_end_round_internal(bool suppress_round_end_message)
{
	game_engine_set_desired_state(_game_engine_state_post_round);

	if (!game_is_predicted() && !game_is_finished() && !suppress_round_end_message)
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_round_over, &event_data);
		game_engine_send_event(&event_data);
	}
}

__declspec(noinline) void game_engine_update_player_speeds(void)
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

void game_engine_update_score_and_standing(void)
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
				match_assert(THIS_FILE, 5167, gs);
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
						match_assert(THIS_FILE, 5181, game_engine_is_team_active(player_team_index));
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

__declspec(noinline) bool game_engine_player_is_out(long player_index)
{
	player_datum *player = player_get(player_index);
	bool player_is_out = false;

	match_assert(THIS_FILE, 6660, !game_is_predicted());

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

	match_assert(THIS_FILE, 6955, game_is_authoritative());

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

void game_engine_multiplayer_weapon_picked_up(long weapon_index, long unit_index)
{
	if (current_game_engine())
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		unit_datum *unit = unit_get(unit_index);
		s_multiplayer_weapon_tracker *tracker = game_engine_multiplayer_weapon_get_internal(weapon_index);

		match_vassert(THIS_FILE, 7215, weapon->item.flags.test(_item_in_unit_inventory_bit), "TEST_FLAG(weapon->item.flags, _item_in_unit_inventory_bit)");
		match_assert(THIS_FILE, 7216, weapon->item.inventory_unit_index==unit_index);
		match_vassert(THIS_FILE, 7219, !weapon->weapon.flags.test(_weapon_multiplayer_inventory_flag), "!TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag)");
		match_assert(THIS_FILE, 7220, tracker->owner_unit_index==NONE);
		match_assert(THIS_FILE, 7221, tracker->owner_player_index==NONE);

		tracker->owner_unit_index = unit_index;
		tracker->owner_player_index = unit->unit.player_index;
		weapon->weapon.flags.set(_weapon_multiplayer_inventory_flag, true);
		current_game_engine()->multiplayer_weapon_picked_up(weapon_index, unit_index);
	}
}

void game_engine_multiplayer_weapon_reset(long weapon_index, real_point3d const *position)
{
	if (current_game_engine())
	{
		weapon_datum *weapon = weapon_get(weapon_index);

		match_vassert(THIS_FILE, 7286, weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit), "TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_tracking_bit)");
		match_assert(THIS_FILE, 7287, weapon->weapon.multiplayer_weapon_identifier>=0 && weapon->weapon.multiplayer_weapon_identifier<k_multiplayer_maximum_weapon_identifiers);
		if (weapon->weapon.flags.test(_weapon_multiplayer_inventory_flag))
		{
			match_assert(THIS_FILE, 7293, weapon->item.inventory_unit_index!=NONE);
			unit_force_drop_weapon(weapon->item.inventory_unit_index, weapon_index, true);
		}
		match_vassert(THIS_FILE, 7298, !weapon->weapon.flags.test(_weapon_multiplayer_inventory_flag), "!TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag)");
		match_assert(THIS_FILE, 7299, weapon->item.inventory_unit_index==NONE);
		match_assert(THIS_FILE, 7300, weapon->object.parent_object_index==NONE);

		object_set_position(weapon_index, position, global_forward3d, global_up3d, NULL);
		object_reset(weapon_index);
		render_object_invalidate_render_state(weapon_index);
		weapon->item.last_relevant_time = NONE;
		weapon->item.ignore_object_index = NONE;
	}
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
				match_assert(THIS_FILE, 7364, tracker->weapon_index!=NONE);
				break;
			}
		}
	}

	return tracker;
}

void game_engine_multiplayer_weapons_delete_all(void)
{
	long weapon_indices[k_maximum_multiplayer_weapons];
	long weapon_count = 0;

	for (long tracker_index = 0; tracker_index < game_engine_globals->multiplayer_weapon_count; tracker_index++)
	{
		match_assert(THIS_FILE, 7415, weapon_count<NUMBEROF(weapon_indices));
		weapon_indices[weapon_count++] = game_engine_globals->multiplayer_weapons[tracker_index].weapon_index;
	}

	for (long weapon_num = 0; weapon_num < weapon_count; weapon_num++)
	{
		game_engine_multiplayer_weapon_deregister(weapon_indices[weapon_num]);
		object_delete(weapon_indices[weapon_num]);
	}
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
			match_assert(THIS_FILE, 7587, game_engine_globals->multiplayer_weapons[tracker_index].weapon_index!=NONE);
			object_list_add(object_list_index, game_engine_globals->multiplayer_weapons[tracker_index].weapon_index);
		}
	}

	return object_list_index;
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

void game_engine_get_winning_status(long player_index, bool *winning, bool *tied)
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

bool game_engine_player_is_nearby(real_point3d const *point, real distance)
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

void game_engine_set_desired_state(long state_index)
{
	if (game_is_authoritative())
	{
		match_assert(THIS_FILE, 8686, state_index>=0 && state_index<k_game_engine_state_count);

		game_engine_globals->desired_state = state_index;
	}
	else
	{
		match_vassert(THIS_FILE, 8692, false, "client tried to call game_engine_set_desired_state");
	}
}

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

bool game_engine_nearby_player_running_towards_object(long object_index)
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

			match_assert(THIS_FILE, 10250, is_team_active==team_is_really_active);
		}
#endif
	}

	return is_team_active;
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
			match_assert(THIS_FILE, 10390, statborg);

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

		match_assert(THIS_FILE, 10458, statborg);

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

long game_engine_globals_get_player_entity(short absolute_player_index)
{
	long entity_index = NONE;

	match_assert(THIS_FILE, 10689, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	if (current_game_engine())
	{
		entity_index = game_engine_globals->player_simulation_entity_indices[absolute_player_index];
	}

	return entity_index;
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
	match_assert(THIS_FILE, 10800, current_game_engine());

	game_engine_get_statborg()->build_statborg_baseline(state_data_size, state_data);
}

void game_engine_globals_build_statborg_update(unsigned long *update_mask, long state_data_size, void *state_data)
{
	match_assert(THIS_FILE, 10811, current_game_engine());

	c_game_statborg *statborg = game_engine_get_statborg();

	match_assert(THIS_FILE, 10813, statborg);

	statborg->build_statborg_update(update_mask, state_data_size, state_data);
}

bool game_engine_globals_apply_statborg_update(unsigned long update_mask, long state_data_size, void const *state_data)
{
	match_assert(THIS_FILE, 10827, current_game_engine());

	bool update_success = game_engine_get_statborg()->apply_statborg_update(update_mask, state_data_size, state_data);

	return update_success;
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

bool game_engine_restricts_object_creation_from_effects(void)
{
	bool result = false;

	if (current_game_engine())
	{
		result = game_engine_globals->performance_flags.test(_game_engine_restrict_object_creation_from_effects_bit);
	}

	return result;
}

long game_engine_get_player_state_index(long player_index);


void c_candy_monitor_manager::create_object(long monitor_index)
{
	scenario *scenario = global_scenario_get();
	scenario_netgame_equipment *netgame_equipment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3504, scenario)->netgame_equipment, monitor_index, scenario_netgame_equipment);
	s_candy_monitor *monitor = &m_candy_monitors[monitor_index];
	long original_definition_index = NONE;
	long object_definition_index = NONE;
	string_id variant_name = _string_id_empty_string;

	match_assert(THIS_FILE, 3511, netgame_equipment);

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

void c_candy_monitor_manager::promote_to_simulation_authority()
{
	scenario *scenario = global_scenario_get();
	c_object_iterator<object_datum> candy_iterator;

	match_assert(THIS_FILE, 3697, !game_is_predicted());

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

void c_candy_monitor_manager::detach_object(long monitor_index, long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 3950, object->object.multiplayer_spawn_monitor_index==monitor_index);

	if (game_is_predicted())
	{
	}
	else
	{
		scenario *scenario = global_scenario_get();

		match_assert(THIS_FILE, 3962, monitor_index>=0 && monitor_index<scenario->netgame_equipment.count);
		match_assert(THIS_FILE, 3965, m_candy_monitors[monitor_index].spawned_object_index==object_index);

		m_candy_monitors[monitor_index].spawned_object_index = NONE;
	}

	object->object.multiplayer_spawn_monitor_index = NONE;
}

long game_engine_get_spawn_monitor_count(void)
{
	scenario *scenario = global_scenario_get();

	return scenario->netgame_equipment.count;
}

void game_engine_player_nearby_item(long player_index, long item_index)
{
	if (current_game_engine())
	{
		item_datum *item = item_get(item_index);

		if (TEST_FLAG(_object_mask_weapon, item->object.object_identifier.get_type()))
		{
			struct weapon_definition *weapon_definition = weapon_definition_get(item->definition_index);
			match_assert(THIS_FILE, 7653, weapon_definition);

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

void game_engine_update_player_states(void)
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
				s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7902, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
				long response_index;

				local_game_engine_globals.user_player_state_data[user_index].current_state_index = current_player_state;
				local_game_engine_globals.user_player_state_data[user_index].current_state_timer = 0;
				local_game_engine_globals.user_player_state_data[user_index].current_state_response_index = NONE;
				match_assert(THIS_FILE, 7911, runtime_data);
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
				s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 8123, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
				s_game_engine_status_response *response = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 8124, runtime_data)->status_responses, local_game_engine_globals.user_player_state_data[user_index].current_state_response_index, s_game_engine_status_response);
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

bool game_engine_weapon_is_bomb(long weapon_index)
{
	bool is_bomb = false;

	if (current_game_variant()->game_engine_index == _game_engine_type_assault && weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_def = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 11291, weapon_def);

		if (weapon_def->weapon.multiplayer_weapon_type == _weapon_multiplayer_type_ctf_flag)
		{
			is_bomb = true;
		}
	}

	return is_bomb;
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

void game_engine_end_round_with_winner(long winner_index, bool end_game);
bool game_engine_player_is_out_of_lives(long player_index);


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
					match_unreachable(THIS_FILE, 2630);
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

long c_candy_monitor_manager::remap_equipment_definition_index(long definition_index)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3161, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
	long remapped_equipment_definition_index = definition_index;

	if (definition_index == TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3164, runtime_data)->grenades, _unit_grenade_human_fragmentation, tag_reference)->index &&
		!current_game_variant()->game_engine_flags.test(_game_engine_grenades_on_map_bit))
	{
		remapped_equipment_definition_index = NONE;
	}
	else if (definition_index == TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3169, runtime_data)->grenades, _unit_grenade_covenant_plasma, tag_reference)->index &&
		!current_game_variant()->game_engine_flags.test(_game_engine_grenades_on_map_bit))
	{
		remapped_equipment_definition_index = NONE;
	}
	else if (definition_index == TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3174, runtime_data)->powerups, _powerup_list_active_camouflage, tag_reference)->index &&
		!current_game_variant()->game_engine_flags.test(_game_engine_active_camo_on_map_bit))
	{
		remapped_equipment_definition_index = NONE;
	}
	else if (definition_index == TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3179, runtime_data)->powerups, _powerup_list_overshield, tag_reference)->index &&
		(!current_game_variant()->game_engine_flags.test(_game_engine_overshields_on_map_bit) || current_game_variant()->shield_setting == _game_variant_shield_setting_no_shields))
	{
		remapped_equipment_definition_index = NONE;
	}

	return remapped_equipment_definition_index;
}

long game_engine_get_player_state_index(long player_index)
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
	match_assert(THIS_FILE, 10716, current_game_engine());

	current_game_engine()->build_simulation_baseline(state_data_size, state_data);
}

void game_engine_globals_build_player_baseline(short player_absolute_index, long state_data_size, void *state_data)
{
	match_assert(THIS_FILE, 10751, current_game_engine());

	current_game_engine()->build_player_baseline(player_absolute_index, state_data_size, state_data);
}

void game_engine_promote_to_simulation_authority(void)
{
	long player_absolute_index;

	match_assert(THIS_FILE, 10837, current_game_engine());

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

short game_engine_get_next_shot_id(void)
{
	return game_engine_next_shot_id++;
}

long weapon_definition_index_to_list_index(long definition_index)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7846, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
	long list_index = NONE;

	match_assert(THIS_FILE, 7849, runtime_data);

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

long list_index_to_weapon_definition_index(long list_index)
{
	long definition_index = NONE;

	if (list_index != NONE)
	{
		s_game_globals *game_globals = scenario_get_game_globals();

		definition_index = game_globals_get_weapon(game_globals, list_index);
	}

	return definition_index;
}

template<long k_string_length>
void in_game_score_build_block(s_score_data::s_block<k_string_length> *block, wchar_t const *string, long string_length, rectangle2d const *bounds, real_argb_color const *background_color, real_argb_color const *text_color, bool centered)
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

void build_rectangle_from_origin_and_offset(point2d const *origin, long x, long y, long width, long height, rectangle2d *rectangle)
{
	rectangle->x0 = origin->x + x;
	rectangle->y0 = origin->y + y;
	rectangle->x1 = rectangle->x0 + width;
	rectangle->y1 = rectangle->y0 + height;
}

long game_engine_compare_scores(long score_a, long score_b)
{
	return score_b - score_a;
}



bool game_engine_player_is_out_of_lives(long player_index);
long weapon_definition_index_to_list_index(long definition_index);
long list_index_to_weapon_definition_index(long list_index);
template<long k_string_length>
void in_game_score_build_block(s_score_data::s_block<k_string_length> *block, wchar_t const *string, long string_length, rectangle2d const *bounds, real_argb_color const *background_color, real_argb_color const *text_color, bool centered);
void build_rectangle_from_origin_and_offset(point2d const *origin, long x, long y, long width, long height, rectangle2d *rectangle);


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

			weapon_set = _random(&seed, NULL, THIS_FILE, 3206) % random_weapon_set_count + _game_variant_weapon_set_rockets;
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


void game_engine_multiplayer_weapons_verify(void)
{
	c_object_iterator<weapon_datum> iterator;

	iterator.begin(_object_mask_weapon, 0);
	while (iterator.next())
	{
		weapon_datum *weapon = iterator.get_datum();

		if (weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit))
		{
			s_multiplayer_weapon_tracker *tracker = game_engine_multiplayer_weapon_get_internal(iterator.get_index());

			match_assert(THIS_FILE, 7451, tracker->weapon_index==iterator.get_index());
			match_assert(THIS_FILE, 7452, tracker->multiplayer_weapon_identifier==weapon->weapon.multiplayer_weapon_identifier);
			match_assert(THIS_FILE, 7453, tracker->owner_unit_index==weapon->item.inventory_unit_index);
			if (tracker->owner_unit_index == NONE)
			{
				match_assert(THIS_FILE, 7456, tracker->owner_player_index==NONE);
			}
			else
			{
				match_assert(THIS_FILE, 7460, tracker->owner_player_index==unit_get(tracker->owner_unit_index)->unit.player_index);
			}
		}
	}

	for (long tracker_index = 0; tracker_index < game_engine_globals->multiplayer_weapon_count; tracker_index++)
	{
		weapon_datum *weapon = weapon_get(game_engine_globals->multiplayer_weapons[tracker_index].weapon_index);

		match_vassert(THIS_FILE, 7474, weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit), "TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_tracking_bit)");
	}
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

void build_team_row(point2d const *origin, real alpha, wchar_t const *team_name, long place, long rounds, long score, real_rgb_color const *team_color, bool inactive, s_score_data::s_team_row *team_row, s_score_data *score_data)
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

void game_engine_dispose(void)
{
}

void game_engine_send_medal_event(long cause_player_index, long effect_player_index, e_game_results_medal medal)
{
	if (medal >= 0)
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_medal, medal, &event_data);
		if (cause_player_index != NONE)
			game_engine_set_event_cause_player_and_team(cause_player_index, &event_data);
		if (effect_player_index != NONE)
			game_engine_set_event_effect_player_and_team(effect_player_index, &event_data);
		event_data.audience_player_index = cause_player_index;
		game_engine_send_event(&event_data);
	}
}

void game_engine_globals_build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data)
{
	match_assert(THIS_FILE, 10727, current_game_engine());

	current_game_engine()->build_simulation_update(update_mask, state_data_size, state_data);
}

bool game_engine_globals_apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data)
{
	match_assert(THIS_FILE, 10740, current_game_engine());

	bool update_success = current_game_engine()->apply_simulation_update(update_mask, state_data_size, state_data);
	return update_success;
}

void game_engine_globals_build_player_update(short player_absolute_index, unsigned long *update_mask, long state_data_size, void *state_data)
{
	match_assert(THIS_FILE, 10763, current_game_engine());

	current_game_engine()->build_player_update(player_absolute_index, update_mask, state_data_size, state_data);
}

bool game_engine_globals_apply_player_update(short player_absolute_index, unsigned long update_mask, long state_data_size, void const *state_data)
{
	match_assert(THIS_FILE, 10777, current_game_engine());

	bool update_success = current_game_engine()->apply_player_update(player_absolute_index, update_mask, state_data_size, state_data);
	return update_success;
}
