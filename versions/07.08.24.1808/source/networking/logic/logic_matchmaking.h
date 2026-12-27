#ifndef __LOGIC_MATCHMAKING_H__
#define __LOGIC_MATCHMAKING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/locator/network_locator_search.h"

/* ---------- constants */

enum
{
	k_maximum_matchmaking_candidates = 16,
	k_maximum_matchmaking_game_types = 3,
	k_maximum_matchmaking_maps = 3
};

/* the names are ours, after the events that go with them */
enum e_matchmaker_status
{
	_matchmaker_status_none = 0,
	_matchmaker_status_succeeded,

	_matchmaker_status_starting_search,
	_matchmaker_status_first_in_progress = _matchmaker_status_starting_search,
	_matchmaker_status_searching,
	_matchmaker_status_waiting_for_qos,
	_matchmaker_status_choosing_session,
	_matchmaker_status_joining,
	_matchmaker_status_last_in_progress = _matchmaker_status_joining,

	_matchmaker_status_aborted,

	_matchmaker_status_too_many_failed_searches,
	_matchmaker_status_first_failure = _matchmaker_status_too_many_failed_searches,
	_matchmaker_status_search_timeout,
	_matchmaker_status_join_timeout,
	_matchmaker_status_search_not_started,
	_matchmaker_status_last_failure = _matchmaker_status_search_not_started
};

/* ---------- forward declarations */

class c_panorama_favorites;
class c_panorama_friends;
class c_panorama_user_history;

/* ---------- types */

/* Looks for a game that suits the user and joins it. Assertions name m_state and m_joining_session_index; the name of the class is ours, after the variable `matchmaker`, and so are most others. */
class c_matchmaker
{
public:
	void initialize();
	void dispose();
	bool start();
	void abort();
	long update();
	long get_status() const;
	bool matchmaker_in_progress() const;
	bool matchmaker_failed() const;
	bool matchmaker_aborted() const;
	bool matchmaker_succeeded() const;

private:
	void begin_search();
	void wait_for_search();
	void wait_for_qos();
	void join_next_session();
	void wait_for_join();
	void build_criteria();
	void select_game_type(unsigned long games_in_history);
	void select_map(unsigned long games_in_history);
	bool is_significant(unsigned long instances, unsigned long games_in_history) const;
	long score_session(s_available_session const *session, c_panorama_user_history const *history, c_panorama_friends const *friends_list, c_panorama_favorites const *favorites_list) const;
	void sort_scores(long *scores, long *session_indices, long session_count) const;
	void stop();

	void (c_matchmaker::*m_state)();
	long m_status;
	unsigned long m_failed_search_count;
	unsigned long m_failed_join_count;
	unsigned long m_search_start_timestamp;
	unsigned long m_qos_start_timestamp;
	unsigned long m_join_start_timestamp;
	bool m_search_started;
	s_network_search_criteria m_criteria;
	long m_candidate_session_indices[k_maximum_matchmaking_candidates];
	long m_candidate_count;
	long m_joining_session_index;
};

#endif // __LOGIC_MATCHMAKING_H__
