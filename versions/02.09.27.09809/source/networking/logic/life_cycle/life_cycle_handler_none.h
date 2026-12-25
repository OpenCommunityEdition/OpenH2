#ifndef __LIFE_CYCLE_HANDLER_NONE_H__
#define __LIFE_CYCLE_HANDLER_NONE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"

/* ---------- types */

class c_life_cycle_state_handler_none :
	public c_life_cycle_state_handler
{
public:
	void initialize(c_life_cycle_state_manager *manager);
	void dispose();
	virtual bool update();
	virtual void enter(c_life_cycle_state_handler *from, long entry_data_size, void *entry_data);
	virtual void exit(c_life_cycle_state_handler *to);
	virtual char const *get_state_string() { return "none"; }
};

#endif // __LIFE_CYCLE_HANDLER_NONE_H__
