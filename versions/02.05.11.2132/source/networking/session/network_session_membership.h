#ifndef __NETWORK_SESSION_MEMBERSHIP_H__
#define __NETWORK_SESSION_MEMBERSHIP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/players.h"
#include "networking/network_constants.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum
{
	k_network_session_peer_name_length = 16
};

/* ---------- types */

struct s_network_session_peer
{
	wchar_t peer_name[k_network_session_peer_name_length];
	s_transport_secure_address secure_address;
	long player_count;
	long user_player_indices[k_number_of_users];
};

struct s_network_session_player
{
	byte unknown_00[44];
};

struct s_network_session_membership
{
	long update_number;
	dword updated_peer_mask;
	dword updated_player_mask;
	long peer_count;
	s_network_session_peer peers[k_network_maximum_machines_per_session];
	long player_count;
	s_network_session_player players[k_network_maximum_players_per_session];
};

#endif // __NETWORK_SESSION_MEMBERSHIP_H__
