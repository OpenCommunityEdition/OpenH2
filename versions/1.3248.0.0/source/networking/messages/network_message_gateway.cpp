#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_link.h"
#include "network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "network_message_type_collection.h"
#include "networking/network_time.h"
#include "networking/messages/network_messages.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\messages\\network_message_gateway.cpp"

bool network_broadcast_enabled();
bool debug_assert_if_has_external_host();

extern long g_network_port_out_of_band;
char const *k_network_message_packet_header = "blam";

/* ---------- public code */

bool c_network_message_gateway::initialize_gateway(
	c_network_link *link,
	c_network_message_type_collection const *message_types)
{
	bool success = true;

	match_assert(THIS_FILE, 38, link);
	match_assert(THIS_FILE, 39, message_types);

	m_link = link;
	m_link->attach_out_of_band(this);
	m_message_types = message_types;
	m_message_types->check_message_types();
	m_message_handler = NULL;
	m_outgoing_packet_pending = false;
	m_initialized = true;

	return success;
}

void c_network_message_gateway::attach_handler(
	c_network_message_handler *message_handler)
{
	m_message_handler = message_handler;
}

void c_network_message_gateway::destroy_gateway()
{
	if (m_initialized)
	{
		if (m_link != NULL)
		{
			m_link->attach_out_of_band(NULL);
			m_link = NULL;
		}
		m_message_handler = NULL;
		m_message_types = NULL;
		m_initialized = false;
	}
}

void c_network_message_gateway::send_pending_messages_to_address(
	transport_address const *outgoing_address)
{
	match_assert(THIS_FILE, 388, m_initialized);

	if (m_outgoing_packet_pending &&
		transport_address_equivalent(&m_outgoing_packet_address, outgoing_address, false))
	{
		send_all_pending_messages();
	}
}

unsigned long c_network_message_gateway::get_last_receive_time() const
{
	return m_last_receive_time;
}

bool c_network_message_gateway::receive_out_of_band_packet(
	transport_address const *incoming_address,
	c_bitstream *packet)
{
	bool parse_success = true;

	match_assert(THIS_FILE, 92, transport_address_valid(incoming_address));
	match_assert(THIS_FILE, 93, packet);

	packet->data_is_untrusted(true);
	packet->begin_reading();

	if (read_packet_header(packet))
	{
		packet->data_is_untrusted(false);

		while (packet->read_bool("has_message"))
		{
			long message_type;
			long message_size = 0;
			byte message_storage[k_network_message_maximum_size];

			parse_success = m_message_types->decode_message(packet, &message_type, &message_size, message_storage);
			if (!parse_success)
			{
				NETWORK_EVENT(_network_event_level_verbose, (
					"networking:messages:gateway:anomaly: failed to parse %d/%s %d-byte message from '%s'",
					message_type,
					m_message_types->get_message_type_name(message_type),
					message_size,
					transport_address_get_string(incoming_address)));
				break;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_verbose, (
					"networking:messages:gateway:receive: received %d/%s %d-byte message out-of-band from '%s'",
					message_type,
					m_message_types->get_message_type_name(message_type),
					message_size,
					transport_address_get_string(incoming_address)));

				m_last_receive_time = network_time_get();
				if (m_message_handler != NULL)
				{
					m_message_handler->handle_out_of_band_message(incoming_address, message_type, message_size, message_storage);
				}
			}
		}

		if (parse_success)
		{
			packet->finish_reading();
		}
	}
	else
	{
		parse_success = false;

		if (network_event_level_query(_network_event_level_verbose))
		{
			long index;
			long packet_length;
			byte const *packet_data = packet->get_data(&packet_length);
			char packetbuf[256];
			char stringbuf[256];

			csstrnzcpy(packetbuf, "", sizeof(packetbuf));
			for (index = 0; index < MIN(packet_length, 8); index++)
			{
				csnzappendf(packetbuf, sizeof(packetbuf), "%02X", packet_data[index]);
			}

			NETWORK_EVENT(_network_event_level_verbose, (
				"networking:messages:gateway:anomaly: foreign packet (%d bytes %s%s) from '%s'",
				packet_length,
				packet_length > 8 ? "beginning " : "",
				packetbuf,
				transport_address_to_string(incoming_address, NULL, stringbuf, sizeof(stringbuf), true, true)));
		}
	}

	packet->data_is_untrusted(false);

	return parse_success;
}

bool c_network_message_gateway::send_message_broadcast(
	long message_type,
	long message_size,
	void const *message_data)
{
	bool message_sent = false;
	transport_address address;

	if (network_broadcast_enabled())
	{
		transport_get_broadcast_address(&address, g_network_port_out_of_band);
		message_sent = send_message_directed(&address, message_type, message_size, message_data);
	}

	return message_sent;
}

bool c_network_message_gateway::send_message_directed(
	transport_address const *outgoing_address,
	long message_type,
	long message_size,
	void const *message_data)
{
	bool message_sent = false;
	long message_size_bits = 0;

	match_assert(THIS_FILE, 212, outgoing_address);
	match_assert(THIS_FILE, 213, transport_address_valid(outgoing_address));

	NETWORK_EVENT(_network_event_level_verbose, (
		"networking:messages:gateway:send_message_directed: sending %d-byte msg '%s' (%d) to '%s'",
		message_size,
		m_message_types ? m_message_types->get_message_type_name(message_type) : "???",
		message_type,
		transport_address_get_string(outgoing_address)));

	if (m_outgoing_packet_pending &&
		!transport_address_equivalent(&m_outgoing_packet_address, outgoing_address, false))
	{
		send_all_pending_messages();
	}

	while (!message_sent)
	{
		bool began_new_packet = false;

		if (!m_outgoing_packet_pending)
		{
			long packet_size = k_network_link_maximum_game_data_size;

			if (m_link->adjust_packet_size(true, 0, &packet_size))
			{
				match_assert(THIS_FILE, 239, !m_outgoing_packet.reading() && !m_outgoing_packet.writing());
				match_assert(THIS_FILE, 242, packet_size<=sizeof(m_outgoing_packet_storage));

				m_outgoing_packet.set_data(m_outgoing_packet_storage, packet_size);
				m_outgoing_packet.begin_writing(
					1,
					network_globals.bitstream_debug_mode,
					network_globals.enable_bitstream_structure_capture);

				m_outgoing_packet_address = *outgoing_address;
				m_outgoing_packet_pending = true;
				began_new_packet = true;

				write_packet_header();
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"networking:messages:gateway:send_message: unable to get packet size to send [tried %d bytes]",
					packet_size));
				break;
			}
		}

		match_assert(THIS_FILE, 262, m_outgoing_packet_pending);
		match_assert(THIS_FILE, 263, m_outgoing_packet.writing());
		match_assert(THIS_FILE, 264, !m_outgoing_packet.would_overflow(1));

		m_outgoing_packet.push_position();
		m_outgoing_packet.write_bool("has_message", true);

		{
			long bit_position = m_outgoing_packet.get_space_used_in_bits();
			m_message_types->encode_message(&m_outgoing_packet, message_type, message_size, message_data);
			message_size_bits = m_outgoing_packet.get_space_used_in_bits() - bit_position;
		}

		if (m_outgoing_packet.would_overflow(1))
		{
			if (began_new_packet)
			{
				m_outgoing_packet.pop_position(true);
				break;
			}

			m_outgoing_packet.pop_position(true);
			send_all_pending_messages();
		}
		else
		{
			m_outgoing_packet.pop_position(false);
			message_sent = true;
		}
	}

	if (!message_sent)
	{
		NETWORK_EVENT(_network_event_level_critical, (
			"networking:messages:gateway:send_message: message type '%s' size raw-bytes/enc-bits %d/%d doesn't fit in a packet and cannot be sent out-of-band",
			m_message_types->get_message_type_name(message_type),
			message_size,
			message_size_bits));
	}

	return message_sent;
}

void c_network_message_gateway::send_all_pending_messages()
{
	match_assert(THIS_FILE, 320, m_initialized);

	if (m_outgoing_packet_pending)
	{
		bool message_success = true;

		match_assert(THIS_FILE, 325, m_outgoing_packet.writing());
		match_assert(THIS_FILE, 328, !m_outgoing_packet.would_overflow(1));

		m_outgoing_packet.write_bool("has_message", false);
		m_outgoing_packet.finish_writing(NULL);

		if (m_outgoing_packet.begin_consistency_check())
		{
			message_success = read_packet_header(&m_outgoing_packet);
			if (!message_success)
			{
				NETWORK_EVENT(_network_event_level_critical, (
					"networking:messages:gateway:send_all_pending_messages: an outgoing message header is corrupt!"));
				debug_assert_if_has_external_host();
			}

			while (m_outgoing_packet.read_bool("has_message"))
			{
				long message_type;
				long message_size;
				byte message_storage[k_network_message_maximum_size];

				message_success = m_message_types->decode_message(&m_outgoing_packet, &message_type, &message_size, message_storage);
				if (!message_success)
				{
					NETWORK_EVENT(_network_event_level_critical, (
						"networking:messages:gateway:send_all_pending_messages: an outgoing message payload is corrupt!"));
					debug_assert_if_has_external_host();
					break;
				}
				m_message_types->dispose_message(message_type, message_size, message_storage);
			}

			m_outgoing_packet.finish_reading();
		}

		if (message_success)
		{
			m_link->send_out_of_band(&m_outgoing_packet, &m_outgoing_packet_address, NULL);
		}

		m_outgoing_packet_pending = false;
	}

	match_assert(THIS_FILE, 378, !m_outgoing_packet_pending);
	match_assert(THIS_FILE, 379, !m_outgoing_packet.reading() && !m_outgoing_packet.writing());
}

bool c_network_message_gateway::read_packet_header(
	c_bitstream *packet)
{
	bool header_error = false;

	match_assert(THIS_FILE, 404, packet);

	packet->push_structure("header", NONE, 0);

	char const *packet_header = k_network_message_packet_header;

	for (long header_character_index = 0; packet_header[header_character_index] != '\0'; header_character_index++)
	{
		char header_character = (char)packet->read_integer("header_char", 8);
		if (header_character != packet_header[header_character_index])
		{
			header_error = true;
		}
	}

	packet->pop_structure("header", NONE);

	return !header_error && !packet->error_occurred();
}

void c_network_message_gateway::write_packet_header()
{
	match_assert(THIS_FILE, 441, m_outgoing_packet_pending);

	m_outgoing_packet.push_structure("header", NONE, 0);

	char const *packet_header = k_network_message_packet_header;

	for (long header_character_index = 0; packet_header[header_character_index] != '\0'; header_character_index++)
	{
		m_outgoing_packet.write_integer("header_char", (unsigned long)packet_header[header_character_index], 8);
	}

	m_outgoing_packet.pop_structure("header", NONE);
}
