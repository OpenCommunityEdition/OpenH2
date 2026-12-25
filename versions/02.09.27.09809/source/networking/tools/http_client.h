#ifndef __HTTP_CLIENT_H__
#define __HTTP_CLIENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "networking/tools/http_stream.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_endpoint_winsock.h"

/* ---------- types */

class c_http_client
{
public:
	c_http_client();
	void submit_buffer(byte const *buffer, long buffer_length, char const *filename, char const *content_type);
	void submit_file(s_file_reference *file, char const *filename, char const *content_type);
	void clear_headers();
	void add_header(char const *key, char const *value);
	bool is_started();
	bool is_connected();
	long get_upload_position();
	long get_upload_length();
	bool start(long ip_address, word port, char const *url, bool raw_xbox_socket);
	bool stop();
	bool reset();
	bool do_work(bool *upload_complete);

private:
	enum e_upload_state
	{
		_upload_state_none = 0,
		_upload_state_connecting,
		_upload_state_sending,
		_upload_state_receiving
	};

	static long const k_send_buffer_size = 1304;
	static long const k_http_response_size = 512;

	bool start_connect();
	bool parse_http_response(byte const *buffer, bool *completed_successfully);
	bool send_data();
	bool receive_data(bool *completed_successfully);
	void get_ip_address_string(long ip_address, c_static_string<16> *ip_string);
	static void transport_shutdown(void *context);

	transport_address m_address;
	c_static_string<16> m_ip_address_string;
	byte m_endpoint_storage[sizeof(transport_endpoint)];
	transport_endpoint *m_endpoint;
	c_http_stream m_upload_stream;
	byte m_response_buffer[k_http_response_size];
	long m_response_buffer_count;
	long m_socket_count;
	e_upload_state m_current_state;
};

#endif // __HTTP_CLIENT_H__
