/*
NETWORK_LEADERBOARD.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "data_mining/data_mining.h"
#include "game/game.h"
#include "game/game_results.h"
#include "game/multiplayer_game_hopper.h"
#include "game/multiplayer_game_hopper_file.h"
#include "game/players.h"
#include "interface/user_interface_controller.h"
#include "networking/logic/network_leaderboard.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/logic/player_configuration_cache.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_statistics.h"
#include "networking/online/online_statistics_xbox.h"
#include "networking/online/online_task_xbox.h"
#include "networking/session/network_session.h"
#include "networking/transport/transport_security.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\network_leaderboard.cpp"

enum
{
	k_maximum_cached_players = 5,
	k_leaderboard_download_max_stat_specs = 80,
	k_leaderboard_download_max_stat_count = 480,
	k_leaderboard_upload_max_stat_specs = 32,
	k_leaderboard_upload_max_stat_count = 128,
	k_leaderboard_max_string_count = 32,
	k_leaderboard_max_stats_per_bundle = 224,
	k_leaderboard_max_stat_procedures_per_bundle = 336,
	k_leaderboard_query_max_specs_per_user = 4,
	k_leaderboard_query_interval_msec = 2000,
	k_leaderboard_query_backoff_interval_msec = 300000,
	k_leaderboard_upload_interval_msec = 300000,
	k_leaderboard_query_backoff_threshold = 3,
};

enum e_network_leaderboard_statistic_state
{
	_network_leaderboard_statistic_state_invalid = 0,
	_network_leaderboard_statistic_state_unloaded = 1,
	_network_leaderboard_statistic_state_load_in_progress = 2,
	_network_leaderboard_statistic_state_ready = 3,
	_network_leaderboard_statistic_state_stale = 4,
	_network_leaderboard_statistic_state_refresh_in_progress = 5,
};

enum e_network_leaderboard_query_state
{
	_network_leaderboard_query_state_idle = 0,
	_network_leaderboard_query_state_in_progress = 1,
};

enum e_network_leaderboard_upload_state
{
	_network_leaderboard_upload_state_idle = 0,
	_network_leaderboard_upload_state_in_progress = 1,
};

enum e_network_leaderboard_arbitration_result
{
	_network_leaderboard_arbitration_result_success = 0,
	_network_leaderboard_arbitration_result_registration_failed = 1,
	_network_leaderboard_arbitration_result_report_failed = 2,
	_network_leaderboard_arbitration_result_extension_failed = 3,
	_network_leaderboard_arbitration_result_canceled = 4,
};

enum e_network_leaderboard_arbitration_state
{
	_network_leaderboard_arbitration_state_none = 0,
	_network_leaderboard_arbitration_state_registration_in_progress = 1,
	_network_leaderboard_arbitration_state_registered = 2,
	_network_leaderboard_arbitration_state_report_in_progress = 3,
	_network_leaderboard_arbitration_state_test_registration_in_progress = 4,
	_network_leaderboard_arbitration_state_test_registered = 5,
	_network_leaderboard_arbitration_state_test_report_in_progress = 6,
	k_network_leaderboard_arbitration_state_count = 7,
};

/* ---------- types */

struct s_stats_bundle
{
	long stat_count;
	s_online_stat stats[k_leaderboard_max_stats_per_bundle];
	long stat_procedure_count;
	s_online_stat_procedure stat_procedures[k_leaderboard_max_stat_procedures_per_bundle];
};

struct s_network_leaderboard_statistic_definition
{
	long min_value;
	long max_value;
};

struct s_network_leaderboard_statistic_entry
{
	bool valid;
	long value;
};

struct s_network_leaderboard_hopper_statistics
{
	e_network_leaderboard_statistic_state state;
	unsigned long refresh_timestamp;
	s_network_leaderboard_statistic_entry statistics[k_leaderboard_statistic_count];
	byte unknown38[0x60];
};

struct s_network_leaderboard_player_statistics
{
	unsigned long last_access_timestamp;
	s_player_identifier player_identifier;
	s_clan_identifier clan_identifier;
	s_network_leaderboard_hopper_statistics hopper_statistics[k_maximum_hoppers];
};

struct s_network_leaderboard_globals
{
	bool initialized;
	s_network_leaderboard_player_statistics player_statistics[k_maximum_cached_players];
	long query_failure_count;
	e_network_leaderboard_query_state query_state;
	unsigned long query_timestamp;
	long query_task_index;
	long query_stat_spec_count;
	s_online_stat_spec query_stat_specs[k_leaderboard_download_max_stat_specs];
	long query_stat_count;
	s_online_stat query_stats[k_leaderboard_download_max_stat_count];
	long query_string_count;
	s_network_leaderboard_string query_strings[k_leaderboard_max_string_count];
	e_network_leaderboard_upload_state upload_state;
	unsigned long upload_timestamp;
	long upload_task_index;
	long upload_stat_spec_count;
	s_online_stat_spec upload_stat_specs[k_leaderboard_upload_max_stat_specs];
	long upload_stat_count;
	s_online_stat upload_stats[k_leaderboard_upload_max_stat_count];
	long upload_string_count;
	s_network_leaderboard_string upload_strings[k_leaderboard_max_string_count];
	e_network_leaderboard_arbitration_result last_arbitration_result;
	e_network_leaderboard_arbitration_state arbitration_state;
	bool arbitration_aborted;
	bool arbitration_abort_voluntary;
	s_online_arbitration_round_id arbitration_round_id;
	s_transport_secure_identifier arbitration_session_id;
	long arbitration_task_index;
	unsigned long arbitration_last_extension_timestamp;
	long arbitration_extension_task_index;
	unsigned __int64 arbitration_game_instance;
	e_network_game_hopper test_arbitration_hopper;
	long test_arbitration_user_index;
	long test_arbitration_other_user_index;
	e_leaderboard_statistic test_arbitration_statistic;
	long test_arbitration_value;
};

/* ---------- prototypes */

void network_leaderboard_refresh_user_statistics(long user_index, e_network_game_hopper hopper);
bool network_leaderboard_get_player_statistics(s_player_identifier *player_identifier, s_clan_identifier *clan_identifier, e_network_game_hopper hopper, long *out_values);
void network_leaderboard_complete_test_arbitration();
static void network_leaderboard_cancel_arbitration(e_network_leaderboard_arbitration_result result);
static void network_leaderboard_build_stats_bundle(c_game_results const *game_results, s_stats_bundle *stats_bundle);
static void network_leaderboard_stats_bundle_add_player(s_stats_bundle *stats_bundle, s_player_identifier const *identifier, long experience_delta, long games_played, long games_completed, long games_won, long skill_level, long raw_skill_level, long leaderboard_count, s_leaderboard_identifier const *leaderboards);
long network_leaderboard_calculate_clan_experience_delta(s_game_results const *game_results, long team_index);
static long network_leaderboard_calculate_experience_delta(long player_standing, long player_skill_level, long opponent_standing, long opponent_skill_level);
long network_leaderboard_calculate_player_experience_delta(s_game_results const *game_results, long player_index);
long network_leaderboard_calculate_skill_level(long current_skill_level, long experience);
void network_leaderboard_set_statistic(long cache_index, e_network_game_hopper hopper, e_leaderboard_statistic statistic, long value);
void network_leaderboard_increment_statistic(long cache_index, e_network_game_hopper hopper, e_leaderboard_statistic statistic, long increment);
void network_leaderboard_set_max_statistic(long cache_index, e_network_game_hopper hopper, e_leaderboard_statistic statistic, long value);
void network_leaderboard_update_arbitration();
bool leaderboard_identifier_to_hopper(s_leaderboard_identifier leaderboard_identifier, e_network_game_hopper *out_hopper);

/* ---------- globals */

static char const *k_arbitration_state_names[k_network_leaderboard_arbitration_state_count] =
{
	"arbitration-state-none",
	"arbitration-state-registration-in-progress",
	"arbitration-state-registered",
	"arbitration-state-report_in_progress",
	"arbitration-state-test-registration-in-progress",
	"arbitration-state-test-registered",
	"arbitration-state-test-report_in_progress",
};

s_network_leaderboard_statistic_definition g_network_leaderboard_statistic_definitions[k_leaderboard_statistic_count] =
{
	{ 0, k_maximum_player_experience },
	{ 0, k_maximum_player_skill_level },
	{ 0, k_maximum_player_skill_level },
	{ 0, LONG_MAX },
	{ 0, LONG_MAX },
	{ 0, LONG_MAX },
};

s_network_leaderboard_globals network_leaderboard_globals;

/* ---------- code */

bool network_leaderboard_initialize()
{
	csmemset(&network_leaderboard_globals, 0, sizeof(network_leaderboard_globals));
	network_leaderboard_globals.initialized = true;
	network_leaderboard_globals.arbitration_task_index = NONE;
	return true;
}

void network_leaderboard_destory()
{
	network_leaderboard_cancel_arbitration(_network_leaderboard_arbitration_result_canceled);
	csmemset(&network_leaderboard_globals, 0, sizeof(network_leaderboard_globals));
}

void network_leaderboard_update()
{
	network_leaderboard_update_statistics();
	network_leaderboard_update_arbitration();
}

void network_leaderboard_refresh_user_statistics(
	long user_index,
	e_network_game_hopper hopper)
{
	for (long cache_index = 0; cache_index < k_maximum_cached_players; cache_index++)
	{
		if (user_index == NONE || user_index == cache_index)
		{
			if (network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].state == _network_leaderboard_statistic_state_ready)
			{
				network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].state = _network_leaderboard_statistic_state_stale;
				network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].refresh_timestamp = network_time_get();
			}
		}
	}
}

bool network_leaderboard_get_user_statistic(
	long user_index,
	e_network_game_hopper hopper,
	e_leaderboard_statistic statistic,
	long *out_value)
{
	bool result = false;
	s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[user_index];

	match_assert(THIS_FILE, 299, user_index>=0&&user_index<k_number_of_users);

	if (multiplayer_game_hopper_is_valid(hopper))
	{
		s_network_leaderboard_hopper_statistics *hopper_statistics = &player_statistics->hopper_statistics[hopper];

		if (hopper_statistics->state == _network_leaderboard_statistic_state_ready)
		{
			s_player_identifier local_identifier;
			if (network_session_interface_get_local_user_identifier(user_index, &local_identifier) &&
				csmemcmp(&player_statistics->player_identifier, &local_identifier, sizeof(local_identifier)) == 0)
			{
				result = true;
				match_assert(THIS_FILE, 314, hopper_statistics->statistics[statistic].valid);
				*out_value = hopper_statistics->statistics[statistic].value;
			}
		}
	}

	return result;
}

bool network_leaderboard_get_user_statistics(
	long user_index,
	e_network_game_hopper hopper,
	long *out_values)
{
	bool result = false;
	s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[user_index];

	match_assert(THIS_FILE, 332, user_index>=0&&user_index<k_number_of_users);

	if (multiplayer_game_hopper_is_valid(hopper))
	{
		s_network_leaderboard_hopper_statistics *hopper_statistics = &player_statistics->hopper_statistics[hopper];

		if (hopper_statistics->state == _network_leaderboard_statistic_state_ready)
		{
			s_player_identifier local_identifier;
			if (network_session_interface_get_local_user_identifier(user_index, &local_identifier) &&
				csmemcmp(&player_statistics->player_identifier, &local_identifier, sizeof(local_identifier)) == 0)
			{
				result = true;
				for (long statistic_index = 0; statistic_index < k_leaderboard_statistic_count; statistic_index++)
				{
					match_assert(THIS_FILE, 349, player_statistics->hopper_statistics[hopper].statistics[statistic_index].valid);
					out_values[statistic_index] = player_statistics->hopper_statistics[hopper].statistics[statistic_index].value;
				}
			}
		}
	}

	return result;
}

bool network_leaderboard_get_player_statistics(
	s_player_identifier *player_identifier,
	s_clan_identifier *clan_identifier,
	e_network_game_hopper hopper,
	long *out_values)
{
	bool result = false;

	match_assert(THIS_FILE, 368, !player_identifier_is_fake(player_identifier));
	match_assert(THIS_FILE, 369, !player_identifier_is_guest(player_identifier));

	if (multiplayer_game_hopper_is_valid(hopper))
	{
		bool found = false;

		for (long cache_index = 0; cache_index < k_maximum_cached_players && !found; cache_index++)
		{
			s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[cache_index];
			s_network_leaderboard_hopper_statistics *hopper_statistics = &player_statistics->hopper_statistics[hopper];

			/* compares the pointers and not the identifiers that they point to, so this never finds anybody */
			if (hopper_statistics->state != _network_leaderboard_statistic_state_invalid &&
				csmemcmp(&player_statistics->player_identifier, &player_identifier, sizeof(player_identifier)) == 0 &&
				csmemcmp(&player_statistics->clan_identifier, &clan_identifier, sizeof(clan_identifier)) == 0)
			{
				found = true;

				if (hopper_statistics->state == _network_leaderboard_statistic_state_ready ||
					hopper_statistics->state == _network_leaderboard_statistic_state_stale ||
					hopper_statistics->state == _network_leaderboard_statistic_state_refresh_in_progress)
				{
					for (long statistic_index = 0; statistic_index < k_leaderboard_statistic_count; statistic_index++)
					{
						match_assert(THIS_FILE, 392, hopper_statistics->statistics[statistic_index].valid);
						out_values[statistic_index] = hopper_statistics->statistics[statistic_index].value;
					}
					result = true;
				}
				else
				{
					match_vassert(THIS_FILE, 401, hopper_statistics->state==_network_leaderboard_statistic_state_unloaded || hopper_statistics->state==_network_leaderboard_statistic_state_load_in_progress, "hopper_statistics->state==_network_leaderboard_statistic_state_ready || hopper_statistics->state==_network_leaderboard_statistic_state_load_in_progress");
				}
			}
		}

		if (!found)
		{
			s_network_leaderboard_player_statistics *oldest_player_statistics = NULL;

			for (long cache_index = k_number_of_users; cache_index < k_maximum_cached_players; cache_index++)
			{
				s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[cache_index];
				if (oldest_player_statistics == NULL ||
					network_time_since(player_statistics->last_access_timestamp) > network_time_since(oldest_player_statistics->last_access_timestamp))
				{
					oldest_player_statistics = player_statistics;
				}
			}

			match_assert(THIS_FILE, 421, oldest_player_statistics!=NULL);
			oldest_player_statistics->player_identifier = *player_identifier;
			oldest_player_statistics->clan_identifier = *clan_identifier;
			oldest_player_statistics->last_access_timestamp = network_time_get();
			oldest_player_statistics->hopper_statistics[hopper].state = _network_leaderboard_statistic_state_unloaded;
		}
	}

	return result;
}

bool network_leaderboard_create_round_id(
	s_online_arbitration_round_id *round_id)
{
	bool result = online_arbitration_create_round_id(round_id);

	if (result)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:leaderboard: network_leaderboard_create_round_id succeeded with round id=%016I64x",
			*round_id));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("session:leaderboard: network_leaderboard_create_round_id failed"));
	}

	return result;
}

e_arbitration_status network_leaderboard_get_arbitration_status_using_round_id(
	s_online_arbitration_round_id const *round_id)
{
	e_arbitration_status status = _arbitration_status_none;

	if (network_leaderboard_globals.arbitration_round_id.value == round_id->value)
	{
		status = network_leaderboard_get_arbitration_status(network_leaderboard_globals.arbitration_game_instance);
	}

	return status;
}

e_arbitration_status network_leaderboard_get_arbitration_status(
	unsigned __int64 game_instance)
{
	e_arbitration_status status = _arbitration_status_none;

	if (network_leaderboard_globals.arbitration_game_instance == game_instance)
	{
		switch (network_leaderboard_globals.arbitration_state)
		{
		case _network_leaderboard_arbitration_state_registration_in_progress:
			status = _arbitration_status_registration_in_progress;
			break;
		case _network_leaderboard_arbitration_state_registered:
			status = _arbitration_status_registered;
			break;
		case _network_leaderboard_arbitration_state_report_in_progress:
			status = _arbitration_status_report_in_progress;
			break;
		case _network_leaderboard_arbitration_state_none:
			switch (network_leaderboard_globals.last_arbitration_result)
			{
			case _network_leaderboard_arbitration_result_success:
				status = _arbitration_status_succeeded;
				break;
			case _network_leaderboard_arbitration_result_registration_failed:
				status = _arbitration_status_registration_failed;
				break;
			case _network_leaderboard_arbitration_result_report_failed:
				status = _arbitration_status_report_failed;
				break;
			case _network_leaderboard_arbitration_result_extension_failed:
				status = _arbitration_status_extension_failed;
				break;
			case _network_leaderboard_arbitration_result_canceled:
				status = _arbitration_status_canceled;
				break;
			}
			break;
		}
	}

	return status;
}

s_transport_secure_identifier const *network_leaderboard_get_arbitrated_session_id()
{
	s_transport_secure_identifier const *session_id = NULL;

	if (network_leaderboard_globals.arbitration_state != _network_leaderboard_arbitration_state_none)
	{
		session_id = &network_leaderboard_globals.arbitration_session_id;
	}

	return session_id;
}

void network_leaderboard_initiate_arbitration(
	s_transport_secure_identifier const *session_id,
	unsigned __int64 game_instance,
	s_online_arbitration_round_id const *round_id,
	bool is_clan_based)
{
	match_assert(THIS_FILE, 540, session_id!=NULL);
	match_assert(THIS_FILE, 541, round_id!=NULL);

	if (network_leaderboard_globals.arbitration_state != _network_leaderboard_arbitration_state_none)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:leaderboard: initiating arbitration found arbitration in state = [%d], canceling outstanding arbitration round id = [%016I64x]",
			network_leaderboard_globals.arbitration_state,
			network_leaderboard_globals.arbitration_round_id));
		network_leaderboard_cancel_arbitration(_network_leaderboard_arbitration_result_canceled);
	}

	match_assert(THIS_FILE, 552, network_leaderboard_globals.arbitration_state==_network_leaderboard_arbitration_state_none);
	match_assert(THIS_FILE, 553, network_leaderboard_globals.arbitration_task_index==NONE);

	long task_index = online_arbitration_register(
		session_id,
		round_id,
		g_network_configuration.logic.leaderboard.arbitration_duration_seconds,
		is_clan_based);

	network_leaderboard_globals.arbitration_session_id = *session_id;
	network_leaderboard_globals.arbitration_round_id = *round_id;
	network_leaderboard_globals.arbitration_game_instance = game_instance;
	network_leaderboard_globals.last_arbitration_result = _network_leaderboard_arbitration_result_canceled;
	network_leaderboard_globals.arbitration_last_extension_timestamp = 0;
	network_leaderboard_globals.arbitration_extension_task_index = NONE;
	network_leaderboard_globals.arbitration_aborted = false;
	network_leaderboard_globals.arbitration_abort_voluntary = false;
	network_leaderboard_globals.arbitration_task_index = task_index;

	if (task_index != NONE)
	{
		network_leaderboard_globals.arbitration_state = _network_leaderboard_arbitration_state_registration_in_progress;
		NETWORK_EVENT(_network_event_level_message, (
			"session:leaderboard: network_leaderboard_initiate_arbitration success, round id=%016I64x, game instance=%016I64x, session id=%s",
			*round_id,
			game_instance,
			transport_secure_identifier_get_string(session_id)));
	}
	else
	{
		network_leaderboard_globals.arbitration_state = _network_leaderboard_arbitration_state_none;
		network_leaderboard_globals.last_arbitration_result = _network_leaderboard_arbitration_result_registration_failed;
		NETWORK_EVENT(_network_event_level_error, (
			"session:leaderboard: network_leaderboard_initiate_arbitration failed, round id=[%016I64x]",
			*round_id));
	}
}

void network_leaderboard_abort_arbitration(
	bool voluntary)
{
	if (network_leaderboard_globals.arbitration_state != _network_leaderboard_arbitration_state_none)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:leaderboard: aborting arbitration (%s) when in state=%d, round id=%016I64x",
			voluntary ? "voluntary" : "involuntary",
			network_leaderboard_globals.arbitration_state,
			network_leaderboard_globals.arbitration_round_id));
		network_leaderboard_globals.arbitration_aborted = true;
		network_leaderboard_globals.arbitration_abort_voluntary = voluntary;

		for (long hopper = 0; hopper < k_maximum_hoppers; hopper++)
		{
			network_leaderboard_refresh_user_statistics(NONE, (e_network_game_hopper)hopper);
		}
	}
}

void network_leaderboard_complete_arbitration(
	c_game_results const *game_results)
{
	bool should_report_stats = true;
	bool is_host = false;

	match_assert(THIS_FILE, 620, network_leaderboard_globals.arbitration_state==_network_leaderboard_arbitration_state_registered);

	if (game_results != NULL)
	{
		e_network_game_hopper hopper = game_results->hopper_identifier;
		c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);

		if (should_report_stats && hopper_configuration == NULL)
		{
			NETWORK_EVENT(_network_event_level_error, ("session:leaderboard: unable to submit arbitrated stats, hopper configuration not available"));
			should_report_stats = false;
		}

		if (should_report_stats && network_leaderboard_globals.arbitration_game_instance != game_results->game_instance)
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:leaderboard: unable to submit arbitrated stats, wrong game results instance given [%016I64x] expected [%016I64x]",
				game_results->game_instance,
				network_leaderboard_globals.arbitration_game_instance));
			should_report_stats = false;
		}

		for (long player_index = 0; player_index < k_maximum_players && should_report_stats; player_index++)
		{
			s_game_results_player_data const *player_data = &game_results->players[player_index];
			if (player_data->exists &&
				!player_identifier_is_guest(&player_data->identifier) &&
				!player_identifier_is_fake(&player_data->identifier))
			{
				if (player_data->configuration.hopper != game_results->hopper_identifier ||
					player_data->configuration.hopper_experience == NONE ||
					player_data->configuration.hopper_skill_level == NONE ||
					player_data->configuration.hopper_adjusted_skill_level == NONE)
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:leaderboard: unable to submit arbitrated stats for player  [#%d] stats not available (hopper [%d] experiece [%d] skill level [%d/%d]",
						player_index,
						player_data->configuration.hopper,
						player_data->configuration.hopper_experience,
						player_data->configuration.hopper_adjusted_skill_level,
						player_data->configuration.hopper_skill_level));
				}
			}
		}

		long local_machine_index;
		if (should_report_stats)
		{
			local_machine_index = game_results->get_local_machine_index();
			if (local_machine_index == NONE)
			{
				NETWORK_EVENT(_network_event_level_error, ("session:leaderboard: unable to submit arbitrated stats, local machine index is not available"));
				should_report_stats = false;
			}
		}

		if (should_report_stats)
		{
			if (game_results->unreliable)
			{
				NETWORK_EVENT(_network_event_level_message, ("session:leaderboard: game results marked as unreliable, not reporting host"));
			}
			else
			{
				is_host = local_machine_index == game_results->get_host_machine_index();
			}
		}
	}
	else
	{
		should_report_stats = false;
	}

	{
		s_stats_bundle stats_bundle;
		long stat_procedure_count = 0;
		s_online_stat_procedure *stat_procedures = NULL;

		if (should_report_stats)
		{
			match_assert(THIS_FILE, 711, game_results!=NULL);
			network_leaderboard_build_stats_bundle(game_results, &stats_bundle);
			stat_procedure_count = stats_bundle.stat_procedure_count;
			stat_procedures = stats_bundle.stat_procedures;
		}

		long arbitration_task_index = online_arbitration_report(
			&network_leaderboard_globals.arbitration_session_id,
			&network_leaderboard_globals.arbitration_round_id,
			stat_procedure_count,
			stat_procedures,
			is_host,
			network_leaderboard_globals.arbitration_abort_voluntary);

		if (arbitration_task_index != NONE)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:leaderboard: network_leaderboard_complete_arbitration succeded, game instace=%016I64x, stat procedure count=%d, peer reporting stats=%d, host=%d, voluntary=%d",
				network_leaderboard_globals.arbitration_game_instance,
				stat_procedure_count,
				should_report_stats,
				is_host,
				network_leaderboard_globals.arbitration_abort_voluntary));
			match_assert(THIS_FILE, 737, network_leaderboard_globals.arbitration_task_index==NONE);
			network_leaderboard_globals.arbitration_task_index = arbitration_task_index;
			network_leaderboard_globals.arbitration_state = _network_leaderboard_arbitration_state_report_in_progress;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:leaderboard: network_leaderboard_complete_arbitration failed, online_arbitration_report failed, game instance= [%016I64x], stat procedure count= [%d]",
				network_leaderboard_globals.arbitration_game_instance,
				stat_procedure_count));
			network_leaderboard_cancel_arbitration(_network_leaderboard_arbitration_result_report_failed);
		}
	}

	if (game_results != NULL)
	{
		network_leaderboard_refresh_user_statistics(NONE, game_results->hopper_identifier);
	}
}

bool network_leaderboard_clear(
	e_network_game_hopper hopper,
	long user_index)
{
	bool success = true;
	bool clan_based = false;
	s_player_identifier identifier;
	s_leaderboard_identifier leaderboard_identifier;

	csmemset(&identifier, 0, sizeof(identifier));
	leaderboard_identifier.value = 0;

	if (success && hopper != NONE && (hopper < 0 || hopper >= k_maximum_hoppers))
	{
		error(_error_silent, "network_leaderboard_set() failed, hopper out of range");
		success = false;
	}

	if (success && hopper != NONE)
	{
		c_hopper_configuration const *hopper_configuration = NULL;
		hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);
		if (hopper_configuration == NULL)
		{
			error(_error_silent, "network_leaderboard_clear() failed, hopper not valid");
			success = false;
		}
		else
		{
			leaderboard_identifier = hopper_configuration->get_leaderboard_identifier();
			clan_based = hopper_configuration->is_clan_based();
		}
	}

	if (success && user_index != NONE)
	{
		/* an original bug: hopper can still be NONE here, which reads in front of hopper_statistics */
		s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[user_index];
		if (player_statistics->hopper_statistics[hopper].state != _network_leaderboard_statistic_state_ready)
		{
			error(_error_silent, "network_leaderboard_clear() failed, user statistics not loaded");
			success = false;
		}
		else if (!clan_based)
		{
			identifier = player_statistics->player_identifier;
		}
		else if (!clan_identifier_is_valid(&player_statistics->clan_identifier))
		{
			error(_error_silent, "network_leaderboard_clear() failed, user not member of clan");
			success = false;
		}
		else
		{
			identifier = *(s_player_identifier *)&player_statistics->clan_identifier;
		}
	}

	if (success)
	{
		if (!online_player_stats_reset(&identifier, &leaderboard_identifier))
		{
			error(_error_silent, "network_leaderboard_clear() failed, oneline_player_stats_reset() failed");
			success = false;
		}
		else
		{
			network_leaderboard_refresh_user_statistics(NONE, hopper);
		}
	}

	return success;
}

bool network_leaderboard_set(
	e_network_game_hopper hopper,
	long user_index,
	e_leaderboard_statistic statistic,
	long value)
{
	bool result = true;
	long arbitration_task_index;
	long other_user_index = NONE;
	s_online_arbitration_round_id round_id;

	c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);

	if (result && (hopper < 0 || hopper >= k_maximum_hoppers))
	{
		error(_error_silent, "set failed, hopper out of range");
		result = false;
	}

	if (result && (!multiplayer_game_hopper_is_valid(hopper) || hopper_configuration == NULL))
	{
		error(_error_silent, "set failed, hopper is not valid");
		result = false;
	}

	if (result && (user_index < 0 || user_index >= k_number_of_users))
	{
		error(_error_silent, "set failed, invalid user index");
		result = false;
	}

	if (result && (statistic < 0 || statistic >= k_leaderboard_statistic_count))
	{
		error(_error_silent, "set failed, statistic out of range");
		result = false;
	}

	if (result)
	{
		s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[user_index];
		if (player_statistics->hopper_statistics[hopper].state != _network_leaderboard_statistic_state_ready)
		{
			error(_error_silent, "set failed, user statistics not loaded");
			result = false;
		}
	}

	if (result && network_leaderboard_globals.arbitration_state != _network_leaderboard_arbitration_state_none)
	{
		error(_error_silent, "set failed, arbitration is still busy");
		result = false;
	}

	c_network_session *session;
	if (result && !network_life_cycle_in_squad_session(&session))
	{
		error(_error_silent, "set failed, not in squad session");
		result = false;
	}

	for (long i = 0; i < k_number_of_users; i++)
	{
		if (i != user_index)
		{
			s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[i];
			if (player_statistics->hopper_statistics[hopper].state == _network_leaderboard_statistic_state_ready)
			{
				other_user_index = i;
				break;
			}
		}
	}

	if (result && other_user_index == NONE)
	{
		error(_error_silent, "set failed, need to have atleast two locally logged on users");
		result = false;
	}

	if (result && hopper_configuration->is_clan_based())
	{
		if (!clan_identifier_is_valid(&network_leaderboard_globals.player_statistics[user_index].clan_identifier))
		{
			error(_error_silent, "set failed, need to user is not in a clan");
			result = false;
		}

		if (result && !clan_identifier_is_valid(&network_leaderboard_globals.player_statistics[other_user_index].clan_identifier))
		{
			error(_error_silent, "set failed, need to have another user logged on that is also in a clan");
			result = false;
		}

		if (result &&
			csmemcmp(
				&network_leaderboard_globals.player_statistics[other_user_index].clan_identifier,
				&network_leaderboard_globals.player_statistics[user_index].clan_identifier,
				sizeof(s_clan_identifier)) == 0)
		{
			error(_error_silent, "set failed, need to have two users logged on that are in different clans");
			result = false;
		}
	}

	if (result && !online_arbitration_create_round_id(&round_id))
	{
		error(_error_silent, "network_leaderboard_set() failed, can no create round id");
		result = false;
	}

	if (result)
	{
		arbitration_task_index = online_arbitration_register(
			session->get_session_id(),
			&round_id,
			g_network_configuration.logic.leaderboard.arbitration_duration_seconds,
			hopper_configuration->is_clan_based());
		if (arbitration_task_index == NONE)
		{
			error(_error_silent, "network_leaderboard_set() failed, failed to initiate arbitration");
			result = false;
		}
	}

	if (result)
	{
		match_assert(THIS_FILE, 975, network_leaderboard_globals.arbitration_task_index==NONE);
		network_leaderboard_globals.arbitration_task_index = arbitration_task_index;
		network_leaderboard_globals.arbitration_state = _network_leaderboard_arbitration_state_test_registration_in_progress;
		csmemset(&network_leaderboard_globals.arbitration_game_instance, 0, sizeof(network_leaderboard_globals.arbitration_game_instance));
		network_leaderboard_globals.arbitration_session_id = *session->get_session_id();
		network_leaderboard_globals.arbitration_round_id = round_id;
		network_leaderboard_globals.test_arbitration_user_index = user_index;
		network_leaderboard_globals.test_arbitration_other_user_index = other_user_index;
		network_leaderboard_globals.arbitration_last_extension_timestamp = 0;
		network_leaderboard_globals.arbitration_extension_task_index = NONE;
		network_leaderboard_globals.test_arbitration_hopper = hopper;
		network_leaderboard_globals.test_arbitration_statistic = statistic;
		network_leaderboard_globals.test_arbitration_value = value;

		NETWORK_EVENT(_network_event_level_message, ("session:leaderboard: network_leaderboard_set() initiated arbitration"));
	}

	return result;
}

void network_leaderboard_complete_test_arbitration()
{
	long user_index = network_leaderboard_globals.test_arbitration_user_index;
	long other_user_index = network_leaderboard_globals.test_arbitration_other_user_index;
	s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[user_index];
	s_network_leaderboard_player_statistics *other_player_statistics = &network_leaderboard_globals.player_statistics[other_user_index];
	e_network_game_hopper hopper = network_leaderboard_globals.test_arbitration_hopper;

	match_assert(THIS_FILE, 1006, network_leaderboard_globals.arbitration_state==_network_leaderboard_arbitration_state_test_registered);

	if (player_statistics->hopper_statistics[hopper].state == _network_leaderboard_statistic_state_ready &&
		other_player_statistics->hopper_statistics[hopper].state == _network_leaderboard_statistic_state_ready)
	{
		c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);
		e_leaderboard_statistic statistic = network_leaderboard_globals.test_arbitration_statistic;
		long value = network_leaderboard_globals.test_arbitration_value;

		match_assert(THIS_FILE, 1018, hopper_configuration!=NULL);

		network_leaderboard_set_statistic(user_index, hopper, statistic, value);
		network_leaderboard_refresh_user_statistics(NONE, hopper);

		s_online_stat user_stats[2];
		s_online_stat_procedure stat_procedures[2];

		user_stats[0].identifier = statistic;
		user_stats[0].type = _online_stat_type_long;
		match_assert(THIS_FILE, 1028, player_statistics->hopper_statistics[hopper].statistics[statistic].value>=g_network_leaderboard_statistic_definitions[statistic].min_value);
		match_assert(THIS_FILE, 1029, player_statistics->hopper_statistics[hopper].statistics[statistic].value<=g_network_leaderboard_statistic_definitions[statistic].max_value);
		user_stats[0].long_value = player_statistics->hopper_statistics[hopper].statistics[statistic].value;

		stat_procedures[0].type = _online_stat_procedure_update_replace;
		stat_procedures[0].update.condition_index = 0;
		stat_procedures[0].leaderboard_identifier = hopper_configuration->get_leaderboard_identifier();
		if (!hopper_configuration->is_clan_based())
		{
			stat_procedures[0].identifier = player_statistics->player_identifier;
		}
		else
		{
			stat_procedures[0].identifier = *(s_player_identifier *)&player_statistics->clan_identifier;
		}
		stat_procedures[0].update.number_of_stats = 1;
		stat_procedures[0].update.stats = &user_stats[0];

		user_stats[1].identifier = statistic;
		user_stats[1].type = _online_stat_type_long;
		user_stats[1].long_value = other_player_statistics->hopper_statistics[hopper].statistics[statistic].value;

		stat_procedures[1].type = _online_stat_procedure_update_replace;
		stat_procedures[1].update.condition_index = 0;
		stat_procedures[1].leaderboard_identifier = hopper_configuration->get_leaderboard_identifier();
		if (!hopper_configuration->is_clan_based())
		{
			stat_procedures[1].identifier = other_player_statistics->player_identifier;
		}
		else
		{
			stat_procedures[1].identifier = *(s_player_identifier *)&other_player_statistics->clan_identifier;
		}
		stat_procedures[1].update.number_of_stats = 1;
		stat_procedures[1].update.stats = &user_stats[1];

		long arbitration_task_index = online_arbitration_report(
			&network_leaderboard_globals.arbitration_session_id,
			&network_leaderboard_globals.arbitration_round_id,
			NUMBEROF(stat_procedures),
			stat_procedures,
			true,
			false);

		if (arbitration_task_index != NONE)
		{
			NETWORK_EVENT(_network_event_level_message, ("session:leaderboard: network_leaderboard_complete_test_arbitration succeded"));
			match_assert(THIS_FILE, 1073, network_leaderboard_globals.arbitration_task_index==NONE);
			network_leaderboard_globals.arbitration_task_index = arbitration_task_index;
			network_leaderboard_globals.arbitration_state = _network_leaderboard_arbitration_state_test_report_in_progress;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("session:leaderboard: network_leaderboard_complete_test_arbitration failed, online_arbitration_report failed"));
			network_leaderboard_cancel_arbitration(_network_leaderboard_arbitration_result_report_failed);
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("session:leaderboard: network_leaderboard_complete_test_arbitration failed, user statistics no longer loaded"));
	}
}

static void network_leaderboard_cancel_arbitration(
	e_network_leaderboard_arbitration_result result)
{
	if (network_leaderboard_globals.arbitration_state != _network_leaderboard_arbitration_state_none)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:leaderboard: network_leaderboard_cancel_arbitration canceling arbitration when in state=%d, result = %d, game instace=%016I64x",
			network_leaderboard_globals.arbitration_state,
			result,
			network_leaderboard_globals.arbitration_game_instance));

		if (network_leaderboard_globals.arbitration_task_index != NONE)
		{
			online_task_dispose(network_leaderboard_globals.arbitration_task_index);
			network_leaderboard_globals.arbitration_task_index = NONE;
		}

		network_leaderboard_globals.arbitration_state = _network_leaderboard_arbitration_state_none;
		network_leaderboard_globals.last_arbitration_result = result;
	}

	for (long hopper = 0; hopper < k_maximum_hoppers; hopper++)
	{
		network_leaderboard_refresh_user_statistics(NONE, (e_network_game_hopper)hopper);
	}
}

static void network_leaderboard_build_stats_bundle(
	c_game_results const *game_results,
	s_stats_bundle *stats_bundle)
{
	e_network_game_hopper hopper = game_results->hopper_identifier;
	c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);

	match_assert(THIS_FILE, 1413, hopper_configuration!=NULL);

	stats_bundle->stat_count = 0;
	stats_bundle->stat_procedure_count = 0;

	s_leaderboard_identifier leaderboards[3] =
	{
		hopper_configuration->get_leaderboard_identifier(),
		hopper_configuration->get_weekly_leaderboard_identifier(),
		hopper_configuration->get_monthly_leaderboard_identifier(),
	};

	if (!hopper_configuration->is_clan_based())
	{
		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			s_game_results_player_data const *player_data = &game_results->players[player_index];
			bool is_observer = player_data->configuration.team_index == NONE;

			if (player_data->exists && !is_observer && !player_identifier_is_guest(&player_data->identifier))
			{
				bool player_is_valid = true;
				long player_current_skill_level = player_data->configuration.hopper_skill_level;
				long player_current_experience = player_data->configuration.hopper_experience;

				if (player_is_valid && player_identifier_is_fake(&player_data->identifier))
				{
					NETWORK_EVENT(_network_event_level_error, ("session:leaderboard found player whose player identifier is fake"));
					player_is_valid = false;
				}

				if (player_is_valid && player_data->configuration.hopper != hopper)
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:leaderboard found player whose hopper [%d] does not match hopper of game results [%d]",
						player_data->configuration.hopper,
						hopper));
					player_is_valid = false;
				}

				if (player_is_valid && (player_current_skill_level == NONE || player_current_experience == NONE))
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:leaderboard found player missing stats, skill level [%d] and/or experience [%d]",
						player_current_skill_level,
						player_current_experience));
					player_is_valid = false;
				}

				if (player_is_valid)
				{
					match_assert(THIS_FILE, 1470, player_current_skill_level>=0&&player_current_skill_level<=k_maximum_player_skill_level);
					match_assert(THIS_FILE, 1471, player_current_experience>=0&&player_current_experience<=k_maximum_player_experience);

					long player_experience_delta = network_leaderboard_calculate_player_experience_delta(game_results, player_index);
					long player_experience = player_current_experience + player_experience_delta;
					match_assert(THIS_FILE, 1476, player_experience>=0&&player_experience<=k_maximum_player_experience);

					long player_skill_level = network_leaderboard_calculate_skill_level(player_current_skill_level, player_experience);
					long new_player_raw_skill_level = player_experience >= 0 ? network_leaderboard_calculate_skill_level(0, player_experience) : 0;
					match_assert(THIS_FILE, 1481, player_skill_level>=0&&player_skill_level<=k_maximum_player_skill_level);

					long player_games_won_increment = game_results->statistics.player[player_index].statistics[_game_results_statistic_games_won].value;
					long player_games_played_increment = game_results->statistics.player[player_index].statistics[_game_results_statistic_games_played].value;
					long player_games_completed_increment = game_results->statistics.player[player_index].statistics[_game_results_statistic_games_completed].value;

					for (long cache_index = 0; cache_index < k_maximum_cached_players; cache_index++)
					{
						if (network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].state == _network_leaderboard_statistic_state_ready &&
							csmemcmp(&network_leaderboard_globals.player_statistics[cache_index].player_identifier, &player_data->identifier, sizeof(player_data->identifier)) == 0)
						{
							network_leaderboard_increment_statistic(cache_index, hopper, _leaderboard_statistic_experience, player_experience_delta);
							network_leaderboard_set_statistic(cache_index, hopper, _leaderboard_statistic_skill_level, player_skill_level);
							if (player_games_played_increment != 0)
							{
								network_leaderboard_increment_statistic(cache_index, hopper, _leaderboard_statistic_games_played, player_games_played_increment);
							}
							if (player_games_completed_increment != 0)
							{
								network_leaderboard_increment_statistic(cache_index, hopper, _leaderboard_statistic_games_completed, player_games_completed_increment);
							}
							if (player_games_won_increment != 0)
							{
								network_leaderboard_increment_statistic(cache_index, hopper, _leaderboard_statistic_games_won, player_games_won_increment);
							}
							network_leaderboard_set_max_statistic(cache_index, hopper, _leaderboard_statistic_max_skill_level, player_skill_level);
							network_leaderboard_refresh_user_statistics(cache_index, hopper);
						}
					}

					{
						s_data_mine_matchmaking_player_result result = { 0 };
						result.host_index = game_results->get_host_machine_index();
						result.peer_index = game_results->get_local_machine_index();
						result.hopper = hopper;
						result.game_instance = game_results->game_instance;
						csstrnzcpy(result.xuid, player_identifier_get_string(&player_data->identifier), sizeof(result.xuid));
						wchar_string_to_ascii_string(player_data->configuration.name, result.gamertag, sizeof(result.gamertag));
						result.score = player_data->score;
						result.standing = player_data->standing;
						result.player_experience = player_experience;
						result.player_experience_delta = player_experience_delta;
						result.player_skill_level = player_skill_level;
						result.player_games_played_increment = player_games_played_increment;
						result.player_games_completed_increment = player_games_completed_increment;
						result.player_games_won_increment = player_games_won_increment;
						result.team_index = player_data->configuration.team_index;
						result.team_score = game_results->teams[player_data->configuration.team_index].score;
						result.team_standing = game_results->teams[player_data->configuration.team_index].standing;
						data_mine_upload_matchmaking_player_results(&result);
					}

					NETWORK_EVENT(_network_event_level_message, (
						"session:leaderboard: instance %I64d player #%s score %d standing %d exp %d delta %d skill level %d played %d completed %d won %d team #%d score %d standing %d ",
						game_results->game_instance,
						player_identifier_get_string(&player_data->identifier),
						player_data->score,
						player_data->standing,
						player_experience,
						player_experience_delta,
						player_skill_level,
						player_games_played_increment,
						player_games_completed_increment,
						player_games_won_increment,
						player_data->configuration.team_index,
						game_results->teams[player_data->configuration.team_index].score,
						game_results->teams[player_data->configuration.team_index].standing));

					network_leaderboard_stats_bundle_add_player(
						stats_bundle,
						&player_data->identifier,
						player_experience_delta,
						player_games_played_increment,
						player_games_completed_increment,
						player_games_won_increment,
						player_skill_level,
						new_player_raw_skill_level,
						NUMBEROF(leaderboards),
						leaderboards);
				}
			}
		}
	}
	else
	{
		for (long team_index = 0; team_index < hopper_configuration->get_team_count(); team_index++)
		{
			bool valid = true;
			s_game_results_team_data const *team_data = &game_results->teams[team_index];

			if (valid && !team_data->exists)
			{
				NETWORK_EVENT(_network_event_level_error, ("session:leaderboard found team [%d] which does not exist in game results", team_index));
				valid = false;
			}

			if (valid && !clan_identifier_is_valid(&team_data->clan_identifier))
			{
				NETWORK_EVENT(_network_event_level_error, ("session:leaderboard found team [%d] with invalid clan identifier", team_index));
				valid = false;
			}

			if (valid && (team_data->clan_skill_level == NONE || team_data->clan_experience == NONE))
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:leaderboard found team [%d] with missings stats, clan skill level [%d] clan experience [%d]",
					team_index,
					team_data->clan_skill_level,
					team_data->clan_experience));
				valid = false;
			}

			if (valid)
			{
				match_assert(THIS_FILE, 1597, team_data->clan_skill_level>=0&&team_data->clan_skill_level<=k_maximum_player_skill_level);
				match_assert(THIS_FILE, 1598, team_data->clan_experience>=0&& team_data->clan_experience<=k_maximum_player_experience);

				long clan_experience_delta = network_leaderboard_calculate_clan_experience_delta(game_results, team_index);
				long clan_experience = team_data->clan_experience + clan_experience_delta;
				match_assert(THIS_FILE, 1603, clan_experience>=0&&clan_experience<=k_maximum_player_experience);

				long clan_skill_level = network_leaderboard_calculate_skill_level(team_data->clan_skill_level, clan_experience);
				long new_clan_raw_skill_level = clan_experience >= 0 ? network_leaderboard_calculate_skill_level(0, clan_experience) : 0;
				match_assert(THIS_FILE, 1608, clan_skill_level>=0&&clan_skill_level<=k_maximum_player_skill_level);

				long clan_games_won_increment = game_results->statistics.team[team_index].statistics[_game_results_statistic_games_won].value;
				long clan_games_played_increment = game_results->statistics.team[team_index].statistics[_game_results_statistic_games_played].value;
				long clan_games_completed_increment = game_results->statistics.team[team_index].statistics[_game_results_statistic_games_completed].value;

				NETWORK_EVENT(_network_event_level_message, (
					"session:leaderboard: instance %I64d team %d clan %s score %d standing %d exp %d delta %d skill level %d played %d completed %d won %d",
					game_results->game_instance,
					team_index,
					clan_identifier_get_string(&team_data->clan_identifier),
					team_data->score,
					team_data->standing,
					team_data->clan_experience,
					clan_experience_delta,
					team_data->clan_skill_level,
					clan_games_played_increment,
					clan_games_completed_increment,
					clan_games_won_increment));

				network_leaderboard_stats_bundle_add_player(
					stats_bundle,
					(s_player_identifier const *)&team_data->clan_identifier,
					clan_experience_delta,
					clan_games_played_increment,
					clan_games_completed_increment,
					clan_games_won_increment,
					clan_skill_level,
					new_clan_raw_skill_level,
					NUMBEROF(leaderboards),
					leaderboards);
			}
		}
	}
}

static void network_leaderboard_stats_bundle_add_player(
	s_stats_bundle *stats_bundle,
	s_player_identifier const *identifier,
	long experience_delta,
	long games_played,
	long games_completed,
	long games_won,
	long skill_level,
	long raw_skill_level,
	long leaderboard_count,
	s_leaderboard_identifier const *leaderboards)
{
	long current_level_stat_count;
	s_online_stat_procedure *player_stats_proc;
	long raw_skill_level_condition_index;
	long current_level_condition_index;
	long maximum_skill_condition_index;
	long raw_skill_level_stat_count;
	long general_stat_count;
	long stat_count = stats_bundle->stat_count;
	long stat_procedure_count = stats_bundle->stat_procedure_count;

	s_online_stat *raw_skill_level_stats = &stats_bundle->stats[stat_count];
	raw_skill_level_stat_count = 0;
	{
		s_online_stat *stat = &raw_skill_level_stats[raw_skill_level_stat_count++];
		stat->identifier = _leaderboard_statistic_rating;
		stat->type = _online_stat_type_int64;
		stat->int64_value = experience_delta;

		stat = &raw_skill_level_stats[raw_skill_level_stat_count++];
		stat->identifier = _leaderboard_statistic_experience;
		stat->type = _online_stat_type_long;
		stat->long_value = experience_delta;

		stat = &raw_skill_level_stats[raw_skill_level_stat_count++];
		stat->identifier = _leaderboard_statistic_games_played;
		stat->type = _online_stat_type_long;
		stat->long_value = games_played;

		stat = &raw_skill_level_stats[raw_skill_level_stat_count++];
		stat->identifier = _leaderboard_statistic_games_completed;
		stat->type = _online_stat_type_long;
		stat->long_value = games_completed;

		stat = &raw_skill_level_stats[raw_skill_level_stat_count++];
		stat->identifier = _leaderboard_statistic_games_won;
		stat->type = _online_stat_type_long;
		stat->long_value = games_won;

		stat = &raw_skill_level_stats[raw_skill_level_stat_count++];
		stat->identifier = _leaderboard_statistic_skill_level;
		stat->type = _online_stat_type_long;
		stat->long_value = raw_skill_level;

		stat = &raw_skill_level_stats[raw_skill_level_stat_count++];
		stat->identifier = _leaderboard_statistic_max_skill_level;
		stat->type = _online_stat_type_long;
		stat->long_value = raw_skill_level;
	}
	stat_count += raw_skill_level_stat_count;
	match_assert(THIS_FILE, 1199, stat_count<=NUMBEROF(stats_bundle->stats));

	s_online_stat *general_stats = &stats_bundle->stats[stat_count];
	general_stat_count = 0;
	{
		s_online_stat *stat = &general_stats[general_stat_count++];
		stat->identifier = _leaderboard_statistic_rating;
		stat->type = _online_stat_type_int64;
		stat->int64_value = experience_delta;

		stat = &general_stats[general_stat_count++];
		stat->identifier = _leaderboard_statistic_experience;
		stat->type = _online_stat_type_long;
		stat->long_value = experience_delta;

		stat = &general_stats[general_stat_count++];
		stat->identifier = _leaderboard_statistic_games_played;
		stat->type = _online_stat_type_long;
		stat->long_value = games_played;

		stat = &general_stats[general_stat_count++];
		stat->identifier = _leaderboard_statistic_games_completed;
		stat->type = _online_stat_type_long;
		stat->long_value = games_completed;

		stat = &general_stats[general_stat_count++];
		stat->identifier = _leaderboard_statistic_games_won;
		stat->type = _online_stat_type_long;
		stat->long_value = games_won;
	}
	stat_count += general_stat_count;
	match_assert(THIS_FILE, 1241, stat_count<=NUMBEROF(stats_bundle->stats));

	s_online_stat *current_level_stats = &stats_bundle->stats[stat_count];
	current_level_stat_count = 0;
	{
		s_online_stat *stat = &current_level_stats[current_level_stat_count++];
		stat->identifier = _leaderboard_statistic_skill_level;
		stat->type = _online_stat_type_long;
		stat->long_value = skill_level;
	}
	stat_count += current_level_stat_count;
	match_assert(THIS_FILE, 1259, stat_count<=NUMBEROF(stats_bundle->stats));

	s_online_stat *maximum_skill_stats = &stats_bundle->stats[stat_count];
	{
		s_online_stat *stat = maximum_skill_stats;
		stat->identifier = _leaderboard_statistic_max_skill_level;
		stat->type = _online_stat_type_long;
		stat->long_value = skill_level;
	}
	stat_count += 1;
	match_assert(THIS_FILE, 1275, stat_count<=NUMBEROF(stats_bundle->stats));

	for (long leaderboard_index = 0; leaderboard_index < leaderboard_count; leaderboard_index++)
	{
		s_leaderboard_identifier leaderboard_identifier = leaderboards[leaderboard_index];
		if (leaderboard_identifier.value != NONE)
		{
			match_assert(THIS_FILE, 1287, stat_procedure_count<NUMBEROF(stats_bundle->stat_procedures));
			player_stats_proc = &stats_bundle->stat_procedures[stat_procedure_count++];
			raw_skill_level_condition_index = stat_procedure_count;
			player_stats_proc->type = _online_stat_procedure_conditional;
			player_stats_proc->identifier = *identifier;
			player_stats_proc->condition.comparison = _online_stat_comparison_not_exists;
			player_stats_proc->leaderboard_identifier = leaderboard_identifier;
			player_stats_proc->condition.stat = *raw_skill_level_stats;

			match_assert(THIS_FILE, 1306, stat_procedure_count<NUMBEROF(stats_bundle->stat_procedures));
			player_stats_proc = &stats_bundle->stat_procedures[stat_procedure_count++];
			current_level_condition_index = stat_procedure_count;
			player_stats_proc->type = _online_stat_procedure_conditional;
			player_stats_proc->identifier = *identifier;
			player_stats_proc->condition.comparison = _online_stat_comparison_exists;
			player_stats_proc->leaderboard_identifier = leaderboard_identifier;
			player_stats_proc->condition.stat = *current_level_stats;

			match_assert(THIS_FILE, 1325, stat_procedure_count<NUMBEROF(stats_bundle->stat_procedures));
			player_stats_proc = &stats_bundle->stat_procedures[stat_procedure_count++];
			maximum_skill_condition_index = stat_procedure_count;
			player_stats_proc->type = _online_stat_procedure_conditional;
			player_stats_proc->identifier = *identifier;
			player_stats_proc->condition.comparison = _online_stat_comparison_less;
			player_stats_proc->leaderboard_identifier = leaderboard_identifier;
			player_stats_proc->condition.stat = *maximum_skill_stats;

			match_assert(THIS_FILE, 1341, stat_procedure_count<NUMBEROF(stats_bundle->stat_procedures));
			player_stats_proc = &stats_bundle->stat_procedures[stat_procedure_count++];
			player_stats_proc->type = _online_stat_procedure_update_replace;
			player_stats_proc->update.condition_index = raw_skill_level_condition_index;
			player_stats_proc->leaderboard_identifier = leaderboard_identifier;
			player_stats_proc->identifier = *identifier;
			player_stats_proc->update.number_of_stats = raw_skill_level_stat_count;
			player_stats_proc->update.stats = raw_skill_level_stats;

			match_assert(THIS_FILE, 1358, stat_procedure_count<NUMBEROF(stats_bundle->stat_procedures));
			player_stats_proc = &stats_bundle->stat_procedures[stat_procedure_count++];
			player_stats_proc->type = _online_stat_procedure_update_replace;
			player_stats_proc->update.condition_index = current_level_condition_index;
			player_stats_proc->leaderboard_identifier = leaderboard_identifier;
			player_stats_proc->identifier = *identifier;
			player_stats_proc->update.number_of_stats = current_level_stat_count;
			player_stats_proc->update.stats = current_level_stats;

			match_assert(THIS_FILE, 1372, stat_procedure_count<NUMBEROF(stats_bundle->stat_procedures));
			player_stats_proc = &stats_bundle->stat_procedures[stat_procedure_count++];
			player_stats_proc->type = _online_stat_procedure_update_replace;
			player_stats_proc->update.condition_index = maximum_skill_condition_index;
			player_stats_proc->leaderboard_identifier = leaderboard_identifier;
			player_stats_proc->identifier = *identifier;
			player_stats_proc->update.number_of_stats = 1;
			player_stats_proc->update.stats = maximum_skill_stats;

			match_assert(THIS_FILE, 1386, stat_procedure_count<NUMBEROF(stats_bundle->stat_procedures));
			player_stats_proc = &stats_bundle->stat_procedures[stat_procedure_count++];
			player_stats_proc->type = _online_stat_procedure_update_increment;
			player_stats_proc->update.condition_index = current_level_condition_index;
			player_stats_proc->leaderboard_identifier = leaderboard_identifier;
			player_stats_proc->identifier = *identifier;
			player_stats_proc->update.number_of_stats = general_stat_count;
			player_stats_proc->update.stats = general_stats;
		}
	}

	stats_bundle->stat_count = stat_count;
	stats_bundle->stat_procedure_count = stat_procedure_count;
}

long network_leaderboard_calculate_clan_experience_delta(
	s_game_results const *game_results,
	long team_index)
{
	long experience_delta = 0;
	long clan_opponent_count = 0;
	e_network_game_hopper hopper = game_results->hopper_identifier;

	match_assert(THIS_FILE, 1713, game_results->teams[team_index].exists);
	match_assert(THIS_FILE, 1714, game_results->finalized);
	match_assert(THIS_FILE, 1715, hopper<k_maximum_hoppers);

	s_game_results_team_data const *team_data = &game_results->teams[team_index];
	long clan_skill_level = team_data->clan_skill_level;
	long clan_experience = team_data->clan_experience;
	long team_standing = team_data->standing;

	for (long opponent_team_index = 0; opponent_team_index < k_maximum_teams; opponent_team_index++)
	{
		if (opponent_team_index != team_index)
		{
			s_game_results_team_data const *opponent_team = &game_results->teams[opponent_team_index];
			long opponent_skill_level = opponent_team->clan_skill_level;
			long opponent_standing = opponent_team->standing;

			if (opponent_team->exists && opponent_skill_level != NONE)
			{
				experience_delta += network_leaderboard_calculate_experience_delta(
					team_standing,
					clan_skill_level,
					opponent_standing,
					opponent_skill_level);
				clan_opponent_count++;
			}
		}
	}

	if (clan_opponent_count > 0)
	{
		experience_delta /= clan_opponent_count;
	}

	match_assert(THIS_FILE, 1746, clan_experience>=0);

	if (experience_delta + clan_experience < 0)
	{
		experience_delta = -clan_experience;
	}
	if (experience_delta + clan_experience > k_maximum_player_experience)
	{
		experience_delta = k_maximum_player_experience - clan_experience;
	}

	match_assert(THIS_FILE, 1758, (clan_experience+experience_delta)>=0&&(clan_experience+experience_delta)<=k_maximum_player_experience);

	experience_delta = PIN(
		experience_delta,
		g_network_configuration.logic.leaderboard.minimum_experience_delta,
		g_network_configuration.logic.leaderboard.maximum_experience_delta);

	return experience_delta;
}

static long network_leaderboard_calculate_experience_delta(
	long player_standing,
	long player_skill_level,
	long opponent_standing,
	long opponent_skill_level)
{
	long experience_delta = 0;
	long skill_level_difference = player_skill_level - opponent_skill_level;
	long experience_delta_table_index = skill_level_difference + k_maximum_player_skill_level;
	short const *experience_delta_table = NULL;
	short const *experience_bonus_table = NULL;
	byte const *multiplayer_percentage_table = NULL;

	if (player_standing != NONE && (opponent_standing == NONE || player_standing < opponent_standing))
	{
		match_assert(THIS_FILE, 1668, experience_delta_table_index>=0&&experience_delta_table_index<NUMBEROF(g_network_configuration.logic.leaderboard.win_experience_delta));
		match_assert(THIS_FILE, 1669, player_skill_level>=0&&player_skill_level<NUMBEROF(g_network_configuration.logic.leaderboard.win_experience_bonus));
		match_assert(THIS_FILE, 1670, player_skill_level>=0&&player_skill_level<NUMBEROF(g_network_configuration.logic.leaderboard.win_multiplier_percentage));
		experience_delta_table = g_network_configuration.logic.leaderboard.win_experience_delta;
		experience_bonus_table = g_network_configuration.logic.leaderboard.win_experience_bonus;
		multiplayer_percentage_table = g_network_configuration.logic.leaderboard.win_multiplier_percentage;
	}
	else if (opponent_standing != NONE && (player_standing == NONE || opponent_standing < player_standing))
	{
		match_assert(THIS_FILE, 1679, experience_delta_table_index>=0&&experience_delta_table_index<NUMBEROF(g_network_configuration.logic.leaderboard.loss_experience_delta));
		match_assert(THIS_FILE, 1680, player_skill_level>=0&&player_skill_level<NUMBEROF(g_network_configuration.logic.leaderboard.loss_experience_bonus));
		match_assert(THIS_FILE, 1681, player_skill_level>=0&&player_skill_level<NUMBEROF(g_network_configuration.logic.leaderboard.loss_multiplier_percentage));
		experience_delta_table = g_network_configuration.logic.leaderboard.loss_experience_delta;
		experience_bonus_table = g_network_configuration.logic.leaderboard.loss_experience_bonus;
		multiplayer_percentage_table = g_network_configuration.logic.leaderboard.loss_multiplier_percentage;
	}

	if (experience_delta_table != NULL)
	{
		match_assert(THIS_FILE, 1665, experience_bonus_table!=NULL);
		match_assert(THIS_FILE, 1666, multiplayer_percentage_table!=NULL);
		byte multiplier_percentage = multiplayer_percentage_table[player_skill_level];
		experience_delta += (experience_delta_table[experience_delta_table_index] * multiplier_percentage) / 100;
		experience_delta += experience_bonus_table[player_skill_level];
	}

	return experience_delta;
}

long network_leaderboard_calculate_player_experience_delta(
	s_game_results const *game_results,
	long player_index)
{
	long player_standing;
	long experience_delta = 0;
	long opponent_count = 0;
	e_network_game_hopper hopper = game_results->hopper_identifier;

	match_assert(THIS_FILE, 1783, game_results->players[player_index].exists);
	match_assert(THIS_FILE, 1784, game_results->finalized);
	match_assert(THIS_FILE, 1785, hopper<k_maximum_hoppers);

	s_game_results_player_data const *player_result = &game_results->players[player_index];
	s_player_configuration const *player_configuration = &player_result->configuration;
	match_assert(THIS_FILE, 1790, player_configuration->hopper==hopper);

	long player_team_index = player_configuration->team_index;
	long player_skill_level = player_configuration->hopper_adjusted_skill_level;
	long player_experience = player_configuration->hopper_experience;

	if (game_results->team_game)
	{
		s_game_results_team_data const *team = &game_results->teams[player_team_index];
		match_assert(THIS_FILE, 1800, player_team_index>=0 && player_team_index<k_maximum_teams);
		match_assert(THIS_FILE, 1801, team->exists);
		player_standing = team->standing;
	}
	else
	{
		player_standing = player_result->standing;
	}

	for (long opponent_index = 0; opponent_index < k_maximum_players; opponent_index++)
	{
		s_game_results_player_data const *opponent_data = &game_results->players[opponent_index];
		if (opponent_data->configuration.hopper == hopper)
		{
			bool opponent_is_observer = opponent_data->configuration.team_index == NONE;
			long opponent_skill_level = opponent_data->configuration.hopper_adjusted_skill_level;

			if (opponent_data->exists &&
				!opponent_is_observer &&
				!player_identifier_is_guest(&opponent_data->identifier) &&
				opponent_skill_level != NONE)
			{
				s_player_configuration const *opponent_configuration = &opponent_data->configuration;
				long opponent_team_index = opponent_configuration->team_index;
				long opponent_standing = game_results->players[opponent_index].standing;

				if (game_results->team_game)
				{
					s_game_results_team_data const *opponent_team = &game_results->teams[opponent_team_index];
					match_assert(THIS_FILE, 1832, opponent_team_index>=0 && opponent_team_index<k_maximum_teams);
					match_assert(THIS_FILE, 1833, opponent_team->exists);
					opponent_standing = opponent_team->standing;
				}
				else
				{
					opponent_standing = opponent_data->standing;
				}

				if (opponent_index != player_index && opponent_team_index != player_team_index)
				{
					experience_delta += network_leaderboard_calculate_experience_delta(
						player_standing,
						player_skill_level,
						opponent_standing,
						opponent_skill_level);
					opponent_count++;
				}
			}
		}
	}

	if (opponent_count > 0)
	{
		experience_delta /= opponent_count;
	}

	match_assert(THIS_FILE, 1855, player_experience>=0);

	if (experience_delta + player_experience < 0)
	{
		experience_delta = -player_experience;
	}
	if (experience_delta + player_experience > k_maximum_player_experience)
	{
		experience_delta = k_maximum_player_experience - player_experience;
	}

	match_assert(THIS_FILE, 1867, (player_experience+experience_delta)>=0&&(player_experience+experience_delta)<=k_maximum_player_experience);

	experience_delta = PIN(
		experience_delta,
		g_network_configuration.logic.leaderboard.minimum_experience_delta,
		g_network_configuration.logic.leaderboard.maximum_experience_delta);

	return experience_delta;
}

long network_leaderboard_calculate_skill_level(
	long current_skill_level,
	long experience)
{
	long const *experience_threshold_table = g_network_configuration.logic.leaderboard.experience_threshold;
	match_assert(THIS_FILE, 1885, current_skill_level>=0&&current_skill_level<=k_maximum_player_skill_level);

	long player_skill_level;
	for (player_skill_level = 0; player_skill_level < k_maximum_player_skill_level; player_skill_level++)
	{
		match_assert(THIS_FILE, 1889, (player_skill_level+1)<NUMBEROF(g_network_configuration.logic.leaderboard.experience_threshold));
		match_assert(THIS_FILE, 1890, experience_threshold_table[player_skill_level]<experience_threshold_table[player_skill_level+1]);

		if (experience < experience_threshold_table[player_skill_level + 1])
		{
			if (player_skill_level == current_skill_level - 1)
			{
				long threshold_midpoint = (experience_threshold_table[player_skill_level + 1] + experience_threshold_table[player_skill_level]) / 2;
				match_assert(THIS_FILE, 1899, experience_threshold_table[player_skill_level+1]>experience_threshold_table[player_skill_level]);
				if (experience > threshold_midpoint)
				{
					player_skill_level = current_skill_level;
					match_assert(THIS_FILE, 1881, player_skill_level<=current_skill_level);
				}
			}
			break;
		}
	}

	match_assert(THIS_FILE, 1913, player_skill_level>=0&&player_skill_level<=k_maximum_player_skill_level);
	return player_skill_level;
}

void network_leaderboard_set_statistic(
	long cache_index,
	e_network_game_hopper hopper,
	e_leaderboard_statistic statistic,
	long value)
{
	if (value < g_network_leaderboard_statistic_definitions[statistic].min_value ||
		value > g_network_leaderboard_statistic_definitions[statistic].max_value)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:leaderboard: set stat given out of range value, cache index=%d, leaderboard=%d, stat=%d, value=%d",
			cache_index,
			hopper,
			statistic,
			value));
	}

	value = PIN(
		value,
		g_network_leaderboard_statistic_definitions[statistic].min_value,
		g_network_leaderboard_statistic_definitions[statistic].max_value);

	if (!network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].statistics[statistic].valid ||
		value != network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].statistics[statistic].value)
	{
		network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].statistics[statistic].value = value;
		network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].statistics[statistic].valid = true;

		NETWORK_EVENT(_network_event_level_message, (
			"session:leaderboard: set stat cache index=%d, leaderboard=%d, stat=%d, value=%d",
			cache_index,
			hopper,
			statistic,
			value));
	}
}

void network_leaderboard_increment_statistic(
	long cache_index,
	e_network_game_hopper hopper,
	e_leaderboard_statistic statistic,
	long increment)
{
	if (network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].statistics[statistic].valid)
	{
		if (increment != 0)
		{
			long value = increment + network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].statistics[statistic].value;
			value = PIN(
				value,
				g_network_leaderboard_statistic_definitions[statistic].min_value,
				g_network_leaderboard_statistic_definitions[statistic].max_value);
			network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].statistics[statistic].value = value;

			NETWORK_EVENT(_network_event_level_message, (
				"session:leaderboard: incremented stat cache index=%d, leaderboard=%d, stat=%d, increment=%d, value=%d",
				cache_index,
				hopper,
				statistic,
				increment,
				network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].statistics[statistic].value));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:leaderboard: incremented stat failed, attempting to increment non-valid stat, cache index=%d, leaderboard=%d, stat=%d",
			cache_index,
			hopper,
			statistic));
	}
}

void network_leaderboard_set_max_statistic(
	long cache_index,
	e_network_game_hopper hopper,
	e_leaderboard_statistic statistic,
	long value)
{
	if (value < g_network_leaderboard_statistic_definitions[statistic].min_value ||
		value > g_network_leaderboard_statistic_definitions[statistic].max_value)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:leaderboard: set max stat given out of range value, cache index=%d, leaderboard=%d, stat=%d, value=%d",
			cache_index,
			hopper,
			statistic,
			value));
	}

	if (network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].statistics[statistic].valid)
	{
		long pinned_value = PIN(
			value,
			g_network_leaderboard_statistic_definitions[statistic].min_value,
			g_network_leaderboard_statistic_definitions[statistic].max_value);

		if (pinned_value > network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].statistics[statistic].value)
		{
			network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].statistics[statistic].value = pinned_value;

			NETWORK_EVENT(_network_event_level_message, (
				"session:leaderboard: set max stat cache index=%d, leaderboard=%d, stat=%d, value=%d, max=%d",
				cache_index,
				hopper,
				statistic,
				value,
				network_leaderboard_globals.player_statistics[cache_index].hopper_statistics[hopper].statistics[statistic].value));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:leaderboard: set max stat failed, attempting to increment non-valid stat, cache index=%d, leaderboard=%d, stat=%d",
			cache_index,
			hopper,
			statistic));
	}
}

void network_leaderboard_update_statistics()
{
	if (online_connection_established())
	{
		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[user_index];
			bool invalidate = false;
			s_player_identifier player_identifier;
			e_controller_index controller_index;
			s_player_configuration player_configuration;
			unsigned long player_properties_flags;

			if (network_session_interface_get_local_user_identifier(user_index, &player_identifier) &&
				network_session_interface_get_local_user_properties(user_index, &controller_index, &player_configuration, &player_properties_flags))
			{
				if (!user_interface_controller_xbox_live_is_guest_account(controller_index) &&
					!player_identifier_is_guest(&player_identifier) &&
					!player_identifier_is_fake(&player_identifier))
				{
					bool clan_valid = clan_identifier_is_valid(&player_configuration.clan);

					if (csmemcmp(&player_statistics->player_identifier, &player_identifier, sizeof(player_identifier)) != 0 ||
						csmemcmp(&player_statistics->clan_identifier, &player_configuration.clan, sizeof(player_configuration.clan)) != 0)
					{
						player_statistics->player_identifier = player_identifier;
						player_statistics->clan_identifier = player_configuration.clan;
						for (unsigned long hopper_index = 0; hopper_index < k_maximum_hoppers; hopper_index++)
						{
							player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_invalid;
						}
					}

					for (unsigned long hopper_index = 0; hopper_index < k_maximum_hoppers; hopper_index++)
					{
						c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration((e_network_game_hopper)hopper_index);
						if (hopper_configuration != NULL)
						{
							if (!hopper_configuration->is_clan_based() || clan_valid)
							{
								if (player_statistics->hopper_statistics[hopper_index].state == _network_leaderboard_statistic_state_invalid)
								{
									player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_unloaded;
								}
							}
						}
						else
						{
							player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_invalid;
						}
					}
				}
				else
				{
					invalidate = true;
				}
			}
			else
			{
				invalidate = true;
			}

			if (invalidate)
			{
				for (unsigned long hopper_index = 0; hopper_index < k_maximum_hoppers; hopper_index++)
				{
					player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_invalid;
				}
			}
		}

		long query_interval;
		if (game_in_progress() && !game_is_ui_shell())
		{
			query_interval = k_leaderboard_query_backoff_interval_msec;
		}
		else if (network_leaderboard_globals.query_failure_count > k_leaderboard_query_backoff_threshold)
		{
			query_interval = k_leaderboard_query_backoff_interval_msec;
		}
		else
		{
			query_interval = k_leaderboard_query_interval_msec;
		}

		if (network_leaderboard_globals.query_state == _network_leaderboard_query_state_idle)
		{
			if (multiplayer_game_hopper_file_ready() &&
				(network_leaderboard_globals.query_timestamp == 0 || network_time_since(network_leaderboard_globals.query_timestamp) > query_interval))
			{
				long stat_spec_count = 0;
				long stat_count = 0;
				unsigned long current_network_time = network_time_get();
				long const max_cache_count = k_maximum_cached_players;

				for (long cache_index = 0; cache_index < max_cache_count; cache_index++)
				{
					s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[cache_index];
					long user_spec_count = 0;

					for (long hopper = 0; hopper < k_maximum_hoppers && user_spec_count < k_leaderboard_query_max_specs_per_user; hopper++)
					{
						bool should_query = false;

						match_assert(THIS_FILE, 2135, player_statistics->hopper_statistics[hopper].state!=_network_leaderboard_statistic_state_load_in_progress);
						match_assert(THIS_FILE, 2136, player_statistics->hopper_statistics[hopper].state!=_network_leaderboard_statistic_state_refresh_in_progress);

						if (player_statistics->hopper_statistics[hopper].state == _network_leaderboard_statistic_state_unloaded)
						{
							should_query = true;
						}

						if (player_statistics->hopper_statistics[hopper].state == _network_leaderboard_statistic_state_stale &&
							network_time_difference_msec(player_statistics->hopper_statistics[hopper].refresh_timestamp, current_network_time) >= g_network_configuration.logic.leaderboard.stats_refresh_interval_msec)
						{
							should_query = true;
						}

						if (should_query)
						{
							c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration((e_network_game_hopper)hopper);
							if (hopper_configuration != NULL)
							{
								bool add_stat_spec = false;
								s_player_identifier identifier;

								if (hopper_configuration->is_clan_based())
								{
									identifier = *(s_player_identifier *)&player_statistics->clan_identifier;
									add_stat_spec = true;

									for (long existing_index = 0; existing_index < stat_spec_count; existing_index++)
									{
										s_online_stat_spec *existing_spec = &network_leaderboard_globals.query_stat_specs[existing_index];
										if (csmemcmp(&existing_spec->identifier, &identifier, sizeof(identifier)) == 0 &&
											existing_spec->leaderboard_identifier.value == hopper_configuration->get_leaderboard_identifier().value)
										{
											add_stat_spec = false;
											break;
										}
									}
								}
								else
								{
									identifier = player_statistics->player_identifier;
									add_stat_spec = true;
								}

								if (add_stat_spec)
								{
									s_online_stat_spec *stat_spec = &network_leaderboard_globals.query_stat_specs[stat_spec_count];
									match_assert(THIS_FILE, 2190, stat_spec_count<NUMBEROF(network_leaderboard_globals.query_stat_specs));
									stat_spec->identifier = identifier;
									stat_spec->leaderboard_identifier = hopper_configuration->get_leaderboard_identifier();
									stat_spec->stats = &network_leaderboard_globals.query_stats[stat_count];
									stat_spec->number_of_stats = k_leaderboard_statistic_count;
									stat_spec_count++;

									for (long stat_index = 0; stat_index < k_leaderboard_statistic_count; stat_index++)
									{
										s_online_stat *stat = &network_leaderboard_globals.query_stats[stat_count];
										match_assert(THIS_FILE, 2201, stat_count<NUMBEROF(network_leaderboard_globals.query_stats));
										stat->identifier = (e_leaderboard_statistic)stat_index;
										stat->type = _online_stat_type_long;
										stat_count++;
									}

									user_spec_count++;
									if (player_statistics->hopper_statistics[hopper].state == _network_leaderboard_statistic_state_unloaded)
									{
										player_statistics->hopper_statistics[hopper].state = _network_leaderboard_statistic_state_load_in_progress;
									}
									else
									{
										match_assert(THIS_FILE, 2215, player_statistics->hopper_statistics[hopper].state==_network_leaderboard_statistic_state_stale);
										player_statistics->hopper_statistics[hopper].state = _network_leaderboard_statistic_state_refresh_in_progress;
									}
								}
							}
						}
					}
				}

				long remaining_stat_spec_count = k_leaderboard_download_max_stat_specs - stat_spec_count;
				long remaining_stat_count = k_leaderboard_download_max_stat_count - stat_count;

				if (remaining_stat_spec_count > 0 && remaining_stat_count > 0)
				{
					long player_cache_spec_count = 0;
					long player_cache_stat_count = 0;
					long string_count = 0;

					player_configuration_cache_add_download_requests(
						remaining_stat_spec_count,
						&network_leaderboard_globals.query_stat_specs[stat_spec_count],
						remaining_stat_count,
						&network_leaderboard_globals.query_stats[stat_count],
						k_leaderboard_max_string_count,
						network_leaderboard_globals.query_strings,
						&player_cache_spec_count,
						&player_cache_stat_count,
						&string_count);

					stat_spec_count += player_cache_spec_count;
					stat_count += player_cache_stat_count;

					match_assert(THIS_FILE, 2248, stat_spec_count<=k_leaderboard_download_max_stat_specs);
					match_assert(THIS_FILE, 2249, stat_count<=k_leaderboard_download_max_stat_count);
					match_assert(THIS_FILE, 2250, string_count<=k_leaderboard_max_string_count);
				}

				if (stat_spec_count > 0 && stat_count > 0)
				{
					long task_index = online_statsblock_retrieve(
						network_leaderboard_globals.query_stat_specs,
						(word)stat_spec_count);
					network_leaderboard_globals.query_timestamp = network_time_get();

					if (task_index != NONE)
					{
						network_leaderboard_globals.query_task_index = task_index;
						network_leaderboard_globals.query_stat_spec_count = stat_spec_count;
						network_leaderboard_globals.query_stat_count = stat_count;
						network_leaderboard_globals.query_state = _network_leaderboard_query_state_in_progress;
					}
					else
					{
						for (long cache_index = 0; cache_index < max_cache_count; cache_index++)
						{
							s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[cache_index];
							for (long hopper_index = 0; hopper_index < k_maximum_hoppers; hopper_index++)
							{
								if (player_statistics->hopper_statistics[hopper_index].state == _network_leaderboard_statistic_state_load_in_progress)
								{
									player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_unloaded;
								}
								if (player_statistics->hopper_statistics[hopper_index].state == _network_leaderboard_statistic_state_refresh_in_progress)
								{
									player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_stale;
								}
							}
						}
						network_leaderboard_globals.query_failure_count++;
					}
				}
			}
		}

		if (network_leaderboard_globals.query_state == _network_leaderboard_query_state_in_progress)
		{
			e_online_task_status status = online_task_get_status(network_leaderboard_globals.query_task_index);
			match_assert(THIS_FILE, 2298, network_leaderboard_globals.query_task_index!=NONE);

			switch (status)
			{
			case _online_task_in_progress:
			case _online_task_partial_results_available:
				break;
			case _online_task_complete_success:
			{
				bool failed = false;

				if (online_statsblock_retrieved(
					network_leaderboard_globals.query_task_index,
					network_leaderboard_globals.query_stat_specs,
					(word)network_leaderboard_globals.query_stat_spec_count,
					(byte *)network_leaderboard_globals.query_strings,
					sizeof(network_leaderboard_globals.query_strings)))
				{
					for (long cache_index = 0; cache_index < k_maximum_cached_players; cache_index++)
					{
						s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[cache_index];
						for (long hopper_index = 0; hopper_index < k_maximum_hoppers; hopper_index++)
						{
							if (player_statistics->hopper_statistics[hopper_index].state == _network_leaderboard_statistic_state_load_in_progress ||
								player_statistics->hopper_statistics[hopper_index].state == _network_leaderboard_statistic_state_refresh_in_progress)
							{
								c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration((e_network_game_hopper)hopper_index);
								if (hopper_configuration != NULL)
								{
									long applied_count = 0;

									for (long spec_index = 0; spec_index < network_leaderboard_globals.query_stat_spec_count; spec_index++)
									{
										s_online_stat_spec *stat_spec = &network_leaderboard_globals.query_stat_specs[spec_index];
										s_player_identifier const *identifier = hopper_configuration->is_clan_based()
											? (s_player_identifier const *)&player_statistics->clan_identifier
											: &player_statistics->player_identifier;

										if (csmemcmp(identifier, &stat_spec->identifier, sizeof(stat_spec->identifier)) == 0 &&
											stat_spec->leaderboard_identifier.value == hopper_configuration->get_leaderboard_identifier().value)
										{
											match_assert(THIS_FILE, 2352, stat_spec->number_of_stats==k_leaderboard_statistic_count);

											for (unsigned long stat_index = 0; stat_index < stat_spec->number_of_stats; stat_index++)
											{
												s_online_stat *stat = &stat_spec->stats[stat_index];
												long value;

												if (stat->type == _online_stat_type_none)
												{
													value = 0;
												}
												else
												{
													match_assert(THIS_FILE, 2369, stat->type==_online_stat_type_long);
													match_assert(THIS_FILE, 2370, stat->identifier==stat_index);
													value = stat->long_value;
												}

												e_network_game_hopper stat_hopper;
												if (leaderboard_identifier_to_hopper(stat_spec->leaderboard_identifier, &stat_hopper))
												{
													network_leaderboard_set_statistic(cache_index, stat_hopper, (e_leaderboard_statistic)stat->identifier, value);
												}
												applied_count++;
											}
										}
									}

									if (applied_count == k_leaderboard_statistic_count)
									{
										player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_ready;
										NETWORK_EVENT(_network_event_level_message, (
											"session:leaderboard: applied all stats, setting cache index=%d hopper=%d to loaded",
											cache_index,
											hopper_index));
									}
									else
									{
										if (player_statistics->hopper_statistics[hopper_index].state == _network_leaderboard_statistic_state_load_in_progress)
										{
											player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_unloaded;
											NETWORK_EVENT(_network_event_level_warning, (
												"session:leaderboard: failed to load all stats cache index=%d hopper=%d (expected=%d/actual=%d)",
												cache_index,
												hopper_index,
												k_leaderboard_statistic_count,
												applied_count));
										}
										else if (player_statistics->hopper_statistics[hopper_index].state == _network_leaderboard_statistic_state_refresh_in_progress)
										{
											player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_stale;
											NETWORK_EVENT(_network_event_level_warning, (
												"session:leaderboard: failed to refresh all stats cache index=%d hopper=%d (expected=%d/actual=%d)",
												cache_index,
												hopper_index,
												k_leaderboard_statistic_count,
												applied_count));
										}
										failed = true;
									}
								}
								else
								{
									player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_unloaded;
								}
							}
						}
					}

					player_configuration_cache_process_downloaded_stats(
						network_leaderboard_globals.query_stat_spec_count,
						network_leaderboard_globals.query_stat_specs);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("session:leaderboard: failed to retrieve stats bundle"));

					for (long cache_index = 0; cache_index < k_maximum_cached_players; cache_index++)
					{
						s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[cache_index];
						for (unsigned long hopper_index = 0; hopper_index < k_maximum_hoppers; hopper_index++)
						{
							if (player_statistics->hopper_statistics[hopper_index].state == _network_leaderboard_statistic_state_load_in_progress)
							{
								player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_unloaded;
							}
							if (player_statistics->hopper_statistics[hopper_index].state == _network_leaderboard_statistic_state_refresh_in_progress)
							{
								player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_stale;
							}
						}
					}
					failed = true;
				}

				online_task_dispose(network_leaderboard_globals.query_task_index);
				network_leaderboard_globals.query_task_index = NONE;
				network_leaderboard_globals.query_state = _network_leaderboard_query_state_idle;
				network_leaderboard_globals.query_timestamp = network_time_get();

				if (failed)
				{
					network_leaderboard_globals.query_failure_count++;
				}
				else
				{
					network_leaderboard_globals.query_failure_count = 0;
				}
				break;
			}
			default:
			{
				NETWORK_EVENT(_network_event_level_error, ("session:leaderboard: unexpected query status= %d, query stopped", status));

				for (long cache_index = 0; cache_index < k_maximum_cached_players; cache_index++)
				{
					s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[cache_index];
					for (unsigned long hopper_index = 0; hopper_index < k_maximum_hoppers; hopper_index++)
					{
						if (player_statistics->hopper_statistics[hopper_index].state == _network_leaderboard_statistic_state_load_in_progress)
						{
							player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_unloaded;
						}
						else if (player_statistics->hopper_statistics[hopper_index].state == _network_leaderboard_statistic_state_refresh_in_progress)
						{
							player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_stale;
						}
					}
				}

				network_leaderboard_globals.query_state = _network_leaderboard_query_state_idle;
				online_task_dispose(network_leaderboard_globals.query_task_index);
				network_leaderboard_globals.query_task_index = NONE;
				network_leaderboard_globals.query_timestamp = network_time_get();
				network_leaderboard_globals.query_failure_count++;
				break;
			}
			}
		}

		if (network_leaderboard_globals.upload_state == _network_leaderboard_upload_state_idle)
		{
			if (network_leaderboard_globals.upload_timestamp == 0 ||
				network_time_since(network_leaderboard_globals.upload_timestamp) > k_leaderboard_upload_interval_msec)
			{
				long stat_spec_count = 0;
				long stat_count = 0;
				long string_count = 0;

				player_configuration_cache_add_upload_requests(
					k_leaderboard_upload_max_stat_specs,
					network_leaderboard_globals.upload_stat_specs,
					k_leaderboard_upload_max_stat_count,
					network_leaderboard_globals.upload_stats,
					k_leaderboard_max_string_count,
					network_leaderboard_globals.upload_strings,
					&stat_spec_count,
					&stat_count,
					&string_count);

				match_assert(THIS_FILE, 2531, stat_spec_count<=k_leaderboard_upload_max_stat_specs);
				match_assert(THIS_FILE, 2532, stat_count<=k_leaderboard_upload_max_stat_count);
				match_assert(THIS_FILE, 2533, string_count<=k_leaderboard_max_string_count);

				if (stat_spec_count > 0 && stat_count > 0)
				{
					long task_index = online_statsblock_set(
						network_leaderboard_globals.upload_stat_specs,
						(word)stat_spec_count);
					network_leaderboard_globals.upload_timestamp = network_time_get();

					if (task_index != NONE)
					{
						network_leaderboard_globals.upload_task_index = task_index;
						network_leaderboard_globals.upload_stat_spec_count = stat_spec_count;
						network_leaderboard_globals.upload_stat_count = stat_count;
						network_leaderboard_globals.upload_state = _network_leaderboard_upload_state_in_progress;
					}
				}
			}
		}

		if (network_leaderboard_globals.upload_state == _network_leaderboard_upload_state_in_progress)
		{
			e_online_task_status status = online_task_get_status(network_leaderboard_globals.upload_task_index);
			match_assert(THIS_FILE, 2555, network_leaderboard_globals.upload_task_index!=NONE);

			switch (status)
			{
			case _online_task_in_progress:
			case _online_task_partial_results_available:
				break;
			case _online_task_complete_success:
			{
				NETWORK_EVENT(_network_event_level_message, ("session:leaderboard: user statistic upload completed"));

				if (online_statsblock_set_complete(
					network_leaderboard_globals.upload_task_index,
					network_leaderboard_globals.upload_stat_specs))
				{
					player_configuration_cache_process_uploaded_stats(
						network_leaderboard_globals.upload_stat_spec_count,
						network_leaderboard_globals.upload_stat_specs);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("session:leaderboard: failed to upload stats bundle"));
				}

				online_task_dispose(network_leaderboard_globals.upload_task_index);
				network_leaderboard_globals.upload_task_index = NONE;
				network_leaderboard_globals.upload_state = _network_leaderboard_upload_state_idle;
				network_leaderboard_globals.upload_timestamp = network_time_get();
				break;
			}
			default:
			{
				NETWORK_EVENT(_network_event_level_error, ("session:leaderboard: unexpected upload status=%d, query stopped", status));

				online_task_dispose(network_leaderboard_globals.upload_task_index);
				network_leaderboard_globals.upload_state = _network_leaderboard_upload_state_idle;
				network_leaderboard_globals.upload_task_index = NONE;
				network_leaderboard_globals.upload_timestamp = network_time_get();
				break;
			}
			}
		}
	}
	else
	{
		for (long cache_index = 0; cache_index < k_maximum_cached_players; cache_index++)
		{
			s_network_leaderboard_player_statistics *player_statistics = &network_leaderboard_globals.player_statistics[cache_index];
			for (unsigned long hopper_index = 0; hopper_index < k_maximum_hoppers; hopper_index++)
			{
				player_statistics->hopper_statistics[hopper_index].state = _network_leaderboard_statistic_state_invalid;
			}
		}

		if (network_leaderboard_globals.query_state == _network_leaderboard_query_state_in_progress)
		{
			online_task_dispose(network_leaderboard_globals.query_task_index);
			network_leaderboard_globals.query_state = _network_leaderboard_query_state_idle;
		}

		if (network_leaderboard_globals.upload_state == _network_leaderboard_upload_state_in_progress)
		{
			online_task_dispose(network_leaderboard_globals.upload_task_index);
			network_leaderboard_globals.upload_state = _network_leaderboard_upload_state_idle;
		}

		network_leaderboard_globals.query_timestamp = 0;
		network_leaderboard_globals.upload_timestamp = 0;
	}
}

void network_leaderboard_update_arbitration()
{
	if (online_connection_established())
	{
		bool check_task = false;

		if (network_leaderboard_globals.arbitration_state == _network_leaderboard_arbitration_state_registered &&
			network_leaderboard_globals.arbitration_aborted)
		{
			network_leaderboard_complete_arbitration(NULL);
		}

		if (network_leaderboard_globals.arbitration_state == _network_leaderboard_arbitration_state_report_in_progress ||
			network_leaderboard_globals.arbitration_state == _network_leaderboard_arbitration_state_registration_in_progress)
		{
			check_task = true;
		}

		if (network_leaderboard_globals.arbitration_state == _network_leaderboard_arbitration_state_test_report_in_progress ||
			network_leaderboard_globals.arbitration_state == _network_leaderboard_arbitration_state_test_registration_in_progress)
		{
			check_task = true;
		}

		if (network_leaderboard_globals.arbitration_state == _network_leaderboard_arbitration_state_registration_in_progress &&
			network_globals.matchmaking_fail_arbitration)
		{
			network_leaderboard_cancel_arbitration(_network_leaderboard_arbitration_result_registration_failed);
			check_task = false;
		}

		if (check_task)
		{
			e_online_task_status status = online_task_get_status(network_leaderboard_globals.arbitration_task_index);
			match_assert(THIS_FILE, 2681, network_leaderboard_globals.arbitration_task_index!=NONE);

			switch (status)
			{
			case _online_task_in_progress:
			case _online_task_partial_results_available:
				break;
			case _online_task_complete_success:
			{
				switch (network_leaderboard_globals.arbitration_state)
				{
				case _network_leaderboard_arbitration_state_registration_in_progress:
				{
					NETWORK_EVENT(_network_event_level_message, ("session:leaderboard: arbitration registration completed successfully"));
					network_leaderboard_globals.arbitration_state = _network_leaderboard_arbitration_state_registered;
					network_leaderboard_globals.arbitration_last_extension_timestamp = network_time_get();
					break;
				}
				case _network_leaderboard_arbitration_state_report_in_progress:
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:leaderboard: arbitration reporting completed successfully, game instance=%016I64x",
						network_leaderboard_globals.arbitration_game_instance));
					network_leaderboard_globals.arbitration_state = _network_leaderboard_arbitration_state_none;
					network_leaderboard_globals.last_arbitration_result = _network_leaderboard_arbitration_result_success;
					break;
				}
				case _network_leaderboard_arbitration_state_test_registration_in_progress:
				{
					NETWORK_EVENT(_network_event_level_message, ("session:leaderboard: test arbitration registration completed successfully"));
					network_leaderboard_globals.arbitration_state = _network_leaderboard_arbitration_state_test_registered;
					break;
				}
				case _network_leaderboard_arbitration_state_test_report_in_progress:
				{
					NETWORK_EVENT(_network_event_level_message, ("session:leaderboard: test arbitration reporting completed successfully"));
					network_leaderboard_globals.arbitration_state = _network_leaderboard_arbitration_state_none;
					network_leaderboard_globals.last_arbitration_result = _network_leaderboard_arbitration_result_success;
					break;
				}
				}

				online_task_dispose(network_leaderboard_globals.arbitration_task_index);
				network_leaderboard_globals.arbitration_task_index = NONE;
				break;
			}
			default:
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:leaderboard: arbitration task failed when in state %s with task status=%d",
					k_arbitration_state_names[network_leaderboard_globals.arbitration_state],
					status));

				online_task_dispose(network_leaderboard_globals.arbitration_task_index);
				network_leaderboard_globals.arbitration_task_index = NONE;

				switch (network_leaderboard_globals.arbitration_state)
				{
				case _network_leaderboard_arbitration_state_registration_in_progress:
				case _network_leaderboard_arbitration_state_test_registration_in_progress:
					network_leaderboard_cancel_arbitration(_network_leaderboard_arbitration_result_registration_failed);
					break;
				case _network_leaderboard_arbitration_state_report_in_progress:
				case _network_leaderboard_arbitration_state_test_report_in_progress:
					network_leaderboard_cancel_arbitration(_network_leaderboard_arbitration_result_report_failed);
					break;
				}
				break;
			}
			}
		}

		if (network_leaderboard_globals.arbitration_state == _network_leaderboard_arbitration_state_registered)
		{
			if (network_leaderboard_globals.arbitration_extension_task_index == NONE)
			{
				long extension_interval = (g_network_configuration.logic.leaderboard.arbitration_duration_seconds * 1000) / 3;
				if (network_time_since(network_leaderboard_globals.arbitration_last_extension_timestamp) >= extension_interval)
				{
					long task_index = online_arbitration_extend(
						&network_leaderboard_globals.arbitration_session_id,
						&network_leaderboard_globals.arbitration_round_id,
						g_network_configuration.logic.leaderboard.arbitration_duration_seconds);
					if (task_index != NONE)
					{
						network_leaderboard_globals.arbitration_extension_task_index = task_index;
						NETWORK_EVENT(_network_event_level_message, ("session:leaderboard: arbitration extension requested successfully"));
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, ("session:leaderboard: online_arbitration_extend() failed"));
					}
				}
			}
			else
			{
				e_online_task_status status = online_task_get_status(network_leaderboard_globals.arbitration_extension_task_index);
				switch (status)
				{
				case _online_task_in_progress:
				case _online_task_partial_results_available:
					break;
				case _online_task_complete_success:
				{
					NETWORK_EVENT(_network_event_level_message, ("session:leaderboard: arbitration extension completed successfully"));
					network_leaderboard_globals.arbitration_last_extension_timestamp = network_time_get();
					online_task_dispose(network_leaderboard_globals.arbitration_extension_task_index);
					network_leaderboard_globals.arbitration_extension_task_index = NONE;
					break;
				}
				default:
				{
					if (status != _online_task_complete_failure ||
						!online_arbitration_extend_is_failure_ignorable(network_leaderboard_globals.arbitration_extension_task_index))
					{
						NETWORK_EVENT(_network_event_level_error, (
							"session:leaderboard: arbitration round extension failed with task status=%d, canceling arbitration",
							status));
						network_leaderboard_cancel_arbitration(_network_leaderboard_arbitration_result_extension_failed);
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, ("session:leaderboard: arbitration round extension failed but failure is ignorable"));
					}

					network_leaderboard_globals.arbitration_last_extension_timestamp = network_time_get();
					online_task_dispose(network_leaderboard_globals.arbitration_extension_task_index);
					network_leaderboard_globals.arbitration_extension_task_index = NONE;
					break;
				}
				}
			}
		}

		if (network_leaderboard_globals.arbitration_state == _network_leaderboard_arbitration_state_test_registered)
		{
			network_leaderboard_complete_test_arbitration();
		}
	}
}

bool leaderboard_identifier_to_hopper(
	s_leaderboard_identifier leaderboard_identifier,
	e_network_game_hopper *out_hopper)
{
	bool found = false;

	for (long hopper_index = 0; hopper_index < k_maximum_hoppers && !found; hopper_index++)
	{
		c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration((e_network_game_hopper)hopper_index);
		if (hopper_configuration != NULL &&
			hopper_configuration->get_leaderboard_identifier().value == leaderboard_identifier.value)
		{
			*out_hopper = (e_network_game_hopper)hopper_index;
			found = true;
		}
	}

	return found;
}
