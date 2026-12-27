/* Looks for squads that can be joined, on the local network or with the locator service, and tells others about our own. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "math/random_math.h"
#include "memory/bitstream.h"
#include "networking/locator/network_locator_aggregator.h"
#include "networking/logic/network_broadcast_search.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_search.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/online/online_strings.h"
#include "networking/transport/transport_qos.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\logic\\network_search.cpp"

enum
{
	k_transport_qos_reply_block_maximum_size = 1020,
	k_network_search_maximum_pending_qos_count = 24,
	k_network_search_minimum_interval_msec = 10000,
	k_network_search_locator_update_interval_msec = 1000,
	k_network_search_qos_update_interval_msec = 1000,

	/* what may be copied from the reply of a host: not its description */
	k_network_search_game_string_flags =
		FLAG(_network_squad_status_string_first_map_name_bit)
		| FLAG(_network_squad_status_string_first_variant_name_bit)
		| FLAG(_network_squad_status_string_second_map_name_bit)
		| FLAG(_network_squad_status_string_second_variant_name_bit)
};

/* ---------- types */

struct s_network_search_qos_status
{
	bool in_progress;
	bool complete;
	long qos_index;
	s_transport_qos_target target;
};

struct s_network_search_globals
{
	long reference_count;
	bool xbox_live;
	long maximum_sessions;
	long last_search_maximum_sessions;
	unsigned long last_search_timestamp;
	bool last_search_criteria_valid;
	s_network_search_criteria last_search_criteria;
	long available_sessions_count;
	long allocated_sessions_count;
	s_available_session *available_sessions;
	s_network_search_qos_status *qos_status;
	long qos_pending_count;
	long update_number;
	unsigned long last_locator_update_timestamp;
	unsigned long last_qos_update_timestamp;
	s_transport_secure_identifier advertised_session_id;
	bool session_advertised;
};

/* ---------- prototypes */

/* networking/locator/network_locator_advertisement.cpp; the names are ours */
void network_locator_advertisement_update(s_network_squad_status_data const *status_data, wchar_t const *server_name);
void network_locator_advertisement_stop(void);

static bool network_search_begin(s_network_search_criteria const *criteria);
static void network_search_allocate();
static void network_search_free();
static bool network_search_session_valid(s_available_session *session);
static bool network_search_sessions_equal(s_available_session const *session1, s_available_session const *session2);
static void network_search_remove_duplicates(long original_sessions_count);
static void network_search_censor_strings(s_available_session *session);

/* ---------- globals */

static s_network_search_globals g_network_search_globals;
static c_network_locator_aggregator g_network_search_aggregator;

/* ---------- public code */

bool network_search_initialize()
{
	csmemset(&g_network_search_globals, 0, sizeof(g_network_search_globals));
	g_network_search_aggregator.initialize();
	return true;
}

void network_search_dispose()
{
	network_search_end();
	network_search_free();
	g_network_search_aggregator.dispose();
}

static bool network_search_copy_game_details(
	s_network_squad_status_data const *source,
	s_network_squad_status_data *destination)
{
	destination->strings_checked &= ~k_network_search_game_string_flags;
	destination->strings_checked |= source->strings_checked & k_network_search_game_string_flags;
	destination->games_included = source->games_included;
	csmemcpy(destination->games, source->games, sizeof(destination->games));
	destination->game_timer_type = source->game_timer_type;
	destination->game_timer_seconds = source->game_timer_seconds;
	destination->player_count = source->player_count;
	csmemcpy(destination->player_identifiers, source->player_identifiers, sizeof(destination->player_identifiers));
	csmemcpy(destination->player_names, source->player_names, sizeof(destination->player_names));
	csmemcpy(destination->player_scores, source->player_scores, sizeof(destination->player_scores));
	csmemcpy(destination->player_teams, source->player_teams, sizeof(destination->player_teams));
	csmemcpy(destination->player_appearances, source->player_appearances, sizeof(destination->player_appearances));
	destination->valid_team_mask = source->valid_team_mask;
	csmemcpy(destination->team_scores, source->team_scores, sizeof(destination->team_scores));

	return true;
}

void network_search_clear_qos_reply()
{
	transport_qos_listener_set_reply_block(&g_network_search_globals.advertised_session_id, false, 0, NULL);
}

void network_search_set_qos_reply(
	s_network_squad_status_data const *game_status)
{
	byte encoded_data[k_transport_qos_reply_block_maximum_size];
	c_bitstream packet(encoded_data, sizeof(encoded_data));
	long encoded_length_bytes;

	packet.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
	squad_status_encode(&packet, game_status, true);
	encoded_length_bytes = (packet.get_space_used_in_bits() + 7) / 8;
	match_assert(THIS_FILE, 158, encoded_length_bytes <= k_transport_qos_reply_block_maximum_size);
	packet.finish_writing(NULL);

	transport_qos_listener_set_reply_block(&g_network_search_globals.advertised_session_id, true, encoded_length_bytes, encoded_data);
}

void network_search_check_strings(
	s_network_squad_status_data *game_status)
{
	match_assert(THIS_FILE, 168, game_status!=NULL);
	match_assert(THIS_FILE, 172, game_status->games_included<=k_network_maximum_games_described);

	bool acceptable = false;
	game_status->strings_checked = 0;

	if (online_string_verify(game_status->session_description, &acceptable))
	{
		SET_FLAG(game_status->strings_checked, _network_squad_status_string_session_description_bit, acceptable);
	}

	if (game_status->games_included > 0)
	{
		if (game_status->games[0].map_id == NONE)
		{
			acceptable = false;
			if (online_string_verify(game_status->games[0].custom_map_id.map_name, &acceptable))
			{
				SET_FLAG(game_status->strings_checked, _network_squad_status_string_first_map_name_bit, acceptable);
			}
		}
		else
		{
			SET_FLAG(game_status->strings_checked, _network_squad_status_string_first_map_name_bit, true);
		}

		if (!TEST_BIT(game_status->games[0].variant.flags, _game_variant_built_in_bit))
		{
			acceptable = false;
			if (online_string_verify(game_status->games[0].variant.name, &acceptable))
			{
				SET_FLAG(game_status->strings_checked, _network_squad_status_string_first_variant_name_bit, acceptable);
			}
		}
		else
		{
			SET_FLAG(game_status->strings_checked, _network_squad_status_string_first_variant_name_bit, true);
		}
	}

	if (game_status->games_included > 1)
	{
		if (game_status->games[1].map_id == NONE)
		{
			acceptable = false;
			if (online_string_verify(game_status->games[1].custom_map_id.map_name, &acceptable))
			{
				SET_FLAG(game_status->strings_checked, _network_squad_status_string_second_map_name_bit, acceptable);
			}
		}
		else
		{
			SET_FLAG(game_status->strings_checked, _network_squad_status_string_second_map_name_bit, true);
		}

		if (!TEST_BIT(game_status->games[1].variant.flags, _game_variant_built_in_bit))
		{
			acceptable = false;
			if (online_string_verify(game_status->games[1].variant.name, &acceptable))
			{
				SET_FLAG(game_status->strings_checked, _network_squad_status_string_second_variant_name_bit, acceptable);
			}
		}
		else
		{
			SET_FLAG(game_status->strings_checked, _network_squad_status_string_second_variant_name_bit, true);
		}
	}
}

void network_search_update_advertisement()
{
	unsigned long current_time = network_time_get();

	if (network_life_cycle_in_live_advertisable_session(NULL))
	{
		bool update_locator;
		bool update_qos;

		if (!g_network_search_globals.session_advertised)
		{
			update_locator = true;
			update_qos = true;
		}
		else
		{
			update_locator = network_time_difference_msec(g_network_search_globals.last_locator_update_timestamp, current_time) > k_network_search_locator_update_interval_msec;
			update_qos = network_time_difference_msec(g_network_search_globals.last_qos_update_timestamp, current_time) > k_network_search_qos_update_interval_msec;
		}

		if (update_locator || update_qos)
		{
			s_network_squad_status_data game_status;

			if (network_squad_session_build_status(&game_status))
			{
				network_search_check_strings(&game_status);

				if (update_locator)
				{
					network_locator_advertisement_update(&game_status, network_squad_session_get_server_name());
					g_network_search_globals.last_locator_update_timestamp = current_time;
					if (!g_network_search_globals.session_advertised)
					{
						g_network_search_globals.session_advertised = true;
						g_network_search_globals.advertised_session_id = game_status.session_id;
					}
				}

				if (update_qos)
				{
					network_search_set_qos_reply(&game_status);
					g_network_search_globals.last_qos_update_timestamp = current_time;
				}
			}
		}
	}
	else if (g_network_search_globals.session_advertised)
	{
		network_locator_advertisement_stop();
		network_search_clear_qos_reply();
		g_network_search_globals.session_advertised = false;
		csmemset(&g_network_search_globals.advertised_session_id, 0, sizeof(g_network_search_globals.advertised_session_id));
	}
}

void network_search_stop_qos()
{
	for (long session_index = 0; session_index < g_network_search_globals.available_sessions_count; session_index++)
	{
		s_network_search_qos_status *qos_status = &g_network_search_globals.qos_status[session_index];

		if (qos_status->in_progress && !qos_status->complete)
		{
			transport_qos_delete(qos_status->qos_index);
			qos_status->qos_index = NONE;
			qos_status->complete = false;
			qos_status->in_progress = false;
			g_network_search_globals.qos_pending_count--;
		}
	}

	match_assert(THIS_FILE, 309, g_network_search_globals.qos_pending_count==0);
}

void network_search_update_qos()
{
	for (long session_index = 0; session_index < g_network_search_globals.available_sessions_count; session_index++)
	{
		s_network_search_qos_status *qos_status = &g_network_search_globals.qos_status[session_index];

		if (!qos_status->complete)
		{
			s_available_session *session = &g_network_search_globals.available_sessions[session_index];

			if (qos_status->in_progress)
			{
				match_assert(THIS_FILE, 326, qos_status->qos_index!=NONE);

				if (transport_qos_is_complete(qos_status->qos_index))
				{
					session->qos_successful = transport_qos_get_result(qos_status->qos_index, 0, &session->qos_result);
					if (session->qos_successful)
					{
						NETWORK_EVENT(_network_event_level_message, (
							"qos succeeded for game named '%S' (ping: %ums, bw_up: %ubps, bw_dn: %ubps, sent: %d, recvd: %d, blob_size: %db)",
							session->status_data.session_name,
							session->qos_result.ping_msec_median,
							session->qos_result.bandwidth_upstream_bps,
							session->qos_result.bandwidth_downstream_bps,
							session->qos_result.probes_sent,
							session->qos_result.probes_received,
							session->qos_result.data_block_size));

						if (session->qos_result.data_block != NULL && session->qos_result.data_block_size > 0)
						{
							s_network_squad_status_data game_status = { 0 };
							c_bitstream packet((byte *)session->qos_result.data_block, session->qos_result.data_block_size);

							packet.begin_reading();
							bool decoded = true;
							decoded = decoded && squad_status_decode(&packet, &game_status, true);
							packet.finish_reading();

							if (!decoded)
							{
								NETWORK_EVENT(_network_event_level_warning, ("qos game details failed to decode"));
							}
							else if (network_search_copy_game_details(&game_status, &session->status_data))
							{
								network_search_censor_strings(session);
							}
						}
						else
						{
							NETWORK_EVENT(_network_event_level_warning, ("qos response did not include game details"));
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_message, ("qos FAILED for game named '%S'", session->status_data.session_name));
					}

					match_assert(THIS_FILE, 380, g_network_search_globals.qos_pending_count > 0);
					transport_qos_delete(qos_status->qos_index);
					qos_status->qos_index = NONE;
					qos_status->complete = true;
					g_network_search_globals.qos_pending_count--;
				}
			}
			else if (g_network_search_globals.qos_pending_count < k_network_search_maximum_pending_qos_count
				&& _random(get_local_random_seed_address(), NULL, THIS_FILE, 397) % 5 == 0)
			{
				qos_status->target.id = session->status_data.session_id;
				qos_status->target.key = session->status_data.session_key;
				qos_status->target.address = session->status_data.host_address;
				qos_status->qos_index = transport_qos_target_new(_transport_qos_type_default, 1, &qos_status->target, NONE);
				if (qos_status->qos_index != NONE)
				{
					NETWORK_EVENT(_network_event_level_message, ("qos started for game named '%S'", session->status_data.session_name));
					qos_status->in_progress = true;
					g_network_search_globals.qos_pending_count++;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("qos FAILED to start for game named '%S'", session->status_data.session_name));
					qos_status->complete = true;
				}
			}
		}
	}
}

void network_search_update()
{
	if (g_network_search_globals.xbox_live && g_network_search_globals.reference_count > 0)
	{
		match_assert(THIS_FILE, 433, g_network_search_globals.available_sessions_count <= g_network_search_globals.maximum_sessions);

		if (g_network_search_aggregator.search_active())
		{
			long new_sessions_count = g_network_search_aggregator.get_results(
				&g_network_search_globals.available_sessions[g_network_search_globals.available_sessions_count],
				g_network_search_globals.maximum_sessions - g_network_search_globals.available_sessions_count);

			if (new_sessions_count > 0)
			{
				long original_sessions_count = g_network_search_globals.available_sessions_count;

				g_network_search_globals.update_number++;
				g_network_search_globals.available_sessions_count += new_sessions_count;
				network_search_remove_duplicates(original_sessions_count);

				for (long session_index = original_sessions_count; session_index < g_network_search_globals.available_sessions_count; session_index++)
				{
					network_search_censor_strings(&g_network_search_globals.available_sessions[session_index]);
				}
			}

			match_assert(THIS_FILE, 460, g_network_search_globals.available_sessions_count <= g_network_search_globals.maximum_sessions);

			if (g_network_search_globals.available_sessions_count >= g_network_search_globals.maximum_sessions)
			{
				g_network_search_aggregator.cancel();
			}
		}

		network_search_update_qos();
	}

	network_search_update_advertisement();
}

bool network_search_start(
	bool xbox_live,
	long maximum_sessions,
	s_network_search_criteria const *criteria)
{
	bool success = false;

	if (g_network_search_globals.reference_count > 0)
	{
		match_assert(THIS_FILE, 487, maximum_sessions==g_network_search_globals.maximum_sessions);
		match_assert(THIS_FILE, 488, xbox_live==g_network_search_globals.xbox_live);
	}
	else
	{
		g_network_search_globals.maximum_sessions = maximum_sessions;
		g_network_search_globals.xbox_live = xbox_live;
	}

	success = network_search_begin(criteria);
	if (success)
	{
		g_network_search_globals.reference_count += 1;
	}

	return success;
}

void network_search_stop()
{
	match_assert(THIS_FILE, 509, g_network_search_globals.reference_count>0);

	g_network_search_globals.reference_count -= 1;

	if (g_network_search_globals.reference_count <= 0)
	{
		network_search_end();
		g_network_search_globals.maximum_sessions = 0;
		g_network_search_globals.reference_count = 0;
	}
}

bool network_search_is_complete()
{
	bool complete = false;

	if (g_network_search_globals.reference_count > 0 &&
		g_network_search_globals.available_sessions != NULL &&
		g_network_search_globals.xbox_live)
	{
		complete = !g_network_search_aggregator.search_active();
	}

	return complete;
}

bool network_search_can_restart(
	bool xbox_live)
{
	bool can_restart = true;

	if (xbox_live)
	{
		unsigned long current_time = network_time_get();

		if (g_network_search_globals.last_search_timestamp != 0
			&& network_time_difference_msec(g_network_search_globals.last_search_timestamp, current_time) < k_network_search_minimum_interval_msec)
		{
			can_restart = false;
		}
	}

	return can_restart;
}

void network_search_active(
	bool active)
{
	if (active)
	{
		match_assert(THIS_FILE, 569, g_network_search_globals.reference_count>0);
	}
	else
	{
		network_search_end();
	}
}

long network_search_session_count()
{
	return g_network_search_globals.available_sessions_count;
}

s_available_session *network_search_session(
	long session_index)
{
	s_available_session *session = NULL;

	if (session_index >= 0 && session_index < g_network_search_globals.available_sessions_count)
	{
		s_available_session *test_session = &g_network_search_globals.available_sessions[session_index];
		if (network_search_session_valid(test_session))
		{
			session = test_session;
		}
	}

	return session;
}

/* ---------- private code */

static bool network_search_begin(
	s_network_search_criteria const *criteria)
{
	bool search_begun = false;

	network_search_allocate();

	if (g_network_search_globals.available_sessions != NULL && g_network_search_globals.qos_status != NULL)
	{
		if (g_network_search_globals.xbox_live)
		{
			/* a search with the same criteria keeps its results for a while */
			bool restart = true;

			if (!network_search_can_restart(true)
				&& g_network_search_globals.last_search_maximum_sessions >= g_network_search_globals.maximum_sessions)
			{
				if (g_network_search_globals.last_search_criteria_valid)
				{
					if (criteria != NULL
						&& csmemcmp(&g_network_search_globals.last_search_criteria, criteria, sizeof(*criteria)) == 0)
					{
						restart = false;
					}
				}
				else if (criteria == NULL)
				{
					search_begun = true;
				}
			}

			if (!search_begun)
			{
				if (restart)
				{
					csmemset(g_network_search_globals.available_sessions, 0, g_network_search_globals.maximum_sessions * sizeof(s_available_session));
					csmemset(g_network_search_globals.qos_status, 0, g_network_search_globals.maximum_sessions * sizeof(s_network_search_qos_status));
					g_network_search_aggregator.start(criteria);
					g_network_search_globals.update_number++;
					g_network_search_globals.available_sessions_count = 0;
					g_network_search_globals.last_search_timestamp = network_time_get();
					g_network_search_globals.last_search_maximum_sessions = g_network_search_globals.maximum_sessions;
					if (criteria != NULL)
					{
						g_network_search_globals.last_search_criteria_valid = true;
						csmemcpy(&g_network_search_globals.last_search_criteria, criteria, sizeof(*criteria));
					}
					else
					{
						g_network_search_globals.last_search_criteria_valid = false;
					}
					g_network_search_globals.qos_pending_count = 0;
				}

				search_begun = true;
			}
		}
		else
		{
			match_assert(THIS_FILE, 662, criteria==NULL);

			g_network_search_globals.available_sessions_count = g_network_search_globals.maximum_sessions;
			search_begun = network_broadcast_search_begin(
				g_network_search_globals.available_sessions_count,
				g_network_search_globals.available_sessions);
		}
	}
	else
	{
		network_search_free();
	}

	return search_begun;
}

void network_search_end()
{
	if (g_network_search_globals.xbox_live)
	{
		g_network_search_aggregator.cancel();
	}
	else
	{
		network_broadcast_search_end();
	}

	network_search_stop_qos();
}

static void network_search_allocate()
{
	if (g_network_search_globals.available_sessions != NULL
		&& g_network_search_globals.allocated_sessions_count < g_network_search_globals.maximum_sessions)
	{
		network_search_free();
	}

	if (g_network_search_globals.available_sessions == NULL)
	{
		match_assert(THIS_FILE, 713, g_network_search_globals.qos_status==NULL);
		match_assert(THIS_FILE, 714, g_network_search_globals.maximum_sessions <= LONG_MAX/sizeof(s_available_session));
		match_assert(THIS_FILE, 715, g_network_search_globals.maximum_sessions <= LONG_MAX/sizeof(s_network_search_qos_status));
		match_assert(THIS_FILE, 716, g_network_search_globals.maximum_sessions > 0);

		g_network_search_globals.available_sessions = (s_available_session *)match_malloc(THIS_FILE, 718, g_network_search_globals.maximum_sessions * sizeof(s_available_session));
		g_network_search_globals.qos_status = (s_network_search_qos_status *)match_malloc(THIS_FILE, 719, g_network_search_globals.maximum_sessions * sizeof(s_network_search_qos_status));
		g_network_search_globals.allocated_sessions_count = g_network_search_globals.maximum_sessions;
		g_network_search_globals.available_sessions_count = 0;
	}
}

static void network_search_free()
{
	g_network_search_globals.available_sessions_count = 0;
	g_network_search_globals.allocated_sessions_count = 0;

	if (g_network_search_globals.available_sessions != NULL)
	{
		match_free(THIS_FILE, 733, g_network_search_globals.available_sessions);
		g_network_search_globals.available_sessions = NULL;
	}

	if (g_network_search_globals.qos_status != NULL)
	{
		match_free(THIS_FILE, 739, g_network_search_globals.qos_status);
		g_network_search_globals.qos_status = NULL;
	}
}

static bool network_search_session_valid(
	s_available_session *session)
{
	bool valid = true;

	match_assert(THIS_FILE, 749, session);

	valid = valid && session->session_valid;

	return valid;
}

static bool network_search_sessions_equal(
	s_available_session const *session1,
	s_available_session const *session2)
{
	match_assert(THIS_FILE, 763, session1!=NULL);
	match_assert(THIS_FILE, 764, session2!=NULL);

	if (csmemcmp(&session1->status_data.session_id, &session2->status_data.session_id, sizeof(session1->status_data.session_id)) == 0
		&& csmemcmp(&session1->status_data.session_key, &session2->status_data.session_key, sizeof(session1->status_data.session_key)) == 0
		&& csmemcmp(&session1->status_data.host_address, &session2->status_data.host_address, sizeof(session1->status_data.host_address)) == 0)
	{
		return true;
	}

	return false;
}

static void network_search_remove_duplicates(
	long original_sessions_count)
{
	match_assert(THIS_FILE, 779, original_sessions_count>=0);
	match_assert(THIS_FILE, 780, original_sessions_count<g_network_search_globals.available_sessions_count);

	long session_index = original_sessions_count;
	while (session_index < g_network_search_globals.available_sessions_count)
	{
		long duplicate_index = NONE;

		for (long test_index = 0; test_index < session_index; test_index++)
		{
			if (network_search_sessions_equal(
				&g_network_search_globals.available_sessions[session_index],
				&g_network_search_globals.available_sessions[test_index]))
			{
				duplicate_index = test_index;
				break;
			}
		}

		if (duplicate_index == NONE)
		{
			session_index++;
		}
		else
		{
			if (session_index + 1 < g_network_search_globals.available_sessions_count)
			{
				csmemmove(
					&g_network_search_globals.available_sessions[session_index],
					&g_network_search_globals.available_sessions[session_index + 1],
					(g_network_search_globals.available_sessions_count - session_index - 1) * sizeof(s_available_session));
			}
			csmemset(&g_network_search_globals.available_sessions[g_network_search_globals.available_sessions_count - 1], 0, sizeof(s_available_session));
			g_network_search_globals.available_sessions_count--;
		}
	}
}

static void network_search_censor_strings(
	s_available_session *session)
{
	match_assert(THIS_FILE, 828, session!=NULL);

	online_strings_censor_squad_status(
		session->status_data.strings_checked,
		session->status_data.session_description,
		NUMBEROF(session->status_data.session_description),
		session->status_data.games_included >= 1 && session->status_data.games[0].map_id == NONE ? session->status_data.games[0].custom_map_id.map_name : NULL,
		NUMBEROF(session->status_data.games[0].custom_map_id.map_name),
		session->status_data.games_included >= 1 && !TEST_BIT(session->status_data.games[0].variant.flags, _game_variant_built_in_bit) ? session->status_data.games[0].variant.name : NULL,
		NUMBEROF(session->status_data.games[0].variant.name),
		session->status_data.games_included >= 2 && session->status_data.games[1].map_id == NONE ? session->status_data.games[1].custom_map_id.map_name : NULL,
		NUMBEROF(session->status_data.games[1].custom_map_id.map_name),
		session->status_data.games_included >= 2 && !TEST_BIT(session->status_data.games[1].variant.flags, _game_variant_built_in_bit) ? session->status_data.games[1].variant.name : NULL,
		NUMBEROF(session->status_data.games[1].variant.name));
}
