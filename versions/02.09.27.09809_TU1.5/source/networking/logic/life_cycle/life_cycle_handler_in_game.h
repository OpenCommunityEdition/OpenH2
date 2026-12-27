#ifndef __LIFE_CYCLE_HANDLER_IN_GAME_H__
#define __LIFE_CYCLE_HANDLER_IN_GAME_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"

/* ---------- forward declarations */

class c_network_session;

/* ---------- types */

class c_life_cycle_state_handler_in_game :
	public c_life_cycle_state_handler
{
	friend class c_life_cycle_state_handler_in_match;

public:
	void initialize(c_life_cycle_state_manager *manager);
	void dispose();
	virtual bool update();
	virtual void enter(c_life_cycle_state_handler *from, long entry_data_size, void *entry_data);
	virtual void exit(c_life_cycle_state_handler *to);
	virtual char const *get_state_string() { return "in-game"; }

private:
	void load_map_and_set_game_instance(c_network_session *squad_session);
	static bool load_map(c_network_session *session, bool is_match);

	unsigned __int64 m_game_instance;
};

#endif // __LIFE_CYCLE_HANDLER_IN_GAME_H__
