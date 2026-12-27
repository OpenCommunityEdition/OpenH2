/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "toolbox/communication_packet_manager.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\toolbox\\communication_packet_manager.cpp"

/* ---------- code */

c_communication_packet_encoder::c_communication_packet_encoder(char const *name, data_packet_group_definition *packet_group, unsigned long signature, long version) :
	c_communication_packet_protocol(name, packet_group, signature, version)
{
	data_packet_group_initialize(m_packet_group);
}

bool c_communication_packet_encoder::encode_packet(long packet_type, void *packet, long payload_size, void const *payload, void *out_packet_buffer, long *out_packet_length, long maximum_packet_length)
{
	bool success = false;

	match_assert(THIS_FILE, 28, out_packet_buffer);
	match_assert(THIS_FILE, 29, out_packet_length);

	char encoded_packet[k_maximum_encoded_communication_packet_size];
	short encoded_packet_size = (short)maximum_packet_length;

	if (data_packet_group_encode_packet(m_packet_group, packet, encoded_packet, &encoded_packet_size, (short)packet_type, (short)m_version))
	{
		char packet_header[k_maximum_communication_packet_header_length + 1];
		char tag_string[8];
		long total_size;
		long header_length;

		match_assert(THIS_FILE, 37, IN_RANGE(encoded_packet_size, 0, k_maximum_encoded_communication_packet_size));
		match_assert(THIS_FILE, 38, out_packet_buffer);
		match_assert(THIS_FILE, 41, ((payload_size == 0) && (payload == NULL)) || (IN_RANGE(payload_size, 0, k_maximum_communication_payload_size) && (payload != NULL)));

		total_size = encoded_packet_size + payload_size;
		tag_to_string(m_signature, tag_string);
		header_length = _snprintf(packet_header, sizeof(packet_header), "%c%c%c%c%c%d:%d%c", '>', tag_string[0], tag_string[1], tag_string[2], tag_string[3], total_size, payload_size, '/');

		if (header_length + encoded_packet_size + payload_size <= maximum_packet_length)
		{
			csmemcpy(out_packet_buffer, packet_header, header_length);
			csmemcpy((char *)out_packet_buffer + header_length, encoded_packet, encoded_packet_size);
			if (payload_size > 0)
			{
				csmemcpy((char *)out_packet_buffer + header_length + encoded_packet_size, payload, payload_size);
			}

			*out_packet_length = header_length + encoded_packet_size + payload_size;
			success = true;
		}
	}
	else
	{
		error(_error_silent, "### ERROR %s couldn't encode packet type %d (%s)", m_name, packet_type, data_packet_groups_get_error());
	}

	return success;
}

c_communication_packet_manager::c_communication_packet_manager(char const *name, data_packet_group_definition *packet_group, unsigned long signature, long version, communication_packet_proc packet_proc) :
	c_communication_packet_protocol(name, packet_group, signature, version),
	m_packet_proc(packet_proc),
	m_header_length(0),
	m_packet_total_size(0),
	m_packet_payload_size(0),
	m_packet_received(0)
{
	data_packet_group_initialize(m_packet_group);
}

bool c_communication_packet_manager::receive(char const *buffer, long buffer_length)
{
	long buffer_position;

	match_assert(THIS_FILE, 100, buffer);
	match_assert(THIS_FILE, 101, buffer_length > 0);

	buffer_position = 0;

	while (buffer_position < buffer_length)
	{
		while (buffer_position < buffer_length && m_packet_total_size == 0)
		{
			char character = buffer[buffer_position++];

			if (character == '>')
			{
				m_header_length = 0;
			}
			else if (character == '/' && m_header_length > 0)
			{
				m_header[m_header_length] = 0;

				if (m_header[0] == '>' && string_to_tag(&m_header[1]) == m_signature)
				{
					char *size_string = &m_header[5];
					char *payload_size_string = strchr(size_string, ':');
					long payload_size = 0;
					long total_size = atoi(size_string);

					if (payload_size_string)
					{
						payload_size = atoi(payload_size_string + 1);
					}

					long encoded_size = total_size - payload_size;

					if (IN_RANGE(encoded_size, 0, k_maximum_encoded_communication_packet_size) && payload_size < k_maximum_communication_payload_size)
					{
						m_packet_total_size = total_size;
						m_packet_payload_size = payload_size;
						m_packet_received = 0;
					}
				}

				m_header_length = NONE;
			}

			if (m_header_length >= 0)
			{
				if (m_header_length >= k_maximum_communication_packet_header_length)
				{
					reset();
				}
				else
				{
					m_header[m_header_length++] = character;
				}
			}
		}

		if (m_packet_total_size > 0)
		{
			long add_length = MIN(m_packet_total_size - m_packet_received, buffer_length - buffer_position);

			match_assert(THIS_FILE, 180, m_packet_received + add_length <= k_maximum_encoded_communication_packet_size + k_maximum_communication_payload_size);
			csmemcpy(&m_packet[m_packet_received], &buffer[buffer_position], add_length);
			buffer_position += add_length;
			m_packet_received += add_length;

			match_assert(THIS_FILE, 186, m_packet_received <= m_packet_total_size);
			if (m_packet_received == m_packet_total_size)
			{
				char decoded_packet[k_maximum_encoded_communication_packet_size];
				short packet_type;
				short packet_version;
				long encoded_packet_length = m_packet_total_size - m_packet_payload_size;
				short encoded_packet_size = (short)encoded_packet_length;

				if (data_packet_group_decode_packet(m_packet_group, decoded_packet, m_packet, &encoded_packet_size, &packet_type, &packet_version, 0))
				{
					void const *payload = m_packet_payload_size == 0 ? NULL : &m_packet[encoded_packet_length];

					if (packet_version != m_version)
					{
						error(_error_silent, "### ERROR %s client received packet of wrong version (%d != %d)", m_name, packet_version, m_version);
					}
					else
					{
						m_packet_proc(packet_type, decoded_packet, m_packet_payload_size, payload);
					}
				}
				else
				{
					char const *error_string = data_packet_groups_get_error();

					error(_error_silent, "### ERROR %s client couldn't decode packet; reason '%s'", m_name, error_string ? error_string : "unknown");
				}

				reset();
			}
		}
	}

	return true;
}
