/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "memory/byte_swapping.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_endpoint_set_winsock.h"
#include "networking/transport/transport_endpoint_winsock.h"
#include "networking/transport/transport_private.h"
#include "networking/transport/winsockx.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\transport\\transport_endpoint_winsock.cpp"

enum
{
	k_socket_address_size = 28,
};

/* ---------- prototypes */

static short get_platform_socket_option(short option);
static bool transport_endpoint_create_socket(transport_endpoint *endpoint, transport_address const *address);
static bool transport_endpoint_get_socket_address(transport_address const *address, long *socket_address_size, byte socket_address_buffer[]);
static bool transport_endpoint_get_transport_address(long socket_address_length, byte const socket_address_buffer[], transport_address *address);

/* ---------- code */

transport_endpoint *transport_endpoint_create(short type)
{
	match_assert(THIS_FILE, 36, (type == _transport_type_udp) || (type == _transport_type_vdp) || (type == _transport_type_tcp));

#ifndef _XBOX
	if (type == _transport_type_vdp)
	{
		type = _transport_type_udp;
	}
#endif

	transport_endpoint *endpoint = (transport_endpoint *)match_malloc(THIS_FILE, 45, sizeof(transport_endpoint));
	if (endpoint != NULL)
	{
		endpoint->socket = INVALID_SOCKET;
		endpoint->flags = 0;
		endpoint->type = type;
	}
	else
	{
		error(_error_silent, "transport_endpoint_create() failed: out of memory");
	}

	return endpoint;
}

void transport_endpoint_delete(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 63, endpoint!=NULL);

	transport_endpoint_disconnect(endpoint);
	match_free(THIS_FILE, 66, endpoint);
}

long transport_endpoint_get_option_value(transport_endpoint *endpoint, short option)
{
	long option_value = 0;
	int result;

	match_assert(THIS_FILE, 94, endpoint!=NULL);

	if (endpoint->socket != INVALID_SOCKET)
	{
		option = get_platform_socket_option(option);
		if (option != NONE)
		{
			int option_length = sizeof(option_value);
			result = getsockopt(endpoint->socket, SOL_SOCKET, option, (char *)&option_value, &option_length);
			if (result != 0)
			{
				error(_error_silent, "getsockopt() failed with %s", winsock_error_to_string(WSAGetLastError()));
			}
		}
		else
		{
			error(_error_silent, "unsupported endpoint option");
		}
	}

	return option_value;
}

static short get_platform_socket_option(short option)
{
	switch (option)
	{
	case _transport_endpoint_option_reuse_address:
		option = SO_REUSEADDR;
		break;
	case _transport_endpoint_option_linger:
		option = SO_LINGER;
		break;
	case _transport_endpoint_option_broadcast:
		option = SO_BROADCAST;
		break;
	case _transport_endpoint_option_send_buffer_size:
		option = SO_SNDBUF;
		break;
	case _transport_endpoint_option_recv_buffer_size:
		option = SO_RCVBUF;
		break;
	default:
		option = NONE;
		break;
	}

	return option;
}

bool transport_endpoint_set_option_value(transport_endpoint *endpoint, short option, long value)
{
	bool success = false;
	int option_length;
	int result;

	match_assert(THIS_FILE, 126, endpoint!=NULL);

	if (endpoint->socket != INVALID_SOCKET)
	{
		option = get_platform_socket_option(option);
		if (option != NONE)
		{
			option_length = sizeof(value);
			result = setsockopt(endpoint->socket, SOL_SOCKET, option, (char const *)&value, option_length);
			if (result != 0)
			{
				error(_error_silent, "setsockopt() failed with %s", winsock_error_to_string(WSAGetLastError()));
			}
			else
			{
				success = true;
			}
		}
		else
		{
			error(_error_silent, "unsupported endpoint option");
		}
	}

	return success;
}

bool transport_get_endpoint_address(transport_endpoint *endpoint, transport_address *address)
{
	bool success = false;
	int socket_address_length;

	match_assert(THIS_FILE, 159, address);

	csmemset(address, 0, sizeof(*address));
	address->address_length = IPV4_ADDRESS_LENGTH;
	address->address.ipv4_address = 0;

	if (endpoint != NULL && endpoint->socket != INVALID_SOCKET)
	{
		byte address_buffer[k_socket_address_size];
		socket_address_length = k_socket_address_size;

		if (TEST_BIT(endpoint->flags, _endpoint_connected) &&
			!TEST_BIT(endpoint->flags, _endpoint_listening) &&
			getpeername(endpoint->socket, (sockaddr *)address_buffer, &socket_address_length) == 0)
		{
			success = true;
		}
		else if (getsockname(endpoint->socket, (sockaddr *)address_buffer, &socket_address_length) == 0)
		{
			success = true;
		}
		else
		{
			error(_error_silent, "transport_get_endpoint_address() failed to retrieve an address; error= %s", winsock_error_to_string(WSAGetLastError()));
		}

		success = success && transport_endpoint_get_transport_address(socket_address_length, address_buffer, address);
	}

	return success;
}

short transport_endpoint_get_type(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 198, endpoint != NULL);

	return endpoint->type;
}

bool transport_endpoint_set_blocking(transport_endpoint *endpoint, bool blocking)
{
	bool success = true;
	bool currently_blocking;
	unsigned long flags;

	match_assert(THIS_FILE, 210, endpoint);

	if (endpoint->socket != INVALID_SOCKET)
	{
		currently_blocking = TEST_BIT(endpoint->flags, _endpoint_blocking);

		if (!currently_blocking)
		{
			if (blocking)
			{
				flags = 0;
				if (ioctlsocket(endpoint->socket, FIONBIO, &flags) == 0)
				{
					SET_BIT(endpoint->flags, _endpoint_blocking, true);
				}
				else
				{
					error(_error_silent, "failed to set endpoint blocking; error= %s", winsock_error_to_string(WSAGetLastError()));
					success = false;
				}
			}
		}
		else
		{
			if (!blocking)
			{
				flags = 1;
				if (ioctlsocket(endpoint->socket, FIONBIO, &flags) == 0)
				{
					SET_BIT(endpoint->flags, _endpoint_blocking, false);
				}
				else
				{
					error(_error_silent, "failed to set endpoint non-blocking; error= %s", winsock_error_to_string(WSAGetLastError()));
					success = false;
				}
			}
		}
	}
	else
	{
		error(_error_silent, "error in transport_endpoint_set_blocking(): invalid endpoint");
		success = false;
	}

	return success;
}

bool transport_endpoint_bind(transport_endpoint *endpoint, transport_address *address)
{
	bool succeeded = false;

	match_assert(THIS_FILE, 266, endpoint != NULL);
	match_assert(THIS_FILE, 267, address != NULL);

	byte address_buffer[k_socket_address_size];
	long address_length;

	if (transport_endpoint_get_socket_address(address, &address_length, address_buffer) &&
		transport_endpoint_create_socket(endpoint, address))
	{
		if (bind(endpoint->socket, (sockaddr const *)address_buffer, address_length) == 0)
		{
			succeeded = true;
		}
		else
		{
			error(_error_silent, "transport_endpoint_bind() failed: error= %s", winsock_error_to_string(WSAGetLastError()));
		}
	}

	return succeeded;
}

bool transport_endpoint_connect(transport_endpoint *endpoint, transport_address const *address)
{
	bool succeeded = false;

	match_assert(THIS_FILE, 295, endpoint!=NULL);
	match_assert(THIS_FILE, 296, address!=NULL);

	byte address_buffer[k_socket_address_size];
	long address_length;

	if (transport_endpoint_get_socket_address(address, &address_length, address_buffer) &&
		transport_endpoint_create_socket(endpoint, address))
	{
		if (connect(endpoint->socket, (sockaddr const *)address_buffer, address_length) == 0)
		{
			SET_BIT(endpoint->flags, _endpoint_connected, true);
			SET_BIT(endpoint->flags, _endpoint_clientside, true);
			succeeded = true;
		}
		else
		{
			error(_error_silent, "transport_endpoint_connect() failed to connect a socket: error= %s", winsock_error_to_string(WSAGetLastError()));
		}
	}

	return succeeded;
}

void transport_endpoint_disconnect(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 321, endpoint != NULL);

	if (endpoint->socket != INVALID_SOCKET)
	{
		if (TEST_BIT(endpoint->flags, _endpoint_connected) && shutdown(endpoint->socket, SD_BOTH) != 0)
		{
			error(_error_silent, "shutdown() failed: error= %s", winsock_error_to_string(WSAGetLastError()));
		}
		if (closesocket(endpoint->socket) != 0)
		{
			error(_error_silent, "close_socket() failed: error= %s", winsock_error_to_string(WSAGetLastError()));
		}
		endpoint->socket = INVALID_SOCKET;
	}

	endpoint->flags = 0;
}

bool transport_endpoint_listen(transport_endpoint *endpoint)
{
	bool success;

	match_assert(THIS_FILE, 348, endpoint!=NULL);
	match_assert(THIS_FILE, 349, endpoint->socket!=INVALID_SOCKET);

	if (listen(endpoint->socket, k_maximum_outstanding_connect_requests) == 0)
	{
		SET_BIT(endpoint->flags, _endpoint_listening, true);
		success = true;
	}
	else
	{
		error(_error_silent, "transport_endpoint_listen() failed: error= %s", winsock_error_to_string(WSAGetLastError()));
		success = false;
	}

	return success;
}

transport_endpoint *transport_endpoint_accept(transport_endpoint *listening_endpoint)
{
	byte address_buffer[k_socket_address_size] = { 0 };
	transport_endpoint *endpoint = NULL;
	SOCKET new_socket;
	int address_length = k_socket_address_size;

	match_assert(THIS_FILE, 373, listening_endpoint!=NULL);
	match_assert(THIS_FILE, 374, listening_endpoint->socket!=INVALID_SOCKET);
	match_assert(THIS_FILE, 375, TEST_FLAG(listening_endpoint->flags, _endpoint_listening));

	new_socket = accept(listening_endpoint->socket, (sockaddr *)address_buffer, &address_length);
	if (new_socket != INVALID_SOCKET)
	{
		endpoint = transport_endpoint_create(listening_endpoint->type);
		if (endpoint != NULL)
		{
			endpoint->socket = new_socket;
			SET_BIT(endpoint->flags, _endpoint_connected, true);
		}
	}
	else
	{
		error(_error_silent, "transport_endpoint_accept() failed: error= %s", winsock_error_to_string(WSAGetLastError()));
	}

	return endpoint;
}

bool transport_endpoint_reject(transport_endpoint *listening_endpoint)
{
	transport_endpoint *junk = transport_endpoint_accept(listening_endpoint);
	if (junk != NULL)
	{
		transport_endpoint_delete(junk);
	}

	return true;
}

short transport_endpoint_read(transport_endpoint *endpoint, void *buffer, short length)
{
	short bytes_read;
	long wsa_error;

	match_assert(THIS_FILE, 411, endpoint!=NULL);
	match_assert(THIS_FILE, 412, buffer!=NULL);
	match_assert(THIS_FILE, 413, length>0);
	match_assert(THIS_FILE, 414, endpoint->socket!=INVALID_SOCKET);
	match_assert(THIS_FILE, 415, TEST_FLAG(endpoint->flags, _endpoint_connected));

	bytes_read = (short)recv(endpoint->socket, (char *)buffer, length, 0);
	if (bytes_read == SOCKET_ERROR)
	{
		wsa_error = WSAGetLastError();
		if (wsa_error == WSAEWOULDBLOCK)
		{
			bytes_read = _transport_readwrite_error_would_block;
		}
		else
		{
			error(_error_silent, "transport_endpoint_read(): recv() failed w/ error '%s'", winsock_error_to_string(wsa_error));
			bytes_read = _transport_readwrite_error_unknown;
		}
	}
	else if (bytes_read == 0)
	{
		SET_BIT(endpoint->flags, _endpoint_connected, false);
		SET_BIT(endpoint->flags, _endpoint_readable, false);
		SET_BIT(endpoint->flags, _endpoint_clientside, false);
	}
	else
	{
		match_assert(THIS_FILE, 441, bytes_read>0);
	}

	return bytes_read;
}

short transport_endpoint_write(transport_endpoint *endpoint, void const *buffer, short length)
{
	short bytes_written;
	long wsa_error;

	match_assert(THIS_FILE, 455, endpoint!=NULL);
	match_assert(THIS_FILE, 456, buffer!=NULL);
	match_assert(THIS_FILE, 457, length>0);
	match_assert(THIS_FILE, 458, endpoint->socket!=INVALID_SOCKET);
	match_assert(THIS_FILE, 459, TEST_FLAG(endpoint->flags, _endpoint_connected));

	bytes_written = (short)send(endpoint->socket, (char const *)buffer, length, 0);
	switch (bytes_written)
	{
	case SOCKET_ERROR:
		wsa_error = WSAGetLastError();
		switch (wsa_error)
		{
		case WSAEWOULDBLOCK:
			bytes_written = _transport_readwrite_error_would_block;
			break;
		default:
			{
				error(_error_silent, "transport_endpoint_write(): send() failed w/ error '%s'", winsock_error_to_string(wsa_error));
				bytes_written = _transport_readwrite_error_unknown;
			}
			break;
		}
		break;
	default:
		match_assert(THIS_FILE, 476, bytes_written>0);
		break;
	}

	return bytes_written;
}

short transport_endpoint_read_from(transport_endpoint *endpoint, void *buffer, short length, transport_address *source)
{
	byte address_buffer[k_socket_address_size] = { 0 };
	int address_length = k_socket_address_size;
	short bytes_read;

	match_assert(THIS_FILE, 493, endpoint!=NULL);
	match_assert(THIS_FILE, 494, buffer!=NULL);
	match_assert(THIS_FILE, 495, length>0);
	match_assert(THIS_FILE, 496, source!=NULL);
	match_assert(THIS_FILE, 497, endpoint->socket!=INVALID_SOCKET);
	match_assert(THIS_FILE, 498, endpoint->type!=_transport_type_unix);

	bytes_read = (short)recvfrom(endpoint->socket, (char *)buffer, length, 0, (sockaddr *)address_buffer, &address_length);
	if (bytes_read == SOCKET_ERROR)
	{
		long wsa_error = WSAGetLastError();
		if (wsa_error == WSAEWOULDBLOCK)
		{
			bytes_read = _transport_readwrite_error_would_block;
		}
		else
		{
			error(_error_silent, "transport_endpoint_read_from(): recvfrom() failed w/ error '%s'", winsock_error_to_string(wsa_error));
			bytes_read = _transport_readwrite_error_unknown;
		}
	}
	else
	{
		match_assert(THIS_FILE, 519, bytes_read>=0);
		transport_endpoint_get_transport_address(address_length, address_buffer, source);
	}

	return bytes_read;
}

short transport_endpoint_write_to(transport_endpoint *endpoint, void const *buffer, short length, transport_address const *destination)
{
	short bytes_written;

	match_assert(THIS_FILE, 536, endpoint!=NULL);
	match_assert(THIS_FILE, 537, buffer!=NULL);
	match_assert(THIS_FILE, 538, length>0);
	match_assert(THIS_FILE, 539, destination!=NULL);
	match_assert(THIS_FILE, 540, endpoint->socket!=INVALID_SOCKET);
	match_assert(THIS_FILE, 541, endpoint->type!=_transport_type_unix);

	byte address_buffer[k_socket_address_size];
	long address_length;

	if (transport_endpoint_get_socket_address(destination, &address_length, address_buffer))
	{
		bytes_written = (short)sendto(endpoint->socket, (char const *)buffer, length, 0, (sockaddr const *)address_buffer, address_length);
		if (bytes_written == SOCKET_ERROR)
		{
			long wsa_error = WSAGetLastError();
			if (wsa_error == WSAEWOULDBLOCK)
			{
				bytes_written = _transport_readwrite_error_would_block;
			}
			else
			{
				error(_error_silent, "transport_endpoint_write_to(): sendto() failed w/ error '%s'", winsock_error_to_string(wsa_error));
				bytes_written = _transport_readwrite_error_unknown;
			}
		}
		else
		{
			match_assert(THIS_FILE, 565, bytes_written>=0);
		}
	}

	return bytes_written;
}

bool transport_endpoint_readable(transport_endpoint *endpoint)
{
	bool readable;

	match_assert(THIS_FILE, 577, endpoint!=NULL);

	if (endpoint->socket != INVALID_SOCKET)
	{
		if (TEST_BIT(endpoint->flags, _endpoint_in_set))
		{
			readable = TEST_BIT(endpoint->flags, _endpoint_readable);
		}
		else
		{
			timeval timeout;
			timeout.tv_sec = 0;
			timeout.tv_usec = 0;

			fd_set readable_set;
			FD_ZERO(&readable_set);
			FD_SET(endpoint->socket, &readable_set);

			readable = select(1, &readable_set, NULL, NULL, &timeout) == 1 && FD_ISSET(endpoint->socket, &readable_set);
		}
	}
	else
	{
		readable = false;
	}

	return readable;
}

bool transport_endpoint_writeable(transport_endpoint *endpoint)
{
	bool writeable;

	match_assert(THIS_FILE, 613, endpoint!=NULL);

	if (endpoint->socket != INVALID_SOCKET)
	{
		timeval timeout;
		timeout.tv_sec = 0;
		timeout.tv_usec = 0;

		fd_set writeable_set;
		FD_ZERO(&writeable_set);
		FD_SET(endpoint->socket, &writeable_set);

		writeable = select(1, NULL, &writeable_set, NULL, &timeout) == 1 && FD_ISSET(endpoint->socket, &writeable_set);
	}
	else
	{
		writeable = false;
	}

	return writeable;
}

bool transport_endpoint_connected(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 634, endpoint!=NULL);

	return TEST_BIT(endpoint->flags, _endpoint_connected);
}

bool transport_endpoint_listening(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 642, endpoint!=NULL);

	return TEST_BIT(endpoint->flags, _endpoint_listening);
}

bool transport_endpoint_blocking(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 650, endpoint!=NULL);

	return TEST_BIT(endpoint->flags, _endpoint_blocking);
}

static bool transport_endpoint_create_socket(transport_endpoint *endpoint, transport_address const *address)
{
	bool success = false;

	match_assert(THIS_FILE, 663, endpoint);
	match_assert(THIS_FILE, 664, address);

	if (endpoint->socket == INVALID_SOCKET)
	{
		long socket_type = 0;
		long socket_protocol = 0;
		long family = NONE;

		switch (endpoint->type)
		{
#ifdef _XBOX
		case _transport_type_vdp:
			socket_type = SOCK_DGRAM;
			socket_protocol = IPPROTO_VDP;
			break;
#endif
		case _transport_type_udp:
			socket_type = SOCK_DGRAM;
			socket_protocol = IPPROTO_UDP;
			break;
		case _transport_type_tcp:
			socket_type = SOCK_STREAM;
			socket_protocol = IPPROTO_TCP;
			break;
		default:
			match_vassert(THIS_FILE, 689, false, "unknown endpoint type");
			break;
		}

		switch (address->address_length)
		{
		case IPV4_ADDRESS_LENGTH:
			family = AF_INET;
			break;
		case IPV6_ADDRESS_LENGTH:
			family = AF_INET6;
			break;
		default:
			break;
		}

		endpoint->socket = socket(family, socket_type, socket_protocol);
	}

	if (endpoint->socket != INVALID_SOCKET)
	{
		if (transport_endpoint_get_option_value(endpoint, _transport_endpoint_option_recv_buffer_size))
		{
			SET_BIT(endpoint->flags, _endpoint_blocking, true);
		}
		success = true;
	}
	else
	{
		error(_error_silent, "transport_endpoint_create_socket() failed: error= %s", winsock_error_to_string(WSAGetLastError()));
	}

	return success;
}

static bool transport_endpoint_get_socket_address(transport_address const *address, long *socket_address_size, byte socket_address_buffer[])
{
	bool success = false;

	match_assert(THIS_FILE, 725, address);
	match_assert(THIS_FILE, 726, socket_address_size);

	*socket_address_size = 0;

	switch (address->address_length)
	{
	case IPV4_ADDRESS_LENGTH:
		{
			sockaddr_in *ipv4_address = (sockaddr_in *)socket_address_buffer;

			ipv4_address->sin_family = AF_INET;
			ipv4_address->sin_addr.S_un.S_addr = SWAP4(address->address.ipv4_address);
			ipv4_address->sin_port = SWAP2(address->port);

			*socket_address_size = sizeof(sockaddr_in);
			success = true;
		}
		break;
	case IPV6_ADDRESS_LENGTH:
		{
			sockaddr_in6 *ipv6_address = (sockaddr_in6 *)socket_address_buffer;

			ipv6_address->sin6_family = AF_INET6;
			ipv6_address->sin6_addr.s6_words[0] = SWAP2(address->address.ipv6_address[0]);
			ipv6_address->sin6_addr.s6_words[1] = SWAP2(address->address.ipv6_address[1]);
			ipv6_address->sin6_addr.s6_words[2] = SWAP2(address->address.ipv6_address[2]);
			ipv6_address->sin6_addr.s6_words[3] = SWAP2(address->address.ipv6_address[3]);
			ipv6_address->sin6_addr.s6_words[4] = SWAP2(address->address.ipv6_address[4]);
			ipv6_address->sin6_addr.s6_words[5] = SWAP2(address->address.ipv6_address[5]);
			ipv6_address->sin6_addr.s6_words[6] = SWAP2(address->address.ipv6_address[6]);
			ipv6_address->sin6_addr.s6_words[7] = SWAP2(address->address.ipv6_address[7]);
			ipv6_address->sin6_port = SWAP2(address->port);

			*socket_address_size = sizeof(sockaddr_in6);
			success = true;
		}
		break;
	default:
		error(_error_silent, "transport_endpoint_get_socket_address() failed: unknown address type");
		break;
	}

	return success;
}

static bool transport_endpoint_get_transport_address(long socket_address_length, byte const socket_address_buffer[], transport_address *address)
{
	bool success = false;

	match_assert(THIS_FILE, 777, socket_address_length>=0 && socket_address_length<=k_socket_address_size);

	switch (socket_address_length)
	{
	case sizeof(sockaddr_in):
		{
			sockaddr_in const *ipv4_address = (sockaddr_in const *)socket_address_buffer;
			match_assert(THIS_FILE, 784, ipv4_address->sin_family == AF_INET);

			address->address.ipv4_address = SWAP4(ipv4_address->sin_addr.S_un.S_addr);
			address->port = SWAP2(ipv4_address->sin_port);
			address->address_length = IPV4_ADDRESS_LENGTH;
			success = true;
		}
		break;
	case sizeof(sockaddr_in6):
		{
			sockaddr_in6 const *ipv6_address = (sockaddr_in6 const *)socket_address_buffer;
			match_assert(THIS_FILE, 795, ipv6_address->sin6_family == AF_INET6);

			address->address.ipv6_address[0] = SWAP2(ipv6_address->sin6_addr.s6_words[0]);
			address->address.ipv6_address[1] = SWAP2(ipv6_address->sin6_addr.s6_words[1]);
			address->address.ipv6_address[2] = SWAP2(ipv6_address->sin6_addr.s6_words[2]);
			address->address.ipv6_address[3] = SWAP2(ipv6_address->sin6_addr.s6_words[3]);
			address->address.ipv6_address[4] = SWAP2(ipv6_address->sin6_addr.s6_words[4]);
			address->address.ipv6_address[5] = SWAP2(ipv6_address->sin6_addr.s6_words[5]);
			address->address.ipv6_address[6] = SWAP2(ipv6_address->sin6_addr.s6_words[6]);
			address->address.ipv6_address[7] = SWAP2(ipv6_address->sin6_addr.s6_words[7]);
			address->port = SWAP2(ipv6_address->sin6_port);
			address->address_length = IPV6_ADDRESS_LENGTH;
			success = true;
		}
		break;
	default:
		{
			error(_error_silent, "transport_endpoint_get_transport_address(): unknown address type");
			csmemset(address, 0, sizeof(*address));
		}
		break;
	}

	return success;
}

