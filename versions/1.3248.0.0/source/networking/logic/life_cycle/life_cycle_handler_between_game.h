#pragma once

#include "life_cycle_manager.h"

static e_life_cycle_state const _life_cycle_state_between_game = static_cast<e_life_cycle_state>(7);

class c_life_cycle_state_handler_between_game :
	public c_life_cycle_state_handler
{
public:
	void initialize(c_life_cycle_state_manager *manager);
	void dispose();
	virtual bool update();
	virtual void enter(c_life_cycle_state_handler *from, long entry_data_size, void *entry_data);
	virtual void exit(c_life_cycle_state_handler *to);
	virtual char const *get_state_string() { return "between-game"; }

private:
	unsigned long m_enter_time;
	bool m_unknown_24;
	long m_unknown_28;
};
