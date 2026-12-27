/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "memory/crc.h"
#include "memory/sliding_window.h"
#include "networking/messages/network_message_queue.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\messages\\network_message_queue.cpp"

enum
{
	k_network_message_queue_maximum_fragment_size_bytes = 32,
	k_network_message_queue_maximum_fragment_size_bits = 256,
	k_network_message_queue_minimum_bits = 2,
	k_network_message_queue_sequence_number_bits = 10,
	k_network_message_queue_sequence_number_compressed_bits = 4,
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
	reset();

	match_assert(THIS_FILE, 61, m_allocated);

	m_allocated = false;
	m_channel_name = NULL;
}

void c_network_message_queue::reset()
{
	if (m_allocated)
	{
		if (!m_outgoing_window.empty())
		{
			for (long sequence_number = m_outgoing_window.oldest_sequence_number();
				sequence_number <= m_outgoing_window.newest_sequence_number();
				sequence_number++)
			{
				s_outgoing_fragment_record *fragment = get_outgoing_fragment(sequence_number);
				match_assert(THIS_FILE, 85, fragment);

				match_assert(THIS_FILE, 88, m_outgoing_payload_bytes>=fragment->fragment_size_bytes);
				m_outgoing_payload_bytes -= fragment->fragment_size_bytes;

				match_assert(THIS_FILE, 92, fragment->payload!=NULL);
				network_heap_free_block(THIS_FILE, 93, _network_memory_block_message_outgoing, fragment->payload);
				fragment->payload = NULL;
			}
		}

		if (!m_incoming_window.empty())
		{
			for (long sequence_number = m_incoming_window.oldest_sequence_number();
				sequence_number <= m_incoming_window.newest_sequence_number();
				sequence_number++)
			{
				s_incoming_fragment_record *fragment = get_incoming_fragment(sequence_number);
				match_assert(THIS_FILE, 107, fragment);

				if (fragment->payload != NULL)
				{
					match_assert(THIS_FILE, 111, m_incoming_payload_bytes>=fragment->fragment_size_bytes);
					m_incoming_payload_bytes -= fragment->fragment_size_bytes;

					match_assert(THIS_FILE, 115, fragment->payload!=NULL);
					network_heap_free_block(THIS_FILE, 116, _network_memory_block_message_incoming, fragment->payload);
					fragment->payload = NULL;
				}
			}
		}

		match_assert(THIS_FILE, 123, m_outgoing_payload_bytes==0);
		match_assert(THIS_FILE, 124, m_incoming_payload_bytes==0);
	}

	m_connection_lost = false;
	m_outgoing_window.reset(true, 0);
	m_incoming_window.reset(true, 0);
	m_outgoing_payload_bytes = 0;
	m_incoming_payload_bytes = 0;
	m_outgoing_message_count = 0;
}

bool c_network_message_queue::has_data_to_transmit(bool *data_requires_acknowledgement) const
{
	bool fragments_to_transmit = false;

	if (!m_outgoing_window.empty())
	{
		for (long sequence_number = m_outgoing_window.oldest_sequence_number();
			sequence_number <= m_outgoing_window.newest_sequence_number();
			sequence_number++)
		{
			s_outgoing_fragment_record const *fragment = get_outgoing_fragment(sequence_number);
			match_assert(THIS_FILE, 159, fragment);

			if (TEST_BIT(fragment->flags, _outgoing_fragment_requires_transmission_bit))
			{
				fragments_to_transmit = true;
				break;
			}
		}
	}

	if (fragments_to_transmit)
	{
		*data_requires_acknowledgement = true;
	}

	return fragments_to_transmit;
}

long c_network_message_queue::space_required_bits(long packet_size_bits, long packet_remaining_bits)
{
	return k_network_message_queue_minimum_bits;
}

bool c_network_message_queue::write_to_packet(
	long packet_sequence_number,
	c_bitstream *encrypted_packet_portion,
	c_bitstream *cleartext_packet_portion,
	long reserved_space_bits,
	long must_leave_space_bits)
{
	bool desired_more_data = false;

	match_assert(THIS_FILE, 196, encrypted_packet_portion);
	match_assert(THIS_FILE, 197, encrypted_packet_portion->get_space_left_in_bits()-cleartext_packet_portion->get_space_used_in_bits() >= reserved_space_bits + must_leave_space_bits);
	match_assert(THIS_FILE, 200, reserved_space_bits>=k_network_message_queue_minimum_bits);

	encrypted_packet_portion->push_structure("messages", NONE, 0);

	if (packet_sequence_number != NONE)
	{
		if (!m_outgoing_window.empty())
		{
			long sequence_number;
			long last_sequence_number = NONE;
			c_bitstream *last_packet_portion = NULL;

			for (sequence_number = m_outgoing_window.oldest_sequence_number();
				sequence_number <= m_outgoing_window.newest_sequence_number();
				sequence_number++)
			{
				s_outgoing_fragment_record *fragment = get_outgoing_fragment(sequence_number);
				match_assert(THIS_FILE, 218, fragment);

				if (TEST_BIT(fragment->flags, _outgoing_fragment_requires_transmission_bit))
				{
					c_bitstream *target_packet_portion = TEST_BIT(fragment->flags, _outgoing_fragment_cleartext_bit) ?
						cleartext_packet_portion :
						encrypted_packet_portion;

					match_assert(THIS_FILE, 229, fragment->packet_sequence_number==NONE);
					match_assert(THIS_FILE, 230, fragment->payload);
					network_heap_verify_block(THIS_FILE, 231, _network_memory_block_message_outgoing, fragment->payload);

					long sequence_offset = sequence_number - last_sequence_number;
					match_assert(THIS_FILE, 235, sequence_offset>0);

					long previous_space_remaining =
						encrypted_packet_portion->get_space_left_in_bits() - cleartext_packet_portion->get_space_used_in_bits();
					match_assert(THIS_FILE, 239, previous_space_remaining >= must_leave_space_bits + k_network_message_queue_minimum_bits);

					target_packet_portion->push_position();

					if (last_sequence_number == NONE ||
						last_packet_portion != target_packet_portion ||
						sequence_offset > (1 << k_network_message_queue_sequence_number_compressed_bits))
					{
						target_packet_portion->write_bool("bit0", false);
						target_packet_portion->write_bool("bit1", true);
						target_packet_portion->write_integer("sequence", sequence_number & MASK(k_network_message_queue_sequence_number_bits), k_network_message_queue_sequence_number_bits);
					}
					else if (sequence_offset == 1)
					{
						target_packet_portion->write_bool("bit0", true);
						target_packet_portion->write_bool("bit1", true);
					}
					else
					{
						match_assert(THIS_FILE, 264, sequence_offset>0 && sequence_offset<=(1<<k_network_message_queue_sequence_number_compressed_bits));
						target_packet_portion->write_bool("bit0", true);
						target_packet_portion->write_bool("bit1", false);
						target_packet_portion->write_integer("sequence", sequence_offset - 1, k_network_message_queue_sequence_number_compressed_bits);
					}

					if (TEST_BIT(fragment->flags, _outgoing_fragment_completes_message_bit))
					{
						target_packet_portion->write_bool("completes-message", true);
						target_packet_portion->write_integer("size", fragment->fragment_size_bits - 1, 8);
					}
					else
					{
						target_packet_portion->write_bool("completes-message", false);
						match_assert(THIS_FILE, 283, fragment->fragment_size_bits==k_network_message_queue_maximum_fragment_size_bits);
					}

					match_assert(THIS_FILE, 287, fragment->fragment_size_bits>0 && fragment->fragment_size_bits<=k_network_message_queue_maximum_fragment_size_bits);
					target_packet_portion->write_raw_data("payload", fragment->payload, fragment->fragment_size_bits);

					if (encrypted_packet_portion->get_space_left_in_bits() - cleartext_packet_portion->get_space_used_in_bits() <
						must_leave_space_bits + k_network_message_queue_minimum_bits)
					{
						if (last_sequence_number == NONE)
						{
							NETWORK_EVENT(_network_event_level_critical, (
								"messages:queue: '%s' fragment payload/total %d/%d bits doesn't fit in a single packet (%d bits)!",
								get_name(),
								fragment->fragment_size_bits,
								previous_space_remaining - encrypted_packet_portion->get_space_left_in_bits() + cleartext_packet_portion->get_space_used_in_bits(),
								previous_space_remaining - (must_leave_space_bits + k_network_message_queue_minimum_bits)));

							m_connection_lost = true;
						}

						desired_more_data = true;
						target_packet_portion->pop_position(true);
						break;
					}

					target_packet_portion->pop_position(false);

					SET_FLAG(fragment->flags, _outgoing_fragment_requires_transmission_bit, false);
					SET_FLAG(fragment->flags, _outgoing_fragment_transmitted_bit, true);
					fragment->packet_sequence_number = packet_sequence_number;
					last_sequence_number = sequence_number;
					last_packet_portion = target_packet_portion;
				}
			}
		}
		encrypted_packet_portion->write_bool("bit0", false);
		encrypted_packet_portion->write_bool("bit1", false);
	}

	match_assert(THIS_FILE, 338, encrypted_packet_portion->get_space_left_in_bits()-cleartext_packet_portion->get_space_used_in_bits() >= must_leave_space_bits);

	encrypted_packet_portion->pop_structure("messages", NONE);

	return desired_more_data;
}

/* no string or assertion names this function */
bool c_network_message_queue::read_fragment_sequence_number(
	c_bitstream *packet,
	long last_encoded_sequence_number,
	long *sequence_number,
	long *read_result) const
{
	bool fragment_exists = true;
	bool bit0 = packet->read_bool("bit0");
	bool bit1 = packet->read_bool("bit1");

	if (!bit0 && !bit1)
	{
		*sequence_number = NONE;
		fragment_exists = false;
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

			*sequence_number = m_incoming_window.newest_sequence_number() + incoming_sequence_offset;

			if (*sequence_number - m_incoming_window.newest_sequence_number() > (k_network_message_queue_window_size * 3) / 4 ||
				m_incoming_window.trailing_edge() - *sequence_number > (k_network_message_queue_window_size * 3) / 4)
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"messages:queue: '%s' sequence number far outside window (id %d, current window #%d-#%d -> decoded #%d)",
					get_name(),
					sequence_identifier,
					m_incoming_window.newest_sequence_number(),
					m_incoming_window.trailing_edge(),
					*sequence_number));

				*read_result = _network_read_result_discard;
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
				*sequence_number = last_encoded_sequence_number + compressed_sequence_number + 1;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"messages:queue: [%s] received compressed sequence number for first fragment",
					get_name()));

				*read_result = _network_read_result_corrupt;
			}
		}
	}
	else if (bit0 && bit1)
	{
		if (!packet->read_only_for_consistency())
		{
			if (last_encoded_sequence_number != NONE)
			{
				*sequence_number = last_encoded_sequence_number + 1;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"messages:queue: [%s] received following sequence number for first fragment",
					get_name()));

				*read_result = _network_read_result_corrupt;
			}
		}
	}

	return fragment_exists;
}

long c_network_message_queue::read_from_packet(
	long *packet_sequence_number,
	c_bitstream *encrypted_packet_portion,
	c_bitstream *cleartext_packet_portion)
{
	long read_result = _network_read_result_ok;
	long encrypted_sequence_number = NONE;
	long cleartext_sequence_number = NONE;

	match_assert(THIS_FILE, 461, packet_sequence_number);
	match_assert(THIS_FILE, 462, encrypted_packet_portion);

	bandwidth_profiler_record_push(_bandwidth_usage_type_message, encrypted_packet_portion);
	encrypted_packet_portion->push_structure("messages", NONE, 0);

	if (*packet_sequence_number != NONE)
	{
		bool encrypted_fragment_exists;
		bool cleartext_fragment_exists;

		encrypted_fragment_exists = read_fragment_sequence_number(encrypted_packet_portion, NONE, &encrypted_sequence_number, &read_result);
		if (cleartext_packet_portion == NULL)
		{
			cleartext_fragment_exists = false;
		}
		else if (cleartext_packet_portion->would_overflow(k_network_message_queue_minimum_bits))
		{
			cleartext_fragment_exists = false;
		}
		else
		{
			cleartext_fragment_exists = read_fragment_sequence_number(cleartext_packet_portion, NONE, &cleartext_sequence_number, &read_result);
		}

		if (read_result == _network_read_result_ok)
		{
			while (encrypted_fragment_exists || cleartext_fragment_exists)
			{
				c_bitstream *target_packet_portion;
				long sequence_number;
				bool fragment_completes_message;
				long fragment_size_bits;
				long fragment_size_bytes;
				byte fragment_storage[k_network_message_queue_maximum_fragment_size_bytes];

				if (!cleartext_fragment_exists)
				{
					target_packet_portion = encrypted_packet_portion;
					sequence_number = encrypted_sequence_number;
				}
				else if (encrypted_fragment_exists && encrypted_sequence_number - cleartext_sequence_number <= 0)
				{
					target_packet_portion = encrypted_packet_portion;
					sequence_number = encrypted_sequence_number;
				}
				else
				{
					match_assert(THIS_FILE, 504, cleartext_packet_portion);
					target_packet_portion = cleartext_packet_portion;
					sequence_number = cleartext_sequence_number;
				}

				fragment_completes_message = target_packet_portion->read_bool("completes-message");

				if (fragment_completes_message)
				{
					fragment_size_bits = target_packet_portion->read_integer("size", 8) + 1;
					fragment_size_bytes = (fragment_size_bits + CHAR_BITS - 1) / CHAR_BITS;
				}
				else
				{
					fragment_size_bits = k_network_message_queue_maximum_fragment_size_bits;
					fragment_size_bytes = k_network_message_queue_maximum_fragment_size_bytes;
				}

				target_packet_portion->read_raw_data("payload", fragment_storage, fragment_size_bits);

				if (!target_packet_portion->read_only_for_consistency())
				{
					if (!handle_fragment(sequence_number, fragment_completes_message, fragment_size_bits, fragment_size_bytes, fragment_storage))
					{
						read_result = _network_read_result_discard;
						break;
					}
				}

				if (target_packet_portion == encrypted_packet_portion)
				{
					encrypted_fragment_exists = read_fragment_sequence_number(encrypted_packet_portion, encrypted_sequence_number, &encrypted_sequence_number, &read_result);
				}
				else
				{
					match_assert(THIS_FILE, 556, cleartext_packet_portion);
					match_assert(THIS_FILE, 557, target_packet_portion==cleartext_packet_portion);

					if (cleartext_packet_portion->would_overflow(k_network_message_queue_minimum_bits))
					{
						cleartext_fragment_exists = false;
						continue;
					}

					cleartext_fragment_exists = read_fragment_sequence_number(cleartext_packet_portion, cleartext_sequence_number, &cleartext_sequence_number, &read_result);
				}

				if (read_result != _network_read_result_ok)
				{
					break;
				}
			}
		}
	}

	encrypted_packet_portion->pop_structure("messages", NONE);
	bandwidth_profiler_record_pop(_bandwidth_usage_type_message, encrypted_packet_portion);

	return read_result;
}

void c_network_message_queue::notify_packet_acknowledged(long outgoing_packet_sequence_number)
{
	match_unreachable(THIS_FILE, 579);
}

void c_network_message_queue::notify_packet_retired(long outgoing_packet_sequence_number, bool delivered)
{
	if (!m_outgoing_window.empty())
	{
		for (long sequence_number = m_outgoing_window.oldest_sequence_number();
			sequence_number <= m_outgoing_window.newest_sequence_number();
			sequence_number++)
		{
			s_outgoing_fragment_record *fragment = get_outgoing_fragment(sequence_number);
			match_assert(THIS_FILE, 597, fragment);

			if (fragment->packet_sequence_number == outgoing_packet_sequence_number)
			{
				fragment->packet_sequence_number = NONE;
				if (delivered)
				{
					SET_FLAG(fragment->flags, _outgoing_fragment_delivered_bit, true);
				}
				else
				{
					SET_FLAG(fragment->flags, _outgoing_fragment_requires_transmission_bit, true);
				}
			}
		}
	}

	while (!m_outgoing_window.empty())
	{
		long sequence_number = m_outgoing_window.oldest_sequence_number();
		s_outgoing_fragment_record *fragment = get_outgoing_fragment(sequence_number);
		match_assert(THIS_FILE, 623, fragment);

		if (TEST_BIT(fragment->flags, _outgoing_fragment_delivered_bit))
		{
			match_assert(THIS_FILE, 626, TEST_BIT(fragment->flags, _outgoing_fragment_transmitted_bit));
			match_assert(THIS_FILE, 627, !TEST_BIT(fragment->flags, _outgoing_fragment_requires_transmission_bit));
			match_assert(THIS_FILE, 628, fragment->packet_sequence_number==NONE);

			match_assert(THIS_FILE, 631, m_outgoing_payload_bytes>=fragment->fragment_size_bytes);
			m_outgoing_payload_bytes -= fragment->fragment_size_bytes;

			match_assert(THIS_FILE, 635, fragment->payload!=NULL);
			network_heap_free_block(THIS_FILE, 636, _network_memory_block_message_outgoing, fragment->payload);
			fragment->payload = NULL;

			m_outgoing_window.close(sequence_number);
		}
		else
		{
			break;
		}
	}
}

void c_network_message_queue::send_message(long message_type, long raw_message_size, void const *raw_message_payload)
{
	// Keep encoded_message_storage out of the /GS byte-buffer slot group so it matches stack order.
	union
	{
		unsigned long crc;
		byte data[k_network_message_maximum_size + 2];
	} encoded_message_storage;
	c_bitstream encoded_message(encoded_message_storage.data + sizeof(unsigned long), k_network_message_maximum_size);
	long fragment_count = 0;
	bool message_sent = false;
	bool cleartext = message_type == _network_message_text_chat;
	long encoded_message_length_bits;
	long message_length_bits;
	long message_length_bytes;

	match_assert(THIS_FILE, 676, message_type>=0 && message_type<k_network_message_type_count);
	match_assert(THIS_FILE, 677, raw_message_size>0);
	match_assert(THIS_FILE, 678, raw_message_payload!=NULL);

	if (message_type == _network_message_test)
	{
		network_test_messages_note_test_event("enqueued", (s_network_message_test const *)raw_message_payload);
	}

	encoded_message.begin_writing(
		1,
		network_globals.bitstream_debug_mode,
		network_globals.enable_bitstream_structure_capture);

	m_message_types->encode_message(&encoded_message, message_type, raw_message_size, raw_message_payload);

	encoded_message_length_bits = encoded_message.get_space_used_in_bits();
	message_length_bits = encoded_message_length_bits + SIZEOF_BITS(unsigned long);
	message_length_bytes = (message_length_bits + CHAR_BITS - 1) / CHAR_BITS;

	encoded_message.finish_writing(NULL);

	crc_new(&encoded_message_storage.crc);
	crc_checksum_buffer(&encoded_message_storage.crc, encoded_message_storage.data, message_length_bytes);

#ifdef DEBUG
	{
		char failure_message[1024];
		csstrnzcpy(failure_message, "", sizeof(failure_message));
		if (encoded_message_length_bits > 0)
		{
			if (encoded_message.begin_consistency_check())
			{
				static byte decoded_message_storage[k_network_message_maximum_size];
				long decoded_message_type;
				long decoded_message_size;

				csmemset(decoded_message_storage, 0, sizeof(decoded_message_storage));
				if (m_message_types->decode_message(&encoded_message, &decoded_message_type, &decoded_message_size, decoded_message_storage))
				{
					if (!encoded_message.error_occurred())
					{
						encoded_message.finish_consistency_check();
						if (decoded_message_type == message_type && decoded_message_size == raw_message_size)
						{
							if (m_message_types->compare_messages(message_type, raw_message_size, raw_message_payload, decoded_message_storage))
							{
								// ok
							}
							else
							{
								csstrnzcpy(failure_message, "decoded to different byte pattern", sizeof(failure_message));
							}
						}
						else
						{
							csnzprintf(
								failure_message,
								sizeof(failure_message),
								"decoded to type %s size %d",
								m_message_types->get_message_type_name(decoded_message_type),
								decoded_message_size);
						}
					}
					else
					{
						csstrnzcpy(failure_message, "decode caused bitstream error", sizeof(failure_message));
					}
				}
				else
				{
					csstrnzcpy(failure_message, "decode failed", sizeof(failure_message));
				}
			}
		}
		else
		{
			csstrnzcpy(failure_message, "failed to encode to any data", sizeof(failure_message));
		}

		if (failure_message[0] != '\0')
		{
			NETWORK_EVENT(_network_event_level_critical, (
				"messages:queue: SANITY CHECK: '%s' outgoing message type %s size %d %s",
				get_name(),
				m_message_types->get_message_type_name(message_type),
				raw_message_size,
				failure_message));

			m_connection_lost = true;
		}
	}
#endif

	while (!message_sent && !connection_lost(NULL))
	{
		if (!m_outgoing_window.full())
		{
			long bits_remaining = message_length_bits - fragment_count * k_network_message_queue_maximum_fragment_size_bits;
			bool fragment_completes_message;
			long fragment_size_bits;
			long fragment_size_bytes;
			void *outgoing_payload;

			match_assert(THIS_FILE, 781, bits_remaining>0);

			if (bits_remaining <= k_network_message_queue_maximum_fragment_size_bits)
			{
				fragment_completes_message = true;
				fragment_size_bits = bits_remaining;
				fragment_size_bytes = (fragment_size_bits + CHAR_BITS - 1) / CHAR_BITS;
				match_assert(THIS_FILE, 789, fragment_size_bytes>0 && fragment_size_bytes<=k_network_message_queue_maximum_fragment_size_bytes);
			}
			else
			{
				fragment_completes_message = false;
				fragment_size_bits = k_network_message_queue_maximum_fragment_size_bits;
				fragment_size_bytes = k_network_message_queue_maximum_fragment_size_bytes;
			}

			outgoing_payload = network_heap_allocate_block(THIS_FILE, 800, _network_memory_block_message_outgoing, fragment_size_bytes);
			if (outgoing_payload != NULL)
			{
				void const *fragment_data = encoded_message_storage.data + fragment_count * k_network_message_queue_maximum_fragment_size_bytes;
				long sequence_number = m_outgoing_window.newest_sequence_number() + 1;
				s_outgoing_fragment_record *fragment;

				m_outgoing_window.open(sequence_number);
				fragment = get_outgoing_fragment(sequence_number);
				match_assert(THIS_FILE, 812, fragment!=NULL);

				csmemcpy(outgoing_payload, fragment_data, fragment_size_bytes);
				csmemset(fragment, 0, sizeof(*fragment));

				fragment->flags = FLAG(_outgoing_fragment_requires_transmission_bit);
				SET_FLAG(fragment->flags, _outgoing_fragment_completes_message_bit, fragment_completes_message);
				SET_FLAG(fragment->flags, _outgoing_fragment_cleartext_bit, cleartext);
				fragment->fragment_size_bits = (unsigned short)fragment_size_bits;
				fragment->fragment_size_bytes = (unsigned char)fragment_size_bytes;
				fragment->packet_sequence_number = NONE;
				fragment->payload = outgoing_payload;

				fragment->message_description.message_type = (short)message_type;
				fragment->message_description.message_number = (unsigned short)m_outgoing_message_count;
				fragment->message_description.message_encoded_size_bits = (unsigned short)message_length_bits;
				fragment->message_description.message_raw_size_bytes = (unsigned short)raw_message_size;
				fragment->message_description.timestamp = network_time_get();

				m_outgoing_payload_bytes += fragment_size_bytes;
				fragment_count++;

				if (fragment_completes_message)
				{
					message_sent = true;
				}
			}
			else
			{
				static c_network_event event;
				if (event.query(_network_event_level_error))
				{
					char heapbuf[1024];
					event.generate(
						"messages:queue: [%s] OUT OF MEMORY sending %s (raw-%d-byte/enc-%d-bit) [%s]",
						m_channel_name,
						m_message_types->get_message_type_name(message_type),
						raw_message_size,
						message_length_bits,
						network_heap_describe(heapbuf, sizeof(heapbuf)));
				}

				m_connection_lost = true;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"messages:queue: '%s' overflowed its outgoing message window (%d) sending %s (raw-%d-byte/enc-%d-bit/frag-%d)",
				m_channel_name,
				m_outgoing_window.current_size(),
				m_message_types->get_message_type_name(message_type),
				raw_message_size,
				message_length_bits,
				fragment_count));

			m_connection_lost = true;
		}
	}

	m_outgoing_message_count++;

	NETWORK_EVENT(_network_event_level_verbose, (
		"messages:queue:send: '%s' sent message %s/raw-%d-byte/enc-%d-bit/frag-%d",
		get_name(),
		m_message_types->get_message_type_name(message_type),
		raw_message_size,
		message_length_bits,
		fragment_count));

	match_assert(THIS_FILE, 875, message_sent || m_connection_lost);
}

bool c_network_message_queue::retrieve_message(
	long *message_type,
	long *raw_message_size,
	long raw_message_buffer_size,
	void *raw_message_buffer)
{
	bool message_available = false;

	match_assert(THIS_FILE, 889, message_type);
	match_assert(THIS_FILE, 890, raw_message_size);
	match_assert(THIS_FILE, 891, raw_message_buffer_size>0);
	match_assert(THIS_FILE, 892, raw_message_buffer);

	if (!m_incoming_window.empty())
	{
		for (long sequence_number = m_incoming_window.oldest_sequence_number();
			sequence_number <= m_incoming_window.newest_sequence_number();
			sequence_number++)
		{
			s_incoming_fragment_record *fragment_record = get_incoming_fragment(sequence_number);
			if (fragment_record != NULL && TEST_BIT(fragment_record->flags, _incoming_fragment_received_bit))
			{
				if (TEST_BIT(fragment_record->flags, _incoming_fragment_completes_message_bit))
				{
					message_available = true;
				}
			}
			else
			{
				break;
			}
		}
	}

	if (message_available)
	{
		typedef byte message_storage[k_network_message_maximum_size + 2];
		message_storage encoded_message_storage;
		c_bitstream encoded_message(encoded_message_storage + sizeof(unsigned long), k_network_message_maximum_size);
		long message_size_bytes = 0;
		long message_size_bits = 0;
		long fragment_count = 0;
		bool message_complete = false;
		long sequence_number;

		for (sequence_number = m_incoming_window.oldest_sequence_number();
			!message_complete && sequence_number <= m_incoming_window.newest_sequence_number();
			sequence_number++)
		{
			s_incoming_fragment_record *fragment_record = get_incoming_fragment(sequence_number);
			long fragment_size_bytes;

			match_assert(THIS_FILE, 944, fragment_record);
			match_assert(THIS_FILE, 945, TEST_BIT(fragment_record->flags, _incoming_fragment_received_bit));
			match_assert(THIS_FILE, 946, fragment_record->payload!=NULL);
			network_heap_verify_block(THIS_FILE, 947, _network_memory_block_message_incoming, fragment_record->payload);

			if (TEST_BIT(fragment_record->flags, _incoming_fragment_completes_message_bit))
			{
				match_assert(THIS_FILE, 952, fragment_record->fragment_size_bits>0 && fragment_record->fragment_size_bits<=k_network_message_queue_maximum_fragment_size_bits);
				fragment_size_bytes = (fragment_record->fragment_size_bits + CHAR_BITS - 1) / CHAR_BITS;
				message_complete = true;
			}
			else
			{
				match_assert(THIS_FILE, 958, fragment_record->fragment_size_bits==k_network_message_queue_maximum_fragment_size_bits);
				fragment_size_bytes = k_network_message_queue_maximum_fragment_size_bytes;
			}

			match_assert(THIS_FILE, 963, message_size_bytes+fragment_size_bytes<=sizeof(message_storage));
			csmemcpy(encoded_message_storage + message_size_bytes, fragment_record->payload, fragment_size_bytes);
			message_size_bytes += fragment_size_bytes;
			message_size_bits += fragment_record->fragment_size_bits;

			network_heap_free_block(THIS_FILE, 969, _network_memory_block_message_incoming, fragment_record->payload);
			match_assert(THIS_FILE, 972, m_incoming_payload_bytes>=fragment_record->fragment_size_bytes);
			m_incoming_payload_bytes -= fragment_record->fragment_size_bytes;

			m_incoming_window.close(sequence_number);
			fragment_count++;
		}

		unsigned long saved_message_crc = *(unsigned long *)encoded_message_storage;

		crc_new((unsigned long *)encoded_message_storage);
		crc_checksum_buffer((unsigned long *)encoded_message_storage, encoded_message_storage, message_size_bytes);

		if (saved_message_crc == *(unsigned long *)encoded_message_storage)
		{
			encoded_message.set_data(encoded_message_storage + sizeof(unsigned long), message_size_bytes - sizeof(unsigned long));
			encoded_message.begin_reading();

			if (m_message_types->decode_message(&encoded_message, message_type, raw_message_size, raw_message_buffer))
			{
				encoded_message.finish_reading();
				if (*message_type == _network_message_test)
				{
					network_test_messages_note_test_event("delivered", (s_network_message_test const *)raw_message_buffer);
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"messages:queue: '%s' could not decode message (%d fragments starting seq-#%d, %d bytes)",
					get_name(),
					fragment_count,
					sequence_number - fragment_count,
					message_size_bytes));

				m_connection_lost = true;
				message_available = false;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"messages:queue: [%s] found message with mis-matched crc [%d fragments starting seq-#%d, %d bytes]",
				get_name(),
				fragment_count,
				sequence_number - fragment_count,
				message_size_bytes));

			m_connection_lost = true;
			message_available = false;
		}

		NETWORK_EVENT(_network_event_level_verbose, (
			"messages:queue:receive: '%s' received message %s/raw-%d-byte/enc-%d-bit/frag-%d",
			get_name(),
			m_message_types->get_message_type_name(*message_type),
			*raw_message_size,
			message_size_bits,
			fragment_count));
	}

	return message_available;
}

void c_network_message_queue::get_connection_status(
	long *in_sequence_number,
	long *in_trailing_edge,
	long *in_window_size,
	long *in_payload_bytes,
	long *out_sequence_number,
	long *out_trailing_edge,
	long *out_window_size,
	long *out_payload_bytes) const
{
	match_assert(THIS_FILE, 1036, in_sequence_number);
	match_assert(THIS_FILE, 1037, in_trailing_edge);
	match_assert(THIS_FILE, 1038, in_window_size);
	match_assert(THIS_FILE, 1039, in_payload_bytes);
	match_assert(THIS_FILE, 1040, out_sequence_number);
	match_assert(THIS_FILE, 1041, out_trailing_edge);
	match_assert(THIS_FILE, 1042, out_window_size);
	match_assert(THIS_FILE, 1043, out_payload_bytes);

	*in_sequence_number = 0;
	*in_trailing_edge = 0;
	*in_window_size = 0;
	*in_payload_bytes = 0;
	*out_sequence_number = 0;
	*out_trailing_edge = 0;
	*out_window_size = 0;
	*out_payload_bytes = 0;

	if (allocated())
	{
		*in_sequence_number = m_incoming_window.newest_sequence_number();
		*in_trailing_edge = m_incoming_window.trailing_edge();
		*in_window_size = m_incoming_window.current_size();
		*in_payload_bytes = m_incoming_payload_bytes;
		*out_sequence_number = m_outgoing_window.newest_sequence_number();
		*out_trailing_edge = m_outgoing_window.trailing_edge();
		*out_window_size = m_outgoing_window.current_size();
		*out_payload_bytes = m_outgoing_payload_bytes;
	}
}

long c_network_message_queue::get_space_available() const
{
	long fragments_available = k_network_message_queue_window_size - m_outgoing_window.current_size();
	return fragments_available * k_network_message_queue_maximum_fragment_size_bytes;
}

bool c_network_message_queue::has_messages() const
{
	return !m_outgoing_window.empty() || !m_incoming_window.empty();
}

bool c_network_message_queue::has_outgoing_messages() const
{
	return !m_outgoing_window.empty();
}

void c_network_message_queue::generate_outgoing_message_summary()
{
	if (!m_outgoing_window.empty())
	{
		long fragment_sequence_number = m_outgoing_window.oldest_sequence_number();
		long processed_last_window_fragment = 0;
		s_outgoing_fragment_record *fragment = get_outgoing_fragment(fragment_sequence_number);

		match_assert(THIS_FILE, 1105, fragment);

		long outgoing_message_fragment_count = 0;
		long outgoing_message_fragment_size_bits = 0;
		s_outgoing_message_description outgoing_message_description = fragment->message_description;

		while (!processed_last_window_fragment)
		{
			bool processed_last_message_fragment = false;

			match_assert(THIS_FILE, 1115, fragment->message_description.message_number==outgoing_message_description.message_number);

			outgoing_message_fragment_count++;
			outgoing_message_fragment_size_bits += fragment->fragment_size_bits;

			processed_last_window_fragment = (fragment_sequence_number == m_outgoing_window.newest_sequence_number());
			if (!processed_last_window_fragment)
			{
				fragment_sequence_number++;
				fragment = get_outgoing_fragment(fragment_sequence_number);
				if (fragment->message_description.message_number != outgoing_message_description.message_number)
				{
					processed_last_message_fragment = true;
				}
			}
			else
			{
				processed_last_message_fragment = true;
			}

			if (processed_last_message_fragment)
			{
				long total_message_fragment_count =
					(outgoing_message_description.message_encoded_size_bits + k_network_message_queue_maximum_fragment_size_bits - 1) /
					k_network_message_queue_maximum_fragment_size_bits;

				match_assert(THIS_FILE, 1141, total_message_fragment_count<=k_network_message_queue_window_size);

				NETWORK_EVENT(_network_event_level_message, (
					"messages:queue: '%s' sending #%d %s (%.3fs ago, raw-%d-byte/enc-%d-bit/frag-%d) [still-in-flight: %d-bit/frag-%d]",
					m_channel_name,
					outgoing_message_description.message_number,
					m_message_types->get_message_type_name(outgoing_message_description.message_type),
					((real)network_time_since(outgoing_message_description.timestamp)) / 1000.0f,
					outgoing_message_description.message_raw_size_bytes,
					outgoing_message_description.message_encoded_size_bits,
					total_message_fragment_count,
					outgoing_message_fragment_size_bits,
					outgoing_message_fragment_count));

				outgoing_message_fragment_count = 0;
				outgoing_message_fragment_size_bits = 0;
				outgoing_message_description = fragment->message_description;
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"messages:queue: '%s' outgoing message queue is empty",
			m_channel_name));
	}
}

c_network_message_queue::s_outgoing_fragment_record const *c_network_message_queue::get_outgoing_fragment(long sequence_number) const
{
	long fragment_storage_index = m_outgoing_window.get_storage_index(sequence_number);
	s_outgoing_fragment_record const *fragment = NULL;

	if (fragment_storage_index != NONE)
	{
		match_assert(THIS_FILE, 1179, fragment_storage_index>=0 && fragment_storage_index<k_network_message_queue_window_size);
		fragment = &m_outgoing_fragments[fragment_storage_index];
	}

	return fragment;
}

c_network_message_queue::s_outgoing_fragment_record *c_network_message_queue::get_outgoing_fragment(long sequence_number)
{
	long fragment_storage_index = m_outgoing_window.get_storage_index(sequence_number);
	s_outgoing_fragment_record *fragment = NULL;

	if (fragment_storage_index != NONE)
	{
		match_assert(THIS_FILE, 1194, fragment_storage_index>=0 && fragment_storage_index<k_network_message_queue_window_size);
		fragment = &m_outgoing_fragments[fragment_storage_index];
	}

	return fragment;
}

c_network_message_queue::s_incoming_fragment_record *c_network_message_queue::get_incoming_fragment(long sequence_number)
{
	long fragment_storage_index = m_incoming_window.get_storage_index(sequence_number);
	s_incoming_fragment_record *fragment = NULL;

	if (fragment_storage_index != NONE)
	{
		match_assert(THIS_FILE, 1210, fragment_storage_index>=0 && fragment_storage_index<k_network_message_queue_window_size);
		fragment = &m_incoming_fragments[fragment_storage_index];
	}

	return fragment;
}

c_network_message_queue::s_incoming_fragment_record const *c_network_message_queue::get_incoming_fragment(long sequence_number) const
{
	long fragment_storage_index = m_incoming_window.get_storage_index(sequence_number);
	s_incoming_fragment_record const *fragment = NULL;

	if (fragment_storage_index != NONE)
	{
		match_assert(THIS_FILE, 1225, fragment_storage_index>=0 && fragment_storage_index<k_network_message_queue_window_size);
		fragment = &m_incoming_fragments[fragment_storage_index];
	}

	return fragment;
}

bool c_network_message_queue::handle_fragment(
	long fragment_sequence_number,
	bool fragment_completes_message,
	long fragment_size_bits,
	long fragment_size_bytes,
	void const *fragment_payload)
{
	bool fragment_handled = false;

	match_assert(THIS_FILE, 1242, fragment_size_bits>0 && fragment_size_bits<=k_network_message_queue_maximum_fragment_size_bits);
	match_assert(THIS_FILE, 1243, fragment_size_bytes>0 && fragment_size_bytes<=k_network_message_queue_maximum_fragment_size_bytes);
	match_assert(THIS_FILE, 1244, fragment_size_bytes==(fragment_size_bits + CHAR_BITS-1)/CHAR_BITS);

	if (fragment_sequence_number <= m_incoming_window.trailing_edge())
	{
		fragment_handled = true;
	}
	else
	{
		while (m_incoming_window.newest_sequence_number() < fragment_sequence_number &&
			!m_incoming_window.full())
		{
			long new_sequence_number = m_incoming_window.newest_sequence_number() + 1;
			s_incoming_fragment_record *fragment_record;

			m_incoming_window.open(new_sequence_number);
			fragment_record = get_incoming_fragment(new_sequence_number);
			match_assert(THIS_FILE, 1265, fragment_record);

			csmemset(fragment_record, 0, sizeof(*fragment_record));
		}

		{
			s_incoming_fragment_record *fragment_record = get_incoming_fragment(fragment_sequence_number);
			if (fragment_record == NULL)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"messages:queue: '%s' discarding incoming fragment #%d, window is full (%d)",
					get_name(),
					fragment_sequence_number,
					m_incoming_window.current_size()));
			}
			else
			{
				if (TEST_BIT(fragment_record->flags, _incoming_fragment_received_bit))
				{
					fragment_handled = true;

					match_assert(THIS_FILE, 1282, fragment_record->payload!=NULL);
					network_heap_verify_block(THIS_FILE, 1283, _network_memory_block_message_incoming, fragment_record->payload);

#ifdef DEBUG
					if (fragment_size_bits != fragment_record->fragment_size_bits ||
						fragment_size_bytes != fragment_record->fragment_size_bytes)
					{
						NETWORK_EVENT(_network_event_level_error, (
							"messages:queue: [%s] received copy of fragment [#%d] with different size [%d/%d!=%d/%d bits/bytes]",
							get_name(),
							fragment_sequence_number,
							fragment_size_bits,
							fragment_size_bytes,
							fragment_record->fragment_size_bits,
							fragment_record->fragment_size_bytes));
					}
					else if (csmemcmp(fragment_payload, fragment_record->payload, fragment_size_bytes) != 0)
					{
						NETWORK_EVENT(_network_event_level_error, (
							"messages:queue: [%s] received copy of fragment [#%d] with different payload [%d/%d bits/bytes, 0x%08X/0x%08X]",
							get_name(),
							fragment_sequence_number,
							fragment_size_bits,
							fragment_size_bytes,
							*(unsigned long const *)fragment_payload,
							*(unsigned long const *)fragment_record->payload));
					}
#endif
				}
				else
				{
					void *payload = network_heap_allocate_block(THIS_FILE, 1304, _network_memory_block_message_incoming, fragment_size_bytes);
					if (payload != NULL)
					{
						SET_FLAG(fragment_record->flags, _incoming_fragment_received_bit, true);
						SET_FLAG(fragment_record->flags, _incoming_fragment_completes_message_bit, fragment_completes_message);
						fragment_record->fragment_size_bits = (unsigned short)fragment_size_bits;
						fragment_record->fragment_size_bytes = (unsigned char)fragment_size_bytes;
						fragment_record->payload = payload;
						csmemcpy(fragment_record->payload, fragment_payload, fragment_size_bytes);
						m_incoming_payload_bytes += fragment_size_bytes;
						fragment_handled = true;
					}
					else
					{
						static c_network_event event;
						if (event.query(_network_event_level_error))
						{
							char heapbuf[1024];
							event.generate(
								"messages:queue: [%s] OUT OF MEMORY receiving fragment [#%d] [size %d/%d bits/bytes] [current usage out/in %d/%d bytes] [heap %s]",
								get_name(),
								fragment_sequence_number,
								fragment_size_bits,
								fragment_size_bytes,
								m_outgoing_payload_bytes,
								m_incoming_payload_bytes,
								network_heap_describe(heapbuf, sizeof(heapbuf)));
						}
					}
				}
			}
		}
	}

	return fragment_handled;
}
