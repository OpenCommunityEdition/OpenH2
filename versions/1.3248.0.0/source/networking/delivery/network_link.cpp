#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_link.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_memory.h"
#include "networking/network_statistics.h"
#include "networking/network_time.h"
#include "networking/online/voice_xbox.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_endpoint_winsock.h"

/* ---------- macros */

#undef memset
#undef memcpy
#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\delivery\\network_link.cpp"

bool network_broadcast_enabled();
bool shell_has_external_host();
void *shell_get_game_engine();

extern long g_network_port_channel;
extern long g_network_port_out_of_band;

/* ---------- public code */

bool c_network_link::initialize_link()
{
	bool success = true;

	m_packets_transmitted.initialize(k_network_link_statistics_period);
	m_packets_received.initialize(k_network_link_statistics_period);
	m_upstream_bandwidth.initialize(k_network_link_statistics_period);
	m_downstream_bandwidth.initialize(k_network_link_statistics_period);

	success = success && m_incoming_queue.initialize_queue();
	success = success && m_outgoing_queue.initialize_queue();

	match_assert(THIS_FILE, 43, transport_get_packet_overhead(_transport_type_udp)+k_network_link_maximum_game_data_size <= k_network_link_maximum_encoded_packet_size);
	match_assert(THIS_FILE, 44, transport_get_packet_overhead(_transport_type_vdp)+k_network_link_maximum_game_data_size+k_network_link_maximum_voice_data_size <= k_network_link_maximum_encoded_packet_size);

	if (create_endpoints())
	{
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:link: initialize() failed to create packet endpoints!"));
	}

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

bool c_network_link::create_endpoint(
	long endpoint_type,
	long port,
	bool broadcast,
	transport_endpoint **out_endpoint)
{
	transport_endpoint *endpoint = transport_endpoint_create((short)endpoint_type);
	bool success = true;

	if (endpoint != NULL)
	{
		transport_address listen_address;
		transport_get_listen_address(&listen_address, (unsigned short)port);

		success = success && transport_endpoint_bind(endpoint, &listen_address);
		success = success && transport_endpoint_set_blocking(endpoint, false);

		if (network_broadcast_enabled() && broadcast)
		{
			success = success && transport_endpoint_set_option_value(endpoint, _transport_endpoint_option_broadcast, 1);
		}

		if (success)
		{
			*out_endpoint = endpoint;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:link: create_endpoint(%d) - unable to setup endpoint!", endpoint_type));
			transport_endpoint_delete(endpoint);
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:link: create_endpoint[%d] - unable to create endpoint!", endpoint_type));
		success = false;
	}

	return success;
}

void c_network_link::attach_out_of_band(
	c_network_out_of_band_consumer *consumer)
{
	match_assert(THIS_FILE, 118, m_initialized);
	m_out_of_band_consumer = consumer;
}

void c_network_link::destroy_link()
{
	m_incoming_queue.destroy_queue();
	m_outgoing_queue.destroy_queue();
	destroy_all_channels();
	destroy_endpoints();
	m_out_of_band_consumer = NULL;
	m_initialized = false;
}

bool c_network_link::create_endpoints()
{
	bool success = true;

	success = success && create_endpoint(_transport_type_udp, g_network_port_channel, false, &m_endpoints[_network_packet_mode_channel]);
	success = success && create_endpoint(_transport_type_udp, g_network_port_out_of_band, true, &m_endpoints[_network_packet_mode_out_of_band]);
	if (!shell_has_external_host())
	{
		success = success && create_endpoint(_transport_type_udp, k_network_port_loopback_client, false, &m_endpoints[_network_packet_mode_loopback_client]);
		success = success && create_endpoint(_transport_type_udp, k_network_port_loopback_server, false, &m_endpoints[_network_packet_mode_loopback_server]);
	}

	if (success)
	{
		m_endpoints_created = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:link: create_endpoints FALSE!!!!!!!'"));
		destroy_endpoints();
	}

	return m_endpoints_created;
}

void c_network_link::destroy_endpoints()
{
	for (long packet_mode = 0; packet_mode < k_network_packet_mode_count; packet_mode++)
	{
		if (m_endpoints[packet_mode] != NULL)
		{
			transport_endpoint_delete(m_endpoints[packet_mode]);
			m_endpoints[packet_mode] = NULL;
		}
	}

	m_endpoints_created = false;
}

bool c_network_link::physical_link_available() const
{
	return transport_available();
}

bool c_network_link::packet_has_voice(
	long packet_mode) const
{
	return false;
}

void c_network_link::set_simulation_parameters(
	s_network_simulation_parameters const *parameters)
{
	bool simulation_was_enabled = m_simulation_parameters.enabled;

	match_assert(THIS_FILE, 223, parameters);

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
				memset(&packet, 0, sizeof(packet));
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

void c_network_link::get_simulation_parameters(
	s_network_simulation_parameters *parameters) const
{
	match_assert(THIS_FILE, 270, parameters);
	*parameters = m_simulation_parameters;
}

c_network_simulation_state const *c_network_link::get_simulation_state() const
{
	return &m_simulation_state;
}

char const *c_network_link::get_packet_mode_string(
	long packet_mode)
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

void c_network_link::get_link_status(
	unsigned __int64 *packets_transmitted,
	real *packets_transmitted_per_second,
	real *bytes_transmitted_per_second,
	unsigned __int64 *packets_received,
	real *packets_received_per_second,
	real *bytes_received_per_second,
	real *current_upstream_bits_per_second,
	real *current_downstream_bits_per_second)
{
	match_assert(THIS_FILE, 323, packets_transmitted);
	match_assert(THIS_FILE, 324, packets_transmitted_per_second);
	match_assert(THIS_FILE, 325, bytes_transmitted_per_second);
	match_assert(THIS_FILE, 326, packets_received);
	match_assert(THIS_FILE, 327, packets_received_per_second);
	match_assert(THIS_FILE, 328, bytes_received_per_second);
	match_assert(THIS_FILE, 329, current_upstream_bits_per_second);
	match_assert(THIS_FILE, 330, current_downstream_bits_per_second);

	*packets_transmitted = m_packets_transmitted.total_events();
	*packets_transmitted_per_second = m_packets_transmitted.average_events_per_second();
	*bytes_transmitted_per_second = m_packets_transmitted.average_values_per_second();
	*packets_received = m_packets_received.total_events();
	*packets_received_per_second = m_packets_received.average_events_per_second();
	*bytes_received_per_second = m_packets_received.average_values_per_second();
	*current_upstream_bits_per_second = m_upstream_bandwidth.average_values_per_second() * 8.0f;
	*current_downstream_bits_per_second = m_downstream_bandwidth.average_values_per_second() * 8.0f;
}

unsigned long c_network_link::generate_channel_identifier()
{
	unsigned long identifier = m_next_channel_identifier;
	m_next_channel_identifier++;
	if (m_next_channel_identifier == (unsigned long)NONE)
	{
		m_next_channel_identifier++;
	}
	return identifier;
}

bool c_network_link::add_channel(
	long channel_index,
	unsigned long channel_identifier,
	transport_address const *address)
{
	c_network_channel *channel = network_channel_get(channel_index);
	bool success = false;
	long matched_channel_index;

	match_assert(THIS_FILE, 369, address);
	match_assert(THIS_FILE, 370, transport_address_valid(address));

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
	else
	{
		if (matched_channel_index != NONE)
		{
			c_network_channel *existing_channel = network_channel_get(matched_channel_index);
			long identifier_delta = channel->get_identifier() - existing_channel->get_identifier();
			if (identifier_delta != 0)
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"networking:link: add_channel collision on '%s': new channel 0x%08x (identifier %d) replacing old channel 0x%08x (identifier %d)",
					transport_address_get_string(address),
					channel_index,
					channel->get_identifier(),
					matched_channel_index,
					existing_channel->get_identifier()));
				network_channel_delete(matched_channel_index);
				matched_channel_index = NONE;
			}
		}

		if (matched_channel_index == NONE)
		{
			if (m_channel_count < k_network_link_maximum_channels)
			{
				m_channels[m_channel_count].channel_index = channel_index;
				m_channels[m_channel_count].channel_identifier = channel_identifier;
				m_channels[m_channel_count].destination_unreachable = false;
				m_channels[m_channel_count].remote_address = *address;
				m_channel_count++;
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:link: add_channel overflowed k_network_link_maximum_channels (%d)", k_network_link_maximum_channels));
			}
		}
	}

	return success;
}

bool c_network_link::remove_channel(
	long channel_index)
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

long c_network_link::get_associated_link_channel_index(
	long packet_mode,
	transport_address const *address) const
{
	long link_channel_index = NONE;
	long i;

	match_assert(THIS_FILE, 472, address);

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
				link_channel_index = i;
				break;
			}
		}
	}

	return link_channel_index;
}

long c_network_link::get_associated_channel(
	long packet_mode,
	transport_address const *address) const
{
	long channel_index = NONE;
	long link_channel_index = get_associated_link_channel_index(packet_mode, address);

	if (link_channel_index != NONE)
	{
		match_assert(THIS_FILE, 522, link_channel_index>=0 && link_channel_index<m_channel_count);
		channel_index = m_channels[link_channel_index].channel_index;
	}

	return channel_index;
}

void c_network_link::destroy_all_channels()
{
	for (long i = 0; i < m_channel_count; i++)
	{
		c_network_channel *channel = network_channel_get(m_channels[i].channel_index);
		channel->close(_network_channel_reason_link_destroyed);
	}
	m_channel_count = 0;
}

void c_network_link::process_incoming_packets()
{
	match_assert(THIS_FILE, 552, m_initialized);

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
				source_packet_mode = read_packet_mode;

				if (m_simulation_parameters.enabled && simulated_endpoint)
				{
					long packet_wire_size = 0;
					s_link_packet simulated_packet;
					memset(&simulated_packet, 0, sizeof(simulated_packet));
					/* an original bug: this was meant for the temporary packet, which keeps the mode of a channel */
					packet.packet_mode = source_packet_mode;
					packet.address = source_address;

					if (decode_packet(packet_length, packet_buffer, &simulated_packet))
					{
						packet_wire_size = compute_size_on_wire(&simulated_packet);
					}

					unsigned long delivery_timestamp;
					if (c_network_simulation_queue::get_packet_delivery(&m_simulation_parameters, &m_simulation_state, network_time_get(), packet_wire_size, true, &delivery_timestamp))
					{
						add_packet_to_simulation_queue(true, delivery_timestamp, read_packet_mode, &source_address, packet_length, packet_buffer);
					}
				}
				else
				{
					data_read = true;
				}
			}
		}

		if (!data_read && m_simulation_parameters.enabled)
		{
			data_read = m_incoming_queue.dequeue_packet(network_time_get(), false, &source_packet_mode, &source_address, &packet_length, packet_buffer, sizeof(packet_buffer));
		}

		if (data_read)
		{
			memset(&packet, 0, sizeof(packet));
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
		if (m_channels[i].destination_unreachable)
		{
			channel->notify_destination_unreachable();
			m_channels[i].destination_unreachable = false;
		}
	}

	if (m_simulation_parameters.enabled)
	{
		unsigned long current_timestamp = network_time_get();
		c_network_simulation_queue::update_simulation_state(&m_simulation_parameters, &m_simulation_state, current_timestamp);
		send_pending_simulated_packets(current_timestamp);
	}
}

bool c_network_link::adjust_packet_size(
	bool out_of_band,
	long voice_data_length,
	long *game_data_length) const
{
	bool success = true;

	match_assert(THIS_FILE, 694, game_data_length);
	match_assert(THIS_FILE, 695, voice_data_length>0 || *game_data_length>0);

	if (out_of_band)
	{
		long maximum_payload = transport_get_packet_maximum_payload(_transport_type_udp);

		match_assert(THIS_FILE, 702, voice_data_length==0);
		match_assert(THIS_FILE, 703, (maximum_payload%8)==0);

		if (*game_data_length > 8)
		{
			*game_data_length -= *game_data_length % 8;
		}

		if (*game_data_length > maximum_payload)
		{
			*game_data_length = maximum_payload;
		}
	}
	else
	{
		long maximum_payload = transport_get_packet_maximum_payload(_transport_type_vdp);
		long maximum_game_data_length = maximum_payload - (voice_data_length + 2);
		maximum_game_data_length -= maximum_game_data_length % 8;

		if (maximum_game_data_length >= 0)
		{
			if (*game_data_length > 8)
			{
				*game_data_length -= *game_data_length % 8;
			}

			if (*game_data_length > maximum_game_data_length)
			{
				*game_data_length = maximum_game_data_length;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:link: requested in-channel VDP packet (%d bytes voice, %d bytes data) exceeds maximum payload (%d bytes), impossible to send",
				voice_data_length,
				*game_data_length,
				maximum_payload));
			success = false;
		}
	}

	return success;
}

void c_network_link::send_broadcast(
	c_bitstream const *game_data,
	long *out_bytes_on_wire)
{
	long bytes_sent_on_wire = 0;
	transport_address broadcast_address;

	if (network_broadcast_enabled())
	{
		transport_get_broadcast_address(&broadcast_address, g_network_port_out_of_band);
		send_out_of_band(game_data, &broadcast_address, &bytes_sent_on_wire);
	}

	if (out_bytes_on_wire != NULL)
	{
		*out_bytes_on_wire = bytes_sent_on_wire;
	}
}

void c_network_link::send_out_of_band(
	c_bitstream const *game_data,
	transport_address const *address,
	long *out_bytes_on_wire)
{
	long bytes_transmitted_on_wire = 0;
	bool packet_valid = true;

	match_assert(THIS_FILE, 787, game_data);
	match_assert(THIS_FILE, 788, address);

	s_link_packet packet;
	memset(&packet, 0, sizeof(packet));
	packet.packet_mode = _network_packet_mode_out_of_band;
	packet.address = *address;
	packet.simulate_packet = m_simulation_parameters.enabled;

	byte const *game_data_payload = game_data->get_data(&packet.game_data_length);
	if ((size_t)packet.game_data_length <= k_network_link_maximum_game_data_size)
	{
		memcpy(packet.game_data_buffer, game_data_payload, packet.game_data_length);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:link:send_out_of_band: game data too large [%d > %d bytes]",
			packet.game_data_length,
			k_network_link_maximum_game_data_size));
		packet_valid = false;
	}

	if (packet_valid)
	{
		send_packet_internal(&packet);
		bytes_transmitted_on_wire = compute_size_on_wire(&packet);
	}

	if (out_bytes_on_wire != NULL)
	{
		*out_bytes_on_wire = bytes_transmitted_on_wire;
	}
}

void c_network_link::send_channel(
	c_bitstream const *game_data,
	c_bitstream const *cleartext_game_data,
	long voice_data_length,
	byte const *voice_data,
	long channel_index,
	long *out_bytes_on_wire)
{
	c_network_channel *channel = network_channel_get(channel_index);
	long bytes_transmitted_on_wire = 0;
	bool packet_valid = true;

	match_assert(THIS_FILE, 835, voice_data_length==0 || voice_data!=NULL);

	s_link_packet packet;
	memset(&packet, 0, sizeof(packet));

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
				NETWORK_EVENT(_network_event_level_error, (
					"networking:link:send_channel: non-loopback channel [%s] trying to send data to loopback address",
					channel->get_name()));
				packet_valid = false;
			}
		}
		else
		{
			packet.packet_mode = _network_packet_mode_channel;
			packet.simulate_packet = simulate_packets;
			match_assert(THIS_FILE, 882, get_associated_channel(_network_packet_mode_channel, &packet.address)==channel_index);
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:link:send_channel: channel [%s] is not open and cannot send data",
			channel->get_name()));
		packet_valid = false;
	}

	if (packet_valid && game_data != NULL)
	{
		byte const *game_data_payload = game_data->get_data(&packet.game_data_length);

		if ((size_t)packet.game_data_length <= k_network_link_maximum_game_data_size)
		{
			memcpy(packet.game_data_buffer, game_data_payload, packet.game_data_length);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:link:send_channel: game data too large [%d > %d bytes]",
				packet.game_data_length,
				k_network_link_maximum_game_data_size));
			packet_valid = false;
		}
	}

	if (packet_valid && cleartext_game_data != NULL)
	{
		byte const *cleartext_game_data_payload = cleartext_game_data->get_data(&packet.cleartext_game_data_length);

		if ((size_t)packet.cleartext_game_data_length <= k_network_link_maximum_cleartext_game_data_size)
		{
			memcpy(packet.cleartext_game_data_buffer, cleartext_game_data_payload, packet.cleartext_game_data_length);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:link:send_channel: cleartext game data too large [%d > %d bytes]",
				packet.cleartext_game_data_length,
				k_network_link_maximum_cleartext_game_data_size));
			packet_valid = false;
		}
	}

	if (packet_valid && voice_data_length > 0)
	{
		packet.voice_data_length = voice_data_length;
		match_assert(THIS_FILE, 928, voice_data);

		if ((size_t)voice_data_length <= k_network_link_maximum_voice_data_size)
		{
			memcpy(packet.voice_data_buffer, voice_data, voice_data_length);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:link:send_channel: voice data too large [%d > %d bytes]",
				voice_data_length,
				k_network_link_maximum_voice_data_size));
			packet_valid = false;
		}
	}

	if (packet_valid)
	{
		send_packet_internal(&packet);
		bytes_transmitted_on_wire = compute_size_on_wire(&packet);
	}

	if (out_bytes_on_wire != NULL)
	{
		*out_bytes_on_wire = bytes_transmitted_on_wire;
	}
}

bool c_network_link::read_packet_internal(
	s_link_packet *packet)
{
	bool simulated_packets = false;
	bool data_received = false;
	long source_packet_mode;
	long data_length;
	byte data_buffer[k_network_link_maximum_encoded_packet_size];
	transport_address source_address;

	match_assert(THIS_FILE, 967, packet);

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

void c_network_link::send_packet_internal(
	s_link_packet const *packet)
{
	match_assert(THIS_FILE, 1030, packet);
	match_assert(THIS_FILE, 1031, m_initialized);

	long data_length;
	byte data_buffer[k_network_link_maximum_encoded_packet_size];
	encode_packet(packet, &data_length, data_buffer, sizeof(data_buffer));

	if (!transport_address_is_loopback(&packet->address))
	{
		m_packets_transmitted.add_event(packet->game_data_length + packet->cleartext_game_data_length);
		m_upstream_bandwidth.add_event(compute_size_on_wire(packet));
	}

	if (data_length > transport_get_packet_maximum_payload(_transport_type_udp))
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:link:send_packet_internal: packet exceeds maximum size [%d > %d bytes]",
			data_length,
			transport_get_packet_maximum_payload(_transport_type_udp)));
	}
	else if (data_length > 0)
	{
		if (packet->simulate_packet)
		{
			long packet_size_on_wire = compute_size_on_wire(packet);
			unsigned long delivery_timestamp;
			if (c_network_simulation_queue::get_packet_delivery(&m_simulation_parameters, &m_simulation_state, network_time_get(), packet_size_on_wire, false, &delivery_timestamp))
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

void c_network_link::process_packet_internal(
	s_link_packet const *packet)
{
	match_assert(THIS_FILE, 1144, packet);

	long packet_size_on_wire = compute_size_on_wire(packet);

	if (!transport_address_is_loopback(&packet->address))
	{
		m_packets_received.add_event(packet->game_data_length + packet->cleartext_game_data_length);
		m_downstream_bandwidth.add_event(packet_size_on_wire);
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
		long channel_index = get_associated_channel(packet->packet_mode, &packet->address);
		if (channel_index != NONE)
		{
			c_network_channel *channel = network_channel_get(channel_index);
			if (packet->game_data_length > 0)
			{
				c_bitstream game_data((byte *)packet->game_data_buffer, packet->game_data_length);
				if (packet->cleartext_game_data_length > 0)
				{
					c_bitstream cleartext_game_data((byte *)packet->cleartext_game_data_buffer, packet->cleartext_game_data_length);
					channel->receive_packet(&game_data, &cleartext_game_data, packet_size_on_wire, false);
				}
				else
				{
					channel->receive_packet(&game_data, NULL, packet_size_on_wire, false);
				}
			}
			if (packet->voice_data_length > 0)
			{
				network_process_voice_data(packet->voice_data_buffer, packet->voice_data_length);
				channel->update_activity(_network_channel_activity_receive_voice);
			}
		}
		break;
	}
	default:
		match_unreachable(THIS_FILE, 1203);
		break;
	}
}

void c_network_link::encode_packet(
	s_link_packet const *packet,
	long *data_length,
	byte *data_buffer,
	long data_buffer_size) const
{
	match_assert(THIS_FILE, 1216, packet);
	match_assert(THIS_FILE, 1217, data_length);
	match_assert(THIS_FILE, 1218, data_buffer);

	if (packet_has_voice(packet->packet_mode))
	{
		match_assert(THIS_FILE, 1154, data_buffer_size>=2+packet->game_data_length+packet->cleartext_game_data_length+packet->voice_data_length);

		*(word *)data_buffer = (word)packet->game_data_length;
		memcpy(data_buffer + 2, packet->game_data_buffer, packet->game_data_length);
		*(word *)(data_buffer + 2 + packet->game_data_length) = (word)packet->cleartext_game_data_length;
		memcpy(data_buffer + 4 + packet->game_data_length, packet->cleartext_game_data_buffer, packet->cleartext_game_data_length);
		memcpy(data_buffer + 4 + packet->game_data_length + packet->cleartext_game_data_length, packet->voice_data_buffer, packet->voice_data_length);

		*data_length = 4 + packet->game_data_length + packet->cleartext_game_data_length + packet->voice_data_length;
	}
	else
	{
		match_assert(THIS_FILE, 1243, data_buffer_size>=packet->game_data_length);

		memcpy(data_buffer, packet->game_data_buffer, packet->game_data_length);

		match_assert(THIS_FILE, 1247, packet->cleartext_game_data_length==0);
		match_assert(THIS_FILE, 1248, packet->voice_data_length==0);

		*data_length = packet->game_data_length;
	}
}

bool c_network_link::decode_packet(
	long data_length,
	byte const *data_buffer,
	s_link_packet *packet) const
{
	bool packet_valid = true;

	match_assert(THIS_FILE, 1264, data_buffer);
	match_assert(THIS_FILE, 1265, packet);

	if (packet_has_voice(packet->packet_mode))
	{
		if (data_length >= 4)
		{
			packet->game_data_length = *(word const *)data_buffer;
			packet->cleartext_game_data_length = *(word const *)(data_buffer + 2 + packet->game_data_length);
			packet->voice_data_length = data_length - (4 + packet->game_data_length + packet->cleartext_game_data_length);

			if (packet->game_data_length >= 0 && (unsigned long)packet->game_data_length <= k_network_link_maximum_game_data_size &&
				packet->cleartext_game_data_length >= 0 && (unsigned long)packet->cleartext_game_data_length <= k_network_link_maximum_cleartext_game_data_size &&
				packet->voice_data_length >= 0 && (unsigned long)packet->voice_data_length <= k_network_link_maximum_voice_data_size)
			{
				memcpy(packet->game_data_buffer, data_buffer + 2, packet->game_data_length);
				memcpy(packet->cleartext_game_data_buffer, data_buffer + 4 + packet->game_data_length, packet->cleartext_game_data_length);
				memcpy(packet->voice_data_buffer, data_buffer + 4 + packet->game_data_length + packet->cleartext_game_data_length, packet->voice_data_length);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_verbose, (
					"link:receive:decode_packet: VDP packet (game %d cleartext %d voice %d) is invalid (max sizes %d/%d/%d)",
					packet->game_data_length,
					packet->cleartext_game_data_length,
					packet->voice_data_length,
					k_network_link_maximum_game_data_size,
					k_network_link_maximum_cleartext_game_data_size,
					k_network_link_maximum_voice_data_size));
				packet_valid = false;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_verbose, (
				"link:receive:decode_packet: received a VDP packet that was too small (%d < 4 bytes)",
				data_length));
			packet_valid = false;
		}
	}
	else
	{
		if ((size_t)data_length <= k_network_link_maximum_game_data_size)
		{
			packet->game_data_length = data_length;
			memcpy(packet->game_data_buffer, data_buffer, data_length);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_verbose, (
				"networking:link:receive:decode_packet: received a game-data-only packet that was too big (%d > %d bytes)",
				data_length,
				k_network_link_maximum_game_data_size));
			packet_valid = false;
		}
	}

	return packet_valid;
}

long c_network_link::compute_size_on_wire(
	s_link_packet const *packet) const
{
	match_assert(THIS_FILE, 1326, packet);

	long padded_game_data = packet->game_data_length;
	long transport_type = packet_has_voice(packet->packet_mode) ? _transport_type_vdp : _transport_type_udp;

	if (padded_game_data % 8 > 0)
	{
		padded_game_data += 8 - (padded_game_data % 8);
	}

	return transport_get_packet_overhead(transport_type) + padded_game_data + packet->cleartext_game_data_length + packet->voice_data_length;
}

bool c_network_link::read_data_immediate(
	long packet_mode,
	transport_address *address,
	long *packet_data_length,
	byte *packet_buffer,
	long packet_buffer_size)
{
	bool packet_received = false;

	match_assert(THIS_FILE, 1351, packet_mode>=0 && packet_mode<k_network_packet_mode_count);
	match_assert(THIS_FILE, 1352, address);
	match_assert(THIS_FILE, 1353, packet_data_length);
	match_assert(THIS_FILE, 1354, packet_buffer);
	match_assert(THIS_FILE, 1355, packet_buffer_size>0);

	if (m_endpoints[packet_mode] != NULL)
	{
		long bytes_read = transport_endpoint_read_from(m_endpoints[packet_mode], packet_buffer, packet_buffer_size, address);

		if (bytes_read > 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, (
				"networking:link:receive: received %d-byte packet on mode %s from '%s'",
				bytes_read,
				get_packet_mode_string(packet_mode),
				transport_address_get_string(address)));

			if (transport_address_valid(address))
			{
				*packet_data_length = bytes_read;
				packet_received = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_verbose, (
					"networking:link:receive: read_data_immediate: read %d-byte packet on mode %s from invalid address '%s'",
					bytes_read,
					get_packet_mode_string(packet_mode),
					transport_address_get_string(address)));
			}
		}
		else if (bytes_read < 0 && bytes_read != _transport_readwrite_error_would_block)
		{
			NETWORK_EVENT(_network_event_level_verbose, (
				"networking:link:receive: read_data_immediate: transport error #%d reading on packet mode %s",
				bytes_read,
				get_packet_mode_string(packet_mode)));
		}
	}

	return packet_received;
}

void c_network_link::send_data_immediate(
	long packet_mode,
	transport_address const *address,
	long packet_data_length,
	void const *packet_data)
{
	match_assert(THIS_FILE, 1398, packet_mode>=0 && packet_mode<k_network_packet_mode_count);
	match_assert(THIS_FILE, 1399, transport_address_valid(address));
	match_assert(THIS_FILE, 1400, packet_data_length>0);
	match_assert(THIS_FILE, 1401, packet_data);

	transport_address full_address = *address;

	unsigned short const ports[k_network_packet_mode_count] =
	{
		(unsigned short)g_network_port_channel,
		k_network_port_loopback_client,
		k_network_port_loopback_server,
		(unsigned short)g_network_port_out_of_band
	};

	match_assert(THIS_FILE, 1408, packet_mode >= 0 && packet_mode < k_network_packet_mode_count);
	full_address.port = ports[packet_mode];

	NETWORK_EVENT(_network_event_level_verbose, (
		"networking:link:send: sending %d-byte packet on mode %s to '%s'",
		packet_data_length,
		get_packet_mode_string(packet_mode),
		transport_address_get_string(&full_address)));

	if (m_endpoints[packet_mode] != NULL)
	{
		long bytes_written = transport_endpoint_write_to(m_endpoints[packet_mode], packet_data, packet_data_length, &full_address);

		if (bytes_written == packet_data_length)
		{
		}
		else if (bytes_written == _transport_write_error_unreachable)
		{
			NETWORK_EVENT(_network_event_level_verbose, (
				"networking:link:send: send_data_immediate: destination unreachable writing %d bytes on packet mode %s to '%s'",
				packet_data_length,
				get_packet_mode_string(packet_mode),
				transport_address_get_string(&full_address)));

			long link_channel_index = get_associated_link_channel_index(packet_mode, address);
			if (link_channel_index != NONE)
			{
				s_link_channel *link_channel = &m_channels[link_channel_index];
				match_assert(THIS_FILE, 1441, link_channel_index>=0 && link_channel_index<m_channel_count);
				link_channel->destination_unreachable = true;
			}
		}
		else if (bytes_written == _transport_readwrite_error_would_block)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:link:send: send_data_immediate: send endpoint would block (buffer full?) writing %d bytes on packet mode %s to '%s'",
				packet_data_length,
				get_packet_mode_string(packet_mode),
				transport_address_get_string(&full_address)));
		}
		else if (bytes_written < 0)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:link:send: send_data_immediate: unknown transport error #%d writing %d bytes on packet mode %s to '%s'",
				bytes_written,
				packet_data_length,
				get_packet_mode_string(packet_mode),
				transport_address_get_string(&full_address)));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:link:send: send_data_immediate: write underflow %d<%d bytes on packet mode %s to '%s'",
				bytes_written,
				packet_data_length,
				get_packet_mode_string(packet_mode),
				transport_address_get_string(&full_address)));
		}
	}
	else
	{
		if (shell_get_game_engine())
		{
			match_assert(THIS_FILE, 1466, 0);
		}

		NETWORK_EVENT(_network_event_level_warning, (
			"networking:link:send: send_data_immediate: no endpoint available writing %d bytes on packet mode %s to '%s'",
			packet_data_length,
			get_packet_mode_string(packet_mode),
			transport_address_get_string(&full_address)));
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

void c_network_link::send_pending_simulated_packets(
	unsigned long current_timestamp)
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

void c_network_link::add_packet_to_simulation_queue(
	bool incoming_packet,
	unsigned long delivery_timestamp,
	long packet_mode,
	transport_address const *address,
	long packet_length,
	void const *packet_data)
{
	c_network_simulation_queue *queue = incoming_packet ? &m_incoming_queue : &m_outgoing_queue;

	if (!queue->could_add_packet(packet_length))
	{
		NETWORK_EVENT(_network_event_level_verbose, (
			"networking:link:simulation: queue overflow (%2d%%full, packet size %d), force-dequeueing; latency simulation will be inaccurate",
			queue->full_percentage(),
			packet_length));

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
					memset(&packet, 0, sizeof(packet));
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
			}
			else
			{
				break;
			}
		}
	}

	if (queue->could_add_packet(packet_length))
	{
		queue->queue_packet(delivery_timestamp, packet_mode, address, packet_length, packet_data);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:link:simulation: %s packet(%d) is too large to fit in simulation queue (%2d%% full)",
			incoming_packet ? "incoming" : "outgoing",
			packet_length,
			queue->full_percentage()));
	}
}
