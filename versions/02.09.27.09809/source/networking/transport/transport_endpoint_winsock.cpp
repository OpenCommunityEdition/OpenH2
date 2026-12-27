/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/byte_swapping.h"
#include "networking/network_event.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_endpoint_set_winsock.h"
#include "networking/transport/transport_endpoint_winsock.h"
#include "networking/transport/transport_private.h"
#include "networking/transport/winsockx.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\networking\\transport\\transport_endpoint_winsock.cpp"

enum
{
	k_socket_address_size = 28,
};

/* ---------- types */

class CXo;

/* ---------- prototypes */

static short get_platform_socket_option(short option);
static bool transport_endpoint_create_socket(transport_endpoint *endpoint, transport_address const *address);
static bool transport_endpoint_get_socket_address(transport_address const *address, long *socket_address_size, byte socket_address_buffer[]);
static bool transport_endpoint_get_transport_address(long socket_address_length, byte const socket_address_buffer[], transport_address *address);
bool known_error_code(long error_code);
e_network_event_level error_level(long error_code);

/* ---------- globals */

extern CXo *g_pXo;

/* ---------- code */

transport_endpoint *transport_endpoint_create(short type)
{
	transport_endpoint *endpoint = NULL;

	if (transport_available())
	{
		endpoint = (transport_endpoint *)match_malloc(THIS_FILE, 51, sizeof(transport_endpoint));
		if (endpoint != NULL)
		{
			transport_endpoint_setup(endpoint, type);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: OUT OF MEMORY - transport_endpoint_create failed"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("transport:endpoint: transport_endpoint_create() called when transport_available()==false"));
	}

	return endpoint;
}

void transport_endpoint_setup(transport_endpoint *endpoint, short type)
{
	match_assert(THIS_FILE, 73, endpoint);
	match_assert(THIS_FILE, 77, (type == _transport_type_udp) || (type == _transport_type_vdp) || (type == _transport_type_tcp));

#ifndef _XBOX
	if (type == _transport_type_vdp)
	{
		type = _transport_type_udp;
	}
#endif

	endpoint->socket = INVALID_SOCKET;
	endpoint->flags = 0;
	endpoint->type = type;
}

void transport_endpoint_delete(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 96, endpoint!=NULL);

	transport_endpoint_disconnect(endpoint);
	match_free(THIS_FILE, 99, endpoint);
}

long transport_endpoint_get_option_value(transport_endpoint *endpoint, short option)
{
	long option_value = 0;
	int result;

	match_assert(THIS_FILE, 130, endpoint!=NULL);

	if (transport_available() && endpoint->socket != INVALID_SOCKET)
	{
		short platform_option = get_platform_socket_option(option);
		if (platform_option != NONE)
		{
			int option_length = sizeof(option_value);
			result = getsockopt(endpoint->socket, SOL_SOCKET, platform_option, (char *)&option_value, &option_length);
			if (result != 0)
			{
				long error = WSAGetLastError();
				NETWORK_EVENT(error_level(error), (
					"transport:endpoint: getsockopt(%d, %d) failed with %s",
					option,
					platform_option,
					winsock_error_to_string(error)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: unsupported endpoint option %d", option));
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
	case _transport_endpoint_option_alpha:
		option = SO_ALPHA;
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

	match_assert(THIS_FILE, 168, endpoint!=NULL);

	if (transport_available() && endpoint->socket != INVALID_SOCKET)
	{
		short platform_option = get_platform_socket_option(option);
		if (platform_option != NONE)
		{
			void const *option_pointer = &value;
			option_length = sizeof(value);
#ifdef _XBOX
			if (option == _transport_endpoint_option_alpha)
			{
				option_pointer = (void const *)value;
			}
#endif
			result = setsockopt(endpoint->socket, SOL_SOCKET, platform_option, (char const *)option_pointer, option_length);
			if (result != 0)
			{
				long error = WSAGetLastError();
				NETWORK_EVENT(error_level(error), (
					"transport:endpoint: setsockopt(%d, %d) failed with %s",
					option,
					platform_option,
					winsock_error_to_string(error)));
			}
			else
			{
				success = true;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: unsupported endpoint option %d", option));
		}
	}

	return success;
}

bool transport_get_endpoint_address(transport_endpoint *endpoint, transport_address *address)
{
	bool success = false;
	int socket_address_length;

	match_assert(THIS_FILE, 220, address);

	if (transport_available())
	{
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
				long error = WSAGetLastError();
				NETWORK_EVENT(error_level(error), (
					"transport:endpoint: transport_get_endpoint_address() failed to retrieve an address; error= %s",
					winsock_error_to_string(error)));
			}

			success = success && transport_endpoint_get_transport_address(socket_address_length, address_buffer, address);
		}
	}

	return success;
}

short transport_endpoint_get_type(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 263, endpoint != NULL);

	return endpoint->type;
}

bool transport_endpoint_set_blocking(transport_endpoint *endpoint, bool blocking)
{
	bool success = true;
	bool currently_blocking;
	unsigned long flags;

	match_assert(THIS_FILE, 275, endpoint);

	if (transport_available())
	{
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
						long error = WSAGetLastError();
						NETWORK_EVENT(error_level(error), ("transport:endpoint: failed to set endpoint blocking; error= %s", winsock_error_to_string(error)));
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
						long error = WSAGetLastError();
						NETWORK_EVENT(error_level(error), ("transport:endpoint: failed to set endpoint non-blocking; error= %s", winsock_error_to_string(error)));
						success = false;
					}
				}
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: invalid endpoint in transport_endpoint_set_blocking()"));
			success = false;
		}
	}

	return success;
}

bool transport_endpoint_bind(transport_endpoint *endpoint, transport_address *address)
{
	bool success = false;

	match_assert(THIS_FILE, 336, endpoint != NULL);
	match_assert(THIS_FILE, 337, address != NULL);

	if (transport_available())
	{
		byte address_buffer[k_socket_address_size];
		long address_length;

		if (transport_endpoint_get_socket_address(address, &address_length, address_buffer) &&
			transport_endpoint_create_socket(endpoint, address))
		{
			if (bind(endpoint->socket, (sockaddr const *)address_buffer, address_length) == 0)
			{
				success = true;
			}
			else
			{
				long error = WSAGetLastError();
				NETWORK_EVENT(error_level(error), ("transport:endpoint: bind() failed: error= %s", winsock_error_to_string(error)));
			}
		}
	}

	return success;
}

bool transport_endpoint_connect(transport_endpoint *endpoint, transport_address const *address)
{
	bool success = false;

	match_assert(THIS_FILE, 369, endpoint!=NULL);
	match_assert(THIS_FILE, 370, address!=NULL);

	if (transport_available())
	{
		byte address_buffer[k_socket_address_size];
		long address_length;

		if (transport_endpoint_get_socket_address(address, &address_length, address_buffer) &&
			transport_endpoint_create_socket(endpoint, address))
		{
#ifdef _XBOX
			if (TEST_BIT(endpoint->flags, _endpoint_alpha))
			{
				transport_endpoint_set_option_value(endpoint, _transport_endpoint_option_alpha, (long)g_pXo);
			}
#endif
			if (connect(endpoint->socket, (sockaddr const *)address_buffer, address_length) == 0)
			{
				SET_BIT(endpoint->flags, _endpoint_connected, true);
				SET_BIT(endpoint->flags, _endpoint_clientside, true);
				success = true;
			}
			else
			{
				long error = WSAGetLastError();
				NETWORK_EVENT(error_level(error), ("transport:endpoint: connect() failed: error= %s", winsock_error_to_string(error)));
			}
		}
	}

	return success;
}

bool transport_endpoint_test(transport_endpoint *endpoint, transport_address const *address)
{
	bool success = false;

	match_assert(THIS_FILE, 410, endpoint!=NULL);
	match_assert(THIS_FILE, 411, address!=NULL);

	if (transport_available())
	{
		byte address_buffer[k_socket_address_size];
		long address_length;

		if (transport_endpoint_get_socket_address(address, &address_length, address_buffer) &&
			transport_endpoint_create_socket(endpoint, address))
		{
#ifdef _XBOX
			if (TEST_BIT(endpoint->flags, _endpoint_alpha))
			{
				transport_endpoint_set_option_value(endpoint, _transport_endpoint_option_alpha, (long)g_pXo);
			}
#endif
			if (connect(endpoint->socket, (sockaddr const *)address_buffer, address_length) == 0)
			{
				SET_BIT(endpoint->flags, _endpoint_connected, true);
				SET_BIT(endpoint->flags, _endpoint_clientside, true);
				success = true;
			}
		}
	}

	transport_endpoint_disconnect(endpoint);

	return success;
}

void transport_endpoint_disconnect(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 443, endpoint != NULL);

	if (endpoint->socket != INVALID_SOCKET)
	{
		if (transport_available())
		{
			if (TEST_BIT(endpoint->flags, _endpoint_connected) && shutdown(endpoint->socket, SD_BOTH) != 0)
			{
				long error = WSAGetLastError();
				NETWORK_EVENT(error_level(error), ("transport:endpoint: shutdown() failed: error= %s", winsock_error_to_string(error)));
			}
			if (closesocket(endpoint->socket) != 0)
			{
				long error = WSAGetLastError();
				NETWORK_EVENT(error_level(error), ("transport:endpoint: closesocket() failed: error= %s", winsock_error_to_string(error)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: unable to disconnect endpoint, transport is unavailable (we probably leaked a socket and might crash)"));
		}
	}

	endpoint->socket = INVALID_SOCKET;
	endpoint->flags = 0;
}

bool transport_endpoint_listen(transport_endpoint *endpoint)
{
	bool success = false;

	match_assert(THIS_FILE, 480, endpoint!=NULL);
	match_assert(THIS_FILE, 481, endpoint->socket!=INVALID_SOCKET);

	if (transport_available())
	{
		if (listen(endpoint->socket, k_maximum_outstanding_connect_requests) == 0)
		{
			SET_BIT(endpoint->flags, _endpoint_listening, true);
			success = true;
		}
		else
		{
			long error = WSAGetLastError();
			NETWORK_EVENT(error_level(error), ("transport:endpoint: listen() failed: error= %s", winsock_error_to_string(error)));
		}
	}

	return success;
}

transport_endpoint *transport_endpoint_accept(transport_endpoint *listening_endpoint)
{
	byte address_buffer[k_socket_address_size] = { 0 };
	transport_endpoint *endpoint = NULL;
	SOCKET new_socket;
	int address_length = k_socket_address_size;

	if (transport_available())
	{
		match_assert(THIS_FILE, 510, listening_endpoint!=NULL);
		match_assert(THIS_FILE, 511, listening_endpoint->socket!=INVALID_SOCKET);
		match_assert(THIS_FILE, 512, TEST_BIT(listening_endpoint->flags, _endpoint_listening));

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
			long error = WSAGetLastError();
			NETWORK_EVENT(error_level(error), ("transport:endpoint: accept() failed: error= %s", winsock_error_to_string(error)));
		}
	}

	return endpoint;
}

bool transport_endpoint_reject(transport_endpoint *listening_endpoint)
{
	if (transport_available())
	{
		transport_endpoint *junk = transport_endpoint_accept(listening_endpoint);
		if (junk != NULL)
		{
			transport_endpoint_delete(junk);
		}
	}

	return true;
}

short transport_endpoint_read(transport_endpoint *endpoint, void *buffer, short length)
{
	short bytes_read = 0;

	match_assert(THIS_FILE, 552, endpoint!=NULL);
	match_assert(THIS_FILE, 553, buffer!=NULL);
	match_assert(THIS_FILE, 554, length>0);
	match_assert(THIS_FILE, 555, endpoint->socket!=INVALID_SOCKET);

	if (transport_available())
	{
		if (TEST_BIT(endpoint->flags, _endpoint_connected))
		{
			bytes_read = (short)recv(endpoint->socket, (char *)buffer, length, 0);
			if (bytes_read == SOCKET_ERROR)
			{
				long wsa_error = WSAGetLastError();
				if (wsa_error == WSAEWOULDBLOCK)
				{
					bytes_read = _transport_readwrite_error_would_block;
				}
				else
				{
					NETWORK_EVENT(error_level(wsa_error), ("transport:read: recv() failed w/ unknown error '%s'", winsock_error_to_string(wsa_error)));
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
				match_assert(THIS_FILE, 587, bytes_read>0);
			}
		}
	}

	return bytes_read;
}

short transport_endpoint_write(transport_endpoint *endpoint, void const *buffer, short length)
{
	short bytes_written = 0;
	long wsa_error;

	match_assert(THIS_FILE, 603, endpoint!=NULL);
	match_assert(THIS_FILE, 604, buffer!=NULL);
	match_assert(THIS_FILE, 605, length>0);
	match_assert(THIS_FILE, 606, endpoint->socket!=INVALID_SOCKET);

	if (transport_available())
	{
		if (TEST_BIT(endpoint->flags, _endpoint_connected))
		{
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
				case WSAEHOSTUNREACH:
					bytes_written = _transport_write_error_unreachable;
					break;
				default:
					{
						NETWORK_EVENT(error_level(wsa_error), ("transport:write: send() failed w/ unknown error '%s'", winsock_error_to_string(wsa_error)));
						bytes_written = _transport_readwrite_error_unknown;
					}
					break;
				}
				break;
			default:
				match_assert(THIS_FILE, 630, bytes_written>0);
				break;
			}
		}
	}

	return bytes_written;
}

short transport_endpoint_read_from(transport_endpoint *endpoint, void *buffer, short length, transport_address *source)
{
	byte address_buffer[k_socket_address_size] = { 0 };
	int address_length = k_socket_address_size;
	short bytes_read = _transport_readwrite_error_unknown;

	match_assert(THIS_FILE, 649, endpoint!=NULL);
	match_assert(THIS_FILE, 650, buffer!=NULL);
	match_assert(THIS_FILE, 651, length>0);
	match_assert(THIS_FILE, 652, source!=NULL);
	match_assert(THIS_FILE, 653, endpoint->socket!=INVALID_SOCKET);
	match_assert(THIS_FILE, 654, endpoint->type!=_transport_type_unix);

	if (transport_available())
	{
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
				NETWORK_EVENT(error_level(wsa_error), ("transport:read: recvfrom() failed w/ unknown error '%s'", winsock_error_to_string(wsa_error)));
				bytes_read = _transport_readwrite_error_unknown;
			}
		}
		else
		{
			match_assert(THIS_FILE, 677, bytes_read>=0);
			transport_endpoint_get_transport_address(address_length, address_buffer, source);
		}
	}

	return bytes_read;
}

short transport_endpoint_write_to(transport_endpoint *endpoint, void const *buffer, short length, transport_address const *destination)
{
	short bytes_written = _transport_readwrite_error_unknown;

	match_assert(THIS_FILE, 695, endpoint!=NULL);
	match_assert(THIS_FILE, 696, buffer!=NULL);
	match_assert(THIS_FILE, 697, length>0);
	match_assert(THIS_FILE, 698, destination!=NULL);
	match_assert(THIS_FILE, 699, endpoint->socket!=INVALID_SOCKET);
	match_assert(THIS_FILE, 700, endpoint->type!=_transport_type_unix);

	byte address_buffer[k_socket_address_size];
	long address_length;

	if (transport_available() &&
		transport_endpoint_get_socket_address(destination, &address_length, address_buffer))
	{
		bytes_written = (short)sendto(endpoint->socket, (char const *)buffer, length, 0, (sockaddr const *)address_buffer, address_length);
		if (bytes_written == SOCKET_ERROR)
		{
			long wsa_error = WSAGetLastError();
			if (wsa_error == WSAEWOULDBLOCK)
			{
				bytes_written = _transport_readwrite_error_would_block;
			}
			else if (wsa_error == WSAEHOSTUNREACH)
			{
				bytes_written = _transport_write_error_unreachable;
			}
			else
			{
				NETWORK_EVENT(error_level(wsa_error), (
					"transport:write: sendto() '%s' failed w/ unknown error '%s'",
					transport_address_get_string(destination),
					winsock_error_to_string(wsa_error)));
				bytes_written = _transport_readwrite_error_unknown;
			}
		}
		else
		{
			match_assert(THIS_FILE, 732, bytes_written>=0);
		}
	}

	return bytes_written;
}

bool transport_endpoint_readable(transport_endpoint *endpoint)
{
	bool readable = false;

	match_assert(THIS_FILE, 745, endpoint!=NULL);

	if (transport_available())
	{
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
	}

	return readable;
}

bool transport_endpoint_writeable(transport_endpoint *endpoint)
{
	bool writeable = false;

	match_assert(THIS_FILE, 780, endpoint!=NULL);

	if (transport_available())
	{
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
	}

	return writeable;
}

bool transport_endpoint_connected(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 800, endpoint!=NULL);

	return TEST_BIT(endpoint->flags, _endpoint_connected);
}

bool transport_endpoint_listening(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 808, endpoint!=NULL);

	return TEST_BIT(endpoint->flags, _endpoint_listening);
}

bool transport_endpoint_blocking(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 816, endpoint!=NULL);

	return TEST_BIT(endpoint->flags, _endpoint_blocking);
}

bool transport_endpoint_async_connect(transport_endpoint *endpoint, transport_address const *address)
{
	bool success = false;

	match_assert(THIS_FILE, 829, endpoint!=NULL);
	match_assert(THIS_FILE, 830, address!=NULL);

	if (transport_available())
	{
		byte address_buffer[k_socket_address_size];
		long address_length;

		if (transport_endpoint_get_socket_address(address, &address_length, address_buffer) &&
			transport_endpoint_create_socket(endpoint, address))
		{
#ifdef _XBOX
			if (TEST_BIT(endpoint->flags, _endpoint_alpha))
			{
				transport_endpoint_set_option_value(endpoint, _transport_endpoint_option_alpha, (long)g_pXo);
			}
#endif
			if (transport_endpoint_set_blocking(endpoint, false))
			{
				if (connect(endpoint->socket, (sockaddr const *)address_buffer, address_length) == 0)
				{
					SET_BIT(endpoint->flags, _endpoint_connected, true);
					SET_BIT(endpoint->flags, _endpoint_clientside, true);
					success = true;
				}
				else
				{
					long wsa_error = WSAGetLastError();
					if (wsa_error == WSAEWOULDBLOCK)
					{
						success = true;
					}
					else
					{
						NETWORK_EVENT(error_level(wsa_error), ("transport:endpoint: connect() failed: error= %s", winsock_error_to_string(wsa_error)));
					}
				}
			}
			else
			{
				long wsa_error = WSAGetLastError();
				NETWORK_EVENT(error_level(wsa_error), ("transport:endpoint: transport_endpoint_set_blocking() failed: error= %s", winsock_error_to_string(wsa_error)));
			}
		}
	}

	return success;
}

bool transport_endpoint_async_is_connected(transport_endpoint *endpoint, bool *is_connected)
{
	bool success = false;

	timeval timeout = { 0 };
	fd_set writeable_set = { 0 };
	fd_set except_set = { 0 };

	match_assert(THIS_FILE, 892, endpoint!=NULL);
	match_assert(THIS_FILE, 893, is_connected);

	*is_connected = false;

	if (transport_available())
	{
		if (endpoint->socket != INVALID_SOCKET)
		{
			FD_SET(endpoint->socket, &writeable_set);
			FD_SET(endpoint->socket, &except_set);

			if (select(0, NULL, &writeable_set, &except_set, &timeout) != SOCKET_ERROR)
			{
				if (!FD_ISSET(endpoint->socket, &except_set))
				{
					success = true;
					if (FD_ISSET(endpoint->socket, &writeable_set))
					{
						SET_BIT(endpoint->flags, _endpoint_connected, true);
						SET_BIT(endpoint->flags, _endpoint_clientside, true);
						*is_connected = true;
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("transport:endpoint: transport_endpoint_async_is_connected() failed to connect to host."));
				}
			}
			else
			{
				long wsa_error = WSAGetLastError();
				NETWORK_EVENT(error_level(wsa_error), ("transport:endpoint: transport_endpoint_async_is_connected() failed in select(): error= %s", winsock_error_to_string(wsa_error)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: transport_endpoint_async_is_connected().  endpoint was invalid."));
		}
	}

	return success;
}

static bool transport_endpoint_create_socket(transport_endpoint *endpoint, transport_address const *address)
{
	bool success = false;

	match_assert(THIS_FILE, 945, endpoint);
	match_assert(THIS_FILE, 946, address);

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
			match_vassert(THIS_FILE, 971, false, "unknown endpoint type");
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
		long wsa_error = WSAGetLastError();
		NETWORK_EVENT(error_level(wsa_error), ("transport:endpoint: socket() failed: error= %s", winsock_error_to_string(wsa_error)));
	}

	return success;
}

static bool transport_endpoint_get_socket_address(transport_address const *address, long *socket_address_size, byte socket_address_buffer[])
{
	bool success = false;

	match_assert(THIS_FILE, 1009, address);
	match_assert(THIS_FILE, 1010, socket_address_size);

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
		NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: get_socket_address() failed: unknown address type %d", address->address_length));
		break;
	}

	return success;
}

static bool transport_endpoint_get_transport_address(long socket_address_length, byte const socket_address_buffer[], transport_address *address)
{
	bool success = false;

	match_assert(THIS_FILE, 1061, socket_address_length>=0 && socket_address_length<=k_socket_address_size);
	match_assert(THIS_FILE, 1062, address);

	switch (socket_address_length)
	{
	case sizeof(sockaddr_in):
		{
			sockaddr_in const *ipv4_address = (sockaddr_in const *)socket_address_buffer;
			match_assert(THIS_FILE, 1070, ipv4_address->sin_family == AF_INET);

			address->address.ipv4_address = SWAP4(ipv4_address->sin_addr.S_un.S_addr);
			address->port = SWAP2(ipv4_address->sin_port);
			address->address_length = IPV4_ADDRESS_LENGTH;
			success = true;
		}
		break;
	case sizeof(sockaddr_in6):
		{
			sockaddr_in6 const *ipv6_address = (sockaddr_in6 const *)socket_address_buffer;
			match_assert(THIS_FILE, 1081, ipv6_address->sin6_family == AF_INET6);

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
			NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: get_transport_address() failed: unknown address type %d", socket_address_length));
			csmemset(address, 0, sizeof(*address));
		}
		break;
	}

	return success;
}

bool known_error_code(long error_code)
{
	bool known = false;

	switch (error_code)
	{
	case WSAENETUNREACH:
	case WSAECONNRESET:
	case WSAETIMEDOUT:
	case WSAECONNREFUSED:
	case WSAEHOSTUNREACH:
		known = true;
		break;
	default:
		break;
	}

	return known;
}

e_network_event_level error_level(long error_code)
{
	return known_error_code(error_code) ? _network_event_level_message : _network_event_level_warning;
}
