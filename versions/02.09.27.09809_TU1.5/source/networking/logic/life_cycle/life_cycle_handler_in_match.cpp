/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_options.h"
#include "networking/logic/life_cycle/life_cycle_handler_in_game.h"
#include "networking/logic/life_cycle/life_cycle_handler_in_match.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/network_event.h"
#include "networking/network_time.h"
#include "networking/session/network_session.h"
#include "simulation/simulation.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\life_cycle\\life_cycle_handler_in_match.cpp"

/* ---------- public code */

void c_life_cycle_state_handler_in_match::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	bool requires_group_session = true;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_in_match,
		requires_squad_session,
		requires_group_session);
	m_last_match_finished_time = 0;
	m_match_started_time = 0;
}

void c_life_cycle_state_handler_in_match::dispose()
{
	c_life_cycle_state_handler::dispose();
}

long c_life_cycle_state_handler_in_match::time_since_last_match_finished()
{
	long result = NONE;
	if (m_last_match_finished_time != 0)
	{
		result = network_time_since(m_last_match_finished_time);
	}
	return result;
}

long c_life_cycle_state_handler_in_match::time_since_match_started()
{
	long result = NONE;
	if (m_match_started_time != 0)
	{
		result = network_time_since(m_match_started_time);
	}
	return result;
}

bool c_life_cycle_state_handler_in_match::update()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *group_session = manager->get_group_session();
	c_network_session *squad_session = manager->get_active_squad_session();

	handled = c_life_cycle_state_handler::update();
	if (!handled && !manager->is_state_change_pending() && group_session->established())
	{
		if (group_session->session_mode() == _network_session_mode_in_game)
		{
			if (simulation_aborted())
			{
				NETWORK_EVENT(_network_event_level_message, ("lifecycle: simulation aborted, leaving group"));
				group_session->leave_session();

				if (squad_session->is_host())
				{
					NETWORK_EVENT(_network_event_level_message, ("lifecycle: simulation aborted, host returning squad to idle"));
					squad_session->session_mode_transition(_network_session_mode_idle);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("lifecycle: simulation aborted, peer must leave squad"));
					squad_session->leave_session();
				}
				handled = true;
			}
			else if (game_is_finished_immediate() && group_session->is_host())
			{
				group_session->session_mode_transition(_network_session_mode_post_game);
				handled = true;
			}
		}
		else if (group_session->session_mode() == _network_session_mode_post_game)
		{
			manager->request_state_change(_life_cycle_state_post_match, 0, NULL);
			handled = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"lifecycle:in-match: group session in unknown mode, leaving (%s)",
				group_session->get_mode_string()));
			group_session->leave_session();
			handled = true;
		}
	}

	return handled;
}

void c_life_cycle_state_handler_in_match::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *session = manager->get_group_session();

	match_assert(THIS_FILE, 144, entry_data_size==0);
	match_assert(THIS_FILE, 145, entry_data==NULL);

	c_life_cycle_state_handler::enter(from, 0, NULL);
	m_match_game_instance = NONE;

	if (c_life_cycle_state_handler_in_game::load_map(session, true))
	{
		m_match_game_instance = game_options_get()->game_instance;
		m_match_started_time = network_time_get();
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("lifecycle: failed to load map, leaving group"));
		session->leave_session();
	}
}

void c_life_cycle_state_handler_in_match::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);

	if (game_in_progress() && game_options_get()->game_instance == m_match_game_instance)
	{
		simulation_end();
	}

	m_last_match_finished_time = network_time_get();
}
