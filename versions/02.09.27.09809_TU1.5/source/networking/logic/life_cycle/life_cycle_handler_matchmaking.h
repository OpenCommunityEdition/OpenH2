#ifndef __LIFE_CYCLE_HANDLER_MATCHMAKING_H__
#define __LIFE_CYCLE_HANDLER_MATCHMAKING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/multiplayer_game_hopper.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/logic_matchmaking_composition.h"
#include "networking/logic/logic_matchmaking_seeker.h"
#include "networking/logic/network_logic.h"

/* ---------- forward declarations */

struct s_network_squad_composition;

/* ---------- types */

class c_life_cycle_state_handler_matchmaking :
	public c_life_cycle_state_handler
{
public:
	void initialize(c_life_cycle_state_manager *manager);
	void dispose();
	void begin();
	bool abort();
	bool get_gathering_player_info(long *out_player_count, long *out_maximum_player_count, long *out_minimum_player_count) const;
	e_life_cycle_matchmaking_result get_result() const;
	e_life_cycle_matchmaking_progress get_progress() const;
	virtual bool update();
	virtual void enter(c_life_cycle_state_handler *from, long entry_data_size, void *entry_data);
	virtual void exit(c_life_cycle_state_handler *to);
	virtual char const *get_state_string() { return "matchmaking"; }

private:
	struct s_squad_host_state
	{
		bool initialized;
		e_network_game_hopper hopper;
		c_hopper_configuration hopper_configuration;
		c_network_matchmaking_composition matchmaking_composition;
		long target_player_count;
		bool clan_based;
		s_clan_identifier clan_identifier;
		long best_host_downstream_bps;
		long best_host_upstream_bps;
		bool stats_valid;
		long maximum_skill_level;
		long minimum_skill_level;
		long average_skill_level;
	};

	void check_leave_group();
	void begin_search();
	void end_search(bool success);
	void begin_gather();
	void end_gather(bool success);
	bool update_start();
	bool update_searching();
	bool update_joining();
	bool update_waiting();
	bool update_slave();
	bool update_creating();
	bool update_gathering();
	bool update_ready();
	void check_join_remote_group();
	bool check_group_session_mode();
	void set_player_properties(e_network_game_hopper hopper, s_network_squad_composition const *squad_composition, long const *team_assignments);
	bool is_match_arbitrated();
	void check_arbitration_registration();
	void squad_host_check_arbitration();
	void squad_host_initialize_state();
	void squad_host_check_membership();

	bool m_squad_host;
	s_squad_host_state m_squad_host_state;
	dword m_enter_time;
	dword m_search_start_seconds;
	long m_search_timeout_random_offset;
	dword m_waiting_start_time;
	long m_gather_timeout_random_offset;
	e_life_cycle_matchmaking_result m_matchmaking_result;
	c_matchmaking_seeker m_matchmaking_seeker;
	s_suitable_matchmaking_session m_suitable_session;
	bool m_gather_active;
	dword m_gather_start_time;
	long m_gather_player_count;
	dword m_gather_progress_time;
	dword m_gather_delay_log_time;
	bool m_search_active;
	dword m_search_start_time;
	long m_gather_attempts;
	long m_gather_successes;
	long m_gather_total_time;
	long m_search_attempts;
	long m_search_successes;
	long m_search_total_time;
};

#endif // __LIFE_CYCLE_HANDLER_MATCHMAKING_H__
