/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/bitstream.h"
#include "memory/sliding_window.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_connection.h"
#include "networking/network_external.h"
#include "networking/network_time.h"

#include <math.h>

/* ---------- constants */

enum
{
	k_network_connection_sequence_advance_rate = 20,
	k_network_connection_initial_latency_average_msec = 250,
	k_network_connection_initial_latency_deviation_msec = 1000,
	k_network_connection_initial_timeout_msec = 5000,
	k_network_connection_discard_ancient_reply_sequence_threshold = 64,
	k_network_connection_packet_skipped_outoforder_threshold = 3,
	k_network_connection_retain_lost_packets_msec = 1000,
	k_network_connection_latency_average_gain_bits = 3,
	k_network_connection_latency_deviation_gain_bits = 2,
	k_network_connection_timeout_deviations = 4,
	k_network_connection_timeout_minimum_tolerance_msec = 80,
	k_network_connection_timeout_minimum_msec = 150,
	k_network_connection_backoff_decrement_msec = 200,
	k_network_connection_backoff_increment_msec = 100,
	k_network_connection_backoff_max_msec = 700
};

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\networking\\delivery\\network_connection.cpp"

/* ---------- public code */

void c_network_connection::allocate(char const *name)
{
	match_assert(THIS_FILE, 60, !m_allocated);

	reset();

	m_allocated = true;
	m_channel_name = name;
}

void c_network_connection::deallocate()
{
	match_assert(THIS_FILE, 74, m_allocated);

	m_allocated = false;
	m_channel_name = NULL;
}

void c_network_connection::reset()
{
	m_connection_lost = false;

	long initial_sequence_number = (k_network_connection_sequence_advance_rate * network_time_get()) / 1000;
	initial_sequence_number &= k_network_connection_sequence_identifier_bitmask;

	m_outgoing_window.reset(true, initial_sequence_number);
	m_incoming_window.reset(false, 0);

	m_outgoing_retired_sequence_number = initial_sequence_number;

#ifdef DEBUG
	csmemset(m_incoming_packet_storage, 0xCD, sizeof(m_incoming_packet_storage));
	csmemset(m_outgoing_packet_storage, 0xCD, sizeof(m_outgoing_packet_storage));
#endif

	m_highest_outgoing_acknowledged_sequence_number = 0;
	m_highest_incoming_acknowledged_sequence_number = 0;
	m_highest_incoming_known_retired_sequence_number = 0;
	m_last_acknowledgement_timestamp = 0;
	m_latency_instantaneous_msec = 0;
	m_last_acknowledged_sequence_number = 0;
	m_latency_average_msec = k_network_connection_initial_latency_average_msec;
	m_latency_deviation_msec = k_network_connection_initial_latency_deviation_msec;
	m_current_timeout_msec = k_network_connection_initial_timeout_msec;
	m_current_timeout_backoff_msec = 0;
	m_total_packets_generated = 0;
	m_total_packets_delivered = 0;
	m_total_packets_lost = 0;
	m_total_packets_acknowledged_after_lost = 0;
}

bool c_network_connection::has_data_to_transmit() const
{
	bool must_transmit = false;

	if (m_incoming_window.initialized())
	{
		if (m_highest_incoming_acknowledged_sequence_number < m_incoming_window.newest_sequence_number())
		{
			must_transmit = true;
		}
		else if (m_highest_incoming_known_retired_sequence_number < m_incoming_window.newest_sequence_number())
		{
			must_transmit = true;
		}
	}

	return must_transmit;
}

long c_network_connection::space_required_bits(long packet_size_bits, long packet_remaining_bits)
{
	long space_required = 0;

	retire_incoming_packets();

	space_required += 8;

	if (m_incoming_window.initialized())
	{
		if (m_incoming_window.empty())
		{
			space_required += 2;
		}
		else if (m_incoming_window.current_size() <= 9)
		{
			space_required += 2;
			space_required += 8;
		}
		else
		{
			space_required += 3;
			space_required += 7;
			space_required += m_incoming_window.current_size() - 1;
		}
	}
	else
	{
		space_required += 3;
	}

	return space_required;
}

void c_network_connection::write_to_packet(long packet_sequence_number, c_bitstream *packet, long reserved_space_bits, long must_leave_space_bits)
{
	match_assert(THIS_FILE, 208, packet_sequence_number!=NONE);
	match_assert(THIS_FILE, 209, packet);
	match_assert(THIS_FILE, 210, packet->get_space_left_in_bits() >= reserved_space_bits + must_leave_space_bits);

	packet->write_identifier("connection");

	long unretired_window_size = packet_sequence_number - m_outgoing_retired_sequence_number;

	match_assert(THIS_FILE, 220, m_outgoing_window.newest_sequence_number()==packet_sequence_number);
	match_assert(THIS_FILE, 221, !m_outgoing_window.empty());

	long outgoing_sequence_identifier = packet_sequence_number & k_network_connection_sequence_identifier_bitmask;
	packet->write_integer("out-sequence", outgoing_sequence_identifier, k_network_connection_sequence_identifier_bits);
	packet->write_integer("out-window-size", unretired_window_size - 1, 7);

	retire_incoming_packets();

	if (m_incoming_window.initialized())
	{
		long sequence_identifier = m_incoming_window.newest_sequence_number() & k_network_connection_sequence_identifier_bitmask;
		long acknowledgement_base_sequence_number = m_incoming_window.newest_sequence_number() - 1;

		packet->write_integer("in-sequence", sequence_identifier, k_network_connection_sequence_identifier_bits);
		m_highest_incoming_acknowledged_sequence_number = m_incoming_window.newest_sequence_number();

		if (m_incoming_window.empty())
		{
			packet->write_bool("bit0", false);
			packet->write_bool("bit1", false);
		}
		else if (m_incoming_window.current_size() <= 9)
		{
			bool missing_multiple_packets = false;
			long missing_packet_offset = NONE;
			long missing_packet_bitmask = 0;
			long sequence_number;

			for (sequence_number = acknowledgement_base_sequence_number;
				sequence_number > m_incoming_window.trailing_edge();
				sequence_number--)
			{
				s_connection_incoming_packet const *packet_record = get_incoming_packet(sequence_number);
				if (!TEST_FLAG(packet_record->flags, _incoming_packet_received_bit))
				{
					long packet_offset = acknowledgement_base_sequence_number - sequence_number;
					match_assert(THIS_FILE, 268, packet_offset>=0 && packet_offset<8);
					SET_FLAG(missing_packet_bitmask, packet_offset, true);
					if (missing_packet_offset == NONE)
					{
						missing_packet_offset = packet_offset;
					}
					else
					{
						missing_multiple_packets = true;
					}
				}
			}

			match_assert(THIS_FILE, 285, missing_multiple_packets || (missing_packet_offset>=0 && missing_packet_offset<8));

			if (missing_multiple_packets)
			{
				packet->write_bool("bit0", true);
				packet->write_bool("bit1", false);
				for (long bit_index = 0; bit_index < 8; bit_index++)
				{
					packet->write_bool("bitmask", TEST_FLAG(missing_packet_bitmask, bit_index));
				}
			}
			else
			{
				packet->write_bool("bit0", false);
				packet->write_bool("bit1", true);
				packet->write_integer("missing-packet", missing_packet_offset, 3);
			}
		}
		else
		{
			packet->write_bool("bit0", true);
			packet->write_bool("bit1", true);
			packet->write_bool("bit2", false);
			packet->write_integer("window-size", m_incoming_window.current_size() - 1, 7);

			for (long sequence_number = acknowledgement_base_sequence_number;
				sequence_number > m_incoming_window.trailing_edge();
				sequence_number--)
			{
				s_connection_incoming_packet const *packet_record = get_incoming_packet(sequence_number);
				packet->write_bool("bitmask", !TEST_FLAG(packet_record->flags, _incoming_packet_received_bit));
			}
		}
	}
	else
	{
		packet->write_integer("in-sequence", 0, k_network_connection_sequence_identifier_bits);
		packet->write_bool("bit0", true);
		packet->write_bool("bit1", true);
		packet->write_bool("bit2", true);
	}

	match_assert(THIS_FILE, 363, packet->get_space_left_in_bits() >= must_leave_space_bits);
}

long c_network_connection::read_from_packet(long *packet_sequence_number, c_bitstream *packet)
{
	long read_result = _network_read_result_ok;

	match_assert(THIS_FILE, 375, packet_sequence_number);
	match_assert(THIS_FILE, 376, packet);

	if (connection_lost(NULL))
	{
		read_result = _network_read_result_discard;
	}
	else
	{
		packet->read_identifier("connection");

		long outgoing_sequence_identifier = packet->read_integer("out-sequence", k_network_connection_sequence_identifier_bits);
		long outgoing_window_size = packet->read_integer("out-window-size", 7) + 1;

		if (!packet->read_only_for_consistency())
		{
			match_assert(THIS_FILE, 396, packet_sequence_number);
			read_result = handle_sequence_number(outgoing_sequence_identifier, outgoing_window_size, packet_sequence_number);
		}

		if (read_result == _network_read_result_ok)
		{
			long incoming_sequence_identifier = packet->read_integer("in-sequence", k_network_connection_sequence_identifier_bits);
			bool acknowledgements_valid = true;
			bool bit0 = packet->read_bool("bit0");
			bool bit1 = packet->read_bool("bit1");
			long missing_packet_bitvector_size;
			unsigned long missing_packet_bitvector[4];

			csmemset(missing_packet_bitvector, 0, sizeof(missing_packet_bitvector));

			if (!bit0 && !bit1)
			{
				missing_packet_bitvector_size = 0;
			}
			else if (bit0 && !bit1)
			{
				missing_packet_bitvector_size = 0;
				for (long bit_index = 0; bit_index < 8; bit_index++)
				{
					bool missing_packet = packet->read_bool("bitmask");
					if (missing_packet)
					{
						missing_packet_bitvector_size = bit_index + 1;
						SET_FLAG(missing_packet_bitvector[0], bit_index, true);
					}
				}
			}
			else if (!bit0 && bit1)
			{
				long missing_packet_offset = packet->read_integer("missing-packet", 3);
				missing_packet_bitvector_size = missing_packet_offset + 1;
				SET_FLAG(missing_packet_bitvector[0], missing_packet_offset, true);
			}
			else
			{
				bool bit2 = packet->read_bool("bit2");
				if (!bit2)
				{
					missing_packet_bitvector_size = packet->read_integer("window-size", 7);
					for (long bit_index = 0; bit_index < missing_packet_bitvector_size; bit_index++)
					{
						bool missing_packet = packet->read_bool("bitmask");
						BIT_VECTOR_SET_FLAG(missing_packet_bitvector, bit_index, missing_packet);
					}
				}
				else
				{
					acknowledgements_valid = false;
				}
			}

			if (acknowledgements_valid && !packet->read_only_for_consistency())
			{
				read_result = handle_acknowledgements(
					*packet_sequence_number,
					incoming_sequence_identifier,
					missing_packet_bitvector_size,
					missing_packet_bitvector);
			}
		}
	}

	return read_result;
}

void c_network_connection::notify_packet_acknowledged(long outgoing_packet_sequence_number)
{
	match_unreachable(THIS_FILE, 537);
}

void c_network_connection::notify_packet_retired(long outgoing_packet_sequence_number, bool delivered)
{
	match_unreachable(THIS_FILE, 546);
}

long c_network_connection::generate_sequence_number(unsigned long send_timestamp)
{
	long sequence_number = NONE;

	if (!connection_lost(NULL))
	{
		if (m_outgoing_window.full())
		{
			long removed_packet_event;
			long removed_sequence_number;
			remove_retired_packet(true, &removed_packet_event, &removed_sequence_number);
		}

		if (!m_outgoing_window.full())
		{
			sequence_number = m_outgoing_window.newest_sequence_number() + 1;
			m_outgoing_window.open(sequence_number);

			s_connection_outgoing_packet *packet = get_outgoing_packet(sequence_number);
			match_assert(THIS_FILE, 577, packet!=NULL);

			csmemset(packet, 0, sizeof(*packet));
			packet->send_timestamp = send_timestamp;
			packet->unretired_window_size = sequence_number - m_outgoing_retired_sequence_number;

			m_total_packets_generated++;
		}
		else
		{
			error(_error_silent, "### NET connection '%s' overflowed its outgoing packet window (%d)", m_channel_name, m_outgoing_window.current_size());
			m_connection_lost = true;
		}
	}

	return sequence_number;
}

void c_network_connection::update_packet_events()
{
	while (true)
	{
		long packet_event;
		long sequence_number;
		if (remove_retired_packet(false, &packet_event, &sequence_number))
		{
		}
		else
		{
			break;
		}
	}

#ifdef DEBUG
	if (!m_outgoing_window.empty())
	{
		long sequence_number;

		for (sequence_number = m_outgoing_window.newest_sequence_number();
			sequence_number > m_outgoing_window.trailing_edge();
			sequence_number--)
		{
			s_connection_outgoing_packet *packet = get_outgoing_packet(sequence_number);
			match_assert(THIS_FILE, 629, packet);

			if (sequence_number <= m_outgoing_retired_sequence_number)
			{
				match_assert(THIS_FILE, 632, TEST_FLAG(packet->flags, _outgoing_packet_retired_bit));

				if (TEST_FLAG(packet->flags, _outgoing_packet_delivered_bit))
				{
					match_assert(THIS_FILE, 635, TEST_FLAG(packet->flags, _outgoing_packet_acknowledged_bit));
				}
				else if (TEST_FLAG(packet->flags, _outgoing_packet_lost_bit))
				{
					match_assert(THIS_FILE, 639, !TEST_FLAG(packet->flags, _outgoing_packet_generated_acknowledgement_event_bit));
				}
				else
				{
					match_unreachable(THIS_FILE, 643);
				}
			}
			else
			{
				match_assert(THIS_FILE, 648, !TEST_FLAG(packet->flags, _outgoing_packet_retired_bit));
				match_assert(THIS_FILE, 649, !TEST_FLAG(packet->flags, _outgoing_packet_delivered_bit));
				match_assert(THIS_FILE, 650, !TEST_FLAG(packet->flags, _outgoing_packet_lost_bit));

				if (!TEST_FLAG(packet->flags, _outgoing_packet_acknowledged_bit))
				{
					match_assert(THIS_FILE, 653, !TEST_FLAG(packet->flags, _outgoing_packet_generated_acknowledgement_event_bit));
				}
			}
		}
	}
#endif
}

long c_network_connection::get_packet_event(long *sequence_number)
{
	long packet_event = _network_packet_event_none;

	if (retire_packet(&packet_event, sequence_number))
	{
		match_assert(THIS_FILE, 672, packet_event!=_network_packet_event_none);
	}
	else if (!m_outgoing_window.empty())
	{
		for (long packet_sequence_number = m_outgoing_retired_sequence_number + 1;
			packet_sequence_number < m_outgoing_window.newest_sequence_number();
			packet_sequence_number++)
		{
			s_connection_outgoing_packet *packet = get_outgoing_packet(packet_sequence_number);
			match_assert(THIS_FILE, 683, packet!=NULL);
			match_assert(THIS_FILE, 684, !TEST_FLAG(packet->flags, _outgoing_packet_retired_bit));

			if (TEST_FLAG(packet->flags, _outgoing_packet_acknowledged_bit) && !TEST_FLAG(packet->flags, _outgoing_packet_generated_acknowledgement_event_bit))
			{
				packet_event = _network_packet_event_acknowledged;
				*sequence_number = packet_sequence_number;
				SET_FLAG(packet->flags, _outgoing_packet_generated_acknowledgement_event_bit, true);
				break;
			}
		}
	}

	return packet_event;
}

long c_network_connection::get_latency_instantaneous() const
{
	return m_latency_instantaneous_msec;
}

long c_network_connection::get_latency_average() const
{
	return m_latency_average_msec;
}

long c_network_connection::get_latency_deviation() const
{
	return m_latency_deviation_msec;
}

long c_network_connection::get_timeout() const
{
	return m_current_timeout_msec;
}

long c_network_connection::get_timeout_backoff() const
{
	return m_current_timeout_backoff_msec;
}

void c_network_connection::get_connection_status(long *in_sequence_number, long *in_trailing_edge, long *in_window_size, long *out_sequence_number, long *out_trailing_edge, long *out_unretired_size, long *out_window_size) const
{
	match_assert(THIS_FILE, 744, in_sequence_number);
	match_assert(THIS_FILE, 745, in_trailing_edge);
	match_assert(THIS_FILE, 746, in_window_size);
	match_assert(THIS_FILE, 747, out_sequence_number);
	match_assert(THIS_FILE, 748, out_trailing_edge);
	match_assert(THIS_FILE, 749, out_unretired_size);
	match_assert(THIS_FILE, 750, out_window_size);

	*in_sequence_number = 0;
	*in_trailing_edge = 0;
	*in_window_size = 0;
	*out_sequence_number = 0;
	*out_trailing_edge = 0;
	*out_unretired_size = 0;
	*out_window_size = 0;

	if (m_allocated && !m_connection_lost)
	{
		if (m_incoming_window.initialized())
		{
			*in_sequence_number = m_incoming_window.newest_sequence_number();
			*in_trailing_edge = m_incoming_window.trailing_edge();
			*in_window_size = m_incoming_window.current_size();
		}

		if (m_outgoing_window.initialized())
		{
			*out_sequence_number = m_outgoing_window.newest_sequence_number();
			*out_trailing_edge = m_outgoing_window.trailing_edge();
			*out_unretired_size = *out_sequence_number - m_outgoing_retired_sequence_number;
			*out_window_size = m_outgoing_window.current_size();
		}
	}
}

void c_network_connection::get_connection_stats(long *packets_generated, long *packets_delivered, long *packets_lost, long *packets_acknowledged_after_lost) const
{
	match_assert(THIS_FILE, 787, packets_generated);
	match_assert(THIS_FILE, 788, packets_delivered);
	match_assert(THIS_FILE, 789, packets_lost);
	match_assert(THIS_FILE, 790, packets_acknowledged_after_lost);

	*packets_generated = 0;
	*packets_delivered = 0;
	*packets_lost = 0;
	*packets_acknowledged_after_lost = 0;

	if (m_allocated)
	{
		*packets_generated = m_total_packets_generated;
		*packets_delivered = m_total_packets_delivered;
		*packets_lost = m_total_packets_lost;
		*packets_acknowledged_after_lost = m_total_packets_acknowledged_after_lost;
	}
}

unsigned long c_network_connection::get_last_acknowledgement_timestamp(long *latency, long *sequence_number) const
{
	unsigned long timestamp = 0;

	match_assert(THIS_FILE, 816, latency);
	match_assert(THIS_FILE, 817, sequence_number);

	*latency = 0;
	*sequence_number = 0;

	if (m_allocated)
	{
		timestamp = m_last_acknowledgement_timestamp;
		*latency = m_latency_instantaneous_msec;
		*sequence_number = m_last_acknowledged_sequence_number;
	}

	return timestamp;
}

c_network_connection::s_connection_incoming_packet *c_network_connection::get_incoming_packet(long sequence_number)
{
	long storage_index = m_incoming_window.get_storage_index(sequence_number);
	s_connection_incoming_packet *packet = NULL;

	if (storage_index != NONE)
	{
		match_assert(THIS_FILE, 843, storage_index>=0 && storage_index<k_network_connection_sliding_window_size);
		packet = &m_incoming_packet_storage[storage_index];
	}

	return packet;
}

c_network_connection::s_connection_outgoing_packet *c_network_connection::get_outgoing_packet(long sequence_number)
{
	long storage_index = m_outgoing_window.get_storage_index(sequence_number);
	s_connection_outgoing_packet *packet = NULL;

	if (storage_index != NONE)
	{
		match_assert(THIS_FILE, 859, storage_index>=0 && storage_index<k_network_connection_sliding_window_size);
		packet = &m_outgoing_packet_storage[storage_index];
	}

	return packet;
}

long c_network_connection::handle_sequence_number(long incoming_sequence_identifier, long incoming_window_size, long *incoming_sequence_number)
{
	long read_result = _network_read_result_ok;

	if (!m_incoming_window.initialized())
	{
		m_incoming_window.reset(true, incoming_sequence_identifier - 1);
	}

	long sequence_identifier_range = 1 << k_network_connection_sequence_identifier_bits;
	long leading_sequence_identifier = m_incoming_window.newest_sequence_number() & k_network_connection_sequence_identifier_bitmask;
	long incoming_sequence_offset = incoming_sequence_identifier - leading_sequence_identifier;

	if (incoming_sequence_offset > sequence_identifier_range / 2)
	{
		incoming_sequence_offset -= sequence_identifier_range;
	}
	else if (incoming_sequence_offset <= -sequence_identifier_range / 2)
	{
		incoming_sequence_offset += sequence_identifier_range;
	}

	match_assert(THIS_FILE, 904, incoming_sequence_number);
	*incoming_sequence_number = m_incoming_window.newest_sequence_number() + incoming_sequence_offset;

	{
		long retired_sequence_number = *incoming_sequence_number - incoming_window_size;
		m_highest_incoming_known_retired_sequence_number = MAX(retired_sequence_number, m_highest_incoming_known_retired_sequence_number);

		if (m_incoming_window.newest_sequence_number() <= retired_sequence_number)
		{
			m_incoming_window.reset(true, retired_sequence_number);
		}
		else if (m_incoming_window.trailing_edge() < retired_sequence_number)
		{
			while (m_incoming_window.trailing_edge() < retired_sequence_number)
			{
				long oldest_incoming_sequence_number = m_incoming_window.oldest_sequence_number();
#ifdef DEBUG
				s_connection_incoming_packet *new_packet = get_incoming_packet(oldest_incoming_sequence_number);
				match_assert(THIS_FILE, 933, new_packet);
				csmemset(new_packet, 0xCD, sizeof(*new_packet));
#endif
				m_incoming_window.close(oldest_incoming_sequence_number);
			}
		}
	}

	if (*incoming_sequence_number <= m_incoming_window.trailing_edge())
	{
		error(_error_silent, "### NET connection '%s' received behind window (id %d size %d, current window #%d-#%d -> decoded #%d)",
			m_channel_name,
			incoming_sequence_identifier,
			incoming_window_size,
			m_incoming_window.newest_sequence_number(),
			m_incoming_window.trailing_edge(),
			*incoming_sequence_number);
		read_result = _network_read_result_discard;
	}

	return read_result;
}

void c_network_connection::notify_packet_received(long incoming_packet_sequence_number)
{
	match_assert(THIS_FILE, 966, incoming_packet_sequence_number > m_incoming_window.trailing_edge());

	while (incoming_packet_sequence_number > m_incoming_window.newest_sequence_number())
	{
		m_incoming_window.open(m_incoming_window.newest_sequence_number() + 1);
		s_connection_incoming_packet *packet = get_incoming_packet(m_incoming_window.newest_sequence_number());
		match_assert(THIS_FILE, 981, packet);
		csmemset(packet, 0, sizeof(*packet));
	}

	{
		s_connection_incoming_packet *packet = get_incoming_packet(incoming_packet_sequence_number);
		match_assert(THIS_FILE, 989, packet);

		if (!TEST_FLAG(packet->flags, _incoming_packet_received_bit))
		{
			SET_FLAG(packet->flags, _incoming_packet_received_bit, true);
			packet->receive_timestamp = network_time_get();
		}
	}
}

long c_network_connection::handle_acknowledgements(long packet_sequence_number, long remote_sequence_identifier, long missing_packet_bitvector_size, unsigned long *missing_packet_bitvector)
{
	long read_result = _network_read_result_ok;
	long sequence_identifier_range = 1 << k_network_connection_sequence_identifier_bits;
	long leading_sequence_identifier = m_outgoing_window.newest_sequence_number() & k_network_connection_sequence_identifier_bitmask;
	long sequence_offset = leading_sequence_identifier - remote_sequence_identifier;

	if (sequence_offset < 0)
	{
		sequence_offset += sequence_identifier_range;
	}

	long acknowledged_sequence_number = m_outgoing_window.newest_sequence_number() - sequence_offset;
	s_connection_outgoing_packet const *packet_record = get_outgoing_packet(acknowledged_sequence_number);
	long discard_implicit_acknowledgements_sequence_number;

	if (packet_record != NULL)
	{
		discard_implicit_acknowledgements_sequence_number = acknowledged_sequence_number - packet_record->unretired_window_size;
	}
	else
	{
		discard_implicit_acknowledgements_sequence_number = m_outgoing_retired_sequence_number;
	}

	if (acknowledged_sequence_number <= m_outgoing_window.trailing_edge())
	{
		if (acknowledged_sequence_number < m_outgoing_window.trailing_edge() - k_network_connection_discard_ancient_reply_sequence_threshold)
		{
			error(_error_silent, "### NET connection::handle_acknowledgements: '%s' discarding ancient packet #%d (ack #%d bvsize %d, window #%d size %d)",
				m_channel_name,
				packet_sequence_number,
				acknowledged_sequence_number,
				missing_packet_bitvector_size,
				m_outgoing_window.newest_sequence_number(),
				m_outgoing_window.current_size());
			read_result = _network_read_result_discard;
		}
	}
	else
	{
		long acknowledgement_base_sequence_number = acknowledged_sequence_number - 1;
		long current_sequence_number;

		for (current_sequence_number = acknowledged_sequence_number;
			current_sequence_number > m_outgoing_window.trailing_edge();
			current_sequence_number--)
		{
			s_connection_outgoing_packet *current_packet = get_outgoing_packet(current_sequence_number);
			match_assert(THIS_FILE, 1073, current_packet);

			if (!TEST_FLAG(current_packet->flags, _outgoing_packet_acknowledged_bit))
			{
				bool acknowledge = false;

				if (current_sequence_number == acknowledged_sequence_number)
				{
					acknowledge = true;
				}
				else
				{
					long index_in_bitvector = acknowledgement_base_sequence_number - current_sequence_number;
					match_assert(THIS_FILE, 1088, index_in_bitvector >= 0);

					if (index_in_bitvector < missing_packet_bitvector_size)
					{
						acknowledge = !BIT_VECTOR_TEST_FLAG(missing_packet_bitvector, index_in_bitvector);
					}
					else if (current_sequence_number > m_outgoing_retired_sequence_number)
					{
						acknowledge = true;
					}
					else if (current_sequence_number > discard_implicit_acknowledgements_sequence_number)
					{
						acknowledge = true;
					}
					else
					{
						acknowledge = false;
					}
				}

				if (acknowledge)
				{
					match_assert(THIS_FILE, 1135, !TEST_FLAG(current_packet->flags, _outgoing_packet_acknowledged_bit));
					SET_FLAG(current_packet->flags, _outgoing_packet_acknowledged_bit, true);

					long packet_event;
					if (TEST_FLAG(current_packet->flags, _outgoing_packet_lost_bit))
					{
						packet_event = _network_packet_event_acknowledged_after_lost;
						m_total_packets_acknowledged_after_lost++;
					}
					else
					{
						packet_event = _network_packet_event_acknowledged;
					}

					update_latency(
						current_sequence_number,
						packet_event,
						current_packet->send_timestamp,
						network_time_get());
				}
			}
		}
	}

	return read_result;
}

bool c_network_connection::retire_packet(long *packet_event, long *sequence_number)
{
	long packet_sequence_number = m_outgoing_retired_sequence_number + 1;
	s_connection_outgoing_packet *packet = get_outgoing_packet(packet_sequence_number);
	bool retired_packet = false;

	if (packet != NULL)
	{
		match_assert(THIS_FILE, 1175, !TEST_FLAG(packet->flags, _outgoing_packet_retired_bit));
		match_assert(THIS_FILE, 1176, !TEST_FLAG(packet->flags, _outgoing_packet_delivered_bit));
		match_assert(THIS_FILE, 1177, !TEST_FLAG(packet->flags, _outgoing_packet_lost_bit));

		if (TEST_FLAG(packet->flags, _outgoing_packet_acknowledged_bit))
		{
			*packet_event = _network_packet_event_delivered;
			*sequence_number = packet_sequence_number;
			SET_FLAG(packet->flags, _outgoing_packet_delivered_bit, true);
			m_total_packets_delivered++;
		}
		else
		{
			bool timed_out = false;

			if (network_time_since(packet->send_timestamp) >= m_current_timeout_msec + m_current_timeout_backoff_msec)
			{
				timed_out = true;
			}
			else if (m_highest_outgoing_acknowledged_sequence_number - packet_sequence_number >= k_network_connection_packet_skipped_outoforder_threshold)
			{
				timed_out = true;
			}

			if (timed_out)
			{
				*packet_event = _network_packet_event_lost;
				*sequence_number = packet_sequence_number;
				SET_FLAG(packet->flags, _outgoing_packet_lost_bit, true);
				m_total_packets_lost++;
				update_latency(
					packet_sequence_number,
					_network_packet_event_lost,
					packet->send_timestamp,
					network_time_get());
			}
		}

		if (TEST_FLAG(packet->flags, _outgoing_packet_delivered_bit) || TEST_FLAG(packet->flags, _outgoing_packet_lost_bit))
		{
			retired_packet = true;
			SET_FLAG(packet->flags, _outgoing_packet_retired_bit, true);
			m_outgoing_retired_sequence_number = packet_sequence_number;
		}
	}

	return retired_packet;
}

void c_network_connection::retire_incoming_packets()
{
	if (m_incoming_window.initialized())
	{
		while (!m_incoming_window.empty())
		{
			long sequence_number = m_incoming_window.oldest_sequence_number();
			s_connection_incoming_packet *packet_record = get_incoming_packet(sequence_number);

			if (TEST_FLAG(packet_record->flags, _incoming_packet_received_bit))
			{
#ifdef DEBUG
				csmemset(packet_record, 0xCD, sizeof(*packet_record));
#endif
				m_incoming_window.close(sequence_number);
			}
			else
			{
				break;
			}
		}
	}
}

bool c_network_connection::remove_retired_packet(bool window_critical, long *packet_event, long *sequence_number)
{
	bool remove_packet = false;

	match_assert(THIS_FILE, 1280, packet_event);
	match_assert(THIS_FILE, 1281, sequence_number);

	*packet_event = _network_packet_event_none;

	if (!m_outgoing_window.empty())
	{
		long packet_sequence_number = m_outgoing_window.oldest_sequence_number();

		if (packet_sequence_number <= m_outgoing_retired_sequence_number)
		{
			s_connection_outgoing_packet *packet = get_outgoing_packet(packet_sequence_number);
			match_assert(THIS_FILE, 1292, packet);
			match_assert(THIS_FILE, 1293, TEST_FLAG(packet->flags, _outgoing_packet_retired_bit));

			if (TEST_FLAG(packet->flags, _outgoing_packet_delivered_bit))
			{
				remove_packet = true;
			}
			else if (TEST_FLAG(packet->flags, _outgoing_packet_lost_bit))
			{
				if (window_critical)
				{
					remove_packet = true;
				}
				else if (TEST_FLAG(packet->flags, _outgoing_packet_acknowledged_bit))
				{
					remove_packet = true;
				}
				else
				{
					if (network_time_since(packet->send_timestamp) >= m_current_timeout_msec + k_network_connection_retain_lost_packets_msec)
					{
						remove_packet = true;
					}
				}
			}
			else
			{
				match_unreachable(THIS_FILE, 1326);
			}

			if (remove_packet)
			{
				*packet_event = _network_packet_event_discarded;
				*sequence_number = packet_sequence_number;
#ifdef DEBUG
				csmemset(packet, 0xCD, sizeof(*packet));
#endif
				m_outgoing_window.close(packet_sequence_number);
			}
		}
	}

	return remove_packet;
}

void c_network_connection::update_latency(long sequence_number, long packet_event, unsigned long send_timestamp, unsigned long receive_timestamp)
{
	long latency_msec = network_time_difference_msec(send_timestamp, receive_timestamp);

#ifdef DEBUG
	{
		s_connection_outgoing_packet *acknowledged_packet = get_outgoing_packet(sequence_number);
		match_assert(THIS_FILE, 1363, acknowledged_packet);
	}
#endif

	match_assert(THIS_FILE, 1367, latency_msec>=0);

	if (packet_event == _network_packet_event_delivered ||
		packet_event == _network_packet_event_acknowledged ||
		packet_event == _network_packet_event_acknowledged_after_lost)
	{
		m_latency_instantaneous_msec = latency_msec;
		m_last_acknowledgement_timestamp = receive_timestamp;
		m_last_acknowledged_sequence_number = sequence_number;
		m_highest_outgoing_acknowledged_sequence_number = MAX(sequence_number, m_highest_outgoing_acknowledged_sequence_number);

		long latency_difference_msec = latency_msec - m_latency_average_msec;
		m_latency_average_msec += latency_difference_msec >> k_network_connection_latency_average_gain_bits;
		m_latency_deviation_msec += (abs(latency_difference_msec) - m_latency_deviation_msec) >> k_network_connection_latency_deviation_gain_bits;

		long deviation_allowance = k_network_connection_timeout_deviations * m_latency_deviation_msec;
		deviation_allowance = MAX(deviation_allowance, k_network_connection_timeout_minimum_tolerance_msec);
		m_current_timeout_msec = m_latency_average_msec + deviation_allowance;
		m_current_timeout_msec = MAX(m_current_timeout_msec, k_network_connection_timeout_minimum_msec);

		m_current_timeout_backoff_msec -= k_network_connection_backoff_decrement_msec;
		m_current_timeout_backoff_msec = MAX(m_current_timeout_backoff_msec, 0);
	}
	else if (packet_event == _network_packet_event_lost)
	{
		m_current_timeout_backoff_msec += k_network_connection_backoff_increment_msec;
		m_current_timeout_backoff_msec = MIN(m_current_timeout_backoff_msec, k_network_connection_backoff_max_msec);
	}
}

char const *c_network_connection::get_packet_event_string(long packet_event)
{
	char const *event_string = "<unknown>";

	switch (packet_event)
	{
	case _network_packet_event_none:
		event_string = "none";
		break;
	case _network_packet_event_delivered:
		event_string = "delivered";
		break;
	case _network_packet_event_lost:
		event_string = "lost";
		break;
	case _network_packet_event_acknowledged:
		event_string = "acknowledged";
		break;
	case _network_packet_event_acknowledged_after_lost:
		event_string = "ack-after-lost";
		break;
	case _network_packet_event_discarded:
		event_string = "discarded";
		break;
	}

	return event_string;
}
