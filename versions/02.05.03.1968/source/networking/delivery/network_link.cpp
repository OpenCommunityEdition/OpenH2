/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_link.h"
#include "networking/network_constants.h"
#include "networking/network_globals.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_endpoint_winsock.h"

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\networking\\delivery\\network_link.cpp"

/* ---------- public code */

bool c_network_link::initialize_link()
{
	bool success = true;

	match_assert(THIS_FILE, 23, transport_get_packet_overhead(_transport_type_udp)+k_network_link_maximum_game_data_size <= k_network_link_maximum_encoded_packet_size);
	match_assert(THIS_FILE, 24, transport_get_packet_overhead(_transport_type_vdp)+k_network_link_maximum_game_data_size+k_network_link_maximum_voice_data_size <= k_network_link_maximum_encoded_packet_size);

	success = success && create_endpoint(_transport_type_vdp, k_network_port_channel, false, &m_endpoints[_network_packet_mode_channel]);
	success = success && create_endpoint(_transport_type_udp, k_network_port_out_of_band, true, &m_endpoints[_network_packet_mode_out_of_band]);
	success = success && create_endpoint(_transport_type_vdp, k_network_port_loopback_client, false, &m_endpoints[_network_packet_mode_loopback_client]);
	success = success && create_endpoint(_transport_type_vdp, k_network_port_loopback_server, false, &m_endpoints[_network_packet_mode_loopback_server]);

	if (success)
	{
		m_initialized = true;
	}
	else
	{
		destroy_link();
	}

	return success;
}

bool c_network_link::create_endpoint(long endpoint_type, long port, bool broadcast, transport_endpoint **out_endpoint)
{
	transport_endpoint *endpoint = transport_endpoint_create((short)endpoint_type);
	bool success = true;

	if (endpoint != NULL)
	{
		transport_address listen_address;
		transport_get_listen_address(&listen_address, (unsigned short)port);

		success = success && transport_endpoint_bind(endpoint, &listen_address);
		success = success && transport_endpoint_set_blocking(endpoint, false);

		if (broadcast)
		{
			success = success && transport_endpoint_set_option_value(endpoint, _transport_endpoint_option_broadcast, 1);
		}

		if (success)
		{
			*out_endpoint = endpoint;
		}
		else
		{
			error(_error_silent, "### NET c_network_link::create_endpoint - unable to setup endpoint!");
			transport_endpoint_delete(endpoint);
		}
	}
	else
	{
		error(_error_silent, "### NET c_network_link::create_endpoint - unable to create endpoint!");
		success = false;
	}

	return success;
}

void c_network_link::attach_out_of_band(c_network_out_of_band_consumer *consumer)
{
	match_assert(THIS_FILE, 95, m_initialized);
	m_out_of_band_consumer = consumer;
}

void c_network_link::destroy_link()
{
	for (long i = 0; i < m_channel_count; i++)
	{
		c_network_channel *channel = network_channel_get(m_channels[i].channel_index);
		channel->close(_network_channel_reason_link_destroyed);
	}
	m_channel_count = 0;

	for (long packet_mode = 0; packet_mode < k_network_packet_mode_count; packet_mode++)
	{
		if (m_endpoints[packet_mode] != NULL)
		{
			transport_endpoint_delete(m_endpoints[packet_mode]);
			m_endpoints[packet_mode] = NULL;
		}
	}

	m_out_of_band_consumer = NULL;
	m_initialized = false;
}

bool c_network_link::physical_link_available() const
{
	return transport_network_available();
}

bool c_network_link::packet_has_voice(long packet_mode) const
{
	return packet_mode != _network_packet_mode_out_of_band;
}

void c_network_link::set_simulation_parameters(s_network_simulation_parameters const *parameters)
{
	bool simulation_was_enabled = m_simulation_parameters.enabled;

	match_assert(THIS_FILE, 159, parameters);

	m_simulation_parameters = *parameters;

	if (m_simulation_parameters.enabled != simulation_was_enabled)
	{
		c_network_simulation_queue::reset_simulation_state(&m_simulation_parameters, &m_simulation_state, network_time_get());

		if (!m_simulation_parameters.enabled)
		{
			long packet_mode;
			transport_address address;
			long data_length;
			byte data_buffer[k_network_link_maximum_encoded_packet_size];

			while (m_outgoing_queue.dequeue_packet(0, true, &packet_mode, &address, &data_length, data_buffer, sizeof(data_buffer)))
			{
				send_data_immediate(packet_mode, &address, data_length, data_buffer);
			}

			while (m_incoming_queue.dequeue_packet(0, true, &packet_mode, &address, &data_length, data_buffer, sizeof(data_buffer)))
			{
				s_link_packet packet;
				csmemset(&packet, 0, sizeof(packet));
				packet.packet_mode = packet_mode;
				packet.address = address;

				if (decode_packet(data_length, data_buffer, &packet))
				{
					process_packet_internal(&packet);
				}
			}
		}
	}
}

void c_network_link::get_simulation_parameters(s_network_simulation_parameters *parameters) const
{
	match_assert(THIS_FILE, 206, parameters);
	*parameters = m_simulation_parameters;
}

void c_network_link::get_simulation_state(s_network_simulation_state *state) const
{
	match_assert(THIS_FILE, 215, state);
	*state = m_simulation_state;
}

char const *c_network_link::get_packet_mode_string(long packet_mode)
{
	char const *mode_string = "<unknown>";

	switch (packet_mode)
	{
	case _network_packet_mode_channel:
		mode_string = "channel";
		break;
	case _network_packet_mode_loopback_client:
		mode_string = "loopback-client";
		break;
	case _network_packet_mode_loopback_server:
		mode_string = "loopback-server";
		break;
	case _network_packet_mode_out_of_band:
		mode_string = "out-of-band";
		break;
	}

	return mode_string;
}

void c_network_link::get_link_status(unsigned __int64 *packets_transmitted, real *packets_transmitted_per_second, real *bytes_transmitted_per_second, unsigned __int64 *packets_received, real *packets_received_per_second, real *bytes_received_per_second, real *current_upstream_bits_per_second, real *current_downstream_bits_per_second)
{
	match_assert(THIS_FILE, 262, packets_transmitted);
	match_assert(THIS_FILE, 263, packets_transmitted_per_second);
	match_assert(THIS_FILE, 264, bytes_transmitted_per_second);
	match_assert(THIS_FILE, 265, packets_received);
	match_assert(THIS_FILE, 266, packets_received_per_second);
	match_assert(THIS_FILE, 267, bytes_received_per_second);
	match_assert(THIS_FILE, 268, current_upstream_bits_per_second);
	match_assert(THIS_FILE, 269, current_downstream_bits_per_second);

	*packets_transmitted = m_packets_transmitted.total_events();
	*packets_transmitted_per_second = m_packets_transmitted.average_events_per_second();
	*bytes_transmitted_per_second = m_packets_transmitted.average_values_per_second();
	*packets_received = m_packets_received.total_events();
	*packets_received_per_second = m_packets_received.average_events_per_second();
	*bytes_received_per_second = m_packets_received.average_values_per_second();
	*current_upstream_bits_per_second = m_upstream_bandwidth.average_values_per_second() * 8.0f;
	*current_downstream_bits_per_second = m_downstream_bandwidth.average_values_per_second() * 8.0f;
}

bool c_network_link::add_channel(long channel_index, transport_address const *address)
{
	c_network_channel *channel = network_channel_get(channel_index);
	bool success = false;
	long matched_channel_index;

	match_assert(THIS_FILE, 293, address);
	match_assert(THIS_FILE, 294, transport_address_valid(address));

	if (channel->is_loopback_client())
	{
		matched_channel_index = get_associated_channel(_network_packet_mode_loopback_client, address);
	}
	else if (channel->is_loopback_server())
	{
		matched_channel_index = get_associated_channel(_network_packet_mode_loopback_server, address);
	}
	else
	{
		matched_channel_index = get_associated_channel(_network_packet_mode_channel, address);
	}

	if (matched_channel_index == channel_index)
	{
		success = true;
	}
	else if (matched_channel_index == NONE)
	{
		if (m_channel_count < k_network_link_maximum_channels)
		{
			m_channels[m_channel_count].channel_index = channel_index;
			m_channels[m_channel_count].remote_address = *address;
			m_channel_count++;
			success = true;
		}
		else
		{
			error(_error_silent, "### NET c_network_link::add_channel: exceeded k_network_link_maximum_channels (%d)", k_network_link_maximum_channels);
		}
	}

	return success;
}

bool c_network_link::remove_channel(long channel_index)
{
	bool removed = false;

	for (long i = 0; i < m_channel_count; i++)
	{
		if (m_channels[i].channel_index == channel_index)
		{
			m_channel_count--;
			removed = true;
			if (i < m_channel_count)
			{
				m_channels[i] = m_channels[m_channel_count];
			}
			break;
		}
	}

	return removed;
}

long c_network_link::get_associated_channel(long packet_mode, transport_address const *address) const
{
	long channel_index = NONE;
	long i;

	match_assert(THIS_FILE, 373, address);

	for (i = 0; i < m_channel_count; i++)
	{
		if (transport_address_equivalent(address, &m_channels[i].remote_address, false))
		{
			c_network_channel *channel = network_channel_get(m_channels[i].channel_index);
			bool mode_matches;

			switch (packet_mode)
			{
			case _network_packet_mode_loopback_client:
				mode_matches = channel->is_loopback_client();
				break;
			case _network_packet_mode_loopback_server:
				mode_matches = channel->is_loopback_server();
				break;
			default:
				mode_matches = true;
				break;
			}

			if (mode_matches)
			{
				channel_index = m_channels[i].channel_index;
				break;
			}
		}
	}

	return channel_index;
}

void c_network_link::process_incoming_packets()
{
	match_assert(THIS_FILE, 419, m_initialized);

	transport_address source_address;
	s_link_packet packet;
	byte packet_buffer[k_network_link_maximum_encoded_packet_size];
	long packet_length;
	long source_packet_mode;
	bool data_read;
	bool packet_valid;

	do
	{
		packet_valid = false;
		data_read = false;

		for (long read_packet_mode = 0; !data_read && read_packet_mode < k_network_packet_mode_count; read_packet_mode++)
		{
			bool simulated_endpoint = true;
			if (read_packet_mode == _network_packet_mode_loopback_server)
			{
				simulated_endpoint = false;
			}

			if (read_data_immediate(read_packet_mode, &source_address, &packet_length, packet_buffer, sizeof(packet_buffer)))
			{
				if (m_simulation_parameters.enabled && simulated_endpoint)
				{
					unsigned long delivery_timestamp;
					if (c_network_simulation_queue::get_packet_delivery(&m_simulation_parameters, &m_simulation_state, network_time_get(), true, &delivery_timestamp))
					{
						add_packet_to_simulation_queue(true, delivery_timestamp, read_packet_mode, &source_address, packet_length, packet_buffer);
					}
				}
				else
				{
					data_read = true;
					source_packet_mode = read_packet_mode;
				}
			}
		}

		if (!data_read && m_simulation_parameters.enabled)
		{
			data_read = m_incoming_queue.dequeue_packet(network_time_get(), false, &source_packet_mode, &source_address, &packet_length, packet_buffer, sizeof(packet_buffer));
		}

		if (data_read)
		{
			csmemset(&packet, 0, sizeof(packet));
			packet.packet_mode = source_packet_mode;
			packet.address = source_address;

			packet_valid = decode_packet(packet_length, packet_buffer, &packet);
		}

		if (packet_valid)
		{
			process_packet_internal(&packet);
		}
	} while (data_read);
}

void c_network_link::process_all_channels()
{
	for (long i = 0; i < m_channel_count; i++)
	{
		c_network_channel *channel = network_channel_get(m_channels[i].channel_index);
		channel->idle();
	}

	if (m_simulation_parameters.enabled)
	{
		unsigned long current_timestamp = network_time_get();
		c_network_simulation_queue::update_simulation_state(&m_simulation_parameters, &m_simulation_state, current_timestamp);
		send_pending_simulated_packets(current_timestamp);
	}
}

void c_network_link::send_broadcast(c_bitstream const *game_data)
{
	transport_address broadcast_address;

	transport_get_broadcast_address(&broadcast_address, k_network_port_out_of_band);
	send_out_of_band(game_data, &broadcast_address);
}

void c_network_link::send_out_of_band(c_bitstream const *game_data, transport_address const *address)
{
	bool packet_valid = true;

	match_assert(THIS_FILE, 551, game_data);
	match_assert(THIS_FILE, 552, address);

	s_link_packet packet;
	csmemset(&packet, 0, sizeof(packet));
	packet.packet_mode = _network_packet_mode_out_of_band;
	packet.address = *address;
	packet.simulate_packet = m_simulation_parameters.enabled;

	byte const *game_data_payload = game_data->get_data(&packet.game_data_length);
	if ((unsigned long)packet.game_data_length <= k_network_link_maximum_game_data_size)
	{
		csmemcpy(packet.game_data_buffer, game_data_payload, packet.game_data_length);
	}
	else
	{
		error(_error_silent, "### NET send_out_of_band: game data too large (%d > %d bytes)", packet.game_data_length, k_network_link_maximum_game_data_size);
		packet_valid = false;
	}

	if (packet_valid)
	{
		send_packet_internal(&packet);
	}
}

void c_network_link::send_channel(c_bitstream const *game_data, long voice_data_length, byte const *voice_data, long channel_index)
{
	c_network_channel *channel = network_channel_get(channel_index);
	bool packet_valid = true;

	match_assert(THIS_FILE, 593, voice_data_length==0 || voice_data!=NULL);

	s_link_packet packet;
	csmemset(&packet, 0, sizeof(packet));

	if (channel->get_remote_address(&packet.address))
	{
		bool simulate_packets = false;
		simulate_packets = m_simulation_parameters.enabled;
		if (transport_address_is_loopback(&packet.address))
		{
			if (channel->is_loopback_server())
			{
				packet.packet_mode = _network_packet_mode_loopback_client;
				packet.simulate_packet = false;
			}
			else if (channel->is_loopback_client())
			{
				packet.packet_mode = _network_packet_mode_loopback_server;
				packet.simulate_packet = simulate_packets;
			}
			else
			{
				error(_error_silent, "### NET send_channel: non-loopback channel '%s' trying to send data to loopback address", channel->get_name());
				packet_valid = false;
			}
		}
		else
		{
			packet.packet_mode = _network_packet_mode_channel;
			packet.simulate_packet = simulate_packets;
			match_assert(THIS_FILE, 640, get_associated_channel(_network_packet_mode_channel, &packet.address)==channel_index);
		}
	}
	else
	{
		error(_error_silent, "### NET send_channel: channel '%s' is not open and cannot send data", channel->get_name());
		packet_valid = false;
	}

	if (packet_valid && game_data != NULL)
	{
		byte const *game_data_payload = game_data->get_data(&packet.game_data_length);
		game_data_payload = game_data->get_data(&packet.game_data_length);

		if ((unsigned long)packet.game_data_length <= k_network_link_maximum_game_data_size)
		{
			csmemcpy(packet.game_data_buffer, game_data_payload, packet.game_data_length);
		}
		else
		{
			error(_error_silent, "### NET send_channel: game data too large (%d > %d bytes)", packet.game_data_length, k_network_link_maximum_game_data_size);
			packet_valid = false;
		}
	}

	if (packet_valid && voice_data_length > 0)
	{
		packet.voice_data_length = voice_data_length;
		match_assert(THIS_FILE, 671, voice_data);

		if ((unsigned long)voice_data_length <= k_network_link_maximum_voice_data_size)
		{
			csmemcpy(packet.voice_data_buffer, voice_data, voice_data_length);
		}
		else
		{
			error(_error_silent, "### NET send_channel: voice data too large (%d > %d bytes)", voice_data_length, k_network_link_maximum_voice_data_size);
			packet_valid = false;
		}
	}

	if (packet_valid)
	{
		send_packet_internal(&packet);
	}
}

bool c_network_link::read_packet_internal(s_link_packet *packet)
{
	bool simulated_packets = false;
	bool data_received = false;
	long source_packet_mode;
	long data_length;
	byte data_buffer[k_network_link_maximum_encoded_packet_size];
	transport_address source_address;

	match_assert(THIS_FILE, 707, packet);

	if (m_simulation_parameters.enabled)
	{
		data_received = m_incoming_queue.dequeue_packet(network_time_get(), false, &source_packet_mode, &source_address, &data_length, data_buffer, sizeof(data_buffer));
		simulated_packets = true;
	}

	if (!data_received)
	{
		for (long packet_mode = 0; packet_mode < k_network_packet_mode_count; packet_mode++)
		{
			bool allow_direct_reception;
			if (packet_mode == _network_packet_mode_loopback_server)
			{
				allow_direct_reception = true;
			}
			else
			{
				allow_direct_reception = !simulated_packets;
			}
			if (allow_direct_reception && read_data_immediate(packet_mode, &source_address, &data_length, data_buffer, sizeof(data_buffer)))
			{
				source_packet_mode = packet_mode;
				data_received = true;
				break;
			}
		}
	}

	if (data_received)
	{
		packet->packet_mode = source_packet_mode;
		packet->address = source_address;
		data_received = decode_packet(data_length, data_buffer, packet);
	}

	return data_received;
}

void c_network_link::send_packet_internal(s_link_packet const *packet)
{
	match_assert(THIS_FILE, 770, packet);
	match_assert(THIS_FILE, 771, m_initialized);

	long data_length;
	byte data_buffer[k_network_link_maximum_encoded_packet_size];
	encode_packet(packet, &data_length, data_buffer, sizeof(data_buffer));

	if (!transport_address_is_loopback(&packet->address))
	{
		m_packets_transmitted.add_event(packet->game_data_length);
		m_upstream_bandwidth.add_event(compute_size_on_wire(packet));
	}

	if (data_length > transport_get_packet_maximum_payload(_transport_type_udp))
	{
		error(_error_silent, "### NET c_network_link::send_packet_internal: packet exceeds maximum size (%d > %d bytes)", data_length, transport_get_packet_maximum_payload(_transport_type_udp));
	}
	else if (data_length > 0)
	{
		if (packet->simulate_packet)
		{
			unsigned long delivery_timestamp;
			if (c_network_simulation_queue::get_packet_delivery(&m_simulation_parameters, &m_simulation_state, network_time_get(), false, &delivery_timestamp))
			{
				add_packet_to_simulation_queue(false, delivery_timestamp, packet->packet_mode, &packet->address, data_length, data_buffer);
			}
		}
		else
		{
			send_data_immediate(packet->packet_mode, &packet->address, data_length, data_buffer);
		}
	}
}

void c_network_link::process_packet_internal(s_link_packet const *packet)
{
	match_assert(THIS_FILE, 822, packet);

	if (!transport_address_is_loopback(&packet->address))
	{
		m_packets_received.add_event(packet->game_data_length);
		m_downstream_bandwidth.add_event(compute_size_on_wire(packet));
	}

	switch (packet->packet_mode)
	{
	case _network_packet_mode_out_of_band:
	{
		c_bitstream game_data((byte *)packet->game_data_buffer, packet->game_data_length);
		if (m_out_of_band_consumer != NULL)
		{
			m_out_of_band_consumer->receive_out_of_band_packet(&packet->address, &game_data);
		}
		break;
	}
	case _network_packet_mode_channel:
	case _network_packet_mode_loopback_client:
	case _network_packet_mode_loopback_server:
	{
		c_bitstream game_data((byte *)packet->game_data_buffer, packet->game_data_length);
		long channel_index = get_associated_channel(packet->packet_mode, &packet->address);
		if (channel_index != NONE)
		{
			c_network_channel *channel = network_channel_get(channel_index);
			channel->receive_packet(&game_data, false);
		}
		break;
	}
	default:
		match_unreachable(THIS_FILE, 864);
		break;
	}
}

void c_network_link::encode_packet(s_link_packet const *packet, long *data_length, byte *data_buffer, long data_buffer_size) const
{
	match_assert(THIS_FILE, 877, packet);
	match_assert(THIS_FILE, 878, data_length);
	match_assert(THIS_FILE, 879, data_buffer);

	if (packet_has_voice(packet->packet_mode))
	{
		match_assert(THIS_FILE, 884, data_buffer_size>=2+packet->game_data_length+packet->voice_data_length);

		*(word *)data_buffer = (word)packet->game_data_length;
		csmemcpy(data_buffer + 2, packet->game_data_buffer, packet->game_data_length);
		csmemcpy(data_buffer + 2 + packet->game_data_length, packet->voice_data_buffer, packet->voice_data_length);

		*data_length = 2 + packet->game_data_length + packet->voice_data_length;
	}
	else
	{
		match_assert(THIS_FILE, 898, data_buffer_size>=packet->game_data_length);

		csmemcpy(data_buffer, packet->game_data_buffer, packet->game_data_length);

		match_assert(THIS_FILE, 902, packet->voice_data_length==0);

		*data_length = packet->game_data_length;
	}
}

bool c_network_link::decode_packet(long data_length, byte const *data_buffer, s_link_packet *packet) const
{
	bool packet_valid = true;

	match_assert(THIS_FILE, 918, data_buffer);
	match_assert(THIS_FILE, 919, packet);

	if (packet_has_voice(packet->packet_mode))
	{
		if (data_length >= 2)
		{
			packet->game_data_length = *(word const *)data_buffer;
			packet->voice_data_length = data_length - (2 + packet->game_data_length);

			if (packet->game_data_length >= 0 && (unsigned long)packet->game_data_length <= k_network_link_maximum_game_data_size &&
				packet->voice_data_length >= 0 && (unsigned long)packet->voice_data_length <= k_network_link_maximum_voice_data_size)
			{
				csmemcpy(packet->game_data_buffer, data_buffer + 2, packet->game_data_length);
				csmemcpy(packet->voice_data_buffer, data_buffer + 2 + packet->game_data_length, packet->voice_data_length);
			}
			else
			{
				if (network_globals.enable_traffic_warnings)
				{
					error(_error_silent, "### NET decode_packet: VDP packet (game %d voice %d) is invalid (max sizes %d/%d)", packet->game_data_length, packet->voice_data_length, k_network_link_maximum_game_data_size, k_network_link_maximum_voice_data_size);
				}
				packet_valid = false;
			}
		}
		else
		{
			if (network_globals.enable_traffic_warnings)
			{
				error(_error_silent, "### NET decode_packet: received a VDP packet that was too small (%d < 2 bytes)", data_length);
			}
			packet_valid = false;
		}
	}
	else
	{
		if ((unsigned long)data_length <= k_network_link_maximum_game_data_size)
		{
			packet->game_data_length = data_length;
			csmemcpy(packet->game_data_buffer, data_buffer, data_length);
		}
		else
		{
			if (network_globals.enable_traffic_warnings)
			{
				error(_error_silent, "### NET decode_packet: received a game-data-only packet that was too big (%d > %d bytes)", data_length, k_network_link_maximum_game_data_size);
			}
			packet_valid = false;
		}
	}

	return packet_valid;
}

long c_network_link::compute_size_on_wire(s_link_packet const *packet) const
{
	match_assert(THIS_FILE, 984, packet);

	long padded_game_data = packet->game_data_length;
	long transport_type = packet_has_voice(packet->packet_mode) ? _transport_type_vdp : _transport_type_udp;

	if (padded_game_data % 8 > 0)
	{
		padded_game_data += 8 - (padded_game_data % 8);
	}

	return transport_get_packet_overhead(transport_type) + padded_game_data + packet->voice_data_length;
}

bool c_network_link::read_data_immediate(long packet_mode, transport_address *address, long *packet_data_length, byte *packet_buffer, long packet_buffer_size) const
{
	long bytes_read;
	bool packet_received = false;

	match_assert(THIS_FILE, 1010, packet_mode>=0 && packet_mode<k_network_packet_mode_count);
	match_assert(THIS_FILE, 1011, address);
	match_assert(THIS_FILE, 1012, packet_data_length);
	match_assert(THIS_FILE, 1013, packet_buffer);
	match_assert(THIS_FILE, 1014, packet_buffer_size>0);

	bytes_read = transport_endpoint_read_from(m_endpoints[packet_mode], packet_buffer, (short)packet_buffer_size, address);

	if (bytes_read > 0)
	{
		if (network_globals.print_all_traffic)
		{
			error(_error_silent, "### NET received %d-byte packet on mode %s from '%s'", bytes_read, get_packet_mode_string(packet_mode), transport_address_get_string(address));
		}

		if (transport_address_valid(address))
		{
			*packet_data_length = bytes_read;
			packet_received = true;
		}
		else
		{
			if (network_globals.enable_traffic_warnings)
			{
				error(_error_silent, "### NET read_data_immediate: read %d-byte packet on mode %s from invalid address '%s'", bytes_read, get_packet_mode_string(packet_mode), transport_address_get_string(address));
			}
		}
	}
	else if (bytes_read < 0 && bytes_read != _transport_readwrite_error_would_block)
	{
		if (network_globals.enable_traffic_warnings)
		{
			error(_error_silent, "### NET read_data_immediate: transport error #%d reading on packet mode %s", bytes_read, get_packet_mode_string(packet_mode));
		}
	}

	return packet_received;
}

void c_network_link::send_data_immediate(long packet_mode, transport_address const *address, long packet_data_length, void const *packet_data) const
{
	match_assert(THIS_FILE, 1060, packet_mode>=0 && packet_mode<k_network_packet_mode_count);
	match_assert(THIS_FILE, 1061, transport_address_valid(address));
	match_assert(THIS_FILE, 1062, packet_data_length>0);
	match_assert(THIS_FILE, 1063, packet_data);

	transport_address full_address = *address;

	switch (packet_mode)
	{
	case _network_packet_mode_channel:
		full_address.port = k_network_port_channel;
		break;
	case _network_packet_mode_loopback_client:
		full_address.port = k_network_port_loopback_client;
		break;
	case _network_packet_mode_loopback_server:
		full_address.port = k_network_port_loopback_server;
		break;
	case _network_packet_mode_out_of_band:
		full_address.port = k_network_port_out_of_band;
		break;
	default:
		match_unreachable(THIS_FILE, 1086);
		break;
	}

	if (network_globals.print_all_traffic)
	{
		error(_error_silent, "### NET transmit %d-byte packet on mode %s to '%s'", packet_data_length, get_packet_mode_string(packet_mode), transport_address_get_string(address));
	}

	long bytes_written = transport_endpoint_write_to(m_endpoints[packet_mode], packet_data, (short)packet_data_length, &full_address);

	if (bytes_written == packet_data_length)
	{
	}
	else if (bytes_written < 0)
	{
		error(_error_silent, "### NET send_data_immediate: transport error #%d writing %d bytes on packet mode %s to '%s'", bytes_written, packet_data_length, get_packet_mode_string(packet_mode), transport_address_get_string(&full_address));
	}
	else
	{
		error(_error_silent, "### NET send_data_immediate: write underflow %d<%d bytes on packet mode %s to '%s'", bytes_written, packet_data_length, get_packet_mode_string(packet_mode), transport_address_get_string(&full_address));
	}
}

void c_network_link::reset_simulation_state()
{
	c_network_simulation_queue::reset_simulation_state(&m_simulation_parameters, &m_simulation_state, network_time_get());
}

void c_network_link::start_latency_spike()
{
	c_network_simulation_queue::start_latency_spike(&m_simulation_parameters, &m_simulation_state, network_time_get());
}

void c_network_link::start_loss_spike()
{
	c_network_simulation_queue::start_loss_spike(&m_simulation_parameters, &m_simulation_state, network_time_get());
}

void c_network_link::send_pending_simulated_packets(unsigned long current_timestamp)
{
	byte send_packet_buffer[k_network_link_maximum_encoded_packet_size];
	long send_packet_length;
	long send_packet_mode;
	transport_address send_packet_address;

	while (m_outgoing_queue.dequeue_packet(current_timestamp, false, &send_packet_mode, &send_packet_address, &send_packet_length, send_packet_buffer, sizeof(send_packet_buffer)))
	{
		send_data_immediate(send_packet_mode, &send_packet_address, send_packet_length, send_packet_buffer);
	}
}

void c_network_link::add_packet_to_simulation_queue(bool incoming_packet, unsigned long delivery_timestamp, long packet_mode, transport_address const *address, long packet_length, void const *packet_data)
{
	c_network_simulation_queue *queue = incoming_packet ? &m_incoming_queue : &m_outgoing_queue;

	bool report_overflow = true;

	while (!queue->could_add_packet(packet_length))
	{
		transport_address dequeued_packet_address;
		byte dequeued_packet_buffer[k_network_link_maximum_encoded_packet_size];
		long dequeued_packet_mode;
		long dequeued_packet_length;

		if (queue->dequeue_packet(0, true, &dequeued_packet_mode, &dequeued_packet_address, &dequeued_packet_length, dequeued_packet_buffer, sizeof(dequeued_packet_buffer)))
		{
			if (incoming_packet)
			{
				s_link_packet packet;
				csmemset(&packet, 0, sizeof(packet));
				packet.packet_mode = dequeued_packet_mode;
				packet.address = dequeued_packet_address;

				if (decode_packet(dequeued_packet_length, dequeued_packet_buffer, &packet))
				{
					process_packet_internal(&packet);
				}
			}
			else
			{
				send_data_immediate(dequeued_packet_mode, &dequeued_packet_address, dequeued_packet_length, dequeued_packet_buffer);
			}

			if (report_overflow)
			{
				error(_error_silent, "### NET simulation queue overflowed, latency simulation will be inaccurate");
				report_overflow = false;
			}
		}
		else
		{
			break;
		}
	}

	if (queue->could_add_packet(packet_length))
	{
		queue->queue_packet(delivery_timestamp, packet_mode, address, packet_length, packet_data);
	}
	else if (network_globals.enable_traffic_warnings || !incoming_packet)
	{
		error(_error_silent, "### NET %s packet(%d) is too large to fit in simulation queue", incoming_packet ? "incoming" : "outgoing", packet_length);
	}
}
