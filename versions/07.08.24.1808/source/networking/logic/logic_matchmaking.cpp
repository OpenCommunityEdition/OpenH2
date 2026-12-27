/* Finds a game for the user among the servers of the locator service: by the maps and game types that they played most, the connection, friends, favorites and the language. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "math/random_math.h"
#include "networking/logic/logic_matchmaking.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_search.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_time.h"
#include "networking/panorama/panorama.h"
#include "networking/panorama/panorama_favorites.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/panorama/panorama_user_history.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\logic\\logic_matchmaking.cpp"

/* ---------- code */

void c_matchmaker::initialize()
{
	m_status = _matchmaker_status_none;
	m_state = NULL;
	m_criteria.flags = 0;
	m_search_started = false;
	m_failed_search_count = 0;
	m_failed_join_count = 0;
	m_qos_start_timestamp = 0;
	m_join_start_timestamp = 0;

	match_assert(THIS_FILE, 31, k_maximum_matchmaking_candidates==g_network_configuration.logic.matchmaker.sessions_requested_from_service);

	csmemset(m_candidate_session_indices, NONE, sizeof(m_candidate_session_indices));
	m_candidate_count = 0;
	m_joining_session_index = NONE;
}

void c_matchmaker::dispose()
{
	stop();
}

bool c_matchmaker::start()
{
	match_assert(THIS_FILE, 58, m_state == NULL);
	match_assert(THIS_FILE, 59, !matchmaker_in_progress());

	if (m_state == NULL && !matchmaker_in_progress())
	{
		m_search_started = false;
		m_failed_search_count = 0;
		m_failed_join_count = 0;
		m_qos_start_timestamp = 0;
		m_join_start_timestamp = 0;
		m_status = _matchmaker_status_starting_search;
		m_state = &c_matchmaker::begin_search;
		m_joining_session_index = NONE;

		return true;
	}

	return false;
}

void c_matchmaker::abort()
{
	NETWORK_EVENT(_network_event_level_message, ("matchmaking: aborting..."));

	if (matchmaker_in_progress())
	{
		if (m_status == _matchmaker_status_joining)
		{
			network_life_cycle_join_abort();
		}

		m_status = _matchmaker_status_aborted;
	}

	stop();
}

long c_matchmaker::update()
{
	if (m_state != NULL)
	{
		(this->*m_state)();
	}

	return m_status;
}

long c_matchmaker::get_status() const
{
	return m_status;
}

bool c_matchmaker::matchmaker_in_progress() const
{
	return m_status >= _matchmaker_status_first_in_progress && m_status <= _matchmaker_status_last_in_progress;
}

bool c_matchmaker::matchmaker_failed() const
{
	return m_status >= _matchmaker_status_first_failure && m_status <= _matchmaker_status_last_failure;
}

bool c_matchmaker::matchmaker_aborted() const
{
	return m_status == _matchmaker_status_aborted;
}

bool c_matchmaker::matchmaker_succeeded() const
{
	return m_status == _matchmaker_status_succeeded;
}

void c_matchmaker::begin_search()
{
	bool search_started = m_search_started;

	if (search_started)
	{
		network_search_stop();
		m_search_started = false;
	}
	else
	{
		m_search_start_timestamp = network_time_get();
	}

	if (m_failed_search_count >= g_network_configuration.logic.matchmaker.maximum_failed_search_count)
	{
		NETWORK_EVENT(_network_event_level_error, ("matchmaking: search failed too many times (%u)", m_failed_search_count));
		m_status = _matchmaker_status_too_many_failed_searches;
		m_state = NULL;
	}
	else if (search_started && network_time_since(m_search_start_timestamp) >= g_network_configuration.logic.matchmaker.search_timeout_msec)
	{
		NETWORK_EVENT(_network_event_level_error, ("matchmaking: search time out hit (after %u failures)", m_failed_search_count));
		m_status = _matchmaker_status_search_timeout;
		m_state = NULL;
	}
	else
	{
		/* the second time anything will do */
		switch (m_failed_search_count)
		{
		case 0:
			build_criteria();
			break;
		case 1:
			csmemset(&m_criteria, 0, sizeof(m_criteria));
			break;
		default:
			match_unreachable(THIS_FILE, 189);
			break;
		}

		m_search_started = network_search_start(true, k_maximum_matchmaking_candidates, &m_criteria);
		if (m_search_started)
		{
			m_state = &c_matchmaker::wait_for_search;
			m_status = _matchmaker_status_searching;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("matchmaking: failed to start network search"));
			m_status = _matchmaker_status_search_not_started;
			m_state = NULL;
		}
	}
}

void c_matchmaker::wait_for_search()
{
	if (network_search_is_complete())
	{
		long session_count = network_search_session_count();

		if (session_count > 0)
		{
			m_qos_start_timestamp = network_time_get();
			m_state = &c_matchmaker::wait_for_qos;
			m_status = _matchmaker_status_waiting_for_qos;
			NETWORK_EVENT(_network_event_level_message, ("matchmaking: search found %u results, waiting for QOS information", session_count));
		}
		else
		{
			m_failed_search_count++;
			m_state = &c_matchmaker::begin_search;
			m_status = _matchmaker_status_starting_search;
			NETWORK_EVENT(_network_event_level_error, ("matchmaking: search found no matches, now failed %u times", m_failed_search_count));
		}
	}
	else if (network_time_since(m_search_start_timestamp) >= g_network_configuration.logic.matchmaker.search_timeout_msec)
	{
		NETWORK_EVENT(_network_event_level_error, ("matchmaking: search time out hit (after %u failures, 1 in progress)", m_failed_search_count));
		m_status = _matchmaker_status_search_timeout;
		abort();
	}
}

void c_matchmaker::wait_for_qos()
{
	bool proceed = false;

	if (network_time_since(m_qos_start_timestamp) > g_network_configuration.logic.matchmaker.qos_timeout_msec)
	{
		NETWORK_EVENT(_network_event_level_warning, ("matchmaking: insufficient QOS results received before timeout, proceeding with what we have"));
		proceed = true;
	}
	else
	{
		long result_count = 0;
		long session_count = network_search_session_count();

		for (long session_index = 0; session_index < session_count; session_index++)
		{
			s_available_session const *session = network_search_session(session_index);

			match_assert(THIS_FILE, 283, session != NULL);
			if (session != NULL && session->qos_successful)
			{
				result_count++;
			}
		}

		if (result_count >= g_network_configuration.logic.matchmaker.sufficient_qos_result_count || result_count == session_count)
		{
			NETWORK_EVENT(_network_event_level_message, ("matchmaking: sufficient QOS results received (%u/%u), proceeding", result_count, session_count));
			proceed = true;
		}
	}

	if (proceed)
	{
		m_join_start_timestamp = network_time_get();
		m_state = &c_matchmaker::join_next_session;
		m_status = _matchmaker_status_choosing_session;
	}
}

void c_matchmaker::join_next_session()
{
	if (m_joining_session_index == NONE)
	{
		long scores[k_maximum_matchmaking_candidates];

		m_candidate_count = MIN((unsigned long)k_maximum_matchmaking_candidates, network_search_session_count());

		c_panorama_friends const *friends_list = panorama_friends_get();
		c_panorama_favorites const *favorites_list = panorama_favorites_get();
		c_panorama_user_history const *history = panorama_user_history_get();

		for (long session_index = 0; session_index < m_candidate_count; session_index++)
		{
			scores[session_index] = score_session(network_search_session(session_index), history, friends_list, favorites_list);
		}

		sort_scores(scores, m_candidate_session_indices, m_candidate_count);

		NETWORK_EVENT(_network_event_level_message, ("---- MATCHMAKING OPTIONS ----"));
		for (long candidate_index = 0; candidate_index < m_candidate_count; candidate_index++)
		{
			s_available_session const *session = network_search_session(m_candidate_session_indices[candidate_index]);

			if (session != NULL)
			{
				if (session->status_data_valid)
				{
					NETWORK_EVENT(_network_event_level_message, ("%u. score:%d name:%S", candidate_index, scores[candidate_index], session->status_data.session_name));
				}
				else
				{
					/* the numbers were forgotten */
					NETWORK_EVENT(_network_event_level_message, ("%u. score:%d name:NAME INVALID"));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("%u. score:%d name:SESSION INVALID"));
			}
		}

		m_joining_session_index = 0;
	}
	else if (network_time_since(m_join_start_timestamp) < g_network_configuration.logic.matchmaker.join_timeout_msec)
	{
		m_joining_session_index++;

		if (m_joining_session_index >= network_search_session_count())
		{
			NETWORK_EVENT(_network_event_level_error, ("matchmaking: unsuccessfully tried to join all suitable sessions"));
			m_failed_search_count++;
			m_state = &c_matchmaker::begin_search;
			m_status = _matchmaker_status_starting_search;
			return;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("matchmaking: join timeout hit (after %u failed joins)", m_failed_join_count));
		m_status = _matchmaker_status_join_timeout;
		abort();
		return;
	}

	{
		s_player_identifier player_identifier = { 0 };
		wchar_t player_name[32] = { 0 };
		wchar_t const *player_names = player_name;
		s_player_configuration player_configuration;
		bool success;

		match_assert(THIS_FILE, 415, m_joining_session_index >= 0);

		success = network_session_interface_get_local_user_identifier(0, &player_identifier);
		match_assert(THIS_FILE, 418, success);

		success = network_session_interface_get_local_user_properties(0, NULL, &player_configuration, NULL, NULL);
		match_assert(THIS_FILE, 422, success);
		wcsncpy_s(player_name, player_configuration.name, _TRUNCATE);

		s_available_session const *session = network_search_session(m_candidate_session_indices[m_joining_session_index]);
		match_assert(THIS_FILE, 427, session);
		match_assert(THIS_FILE, 428, session->status_data_valid);

		if (success && session->status_data_valid)
		{
			if (!network_life_cycle_is_join_in_progress())
			{
				network_life_cycle_join_session(
					&session->status_data.session_id,
					&session->status_data.session_key,
					&session->status_data.host_address,
					&session->status_data,
					1,
					&player_identifier,
					&player_names);
				m_state = &c_matchmaker::wait_for_join;
				m_status = _matchmaker_status_joining;
				NETWORK_EVENT(_network_event_level_verbose, ("matchmaking: attempting to join session index %u", m_candidate_session_indices[m_joining_session_index]));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("matchmaking: cannot join because another join is already in progress!"));
				match_vassert(THIS_FILE, 462, false, "attempted matchmaking while another join was in progress");
			}
		}
		else
		{
			m_failed_search_count++;
			m_state = &c_matchmaker::begin_search;
			m_status = _matchmaker_status_starting_search;
			NETWORK_EVENT(_network_event_level_error, ("matchmaking: failed to find a session to join!"));
		}
	}
}

void c_matchmaker::wait_for_join()
{
	if (!network_life_cycle_is_join_in_progress())
	{
		e_life_cycle_join_result join_result = network_life_cycle_join_result();

		if (join_result == _life_cycle_join_result_success)
		{
			m_status = _matchmaker_status_succeeded;
			stop();
		}
		else
		{
			match_assert(THIS_FILE, 490, join_result != _life_cycle_join_result_aborted);
			match_assert(THIS_FILE, 491, join_result != _life_cycle_join_result_in_progress);

			m_failed_join_count++;
			m_state = &c_matchmaker::join_next_session;
			m_status = _matchmaker_status_choosing_session;
			NETWORK_EVENT(_network_event_level_warning, (
				"matchmaking: failed to join session index %u, reason: %u, new failure count: %u",
				m_joining_session_index,
				join_result,
				m_failed_join_count));
		}
	}
	else if (network_time_since(m_join_start_timestamp) >= g_network_configuration.logic.matchmaker.join_timeout_msec)
	{
		NETWORK_EVENT(_network_event_level_warning, ("matchmaking: join timeout hit (after %u failed joins, 1 in progress)", m_failed_join_count));
		m_status = _matchmaker_status_join_timeout;
		abort();
	}
}

void c_matchmaker::build_criteria()
{
	unsigned long games_in_history = panorama_user_history_get()->get_total_game_count();

	if (games_in_history >= g_network_configuration.logic.matchmaker.minimum_past_game_count)
	{
		select_game_type(games_in_history);
		select_map(games_in_history);
	}
}

void c_matchmaker::select_game_type(
	unsigned long games_in_history)
{
	long popular_game_types[k_maximum_matchmaking_game_types];
	long popular_game_type_counts[k_maximum_matchmaking_game_types];

	match_assert(THIS_FILE, 558, k_maximum_matchmaking_game_types==g_network_configuration.logic.matchmaker.past_game_types_to_consider);

	c_panorama_user_history const *history = panorama_user_history_get();
	unsigned long popular_game_type_count = k_maximum_matchmaking_game_types;
	long total_count = 0;
	long selected_game_type_index = NONE;

	history->get_most_played_game_types(popular_game_types, popular_game_type_counts, &popular_game_type_count);

	unsigned long game_type_index = 0;
	while (game_type_index < popular_game_type_count)
	{
		if (!is_significant(popular_game_type_counts[game_type_index], games_in_history))
		{
			if (game_type_index + 1 < popular_game_type_count)
			{
				csmemmove(
					&popular_game_types[game_type_index],
					&popular_game_types[game_type_index + 1],
					(popular_game_type_count - game_type_index - 1) * sizeof(popular_game_types[0]));
				csmemmove(
					&popular_game_type_counts[game_type_index],
					&popular_game_type_counts[game_type_index + 1],
					(popular_game_type_count - game_type_index - 1) * sizeof(popular_game_type_counts[0]));
			}
			popular_game_type_count--;
		}
		else
		{
			total_count += popular_game_type_counts[game_type_index];
			game_type_index++;
		}
	}

	if (popular_game_type_count != 0)
	{
		if (popular_game_type_count == 1)
		{
			selected_game_type_index = 0;
		}
		else
		{
			long random_value = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 616, 0, (short)total_count);

			for (game_type_index = 0; game_type_index < popular_game_type_count; game_type_index++)
			{
				random_value -= popular_game_type_counts[game_type_index];
				if (random_value < 0)
				{
					selected_game_type_index = game_type_index;
					break;
				}
			}

			match_assert(THIS_FILE, 628, selected_game_type_index!=NONE);
		}

		match_assert(THIS_FILE, 629, popular_game_types[selected_game_type_index]>=k_first_usable_game_engine_type);
		match_assert(THIS_FILE, 630, popular_game_types[selected_game_type_index]<=k_last_usable_game_engine_type);

		SET_FLAG(m_criteria.flags, _network_search_criteria_game_engine_bit, true);
		m_criteria.game.variant.game_engine_index = popular_game_types[selected_game_type_index];
	}
}

void c_matchmaker::select_map(
	unsigned long games_in_history)
{
	e_map_id popular_map_ids[k_maximum_matchmaking_maps];
	s_map_id popular_custom_map_ids[k_maximum_matchmaking_maps];
	long popular_map_counts[k_maximum_matchmaking_maps];

	match_assert(THIS_FILE, 642, k_maximum_matchmaking_maps==g_network_configuration.logic.matchmaker.past_maps_to_consider);

	c_panorama_user_history const *history = panorama_user_history_get();
	unsigned long popular_map_count = k_maximum_matchmaking_maps;
	long total_count = 0;
	long selected_map_index = NONE;

	history->get_most_played_maps(popular_map_ids, popular_custom_map_ids, popular_map_counts, &popular_map_count);

	unsigned long map_index = 0;
	while (map_index < popular_map_count)
	{
		if (!is_significant(popular_map_counts[map_index], games_in_history))
		{
			if (map_index + 1 < popular_map_count)
			{
				csmemmove(
					&popular_map_ids[map_index],
					&popular_map_ids[map_index + 1],
					(popular_map_count - map_index - 1) * sizeof(popular_map_ids[0]));
				csmemmove(
					&popular_custom_map_ids[map_index],
					&popular_custom_map_ids[map_index + 1],
					(popular_map_count - map_index - 1) * sizeof(popular_custom_map_ids[0]));
				csmemmove(
					&popular_map_counts[map_index],
					&popular_map_counts[map_index + 1],
					(popular_map_count - map_index - 1) * sizeof(popular_map_counts[0]));
			}
			popular_map_count--;
		}
		else
		{
			total_count += popular_map_counts[map_index];
			map_index++;
		}
	}

	if (popular_map_count != 0)
	{
		if (popular_map_count == 1)
		{
			selected_map_index = 0;
		}
		else
		{
			long random_value = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 704, 0, (short)total_count);

			for (map_index = 0; map_index < popular_map_count; map_index++)
			{
				random_value -= popular_map_counts[map_index];
				if (random_value < 0)
				{
					selected_map_index = map_index;
					break;
				}
			}

			match_assert(THIS_FILE, 716, selected_map_index!=NONE);
		}

		m_criteria.game.map_id = popular_map_ids[selected_map_index];
		m_criteria.game.custom_map_id = popular_custom_map_ids[selected_map_index];
		SET_FLAG(m_criteria.flags, _network_search_criteria_map_bit, true);
	}
}

bool c_matchmaker::is_significant(
	unsigned long instances,
	unsigned long games_in_history) const
{
	match_assert(THIS_FILE, 729, instances>0);
	match_assert(THIS_FILE, 730, games_in_history>0);

	return 4 * instances >= games_in_history;
}

long c_matchmaker::score_session(
	s_available_session const *session,
	c_panorama_user_history const *history,
	c_panorama_friends const *friends_list,
	c_panorama_favorites const *favorites_list) const
{
	long game_type_bonus = 0;
	long map_bonus = 0;
	long ping_bonus = 0;
	long friend_bonus = 0;
	long server_bonus = 0;
	long player_count_bonus = 0;
	long language_bonus = 0;
	long game_type_count = 0;
	long map_count = 0;

	match_assert(THIS_FILE, 769, session != NULL);
	match_assert(THIS_FILE, 770, history != NULL);
	match_assert(THIS_FILE, 771, friends_list != NULL);
	match_assert(THIS_FILE, 772, favorites_list != NULL);
	match_assert(THIS_FILE, 773, session->status_data_valid);

	long game_count = session->status_data.games_included;
	for (long game_index = 0; game_index < game_count; game_index++)
	{
		game_type_count = history->get_game_type_game_count(session->status_data.games[game_index].variant.game_engine_index);
		map_count = history->get_map_game_count(session->status_data.games[game_index].map_id, &session->status_data.games[game_index].custom_map_id);
	}

	if (game_count > 1)
	{
		game_type_count /= game_count;
		map_count /= game_count;
	}

	game_type_bonus = game_type_count * g_network_configuration.logic.matchmaker.game_type_bonus_multiplier;
	game_type_bonus = PIN(game_type_bonus, 0, g_network_configuration.logic.matchmaker.maximum_game_type_bonus);
	map_bonus = map_count * g_network_configuration.logic.matchmaker.map_bonus_multiplier;
	map_bonus = PIN(map_bonus, 0, g_network_configuration.logic.matchmaker.maximum_map_bonus);

	if (session->qos_result.probes_sent > 0)
	{
		unsigned long ping_interval = session->qos_result.ping_msec_median / 50;
		if (!session->qos_successful
			|| session->qos_result.ping_msec_median < 0
			|| ping_interval >= NUMBEROF(g_network_configuration.logic.matchmaker.ping_bonus))
		{
			ping_interval = NUMBEROF(g_network_configuration.logic.matchmaker.ping_bonus) - 1;
		}
		ping_bonus = g_network_configuration.logic.matchmaker.ping_bonus[ping_interval];
	}
	else
	{
		ping_bonus = 0;
	}

	friend_bonus = friends_list->get_friend_count_in_session(&session->status_data.couch_session_id) * g_network_configuration.logic.matchmaker.friend_bonus;
	friend_bonus = MIN(friend_bonus, g_network_configuration.logic.matchmaker.maximum_friend_bonus);

	if (session->status_data.server_hosted)
	{
		server_bonus = g_network_configuration.logic.matchmaker.dedicated_server_bonus;
		if (favorites_list->is_favorite(&session->status_data.host_xuid))
		{
			server_bonus += g_network_configuration.logic.matchmaker.favorite_server_bonus;
		}
	}

	long player_count = session->status_data.current_private_players + session->status_data.current_public_players;
	player_count_bonus = g_network_configuration.logic.matchmaker.player_count_bonus[PIN(player_count, 0, NUMBEROF(g_network_configuration.logic.matchmaker.player_count_bonus) - 1)];

	e_language session_language = session->status_data.session_language;
	e_language language = get_current_language();
	if (VALID_INDEX(session_language, k_language_count))
	{
		language_bonus = g_network_configuration.logic.matchmaker.language_bonus[language][session_language];
	}

	long score = game_type_bonus + map_bonus + ping_bonus + friend_bonus + server_bonus + player_count_bonus + language_bonus;

	NETWORK_EVENT(_network_event_level_message, (
		"logic:matchmaking:scoring '%S': TOT:%d GT:%d MAP:%d QOS:%d FR:%d SRV:%d PLR:%d LNG:%d",
		session->status_data.session_name,
		score,
		game_type_bonus,
		map_bonus,
		ping_bonus,
		friend_bonus,
		server_bonus,
		player_count_bonus,
		language_bonus));

	return score;
}

/* the best one first */
void c_matchmaker::sort_scores(
	long *scores,
	long *session_indices,
	long session_count) const
{
	long session_index;

	for (session_index = 0; session_index < session_count; session_index++)
	{
		session_indices[session_index] = session_index;
	}

	for (session_index = 0; session_index < session_count; session_index++)
	{
		long score = scores[session_index];
		long insert_index = session_index;

		while (insert_index > 0 && scores[insert_index - 1] < score)
		{
			scores[insert_index] = scores[insert_index - 1];
			session_indices[insert_index] = session_indices[insert_index - 1];
			insert_index--;
		}

		scores[insert_index] = score;
		session_indices[insert_index] = session_index;
	}
}

void c_matchmaker::stop()
{
	if (m_search_started)
	{
		network_search_stop();
		m_search_started = false;
	}

	m_state = NULL;
}
