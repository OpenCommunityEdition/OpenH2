#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/sliding_window.h"
#include "networking/delivery/network_connection.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_time.h"

#include <stdlib.h>

/* ---------- macros */

#undef memset
#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\delivery\\network_connection.cpp"

/* ---------- public code */

void c_network_connection::allocate(
	char const *name)
{
	match_assert(THIS_FILE, 33, !m_allocated);

	reset();

	m_allocated = true;
	m_channel_name = name;
}

void c_network_connection::deallocate()
{
	match_assert(THIS_FILE, 47, m_allocated);

	m_allocated = false;
	m_channel_name = NULL;
}

void c_network_connection::reset()
{
	m_connection_lost = false;

	long initial_sequence_number = (g_network_configuration.delivery.connection.sequence_advance_rate * network_time_get()) / 1000;
	initial_sequence_number &= k_network_connection_sequence_identifier_bitmask;

	m_outgoing_window.reset(true, initial_sequence_number);
	m_incoming_window.reset(false, 0);

	m_outgoing_retired_sequence_number = initial_sequence_number;
	m_outgoing_window_size_bytes = 0;

#ifdef DEBUG
	memset(m_incoming_packet_storage, 0xCD, sizeof(m_incoming_packet_storage));
	memset(m_outgoing_packet_storage, 0xCD, sizeof(m_outgoing_packet_storage));
#endif

	m_highest_incoming_acknowledged_sequence_number = 0;
	m_highest_incoming_known_retired_sequence_number = 0;
	m_last_acknowledgement_timestamp = 0;
	m_latency_instantaneous_msec = 0;
	m_last_acknowledged_sequence_number = 0;
	m_highest_outgoing_acknowledged_sequence_number = initial_sequence_number - 1;
	m_incoming_window_fully_retired = false;
	m_outgoing_window_fully_retired = true;
	m_latency_minimum_msec = g_network_configuration.delivery.connection.initial_latency_minimum_msec;
	m_latency_average_msec = g_network_configuration.delivery.connection.initial_latency_average_msec;
	m_latency_deviation_msec = g_network_configuration.delivery.connection.initial_latency_deviation_msec;
	m_current_timeout_msec = g_network_configuration.delivery.connection.initial_timeout_msec;
	m_current_timeout_backoff_msec = 0;
	m_total_packets_generated = 0;
	m_total_packets_delivered = 0;
	m_total_packets_lost = 0;
	m_total_packets_acknowledged_after_lost = 0;
}

bool c_network_connection::has_data_to_transmit(
	bool *data_requires_acknowledgement) const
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

	if (!m_outgoing_window_fully_retired)
	{
		must_transmit = true;
	}

	return must_transmit;
}

long c_network_connection::space_required_bits(
	long packet_size_bits,
	long packet_remaining_bits)
{
	long space_required = 0;

	retire_incoming_packets();

	space_required += 1;
	space_required += 8;
	space_required += 7;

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

bool c_network_connection::write_to_packet(
	long packet_sequence_number,
	c_bitstream *encrypted_packet_portion,
	c_bitstream *cleartext_packet_portion,
	long reserved_space_bits,
	long must_leave_space_bits)
{
	match_assert(THIS_FILE, 201, encrypted_packet_portion);
	match_assert(THIS_FILE, 202, cleartext_packet_portion);
	match_assert(THIS_FILE, 203, encrypted_packet_portion->get_space_left_in_bits()-cleartext_packet_portion->get_space_used_in_bits()>= reserved_space_bits + must_leave_space_bits);

	encrypted_packet_portion->push_structure("connection", NONE, 0);

	long current_sequence_number = m_outgoing_window.newest_sequence_number();
	long unretired_window_size = current_sequence_number - m_outgoing_retired_sequence_number;

	if (packet_sequence_number != NONE)
	{
		match_assert(THIS_FILE, 216, packet_sequence_number==current_sequence_number);
		match_assert(THIS_FILE, 217, !m_outgoing_window.empty());
		match_assert(THIS_FILE, 218, unretired_window_size>=0 && unretired_window_size<k_network_connection_sliding_window_size);
	}

	encrypted_packet_portion->write_bool("packet-sequenced", packet_sequence_number != NONE);

	long outgoing_sequence_identifier = current_sequence_number & k_network_connection_sequence_identifier_bitmask;
	encrypted_packet_portion->write_integer("out-sequence", outgoing_sequence_identifier, k_network_connection_sequence_identifier_bits);
	encrypted_packet_portion->write_integer("out-window-size", unretired_window_size, 7);

	if (unretired_window_size == 0)
	{
		m_outgoing_window_fully_retired = true;
	}

	retire_incoming_packets();

	if (m_incoming_window.initialized())
	{
		long sequence_identifier = m_incoming_window.newest_sequence_number() & k_network_connection_sequence_identifier_bitmask;
		long acknowledgement_base_sequence_number = m_incoming_window.newest_sequence_number() - 1;

		encrypted_packet_portion->write_integer("in-sequence", sequence_identifier, k_network_connection_sequence_identifier_bits);
		m_highest_incoming_acknowledged_sequence_number = m_incoming_window.newest_sequence_number();

		if (m_incoming_window.empty())
		{
			encrypted_packet_portion->write_bool("bit0", false);
			encrypted_packet_portion->write_bool("bit1", false);
			encrypted_packet_portion->write_bool("known-retired", m_incoming_window_fully_retired);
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
				match_assert(THIS_FILE, 276, packet_record);
				if (!TEST_BIT(packet_record->flags, _incoming_packet_received_bit))
				{
					long packet_offset = acknowledgement_base_sequence_number - sequence_number;
					match_assert(THIS_FILE, 282, packet_offset>=0 && packet_offset<8);
					SET_BIT(missing_packet_bitmask, packet_offset, true);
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

			match_assert(THIS_FILE, 299, missing_multiple_packets || (missing_packet_offset>=0 && missing_packet_offset<8));

			if (missing_multiple_packets)
			{
				encrypted_packet_portion->write_bool("bit0", true);
				encrypted_packet_portion->write_bool("bit1", false);
				for (long bit_index = 0; bit_index < 8; bit_index++)
				{
					encrypted_packet_portion->write_bool("bitmask", TEST_BIT(missing_packet_bitmask, bit_index));
				}
			}
			else
			{
				encrypted_packet_portion->write_bool("bit0", false);
				encrypted_packet_portion->write_bool("bit1", true);
				encrypted_packet_portion->write_integer("missing-packet", missing_packet_offset, 3);
			}
		}
		else
		{
			encrypted_packet_portion->write_bool("bit0", true);
			encrypted_packet_portion->write_bool("bit1", true);
			encrypted_packet_portion->write_bool("bit2", false);
			encrypted_packet_portion->write_integer("window-size", m_incoming_window.current_size() - 1, 7);

			for (long sequence_number = acknowledgement_base_sequence_number;
				sequence_number > m_incoming_window.trailing_edge();
				sequence_number--)
			{
				s_connection_incoming_packet const *packet_record = get_incoming_packet(sequence_number);
				match_assert(THIS_FILE, 339, packet_record);
				encrypted_packet_portion->write_bool("bitmask", !TEST_BIT(packet_record->flags, _incoming_packet_received_bit));
			}
		}
	}
	else
	{
		encrypted_packet_portion->write_integer("in-sequence", 0, k_network_connection_sequence_identifier_bits);
		encrypted_packet_portion->write_bool("bit0", true);
		encrypted_packet_portion->write_bool("bit1", true);
		encrypted_packet_portion->write_bool("bit2", true);
	}

	match_assert(THIS_FILE, 379, encrypted_packet_portion->get_space_left_in_bits()-cleartext_packet_portion->get_space_used_in_bits() >= must_leave_space_bits);
	encrypted_packet_portion->pop_structure("connection", NONE);

	return false;
}

long c_network_connection::read_from_packet(
	long *packet_sequence_number,
	c_bitstream *encrypted_packet_portion,
	c_bitstream *cleartext_packet_portion)
{
	long read_result = _network_read_result_ok;

	match_assert(THIS_FILE, 395, packet_sequence_number);
	match_assert(THIS_FILE, 396, encrypted_packet_portion);

	if (connection_lost(NULL))
	{
		read_result = _network_read_result_discard;
	}
	else
	{
		encrypted_packet_portion->push_structure("connection", NONE, 0);

		bool packet_is_sequenced = encrypted_packet_portion->read_bool("packet-sequenced");
		long outgoing_sequence_identifier = encrypted_packet_portion->read_integer("out-sequence", k_network_connection_sequence_identifier_bits);
		long outgoing_window_size = encrypted_packet_portion->read_integer("out-window-size", 7);

		match_assert(THIS_FILE, 413, packet_sequence_number);

		if (encrypted_packet_portion->read_only_for_consistency())
		{
			*packet_sequence_number = packet_is_sequenced ? m_outgoing_window.newest_sequence_number() : NONE;
		}
		else
		{
			read_result = handle_sequence_number(packet_is_sequenced, outgoing_sequence_identifier, outgoing_window_size, packet_sequence_number);
		}

		if (read_result == _network_read_result_ok)
		{
			if (packet_is_sequenced)
			{
				match_assert(THIS_FILE, 430, ((*packet_sequence_number)&k_network_connection_sequence_identifier_bitmask)==outgoing_sequence_identifier);
			}
			else
			{
				match_assert(THIS_FILE, 434, *packet_sequence_number==NONE);
			}
		}

		if (read_result == _network_read_result_ok)
		{
			long incoming_sequence_identifier = encrypted_packet_portion->read_integer("in-sequence", k_network_connection_sequence_identifier_bits);
			bool acknowledgements_valid = true;
			bool acknowledge_window_fully_retired = false;
			bool bit0 = encrypted_packet_portion->read_bool("bit0");
			bool bit1 = encrypted_packet_portion->read_bool("bit1");
			long missing_packet_bitvector_size;
			unsigned long missing_packet_bitvector[4];

			memset(missing_packet_bitvector, 0, sizeof(missing_packet_bitvector));

			if (!bit0 && !bit1)
			{
				missing_packet_bitvector_size = 0;
				acknowledge_window_fully_retired = encrypted_packet_portion->read_bool("known-retired");
			}
			else if (bit0 && !bit1)
			{
				missing_packet_bitvector_size = 0;
				for (long bit_index = 0; bit_index < 8; bit_index++)
				{
					bool missing_packet = encrypted_packet_portion->read_bool("bitmask");
					if (missing_packet)
					{
						missing_packet_bitvector_size = bit_index + 1;
						SET_BIT(missing_packet_bitvector[0], bit_index, true);
					}
				}
			}
			else if (!bit0 && bit1)
			{
				long missing_packet_offset = encrypted_packet_portion->read_integer("missing-packet", 3);
				missing_packet_bitvector_size = missing_packet_offset + 1;
				SET_BIT(missing_packet_bitvector[0], missing_packet_offset, true);
			}
			else
			{
				bool bit2 = encrypted_packet_portion->read_bool("bit2");
				if (!bit2)
				{
					missing_packet_bitvector_size = encrypted_packet_portion->read_integer("window-size", 7);
					for (long bit_index = 0; bit_index < missing_packet_bitvector_size; bit_index++)
					{
						bool missing_packet = encrypted_packet_portion->read_bool("bitmask");
						BIT_VECTOR_SET_FLAG(missing_packet_bitvector, bit_index, missing_packet);
					}
				}
				else
				{
					acknowledgements_valid = false;
				}
			}

			if (acknowledgements_valid && !encrypted_packet_portion->read_only_for_consistency())
			{
				read_result = handle_acknowledgements(
					*packet_sequence_number,
					incoming_sequence_identifier,
					missing_packet_bitvector_size,
					missing_packet_bitvector,
					acknowledge_window_fully_retired);
			}
		}

		encrypted_packet_portion->pop_structure("connection", NONE);
	}

	return read_result;
}

void c_network_connection::notify_packet_acknowledged(
	long outgoing_packet_sequence_number)
{
	match_unreachable(THIS_FILE, 584);
}

void c_network_connection::notify_packet_retired(
	long outgoing_packet_sequence_number,
	bool delivered)
{
	match_unreachable(THIS_FILE, 593);
}

long c_network_connection::get_sequence_range() const
{
	return 1 << k_network_connection_sequence_identifier_bits;
}

long c_network_connection::get_safe_sequence_range() const
{
	return get_sequence_range() / 2;
}

long c_network_connection::get_safe_sequence_range_remaining() const
{
	long safe_range = get_safe_sequence_range();
	long range_used = m_outgoing_window.newest_sequence_number() - m_highest_outgoing_acknowledged_sequence_number;
	match_assert(THIS_FILE, 628, range_used>=0);

	long safe_range_remaining = safe_range - range_used;
	match_assert(THIS_FILE, 634, safe_range_remaining>=0);

	return safe_range_remaining;
}

long c_network_connection::generate_sequence_number(
	unsigned long send_timestamp)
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

		if (get_safe_sequence_range_remaining() > 0 && !m_outgoing_window.full() &&
			(m_outgoing_window.newest_sequence_number() + 1) - m_outgoing_retired_sequence_number < k_network_connection_sliding_window_size)
		{
			sequence_number = m_outgoing_window.newest_sequence_number() + 1;
			m_outgoing_window.open(sequence_number);
			m_outgoing_window_fully_retired = false;

			long unretired_window_size = sequence_number - m_outgoing_retired_sequence_number;
			match_assert(THIS_FILE, 675, unretired_window_size>=0 && unretired_window_size<k_network_connection_sliding_window_size);

			s_connection_outgoing_packet *packet = get_outgoing_packet(sequence_number);
			match_assert(THIS_FILE, 679, packet!=NULL);

			memset(packet, 0, sizeof(*packet));
			packet->send_timestamp = send_timestamp;
			packet->round_trip_msec = NONE;
			packet->unretired_window_size = (word)unretired_window_size;

			m_total_packets_generated++;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"channel: connection '%s' overflowed its outgoing window: out %d/%d (%d) ret %d (%d), ack %d, range %d/%d/%d",
				m_channel_name,
				m_outgoing_window.newest_sequence_number(),
				m_outgoing_window.trailing_edge(),
				m_outgoing_window.current_size(),
				m_outgoing_retired_sequence_number,
				m_outgoing_window.newest_sequence_number() - m_outgoing_retired_sequence_number,
				m_highest_outgoing_acknowledged_sequence_number,
				get_safe_sequence_range_remaining(),
				get_safe_sequence_range(),
				get_sequence_range()));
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
		long window_size_bytes = 0;
		long sequence_number;

		for (sequence_number = m_outgoing_window.newest_sequence_number();
			sequence_number > m_outgoing_window.trailing_edge();
			sequence_number--)
		{
			s_connection_outgoing_packet *packet = get_outgoing_packet(sequence_number);
			match_assert(THIS_FILE, 736, packet);

			if (sequence_number <= m_outgoing_retired_sequence_number)
			{
				match_assert(THIS_FILE, 739, TEST_BIT(packet->flags, _outgoing_packet_retired_bit));

				if (TEST_BIT(packet->flags, _outgoing_packet_delivered_bit))
				{
					match_assert(THIS_FILE, 742, TEST_BIT(packet->flags, _outgoing_packet_acknowledged_bit));
				}
				else if (TEST_BIT(packet->flags, _outgoing_packet_lost_bit))
				{
					match_assert(THIS_FILE, 746, !TEST_BIT(packet->flags, _outgoing_packet_generated_acknowledgement_event_bit));
				}
				else
				{
					match_unreachable(THIS_FILE, 750);
				}
			}
			else
			{
				match_assert(THIS_FILE, 755, !TEST_BIT(packet->flags, _outgoing_packet_retired_bit));
				match_assert(THIS_FILE, 756, !TEST_BIT(packet->flags, _outgoing_packet_delivered_bit));
				match_assert(THIS_FILE, 757, !TEST_BIT(packet->flags, _outgoing_packet_lost_bit));

				if (!TEST_BIT(packet->flags, _outgoing_packet_acknowledged_bit))
				{
					match_assert(THIS_FILE, 760, !TEST_BIT(packet->flags, _outgoing_packet_generated_acknowledgement_event_bit));
				}

				match_assert(THIS_FILE, 763, packet->size_on_wire>=0);
				window_size_bytes += packet->size_on_wire;
			}
		}

		match_assert(THIS_FILE, 768, window_size_bytes==m_outgoing_window_size_bytes);
	}
#endif
}

long c_network_connection::get_packet_event(
	long *sequence_number,
	long *packet_size_bytes,
	long *round_trip_msec)
{
	long packet_event = _network_packet_event_none;

	if (retire_packet(&packet_event, sequence_number, packet_size_bytes, round_trip_msec))
	{
		match_assert(THIS_FILE, 786, packet_event!=_network_packet_event_none);
	}
	else if (!m_outgoing_window.empty())
	{
		for (long packet_sequence_number = m_outgoing_retired_sequence_number + 1;
			packet_sequence_number < m_outgoing_window.newest_sequence_number();
			packet_sequence_number++)
		{
			s_connection_outgoing_packet *packet = get_outgoing_packet(packet_sequence_number);
			match_assert(THIS_FILE, 797, packet!=NULL);
			match_assert(THIS_FILE, 798, !TEST_BIT(packet->flags, _outgoing_packet_retired_bit));

			if (TEST_BIT(packet->flags, _outgoing_packet_acknowledged_bit) && !TEST_BIT(packet->flags, _outgoing_packet_generated_acknowledgement_event_bit))
			{
				match_assert(THIS_FILE, 803, packet_sequence_number!=NONE);
				match_assert(THIS_FILE, 804, packet->round_trip_msec>=0);

				packet_event = _network_packet_event_acknowledged;
				*sequence_number = packet_sequence_number;
				*packet_size_bytes = packet->size_on_wire;
				*round_trip_msec = packet->round_trip_msec;
				SET_BIT(packet->flags, _outgoing_packet_generated_acknowledgement_event_bit, true);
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

long c_network_connection::get_latency_minimum() const
{
	return m_latency_minimum_msec;
}

long c_network_connection::get_latency_average() const
{
	return m_latency_average_msec;
}

long c_network_connection::get_latency_deviation() const
{
	return m_latency_deviation_msec;
}

long c_network_connection::get_latency_warning_threshold() const
{
	long multiplier_threshold = real_to_long_round((real)m_latency_minimum_msec * g_network_configuration.delivery.connection.bandwidth_warning_latency_multiplier);
	long threshold_offset = m_latency_minimum_msec + g_network_configuration.delivery.connection.bandwidth_warning_latency_minimum_increase;

	return MAX(multiplier_threshold, threshold_offset);
}

long c_network_connection::get_window_size_bytes() const
{
	return m_outgoing_window_size_bytes;
}

long c_network_connection::get_window_size_packets() const
{
	long unretired_window_size = m_outgoing_window.newest_sequence_number() - m_outgoing_retired_sequence_number;
	return unretired_window_size;
}

long c_network_connection::get_timeout() const
{
	return m_current_timeout_msec;
}

long c_network_connection::get_timeout_backoff() const
{
	return m_current_timeout_backoff_msec;
}

void c_network_connection::get_connection_status(
	long *in_sequence_number,
	long *in_trailing_edge,
	long *in_window_size,
	long *out_sequence_number,
	long *out_trailing_edge,
	long *out_unretired_size,
	long *out_window_size,
	long *out_window_size_bytes,
	long *safe_sequence_range,
	long *safe_sequence_range_remaining) const
{
	match_assert(THIS_FILE, 901, in_sequence_number);
	match_assert(THIS_FILE, 902, in_trailing_edge);
	match_assert(THIS_FILE, 903, in_window_size);
	match_assert(THIS_FILE, 904, out_sequence_number);
	match_assert(THIS_FILE, 905, out_trailing_edge);
	match_assert(THIS_FILE, 906, out_unretired_size);
	match_assert(THIS_FILE, 907, out_window_size);
	match_assert(THIS_FILE, 908, out_window_size_bytes);
	match_assert(THIS_FILE, 909, safe_sequence_range);
	match_assert(THIS_FILE, 910, safe_sequence_range_remaining);

	*in_sequence_number = 0;
	*in_trailing_edge = 0;
	*in_window_size = 0;
	*out_sequence_number = 0;
	*out_trailing_edge = 0;
	*out_unretired_size = 0;
	*out_window_size = 0;
	*out_window_size_bytes = 0;
	*safe_sequence_range = 0;
	*safe_sequence_range_remaining = 0;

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
			*safe_sequence_range = get_safe_sequence_range();
			*safe_sequence_range_remaining = get_safe_sequence_range_remaining();
		}

		*out_window_size_bytes = m_outgoing_window_size_bytes;
	}
}

void c_network_connection::get_connection_stats(
	long *packets_generated,
	long *packets_delivered,
	long *packets_lost,
	long *packets_acknowledged_after_lost) const
{
	match_assert(THIS_FILE, 955, packets_generated);
	match_assert(THIS_FILE, 956, packets_delivered);
	match_assert(THIS_FILE, 957, packets_lost);
	match_assert(THIS_FILE, 958, packets_acknowledged_after_lost);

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

unsigned long c_network_connection::get_last_acknowledgement_timestamp(
	long *latency,
	long *sequence_number) const
{
	unsigned long timestamp = 0;

	match_assert(THIS_FILE, 984, latency);
	match_assert(THIS_FILE, 985, sequence_number);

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

c_network_connection::s_connection_incoming_packet *c_network_connection::get_incoming_packet(
	long sequence_number)
{
	long storage_index = m_incoming_window.get_storage_index(sequence_number);
	s_connection_incoming_packet *packet = NULL;

	if (storage_index != NONE)
	{
		match_assert(THIS_FILE, 1011, storage_index>=0 && storage_index<k_network_connection_sliding_window_size);
		packet = &m_incoming_packet_storage[storage_index];
	}

	return packet;
}

c_network_connection::s_connection_outgoing_packet *c_network_connection::get_outgoing_packet(
	long sequence_number)
{
	long storage_index = m_outgoing_window.get_storage_index(sequence_number);
	s_connection_outgoing_packet *packet = NULL;

	if (storage_index != NONE)
	{
		match_assert(THIS_FILE, 1027, storage_index>=0 && storage_index<k_network_connection_sliding_window_size);
		packet = &m_outgoing_packet_storage[storage_index];
	}

	return packet;
}

long c_network_connection::handle_sequence_number(
	bool incoming_packet_is_sequenced,
	long incoming_sequence_identifier,
	long incoming_window_size,
	long *incoming_sequence_number)
{
	long read_result = _network_read_result_ok;

	if (!m_incoming_window.initialized())
	{
		m_incoming_window.reset(true, incoming_sequence_identifier - 1);
	}

	long sequence_identifier_range = get_sequence_range();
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

	long sequence_number = m_incoming_window.newest_sequence_number() + incoming_sequence_offset;

	match_assert(THIS_FILE, 1084, incoming_sequence_number);
	if (incoming_packet_is_sequenced)
	{
		*incoming_sequence_number = sequence_number;
	}
	else
	{
		*incoming_sequence_number = NONE;
	}

	m_incoming_window_fully_retired = incoming_window_size == 0;

	{
		long retired_sequence_number = sequence_number - incoming_window_size;
		m_highest_incoming_known_retired_sequence_number = MAX(retired_sequence_number, m_highest_incoming_known_retired_sequence_number);

		if (m_incoming_window.newest_sequence_number() <= retired_sequence_number)
		{
			m_incoming_window.reset(true, retired_sequence_number);
		}
		else if (m_incoming_window.trailing_edge() < retired_sequence_number)
		{
			while (m_incoming_window.trailing_edge() < retired_sequence_number)
			{
#ifdef DEBUG
				s_connection_incoming_packet *new_packet;
#endif
				long oldest_incoming_sequence_number = m_incoming_window.oldest_sequence_number();
#ifdef DEBUG
				new_packet = get_incoming_packet(oldest_incoming_sequence_number);
				match_assert(THIS_FILE, 1123, new_packet);
				memset(new_packet, 0xCD, sizeof(*new_packet));
#endif
				m_incoming_window.close(oldest_incoming_sequence_number);
			}
		}
	}

	if (sequence_number > m_incoming_window.trailing_edge())
	{
	}
	else if (sequence_number == m_incoming_window.trailing_edge() && !incoming_packet_is_sequenced)
	{
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"channel: connection '%s' received behind window (seq %c id %d size %d, current window #%d-#%d -> decoded #%d)",
			m_channel_name,
			incoming_packet_is_sequenced ? 'y' : 'n',
			incoming_sequence_identifier,
			incoming_window_size,
			m_incoming_window.newest_sequence_number(),
			m_incoming_window.trailing_edge(),
			sequence_number));
		read_result = _network_read_result_discard;
	}

	return read_result;
}

void c_network_connection::notify_packet_sent(
	long outgoing_packet_sequence_number,
	long packet_size_bytes)
{
	match_assert(THIS_FILE, 1166, outgoing_packet_sequence_number!=NONE);
	match_assert(THIS_FILE, 1167, packet_size_bytes>0);

	s_connection_outgoing_packet *packet = get_outgoing_packet(outgoing_packet_sequence_number);
	match_assert(THIS_FILE, 1173, packet!=NULL);
	match_assert(THIS_FILE, 1174, packet->flags==0);
	match_assert(THIS_FILE, 1175, packet->size_on_wire==0);

	packet->size_on_wire = packet_size_bytes;
	m_outgoing_window_size_bytes += packet_size_bytes;
}

void c_network_connection::notify_packet_received(
	long incoming_packet_sequence_number)
{
	if (incoming_packet_sequence_number != NONE)
	{
		match_assert(THIS_FILE, 1190, incoming_packet_sequence_number > m_incoming_window.trailing_edge());

		while (incoming_packet_sequence_number > m_incoming_window.newest_sequence_number())
		{
			m_incoming_window.open(m_incoming_window.newest_sequence_number() + 1);
			s_connection_incoming_packet *packet = get_incoming_packet(m_incoming_window.newest_sequence_number());
			match_assert(THIS_FILE, 1205, packet);
			memset(packet, 0, sizeof(*packet));
		}

		{
			s_connection_incoming_packet *packet = get_incoming_packet(incoming_packet_sequence_number);
			match_assert(THIS_FILE, 1213, packet);

			if (!TEST_BIT(packet->flags, _incoming_packet_received_bit))
			{
				SET_BIT(packet->flags, _incoming_packet_received_bit, true);
			}
		}
	}
}

long c_network_connection::handle_acknowledgements(
	long packet_sequence_number,
	long remote_sequence_identifier,
	long missing_packet_bitvector_size,
	unsigned long *missing_packet_bitvector,
	bool remote_acknowledge_fully_retired)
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

	m_outgoing_window_fully_retired = false;

	if (acknowledged_sequence_number <= m_outgoing_window.trailing_edge())
	{
		if (acknowledged_sequence_number < m_outgoing_window.trailing_edge() - g_network_configuration.delivery.connection.discard_ancient_reply_sequence_threshold)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"channel: connection '%s' discarding ancient packet #%d (ack #%d bvsize %d, window #%d size %d)",
				m_channel_name,
				packet_sequence_number,
				acknowledged_sequence_number,
				missing_packet_bitvector_size,
				m_outgoing_window.newest_sequence_number(),
				m_outgoing_window.current_size()));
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
			match_assert(THIS_FILE, 1302, current_packet);

			if (!TEST_BIT(current_packet->flags, _outgoing_packet_acknowledged_bit))
			{
				bool acknowledge = false;

				if (current_sequence_number == acknowledged_sequence_number)
				{
					acknowledge = true;
				}
				else
				{
					long index_in_bitvector = acknowledgement_base_sequence_number - current_sequence_number;
					match_assert(THIS_FILE, 1317, index_in_bitvector >= 0);

					if (index_in_bitvector < missing_packet_bitvector_size)
					{
						match_assert(THIS_FILE, 1321, missing_packet_bitvector);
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
					match_assert(THIS_FILE, 1364, !TEST_BIT(current_packet->flags, _outgoing_packet_acknowledged_bit));
					SET_BIT(current_packet->flags, _outgoing_packet_acknowledged_bit, true);

					long packet_event;
					if (TEST_BIT(current_packet->flags, _outgoing_packet_lost_bit))
					{
						packet_event = _network_packet_event_acknowledged_after_lost;
						m_total_packets_acknowledged_after_lost++;
					}
					else
					{
						packet_event = _network_packet_event_acknowledged;
					}

					current_packet->round_trip_msec = network_time_since(current_packet->send_timestamp);
					update_latency(
						current_sequence_number,
						packet_event,
						current_packet->send_timestamp,
						network_time_get(),
						current_packet->round_trip_msec);
				}
			}
		}
	}

	if (acknowledged_sequence_number == m_outgoing_window.newest_sequence_number() &&
		m_outgoing_retired_sequence_number == m_outgoing_window.newest_sequence_number() &&
		remote_acknowledge_fully_retired)
	{
		m_outgoing_window_fully_retired = true;
	}

	return read_result;
}

bool c_network_connection::retire_packet(
	long *packet_event,
	long *sequence_number,
	long *packet_size_bytes,
	long *round_trip_msec)
{
	long packet_sequence_number = m_outgoing_retired_sequence_number + 1;
	s_connection_outgoing_packet *packet = get_outgoing_packet(packet_sequence_number);
	bool retired_packet = false;

	if (packet != NULL)
	{
		match_assert(THIS_FILE, 1416, !TEST_BIT(packet->flags, _outgoing_packet_retired_bit));
		match_assert(THIS_FILE, 1417, !TEST_BIT(packet->flags, _outgoing_packet_delivered_bit));
		match_assert(THIS_FILE, 1418, !TEST_BIT(packet->flags, _outgoing_packet_lost_bit));

		if (TEST_BIT(packet->flags, _outgoing_packet_acknowledged_bit))
		{
			if (TEST_BIT(packet->flags, _outgoing_packet_generated_acknowledgement_event_bit))
			{
				*packet_event = _network_packet_event_retired;
			}
			else
			{
				*packet_event = _network_packet_event_retired_acknowledged;
			}

			*sequence_number = packet_sequence_number;
			*packet_size_bytes = packet->size_on_wire;
			*round_trip_msec = packet->round_trip_msec;
			SET_BIT(packet->flags, _outgoing_packet_delivered_bit, true);
			m_total_packets_delivered++;
		}
		else
		{
			long time_since_send = network_time_since(packet->send_timestamp);
			bool timed_out = false;

			if (time_since_send >= m_current_timeout_msec + m_current_timeout_backoff_msec)
			{
				timed_out = true;
			}
			else if (m_highest_outgoing_acknowledged_sequence_number - packet_sequence_number >= g_network_configuration.delivery.connection.packet_skipped_outoforder_threshold)
			{
				timed_out = true;
			}

			if (timed_out)
			{
				packet->round_trip_msec = time_since_send;
				*packet_event = _network_packet_event_lost;
				*sequence_number = packet_sequence_number;
				*packet_size_bytes = packet->size_on_wire;
				*round_trip_msec = packet->round_trip_msec;
				SET_BIT(packet->flags, _outgoing_packet_lost_bit, true);
				m_total_packets_lost++;
				update_latency(
					packet_sequence_number,
					_network_packet_event_lost,
					packet->send_timestamp,
					network_time_get(),
					packet->round_trip_msec);
			}
		}

		if (TEST_BIT(packet->flags, _outgoing_packet_delivered_bit) || TEST_BIT(packet->flags, _outgoing_packet_lost_bit))
		{
			retired_packet = true;
			SET_BIT(packet->flags, _outgoing_packet_retired_bit, true);
			m_outgoing_retired_sequence_number = packet_sequence_number;
			match_assert(THIS_FILE, 1488, m_outgoing_window_size_bytes>=packet->size_on_wire);
			m_outgoing_window_size_bytes -= packet->size_on_wire;
			match_assert(THIS_FILE, 1492, *packet_event!=_network_packet_event_none);
			match_assert(THIS_FILE, 1493, *sequence_number!=NONE);
			match_assert(THIS_FILE, 1494, *round_trip_msec>=0);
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
			match_assert(THIS_FILE, 1511, packet_record);

			if (TEST_BIT(packet_record->flags, _incoming_packet_received_bit))
			{
#ifdef DEBUG
				memset(packet_record, 0xCD, sizeof(*packet_record));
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

bool c_network_connection::remove_retired_packet(
	bool window_critical,
	long *packet_event,
	long *sequence_number)
{
	bool remove_packet = false;

	match_assert(THIS_FILE, 1547, packet_event);
	match_assert(THIS_FILE, 1548, sequence_number);

	*packet_event = _network_packet_event_none;

	if (!m_outgoing_window.empty())
	{
		long packet_sequence_number = m_outgoing_window.oldest_sequence_number();

		if (packet_sequence_number <= m_outgoing_retired_sequence_number)
		{
			s_connection_outgoing_packet *packet = get_outgoing_packet(packet_sequence_number);
			match_assert(THIS_FILE, 1559, packet);
			match_assert(THIS_FILE, 1560, TEST_BIT(packet->flags, _outgoing_packet_retired_bit));

			if (TEST_BIT(packet->flags, _outgoing_packet_delivered_bit))
			{
				remove_packet = true;
			}
			else if (TEST_BIT(packet->flags, _outgoing_packet_lost_bit))
			{
				if (window_critical)
				{
					remove_packet = true;
				}
				else if (TEST_BIT(packet->flags, _outgoing_packet_acknowledged_bit))
				{
					remove_packet = true;
				}
				else
				{
					if (network_time_since(packet->send_timestamp) >= m_current_timeout_msec + g_network_configuration.delivery.connection.retain_lost_packets_msec)
					{
						remove_packet = true;
					}
				}
			}
			else
			{
				match_unreachable(THIS_FILE, 1593);
			}

			if (remove_packet)
			{
				*packet_event = _network_packet_event_discarded;
				*sequence_number = packet_sequence_number;
#ifdef DEBUG
				memset(packet, 0xCD, sizeof(*packet));
#endif
				m_outgoing_window.close(packet_sequence_number);
			}
		}
	}

	return remove_packet;
}

void c_network_connection::update_latency(
	long sequence_number,
	long packet_event,
	unsigned long send_timestamp,
	unsigned long receive_timestamp,
	long latency_msec)
{
#ifdef DEBUG
	s_connection_outgoing_packet *acknowledged_packet = get_outgoing_packet(sequence_number);
	match_assert(THIS_FILE, 1629, acknowledged_packet);
#endif
	match_assert(THIS_FILE, 1633, latency_msec>=0);
	match_assert(THIS_FILE, 1634, latency_msec==network_time_difference_msec(send_timestamp, receive_timestamp));

	if (packet_event == _network_packet_event_retired_acknowledged ||
		packet_event == _network_packet_event_acknowledged ||
		packet_event == _network_packet_event_acknowledged_after_lost)
	{
		m_latency_instantaneous_msec = latency_msec;
		m_last_acknowledgement_timestamp = receive_timestamp;
		m_last_acknowledged_sequence_number = sequence_number;
		m_highest_outgoing_acknowledged_sequence_number = MAX(sequence_number, m_highest_outgoing_acknowledged_sequence_number);
		m_latency_minimum_msec = MIN(m_latency_minimum_msec, latency_msec);

		long latency_difference_msec = latency_msec - m_latency_average_msec;
		m_latency_average_msec += latency_difference_msec >> g_network_configuration.delivery.connection.latency_average_gain_bits;
		m_latency_deviation_msec += (abs(latency_difference_msec) - m_latency_deviation_msec) >> g_network_configuration.delivery.connection.latency_deviation_gain_bits;

		long deviation_allowance = g_network_configuration.delivery.connection.timeout_deviations * m_latency_deviation_msec;
		deviation_allowance = MAX(deviation_allowance, g_network_configuration.delivery.connection.timeout_minimum_tolerance_msec);
		m_current_timeout_msec = m_latency_average_msec + deviation_allowance;
		m_current_timeout_msec = MAX(m_current_timeout_msec, g_network_configuration.delivery.connection.timeout_minimum_msec);

		m_current_timeout_backoff_msec -= g_network_configuration.delivery.connection.backoff_decrement_msec;
		m_current_timeout_backoff_msec = MAX(m_current_timeout_backoff_msec, 0);
	}
	else if (packet_event == _network_packet_event_lost)
	{
		m_current_timeout_backoff_msec += g_network_configuration.delivery.connection.backoff_increment_msec;
		m_current_timeout_backoff_msec = MIN(m_current_timeout_backoff_msec, g_network_configuration.delivery.connection.backoff_max_msec);
	}
}

char const *c_network_connection::get_packet_event_string(
	long packet_event)
{
	char const *event_string = "<unknown>";

	switch (packet_event)
	{
	case _network_packet_event_none:
		event_string = "none";
		break;
	case _network_packet_event_retired_acknowledged:
		event_string = "retired-ack";
		break;
	case _network_packet_event_retired:
		event_string = "retired";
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
