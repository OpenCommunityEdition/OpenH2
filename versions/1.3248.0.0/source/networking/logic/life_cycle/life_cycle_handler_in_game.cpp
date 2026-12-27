#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "life_cycle_handler_between_game.h"
#include "game/game.h"
#include "game/game_options.h"
#include "main/levels.h"
#include "main/main_game.h"
#include "life_cycle_handler_in_game.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/panorama/panorama_presence.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "shell/shell.h"
#include "simulation/simulation.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_handler_in_game.cpp"

void simulation_end(long reason);
bool h2a2_notify_game_exit();

/* ---------- public code */

void c_life_cycle_state_handler_in_game::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_in_game,
		requires_squad_session);
	NETWORK_EVENT(_network_event_level_message, ("h2a2: c_life_cycle_state_handler_in_game::initialize"));
}

void c_life_cycle_state_handler_in_game::dispose()
{
	c_life_cycle_state_handler::dispose();
	NETWORK_EVENT(_network_event_level_message, ("h2a2: c_life_cycle_state_handler_in_game::dispose"));
}

void c_life_cycle_state_handler_in_game::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 233, entry_data_size==0);
	match_assert(THIS_FILE, 234, entry_data==NULL);

	c_life_cycle_state_handler::enter(from, 0, NULL);
	load_map_and_set_game_instance(session);
	m_unknown_28 = NONE;
}

void c_life_cycle_state_handler_in_game::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);

	if (game_in_progress() && game_options_get()->game_instance == m_game_instance &&
		to->get_state() != _life_cycle_state_between_game)
	{
		simulation_end(0);
	}

	if (is_dedicated_server())
	{
		panorama_presence_set(_panorama_presence_server_post_game);
	}

	h2a2_notify_game_exit();
}
