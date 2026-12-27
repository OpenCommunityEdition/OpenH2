/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files_windows.h"
#include "game/multiplayer_game_hopper.h"
#include "networking/logic/life_cycle/life_cycle_handler_matchmaking.h"
#include "networking/logic/life_cycle/life_cycle_handler_pre_game.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\life_cycle\\life_cycle_handler_pre_game.cpp"

/* ---------- public code */

void c_life_cycle_state_handler_pre_game::initialize(
	c_life_cycle_state_manager *manager,
	c_life_cycle_state_handler_matchmaking *matchmaking_handler)
{
	bool requires_squad_session = true;
	bool requires_group_session = false;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_pre_game,
		requires_squad_session,
		requires_group_session);
	m_matchmaking_handler = matchmaking_handler;
}

void c_life_cycle_state_handler_pre_game::dispose()
{
	c_life_cycle_state_handler::dispose();
}

bool c_life_cycle_state_handler_pre_game::update()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	handled = c_life_cycle_state_handler::update();
	if (!handled && !manager->is_state_change_pending())
	{
		switch (squad_session->session_mode())
		{
		case _network_session_mode_none:
			if (squad_session->joining_session())
			{
			}
			else
			{
				manager->request_state_change(_life_cycle_state_none, 0, NULL);
			}
			break;

		case _network_session_mode_post_game:
			manager->request_state_change(_life_cycle_state_post_game, 0, NULL);
			break;

		case _network_session_mode_setup:
		case _network_session_mode_ready:
		case _network_session_mode_in_game:
			if (squad_session->established())
			{
				long local_peer_index;
				s_network_session_membership const *session_membership = squad_session->get_session_membership(&local_peer_index, NULL);
				bool map_precached = false;
				if (session_membership->peers[local_peer_index].properties.peer_map_status == _network_session_map_status_precached ||
					session_membership->peers[local_peer_index].properties.peer_map_status == _network_session_map_status_loaded)
				{
					map_precached = true;
				}
				if (map_precached)
				{
					manager->request_state_change(_life_cycle_state_start_game, 0, NULL);
				}
			}
			break;

		case _network_session_mode_idle:
			if (squad_session->is_leader())
			{
				handled = leader_update_countdown();
			}
			if (squad_session->is_host())
			{
				handled = host_update_countdown();
			}
			break;

		case _network_session_mode_migration_start:
		case _network_session_mode_migration_joining:
		case _network_session_mode_migration_waiting:
		case _network_session_mode_migration_disbanding:
			manager->request_state_change(_life_cycle_state_joining, 0, NULL);
			break;

		case _network_session_mode_matchmaking_start:
		case _network_session_mode_matchmaking_searching:
		case _network_session_mode_matchmaking_joining:
		case _network_session_mode_matchmaking_waiting:
		case _network_session_mode_matchmaking_creating:
		case _network_session_mode_matchmaking_gathering:
		case _network_session_mode_matchmaking_ready:
		case _network_session_mode_matchmaking_slave:
			manager->request_state_change(_life_cycle_state_matchmaking, 0, NULL);
			break;

		default:
			match_unreachable(THIS_FILE, 120);
			break;
		}
	}

	return handled;
}

void c_life_cycle_state_handler_pre_game::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	match_assert(THIS_FILE, 132, entry_data_size==0);
	match_assert(THIS_FILE, 133, entry_data==NULL);
	c_life_cycle_state_handler::enter(from, 0, NULL);
	m_last_countdown_timer = NONE;
	m_last_countdown_timestamp = 0;
	m_game_start_timestamp = 0;
	cache_file_map_clear_all_failures();
}

void c_life_cycle_state_handler_pre_game::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);
}

bool c_life_cycle_state_handler_pre_game::leader_update_countdown()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 162, squad_session->session_mode()==_network_session_mode_idle);
	match_assert(THIS_FILE, 163, squad_session->is_leader());

	long countdown_timer = squad_session->get_countdown_timer();
	if (countdown_timer != m_last_countdown_timer)
	{
		m_last_countdown_timestamp = network_time_get();
		m_last_countdown_timer = countdown_timer;
	}
	if (countdown_timer >= 0 &&
		network_time_since(m_last_countdown_timestamp) >= 1000 &&
		countdown_timer > 0)
	{
		m_last_countdown_timestamp = network_time_get();
		m_last_countdown_timer = countdown_timer - 1;
		squad_session->leader_request_parameters_set_countdown_timer(
			true,
			m_last_countdown_timer,
			_network_game_countdown_delayed_reason_none,
			NULL);
	}

	return handled;
}

bool c_life_cycle_state_handler_pre_game::host_update_countdown()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 201, squad_session->session_mode()==_network_session_mode_idle);
	match_assert(THIS_FILE, 202, squad_session->is_host());
	match_assert(THIS_FILE, 203, squad_session->established());

	long countdown_timer = squad_session->get_countdown_timer();
	if (network_globals.skip_countdown)
	{
		countdown_timer = 0;
	}
	if (countdown_timer == 0)
	{
		switch (squad_session->get_start_mode())
		{
		case _network_game_start_mode_matchmaking:
			squad_session->host_parameters_stop_countdown_timer();
			if (squad_session->session_class() == _network_session_class_xbox_live)
			{
				e_network_game_hopper hopper = squad_session->get_hopper();
				if (network_squad_can_play_in_hopper(squad_session, hopper) == _network_squad_can_play_in_hopper_result_success)
				{
					m_matchmaking_handler->begin();
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"life-cycle:pre-game: attempted to start matchmaking but hopper [%d] is not playable",
						hopper));
				}
			}
			break;

		case _network_game_start_mode_none:
		case _network_game_start_mode_custom_game:
			if (is_map_precached(squad_session, NULL))
			{
				squad_session->session_mode_transition(_network_session_mode_setup);
			}
			else
			{
				squad_session->leader_request_parameters_set_countdown_timer(
					true,
					1,
					_network_game_countdown_delayed_reason_precache,
					NULL);
			}
			break;

		default:
			match_unreachable(THIS_FILE, 262);
			break;
		}
	}

	return handled;
}
