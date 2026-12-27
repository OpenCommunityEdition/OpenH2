/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/logic/life_cycle/life_cycle_handler_none.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/network_event.h"
#include "networking/session/network_session.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\life_cycle\\life_cycle_handler_none.cpp"

/* ---------- public code */

void c_life_cycle_state_handler_none::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = false;
	bool requires_group_session = false;

	c_life_cycle_state_handler::initialize(manager, _life_cycle_state_none, requires_squad_session, requires_group_session);
}

void c_life_cycle_state_handler_none::dispose()
{
	c_life_cycle_state_handler::dispose();
}

bool c_life_cycle_state_handler_none::update()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	if (!squad_session->disconnected() && !squad_session->leaving_session())
	{
		NETWORK_EVENT(_network_event_level_message, ("lifecycle: state none with a squad, entering pregame"));
		manager->request_state_change(_life_cycle_state_pre_game, 0, NULL);
	}
	else
	{
		c_network_session *group_session = manager->get_group_session();
		if (!group_session->disconnected() && !group_session->leaving_session())
		{
			NETWORK_EVENT(_network_event_level_message, ("lifecycle: state none with a group, leaving group"));
			group_session->leave_session();
		}
	}

	return handled;
}

void c_life_cycle_state_handler_none::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	match_assert(THIS_FILE, 58, entry_data_size==0);
	match_assert(THIS_FILE, 59, entry_data==NULL);

	c_life_cycle_state_handler::enter(from, 0, NULL);
}

void c_life_cycle_state_handler_none::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);
}
