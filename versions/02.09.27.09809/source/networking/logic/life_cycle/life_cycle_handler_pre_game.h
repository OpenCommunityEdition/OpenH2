#ifndef __LIFE_CYCLE_HANDLER_PRE_GAME_H__
#define __LIFE_CYCLE_HANDLER_PRE_GAME_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"

/* ---------- forward declarations */

class c_life_cycle_state_handler_matchmaking;

/* ---------- types */

class c_life_cycle_state_handler_pre_game :
	public c_life_cycle_state_handler
{
public:
	void initialize(c_life_cycle_state_manager *manager, c_life_cycle_state_handler_matchmaking *matchmaking_handler);
	void dispose();
	virtual bool update();
	virtual void enter(c_life_cycle_state_handler *from, long entry_data_size, void *entry_data);
	virtual void exit(c_life_cycle_state_handler *to);
	virtual char const *get_state_string() { return "pre-game"; }

private:
	bool leader_update_countdown();
	bool host_update_countdown();

	c_life_cycle_state_handler_matchmaking *m_matchmaking_handler;
	dword m_last_countdown_timestamp;
	long m_last_countdown_timer;
	dword m_game_start_timestamp;
};

#endif // __LIFE_CYCLE_HANDLER_PRE_GAME_H__
