#ifndef __LOGIC_MATCHMAKING_SEEKER_H__
#define __LOGIC_MATCHMAKING_SEEKER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/multiplayer_game_hopper.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum e_matchmaking_seeker_result
{
	_matchmaking_seeker_result_complete = 0,
	_matchmaking_seeker_result_searching = 1,
	_matchmaking_seeker_result_search_ended = 2,
	_matchmaking_seeker_result_search_failed = 4,
	_matchmaking_seeker_result_qos_failed = 5,
};

/* ---------- forward declarations */

struct s_available_matchmaking_session;

/* ---------- types */

struct s_suitable_matchmaking_session
{
	e_transport_platform platform;
	s_transport_secure_identifier session_id;
	s_transport_secure_key session_key;
	s_transport_secure_address host_address;
	long ping_msec;
};

class c_matchmaking_seeker
{
public:
	void initialize();
	void dispose();
	void update();

	bool search_active() const
	{
		return m_search_active;
	}

	e_matchmaking_seeker_result get_result()
	{
		match_assert("..\\..\\source\\networking\\logic\\logic_matchmaking_seeker.h", 158, m_search_active);
		return m_search_result;
	}

	bool search_begin(
		e_network_game_hopper hopper,
		long player_count,
		long average_skill_level,
		long maximum_skill_level,
		long minimum_skill_level,
		long best_host_downstream_bps,
		long best_host_upstream_bps,
		s_clan_identifier *clan_identifier,
		e_language language);
	void search_end();
	void mark_session_unsuitable(s_suitable_matchmaking_session const *session);
	void get_status(long *out_current_tolerance, long *out_maximum_tolerance, long *out_session_count, long *out_player_count);
	bool get_suitable_session(s_suitable_matchmaking_session *suitable_session_out);

private:
	enum
	{
		k_minimum_seeker_qos_attempts = 2,
		k_maximum_seeker_qos_attempts = 10
	};

	static e_transport_qos_type get_qos_type(long seeker_qos_index);
	long get_maximum_qos_target_count(e_transport_qos_type qos_type);
	void update_search();
	void update_qos_send(long seeker_qos_index);
	void update_qos_receive(long seeker_qos_index);
	void initiate_online_search();
	void release_search_task();
	void release_qos_attempt(long seeker_qos_index);
	bool can_join_session(s_available_matchmaking_session *available_session);
	void update_status();
	void update_desirability();
	void unsuitable_session_array_add(s_transport_secure_identifier const *session_id);
	bool unsuitable_session_array_find(s_transport_secure_identifier const *session_id);
	void mark_available_session_unsuitable(s_available_matchmaking_session *available_session);

	long m_seeker_qos_attempt_count;
	bool m_search_active;
	unsigned long m_search_start_time;
	e_matchmaking_seeker_result m_search_result;
	long m_total_sessions_searched;
	e_network_game_hopper m_hopper;
	bool m_hopper_is_ranked;
	bool m_hopper_is_clan_based;
	long m_hopper_maximum_squad_size;
	long m_skill_level_tolerance;
	long m_maximum_skill_level_tolerance;
	bool m_query_maximum_skill_valid;
	long m_query_maximum_skill_level;
	bool m_query_minimum_skill_valid;
	long m_query_minimum_skill_level;
	long m_minimum_suitable_desirability;
	long m_squad_player_count;
	bool m_squad_is_clan_based;
	s_clan_identifier m_squad_clan_identifier;
	long m_squad_average_skill_level;
	long m_squad_maximum_skill_level;
	long m_squad_minimum_skill_level;
	long m_squad_best_host_downstream_bps;
	long m_squad_best_host_upstream_bps;
	long m_squad_minimum_match_skill_level;
	long m_squad_maximum_match_skill_level;
	long m_squad_adjusted_minimum_skill_level;
	e_language m_squad_language;
	long m_search_task;
	long m_qos_attempt_index[k_maximum_seeker_qos_attempts];
	long m_qos_attempt_count[k_maximum_seeker_qos_attempts];
	unsigned long m_qos_attempt_start_time[k_maximum_seeker_qos_attempts];
	long m_search_session_count;
	long m_session_storage_size;
	s_available_matchmaking_session *m_session_storage;
	s_available_matchmaking_session *m_saved_session_storage;
	long m_unsuitable_session_count;
	long m_maximum_unsuitable_session_count;
	long m_unsuitable_session_storage_size;
	s_transport_secure_identifier *m_unsuitable_session_storage;
};

#endif // __LOGIC_MATCHMAKING_SEEKER_H__
