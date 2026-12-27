/* ---------- headers */

#include <stddef.h>

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/sort.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_scoring.h"
#include "game/game_options.h"
#include "game/game_results.h"
#include "game/multiplayer_game_hopper.h"
#include "game/players.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "main/levels.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "networking/logic/logic_matchmaking_composition.h"
#include "networking/logic/network_leaderboard.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/online/online_account_xbox.h"
#include "networking/session/network_session.h"
#include "networking/tools/network_webstats.h"
#include "networking/transport/transport_security.h"
#include "objects/damage_reporting.h"
#include "objects/objects.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "simulation/simulation.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\game\\game_results.cpp"

enum
{
	k_integer_statistic_bits = 15,
	k_maximum_integer_statistic = 32767,
	k_minimum_integer_statistic = 0
};

enum e_integer_statistic_aggregate_operation
{
	_integer_statistic_aggregate_operation_sum = 0,
	_integer_statistic_aggregate_operation_minimum,
	_integer_statistic_aggregate_operation_maximum,
	k_integer_statistic_aggregate_operation_count
};

/* ---------- types */

struct s_integer_statistic_definition
{
	char const *name;
	e_integer_statistic_aggregate_operation aggregate_operation;
	word minimum_value;
	word maximum_value;
	long encoding_bits;
};

struct s_game_results_globals
{
	bool recording;
	bool recording_paused;
	bool updating;
	long next_game_event_index;
	unsigned long game_event_timer;
	c_game_results results;
};

typedef char t_game_results_layout[
	sizeof(s_game_results) == 0xDE78 &&
	offsetof(s_game_results, machine_bandwidth_event_counters) == 0xDCD4 &&
	offsetof(s_game_results, machine_ids) == 0xDD78 &&
	offsetof(s_game_results, player_squad_nonces) == 0xDDF8 ? 1 : -1];
typedef char t_game_results_incremental_layout[sizeof(s_game_results_incremental) == 0x4CC0 ? 1 : -1];
typedef char t_game_results_incremental_update_layout[sizeof(s_game_results_incremental_update) == 0x4FB0 ? 1 : -1];

/* ---------- prototypes */

void game_results_initialize(void);
static void game_results_initialize_statistic_definitions(long statistics_count, s_integer_statistic_definition *statistic_definitions);
void game_results_dispose(void);
void game_results_clear(void);
static long game_results_statistic_get_internal(long player_absolute_index, long team_index, e_game_results_statistic statistic);
void game_results_insert_event(s_game_results_event const *event);
void game_results_statistics_encode(c_bitstream *bitstream, s_integer_statistic_update const *statistic_updates, long statistics_count, s_integer_statistic_definition const *statistic_definitions, long statistics_definitions_count);
bool game_results_statistics_decode(c_bitstream *bitstream, s_integer_statistic_update *statistic_updates, long statistics_count, s_integer_statistic_definition const *statistic_definitions, long statistic_definitions_count);
bool game_results_calculate_incremental_statistics_update(s_integer_statistic const *current_statistics, s_integer_statistic const *previous_statistics, long statistics_count, s_integer_statistic_update *statistics_update, long statistics_update_count);
void game_results_apply_incremental_statistics_update(s_integer_statistic_update const *statistics_update, long statistics_update_count, s_integer_statistic *statistics, long statistics_count);
static bool game_results_sort_players(long player_absolute_index_a, long player_absolute_index_b, void const *compare_data);
static bool game_results_sort_teams(long team_a, long team_b, void const *compare_data);
static void game_results_set_game_started(void);
static bool game_results_player_exists(long player_absolute_index);
static bool game_results_team_exists(long team_index);
static void game_results_set_host(long host_machine_index);
static bool game_results_get_player_position(long player_index, real_point3d *position_out);

/* ---------- globals */

s_integer_statistic_definition g_game_results_statistic_definitions[k_game_results_statistic_count] =
{
	{ "games-played", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-quit", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-disconnected", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-completed", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-won", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-tied", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "rounds-won", _integer_statistic_aggregate_operation_sum, 0, 32, 6 },
	{ "kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "assists", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "deaths", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "betrayals", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "suicides", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "most-kills-in-a-row", _integer_statistic_aggregate_operation_sum, 0, 255, 8 },
	{ "seconds-alive", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "ctf-flag-scores", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-grabs", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-carrier-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-returns", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-scores", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-plants", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-carrier-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-grabs", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-returns", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "oddball-time-with-ball", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "oddball-unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "oddball-kills-as-carrier", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "oddball-ball-carrier-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "king-time-on-hill", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "king-total-control-time", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "king-unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "king-unused", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused", _integer_statistic_aggregate_operation_minimum, 0, 32767, 15 },
	{ "unused", _integer_statistic_aggregate_operation_minimum, 0, 32767, 15 },
	{ "unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused", _integer_statistic_aggregate_operation_maximum, 0, 1023, 10 },
	{ "juggernaut-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "juggernaut-kills-as-juggernaut", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "juggernaut-total-control-time", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "juggernaut-unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "juggernaut-unused", _integer_statistic_aggregate_operation_maximum, 0, 32767, 15 },
	{ "territories-taken", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "territories-lost", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 }
};

s_integer_statistic_definition g_game_results_damage_statistic_definitions[k_game_results_damage_statistic_count] =
{
	{ "damage-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "damage-deaths", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "damage-betrayals", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "damage-suicides", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "damage-shots-fire", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "damage-shots-hit", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "damage-headshots", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 }
};

s_integer_statistic_definition g_game_results_player_vs_player_statistic_definitions[k_game_results_player_vs_player_statistic_count] =
{
	{ "player-vs-player-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "player-vs-player-deaths", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 }
};

s_integer_statistic_definition g_game_results_medal_statistic_definitions[k_game_results_medal_count] =
{
	{ "medeal-multiple-kill-2", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-multiple-kill-3", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-multiple-kill-4", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-multiple-kill-5", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-multiple-kill-6", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-multiple-kill-7-or-more", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-sniper-kill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-collision-kill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-bash-kill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-stealth-kill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-killed-vehicle", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-boarded-vehicle", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-grenade-stick", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-5-kills-in-a-row", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-10-kills-in-a-row", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-15-kills-in-a-row", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-20-kills-in-a-row", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-25-kills-in-a-row", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-grab", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-carrier-kill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-returned", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-planted", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-carrier-kill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-defused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused1", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused2", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused3", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused4", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused5", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused6", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused7", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused8", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 }
};

s_game_results_globals game_results_globals;

/* ---------- code */

void game_results_initialize(void)
{
	csmemset(&game_results_globals, 0, sizeof(game_results_globals));

	NETWORK_EVENT(_network_event_level_message, ("game:results: game results initialized"));

	game_results_initialize_statistic_definitions(k_game_results_statistic_count, g_game_results_statistic_definitions);
	game_results_initialize_statistic_definitions(k_game_results_damage_statistic_count, g_game_results_damage_statistic_definitions);
	game_results_initialize_statistic_definitions(k_game_results_player_vs_player_statistic_count, g_game_results_player_vs_player_statistic_definitions);
	game_results_initialize_statistic_definitions(k_game_results_medal_count, g_game_results_medal_statistic_definitions);
}

static void game_results_initialize_statistic_definitions(long statistics_count, s_integer_statistic_definition *statistic_definitions)
{
	for (long statistic_index = 0; statistic_index < statistics_count; statistic_index++)
	{
		s_integer_statistic_definition *statistic_definition = &statistic_definitions[statistic_index];

		match_assert(THIS_FILE, 240, statistic_definition->minimum_value>=k_minimum_integer_statistic);
		match_assert(THIS_FILE, 241, statistic_definition->maximum_value<=k_maximum_integer_statistic);
		match_assert(THIS_FILE, 242, (statistic_definition->maximum_value-statistic_definition->minimum_value+1)<=(1<<statistic_definition->encoding_bits));
	}
}

void game_results_dispose(void)
{
	csmemset(&game_results_globals, 0, sizeof(game_results_globals));

	NETWORK_EVENT(_network_event_level_message, ("game:results: game results disposed"));
}

void game_results_initialize_for_new_map(void)
{
	NETWORK_EVENT(_network_event_level_status, ("game:results: game results initialized for new map"));

	game_results_clear();

	if (game_engine_running())
	{
		game_options const *game_options = game_options_get();
		c_game_results *game_results = &game_results_globals.results;
		match_assert(THIS_FILE, 268, !game_results->initialized);

		game_results->game_instance = game_options->game_instance;
		game_results->hopper_identifier = game_options->hopper;
		if (game_results->hopper_identifier != NONE)
		{
			c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(game_options->hopper);
			if (hopper_configuration)
			{
				game_results->hopper_clan_based = hopper_configuration->is_clan_based();
				game_results->hopper_ranked = hopper_configuration->is_ranked();
				game_results->hopper_team_based = hopper_configuration->is_team_based();
				for (long language_index = 0; language_index < k_language_count; language_index++)
				{
					hopper_configuration->get_name((e_language)language_index, game_results->hopper_name[language_index]);
				}

				NETWORK_EVENT(_network_event_level_message, ("game:results: hopper %d, clan based %d ranked %d team based %d",
					game_results->hopper_identifier,
					game_results->hopper_clan_based,
					game_results->hopper_ranked,
					game_results->hopper_team_based));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("game:results: game_results_finalize() unable to get hopper configuration for hopper [%d]", game_results->hopper_identifier));
			}
		}

		game_results->game_instance = game_options->game_instance;
		game_results->game_variant = game_options->game_variant;
		game_results->map_id = game_options->map_id;
		csmemcpy(game_results->scenario_path, game_options->scenario_path, sizeof(game_results->scenario_path));

		for (long player_index = 0; player_index < NUMBEROF(game_options->players); player_index++)
		{
			game_player_options const *option_player = &game_options->players[player_index];
			s_game_results_player_data *result_player = &game_results->players[player_index];

			result_player->exists = option_player->valid;
			if (result_player->exists)
			{
				csmemcpy(&result_player->identifier, &option_player->player_identifier, sizeof(result_player->identifier));
				result_player->configuration = option_player->configuration;
				result_player->machine_index = (char)game_results->get_machine_index(&option_player->machine_identifier);
				if (result_player->machine_index == NONE)
				{
					result_player->machine_index = (char)game_results->add_machine(&option_player->machine_identifier);
				}
				match_assert(THIS_FILE, 325, result_player->machine_index!=NONE);

				NETWORK_EVENT(_network_event_level_message, ("game:results: player #%d id %s clan %s team %d exp %d skill %d/%d hopper %d",
					player_index,
					player_identifier_get_string(&result_player->identifier),
					clan_identifier_get_string(&result_player->configuration.clan),
					result_player->configuration.team_index,
					result_player->configuration.hopper_experience,
					result_player->configuration.hopper_adjusted_skill_level,
					result_player->configuration.hopper_skill_level,
					result_player->configuration.hopper));
			}
		}

		game_results->team_game = game_results->game_variant.game_engine_flags.test(_game_engine_teams_enabled_bit);
		if (game_results->team_game)
		{
			for (long player_index = 0; player_index < NUMBEROF(game_results->players); player_index++)
			{
				s_game_results_player_data const *result_player = &game_results->players[player_index];
				if (result_player->exists)
				{
					long team_index = result_player->configuration.team_index;
					if (team_index != NONE)
					{
						match_assert(THIS_FILE, 354, team_index>=0 && team_index<k_maximum_teams);

						if (!game_results->teams[team_index].exists)
						{
							game_results->teams[team_index].exists = true;
							game_results->teams[team_index].standing = NONE;
							game_results->teams[team_index].score = 0;
							clan_identifier_invalidate(&game_results->teams[team_index].clan_identifier);
							game_results->teams[team_index].clan_experience = NONE;
							game_results->teams[team_index].clan_skill_level = NONE;
							if (game_results->hopper_clan_based && clan_identifier_is_valid(&result_player->configuration.clan))
							{
								game_results->teams[team_index].clan_identifier = result_player->configuration.clan;
								game_results->teams[team_index].clan_experience = result_player->configuration.hopper_experience;
								game_results->teams[team_index].clan_skill_level = result_player->configuration.hopper_skill_level;
							}
						}
					}
				}
			}

			for (long team_index = 0; team_index < NUMBEROF(game_results->teams); team_index++)
			{
				s_game_results_team_data const *result_team_data = &game_results->teams[team_index];
				if (result_team_data->exists)
				{
					NETWORK_EVENT(_network_event_level_message, ("game:results: team #%d clan %s exp %d skill %d",
						team_index,
						clan_identifier_get_string(&result_team_data->clan_identifier),
						result_team_data->clan_experience,
						result_team_data->clan_skill_level));
				}
			}
		}

		{
			s_machine_identifier const *local_machine_identifier = game_results->get_local_machine_identifier();
			bool local_machine_is_host = simulation_get_machine_is_host(local_machine_identifier);
			for (long machine_index = 0; machine_index < NUMBEROF(game_results->machines); machine_index++)
			{
				s_game_results_machine_data *result_machine = &game_results->machines[machine_index];
				if (result_machine->exists)
				{
					result_machine->host = simulation_get_machine_is_host(&game_results->machines[machine_index].identifier);
					result_machine->initial_host = result_machine->host;
					if (local_machine_is_host)
					{
						if (result_machine->host)
						{
							result_machine->connected_to_host = true;
						}
						else
						{
							result_machine->connected_to_host = simulation_get_machine_connectivity(&game_results->machines[machine_index].identifier);
						}
					}
					else
					{
						if (result_machine->host)
						{
							result_machine->connected_to_host = simulation_get_machine_connectivity(&game_results->machines[machine_index].identifier);
						}
						else
						{
							result_machine->connected_to_host = false;
						}
					}
				}
			}
		}

		game_results->initialized = true;
		match_assert(THIS_FILE, 435, game_results->validate());

		NETWORK_EVENT(_network_event_level_status, ("game:results: game results initialized from game options"));

		if (game_is_authoritative())
		{
			game_results_start_recording();
		}
	}
}

void game_results_dispose_from_old_map(void)
{
	NETWORK_EVENT(_network_event_level_status, ("game:results: game results disposed from old map"));

	if (game_engine_running())
	{
		c_game_results *game_results = &game_results_globals.results;

		match_assert(THIS_FILE, 458, game_results->initialized);
		match_assert(THIS_FILE, 462, !game_results_get_game_updating());

		if (game_results_get_game_recording())
		{
			game_results_stop_recording();
		}

		if (!game_results->finalized)
		{
			game_results->unreliable = true;

			NETWORK_EVENT(_network_event_level_warning, ("game:results: game_results_dispose_from_old_map() found game results were not finalized, finalizing them"));

			game_results_finalize();
		}
	}
}

bool game_results_get_game_finalized(void)
{
	c_game_results *game_results = &game_results_globals.results;
	match_assert(THIS_FILE, 493, game_results->initialized);

	return game_results->finalized;
}

bool game_results_get_game_started(void)
{
	c_game_results *game_results = &game_results_globals.results;
	match_assert(THIS_FILE, 502, game_results->initialized);

	return game_results->started;
}

void game_results_update(void)
{
	c_game_results *game_results = &game_results_globals.results;

#ifdef DEBUG
	{
		bool should_be_recording;
		bool engine_running = game_engine_running();

		should_be_recording = engine_running && game_is_authoritative();

		match_assert(THIS_FILE, 521, game_results_get_game_recording()==should_be_recording);
	}
#endif

	if (game_results_get_game_recording())
	{
		match_assert(THIS_FILE, 524, !game_results_get_game_updating());
	}

	if (game_results_get_game_updating())
	{
		match_assert(THIS_FILE, 530, !game_results_get_game_recording());
		match_assert(THIS_FILE, 531, !game_is_authoritative());
	}

	if (game_results_get_game_recording())
	{
		match_assert(THIS_FILE, 539, game_results->initialized);
		match_assert(THIS_FILE, 540, game_results->validate());

		if (!game_results->finalized)
		{
			if (!game_results->started)
			{
				game_results_set_game_started();
			}

			for (long team_index = 0; team_index < k_maximum_teams; team_index++)
			{
				if (game_engine_is_team_ever_active(team_index))
				{
					s_game_results_team_data *result_team_data = &game_results_globals.results.teams[team_index];
					if (!result_team_data->exists)
					{
						NETWORK_EVENT(_network_event_level_error, ("game:results: team [#%d] found active which does not exist in game results", team_index));

						result_team_data->exists = true;
					}

					if (!game_results->team_game)
					{
						NETWORK_EVENT(_network_event_level_error, ("game:results: a team exists but game results does not have team game set"));

						game_results->team_game = true;
					}
				}
			}

			for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
			{
				s_game_results_player_data *result_player_data = &game_results_globals.results.players[absolute_player_index];
				player_datum const *player = (player_datum const *)datum_try_and_get_absolute(player_data, absolute_player_index);
				if (player)
				{
					match_assert(THIS_FILE, 584, result_player_data->exists);
					match_assert(THIS_FILE, 585, memcmp(&result_player_data->identifier, &player->player_identifier, sizeof(result_player_data->identifier))==0);

					result_player_data->configuration = player->configuration;
					result_player_data->machine_index = NONE;

					if (game_results->team_game)
					{
						long team_index = result_player_data->configuration.team_index;
						match_assert(THIS_FILE, 602, team_index==NONE||(team_index>=0&&team_index<k_maximum_teams));

						if (team_index != NONE)
						{
							s_game_results_team_data *result_team_data = &game_results_globals.results.teams[team_index];
							if (!result_team_data->exists)
							{
								NETWORK_EVENT(_network_event_level_error, ("game:results: team [#%d] found active which does not exist in game results", team_index));

								result_team_data->exists = true;
								result_team_data->score = 0;
								result_team_data->standing = NONE;
							}
						}
					}

					game_results_globals.results.statistics.player[absolute_player_index].statistics[_game_results_statistic_games_played].value = 1;
				}
			}

			if (game_engine_scoring_update_leaders_is_dirty())
			{
				s_game_engine_score_list score_list;

				game_engine_scoring_build_score_list(&score_list, _game_engine_scoring_type_end_game, false);

				for (long list_team_index = 0; list_team_index < score_list.team_count; list_team_index++)
				{
					short team_index = score_list.team_indices[list_team_index];
					s_game_results_team_data *result_team_data = &game_results_globals.results.teams[team_index];
					long standing = score_list.team_compound_ranks[list_team_index] / 2;

					match_assert(THIS_FILE, 652, standing>=0 && standing<k_maximum_teams);

					result_team_data->standing = (char)standing;
					result_team_data->score = PIN(game_engine_get_team_score(team_index), 0, SHORT_MAX);
				}

				for (long list_player_index = 0; list_player_index < score_list.player_count; list_player_index++)
				{
					long player_index = score_list.player_indices[list_player_index];
					long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
					s_game_results_player_data *result_player_data = &game_results_globals.results.players[absolute_player_index];
					long standing = score_list.player_compound_ranks[list_player_index] / 2;

					match_assert(THIS_FILE, 667, standing>=0 && standing<k_maximum_players);

					result_player_data->standing = (char)standing;
				}
			}

			game_results->fixup_player_machine_references();

			{
				s_transport_unique_identifier const *local_machine_identifier = transport_unique_identifier_get();
				for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
				{
					s_game_results_machine_data *result_machine_data = &game_results->machines[machine_index];
					if (result_machine_data->exists)
					{
						if (csmemcmp(local_machine_identifier, &result_machine_data->identifier, sizeof(s_machine_identifier)) == 0)
						{
							result_machine_data->host = true;
							result_machine_data->connected_to_host = true;
							game_results->machine_ids[machine_index] = online_get_machine_id();
						}
						else
						{
							result_machine_data->host = false;
							result_machine_data->connected_to_host = simulation_get_machine_connectivity(&result_machine_data->identifier);

							long bandwidth_event_counters[k_game_results_bandwidth_event_type_count];
							if (simulation_get_machine_bandwidth_event_counters(&result_machine_data->identifier, NUMBEROF(bandwidth_event_counters), bandwidth_event_counters))
							{
								short *result_bandwidth_event_counters = game_results->machine_bandwidth_event_counters[machine_index];
								for (long event_type = 0; event_type < NUMBEROF(bandwidth_event_counters); event_type++)
								{
									result_bandwidth_event_counters[event_type] = (short)PIN(bandwidth_event_counters[event_type], 0, SHORT_MAX);
								}
							}

							c_network_session *session = NULL;
							s_network_session_peer const *peers = NULL;
							if (network_life_cycle_get_interactive_session(&session) &&
								network_session_get_membership(session, NULL, NULL, NULL, NULL, NULL, &peers, NULL, NULL, NULL))
							{
								long peer_index = session->find_peer_by_machine_identifier(&result_machine_data->identifier);
								if (peer_index != NONE)
								{
									game_results->machine_ids[machine_index] = transport_secure_address_get_machine_id(&peers[peer_index].secure_address);
								}
							}
						}
					}
				}
			}
		}

		match_assert(THIS_FILE, 737, game_results->validate());
	}
}

void game_results_clear(void)
{
	csmemset(&game_results_globals.results, 0, sizeof(game_results_globals.results));
	game_results_globals.next_game_event_index = 0;
	game_results_globals.game_event_timer = system_seconds();

	NETWORK_EVENT(_network_event_level_message, ("game:results: game results cleared"));
}

void game_results_finalize(void)
{
	c_game_results *game_results = &game_results_globals.results;
	match_assert(THIS_FILE, 759, game_results->initialized);
	match_assert(THIS_FILE, 760, !game_results->finalized);

	c_network_session *group_session = NULL;
	if (network_life_cycle_in_group_session(&group_session))
	{
		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (datum_try_and_get_absolute(player_data, player_index))
			{
				c_network_matchmaking_composition const *composition = group_session->get_matchmaking_composition();
				if (composition)
				{
					s_game_results_player_data const *result_player_data = &game_results->players[player_index];
					s_transport_secure_nonce const *squad_nonce = composition->get_player_squad_nonce(&result_player_data->identifier);
					if (squad_nonce != NULL)
					{
						game_results->player_squad_nonces[player_index] = *squad_nonce;
					}
				}
			}
		}
	}

	{
		game_options const *game_options = game_options_get();

		if (game_results->hopper_identifier != game_options->hopper)
		{
			NETWORK_EVENT(_network_event_level_warning, ("game:results: game results hopper (%d) does not match game options hopper (%d)", game_results->hopper_identifier, game_options->hopper));
		}

		if (game_results->game_instance != game_options->game_instance)
		{
			NETWORK_EVENT(_network_event_level_warning, ("game:results: game results game instance (%I64d) does not match game options game instance (%I64d)", game_results->game_instance, game_options->game_instance));
		}

		if (csmemcmp(&game_results->game_variant, &game_options->game_variant, sizeof(game_results->game_variant)) != 0)
		{
			NETWORK_EVENT(_network_event_level_warning, ("game:results: game results game variant does not match game options game variant"));
		}

		if (game_results->map_id != game_options->map_id)
		{
			NETWORK_EVENT(_network_event_level_warning, ("game:results: game results map id (%d) does not match game options map id (%d)", game_results->map_id, game_options->map_id));
		}
	}

	game_results->finalized = true;

	NETWORK_EVENT(_network_event_level_message, ("game:results: game results finalized"));

	if (game_is_multiplayer())
	{
		long local_machine_index = game_results->get_local_machine_index();
		long host_machine_index = game_results->get_host_machine_index();
		bool local_machine_is_host = false;

		if (host_machine_index != NONE)
		{
			local_machine_is_host = local_machine_index == host_machine_index;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("game:results: game_results_finalize() no host machine found, webstats will not be submitted"));
		}

		if (network_leaderboard_get_arbitration_status(game_results_globals.results.game_instance) == _arbitration_status_registered)
		{
			network_leaderboard_complete_arbitration(&game_results_globals.results);
		}
		else
		{
			network_leaderboard_abort_arbitration(false);
		}

		if (local_machine_is_host && !game_results->unreliable)
		{
			NETWORK_EVENT(_network_event_level_message, ("game:results: game_results_finalize() game results submiting to webstats"));

			network_webstats_submit_game_results(&game_results_globals.results);
		}
	}

	user_interface_store_multiplayer_game_statistics_for_postgame_display();

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_data const *result_player_data = &game_results->players[absolute_player_index];
		if (result_player_data->exists)
		{
			if (!player_identifier_is_guest(&result_player_data->identifier))
			{
				NETWORK_EVENT(_network_event_level_message, ("game:results: player %d: id %s: name %ls: clan %s: standing %d: kills %d: exp %d: skill %d/%d hopper %d",
					absolute_player_index,
					player_identifier_get_string(&result_player_data->identifier),
					result_player_data->configuration.name,
					clan_identifier_get_string(&result_player_data->configuration.clan),
					result_player_data->standing,
					game_results->statistics.player[absolute_player_index].statistics[_game_results_statistic_kills].value,
					result_player_data->configuration.hopper_experience,
					result_player_data->configuration.hopper_adjusted_skill_level,
					result_player_data->configuration.hopper_skill_level,
					result_player_data->configuration.hopper));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("game:results: player %d: id %s: standing %d: kills %d: guest",
					absolute_player_index,
					player_identifier_get_string(&result_player_data->identifier),
					result_player_data->standing,
					game_results->statistics.player[absolute_player_index].statistics[_game_results_statistic_kills]));
			}
		}
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_data const *result_player_data = &game_results->players[absolute_player_index];
		if (result_player_data->exists)
		{
			if (result_player_data->machine_index >= 0 && result_player_data->machine_index < NUMBEROF(game_results->machines))
			{
				s_game_results_machine_data const *result_machine_data = &game_results->machines[result_player_data->machine_index];
				short const *bandwidth_event_counters = game_results->machine_bandwidth_event_counters[result_player_data->machine_index];
				if (result_machine_data->exists)
				{
					NETWORK_EVENT(_network_event_level_message, ("game:results: player %d: id %s: machine #%d '%s': bandwidth events n/d/i/c/l %d/%d/%d/%d/%d",
						absolute_player_index,
						player_identifier_get_string(&result_player_data->identifier),
						result_player_data->machine_index,
						transport_unique_identifier_get_string((s_transport_unique_identifier const *)&result_machine_data->identifier),
						bandwidth_event_counters[0],
						bandwidth_event_counters[1],
						bandwidth_event_counters[2],
						bandwidth_event_counters[3],
						bandwidth_event_counters[4]));
				}
			}
		}
	}

	if (game_results->team_game)
	{
		for (long team_index = 0; team_index < NUMBEROF(game_results->teams); team_index++)
		{
			s_game_results_team_data const *result_team_data = &game_results->teams[team_index];
			if (result_team_data->exists)
			{
				NETWORK_EVENT(_network_event_level_message, ("game:results: team #%d clan %s exp %d skill %d standing %d score %d",
					team_index,
					clan_identifier_get_string(&result_team_data->clan_identifier),
					result_team_data->clan_experience,
					result_team_data->clan_skill_level,
					result_team_data->standing,
					result_team_data->score));
			}
		}
	}
}

void game_results_render(void)
{
}

void game_results_set_game_finished(void)
{
	c_game_results *game_results = &game_results_globals.results;
	long host_machine_index = game_results->get_host_machine_index();
	match_assert(THIS_FILE, 992, game_results->initialized);
	match_assert(THIS_FILE, 993, !game_results->finished);

	game_results->finished = true;
	game_results->finish_time = system_seconds();
	if (host_machine_index == NONE)
	{
		game_results_set_host(game_results->get_local_machine_index());
	}
}

void game_results_start_recording(void)
{
	c_game_results *game_results = &game_results_globals.results;

	NETWORK_EVENT(_network_event_level_message, ("game:results: game results start recording"));

	match_assert(THIS_FILE, 1016, !game_results_get_game_updating());
	match_assert(THIS_FILE, 1017, !game_results_get_game_recording());
	match_assert(THIS_FILE, 1018, game_results->initialized);

	game_results_globals.recording = true;
	game_results_globals.recording_paused = false;
	game_results_notify_player_indices_changed();
	game_results_notify_active_teams_changed();
}

void game_results_stop_recording(void)
{
	NETWORK_EVENT(_network_event_level_message, ("game:results: game results stop recording"));

	match_assert(THIS_FILE, 1035, game_results_get_game_recording());

	game_results_globals.recording = false;
}

void game_results_set_recording_pause(bool paused)
{
	match_assert(THIS_FILE, 1044, game_results_get_game_recording());

	game_results_globals.recording_paused = paused;

	NETWORK_EVENT(_network_event_level_message, ("game:results: game results pause set=%d", paused));
}

bool game_results_get_game_recording(void)
{
	return game_results_globals.recording;
}

void game_results_start_updating(void)
{
	c_game_results *game_results = &game_results_globals.results;

	NETWORK_EVENT(_network_event_level_message, ("game:results: game results start updating"));

	match_assert(THIS_FILE, 1065, !game_results_get_game_updating());
	match_assert(THIS_FILE, 1066, !game_results_get_game_recording());
	match_assert(THIS_FILE, 1067, game_results->initialized);

	game_results_globals.updating = true;
}

void game_results_stop_updating(void)
{
	NETWORK_EVENT(_network_event_level_message, ("game:results: game results stop updating"));

	match_assert(THIS_FILE, 1078, game_results_get_game_updating());

	game_results_globals.updating = false;
}

bool game_results_get_game_updating(void)
{
	return game_results_globals.updating;
}

void game_results_notify_player_indices_changed(void)
{
	if (game_results_get_game_recording() && !game_results_get_game_finalized())
	{
		c_game_results *game_results = &game_results_globals.results;
		long old_player_indices_to_new[k_maximum_players];
		long new_player_indices_to_old[k_maximum_players];

		match_assert(THIS_FILE, 1095, game_results->validate());

		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			new_player_indices_to_old[player_index] = NONE;
			old_player_indices_to_new[player_index] = NONE;
		}

		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			player_datum const *player = (player_datum const *)datum_try_and_get_absolute(player_data, player_index);
			if (player)
			{
				for (long old_player_index = 0; old_player_index < k_maximum_players; old_player_index++)
				{
					if (game_results->players[old_player_index].exists &&
						csmemcmp(&player->player_identifier, &game_results->players[old_player_index].identifier, sizeof(s_player_identifier)) == 0)
					{
						if (old_player_indices_to_new[old_player_index] == NONE)
						{
							old_player_indices_to_new[old_player_index] = player_index;
							new_player_indices_to_old[player_index] = old_player_index;
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, ("game:results: two players found to have same player identifiers [#%d], [#%d]", player_index, old_player_indices_to_new[old_player_index]));
						}

						break;
					}
				}
			}
		}

		{
			s_game_results_player_data old_players[k_maximum_players];

			csmemcpy(old_players, game_results->players, sizeof(old_players));

			for (long player_index = 0; player_index < k_maximum_players; player_index++)
			{
				player_datum const *player = (player_datum const *)datum_try_and_get_absolute(player_data, player_index);
				if (player)
				{
					long old_player_index = new_player_indices_to_old[player_index];
					if (old_player_index == NONE)
					{
						game_results->players[player_index].exists = true;
						game_results->players[player_index].identifier = player->player_identifier;
						game_results->players[player_index].configuration = player->configuration;
						game_results->players[player_index].standing = NONE;
						game_results->players[player_index].machine_index = NONE;
					}
					else
					{
						game_results->players[player_index] = old_players[old_player_index];
					}
				}
			}
		}

		{
			s_game_results_player_statistics old_player[k_maximum_players];

			csmemcpy(old_player, game_results->statistics.player, sizeof(old_player));

			for (long player_index = 0; player_index < k_maximum_players; player_index++)
			{
				long old_player_index = new_player_indices_to_old[player_index];
				if (old_player_index == NONE)
				{
					csmemset(&game_results->statistics.player[player_index], 0, sizeof(game_results->statistics.player[player_index]));
				}
				else
				{
					game_results->statistics.player[player_index] = old_player[old_player_index];
				}
			}
		}

		{
			s_game_results_player_vs_player_statistics old_player_vs_player[k_maximum_players][k_maximum_players];

			csmemcpy(old_player_vs_player, game_results->statistics.player_vs_player, sizeof(old_player_vs_player));

			for (long player_index = 0; player_index < k_maximum_players; player_index++)
			{
				for (long opponent_player_index = 0; opponent_player_index < k_maximum_players; opponent_player_index++)
				{
					long old_opponent_player_index = new_player_indices_to_old[opponent_player_index];
					long old_player_index = new_player_indices_to_old[player_index];
					if (old_opponent_player_index != NONE && old_player_index != NONE)
					{
						csmemcpy(&game_results->statistics.player_vs_player[player_index][opponent_player_index], &old_player_vs_player[old_player_index][old_opponent_player_index], sizeof(game_results->statistics.player_vs_player[player_index][opponent_player_index]));
					}
					else
					{
						csmemset(&game_results->statistics.player_vs_player[player_index][opponent_player_index], 0, sizeof(game_results->statistics.player_vs_player[player_index][opponent_player_index]));
					}
				}
			}
		}

		for (long event_index = 0; event_index < NUMBEROF(game_results->events.events); event_index++)
		{
			s_game_results_event *event = &game_results->events.events[event_index];
			for (long player_reference_index = 0; player_reference_index < 2; player_reference_index++)
			{
				long old_player_index = event->player_references[player_reference_index];
				if (old_player_index != NONE && old_player_index >= 0 && old_player_index < k_maximum_players)
				{
					event->player_references[player_reference_index] = (char)old_player_indices_to_new[old_player_index];
				}
				else
				{
					event->player_references[player_reference_index] = NONE;
				}
			}
		}

		game_results->fixup_player_machine_references();

		match_assert(THIS_FILE, 1251, game_results->validate());
	}
}

void game_results_notify_active_teams_changed(void)
{
	if (game_results_get_game_recording() && !game_results_get_game_finalized())
	{
		c_game_results *game_results = &game_results_globals.results;
		match_assert(THIS_FILE, 1262, game_results->validate());

		for (long team_index = 0; team_index < k_maximum_teams; team_index++)
		{
			s_game_results_team_data *result_team_data = &game_results_globals.results.teams[team_index];
			bool team_ever_active = game_engine_is_team_ever_active(team_index);
			if (team_ever_active && !result_team_data->exists)
			{
				result_team_data->exists = true;
			}
		}

		match_assert(THIS_FILE, 1281, game_results->validate());
	}
}

void game_results_statistic_increment(long player_absolute_index, long team_index, e_game_results_statistic statistic, long amount)
{
	match_assert(THIS_FILE, 1294, statistic>=0 && statistic<k_game_results_statistic_count);

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		long minimum = g_game_results_statistic_definitions[statistic].minimum_value;
		long maximum = g_game_results_statistic_definitions[statistic].maximum_value;

		if (player_absolute_index != NONE)
		{
			match_assert(THIS_FILE, 1303, game_results_player_exists(player_absolute_index));
			match_assert(THIS_FILE, 1304, player_absolute_index>=0&&player_absolute_index<NUMBEROF(game_results_globals.results.statistics.player));

			s_integer_statistic *integer_statistic = &game_results_globals.results.statistics.player[player_absolute_index].statistics[statistic];
			integer_statistic->value = PIN(integer_statistic->value + amount, minimum, maximum);
		}

		if (team_index != NONE)
		{
			match_assert(THIS_FILE, 1314, game_results_team_exists(team_index));
			match_assert(THIS_FILE, 1315, statistic>=0&&statistic<NUMBEROF(game_results_globals.results.statistics.team[team_index].statistics));

			s_integer_statistic *integer_statistic = &game_results_globals.results.statistics.team[team_index].statistics[statistic];
			integer_statistic->value = PIN(integer_statistic->value + amount, minimum, maximum);
		}
	}
}

void game_results_statistic_set(long player_absolute_index, long team_index, e_game_results_statistic statistic, long value)
{
	match_assert(THIS_FILE, 1332, statistic>=0 && statistic<k_game_results_statistic_count);

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		long minimum = g_game_results_statistic_definitions[statistic].minimum_value;
		long maximum = g_game_results_statistic_definitions[statistic].maximum_value;

		if (player_absolute_index != NONE)
		{
			match_assert(THIS_FILE, 1340, game_results_player_exists(player_absolute_index));
			match_assert(THIS_FILE, 1341, statistic>=0&&statistic<NUMBEROF(game_results_globals.results.statistics.player[player_absolute_index].statistics));
			match_assert(THIS_FILE, 1342, player_absolute_index>=0&&player_absolute_index<NUMBEROF(game_results_globals.results.statistics.player));

			s_integer_statistic *integer_statistic = &game_results_globals.results.statistics.player[player_absolute_index].statistics[statistic];
			integer_statistic->value = PIN(value, minimum, maximum);
		}

		if (team_index != NONE)
		{
			match_assert(THIS_FILE, 1351, game_results_team_exists(team_index));
			match_assert(THIS_FILE, 1352, statistic>=0&&statistic<NUMBEROF(game_results_globals.results.statistics.team[team_index].statistics));

			s_integer_statistic *integer_statistic = &game_results_globals.results.statistics.team[team_index].statistics[statistic];
			integer_statistic->value = PIN(value, minimum, maximum);
		}
	}
}

long game_results_statistic_get_current(long player_absolute_index, long team_index, e_game_results_statistic statistic)
{
	long result = NONE;
	if (game_results_get_game_recording())
	{
		result = game_results_statistic_get_internal(player_absolute_index, team_index, statistic);
	}

	return result;
}

static long game_results_statistic_get_internal(long player_absolute_index, long team_index, e_game_results_statistic statistic)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = NONE;
	match_assert(THIS_FILE, 1371, game_results->initialized);

	match_assert(THIS_FILE, 1373, statistic>=0 && statistic<k_game_results_statistic_count);

	if (player_absolute_index != NONE)
	{
		match_assert(THIS_FILE, 1377, game_results_player_exists(player_absolute_index));
		match_assert(THIS_FILE, 1378, statistic>=0&&statistic<NUMBEROF(game_results->statistics.player[player_absolute_index].statistics));
		match_assert(THIS_FILE, 1379, player_absolute_index>=0&&player_absolute_index<NUMBEROF(game_results->statistics.player));

		result = game_results->statistics.player[player_absolute_index].statistics[statistic].value;
	}

	if (team_index != NONE)
	{
		match_assert(THIS_FILE, 1386, game_results_team_exists(team_index));
		match_assert(THIS_FILE, 1387, statistic>=0&&statistic<NUMBEROF(game_results->statistics.team[team_index].statistics));
		match_assert(THIS_FILE, 1388, team_index>=0&&team_index<NUMBEROF(game_results->statistics.team));

		result = game_results->statistics.team[team_index].statistics[statistic].value;
	}

	return result;
}

long game_results_get_final_statistic(long player_absolute_index, long team_index, e_game_results_statistic statistic)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = NONE;
	if (game_results->initialized && game_results->finalized)
	{
		result = game_results_statistic_get_internal(player_absolute_index, team_index, statistic);
	}

	return result;
}

long game_results_get_final_damage_statistic(long player_absolute_index, e_game_results_damage_statistic statistic, e_game_results_tracked_damage_type damage_type)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = NONE;
	match_assert(THIS_FILE, 1435, statistic>=0 && statistic<k_game_results_damage_statistic_count);
	match_assert(THIS_FILE, 1436, damage_type>=0 && damage_type<k_game_results_tracked_damage_count);

	if (game_results->initialized && game_results->finalized)
	{
		match_assert(THIS_FILE, 1440, game_results_player_exists(player_absolute_index));

		result = game_results_globals.results.statistics.player[player_absolute_index].damage[damage_type].statistics[statistic].value;
	}

	return result;
}

long game_results_get_final_medal_statistic(long player_absolute_index, e_game_results_medal medal)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = NONE;
	if (game_results->initialized && game_results->finalized)
	{
		match_assert(THIS_FILE, 1457, game_results_player_exists(player_absolute_index));
		match_assert(THIS_FILE, 1458, medal>=0);
		match_assert(THIS_FILE, 1459, medal<NUMBEROF(game_results_globals.results.statistics.player[player_absolute_index].medals));

		result = game_results_globals.results.statistics.player[player_absolute_index].medals[medal].value;
	}

	return result;
}

long game_results_get_final_player_vs_player_statistic(long subject_player_absolute_index, long reference_player_absolute_index, e_game_results_player_vs_player_statistic statistic)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = NONE;
	if (game_results->initialized && game_results->finalized)
	{
		match_assert(THIS_FILE, 1477, game_results_player_exists(subject_player_absolute_index));
		match_assert(THIS_FILE, 1478, game_results_player_exists(reference_player_absolute_index));
		match_assert(THIS_FILE, 1479, statistic>=0);
		match_assert(THIS_FILE, 1480, statistic< NUMBEROF(game_results_globals.results.statistics.player_vs_player[subject_player_absolute_index][reference_player_absolute_index].statistics));

		result = game_results_globals.results.statistics.player_vs_player[subject_player_absolute_index][reference_player_absolute_index].statistics[statistic].value;
	}

	return result;
}

e_game_engine_type game_results_get_game_type(void)
{
	c_game_results *game_results = &game_results_globals.results;
	e_game_engine_type result = _game_engine_type_none;
	if (game_results->initialized && game_results->finalized)
	{
		result = (e_game_engine_type)game_results->game_variant.game_engine_index;
	}

	return result;
}

void game_results_set_final_player_score_and_standing(long player_absolute_index, long score, long standing)
{
	match_assert(THIS_FILE, 1507, standing>=0&&standing<k_maximum_players);

	if (game_results_get_game_recording() && !game_results_get_game_finalized() && player_absolute_index != NONE)
	{
		match_assert(THIS_FILE, 1513, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

		if (game_results_globals.results.players[player_absolute_index].exists)
		{
			game_results_globals.results.players[player_absolute_index].score = (short)score;
			game_results_globals.results.players[player_absolute_index].standing = (char)standing;
		}
	}
}

void game_results_set_final_team_score_and_standing(long team_index, long score, long standing)
{
	match_assert(THIS_FILE, 1531, standing>=0&&standing<k_maximum_teams);

	if (game_results_get_game_recording() && !game_results_get_game_finalized() && team_index >= 0 && team_index < k_multiplayer_team_count)
	{
		if (game_results_globals.results.teams[team_index].exists)
		{
			game_results_globals.results.teams[team_index].score = (short)PIN(score, SHORT_MIN, SHORT_MAX);
			game_results_globals.results.teams[team_index].standing = (char)standing;
		}
	}
}

long game_results_get_final_player_score(long player_absolute_index)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = 0;
	if (game_results->initialized && game_results->finalized && player_absolute_index != NONE)
	{
		match_assert(THIS_FILE, 1558, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

		if (game_results_globals.results.players[player_absolute_index].exists)
		{
			result = game_results_globals.results.players[player_absolute_index].score;
		}
	}

	return result;
}

long game_results_get_final_team_score(long team_index)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = 0;
	if (game_results->initialized && game_results->finalized && team_index >= 0 && team_index < k_multiplayer_team_count && game_results_globals.results.teams[team_index].exists)
	{
		result = game_results_globals.results.teams[team_index].score;
	}

	return result;
}

long game_results_get_final_player_standing(long player_absolute_index)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = NONE;
	if (game_results->initialized && game_results->finalized && player_absolute_index != NONE)
	{
		match_assert(THIS_FILE, 1600, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

		if (game_results_globals.results.players[player_absolute_index].exists)
		{
			if (game_results_globals.results.game_variant.game_engine_flags.test(_game_engine_teams_enabled_bit))
			{
				long team_index = game_results_globals.results.players[player_absolute_index].configuration.team_index;
				if (team_index == NONE)
				{
					result = NONE;
				}
				else if (team_index >= 0 && team_index < k_maximum_teams)
				{
					if (game_results_globals.results.teams[team_index].exists)
					{
						result = game_results_globals.results.teams[team_index].standing;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("game:results: unable to return player [#%d] place in team game because player's team [#%d] does not exist", player_absolute_index, team_index));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("game:results: unable to return player [#%d] place because player's team index [#%d] is invalid", player_absolute_index, team_index));
				}
			}
			else
			{
				result = game_results_globals.results.players[player_absolute_index].standing;
			}
		}
	}

	return result;
}

long game_results_get_final_team_standing(long team_index)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = 0;
	if (game_results->initialized && game_results->finalized && team_index >= 0 && team_index < k_multiplayer_team_count && game_results_globals.results.teams[team_index].exists)
	{
		result = game_results_globals.results.teams[team_index].standing;
	}

	return result;
}

wchar_t *game_results_get_final_player_name(long player_absolute_index)
{
	c_game_results *game_results = &game_results_globals.results;
	wchar_t *result = L"";
	if (game_results->initialized && game_results->finalized && player_absolute_index != NONE)
	{
		match_assert(THIS_FILE, 1673, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

		if (game_results_globals.results.players[player_absolute_index].exists)
		{
			result = game_results_globals.results.players[player_absolute_index].configuration.name;
		}
	}

	return result;
}

s_player_identifier *game_results_get_final_player_identifier(long player_absolute_index)
{
	c_game_results *game_results = &game_results_globals.results;
	s_player_identifier *result = NULL;
	if (game_results->initialized && game_results->finalized && player_absolute_index != NONE)
	{
		match_assert(THIS_FILE, 1695, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

		if (game_results_globals.results.players[player_absolute_index].exists)
		{
			result = &game_results_globals.results.players[player_absolute_index].identifier;
		}
	}

	return result;
}

long game_results_get_final_player_team_index(long player_absolute_index)
{
	long team_index = NONE;
	if (game_results_get_game_finalized() && player_absolute_index != NONE)
	{
		match_assert(THIS_FILE, 1716, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

		if (game_results_globals.results.players[player_absolute_index].exists)
		{
			team_index = game_results_globals.results.players[player_absolute_index].configuration.team_index;
		}
	}

	return team_index;
}

void game_results_get_final_player_appearance(long player_absolute_index, s_player_appearance *out_player_appearance)
{
	match_assert(THIS_FILE, 1732, out_player_appearance);

	bool found_appearance = false;
	if (game_results_get_game_finalized() && player_absolute_index != NONE)
	{
		match_assert(THIS_FILE, 1739, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

		if (game_results_globals.results.players[player_absolute_index].exists)
		{
			*out_player_appearance = game_results_globals.results.players[player_absolute_index].configuration.appearance;
			found_appearance = true;
		}
	}

	if (!found_appearance)
	{
		player_appearance_initialize(out_player_appearance);
	}
}

long game_results_get_final_player_skill_level(long player_absolute_index)
{
	long skill_level = NONE;
	if (game_results_get_game_finalized() && player_absolute_index != NONE)
	{
		match_assert(THIS_FILE, 1766, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

		if (game_results_globals.results.players[player_absolute_index].exists)
		{
			skill_level = game_results_globals.results.players[player_absolute_index].configuration.hopper_adjusted_skill_level;
		}
	}

	return skill_level;
}

void game_results_player_vs_player_statistic_increment(long subject_player_absolute_index, long reference_player_absolute_index, e_game_results_player_vs_player_statistic statistic, long amount)
{
	match_assert(THIS_FILE, 1784, statistic>=0 && statistic<k_game_results_player_vs_player_statistic_count);

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		match_assert(THIS_FILE, 1787, game_results_player_exists(subject_player_absolute_index));
		match_assert(THIS_FILE, 1788, game_results_player_exists(reference_player_absolute_index));

		s_integer_statistic *integer_statistic = &game_results_globals.results.statistics.player_vs_player[subject_player_absolute_index][reference_player_absolute_index].statistics[statistic];
		long minimum = g_game_results_player_vs_player_statistic_definitions[statistic].minimum_value;
		long maximum = g_game_results_player_vs_player_statistic_definitions[statistic].maximum_value;
		integer_statistic->value = PIN(integer_statistic->value + amount, minimum, maximum);
	}
}

void game_results_damage_statistic_increment(long player_absolute_index, e_game_results_damage_statistic statistic, e_game_results_tracked_damage_type damage_type, long amount)
{
	match_assert(THIS_FILE, 1806, statistic>=0 && statistic<k_game_results_damage_statistic_count);
	match_assert(THIS_FILE, 1807, damage_type>=0 && damage_type<k_game_results_tracked_damage_count);

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		match_assert(THIS_FILE, 1811, game_results_player_exists(player_absolute_index));

		s_integer_statistic *integer_statistic = &game_results_globals.results.statistics.player[player_absolute_index].damage[damage_type].statistics[statistic];
		long minimum = g_game_results_damage_statistic_definitions[statistic].minimum_value;
		long maximum = g_game_results_damage_statistic_definitions[statistic].maximum_value;
		integer_statistic->value = PIN(integer_statistic->value + amount, minimum, maximum);
	}
}

e_game_results_tracked_damage_type game_results_tracked_damage_type_from_damage_reporting_info(byte damage_reporting_info)
{
	byte type = damage_reporting_info_get_type(damage_reporting_info);
	e_game_results_tracked_damage_type result = _game_results_tracked_damage_unknown;

	switch (type)
	{
	case _damage_reporting_type_unknown:
		result = _game_results_tracked_damage_unknown;
		break;
	case _damage_reporting_type_falling_damage:
		result = _game_results_tracked_damage_falling_damage;
		break;
	case _damage_reporting_type_collision_damage:
		result = _game_results_tracked_damage_collision_damage;
		break;
	case _damage_reporting_type_melee:
		result = _game_results_tracked_damage_melee;
		break;
	case _damage_reporting_type_explosion:
		result = _game_results_tracked_damage_explosion;
		break;
	case _damage_reporting_type_magnum_pistol:
		result = _game_results_tracked_damage_magnum_pistol;
		break;
	case _damage_reporting_type_plasma_pistol:
		result = _game_results_tracked_damage_plasma_pistol;
		break;
	case _damage_reporting_type_needler:
		result = _game_results_tracked_damage_needler;
		break;
	case _damage_reporting_type_smg:
		result = _game_results_tracked_damage_smg;
		break;
	case _damage_reporting_type_plasma_rifle:
		result = _game_results_tracked_damage_plasma_rifle;
		break;
	case _damage_reporting_type_battle_rifle:
		result = _game_results_tracked_damage_battle_rifle;
		break;
	case _damage_reporting_type_carbine:
		result = _game_results_tracked_damage_carbine;
		break;
	case _damage_reporting_type_shotgun:
		result = _game_results_tracked_damage_shotgun;
		break;
	case _damage_reporting_type_sniper_rifle:
		result = _game_results_tracked_damage_sniper_rifle;
		break;
	case _damage_reporting_type_beam_rifle:
		result = _game_results_tracked_damage_beam_rifle;
		break;
	case _damage_reporting_type_brute_plasma_rifle:
		result = _game_results_tracked_damage_brute_plasma_rifle;
		break;
	case _damage_reporting_type_rocket_launcher:
		result = _game_results_tracked_damage_rocket_launcher;
		break;
	case _damage_reporting_type_flak_cannon:
		result = _game_results_tracked_damage_flak_cannon;
		break;
	case _damage_reporting_type_brute_shot:
		result = _game_results_tracked_damage_brute_shot;
		break;
	case _damage_reporting_type_disintegrator:
		result = _game_results_tracked_damage_disintegrator;
		break;
	case _damage_reporting_type_energy_blade:
		result = _game_results_tracked_damage_energy_blade;
		break;
	case _damage_reporting_type_frag_grenade:
		result = _game_results_tracked_damage_frag_grenade;
		break;
	case _damage_reporting_type_plasma_grenade:
		result = _game_results_tracked_damage_plasma_grenade;
		break;
	case _damage_reporting_type_flag:
		result = _game_results_tracked_damage_flag;
		break;
	case _damage_reporting_type_bomb:
		result = _game_results_tracked_damage_bomb;
		break;
	case _damage_reporting_type_bomb_explosion:
		result = _game_results_tracked_damage_bomb_explosion;
		break;
	case _damage_reporting_type_ball:
		result = _game_results_tracked_damage_ball;
		break;
	case _damage_reporting_type_human_turret:
		result = _game_results_tracked_damage_human_turret;
		break;
	case _damage_reporting_type_plasma_turret:
		result = _game_results_tracked_damage_plasma_turret;
		break;
	case _damage_reporting_type_banshee:
		result = _game_results_tracked_damage_banshee;
		break;
	case _damage_reporting_type_ghost:
		result = _game_results_tracked_damage_ghost;
		break;
	case _damage_reporting_type_mongoose:
		result = _game_results_tracked_damage_mongoose;
		break;
	case _damage_reporting_type_scorpion:
		result = _game_results_tracked_damage_scorpion;
		break;
	case _damage_reporting_type_spectre_driver:
		result = _game_results_tracked_damage_spectre_driver;
		break;
	case _damage_reporting_type_spectre_gunner:
		result = _game_results_tracked_damage_spectre_gunner;
		break;
	case _damage_reporting_type_warthog_driver:
		result = _game_results_tracked_damage_warthog_driver;
		break;
	case _damage_reporting_type_warthog_gunner:
		result = _game_results_tracked_damage_warthog_gunner;
		break;
	case _damage_reporting_type_wraith:
		result = _game_results_tracked_damage_wraith;
		break;
	case _damage_reporting_type_tank:
		result = _game_results_tracked_damage_tank;
		break;
	case _damage_reporting_type_sentinel_beam:
		result = _game_results_tracked_damage_sentinel_beam;
		break;
	case _damage_reporting_type_sentinel_rpg:
		result = _game_results_tracked_damage_sentinel_rpg;
		break;
	}

	return result;
}

void game_results_medal_increment(long player_absolute_index, e_game_results_medal medal, long amount)
{
	match_assert(THIS_FILE, 1882, medal>=0 && medal<k_game_results_medal_count);

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		match_assert(THIS_FILE, 1886, game_results_player_exists(player_absolute_index));

		s_integer_statistic *integer_statistic = &game_results_globals.results.statistics.player[player_absolute_index].medals[medal];
		long minimum = g_game_results_medal_statistic_definitions[medal].minimum_value;
		long maximum = g_game_results_medal_statistic_definitions[medal].maximum_value;
		integer_statistic->value = PIN(integer_statistic->value + amount, minimum, maximum);
	}
}

void game_results_insert_event(s_game_results_event const *event)
{
	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		long event_index = game_results_globals.next_game_event_index;
		match_assert(THIS_FILE, 1906, event);
		match_assert(THIS_FILE, 1907, event_index>=0&&event_index<NUMBEROF(game_results_globals.results.events.events));
		match_assert(THIS_FILE, 1908, event->type>_game_results_event_type_none&&event->type<k_game_results_event_type_count);

		game_results_globals.results.events.events[event_index] = *event;
		game_results_globals.next_game_event_index = (event_index + 1) % NUMBEROF(game_results_globals.results.events.events);
	}
}

void game_results_insert_kill_event(long killing_player_index, long dead_player_index, byte damage_reporting_info)
{
	match_assert(THIS_FILE, 1922, killing_player_index != NONE);
	match_assert(THIS_FILE, 1923, dead_player_index != NONE);

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		bool position_query_success = true;
		e_game_results_tracked_damage_type tracked_damage_type = game_results_tracked_damage_type_from_damage_reporting_info(damage_reporting_info);
		s_game_results_event event = { _game_results_event_type_none };

		event.type = _game_results_event_type_kill;
		event.player_references[0] = DATUM_INDEX_TO_ABSOLUTE_INDEX(killing_player_index);
		event.player_references[1] = DATUM_INDEX_TO_ABSOLUTE_INDEX(dead_player_index);
		event.time = system_seconds() - game_results_globals.results.start_time;
		event.data.kill.kill_type = tracked_damage_type;

		position_query_success = position_query_success && game_results_get_player_position(killing_player_index, &event.data.kill.killer_position);
		position_query_success = position_query_success && game_results_get_player_position(dead_player_index, &event.data.kill.dead_position);
		if (position_query_success)
		{
			game_results_insert_event(&event);
		}
	}
}

void game_results_insert_score_event(long player_index, e_game_results_event_score_type score_type, long weapon_index)
{
	match_assert(THIS_FILE, 1956, player_index != NONE);
	match_assert(THIS_FILE, 1957, IN_RANGE(score_type, _game_results_event_score_type_none+1, k_game_results_event_score_type_count-1));

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		bool position_query_success = false;
		s_game_results_event event = { _game_results_event_type_none };

		event.type = _game_results_event_type_score;
		event.player_references[0] = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
		event.player_references[1] = NONE;
		event.time = system_seconds() - game_results_globals.results.start_time;
		event.data.score.type = score_type;
		event.data.score.weapon_index = weapon_index;

		position_query_success = game_results_get_player_position(player_index, &event.data.score.position);
		if (position_query_success)
		{
			game_results_insert_event(&event);
		}
	}
}

void game_results_insert_carry_event(long player_index, e_game_results_event_carry_type carry_type, long weapon_index)
{
	match_assert(THIS_FILE, 1988, player_index != NONE);
	match_assert(THIS_FILE, 1989, IN_RANGE(carry_type, _game_results_event_carry_type_none+1, k_game_results_event_carry_type_count-1));

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		unsigned long current_time = system_seconds();
		/* an original bug: the unsigned subtraction is the wrong way around, so only events in the same second are dropped */
		if (game_results_globals.game_event_timer - current_time > 3)
		{
			bool position_query_success = true;
			s_game_results_event event = { _game_results_event_type_none };

			event.type = _game_results_event_type_carry;
			event.player_references[0] = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
			event.player_references[1] = NONE;
			event.time = system_seconds() - game_results_globals.results.start_time;
			event.data.carry.type = carry_type;
			event.data.carry.weapon_index = weapon_index;

			position_query_success = game_results_get_player_position(player_index, &event.data.carry.position);
			if (position_query_success)
			{
				game_results_insert_event(&event);
			}

			game_results_globals.game_event_timer = current_time;
		}
	}
}

void game_results_get_incremental(s_game_results_incremental *incremental_state)
{
	c_game_results *game_results = &game_results_globals.results;

	csmemset(incremental_state, 0, sizeof(*incremental_state));
	incremental_state->started = game_results_globals.results.started;
	if (incremental_state->started)
	{
		incremental_state->start_time = game_results->start_time;
	}

	incremental_state->finished = game_results->finished;
	if (incremental_state->finished)
	{
		incremental_state->finish_time = game_results->finish_time;
	}

	incremental_state->finalized = game_results->finalized;
	csmemcpy(incremental_state->players, game_results->players, sizeof(incremental_state->players));
	incremental_state->statistics = game_results->statistics;
	csmemcpy(incremental_state->teams, game_results->teams, sizeof(incremental_state->teams));
	csmemcpy(incremental_state->machines, game_results->machines, sizeof(incremental_state->machines));
}

void game_results_set_incremental(s_game_results_incremental const *incremental_state)
{
	c_game_results *game_results = &game_results_globals.results;
	match_assert(THIS_FILE, 2045, game_results_get_game_updating());

	if (!game_results->finalized)
	{
		game_results->started = incremental_state->started;
		game_results->start_time = incremental_state->start_time;
		game_results->finished = incremental_state->finished;
		game_results->finish_time = incremental_state->finish_time;
		csmemcpy(game_results->players, incremental_state->players, sizeof(game_results->players));
		game_results->statistics = incremental_state->statistics;
		csmemcpy(game_results->teams, incremental_state->teams, sizeof(game_results->teams));
		csmemcpy(game_results->machines, incremental_state->machines, sizeof(game_results->machines));

		if (incremental_state->finalized)
		{
			NETWORK_EVENT(_network_event_level_message, ("game:results: game_results_set_incremental(): called with the finalized results, finalizing game results"));

			game_results_finalize();
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("game:results: game_results_set_incremental(): called to set incremental when results are already finalized, ignoring incremental"));
	}
}

void game_results_statistics_encode(c_bitstream *bitstream, s_integer_statistic_update const *statistic_updates, long statistics_count, s_integer_statistic_definition const *statistic_definitions, long statistics_definitions_count)
{
	match_assert(THIS_FILE, 2079, statistics_count==statistics_definitions_count);

	bitstream->push_structure("statistics-update", NONE, 0);
	for (long statistics_index = 0; statistics_index < statistics_count; statistics_index++)
	{
		bitstream->write_bool("statistic-valid", statistic_updates[statistics_index].valid);
		if (statistic_updates[statistics_index].valid)
		{
			long value = statistic_updates[statistics_index].value;

			match_assert(THIS_FILE, 2091, value>=statistic_definitions[statistics_index].minimum_value);
			match_assert(THIS_FILE, 2092, value<=statistic_definitions[statistics_index].maximum_value);
			match_assert(THIS_FILE, 2093, (statistic_definitions[statistics_index].maximum_value-statistic_definitions[statistics_index].minimum_value+1)<=(1<<statistic_definitions[statistics_index].encoding_bits));

			value -= statistic_definitions[statistics_index].minimum_value;
			bitstream->write_integer(statistic_definitions[statistics_index].name, value, statistic_definitions[statistics_index].encoding_bits);
		}
	}
	bitstream->pop_structure("statistics-update", NONE);
}

bool game_results_statistics_decode(c_bitstream *bitstream, s_integer_statistic_update *statistic_updates, long statistics_count, s_integer_statistic_definition const *statistic_definitions, long statistic_definitions_count)
{
	bool success = true;
	match_assert(THIS_FILE, 2115, statistics_count==statistic_definitions_count);

	bitstream->push_structure("statistics-update", NONE, 0);
	for (long statistics_index = 0; statistics_index < statistics_count; statistics_index++)
	{
		statistic_updates[statistics_index].valid = bitstream->read_bool("statistic-valid");
		if (statistic_updates[statistics_index].valid)
		{
			long value = bitstream->read_integer(statistic_definitions[statistics_index].name, statistic_definitions[statistics_index].encoding_bits);
			value += statistic_definitions[statistics_index].minimum_value;
			if (value > statistic_definitions[statistics_index].maximum_value)
			{
				NETWORK_EVENT(_network_event_level_warning, ("game:results: statistics value %d exceeded maximum %d for statistics %s, failing message decode", value, statistic_definitions[statistics_index].maximum_value, statistic_definitions[statistics_index].name));
			}

			success = success && value <= statistic_definitions[statistics_index].maximum_value;
			statistic_updates[statistics_index].value = value;
		}
	}
	bitstream->pop_structure("statistics-update", NONE);

	return success;
}

void game_results_incremental_update_encode(c_bitstream *bitstream, s_game_results_incremental_update const *incremental_update)
{
	bitstream->push_structure("game-result-update", NONE, 0);

	bitstream->write_bool("started", incremental_update->started);
	if (incremental_update->started)
	{
		bitstream->write_raw_data("start-time", &incremental_update->start_time, SIZEOF_BITS(incremental_update->start_time));
	}
	bitstream->write_bool("finalized", incremental_update->finalized);
	if (incremental_update->finalized)
	{
		bitstream->write_raw_data("finish-time", &incremental_update->finish_time, SIZEOF_BITS(incremental_update->finish_time));
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_data_update const *player_data_update = &incremental_update->players[absolute_player_index];

		bitstream->write_bool("player-valid", player_data_update->valid);
		if (player_data_update->valid)
		{
			bitstream->write_bool("player-data-valid", player_data_update->data_valid);
			if (player_data_update->data_valid)
			{
				bitstream->write_raw_data("player-data", &player_data_update->data, SIZEOF_BITS(player_data_update->data));
			}
			else
			{
				bitstream->write_bool("player-exists", player_data_update->data.exists);
				bitstream->write_integer("player-standing", player_data_update->data.standing + 1, 5);
			}
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		s_game_results_team_data_update const *team_data_update = &incremental_update->teams[team_index];

		bitstream->write_bool("team-valid", team_data_update->valid);
		if (team_data_update->valid)
		{
			bitstream->write_bool("team-data-valid", team_data_update->data_valid);
			if (team_data_update->data_valid)
			{
				bitstream->write_raw_data("team-data", &team_data_update->data, SIZEOF_BITS(team_data_update->data));
			}
			else
			{
				bitstream->write_bool("team-exists", team_data_update->data.exists);
				bitstream->write_integer("team-standing", team_data_update->data.standing + 1, 5);
				bitstream->write_signed_integer("team-score", team_data_update->data.score, SIZEOF_BITS(team_data_update->data.score));
			}
		}
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_statistics_update const *player_statistics_update = &incremental_update->statistics.players[absolute_player_index];

		bitstream->write_bool("player-statistics-valid", player_statistics_update->statistics_valid);
		if (player_statistics_update->statistics_valid)
		{
			game_results_statistics_encode(bitstream, player_statistics_update->statistics, NUMBEROF(player_statistics_update->statistics), g_game_results_statistic_definitions, NUMBEROF(g_game_results_statistic_definitions));
		}

		bitstream->write_bool("player-medals-valid", player_statistics_update->medals_valid);
		if (player_statistics_update->medals_valid)
		{
			game_results_statistics_encode(bitstream, player_statistics_update->medals, NUMBEROF(player_statistics_update->medals), g_game_results_medal_statistic_definitions, NUMBEROF(g_game_results_medal_statistic_definitions));
		}

		for (long damage_index = 0; damage_index < k_game_results_tracked_damage_count; damage_index++)
		{
			bitstream->write_bool("player-damage", player_statistics_update->damage[damage_index].valid);
			if (player_statistics_update->damage[damage_index].valid)
			{
				game_results_statistics_encode(bitstream, player_statistics_update->damage[damage_index].statistics, NUMBEROF(player_statistics_update->damage[damage_index].statistics), g_game_results_damage_statistic_definitions, NUMBEROF(g_game_results_damage_statistic_definitions));
			}
		}
	}

	long player_vs_player_index = 0;
	for (long a_absolute_player_index = 0; a_absolute_player_index < k_maximum_players; a_absolute_player_index++)
	{
		for (long b_absolute_player_index = 0; b_absolute_player_index < k_maximum_players; b_absolute_player_index++)
		{
			s_game_results_player_vs_player_statistics_update const *player_vs_player_statistics_update = &incremental_update->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index];

			bitstream->write_bool("player-vs-player-valid", player_vs_player_statistics_update->valid);
			if (player_vs_player_statistics_update->valid)
			{
				game_results_statistics_encode(bitstream, player_vs_player_statistics_update->statistics, NUMBEROF(player_vs_player_statistics_update->statistics), g_game_results_player_vs_player_statistic_definitions, NUMBEROF(g_game_results_player_vs_player_statistic_definitions));
			}
			player_vs_player_index++;
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		s_game_results_team_statistics_update const *team_statistics_update = &incremental_update->statistics.teams[team_index];

		bitstream->write_bool("team-valid", team_statistics_update->valid);
		if (team_statistics_update->valid)
		{
			game_results_statistics_encode(bitstream, team_statistics_update->statistics, NUMBEROF(team_statistics_update->statistics), g_game_results_statistic_definitions, NUMBEROF(g_game_results_statistic_definitions));
		}
	}

	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		s_game_results_machine_data_update const *machine_data_update = &incremental_update->machines[machine_index];

		bitstream->write_bool("machine-valid", machine_data_update->valid);
		if (machine_data_update->valid)
		{
			bitstream->write_raw_data("machine-identifier", &machine_data_update->data.identifier, SIZEOF_BITS(machine_data_update->data.identifier));
			bitstream->write_bool("machine-exists", machine_data_update->data.exists);
			bitstream->write_bool("machine-connected", machine_data_update->data.connected_to_host);
			bitstream->write_bool("machine-initial-host", machine_data_update->data.initial_host);
			bitstream->write_bool("machine-host", machine_data_update->data.host);
			bitstream->write_bool("machine-voluntary-quit", machine_data_update->data.voluntary_quit);
		}
	}

	bitstream->pop_structure("game-result-update", NONE);
}

bool game_results_incremental_update_decode(c_bitstream *bitstream, s_game_results_incremental_update *incremental_update)
{
	bool message_success = true;

	csmemset(incremental_update, 0, sizeof(*incremental_update));

	bitstream->push_structure("game-result-update", NONE, 0);

	incremental_update->started = bitstream->read_bool("started");
	if (incremental_update->started)
	{
		bitstream->read_raw_data("start-time", &incremental_update->start_time, SIZEOF_BITS(incremental_update->start_time));
	}
	incremental_update->finalized = bitstream->read_bool("finalized");
	if (incremental_update->finalized)
	{
		bitstream->read_raw_data("finish-time", &incremental_update->finish_time, SIZEOF_BITS(incremental_update->finish_time));
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_data_update *player_data_update = &incremental_update->players[absolute_player_index];

		player_data_update->valid = bitstream->read_bool("player-valid");
		if (player_data_update->valid)
		{
			player_data_update->data_valid = bitstream->read_bool("player-data-valid");
			if (player_data_update->data_valid)
			{
				bitstream->read_raw_data("player-data", &player_data_update->data, SIZEOF_BITS(player_data_update->data));
			}
			else
			{
				player_data_update->data.exists = bitstream->read_bool("player-exists");
				player_data_update->data.standing = bitstream->read_integer("player-standing", 5) - 1;
			}
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		s_game_results_team_data_update *team_data_update = &incremental_update->teams[team_index];

		team_data_update->valid = bitstream->read_bool("team-valid");
		if (team_data_update->valid)
		{
			team_data_update->data_valid = bitstream->read_bool("team-data-valid");
			if (team_data_update->data_valid)
			{
				bitstream->read_raw_data("team-data", &team_data_update->data, SIZEOF_BITS(team_data_update->data));
			}
			else
			{
				team_data_update->data.exists = bitstream->read_bool("team-exists");
				team_data_update->data.standing = bitstream->read_integer("team-standing", 5) - 1;
				team_data_update->data.score = bitstream->read_signed_integer("team-score", SIZEOF_BITS(team_data_update->data.score));
			}
		}
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_statistics_update *player_statistics_update = &incremental_update->statistics.players[absolute_player_index];

		player_statistics_update->statistics_valid = bitstream->read_bool("player-statistics-valid");
		if (player_statistics_update->statistics_valid)
		{
			message_success = message_success && game_results_statistics_decode(bitstream, player_statistics_update->statistics, NUMBEROF(player_statistics_update->statistics), g_game_results_statistic_definitions, NUMBEROF(g_game_results_statistic_definitions));
		}

		player_statistics_update->medals_valid = bitstream->read_bool("player-medals-valid");
		if (player_statistics_update->medals_valid)
		{
			message_success = message_success && game_results_statistics_decode(bitstream, player_statistics_update->medals, NUMBEROF(player_statistics_update->medals), g_game_results_medal_statistic_definitions, NUMBEROF(g_game_results_medal_statistic_definitions));
		}

		for (long damage_index = 0; damage_index < k_game_results_tracked_damage_count; damage_index++)
		{
			player_statistics_update->damage[damage_index].valid = bitstream->read_bool("player-damage");
			if (player_statistics_update->damage[damage_index].valid)
			{
				message_success = message_success && game_results_statistics_decode(bitstream, player_statistics_update->damage[damage_index].statistics, NUMBEROF(player_statistics_update->damage[damage_index].statistics), g_game_results_damage_statistic_definitions, NUMBEROF(g_game_results_damage_statistic_definitions));
			}
		}
	}

	long player_vs_player_index = 0;
	for (long a_absolute_player_index = 0; a_absolute_player_index < k_maximum_players; a_absolute_player_index++)
	{
		for (long b_absolute_player_index = 0; b_absolute_player_index < k_maximum_players; b_absolute_player_index++)
		{
			s_game_results_player_vs_player_statistics_update *player_vs_player_statistics_update = &incremental_update->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index];

			player_vs_player_statistics_update->valid = bitstream->read_bool("player-vs-player-valid");
			if (player_vs_player_statistics_update->valid)
			{
				message_success = message_success && game_results_statistics_decode(bitstream, player_vs_player_statistics_update->statistics, NUMBEROF(player_vs_player_statistics_update->statistics), g_game_results_player_vs_player_statistic_definitions, NUMBEROF(g_game_results_player_vs_player_statistic_definitions));
			}
			player_vs_player_index++;
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		s_game_results_team_statistics_update *team_statistics_update = &incremental_update->statistics.teams[team_index];

		team_statistics_update->valid = bitstream->read_bool("team-valid");
		if (team_statistics_update->valid)
		{
			message_success = message_success && game_results_statistics_decode(bitstream, team_statistics_update->statistics, NUMBEROF(team_statistics_update->statistics), g_game_results_statistic_definitions, NUMBEROF(g_game_results_statistic_definitions));
		}
	}

	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		s_game_results_machine_data_update *machine_data_update = &incremental_update->machines[machine_index];

		machine_data_update->valid = bitstream->read_bool("machine-valid");
		if (machine_data_update->valid)
		{
			bitstream->read_raw_data("machine-identifier", &machine_data_update->data.identifier, SIZEOF_BITS(machine_data_update->data.identifier));
			machine_data_update->data.exists = bitstream->read_bool("machine-exists");
			machine_data_update->data.connected_to_host = bitstream->read_bool("machine-connected");
			machine_data_update->data.initial_host = bitstream->read_bool("machine-initial-host");
			machine_data_update->data.host = bitstream->read_bool("machine-host");
			machine_data_update->data.voluntary_quit = bitstream->read_bool("machine-voluntary-quit");
		}
	}

	bitstream->pop_structure("game-result-update", NONE);

	message_success = message_success && !bitstream->error_occurred();

	return message_success;
}

bool game_results_calculate_incremental_statistics_update(s_integer_statistic const *current_statistics, s_integer_statistic const *previous_statistics, long statistics_count, s_integer_statistic_update *statistics_update, long statistics_update_count)
{
	bool valid = false;
	match_assert(THIS_FILE, 2510, statistics_count==statistics_update_count);

	for (long statistics_index = 0; statistics_index < statistics_count; statistics_index++)
	{
		if (current_statistics[statistics_index].value != previous_statistics[statistics_index].value)
		{
			statistics_update[statistics_index].valid = true;
			statistics_update[statistics_index].value = current_statistics[statistics_index].value;
			valid = true;
		}
		else
		{
			statistics_update[statistics_index].valid = false;
			match_assert(THIS_FILE, 2523, statistics_update[statistics_index].value==0);
		}
	}

	return valid;
}

void game_results_calculate_incremental_update(s_game_results_incremental const *previous_state, s_game_results_incremental const *current_state, s_game_results_incremental_update *incremental_update)
{
	csmemset(incremental_update, 0, sizeof(*incremental_update));

	incremental_update->started = current_state->started;
	if (incremental_update->started)
	{
		incremental_update->start_time = current_state->start_time;
	}
	incremental_update->finalized = current_state->finalized;
	if (incremental_update->finalized)
	{
		incremental_update->finish_time = current_state->finish_time;
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_data_update *player_data_update = &incremental_update->players[absolute_player_index];
		s_game_results_player_data const *current_player_data = &current_state->players[absolute_player_index];
		s_game_results_player_data const *previous_player_data = &previous_state->players[absolute_player_index];

		if (csmemcmp(current_player_data, previous_player_data, sizeof(*current_player_data)) != 0)
		{
			player_data_update->valid = true;
			player_data_update->data.exists = current_player_data->exists;
			player_data_update->data.standing = current_player_data->standing;

			s_game_results_player_data compare_data = *previous_player_data;
			compare_data.exists = current_player_data->exists;
			compare_data.standing = current_player_data->standing;

			if (csmemcmp(&compare_data, current_player_data, sizeof(compare_data)) != 0)
			{
				player_data_update->data = *current_player_data;
				player_data_update->data_valid = true;
			}
		}
		else
		{
			player_data_update->valid = false;
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		s_game_results_team_data_update *team_data_update = &incremental_update->teams[team_index];
		s_game_results_team_data const *current_team_data = &current_state->teams[team_index];
		s_game_results_team_data const *previous_team_data = &previous_state->teams[team_index];

		if (csmemcmp(current_team_data, previous_team_data, sizeof(*current_team_data)) != 0)
		{
			team_data_update->valid = true;
			team_data_update->data.exists = current_team_data->exists;
			team_data_update->data.standing = current_team_data->standing;
			team_data_update->data.score = current_team_data->score;

			s_game_results_team_data compare_data = *previous_team_data;
			compare_data.exists = current_team_data->exists;
			compare_data.standing = current_team_data->standing;
			compare_data.score = current_team_data->score;

			if (csmemcmp(&compare_data, current_team_data, sizeof(compare_data)) != 0)
			{
				team_data_update->data = *current_team_data;
				team_data_update->data_valid = true;
			}
		}
		else
		{
			team_data_update->valid = false;
		}
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		incremental_update->statistics.players[absolute_player_index].statistics_valid = game_results_calculate_incremental_statistics_update(
			current_state->statistics.player[absolute_player_index].statistics,
			previous_state->statistics.player[absolute_player_index].statistics,
			NUMBEROF(current_state->statistics.player[absolute_player_index].statistics),
			incremental_update->statistics.players[absolute_player_index].statistics,
			NUMBEROF(incremental_update->statistics.players[absolute_player_index].statistics));

		incremental_update->statistics.players[absolute_player_index].medals_valid = game_results_calculate_incremental_statistics_update(
			current_state->statistics.player[absolute_player_index].medals,
			previous_state->statistics.player[absolute_player_index].medals,
			NUMBEROF(current_state->statistics.player[absolute_player_index].medals),
			incremental_update->statistics.players[absolute_player_index].medals,
			NUMBEROF(incremental_update->statistics.players[absolute_player_index].medals));

		for (long damage_index = 0; damage_index < k_game_results_tracked_damage_count; damage_index++)
		{
			match_assert(THIS_FILE, 2636, damage_index<NUMBEROF(current_state->statistics.player[absolute_player_index].damage));
			match_assert(THIS_FILE, 2637, damage_index<NUMBEROF(incremental_update->statistics.players[absolute_player_index].damage));

			incremental_update->statistics.players[absolute_player_index].damage[damage_index].valid = game_results_calculate_incremental_statistics_update(
				current_state->statistics.player[absolute_player_index].damage[damage_index].statistics,
				previous_state->statistics.player[absolute_player_index].damage[damage_index].statistics,
				NUMBEROF(current_state->statistics.player[absolute_player_index].damage[damage_index].statistics),
				incremental_update->statistics.players[absolute_player_index].damage[damage_index].statistics,
				NUMBEROF(incremental_update->statistics.players[absolute_player_index].damage[damage_index].statistics));
		}
	}

	for (long a_absolute_player_index = 0; a_absolute_player_index < k_maximum_players; a_absolute_player_index++)
	{
		for (long b_absolute_player_index = 0; b_absolute_player_index < k_maximum_players; b_absolute_player_index++)
		{
			incremental_update->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].valid = game_results_calculate_incremental_statistics_update(
				current_state->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].statistics,
				previous_state->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].statistics,
				NUMBEROF(current_state->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].statistics),
				incremental_update->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].statistics,
				NUMBEROF(incremental_update->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].statistics));
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		incremental_update->statistics.teams[team_index].valid = game_results_calculate_incremental_statistics_update(
			current_state->statistics.team[team_index].statistics,
			previous_state->statistics.team[team_index].statistics,
			NUMBEROF(current_state->statistics.team[team_index].statistics),
			incremental_update->statistics.teams[team_index].statistics,
			NUMBEROF(incremental_update->statistics.teams[team_index].statistics));
	}

	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		s_game_results_machine_data_update *machine_data_update = &incremental_update->machines[machine_index];
		s_game_results_machine_data const *current_machine_data = &current_state->machines[machine_index];
		s_game_results_machine_data const *previous_machine_data = &previous_state->machines[machine_index];

		if (csmemcmp(current_machine_data, previous_machine_data, sizeof(*current_machine_data)) != 0)
		{
			machine_data_update->data = *current_machine_data;
			machine_data_update->valid = true;
		}
		else
		{
			machine_data_update->valid = false;
		}
	}
}

void game_results_apply_incremental_statistics_update(s_integer_statistic_update const *statistics_update, long statistics_update_count, s_integer_statistic *statistics, long statistics_count)
{
	match_assert(THIS_FILE, 2701, statistics_update_count==statistics_count);

	for (long statistics_index = 0; statistics_index < statistics_update_count; statistics_index++)
	{
		if (statistics_update[statistics_index].valid)
		{
			statistics[statistics_index].value = statistics_update[statistics_index].value;
		}
	}
}

void game_results_apply_incremental_update(s_game_results_incremental *current_state, s_game_results_incremental_update const *incremental_update)
{
	current_state->started = incremental_update->started;
	if (current_state->started)
	{
		current_state->start_time = incremental_update->start_time;
	}
	current_state->finalized = incremental_update->finalized;
	if (current_state->finalized)
	{
		current_state->finish_time = incremental_update->finish_time;
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_data_update const *player_data_update = &incremental_update->players[absolute_player_index];
		s_game_results_player_data *current_player_data = &current_state->players[absolute_player_index];

		if (player_data_update->valid)
		{
			current_player_data->exists = player_data_update->data.exists;
			current_player_data->standing = player_data_update->data.standing;
			if (player_data_update->data_valid)
			{
				*current_player_data = player_data_update->data;
			}
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		s_game_results_team_data_update const *team_data_update = &incremental_update->teams[team_index];
		s_game_results_team_data *current_team_data = &current_state->teams[team_index];

		if (team_data_update->valid)
		{
			current_team_data->exists = team_data_update->data.exists;
			current_team_data->standing = team_data_update->data.standing;
			current_team_data->score = team_data_update->data.score;
			if (team_data_update->data_valid)
			{
				*current_team_data = team_data_update->data;
			}
		}
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_statistics_update const *player_statistics_update = &incremental_update->statistics.players[absolute_player_index];

		if (player_statistics_update->statistics_valid)
		{
			game_results_apply_incremental_statistics_update(player_statistics_update->statistics, NUMBEROF(player_statistics_update->statistics), current_state->statistics.player[absolute_player_index].statistics, NUMBEROF(current_state->statistics.player[absolute_player_index].statistics));
		}

		if (player_statistics_update->medals_valid)
		{
			game_results_apply_incremental_statistics_update(player_statistics_update->medals, NUMBEROF(player_statistics_update->medals), current_state->statistics.player[absolute_player_index].medals, NUMBEROF(current_state->statistics.player[absolute_player_index].medals));
		}

		for (long damage_index = 0; damage_index < k_game_results_tracked_damage_count; damage_index++)
		{
			if (player_statistics_update->damage[damage_index].valid)
			{
				game_results_apply_incremental_statistics_update(player_statistics_update->damage[damage_index].statistics, NUMBEROF(player_statistics_update->damage[damage_index].statistics), current_state->statistics.player[absolute_player_index].damage[damage_index].statistics, NUMBEROF(current_state->statistics.player[absolute_player_index].damage[damage_index].statistics));
			}
		}
	}

	long player_vs_player_index = 0;
	for (long a_absolute_player_index = 0; a_absolute_player_index < k_maximum_players; a_absolute_player_index++)
	{
		for (long b_absolute_player_index = 0; b_absolute_player_index < k_maximum_players; b_absolute_player_index++)
		{
			s_game_results_player_vs_player_statistics_update const *player_vs_player_statistics_update = &incremental_update->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index];

			if (player_vs_player_statistics_update->valid)
			{
				for (long statistics_index = 0; statistics_index < k_game_results_player_vs_player_statistic_count; statistics_index++)
				{
					game_results_apply_incremental_statistics_update(player_vs_player_statistics_update->statistics, NUMBEROF(player_vs_player_statistics_update->statistics), current_state->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].statistics, NUMBEROF(current_state->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].statistics));
				}
			}
			player_vs_player_index++;
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		s_game_results_team_statistics_update const *team_statistics_update = &incremental_update->statistics.teams[team_index];

		if (team_statistics_update->valid)
		{
			game_results_apply_incremental_statistics_update(team_statistics_update->statistics, NUMBEROF(team_statistics_update->statistics), current_state->statistics.team[team_index].statistics, NUMBEROF(current_state->statistics.team[team_index].statistics));
		}
	}

	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		s_game_results_machine_data_update const *machine_data_update = &incremental_update->machines[machine_index];
		s_game_results_machine_data *current_machine_data = &current_state->machines[machine_index];

		if (machine_data_update->valid)
		{
			*current_machine_data = machine_data_update->data;
		}
	}
}

void game_results_get_final_sorted_players_and_teams(long *const player_absolute_indices, long *player_count, long *const team_indices, long *team_count)
{
	c_game_results *game_results = &game_results_globals.results;
	match_assert(THIS_FILE, 2893, player_count);
	match_assert(THIS_FILE, 2894, team_count);

	if (game_results->initialized && game_results->finalized)
	{
		long player_absolute_index = 0;
		*player_count = 0;
		for (player_absolute_index = 0; player_absolute_index < k_maximum_players; player_absolute_index++)
		{
			if (game_results_globals.results.players[player_absolute_index].exists)
			{
				player_absolute_indices[(*player_count)++] = player_absolute_index;
			}
		}
		qsort_4byte(player_absolute_indices, *player_count, game_results_sort_players, NULL);

		long team_index = 0;
		*team_count = 0;
		for (team_index = 0; team_index < k_maximum_teams; team_index++)
		{
			if (game_results_globals.results.teams[team_index].exists)
			{
				team_indices[(*team_count)++] = team_index;
			}
		}
		qsort_4byte(team_indices, *team_count, game_results_sort_teams, NULL);
	}
	else
	{
		*player_count = 0;
		*team_count = 0;
	}
}

static bool game_results_sort_players(long player_absolute_index_a, long player_absolute_index_b, void const *compare_data)
{
	long compare_result = 0;

	if ((compare_result = game_results_globals.results.players[player_absolute_index_a].standing - game_results_globals.results.players[player_absolute_index_b].standing) == 0)
	{
		compare_result = game_results_globals.results.players[player_absolute_index_b].score - game_results_globals.results.players[player_absolute_index_a].score;
	}

	return compare_result > 0;
}

static bool game_results_sort_teams(long team_a, long team_b, void const *compare_data)
{
	long compare_result = 0;

	if ((compare_result = game_results_globals.results.teams[team_a].standing - game_results_globals.results.teams[team_b].standing) == 0)
	{
		compare_result = game_results_globals.results.teams[team_b].score - game_results_globals.results.teams[team_a].score;
	}

	return compare_result > 0;
}

long c_game_results::add_machine(s_machine_identifier const *machine_identifier)
{
	long machine_index = NONE;
	match_assert(THIS_FILE, 2948, get_machine_index(machine_identifier)==NONE);

	for (long test_machine_index = 0; test_machine_index < NUMBEROF(machines); test_machine_index++)
	{
		if (!machines[test_machine_index].exists)
		{
			machine_index = test_machine_index;
			break;
		}
	}

	if (machine_index != NONE)
	{
		csmemset(&machines[machine_index], 0, sizeof(machines[machine_index]));
		machines[machine_index].exists = true;
		machines[machine_index].identifier = *machine_identifier;
	}

	return machine_index;
}

s_machine_identifier const *c_game_results::get_local_machine_identifier(void) const
{
	return (s_machine_identifier const *)transport_unique_identifier_get();
}

long c_game_results::get_local_machine_index(void) const
{
	s_machine_identifier const *local_machine_identifier = get_local_machine_identifier();
	return get_machine_index(local_machine_identifier);
}

long c_game_results::get_machine_index(s_machine_identifier const *machine_identifier) const
{
	long result = NONE;
	for (unsigned long machine_index = 0; machine_index < k_maximum_machines && result == NONE; machine_index++)
	{
		s_game_results_machine_data const *machine_data = &machines[machine_index];
		if (machine_data->exists && csmemcmp(machine_data, machine_identifier, sizeof(s_machine_identifier)) == 0)
		{
			result = machine_index;
		}
	}

	return result;
}

long c_game_results::get_host_machine_index(void) const
{
	long host_machine_index = NONE;
	for (unsigned long machine_index = 0; machine_index < k_maximum_machines && host_machine_index == NONE; machine_index++)
	{
		s_game_results_machine_data const *machine_data = &machines[machine_index];
		if (machine_data->exists && machine_data->host)
		{
			host_machine_index = machine_index;
		}
	}

	return host_machine_index;
}

void c_game_results::fixup_player_machine_references(void)
{
	unsigned long player_machine_valid_mask;
	s_machine_identifier player_machine_identifiers[k_maximum_machines];

	players_get_machines(&player_machine_valid_mask, player_machine_identifiers);

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		s_game_results_player_data *result_player_data = &players[player_index];
		player_datum const *player = (player_datum const *)datum_try_and_get_absolute(player_data, player_index);
		if (player)
		{
			match_assert(THIS_FILE, 3038, result_player_data->exists);
			match_assert(THIS_FILE, 3039, memcmp(&result_player_data->identifier, &player->player_identifier, sizeof(result_player_data->identifier))==0);

			if (player->machine_index != NONE)
			{
				match_assert(THIS_FILE, 3043, TEST_BIT(player_machine_valid_mask, player->machine_index));

				result_player_data->machine_index = (char)get_machine_index(&player_machine_identifiers[player->machine_index]);
			}
		}
	}

	for (long player_index = 0; player_index < NUMBEROF(players); player_index++)
	{
		player_datum const *player = (player_datum const *)datum_try_and_get_absolute(player_data, player_index);
		if (player)
		{
			s_game_results_player_data *result_player_data = &players[player_index];

			match_assert(THIS_FILE, 3067, result_player_data->exists);

			if (player->machine_index != NONE)
			{
				match_assert(THIS_FILE, 3071, TEST_BIT(player_machine_valid_mask, player->machine_index));

				if (result_player_data->machine_index == NONE)
				{
					result_player_data->machine_index = (char)get_machine_index(&player_machine_identifiers[player->machine_index]);
					if (result_player_data->machine_index == NONE)
					{
						result_player_data->machine_index = (char)add_machine(&player_machine_identifiers[player->machine_index]);
					}

					match_assert(THIS_FILE, 3080, result_player_data->machine_index!=NONE);
				}
			}
		}
	}
}

bool c_game_results::validate(void) const
{
	bool valid = true;
	valid = valid && initialized;

	unsigned long machine_referenced_mask = 0;
	for (long player_index = 0; player_index < NUMBEROF(players); player_index++)
	{
		s_game_results_player_data const *player_data = &players[player_index];
		if (player_data->exists)
		{
			long machine_index = player_data->machine_index;
			if (machine_index != NONE)
			{
				SET_BIT(machine_referenced_mask, machine_index, true);
			}
		}
	}

	{
		long host_count = 0;
		for (unsigned long machine_index = 0; machine_index < NUMBEROF(machines); machine_index++)
		{
			s_game_results_machine_data const *machine_data = &machines[machine_index];
			if (machine_data->exists && TEST_BIT(machine_referenced_mask, machine_index) && machine_data->host)
			{
				host_count++;
			}
		}

		valid = valid && host_count <= 1;
	}

	if (team_game)
	{
		for (long team_index = 0; team_index < NUMBEROF(teams); team_index++)
		{
			s_game_results_team_data const *team_data = &teams[team_index];
			if (team_data->exists && hopper_clan_based)
			{
				valid = valid && clan_identifier_is_valid(&team_data->clan_identifier);
				valid = valid && team_data->clan_experience != NONE;
				valid = valid && team_data->clan_skill_level != NONE;
			}
		}
	}

	return valid;
}

static void game_results_set_game_started(void)
{
	c_game_results *game_results = &game_results_globals.results;
	long host_machine_index = game_results->get_host_machine_index();
	match_assert(THIS_FILE, 3167, game_results->initialized);
	match_assert(THIS_FILE, 3168, !game_results->started);

	game_results->started = true;
	game_results->start_time = system_seconds();
	if (host_machine_index != NONE)
	{
		game_results->machines[host_machine_index].initial_host = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("game:results: game_results_set_game_started() failed to get host machine index"));
	}
}

static bool game_results_player_exists(long player_absolute_index)
{
	match_assert(THIS_FILE, 3187, player_absolute_index>=0&&player_absolute_index<NUMBEROF(game_results_globals.results.players));

	return game_results_globals.results.players[player_absolute_index].exists;
}

static bool game_results_team_exists(long team_index)
{
	return game_results_globals.results.teams[team_index].exists;
}

static void game_results_set_host(long host_machine_index)
{
	c_game_results *game_results = &game_results_globals.results;
	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		s_game_results_machine_data *machine_data = &game_results->machines[machine_index];
		if (machine_data->exists)
		{
			machine_data->host = machine_index == host_machine_index;
		}
	}
}

static bool game_results_get_player_position(long player_index, real_point3d *position_out)
{
	bool success = false;
	player_datum *player = NULL;
	long player_unit_index = NONE;
	match_assert(THIS_FILE, 3221, player_index != NONE);
	match_assert(THIS_FILE, 3222, position_out);

	player = player_get(player_index);
	if (player->unit_index != NONE)
	{
		player_unit_index = player->unit_index;
	}
	else if (player->dead_unit_index != NONE)
	{
		player_unit_index = player->dead_unit_index;
	}

	if (player_unit_index != NONE)
	{
		object_get_origin(player_unit_index, position_out);
		success = true;
	}

	return success;
}
