#ifndef __NETWORK_STREAM_H__
#define __NETWORK_STREAM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

#include <stdio.h>

/* ---------- forward declarations */

struct transport_address;
struct transport_endpoint;

/* ---------- types */

/* A connection over TCP that is read and written without blocking. The program names the class and its functions in assertions and events; the members and constants are ours. */
class c_network_stream
{
public:
	enum e_operation
	{
		_operation_read = 0,
		_operation_write,
		k_operation_count
	};

	enum e_result
	{
		_result_invalid = 0,
		_result_idle,
		_result_pending,
		_result_complete,
		_result_error,
		_result_closed_by_peer
	};

	c_network_stream(word port);
	c_network_stream(c_network_stream const &listening_stream, transport_endpoint *endpoint);
	~c_network_stream();

	bool open_server_side();
	bool open_client_side(transport_address const *address);
	void close();
	c_network_stream *accept();
	e_result ready_for_io();
	e_result start_io(long operation, void *buffer, long size);
	e_result poll_io(long operation);

private:
	enum e_state
	{
		_state_closed = 0,
		_state_listening,
		_state_accepted,
		_state_connecting,
		_state_connected
	};

	struct s_pending_io
	{
		s_pending_io()
		{
			clear();
		}

		void clear()
		{
			buffer = NULL;
			bytes_transferred = 0;
			bytes_total = 0;
		}

		byte *buffer;
		long bytes_transferred;
		long bytes_total;
	};

	void log(char const *format, ...);

	transport_endpoint *m_endpoint;
	long m_state;
	word m_port;
	s_pending_io m_pending_io[k_operation_count];
	FILE *m_log_file;
	unsigned long m_connect_timestamp;
};

#endif // __NETWORK_STREAM_H__
