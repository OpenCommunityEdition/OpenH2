#ifndef __NETWORK_MESSAGE_QUEUE_H__
#define __NETWORK_MESSAGE_QUEUE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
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
	struct s_outgoing_message_description
	{
		short message_type;
		unsigned short message_number;
		unsigned short message_raw_size_bytes;
		unsigned short message_encoded_size_bits;
		unsigned long timestamp;
	};

	enum
	{
		_outgoing_fragment_delivered_bit = 0,
		_outgoing_fragment_transmitted_bit,
		_outgoing_fragment_requires_transmission_bit,
		_outgoing_fragment_completes_message_bit,
		_outgoing_fragment_cleartext_bit,
		k_outgoing_fragment_flags_count,
	};

	struct s_outgoing_fragment_record
	{
		unsigned char flags;
		unsigned char fragment_size_bytes;
		unsigned short fragment_size_bits;
		void *payload;
		long packet_sequence_number;
		s_outgoing_message_description message_description;
	};

	enum
	{
		_incoming_fragment_received_bit = 0,
		_incoming_fragment_completes_message_bit,
		k_incoming_fragment_flags_count,
	};

	struct s_incoming_fragment_record
	{
		unsigned char flags;
		unsigned char fragment_size_bytes;
		unsigned short fragment_size_bits;
		void *payload;
	};

	void *operator new(unsigned int size, void *address)
	{
		match_assert("e:\\h2v\\main\\source\\networking\\messages\\network_message_queue.h", 84, size==sizeof(c_network_message_queue));
		return address;
	}

	void operator delete(void *, void *)
	{
	}

	c_network_message_queue() :
		m_outgoing_window(k_network_message_queue_window_size),
		m_incoming_window(k_network_message_queue_window_size)
	{
		m_allocated = false;
		m_channel_name = NULL;
		m_message_types = NULL;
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
	virtual bool has_data_to_transmit(bool *data_requires_acknowledgement) const;
	virtual long space_required_bits(long packet_size_bits, long packet_remaining_bits);
	virtual bool write_to_packet(long packet_sequence_number, c_bitstream *encrypted_packet_portion, c_bitstream *cleartext_packet_portion, long reserved_space_bits, long must_leave_space_bits);
	virtual long read_from_packet(long *packet_sequence_number, c_bitstream *encrypted_packet_portion, c_bitstream *cleartext_packet_portion);
	virtual void notify_packet_acknowledged(long outgoing_packet_sequence_number);
	virtual void notify_packet_retired(long outgoing_packet_sequence_number, bool delivered);
	void send_message(long message_type, long raw_message_size, void const *raw_message_payload);
	bool retrieve_message(long *message_type, long *raw_message_size, long raw_message_buffer_size, void *raw_message_buffer);
	void get_connection_status(
		long *in_sequence_number,
		long *in_trailing_edge,
		long *in_window_size,
		long *in_payload_bytes,
		long *out_sequence_number,
		long *out_trailing_edge,
		long *out_window_size,
		long *out_payload_bytes) const;
	long get_space_available() const;
	bool has_messages() const;
	bool has_outgoing_messages() const;
	void generate_outgoing_message_summary();

private:
	s_outgoing_fragment_record const *get_outgoing_fragment(long sequence_number) const;
	s_outgoing_fragment_record *get_outgoing_fragment(long sequence_number);
	s_incoming_fragment_record *get_incoming_fragment(long sequence_number);
	s_incoming_fragment_record const *get_incoming_fragment(long sequence_number) const;
	bool read_fragment_sequence_number(
		c_bitstream *packet,
		long last_encoded_sequence_number,
		long *sequence_number,
		long *read_result) const;
	bool handle_fragment(
		long fragment_sequence_number,
		bool fragment_completes_message,
		long fragment_size_bits,
		long fragment_size_bytes,
		void const *fragment_payload);

	bool m_allocated;
	bool m_connection_lost;
	char const *m_channel_name;
	c_network_message_type_collection const *m_message_types;
	unsigned long m_outgoing_message_count;
	c_sliding_window m_outgoing_window;
	s_outgoing_fragment_record m_outgoing_fragments[k_network_message_queue_window_size];
	c_sliding_window m_incoming_window;
	s_incoming_fragment_record m_incoming_fragments[k_network_message_queue_window_size];
	long m_outgoing_payload_bytes;
	long m_incoming_payload_bytes;
};

#endif // __NETWORK_MESSAGE_QUEUE_H__
