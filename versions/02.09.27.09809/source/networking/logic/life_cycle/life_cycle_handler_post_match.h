#ifndef __LIFE_CYCLE_HANDLER_POST_MATCH_H__
#define __LIFE_CYCLE_HANDLER_POST_MATCH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"

/* ---------- types */

class c_life_cycle_state_handler_post_match :
	public c_life_cycle_state_handler
{
public:
	void initialize(c_life_cycle_state_manager *manager);
	void dispose();
	virtual bool update();
	virtual void enter(c_life_cycle_state_handler *from, long entry_data_size, void *entry_data);
	virtual void exit(c_life_cycle_state_handler *to);
	virtual char const *get_state_string() { return "post-match"; }
};

#endif // __LIFE_CYCLE_HANDLER_POST_MATCH_H__
