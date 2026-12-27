/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/packet_pipe.h"

/* ---------- constants */

enum
{
	k_packet_pipe_timeout = 50,
	k_maximum_pipe_packet_size = k_maximum_encoded_communication_packet_size + k_maximum_communication_payload_size + 32
};

/* ---------- prototypes */

CString get_pipe_path(char const* pipe_name);

/* ---------- code */

bool c_packet_pipe_server::valid() const
{
	return m_pipe != INVALID_HANDLE_VALUE;
}

void c_packet_pipe_server::begin_operation()
{
	if (m_pipe != INVALID_HANDLE_VALUE)
	{
		csmemset(&m_overlapped, 0, sizeof(m_overlapped));
		ResetEvent(m_event);
		m_overlapped.hEvent = m_event;

		if (m_connected)
		{
			unsigned long bytes_read;

			if (!ReadFile(m_pipe, m_buffer, sizeof(m_buffer), &bytes_read, &m_overlapped) && GetLastError() != ERROR_IO_PENDING)
			{
				DisconnectNamedPipe(m_pipe);
				m_connected = false;
				begin_operation();
			}
		}
		else
		{
			ConnectNamedPipe(m_pipe, &m_overlapped);

			if (GetLastError() == ERROR_PIPE_CONNECTED)
			{
				m_connected = true;
				begin_operation();
			}
		}
	}
}

void c_packet_pipe_server::update()
{
	if (m_pipe != INVALID_HANDLE_VALUE)
	{
		unsigned long bytes_transferred = 0;

		if (GetOverlappedResult(m_pipe, &m_overlapped, &bytes_transferred, FALSE))
		{
			if (!m_connected)
			{
				m_connected = true;
				begin_operation();
			}
			else
			{
				receive(m_buffer, bytes_transferred);
				begin_operation();
			}
		}
	}
}

bool c_packet_pipe_server::wait() const
{
	return WaitForSingleObject(m_event, INFINITE) == WAIT_OBJECT_0;
}

bool c_packet_pipe_client::valid() const
{
	return m_pipe != INVALID_HANDLE_VALUE;
}

bool c_packet_pipe_client::send(long packet_type, void* packet, long payload_size, void const* payload)
{
	bool success = false;

	if (m_pipe != INVALID_HANDLE_VALUE)
	{
		char buffer[k_maximum_pipe_packet_size];
		long encoded_packet_buffer_size = sizeof(buffer);

		if (encode_packet(packet_type, packet, payload_size, payload, buffer, &encoded_packet_buffer_size, sizeof(buffer)))
		{
			unsigned long bytes_transferred;

			success = WriteFile(m_pipe, buffer, encoded_packet_buffer_size, &bytes_transferred, NULL) != FALSE;
		}
	}

	return success;
}

void c_packet_pipe_server::close()
{
	if (m_pipe != INVALID_HANDLE_VALUE)
	{
		CancelIo(m_pipe);
		DisconnectNamedPipe(m_pipe);
		CloseHandle(m_pipe);
		CloseHandle(m_event);
		m_pipe = INVALID_HANDLE_VALUE;
		m_event = INVALID_HANDLE_VALUE;
	}
}

void c_packet_pipe_client::close()
{
	if (m_pipe != INVALID_HANDLE_VALUE)
	{
		DisconnectNamedPipe(m_pipe);
		CloseHandle(m_pipe);
		m_pipe = INVALID_HANDLE_VALUE;
	}
}

CString get_pipe_path(char const* pipe_name)
{
	return CString("\\\\.\\pipe\\") + pipe_name;
}

c_packet_pipe_server::c_packet_pipe_server(char const* pipe_name, char const* name, data_packet_group_definition* packet_group, unsigned long signature, long version, communication_packet_proc packet_proc) :
	c_communication_packet_manager(name, packet_group, signature, version, packet_proc),
	m_event(INVALID_HANDLE_VALUE),
	m_connected(false)
{
	SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };

	m_pipe = CreateNamedPipe(get_pipe_path(pipe_name), PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE, 1, 0, k_buffer_size, k_packet_pipe_timeout, &sa);

	if (m_pipe != INVALID_HANDLE_VALUE)
	{
		m_event = CreateEvent(NULL, TRUE, FALSE, NULL);
		begin_operation();
	}
}

c_packet_pipe_client::c_packet_pipe_client(char const* pipe_name, char const* name, data_packet_group_definition* packet_group, unsigned long signature, long version) :
	c_communication_packet_encoder(name, packet_group, signature, version)
{
	m_pipe = CreateFile(get_pipe_path(pipe_name), GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
}
