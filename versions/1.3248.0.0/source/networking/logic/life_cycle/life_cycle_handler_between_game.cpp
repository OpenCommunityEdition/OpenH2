#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_game_definitions.h"
#include "life_cycle_manager.h"
#include "life_cycle_handler_between_game.h"
#include "networking/network_event.h"
#include "networking/network_time.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_handler_between_game.cpp"

/* ---------- public code */

void c_life_cycle_state_handler_between_game::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_between_game,
		requires_squad_session);
	NETWORK_EVENT(_network_event_level_message, ("h2a2: c_life_cycle_state_handler_between_game::initialize"));
}

void c_life_cycle_state_handler_between_game::dispose()
{
	c_life_cycle_state_handler::dispose();
	NETWORK_EVENT(_network_event_level_message, ("h2a2: c_life_cycle_state_handler_between_game::dispose"));
}

void c_life_cycle_state_handler_between_game::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	match_assert(THIS_FILE, 42, entry_data_size==0);
	match_assert(THIS_FILE, 43, entry_data==NULL);
	c_life_cycle_state_handler::enter(from, 0, NULL);
	m_enter_time = network_time_get();
	m_unknown_24 = false;
	m_unknown_28 = NONE;
}
