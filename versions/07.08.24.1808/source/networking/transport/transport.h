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
	k_transport_platform_count
};

/* the platform that the program itself runs on */
#ifdef _XBOX
#define k_transport_platform_local _transport_platform_xbox
#else
#define k_transport_platform_local _transport_platform_pc
#endif

enum e_transport_type
{
	_transport_type_udp = 2,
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
	_transport_write_error_unreachable = -1,
	_transport_readwrite_error_would_block = -2,
	_transport_readwrite_error_unknown = -3
};

enum e_transport_secure_connection
{
	_transport_secure_connection_none = 0,
	_transport_secure_connection_connecting,
	_transport_secure_connection_established,
	_transport_secure_connection_lost,
	_transport_secure_connection_invalid,
	k_transport_secure_connection_status_count
};

/* ---------- types */

typedef void (*transport_startup_function)(void *context);
typedef void (*transport_shutdown_function)(void *context);
typedef void (*transport_reset_function)(void *context);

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

/* ---------- globals */

/* whether the network goes through Games for Windows - LIVE, and whether that is running */
extern bool global_panorama_enabled;
extern bool global_panorama_initialized;

/* ---------- prototypes */

void transport_initialize(void);
void transport_dispose(void);
void transport_reset(void);
void transport_register_transition_functions(transport_startup_function startup_func, transport_shutdown_function shutdown_func, transport_reset_function reset_func, void *context);
bool transport_available(void);
bool transport_system_link_available(void);
void transport_set_system_link_port(short port);
void transport_global_update(void);
long transport_get_packet_overhead(long transport_type);
long transport_get_packet_maximum_payload(long transport_type);

#endif // __TRANSPORT_H__
