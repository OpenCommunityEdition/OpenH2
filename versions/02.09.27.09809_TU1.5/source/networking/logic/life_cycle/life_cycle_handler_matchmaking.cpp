/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/multiplayer_game_hopper.h"
#include "game/multiplayer_game_hopper_file.h"
#include "game/players.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/random_math.h"
#include "memory/static_arrays.h"
#include "networking/logic/life_cycle/life_cycle_handler_matchmaking.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/logic_group_session.h"
#include "networking/logic/logic_matchmaking_composition.h"
#include "networking/logic/logic_matchmaking_seeker.h"
#include "networking/logic/network_leaderboard.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_configuration.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_team_picker.h"
#include "networking/network_time.h"
#include "networking/online/online_nat.h"
#include "networking/online/online_task_xbox.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters_matchmaking.h"
#include "networking/session/network_session_parameters_session.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\life_cycle\\life_cycle_handler_matchmaking.cpp"

enum
{
	k_milliseconds_per_second = 1000,
	k_matchmaking_statistics_timeout_msec = 5000,
	k_matchmaking_delay_log_interval_msec = 10000
};

/* ---------- public code */

void c_life_cycle_state_handler_matchmaking::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	bool requires_group_session = false;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_matchmaking,
		requires_squad_session,
		requires_group_session);
	m_matchmaking_seeker.initialize();
	m_matchmaking_result = _life_cycle_matchmaking_result_unknown_failure;
	m_search_timeout_random_offset = _random_range(
		get_local_random_seed_address(),
		NULL,
		THIS_FILE,
		41,
		0,
		g_network_configuration.life_cycle.matchmaking.search_timeout_random_range_msec);
	m_gather_timeout_random_offset = _random_range(
		get_local_random_seed_address(),
		NULL,
		THIS_FILE,
		42,
		0,
		g_network_configuration.life_cycle.matchmaking.gather_timeout_random_range_msec);
	m_gather_active = false;
	m_gather_attempts = 0;
	m_gather_successes = 0;
	m_gather_total_time = 0;
	m_search_active = false;
	m_search_attempts = 0;
	m_search_successes = 0;
	m_search_total_time = 0;
}

void c_life_cycle_state_handler_matchmaking::dispose()
{
	m_matchmaking_seeker.dispose();
	c_life_cycle_state_handler::dispose();
}

void c_life_cycle_state_handler_matchmaking::begin()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	s_network_session_membership const *squad_membership = squad_session->get_session_membership(NULL, NULL);
	e_network_game_hopper hopper = squad_session->get_hopper();

	match_assert(THIS_FILE, 71, squad_session->established());
	match_assert(THIS_FILE, 72, squad_session->is_leader()||squad_session->is_host());
	match_assert(THIS_FILE, 73, squad_session->session_mode()==_network_session_mode_idle);
	match_assert(THIS_FILE, 74, squad_session->session_class()==_network_session_class_xbox_live);
	match_assert(THIS_FILE, 75, hopper!=_network_game_hopper_none);
	match_assert(THIS_FILE, 76, network_squad_can_play_in_hopper(squad_session, hopper)==_network_squad_can_play_in_hopper_result_success);

	c_network_matchmaking_composition matchmaking_composition;
	csmemset(&matchmaking_composition, 0, sizeof(matchmaking_composition));
	matchmaking_composition.m_player_count = 0;

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (TEST_BIT(squad_membership->player_valid_flags, player_index))
		{
			s_network_session_player const *player = &squad_membership->players[player_index];
			matchmaking_composition.m_player_identifiers[matchmaking_composition.m_player_count] = player->player_identifier;
			matchmaking_composition.m_player_skill_levels[matchmaking_composition.m_player_count] = NONE;
			matchmaking_composition.m_player_experiences[matchmaking_composition.m_player_count] = NONE;
			matchmaking_composition.m_player_squad_indices[matchmaking_composition.m_player_count] = 0;
			matchmaking_composition.m_player_count++;
		}
	}

	match_assert(THIS_FILE, 96, matchmaking_composition.m_player_count==squad_membership->player_count);

	matchmaking_composition.m_squad_count = 1;
	csmemcpy(&matchmaking_composition.m_squad_nonces[0], squad_session->get_session_id(), sizeof(s_transport_secure_identifier));
	matchmaking_is_squad_clan_based(squad_membership, &matchmaking_composition.m_squad_clan_identifiers[0], NULL, NULL);

	m_matchmaking_result = _life_cycle_matchmaking_result_unknown_failure;
	if (squad_session->is_host())
	{
		squad_session->host_parameters_set_matchmaking_composition(&matchmaking_composition);
		squad_session->session_mode_transition(_network_session_mode_matchmaking_start);
		m_matchmaking_result = _life_cycle_matchmaking_result_in_progress;
	}
	else if (squad_session->leader_request_parameters_set_matchmaking_composition(&matchmaking_composition) &&
		squad_session->leader_request_mode_transition(_network_session_mode_matchmaking_start))
	{
		m_matchmaking_result = _life_cycle_matchmaking_result_in_progress;
	}
}

e_life_cycle_matchmaking_result c_life_cycle_state_handler_matchmaking::get_result() const
{
	return m_matchmaking_result;
}

e_life_cycle_matchmaking_progress c_life_cycle_state_handler_matchmaking::get_progress() const
{
	e_life_cycle_matchmaking_progress result = _life_cycle_matchmaking_progress_none;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	c_network_session *group_session = manager->get_group_session();

	switch (squad_session->session_mode())
	{
	case _network_session_mode_matchmaking_start:
	case _network_session_mode_matchmaking_searching:
		result = _life_cycle_matchmaking_progress_searching;
		break;
	case _network_session_mode_matchmaking_joining:
	case _network_session_mode_matchmaking_waiting:
		result = _life_cycle_matchmaking_progress_joining;
		break;
	case _network_session_mode_matchmaking_creating:
		result = _life_cycle_matchmaking_progress_gathering;
		break;
	case _network_session_mode_matchmaking_gathering:
	case _network_session_mode_matchmaking_ready:
	case _network_session_mode_matchmaking_slave:
		if (group_session->get_round_id(NULL))
		{
			result = _life_cycle_matchmaking_progress_arbitrating;
		}
		else
		{
			result = _life_cycle_matchmaking_progress_gathering;
		}
		break;
	}

	return result;
}

bool c_life_cycle_state_handler_matchmaking::get_gathering_player_info(
	long *out_player_count,
	long *out_maximum_player_count,
	long *out_minimum_player_count) const
{
	bool result = false;
	if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
	{
		c_life_cycle_state_manager *manager = get_manager();
		c_network_session *squad_session = manager->get_active_squad_session();
		switch (squad_session->session_mode())
		{
		case _network_session_mode_matchmaking_gathering:
		case _network_session_mode_matchmaking_ready:
		case _network_session_mode_matchmaking_slave:
			{
				c_network_session *group_session = manager->get_group_session();
				if (group_session != NULL && group_session->established() && !group_session->leaving_session())
				{
					s_network_session_membership const *group_membership = group_session->get_session_membership(NULL, NULL);
					e_network_game_hopper hopper = group_session->get_hopper();
					c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);
					if (hopper_configuration != NULL && group_membership != NULL)
					{
						if (out_minimum_player_count != NULL)
						{
							*out_minimum_player_count = hopper_configuration->get_minimum_player_count();
						}
						if (out_maximum_player_count != NULL)
						{
							*out_maximum_player_count = hopper_configuration->get_maximum_player_count();
						}
						if (out_player_count != NULL)
						{
							*out_player_count = group_membership->player_count;
						}
					}
					else if (group_membership != NULL)
					{
						long maximum_player_count = group_session->get_maximum_player_count();
						if (out_player_count != NULL)
						{
							*out_player_count = group_membership->player_count;
						}
						if (out_maximum_player_count != NULL)
						{
							*out_maximum_player_count = maximum_player_count;
							/* an original bug: not checked for NULL, which screen_matchmaking_progress.cpp passes: without a hopper configuration this crashes */
							*out_minimum_player_count = maximum_player_count;
						}
					}
					result = true;
				}
			}
			break;
		}
	}

	return result;
}

bool c_life_cycle_state_handler_matchmaking::abort()
{
	bool result = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	result = squad_session->peer_request_matchmaking_abort();
	return result;
}

bool c_life_cycle_state_handler_matchmaking::update()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	c_network_session *group_session = manager->get_group_session();

	if (squad_session->disconnected() || squad_session->leaving_session())
	{
		manager->request_state_change(_life_cycle_state_none, 0, NULL);
		m_matchmaking_result = _life_cycle_matchmaking_result_unknown_failure;
	}
	else
	{
		if (squad_session->is_host())
		{
			if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress && !m_squad_host)
			{
				NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: squad host changed during matchmaking"));
				m_matchmaking_result = _life_cycle_matchmaking_result_squad_host_changed;
			}
			if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress && !m_squad_host_state.initialized)
			{
				squad_host_initialize_state();
			}
			if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
			{
				squad_host_check_membership();
			}
			if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress && group_session->established())
			{
				long local_peer_index;
				s_network_session_membership const *group_membership = group_session->get_session_membership(&local_peer_index, NULL);
				for (long peer_index = 0; peer_index < group_membership->peer_count; peer_index++)
				{
					if (group_membership->peers[peer_index].properties.peer_map_status == _network_session_map_status_failed &&
						squad_session->peer_is_member(&group_membership->peers[peer_index].secure_address))
					{
						NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking: squad member faild to load map, matchmaking failed"));
						m_matchmaking_result = _life_cycle_matchmaking_result_map_load_failure;
					}
				}
			}
			if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
			{
				e_network_squad_can_play_in_hopper_result can_play_result = network_squad_can_play_in_hopper(squad_session, squad_session->get_hopper());
				if (can_play_result != _network_squad_can_play_in_hopper_result_success)
				{
					NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking: squad can not play in hopper (reason=%d)", can_play_result));
					m_matchmaking_result = _life_cycle_matchmaking_result_can_not_play_in_hopper;
				}
			}
			if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
			{
				squad_host_check_arbitration();
			}
		}

		if (m_matchmaking_seeker.search_active())
		{
			m_matchmaking_seeker.update();
		}

		check_arbitration_registration();

		if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
		{
			switch (squad_session->session_mode())
			{
			case _network_session_mode_matchmaking_start:
				handled = update_start();
				break;
			case _network_session_mode_matchmaking_searching:
				handled = update_searching();
				break;
			case _network_session_mode_matchmaking_joining:
				handled = update_joining();
				break;
			case _network_session_mode_matchmaking_waiting:
				handled = update_waiting();
				break;
			case _network_session_mode_matchmaking_slave:
				handled = update_slave();
				break;
			case _network_session_mode_matchmaking_creating:
				handled = update_creating();
				break;
			case _network_session_mode_matchmaking_gathering:
				handled = update_gathering();
				break;
			case _network_session_mode_matchmaking_ready:
				handled = update_ready();
				break;
			default:
				m_matchmaking_result = _life_cycle_matchmaking_result_unknown_failure;
				break;
			}
		}

		if (squad_session->session_mode() != _network_session_mode_matchmaking_searching &&
			squad_session->session_mode() != _network_session_mode_matchmaking_joining &&
			squad_session->session_mode() != _network_session_mode_matchmaking_waiting &&
			squad_session->session_mode() != _network_session_mode_matchmaking_slave &&
			m_matchmaking_seeker.search_active())
		{
			m_matchmaking_seeker.search_end();
		}

		if (m_matchmaking_result != _life_cycle_matchmaking_result_in_progress &&
			m_matchmaking_result != _life_cycle_matchmaking_result_success)
		{
			if (squad_session->is_host())
			{
				squad_session->session_mode_transition(_network_session_mode_idle);
			}
			manager->request_state_change(_life_cycle_state_pre_game, 0, NULL);
			handled = true;
		}

		if (squad_session->is_host())
		{
			squad_session->host_parameters_set_matchmaking_result(m_matchmaking_result);
		}
	}

	return handled;
}

void c_life_cycle_state_handler_matchmaking::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 425, entry_data_size==0);
	match_assert(THIS_FILE, 426, entry_data==NULL);

	c_life_cycle_state_handler::enter(from, 0, NULL);
	m_search_start_seconds = 0;
	m_search_start_time = 0;
	m_waiting_start_time = 0;
	m_gather_start_time = 0;
	m_enter_time = network_time_get();
	m_matchmaking_result = _life_cycle_matchmaking_result_in_progress;
	m_squad_host = squad_session->is_host();
	csmemset(&m_squad_host_state, 0, sizeof(m_squad_host_state));

	match_assert(THIS_FILE, 441, !m_matchmaking_seeker.search_active());
}

void c_life_cycle_state_handler_matchmaking::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	c_life_cycle_state_handler::exit(to);
	if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
	{
		m_matchmaking_result = _life_cycle_matchmaking_result_unknown_failure;
	}
	if (m_matchmaking_seeker.search_active())
	{
		m_matchmaking_seeker.search_end();
	}
	if (m_search_active)
	{
		end_search(m_matchmaking_result == _life_cycle_matchmaking_result_success);
	}
	if (m_gather_active)
	{
		end_gather(m_matchmaking_result == _life_cycle_matchmaking_result_success);
	}
	if (squad_session->is_host())
	{
		squad_session->host_parameters_set_matchmaking_result(m_matchmaking_result);
	}
}

void c_life_cycle_state_handler_matchmaking::check_leave_group()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *group_session = manager->get_group_session();

	if (!group_session->disconnected() && !group_session->leaving_session())
	{
		if (group_session->is_host())
		{
			bool leave = false;
			if (group_session->session_mode() != _network_session_mode_matchmaking_disbanding &&
				!group_session->membership_is_locked())
			{
				NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: group host is disbanding group"));
				group_session->session_mode_transition(_network_session_mode_matchmaking_disbanding);
			}

			s_network_session_membership const *group_membership = group_session->get_session_membership(NULL, NULL);
			if (group_membership->peer_count <= 1)
			{
				NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: no peers remaing, group host leaving group"));
				leave = true;
			}
			if (!leave &&
				group_session->session_mode() == _network_session_mode_matchmaking_disbanding &&
				group_session->session_mode_time() >= g_network_configuration.life_cycle.matchmaking.disbanding_timeout_msec)
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"logic:matchmaking: disbanding timeout reached with %d peers remaining, group host leaving group",
					group_membership->peer_count));
				leave = true;
			}
			if (leave)
			{
				group_session->leave_session();
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: group peer leaving group"));
			group_session->leave_session();
		}
	}
}

void c_life_cycle_state_handler_matchmaking::begin_search()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 535, !m_search_active);

	squad_session->session_mode_transition(_network_session_mode_matchmaking_searching);
	m_search_start_seconds = system_seconds();
	m_search_start_time = network_time_get();
	m_search_attempts++;
	m_search_active = true;

	NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: starting search (attempt=%d)", m_search_attempts));
}

void c_life_cycle_state_handler_matchmaking::end_search(
	bool success)
{
	match_assert(THIS_FILE, 549, m_search_active);

	if (success)
	{
		long time_taken = network_time_since(m_search_start_time);
		m_search_successes++;
		m_search_total_time += time_taken;

		NETWORK_EVENT(_network_event_level_message, (
			"logic:matchmaking: successfully finished search (time taken=%dmsec, success %d out of %d, total time=%dmsec)",
			time_taken,
			m_search_successes,
			m_search_attempts,
			m_search_total_time));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"logic:matchmaking: unsuccessfully finished search (failed %d out of %d)",
			m_search_attempts - m_search_successes,
			m_search_attempts));
	}

	m_search_active = false;
}

void c_life_cycle_state_handler_matchmaking::begin_gather()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 576, !m_gather_active);

	NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: attempting to gather"));

	squad_session->session_mode_transition(_network_session_mode_matchmaking_creating);
	m_gather_start_time = network_time_get();
	m_gather_attempts++;
	m_gather_active = true;
	m_gather_player_count = 0;
	m_gather_progress_time = network_time_get();
	m_gather_delay_log_time = 0;

	NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: starting gather (attempt=%d)", m_gather_attempts));
}

void c_life_cycle_state_handler_matchmaking::end_gather(
	bool success)
{
	match_assert(THIS_FILE, 592, m_gather_active);

	if (success)
	{
		long time_taken = network_time_since(m_gather_start_time);
		m_gather_successes++;
		m_gather_total_time += time_taken;

		NETWORK_EVENT(_network_event_level_message, (
			"logic:matchmaking: successfully finished gather (time taken=%dmsec, success %d out of %d, total time=%dmsec)",
			time_taken,
			m_gather_successes,
			m_gather_attempts,
			m_gather_total_time));
	}
	else
	{
		/* the last argument should be m_gather_attempts, as in end_search */
		NETWORK_EVENT(_network_event_level_message, (
			"logic:matchmaking: unsuccessfully finished gathter (failed %d out of %d)",
			m_gather_attempts - m_gather_successes,
			m_gather_successes));
	}

	m_gather_active = false;
}

bool c_life_cycle_state_handler_matchmaking::update_start()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 623, squad_session->session_mode()==_network_session_mode_matchmaking_start);
	match_assert(THIS_FILE, 624, m_matchmaking_result==_life_cycle_matchmaking_result_in_progress);

	check_leave_group();

	if (squad_session->is_host())
	{
		match_assert(THIS_FILE, 630, m_squad_host);
		match_assert(THIS_FILE, 631, m_squad_host_state.initialized);

		if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress &&
			network_globals.matchmaking_no_gather && network_globals.matchmaking_no_search)
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: both matchmaking_no_gathering and matchmaking_no_search are set, exiting matchmaking"));
			m_matchmaking_result = _life_cycle_matchmaking_result_unknown_failure;
		}

		long const stats_timeout = k_matchmaking_statistics_timeout_msec;
		if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress &&
			!m_squad_host_state.stats_valid &&
			network_time_since(m_enter_time) >= stats_timeout)
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: faild to get player statistics, exiting matchmaking"));
			m_matchmaking_result = _life_cycle_matchmaking_result_failed_to_get_player_statistics;
		}

		if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress &&
			m_squad_host_state.stats_valid)
		{
			bool should_search = false;
			if (m_search_start_time == 0 && m_gather_start_time == 0)
			{
				c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(m_squad_host_state.hopper);
				long maximum_player_count = k_network_maximum_players_per_session;
				if (hopper_configuration != NULL)
				{
					maximum_player_count = hopper_configuration->get_maximum_player_count();
					maximum_player_count = PIN(maximum_player_count, 1, k_network_maximum_players_per_session);
				}

				long gather_chance_percent =
					g_network_configuration.life_cycle.matchmaking.initial_gather_chance_percent[maximum_player_count - 1];
				should_search = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 672, 0, 100) >= gather_chance_percent;
			}
			else if (m_search_start_time == 0)
			{
				should_search = true;
			}
			else if (m_gather_start_time != 0)
			{
				long time_since_search = network_time_since(m_search_start_time);
				if (time_since_search >= network_time_since(m_gather_start_time))
				{
					should_search = true;
				}
			}
			if (network_globals.matchmaking_no_search)
			{
				should_search = false;
			}
			else if (network_globals.matchmaking_no_gather)
			{
				should_search = true;
			}
			if (!should_search)
			{
				bool check_nat = g_network_configuration.life_cycle.matchmaking.perform_nat_check;
				if (network_globals.matchmaking_nat_check_enabled)
				{
					check_nat = true;
				}
				if (m_squad_host_state.target_player_count == NONE)
				{
					should_search = true;
				}
				if (!should_search && check_nat && online_get_nat_type() == _online_nat_type_strict)
				{
					static long strict_nat_search_count;
					if (strict_nat_search_count++ < g_network_configuration.life_cycle.matchmaking.strict_nat_search_limit)
					{
						should_search = true;
					}
					else
					{
						strict_nat_search_count = 0;
					}
				}
			}

			if (m_search_active)
			{
				end_search(false);
			}
			if (m_gather_active)
			{
				end_gather(false);
			}
			if (should_search)
			{
				begin_search();
			}
			else
			{
				begin_gather();
			}
			handled = true;
		}
	}

	return handled;
}

bool c_life_cycle_state_handler_matchmaking::update_searching()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	c_network_session *group_session = manager->get_group_session();

	match_assert(THIS_FILE, 762, squad_session->session_mode()==_network_session_mode_matchmaking_searching);

	check_leave_group();

	if (squad_session->is_host() && squad_session->session_mode() == _network_session_mode_matchmaking_searching)
	{
		match_assert(THIS_FILE, 769, m_squad_host);
		match_assert(THIS_FILE, 770, m_squad_host_state.initialized);
		match_assert(THIS_FILE, 771, network_squad_can_play_in_hopper(squad_session, m_squad_host_state.hopper)==_network_squad_can_play_in_hopper_result_success);

		if (!m_matchmaking_seeker.search_active())
		{
			if (m_matchmaking_seeker.search_begin(
				m_squad_host_state.hopper,
				m_squad_host_state.matchmaking_composition.m_player_count,
				m_squad_host_state.average_skill_level,
				m_squad_host_state.maximum_skill_level,
				m_squad_host_state.minimum_skill_level,
				m_squad_host_state.best_host_downstream_bps,
				m_squad_host_state.best_host_upstream_bps,
				m_squad_host_state.clan_based ? &m_squad_host_state.clan_identifier : NULL,
				squad_session->get_language()))
			{
				NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: began background search"));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking: failed to begin background search"));
			}
		}

		if (m_matchmaking_seeker.search_active() && group_session->disconnected())
		{
			if (m_matchmaking_seeker.get_suitable_session(&m_suitable_session))
			{
				NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: found a suitable session, attempting to join"));

				s_network_session_remote_session_join_data join_data;
				join_data.platform = m_suitable_session.platform;
				join_data.session_id = m_suitable_session.session_id;
				join_data.session_key = m_suitable_session.session_key;
				join_data.host_secure_address = m_suitable_session.host_address;
				join_data.session_class = _network_session_class_xbox_live;

				if (squad_session->host_parameters_set_remote_join_data(&join_data))
				{
					bool create_player_reservations = true;
					s_network_session_join_request_payload join_payload;
					csmemset(&join_payload, 0, sizeof(join_payload));
					join_payload.payload_type = _network_session_type_group;
					join_payload.group_payload.average_skill_level = m_squad_host_state.average_skill_level;
					join_payload.group_payload.maximum_skill_level = m_squad_host_state.maximum_skill_level;
					join_payload.group_payload.minimum_skill_level = m_squad_host_state.minimum_skill_level;
					join_payload.group_payload.downstream_bandwidth = m_squad_host_state.best_host_downstream_bps;
					join_payload.group_payload.upstream_bandwidth = m_squad_host_state.best_host_upstream_bps;
					join_payload.group_payload.median_ping = m_suitable_session.ping_msec;
					join_payload.group_payload.search_time = system_seconds() - m_search_start_seconds;
					join_payload.group_payload.clan_identifier = m_squad_host_state.clan_identifier;

					match_assert(THIS_FILE, 805, sizeof(s_transport_secure_identifier)==sizeof(s_transport_secure_nonce));
					s_transport_secure_nonce nonce;
					csmemcpy(&nonce, squad_session->get_session_id(), sizeof(s_transport_secure_identifier));

					if (group_session->join_remote_session(
						_network_session_class_xbox_live,
						join_data.platform,
						&join_data.session_id,
						&join_data.session_key,
						&join_data.host_secure_address,
						m_squad_host_state.matchmaking_composition.m_player_count,
						m_squad_host_state.matchmaking_composition.m_player_identifiers,
						m_squad_host_state.matchmaking_composition.m_player_skill_levels,
						m_squad_host_state.matchmaking_composition.m_player_experiences,
						create_player_reservations,
						NONE,
						&nonce,
						&join_payload))
					{
						squad_session->session_mode_transition(_network_session_mode_matchmaking_joining);
						NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: initiated join to group session"));
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: failed to initiate join group session"));
						m_matchmaking_result = _life_cycle_matchmaking_result_failed_to_initiate_join;
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: unexpected failure to set remote join data"));
					m_matchmaking_result = _life_cycle_matchmaking_result_failed_to_set_remote_join_data;
				}
				handled = true;
			}
			else
			{
				e_matchmaking_seeker_result seeker_result = m_matchmaking_seeker.get_result();
				if (seeker_result != _matchmaking_seeker_result_searching)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"logic:matchmaking: seeker search ended with status %d and we failed to find suitable session, starting over",
						m_matchmaking_seeker.get_result()));
					if (seeker_result == _matchmaking_seeker_result_complete)
					{
						squad_session->session_mode_transition(_network_session_mode_matchmaking_start);
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: unexpected failure searching, exiting matchmaking"));
						m_matchmaking_result = _life_cycle_matchmaking_result_unexpected_failure_searching;
					}
					handled = true;
				}
			}
		}
	}

	if (squad_session->session_mode() == _network_session_mode_matchmaking_searching && squad_session->is_host())
	{
		bool abort_searching = false;
		if (network_globals.matchmaking_no_search)
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: matchmaking_no_search is set, exiting searching"));
			abort_searching = true;
		}
		if (network_time_since(m_search_start_time) > g_network_configuration.life_cycle.matchmaking.search_timeout_msec + m_search_timeout_random_offset)
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: search timeout reached, starting over"));
			abort_searching = true;
		}
		if (abort_searching)
		{
			squad_session->session_mode_transition(_network_session_mode_matchmaking_start);
			handled = true;
		}

		long current_tolerance, maximum_tolerance, session_count, matching_players;
		m_matchmaking_seeker.get_status(&current_tolerance, &maximum_tolerance, &session_count, &matching_players);
		c_network_matchmaking_state new_state;
		new_state.set_searching(current_tolerance, maximum_tolerance, session_count, matching_players);
		squad_session->host_parameters_set_matchmaking_state(&new_state);
	}

	return handled;
}

bool c_life_cycle_state_handler_matchmaking::update_joining()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	c_network_session *group_session = manager->get_group_session();

	match_assert(THIS_FILE, 943, squad_session->session_mode()==_network_session_mode_matchmaking_joining);

	if (squad_session->is_host() && squad_session->session_mode() == _network_session_mode_matchmaking_joining)
	{
		if (group_session->disconnected())
		{
			if (m_matchmaking_seeker.search_active())
			{
				m_matchmaking_seeker.mark_session_unsuitable(&m_suitable_session);
			}
			squad_session->session_mode_transition(_network_session_mode_matchmaking_searching);
			NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: failed join to group session, going back to searching"));
			handled = true;
		}
		else if (group_session->established())
		{
			squad_session->session_mode_transition(_network_session_mode_matchmaking_waiting);
			m_waiting_start_time = network_time_get();
			NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: successfully join to group session, waiting for squad peers"));
			handled = true;
		}
	}

	return handled;
}

bool c_life_cycle_state_handler_matchmaking::update_waiting()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	c_network_session *group_session = manager->get_group_session();

	match_assert(THIS_FILE, 986, squad_session->session_mode()==_network_session_mode_matchmaking_waiting);

	if (squad_session->session_mode() == _network_session_mode_matchmaking_waiting)
	{
		if (squad_session->is_host())
		{
			if (group_session->disconnected())
			{
				if (m_matchmaking_seeker.search_active())
				{
					m_matchmaking_seeker.mark_session_unsuitable(&m_suitable_session);
				}
				squad_session->session_mode_transition(_network_session_mode_matchmaking_searching);
				NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking: disconnected while waiting for peers, going back to searching"));
				handled = true;
			}
			else
			{
				bool all_present = group_session->all_players_are_present(squad_session);
				if (all_present)
				{
					squad_session->session_mode_transition(_network_session_mode_matchmaking_slave);
					NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: entire squad made it into group, entering slave mode"));
					handled = true;
				}
				else if (network_time_since(m_waiting_start_time) > g_network_configuration.life_cycle.matchmaking.waiting_timeout_msec)
				{
					NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking: matchmaking wait timeout reached, going back to searching"));
					if (m_matchmaking_seeker.search_active())
					{
						m_matchmaking_seeker.mark_session_unsuitable(&m_suitable_session);
					}
					squad_session->session_mode_transition(_network_session_mode_matchmaking_searching);
					handled = true;
				}
			}
		}
		else
		{
			check_join_remote_group();
		}
	}

	return handled;
}

bool c_life_cycle_state_handler_matchmaking::update_slave()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	c_network_session *group_session = manager->get_group_session();

	match_assert(THIS_FILE, 1048, squad_session->session_mode()==_network_session_mode_matchmaking_slave);

	if (squad_session->session_mode() == _network_session_mode_matchmaking_slave)
	{
		handled = check_group_session_mode();
		if (!handled && !manager->is_state_change_pending())
		{
			if (group_session->disconnected())
			{
				if (squad_session->is_host())
				{
					if (m_matchmaking_seeker.search_active())
					{
						m_matchmaking_seeker.mark_session_unsuitable(&m_suitable_session);
					}
					squad_session->session_mode_transition(_network_session_mode_matchmaking_searching);
					NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: no longer in group session, going back to searching"));
					handled = true;
				}
				else
				{
					check_join_remote_group();
				}
			}
			else
			{
				if (group_session->is_host() &&
					group_session->session_mode() != _network_session_mode_matchmaking_disbanding &&
					!group_session->membership_is_locked())
				{
					NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: became host of group session while slaved, disbanding group"));
					group_session->session_mode_transition(_network_session_mode_matchmaking_disbanding);
					handled = true;
				}
				if (squad_session->is_host() &&
					group_session->session_mode() == _network_session_mode_matchmaking_disbanding)
				{
					squad_session->session_mode_transition(_network_session_mode_matchmaking_searching);
					NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: group is disbanding, going back to searching"));
					handled = true;
				}
			}
		}
	}

	return handled;
}

bool c_life_cycle_state_handler_matchmaking::update_creating()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	c_network_session *group_session = manager->get_group_session();

	match_assert(THIS_FILE, 1122, squad_session->session_mode()==_network_session_mode_matchmaking_creating);

	if (squad_session->session_mode() == _network_session_mode_matchmaking_creating)
	{
		check_leave_group();

		if (squad_session->is_host() && group_session->disconnected())
		{
			s_multiplayer_ui_level_definition const *level = NULL;
			bool check_nat = g_network_configuration.life_cycle.matchmaking.perform_nat_check;

			match_assert(THIS_FILE, 1137, m_squad_host);
			match_assert(THIS_FILE, 1138, m_squad_host_state.initialized);

			if (network_globals.matchmaking_nat_check_enabled)
			{
				check_nat = true;
			}
			match_assert(THIS_FILE, 1146, !check_nat || online_get_nat_type()!=_online_nat_type_strict);

			e_map_id map_id;
			s_game_variant game_variant;
			if (!multiplayer_game_hopper_pick_game(m_squad_host_state.hopper, &map_id, &game_variant))
			{
				NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: unexpectedly failed to pick map, leaving matchmaking"));
				m_matchmaking_result = _life_cycle_matchmaking_result_failed_to_pick_map;
				handled = true;
			}

			if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
			{
				level = levels_get_multiplayer_ui_level(map_id);
				if (level == NULL)
				{
					NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: unexpectedly failed to load level definition, leaving matchmaking"));
					m_matchmaking_result = _life_cycle_matchmaking_result_failed_to_get_level_definition;
					handled = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: map scenario path=%s", level->scenario_file));
				}
			}

			if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
			{
				long simulation_protocol = game_engine_variant_get_simulation_protocol(&game_variant);
				s_network_session_remote_session_join_data join_data;
				csmemset(&join_data, 0, sizeof(join_data));
				join_data.platform = _transport_platform_xbox;
				join_data.session_class = _network_session_class_xbox_live;

				match_assert(THIS_FILE, 1167, sizeof(s_transport_secure_nonce)==sizeof(s_transport_secure_identifier));
				s_transport_secure_nonce secure_nonce;
				csmemcpy(&secure_nonce, squad_session->get_session_id(), sizeof(s_transport_secure_identifier));

				if (group_session->create_session(
					_network_session_class_xbox_live,
					join_data.platform,
					NULL,
					NULL,
					m_squad_host_state.matchmaking_composition.m_player_count,
					m_squad_host_state.matchmaking_composition.m_player_identifiers,
					m_squad_host_state.matchmaking_composition.m_player_skill_levels,
					&secure_nonce,
					NONE))
				{
					c_group_session_request_handler *request_handler = manager->get_group_session_request_handler();
					long local_peer_index;
					long host_peer_index;
					s_network_session_membership const *group_membership = group_session->get_session_membership(&local_peer_index, &host_peer_index);
					group_session->get_secure_key(&join_data.session_id, &join_data.session_key, NULL, NULL);
					join_data.host_secure_address = group_membership->peers[host_peer_index].secure_address;

					squad_session->host_parameters_set_remote_join_data(&join_data);
					group_session->leader_request_parameters_set_hopper(m_squad_host_state.hopper);
					group_session->leader_request_parameters_set_language(squad_session->get_language());
					group_session->host_parameters_set_maximum_player_count(m_squad_host_state.target_player_count);
					group_session->leader_request_parameters_set_map(_campaign_id_none, map_id, level->scenario_file);
					group_session->host_parameters_set_matchmaking_composition(&m_squad_host_state.matchmaking_composition);
					group_session->leader_request_parameters_set_simulation_protocol(simulation_protocol);
					group_session->leader_request_parameters_set_variant(&game_variant);

					unsigned __int64 game_instance;
					transport_secure_random(sizeof(game_instance), (byte *)&game_instance);
					group_session->host_parameters_set_game_instance(game_instance);

					request_handler->set_join_request_mode(c_group_session_request_handler::_join_request_mode_enqueue);
					squad_session->session_mode_transition(_network_session_mode_matchmaking_gathering);

					NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: created group session, gathering"));
					handled = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: unexpectedly failed to create group session, leaving matchmaking"));
					m_matchmaking_result = _life_cycle_matchmaking_result_failed_to_create_group_session;
					handled = true;
				}
			}
		}
	}

	return handled;
}

bool c_life_cycle_state_handler_matchmaking::update_gathering()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	c_network_session *group_session = manager->get_group_session();

	match_assert(THIS_FILE, 1280, squad_session->session_mode()==_network_session_mode_matchmaking_gathering);

	if (squad_session->session_mode() == _network_session_mode_matchmaking_gathering)
	{
		if (squad_session->is_host())
		{
			if (group_session->is_host())
			{
				e_network_game_hopper hopper = group_session->get_hopper();
				c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);
				c_network_matchmaking_composition const *matchmaking_composition = group_session->get_matchmaking_composition();
				long time_since_gather_start = network_time_since(m_gather_start_time);
				s_network_session_membership const *group_membership = group_session->get_session_membership(NULL, NULL);
				c_group_session_request_handler *request_handler = manager->get_group_session_request_handler();
				bool go_back_to_start = false;
				bool valid_gathering = true;
				bool start_game = false;
				c_network_matchmaking_state matchmaking_state;
				matchmaking_state.clear();
				char start_delay_reason[128];
				start_delay_reason[0] = '\0';

				if ((dword)group_membership->player_count > (dword)m_gather_player_count)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"logic:matchmaking: gathering progress (%d->%d players, waited %d msecs)",
						m_gather_player_count,
						group_membership->player_count,
						time_since_gather_start));
					m_gather_player_count = group_membership->player_count;
					m_gather_progress_time = network_time_get();
				}

				long time_since_last_progress = network_time_since(m_gather_progress_time);

				if (network_globals.matchmaking_no_gather)
				{
					NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: matchmaking_no_gather is true, starting over"));
					valid_gathering = false;
				}
				if (valid_gathering && hopper_configuration == NULL)
				{
					NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: hopper configuration is no longer available, exiting matchmaking"));
					m_matchmaking_result = _life_cycle_matchmaking_result_can_not_play_in_hopper;
					handled = true;
					valid_gathering = false;
				}
				if (valid_gathering && matchmaking_composition == NULL)
				{
					NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: matchmaking composition is no longer available, exiting matchmaking"));
					m_matchmaking_result = _life_cycle_matchmaking_result_can_not_play_in_hopper;
					handled = true;
					valid_gathering = false;
				}

				s_network_squad_composition squad_composition;
				if (valid_gathering && !matchmaking_calculate_group_session_squad_composition(group_session, &squad_composition))
				{
					NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: gathering squad composition is not valid, cannot start"));
					valid_gathering = false;
				}
				if (valid_gathering &&
					squad_composition.team_imbalance > hopper_configuration->get_maximum_team_imbalance() &&
					matchmaking_composition->m_player_count == group_session->get_maximum_player_count())
				{
					NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: teams are imbalanced [%d] with no space left, starting over", squad_composition.team_imbalance));
					valid_gathering = false;
				}
				if (!valid_gathering && m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
				{
					go_back_to_start = true;
				}

				if (valid_gathering)
				{
					match_assert(THIS_FILE, 1358, hopper_configuration!=NULL);
					start_game = true;

					match_assert(
						THIS_FILE,
						1387,
						g_network_configuration.life_cycle.matchmaking.join_request_wait_seconds*k_milliseconds_per_second<hopper_configuration->get_give_up_timeout_msec());

					if (request_handler->get_join_request_mode() == c_group_session_request_handler::_join_request_mode_enqueue &&
						(time_since_gather_start > g_network_configuration.life_cycle.matchmaking.join_request_wait_seconds * k_milliseconds_per_second ||
						request_handler->get_join_request_count() > g_network_configuration.life_cycle.matchmaking.join_request_count_threshold))
					{
						request_handler->set_join_request_mode(c_group_session_request_handler::_join_request_mode_accept_best);
					}

					if (start_game && !group_session->all_players_are_present(squad_session))
					{
						csnzprintf(start_delay_reason, sizeof(start_delay_reason), "not all group players are present");
						start_game = false;
					}
					if (start_game && squad_composition.squad_needed_mask != 0)
					{
						csnzprintf(start_delay_reason, sizeof(start_delay_reason), "need to make squads even [needed mask=%04x]", squad_composition.squad_needed_mask);
						start_game = false;
					}
					if (start_game)
					{
						if (group_membership->player_count != matchmaking_composition->m_player_count)
						{
							csnzprintf(
								start_delay_reason,
								sizeof(start_delay_reason),
								"waiting for players to join (actual player count=[%d], expected player count=[%d])",
								group_membership->player_count,
								matchmaking_composition->m_player_count);
							start_game = false;
						}
						else
						{
							long matching_count = 0;
							for (long i = 0; i < matchmaking_composition->m_player_count; i++)
							{
								if (group_session->player_is_member(&matchmaking_composition->m_player_identifiers[i]))
								{
									matching_count++;
								}
							}
							if (matching_count != matchmaking_composition->m_player_count)
							{
								csnzprintf(
									start_delay_reason,
									sizeof(start_delay_reason),
									"waiting for players to match composition (matchming player count=[%d], expected player count=[%d])",
									matching_count,
									matchmaking_composition->m_player_count);
								start_game = false;
							}
						}
					}
					if (start_game)
					{
						long game_start_timeout = hopper_configuration->get_game_start_timeout_msec(group_membership->player_count);
						if (game_start_timeout == LONG_MAX || game_start_timeout > time_since_last_progress)
						{
							csnzprintf(
								start_delay_reason,
								sizeof(start_delay_reason),
								"game start timeout not reached (%d==%d||%d>%d)",
								game_start_timeout,
								LONG_MAX,
								game_start_timeout,
								time_since_last_progress);
							start_game = false;
							long seconds_remaining = (game_start_timeout - time_since_last_progress) / k_milliseconds_per_second;
							matchmaking_state.set_gathering_waiting_to_start(seconds_remaining);
						}
					}
					if (start_game && hopper_configuration->is_team_based())
					{
						match_assert(THIS_FILE, 1479, squad_composition.squad_count<=k_network_maximum_squads_per_group_session);
						match_assert(THIS_FILE, 1480, hopper_configuration->get_team_count()>0);

						if (squad_composition.team_imbalance > hopper_configuration->get_maximum_team_imbalance())
						{
							csnzprintf(
								start_delay_reason,
								sizeof(start_delay_reason),
								"teams are out of balance (%d>%d)",
								squad_composition.team_imbalance,
								hopper_configuration->get_maximum_team_imbalance());
							start_game = false;
						}
					}
					if (start_game)
					{
						dword peer_not_precached_mask;
						if (!is_map_precached(group_session, &peer_not_precached_mask))
						{
							csnzprintf(
								start_delay_reason,
								sizeof(start_delay_reason),
								"map is not precached on all machines [%08x]",
								peer_not_precached_mask);
							start_game = false;
							matchmaking_state.set_gathering_waiting_for_map_load();
						}
					}
					if (!start_game && group_session->get_round_id(NULL))
					{
						NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking: while arbitrating we found that '%s', starting over", start_delay_reason));
						go_back_to_start = true;
					}
					if (start_game)
					{
						if (!group_session->get_round_id(NULL))
						{
							s_online_arbitration_round_id round_id;
							network_leaderboard_create_round_id(&round_id);
							group_session->host_parameters_set_round_id(&round_id);
						}
						request_handler->set_join_request_mode(c_group_session_request_handler::_join_request_mode_accept_existing);
						start_game = is_match_arbitrated();
					}
					if (start_game)
					{
						long team_assignments[k_maximum_players];
						if (hopper_configuration->is_team_based())
						{
							bool teams_picked = false;
							bool must_keep_squads_together = true;
							long team_imbalance;
							if (network_team_picker::can_pick_teams(
								hopper_configuration->get_team_count(),
								hopper_configuration->get_maximum_team_size(),
								hopper_configuration->is_big_squad_restrictions_enabled(),
								hopper_configuration->get_minimum_big_squad_size(),
								hopper_configuration->get_maximum_big_squad_size(),
								must_keep_squads_together,
								squad_composition.player_count,
								squad_composition.player_squad_indices,
								&team_imbalance) &&
								team_imbalance <= hopper_configuration->get_maximum_team_imbalance())
							{
								teams_picked = network_team_picker::pick_teams(
									hopper_configuration->get_team_count(),
									hopper_configuration->get_maximum_team_size(),
									hopper_configuration->is_big_squad_restrictions_enabled(),
									hopper_configuration->get_minimum_big_squad_size(),
									hopper_configuration->get_maximum_big_squad_size(),
									must_keep_squads_together,
									squad_composition.player_count,
									squad_composition.player_squad_indices,
									squad_composition.player_skill_levels,
									true,
									team_assignments);
							}
							if (!teams_picked && !hopper_configuration->is_ranked())
							{
								must_keep_squads_together = false;
								if (network_team_picker::can_pick_teams(
									hopper_configuration->get_team_count(),
									hopper_configuration->get_maximum_team_size(),
									hopper_configuration->is_big_squad_restrictions_enabled(),
									hopper_configuration->get_minimum_big_squad_size(),
									hopper_configuration->get_maximum_big_squad_size(),
									must_keep_squads_together,
									squad_composition.player_count,
									squad_composition.player_squad_indices,
									&team_imbalance) &&
									team_imbalance <= hopper_configuration->get_maximum_team_imbalance())
								{
									teams_picked = network_team_picker::pick_teams(
										hopper_configuration->get_team_count(),
										hopper_configuration->get_maximum_team_size(),
										hopper_configuration->is_big_squad_restrictions_enabled(),
										hopper_configuration->get_minimum_big_squad_size(),
										hopper_configuration->get_maximum_big_squad_size(),
										must_keep_squads_together,
										squad_composition.player_count,
										squad_composition.player_squad_indices,
										squad_composition.player_skill_levels,
										true,
										team_assignments);
								}
							}
							if (!teams_picked)
							{
								NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: gathering squad composition failed to pick teams, must starting over"));
								start_game = false;
								go_back_to_start = true;
							}
						}
						else
						{
							for (long i = 0; i < squad_composition.player_count; i++)
							{
								team_assignments[i] = i;
							}
						}
						if (start_game)
						{
							set_player_properties(hopper, &squad_composition, team_assignments);
						}
					}
				}

				if (!start_game)
				{
					if (hopper_configuration->get_give_up_timeout_msec() + m_gather_timeout_random_offset <= time_since_last_progress)
					{
						NETWORK_EVENT(_network_event_level_message, (
							"logic:matchmaking: timed out gathering, delay reason='%s' (waited [%d] msecs, time since progress [%dms]), starting over",
							start_delay_reason,
							time_since_gather_start,
							time_since_last_progress));
						go_back_to_start = true;
					}
					else
					{
						if (m_gather_delay_log_time == 0 || network_time_since(m_gather_delay_log_time) > k_matchmaking_delay_log_interval_msec)
						{
							NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: match start delayed, reason='%s'", start_delay_reason));
							m_gather_delay_log_time = network_time_get();
						}
						if (matchmaking_state.m_state == _network_matchmaking_state_none)
						{
							long seconds_remaining = (hopper_configuration->get_give_up_timeout_msec() + m_gather_timeout_random_offset - time_since_last_progress) / k_milliseconds_per_second;
							matchmaking_state.set_gathering_waiting_for_players(seconds_remaining);
						}
						group_session->host_parameters_set_matchmaking_state(&matchmaking_state);
					}
				}

				if (start_game)
				{
					match_assert(THIS_FILE, 1675, !go_back_to_start);
					squad_session->session_mode_transition(_network_session_mode_matchmaking_ready);
					NETWORK_EVENT(_network_event_level_message, (
						"logic:matchmaking: group session is ready to go, number of players=%d (gathered for %d msecs)",
						group_membership->player_count,
						time_since_gather_start));
					handled = true;
				}
				if (go_back_to_start)
				{
					match_assert(THIS_FILE, 1686, !start_game);
					request_handler->set_join_request_mode(c_group_session_request_handler::_join_request_mode_accept_existing);
					squad_session->session_mode_transition(_network_session_mode_matchmaking_start);
					handled = true;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: squad host no longer host of group when gathering, exiting matchmaking"));
				m_matchmaking_result = _life_cycle_matchmaking_result_no_longer_group_host;
				handled = true;
			}
		}
		else
		{
			check_join_remote_group();
		}
	}

	return handled;
}

bool c_life_cycle_state_handler_matchmaking::update_ready()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	c_network_session *group_session = manager->get_group_session();

	match_assert(THIS_FILE, 1721, squad_session->session_mode()==_network_session_mode_matchmaking_ready);

	handled = check_group_session_mode();
	if (!handled && !manager->is_state_change_pending())
	{
		if (squad_session->is_host())
		{
			if (group_session->is_host())
			{
				match_assert(THIS_FILE, 1731, group_session->session_mode()!=_network_session_mode_setup);
				group_session->session_mode_transition(_network_session_mode_setup);
				handled = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: squad host no longer host of group when ready, exiting matchmaking"));
				m_matchmaking_result = _life_cycle_matchmaking_result_no_longer_group_host;
				handled = true;
			}
		}
		else
		{
			check_join_remote_group();
		}
	}

	return handled;
}

void c_life_cycle_state_handler_matchmaking::check_join_remote_group()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *group_session = manager->get_group_session();
	c_network_session *squad_session = manager->get_active_squad_session();

	if (squad_session->established())
	{
		s_network_session_remote_session_join_data join_data;
		if (squad_session->get_remote_session_join_data(&join_data))
		{
			if (!group_session->disconnected() &&
				csmemcmp(group_session->get_session_id(), &join_data.session_id, sizeof(s_transport_secure_identifier)) != 0)
			{
				NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: need to join remote group but currently in different group session, disconnecting group session immediately"));
				group_session->disconnect();
			}

			if (group_session->disconnected())
			{
				long local_peer_index;
				s_network_session_membership const *squad_membership = squad_session->get_session_membership(&local_peer_index, NULL);
				long local_player_count = 0;
				s_player_identifier local_player_ids[k_number_of_users];
				long local_player_skill_levels[k_number_of_users];
				long local_player_experience[k_number_of_users];
				s_transport_secure_nonce party_nonce;

#ifdef OPENH2_NATIVE
				/* port: use the current squad roster for all three join arrays. */
				if (!network_session_membership_players_valid(squad_membership, local_peer_index))
					return;
#endif
				for (long player_index = 0; player_index < k_maximum_players; player_index++)
				{
					if (TEST_BIT(squad_membership->player_valid_flags, player_index) &&
						squad_membership->players[player_index].peer_index == local_peer_index)
					{
#ifdef OPENH2_NATIVE
						/* port: wait for membership to catch up after sign-out or a user change. */
						s_player_identifier identifier;
						s_network_session_player const *player = &squad_membership->players[player_index];
						if (local_player_count >= k_number_of_users ||
							!network_session_interface_get_local_user_identifier(player->peer_user_index, &identifier) ||
							csmemcmp(&identifier, &player->player_identifier, sizeof(identifier)) != 0)
							return;
#endif
						match_assert(THIS_FILE, 1794, local_player_count<k_number_of_users);
						local_player_ids[local_player_count] = squad_membership->players[player_index].player_identifier;
						local_player_skill_levels[local_player_count] = NONE;
						local_player_experience[local_player_count] = NONE;
						local_player_count++;
					}
				}

				if (local_player_count > 0)
				{
					bool create_player_reservations = false;
					long player_reservation_timeout_msec = 0;

					match_assert(THIS_FILE, 1791, sizeof(s_transport_secure_nonce)==sizeof(s_transport_secure_identifier));
					csmemcpy(&party_nonce, squad_session->get_session_id(), sizeof(s_transport_secure_identifier));

					if (group_session->join_remote_session(
						_network_session_class_xbox_live,
						join_data.platform,
						&join_data.session_id,
						&join_data.session_key,
						&join_data.host_secure_address,
						local_player_count,
						local_player_ids,
						local_player_skill_levels,
						local_player_experience,
						create_player_reservations,
						player_reservation_timeout_msec,
						&party_nonce,
						NULL))
					{
						NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: peer not in group session, peer initiated group join"));
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: unexpectedly peer failed to initiate join to group"));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking: can not join remote group, no local players in squad"));
				}
			}
		}
	}
}

bool c_life_cycle_state_handler_matchmaking::check_group_session_mode()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *group_session = manager->get_group_session();

	if (!group_session->disconnected() && !group_session->leaving_session() && group_session->established())
	{
		switch (group_session->session_mode())
		{
		case _network_session_mode_setup:
		case _network_session_mode_ready:
		case _network_session_mode_in_game:
			manager->request_state_change(_life_cycle_state_start_match, 0, NULL);
			m_matchmaking_result = _life_cycle_matchmaking_result_success;
			handled = true;
			break;
		case _network_session_mode_post_game:
			manager->request_state_change(_life_cycle_state_post_match, 0, NULL);
			m_matchmaking_result = _life_cycle_matchmaking_result_success;
			handled = true;
			break;
		}
	}

	return handled;
}

void c_life_cycle_state_handler_matchmaking::set_player_properties(
	e_network_game_hopper hopper,
	s_network_squad_composition const *squad_composition,
	long const *team_assignments)
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *group_session = manager->get_group_session();
	s_network_session_membership const *session_membership = group_session->get_session_membership(NULL, NULL);

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (TEST_BIT(session_membership->player_valid_flags, player_index))
		{
			long adjusted_skill_level = NONE;
			long skill_level = NONE;
			long experience = NONE;
			long team_assignment = NONE;
			s_player_identifier const *player_identifier = &session_membership->players[player_index].player_identifier;
			bool found = false;

			for (long i = 0; i < squad_composition->player_count; i++)
			{
				if (csmemcmp(player_identifier, &squad_composition->player_identifiers[i], sizeof(s_player_identifier)) == 0)
				{
					team_assignment = team_assignments[i];
					adjusted_skill_level = squad_composition->player_adjusted_skill_levels[i];
					skill_level = squad_composition->player_skill_levels[i];
					experience = squad_composition->player_experiences[i];
					found = true;
					break;
				}
			}

			if (!found)
			{
				NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: unexpectedly failed to find player in squad composition when setting teams, player will observe"));
			}

			s_player_configuration current_properties = session_membership->players[player_index].current_player_data;
			current_properties.team_index = (char)team_assignment;
			current_properties.hopper = hopper;
			current_properties.hopper_experience = experience;
			current_properties.hopper_skill_level = (short)skill_level;
			current_properties.hopper_adjusted_skill_level = (short)adjusted_skill_level;
			group_session->host_set_player_current_properties(player_index, &current_properties);
		}
	}
}

bool c_life_cycle_state_handler_matchmaking::is_match_arbitrated()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *group_session = manager->get_group_session();
	s_network_session_membership const *session_membership = group_session->get_session_membership(NULL, NULL);
	bool result = true;

	match_assert(THIS_FILE, 1949, group_session->is_host());

	for (long peer_index = 0; peer_index < session_membership->peer_count && result; peer_index++)
	{
		if (session_membership->peers[peer_index].properties.peer_arbitration_status != _arbitration_status_registered)
		{
			result = false;
		}
	}

	return result;
}

void c_life_cycle_state_handler_matchmaking::check_arbitration_registration()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *group_session = manager->get_group_session();

	if (group_session->established())
	{
		s_online_arbitration_round_id round_id;
		if (group_session->get_round_id(&round_id))
		{
			e_arbitration_status status = network_leaderboard_get_arbitration_status_using_round_id(&round_id);
			if (status == _arbitration_status_none)
			{
				s_game_variant const *game_variant = group_session->get_game_variant();
				match_assert(THIS_FILE, 1981, game_variant!=NULL);
				bool teams_enabled = game_variant->game_engine_flags.test(_game_engine_teams_enabled_bit);
				network_leaderboard_initiate_arbitration(
					group_session->get_session_id(),
					group_session->get_game_instance(),
					&round_id,
					teams_enabled);
			}
		}
		else
		{
			network_leaderboard_abort_arbitration(true);
		}
	}
}

void c_life_cycle_state_handler_matchmaking::squad_host_check_arbitration()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *group_session = manager->get_group_session();
	c_network_session *squad_session = manager->get_active_squad_session();
	bool registering = false;
	bool error = false;

	match_assert(THIS_FILE, 2011, squad_session->is_host());
	match_assert(THIS_FILE, 2012, m_matchmaking_result==_life_cycle_matchmaking_result_in_progress);
	match_assert(THIS_FILE, 2013, m_squad_host);
	match_assert(THIS_FILE, 2014, m_squad_host_state.initialized);

	if (group_session->established())
	{
		s_network_session_membership const *group_membership = group_session->get_session_membership(NULL, NULL);
		for (long peer_index = 0; peer_index < group_membership->peer_count; peer_index++)
		{
			if (squad_session->peer_is_member(&group_membership->peers[peer_index].secure_address))
			{
				long status = group_membership->peers[peer_index].properties.peer_arbitration_status;
				switch (status)
				{
				case _arbitration_status_none:
					break;
				case _arbitration_status_registration_in_progress:
				case _arbitration_status_registered:
					registering = true;
					break;
				default:
					{
						NETWORK_EVENT(_network_event_level_warning, (
							"logic:matchmaking: squad host found squad peer [group peer index #%d] in unexpected state %d while waiting to register",
							peer_index,
							status));
						error = true;
					}
					break;
				}
			}
		}
	}

	if (error)
	{
		NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking: one or more squad peers have failed to register for arbitration, leaving matchmaking"));
		m_matchmaking_result = _life_cycle_matchmaking_result_failed_arbitration_registration;
	}
	else if (!registering && squad_session->get_matchmaking_abort_requested())
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: squad host aborting matchmaing"));
		m_matchmaking_result = _life_cycle_matchmaking_result_aborted;
	}
}

void c_life_cycle_state_handler_matchmaking::squad_host_initialize_state()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	long host_peer_index;
	s_network_session_membership const *squad_membership = squad_session->get_session_membership(NULL, &host_peer_index);

	match_assert(THIS_FILE, 2086, m_squad_host);
	match_assert(THIS_FILE, 2087, !m_squad_host_state.initialized);
	match_assert(THIS_FILE, 2088, m_matchmaking_result==_life_cycle_matchmaking_result_in_progress);

	squad_session->host_parameters_clear_matchmaking_abort();

	if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
	{
		c_network_matchmaking_composition const *composition = squad_session->get_matchmaking_composition();
		if (composition != NULL)
		{
			m_squad_host_state.matchmaking_composition = *composition;
			match_assert(THIS_FILE, 2101, m_squad_host_state.matchmaking_composition.valid());
			if (m_squad_host_state.matchmaking_composition.m_player_count == 0)
			{
				NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: squad matchmaking composition has zero players, exiting matchmaking"));
				m_matchmaking_result = _life_cycle_matchmaking_result_unknown_failure;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: squad matchmaking composition was not set at matchmaking start, exiting matchmaking"));
			m_matchmaking_result = _life_cycle_matchmaking_result_unknown_failure;
		}
	}

	if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
	{
		e_network_game_hopper hopper = squad_session->get_hopper();
		if (hopper != _network_game_hopper_none)
		{
			m_squad_host_state.hopper = hopper;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: hopper was not set at matchmaking start, exiting matchmaking"));
			m_matchmaking_result = _life_cycle_matchmaking_result_unknown_failure;
		}
	}

	if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
	{
		c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(m_squad_host_state.hopper);
		if (hopper_configuration != NULL)
		{
			m_squad_host_state.hopper_configuration = *hopper_configuration;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: hopper configuration was not set at matchmaking start, exiting matchmaking"));
			m_matchmaking_result = _life_cycle_matchmaking_result_unknown_failure;
		}
	}

	if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
	{
		long target_players;
		matchmaking_calculate_best_possible_host(host_peer_index, squad_membership, NULL, NULL, NULL, &target_players);
		m_squad_host_state.target_player_count = NONE;
		if (m_squad_host_state.hopper_configuration.is_team_based())
		{
			match_assert(THIS_FILE, 2157, m_squad_host_state.hopper_configuration.get_team_count());
			match_assert(THIS_FILE, 2158, m_squad_host_state.hopper_configuration.get_minimum_team_size());
			if (m_squad_host_state.hopper_configuration.get_team_count() > 0 &&
				m_squad_host_state.hopper_configuration.get_minimum_team_size() > 0)
			{
				long team_size = target_players / m_squad_host_state.hopper_configuration.get_team_count();
				if (team_size >= m_squad_host_state.hopper_configuration.get_minimum_team_size())
				{
					team_size = team_size > m_squad_host_state.hopper_configuration.get_maximum_team_size()
						? m_squad_host_state.hopper_configuration.get_maximum_team_size()
						: team_size;
					m_squad_host_state.target_player_count = team_size * m_squad_host_state.hopper_configuration.get_team_count();
				}
			}
		}
		else if (target_players >= m_squad_host_state.hopper_configuration.get_minimum_player_count())
		{
			target_players = target_players > m_squad_host_state.hopper_configuration.get_maximum_player_count()
				? m_squad_host_state.hopper_configuration.get_maximum_player_count()
				: target_players;
			m_squad_host_state.target_player_count = target_players;
		}
	}

	if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
	{
		m_squad_host_state.clan_based = matchmaking_is_squad_clan_based(squad_membership, &m_squad_host_state.clan_identifier, NULL, NULL);
		matchmaking_calculate_best_possible_host(
			host_peer_index,
			squad_membership,
			NULL,
			&m_squad_host_state.best_host_downstream_bps,
			&m_squad_host_state.best_host_upstream_bps,
			NULL);
	}

	if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
	{
		m_squad_host_state.initialized = true;
	}
}

void c_life_cycle_state_handler_matchmaking::squad_host_check_membership()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	s_network_session_membership const *squad_membership = squad_session->get_session_membership(NULL, NULL);

	match_assert(THIS_FILE, 2220, squad_session->is_host());
	match_assert(THIS_FILE, 2221, m_squad_host);
	match_assert(THIS_FILE, 2222, m_squad_host_state.initialized);
	match_assert(THIS_FILE, 2223, m_matchmaking_result==_life_cycle_matchmaking_result_in_progress);

	if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
	{
		if (m_squad_host_state.matchmaking_composition.m_player_count == squad_membership->player_count)
		{
			long missing_stats_count = 0;
			for (long player_index = 0; player_index < k_maximum_players; player_index++)
			{
				if (TEST_BIT(squad_membership->player_valid_flags, player_index))
				{
					s_network_session_player const *player = &squad_membership->players[player_index];
					long composition_index = m_squad_host_state.matchmaking_composition.find_player(&player->player_identifier);
					if (composition_index != NONE)
					{
						if (!player_identifier_is_guest(&player->player_identifier))
						{
							if (m_squad_host_state.matchmaking_composition.m_player_skill_levels[composition_index] == NONE ||
								m_squad_host_state.matchmaking_composition.m_player_experiences[composition_index] == NONE)
							{
								missing_stats_count++;
								if (player->current_player_data.hopper == m_squad_host_state.hopper &&
									player->current_player_data.hopper_experience != NONE &&
									player->current_player_data.hopper_skill_level != NONE)
								{
									m_squad_host_state.matchmaking_composition.m_player_skill_levels[composition_index] = player->current_player_data.hopper_skill_level;
									m_squad_host_state.matchmaking_composition.m_player_experiences[composition_index] = player->current_player_data.hopper_experience;
									missing_stats_count--;
								}
							}
						}
						else
						{
							m_squad_host_state.matchmaking_composition.m_player_skill_levels[composition_index] = NONE;
							m_squad_host_state.matchmaking_composition.m_player_experiences[composition_index] = NONE;
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_message, (
							"logic:matchmaking: squad membership has changed, player %s no longer exists in squad",
							player_identifier_get_string(&player->player_identifier)));
						m_matchmaking_result = _life_cycle_matchmaking_result_membership_changed;
					}
				}
			}
			m_squad_host_state.stats_valid = (missing_stats_count == 0);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"logic:matchmaking: squad membership has changed, number of players changed during matchmaking from %d to %d",
				m_squad_host_state.matchmaking_composition.m_player_count,
				squad_membership->player_count));
			m_matchmaking_result = _life_cycle_matchmaking_result_membership_changed;
		}
	}

	if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress)
	{
		match_assert(THIS_FILE, 2292, m_squad_host_state.hopper!=_network_game_hopper_none);
		for (long peer_index = 0; peer_index < squad_membership->peer_count; peer_index++)
		{
			long hopper_status = squad_membership->peers[peer_index].properties.peer_hopper_status[m_squad_host_state.hopper];
			if (hopper_status != _hopper_status_ok)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"logic:matchmaking: squad membership has changed, found peer #%d with hopper status %d",
					peer_index,
					hopper_status));
				m_matchmaking_result = _life_cycle_matchmaking_result_membership_changed;
				break;
			}
		}
	}

	if (m_matchmaking_result == _life_cycle_matchmaking_result_in_progress && m_squad_host_state.stats_valid)
	{
		long player_count = m_squad_host_state.matchmaking_composition.m_player_count;
		long const *squad_skill_levels = m_squad_host_state.matchmaking_composition.m_player_skill_levels;
		long skill_min = k_maximum_player_skill_level;
		long skill_max = 0;
		long total_skill_level = 0;
		long non_guest_player_count = 0;

		for (long i = 0; i < player_count; i++)
		{
			long skill = squad_skill_levels[i];
			if (skill != NONE)
			{
				skill_min = skill_min > skill ? skill : skill_min;
				skill_max = skill_max > skill ? skill_max : skill;
				total_skill_level += skill;
				non_guest_player_count++;
			}
		}

		if (non_guest_player_count > 0)
		{
			m_squad_host_state.maximum_skill_level = skill_max;
			m_squad_host_state.minimum_skill_level = skill_min;
			m_squad_host_state.average_skill_level = total_skill_level / non_guest_player_count;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: squad membership invalid, did not find any non-guests"));
			m_matchmaking_result = _life_cycle_matchmaking_result_unknown_failure;
		}
	}
}
