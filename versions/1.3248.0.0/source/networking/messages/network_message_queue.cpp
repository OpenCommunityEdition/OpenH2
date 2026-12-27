#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "../../memory/crc.h"
#include "memory/sliding_window.h"
#include "network_message_queue.h"
#include "networking/messages/network_messages.h"
#include "network_message_type_collection.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"

/* ---------- constants */

#undef memcpy
#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\messages\\network_message_queue.cpp"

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
			match_assert(THIS_FILE, 161, fragment);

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
					"networking:messages:queue: '%s' sequence number far outside window (id %d, current window #%d-#%d -> decoded #%d)",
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
					"networking:messages:queue: [%s] received compressed sequence number for first fragment",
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
					"networking:messages:queue: [%s] received following sequence number for first fragment",
					get_name()));

				*read_result = _network_read_result_corrupt;
			}
		}
	}

	return fragment_exists;
}

void c_network_message_queue::notify_packet_acknowledged(long outgoing_packet_sequence_number)
{
	match_unreachable(THIS_FILE, 591);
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
	match_assert(THIS_FILE, 1092, in_sequence_number);
	match_assert(THIS_FILE, 1093, in_trailing_edge);
	match_assert(THIS_FILE, 1094, in_window_size);
	match_assert(THIS_FILE, 1095, in_payload_bytes);
	match_assert(THIS_FILE, 1096, out_sequence_number);
	match_assert(THIS_FILE, 1097, out_trailing_edge);
	match_assert(THIS_FILE, 1098, out_window_size);
	match_assert(THIS_FILE, 1099, out_payload_bytes);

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

void c_network_message_queue::generate_outgoing_message_summary() const
{
	if (!m_outgoing_window.empty())
	{
		long fragment_sequence_number = m_outgoing_window.oldest_sequence_number();
		long processed_last_window_fragment = 0;
		s_outgoing_fragment_record const *fragment = get_outgoing_fragment(fragment_sequence_number);

		match_assert(THIS_FILE, 1161, fragment);

		long outgoing_message_fragment_count = 0;
		long outgoing_message_fragment_size_bits = 0;
		s_outgoing_message_description outgoing_message_description = fragment->message_description;

		while (!processed_last_window_fragment)
		{
			bool processed_last_message_fragment = false;

			match_assert(THIS_FILE, 1171, fragment->message_description.message_number==outgoing_message_description.message_number);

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
					"networking:messages:queue: '%s' sending #%d %s (%.3fs ago, raw-%d-byte/enc-%d-bit/frag-%d) [still-in-flight: %d-bit/frag-%d]",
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
			"networking:messages:queue: '%s' outgoing message queue is empty",
			m_channel_name));
	}
}

c_network_message_queue::s_outgoing_fragment_record const *c_network_message_queue::get_outgoing_fragment(long sequence_number) const
{
	long fragment_storage_index = m_outgoing_window.get_storage_index(sequence_number);
	s_outgoing_fragment_record const *fragment = NULL;

	if (fragment_storage_index != NONE)
	{
		match_assert(THIS_FILE, 1236, fragment_storage_index>=0 && fragment_storage_index<k_network_message_queue_window_size);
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
		match_assert(THIS_FILE, 1251, fragment_storage_index>=0 && fragment_storage_index<k_network_message_queue_window_size);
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
		match_assert(THIS_FILE, 1267, fragment_storage_index>=0 && fragment_storage_index<k_network_message_queue_window_size);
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
		match_assert(THIS_FILE, 1282, fragment_storage_index>=0 && fragment_storage_index<k_network_message_queue_window_size);
		fragment = &m_incoming_fragments[fragment_storage_index];
	}

	return fragment;
}

char const *c_network_message_queue::get_client_name() const
{
	return "message-queue";
}

bool c_network_message_queue::connection_lost(long *channel_closure_reason) const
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

void c_network_message_queue::reset()
{
	NETWORK_EVENT(_network_event_level_message, (
		"networking:messages:queue: '%s' resetting",
		get_name()));

	if (m_allocated)
	{
		if (!m_outgoing_window.empty())
		{
			for (long sequence_number = m_outgoing_window.oldest_sequence_number();
				sequence_number <= m_outgoing_window.newest_sequence_number();
				sequence_number++)
			{
				s_outgoing_fragment_record *fragment = get_outgoing_fragment(sequence_number);
				match_assert(THIS_FILE, 87, fragment);

				match_assert(THIS_FILE, 90, m_outgoing_payload_bytes>=fragment->fragment_size_bytes);
				m_outgoing_payload_bytes -= fragment->fragment_size_bytes;

				match_assert(THIS_FILE, 94, fragment->payload!=NULL);
				network_heap_free_block(THIS_FILE, 95, _network_memory_block_message_outgoing, fragment->payload);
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
				match_assert(THIS_FILE, 109, fragment);

				if (fragment->payload != NULL)
				{
					match_assert(THIS_FILE, 113, m_incoming_payload_bytes>=fragment->fragment_size_bytes);
					m_incoming_payload_bytes -= fragment->fragment_size_bytes;

					match_assert(THIS_FILE, 117, fragment->payload!=NULL);
					network_heap_free_block(THIS_FILE, 118, _network_memory_block_message_incoming, fragment->payload);
					fragment->payload = NULL;
				}
			}
		}

		match_assert(THIS_FILE, 125, m_outgoing_payload_bytes==0);
		match_assert(THIS_FILE, 126, m_incoming_payload_bytes==0);
	}

	m_connection_lost = false;
	m_outgoing_window.reset(true, 0);
	m_incoming_window.reset(true, 0);
	m_outgoing_payload_bytes = 0;
	m_incoming_payload_bytes = 0;
	m_outgoing_message_count = 0;
}

bool c_network_message_queue::write_to_packet(
	long packet_sequence_number,
	c_bitstream *encrypted_packet_portion,
	c_bitstream *cleartext_packet_portion,
	long reserved_space_bits,
	long must_leave_space_bits)
{
	bool desired_more_data = false;

	match_assert(THIS_FILE, 198, encrypted_packet_portion);
	match_assert(THIS_FILE, 199, encrypted_packet_portion->get_space_left_in_bits()-cleartext_packet_portion->get_space_used_in_bits() >= reserved_space_bits + must_leave_space_bits);
	match_assert(THIS_FILE, 202, reserved_space_bits>=k_network_message_queue_minimum_bits);

	bandwidth_profiler_record_push(_bandwidth_usage_type_message, 0, encrypted_packet_portion);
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
				match_assert(THIS_FILE, 223, fragment);

				if (TEST_BIT(fragment->flags, _outgoing_fragment_requires_transmission_bit))
				{
					c_bitstream *target_packet_portion = TEST_BIT(fragment->flags, _outgoing_fragment_cleartext_bit) ?
						cleartext_packet_portion :
						encrypted_packet_portion;

					match_assert(THIS_FILE, 234, fragment->packet_sequence_number==NONE);
					match_assert(THIS_FILE, 235, fragment->payload);
					network_heap_verify_block(THIS_FILE, 236, _network_memory_block_message_outgoing, fragment->payload);

					long sequence_offset = sequence_number - last_sequence_number;
					match_assert(THIS_FILE, 240, sequence_offset>0);

					long previous_space_remaining =
						encrypted_packet_portion->get_space_left_in_bits() - cleartext_packet_portion->get_space_used_in_bits();
					match_assert(THIS_FILE, 244, previous_space_remaining >= must_leave_space_bits + k_network_message_queue_minimum_bits);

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
						match_assert(THIS_FILE, 269, sequence_offset>0 && sequence_offset<=(1<<k_network_message_queue_sequence_number_compressed_bits));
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
						match_assert(THIS_FILE, 288, fragment->fragment_size_bits==k_network_message_queue_maximum_fragment_size_bits);
					}

					match_assert(THIS_FILE, 292, fragment->fragment_size_bits>0 && fragment->fragment_size_bits<=k_network_message_queue_maximum_fragment_size_bits);
					target_packet_portion->write_raw_data("payload", fragment->payload, fragment->fragment_size_bits);

					if (encrypted_packet_portion->get_space_left_in_bits() - cleartext_packet_portion->get_space_used_in_bits() <
						must_leave_space_bits + k_network_message_queue_minimum_bits)
					{
						if (last_sequence_number == NONE)
						{
							NETWORK_EVENT(_network_event_level_critical, (
								"networking:messages:queue: '%s' fragment payload/total %d/%d bits doesn't fit in a single packet (%d bits)!",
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

					NETWORK_EVENT(_network_event_level_verbose, (
						"networking:messages:queue: '%s' outgoing fragment #%d posted, %d bits, %d bytes",
						get_name(),
						sequence_number,
						fragment->fragment_size_bits,
						fragment->fragment_size_bytes));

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

	match_assert(THIS_FILE, 346, encrypted_packet_portion->get_space_left_in_bits()-cleartext_packet_portion->get_space_used_in_bits() >= must_leave_space_bits);

	encrypted_packet_portion->pop_structure("messages", NONE);
	bandwidth_profiler_record_pop(_bandwidth_usage_type_message, 0, encrypted_packet_portion);

	return desired_more_data;
}

long c_network_message_queue::read_from_packet(
	long *packet_sequence_number,
	c_bitstream *encrypted_packet_portion,
	c_bitstream *cleartext_packet_portion)
{
	long read_result = _network_read_result_ok;
	long encrypted_sequence_number = NONE;
	long cleartext_sequence_number = NONE;

	match_assert(THIS_FILE, 471, packet_sequence_number);
	match_assert(THIS_FILE, 472, encrypted_packet_portion);

	bandwidth_profiler_record_push(_bandwidth_usage_type_message, 1, encrypted_packet_portion);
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
					sequence_number = encrypted_sequence_number;
					target_packet_portion = encrypted_packet_portion;
				}
				else if (encrypted_fragment_exists && encrypted_sequence_number - cleartext_sequence_number <= 0)
				{
					sequence_number = encrypted_sequence_number;
					target_packet_portion = encrypted_packet_portion;
				}
				else
				{
					match_assert(THIS_FILE, 515, cleartext_packet_portion);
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
					}
				}

				if (read_result != _network_read_result_ok)
				{
					break;
				}

				if (target_packet_portion == encrypted_packet_portion)
				{
					encrypted_fragment_exists = read_fragment_sequence_number(encrypted_packet_portion, encrypted_sequence_number, &encrypted_sequence_number, &read_result);
				}
				else
				{
					match_assert(THIS_FILE, 567, cleartext_packet_portion);
					match_assert(THIS_FILE, 568, target_packet_portion==cleartext_packet_portion);

					if (cleartext_packet_portion->would_overflow(k_network_message_queue_minimum_bits))
					{
						cleartext_fragment_exists = false;
					}
					else
					{
						cleartext_fragment_exists = read_fragment_sequence_number(cleartext_packet_portion, cleartext_sequence_number, &cleartext_sequence_number, &read_result);
					}
				}

				if (read_result != _network_read_result_ok)
				{
					break;
				}
			}
		}
	}

	encrypted_packet_portion->pop_structure("messages", NONE);
	bandwidth_profiler_record_pop(_bandwidth_usage_type_message, 1, encrypted_packet_portion);

	return read_result;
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
			match_assert(THIS_FILE, 609, fragment);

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
		match_assert(THIS_FILE, 635, fragment);

		if (TEST_BIT(fragment->flags, _outgoing_fragment_delivered_bit))
		{
			match_assert(THIS_FILE, 638, TEST_BIT(fragment->flags, _outgoing_fragment_transmitted_bit));
			match_assert(THIS_FILE, 639, !TEST_BIT(fragment->flags, _outgoing_fragment_requires_transmission_bit));
			match_assert(THIS_FILE, 640, fragment->packet_sequence_number==NONE);

			NETWORK_EVENT(_network_event_level_verbose, (
				"networking:messages:queue: '%s' outgoing fragment #%d retired, %d bits, %d bytes",
				get_name(),
				sequence_number,
				fragment->fragment_size_bits,
				fragment->fragment_size_bytes));

			match_assert(THIS_FILE, 646, m_outgoing_payload_bytes>=fragment->fragment_size_bytes);
			m_outgoing_payload_bytes -= fragment->fragment_size_bytes;

			match_assert(THIS_FILE, 650, fragment->payload!=NULL);
			network_heap_free_block(THIS_FILE, 651, _network_memory_block_message_outgoing, fragment->payload);
			fragment->payload = NULL;

			m_outgoing_window.close(sequence_number);
		}
		else
		{
			break;
		}
	}
}


bool c_network_message_queue::retrieve_message(
	long *message_type,
	long *raw_message_size,
	long raw_message_buffer_size,
	void *raw_message_buffer)
{
	bool message_available = false;

	match_assert(THIS_FILE, 914, message_type);
	match_assert(THIS_FILE, 915, raw_message_size);
	match_assert(THIS_FILE, 916, raw_message_buffer_size>0);
	match_assert(THIS_FILE, 917, raw_message_buffer);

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
		typedef byte message_storage[k_network_message_maximum_size + sizeof(unsigned long)];
		union
		{
			unsigned long crc;
			message_storage encoded_message_storage;
		};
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

			match_assert(THIS_FILE, 971, fragment_record);
			match_assert(THIS_FILE, 972, TEST_BIT(fragment_record->flags, _incoming_fragment_received_bit));
			match_assert(THIS_FILE, 973, fragment_record->payload!=NULL);
			network_heap_verify_block(THIS_FILE, 974, _network_memory_block_message_incoming, fragment_record->payload);

			if (TEST_BIT(fragment_record->flags, _incoming_fragment_completes_message_bit))
			{
				match_assert(THIS_FILE, 979, fragment_record->fragment_size_bits>0 && fragment_record->fragment_size_bits<=k_network_message_queue_maximum_fragment_size_bits);
				fragment_size_bytes = (fragment_record->fragment_size_bits + CHAR_BITS - 1) / CHAR_BITS;
				message_complete = true;
			}
			else
			{
				match_assert(THIS_FILE, 985, fragment_record->fragment_size_bits==k_network_message_queue_maximum_fragment_size_bits);
				fragment_size_bytes = k_network_message_queue_maximum_fragment_size_bytes;
			}

			match_assert(THIS_FILE, 990, message_size_bytes+fragment_size_bytes<=sizeof(message_storage));
			memcpy(encoded_message_storage + message_size_bytes, fragment_record->payload, fragment_size_bytes);
			message_size_bytes += fragment_size_bytes;
			message_size_bits += fragment_record->fragment_size_bits;

			network_heap_free_block(THIS_FILE, 996, _network_memory_block_message_incoming, fragment_record->payload);
			match_assert(THIS_FILE, 999, m_incoming_payload_bytes>=fragment_record->fragment_size_bytes);
			m_incoming_payload_bytes -= fragment_record->fragment_size_bytes;

			m_incoming_window.close(sequence_number);
			fragment_count++;
		}

		unsigned long saved_message_crc = crc;

		crc_new(&crc);
		crc_checksum_buffer(&crc, encoded_message_storage, message_size_bytes);

		if (saved_message_crc == crc)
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
					"networking:messages:queue: '%s' could not decode message %s (%d fragments starting seq-#%d, %d bytes)",
					get_name(),
					m_message_types->get_message_type_name(*message_type),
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
				"networking:messages:queue: [%s] found message with mis-matched crc [%d fragments starting seq-#%d, %d bytes]",
				get_name(),
				fragment_count,
				sequence_number - fragment_count,
				message_size_bytes));

			encoded_message.set_data(encoded_message_storage + sizeof(unsigned long), message_size_bytes - sizeof(unsigned long));
			encoded_message.begin_reading();
			long decoded_message_type;
			long decoded_message_size;
			if (m_message_types->decode_message_header(&encoded_message, &decoded_message_type, &decoded_message_size))
			{
				NETWORK_EVENT(_network_event_level_error, (
					"networking:messages:queue: [%s] found message '%s' with mis-matched crc [%d fragments starting seq-#%d, %d bytes]",
					get_name(),
					m_message_types->get_message_type_name(decoded_message_type),
					fragment_count,
					sequence_number - fragment_count,
					message_size_bytes));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"networking:messages:queue: [%s] found message with mis-matched crc [%d fragments starting seq-#%d, %d bytes], unable to determine the message type",
					get_name(),
					fragment_count,
					sequence_number - fragment_count,
					message_size_bytes));
			}
			encoded_message.discard_remaining_data();
			encoded_message.finish_reading();
			match_assert(THIS_FILE, 1068, false);

			m_connection_lost = true;
			message_available = false;
		}

		NETWORK_EVENT(_network_event_level_verbose, (
			"networking:messages:queue:receive: '%s' received message %s/raw-%d-byte/enc-%d-bit/frag-%d",
			get_name(),
			m_message_types->get_message_type_name(*message_type),
			*raw_message_size,
			message_size_bits,
			fragment_count));
	}

	return message_available;
}
