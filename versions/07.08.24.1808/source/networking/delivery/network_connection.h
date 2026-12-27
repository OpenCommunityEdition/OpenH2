#ifndef __NETWORK_CONNECTION_H__
#define __NETWORK_CONNECTION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/sliding_window.h"
#include "networking/network_external.h"

/* ---------- constants */

enum
{
	k_network_connection_sliding_window_size = 128,
	k_network_connection_sequence_identifier_bits = 8,
	k_network_connection_sequence_identifier_bitmask = 255,
};

enum e_network_packet_event
{
	_network_packet_event_none = 0,
	_network_packet_event_retired_acknowledged,
	_network_packet_event_retired,
	_network_packet_event_lost,
	_network_packet_event_acknowledged,
	_network_packet_event_acknowledged_after_lost,
	_network_packet_event_discarded,
	k_network_packet_event_count,
};

/* ---------- types */

class c_network_connection :
	public c_network_channel_client
{
public:
	enum
	{
		_incoming_packet_received_bit = 0,
		k_incoming_packet_flags_count,
	};

	struct s_connection_incoming_packet
	{
		word flags;
	};

	enum
	{
		_outgoing_packet_acknowledged_bit = 0,
		_outgoing_packet_generated_acknowledgement_event_bit,
		_outgoing_packet_delivered_bit,
		_outgoing_packet_lost_bit,
		_outgoing_packet_retired_bit,
		k_outgoing_packet_flags_count,
	};

	struct s_connection_outgoing_packet
	{
		unsigned long send_timestamp;
		long size_on_wire;
		long round_trip_msec;
		word unretired_window_size;
		word flags;
	};

	static void *operator new(unsigned int size, void *address)
	{
		match_assert("e:\\h2v\\main\\source\\networking\\delivery\\network_connection.h", 97, size==sizeof(c_network_connection));
		return address;
	}

	static void operator delete(void *, void *)
	{
	}

	c_network_connection() :
		m_incoming_window(k_network_connection_sliding_window_size),
		m_outgoing_window(k_network_connection_sliding_window_size)
	{
		m_allocated = false;
		m_channel_name = NULL;
	}

	virtual char const *get_client_name() const
	{
		char const *name = NULL;
		name = "connection";
		return name;
	}

	virtual bool connection_lost(long *channel_closure_reason) const
	{
		bool lost = false;
		if (m_allocated && m_connection_lost)
		{
			lost = true;
			if (channel_closure_reason != NULL)
			{
				*channel_closure_reason = _network_channel_reason_connection_overflowed;
			}
		}
		return lost;
	}

	bool allocated() const
	{
		return m_allocated;
	}

	char const *get_name() const
	{
		return m_channel_name;
	}

	static char const *get_packet_event_string(long packet_event);
	void allocate(char const *name);
	void deallocate();
	void reset();
	virtual bool has_data_to_transmit(bool *data_requires_acknowledgement) const;
	virtual long space_required_bits(long packet_size_bits, long packet_remaining_bits);
	virtual bool write_to_packet(long packet_sequence_number, c_bitstream *encrypted_packet_portion, c_bitstream *cleartext_packet_portion, long reserved_space_bits, long must_leave_space_bits);
	virtual long read_from_packet(long *packet_sequence_number, c_bitstream *encrypted_packet_portion, c_bitstream *cleartext_packet_portion);
	virtual void notify_packet_acknowledged(long outgoing_packet_sequence_number);
	virtual void notify_packet_retired(long outgoing_packet_sequence_number, bool delivered);
	long get_sequence_range() const;
	long get_safe_sequence_range() const;
	long get_safe_sequence_range_remaining() const;
	long generate_sequence_number(unsigned long send_timestamp);
	void update_packet_events();
	long get_packet_event(long *sequence_number, long *packet_size_bytes, long *round_trip_msec);
	long get_latency_instantaneous() const;
	long get_latency_minimum() const;
	long get_latency_average() const;
	long get_latency_deviation() const;
	long get_latency_warning_threshold() const;
	long get_window_size_bytes() const;
	long get_window_size_packets() const;
	long get_timeout() const;
	long get_timeout_backoff() const;
	void get_connection_status(
		long *in_sequence_number,
		long *in_trailing_edge,
		long *in_window_size,
		long *out_sequence_number,
		long *out_trailing_edge,
		long *out_unretired_size,
		long *out_window_size,
		long *out_window_size_bytes,
		long *safe_sequence_range,
		long *safe_sequence_range_remaining) const;
	void get_connection_stats(long *packets_generated, long *packets_delivered, long *packets_lost, long *packets_acknowledged_after_lost) const;
	unsigned long get_last_acknowledgement_timestamp(long *latency, long *sequence_number) const;
	void notify_packet_sent(long outgoing_packet_sequence_number, long packet_size_bytes);
	void notify_packet_received(long incoming_packet_sequence_number);

private:
	s_connection_incoming_packet *get_incoming_packet(long sequence_number);
	s_connection_outgoing_packet *get_outgoing_packet(long sequence_number);
	long handle_sequence_number(bool incoming_packet_is_sequenced, long incoming_sequence_identifier, long incoming_window_size, long *incoming_sequence_number);
	long handle_acknowledgements(long packet_sequence_number, long remote_sequence_identifier, long missing_packet_bitvector_size, unsigned long *missing_packet_bitvector, bool remote_acknowledge_fully_retired);
	bool retire_packet(long *packet_event, long *sequence_number, long *packet_size_bytes, long *round_trip_msec);
	void retire_incoming_packets();
	bool remove_retired_packet(bool window_critical, long *packet_event, long *sequence_number);
	void update_latency(long sequence_number, long packet_event, unsigned long send_timestamp, unsigned long receive_timestamp, long latency_msec);

	bool m_allocated;
	bool m_connection_lost;
	char const *m_channel_name;
	c_sliding_window m_incoming_window;
	c_sliding_window m_outgoing_window;
	long m_outgoing_retired_sequence_number;
	long m_outgoing_window_size_bytes;
	s_connection_incoming_packet m_incoming_packet_storage[k_network_connection_sliding_window_size];
	s_connection_outgoing_packet m_outgoing_packet_storage[k_network_connection_sliding_window_size];
	long m_highest_outgoing_acknowledged_sequence_number;
	long m_highest_incoming_acknowledged_sequence_number;
	long m_highest_incoming_known_retired_sequence_number;
	bool m_incoming_window_fully_retired;
	bool m_outgoing_window_fully_retired;
	unsigned long m_last_acknowledgement_timestamp;
	long m_latency_instantaneous_msec;
	long m_last_acknowledged_sequence_number;
	long m_latency_minimum_msec;
	long m_latency_average_msec;
	long m_latency_deviation_msec;
	long m_current_timeout_msec;
	long m_current_timeout_backoff_msec;
	long m_total_packets_generated;
	long m_total_packets_delivered;
	long m_total_packets_lost;
	long m_total_packets_acknowledged_after_lost;
};

#endif // __NETWORK_CONNECTION_H__
