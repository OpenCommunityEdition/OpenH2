/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "networking/network_event.h"
#include "networking/tools/http_client.h"
#include "networking/tools/http_stream.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_endpoint_winsock.h"
#include "networking/transport/winsockx.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\tools\\http_client.cpp"

/* ---------- public code */

c_http_client::c_http_client()
{
	csmemset(m_endpoint_storage, 0, sizeof(m_endpoint_storage));
	m_endpoint = (transport_endpoint *)m_endpoint_storage;
	m_current_state = _upload_state_none;
	transport_register_transition_functions(NULL, transport_shutdown, NULL, this);
}

void c_http_client::submit_buffer(
	byte const *buffer,
	long buffer_length,
	char const *filename,
	char const *content_type)
{
	match_assert(THIS_FILE, 40, buffer);
	match_assert(THIS_FILE, 41, content_type);

	m_upload_stream.set_source_as_buffer(buffer, buffer_length);
	m_upload_stream.set_content_type(content_type);
	if (filename != NULL)
	{
		m_upload_stream.set_filename(filename);
	}
}

void c_http_client::submit_file(
	s_file_reference *file,
	char const *filename,
	char const *content_type)
{
	match_assert(THIS_FILE, 59, file);
	match_assert(THIS_FILE, 60, content_type);

	m_upload_stream.set_source_as_file(file);
	m_upload_stream.set_content_type(content_type);
	if (filename != NULL)
	{
		m_upload_stream.set_filename(filename);
	}
}

void c_http_client::clear_headers()
{
	m_upload_stream.clear_headers();
}

void c_http_client::add_header(
	char const *key,
	char const *value)
{
	match_assert(THIS_FILE, 85, key);
	match_assert(THIS_FILE, 86, value);

	m_upload_stream.add_header(key, value);
}

bool c_http_client::is_started()
{
	return m_current_state != _upload_state_none;
}

bool c_http_client::is_connected()
{
	return m_current_state == _upload_state_sending || m_current_state == _upload_state_receiving;
}

long c_http_client::get_upload_position()
{
	return m_upload_stream.get_position();
}

long c_http_client::get_upload_length()
{
	return m_upload_stream.get_length();
}

bool c_http_client::start(
	long ip_address,
	unsigned short port,
	char const *url,
	bool raw_xbox_socket)
{
	bool success = false;

	match_assert(THIS_FILE, 125, url);
	match_assert(THIS_FILE, 126, m_current_state == _upload_state_none);
	match_assert(THIS_FILE, 127, m_socket_count == 0);

	m_address.address_length = sizeof(unsigned long);
	m_address.address.ipv4_address = ntohl((unsigned long)ip_address);
	m_address.port = ntohs(port);
	get_ip_address_string(ip_address, &m_ip_address_string);
	if (transport_address_valid(&m_address))
	{
		transport_endpoint_setup(m_endpoint, _transport_type_tcp);
		if (raw_xbox_socket)
		{
			SET_BIT(m_endpoint->flags, _endpoint_alpha, true);
		}
		if (start_connect())
		{
			m_upload_stream.set_url(url);
			success = true;
		}
	}
	return success;
}

bool c_http_client::stop()
{
	bool success = true;

	if (m_current_state != _upload_state_none)
	{
		if (!m_upload_stream.reset())
		{
			success = false;
		}

		match_assert(THIS_FILE, 169, m_socket_count == 1);
		transport_endpoint_disconnect(m_endpoint);
		m_socket_count--;
		m_current_state = _upload_state_none;
	}
	return success;
}

bool c_http_client::reset()
{
	bool success = false;
	bool was_started = is_started();

	if (stop())
	{
		if (was_started)
		{
			if (start_connect())
			{
				success = true;
			}
		}
		else
		{
			success = true;
		}
	}
	return success;
}

bool c_http_client::do_work(
	bool *upload_complete)
{
	bool success = false;

	match_assert(THIS_FILE, 208, upload_complete);
	*upload_complete = false;

	if (m_current_state == _upload_state_connecting)
	{
		bool is_connected = false;
		if (transport_endpoint_async_is_connected(m_endpoint, &is_connected))
		{
			success = true;
			if (is_connected)
			{
				m_current_state = _upload_state_sending;
			}
		}
	}
	else if (m_current_state == _upload_state_sending)
	{
		if (send_data())
		{
			success = true;
		}
		else
		{
			error(_error_silent, "send_data() failed in c_http_client::do_work()");
		}
	}
	else if (m_current_state == _upload_state_receiving)
	{
		if (receive_data(upload_complete))
		{
			success = true;
		}
		else
		{
			error(_error_silent, "receive_data() failed in c_http_client::do_work()");
		}
	}
	else
	{
		match_vassert(THIS_FILE, 249, false, "c_http_client::do_work: not in a valid state");
	}

	if (!success || *upload_complete)
	{
		stop();
	}

	match_vassert(THIS_FILE, 258, !*upload_complete || success, "upload_complete should only be set on success.");
	return success;
}

bool c_http_client::start_connect()
{
	bool success = false;

	match_assert(THIS_FILE, 270, m_current_state == _upload_state_none);
	match_assert(THIS_FILE, 271, m_address.address_length == sizeof(unsigned long));
	match_assert(THIS_FILE, 272, m_address.address.ipv4_address != 0 && m_address.port != 0);
	match_assert(THIS_FILE, 273, m_socket_count == 0);

	if (transport_endpoint_async_connect(m_endpoint, &m_address))
	{
		m_socket_count++;
		m_current_state = _upload_state_connecting;
		success = true;
	}
	else
	{
		transport_endpoint_disconnect(m_endpoint);
		error(
			_error_silent,
			"transport_endpoint_async_connect() failed in start_connect() to %s.  ",
			m_ip_address_string.get_string());
	}
	return success;
}

bool c_http_client::parse_http_response(
	byte const *buffer,
	bool *completed_successfully)
{
	bool success = false;
	c_static_string<k_http_response_size> response((char const *)buffer);

	match_assert(THIS_FILE, 300, buffer);
	match_assert(THIS_FILE, 301, m_current_state == _upload_state_receiving);

	char const *content_length_header = "Content-Length: ";
	long index = response.index_of(content_length_header);

	match_assert(THIS_FILE, 306, completed_successfully);
	*completed_successfully = false;

	if (index != NONE)
	{
		index += strlen(content_length_header);
		long end_of_line = response.next_index_of("\r\n", index);
		if (end_of_line != NONE)
		{
			c_static_string<k_http_response_size> content_length_value;
			if (response.substring(index, end_of_line - index, &content_length_value))
			{
				c_static_string<k_http_response_size> body;
				long content_length = atoi(content_length_value);
				long body_index = end_of_line + 4;
				if (response.substring(body_index, content_length, &body))
				{
					success = true;
					*completed_successfully = body.is_equal("DONE");
				}
			}
		}
	}
	return success;
}

bool c_http_client::send_data()
{
	bool success = true;
	short bytes_written = 0;

	match_assert(THIS_FILE, 342, m_current_state == _upload_state_sending);

	while (success)
	{
		long old_position = m_upload_stream.get_position();
		long bytes_read = 0;
		byte send_buffer[k_send_buffer_size];

		success = false;
		if (m_upload_stream.read(send_buffer, k_send_buffer_size, &bytes_read))
		{
			match_assert(THIS_FILE, 356, IN_RANGE(bytes_read, 0, SHORT_MAX-1));
			if (bytes_read == 0)
			{
				bytes_written = 0;
			}
			else
			{
				bytes_written = transport_endpoint_write(m_endpoint, send_buffer, (short)bytes_read);
			}

			if (bytes_written >= 0)
			{
				success = true;
				if (bytes_written < bytes_read)
				{
					m_upload_stream.set_position(old_position + bytes_written);
				}
				if (m_upload_stream.at_end())
				{
					m_response_buffer_count = 0;
					m_current_state = _upload_state_receiving;
					break;
				}
			}
			else if (bytes_written == _transport_readwrite_error_would_block)
			{
				m_upload_stream.set_position(old_position);
				success = true;
				break;
			}
			else
			{
				error(
					_error_silent,
					"c_http_client::send_data: transport_endpoint_write() failed with error code %d in async_upload_block()",
					bytes_written);
			}
		}
		else
		{
			error(
				_error_silent,
				"c_http_client::send_data: m_upload_stream::read failed from %s",
				m_ip_address_string.get_string());
		}
	}
	return success;
}

bool c_http_client::receive_data(
	bool *completed_successfully)
{
	bool success = false;

	match_assert(THIS_FILE, 412, m_current_state == _upload_state_receiving);

	long bytes_read = 0;
	byte *position = &m_response_buffer[m_response_buffer_count];

	match_assert(THIS_FILE, 417, completed_successfully);
	*completed_successfully = false;

	bytes_read = transport_endpoint_read(
		m_endpoint,
		position,
		(short)(k_http_response_size - m_response_buffer_count - 1));
	if (bytes_read > 0)
	{
		bool headers_complete = false;

		m_response_buffer_count += bytes_read;
		m_response_buffer[m_response_buffer_count] = '\0';
		if (parse_http_response(m_response_buffer, &headers_complete))
		{
			if (headers_complete)
			{
				success = true;
				*completed_successfully = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"c_http_client::receive_data: Received an unexpected response from %s.",
					m_ip_address_string.get_string()));
			}
		}
		else if (m_response_buffer_count >= k_http_response_size - 1)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"c_http_client::receive_data: The response from %s is too big to fit in the buffer.  This is probably a misconfiguration on the server.",
				m_ip_address_string.get_string()));
		}
		else
		{
			success = true;
		}
	}
	else if (bytes_read == _transport_readwrite_error_would_block)
	{
		success = true;
	}
	else if (bytes_read == _transport_readwrite_error_endpoint_closed)
	{
		error(
			_error_silent,
			"c_http_client::receive_data: transport_endpoint_write() because %s closed the socket.",
			m_ip_address_string.get_string());
	}
	else
	{
		error(
			_error_silent,
			"c_http_client::receive_data: transport_endpoint_write() failed to %s with error code %d in async_upload_block()",
			m_ip_address_string.get_string(),
			bytes_read);
	}
	return success;
}

void c_http_client::get_ip_address_string(
	long ip_address,
	c_static_string<16> *ip_string)
{
	ip_string->clear();
	ip_string->print(
		"%d.%d.%d.%d",
		(byte)ip_address,
		(byte)(ip_address >> 8),
		(byte)(ip_address >> 16),
		(byte)(ip_address >> 24));
}

void c_http_client::transport_shutdown(
	void *context)
{
	c_http_client *client = (c_http_client *)context;

	match_assert(THIS_FILE, 486, client);
	client->stop();
}
