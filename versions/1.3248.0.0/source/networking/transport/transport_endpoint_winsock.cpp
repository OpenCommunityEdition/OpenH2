#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "networking/network_event.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_endpoint_set_winsock.h"
#include "networking/transport/transport_endpoint_winsock.h"
#include "networking/transport/transport_private.h"
#include "transport_winsock.h"

#undef memcpy
#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\transport\\transport_endpoint_winsock.cpp"

enum
{
	k_socket_address_size = 28,
};

/* ---------- macros */

/* The sockets of an endpoint are those of Winsock or those of xlive.dll: calls the function of the one or of the other. The name is ours. */
#define ENDPOINT_SOCKET_CALL(endpoint, winsock_function, xlive_function, arguments) \
	(TEST_BIT((endpoint)->flags, _endpoint_alpha) ? winsock_function arguments : xlive_function arguments)

struct s_network_host;

struct s_network_host_vtable
{
	void *unknown[41];
	long (*send)(s_network_host *, unsigned __int64 destination, void const *buffer, long length, long port);
	void *unknown150;
	long (*receive)(s_network_host *, void *buffer, long length, unsigned __int64 *source, long port);
};

struct s_network_host
{
	s_network_host_vtable *vtable;
};

extern s_network_host *g_network_host;

bool network_broadcast_enabled();

/* ---------- prototypes */

static short get_platform_socket_option(short option);
static bool transport_endpoint_create_socket(transport_endpoint *endpoint, transport_address const *address);
static bool transport_endpoint_get_socket_address(transport_address const *address, long *socket_address_size, byte socket_address_buffer[]);
static bool transport_endpoint_get_transport_address(long socket_address_length, byte const socket_address_buffer[], transport_address *address);
bool known_error_code(long error_code);
static long endpoint_socket_get_last_error(transport_endpoint const *endpoint);
static int endpoint_socket_get_name(transport_endpoint *endpoint, sockaddr *name, int *name_length);
static int endpoint_socket_get_peer_name(transport_endpoint *endpoint, sockaddr *name, int *name_length);

/* ---------- code */

transport_endpoint *transport_endpoint_create(short type)
{
	transport_endpoint *endpoint = NULL;

	if (transport_available())
	{
		endpoint = (transport_endpoint *)match_malloc(THIS_FILE, 76, sizeof(transport_endpoint));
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
	match_assert(THIS_FILE, 98, endpoint);
	match_assert(THIS_FILE, 102, (type == _transport_type_udp) || (type == _transport_type_vdp) || (type == _transport_type_tcp));

	endpoint->socket = INVALID_SOCKET;
	endpoint->type = type;
	endpoint->flags = FLAG(_endpoint_alpha);
}

void transport_endpoint_delete(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 117, endpoint!=NULL);

	transport_endpoint_disconnect(endpoint);
	match_free(THIS_FILE, 120, endpoint);
}

long transport_endpoint_get_option_value(transport_endpoint *endpoint, short option)
{
	long option_value = 0;
	int result;

	match_assert(THIS_FILE, 150, endpoint!=NULL);

	if (transport_available() && endpoint->socket != INVALID_SOCKET)
	{
		short platform_option = get_platform_socket_option(option);
		if (platform_option != NONE)
		{
			int option_length = sizeof(option_value);
			if (TEST_BIT(endpoint->flags, _endpoint_alpha))
				result = getsockopt(endpoint->socket, SOL_SOCKET, platform_option, (char *)&option_value, &option_length);
			else
				result = XSocketGetSockOpt(endpoint->socket, SOL_SOCKET, platform_option, (char *)&option_value, &option_length);
			if (result != 0)
			{
				long error = endpoint_socket_get_last_error(endpoint);
				NETWORK_EVENT(_network_event_level_error, (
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
		option = network_broadcast_enabled() ? SO_BROADCAST : NONE;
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

	match_assert(THIS_FILE, 198, endpoint!=NULL);

	if (transport_available() && endpoint->socket != INVALID_SOCKET)
	{
		short platform_option = get_platform_socket_option(option);
		if (platform_option != NONE)
		{
			void const *option_pointer = &value;
			option_length = sizeof(value);
			if (TEST_BIT(endpoint->flags, _endpoint_alpha))
				result = setsockopt(endpoint->socket, SOL_SOCKET, platform_option, (char const *)option_pointer, option_length);
			else
				result = XSocketSetSockOpt(endpoint->socket, SOL_SOCKET, platform_option, (char const *)option_pointer, option_length);
			if (result != 0)
			{
				long error = endpoint_socket_get_last_error(endpoint);
				NETWORK_EVENT(_network_event_level_error, (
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

	match_assert(THIS_FILE, 259, address);

	if (transport_available())
	{
		memset(address, 0, sizeof(*address));
		address->address_length = IPV4_ADDRESS_LENGTH;
		address->address.ipv4_address = 0;

		if (endpoint != NULL && endpoint->socket != INVALID_SOCKET)
		{
			byte address_buffer[k_socket_address_size];
			socket_address_length = k_socket_address_size;

			if (TEST_BIT(endpoint->flags, _endpoint_connected) &&
				!TEST_BIT(endpoint->flags, _endpoint_listening) &&
				endpoint_socket_get_peer_name(endpoint, (sockaddr *)address_buffer, &socket_address_length) == 0)
			{
				success = true;
			}
			else if (endpoint_socket_get_name(endpoint, (sockaddr *)address_buffer, &socket_address_length) == 0)
			{
				success = true;
			}
			else
			{
				long error = endpoint_socket_get_last_error(endpoint);
				NETWORK_EVENT(_network_event_level_error, (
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
	match_assert(THIS_FILE, 304, endpoint != NULL);

	return endpoint->type;
}

bool transport_endpoint_set_blocking(transport_endpoint *endpoint, bool blocking)
{
	bool success = true;
	bool currently_blocking;
	unsigned long flags;

	match_assert(THIS_FILE, 316, endpoint);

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
					if (TEST_BIT(endpoint->flags, _endpoint_alpha))
						success = ioctlsocket(endpoint->socket, FIONBIO, &flags) == 0;
					else
						success = XSocketIOCTLSocket(endpoint->socket, FIONBIO, &flags) == 0;
					if (success)
					{
						SET_BIT(endpoint->flags, _endpoint_blocking, true);
					}
					else
					{
						long error = endpoint_socket_get_last_error(endpoint);
						NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: failed to set endpoint blocking; error= %s", winsock_error_to_string(error)));
					}
				}
			}
			else
			{
				if (!blocking)
				{
					flags = 1;
					if (TEST_BIT(endpoint->flags, _endpoint_alpha))
						success = ioctlsocket(endpoint->socket, FIONBIO, &flags) == 0;
					else
						success = XSocketIOCTLSocket(endpoint->socket, FIONBIO, &flags) == 0;
					if (success)
					{
						SET_BIT(endpoint->flags, _endpoint_blocking, false);
					}
					else
					{
						long error = endpoint_socket_get_last_error(endpoint);
						NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: failed to set endpoint non-blocking; error= %s", winsock_error_to_string(error)));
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
	bool success;

	match_assert(THIS_FILE, 399, endpoint != NULL);
	match_assert(THIS_FILE, 400, address != NULL);

	if (transport_available())
	{
		byte address_buffer[k_socket_address_size];
		long address_length;

		if (transport_endpoint_get_socket_address(address, &address_length, address_buffer) &&
			transport_endpoint_create_socket(endpoint, address))
		{
			endpoint->port = address->port;
			if (g_network_host && (endpoint->port != 4600 || endpoint->type != _transport_type_tcp))
				return true;

			if (TEST_BIT(endpoint->flags, _endpoint_alpha))
				success = bind(endpoint->socket, (sockaddr const *)address_buffer, address_length) == 0;
			else
				success = XSocketBind(endpoint->socket, (sockaddr const *)address_buffer, address_length) == 0;
			if (!success)
			{
				long error = endpoint_socket_get_last_error(endpoint);
				NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: bind() failed: error= %s", winsock_error_to_string(error)));
			}
			return success;
		}
	}

	return false;
}

bool transport_endpoint_connect(transport_endpoint *endpoint, transport_address const *address)
{
	bool success = false;

	match_assert(THIS_FILE, 448, endpoint!=NULL);
	match_assert(THIS_FILE, 449, address!=NULL);

	if (transport_available())
	{
		byte address_buffer[k_socket_address_size];
		long address_length;

		if (transport_endpoint_get_socket_address(address, &address_length, address_buffer) &&
			transport_endpoint_create_socket(endpoint, address))
		{
			endpoint->port = address->port;
			if (TEST_BIT(endpoint->flags, _endpoint_alpha))
				success = connect(endpoint->socket, (sockaddr const *)address_buffer, address_length) == 0;
			else
				success = XSocketConnect(endpoint->socket, (sockaddr const *)address_buffer, address_length) == 0;
			if (success)
			{
				SET_BIT(endpoint->flags, _endpoint_connected, true);
				SET_BIT(endpoint->flags, _endpoint_clientside, true);
			}
			else
			{
				long error = endpoint_socket_get_last_error(endpoint);
				NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: connect() failed: error= %s", winsock_error_to_string(error)));
			}
		}
	}

	return success;
}

bool transport_endpoint_test(transport_endpoint *endpoint, transport_address const *address)
{
	bool success = false;

	match_assert(THIS_FILE, 495, endpoint!=NULL);
	match_assert(THIS_FILE, 496, address!=NULL);

	if (transport_available())
	{
		byte address_buffer[k_socket_address_size];
		long address_length;

		if (transport_endpoint_get_socket_address(address, &address_length, address_buffer) &&
			transport_endpoint_create_socket(endpoint, address))
		{
			endpoint->port = address->port;
			if (TEST_BIT(endpoint->flags, _endpoint_alpha))
				success = connect(endpoint->socket, (sockaddr const *)address_buffer, address_length) == 0;
			else
				success = XSocketConnect(endpoint->socket, (sockaddr const *)address_buffer, address_length) == 0;
			if (success)
			{
				SET_BIT(endpoint->flags, _endpoint_connected, true);
				SET_BIT(endpoint->flags, _endpoint_clientside, true);
			}
		}
	}

	transport_endpoint_disconnect(endpoint);

	return success;
}

void transport_endpoint_disconnect(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 537, endpoint != NULL);

	if (endpoint->socket != INVALID_SOCKET)
	{
		if (transport_available())
		{
			bool closed;

			if (TEST_BIT(endpoint->flags, _endpoint_connected))
			{
				if (TEST_BIT(endpoint->flags, _endpoint_alpha))
					closed = shutdown(endpoint->socket, SD_BOTH) == 0;
				else
					closed = XSocketShutdown(endpoint->socket, SD_BOTH) == 0;
				if (!closed)
				{
					long error = endpoint_socket_get_last_error(endpoint);
					NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: shutdown() failed: error= %s", winsock_error_to_string(error)));
				}
			}
			if (TEST_BIT(endpoint->flags, _endpoint_alpha))
				closed = closesocket(endpoint->socket) == 0;
			else
				closed = XSocketClose(endpoint->socket) == 0;
			if (!closed)
			{
				long error = endpoint_socket_get_last_error(endpoint);
				NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: closesocket() failed: error= %s", winsock_error_to_string(error)));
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

	match_assert(THIS_FILE, 601, endpoint!=NULL);
	match_assert(THIS_FILE, 602, endpoint->socket!=INVALID_SOCKET);

	if (transport_available())
	{
		if (TEST_BIT(endpoint->flags, _endpoint_alpha))
			success = listen(endpoint->socket, k_maximum_outstanding_connect_requests) == 0;
		else
			success = XSocketListen(endpoint->socket, k_maximum_outstanding_connect_requests) == 0;
		if (success)
		{
			SET_BIT(endpoint->flags, _endpoint_listening, true);
		}
		else
		{
			long error = endpoint_socket_get_last_error(endpoint);
			NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: listen() failed: error= %s", winsock_error_to_string(error)));
		}
	}

	return success;
}

transport_endpoint *transport_endpoint_accept(transport_endpoint *listening_endpoint)
{
	byte address_buffer[k_socket_address_size] = { 0 };
	transport_endpoint *endpoint = NULL;
	int new_socket;
	int address_length = k_socket_address_size;

	if (transport_available())
	{
		match_assert(THIS_FILE, 641, listening_endpoint!=NULL);
		match_assert(THIS_FILE, 642, listening_endpoint->socket!=INVALID_SOCKET);
		match_assert(THIS_FILE, 643, TEST_BIT(listening_endpoint->flags, _endpoint_listening));

		new_socket = ENDPOINT_SOCKET_CALL(listening_endpoint, accept, XSocketAccept, (listening_endpoint->socket, (sockaddr *)address_buffer, &address_length));
		if (new_socket != INVALID_SOCKET)
		{
			endpoint = transport_endpoint_create(listening_endpoint->type);
			if (endpoint != NULL)
			{
				endpoint->socket = new_socket;
				SET_BIT(endpoint->flags, _endpoint_connected, true);
				SET_BIT(endpoint->flags, _endpoint_alpha, TEST_BIT(listening_endpoint->flags, _endpoint_alpha));
			}
		}
		else
		{
			long error = endpoint_socket_get_last_error(listening_endpoint);
			if (error != WSAEWOULDBLOCK)
			{
				NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: accept() failed: error= %s", winsock_error_to_string(error)));
			}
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

long transport_endpoint_read(transport_endpoint *endpoint, void *buffer, long length)
{
	long bytes_read = 0;

	match_assert(THIS_FILE, 698, endpoint!=NULL);
	match_assert(THIS_FILE, 699, buffer!=NULL);
	match_assert(THIS_FILE, 700, length>0);
	match_assert(THIS_FILE, 701, endpoint->socket!=INVALID_SOCKET);

	if (transport_available())
	{
		if (TEST_BIT(endpoint->flags, _endpoint_connected))
		{
			bytes_read = ENDPOINT_SOCKET_CALL(endpoint, recv, XSocketRecv, (endpoint->socket, (char *)buffer, length, 0));
			if (bytes_read == SOCKET_ERROR)
			{
				long wsa_error = endpoint_socket_get_last_error(endpoint);
				if (wsa_error == WSAEWOULDBLOCK)
				{
					bytes_read = _transport_readwrite_error_would_block;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("transport:read: recv() failed w/ unknown error '%s'", winsock_error_to_string(wsa_error)));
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
				match_assert(THIS_FILE, 741, bytes_read>0);
			}
		}
	}

	return bytes_read;
}

long transport_endpoint_write(transport_endpoint *endpoint, void const *buffer, long length)
{
	long bytes_written = 0;
	long wsa_error;

	match_assert(THIS_FILE, 757, endpoint!=NULL);
	match_assert(THIS_FILE, 758, buffer!=NULL);
	match_assert(THIS_FILE, 759, length>0);
	match_assert(THIS_FILE, 760, endpoint->socket!=INVALID_SOCKET);

	if (transport_available())
	{
		if (TEST_BIT(endpoint->flags, _endpoint_connected))
		{
			bytes_written = ENDPOINT_SOCKET_CALL(endpoint, send, XSocketSend, (endpoint->socket, (char const *)buffer, length, 0));
			switch (bytes_written)
			{
			case SOCKET_ERROR:
				wsa_error = endpoint_socket_get_last_error(endpoint);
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
						NETWORK_EVENT(_network_event_level_error, ("transport:write: send() failed w/ unknown error '%s'", winsock_error_to_string(wsa_error)));
						bytes_written = _transport_readwrite_error_unknown;
					}
					break;
				}
				break;
			default:
				match_assert(THIS_FILE, 793, bytes_written>0);
				break;
			}
		}
	}

	return bytes_written;
}

long transport_endpoint_read_from(transport_endpoint *endpoint, void *buffer, long length, transport_address *source)
{
	byte address_buffer[k_socket_address_size] = { 0 };
	int address_length = k_socket_address_size;
	long bytes_read = _transport_readwrite_error_unknown;

	match_assert(THIS_FILE, 812, endpoint!=NULL);
	match_assert(THIS_FILE, 813, buffer!=NULL);
	match_assert(THIS_FILE, 814, length>0);
	match_assert(THIS_FILE, 815, source!=NULL);
	match_assert(THIS_FILE, 816, endpoint->socket!=INVALID_SOCKET);
	match_assert(THIS_FILE, 817, endpoint->type!=_transport_type_unix);

	if (transport_available())
	{
		if (g_network_host && (endpoint->port != 4600 || endpoint->type != _transport_type_tcp))
		{
			unsigned __int64 host_address = 0;
			bytes_read = g_network_host->vtable->receive(g_network_host, buffer, length, &host_address, endpoint->port);
			if (bytes_read > 0)
			{
				source->address_length = sizeof(host_address);
				source->port = endpoint->port;
				memset(&source->address, 0, sizeof(source->address));
				source->address.host_address = host_address;
			}
		}
		else
		{
			if (TEST_BIT(endpoint->flags, _endpoint_alpha))
			{
				WSABUF wsabuf;
				wsabuf.len = length;
				wsabuf.buf = (char *)buffer;
				dword flags = 0;
				dword bytes_received;
				int result = WSARecvFrom(endpoint->socket, &wsabuf, 1, &bytes_received, &flags, (sockaddr *)address_buffer, &address_length, NULL, NULL);
				bytes_read = bytes_received;
				if (result != 0)
				{
					if (WSAGetLastError() == WSAEWOULDBLOCK)
						return _transport_readwrite_error_would_block;
					bytes_read = SOCKET_ERROR;
				}
			}
			else
			{
				bytes_read = XSocketRecvFrom(endpoint->socket, (char *)buffer, length, 0, (sockaddr *)address_buffer, &address_length);
			}
			if (bytes_read == SOCKET_ERROR)
			{
				long wsa_error = endpoint_socket_get_last_error(endpoint);
				if (wsa_error == WSAEWOULDBLOCK)
				{
					bytes_read = _transport_readwrite_error_would_block;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("transport:read: recvfrom() failed w/ unknown error '%s'", winsock_error_to_string(wsa_error)));
					bytes_read = _transport_readwrite_error_unknown;
				}
			}
			else
			{
				match_assert(THIS_FILE, 889, bytes_read>=0);
				transport_endpoint_get_transport_address(address_length, address_buffer, source);
			}
		}
	}

	return bytes_read;
}

bool transport_endpoint_readable(transport_endpoint *endpoint)
{
	bool readable = false;

	match_assert(THIS_FILE, 980, endpoint!=NULL);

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

				if (TEST_BIT(endpoint->flags, _endpoint_alpha))
				{
					readable = select(1, &readable_set, NULL, NULL, &timeout) == 1 && FD_ISSET(endpoint->socket, &readable_set);
				}
				else
				{
					readable = XSocketSelect(1, &readable_set, NULL, NULL, &timeout) == 1 && FD_ISSET(endpoint->socket, &readable_set);
				}
			}
		}
	}

	return readable;
}

bool transport_endpoint_writeable(transport_endpoint *endpoint)
{
	bool writeable = false;

	match_assert(THIS_FILE, 1023, endpoint!=NULL);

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

			if (TEST_BIT(endpoint->flags, _endpoint_alpha))
			{
				writeable = select(1, NULL, &writeable_set, NULL, &timeout) == 1 && FD_ISSET(endpoint->socket, &writeable_set);
			}
			else
			{
				writeable = XSocketSelect(1, NULL, &writeable_set, NULL, &timeout) == 1 && FD_ISSET(endpoint->socket, &writeable_set);
			}
		}
	}

	return writeable;
}

bool transport_endpoint_connected(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 1051, endpoint!=NULL);

	return TEST_BIT(endpoint->flags, _endpoint_connected);
}

bool transport_endpoint_listening(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 1059, endpoint!=NULL);

	return TEST_BIT(endpoint->flags, _endpoint_listening);
}

bool transport_endpoint_blocking(transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 1067, endpoint!=NULL);

	return TEST_BIT(endpoint->flags, _endpoint_blocking);
}

bool transport_endpoint_async_connect(transport_endpoint *endpoint, transport_address const *address)
{
	bool success = false;

	match_assert(THIS_FILE, 1080, endpoint!=NULL);
	match_assert(THIS_FILE, 1081, address!=NULL);

	if (transport_available())
	{
		byte address_buffer[k_socket_address_size];
		long address_length;

		if (transport_endpoint_get_socket_address(address, &address_length, address_buffer) &&
			transport_endpoint_create_socket(endpoint, address))
		{
			if (transport_endpoint_set_blocking(endpoint, false))
			{
				if (TEST_BIT(endpoint->flags, _endpoint_alpha))
					success = connect(endpoint->socket, (sockaddr const *)address_buffer, address_length) == 0;
				else
					success = XSocketConnect(endpoint->socket, (sockaddr const *)address_buffer, address_length) == 0;
				if (success)
				{
					SET_BIT(endpoint->flags, _endpoint_connected, true);
					SET_BIT(endpoint->flags, _endpoint_clientside, true);
					success = true;
				}
				else
				{
					long wsa_error = endpoint_socket_get_last_error(endpoint);
					if (wsa_error == WSAEWOULDBLOCK)
					{
						success = true;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: connect() failed: error= %s", winsock_error_to_string(wsa_error)));
					}
				}
			}
			else
			{
				long wsa_error = endpoint_socket_get_last_error(endpoint);
				NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: transport_endpoint_set_blocking() failed: error= %s", winsock_error_to_string(wsa_error)));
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

	match_assert(THIS_FILE, 1154, endpoint!=NULL);
	match_assert(THIS_FILE, 1155, is_connected);

	*is_connected = false;

	if (transport_available())
	{
		if (endpoint->socket != INVALID_SOCKET)
		{
			FD_SET(endpoint->socket, &writeable_set);
			FD_SET(endpoint->socket, &except_set);

			if (TEST_BIT(endpoint->flags, _endpoint_alpha))
				success = select(0, NULL, &writeable_set, &except_set, &timeout) != SOCKET_ERROR;
			else
				success = XSocketSelect(0, NULL, &writeable_set, &except_set, &timeout) != SOCKET_ERROR;
			if (success)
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
				long wsa_error = endpoint_socket_get_last_error(endpoint);
				NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: transport_endpoint_async_is_connected() failed in select(): error= %s", winsock_error_to_string(wsa_error)));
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

	match_assert(THIS_FILE, 1230, endpoint);
	match_assert(THIS_FILE, 1231, address);

	if (endpoint->socket == INVALID_SOCKET)
	{
		long socket_type = 0;
		long socket_protocol = 0;
		long family = NONE;

		switch (endpoint->type)
		{
		case _transport_type_vdp:
			socket_type = SOCK_DGRAM;
			socket_protocol = IPPROTO_VDP;
			break;
		case _transport_type_udp:
			socket_type = SOCK_DGRAM;
			socket_protocol = IPPROTO_UDP;
			break;
		case _transport_type_tcp:
			socket_type = SOCK_STREAM;
			socket_protocol = IPPROTO_TCP;
			break;
		default:
			match_vassert(THIS_FILE, 1254, false, "unknown endpoint type");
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

		if (TEST_BIT(endpoint->flags, _endpoint_alpha))
		{
			endpoint->socket = WSASocketW(family, socket_type, socket_protocol, NULL, 0, WSA_FLAG_OVERLAPPED);
			int ipv6_only = 0;
			setsockopt(endpoint->socket, IPPROTO_IPV6, IPV6_V6ONLY, (char const *)&ipv6_only, sizeof(ipv6_only));
		}
		else
		{
			endpoint->socket = XSocketCreate(family, socket_type, socket_protocol);
		}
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
		long wsa_error = endpoint_socket_get_last_error(endpoint);
		NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: socket() failed: error= %s", winsock_error_to_string(wsa_error)));
	}

	return success;
}

/* The names of the functions endpoint_socket_... are ours. */

static long endpoint_socket_get_last_error(transport_endpoint const *endpoint)
{
	if (TEST_BIT(endpoint->flags, _endpoint_alpha))
	{
		return WSAGetLastError();
	}
	else
	{
		return XWSAGetLastError();
	}
}

static bool transport_endpoint_get_socket_address(transport_address const *address, long *socket_address_size, byte socket_address_buffer[])
{
	bool success = false;

	match_assert(THIS_FILE, 1315, address);
	match_assert(THIS_FILE, 1316, socket_address_size);

	*socket_address_size = 0;
	memset(socket_address_buffer, 0, k_socket_address_size);

	switch (address->address_length)
	{
	case IPV4_ADDRESS_LENGTH:
		{
			sockaddr_in *ipv4_address = (sockaddr_in *)socket_address_buffer;

			ipv4_address->sin_family = AF_INET;
			ipv4_address->sin_addr.s_addr = XSocketHTONL(address->address.ipv4_address);
			ipv4_address->sin_port = XSocketHTONS(address->port);

			*socket_address_size = sizeof(sockaddr_in);
			success = true;
		}
		break;
	case IPV6_ADDRESS_LENGTH:
		{
			sockaddr_in6 *ipv6_address = (sockaddr_in6 *)socket_address_buffer;

			ipv6_address->sin6_family = AF_INET6;
			ipv6_address->sin6_addr.s6_words[0] = XSocketHTONS(address->address.ipv6_address[0]);
			ipv6_address->sin6_addr.s6_words[1] = XSocketHTONS(address->address.ipv6_address[1]);
			ipv6_address->sin6_addr.s6_words[2] = XSocketHTONS(address->address.ipv6_address[2]);
			ipv6_address->sin6_addr.s6_words[3] = XSocketHTONS(address->address.ipv6_address[3]);
			ipv6_address->sin6_addr.s6_words[4] = XSocketHTONS(address->address.ipv6_address[4]);
			ipv6_address->sin6_addr.s6_words[5] = XSocketHTONS(address->address.ipv6_address[5]);
			ipv6_address->sin6_addr.s6_words[6] = XSocketHTONS(address->address.ipv6_address[6]);
			ipv6_address->sin6_addr.s6_words[7] = XSocketHTONS(address->address.ipv6_address[7]);
			ipv6_address->sin6_port = XSocketHTONS(address->port);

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

	match_assert(THIS_FILE, 1369, socket_address_length>=0 && socket_address_length<=k_socket_address_size);
	match_assert(THIS_FILE, 1370, address);

	switch (socket_address_length)
	{
	case sizeof(sockaddr_in):
		{
			sockaddr_in const *ipv4_address = (sockaddr_in const *)socket_address_buffer;
			match_assert(THIS_FILE, 1378, ipv4_address->sin_family == AF_INET);

			address->address.ipv4_address = XSocketNTOHL(ipv4_address->sin_addr.s_addr);
			address->port = XSocketNTOHS(ipv4_address->sin_port);
			address->address_length = IPV4_ADDRESS_LENGTH;
			success = true;
		}
		break;
	case sizeof(sockaddr_in6):
		{
			sockaddr_in6 const *ipv6_address = (sockaddr_in6 const *)socket_address_buffer;
			match_assert(THIS_FILE, 1389, ipv6_address->sin6_family == AF_INET6);

			address->address.ipv6_address[0] = XSocketNTOHS(ipv6_address->sin6_addr.s6_words[0]);
			address->address.ipv6_address[1] = XSocketNTOHS(ipv6_address->sin6_addr.s6_words[1]);
			address->address.ipv6_address[2] = XSocketNTOHS(ipv6_address->sin6_addr.s6_words[2]);
			address->address.ipv6_address[3] = XSocketNTOHS(ipv6_address->sin6_addr.s6_words[3]);
			address->address.ipv6_address[4] = XSocketNTOHS(ipv6_address->sin6_addr.s6_words[4]);
			address->address.ipv6_address[5] = XSocketNTOHS(ipv6_address->sin6_addr.s6_words[5]);
			address->address.ipv6_address[6] = XSocketNTOHS(ipv6_address->sin6_addr.s6_words[6]);
			address->address.ipv6_address[7] = XSocketNTOHS(ipv6_address->sin6_addr.s6_words[7]);
			address->port = XSocketNTOHS(ipv6_address->sin6_port);
			address->address_length = IPV6_ADDRESS_LENGTH;
			success = true;
		}
		break;
	default:
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: get_transport_address() failed: unknown address type %d", socket_address_length));
			memset(address, 0, sizeof(*address));
		}
		break;
	}

	return success;
}

static int endpoint_socket_get_peer_name(transport_endpoint *endpoint, sockaddr *name, int *name_length)
{
	if (TEST_BIT(endpoint->flags, _endpoint_alpha))
	{
		return getpeername(endpoint->socket, name, name_length);
	}
	else
	{
		return XSocketGetPeerName(endpoint->socket, name, name_length);
	}
}

static int endpoint_socket_get_name(transport_endpoint *endpoint, sockaddr *name, int *name_length)
{
	if (TEST_BIT(endpoint->flags, _endpoint_alpha))
	{
		return getsockname(endpoint->socket, name, name_length);
	}
	else
	{
		return XSocketGetSockName(endpoint->socket, name, name_length);
	}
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
