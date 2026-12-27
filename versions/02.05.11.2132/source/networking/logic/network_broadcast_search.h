#ifndef __NETWORK_BROADCAST_SEARCH_H__
#define __NETWORK_BROADCAST_SEARCH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/messages/network_messages.h"
#include "networking/transport/transport_security.h"

/* ---------- forward declarations */

class c_network_link;
class c_network_message_gateway;
struct transport_address;

/* ---------- types */

struct s_broadcast_session
{
	bool session_valid;
	unsigned long last_update_timestamp;
	word session_type;
	word platform;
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

/* ---------- prototypes */

bool network_broadcast_search_initialize(c_network_link *link, c_network_message_gateway *message_gateway);
void network_broadcast_search_dispose();
bool network_broadcast_search_begin(long maximum_session_count, s_broadcast_session *session_storage);
bool network_broadcast_search_active(s_transport_secure_nonce *search_nonce);
void network_broadcast_search_update();
void network_broadcast_search_handle_reply(transport_address const *incoming_address, s_network_message_broadcast_reply const *message);
bool network_broadcast_search_sessions_updated();
bool network_broadcast_search_session_valid(s_broadcast_session const *session);
void network_broadcast_search_end();

#endif // __NETWORK_BROADCAST_SEARCH_H__
