/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_matchmaking_search.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_time.h"
#include "networking/online/online_session_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/title_specific_matchmaking.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\network_matchmaking_search.cpp"

enum
{
	k_maximum_enumerated_matchmaking_sessions = 64,
	k_matchmaking_qos_bps = 0x10000,
};

/* ---------- types */

struct s_network_matchmaking_search_globals
{
	bool search_active;
	s_query_parameters query_parameters;
	long search_task;
	long qos_attempt_index;
	long maximum_session_count;
	s_available_session *session_storage;
	unsigned long search_start_time;
};

/* ---------- prototypes */

static void release_search_task();
static void release_qos_attempt();
static void build_initial_session(s_advertised_game_session *advertised_session, s_available_session *available_session);

/* ---------- globals */

static s_network_matchmaking_search_globals g_matchmaking_globals;

/* ---------- public code */

bool network_matchmaking_session_search_initialize()
{
	csmemset(&g_matchmaking_globals, 0, sizeof(g_matchmaking_globals));
	g_matchmaking_globals.search_task = NONE;
	g_matchmaking_globals.qos_attempt_index = NONE;
	return true;
}

void network_matchmaking_session_search_dispose()
{
	network_matchmaking_session_search_end();
	match_assert(THIS_FILE, 80, !g_matchmaking_globals.search_active);
	match_assert(THIS_FILE, 81, g_matchmaking_globals.search_task==NONE);
	match_assert(THIS_FILE, 82, g_matchmaking_globals.qos_attempt_index==NONE);
}

bool network_matchmaking_session_search_begin(
	long maximum_session_count,
	s_available_session *session_storage)
{
	match_assert(THIS_FILE, 91, maximum_session_count>0);
	match_assert(THIS_FILE, 92, maximum_session_count<=k_maximum_enumerated_matchmaking_sessions);
	match_assert(THIS_FILE, 93, session_storage!=NULL);

	if (g_matchmaking_globals.search_active)
	{
		match_assert(THIS_FILE, 98, g_matchmaking_globals.session_storage!=NULL);
	}
	else
	{
		match_assert(THIS_FILE, 102, g_matchmaking_globals.session_storage==NULL);
		csmemset(&g_matchmaking_globals.query_parameters, 0, sizeof(g_matchmaking_globals.query_parameters));
		g_matchmaking_globals.query_parameters.hopper = _network_game_hopper_none;
		g_matchmaking_globals.search_task = online_session_search(k_maximum_enumerated_online_sessions, &g_matchmaking_globals.query_parameters);
		if (g_matchmaking_globals.search_task != NONE)
		{
			g_matchmaking_globals.search_active = true;
			g_matchmaking_globals.maximum_session_count = maximum_session_count;
			g_matchmaking_globals.session_storage = session_storage;
			csmemset(
				g_matchmaking_globals.session_storage,
				0,
				sizeof(s_available_session) * maximum_session_count);
			NETWORK_EVENT(_network_event_level_message, ("logic:live:gateway-search: search began"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:live:gateway-search: unable to initiate online session search"));
		}
		g_matchmaking_globals.search_start_time = network_time_get();
	}

	return g_matchmaking_globals.search_active;
}

void network_matchmaking_session_search_end()
{
	release_search_task();
	release_qos_attempt();
	g_matchmaking_globals.search_active = false;
	g_matchmaking_globals.maximum_session_count = 0;
	g_matchmaking_globals.session_storage = NULL;
	NETWORK_EVENT(_network_event_level_message, ("logic:live:gateway-search: search end"));
}

void network_matchmaking_session_search_update()
{
	if (g_matchmaking_globals.search_task != NONE)
	{
		e_online_task_status status = online_task_get_status(g_matchmaking_globals.search_task);
		bool enumerate_sessions = false;
		bool release_task = true;

		switch (status)
		{
		case _online_task_in_progress:
			release_task = false;
			break;
		case _online_task_partial_results_available:
			release_task = false;
			break;
		case _online_task_complete_success:
			enumerate_sessions = true;
			break;
		}

		if (enumerate_sessions)
		{
			s_advertised_game_session sessions[k_maximum_enumerated_matchmaking_sessions];
			unsigned short session_count = (unsigned short)g_matchmaking_globals.maximum_session_count;
			match_assert(THIS_FILE, 173, session_count<=NUMBEROF(sessions));
			online_sessions_enumerate(g_matchmaking_globals.search_task, sessions, &session_count);
			csmemset(
				g_matchmaking_globals.session_storage,
				0,
				sizeof(s_available_session) * g_matchmaking_globals.maximum_session_count);

			long session_index;
			for (session_index = 0; session_index < session_count; session_index++)
			{
				build_initial_session(&sessions[session_index], &g_matchmaking_globals.session_storage[session_index]);
			}

			release_qos_attempt();

			if (session_count > 0)
			{
				s_transport_qos_target targets[k_maximum_enumerated_matchmaking_sessions];
				for (session_index = 0; session_index < session_count; session_index++)
				{
					targets[session_index].id = g_matchmaking_globals.session_storage[session_index].session_id;
					targets[session_index].key = g_matchmaking_globals.session_storage[session_index].session_key;
					targets[session_index].address = g_matchmaking_globals.session_storage[session_index].host_address;
				}

				g_matchmaking_globals.qos_attempt_index = transport_qos_target_new(
					_transport_qos_type_default,
					session_count,
					targets,
					k_matchmaking_qos_bps);
				if (g_matchmaking_globals.qos_attempt_index != NONE)
				{
					NETWORK_EVENT(_network_event_level_message, ("logic:live:gateway-search: qos initiated (%d targets)", session_count));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("logic:live:gateway-search: unable to initiate qos to [%d] target sessions", session_count));
				}
			}
		}

		if (release_task)
		{
			release_search_task();
		}
	}

	if (g_matchmaking_globals.qos_attempt_index != NONE)
	{
		long target_count = transport_qos_get_target_count(g_matchmaking_globals.qos_attempt_index);
		long target_index;
		for (target_index = 0; target_index < target_count; target_index++)
		{
			long status = transport_qos_get_target_status(g_matchmaking_globals.qos_attempt_index, target_index);
			s_available_session *session = &g_matchmaking_globals.session_storage[target_index];
			if (status != session->qos_target_status)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"logic:live:gateway-search: qos target #%d[%s]: status %d -> %d",
					target_index,
					transport_secure_identifier_get_string(&session->session_id),
					session->qos_target_status,
					status));

				session->qos_target_status = status;
				if (status == _transport_qos_target_status_in_progress_partial || status == _transport_qos_target_status_succeeded)
				{
					session->connect_established = true;
					session->qos_successful = transport_qos_get_result(
						g_matchmaking_globals.qos_attempt_index,
						target_index,
						&session->qos_result);

					NETWORK_EVENT(_network_event_level_message, (
						"logic:live:gateway-search: qos target #%d: status %d: %d/%d %d/%d %.1f/%.1f%s",
						target_index,
						status,
						session->qos_result.probes_sent,
						session->qos_result.probes_received,
						session->qos_result.ping_msec_minimum,
						session->qos_result.ping_msec_median,
						((real)session->qos_result.bandwidth_downstream_bps) / 1024.0f,
						((real)session->qos_result.bandwidth_upstream_bps) / 1024.0f,
						session->qos_result.data_block_size > 0 ? " (data)" : ""));

					if (session->qos_successful)
					{
						if (session->qos_result.data_block_size > 0)
						{
							s_network_squad_status_data status_data;
							if (squad_status_decode_from_block(
								session->qos_result.data_block_size,
								session->qos_result.data_block,
								&status_data))
							{
								NETWORK_EVENT(_network_event_level_message, (
									"logic:live:gateway-search: qos target #%d: status data (%d bytes) decoded successfully",
									target_index,
									status,
									session->qos_result.data_block_size));
								csmemcpy(&session->status_data, &status_data, sizeof(session->status_data));
								session->status_data_valid = true;
							}
							else
							{
								NETWORK_EVENT(_network_event_level_warning, (
									"logic:live:gateway-search: qos target #%d: status data (%d bytes) failed to decode",
									target_index,
									status,
									session->qos_result.data_block_size));
							}
							session->qos_result.data_block_size = 0;
							session->qos_result.data_block = NULL;
						}
						else
						{
							NETWORK_EVENT(_network_event_level_message, (
								"logic:live:gateway-search: qos target #%d: qos was successfull but qos data size was zero",
								target_index));
						}
					}
				}
				else if (status == _transport_qos_target_status_refused)
				{
					session->connect_established = true;
					NETWORK_EVENT(_network_event_level_message, (
						"logic:live:gateway-search: qos target #%d: contacted",
						target_index));
				}
			}
		}

		if (transport_qos_is_complete(g_matchmaking_globals.qos_attempt_index))
		{
			release_qos_attempt();
		}
	}
}

bool network_matchmaking_sesssion_search_is_complete()
{
	bool complete = false;

	if (!g_matchmaking_globals.search_active ||
		(g_matchmaking_globals.search_task == NONE &&
			g_matchmaking_globals.qos_attempt_index == NONE))
	{
		complete = true;
	}

	return complete;
}

/* ---------- private code */

static void release_search_task()
{
	if (g_matchmaking_globals.search_task != NONE)
	{
		online_task_dispose(g_matchmaking_globals.search_task);
		g_matchmaking_globals.search_task = NONE;
	}
}

static void release_qos_attempt()
{
	if (g_matchmaking_globals.qos_attempt_index != NONE)
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:live:gateway-search: qos released"));
		transport_qos_delete(g_matchmaking_globals.qos_attempt_index);
		g_matchmaking_globals.qos_attempt_index = NONE;
	}
}

static void build_initial_session(
	s_advertised_game_session *advertised_session,
	s_available_session *available_session)
{
	csmemset(available_session, 0, sizeof(*available_session));
	available_session->session_valid = true;
	available_session->last_update_timestamp = network_time_get();
	available_session->session_id = advertised_session->id;
	available_session->session_key = advertised_session->key;
	available_session->host_address = advertised_session->host_address;
}
