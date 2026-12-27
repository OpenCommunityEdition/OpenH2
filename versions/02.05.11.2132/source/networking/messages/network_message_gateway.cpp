/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_link.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/network_constants.h"
#include "networking/network_globals.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\messages\\network_message_gateway.cpp"

/* ---------- globals */

#ifdef DEBUG
char const *k_network_message_packet_header = "blam";
char const *k_network_message_experimental_packet_header = "bexp";
#endif

/* ---------- public code */

bool c_network_message_gateway::initialize_gateway(c_network_link *link, c_network_message_type_collection const *message_types)
{
	bool success = true;

	match_assert(THIS_FILE, 35, link);
	match_assert(THIS_FILE, 36, message_types);

	match_assert(THIS_FILE, 39, k_network_gateway_outgoing_packet_buffer_size <= transport_get_packet_maximum_payload(_transport_type_udp));

	m_link = link;
	m_link->attach_out_of_band(this);
	m_message_types = message_types;
	m_message_types->check_message_types();
	m_message_handler = NULL;
	m_outgoing_packet_pending = false;
	m_initialized = true;

	return success;
}

void c_network_message_gateway::attach_handler(c_network_message_handler *message_handler)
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

bool c_network_message_gateway::receive_out_of_band_packet(transport_address const *incoming_address, c_bitstream *packet)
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
			long message_type = NONE;
			long message_size = 0;
			byte message_storage[k_network_message_maximum_size];

			parse_success = m_message_types->decode_message(packet, &message_type, &message_size, message_storage);
			if (!parse_success)
			{
				if (network_globals.enable_traffic_warnings)
				{
					error(_error_silent, "### NET failed to parse %s %d-byte message from '%s'",
						m_message_types->get_message_type_name(message_type),
						message_size,
						transport_address_get_string(incoming_address));
				}
				break;
			}
			else
			{
				if (false)
				{
					char stringbuf[256];
					error(_error_silent, "### NET message received (type %d size %d) from '%s'",
						message_type,
						message_size,
						transport_address_to_string(incoming_address, stringbuf, sizeof(stringbuf), false, false));
				}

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

		if (false)
		{
			long index;
			long packet_length;
			byte const *packet_data = packet->get_data(&packet_length);
			char packetbuf[256];
			char stringbuf[256];

			strcpy(packetbuf, "");
			for (index = 0; index < MIN(packet_length, 8); index++)
			{
				char bytebuf[4];
				csnzprintf(bytebuf, sizeof(bytebuf), "%02X", packet_data[index]);
				strcat(packetbuf, bytebuf);
			}

			error(_error_silent, "### NET foreign packet (%d bytes %s%s) from '%s'",
				packet_length,
				packet_length > 8 ? "beginning " : "",
				packetbuf,
				transport_address_to_string(incoming_address, stringbuf, sizeof(stringbuf), true, true));
		}
	}

	packet->data_is_untrusted(false);

	return parse_success;
}

bool c_network_message_gateway::send_message_broadcast(long message_type, long message_size, void const *message_data)
{
	transport_address address;

	transport_get_broadcast_address(&address, k_network_port_out_of_band);

	return send_message_directed(&address, message_type, message_size, message_data);
}

bool c_network_message_gateway::send_message_directed(transport_address const *outgoing_address, long message_type, long message_size, void const *message_data)
{
	bool message_sent = false;

	match_assert(THIS_FILE, 203, outgoing_address);

	if (m_outgoing_packet_pending &&
		!transport_address_equivalent(&m_outgoing_packet_address, outgoing_address, false))
	{
		send_pending_messages();
	}

	while (!message_sent)
	{
		bool began_new_packet = false;

		if (!m_outgoing_packet_pending)
		{
			m_outgoing_packet.set_data(m_outgoing_packet_storage, sizeof(m_outgoing_packet_storage));
			m_outgoing_packet.begin_writing(1, network_globals.bitstream_debug_mode);

			m_outgoing_packet_address = *outgoing_address;
			m_outgoing_packet_pending = true;
			began_new_packet = true;

			write_packet_header();
		}

		match_assert(THIS_FILE, 230, !m_outgoing_packet.would_overflow(1));

		m_outgoing_packet.push_position();
		m_outgoing_packet.write_bool("has_message", true);
		m_message_types->encode_message(&m_outgoing_packet, message_type, message_size, message_data);

		if (m_outgoing_packet.would_overflow(1))
		{
			if (began_new_packet)
			{
				break;
			}

			m_outgoing_packet.pop_position(true);
			send_pending_messages();
		}
		else
		{
			m_outgoing_packet.pop_position(false);
			message_sent = true;
		}
	}

	match_vwarn(THIS_FILE, 267, message_sent, "c_network_message_gateway::send_message: message could not be made to fit in a packet");

	return message_sent;
}

void c_network_message_gateway::send_pending_messages()
{
	match_assert(THIS_FILE, 276, m_initialized);

	if (m_outgoing_packet_pending)
	{
		bool message_success = true;

		match_assert(THIS_FILE, 281, m_outgoing_packet.writing());
		match_assert(THIS_FILE, 284, !m_outgoing_packet.would_overflow(1));

		m_outgoing_packet.write_bool("has_message", false);
		m_outgoing_packet.finish_writing(NULL);

		if (m_outgoing_packet.begin_consistency_check())
		{
			message_success = read_packet_header(&m_outgoing_packet);
			match_vwarn(THIS_FILE, 295, message_success, "c_network_message_gateway::send_pending_messages - an outgoing message header is corrupt!");

			while (m_outgoing_packet.read_bool("has_message"))
			{
				long message_type;
				long message_size;
				byte message_storage[k_network_message_maximum_size];

				message_success = m_message_types->decode_message(&m_outgoing_packet, &message_type, &message_size, message_storage);
				if (!message_success)
				{
					match_vwarn(THIS_FILE, 307, false, "c_network_message_gateway::send_pending_messages - an outgoing message payload is corrupt!");
					break;
				}
			}

			if (message_success)
			{
				m_outgoing_packet.finish_reading();
			}
		}

		if (message_success)
		{
			m_link->send_out_of_band(&m_outgoing_packet, &m_outgoing_packet_address);
		}

		m_outgoing_packet_pending = false;
	}
}

bool c_network_message_gateway::read_packet_header(c_bitstream *packet)
{
	bool header_error = false;

	match_assert(THIS_FILE, 336, packet);

	packet->read_identifier("header");

#ifdef DEBUG
	char const *packet_header = network_globals.use_experimental_packets ?
		k_network_message_experimental_packet_header :
		k_network_message_packet_header;

	for (long header_character_index = 0; packet_header[header_character_index] != '\0'; header_character_index++)
	{
		char header_character = (char)packet->read_integer("header_char", 8);
		if (header_character != packet_header[header_character_index])
		{
			header_error = true;
		}
	}
#endif

	return !header_error && !packet->error_occurred();
}

void c_network_message_gateway::write_packet_header()
{
	match_assert(THIS_FILE, 363, m_outgoing_packet_pending);

	m_outgoing_packet.write_identifier("header");

#ifdef DEBUG
	char const *packet_header = network_globals.use_experimental_packets ?
		k_network_message_experimental_packet_header :
		k_network_message_packet_header;

	for (long header_character_index = 0; packet_header[header_character_index] != '\0'; header_character_index++)
	{
		m_outgoing_packet.write_integer("header_char", (unsigned long)packet_header[header_character_index], 8);
	}
#endif
}
