#ifndef __NETWORK_MESSAGE_QUEUE_H__
#define __NETWORK_MESSAGE_QUEUE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/ring_buffer.h"
#include "memory/sliding_window.h"
#include "networking/network_external.h"

/* ---------- constants */

enum
{
	k_network_message_queue_window_size = 512
};

/* ---------- forward declarations */

class c_bitstream;
class c_network_message_type_collection;

/* ---------- types */

class c_network_message_queue : public c_network_channel_client
{
public:
	c_network_message_queue() :
		m_outgoing_window(k_network_message_queue_window_size),
		m_outgoing_payload_stream(k_network_message_queue_outgoing_payload_buffer_size, m_outgoing_payload_buffer, true),
		m_incoming_window(k_network_message_queue_window_size),
		m_incoming_payload_queue(k_network_message_queue_window_size),
		m_incoming_payload_stream(k_network_message_queue_incoming_payload_buffer_size, m_incoming_payload_buffer, true)
	{
		m_allocated = false;
		m_channel_name = NULL;
		m_message_types = NULL;
	}

	~c_network_message_queue()
	{
	}

	virtual char const *get_client_name() const
	{
		char const *name = NULL;
		name = "message-queue";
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
				*channel_closure_reason = _network_channel_reason_message_queue_overflowed;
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

	void allocate(char const *name, c_network_message_type_collection const *message_types);
	void deallocate();
	void reset();
	virtual bool has_data_to_transmit() const;
	virtual long space_required_bits(long packet_size_bits, long packet_remaining_bits);
	virtual void write_to_packet(long packet_sequence_number, c_bitstream *packet, long reserved_space_bits, long must_leave_space_bits);
	virtual long read_from_packet(long *packet_sequence_number, c_bitstream *packet);
	virtual void notify_packet_acknowledged(long outgoing_packet_sequence_number);
	virtual void notify_packet_retired(long outgoing_packet_sequence_number, bool delivered);
	void send_message(long message_type, long message_size, void const *message_payload);
	bool retrieve_message(long *message_type, long *message_size, long message_buffer_size, void *message_buffer);
	void get_connection_status(
		long *in_sequence_number,
		long *in_trailing_edge,
		long *in_window_size,
		long *in_payload_queue_size,
		long *in_payload_percentage,
		long *out_sequence_number,
		long *out_trailing_edge,
		long *out_window_size,
		long *out_payload_percentage) const;

private:
	static long const k_network_message_queue_outgoing_payload_buffer_size = 65536;
	static long const k_network_message_queue_incoming_payload_buffer_size = 65536;

	enum
	{
		_outgoing_message_delivered_bit = 0,
		_outgoing_message_transmitted_bit,
		_outgoing_message_requires_transmission_bit,
		k_outgoing_message_flags_count
	};

	struct s_outgoing_message_record
	{
		byte flags;
		byte message_type;
		word message_size;
		long payload_block_index;
		long packet_sequence_number;
	};

	enum
	{
		_incoming_message_received_bit = 0,
		k_incoming_message_flags_count
	};

	struct s_incoming_message_record
	{
		byte flags;
		byte message_type;
		word payload_queue_index;
	};

	struct s_incoming_payload_record
	{
		long message_sequence_number;
		word payload_size;
		long payload_block_index;
	};

	s_outgoing_message_record const *get_outgoing_message(long message_sequence_number) const;
	s_outgoing_message_record *get_outgoing_message(long message_sequence_number);
	s_incoming_message_record *get_incoming_message(long message_sequence_number);
	s_incoming_message_record const *get_incoming_message(long message_sequence_number) const;
	bool handle_message(long message_sequence_number, long message_type, long message_size, void const *message_payload);

	bool m_allocated;
	bool m_connection_lost;
	char const *m_channel_name;
	c_network_message_type_collection const *m_message_types;
	c_sliding_window m_outgoing_window;
	s_outgoing_message_record m_outgoing_messages[k_network_message_queue_window_size];
	c_ring_stream m_outgoing_payload_stream;
	byte m_outgoing_payload_buffer[k_network_message_queue_outgoing_payload_buffer_size];
	c_sliding_window m_incoming_window;
	s_incoming_message_record m_incoming_messages[k_network_message_queue_window_size];
	c_ring_buffer m_incoming_payload_queue;
	s_incoming_payload_record m_incoming_payloads[k_network_message_queue_window_size];
	c_ring_stream m_incoming_payload_stream;
	byte m_incoming_payload_buffer[k_network_message_queue_incoming_payload_buffer_size];
};

#endif // __NETWORK_MESSAGE_QUEUE_H__
