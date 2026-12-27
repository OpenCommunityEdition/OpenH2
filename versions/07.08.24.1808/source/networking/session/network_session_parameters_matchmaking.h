#ifndef __NETWORK_SESSION_PARAMETERS_MATCHMAKING_H__
#define __NETWORK_SESSION_PARAMETERS_MATCHMAKING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_network_matchmaking_state
{
	_network_matchmaking_state_none = 0,
	_network_matchmaking_state_searching,
	_network_matchmaking_state_gathering_waiting_for_players,
	_network_matchmaking_state_gathering_waiting_to_start,
	_network_matchmaking_state_gathering_waiting_for_map_load,
	k_network_matchmaking_state_count
};

enum
{
	k_maximum_network_matchmaking_searching_iterations = 15,
	k_maximum_network_matchmaking_searching_games_found = 63,
	k_maximum_network_matchmaking_searching_players_in_games_found = 1023,
	k_maximum_network_matchmaking_gathering_give_up_time_seconds = 1023,
	k_maximum_network_matchmaking_gathering_start_time_seconds = 1023
};

/* ---------- types */

class c_network_matchmaking_state
{
public:
	bool valid() const;
	void clear();
	void set_searching(long current_iteration, long maximum_iteration, long games_found, long players_in_games_found);
	void set_gathering_waiting_for_players(long give_up_time_seconds);
	void set_gathering_waiting_to_start(long start_time_seconds);
	void set_gathering_waiting_for_map_load();

	long m_state;
	long m_searching_current_iteration;
	long m_searching_maximum_iteration;
	long m_searching_games_found;
	long m_searching_players_in_games_found;
	long m_gathering_give_up_time_seconds;
	long m_gathering_start_time_seconds;
};

/* ---------- inline functions */

inline void c_network_matchmaking_state::clear()
{
	m_state = _network_matchmaking_state_none;
	m_searching_current_iteration = 0;
	m_searching_maximum_iteration = 0;
	m_searching_games_found = 0;
	m_searching_players_in_games_found = 0;
	m_gathering_give_up_time_seconds = 0;
	m_gathering_start_time_seconds = 0;
}

inline void c_network_matchmaking_state::set_gathering_waiting_for_players(long give_up_time_seconds)
{
	clear();
	m_state = _network_matchmaking_state_gathering_waiting_for_players;
	m_gathering_give_up_time_seconds = PIN(give_up_time_seconds, 0, k_maximum_network_matchmaking_gathering_give_up_time_seconds);
}

inline void c_network_matchmaking_state::set_gathering_waiting_to_start(long start_time_seconds)
{
	clear();
	m_state = _network_matchmaking_state_gathering_waiting_to_start;
	m_gathering_start_time_seconds = PIN(start_time_seconds, 0, k_maximum_network_matchmaking_gathering_start_time_seconds);
}

inline void c_network_matchmaking_state::set_searching(long current_iteration, long maximum_iteration, long games_found, long players_in_games_found)
{
	clear();
	m_state = _network_matchmaking_state_searching;
	m_searching_current_iteration = PIN(current_iteration, 0, k_maximum_network_matchmaking_searching_iterations);
	m_searching_maximum_iteration = PIN(maximum_iteration, 0, k_maximum_network_matchmaking_searching_iterations);
	m_searching_games_found = PIN(games_found, 0, k_maximum_network_matchmaking_searching_games_found);
	m_searching_players_in_games_found = PIN(players_in_games_found, 0, k_maximum_network_matchmaking_searching_players_in_games_found);
}

inline void c_network_matchmaking_state::set_gathering_waiting_for_map_load()
{
	clear();
	m_state = _network_matchmaking_state_gathering_waiting_for_map_load;
}

#endif // __NETWORK_SESSION_PARAMETERS_MATCHMAKING_H__
