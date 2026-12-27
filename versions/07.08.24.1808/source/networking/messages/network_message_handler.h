#ifndef __NETWORK_MESSAGE_HANDLER_H__
#define __NETWORK_MESSAGE_HANDLER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_network_link;
class c_network_message_gateway;
class c_network_message_type_collection;
class c_network_observer;
class c_network_session_manager;
struct s_network_message_boot_machine;
struct s_network_message_broadcast_reply;
struct s_network_message_broadcast_search;
struct s_network_message_connect_closed;
struct s_network_message_connect_establish;
struct s_network_message_connect_refuse;
struct s_network_message_connect_request;
struct s_network_message_countdown_timer;
struct s_network_message_delegate_leadership;
struct s_network_message_distributed_game_results;
struct s_network_message_election;
struct s_network_message_election_refuse;
struct s_network_message_host_decline;
struct s_network_message_host_handoff;
struct s_network_message_host_reestablish;
struct s_network_message_host_transition;
struct s_network_message_join_abort;
struct s_network_message_join_refuse;
struct s_network_message_join_request;
struct s_network_message_leave_acknowledge;
struct s_network_message_leave_session;
struct s_network_message_membership_update;
struct s_network_message_mode_acknowledge;
struct s_network_message_parameters_request;
struct s_network_message_parameters_update;
struct s_network_message_peer_establish;
struct s_network_message_peer_handoff;
struct s_network_message_peer_properties;
struct s_network_message_peer_reestablish;
struct s_network_message_ping;
struct s_network_message_player_acknowledge;
struct s_network_message_player_add;
struct s_network_message_player_properties;
struct s_network_message_player_refuse;
struct s_network_message_player_remove;
struct s_network_message_pong;
struct s_network_message_session_boot;
struct s_network_message_session_disband;
struct s_network_message_synchronous_actions;
struct s_network_message_synchronous_gamestate;
struct s_network_message_synchronous_join;
struct s_network_message_synchronous_update;
struct s_network_message_test;
struct s_network_message_text_chat;
struct s_network_message_time_synchronize;
struct s_network_message_view_establishment;
struct s_network_message_virtual_couch_request;
struct s_network_message_virtual_couch_update;
struct s_network_message_vote_update;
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
	void register_session_manager(c_network_session_manager *session_manager);
	void register_observer(c_network_observer *observer);
	void destroy_handler();
	void handle_out_of_band_message(transport_address const *incoming_address, long message_type, long message_storage_size, void const *message_storage);
	void handle_channel_message(long channel_index, long message_type, long message_storage_size, void const *message_storage);

private:
	void handle_ping(transport_address const *incoming_address, s_network_message_ping const *message);
	void handle_pong(transport_address const *incoming_address, s_network_message_pong const *message);
	void handle_broadcast_search(transport_address const *incoming_address, s_network_message_broadcast_search const *message);
	void handle_broadcast_reply(transport_address const *incoming_address, s_network_message_broadcast_reply const *message);
	void handle_join_request(transport_address const *incoming_address, s_network_message_join_request const *message);
	void handle_join_abort(transport_address const *incoming_address, s_network_message_join_abort const *message);
	void handle_join_refuse(transport_address const *incoming_address, s_network_message_join_refuse const *message);
	void handle_leave_session(transport_address const *incoming_address, s_network_message_leave_session const *message);
	void handle_leave_acknowledge(transport_address const *incoming_address, s_network_message_leave_acknowledge const *message);
	void handle_session_disband(transport_address const *incoming_address, s_network_message_session_disband const *message);
	void handle_session_boot(transport_address const *incoming_address, s_network_message_session_boot const *message);
	void handle_host_handoff(long channel_index, s_network_message_host_handoff const *message);
	void handle_peer_handoff(long channel_index, s_network_message_peer_handoff const *message);
	void handle_host_transition(long channel_index, s_network_message_host_transition const *message);
	void handle_host_reestablish(transport_address const *incoming_address, s_network_message_host_reestablish const *message);
	void handle_host_decline(long channel_index, s_network_message_host_decline const *message);
	void handle_peer_reestablish(long channel_index, s_network_message_peer_reestablish const *message);
	void handle_peer_establish(long channel_index, s_network_message_peer_establish const *message);
	void handle_election(transport_address const *incoming_address, s_network_message_election const *message);
	void handle_election_refuse(transport_address const *incoming_address, s_network_message_election_refuse const *message);
	void handle_time_synchronize(transport_address const *incoming_address, s_network_message_time_synchronize const *message);
	void handle_membership_update(long channel_index, s_network_message_membership_update const *message);
	void handle_virtual_couch_update(long channel_index, s_network_message_virtual_couch_update const *message);
	void handle_virtual_couch_request(long channel_index, s_network_message_virtual_couch_request const *message);
	void handle_vote_update(long channel_index, s_network_message_vote_update const *message);
	void handle_peer_properties(long channel_index, s_network_message_peer_properties const *message);
	void handle_delegate_leadership(long channel_index, s_network_message_delegate_leadership const *message);
	void handle_boot_machine(long channel_index, s_network_message_boot_machine const *message);
	void handle_player_add(long channel_index, s_network_message_player_add const *message);
	void handle_player_refuse(long channel_index, s_network_message_player_refuse const *message);
	void handle_player_remove(long channel_index, s_network_message_player_remove const *message);
	void handle_player_properties(long channel_index, s_network_message_player_properties const *message);
	void handle_parameters_update(long channel_index, s_network_message_parameters_update const *message);
	void handle_parameters_request(long channel_index, s_network_message_parameters_request const *message);
	void handle_countdown_timer(long channel_index, s_network_message_countdown_timer const *message);
	void handle_mode_acknowledge(long channel_index, s_network_message_mode_acknowledge const *message);
	void handle_view_establishment(long channel_index, s_network_message_view_establishment const *message);
	void handle_player_acknowledge(long channel_index, s_network_message_player_acknowledge const *message);
	void handle_synchronous_update(long channel_index, s_network_message_synchronous_update const *message);
	void handle_synchronous_actions(long channel_index, s_network_message_synchronous_actions const *message);
	void handle_synchronous_join(long channel_index, s_network_message_synchronous_join const *message);
	void handle_synchronous_gamestate(long channel_index, s_network_message_synchronous_gamestate const *message, long gamestate_chunk_size, void const *gamestate_chunk_data);
	void handle_distributed_game_results(long channel_index, s_network_message_distributed_game_results const *message);
	void handle_connect_request(transport_address const *incoming_address, s_network_message_connect_request const *message);
	void handle_connect_refuse(long channel_index, s_network_message_connect_refuse const *message);
	void handle_connect_establish(long channel_index, s_network_message_connect_establish const *message);
	void handle_connect_closed(long channel_index, s_network_message_connect_closed const *message);
	void handle_text_chat(long channel_index, s_network_message_text_chat const *message);
	void handle_test(long channel_index, s_network_message_test const *message);

	bool m_initialized;
	c_network_link *m_link;
	c_network_message_type_collection const *m_message_types;
	c_network_message_gateway *m_message_gateway;
	c_network_observer *m_observer;
	c_network_session_manager *m_session_manager;
};

#endif // __NETWORK_MESSAGE_HANDLER_H__
