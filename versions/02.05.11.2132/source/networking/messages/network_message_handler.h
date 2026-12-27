#ifndef __NETWORK_MESSAGE_HANDLER_H__
#define __NETWORK_MESSAGE_HANDLER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/session/network_session.h"

/* ---------- forward declarations */

class c_network_link;
class c_network_message_gateway;
class c_network_message_type_collection;
struct s_network_message_broadcast_reply;
struct s_network_message_broadcast_search;
struct s_network_message_connect_establish;
struct s_network_message_connect_refuse;
struct s_network_message_connect_request;
struct s_network_message_join_refuse;
struct s_network_message_join_request;
struct s_network_message_leave_acknowledge;
struct s_network_message_leave_session;
struct s_network_message_peer_add;
struct s_network_message_peer_remove;
struct s_network_message_ping;
struct s_network_message_pong;
struct s_network_message_raw_data;
struct s_network_message_session_update;
struct s_network_message_test;
struct transport_address;

/* ---------- types */

class c_network_message_handler
{
public:
	c_network_message_handler()
	{
		m_initialized = false;
	}

	~c_network_message_handler()
	{
	}

	bool initialize_handler(c_network_link *link, c_network_message_type_collection const *message_types, c_network_message_gateway *message_gateway);
	void register_session(long session_type, c_network_session *session);
	void destroy_handler();
	void handle_out_of_band_message(transport_address const *incoming_address, long message_type, long message_storage_size, void const *message_storage);
	void handle_channel_message(long channel_index, long message_type, long message_storage_size, void const *message_storage);

private:
	void handle_ping(transport_address const *incoming_address, s_network_message_ping const *message);
	void handle_pong(transport_address const *incoming_address, s_network_message_pong const *message);
	void handle_broadcast_search(transport_address const *incoming_address, s_network_message_broadcast_search const *message);
	void handle_broadcast_reply(transport_address const *incoming_address, s_network_message_broadcast_reply const *message);
	void handle_join_request(transport_address const *incoming_address, s_network_message_join_request const *message);
	void handle_join_refuse(transport_address const *incoming_address, s_network_message_join_refuse const *message);
	void handle_leave_session(long channel_index, s_network_message_leave_session const *message);
	void handle_leave_acknowledge(transport_address const *incoming_address, s_network_message_leave_acknowledge const *message);
	void handle_peer_add(long channel_index, s_network_message_peer_add const *message);
	void handle_peer_remove(long channel_index, s_network_message_peer_remove const *message);
	void handle_session_update(long channel_index, s_network_message_session_update const *message);
	void handle_connect_request(transport_address const *incoming_address, s_network_message_connect_request const *message);
	void handle_connect_refuse(long channel_index, s_network_message_connect_refuse const *message);
	void handle_connect_establish(long channel_index, s_network_message_connect_establish const *message);
	void handle_test(long channel_index, s_network_message_test const *message);
	void handle_raw_data(long channel_index, transport_address const *incoming_address, long message_storage_size, s_network_message_raw_data const *message);
	c_network_session *get_session(long session_type);

	bool m_initialized;
	c_network_link *m_link;
	c_network_message_type_collection const *m_message_types;
	c_network_message_gateway *m_message_gateway;
	c_network_session *m_sessions[k_network_session_type_count];
};

#endif // __NETWORK_MESSAGE_HANDLER_H__
