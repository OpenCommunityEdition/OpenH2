#ifndef __TRANSPORT_ENDPOINT_WINSOCK_H__
#define __TRANSPORT_ENDPOINT_WINSOCK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_transport_endpoint_flag
{
	_endpoint_connected = 0,
	_endpoint_listening,
	_endpoint_readable,
	_endpoint_in_set,
	_endpoint_blocking,
	_endpoint_clientside,
	_endpoint_alpha, /* 2007: the socket is one of Winsock, not of xlive.dll */
	k_number_of_transport_endpoint_flags
};

enum
{
	k_maximum_outstanding_connect_requests = 16
};

/* ---------- forward declarations */

struct transport_address;

/* ---------- types */

struct transport_endpoint
{
	unsigned int socket;
	short flags;
	short type;
};

/* ---------- prototypes */

transport_endpoint *transport_endpoint_create(short type);
void transport_endpoint_setup(transport_endpoint *endpoint, short type);
void transport_endpoint_delete(transport_endpoint *endpoint);
long transport_endpoint_get_option_value(transport_endpoint *endpoint, short option);
bool transport_endpoint_set_option_value(transport_endpoint *endpoint, short option, long value);
bool transport_get_endpoint_address(transport_endpoint *endpoint, transport_address *address);
short transport_endpoint_get_type(transport_endpoint *endpoint);
bool transport_endpoint_set_blocking(transport_endpoint *endpoint, bool blocking);
bool transport_endpoint_bind(transport_endpoint *endpoint, transport_address *address);
bool transport_endpoint_connect(transport_endpoint *endpoint, transport_address const *address);
bool transport_endpoint_test(transport_endpoint *endpoint, transport_address const *address);
void transport_endpoint_disconnect(transport_endpoint *endpoint);
bool transport_endpoint_listen(transport_endpoint *endpoint);
transport_endpoint *transport_endpoint_accept(transport_endpoint *listening_endpoint);
bool transport_endpoint_reject(transport_endpoint *listening_endpoint);
long transport_endpoint_read(transport_endpoint *endpoint, void *buffer, long length);
long transport_endpoint_write(transport_endpoint *endpoint, void const *buffer, long length);
long transport_endpoint_read_from(transport_endpoint *endpoint, void *buffer, long length, transport_address *source);
long transport_endpoint_write_to(transport_endpoint *endpoint, void const *buffer, long length, transport_address const *destination);
bool transport_endpoint_readable(transport_endpoint *endpoint);
bool transport_endpoint_writeable(transport_endpoint *endpoint);
bool transport_endpoint_connected(transport_endpoint *endpoint);
bool transport_endpoint_listening(transport_endpoint *endpoint);
bool transport_endpoint_blocking(transport_endpoint *endpoint);
bool transport_endpoint_async_connect(transport_endpoint *endpoint, transport_address const *address);
bool transport_endpoint_async_is_connected(transport_endpoint *endpoint, bool *is_connected);

#endif // __TRANSPORT_ENDPOINT_WINSOCK_H__
