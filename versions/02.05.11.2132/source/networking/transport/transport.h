#ifndef __TRANSPORT_H__
#define __TRANSPORT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_transport_platform
{
	_transport_platform_xbox = 0,
	_transport_platform_pc,
	k_transport_platform_count,

#ifdef _XBOX
	k_transport_local_platform = _transport_platform_xbox
#else
	k_transport_local_platform = _transport_platform_pc
#endif
};

enum e_transport_type
{
	_transport_type_udp = 3,
	_transport_type_vdp,
	_transport_type_tcp,
	_transport_type_unix
};

enum e_transport_endpoint_option
{
	_transport_endpoint_option_reuse_address = 0,
	_transport_endpoint_option_linger,
	_transport_endpoint_option_broadcast,
	_transport_endpoint_option_send_buffer_size,
	_transport_endpoint_option_recv_buffer_size,
	_transport_endpoint_option_alpha,
	k_transport_endpoint_option_count
};

/* what the read and write functions return instead of a number of bytes */
enum
{
	_transport_readwrite_error_endpoint_closed = 0,
	_transport_readwrite_error_would_block = -1,
	_transport_readwrite_error_unknown = -2
};

/* ---------- types */

struct transport_address
{
	union
	{
		word ipv6_address[8];
		dword ipv4_address;
		char *file_socket_name;
	} address;
	word port;
	short address_length;
};

struct s_transport_secure_key
{
	byte data[16];
};

/* an XNADDR */
struct s_transport_secure_address
{
	byte data[36];
};

/* ---------- prototypes */

void transport_initialize(void);
void transport_dispose(void);
bool transport_network_available(void);
void transport_global_update(void);
long transport_get_packet_overhead(long transport_type);
long transport_get_packet_maximum_payload(long transport_type);

#endif // __TRANSPORT_H__
