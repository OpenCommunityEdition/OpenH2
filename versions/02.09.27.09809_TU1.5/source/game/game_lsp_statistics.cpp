/* ---------- headers */

#include <stddef.h>

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_lsp_statistics.h"
#include "game/game_options.h"
#include "game/game_results.h"
#include "game/players.h"
#include "input/controllers.h"
#include "interface/user_interface_controller.h"
#include "networking/network_event.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

enum
{
	k_game_engine_type_maximum_count = 16,

	k_lsp_game_results_version = 6,
	k_lsp_campaign_level_complete_results_version = 1,
	k_lsp_statistics_build_number = 9809
};

/* ---------- types */

struct s_universal_variant
{
	unsigned long game_engine_flags;
	long round_setting;
	long score_to_win_round;
	long round_time_limit;
	long join_in_progress;
	long unused14[6];
	long maximum_players;
	long maximum_living_players;
	long lives_per_round;
	long respawn_time;
	long suicide_penalty;
	long shield_setting;
	long unused44[6];
	long team_score_setting;
	long team_respawn_setting;
	long betrayal_penalty;
	long unused68;
	long maximum_allowable_teams;
	long unused70[5];
	char vehicle_respawn_setting;
	char primary_light_land_vehicle;
	char secondary_light_land_vehicle;
	char primary_heavy_land_vehicle;
	char primary_flying_vehicle;
	char secondary_heavy_land_vehicle;
	char primary_turret_vehicle;
	char secondary_turret_vehicle;
	char weapon_set;
	char weapon_respawn_setting;
	char starting_equipment_primary;
	char starting_equipment_secondary;
	long unused90[6];
};

typedef char t_lsp_game_results_layout[
	sizeof(s_lsp_game_results) == 0x152F4 &&
	offsetof(s_lsp_game_results, unknown6) == 0x6 &&
	offsetof(s_lsp_game_results, end_signature) == 0x150B8 &&
	offsetof(s_lsp_game_results, machine_bandwidth_event_counters) == 0x150C0 &&
	sizeof(s_lsp_game_results_machine_bandwidth_event_counters) == 0x12 &&
	offsetof(s_lsp_game_results, machine_ids) == 0x151E8 &&
	offsetof(s_lsp_game_results, player_squad_nonces) == 0x15270 ? 1 : -1];

/* ---------- prototypes */

static void load_game_variant(s_game_variant const *game_variant, s_lsp_game_variant *output);
static void load_universal_variant(s_universal_variant const *universal_variant, s_lsp_universal_variant *output);
static void load_game_results_player_data(s_game_results_player_data const *player_data, s_lsp_game_results_player_data *output);
static void load_player_configuration(s_player_configuration const *configuration, s_lsp_player_configuration *output);
static void load_player_appearance(s_player_appearance const *appearance, s_lsp_player_appearance *output);
static void load_game_results_team_data(s_game_results_team_data const *team_data, s_lsp_game_results_team_data *output);
static void load_game_results_statistics(s_game_results_statistics const *statistics, s_lsp_game_results_statistics *output);
static void load_game_results_events(s_game_results_events const *events, s_lsp_game_results_events *output);
static void load_game_results_machine_data(s_game_results_machine_data const *machine_data, s_lsp_game_results_machine_data *output);
static void load_game_results_machine_bandwidth_event_counters(short const *counters, s_lsp_game_results_machine_bandwidth_event_counters *output);
static void load_controller_settings(s_controller_settings const *settings, s_lsp_controller_settings *output);
static void load_player_profile(s_player_profile const *profile, s_lsp_player_profile *output);
static void check_assumptions(void);

/* ---------- public code */

void load_game_results_into_webstats_structures(s_game_results const *game_results, s_lsp_game_results *output)
{
	check_assumptions();

	csmemset(output, 0xcd, sizeof(*output));
	output->signature = 'bgrs';
	output->version = k_lsp_game_results_version;
	output->unknown6 = 2;
	output->build_number = k_lsp_statistics_build_number;
	output->finish_time = game_results->finish_time;
	output->hopper_identifier = game_results->hopper_identifier;
	for (long language_index = 0; language_index < k_language_count; language_index++)
	{
		csmemcpy(output->hopper_name, game_results->hopper_name, sizeof(output->hopper_name));
	}
	output->hopper_ranked = game_results->hopper_ranked;
	output->hopper_team_based = game_results->hopper_team_based;
	output->hopper_clan_based = game_results->hopper_clan_based;
	output->game_instance = game_results->game_instance;
	load_game_variant(&game_results->game_variant, &output->game_variant);
	output->map_id = game_results->map_id;
	csmemcpy(output->scenario_path, game_results->scenario_path, sizeof(output->scenario_path));
	output->started = game_results->started;
	output->start_time = game_results->start_time;
	output->finished = game_results->finished;
	output->finish_time = game_results->finish_time;
	output->migrated_to_group = game_results->migrated_to_group;
	output->migrated_solo = game_results->migrated_solo;
	output->simulation_aborted = game_results->simulation_aborted;

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		load_game_results_player_data(&game_results->players[player_index], &output->players[player_index]);
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		load_game_results_team_data(&game_results->teams[team_index], &output->teams[team_index]);
	}

	load_game_results_statistics(&game_results->statistics, &output->statistics);
	load_game_results_events(&game_results->events, &output->events);

	for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		s_player_profile profile;
		long profile_index;

		user_interface_controller_get_player_profile(controller_index, &profile, &profile_index);
		load_controller_settings(&profile.controller_settings, &output->controller_settings[controller_index]);
	}

	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		load_game_results_machine_data(&game_results->machines[machine_index], &output->machines[machine_index]);
	}

	output->end_signature = 'egrs';

	output->bandwidth_event_counters_signature = 'bgrs';
	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		load_game_results_machine_bandwidth_event_counters(
			game_results->machine_bandwidth_event_counters[machine_index],
			&output->machine_bandwidth_event_counters[machine_index]);
	}
	output->bandwidth_event_counters_end_signature = 'egrs';

	output->machine_ids_signature = 'bgrs';
	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		output->machine_ids[machine_index] = game_results->machine_ids[machine_index];
	}
	output->machine_ids_end_signature = 'egrs';

	output->player_squad_nonces_signature = 'bgrs';
	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		output->player_squad_nonces[player_index] = game_results->player_squad_nonces[player_index];
	}
	output->player_squad_nonces_end_signature = 'egrs';
}

void load_campaign_level_complete_results_into_webstats_structures(game_options const *options, s_lsp_campaign_level_complete_results *output)
{
	check_assumptions();

	csmemset(output, 0xcd, sizeof(*output));
	output->signature = 'bclc';
	output->version = k_lsp_campaign_level_complete_results_version;
	output->build_number = k_lsp_statistics_build_number;
	output->campaign_id = options->campaign_id;
	output->map_id = options->map_id;
	csmemcpy(output->scenario_path, options->scenario_path, sizeof(output->scenario_path));
	output->campaign_id = options->campaign_id;
	output->campaign_difficulty = options->campaign_difficulty;
	output->campaign_is_cooperative = options->campaign_is_cooperative;

	for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		s_player_profile profile;
		long profile_index;

		user_interface_controller_get_player_profile(controller_index, &profile, &profile_index);
		if (profile_index == NONE)
		{
			load_player_profile(NULL, &output->player_profiles[controller_index]);
		}
		else
		{
			load_player_profile(&profile, &output->player_profiles[controller_index]);
		}
	}

	output->end_signature = 'eclc';
}

/* ---------- private code */

static void load_game_variant(s_game_variant const *game_variant, s_lsp_game_variant *output)
{
	output->signature = 'bgvr';
	csmemcpy(output->name, game_variant->name, sizeof(output->name));
	output->game_engine_index = game_variant->game_engine_index;
	load_universal_variant((s_universal_variant const *)&game_variant->game_engine_flags, &output->universal_variant);
	output->end_signature = 'egvr';
}

static void load_universal_variant(s_universal_variant const *universal_variant, s_lsp_universal_variant *output)
{
	output->signature = 'buvr';
	output->round_setting = universal_variant->round_setting;
	output->score_to_win_round = universal_variant->score_to_win_round;
	output->round_time_limit = universal_variant->round_time_limit;
	output->maximum_players = universal_variant->maximum_players;
	output->respawn_time = universal_variant->respawn_time;
	output->weapon_set = universal_variant->weapon_set;
	output->starting_equipment_primary = universal_variant->starting_equipment_primary;
	output->starting_equipment_secondary = universal_variant->starting_equipment_secondary;
	output->end_signature = 'euvr';
}

static void load_game_results_player_data(s_game_results_player_data const *player_data, s_lsp_game_results_player_data *output)
{
	output->signature = 'bgpd';
	output->exists = player_data->exists;
	output->machine_index = player_data->machine_index;
	csmemcpy(&output->identifier, &player_data->identifier, sizeof(output->identifier));
	load_player_configuration(&player_data->configuration, &output->configuration);
	output->standing = player_data->standing;
	output->unknownA1 = player_data->unknownA1;
	output->score = player_data->score;
	output->end_signature = 'egpd';
}

static void load_player_configuration(s_player_configuration const *configuration, s_lsp_player_configuration *output)
{
	output->signature = 'bpcn';
	csmemcpy(output->name, configuration->name, sizeof(output->name));
	load_player_appearance(&configuration->appearance, &output->appearance);
	csmemcpy(output->clan_name, configuration->clan_name, sizeof(output->clan_name));
	csmemcpy(&output->clan_identifier, &configuration->clan, sizeof(output->clan_identifier));
	output->team_index = configuration->team_index;
	output->handicap_level = configuration->handicap_level;
	output->displayed_skill = configuration->displayed_skill;
	output->overall_skill = configuration->overall_skill;
	output->is_griefer = configuration->is_griefer;
	output->bungienet_user_role = configuration->bungienet_user_role;
	output->hopper = configuration->hopper;
	output->hopper_adjusted_skill_level = configuration->hopper_adjusted_skill_level;
	output->hopper_skill_level = configuration->hopper_skill_level;
	output->hopper_experience = configuration->hopper_experience;
	output->end_signature = 'epcn';
}

static void load_player_appearance(s_player_appearance const *appearance, s_lsp_player_appearance *output)
{
	if (appearance == NULL)
	{
		csmemset(output, 0, sizeof(*output));
	}
	else
	{
		csmemcpy(output->colors, appearance->change_color_index, sizeof(output->colors));
		output->character_type = appearance->player_character_type;
		output->foreground_emblem_index = appearance->emblem_info.foreground_emblem_index;
		output->background_emblem_index = appearance->emblem_info.background_emblem_index;
		output->emblem_flags = appearance->emblem_info.flags.get_unsafe();
	}

	output->signature = 'bpap';
	output->end_signature = 'epap';
}

static void load_game_results_team_data(s_game_results_team_data const *team_data, s_lsp_game_results_team_data *output)
{
	output->exists = team_data->exists;
	output->standing = team_data->standing;
	output->score = team_data->score;
	output->clan_skill_level = team_data->clan_skill_level;
	output->clan_experience = team_data->clan_experience;
	csmemcpy(&output->clan_identifier, &team_data->clan_identifier, sizeof(output->clan_identifier));
}

static void load_game_results_statistics(s_game_results_statistics const *statistics, s_lsp_game_results_statistics *output)
{
	output->signature = 'bsta';

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		output->player[player_index].signature = 'bpst';

		output->player[player_index].statistic_count = k_game_results_statistic_count;
		for (long statistic_index = 0; statistic_index < k_game_results_statistic_count; statistic_index++)
		{
			output->player[player_index].statistics[statistic_index] = statistics->player[player_index].statistics[statistic_index];
		}

		output->player[player_index].medal_count = k_game_results_medal_count;
		for (long medal_index = 0; medal_index < k_game_results_medal_count; medal_index++)
		{
			output->player[player_index].medals[medal_index] = statistics->player[player_index].medals[medal_index];
		}

		output->player[player_index].damage_count = k_game_results_tracked_damage_count;
		for (long damage_type = 0; damage_type < k_game_results_tracked_damage_count; damage_type++)
		{
			output->player[player_index].damage[damage_type].valid = statistics->player[player_index].damage[damage_type].valid;

			/* k_game_results_damage_statistic_count is meant */
			output->player[player_index].damage[damage_type].statistic_count = k_game_results_tracked_damage_count;
			for (long statistic_index = 0; statistic_index < k_game_results_tracked_damage_count; statistic_index++)
			{
				output->player[player_index].damage[damage_type].statistics[statistic_index] = statistics->player[player_index].damage[damage_type].statistics[statistic_index];
			}
		}

		output->player[player_index].end_signature = 'epst';
	}

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		for (long other_player_index = 0; other_player_index < k_maximum_players; other_player_index++)
		{
			output->player_vs_player[player_index][other_player_index].statistic_count = k_game_results_player_vs_player_statistic_count;
			for (long statistic_index = 0; statistic_index < k_game_results_player_vs_player_statistic_count; statistic_index++)
			{
				output->player_vs_player[player_index][other_player_index].statistics[statistic_index] = statistics->player_vs_player[player_index][other_player_index].statistics[statistic_index];
			}
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		output->team[team_index].statistic_count = k_game_results_statistic_count;
		for (long statistic_index = 0; statistic_index < k_game_results_statistic_count; statistic_index++)
		{
			output->team[team_index].statistics[statistic_index] = statistics->team[team_index].statistics[statistic_index];
		}
	}

	output->end_signature = 'esta';
}

static void load_game_results_events(s_game_results_events const *events, s_lsp_game_results_events *output)
{
	output->signature = 'beve';
	output->events = *events;
	output->end_signature = 'eeve';
}

static void load_game_results_machine_data(s_game_results_machine_data const *machine_data, s_lsp_game_results_machine_data *output)
{
	output->signature = 'bmac';
	csmemcpy(&output->identifier, &machine_data->identifier, sizeof(output->identifier));
	output->exists = machine_data->exists;
	output->connected_to_host = machine_data->connected_to_host;
	output->host = machine_data->host;
	output->initial_host = machine_data->initial_host;
	output->voluntary_quit = machine_data->voluntary_quit;
	output->end_signature = 'emac';
}

static void load_game_results_machine_bandwidth_event_counters(short const *counters, s_lsp_game_results_machine_bandwidth_event_counters *output)
{
	output->signature = 'bmac';
	csmemcpy(output->counters, counters, sizeof(output->counters));
	output->end_signature = 'emac';
}

static void load_controller_settings(s_controller_settings const *settings, s_lsp_controller_settings *output)
{
	if (settings == NULL)
	{
		csmemset(output, 0, sizeof(*output));
	}
	else
	{
		output->flags = settings->flags.get_unsafe();
		output->button_preset = settings->button_preset;
		output->joystick_preset = settings->joystick_preset;
		output->look_sensitivity = settings->look_sensitivity;
	}

	output->signature = 'bcon';
	output->end_signature = 'econ';
}

static void load_player_profile(s_player_profile const *profile, s_lsp_player_profile *output)
{
	if (profile == NULL)
	{
		csmemset(output, 0, sizeof(*output));
		load_controller_settings(NULL, &output->controller_settings);
		load_player_appearance(NULL, &output->appearance);
	}
	else
	{
		csmemcpy(output->name, profile->name, sizeof(output->name));
		csmemcpy(output->last_used_gamertag, profile->last_used_gamertag, sizeof(output->last_used_gamertag));
		csmemcpy(output->completed_solo_levels, &profile->completed_solo_levels, sizeof(output->completed_solo_levels));
		load_controller_settings(&profile->controller_settings, &output->controller_settings);
		load_player_appearance(&profile->appearance, &output->appearance);
	}

	output->signature = 'bppr';
	output->end_signature = 'eppr';
}

#define check_assumption(expression) \
	if (!(expression)) \
	{ \
		static c_network_event event; \
		if (event.query(_network_event_level_error)) \
		{ \
			event.generate(#expression); \
		} \
	}

static void check_assumptions(void)
{
	check_assumption(_game_engine_type_ctf==1 && _game_engine_type_assault==9 && k_game_engine_type_maximum_count==16);
	check_assumption(k_object_change_color_count==4);
	check_assumption(sizeof(s_emblem_info)==4);
	check_assumption(k_maximum_game_results_events==1000);
	check_assumption(sizeof(s_player_appearance)==16);
	check_assumption(sizeof(s_controller_settings)==20);
	check_assumption(sizeof(s_player_profile)==480);
	check_assumption(k_campaign_difficulty_levels_count==4);
	check_assumption(k_language_count==9);
	check_assumption(k_hopper_maximum_name_length==16);
	check_assumption(sizeof(s_game_results_machine_data)==11);
}
