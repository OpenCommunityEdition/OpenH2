/* ---------- headers */

#include "cseries/cseries.h"
#include "game/multiplayer_game_hopper.h"
#include "math/random_math.h"
#include "networking/logic/life_cycle/life_cycle_handler_start_game.h"
#include "networking/logic/life_cycle/life_cycle_handler_start_match.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/network_logic.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_time.h"
#include "networking/session/network_session.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\life_cycle\\life_cycle_handler_start_match.cpp"

/* ---------- public code */

void c_life_cycle_state_handler_start_match::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	bool requires_group_session = true;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_start_match,
		requires_squad_session,
		requires_group_session);
	m_result = _life_cycle_matchmaking_result_unknown_failure;
}

void c_life_cycle_state_handler_start_match::dispose()
{
	c_life_cycle_state_handler::dispose();
}

long c_life_cycle_state_handler_start_match::get_countdown_timer() const
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *group_session = manager->get_group_session();
	long countdown_timer = NONE;
	if (group_session->established())
	{
		countdown_timer = group_session->get_countdown_timer();
	}
	return countdown_timer;
}

bool c_life_cycle_state_handler_start_match::update()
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
			manager->request_state_change(_life_cycle_state_in_match, 0, NULL);
			m_result = _life_cycle_matchmaking_result_success;
		}
		else if (group_session->session_mode() == _network_session_mode_setup ||
			group_session->session_mode() == _network_session_mode_ready)
		{
			long const countdown_duration = 10000;
			bool check_team_connectivity = false;
			if (multiplayer_game_hopper_is_valid(group_session->get_hopper()))
			{
				c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(group_session->get_hopper());
				if (hopper_configuration != NULL)
				{
					check_team_connectivity = !hopper_configuration->is_ffa();
				}
			}

			bool start_game = true;
			start_game = start_game && c_life_cycle_state_handler_start_game::setup_initial_participants(group_session);
			start_game = start_game && c_life_cycle_state_handler_start_game::check_host(
				group_session,
				&m_require_random_delegation,
				&m_attempted_delegation,
				&m_host_migration_failed,
				check_team_connectivity,
				true);
			if (start_game && !m_host_migration_failed)
			{
				if (m_countdown_start_time == 0)
				{
					m_countdown_start_time = network_time_get();
				}
				long time_remaining = countdown_duration - network_time_since(m_countdown_start_time);
				time_remaining = FLOOR(time_remaining, 0);
				group_session->host_assume_leadership();
				group_session->leader_request_parameters_set_countdown_timer(
					true,
					(time_remaining + 999) / 1000,
					_network_game_countdown_delayed_reason_none,
					NULL);
				start_game = start_game && (time_remaining == 0);
			}
			else
			{
				m_countdown_start_time = 0;
			}
			if (m_result == _life_cycle_matchmaking_result_in_progress)
			{
				if (start_game)
				{
					group_session->session_mode_transition(_network_session_mode_in_game);
					handled = true;
				}
			}
			else
			{
				c_network_session *active_squad_session = manager->get_active_squad_session();
				match_assert(THIS_FILE, 133, !start_game);
				NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: something went wrong during start match, leaving the squad and group"));
				group_session->leave_session();
				active_squad_session->leave_session();
			}

			if (!start_game && m_host_migration_failed)
			{
				group_session->session_mode_transition(_network_session_mode_matchmaking_start);
				if (squad_session->established() && squad_session->is_host())
				{
					squad_session->session_mode_transition(_network_session_mode_matchmaking_start);
				}
				handled = false;
			}
		}
		else if (group_session->session_mode() == _network_session_mode_post_game)
		{
			manager->request_state_change(_life_cycle_state_post_match, 0, NULL);
			m_result = _life_cycle_matchmaking_result_success;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"logic:matchmaking: something went wrong, group session mode = %d, going to pre-game",
				group_session->session_mode()));
			manager->request_state_change(_life_cycle_state_pre_game, 0, NULL);
			m_result = _life_cycle_matchmaking_result_unknown_failure;
		}
	}
	if (squad_session->is_host())
	{
		squad_session->host_parameters_set_matchmaking_result(m_result);
	}

	return handled;
}

void c_life_cycle_state_handler_start_match::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *group_session = manager->get_group_session();
	c_life_cycle_state_handler::enter(from, 0, NULL);
	set_unique_game_parameters(group_session);
	m_result = _life_cycle_matchmaking_result_in_progress;
	m_attempted_delegation = false;
	m_host_migration_failed = false;
	m_require_random_delegation = group_session->is_host();
	m_countdown_start_time = 0;
}

void c_life_cycle_state_handler_start_match::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	if (m_result == _life_cycle_matchmaking_result_in_progress)
	{
		m_result = _life_cycle_matchmaking_result_unknown_failure;
	}
	if (squad_session->is_host())
	{
		squad_session->host_parameters_set_matchmaking_result(m_result);
	}
}

void c_life_cycle_state_handler_start_match::set_unique_game_parameters(
	c_network_session *session)
{
	if (session->is_host())
	{
		dword random_seed = generate_random_seed();
		session->host_parameters_set_random_seed(random_seed);
		session->host_parameters_clear_end_game();
	}
}

e_life_cycle_matchmaking_result c_life_cycle_state_handler_start_match::get_result() const
{
	return m_result;
}
