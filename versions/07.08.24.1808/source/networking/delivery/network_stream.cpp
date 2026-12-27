/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "networking/delivery/network_stream.h"
#include "networking/network_event.h"
#include "networking/network_time.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_endpoint_winsock.h"

#include <stdarg.h>
#include <stdio.h>

/* ---------- constants */

enum
{
	k_network_stream_buffer_size = 0x20000,
};

static unsigned long const k_network_stream_connect_timeout_msec = 10000;

/* ---------- macros */

#define THIS_FILE "..\\networking\\delivery\\network_stream.cpp"

/* ---------- public code */

c_network_stream::c_network_stream(
	word port) :
	m_state(_state_closed),
	m_port(port)
{
	m_endpoint = transport_endpoint_create(_transport_type_tcp);
	match_vassert(THIS_FILE, 21, m_endpoint, "c_network_stream: failed to create transport endpoint");
	m_log_file = NULL;
}

c_network_stream::c_network_stream(
	c_network_stream const &listening_stream,
	transport_endpoint *endpoint) :
	m_endpoint(endpoint),
	m_state(_state_accepted),
	m_port(listening_stream.m_port)
{
	m_log_file = NULL;
}

c_network_stream::~c_network_stream()
{
	if (m_endpoint != NULL)
	{
		transport_endpoint_delete(m_endpoint);
	}
}

bool c_network_stream::open_server_side()
{
	transport_address address;

	NETWORK_EVENT(_network_event_level_message, ("stream: closing before open"));
	close();

	bool success = m_endpoint != NULL;
	transport_get_listen_address(&address, m_port);

	success = success && transport_endpoint_bind(m_endpoint, &address);
	success = success && transport_endpoint_listen(m_endpoint);
	success = success && transport_endpoint_set_blocking(m_endpoint, false);
	success = success && transport_endpoint_set_option_value(m_endpoint, _transport_endpoint_option_send_buffer_size, k_network_stream_buffer_size);

	if (success)
	{
		m_state = _state_listening;
	}
	else
	{
		transport_endpoint_disconnect(m_endpoint);
	}

	NETWORK_EVENT(_network_event_level_message, ("stream: open_server_side: success %d", success));
	log("open_server_side");

	return success;
}

bool c_network_stream::open_client_side(
	transport_address const *address)
{
	bool success = false;
	transport_address remote_address;

	NETWORK_EVENT(_network_event_level_message, ("stream: closing before open_client_side"));
	close();

	csmemcpy(&remote_address, address, sizeof(remote_address));
	remote_address.port = m_port;

	if (transport_endpoint_async_connect(m_endpoint, &remote_address) &&
		transport_endpoint_set_option_value(m_endpoint, _transport_endpoint_option_recv_buffer_size, k_network_stream_buffer_size))
	{
		success = true;
		m_connect_timestamp = network_time_get();
		NETWORK_EVENT(_network_event_level_message, ("stream: open_client_side: success"));
		m_state = _state_connecting;
	}
	else
	{
		transport_endpoint_disconnect(m_endpoint);
		NETWORK_EVENT(_network_event_level_message, ("stream: open_client_side: transport_async_endpoint_connect failed"));
	}

	/* the original logs the name of the other function here */
	log("open_server_side");

	return success;
}

void c_network_stream::close()
{
	NETWORK_EVENT(_network_event_level_message, ("stream: close"));

	if (m_endpoint != NULL)
	{
		m_pending_io[_operation_read].clear();
		m_pending_io[_operation_write].clear();
		transport_endpoint_disconnect(m_endpoint);
		m_state = _state_closed;
	}

	log("close");
}

c_network_stream *c_network_stream::accept()
{
	c_network_stream *stream = NULL;

	if (m_state == _state_listening)
	{
		transport_endpoint *endpoint = transport_endpoint_accept(m_endpoint);

		if (endpoint != NULL)
		{
			stream = new c_network_stream(*this, endpoint);

			if (stream == NULL)
			{
				match_vassert(THIS_FILE, 244, false, "c_network_stream: out of memory, dropped incoming connection into bit bucket");
				transport_endpoint_delete(endpoint);
			}
		}
	}

	return stream;
}

c_network_stream::e_result c_network_stream::start_io(
	long operation,
	void *buffer,
	long size)
{
	e_result result = _result_invalid;

	if (operation != _operation_read && operation != _operation_write)
	{
		match_vassert(THIS_FILE, 266, false, "c_network_stream::start_io: invalid operation (neither read nor write)");
	}
	else if (ready_for_io() == _result_invalid)
	{
		match_vassert(THIS_FILE, 270, false, "c_network_stream::start_io: called when stream is not yet ready for io");
	}
	else
	{
		s_pending_io *pending_io = &m_pending_io[operation];

		if (pending_io->buffer != NULL)
		{
			match_vassert(THIS_FILE, 278, false, "c_network_stream::start_io: there is already io pending");
		}
		else
		{
			pending_io->buffer = (byte *)buffer;
			pending_io->bytes_transferred = 0;
			pending_io->bytes_total = size;
			result = poll_io(operation);
		}
	}

	log("start_io(%s,%d)", operation == _operation_read ? "read" : "write", size);

	return result;
}

c_network_stream::e_result c_network_stream::poll_io(
	long operation)
{
	e_result result = _result_idle;

	log("poll_io(%s)", operation == _operation_read ? "read" : "write");

	if (operation != _operation_read && operation != _operation_write)
	{
		match_vassert(THIS_FILE, 309, false, "c_network_stream::poll_io: invalid operation (neither read nor write)");
		result = _result_invalid;
	}
	else
	{
		s_pending_io *pending_io = &m_pending_io[operation];

		if (pending_io->buffer != NULL)
		{
			result = _result_pending;
			long bytes_requested = pending_io->bytes_total - pending_io->bytes_transferred;
			long bytes_left = bytes_requested;
			long bytes_processed = 0;
			log("poll_io: %d bytes left", bytes_left);

			while (bytes_left != 0)
			{
				long bytes;

				switch (operation)
				{
				case _operation_read:
					bytes = transport_endpoint_read(m_endpoint, pending_io->buffer + pending_io->bytes_transferred, bytes_left);
					break;
				case _operation_write:
					bytes = transport_endpoint_write(m_endpoint, pending_io->buffer + pending_io->bytes_transferred, bytes_left);
					break;
				}

				if (bytes > 0)
				{
					log("poll_io: %d bytes to/from API", bytes);
					pending_io->bytes_transferred += bytes;
					bytes_left -= bytes;
					bytes_processed += bytes;
				}
				else if (bytes == 0)
				{
					log("poll_io: 0 bytes");
					break;
				}
				else
				{
					log("poll_io: error %d", bytes);
					if (bytes != _transport_readwrite_error_would_block || bytes_processed == 0)
					{
						bytes_processed = bytes;
					}
					break;
				}
			}

			switch (bytes_processed)
			{
			case _transport_readwrite_error_endpoint_closed:
				NETWORK_EVENT(_network_event_level_message, ("stream: poll_io: connection closed by peer"));
				match_vassert(THIS_FILE, 369, operation == _operation_read, "c_network_stream::poll_io: got 0 bytes back on a non-read operation");
				close();
				result = _result_closed_by_peer;
				break;
			case _transport_write_error_unreachable:
			case _transport_readwrite_error_unknown:
				NETWORK_EVENT(_network_event_level_message, ("stream: poll_io: connection closed because of error from transport"));
				close();
				result = _result_error;
				break;
			case _transport_readwrite_error_would_block:
				break;
			default:
				if (bytes_processed == bytes_requested)
				{
					result = _result_complete;
					pending_io->clear();
				}
				break;
			}
		}
	}

	log("poll_io: done");

	return result;
}

c_network_stream::e_result c_network_stream::ready_for_io()
{
	e_result result;

	switch (m_state)
	{
	case _state_accepted:
	case _state_connected:
		result = _result_complete;
		break;
	case _state_connecting:
	{
		bool connected;

		if (transport_endpoint_async_is_connected(m_endpoint, &connected))
		{
			if (connected && transport_endpoint_connected(m_endpoint))
			{
				m_state = _state_connected;
				result = _result_complete;
			}
			else if (network_time_since(m_connect_timestamp) > k_network_stream_connect_timeout_msec)
			{
				NETWORK_EVENT(_network_event_level_message, ("stream: ready_for_io: closing due to connect timeout"));
				close();
				result = _result_error;
			}
			else
			{
				result = _result_pending;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("stream: ready_for_io: closing due to error from transport"));
			close();
			result = _result_error;
		}
		break;
	}
	default:
		NETWORK_EVENT(_network_event_level_message, ("stream: ready_for_io: called on invalid stream state, closing"));
		result = _result_invalid;
		break;
	}

	return result;
}

/* ---------- private code */

void c_network_stream::log(
	char const *format,
	...)
{
	if (m_log_file != NULL)
	{
		static unsigned long start_milliseconds = 0;
		va_list arguments;

		if (start_milliseconds == 0)
		{
			start_milliseconds = GetTickCount();
		}

		fprintf(m_log_file, "%08u | ", GetTickCount() - start_milliseconds);
		va_start(arguments, format);
		vfprintf(m_log_file, format, arguments);
		va_end(arguments);
		fprintf(m_log_file, "\n");
	}
}
