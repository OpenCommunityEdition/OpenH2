/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "interface/user_interface_guide.h"
#include "main/licensing.h"
#include "networking/locator/network_locator_search.h"
#include "networking/logic/life_cycle/life_cycle_handler_joining.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters_session.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\logic\\life_cycle\\life_cycle_handler_joining.cpp"

/* ---------- public code */

void c_life_cycle_state_handler_joining::initialize(c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_joining,
		requires_squad_session);
	m_join_result = _life_cycle_join_result_generic_error;
	m_find_online_friend_task_index = NONE;
	m_query_session_qos_index = NONE;
	m_remote_join_data_valid = false;
	m_find_session_in_progress = false;
	m_joining_via_invite = false;
	m_session_search_started = false;
	m_join_complete = false;
	m_last_migration_start_request_time = 0;
	m_migration_started = false;
	m_squadless_join_initiated = false;
	m_join_aborted = false;
	m_last_migration_abort_request_time = 0;
}

void c_life_cycle_state_handler_joining::dispose()
{
	cleanup();
	c_life_cycle_state_handler::dispose();
}

void c_life_cycle_state_handler_joining::cleanup()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *target_squad_session = manager->get_target_squad_session();

	if (m_join_result == _life_cycle_join_result_in_progress)
	{
		m_join_result = _life_cycle_join_result_generic_error;
	}
	if (m_query_session_qos_index != NONE)
	{
		transport_qos_delete(m_query_session_qos_index);
		m_query_session_qos_index = NONE;
	}
	if (!target_squad_session->disconnected() && !target_squad_session->leaving_session())
	{
		NETWORK_EVENT(_network_event_level_message, ("lifecycle:joining: cleanup(): leaving target squad"));
		target_squad_session->leave_session(false);
	}
	m_remote_join_data_valid = false;
	m_find_session_in_progress = false;
	m_joining_via_invite = false;
	m_session_search_started = false;
	m_join_complete = false;
	m_last_migration_start_request_time = 0;
	m_migration_started = false;
	m_squadless_join_initiated = false;
	m_join_aborted = false;
	m_last_migration_abort_request_time = 0;
}

void c_life_cycle_state_handler_joining::check_pre_conditions(
	bool joining_session)
{
	c_life_cycle_state_manager *manager = get_manager();
	e_life_cycle_state current_state = manager->get_current_state();
	c_network_session *target_squad_session = manager->get_target_squad_session();

	match_assert(THIS_FILE, 107, m_join_result==_life_cycle_join_result_in_progress);

	if (!joining_session)
	{
		if (current_state != _life_cycle_state_pre_game &&
			current_state != _life_cycle_state_none &&
			current_state != _life_cycle_state_post_game)
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:join: tried to join when in wrong life cycle state %d", current_state));
			m_join_result = _life_cycle_join_result_wrong_life_cycle_state;
		}

		if (m_join_result == _life_cycle_join_result_in_progress &&
			!target_squad_session->disconnected() &&
			!target_squad_session->is_leader())
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:join: tried to initiate join when not leader of squad", current_state));
			m_join_result = _life_cycle_join_result_not_squad_leader;
		}
	}
}

void c_life_cycle_state_handler_joining::check_remote_pre_conditions(
	long local_player_count,
	s_network_squad_status_data const *squad_status)
{
	bool check_preconditions = true;
	if (network_globals.ignore_join_checking)
	{
		check_preconditions = false;
	}
	if (check_preconditions && squad_status != NULL)
	{
		if (network_build_is_compatible(squad_status->executable_type, squad_status->executable_version, squad_status->compatible_version))
		{
			bool can_join = false;
			bool multiplayer_allowed = user_interface_guide_get()->has_multiplayer_privilege();

			switch (squad_status->session_privacy_mode)
			{
			case _network_game_privacy_open:
				can_join = true;
				break;
			case _network_game_privacy_gold_only:
				can_join = multiplayer_allowed;
				break;
			case _network_game_privacy_invitation_only:
				can_join = true;
				break;
			}

			if (squad_status->games[0].map_id == _map_id_none &&
				user_interface_guide_get()->signin_state == _xlive_signin_state_signed_in_to_live &&
				!user_interface_guide_get()->has_user_created_content_privilege())
			{
				can_join = false;
			}

			if (can_join &&
				!squad_status->server_hosted &&
				!multiplayer_allowed &&
				network_session_class_is_online(squad_status->session_class))
			{
				NETWORK_EVENT(_network_event_level_message, ("logic:join: join prohibited: no silver on peer-hosted games"));
				can_join = false;
			}

			if (can_join)
			{
				if (local_player_count > squad_status->open_private_slot_count + squad_status->open_public_slot_count)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"logic:join: squad status indicates game is full (open slots %d, player count %d)",
						squad_status->open_public_slot_count,
						local_player_count));
					m_join_result = _life_cycle_join_result_not_enough_space;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, (
					"logic:join: squad status prohibits this user from joining (privacy %d, open slots %d)",
					squad_status->session_privacy_mode,
					squad_status->open_public_slot_count));
				m_join_result = _life_cycle_join_result_game_not_open;
			}
		}
		else
		{
			long local_executable_type;
			long local_executable_version;
			long local_compatible_version;
			network_get_build_identifiers(&local_executable_type, &local_executable_version, &local_compatible_version);
			NETWORK_EVENT(_network_event_level_warning, (
				"logic:join: this squad is %d/%d (%s) and you are %d/%d (%s)",
				squad_status->executable_version,
				squad_status->compatible_version,
				network_describe_executable_type(squad_status->executable_type),
				local_executable_version,
				local_compatible_version,
				network_describe_executable_type(local_executable_type)));
			m_join_result = _life_cycle_join_result_incompatible_build;
		}

		if (squad_status->life_cycle_state == _life_cycle_state_joining)
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:join: remote squad is in the process of joining another session, can not join at this time"));
			m_join_result = _life_cycle_join_result_target_is_joining;
		}
	}

	if (m_join_result == _life_cycle_join_result_in_progress)
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:join: remote squad remote-preconditions passed"));
	}
}

void c_life_cycle_state_handler_joining::join_game(
	s_network_squad_status_data const *remote_squad_status,
	long local_player_count,
	s_player_identifier const *local_players,
	wchar_t const *const *local_player_names)
{
	match_assert(THIS_FILE, 251, local_player_count>0 && local_player_count<=k_number_of_users);

	m_join_result = _life_cycle_join_result_in_progress;
	check_pre_conditions(false);
	if (m_join_result == _life_cycle_join_result_in_progress)
	{
		check_remote_pre_conditions(local_player_count, remote_squad_status);
	}
	if (m_join_result == _life_cycle_join_result_in_progress)
	{
		c_life_cycle_state_manager *manager = get_manager();
		m_local_player_count = local_player_count;
		csmemset(m_local_players, 0, sizeof(m_local_players));
		csmemcpy(m_local_players, local_players, local_player_count * sizeof(s_player_identifier));
		csmemset(m_local_player_names, 0, sizeof(m_local_player_names));
		for (long player_index = 0; player_index < local_player_count; player_index++)
		{
			wcsncpy_s(m_local_player_names[player_index], NUMBEROF(m_local_player_names[player_index]), local_player_names[player_index], _TRUNCATE);
		}

		match_assert(THIS_FILE, 276, remote_squad_status);
		m_remote_join_data.platform = (e_transport_platform)remote_squad_status->platform;
		m_remote_join_data.session_id = remote_squad_status->session_id;
		m_remote_join_data.session_key = remote_squad_status->session_key;
		m_remote_join_data.host_secure_address = remote_squad_status->host_address;
		m_remote_join_data.session_class = (e_network_session_class)remote_squad_status->session_class;
		m_remote_join_data_valid = true;
		m_find_session_in_progress = false;
		m_joining_via_invite = false;
		manager->request_state_change(_life_cycle_state_joining, 0, NULL);
		NETWORK_EVENT(_network_event_level_message, ("logic:join: attempting to join game, entering joining state"));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:join: unable to join game (result %d)", m_join_result));
	}
}

void c_life_cycle_state_handler_joining::join_session(
	bool invited,
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *session_key,
	s_transport_secure_address const *host_address,
	s_network_squad_status_data const *remote_squad_status,
	long local_player_count,
	s_player_identifier const *local_players,
	wchar_t const *const *local_player_names,
	bool from_message)
{
	m_join_result = _life_cycle_join_result_in_progress;
	check_pre_conditions(true);
	if (m_join_result == _life_cycle_join_result_in_progress)
	{
		check_remote_pre_conditions(local_player_count, remote_squad_status);
	}
	if (m_join_result == _life_cycle_join_result_in_progress)
	{
		c_life_cycle_state_manager *manager = get_manager();
		m_local_player_count = local_player_count;
		csmemset(m_local_players, 0, sizeof(m_local_players));
		csmemcpy(m_local_players, local_players, local_player_count * sizeof(s_player_identifier));
		csmemset(m_local_player_names, 0, sizeof(m_local_player_names));
		for (long player_index = 0; player_index < local_player_count; player_index++)
		{
			wcsncpy_s(m_local_player_names[player_index], NUMBEROF(m_local_player_names[player_index]), local_player_names[player_index], _TRUNCATE);
		}

		m_remote_join_data.platform = k_transport_platform_local;
		m_remote_join_data.session_id = *session_id;
		m_remote_join_data.session_key = *session_key;
		m_remote_join_data.host_secure_address = *host_address;
		m_remote_join_data.session_class = _network_session_class_xbox_live;
		m_remote_join_data_valid = true;
		m_find_session_in_progress = invited;
		m_joining_via_invite = from_message;
		manager->request_state_change(_life_cycle_state_joining, 0, NULL);
		NETWORK_EVENT(_network_event_level_message, ("logic:join: attempting to join game, entering joining state"));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:join: unable to join game (result %d)", m_join_result));
	}
}

void c_life_cycle_state_handler_joining::join_abort()
{
	if (m_join_result == _life_cycle_join_result_in_progress)
	{
		c_life_cycle_state_manager *manager = get_manager();
		c_network_session *active_squad_session = manager->get_active_squad_session();
		if (active_squad_session->disconnected() || active_squad_session->is_leader())
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:join: aborting join"));
			m_join_aborted = true;
		}
	}
}

/* the invitation knows only the virtual couch: look for the game that its players are in */
void c_life_cycle_state_handler_joining::update_find_session()
{
	if (m_join_aborted)
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:join: join aborted"));
		m_join_result = _life_cycle_join_result_aborted;
	}
	else if (!m_remote_join_data_valid)
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:join: join failed, remote join data no longer valid"));
		m_join_result = _life_cycle_join_result_live_game_unavailable;
	}
	else
	{
		if (!m_session_search_started)
		{
			if (licensing_get(_licsec_unknown0))
			{
				m_join_result = _life_cycle_join_result_generic_error;
			}
			else
			{
				m_session_search.initialize();
				m_session_search.start(false, NULL, (unsigned __int64 const *)&m_remote_join_data.session_id, 1, NULL, 0, true, false);
				m_session_search_started = true;
			}
		}

		if (m_session_search_started)
		{
			s_available_session session;

			if (m_session_search.get_results(&session, 1) > 0)
			{
				m_session_search.dispose();
				m_session_search_started = false;
				m_find_session_in_progress = false;

				if (session.status_data_valid)
				{
					if (session.status_data.session_privacy_mode == _network_game_privacy_invitation_only && !m_joining_via_invite)
					{
						m_join_result = _life_cycle_join_result_game_not_open;
					}
					else
					{
						m_remote_join_data.host_secure_address = session.status_data.host_address;
						m_remote_join_data.session_id = session.status_data.session_id;
						m_remote_join_data.session_key = session.status_data.session_key;
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("logic:join: join failed, game info based on virtual couch id is invalid"));
					m_join_result = _life_cycle_join_result_failed_to_find_session;
				}
			}
			else if (!m_session_search.search_active())
			{
				m_session_search.dispose();
				m_session_search_started = false;
				m_find_session_in_progress = false;
				m_joining_via_invite = false;
				NETWORK_EVENT(_network_event_level_warning, ("logic:join: join failed, failed to find game info based on virtual couch id"));
				m_join_result = _life_cycle_join_result_failed_to_find_session;
			}
		}
	}
}

void c_life_cycle_state_handler_joining::update_migration()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 382, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 383, !active_squad_session->disconnected());

	if (m_join_aborted)
	{
		if (active_squad_session->is_leader())
		{
			if (active_squad_session->session_mode() != _network_session_mode_idle)
			{
				request_migration_abort();
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("logic:join: join aborted"));
				m_join_result = _life_cycle_join_result_aborted;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:join: join aborted but not the leader"));
			m_join_result = _life_cycle_join_result_generic_error;
		}
	}
	else
	{
		switch (active_squad_session->session_mode())
		{
		case _network_session_mode_migration_start:
			update_migration_start();
			break;
		case _network_session_mode_migration_joining:
			update_migration_joining();
			break;
		case _network_session_mode_migration_waiting:
			update_migration_waiting();
			break;
		case _network_session_mode_migration_disbanding:
			update_migration_disbanding();
			break;
		default:
			if (!active_squad_session->is_leader())
			{
				if (active_squad_session->session_mode() == _network_session_mode_idle)
				{
					NETWORK_EVENT(_network_event_level_warning, ("logic:join: join aborted, going back to idle"));
					m_join_result = _life_cycle_join_result_aborted;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"logic:join: join failed, active squad non-leader in non-migration mode %d",
						active_squad_session->session_mode()));
					m_join_result = _life_cycle_join_result_generic_error;
				}
			}
			else if (!m_migration_started)
			{
				request_migration_start();
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("logic:join: join failed, migration attempt failed"));
				m_join_result = _life_cycle_join_result_generic_error;
			}
			break;
		}
	}
}

void c_life_cycle_state_handler_joining::request_migration_abort()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 454, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 455, !active_squad_session->disconnected());
	match_assert(THIS_FILE, 456, active_squad_session->is_leader());

	if (active_squad_session->session_mode() != _network_session_mode_idle)
	{
		if (m_last_migration_abort_request_time == 0 ||
			network_time_since(m_last_migration_abort_request_time) > g_network_configuration.life_cycle.joining.request_migration_abort_retry_interval_msec)
		{
			active_squad_session->leader_request_mode_transition(_network_session_mode_idle);
			m_last_migration_abort_request_time = network_time_get();
		}
	}
}

void c_life_cycle_state_handler_joining::request_migration_start()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 475, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 476, !active_squad_session->disconnected());
	match_assert(THIS_FILE, 477, active_squad_session->is_leader());

	if (m_remote_join_data_valid &&
		active_squad_session->remote_session_join_data_valid(&m_remote_join_data))
	{
		if (active_squad_session->session_mode() != _network_session_mode_migration_start)
		{
			if (m_last_migration_start_request_time == 0 ||
				network_time_since(m_last_migration_start_request_time) > g_network_configuration.life_cycle.joining.request_migration_start_retry_interval_msec)
			{
				active_squad_session->leader_request_parameters_set_remote_join_data(&m_remote_join_data);
				active_squad_session->leader_request_mode_transition(_network_session_mode_migration_start);
				m_last_migration_start_request_time = network_time_get();
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("logic:join: can not initiate migration, remote data is not valid"));
		m_join_result = _life_cycle_join_result_generic_error;
	}
}

void c_life_cycle_state_handler_joining::update_migration_start()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 505, active_squad_session->session_mode()==_network_session_mode_migration_start);
	match_assert(THIS_FILE, 506, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 507, !active_squad_session->disconnected());

	m_migration_started = true;

	if (active_squad_session->is_host())
	{
		if (active_squad_session->get_remote_session_join_data(&m_remote_join_data))
		{
			m_remote_join_data_valid = true;
			if (initiate_join(true, true))
			{
				active_squad_session->session_mode_transition(_network_session_mode_migration_joining);
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:join: squad join attempt failed, unable to get remote join data"));
			m_join_result = _life_cycle_join_result_generic_error;
		}
	}
}

void c_life_cycle_state_handler_joining::update_migration_joining()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();
	c_network_session *target_squad_session = manager->get_target_squad_session();

	match_assert(THIS_FILE, 536, active_squad_session->session_mode()==_network_session_mode_migration_joining);

	m_migration_started = true;

	if (active_squad_session->is_host())
	{
		if (target_squad_session->disconnected())
		{
			NETWORK_EVENT(_network_event_level_warning, ("logic:join: migration to remote session failed, join to not complete successfully"));
			m_join_result = _life_cycle_join_result_generic_error;
		}
		else if (target_squad_session->established())
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:join: target session is established, waiting for peers to join"));
			active_squad_session->session_mode_transition(_network_session_mode_migration_waiting);
			m_migration_wait_start_time = network_time_get();
		}
	}
}

void c_life_cycle_state_handler_joining::update_migration_waiting()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();
	c_network_session *target_squad_session = manager->get_target_squad_session();

	m_migration_started = true;
	if (active_squad_session->session_mode() == _network_session_mode_migration_waiting)
	{
		if (active_squad_session->is_host())
		{
			if (!target_squad_session->established())
			{
				NETWORK_EVENT(_network_event_level_warning, ("logic:join: joing to remote session failed while waiting"));
				m_join_result = _life_cycle_join_result_generic_error;
			}
			else
			{
				bool all_present = target_squad_session->all_players_are_present(active_squad_session);
				if (all_present)
				{
					NETWORK_EVENT(_network_event_level_message, ("logic:join: everyone made it, disbanding active session"));
					active_squad_session->session_mode_transition(_network_session_mode_migration_disbanding);
					m_migration_disband_start_time = network_time_get();
				}
				else if (network_time_since(m_migration_wait_start_time) > g_network_configuration.life_cycle.joining.network_session_migration_wait_timeout_msec)
				{
					NETWORK_EVENT(_network_event_level_warning, ("logic:join: migration wait timeout reached, aborting migration"));
					m_join_result = _life_cycle_join_result_generic_error;
				}
			}
		}
		else if (target_squad_session->disconnected() &&
			active_squad_session->established() &&
			active_squad_session->get_remote_session_join_data(&m_remote_join_data))
		{
			long local_peer_index;
			s_network_session_membership const *membership = active_squad_session->get_session_membership(&local_peer_index, NULL);
			m_local_player_count = 0;
			for (long player_index = 0; player_index < k_maximum_players; player_index++)
			{
				if (TEST_BIT(membership->player_valid_flags, player_index))
				{
					s_network_session_player const *player = &membership->players[player_index];
					if (player->peer_index == local_peer_index)
					{
						csmemcpy(&m_local_players[m_local_player_count], &player->player_identifier, sizeof(s_player_identifier));
						m_local_player_count++;
					}
				}
			}
			m_remote_join_data_valid = true;
			initiate_join(false, false);
		}
	}
}

void c_life_cycle_state_handler_joining::update_migration_disbanding()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();
	c_network_session *target_squad_session = manager->get_target_squad_session();

	match_assert(THIS_FILE, 655, active_squad_session->session_mode()==_network_session_mode_migration_disbanding);

	m_migration_started = true;

	if (target_squad_session->established())
	{
		if (active_squad_session->is_host())
		{
			s_network_session_membership const *membership = active_squad_session->get_session_membership(NULL, NULL);
			bool timeout = network_time_since(m_migration_disband_start_time) > g_network_configuration.life_cycle.joining.network_session_migration_disband_timeout_msec;
			if (membership->peer_count == 1 || timeout)
			{
				if (timeout)
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"logic:join: migration disband timeout reached, forcing a switch (peer count=%d)",
						membership->peer_count));
				}
				m_join_complete = true;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:join: join successfull, switching to target"));
			m_join_complete = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("logic:join: lost target session while disbanding"));
		m_join_result = _life_cycle_join_result_generic_error;
	}
}

void c_life_cycle_state_handler_joining::update_squadless_join_initiation()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 697, active_squad_session->disconnected());
	match_assert(THIS_FILE, 698, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 699, !m_squadless_join_initiated);
	match_assert(THIS_FILE, 700, m_remote_join_data_valid);

	if (initiate_join(false, true))
	{
		m_squadless_join_initiated = true;
	}
}

void c_life_cycle_state_handler_joining::update_squadless_join_completion()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *target_squad_session = manager->get_target_squad_session();

	match_assert(THIS_FILE, 714, m_squadless_join_initiated);
	match_assert(THIS_FILE, 715, m_join_result==_life_cycle_join_result_in_progress);

	if (!target_squad_session->joining_session())
	{
		if (!target_squad_session->disconnected())
		{
			if (target_squad_session->established())
			{
				m_join_complete = true;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("logic:join: squadless join to remote squad failed"));
			m_join_result = _life_cycle_join_result_generic_error;
		}
	}
}

void c_life_cycle_state_handler_joining::update_squadless_join()
{
	if (m_join_aborted)
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:join: join aborted"));
		m_join_result = _life_cycle_join_result_aborted;
	}
	else if (!m_remote_join_data_valid)
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:join: join failed, no longer part of squad session"));
		m_join_result = _life_cycle_join_result_aborted;
	}
	else
	{
		if (!m_squadless_join_initiated)
		{
			update_squadless_join_initiation();
		}
		if (m_squadless_join_initiated)
		{
			update_squadless_join_completion();
		}
	}
}

bool c_life_cycle_state_handler_joining::initiate_join(bool use_active_squad_membership, bool join_as_group)
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();
	c_network_session *target_squad_session = manager->get_target_squad_session();
	long player_count = 0;
	bool success = false;

	match_assert(THIS_FILE, 970, m_remote_join_data_valid);
	target_squad_session->disconnect();
	match_assert(THIS_FILE, 978, active_squad_session->remote_session_join_data_valid(&m_remote_join_data));

	if (licensing_get(_licsec_unknown0))
	{
		m_join_result = _life_cycle_join_result_generic_error;
		if (active_squad_session->established() && active_squad_session->is_host())
		{
			active_squad_session->session_mode_transition(_network_session_mode_idle);
		}
		return false;
	}

	s_player_identifier player_ids[k_maximum_players];
	wchar_t const *player_names[k_maximum_players];
	csmemset(player_ids, 0, sizeof(player_ids));
	csmemset(player_names, 0, sizeof(player_names));
	if (use_active_squad_membership)
	{
		match_assert(THIS_FILE, 996, active_squad_session->is_host());
		s_network_session_membership const *membership = active_squad_session->get_session_membership(NULL, NULL);
		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (TEST_BIT(membership->player_valid_flags, player_index))
			{
				player_ids[player_count] = membership->players[player_index].player_identifier;
				player_names[player_count] = membership->players[player_index].current_player_data.name;
				player_count++;
			}
		}
		match_assert(THIS_FILE, 1009, player_count==membership->player_count);
	}
	else
	{
		player_count = m_local_player_count;
		csmemcpy(player_ids, m_local_players, player_count * sizeof(s_player_identifier));
		for (long player_index = 0; player_index < m_local_player_count; player_index++)
		{
			player_names[player_index] = m_local_player_names[player_index];
		}
	}

	long initial_player_skill_levels[k_maximum_players];
	long initial_player_experiences[k_maximum_players];
	for (long index = 0; index < k_maximum_players; index++)
	{
		initial_player_skill_levels[index] = NONE;
		initial_player_experiences[index] = NONE;
	}

	s_transport_secure_nonce empty_nonce;
	csmemset(&empty_nonce, 0, sizeof(empty_nonce));
	if (target_squad_session->join_remote_session(
		m_remote_join_data.session_class,
		m_remote_join_data.platform,
		&m_remote_join_data.session_id,
		&m_remote_join_data.session_key,
		&m_remote_join_data.host_secure_address,
		player_count,
		player_ids,
		player_names,
		initial_player_skill_levels,
		initial_player_experiences,
		join_as_group,
		g_network_configuration.life_cycle.joining.join_remote_squad_player_reservation_timeout_msec,
		&empty_nonce))
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:join: initiated join to target session"));
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("logic:join: target squad join attempt failed"));
		if (active_squad_session->established() && active_squad_session->is_host())
		{
			active_squad_session->session_mode_transition(_network_session_mode_idle);
		}
		m_join_result = _life_cycle_join_result_generic_error;
	}

	return success;
}

bool c_life_cycle_state_handler_joining::update()
{
	bool can_exit = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();
	c_network_session *target_squad_session = manager->get_target_squad_session();

	if (m_join_result == _life_cycle_join_result_in_progress && m_find_session_in_progress)
	{
		update_find_session();
	}
	if (m_join_result == _life_cycle_join_result_in_progress && !m_find_session_in_progress)
	{
		if (!active_squad_session->disconnected())
		{
			update_migration();
		}
		else
		{
			update_squadless_join();
		}
	}
	if (m_join_result != _life_cycle_join_result_in_progress)
	{
		match_assert(THIS_FILE, 877, m_join_result!=_life_cycle_join_result_success);
		if (active_squad_session->is_host())
		{
			active_squad_session->session_mode_transition(_network_session_mode_idle);
		}
	}
	if (m_join_complete)
	{
		match_assert(THIS_FILE, 889, !m_join_aborted);
		match_assert(THIS_FILE, 890, m_join_result==_life_cycle_join_result_in_progress);
		match_assert(THIS_FILE, 891, target_squad_session->established());
		NETWORK_EVENT(_network_event_level_message, ("logic:join: switching to target session"));
		if (target_squad_session->map_is_custom() && !user_interface_guide_get()->has_user_created_content_privilege())
		{
			m_join_result = _life_cycle_join_result_member_content_disabled;
		}
		else
		{
			manager->swap_squad_sessions();
			active_squad_session = manager->get_active_squad_session();
			target_squad_session = manager->get_target_squad_session();
			m_join_result = _life_cycle_join_result_success;
		}
	}
	if (m_join_result != _life_cycle_join_result_in_progress)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"lifecycle:joining: join no longer in progress (result %d), leaving target squad",
			m_join_result));
		target_squad_session->leave_session(false);
		manager->request_state_change(_life_cycle_state_pre_game, 0, NULL);
	}

	return can_exit;
}

void c_life_cycle_state_handler_joining::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	match_assert(THIS_FILE, 928, entry_data_size==0);
	match_assert(THIS_FILE, 929, entry_data==NULL);
	c_life_cycle_state_handler::enter(from, 0, NULL);
	m_migration_wait_start_time = 0;
	m_migration_disband_start_time = 0;
	m_join_result = _life_cycle_join_result_in_progress;
	match_assert(THIS_FILE, 937, m_query_session_qos_index==NONE);
	NETWORK_EVENT(_network_event_level_message, ("logic:join: enter join state"));
}

void c_life_cycle_state_handler_joining::exit(c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);
	NETWORK_EVENT(_network_event_level_message, ("logic:join: exit join state to '%s'", to->get_state_string()));
	cleanup();
}
