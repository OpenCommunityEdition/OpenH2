#ifndef __NETWORK_CHANNEL_H__
#define __NETWORK_CHANNEL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_external.h"
#include "networking/transport/transport.h"

/* ---------- constants */

enum e_network_channel_flags
{
	_network_channel_transmit_only_bit = 0,
	_network_channel_receive_only_bit,
	_network_channel_voice_only_bit,
	_network_channel_delivery_notification_bit,
	_network_channel_reliable_messages_bit,
	_network_channel_simulation_bit,
	_network_channel_loopback_server_bit,
	_network_channel_loopback_client_bit,
	k_network_channel_flags_count
};

enum e_network_channel_state
{
	_network_channel_state_none = 0,
	_network_channel_state_empty,
	_network_channel_state_closed,
	_network_channel_state_connecting,
	_network_channel_state_connected,
	k_network_channel_state_count
};

enum e_network_channel_client_flags
{
	_network_channel_client_wants_acknowledgement_events_bit = 0,
	_network_channel_client_wants_retired_events_bit,
	_network_channel_client_can_lose_connection_bit,
	_network_channel_client_data_may_be_delayed_safely_bit,
	k_network_channel_client_flags_count
};

/* ---------- forward declarations */

class c_bitstream;
class c_network_link;
class c_network_message_gateway;
class c_network_message_handler;

/* ---------- types */

class c_network_channel
{
public:
	static long const k_network_channel_name_size = 256;

	c_network_channel(void)
	{
		m_link = NULL;
		m_gateway = NULL;
		m_connection_index = NONE;
		m_message_queue_index = NONE;
		m_client_count = 0;
		csmemset(m_clients, 0, sizeof(m_clients));
		m_channel_flags = 0;
		m_channel_state = _network_channel_state_none;
		m_channel_closure_reason = _network_channel_reason_none;
		csmemset(&m_remote_address, 0, sizeof(m_remote_address));
		m_next_connect_packet_timestamp = 0;
		m_last_send_timestamp = 0;
		m_last_receive_timestamp = 0;
		m_last_acknowledgement_timestamp = 0;
	}

	~c_network_channel(void)
	{
	}

	static bool valid_channel_flags(unsigned long flags);
	static char const *get_state_string(long state);
	static char const *get_closure_reason_string(long closure_reason);

	long get_state(void) const
	{
		return m_channel_state;
	}

	bool allocated(void) const
	{
		return get_state() != _network_channel_state_none;
	}

	bool closed(void) const
	{
		return get_state() <= _network_channel_state_closed;
	}

	long closure_reason(void) const
	{
		long reason = _network_channel_reason_none;
		if (closed())
		{
			match_assert("..\\..\\source\\networking\\delivery\\network_channel.h", 285, m_channel_closure_reason>_network_channel_reason_none && m_channel_closure_reason<k_network_channel_reason_count);
			reason = m_channel_closure_reason;
		}
		return reason;
	}

	bool connected(void) const
	{
		return get_state() == _network_channel_state_connected;
	}

	bool has_reliable_messaging(void) const
	{
		return !closed() && TEST_BIT(m_channel_flags, _network_channel_reliable_messages_bit);
	}

	bool is_loopback_server(void) const
	{
		return !closed() && TEST_BIT(m_channel_flags, _network_channel_loopback_server_bit);
	}

	bool is_loopback_client(void) const
	{
		return !closed() && TEST_BIT(m_channel_flags, _network_channel_loopback_client_bit);
	}

	bool get_remote_address(transport_address *address) const
	{
		bool result = false;
		match_assert("..\\..\\source\\networking\\delivery\\network_channel.h", 321, address);
		if (get_state() != _network_channel_state_none && get_state() != _network_channel_state_empty)
		{
			*address = m_remote_address;
			result = true;
		}
		return result;
	}

	bool allocate(
		long channel_index,
		unsigned long flags,
		char const *remote_address_string,
		c_network_link *link,
		c_network_message_gateway *gateway,
		c_network_message_handler *message_handler);
	void open(transport_address const *remote_address, bool send_connect_packets);
	void open_loopback(bool client);
	void establish(bool send_established_message);
	void idle(void);
	void close(long closure_reason);
	void deallocate(void);
	bool receive_packet(c_bitstream *packet, bool consistency_check_only);
	void send_packet(c_bitstream *packet);
	void send_message(long message_type, long message_size, void const *message_payload);
	void reset_activity_times(void);
	unsigned long last_receive_activity(void);
	unsigned long last_acknowledgement_activity(void);
	char const *get_name(void) const;

private:
	static long const k_network_channel_maximum_clients = 8;
	static long const k_network_channel_connect_request_interval_msec = 1000;
	static long const k_network_channel_connect_request_timeout_msec = 5000;

	struct s_channel_client_info
	{
		unsigned long flags;
		c_network_channel_client *client;
	};

	void check_to_send_connect_packet(bool first_connect_packet);
	void send_connection_established(bool first_establishment);
	void register_client(unsigned long flags, c_network_channel_client *client);
	bool iterate_clients(s_channel_client_info const **client, unsigned long client_flags) const;

	c_network_link *m_link;
	c_network_message_gateway *m_gateway;
	c_network_message_handler *m_message_handler;
	long m_connection_index;
	long m_message_queue_index;
	long m_client_count;
	s_channel_client_info m_clients[k_network_channel_maximum_clients];
	long m_channel_index;
	unsigned long m_channel_flags;
	long m_channel_state;
	long m_channel_closure_reason;
	char m_channel_name[k_network_channel_name_size];
	transport_address m_remote_address;
	bool m_send_connect_packets;
	unsigned long m_first_connect_packet_timestamp;
	unsigned long m_next_connect_packet_timestamp;
	unsigned long m_last_send_timestamp;
	unsigned long m_last_receive_timestamp;
	unsigned long m_last_acknowledgement_timestamp;
};

#endif // __NETWORK_CHANNEL_H__
