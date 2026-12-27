#ifndef __NETWORK_CHANNEL_H__
#define __NETWORK_CHANNEL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_external.h"
#include "networking/network_statistics.h"
#include "networking/transport/transport.h"

/* ---------- constants */

enum
{
	k_network_channel_maximum_base_clients = 3,
	k_network_channel_maximum_simulation_clients = 4,
	k_network_channel_maximum_clients = k_network_channel_maximum_base_clients + k_network_channel_maximum_simulation_clients
};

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
	_network_channel_state_established,
	_network_channel_state_connected,
	k_network_channel_state_count
};

enum e_network_channel_client_flags
{
	_network_channel_client_base_client_bit = 0,
	_network_channel_client_simulation_client_bit,
	_network_channel_client_wants_acknowledgement_events_bit,
	_network_channel_client_wants_retired_events_bit,
	_network_channel_client_can_lose_connection_bit,
	_network_channel_client_data_may_be_delayed_safely_bit,
	k_network_channel_client_flags_count
};

enum e_network_channel_activity
{
	_network_channel_activity_send = 0,
	_network_channel_activity_send_sequenced,
	_network_channel_activity_send_voice,
	_network_channel_activity_receive,
	_network_channel_activity_receive_acknowledgement,
	_network_channel_activity_receive_voice,
	k_network_channel_activity_count
};

/* ---------- forward declarations */

class c_bitstream;
class c_network_channel_observer_interface;
class c_network_link;
class c_network_message_gateway;
class c_network_message_handler;
struct s_channel_configuration;

/* ---------- types */

struct s_network_channel_client_info
{
	unsigned long flags;
	c_network_channel_client *client;
};

/* the client of a channel that tells the other side whether simulation data follows */
class c_network_channel_simulation_gatekeeper : public c_network_channel_client
{
public:
	c_network_channel_simulation_gatekeeper(void)
	{
		m_write_simulation_data_available = false;
		m_read_simulation_data_expected = false;
	}

	~c_network_channel_simulation_gatekeeper(void)
	{
	}

	void set_write_simulation_data_available(bool data_available)
	{
		m_write_simulation_data_available = data_available;
	}

	void set_read_simulation_data_expected(bool data_expected)
	{
		m_read_simulation_data_expected = data_expected;
	}

	virtual char const *get_client_name(void) const;
	virtual bool connection_lost(long *channel_closure_reason) const;
	virtual bool has_data_to_transmit(bool *data_requires_acknowledgement) const;
	virtual long space_required_bits(long packet_size_bits, long packet_remaining_bits);
	virtual bool write_to_packet(long packet_sequence_number, c_bitstream *encrypted_packet_portion, c_bitstream *cleartext_packet_portion, long reserved_space_bits, long must_leave_space_bits);
	virtual long read_from_packet(long *packet_sequence_number, c_bitstream *encrypted_packet_portion, c_bitstream *cleartext_packet_portion);
	virtual void notify_packet_acknowledged(long outgoing_packet_sequence_number);
	virtual void notify_packet_retired(long outgoing_packet_sequence_number, bool delivered);

private:
	bool m_write_simulation_data_available;
	bool m_read_simulation_data_expected;
};

class c_network_channel_simulation_interface
{
public:
	c_network_channel_simulation_interface(void)
	{
		m_initialized = false;
		m_simulation_context = NULL;
		m_simulation_closure_callback = NULL;
		m_simulation_client_count = 0;
		csmemset(m_simulation_clients, 0, sizeof(m_simulation_clients));
		m_established = false;
	}

	~c_network_channel_simulation_interface(void)
	{
	}

	void initialize(bool simulation_is_authority, void *simulation_context, void (*closure_callback)(void *), long client_count, unsigned long const *client_flags, c_network_channel_client **clients);
	void dispose(void);
	void set_established(bool established);
	bool established(void) const;
	bool data_expected(void) const;
	bool is_authority(void) const;
	void notify_closed(void) const;
	long get_clients(s_network_channel_client_info const **clients);

private:
	bool m_initialized;
	void *m_simulation_context;
	void (*m_simulation_closure_callback)(void *);
	long m_simulation_client_count;
	s_network_channel_client_info m_simulation_clients[k_network_channel_maximum_simulation_clients];
	bool m_simulation_is_authority;
	bool m_established;
};

class c_network_channel
{
public:
	static long const k_network_channel_name_size = 256;

	void *operator new(unsigned int size, void *address)
	{
		match_assert("e:\\h2v\\main\\source\\networking\\delivery\\network_channel.h", 275, size==sizeof(c_network_channel));
		return address;
	}

	void operator delete(void *, void *)
	{
	}

	c_network_channel(void)
	{
		m_link = NULL;
		m_gateway = NULL;
		m_message_handler = NULL;
		m_connection_index = NONE;
		m_message_queue_index = NONE;
		m_client_count = 0;
		csmemset(m_clients, 0, sizeof(m_clients));
		m_simulation_interface = NULL;
		m_observer_interface = NULL;
		m_channel_flags = 0;
		m_channel_identifier = NONE;
		m_remote_channel_identifier = NONE;
		m_channel_state = _network_channel_state_none;
		m_channel_closure_reason = _network_channel_reason_none;
		csmemset(&m_remote_address, 0, sizeof(m_remote_address));
		m_next_connect_packet_timestamp = 0;
		reset_activity_times();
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
			match_assert("e:\\h2v\\main\\source\\networking\\delivery\\network_channel.h", 514, m_channel_closure_reason>_network_channel_reason_none && m_channel_closure_reason<k_network_channel_reason_count);
			reason = m_channel_closure_reason;
		}
		return reason;
	}

	bool established(void) const
	{
		return get_state() >= _network_channel_state_established;
	}

	bool connected(void) const
	{
		return get_state() == _network_channel_state_connected;
	}

	bool is_transmit_only(void) const
	{
		return !closed() && TEST_BIT(m_channel_flags, _network_channel_transmit_only_bit);
	}

	bool is_receive_only(void) const
	{
		return !closed() && TEST_BIT(m_channel_flags, _network_channel_receive_only_bit);
	}

	bool is_voice_only(void) const
	{
		return !closed() && TEST_BIT(m_channel_flags, _network_channel_voice_only_bit);
	}

	bool has_delivery_notification(void) const
	{
		return !closed() && TEST_BIT(m_channel_flags, _network_channel_delivery_notification_bit);
	}

	bool has_reliable_messaging(void) const
	{
		return !closed() && TEST_BIT(m_channel_flags, _network_channel_reliable_messages_bit);
	}

	bool simulation_can_be_established(void) const
	{
		return !closed() && TEST_BIT(m_channel_flags, _network_channel_simulation_bit);
	}

	bool is_loopback_server(void) const
	{
		return !closed() && TEST_BIT(m_channel_flags, _network_channel_loopback_server_bit);
	}

	bool is_loopback_client(void) const
	{
		return !closed() && TEST_BIT(m_channel_flags, _network_channel_loopback_client_bit);
	}

	bool simulation_attached(void) const
	{
		return m_simulation_interface != NULL;
	}

	bool simulation_is_authority(void) const
	{
		return m_simulation_interface != NULL && m_simulation_interface->is_authority();
	}

	bool observer_attached(void) const
	{
		return m_observer_interface != NULL;
	}

	bool get_remote_address(transport_address *address) const
	{
		bool result = false;
		match_assert("e:\\h2v\\main\\source\\networking\\delivery\\network_channel.h", 610, address);
		if (get_state() != _network_channel_state_none && get_state() != _network_channel_state_empty)
		{
			*address = m_remote_address;
			result = true;
		}
		return result;
	}

	unsigned long get_identifier(void) const
	{
		return m_channel_identifier;
	}

	unsigned long get_remote_identifier(void) const
	{
		return m_remote_channel_identifier;
	}

	bool allocate(
		long channel_index,
		unsigned long flags,
		char const *remote_address_string,
		c_network_link *link,
		c_network_message_gateway *gateway,
		c_network_message_handler *message_handler,
		s_channel_configuration const *configuration);
	void open(transport_address const *remote_address, bool initiate_connection);
	void open_loopback(bool client);
	void establish(unsigned long remote_channel_identifier);
	void idle(void);
	void close(long closure_reason);
	void deallocate(void);
	void attach_simulation(c_network_channel_simulation_interface *simulation_interface);
	void detach_simulation(c_network_channel_simulation_interface *simulation_interface);
	void attach_observer(c_network_channel_observer_interface *observer);
	void detach_observer(c_network_channel_observer_interface *observer);
	bool receive_packet(c_bitstream *encrypted_packet_portion, c_bitstream *cleartext_packet_portion, long packet_size_on_wire, bool consistency_check_only);
	void generate_outgoing_message_summary(void);
	void send_message(long message_type, long message_size, void const *message_payload);
	void notify_destination_unreachable(void);
	void reset_activity_times(void);
	void update_activity(long activity_type);
	unsigned long last_activity_time(long activity_type, __int64 *absolute_timestamp) const;
	void get_channel_stats(long *packets_sent, long *packets_received) const;
	long get_connection_latency_average(void) const;
	long get_connection_latency_deviation(void) const;
	long get_connection_window_size_bytes(void) const;
	long get_connection_window_size_packets(void) const;
	long get_connection_safe_sequence_range(void) const;
	long get_connection_safe_sequence_range_remaining(void) const;
	long get_message_space_available(void) const;
	long get_message_space_maximum_size_bytes(void) const;
	char const *get_name(void) const;
	void set_remote_host_name(char const *remote_host_name);

private:
	struct s_client_iterator
	{
		unsigned long required_client_flags;
		long client_designator;
		long client_index;
		unsigned long client_flags;
		c_network_channel_client *client;
	};

	struct s_activity_timer
	{
		unsigned long timestamp;
		__int64 absolute_timestamp;
	};

	void send_packet(
		c_bitstream *encrypted_packet_portion,
		c_bitstream *cleartext_packet_portion,
		bool sequenced_packet,
		bool force_fill_packet,
		long voice_data_size,
		void *voice_data,
		long *out_bytes_on_wire,
		long *out_bytes_game_data,
		long *out_bytes_voice_data);
	void update_packet_delivery(void);
	void check_to_send_connect_packet(void);
	void send_connection_established(bool first_establishment);
	void check_establishment_timeout(void);
	void complete_establishment(void);
	void register_base_client(unsigned long flags, c_network_channel_client *client);
	void iterator_begin(s_client_iterator *iterator, unsigned long client_flags) const;
	bool iterator_next(s_client_iterator *iterator) const;

	c_network_link *m_link;
	c_network_message_gateway *m_gateway;
	c_network_message_handler *m_message_handler;
	s_channel_configuration const *m_configuration;
	long m_connection_index;
	long m_message_queue_index;
	c_network_channel_simulation_gatekeeper m_simulation_gatekeeper;
	long m_client_count;
	s_network_channel_client_info m_clients[k_network_channel_maximum_base_clients];
	c_network_channel_simulation_interface *m_simulation_interface;
	c_network_channel_observer_interface *m_observer_interface;
	long m_channel_index;
	unsigned long m_channel_flags;
	unsigned long m_channel_identifier;
	unsigned long m_remote_channel_identifier;
	long m_channel_state;
	long m_channel_closure_reason;
	transport_address m_channel_closure_address;
	char m_channel_name[k_network_channel_name_size];
	transport_address m_remote_address;
	bool m_send_connect_packets;
	unsigned long m_first_connect_packet_timestamp;
	unsigned long m_next_connect_packet_timestamp;
	long m_sent_connect_packet_count;
	unsigned long m_established_timestamp;
	s_activity_timer m_activity_timers[k_network_channel_activity_count];
	unsigned long m_opened_timestamp;
	c_network_time_statistics m_packets_sent;
	c_network_time_statistics m_packets_sent_sequenced;
	c_network_time_statistics m_packets_sent_delivered;
	c_network_time_statistics m_packets_sent_lost;
	c_network_time_statistics m_packets_sent_voice;
	c_network_time_statistics m_packets_received;
	c_network_time_statistics m_packets_received_sequenced;
};

#endif // __NETWORK_CHANNEL_H__
