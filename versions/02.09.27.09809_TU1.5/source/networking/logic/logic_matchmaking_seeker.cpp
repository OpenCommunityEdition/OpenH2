/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_utilities.h"
#include "cseries/sort.h"
#include "game/game.h"
#include "game/multiplayer_game_hopper.h"
#include "game/players.h"
#include "math/real_math.h"
#include "networking/logic/logic_matchmaking_seeker.h"
#include "networking/network_configuration.h"
#include "networking/network_connectivity_model.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/online/online_session_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/title_specific_matchmaking.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum
{
	k_maximum_available_sessions = 50
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\logic_matchmaking_seeker.cpp"

/* ---------- types */

struct s_available_matchmaking_session
{
	bool valid;
	bool joinable;
	bool unsuitable;
	long index;
	bool advertised_session_valid;
	s_advertised_game_session advertised_session;
	bool qos_completed[k_transport_qos_type_count];
	long seeker_qos_index;
	long qos_target_index;
	long qos_status;
	s_transport_qos_result qos_result;
	bool status_data_valid;
	s_network_matchmaking_status_data status_data;
	unsigned long qos_complete_timestamp;
	long desirability;
	long skill_level_difference;
	long wait_time;
};

typedef char t_matchmaking_seeker_layout[sizeof(c_matchmaking_seeker) == 0x110 ? 1 : -1];
typedef char t_available_matchmaking_session_layout[sizeof(s_available_matchmaking_session) == 0x20c ? 1 : -1];

/* ---------- prototypes */

static bool compare_available_matchmaking_sessions(void const *a, void const *b, void const *context);

/* ---------- code */

e_transport_qos_type c_matchmaking_seeker::get_qos_type(long seeker_qos_index)
{
	return seeker_qos_index > 0 ? _transport_qos_type_default : _transport_qos_type_probe_only;
}

long c_matchmaking_seeker::get_maximum_qos_target_count(e_transport_qos_type qos_type)
{
	if (qos_type == _transport_qos_type_probe_only)
	{
		return k_maximum_available_sessions;
	}

	match_assert(THIS_FILE, 105, qos_type==_transport_qos_type_default);
	return g_network_configuration.logic.seeker.unknown1a8;
}

void c_matchmaking_seeker::initialize()
{
	m_search_active = false;
	m_session_storage = NULL;
	m_saved_session_storage = NULL;
	m_unsuitable_session_storage = NULL;
	m_search_task = NONE;
	for (long seeker_qos_index = 0; seeker_qos_index < k_maximum_seeker_qos_attempts; seeker_qos_index++)
	{
		m_qos_attempt_index[seeker_qos_index] = NONE;
	}
}

void c_matchmaking_seeker::dispose()
{
	if (m_search_active)
	{
		search_end();
	}
	match_assert(THIS_FILE, 85, !m_search_active);
	match_assert(THIS_FILE, 86, m_search_task==NONE);
	for (long seeker_qos_index = 0; seeker_qos_index < k_maximum_seeker_qos_attempts; seeker_qos_index++)
	{
		match_assert(THIS_FILE, 90, m_qos_attempt_index[seeker_qos_index]==NONE);
	}
}

void c_matchmaking_seeker::update_search()
{
	match_assert(THIS_FILE, 115, m_search_active);
	match_assert(THIS_FILE, 116, m_session_storage!=NULL);
	match_assert(THIS_FILE, 117, m_unsuitable_session_storage!=NULL);

	if (m_search_task != NONE)
	{
		e_online_task_status status = online_task_get_status(m_search_task);
		bool enumerate_sessions = false;
		bool release_task = true;

		switch (status)
		{
		case _online_task_in_progress:
		case _online_task_partial_results_available:
			release_task = false;
			break;
		case _online_task_complete_success:
			enumerate_sessions = true;
			break;
		}

		if (enumerate_sessions)
		{
			s_advertised_game_session sessions[k_maximum_available_sessions];
			unsigned short session_count = k_maximum_available_sessions;
			online_sessions_enumerate(m_search_task, sessions, &session_count);
			m_search_session_count = session_count;
			NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking:seeker: online search task complete returned %d sessions", m_search_session_count));

			long i;
			for (i = 0; i < m_search_session_count; i++)
			{
				m_session_storage[i].valid = true;
				m_session_storage[i].unsuitable = unsuitable_session_array_find(&sessions[i].id);
				m_session_storage[i].joinable = !m_session_storage[i].unsuitable;
				m_session_storage[i].advertised_session_valid = true;
				m_session_storage[i].index = i;
				m_session_storage[i].advertised_session = sessions[i];
				m_session_storage[i].qos_target_index = NONE;
				csmemset(m_session_storage[i].qos_completed, 0, sizeof(m_session_storage[i].qos_completed));
			}
			while (i < k_maximum_available_sessions)
			{
				m_session_storage[i].valid = false;
				i++;
			}
		}

		if (release_task)
		{
			release_search_task();
		}
	}
}

void c_matchmaking_seeker::update_qos_send(long seeker_qos_index)
{
	match_assert(THIS_FILE, 184, m_search_active);
	match_assert(THIS_FILE, 185, m_session_storage!=NULL);

	s_transport_qos_target targets[k_maximum_available_sessions];
	if (m_qos_attempt_index[seeker_qos_index] == NONE)
	{
		long target_count = 0;
		e_transport_qos_type qos_type = get_qos_type(seeker_qos_index);
		long maximum_target_count = get_maximum_qos_target_count(qos_type);
		for (long i = 0; i < k_maximum_available_sessions; i++)
		{
			if (target_count >= maximum_target_count)
			{
				break;
			}

			s_available_matchmaking_session *available_session = &m_session_storage[i];
			if (available_session->valid && available_session->joinable && available_session->qos_target_index == NONE)
			{
				bool qos_needed = false;
				if (!available_session->qos_completed[qos_type])
				{
					qos_needed = true;
				}
				if (qos_type == _transport_qos_type_default)
				{
					if (available_session->qos_completed[qos_type] &&
						network_time_since(available_session->qos_complete_timestamp) > g_network_configuration.logic.seeker.default_qos_refresh_interval_msec)
					{
						qos_needed = true;
					}
					qos_needed = qos_needed && available_session->qos_completed[_transport_qos_type_probe_only];
				}
				if (qos_needed)
				{
					targets[target_count].id = available_session->advertised_session.id;
					targets[target_count].key = available_session->advertised_session.key;
					targets[target_count].address = available_session->advertised_session.host_address;
					available_session->seeker_qos_index = seeker_qos_index;
					available_session->qos_target_index = target_count;
					target_count++;
					available_session->qos_status = _transport_qos_target_status_pending;
				}
			}
		}

		if (target_count > 0)
		{
			m_qos_attempt_index[seeker_qos_index] = transport_qos_target_new(qos_type, target_count, targets, g_network_configuration.logic.seeker.qos_bps);
			if (m_qos_attempt_index[seeker_qos_index] != NONE)
			{
				m_qos_attempt_count[seeker_qos_index] = target_count;
				m_qos_attempt_start_time[seeker_qos_index] = network_time_get();
				NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking:seeker: qos type %d initiated (%d targets)", qos_type, target_count));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking:seeker: unable to initiate qos type %d to [%d] target sessions", qos_type, target_count));
				m_search_result = _matchmaking_seeker_result_qos_failed;
			}
		}
	}
}

void c_matchmaking_seeker::update_qos_receive(long seeker_qos_index)
{
	match_assert(THIS_FILE, 261, m_search_active);
	match_assert(THIS_FILE, 262, m_session_storage!=NULL);

	long attempt_index = m_qos_attempt_index[seeker_qos_index];
	if (attempt_index != NONE)
	{
		bool qos_complete = transport_qos_is_complete(attempt_index);
		long target_count = transport_qos_get_target_count(attempt_index);
		e_transport_qos_type qos_type = get_qos_type(seeker_qos_index);
		match_assert(THIS_FILE, 271, target_count==m_qos_attempt_count[seeker_qos_index]);

		for (long i = 0; i < k_maximum_available_sessions; i++)
		{
			s_available_matchmaking_session *available_session = &m_session_storage[i];
			if (available_session->valid && available_session->joinable &&
				available_session->qos_target_index != NONE &&
				available_session->seeker_qos_index == seeker_qos_index)
			{
				long target_index = available_session->qos_target_index;
				match_assert(THIS_FILE, 286, target_index>=0&&target_index<target_count);
				long target_status = transport_qos_get_target_status(attempt_index, target_index);
				if (target_status != available_session->qos_status)
				{
					NETWORK_EVENT(_network_event_level_status, ("logic:matchmaking:seeker: #%d (#%d): status %d -> %d", available_session->index, target_index, available_session->qos_status, target_status));
					available_session->qos_status = target_status;
					switch (available_session->qos_status)
					{
					case _transport_qos_target_status_pending:
					case _transport_qos_target_status_in_progress_wait:
					case _transport_qos_target_status_in_progress_partial:
						break;
					case _transport_qos_target_status_refused:
						{
							NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking:seeker: #%d (#%d): refused", available_session->index, target_index));
							mark_available_session_unsuitable(available_session);
						}
						break;
					case _transport_qos_target_status_unreachable:
						{
							NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking:seeker: #%d (#%d): unreachable", available_session->index, target_index));
							mark_available_session_unsuitable(available_session);
						}
						break;
					case _transport_qos_target_status_succeeded:
						{
							bool got_result = transport_qos_get_result(attempt_index, target_index, &available_session->qos_result);
							if (!got_result)
							{
								NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking:seeker: #%d (#%d): transport_qos_get_result() failed", available_session->index, target_index));
								mark_available_session_unsuitable(available_session);
							}
							else if (available_session->qos_result.data_block_size == 0)
							{
								NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking:seeker: #%d (#%d): result data block size was zero", available_session->index, target_index));
								mark_available_session_unsuitable(available_session);
							}
							else
							{
								s_network_matchmaking_status_data status_data;
								if (matchmaking_status_decode_from_block(available_session->qos_result.data_block_size, available_session->qos_result.data_block, &status_data))
								{
									NETWORK_EVENT(_network_event_level_status, ("logic:matchmaking:seeker: #%d (#%d): status data (%d bytes) decoded successfully", available_session->index, target_index, available_session->qos_result.data_block_size));
									csmemcpy(&available_session->status_data, &status_data, sizeof(s_network_matchmaking_status_data));
									available_session->status_data_valid = true;
									available_session->qos_complete_timestamp = network_time_get();
									available_session->qos_completed[qos_type] = true;
									available_session->qos_target_index = NONE;
									if (network_connectivity_model_get_enabled())
									{
										network_connectivity_model_calculate_connectivity(
											available_session->status_data.region,
											available_session->status_data.connection,
											&available_session->qos_result.ping_msec_median,
											&available_session->qos_result.bandwidth_upstream_bps,
											&available_session->qos_result.bandwidth_downstream_bps);
										available_session->qos_result.ping_msec_minimum = available_session->qos_result.ping_msec_median;
									}
								}
								else
								{
									NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking:seeker: #%d (#%d): status data (%d bytes) failed to decode", available_session->index, target_index, available_session->qos_result.data_block_size));
									mark_available_session_unsuitable(available_session);
								}
								NETWORK_EVENT(_network_event_level_message, (
									"logic:matchmaking:seeker: #%d (#%d): status %d: %d/%d %d/%d %.1f/%.1f%s",
									available_session->index,
									target_index,
									target_status,
									available_session->qos_result.probes_sent,
									available_session->qos_result.probes_received,
									available_session->qos_result.ping_msec_minimum,
									available_session->qos_result.ping_msec_median,
									((real)available_session->qos_result.bandwidth_downstream_bps) / 1024.0f,
									((real)available_session->qos_result.bandwidth_upstream_bps) / 1024.0f,
									available_session->qos_result.data_block_size > 0 ? " (data)" : ""));
								available_session->qos_result.data_block_size = 0;
								available_session->qos_result.data_block = NULL;
							}
						}
						break;
					default:
						match_unreachable(THIS_FILE, 415);
						break;
					}
				}
			}
		}

		bool qos_timed_out = false;
		if (!qos_complete)
		{
			if (qos_type != _transport_qos_type_default ||
				network_time_since(m_qos_attempt_start_time[seeker_qos_index]) <= g_network_configuration.logic.seeker.qos_receive_timeout_msec)
			{
				return;
			}
			qos_timed_out = true;
		}

		for (long i = 0; i < k_maximum_available_sessions; i++)
		{
			s_available_matchmaking_session *available_session = &m_session_storage[i];
			if (available_session->valid && available_session->joinable &&
				available_session->qos_target_index != NONE &&
				available_session->seeker_qos_index == seeker_qos_index)
			{
				/* an original bug: the first number has no percent sign, so the others move by one */
				if (qos_timed_out)
				{
					NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking:seeker: #d (#%d): qos has timed out while in status %d", available_session->index, available_session->qos_target_index, available_session->qos_status));
					mark_available_session_unsuitable(available_session);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking:seeker: #d (#%d): qos has completed but we think qos is still outstanding with status %d", available_session->index, available_session->qos_target_index, available_session->qos_status));
				}
				available_session->qos_target_index = NONE;
			}
		}
		NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking:seeker: qos type %d finished", qos_type));
		release_qos_attempt(seeker_qos_index);
	}
}

void c_matchmaking_seeker::update()
{
	if (m_search_active)
	{
		update_search();
		for (long seeker_qos_index = m_seeker_qos_attempt_count - 1; seeker_qos_index >= 0; seeker_qos_index--)
		{
			update_qos_receive(seeker_qos_index);
		}
		update_desirability();
		for (long seeker_qos_index = m_seeker_qos_attempt_count - 1; seeker_qos_index >= 0; seeker_qos_index--)
		{
			update_qos_send(seeker_qos_index);
		}
		update_status();
	}
}

bool c_matchmaking_seeker::search_begin(
	e_network_game_hopper hopper,
	long player_count,
	long average_skill_level,
	long maximum_skill_level,
	long minimum_skill_level,
	long best_host_downstream_bps,
	long best_host_upstream_bps,
	s_clan_identifier *clan_identifier,
	e_language language)
{
	c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);
	match_assert(THIS_FILE, 506, hopper>=0&&hopper<k_network_game_hopper_count);
	match_assert(THIS_FILE, 507, player_count>0&&player_count<=k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 508, minimum_skill_level<=maximum_skill_level);
	match_assert(THIS_FILE, 509, minimum_skill_level>=0&&maximum_skill_level<=k_maximum_player_skill_level);
	match_assert(THIS_FILE, 510, average_skill_level>=minimum_skill_level&&average_skill_level<=maximum_skill_level);
	match_assert(THIS_FILE, 511, hopper_configuration!=NULL);

	match_assert(THIS_FILE, 514, !m_search_active);
	match_assert(THIS_FILE, 515, m_session_storage==NULL);
	match_assert(THIS_FILE, 516, m_saved_session_storage==NULL);
	match_assert(THIS_FILE, 517, m_unsuitable_session_storage==NULL);

	m_seeker_qos_attempt_count = PIN(g_network_configuration.logic.seeker.unknown1ac,
		k_minimum_seeker_qos_attempts, k_maximum_seeker_qos_attempts);
	m_session_storage_size = k_maximum_available_sessions * sizeof(s_available_matchmaking_session);
	m_session_storage = (s_available_matchmaking_session *)network_heap_allocate_block(THIS_FILE, 524, _network_memory_block_logic_session_array, m_session_storage_size);
	m_saved_session_storage = (s_available_matchmaking_session *)network_heap_allocate_block(THIS_FILE, 525, _network_memory_block_logic_session_array, m_session_storage_size);
	m_maximum_unsuitable_session_count = g_network_configuration.logic.seeker.unsuitable_session_cache_count;
	m_unsuitable_session_storage_size = m_maximum_unsuitable_session_count * sizeof(s_transport_secure_identifier);
	m_unsuitable_session_storage = (s_transport_secure_identifier *)network_heap_allocate_block(THIS_FILE, 529, _network_memory_block_logic_unsuitable_session_array, m_unsuitable_session_storage_size);

	if (m_session_storage != NULL && m_saved_session_storage != NULL && m_unsuitable_session_storage != NULL)
	{
		m_squad_language = language;
		m_squad_average_skill_level = average_skill_level;
		m_squad_maximum_skill_level = maximum_skill_level;
		m_squad_minimum_skill_level = minimum_skill_level;
		m_hopper = hopper;
		m_hopper_is_ranked = hopper_configuration->is_ranked();
		m_hopper_is_clan_based = hopper_configuration->is_clan_based();
		m_hopper_maximum_squad_size = hopper_configuration->get_maximum_squad_size();
		m_squad_minimum_match_skill_level = hopper_configuration->get_minimum_match_skill_level(m_squad_maximum_skill_level);
		m_squad_adjusted_minimum_skill_level = m_squad_minimum_skill_level < m_squad_minimum_match_skill_level
			? m_squad_minimum_match_skill_level
			: m_squad_minimum_skill_level;
		m_squad_maximum_match_skill_level = hopper_configuration->get_maximum_match_skill_level(m_squad_adjusted_minimum_skill_level);
		match_assert(THIS_FILE, 556, m_squad_adjusted_minimum_skill_level>=m_squad_minimum_match_skill_level);
		match_assert(THIS_FILE, 557, m_squad_maximum_skill_level<=m_squad_maximum_match_skill_level);
		m_maximum_skill_level_tolerance = MAX(m_squad_adjusted_minimum_skill_level - m_squad_minimum_match_skill_level, m_squad_maximum_match_skill_level - m_squad_maximum_skill_level);
		match_assert(THIS_FILE, 561, m_maximum_skill_level_tolerance>=0);
		m_skill_level_tolerance = 0;
		m_squad_player_count = player_count;
		m_squad_is_clan_based = clan_identifier != NULL;
		if (m_squad_is_clan_based)
		{
			m_squad_clan_identifier = *clan_identifier;
		}
		m_squad_best_host_downstream_bps = best_host_downstream_bps;
		m_squad_best_host_upstream_bps = best_host_upstream_bps;
		match_assert(THIS_FILE, 571, multiplayer_game_hopper_is_hopper_playable(hopper, m_squad_player_count, m_squad_is_clan_based, m_squad_minimum_skill_level, m_squad_maximum_skill_level));
		m_total_sessions_searched = 0;
		m_unsuitable_session_count = 0;
		NETWORK_EVENT(_network_event_level_message, (
			"logic:matchmaking:seeker: search begin (hopper %d, players %d: skill avg/min/max %d/%d/%d language '%s')",
			hopper,
			player_count,
			average_skill_level,
			minimum_skill_level,
			maximum_skill_level,
			get_language_display_name(m_squad_language)));
		m_search_active = true;
		m_search_result = _matchmaking_seeker_result_searching;
		initiate_online_search();
	}
	else
	{
		if (m_session_storage != NULL)
		{
			network_heap_free_block(THIS_FILE, 590, _network_memory_block_logic_session_array, m_session_storage);
			m_session_storage = NULL;
		}
		if (m_saved_session_storage != NULL)
		{
			network_heap_free_block(THIS_FILE, 596, _network_memory_block_logic_session_array, m_saved_session_storage);
			m_saved_session_storage = NULL;
		}
		if (m_unsuitable_session_storage != NULL)
		{
			network_heap_free_block(THIS_FILE, 602, _network_memory_block_logic_unsuitable_session_array, m_unsuitable_session_storage);
			m_unsuitable_session_storage = NULL;
		}
		static c_network_event event;
		if (event.query(_network_event_level_error))
		{
			char description[1024];
			event.generate(
				"logic:matchmaking:seeker: unable to allocate storage of sizes [%d/%d/%d] for session arrays [%s]",
				m_session_storage_size,
				m_session_storage_size,
				m_unsuitable_session_storage_size,
				network_heap_describe(description, sizeof(description)));
		}
	}

	return m_search_active;
}

void c_matchmaking_seeker::initiate_online_search()
{
	match_assert(THIS_FILE, 623, m_skill_level_tolerance==NONE||(m_skill_level_tolerance>=0&&m_skill_level_tolerance<=m_maximum_skill_level_tolerance));
	match_assert(THIS_FILE, 624, m_squad_player_count>0&&m_squad_player_count<=m_hopper_maximum_squad_size);
	match_assert(THIS_FILE, 625, m_session_storage!=NULL);
	match_assert(THIS_FILE, 626, m_saved_session_storage!=NULL);
	match_assert(THIS_FILE, 627, m_unsuitable_session_storage!=NULL);

	if (m_skill_level_tolerance != NONE)
	{
		m_query_minimum_skill_valid = true;
		m_query_minimum_skill_level = (m_squad_adjusted_minimum_skill_level - m_skill_level_tolerance) < m_squad_minimum_match_skill_level
			? m_squad_minimum_match_skill_level
			: (m_squad_adjusted_minimum_skill_level - m_skill_level_tolerance);
		m_query_maximum_skill_valid = true;
		m_query_maximum_skill_level = MIN(m_squad_maximum_skill_level + m_skill_level_tolerance, m_squad_maximum_match_skill_level);
	}
	else
	{
		m_query_minimum_skill_valid = false;
		m_query_maximum_skill_valid = false;
	}

	if (m_skill_level_tolerance != NONE && m_maximum_skill_level_tolerance > 0)
	{
		match_assert(THIS_FILE, 645, m_skill_level_tolerance>=0&&m_skill_level_tolerance<=m_maximum_skill_level_tolerance);
		m_minimum_suitable_desirability = (long)interpolate_linear(
			(real)g_network_configuration.logic.seeker.initial_minimum_suitable_desirability,
			(real)g_network_configuration.logic.seeker.final_minimum_suitable_desirability,
			(real)m_skill_level_tolerance / (real)m_maximum_skill_level_tolerance);
	}
	else
	{
		m_minimum_suitable_desirability = g_network_configuration.logic.seeker.final_minimum_suitable_desirability;
	}

	s_query_parameters query_parameters;
	csmemset(&query_parameters, 0, sizeof(query_parameters));
	query_parameters.hopper = m_hopper;
	query_parameters.average_skill_level = m_squad_average_skill_level;
	query_parameters.squad_size_valid = true;
	query_parameters.squad_size = m_squad_player_count;
	query_parameters.maximum_skill_valid = m_query_maximum_skill_valid;
	query_parameters.maximum_skill_level = m_query_maximum_skill_level;
	query_parameters.minimum_skill_valid = m_query_minimum_skill_valid;
	query_parameters.minimum_skill_level = m_query_minimum_skill_level;

	csmemset(m_session_storage, 0, m_session_storage_size);
	csmemset(m_saved_session_storage, 0, m_session_storage_size);

	match_assert(THIS_FILE, 673, m_search_task==NONE);
	m_search_task = online_session_search(g_network_configuration.logic.seeker.online_search_maximum_results, &query_parameters);
	if (m_search_task == NONE)
	{
		NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking:seeker: unable to initiate online session search"));
		m_search_result = _matchmaking_seeker_result_search_failed;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"logic:matchmaking:seeker: initiated search with hooper=%d, average skill level=%d, min/max skill level %d/%d, squad size=%d, minimum suitable desirability %d, language '%s'",
			query_parameters.hopper,
			query_parameters.average_skill_level,
			query_parameters.minimum_skill_valid ? query_parameters.minimum_skill_level : NONE,
			query_parameters.maximum_skill_valid ? query_parameters.maximum_skill_level : NONE,
			query_parameters.squad_size,
			m_minimum_suitable_desirability,
			get_language_display_name(m_squad_language)));
		m_search_start_time = network_time_get();
	}
}

void c_matchmaking_seeker::search_end()
{
	match_assert(THIS_FILE, 699, m_search_active);
	NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking:seeker: search end"));
	if (m_search_result == _matchmaking_seeker_result_searching)
	{
		m_search_result = _matchmaking_seeker_result_search_ended;
	}
	release_search_task();
	for (long seeker_qos_index = 0; seeker_qos_index < k_maximum_seeker_qos_attempts; seeker_qos_index++)
	{
		release_qos_attempt(seeker_qos_index);
	}
	if (m_saved_session_storage != NULL)
	{
		network_heap_free_block(THIS_FILE, 717, _network_memory_block_logic_session_array, m_saved_session_storage);
		m_saved_session_storage = NULL;
	}
	if (m_session_storage != NULL)
	{
		network_heap_free_block(THIS_FILE, 723, _network_memory_block_logic_session_array, m_session_storage);
		m_session_storage = NULL;
	}
	if (m_unsuitable_session_storage != NULL)
	{
		network_heap_free_block(THIS_FILE, 729, _network_memory_block_logic_unsuitable_session_array, m_unsuitable_session_storage);
		m_unsuitable_session_storage = NULL;
	}
	m_search_active = false;
}

void c_matchmaking_seeker::release_search_task()
{
	if (m_search_task != NONE)
	{
		online_task_dispose(m_search_task);
		m_search_task = NONE;
	}
}

void c_matchmaking_seeker::release_qos_attempt(long seeker_qos_index)
{
	if (m_qos_attempt_index[seeker_qos_index] != NONE)
	{
		transport_qos_delete(m_qos_attempt_index[seeker_qos_index]);
		m_qos_attempt_index[seeker_qos_index] = NONE;
	}
}

bool c_matchmaking_seeker::can_join_session(s_available_matchmaking_session *available_session)
{
	bool can_join = true;
	match_assert(THIS_FILE, 766, available_session->valid);
	match_assert(THIS_FILE, 767, available_session->joinable);

	long minimum_skill_level;
	long mask;
	long maximum_skill_level;

	if (available_session->status_data_valid)
	{
		mask = available_session->status_data.squad_can_join_mask;
		minimum_skill_level = available_session->status_data.adjusted_minimum_skill_level;
		maximum_skill_level = available_session->status_data.maximum_skill_level;
	}
	else
	{
		match_assert(THIS_FILE, 777, available_session->advertised_session_valid);
		mask = available_session->advertised_session.attributes.title_attributes.can_join_mask;
		minimum_skill_level = available_session->advertised_session.attributes.title_attributes.minimum_skill_level;
		maximum_skill_level = available_session->advertised_session.attributes.title_attributes.maximum_skill_level;
	}

	if (can_join && available_session->status_data_valid &&
		!network_build_is_compatible(
			available_session->status_data.executable_type,
			available_session->status_data.executable_version,
			available_session->status_data.compatible_version))
	{
		can_join = false;
		long local_executable_type;
		long local_executable_version;
		long local_compatible_version;
		network_get_build_identifiers(&local_executable_type, &local_executable_version, &local_compatible_version);
		NETWORK_EVENT(_network_event_level_message, (
			"logic:matchmaking:seeker: #%d cannot join, wrong executable type/version (local %d/%d/%d, session %d/%d/%d)",
			available_session->index,
			local_executable_type,
			local_executable_version,
			local_compatible_version,
			available_session->status_data.executable_type,
			available_session->status_data.executable_version,
			available_session->status_data.compatible_version));
	}

	if (can_join)
	{
		s_transport_secure_address local_address;
		if (transport_secure_address_get(&local_address, NULL) &&
			csmemcmp(&local_address, &available_session->advertised_session.host_address, sizeof(s_transport_secure_address)) == 0)
		{
			can_join = false;
			NETWORK_EVENT(_network_event_level_message, (
				"logic:matchmaking:seeker: #%d cannot join, it is our own stale session (%s)",
				available_session->index,
				transport_secure_address_get_string(&available_session->advertised_session.host_address)));
		}
	}

	if (can_join && available_session->status_data_valid && m_hopper_is_clan_based)
	{
		match_assert(THIS_FILE, 827, m_squad_is_clan_based);
		match_assert(THIS_FILE, 828, clan_identifier_is_valid(&m_squad_clan_identifier));
		match_assert(THIS_FILE, 829, available_session->status_data.clan_count>0);
		for (long clan_index = 0; clan_index < available_session->status_data.clan_count; clan_index++)
		{
			if (csmemcmp(&available_session->status_data.clan_identifiers[clan_index], &m_squad_clan_identifier, sizeof(s_clan_identifier)) == 0)
			{
				can_join = false;
				NETWORK_EVENT(_network_event_level_message, (
					"logic:matchmaking:seeker: #%d cannot join, it is our own clan %s",
					available_session->index,
					clan_identifier_get_string(&m_squad_clan_identifier)));
			}
		}
	}

	if (can_join)
	{
		match_assert(THIS_FILE, 846, m_squad_player_count>0&&m_squad_player_count<=k_hopper_maximum_squad_size);
		if (((1 << (m_squad_player_count - 1)) & mask) == 0)
		{
			if (available_session->status_data_valid)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"logic:matchmaking:seeker: #%d cannot join, not enough space for our squad (status data: session players in-use/reserved/available/needed %d/%d/%d/%d, can-join-mask 0x%04X, squad count %d)",
					available_session->index,
					available_session->status_data.player_space_in_use,
					available_session->status_data.player_space_reserved,
					available_session->status_data.player_space_available,
					available_session->status_data.player_space_needed,
					mask,
					m_squad_player_count));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, (
					"logic:matchmaking:seeker: #%d cannot join, not enough space for our squad (advertised: can-join-mask 0x%04X, squad count %d)",
					available_session->index,
					mask,
					m_squad_player_count));
			}
			can_join = false;
		}
		if (m_query_minimum_skill_valid && minimum_skill_level < m_query_minimum_skill_level)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"logic:matchmaking:seeker: #%d can not join, %s minimum skill too low (session %d < our criteria %d)",
				available_session->index,
				available_session->status_data_valid ? "status-data" : "advertised",
				minimum_skill_level,
				m_query_minimum_skill_level));
			can_join = false;
		}
		if (m_query_maximum_skill_valid && maximum_skill_level > m_query_maximum_skill_level)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"logic:matchmaking:seeker: #%d can not join, %s maximum skill too high (session %d > our criteria %d)",
				available_session->index,
				available_session->status_data_valid ? "status-data" : "advertised",
				maximum_skill_level,
				m_query_maximum_skill_level));
			can_join = false;
		}
	}

	return can_join;
}

void c_matchmaking_seeker::update_status()
{
	match_assert(THIS_FILE, 949, m_search_active);
	match_assert(THIS_FILE, 950, m_session_storage!=NULL);
	match_assert(THIS_FILE, 951, m_saved_session_storage!=NULL);
	match_assert(THIS_FILE, 952, m_unsuitable_session_storage!=NULL);

	bool qos_in_progress = false;
	for (long seeker_qos_index = 0; seeker_qos_index < m_seeker_qos_attempt_count; seeker_qos_index++)
	{
		qos_in_progress |= m_qos_attempt_index[seeker_qos_index] != NONE;
	}

	if (m_search_result != _matchmaking_seeker_result_complete &&
		m_search_task == NONE &&
		!qos_in_progress &&
		!get_suitable_session(NULL))
	{
		bool search_again = false;
		m_total_sessions_searched += m_search_session_count;
		if (m_total_sessions_searched < g_network_configuration.logic.seeker.unsuitable_session_cache_count)
		{
			if (m_skill_level_tolerance == NONE)
			{
			}
			else if (m_skill_level_tolerance < m_maximum_skill_level_tolerance)
			{
				match_assert(THIS_FILE, 984, m_skill_level_tolerance>=0);
				m_skill_level_tolerance++;
				search_again = true;
			}
			else if (m_skill_level_tolerance == m_maximum_skill_level_tolerance && !m_hopper_is_ranked)
			{
				m_skill_level_tolerance = NONE;
				search_again = true;
			}
			match_assert(THIS_FILE, 1003, m_skill_level_tolerance==NONE||(m_skill_level_tolerance>=0&&m_skill_level_tolerance<=m_maximum_skill_level_tolerance));
			if (m_search_session_count == k_maximum_available_sessions)
			{
				search_again = true;
			}
		}

		if (!search_again)
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking:seeker: search task finished and qos task finished, matchmaking search complete"));
			m_search_result = _matchmaking_seeker_result_complete;
		}
		else
		{
			initiate_online_search();
		}
	}
}

void c_matchmaking_seeker::update_desirability()
{
	match_assert(THIS_FILE, 1029, m_search_active);
	match_assert(THIS_FILE, 1030, m_session_storage!=NULL);
	match_assert(THIS_FILE, 1031, m_saved_session_storage!=NULL);
	match_assert(THIS_FILE, 1032, m_unsuitable_session_storage!=NULL);

	if (csmemcmp(m_saved_session_storage, m_session_storage, m_session_storage_size) != 0)
	{
		s_available_matchmaking_session *available_session = m_session_storage;
		s_available_matchmaking_session *end = available_session + k_maximum_available_sessions;
		while (available_session < end)
		{
			available_session->desirability = 0;
			if (available_session->valid && available_session->joinable && !can_join_session(available_session))
			{
				available_session->joinable = false;
			}

			if (available_session->valid && available_session->joinable)
			{
				long average_skill_level;
				long squad_players_needed;
				long adjusted_wait_time;

				if (available_session->status_data_valid)
				{
					s_network_matchmaking_status_data *status_data = &available_session->status_data;
					average_skill_level = status_data->average_skill_level;
					squad_players_needed = status_data->player_space_needed;
					adjusted_wait_time = status_data->creation_time;
				}
				else
				{
					s_title_advertisement_attributes *matchmaking_data = &available_session->advertised_session.attributes.title_attributes;
					match_assert(THIS_FILE, 1077, available_session->advertised_session_valid);
					average_skill_level = matchmaking_data->average_skill_level;
					squad_players_needed = matchmaking_data->players_needed;
					adjusted_wait_time = matchmaking_data->elapsed_time;
				}

				available_session->skill_level_difference = abs(average_skill_level - m_squad_average_skill_level);
				if (available_session->skill_level_difference <= g_network_configuration.logic.seeker.average_skill_range_for_desirability_bonus)
				{
					long desirability_step = (g_network_configuration.logic.seeker.maximum_average_skill_desirability_bonus - g_network_configuration.logic.seeker.minimum_average_skill_desirability_bonus) / (g_network_configuration.logic.seeker.average_skill_range_for_desirability_bonus + 1);
					long skill_bonus = g_network_configuration.logic.seeker.maximum_average_skill_desirability_bonus - desirability_step * available_session->skill_level_difference;
					available_session->desirability += skill_bonus;
				}

				if (squad_players_needed == m_squad_player_count)
				{
					available_session->desirability += g_network_configuration.logic.seeker.needed_party_size_desirability_bonus;
				}

				available_session->wait_time = PIN(adjusted_wait_time, 0, g_network_configuration.logic.seeker.maximum_wait_time_for_desirability_bonus);
				available_session->desirability = (long)(available_session->wait_time * g_network_configuration.logic.seeker.wait_time_desirability_bonus_factor + available_session->desirability);

				if (available_session->status_data_valid)
				{
					if ((available_session->status_data.best_host_estimated_downstream_bandwidth < g_network_configuration.bandwidth.good_host_downstream_bandwidth_bps ||
						available_session->status_data.best_host_estimated_upstream_bandwidth < g_network_configuration.bandwidth.good_host_upstream_bandwidth_bps) &&
						m_squad_best_host_downstream_bps >= g_network_configuration.bandwidth.good_host_downstream_bandwidth_bps &&
						m_squad_best_host_upstream_bps >= g_network_configuration.bandwidth.good_host_upstream_bandwidth_bps)
					{
						available_session->desirability += g_network_configuration.logic.seeker.good_host_desirability_bonus;
					}

					match_assert(THIS_FILE, 1125, m_squad_language>=0&&m_squad_language<k_language_count);
					match_assert(THIS_FILE, 1126, available_session->status_data.language>=0&&available_session->status_data.language<k_language_count);
					available_session->desirability += g_network_configuration.logic.seeker.language_desirability_bonus[m_squad_language][available_session->status_data.language];
				}

				if (available_session->qos_completed[_transport_qos_type_default])
				{
					long ping_msec = available_session->qos_result.ping_msec_median;
					long const interval_count = k_ping_interval_count;
					long const interval_size = k_ping_interval_size;
					real ping_interval_pos = (real)ping_msec / (real)interval_size;
					ping_interval_pos = PIN(ping_interval_pos, 0.0f, 9.0f);
					long ping_interval = (long)ping_interval_pos;
					ping_interval_pos -= (real)ping_interval;
					match_assert(THIS_FILE, 1150, ping_interval>=0&&ping_interval<=k_ping_interval_count);
					match_assert(THIS_FILE, 1151, ping_interval_pos>=0.0f&&ping_interval_pos<=1.0f);
					long interval_bonus;
					if (ping_interval < interval_count)
					{
						interval_bonus = (long)interpolate_linear(
							(real)g_network_configuration.logic.seeker.ping_desirability_bonus[ping_interval],
							(real)g_network_configuration.logic.seeker.ping_desirability_bonus[ping_interval + 1],
							ping_interval_pos);
					}
					else
					{
						interval_bonus = g_network_configuration.logic.seeker.ping_desirability_bonus[interval_count];
					}
					available_session->desirability += interval_bonus;
				}
			}
			available_session++;
		}

		qsort_elements(m_session_storage, k_maximum_available_sessions, sizeof(s_available_matchmaking_session), compare_available_matchmaking_sessions, NULL);

		e_network_connectivity_model_region region = _network_connectivity_model_region_none;
		region = network_connectivity_model_get_local_region();
		NETWORK_EVENT(_network_event_level_message, (
			"logic:matchmaking:seeker: available session desirability updated: local region=%d, best host down/up=%d/%d, skill min/max %d/%d, squad size %d, language '%s'",
			region,
			m_squad_best_host_downstream_bps / 1024,
			m_squad_best_host_upstream_bps / 1024,
			m_query_minimum_skill_valid ? m_query_minimum_skill_level : NONE,
			m_query_maximum_skill_valid ? m_query_maximum_skill_level : NONE,
			m_squad_player_count,
			get_language_display_name(m_squad_language)));

		available_session = m_session_storage;
		while (available_session < end)
		{
			if (available_session->valid)
			{
				s_available_matchmaking_session *saved_session = NULL;
				for (long j = 0; j < k_maximum_available_sessions; j++)
				{
					s_available_matchmaking_session *candidate = &m_saved_session_storage[j];
					if (candidate->valid && candidate->index == available_session->index)
					{
						saved_session = candidate;
						break;
					}
				}

				if (saved_session == NULL || csmemcmp(saved_session, available_session, sizeof(s_available_matchmaking_session)) != 0)
				{
					long session_ping;
					long squad_can_join_mask;
					long region;
					long minimum_skill_level;
					char address_string[256];
					long maximum_skill;
					long downstream_rate;
					long required_players;
					long upstream_rate;
					long average_skill_level;
					long language;

					downstream_rate = NONE;
					upstream_rate = NONE;
					region = NONE;
					session_ping = NONE;
					required_players = NONE;
					minimum_skill_level = NONE;
					maximum_skill = NONE;
					average_skill_level = NONE;
					squad_can_join_mask = 0;
					language = NONE;

					transport_secure_address_to_string(&available_session->advertised_session.host_address, address_string, sizeof(address_string), true, false);
					if (available_session->qos_completed[_transport_qos_type_default])
					{
						session_ping = available_session->qos_result.ping_msec_median;
					}
					if (available_session->qos_completed[_transport_qos_type_default] || available_session->qos_completed[_transport_qos_type_probe_only])
					{
						downstream_rate = available_session->status_data.best_host_estimated_downstream_bandwidth / 1024;
						upstream_rate = available_session->status_data.best_host_estimated_upstream_bandwidth / 1024;
						required_players = available_session->status_data.player_space_needed;
						squad_can_join_mask = available_session->status_data.squad_can_join_mask;
						minimum_skill_level = available_session->status_data.minimum_skill_level;
						maximum_skill = available_session->status_data.maximum_skill_level;
						average_skill_level = available_session->status_data.average_skill_level;
						language = available_session->status_data.language;
						region = available_session->status_data.region;
					}
					else
					{
						required_players = available_session->advertised_session.attributes.title_attributes.players_needed;
						squad_can_join_mask = available_session->advertised_session.attributes.title_attributes.can_join_mask;
						minimum_skill_level = available_session->advertised_session.attributes.title_attributes.minimum_skill_level;
						maximum_skill = available_session->advertised_session.attributes.title_attributes.maximum_skill_level;
						average_skill_level = available_session->advertised_session.attributes.title_attributes.average_skill_level;
					}
					NETWORK_EVENT(_network_event_level_message, (
						"logic:matchmaking:seeker:   #%d %s session %s, address=%s %s-qos, desirability=%d, skill level difference=%d, # plyrs needed=%d, wait time=%d, ping=%d, region=%d, best host down/up=%d/%d,  skil min/max/avg %d/%d/%d, squad can join mask 0x%08x, language '%s'",
						available_session->index,
						available_session->unsuitable ? "unsuitable" : (available_session->joinable ? "available" : "non-joinable"),
						transport_secure_identifier_get_string(&available_session->advertised_session.id),
						address_string,
						available_session->qos_completed[_transport_qos_type_default] ? "full" : (available_session->qos_completed[_transport_qos_type_probe_only] ? "probe" : "no"),
						available_session->desirability,
						available_session->skill_level_difference,
						required_players,
						available_session->wait_time,
						session_ping,
						region,
						downstream_rate,
						upstream_rate,
						minimum_skill_level,
						maximum_skill,
						average_skill_level,
						squad_can_join_mask,
						language != NONE ? get_language_display_name((e_language)language) : "unknown"));
				}
			}
			available_session++;
		}

		csmemcpy(m_saved_session_storage, m_session_storage, m_session_storage_size);
	}
}

static bool compare_available_matchmaking_sessions(void const *a, void const *b, void const *context)
{
	s_available_matchmaking_session const *session_a = (s_available_matchmaking_session const *)a;
	s_available_matchmaking_session const *session_b = (s_available_matchmaking_session const *)b;

	if (session_a->desirability < session_b->desirability)
	{
		return true;
	}
	if (session_a->desirability > session_b->desirability)
	{
		return false;
	}

	if (session_a->qos_completed[_transport_qos_type_default])
	{
		if (session_a->qos_result.ping_msec_median > session_b->qos_result.ping_msec_median)
		{
			return true;
		}
		if (session_a->qos_result.ping_msec_median < session_b->qos_result.ping_msec_median)
		{
			return false;
		}
	}

	if (session_a->skill_level_difference > session_b->skill_level_difference)
	{
		return true;
	}
	if (session_a->skill_level_difference < session_b->skill_level_difference)
	{
		return false;
	}

	if (session_a->status_data.player_space_needed > session_b->status_data.player_space_needed)
	{
		return true;
	}
	if (session_a->status_data.player_space_needed < session_b->status_data.player_space_needed)
	{
		return false;
	}

	return false;
}

void c_matchmaking_seeker::unsuitable_session_array_add(s_transport_secure_identifier const *session_id)
{
	match_assert(THIS_FILE, 1305, m_unsuitable_session_storage!=NULL);

	if (!unsuitable_session_array_find(session_id) &&
		m_unsuitable_session_count < m_maximum_unsuitable_session_count)
	{
		csmemcpy(&m_unsuitable_session_storage[m_unsuitable_session_count], session_id, sizeof(s_transport_secure_identifier));
		m_unsuitable_session_count++;
	}
}

bool c_matchmaking_seeker::unsuitable_session_array_find(s_transport_secure_identifier const *session_id)
{
	bool found = false;
	match_assert(THIS_FILE, 1321, m_unsuitable_session_storage!=NULL);

	for (long i = 0; i < m_unsuitable_session_count && !found; i++)
	{
		if (csmemcmp(&m_unsuitable_session_storage[i], session_id, sizeof(s_transport_secure_identifier)) == 0)
		{
			found = true;
		}
	}

	return found;
}

void c_matchmaking_seeker::mark_available_session_unsuitable(s_available_matchmaking_session *available_session)
{
	match_assert(THIS_FILE, 1337, m_search_active);
	match_assert(THIS_FILE, 1338, m_unsuitable_session_storage!=NULL);
	match_assert(THIS_FILE, 1340, available_session);
	match_assert(THIS_FILE, 1341, available_session->valid);

	if (!available_session->unsuitable)
	{
		available_session->unsuitable = true;
		available_session->joinable = false;
		unsuitable_session_array_add(&available_session->advertised_session.id);
	}
}

void c_matchmaking_seeker::mark_session_unsuitable(s_suitable_matchmaking_session const *session)
{
	if (m_search_active)
	{
		s_available_matchmaking_session *available_session = m_session_storage;
		s_available_matchmaking_session *end = available_session + k_maximum_available_sessions;
		match_assert(THIS_FILE, 1360, m_session_storage!=NULL);

		while (available_session < end)
		{
			if (available_session->valid &&
				available_session->qos_completed[_transport_qos_type_default] &&
				csmemcmp(&session->session_id, &available_session->status_data.session_id, sizeof(s_transport_secure_identifier)) == 0)
			{
				mark_available_session_unsuitable(available_session);
				break;
			}
			available_session++;
		}
	}
}

void c_matchmaking_seeker::get_status(
	long *out_current_tolerance,
	long *out_maximum_tolerance,
	long *out_session_count,
	long *out_player_count)
{
	if (m_search_active)
	{
		long current_tolerance = m_skill_level_tolerance;
		long maximum_tolerance = m_maximum_skill_level_tolerance;
		if (m_hopper_is_ranked)
		{
			maximum_tolerance = m_maximum_skill_level_tolerance;
			current_tolerance = m_skill_level_tolerance;
		}
		else
		{
			maximum_tolerance = m_maximum_skill_level_tolerance + 1;
			current_tolerance = m_skill_level_tolerance != NONE ? m_skill_level_tolerance : m_maximum_skill_level_tolerance;
		}

		long session_count;
		long matching_players;
		s_available_matchmaking_session *available_session = m_session_storage;
		s_available_matchmaking_session *end = available_session + k_maximum_available_sessions;
		session_count = 0;
		matching_players = 0;
		while (available_session < end)
		{
			if (available_session->valid)
			{
				session_count++;
				matching_players += available_session->advertised_session.attributes.public_filled;
			}
			available_session++;
		}

		*out_current_tolerance = current_tolerance;
		*out_maximum_tolerance = maximum_tolerance;
		*out_session_count = session_count;
		*out_player_count = matching_players;
	}
}

bool c_matchmaking_seeker::get_suitable_session(s_suitable_matchmaking_session *suitable_session_out)
{
	bool session_found = false;
	s_available_matchmaking_session *suitable_session = NULL;
	long joinable_count = 0;
	long suitable_count = 0;
	long qos_complete_count = 0;

	if (m_search_active)
	{
		s_available_matchmaking_session *available_session = m_session_storage;
		s_available_matchmaking_session *end = available_session + k_maximum_available_sessions;
		match_assert(THIS_FILE, 1441, m_session_storage!=NULL);

		while (available_session < end)
		{
			if (available_session->valid && available_session->joinable)
			{
				joinable_count++;
				if (available_session->qos_completed[_transport_qos_type_default])
				{
					qos_complete_count++;
					if (available_session->desirability >= m_minimum_suitable_desirability)
					{
						suitable_count++;
						if (suitable_session == NULL)
						{
							suitable_session = available_session;
						}
						else
						{
							match_assert(THIS_FILE, 1464, suitable_session->desirability >= available_session->desirability);
						}
					}
				}
			}
			available_session++;
		}
	}

	if (suitable_session != NULL)
	{
		bool ready_to_return = false;
		if (qos_complete_count == joinable_count)
		{
			ready_to_return = true;
		}
		else if (network_time_since(m_search_start_time) > g_network_configuration.logic.seeker.full_qos_timeout_msec &&
			(qos_complete_count >= (long)(joinable_count * g_network_configuration.logic.seeker.minimum_qos_complete_fraction) ||
			 qos_complete_count >= g_network_configuration.logic.seeker.minimum_qos_complete_count))
		{
			ready_to_return = true;
		}

		if (ready_to_return)
		{
			match_assert(THIS_FILE, 1500, can_join_session(suitable_session));
			if (suitable_session_out != NULL)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"logic:matchmaking:seeker: returning suitable session %s, desirability=%d",
					transport_secure_identifier_get_string(&suitable_session->advertised_session.id),
					suitable_session->desirability));
				csmemset(suitable_session_out, 0, sizeof(s_suitable_matchmaking_session));
				suitable_session_out->platform = (e_transport_platform)suitable_session->status_data.platform;
				suitable_session_out->session_id = suitable_session->status_data.session_id;
				suitable_session_out->session_key = suitable_session->status_data.session_key;
				suitable_session_out->host_address = suitable_session->status_data.host_address;
				suitable_session_out->ping_msec = suitable_session->qos_result.ping_msec_median;
			}
			session_found = true;
		}
	}

	return session_found;
}
