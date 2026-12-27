#ifndef __LIFE_CYCLE_HANDLER_IN_MATCH_H__
#define __LIFE_CYCLE_HANDLER_IN_MATCH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"

/* ---------- types */

class c_life_cycle_state_handler_in_match :
	public c_life_cycle_state_handler
{
public:
	void initialize(c_life_cycle_state_manager *manager);
	void dispose();
	long time_since_last_match_finished();
	long time_since_match_started();
	virtual bool update();
	virtual void enter(c_life_cycle_state_handler *from, long entry_data_size, void *entry_data);
	virtual void exit(c_life_cycle_state_handler *to);
	virtual char const *get_state_string() { return "in-match"; }

private:
	dword m_last_match_finished_time;
	dword m_match_started_time;
	unsigned __int64 m_match_game_instance;
};

#endif // __LIFE_CYCLE_HANDLER_IN_MATCH_H__
