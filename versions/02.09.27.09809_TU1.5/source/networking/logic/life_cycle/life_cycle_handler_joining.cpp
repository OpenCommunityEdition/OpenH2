/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "networking/logic/life_cycle/life_cycle_handler_joining.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/network_logic.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_session_xbox.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters_session.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\life_cycle\\life_cycle_handler_joining.cpp"

/* ---------- types */

/* initiate_join copies the identifiers of the occupied player slots into the request. */
typedef char t_network_session_membership_layout[
	sizeof(s_network_session_membership) == 0x2494 &&
	offsetof(s_network_session_membership, player_count) == 0x10CC &&
	offsetof(s_network_session_membership, player_valid_flags) == 0x10D0 &&
	offsetof(s_network_session_membership, players) == 0x10D4 ? 1 : -1];
typedef char t_network_session_player_layout[
	sizeof(s_network_session_player) == 0x13C &&
	offsetof(s_network_session_player, peer_index) == 0xC ? 1 : -1];
typedef char t_player_identifier_layout[sizeof(s_player_identifier) == 0xC ? 1 : -1];

/* ---------- public code */

void c_life_cycle_state_handler_joining::initialize(c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	bool requires_group_session = false;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_joining,
		requires_squad_session,
		requires_group_session);
	m_join_result = _life_cycle_join_result_generic_error;
	m_find_online_friend_task_index = NONE;
	m_query_session_qos_index = NONE;
	m_remote_join_data_valid = false;
	m_find_online_friend_in_progress = false;
	m_joining_via_invite = false;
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
	if (m_find_online_friend_task_index != NONE)
	{
		online_task_dispose(m_find_online_friend_task_index);
		m_find_online_friend_task_index = NONE;
	}
	if (m_query_session_qos_index != NONE)
	{
		transport_qos_delete(m_query_session_qos_index);
		m_query_session_qos_index = NONE;
	}
	if (!target_squad_session->disconnected() && !target_squad_session->leaving_session())
	{
		NETWORK_EVENT(_network_event_level_message, ("lifecycle:joining: cleanup(): leaving target squad"));
		target_squad_session->leave_session();
	}
	m_remote_join_data_valid = false;
	m_find_online_friend_in_progress = false;
	m_joining_via_invite = false;
	m_join_complete = false;
	m_last_migration_start_request_time = 0;
	m_migration_started = false;
	m_squadless_join_initiated = false;
	m_join_aborted = false;
	m_last_migration_abort_request_time = 0;
}

void c_life_cycle_state_handler_joining::check_pre_conditions()
{
	c_life_cycle_state_manager *manager = get_manager();
	e_life_cycle_state current_state = manager->get_current_state();
	c_network_session *active_squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 103, m_join_result==_life_cycle_join_result_in_progress);

	if (current_state != _life_cycle_state_pre_game &&
		current_state != _life_cycle_state_none &&
		current_state != _life_cycle_state_post_game &&
		current_state != _life_cycle_state_post_match)
	{
		NETWORK_EVENT(_network_event_level_error, ("logic:join: tried to join when in wrong life cycle state %d", current_state));
		m_join_result = _life_cycle_join_result_wrong_life_cycle_state;
	}

	if (m_join_result == _life_cycle_join_result_in_progress &&
		!active_squad_session->disconnected() &&
		!active_squad_session->is_leader())
	{
		NETWORK_EVENT(_network_event_level_error, ("logic:join: tried to initiate join when not leader of squad", current_state));
		m_join_result = _life_cycle_join_result_not_squad_leader;
	}
}

void c_life_cycle_state_handler_joining::join_online_friend(
	_XONLINE_FRIEND const *online_friend,
	long local_player_count,
	s_player_identifier const *local_players,
	bool joining_via_invite)
{
	match_assert(THIS_FILE, 134, local_player_count>0 && local_player_count<=k_number_of_users);

	m_join_result = _life_cycle_join_result_in_progress;
	m_joining_via_invite = joining_via_invite;
	if (m_join_result == _life_cycle_join_result_in_progress)
	{
		check_pre_conditions();
	}
	if (m_join_result == _life_cycle_join_result_in_progress)
	{
		c_life_cycle_state_manager *manager = get_manager();
		m_online_friend = *online_friend;
		m_local_player_count = local_player_count;
		csmemset(m_local_players, 0, sizeof(m_local_players));
		csmemcpy(m_local_players, local_players, local_player_count * sizeof(s_player_identifier));
		m_find_online_friend_in_progress = true;
		manager->request_state_change(_life_cycle_state_joining, 0, NULL);
		NETWORK_EVENT(_network_event_level_message, ("logic:join: attempting to join online friend, entering joining state"));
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
	if (check_preconditions)
	{
		if (network_build_is_compatible(squad_status->executable_type, squad_status->executable_version, squad_status->compatible_version))
		{
			long local_session_class = online_connection_established() ? _network_session_class_xbox_live : _network_session_class_system_link;
			if (squad_status->session_class == local_session_class)
			{
				if (squad_status->session_privacy_mode == _network_game_privacy_open)
				{
					if (local_player_count <= squad_status->open_public_slot_count)
					{
					}
					else
					{
						NETWORK_EVENT(_network_event_level_message, (
							"logic:join: squad status indicates game is full (open slots %d, player count %d)",
							squad_status->open_public_slot_count,
							local_player_count));
						m_join_result = _life_cycle_join_result_not_enough_space;
					}
				}
				else if (squad_status->session_privacy_mode == _network_game_privacy_invitation_only && m_joining_via_invite)
				{
					if (local_player_count <= squad_status->open_private_slot_count)
					{
					}
					else
					{
						NETWORK_EVENT(_network_event_level_message, (
							"logic:join: squad status indicates game is full (open slots %d, player count %d)",
							squad_status->open_private_slot_count,
							local_player_count));
						m_join_result = _life_cycle_join_result_not_enough_space;
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, (
						"logic:join: squad status indicates game is not open (privacy %d, open slots %d)",
						squad_status->session_privacy_mode,
						squad_status->open_public_slot_count));
					m_join_result = _life_cycle_join_result_game_not_open;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"logic:join: this squad is %s and you are %s",
					c_network_session::get_class_string(squad_status->session_class),
					c_network_session::get_class_string(local_session_class)));
				m_join_result = _life_cycle_join_result_incompatible_session_class;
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

		if (squad_status->life_cycle_state == _life_cycle_state_start_match ||
			squad_status->life_cycle_state == _life_cycle_state_in_match ||
			squad_status->life_cycle_state == _life_cycle_state_matchmaking)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"logic:join: remote squad is in match-made game state %d, can not join",
				squad_status->life_cycle_state));
			m_join_result = _life_cycle_join_result_target_is_matchmaking;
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
	s_network_squad_status_data const *squad_status,
	long local_player_count,
	s_player_identifier const *local_players)
{
	match_assert(THIS_FILE, 281, local_player_count>0 && local_player_count<=k_number_of_users);

	m_join_result = _life_cycle_join_result_in_progress;
	check_pre_conditions();
	if (m_join_result == _life_cycle_join_result_in_progress)
	{
		check_remote_pre_conditions(local_player_count, squad_status);
	}
	if (m_join_result == _life_cycle_join_result_in_progress)
	{
		c_life_cycle_state_manager *manager = get_manager();
		m_local_player_count = local_player_count;
		csmemset(m_local_players, 0, sizeof(m_local_players));
		csmemcpy(m_local_players, local_players, local_player_count * sizeof(s_player_identifier));
		m_remote_join_data.platform = (e_transport_platform)squad_status->platform;
		m_remote_join_data.session_id = squad_status->session_id;
		m_remote_join_data.session_key = squad_status->session_key;
		m_remote_join_data.host_secure_address = squad_status->host_address;
		m_remote_join_data.session_class = (e_network_session_class)squad_status->session_class;
		m_remote_join_data_valid = true;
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

void c_life_cycle_state_handler_joining::update_find_online_friend()
{
	if (m_join_aborted)
	{
		NETWORK_EVENT(_network_event_level_warning, ("logic:join: aborting finding online friend"));
		m_join_result = _life_cycle_join_result_aborted;
	}
	else if (m_find_online_friend_task_index != NONE)
	{
		match_assert(THIS_FILE, 348, m_join_result==_life_cycle_join_result_in_progress);
		e_online_task_status task_status = online_task_get_status(m_find_online_friend_task_index);
		bool succeeded = false;
		bool search_complete = true;
		switch (task_status)
		{
		case _online_task_in_progress:
			search_complete = false;
			break;
		case _online_task_partial_results_available:
			search_complete = false;
			break;
		case _online_task_complete_success:
			succeeded = true;
			break;
		}
		if (succeeded)
		{
			s_advertised_game_session advertised_session;
			if (online_session_found(m_find_online_friend_task_index, &advertised_session))
			{
				match_assert(THIS_FILE, 373, m_query_session_qos_index==NONE);
				s_transport_qos_target qos_target;
				qos_target.id = advertised_session.id;
				qos_target.key = advertised_session.key;
				qos_target.address = advertised_session.host_address;
				m_query_session_qos_index = transport_qos_target_new(_transport_qos_type_probe_only, 1, &qos_target, g_network_configuration.life_cycle.joining.joining_search_qos_bps);
				if (m_query_session_qos_index != NONE)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"logic:join: find_online_friend succeeded, initiated qos to id/address %s/%s",
						transport_secure_identifier_get_string(&advertised_session.id),
						transport_secure_address_get_string(&advertised_session.host_address)));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("logic:join: find_online_friend failed, could not initiate qos"));
					m_join_result = _life_cycle_join_result_online_friend_qos_failed;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("logic:join: find_online_friend failed, could not find session"));
				m_join_result = _life_cycle_join_result_failed_to_find_session;
			}
		}
		if (search_complete)
		{
			online_task_dispose(m_find_online_friend_task_index);
			m_find_online_friend_task_index = NONE;
			NETWORK_EVENT(_network_event_level_message, (
				"logic:join: disposing find_online_friend task (%s)",
				m_join_result == _life_cycle_join_result_in_progress ? "SUCCESS" : "FAILED"));
		}
	}
	else if (m_query_session_qos_index != NONE)
	{
		if (transport_qos_is_complete(m_query_session_qos_index))
		{
			s_transport_qos_result qos_result;
			if (transport_qos_get_result(m_query_session_qos_index, 0, &qos_result))
			{
				s_network_squad_status_data status_data;
				if (squad_status_decode_from_block(qos_result.data_block_size, qos_result.data_block, &status_data))
				{
					NETWORK_EVENT(_network_event_level_message, ("logic:join: successfully found online friend"));
					check_remote_pre_conditions(m_local_player_count, &status_data);
					m_find_online_friend_in_progress = false;
					m_joining_via_invite = false;
					if (m_join_result == _life_cycle_join_result_in_progress)
					{
						m_remote_join_data.session_class = (e_network_session_class)status_data.session_class;
						m_remote_join_data.platform = (e_transport_platform)status_data.platform;
						m_remote_join_data.session_id = status_data.session_id;
						m_remote_join_data.session_key = status_data.session_key;
						m_remote_join_data.host_secure_address = status_data.host_address;
						m_remote_join_data_valid = true;
						NETWORK_EVENT(_network_event_level_message, ("logic:join: remote join data set, ready to start remote join"));
					}
					else
					{
						NETWORK_EVENT(_network_event_level_message, ("logic:join: check_remote_pre_conditions failed"));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("logic:join: failed to decode qos results"));
					m_join_result = _life_cycle_join_result_qos_decode_failed;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("logic:join: failed to qos friend session"));
				m_join_result = _life_cycle_join_result_qos_failed;
			}
			transport_qos_delete(m_query_session_qos_index);
			m_query_session_qos_index = NONE;
		}
	}
	else
	{
		m_find_online_friend_task_index = online_session_find_friends_game_session(&m_online_friend);
		if (m_find_online_friend_task_index != NONE)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"logic:join: initiated search task for friends game session [%s]",
				transport_secure_identifier_get_string(&m_online_friend.sessionID)));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:join: failed to start find friend task"));
			m_join_result = _life_cycle_join_result_generic_error;
		}
	}
}

void c_life_cycle_state_handler_joining::update_migration()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 495, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 496, !active_squad_session->disconnected());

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

	match_assert(THIS_FILE, 567, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 568, !active_squad_session->disconnected());
	match_assert(THIS_FILE, 569, active_squad_session->is_leader());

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

	match_assert(THIS_FILE, 588, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 589, !active_squad_session->disconnected());
	match_assert(THIS_FILE, 590, active_squad_session->is_leader());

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

	match_assert(THIS_FILE, 618, active_squad_session->session_mode()==_network_session_mode_migration_start);
	match_assert(THIS_FILE, 619, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 620, !active_squad_session->disconnected());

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

	match_assert(THIS_FILE, 649, active_squad_session->session_mode()==_network_session_mode_migration_joining);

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

	match_assert(THIS_FILE, 768, active_squad_session->session_mode()==_network_session_mode_migration_disbanding);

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

	match_assert(THIS_FILE, 807, active_squad_session->disconnected());
	match_assert(THIS_FILE, 808, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 809, !m_squadless_join_initiated);
	match_assert(THIS_FILE, 810, m_remote_join_data_valid);

	if (initiate_join(false, true))
	{
		m_squadless_join_initiated = true;
	}
}

void c_life_cycle_state_handler_joining::update_squadless_join_completion()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *target_squad_session = manager->get_target_squad_session();

	match_assert(THIS_FILE, 824, m_squadless_join_initiated);
	match_assert(THIS_FILE, 825, m_join_result==_life_cycle_join_result_in_progress);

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

	match_assert(THIS_FILE, 989, m_remote_join_data_valid);
	target_squad_session->disconnect();
	match_assert(THIS_FILE, 997, active_squad_session->remote_session_join_data_valid(&m_remote_join_data));

	s_player_identifier player_ids[k_maximum_players];
	csmemset(player_ids, 0, sizeof(player_ids));
	if (use_active_squad_membership)
	{
		match_assert(THIS_FILE, 1003, active_squad_session->is_host());
		s_network_session_membership const *membership = active_squad_session->get_session_membership(NULL, NULL);
		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (TEST_BIT(membership->player_valid_flags, player_index))
			{
				player_ids[player_count] = membership->players[player_index].player_identifier;
				player_count++;
			}
		}
		match_assert(THIS_FILE, 1015, player_count==membership->player_count);
	}
	else
	{
		player_count = m_local_player_count;
		csmemcpy(player_ids, m_local_players, player_count * sizeof(s_player_identifier));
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
		initial_player_skill_levels,
		initial_player_experiences,
		join_as_group,
		g_network_configuration.life_cycle.joining.join_remote_squad_player_reservation_timeout_msec,
		&empty_nonce,
		NULL))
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

	if (m_join_result == _life_cycle_join_result_in_progress && m_find_online_friend_in_progress)
	{
		update_find_online_friend();
	}
	if (m_join_result == _life_cycle_join_result_in_progress && !m_find_online_friend_in_progress)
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
		match_assert(THIS_FILE, 907, m_join_result!=_life_cycle_join_result_success);
		if (active_squad_session->is_host())
		{
			active_squad_session->session_mode_transition(_network_session_mode_idle);
		}
	}
	if (m_join_complete)
	{
		match_assert(THIS_FILE, 919, !m_join_aborted);
		match_assert(THIS_FILE, 920, m_join_result==_life_cycle_join_result_in_progress);
		match_assert(THIS_FILE, 921, target_squad_session->established());
		NETWORK_EVENT(_network_event_level_message, ("logic:join: switching to target session"));
		manager->swap_squad_sessions();
		active_squad_session = manager->get_active_squad_session();
		target_squad_session = manager->get_target_squad_session();
		m_join_result = _life_cycle_join_result_success;
	}
	if (m_join_result != _life_cycle_join_result_in_progress)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"lifecycle:joining: join no longer in progress (result %d), leaving target squad",
			m_join_result));
		target_squad_session->leave_session();
		manager->request_state_change(_life_cycle_state_pre_game, 0, NULL);
	}

	return can_exit;
}

void c_life_cycle_state_handler_joining::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	match_assert(THIS_FILE, 948, entry_data_size==0);
	match_assert(THIS_FILE, 949, entry_data==NULL);
	c_life_cycle_state_handler::enter(from, 0, NULL);
	m_migration_wait_start_time = 0;
	m_migration_disband_start_time = 0;
	m_join_result = _life_cycle_join_result_in_progress;
	match_assert(THIS_FILE, 957, m_query_session_qos_index==NONE);
	NETWORK_EVENT(_network_event_level_message, ("logic:join: enter join state"));
}

void c_life_cycle_state_handler_joining::exit(c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);
	NETWORK_EVENT(_network_event_level_message, ("logic:join: exit join state to '%s'", to->get_state_string()));
	cleanup();
}
