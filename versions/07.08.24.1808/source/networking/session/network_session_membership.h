#ifndef __NETWORK_SESSION_MEMBERSHIP_H__
#define __NETWORK_SESSION_MEMBERSHIP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/multiplayer_game_hopper.h"
#include "game/players.h"
#include "networking/network_constants.h"
#include "networking/online/online_nat.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum
{
	k_network_session_peer_name_length = 16,
	k_network_session_peer_session_name_length = 32
};

enum e_network_session_map_status
{
	_network_session_map_status_none = 0,
	_network_session_map_status_failed,
	_network_session_map_status_precaching,
	_network_session_map_status_precached,
	_network_session_map_status_loaded,
	_network_session_map_status_downloading, /* name is a guess: not precached yet either */
	k_network_session_map_status_count
};

/* the name of the flag is ours: the system says whether the user may play with others online */
enum e_network_session_player_flags
{
	_network_session_player_multiplayer_allowed_bit = 0,
	k_network_session_player_flag_count
};

/* ---------- forward declarations */

enum e_arbitration_status;

/* ---------- types */

struct s_network_session_peer_connectivity
{
	dword connectivity_mask;
	long latency_minimum_msec;
	long latency_estimate_msec;
	long latency_maximum_msec;
};

struct s_network_session_peer_properties
{
	wchar_t peer_name[k_network_session_peer_name_length];
	wchar_t peer_session_name[k_network_session_peer_session_name_length];
	e_network_session_map_status peer_map_status;
	long peer_map_progress_percentage;
	long estimated_downstream_bandwidth_bps;
	long estimated_upstream_bandwidth_bps;
	e_online_nat_type nat_type;
	s_network_session_peer_connectivity connectivity;
	e_hopper_status peer_hopper_status[k_network_game_hopper_count];
	e_arbitration_status peer_arbitration_status;
};

struct s_network_session_peer
{
	s_transport_secure_address secure_address;
	bool peer_in_session;
	s_network_session_peer_properties properties;
	s_transport_secure_nonce party_nonce;
	long player_count;
	long user_player_indices[k_number_of_users];
};

struct s_network_session_player
{
	s_player_identifier player_identifier;
	long peer_index;
	long peer_user_index;
	word player_flags;                              /* e_network_session_player_flags */
	e_controller_index controller_index;
	s_player_configuration desired_player_data;
	s_player_configuration current_player_data;
	union
	{
		dword player_voice_settings;
		struct
		{
			word player_mute_mask;
			word player_voice_flags;
		};
	};
	dword player_text_chat;
};

struct s_network_session_membership
{
	long update_number;
	long leader_peer_index;
	unsigned __int64 server_xuid;                   /* of a dedicated server */
	long virtual_couch_host_peer_index;
	long peer_count;
	s_network_session_peer peers[k_network_maximum_machines_per_session];
	long player_count;
	dword player_valid_flags;
	s_network_session_player players[k_network_maximum_players_per_session];
};

#endif // __NETWORK_SESSION_MEMBERSHIP_H__
