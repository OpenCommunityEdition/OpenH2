#ifndef __NETWORK_LOGIC_H__
#define __NETWORK_LOGIC_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_game_definitions.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum e_life_cycle_join_result
{
	_life_cycle_join_result_in_progress = 0,
	_life_cycle_join_result_aborted,
	_life_cycle_join_result_success,
	_life_cycle_join_result_failed_to_find_session,
	_life_cycle_join_result_online_friend_qos_failed,
	_life_cycle_join_result_qos_failed,
	_life_cycle_join_result_qos_decode_failed,
	_life_cycle_join_result_not_enough_space,
	_life_cycle_join_result_game_not_open,
	_life_cycle_join_result_incompatible_build,
	_life_cycle_join_result_incompatible_session_class,
	_life_cycle_join_result_unknown11,
	_life_cycle_join_result_target_is_matchmaking,
	_life_cycle_join_result_target_is_joining,
	_life_cycle_join_result_not_squad_leader,
	_life_cycle_join_result_wrong_life_cycle_state,
	_life_cycle_join_result_generic_error,
	/* new in 2007; the names are after the messages that the interface shows for them */
	_life_cycle_join_result_live_game_unavailable,
	_life_cycle_join_result_member_content_disabled,
	k_life_cycle_join_result_count
};

enum e_life_cycle_matchmaking_progress
{
	_life_cycle_matchmaking_progress_none = 0,
	_life_cycle_matchmaking_progress_searching,
	_life_cycle_matchmaking_progress_gathering,
	_life_cycle_matchmaking_progress_joining,
	_life_cycle_matchmaking_progress_arbitrating,
	_life_cycle_matchmaking_progress_starting
};

enum e_life_cycle_matchmaking_result
{
	_life_cycle_matchmaking_result_none = 0,
	_life_cycle_matchmaking_result_unknown_failure,
	_life_cycle_matchmaking_result_success,
	_life_cycle_matchmaking_result_in_progress,
	_life_cycle_matchmaking_result_aborted,
	_life_cycle_matchmaking_result_map_load_failure,
	_life_cycle_matchmaking_result_membership_changed,
	_life_cycle_matchmaking_result_can_not_play_in_hopper,
	_life_cycle_matchmaking_result_failed_to_set_remote_join_data,
	_life_cycle_matchmaking_result_failed_to_initiate_join,
	_life_cycle_matchmaking_result_failed_to_create_group_session,
	_life_cycle_matchmaking_result_failed_to_create_round_id,
	_life_cycle_matchmaking_result_failed_to_get_level_definition,
	_life_cycle_matchmaking_result_failed_to_pick_map,
	_life_cycle_matchmaking_result_no_longer_group_host,
	_life_cycle_matchmaking_result_unexpected_failure_searching,
	_life_cycle_matchmaking_result_failed_to_initiate_arbitration,
	_life_cycle_matchmaking_result_failed_arbitration_registration,
	_life_cycle_matchmaking_result_failed_to_get_player_statistics,
	_life_cycle_matchmaking_result_squad_host_changed,
	k_life_cycle_matchmaking_result_count
};

/* ---------- types */

struct s_available_session
{
	bool session_valid;
	unsigned long last_update_timestamp;
	s_transport_secure_identifier session_id;
	s_transport_secure_key session_key;
	s_transport_secure_address host_address;
	bool connect_established;
	bool qos_successful;
	s_transport_qos_result qos_result;
	bool status_data_valid;
	s_network_squad_status_data status_data;
};

#endif // __NETWORK_LOGIC_H__
