#ifndef __LIFE_CYCLE_HANDLER_START_MATCH_H__
#define __LIFE_CYCLE_HANDLER_START_MATCH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/network_logic.h"

/* ---------- forward declarations */

class c_network_session;

/* ---------- types */

class c_life_cycle_state_handler_start_match :
	public c_life_cycle_state_handler
{
public:
	void initialize(c_life_cycle_state_manager *manager);
	void dispose();
	e_life_cycle_matchmaking_result get_result() const;
	long get_countdown_timer() const;
	virtual bool update();
	virtual void enter(c_life_cycle_state_handler *from, long entry_data_size, void *entry_data);
	virtual void exit(c_life_cycle_state_handler *to);
	virtual char const *get_state_string() { return "start-match"; }

private:
	void set_unique_game_parameters(c_network_session *session);

	e_life_cycle_matchmaking_result m_result;
	bool m_attempted_delegation;
	bool m_require_random_delegation;
	bool m_host_migration_failed;
	dword m_countdown_start_time;
};

#endif // __LIFE_CYCLE_HANDLER_START_MATCH_H__
