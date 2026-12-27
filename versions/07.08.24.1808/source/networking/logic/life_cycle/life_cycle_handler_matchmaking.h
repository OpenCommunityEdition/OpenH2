#ifndef __LIFE_CYCLE_HANDLER_MATCHMAKING_H__
#define __LIFE_CYCLE_HANDLER_MATCHMAKING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/logic_matchmaking.h"

/* ---------- types */

class c_life_cycle_state_handler_matchmaking :
	public c_life_cycle_state_handler
{
public:
	void initialize(c_life_cycle_state_manager *manager);
	void dispose();
	bool begin();
	void abort();
	long get_status() const;
	bool in_progress() const;
	bool failed() const;
	bool aborted() const;
	bool succeeded() const;
	long update_matchmaker();
	virtual bool update();
	virtual void enter(c_life_cycle_state_handler *from, long entry_data_size, void *entry_data);
	virtual void exit(c_life_cycle_state_handler *to);
	virtual char const *get_state_string() { return "matchmaking"; }

private:
	c_matchmaker m_matchmaker;
};

#endif // __LIFE_CYCLE_HANDLER_MATCHMAKING_H__
