#ifndef __PACKET_PIPE_H__
#define __PACKET_PIPE_H__
#pragma once

/* ---------- headers */

#include "toolbox/communication_packet_manager.h"

/* ---------- types */

/* The end of a named pipe that receives packets from other programs of this computer. The names of this file are not known. */
class c_packet_pipe_server : public c_communication_packet_manager
{
public:
	c_packet_pipe_server(char const* pipe_name, char const* name, data_packet_group_definition* packet_group, unsigned long signature, long version, communication_packet_proc packet_proc);
	~c_packet_pipe_server()
	{
		close();
	}

	bool valid() const;
	void update();
	bool wait() const;
	void close();

private:
	enum
	{
		k_buffer_size = 1024
	};

	void begin_operation();

	HANDLE m_pipe;
	HANDLE m_event;
	OVERLAPPED m_overlapped;
	char m_buffer[k_buffer_size];
	bool m_connected;
};

/* The end that sends them. */
class c_packet_pipe_client : public c_communication_packet_encoder
{
public:
	c_packet_pipe_client(char const* pipe_name, char const* name, data_packet_group_definition* packet_group, unsigned long signature, long version);
	~c_packet_pipe_client()
	{
		close();
	}

	bool valid() const;
	bool send(long packet_type, void* packet, long payload_size, void const* payload);
	void close();

private:
	HANDLE m_pipe;
};

#endif // __PACKET_PIPE_H__
