/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/online/voice_observer.h"
#include "networking/online/voice_queue.h"
#include "networking/online/voice_routing.h"
#include "networking/online/voice_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\voice_queue.cpp"

/* the flags of a peer voice stream */
enum
{
	_peer_voice_stream_for_repeater_bit = 0
};

/* ---------- types */

#pragma pack(push, 1)
struct s_repeated_voice_packet_header
{
	byte flags;
	word destination_peer_mask;
};
#pragma pack(pop)

struct s_player_voice_stream_header
{
	byte player_index;
	byte packet_count;
};

struct s_peer_voice_stream_header
{
	byte flags;
	byte player_stream_count;
};

/* ---------- public code */

c_player_voice_queue::c_player_voice_queue()
{
	m_initialized = false;
}

void c_player_voice_queue::initialize(long player_index)
{
	match_assert(THIS_FILE, 48, !m_initialized);
	match_assert(THIS_FILE, 49, voice_player_index_valid(player_index));

	m_player_index = player_index;
	m_initialized = true;
	clear_voice_packet_queue();
}

void c_player_voice_queue::dispose()
{
	if (m_initialized)
	{
		m_initialized = false;
	}
}

void c_player_voice_queue::clear_voice_packet_queue()
{
	match_assert(THIS_FILE, 74, m_initialized);

	m_packet_count = 0;
	m_pending_peer_mask = 0;
	csmemset(m_packets, 0, sizeof(m_packets));
	csmemset(m_peer_packet_queue_count, 0, sizeof(m_peer_packet_queue_count));
}

void c_player_voice_queue::add_packet(
	void const *data,
	long size,
	s_voice_route const *voice_route,
	s_voice_packet_header const *voice_packet_header)
{
	match_assert(THIS_FILE, 90, data);
	match_assert(THIS_FILE, 91, size == k_voice_packet_size);
	match_assert(THIS_FILE, 92, voice_route);
	match_assert(THIS_FILE, 93, voice_packet_header);

	if (m_initialized)
	{
		long local_peer_index = voice_get_local_peer_index();
		if (local_peer_index != NONE)
		{
			match_assert(THIS_FILE, 102, !TEST_BIT(voice_route->routed_peer_mask, local_peer_index));
			match_assert(THIS_FILE, 103, !TEST_BIT(voice_route->repeater_peer_mask, local_peer_index));
		}

		s_queued_voice_packet *packet = NULL;
		if (m_packet_count + 1 >= k_maximum_voice_packets_per_player)
		{
			clear_voice_packet_queue();
		}

		packet = &m_packets[m_packet_count];
		packet->pending_peer_mask = voice_route->routed_peer_mask;

		for (long peer_index = 0; peer_index < k_maximum_voice_peers; peer_index++)
		{
			if (TEST_BIT(voice_route->routed_peer_mask, peer_index))
			{
				m_peer_packet_queue_count[peer_index]++;
			}
		}

		packet->voice_route = *voice_route;
		packet->header = *voice_packet_header;
		csmemcpy(packet->data, data, size);
		m_pending_peer_mask |= voice_route->routed_peer_mask;
		m_packet_count++;
	}
}

bool c_player_voice_queue::has_packets_to_transmit(long destination_peer_index)
{
	bool result = false;

	match_assert(THIS_FILE, 155, voice_peer_index_valid(destination_peer_index));

	if (m_initialized)
	{
		result = TEST_BIT(m_pending_peer_mask, destination_peer_index);
	}

	return result;
}

long c_player_voice_queue::get_peer_packet_count(long destination_peer_index)
{
	long result = 0;

	match_assert(THIS_FILE, 169, voice_peer_index_valid(destination_peer_index));

	if (m_initialized)
	{
		result = m_peer_packet_queue_count[destination_peer_index];
	}

	return result;
}

long c_player_voice_queue::get_player_voice_stream_size(long destination_peer_index, bool for_repeater)
{
	long result = 0;

	match_assert(THIS_FILE, 185, voice_peer_index_valid(destination_peer_index));

	if (m_initialized)
	{
		long peer_packet_count = get_peer_packet_count(destination_peer_index);
		long voice_packet_size = for_repeater ?
			sizeof(s_repeated_voice_packet_header) + k_voice_packet_size :
			sizeof(s_voice_packet_header) + k_voice_packet_size;
		result = peer_packet_count * voice_packet_size + sizeof(s_player_voice_stream_header);
	}

	return result;
}

long c_player_voice_queue::encode_player_voice_stream(
	s_player_voice_stream_header *player_voice_stream_header,
	byte *data,
	long available_space,
	long destination_peer_index,
	bool for_repeater)
{
	long bytes_written = 0;

	match_assert(THIS_FILE, 207, player_voice_stream_header);
	match_assert(THIS_FILE, 208, data);
	match_assert(THIS_FILE, 209, available_space > 0);

	if (m_initialized)
	{
		if (!has_packets_to_transmit(destination_peer_index))
		{
			NETWORK_EVENT(_network_event_level_warning, ("voice:player_voice_queue: attempting to write to player voice stream when we have nothing to transmit"));
			bytes_written = NONE;
		}
		else if (!voice_peer_index_valid(destination_peer_index))
		{
			NETWORK_EVENT(_network_event_level_warning, ("voice:player_voice_queue: bad peer index in write to packet data %d", destination_peer_index));
			bytes_written = NONE;
		}
		else
		{
			word remaining_packets_mask = (word)(FLAG(m_packet_count) - 1);
			long voice_packet_size = 0;
			long voice_packets_added_to_player_stream = 0;

			match_assert(THIS_FILE, 233, m_peer_packet_queue_count[destination_peer_index] > 0);

			available_space -= sizeof(s_player_voice_stream_header);
			if (for_repeater)
			{
				voice_packet_size = sizeof(s_repeated_voice_packet_header) + k_voice_packet_size;
			}
			else
			{
				voice_packet_size = sizeof(s_voice_packet_header) + k_voice_packet_size;
			}

			if (available_space < voice_packet_size)
			{
				NETWORK_EVENT(_network_event_level_warning, ("voice:voice_queue: no space for 1 player voice packet!"));
			}
			else
			{
				for (long packet_index = 0; packet_index < m_packet_count; packet_index++)
				{
					s_queued_voice_packet *packet = &m_packets[packet_index];
					if (TEST_BIT(packet->pending_peer_mask, destination_peer_index))
					{
						if (available_space >= voice_packet_size)
						{
							if (for_repeater)
							{
								s_repeated_voice_packet_header *repeated_voice_packet_header = (s_repeated_voice_packet_header *)data;
								repeated_voice_packet_header->flags = packet->header.flags;
								repeated_voice_packet_header->destination_peer_mask = packet->voice_route.repeater_peer_mask;
								if (!repeated_voice_packet_header->destination_peer_mask)
								{
									SET_BIT(repeated_voice_packet_header->destination_peer_mask, destination_peer_index, true);
								}
								data += sizeof(s_repeated_voice_packet_header);
							}
							else
							{
								s_voice_packet_header *voice_packet_header = (s_voice_packet_header *)data;
								voice_packet_header->flags = packet->header.flags;
								data += sizeof(s_voice_packet_header);
							}

							csmemcpy(data, packet->data, k_voice_packet_size);
							data += k_voice_packet_size;

							SET_BIT(packet->pending_peer_mask, destination_peer_index, false);
							m_peer_packet_queue_count[destination_peer_index]--;
							if (!packet->pending_peer_mask)
							{
								SET_BIT(remaining_packets_mask, packet_index, false);
							}

							voice_packets_added_to_player_stream++;
							available_space -= voice_packet_size;
						}
						else
						{
							NETWORK_EVENT(_network_event_level_verbose, (
								"voice:voice_queue: ran out of room encoding player stream %d->%d [avail. %d req. %d]",
								m_player_index,
								destination_peer_index,
								available_space,
								voice_packet_size));
							break;
						}
					}
				}

				bytes_written = voice_packets_added_to_player_stream * voice_packet_size + sizeof(s_player_voice_stream_header);
				match_assert(THIS_FILE, 327, IN_RANGE(voice_packets_added_to_player_stream, 1, k_maximum_voice_packets_per_player-1));

				player_voice_stream_header->packet_count = (byte)voice_packets_added_to_player_stream;
				player_voice_stream_header->player_index = (byte)m_player_index;

				if (remaining_packets_mask != (FLAG(m_packet_count) - 1))
				{
					compact_voice_packet_queue(remaining_packets_mask);
				}

				rebuild_pending_peer_mask();
			}
		}
	}

	return bytes_written;
}

long c_player_voice_queue::decode_player_voice_stream(
	s_player_voice_stream_header const *player_voice_stream_header,
	long available_space,
	bool for_repeater)
{
	long bytes_read = 0;

	match_assert(THIS_FILE, 355, m_initialized);
	match_assert(THIS_FILE, 356, player_voice_stream_header);

	if (!IN_RANGE(player_voice_stream_header->packet_count, 1, k_maximum_voice_packets_per_player))
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"voice:voice_queue: player stream has bad packet count %d",
			player_voice_stream_header->packet_count));
		bytes_read = NONE;
	}
	else
	{
		long voice_packet_size = 0;
		byte const *data = (byte const *)(player_voice_stream_header + 1);
		available_space -= sizeof(s_player_voice_stream_header);
		bytes_read += sizeof(s_player_voice_stream_header);

		if (for_repeater)
		{
			voice_packet_size = sizeof(s_repeated_voice_packet_header) + k_voice_packet_size;
		}
		else
		{
			voice_packet_size = sizeof(s_voice_packet_header) + k_voice_packet_size;
		}

		for (long packet_index = 0; packet_index < player_voice_stream_header->packet_count; packet_index++)
		{
			if (available_space >= voice_packet_size)
			{
				if (for_repeater)
				{
					long local_peer_index = voice_get_local_peer_index();
					if (local_peer_index == NONE)
					{
						NETWORK_EVENT(_network_event_level_error, ("voice:player_queue: unable to get local peer index in player decode voice stream"));
						bytes_read = NONE;
						break;
					}

					s_repeated_voice_packet_header const *repeated_voice_packet_header = (s_repeated_voice_packet_header const *)data;
					if (repeated_voice_packet_header->flags >= k_voice_packet_header_flag_count)
					{
						NETWORK_EVENT(_network_event_level_warning, (
							"voice:player_queue: bad flags for repeated_voice_packet_header %d",
							repeated_voice_packet_header->flags));
						bytes_read = NONE;
						break;
					}

					word destination_peer_mask = repeated_voice_packet_header->destination_peer_mask;
					if (!destination_peer_mask)
					{
						NETWORK_EVENT(_network_event_level_error, ("voice:voice_queue: repeater got a packet with a destination_peer_mask of 0"));
						bytes_read = NONE;
						break;
					}

					byte const *packet = (byte const *)(repeated_voice_packet_header + 1);
					if (TEST_BIT(destination_peer_mask, local_peer_index))
					{
						if (voice_remote_player_has_voice(m_player_index))
						{
							g_voice_observer.set_local_listeners_to_incoming_remote_player_voice(
								m_player_index,
								(e_voice_packet_header_flag)repeated_voice_packet_header->flags);
							voice_queue_received_packet(m_player_index, (void *)packet, k_voice_packet_size);
						}
						SET_BIT(destination_peer_mask, local_peer_index, false);
					}

					if (destination_peer_mask)
					{
						s_voice_route voice_route = { 0 };
						g_voice_routing.get_voice_route_by_peer_mask(destination_peer_mask, &voice_route);
						match_assert(THIS_FILE, 453, !voice_route.repeater_peer_mask);
						if (voice_route.routed_peer_mask != destination_peer_mask)
						{
						}
						add_packet(
							packet,
							k_voice_packet_size,
							&voice_route,
							(s_voice_packet_header const *)repeated_voice_packet_header);
					}
				}
				else
				{
					byte const *packet;
					s_voice_packet_header const *voice_packet_header = (s_voice_packet_header const *)data;
					if (voice_packet_header->flags >= k_voice_packet_header_flag_count)
					{
						NETWORK_EVENT(_network_event_level_warning, (
							"voice:voice_queue: invalid voice packet header flag %i",
							voice_packet_header->flags));
						bytes_read = NONE;
						break;
					}

					packet = (byte const *)(voice_packet_header + 1);
					if (voice_remote_player_has_voice(m_player_index))
					{
						g_voice_observer.set_local_listeners_to_incoming_remote_player_voice(
							m_player_index,
							(e_voice_packet_header_flag)voice_packet_header->flags);
						voice_queue_received_packet(m_player_index, (void *)packet, k_voice_packet_size);
					}
				}

				available_space -= voice_packet_size;
				bytes_read += voice_packet_size;
				data += voice_packet_size;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"voice:player_queue: ran out of space decoding a player voice stream %d",
					available_space));
				bytes_read = NONE;
				break;
			}
		}
	}

	return bytes_read;
}

void c_player_voice_queue::diagnostics(char *buffer, long size)
{
	if (m_initialized)
	{
		c_static_string<32> string;
		string.print("%i : %i|n", m_player_index, m_packet_count);
		csstrnzcat(buffer, string.get_string(), size);
	}
}

void c_player_voice_queue::compact_voice_packet_queue(word remaining_packets_mask)
{
	long open_packet_index = 0;

	match_assert(THIS_FILE, 541, m_initialized);

	for (long packet_index = 0; packet_index < m_packet_count; packet_index++)
	{
		match_assert(THIS_FILE, 551, open_packet_index <= packet_index);

		if (TEST_BIT(remaining_packets_mask, packet_index))
		{
			if (packet_index != open_packet_index)
			{
				m_packets[open_packet_index] = m_packets[packet_index];
			}
			open_packet_index++;
		}
	}

	match_assert(THIS_FILE, 566, m_packet_count != open_packet_index);

	m_packet_count = open_packet_index;
}

void c_player_voice_queue::rebuild_pending_peer_mask()
{
	match_assert(THIS_FILE, 576, m_initialized);

	m_pending_peer_mask = 0;
	for (long packet_index = 0; packet_index < m_packet_count; packet_index++)
	{
		m_pending_peer_mask |= m_packets[packet_index].pending_peer_mask;
	}
}

c_voice_queue::c_voice_queue()
{
	m_initialized = false;
}

void c_voice_queue::initialize()
{
	match_assert(THIS_FILE, 601, !m_initialized);

	for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
	{
		m_player_voice_queues[player_index].initialize(player_index);
	}

	m_initialized = true;
}

void c_voice_queue::dispose()
{
	if (m_initialized)
	{
		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			m_player_voice_queues[player_index].dispose();
		}

		m_initialized = false;
	}
}

void c_voice_queue::clear()
{
	if (m_initialized)
	{
		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			m_player_voice_queues[player_index].clear_voice_packet_queue();
		}
	}
}

void c_voice_queue::add_packet(
	long source_player_index,
	void const *data,
	long size,
	s_voice_route const *voice_route,
	s_voice_packet_header const *voice_packet_header)
{
	match_assert(THIS_FILE, 654, voice_player_index_valid(source_player_index));
	match_assert(THIS_FILE, 655, data);
	match_assert(THIS_FILE, 656, voice_route);
	match_assert(THIS_FILE, 657, voice_packet_header);

	if (m_initialized)
	{
		if (size != k_voice_packet_size)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"voice:voice_queue: attempting to queue a packet with an invalid size %d!=%d",
				size,
				k_voice_packet_size));
		}
		else
		{
			m_player_voice_queues[source_player_index].add_packet(data, size, voice_route, voice_packet_header);
		}
	}
}

bool c_voice_queue::has_packets_to_transmit(long destination_peer_index)
{
	bool result = false;

	match_assert(THIS_FILE, 681, voice_peer_index_valid(destination_peer_index));

	if (m_initialized)
	{
		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			result = m_player_voice_queues[player_index].has_packets_to_transmit(destination_peer_index);
			if (result)
			{
				break;
			}
		}
	}

	return result;
}

long c_voice_queue::get_peer_voice_stream_size(long destination_peer_index)
{
	long result = 0;

	match_assert(THIS_FILE, 706, voice_peer_index_valid(destination_peer_index));

	if (m_initialized && has_packets_to_transmit(destination_peer_index))
	{
		bool for_repeater = voice_get_repeater_peer_index() == destination_peer_index;
		result = sizeof(s_peer_voice_stream_header);

		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			if (m_player_voice_queues[player_index].has_packets_to_transmit(destination_peer_index))
			{
				result += m_player_voice_queues[player_index].get_player_voice_stream_size(destination_peer_index, for_repeater);
			}
		}
	}

	return result;
}

long c_voice_queue::encode_peer_voice_stream(long destination_peer_index, byte *data, long available_space)
{
	long peer_stream_size = 0;
	long starting_available_space = available_space;

	match_assert(THIS_FILE, 737, IN_RANGE(destination_peer_index, 0, k_network_maximum_machines_per_session-1));
	match_assert(THIS_FILE, 738, data);
	match_assert(THIS_FILE, 739, available_space > 0);

	if (m_initialized)
	{
		if (!has_packets_to_transmit(destination_peer_index))
		{
			NETWORK_EVENT(_network_event_level_warning, ("voice:voice_queue: attepting to build a peer voice stream with no packets to transmit?"));
		}
		else if (available_space < (long)(sizeof(s_peer_voice_stream_header) + sizeof(s_player_voice_stream_header) + sizeof(s_voice_packet_header) + k_voice_packet_size))
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"voice:voice_queue: attempting to create a peer voice stream with insufficient space: %d",
				available_space));
		}
		else
		{
			long queued_peer_voice_packets = get_queued_voice_packet_count(destination_peer_index);
			long voice_player_streams = 0;
			bool for_repeater = voice_get_repeater_peer_index() == destination_peer_index;
			s_peer_voice_stream_header *peer_voice_stream_header = (s_peer_voice_stream_header *)data;
			s_player_voice_stream_header *current_player_voice_stream_header = NULL;
			long expected_peer_stream_size = get_peer_voice_stream_size(destination_peer_index);

			match_assert(THIS_FILE, 764, queued_peer_voice_packets > 0);

			available_space -= sizeof(s_peer_voice_stream_header);
			SET_BIT(peer_voice_stream_header->flags, _peer_voice_stream_for_repeater_bit, for_repeater);
			data += sizeof(s_peer_voice_stream_header);
			current_player_voice_stream_header = (s_player_voice_stream_header *)data;

			for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
			{
				if (m_player_voice_queues[player_index].has_packets_to_transmit(destination_peer_index) &&
					available_space > 0)
				{
					long player_stream_size = 0;
					data += sizeof(s_player_voice_stream_header);
					player_stream_size = m_player_voice_queues[player_index].encode_player_voice_stream(
						current_player_voice_stream_header,
						data,
						available_space,
						destination_peer_index,
						for_repeater);
					if (player_stream_size > 0)
					{
						voice_player_streams++;
						available_space -= player_stream_size;
						data += player_stream_size - sizeof(s_player_voice_stream_header);
						current_player_voice_stream_header = (s_player_voice_stream_header *)data;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, (
							"voice:voice_queue: error encoding player voice stream (%d)",
							available_space));
						break;
					}
				}
			}

			if (voice_player_streams > 0)
			{
				peer_voice_stream_header->player_stream_count = (byte)voice_player_streams;
				peer_stream_size = starting_available_space - available_space;
				match_assert(THIS_FILE, 834, peer_stream_size > 0);

				if (expected_peer_stream_size < available_space && expected_peer_stream_size != peer_stream_size)
				{
					NETWORK_EVENT(_network_event_level_error, (
						"voice:voice_queue: peer voice stream size mismatch! [%d!=%d]",
						expected_peer_stream_size,
						peer_stream_size));
				}
			}
			else
			{
				peer_voice_stream_header->player_stream_count = 0;
				peer_stream_size = 0;
			}
		}
	}

	return peer_stream_size;
}

void c_voice_queue::decode_peer_voice_stream(byte const *data, long available_space)
{
	match_assert(THIS_FILE, 865, data);

	if (m_initialized)
	{
		s_peer_voice_stream_header const *peer_voice_stream_header = (s_peer_voice_stream_header const *)data;
		bool for_repeater = TEST_BIT(peer_voice_stream_header->flags, _peer_voice_stream_for_repeater_bit);
		available_space -= sizeof(s_peer_voice_stream_header);

		if (for_repeater && !voice_local_machine_is_voice_repeater())
		{
			NETWORK_EVENT(_network_event_level_status, ("voice:voice_queue: recv. peer stream for a repeater, and we are not a repeater"));
		}
		else if (!IN_RANGE(peer_voice_stream_header->player_stream_count, 1, k_maximum_voice_players - 1))
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"voice:voice_queue: peer stream has bad player stream count %d",
				peer_voice_stream_header->player_stream_count));
		}
		else
		{
			s_player_voice_stream_header const *player_voice_stream_header = (s_player_voice_stream_header const *)(data + sizeof(s_peer_voice_stream_header));

			for (long player_stream_index = 0; player_stream_index < peer_voice_stream_header->player_stream_count; player_stream_index++)
			{
				if (!voice_player_index_valid(player_voice_stream_header->player_index))
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"voice:voice_queue: player stream has bad player index %d, cannot decode",
						player_voice_stream_header->player_index));
					break;
				}

				if (!IN_RANGE(player_voice_stream_header->packet_count, 1, k_maximum_voice_packets_per_player - 1))
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"voice:voice_queue: player stream has bad packet count %d %d, cannot decode",
						player_voice_stream_header->player_index,
						player_voice_stream_header->packet_count));
				}
				else
				{
					long player_stream_size = m_player_voice_queues[player_voice_stream_header->player_index].decode_player_voice_stream(
						player_voice_stream_header,
						available_space,
						for_repeater);
					if (player_stream_size > 0)
					{
						available_space -= player_stream_size;
						player_voice_stream_header = (s_player_voice_stream_header const *)((byte const *)player_voice_stream_header + player_stream_size);
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, (
							"voice:voice_queue: failed to decode a player stream %d %d",
							player_voice_stream_header->player_index,
							player_voice_stream_header->packet_count));
						break;
					}
				}
			}
		}
	}
}

void c_voice_queue::diagnostics(char *buffer, long size)
{
	if (m_initialized)
	{
		csstrnzcat(buffer, "|n", size);
		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			m_player_voice_queues[player_index].diagnostics(buffer, size);
		}
	}
}

long c_voice_queue::get_queued_voice_packet_count(long destination_peer_index)
{
	long result = 0;

	match_assert(THIS_FILE, 955, m_initialized);

	for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
	{
		result += m_player_voice_queues[player_index].get_peer_packet_count(destination_peer_index);
	}

	return result;
}
