#ifndef __NETWORK_SESSION_H__
#define __NETWORK_SESSION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_constants.h"
#include "networking/network_external.h"
#include "networking/session/network_session_membership.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum e_network_session_type
{
	_network_session_type_squad = 0,
	_network_session_type_game,
	k_network_session_type_count
};

enum e_network_session_state
{
	_network_session_state_none = 0,
	_network_session_state_peer_joining,
	_network_session_state_peer_join_abort,
	_network_session_state_peer_established,
	_network_session_state_peer_leaving,
	_network_session_state_host_established,
	_network_session_state_host_disband,
	_network_session_state_host_handoff_remain,
	_network_session_state_host_handoff_leave,
	_network_session_state_host_reestablish,
	_network_session_state_election,
	_network_session_state_election_failed,
	k_network_session_state_count
};

/* ---------- forward declarations */

class c_network_message_gateway;
class c_network_message_handler;
class c_network_observer;
struct s_network_message_peer_add;
struct s_network_message_peer_remove;
struct s_network_message_session_update;
struct s_player_configuration;

/* ---------- types */

class c_network_session
{
public:
	c_network_session()
	{
		m_session_type = NONE;
		m_message_gateway = NULL;
		m_session_class = NONE;
		m_local_state = NONE;
		csmemset(&m_session_id, 0, sizeof(m_session_id));
		m_secure_key_active = false;
	}

	~c_network_session()
	{
	}

	long session_type() const
	{
		match_assert("..\\..\\source\\networking\\session\\network_session.h", 336, m_session_type>=0 && m_session_type<k_network_session_type_count);
		return m_session_type;
	}

	long session_class() const
	{
		match_assert("..\\..\\source\\networking\\session\\network_session.h", 344, m_session_class>=0 && m_session_class<k_network_session_class_count);
		return m_session_class;
	}

	long current_local_state() const
	{
		match_assert("..\\..\\source\\networking\\session\\network_session.h", 359, m_local_state>=0 && m_local_state<k_network_session_state_count);
		return m_local_state;
	}

	bool is_host() const
	{
		bool is_host = current_local_state() == _network_session_state_host_established;
		match_assert("..\\..\\source\\networking\\session\\network_session.h", 372, !is_host || m_local_peer_index==m_session_host_peer_index);
		return is_host;
	}

	bool established() const
	{
		bool established = false;

		switch (current_local_state())
		{
		case _network_session_state_peer_established:
		case _network_session_state_peer_leaving:
		case _network_session_state_host_established:
		case _network_session_state_host_disband:
		case _network_session_state_host_handoff_remain:
		case _network_session_state_host_handoff_leave:
			established = true;
			break;
		}

		return established;
	}

	bool disconnected() const
	{
		return current_local_state() == _network_session_state_none;
	}

	bool leaving_session() const
	{
		bool leaving = false;

		switch (m_local_state)
		{
		case _network_session_state_peer_join_abort:
		case _network_session_state_peer_leaving:
		case _network_session_state_host_disband:
		case _network_session_state_host_handoff_leave:
			leaving = true;
			break;
		}

		return leaving;
	}

	bool initialize_session(
		long session_type,
		c_network_message_gateway *message_gateway,
		c_network_message_handler *message_handler,
		c_network_observer *observer);
	void destroy_session();
	bool create_session(long session_class, long secure_key_slot, long secure_key_platform);
	bool join_remote_session(
		long session_class,
		long secure_key_slot,
		long secure_key_platform,
		s_transport_secure_identifier const *session_id,
		s_transport_secure_key const *key,
		s_transport_secure_address const *remote_address);
	void idle();
	void leave_session(bool disconnect_immediately);
	void disconnect();

	void get_secure_key(s_transport_secure_identifier *session_id, s_transport_secure_key *session_key) const;
	void get_local_users(long *user_player_indices) const;

	bool request_player_add(long user_index, s_player_configuration const *player_configuration);
	bool request_player_update(long user_index, s_player_configuration const *player_configuration);
	bool request_player_remove(long user_index);

	bool join_slots_available(long joining_machine_count, long joining_user_count) const;
	bool join_accept(
		long joining_machine_count,
		long joining_user_count,
		s_transport_secure_nonce const *join_nonce,
		char const *joining_machine_user_counts,
		s_transport_secure_address const *joining_machine_addresses,
		long *refuse_reason);
	bool waiting_for_host_connection(transport_address const *incoming_address) const;
	bool host_connection_accept(transport_address const *incoming_address, long channel_index);
	void host_connection_refused(transport_address const *incoming_address);

	bool handle_leave_request(long observer_index);
	void handle_leave_acknowledgement(transport_address const *incoming_address);
	bool handle_peer_add(s_network_message_peer_add const *message);
	bool handle_peer_remove(s_network_message_peer_remove const *message);
	bool handle_session_update(s_network_message_session_update const *message);

	bool attempt_channel_reconnection(long observer_index, bool ever_connected);
	void notify_channel_disconnection(long observer_index);
	void notify_channel_died(long observer_index);
	long find_channel(long channel_index);
	bool channel_is_authoritative(long channel_index);

	static char const *get_type_string(long session_type);
	char const *get_state_string();
	char const *get_mode_string();

private:
	struct s_local_session_peer
	{
		bool peer_valid;
		bool is_remote_peer;
		long observer_index;
		long transmitted_update_number;
		transport_address usable_address;
	};

	struct s_local_state_data_peer_joining
	{
		s_transport_secure_address join_address;
		transport_address join_usable_address;
		s_transport_secure_address joining_local_address;
		s_transport_secure_nonce join_nonce;
		dword join_initiated_timestamp;
		dword last_join_attempt_timestamp;
	};

	struct s_local_state_data_peer_leaving
	{
		dword leave_initiated_timestamp;
	};

	union u_local_state_data
	{
		s_local_state_data_peer_joining peer_joining;
		s_local_state_data_peer_leaving peer_leaving;
	};

	s_network_session_peer *get_peer(long peer_index);
	s_local_session_peer *get_local_peer(long peer_index);
	long get_peer_from_channel(long observer_index);
	void disconnect_local_peer(long peer_index);

	/* the key of the session */
	bool session_key_create(long secure_key_slot, long secure_key_platform);
	bool session_key_register(
		long secure_key_slot,
		long secure_key_platform,
		s_transport_secure_identifier const *session_id,
		s_transport_secure_key const *session_key);
	void session_key_discard();

	void session_membership_add_peer(
		long peer_index,
		s_transport_secure_address const *secure_address,
		bool remote_peer,
		transport_address const *usable_address,
		long observer_index);
	void session_membership_remove_peer(long peer_index);
	void send_session_update(long peer_index, bool complete_update);

	/* the state of this machine in the session */
	void change_local_state_internal(long new_state, long state_data_size, void const *state_data);
	void change_local_state_peer_joining(
		s_transport_secure_address const *local_address,
		s_transport_secure_address const *join_address,
		transport_address const *join_usable_address);
	void change_local_state_peer_established();
	void change_local_state_peer_leaving();
	void change_local_state_host_established();
	void idle_peer_joining();
	void idle_peer_leaving();
	void check_to_send_peer_join_request();
	void send_message_to_peer(long peer_index, long message_type, long message_size, void const *message_data);
	void send_message_to_all_peers(long message_type, long message_size, void const *message_data);

	c_network_message_gateway *m_message_gateway;
	c_network_observer *m_observer;
	long m_session_type;
	long m_session_class;
	s_transport_secure_identifier m_session_id;
	bool m_secure_key_active;
	s_transport_secure_key m_session_key;
	long m_secure_key_slot;
	long m_secure_key_platform;
	long m_session_mode;
	long m_session_host_peer_index;
	s_network_session_membership m_session_membership;
	long m_local_peer_index;
	s_local_session_peer m_local_peers[k_network_maximum_machines_per_session];
	long m_local_state;
	u_local_state_data m_local_state_data;
};

#endif // __NETWORK_SESSION_H__
