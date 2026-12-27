#ifndef __GAME_LSP_STATISTICS_H__
#define __GAME_LSP_STATISTICS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_results.h"
#include "game/players.h"
#include "input/controllers.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

enum
{
	k_lsp_maximum_statistic_count = 64,
	k_lsp_maximum_medal_count = 48,
	k_lsp_maximum_tracked_damage_count = 64,
	k_lsp_maximum_damage_statistic_count = 16
};

/* ---------- forward declarations */

struct game_options;
struct s_game_results;

/* ---------- types */

#pragma pack(push, 1)

struct s_lsp_universal_variant
{
	unsigned long signature;
	long round_setting;
	long score_to_win_round;
	long round_time_limit;
	long maximum_players;
	long respawn_time;
	char weapon_set;
	char starting_equipment_primary;
	char starting_equipment_secondary;
	unsigned long end_signature;
};

struct s_lsp_game_variant
{
	unsigned long signature;
	wchar_t name[k_game_variant_name_length];
	long game_engine_index;
	s_lsp_universal_variant universal_variant;
	unsigned long end_signature;
};

struct s_lsp_player_appearance
{
	unsigned long signature;
	char colors[4];
	char character_type;
	byte foreground_emblem_index;
	byte background_emblem_index;
	byte emblem_flags;
	unsigned long end_signature;
};

struct s_lsp_player_configuration
{
	unsigned long signature;
	wchar_t name[k_maximum_player_profile_name_length];
	s_lsp_player_appearance appearance;
	wchar_t clan_name[16];
	s_clan_identifier clan_identifier;
	byte team_index;
	byte handicap_level;
	byte displayed_skill;
	byte overall_skill;
	char is_griefer;
	byte bungienet_user_role;
	long hopper;
	short hopper_adjusted_skill_level;
	short hopper_skill_level;
	long hopper_experience;
	unsigned long end_signature;
};

struct s_lsp_game_results_player_data
{
	unsigned long signature;
	bool exists;
	char machine_index;
	s_player_identifier identifier;
	s_lsp_player_configuration configuration;
	char standing;
	char unknownA1;
	short score;
	unsigned long end_signature;
};

struct s_lsp_game_results_team_data
{
	bool exists;
	char standing;
	short score;
	short clan_skill_level;
	long clan_experience;
	s_clan_identifier clan_identifier;
};

struct s_lsp_game_results_damage_statistics
{
	bool valid;
	long statistic_count;
	s_integer_statistic statistics[k_lsp_maximum_damage_statistic_count];
};

struct s_lsp_game_results_player_statistics
{
	unsigned long signature;
	long statistic_count;
	s_integer_statistic statistics[k_lsp_maximum_statistic_count];
	long medal_count;
	s_integer_statistic medals[k_lsp_maximum_medal_count];
	long damage_count;
	s_lsp_game_results_damage_statistics damage[k_lsp_maximum_tracked_damage_count];
	unsigned long end_signature;
};

struct s_lsp_game_results_player_vs_player_statistics
{
	long statistic_count;
	s_integer_statistic statistics[k_game_results_player_vs_player_statistic_count];
};

struct s_lsp_game_results_team_statistics
{
	long statistic_count;
	s_integer_statistic statistics[k_lsp_maximum_statistic_count];
};

struct s_lsp_game_results_statistics
{
	unsigned long signature;
	s_lsp_game_results_player_statistics player[k_maximum_players];
	s_lsp_game_results_player_vs_player_statistics player_vs_player[k_maximum_players][k_maximum_players];
	s_lsp_game_results_team_statistics team[k_maximum_teams];
	unsigned long end_signature;
};

struct s_lsp_game_results_events
{
	unsigned long signature;
	s_game_results_events events;
	unsigned long end_signature;
};

struct s_lsp_controller_settings
{
	unsigned long signature;
	unsigned long flags;
	byte button_preset;
	byte joystick_preset;
	byte look_sensitivity;
	unsigned long end_signature;
};

struct s_lsp_game_results_machine_data
{
	unsigned long signature;
	s_machine_identifier identifier;
	bool exists;
	bool connected_to_host;
	bool host;
	bool initial_host;
	bool voluntary_quit;
	unsigned long end_signature;
};

struct s_lsp_game_results_machine_bandwidth_event_counters
{
	unsigned long signature;
	short counters[k_game_results_bandwidth_event_type_count];
	unsigned long end_signature;
};

struct s_lsp_game_results
{
	unsigned long signature;
	short version;
	word unknown6;
	long build_number;
	long hopper_identifier;
	wchar_t hopper_name[k_language_count][k_hopper_maximum_name_length];
	bool hopper_ranked;
	bool hopper_team_based;
	bool hopper_clan_based;
	byte pad133;
	unsigned __int64 game_instance;
	s_lsp_game_variant game_variant;
	long map_id;
	char scenario_path[260];
	bool started;
	unsigned long start_time;
	bool finished;
	unsigned long finish_time;
	bool migrated_to_group;
	bool migrated_solo;
	bool simulation_aborted;
	s_lsp_game_results_player_data players[k_maximum_players];
	s_lsp_game_results_team_data teams[k_maximum_teams];
	s_lsp_game_results_statistics statistics;
	s_lsp_game_results_events events;
	s_lsp_controller_settings controller_settings[k_number_of_controllers];
	s_lsp_game_results_machine_data machines[k_maximum_machines];
	unsigned long end_signature;
	unsigned long bandwidth_event_counters_signature;
	s_lsp_game_results_machine_bandwidth_event_counters machine_bandwidth_event_counters[k_maximum_machines];
	unsigned long bandwidth_event_counters_end_signature;
	unsigned long machine_ids_signature;
	unsigned __int64 machine_ids[k_maximum_machines];
	unsigned long machine_ids_end_signature;
	unsigned long player_squad_nonces_signature;
	s_transport_secure_nonce player_squad_nonces[k_maximum_players];
	unsigned long player_squad_nonces_end_signature;
};

struct s_lsp_player_profile
{
	unsigned long signature;
	wchar_t name[k_maximum_player_profile_name_length];
	char last_used_gamertag[k_player_profile_gamertag_length];
	long completed_solo_levels[k_campaign_difficulty_levels_count];
	s_lsp_controller_settings controller_settings;
	s_lsp_player_appearance appearance;
	unsigned long end_signature;
};

struct s_lsp_campaign_level_complete_results
{
	unsigned long signature;
	long version;
	long build_number;
	long campaign_id;
	long map_id;
	char scenario_path[260];
	short campaign_difficulty;
	bool campaign_is_cooperative;
	s_lsp_player_profile player_profiles[k_number_of_controllers];
	unsigned long end_signature;
};

#pragma pack(pop)

/* ---------- prototypes */

void load_game_results_into_webstats_structures(s_game_results const *game_results, s_lsp_game_results *output);
void load_campaign_level_complete_results_into_webstats_structures(game_options const *options, s_lsp_campaign_level_complete_results *output);

#endif // __GAME_LSP_STATISTICS_H__
