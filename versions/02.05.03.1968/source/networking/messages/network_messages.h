#ifndef __NETWORK_MESSAGES_H__
#define __NETWORK_MESSAGES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_constants.h"
#include "networking/network_external.h"
#include "networking/session/network_session_membership.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum
{
	k_network_protocol_version = 0,

	k_network_message_raw_data_maximum_size = 2048,
	k_network_message_map_name_length = 128
};

enum e_network_message_type
{
	_network_message_ping = 0,
	_network_message_pong,
	_network_message_broadcast_search,
	_network_message_broadcast_reply,
	_network_message_connect_request,
	_network_message_connect_refuse,
	_network_message_connect_establish,
	_network_message_join_request,
	_network_message_join_refuse,
	_network_message_leave_session,
	_network_message_leave_acknowledge,
	_network_message_peer_add,
	_network_message_peer_remove,
	_network_message_session_update,
	_network_message_test,
	_network_message_raw_data,

	k_network_message_type_count
};

enum e_network_qos_response
{
	_network_qos_response_deny = 0,
	_network_qos_response_delay,
	_network_qos_response_accept,
	k_network_qos_response_count
};

enum e_network_connect_refuse_reason
{
	_network_connect_refuse_reason_none = 0,
	_network_connect_refuse_reason_invalid_channel_flags,
	_network_connect_refuse_reason_not_in_session,
	_network_connect_refuse_reason_too_many_channels,
	_network_connect_refuse_reason_invalid_topology,
	k_network_connect_refuse_reason_count
};

/* ---------- types */

struct s_network_message_ping
{
	word unique_identifier;
	dword origin_timestamp;
	bool request_qos;
};

struct s_network_message_pong
{
	word unique_identifier;
	dword origin_timestamp;
	e_network_qos_response qos_response;
};

struct s_network_message_broadcast_search
{
	word protocol_version;
	s_transport_secure_nonce search_nonce;
};

struct s_network_message_broadcast_reply
{
	word protocol_version;
	word platform;
	word session_type;
	word pad;
	s_transport_secure_nonce search_nonce;
	s_transport_secure_identifier session_id;
	s_transport_secure_key session_key;
	s_transport_secure_address host_address;
	wchar_t session_name[k_network_session_peer_name_length];
	char map_name[k_network_message_map_name_length];
	short game_engine;
	word machine_count;
	word player_count;
	word maximum_player_count;
	short score_to_win;
	bool open;
	bool teams;
	bool terminator;
};

struct s_network_message_connect_request
{
	dword requested_channel_flags;
};

struct s_network_message_connect_refuse
{
	e_network_connect_refuse_reason connect_refuse_reason;
};

struct s_network_message_connect_establish
{
	dword unused;
};

struct s_network_message_join_request
{
	word protocol_version;
	word session_type;
	s_transport_secure_identifier session_id;
	s_transport_secure_nonce join_nonce;
	long joining_machine_count;
	long joining_user_count;
	char machine_user_counts[k_network_maximum_machines_per_session];
	s_transport_secure_address machine_addresses[k_network_maximum_machines_per_session];
};

struct s_network_message_join_refuse
{
	word session_type;
	e_network_join_refuse_reason refuse_reason;
};

struct s_network_message_leave_session
{
	word session_type;
	word pad;
};

struct s_network_message_leave_acknowledge
{
	word session_type;
	word pad;
};

struct s_network_message_peer_add
{
	word session_type;
	short peer_index;
	s_transport_secure_address peer_address;
};

struct s_network_message_peer_remove
{
	word session_type;
	short peer_index;
	s_transport_secure_address peer_address;
};

struct s_network_message_session_update_peer
{
	short peer_index;
	short pad;
	s_transport_secure_address peer_address;
	wchar_t peer_name[k_network_session_peer_name_length];
};

struct s_network_message_session_update_player
{
	short player_index;
	short pad;
};

struct s_network_message_session_update
{
	word session_type;
	byte pad;
	bool complete_update;
	long update_number;
	short peer_update_count;
	short player_update_count;
	s_network_message_session_update_peer peer_updates[k_network_maximum_machines_per_session];
	s_network_message_session_update_player player_updates[k_network_maximum_players_per_session];
};

struct s_network_message_test
{
	bool in_sequence;
	long identifier;
};

/* a message of the old network game, see networking/network_messages.h */
struct s_network_message_raw_data_header
{
	long raw_message_type;
	long raw_message_size;
};

struct s_network_message_raw_data
{
	s_network_message_raw_data_header header;
	byte data[k_network_message_raw_data_maximum_size - sizeof(s_network_message_raw_data_header)];
};

#endif // __NETWORK_MESSAGES_H__
