/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/logic/life_cycle/life_cycle_handler_post_game.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/panorama/panorama_presence.h"
#include "networking/session/network_session.h"
#include "shell/shell.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\logic\\life_cycle\\life_cycle_handler_post_game.cpp"

/* ---------- public code */

void c_life_cycle_state_handler_post_game::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_post_game,
		requires_squad_session);
}

void c_life_cycle_state_handler_post_game::dispose()
{
	c_life_cycle_state_handler::dispose();
}

bool c_life_cycle_state_handler_post_game::update()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	handled = c_life_cycle_state_handler::update();
	if (!handled && !manager->is_state_change_pending())
	{
		if (squad_session->session_mode() == _network_session_mode_post_game)
		{
		}
		else
		{
			manager->request_state_change(_life_cycle_state_pre_game, 0, NULL);
			handled = true;
		}
	}

	return handled;
}

void c_life_cycle_state_handler_post_game::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	match_assert(THIS_FILE, 61, entry_data_size==0);
	match_assert(THIS_FILE, 62, entry_data==NULL);
	if (!is_dedicated_server())
	{
		panorama_presence_set(_panorama_presence_post_game);
	}
	c_life_cycle_state_handler::enter(from, 0, NULL);
}

void c_life_cycle_state_handler_post_game::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);
}
