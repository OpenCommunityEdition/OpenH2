/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/bitstream.h"
#include "memory/ring_buffer.h"
#include "memory/sliding_window.h"
#include "networking/messages/network_message_queue.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/network_globals.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\messages\\network_message_queue.cpp"

enum
{
	k_network_message_queue_minimum_bits = 2,
	k_network_message_queue_sequence_number_bits = 10,
	k_network_message_queue_sequence_number_compressed_bits = 4,
	k_network_message_type_bits = 8
};

/* ---------- public code */

void c_network_message_queue::allocate(char const *name, c_network_message_type_collection const *message_types)
{
	match_assert(THIS_FILE, 38, !m_allocated);
	match_assert(THIS_FILE, 39, message_types);

	reset();

	m_allocated = true;
	m_channel_name = name;
	m_message_types = message_types;
}

void c_network_message_queue::deallocate()
{
	match_assert(THIS_FILE, 54, m_allocated);

	m_allocated = false;
	m_channel_name = NULL;
}

void c_network_message_queue::reset()
{
	m_connection_lost = false;
	m_outgoing_window.reset(true, 0);
	m_incoming_window.reset(true, 0);
	m_incoming_payload_queue.clear();
#ifdef DEBUG
	csmemset(m_outgoing_messages, 0xCD, sizeof(m_outgoing_messages));
	csmemset(m_incoming_messages, 0xCD, sizeof(m_incoming_messages));
	csmemset(m_incoming_payloads, 0xCD, sizeof(m_incoming_payloads));
#endif
	m_outgoing_payload_stream.clear();
	m_incoming_payload_stream.clear();
}

bool c_network_message_queue::has_data_to_transmit() const
{
	bool messages_to_transmit = false;

	if (!m_outgoing_window.empty())
	{
		for (long sequence_number = m_outgoing_window.oldest_sequence_number();
			sequence_number <= m_outgoing_window.newest_sequence_number();
			sequence_number++)
		{
			s_outgoing_message_record const *message = get_outgoing_message(sequence_number);
			match_assert(THIS_FILE, 101, message);

			if (TEST_FLAG(message->flags, _outgoing_message_requires_transmission_bit))
			{
				messages_to_transmit = true;
				break;
			}
		}
	}

	return messages_to_transmit;
}

long c_network_message_queue::space_required_bits(long packet_size_bits, long packet_remaining_bits)
{
	return k_network_message_queue_minimum_bits;
}

void c_network_message_queue::write_to_packet(long packet_sequence_number, c_bitstream *packet, long reserved_space_bits, long must_leave_space_bits)
{
	match_assert(THIS_FILE, 129, packet_sequence_number!=NONE);
	match_assert(THIS_FILE, 130, packet);
	match_assert(THIS_FILE, 131, packet->get_space_left_in_bits() >= reserved_space_bits + must_leave_space_bits);
	match_assert(THIS_FILE, 134, reserved_space_bits>=k_network_message_queue_minimum_bits);

	packet->write_identifier("messages");

	if (!m_outgoing_window.empty())
	{
		long sequence_number;
		long last_sequence_number = NONE;

		for (sequence_number = m_outgoing_window.oldest_sequence_number();
			sequence_number <= m_outgoing_window.newest_sequence_number();
			sequence_number++)
		{
			s_outgoing_message_record *message = get_outgoing_message(sequence_number);
			match_assert(THIS_FILE, 148, message);

			if (TEST_FLAG(message->flags, _outgoing_message_requires_transmission_bit))
			{
				byte message_buffer[k_network_message_maximum_size];

				match_assert(THIS_FILE, 156, message->packet_sequence_number==NONE);

				match_assert(THIS_FILE, 159, message->message_size<=k_network_message_maximum_size);
				m_outgoing_payload_stream.retrieve_block(message->payload_block_index, message->message_size, message_buffer);

				long sequence_offset = sequence_number - last_sequence_number;
				match_assert(THIS_FILE, 164, sequence_offset>0);

				long previous_space_remaining = packet->get_space_left_in_bits();
				match_assert(THIS_FILE, 168, previous_space_remaining >= must_leave_space_bits + k_network_message_queue_minimum_bits);

				packet->push_position();

				if (last_sequence_number == NONE ||
					sequence_offset > (1 << k_network_message_queue_sequence_number_compressed_bits))
				{
					packet->write_bool("bit0", false);
					packet->write_bool("bit1", true);
					packet->write_integer("sequence", sequence_number & MASK(k_network_message_queue_sequence_number_bits), k_network_message_queue_sequence_number_bits);
				}
				else if (sequence_offset == 1)
				{
					packet->write_bool("bit0", true);
					packet->write_bool("bit1", true);
				}
				else
				{
					match_assert(THIS_FILE, 192, sequence_offset>0 && sequence_offset<=(1<<k_network_message_queue_sequence_number_compressed_bits));
					packet->write_bool("bit0", true);
					packet->write_bool("bit1", false);
					packet->write_integer("sequence", sequence_offset - 1, k_network_message_queue_sequence_number_compressed_bits);
				}

				if (message->message_type == _network_message_test)
				{
					network_test_messages_note_test_event("transmitted", (s_network_message_test const *)message_buffer);
				}

				m_message_types->encode_message(packet, message->message_type, message->message_size, message_buffer);

				if (packet->get_space_left_in_bits() < must_leave_space_bits + k_network_message_queue_minimum_bits)
				{
					if (last_sequence_number == NONE)
					{
						error(
							_error_silent,
							"### NET message queue: message '%s' size %d bytes / packed %d bits doesn't fit in a single packet (%d bits)!",
							m_message_types->get_message_type_name(message->message_type),
							message->message_size,
							previous_space_remaining - packet->get_space_left_in_bits(),
							previous_space_remaining - (must_leave_space_bits + k_network_message_queue_minimum_bits));

						m_connection_lost = true;
					}

					packet->pop_position(true);
					break;
				}

				packet->pop_position(false);

				SET_FLAG(message->flags, _outgoing_message_requires_transmission_bit, false);
				SET_FLAG(message->flags, _outgoing_message_transmitted_bit, true);
				message->packet_sequence_number = packet_sequence_number;
				last_sequence_number = sequence_number;
			}
		}
	}

	packet->write_bool("bit0", false);
	packet->write_bool("bit1", false);

	match_assert(THIS_FILE, 254, packet->get_space_left_in_bits() >= must_leave_space_bits);
}

long c_network_message_queue::read_from_packet(long *packet_sequence_number, c_bitstream *packet)
{
	long read_result = _network_read_result_ok;
	long last_encoded_sequence_number = NONE;
	bool messages_remaining = true;

	packet->read_identifier("messages");

	do
	{
		bool bit0 = packet->read_bool("bit0");
		bool bit1 = packet->read_bool("bit1");
		long sequence_number = NONE;

		if (!bit0 && !bit1)
		{
			messages_remaining = false;
		}
		else if (!bit0 && bit1)
		{
			long sequence_identifier = packet->read_integer("sequence", k_network_message_queue_sequence_number_bits);
			if (!packet->read_only_for_consistency())
			{
				long leading_sequence_identifier = m_incoming_window.newest_sequence_number() & MASK(k_network_message_queue_sequence_number_bits);
				long incoming_sequence_offset = sequence_identifier - leading_sequence_identifier;

				if (incoming_sequence_offset > (1 << (k_network_message_queue_sequence_number_bits - 1)))
				{
					incoming_sequence_offset -= (1 << k_network_message_queue_sequence_number_bits);
				}
				else if (incoming_sequence_offset <= -(1 << (k_network_message_queue_sequence_number_bits - 1)))
				{
					incoming_sequence_offset += (1 << k_network_message_queue_sequence_number_bits);
				}

				sequence_number = m_incoming_window.newest_sequence_number() + incoming_sequence_offset;

				if (sequence_number - m_incoming_window.newest_sequence_number() > (k_network_message_queue_window_size * 3) / 4 ||
					m_incoming_window.trailing_edge() - sequence_number > (k_network_message_queue_window_size * 3) / 4)
				{
					error(
						_error_silent,
						"### NET message-queue '%s' sequence number far outside window (id %d, current window #%d-#%d -> decoded #%d)",
						get_name(),
						sequence_identifier,
						m_incoming_window.newest_sequence_number(),
						m_incoming_window.trailing_edge(),
						sequence_number);

					read_result = _network_read_result_discard;
				}
			}
		}
		else if (bit0 && !bit1)
		{
			long compressed_sequence_number = packet->read_integer("sequence", k_network_message_queue_sequence_number_compressed_bits);
			if (!packet->read_only_for_consistency())
			{
				if (last_encoded_sequence_number != NONE)
				{
					sequence_number = last_encoded_sequence_number + compressed_sequence_number + 1;
				}
				else
				{
					error(
						_error_silent,
						"### NET message-queue '%s' received compressed sequence number for first message",
						get_name());

					read_result = _network_read_result_corrupt;
				}
			}
		}
		else if (bit0 && bit1)
		{
			if (!packet->read_only_for_consistency())
			{
				if (last_encoded_sequence_number != NONE)
				{
					sequence_number = last_encoded_sequence_number + 1;
				}
				else
				{
					error(
						_error_silent,
						"### NET message-queue '%s' received following sequence number for first message",
						get_name());

					read_result = _network_read_result_corrupt;
				}
			}
		}

		if (messages_remaining && read_result == _network_read_result_ok)
		{
			long message_type;
			long message_size;
			byte payload_buffer[k_network_message_maximum_size];

			last_encoded_sequence_number = sequence_number;

			if (m_message_types->decode_message(packet, &message_type, &message_size, payload_buffer))
			{
				if (!packet->read_only_for_consistency())
				{
					if (message_type == _network_message_test)
					{
						network_test_messages_note_test_event("received", (s_network_message_test const *)payload_buffer);
					}

					if (handle_message(sequence_number, message_type, message_size, payload_buffer))
					{
						// ok
					}
					else
					{
						read_result = _network_read_result_discard;
					}
				}
			}
			else
			{
				error(
					_error_silent,
					"### NET message-queue '%s' could not parse message #%d (current window #%d-#%d)",
					sequence_number,
					m_incoming_window.newest_sequence_number(),
					m_incoming_window.trailing_edge());

				read_result = _network_read_result_corrupt;
			}
		}
	}
	while (messages_remaining && read_result == _network_read_result_ok);

	return read_result;
}

void c_network_message_queue::notify_packet_acknowledged(long outgoing_packet_sequence_number)
{
	match_unreachable(THIS_FILE, 415);
}

void c_network_message_queue::notify_packet_retired(long outgoing_packet_sequence_number, bool delivered)
{
	if (!m_outgoing_window.empty())
	{
		for (long sequence_number = m_outgoing_window.oldest_sequence_number();
			sequence_number <= m_outgoing_window.newest_sequence_number();
			sequence_number++)
		{
			s_outgoing_message_record *message = get_outgoing_message(sequence_number);
			match_assert(THIS_FILE, 433, message);

			if (message->packet_sequence_number == outgoing_packet_sequence_number)
			{
				message->packet_sequence_number = NONE;
				if (delivered)
				{
					SET_FLAG(message->flags, _outgoing_message_delivered_bit, true);
				}
				else
				{
					SET_FLAG(message->flags, _outgoing_message_requires_transmission_bit, true);
				}
			}
		}
	}

	while (!m_outgoing_window.empty())
	{
		long sequence_number = m_outgoing_window.oldest_sequence_number();
		s_outgoing_message_record *message = get_outgoing_message(sequence_number);
		match_assert(THIS_FILE, 459, message);

		if (TEST_FLAG(message->flags, _outgoing_message_delivered_bit))
		{
			match_assert(THIS_FILE, 462, TEST_FLAG(message->flags, _outgoing_message_transmitted_bit));
			match_assert(THIS_FILE, 463, !TEST_FLAG(message->flags, _outgoing_message_requires_transmission_bit));
			match_assert(THIS_FILE, 464, message->packet_sequence_number==NONE);

			m_outgoing_payload_stream.remove_block(message->message_size, NULL);
			m_outgoing_window.close(sequence_number);
		}
		else
		{
			break;
		}
	}
}

void c_network_message_queue::send_message(long message_type, long message_size, void const *message_payload)
{
	match_assert(THIS_FILE, 489, message_type>=0 && message_type<k_network_message_type_count);
	match_assert(THIS_FILE, 490, message_size>0);
	match_assert(THIS_FILE, 491, message_payload!=NULL);

	match_assert(THIS_FILE, 494, k_network_message_type_bits<=CHAR_BITS);
	match_assert(THIS_FILE, 495, k_network_message_maximum_size<=k_network_message_queue_outgoing_payload_buffer_size);

	if (!connection_lost(NULL))
	{
		if (!m_outgoing_window.full())
		{
			if (m_outgoing_payload_stream.can_add_block(message_size))
			{
				long sequence_number = m_outgoing_window.newest_sequence_number() + 1;
				s_outgoing_message_record *message;

				m_outgoing_window.open(sequence_number);
				message = get_outgoing_message(sequence_number);
				match_assert(THIS_FILE, 510, message!=NULL);

				csmemset(message, 0, sizeof(*message));
				message->flags = FLAG(_outgoing_message_requires_transmission_bit);
				message->message_type = (byte)message_type;
				message->message_size = (word)message_size;
				message->packet_sequence_number = NONE;
				message->payload_block_index = m_outgoing_payload_stream.add_block(message_size, message_payload);
				match_assert(THIS_FILE, 521, message->payload_block_index!=NONE);

				if (message->message_type == _network_message_test)
				{
					network_test_messages_note_test_event("enqueued", (s_network_message_test const *)message_payload);
				}
			}
			else
			{
				error(
					_error_silent,
					"### NET message queue '%s' overflowed its outgoing message payload buffer (%d/%d) sending %s (%d bytes)",
					m_channel_name,
					m_outgoing_payload_stream.current_size(),
					k_network_message_queue_outgoing_payload_buffer_size,
					m_message_types->get_message_type_name(message_type),
					message_size);

				m_connection_lost = true;
			}
		}
		else
		{
			error(
				_error_silent,
				"### NET message queue '%s' overflowed its outgoing message window (%d) sending %s (%d bytes)",
				m_channel_name,
				m_outgoing_window.current_size(),
				m_message_types->get_message_type_name(message_type),
				message_size);

			m_connection_lost = true;
		}
	}
}

bool c_network_message_queue::retrieve_message(long *message_type, long *message_size, long message_buffer_size, void *message_buffer)
{
	bool message_available = false;

	match_assert(THIS_FILE, 559, message_type);
	match_assert(THIS_FILE, 560, message_size);
	match_assert(THIS_FILE, 561, message_buffer_size>0);
	match_assert(THIS_FILE, 562, message_buffer);

	if (!m_incoming_window.empty())
	{
		long message_sequence_number = m_incoming_window.oldest_sequence_number();
		s_incoming_message_record *message_record = get_incoming_message(message_sequence_number);

		if (message_record != NULL && TEST_FLAG(message_record->flags, _incoming_message_received_bit))
		{
			s_incoming_payload_record *payload_record;

			match_assert(THIS_FILE, 575, message_record->payload_queue_index>=0 && message_record->payload_queue_index<k_network_message_queue_window_size);
			payload_record = &m_incoming_payloads[message_record->payload_queue_index];
			match_assert(THIS_FILE, 577, payload_record->message_sequence_number==message_sequence_number);
			match_assert(THIS_FILE, 578, payload_record->payload_block_index!=NONE);

			*message_type = message_record->message_type;
			*message_size = payload_record->payload_size;
			match_assert(THIS_FILE, 583, message_buffer_size>=payload_record->payload_size);

			m_incoming_payload_stream.retrieve_block(payload_record->payload_block_index, payload_record->payload_size, message_buffer);
			message_available = true;

			payload_record->message_sequence_number = NONE;
			m_incoming_window.close(message_sequence_number);

			if (*message_type == _network_message_test)
			{
				network_test_messages_note_test_event("delivered", (s_network_message_test const *)message_buffer);
			}
		}
	}

	while (!m_incoming_payload_queue.empty())
	{
		long payload_queue_index = m_incoming_payload_queue.first_element();
		s_incoming_payload_record *payload_record;

		match_assert(THIS_FILE, 607, payload_queue_index>=0 && payload_queue_index<k_network_message_queue_window_size);
		payload_record = &m_incoming_payloads[payload_queue_index];

		if (payload_record->message_sequence_number == NONE)
		{
			m_incoming_payload_stream.remove_block(payload_record->payload_size, NULL);
			m_incoming_payload_queue.remove_element();
		}
		else
		{
#ifdef DEBUG
			s_incoming_message_record *message_record = get_incoming_message(payload_record->message_sequence_number);

			match_assert(THIS_FILE, 622, message_record);
			match_assert(THIS_FILE, 623, message_record->payload_queue_index==payload_queue_index);
#endif
			break;
		}
	}

	return message_available;
}

void c_network_message_queue::get_connection_status(long *in_sequence_number, long *in_trailing_edge, long *in_window_size, long *in_payload_queue_size, long *in_payload_percentage, long *out_sequence_number, long *out_trailing_edge, long *out_window_size, long *out_payload_percentage) const
{
	match_assert(THIS_FILE, 648, in_sequence_number);
	match_assert(THIS_FILE, 649, in_trailing_edge);
	match_assert(THIS_FILE, 650, in_window_size);
	match_assert(THIS_FILE, 651, in_payload_queue_size);
	match_assert(THIS_FILE, 652, in_payload_percentage);
	match_assert(THIS_FILE, 653, out_sequence_number);
	match_assert(THIS_FILE, 654, out_trailing_edge);
	match_assert(THIS_FILE, 655, out_window_size);
	match_assert(THIS_FILE, 656, out_payload_percentage);

	*in_sequence_number = 0;
	*in_trailing_edge = 0;
	*in_window_size = 0;
	*in_payload_queue_size = 0;
	*in_payload_percentage = 0;
	*out_sequence_number = 0;
	*out_trailing_edge = 0;
	*out_window_size = 0;
	*out_payload_percentage = 0;

	if (allocated())
	{
		*in_sequence_number = m_incoming_window.newest_sequence_number();
		*in_trailing_edge = m_incoming_window.trailing_edge();
		*in_window_size = m_incoming_window.current_size();
		*in_payload_queue_size = m_incoming_payload_queue.count();
		*in_payload_percentage = 100 * m_incoming_payload_stream.current_size() / m_incoming_payload_stream.size();
		*out_sequence_number = m_outgoing_window.newest_sequence_number();
		*out_trailing_edge = m_outgoing_window.trailing_edge();
		*out_window_size = m_outgoing_window.current_size();
		*out_payload_percentage = 100 * m_outgoing_payload_stream.current_size() / m_outgoing_payload_stream.size();
	}
}

c_network_message_queue::s_outgoing_message_record const *c_network_message_queue::get_outgoing_message(long message_sequence_number) const
{
	long message_storage_index = m_outgoing_window.get_storage_index(message_sequence_number);
	s_outgoing_message_record const *message = NULL;

	if (message_storage_index != NONE)
	{
		match_assert(THIS_FILE, 696, message_storage_index>=0 && message_storage_index<k_network_message_queue_window_size);
		message = &m_outgoing_messages[message_storage_index];
	}

	return message;
}

c_network_message_queue::s_outgoing_message_record *c_network_message_queue::get_outgoing_message(long message_sequence_number)
{
	long message_storage_index = m_outgoing_window.get_storage_index(message_sequence_number);
	s_outgoing_message_record *message = NULL;

	if (message_storage_index != NONE)
	{
		match_assert(THIS_FILE, 711, message_storage_index>=0 && message_storage_index<k_network_message_queue_window_size);
		message = &m_outgoing_messages[message_storage_index];
	}

	return message;
}

c_network_message_queue::s_incoming_message_record *c_network_message_queue::get_incoming_message(long message_sequence_number)
{
	long message_storage_index = m_incoming_window.get_storage_index(message_sequence_number);
	s_incoming_message_record *message = NULL;

	if (message_storage_index != NONE)
	{
		match_assert(THIS_FILE, 727, message_storage_index>=0 && message_storage_index<k_network_message_queue_window_size);
		message = &m_incoming_messages[message_storage_index];
	}

	return message;
}

c_network_message_queue::s_incoming_message_record const *c_network_message_queue::get_incoming_message(long message_sequence_number) const
{
	long message_storage_index = m_incoming_window.get_storage_index(message_sequence_number);
	s_incoming_message_record const *message = NULL;

	if (message_storage_index != NONE)
	{
		match_assert(THIS_FILE, 742, message_storage_index>=0 && message_storage_index<k_network_message_queue_window_size);
		message = &m_incoming_messages[message_storage_index];
	}

	return message;
}

bool c_network_message_queue::handle_message(long message_sequence_number, long message_type, long message_size, void const *message_payload)
{
	bool message_handled = false;

	if (message_sequence_number <= m_incoming_window.trailing_edge())
	{
		message_handled = true;
	}
	else
	{
		while (m_incoming_window.newest_sequence_number() < message_sequence_number &&
			!m_incoming_window.full())
		{
			long new_sequence_number = m_incoming_window.newest_sequence_number() + 1;
			s_incoming_message_record *message_record;

			m_incoming_window.open(new_sequence_number);
			message_record = get_incoming_message(new_sequence_number);
			match_assert(THIS_FILE, 777, message_record);

			csmemset(message_record, 0, sizeof(*message_record));
		}

		{
			s_incoming_message_record *message_record = get_incoming_message(message_sequence_number);

			if (message_record == NULL)
			{
				error(
					_error_silent,
					"### NET message queue '%s' discarding message #%d, window is full (%d)",
					get_name(),
					message_sequence_number,
					m_incoming_window.current_size());
			}
			else if (TEST_FLAG(message_record->flags, _incoming_message_received_bit))
			{
				message_handled = true;

#ifdef DEBUG
				s_incoming_payload_record *payload_record;

				match_assert(THIS_FILE, 801, message_record->payload_queue_index>=0 && message_record->payload_queue_index<k_network_message_queue_window_size);
				payload_record = &m_incoming_payloads[message_record->payload_queue_index];
				match_assert(THIS_FILE, 803, payload_record->message_sequence_number==message_sequence_number);

				if (message_type != message_record->message_type)
				{
					error(
						_error_silent,
						"### NET message queue '%s' received copy of message #%d with different type (%s!=%s)",
						get_name(),
						message_sequence_number,
						m_message_types->get_message_type_name(message_type),
						m_message_types->get_message_type_name(message_record->message_type));
				}
				else if (message_size != payload_record->payload_size)
				{
					error(
						_error_silent,
						"### NET message queue '%s' received copy of message #%d with different size (%d!=%d)",
						get_name(),
						message_sequence_number,
						message_size,
						payload_record->payload_size);
				}
				else
				{
					byte previous_payload_buffer[k_network_message_maximum_size];

					match_assert(THIS_FILE, 822, payload_record->payload_size<=sizeof(previous_payload_buffer));
					m_incoming_payload_stream.retrieve_block(payload_record->payload_block_index, payload_record->payload_size, previous_payload_buffer);

					if (csmemcmp(message_payload, previous_payload_buffer, message_size) != 0)
					{
						error(
							_error_silent,
							"### NET message queue '%s' received copy of message #%d with different payload (%d bytes, 0x%08X/0x%08X)",
							get_name(),
							message_sequence_number,
							message_size,
							*(unsigned long const *)message_payload,
							*(unsigned long const *)previous_payload_buffer);
					}
				}
#endif
			}
			else if (m_incoming_payload_stream.can_add_block(message_size))
			{
				s_incoming_payload_record *payload_record;

				SET_FLAG(message_record->flags, _incoming_message_received_bit, true);
				message_record->message_type = (byte)message_type;
				message_record->payload_queue_index = (word)m_incoming_payload_queue.add_element();
				match_assert(THIS_FILE, 845, message_record->payload_queue_index>=0 && message_record->payload_queue_index<k_network_message_queue_window_size);

				payload_record = &m_incoming_payloads[message_record->payload_queue_index];
				payload_record->message_sequence_number = message_sequence_number;
				payload_record->payload_size = (word)message_size;
				payload_record->payload_block_index = m_incoming_payload_stream.add_block(message_size, message_payload);
				match_assert(THIS_FILE, 850, payload_record->payload_block_index!=NONE);

				message_handled = true;
			}
			else
			{
				error(
					_error_silent,
					"### NET message queue '%s' discarding message #%d, payload stream is full (%d/%d bytes)",
					get_name(),
					message_sequence_number,
					m_incoming_payload_stream.current_size(),
					m_incoming_payload_stream.size());
			}
		}
	}

	return message_handled;
}
