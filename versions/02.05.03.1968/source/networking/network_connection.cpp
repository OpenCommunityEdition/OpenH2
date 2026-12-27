/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "memory/circular_queue.h"
#include "networking/bungiexnet/message_header.h"
#include "networking/network_connection.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_endpoint_set_winsock.h"
#include "networking/transport/transport_endpoint_winsock.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\network_connection.cpp"

enum
{
	_connection_closed_bit = 4,
	_connection_going_stale_bit
};

enum
{
	MAXIMUM_RESERVED_NETWORK_PORT = 1023,
	MAXIMUM_SERVER_CLIENT_CONNECTIONS = 4,
	MAXIMUM_SERVER_ENDPOINTS = MAXIMUM_SERVER_CLIENT_CONNECTIONS + 1,
	SERVER_UNRELIABLE_INCOMING_QUEUE_SIZE = 16 * DATAGRAM_MAXIMUM_SIZE,
	CLIENT_RELIABLE_INCOMING_QUEUE_SIZE = 16 * RELIABLE_MESSAGE_MAXIMUM_SIZE,
	CLIENT_UNRELIABLE_INCOMING_QUEUE_SIZE = 4 * DATAGRAM_MAXIMUM_SIZE,
	CONNECTION_GOING_STALE_MILLISECONDS = 5000,
	CONNECTION_BLOCKED_WARNING_MILLISECONDS = 1000,
	TRAFFIC_LOG_NAME_LENGTH = 128
};

enum
{
	_network_connection_traffic_event_open = 0,
	_network_connection_traffic_event_close,
	_network_connection_traffic_event_datagram_sent,
	_network_connection_traffic_event_datagram_received,
	_network_connection_traffic_event_stream_bytes_sent,
	_network_connection_traffic_event_stream_bytes_received,
	_network_connection_traffic_event_stream_message_sent,
	_network_connection_traffic_event_stream_message_received,
	k_number_of_network_connection_traffic_events
};

/* ---------- macros */

#define TRAFFIC_LOG_SECONDS(connection) ((system_milliseconds() - (connection)->traffic_log_start_time) / 1000.0)

/* ---------- types */

struct network_connection
{
	transport_endpoint *reliable_endpoint;
	transport_endpoint *unreliable_endpoint;
	unsigned long last_activity;
	network_connection_rejection_procedure rejection_proc;
	circular_queue *reliable_incoming_queue;
	circular_queue *unreliable_incoming_queue;
	FILE *traffic_log;
	unsigned long traffic_log_start_time;
	long datagrams_sent;
	long datagrams_received;
	long stream_messages_sent;
	long stream_messages_received;
	unsigned long flags;
	word well_known_port;
};

struct server_network_connection
{
	network_connection connection;
	transport_endpoint_set *endpoint_set;
	network_connection *client_list[MAXIMUM_SERVER_CLIENT_CONNECTIONS];
	bool accepting_connections;
};

/* ---------- prototypes */

static bool network_client_reliable_connection_read(network_connection *connection, message_header *message, word *buffer_size, transport_address *source_address);
static bool network_client_unreliable_connection_read(network_connection *connection, message_header *message, word *buffer_size, transport_address *source_address);
static bool network_connection_idle_server_reliable_endpoint(server_network_connection *connection, network_connection **new_client_connection);
static network_connection *network_connection_create_client_from_endpoint(transport_endpoint *reliable_endpoint);
static bool network_connection_idle_client_reliable_endpoint(network_connection *connection);
static void network_connection_log_traffic_event(network_connection *connection, int event, int amount);

/* ---------- globals */

bool global_connection_dont_timeout = false;

/* ---------- public code */

network_connection *network_connection_new(unsigned long flags, unsigned short well_known_port)
{
	network_connection *connection = NULL;
	long reliable_queue_size = 0;
	long unreliable_queue_size = 0;

	match_assert(THIS_FILE, 153, (flags&FLAG(_connection_create_server_bit))|| (flags&FLAG(_connection_create_clientside_client_bit)));

	if (flags & FLAG(_connection_create_server_bit))
	{
		server_network_connection *server;

		match_assert(THIS_FILE, 159, well_known_port > MAXIMUM_RESERVED_NETWORK_PORT);

		server = (server_network_connection *)calloc(1, sizeof(server_network_connection));
		if (server)
		{
			server->accepting_connections = true;
			server->endpoint_set = transport_endpoint_set_create(MAXIMUM_SERVER_ENDPOINTS);
			if (server->endpoint_set)
			{
				connection = &server->connection;
				reliable_queue_size = 0;
				unreliable_queue_size = SERVER_UNRELIABLE_INCOMING_QUEUE_SIZE;
			}
			else
			{
				network_connection_delete(&server->connection);
			}
		}
	}
	else if (flags & FLAG(_connection_create_clientside_client_bit))
	{
		connection = (network_connection *)calloc(1, sizeof(network_connection));
		if (connection)
		{
			reliable_queue_size = CLIENT_RELIABLE_INCOMING_QUEUE_SIZE;
			unreliable_queue_size = CLIENT_UNRELIABLE_INCOMING_QUEUE_SIZE;
		}
	}

	if (connection)
	{
		bool success = true;

		network_connection_keep_alive(connection);
		connection->flags = flags;
		connection->reliable_endpoint = transport_endpoint_create(_transport_type_tcp);
		if (!connection->reliable_endpoint)
		{
			success = false;
		}

		if (success && (flags & FLAG(_connection_create_server_bit)))
		{
			transport_address address;

			transport_get_listen_address(&address, well_known_port);
			if (transport_endpoint_bind(connection->reliable_endpoint, &address))
			{
				if (transport_endpoint_set_blocking(connection->reliable_endpoint, false))
				{
					if (transport_endpoint_listen(connection->reliable_endpoint))
					{
						if (transport_endpoint_set_add_endpoint(((server_network_connection *)connection)->endpoint_set, connection->reliable_endpoint))
						{
							success = true;
						}
						else
						{
							success = false;
						}
					}
					else
					{
						success = false;
					}
				}
				else
				{
					success = false;
				}
			}
			else
			{
				success = false;
			}
		}

		if (success)
		{
			connection->well_known_port = well_known_port;
			connection->unreliable_endpoint = transport_endpoint_create(_transport_type_udp);
			if (connection->unreliable_endpoint)
			{
				transport_address address;

				transport_get_listen_address(&address, well_known_port);
				if (transport_endpoint_bind(connection->unreliable_endpoint, &address))
				{
					if (transport_endpoint_set_blocking(connection->unreliable_endpoint, false))
					{
						success = transport_endpoint_set_option_value(connection->unreliable_endpoint, _transport_endpoint_option_broadcast, true);
					}
					else
					{
						success = false;
					}
				}
				else
				{
					success = false;
				}
			}
			else
			{
				success = false;
			}
		}

		if (success && reliable_queue_size)
		{
			connection->reliable_incoming_queue = circular_queue_new("incoming-reliable", reliable_queue_size);
			if (!connection->reliable_incoming_queue)
			{
				success = false;
			}
		}

		if (success && unreliable_queue_size)
		{
			connection->unreliable_incoming_queue = circular_queue_new("incoming-unreliable", unreliable_queue_size);
			if (!connection->unreliable_incoming_queue)
			{
				success = false;
			}
		}

		if (!success)
		{
			network_connection_delete(connection);
			connection = NULL;
		}
		else
		{
			network_connection_log_traffic_event(connection, _network_connection_traffic_event_open, 1);
		}
	}

	return connection;
}

void network_connection_delete(network_connection *connection)
{
	if (connection)
	{
		long client_index;

		network_connection_log_traffic_event(connection, _network_connection_traffic_event_close, 1);

		if (connection->reliable_endpoint)
		{
			transport_endpoint_delete(connection->reliable_endpoint);
		}

		if (connection->unreliable_endpoint)
		{
			transport_endpoint_delete(connection->unreliable_endpoint);
		}

		if (connection->reliable_incoming_queue)
		{
			circular_queue_delete(connection->reliable_incoming_queue);
		}

		if (connection->unreliable_incoming_queue)
		{
			circular_queue_delete(connection->unreliable_incoming_queue);
		}

		if (connection->flags & FLAG(_connection_create_server_bit))
		{
			server_network_connection *server = (server_network_connection *)connection;

			client_index = 0;
			if (server->client_list)
			{
				while (client_index < MAXIMUM_SERVER_CLIENT_CONNECTIONS)
				{
					if (server->client_list[client_index])
					{
						if (server->endpoint_set)
						{
							transport_endpoint_set_remove_endpoint(server->endpoint_set, server->client_list[client_index]->reliable_endpoint);
						}
						network_connection_delete(server->client_list[client_index]);
					}
					client_index++;
				}
			}

			if (server->endpoint_set)
			{
				transport_endpoint_set_delete(server->endpoint_set);
			}
		}

		match_free(THIS_FILE, 319, connection);
	}
}

void network_server_allow_client_connections(network_connection *server_connection, bool allow_client_connections)
{
	server_network_connection *server = (server_network_connection *)server_connection;

	match_assert(THIS_FILE, 331, server_connection);
	match_assert(THIS_FILE, 332, server_connection->flags&FLAG(_connection_create_server_bit));

	server->accepting_connections = allow_client_connections;
}

bool network_connection_connected(network_connection *connection)
{
	match_assert(THIS_FILE, 342, connection);

	return ((connection->flags & FLAG(_connection_create_clientside_client_bit)) || (connection->flags & FLAG(_connection_create_serverside_client_bit))) &&
		connection->reliable_endpoint &&
		transport_endpoint_connected(connection->reliable_endpoint);
}

bool network_connection_write(network_connection *connection, unsigned short *message, unsigned short buffer_size, transport_address const *dest_address, bool reliable)
{
	bool success = false;
	long result = 0;

	match_assert(THIS_FILE, 362, message);
	match_assert(THIS_FILE, 363, buffer_size);
	match_assert(THIS_FILE, 364, connection);
	match_vassert(THIS_FILE, 366, GET_MESSAGE_SIZE(*message) == buffer_size, "bad message or buffer_size parameter");

	byte_swap_message_header(message, _byte_order_network);

	if (connection->flags & FLAG(_connection_create_server_bit))
	{
		match_assert(THIS_FILE, 373, !reliable);
		match_assert(THIS_FILE, 374, dest_address);

		if (buffer_size > DATAGRAM_MAXIMUM_SIZE)
		{
			error(_error_silent, "buffer size was %d max is %d", buffer_size, DATAGRAM_MAXIMUM_SIZE);
		}
		match_assert(THIS_FILE, 380, buffer_size <= DATAGRAM_MAXIMUM_SIZE);

		result = transport_endpoint_write_to(connection->unreliable_endpoint, message, buffer_size, dest_address);
		network_connection_log_traffic_event(connection, _network_connection_traffic_event_datagram_sent, buffer_size);
	}
	else if (reliable)
	{
		bool would_block = false;
		long bytes_sent;

		match_vassert(THIS_FILE, 392, buffer_size <= RELIABLE_MESSAGE_MAXIMUM_SIZE, "message size exceeds maximum allowed size");
		match_assert(THIS_FILE, 394, (connection->flags&FLAG(_connection_create_clientside_client_bit)) || (connection->flags&FLAG(_connection_create_serverside_client_bit)));

		do
		{
			bytes_sent = transport_endpoint_write(connection->reliable_endpoint, message, buffer_size);
			would_block = false;

			if (bytes_sent > 0)
			{
				result = 1;
				network_connection_log_traffic_event(connection, _network_connection_traffic_event_stream_bytes_sent, bytes_sent);
			}
			else if (bytes_sent == _transport_readwrite_error_would_block)
			{
				would_block = true;
			}
			else
			{
				SET_FLAG(connection->flags, _connection_closed_bit, true);
				error(_error_silent, "transport_endpoint_write() failed");
			}
		} while (would_block);

		network_connection_log_traffic_event(connection, _network_connection_traffic_event_stream_message_sent, result);
	}
	else if (connection->unreliable_endpoint)
	{
		match_vassert(THIS_FILE, 423, buffer_size <= DATAGRAM_MAXIMUM_SIZE, "message size exceeds maximum allowed size");

		if (!dest_address)
		{
			if (transport_endpoint_connected(connection->unreliable_endpoint))
			{
				result = transport_endpoint_write(connection->unreliable_endpoint, message, buffer_size);
				network_connection_log_traffic_event(connection, _network_connection_traffic_event_datagram_sent, buffer_size);
			}
		}
		else
		{
			result = transport_endpoint_write_to(connection->unreliable_endpoint, message, buffer_size, dest_address);
			network_connection_log_traffic_event(connection, _network_connection_traffic_event_datagram_sent, buffer_size);
		}
	}

	if (!reliable)
	{
		success = true;
	}
	else
	{
		success = result > 0;
	}

	return success;
}

bool network_connection_read(network_connection *connection, unsigned short *message, unsigned short *buffer_size, transport_address *source_address)
{
	bool success;

	if (connection->flags & FLAG(_connection_create_server_bit))
	{
		success = network_client_unreliable_connection_read(connection, message, buffer_size, source_address);
	}
	else
	{
		match_assert(THIS_FILE, 471, connection->flags&FLAG(_connection_create_clientside_client_bit) || connection->flags&FLAG(_connection_create_serverside_client_bit));

		success = network_client_reliable_connection_read(connection, message, buffer_size, source_address);
		if (!success && (connection->flags & FLAG(_connection_create_clientside_client_bit)))
		{
			success = network_client_unreliable_connection_read(connection, message, buffer_size, source_address);
		}
	}

	return success;
}

bool network_server_close_client_connection(network_connection *server_connection, network_connection *client_connection)
{
	bool success = false;
	server_network_connection *server = (server_network_connection *)server_connection;
	long client_index;

	match_assert(THIS_FILE, 494, server_connection);
	match_assert(THIS_FILE, 495, client_connection);
	match_assert(THIS_FILE, 496, server_connection->flags & FLAG(_connection_create_server_bit));
	match_assert(THIS_FILE, 497, server->endpoint_set);
	match_assert(THIS_FILE, 498, server->client_list);

	for (client_index = 0; client_index < MAXIMUM_SERVER_ENDPOINTS; client_index++)
	{
		if (server->client_list[client_index] && server->client_list[client_index] == client_connection)
		{
			if (client_connection->reliable_endpoint &&
				!transport_endpoint_set_remove_endpoint(server->endpoint_set, server->client_list[client_index]->reliable_endpoint))
			{
				error(_error_silent, "failed to remove a client endpoint from the server's endpoint set (maybe it was already removed)");
			}
			network_connection_delete(server->client_list[client_index]);
			server->client_list[client_index] = NULL;
			success = true;
			break;
		}
	}

	return success;
}

bool network_connection_idle(network_connection *connection, long timeout, network_connection **new_client_connection)
{
	unsigned long time = system_milliseconds();
	bool success = true;

	match_assert(THIS_FILE, 530, connection);

	SET_FLAG(connection->flags, _connection_going_stale_bit, false);

	if (network_connection_is_loopback(connection) || !timeout)
	{
		connection->last_activity = time;
	}
	else
	{
		if (time > connection->last_activity + CONNECTION_GOING_STALE_MILLISECONDS)
		{
			SET_FLAG(connection->flags, _connection_going_stale_bit, true);
		}

		if (time > connection->last_activity + timeout)
		{
			if (global_connection_dont_timeout)
			{
				error(_error_silent, "dont timeout is active so not timing out of a connection");
				connection->last_activity = time;
			}
			else
			{
				error(_error_silent, "timeout in network_connection_idle");
				success = false;
			}
		}
	}

	if (success)
	{
		if (connection->flags & FLAG(_connection_create_server_bit))
		{
			success = network_connection_idle_server_reliable_endpoint((server_network_connection *)connection, new_client_connection);
			if (!success)
			{
				error(_error_silent, "network_connection_idle_server_reliable_endpoint failed");
			}
		}
		else if ((connection->flags & FLAG(_connection_create_clientside_client_bit)) || (connection->flags & FLAG(_connection_create_serverside_client_bit)))
		{
			success = network_connection_idle_client_reliable_endpoint(connection);
			if (!success)
			{
				error(_error_silent, "network_connection_idle_client_reliable_endpoint failed");
			}
		}

		if (success && connection->unreliable_endpoint)
		{
			byte buffer[DATAGRAM_MAXIMUM_SIZE + sizeof(unsigned long)];
			long free_space = circular_queue_free_space(connection->unreliable_incoming_queue);

			while (success && free_space >= DATAGRAM_MAXIMUM_SIZE + sizeof(unsigned long))
			{
				transport_address source_address;
				long bytes_read;
				unsigned long ipv4_address;

				if (transport_endpoint_connected(connection->unreliable_endpoint))
				{
					bytes_read = transport_endpoint_read(connection->unreliable_endpoint, buffer, DATAGRAM_MAXIMUM_SIZE);
					if (bytes_read > 0)
					{
						transport_get_endpoint_address(connection->unreliable_endpoint, &source_address);
						network_connection_log_traffic_event(connection, _network_connection_traffic_event_datagram_received, bytes_read);
					}
				}
				else
				{
					bytes_read = transport_endpoint_read_from(connection->unreliable_endpoint, buffer, DATAGRAM_MAXIMUM_SIZE, &source_address);
					network_connection_log_traffic_event(connection, _network_connection_traffic_event_datagram_received, bytes_read);
				}

				match_vassert(THIS_FILE, 608, bytes_read <= DATAGRAM_MAXIMUM_SIZE, "endpoint read buffer overflowed");

				if (bytes_read > 0)
				{
					if (transport_address_valid(&source_address))
					{
						ipv4_address = transport_address_ipv4_extract(&source_address);
						csmemcpy(&buffer[bytes_read], &ipv4_address, sizeof(ipv4_address));
						success = circular_queue_queue_data(connection->unreliable_incoming_queue, buffer, bytes_read + sizeof(ipv4_address));
						match_vassert(THIS_FILE, 622, success, "circular_queue_queue_data() failed though it should have had enough room");
					}
					else
					{
						error(_error_silent, "datagram received from invalid address");
					}
				}
				else
				{
					break;
				}

				free_space = circular_queue_free_space(connection->unreliable_incoming_queue);
			}
		}
	}

	return success;
}

void network_connection_get_address(network_connection *connection, transport_address *reliable_address, transport_address *unreliable_address)
{
	match_assert(THIS_FILE, 647, connection);

	if (reliable_address)
	{
		transport_get_endpoint_address(connection->reliable_endpoint, reliable_address);
	}

	if (unreliable_address)
	{
		transport_get_endpoint_address(connection->unreliable_endpoint, unreliable_address);
	}
}

bool network_connection_is_loopback(network_connection *connection)
{
	transport_address address;

	network_connection_get_address(connection, &address, NULL);

	return transport_address_is_loopback(&address);
}

bool network_connection_connect(network_connection *connection, transport_address const *remote_address)
{
	bool success;

	match_assert(THIS_FILE, 676, connection);
	match_assert(THIS_FILE, 677, remote_address);

	success = connection->reliable_endpoint || connection->unreliable_endpoint;

	if (success && connection->unreliable_endpoint)
	{
		success = transport_endpoint_connect(connection->unreliable_endpoint, remote_address);
	}

	if (success && connection->reliable_endpoint)
	{
		success = transport_endpoint_connect(connection->reliable_endpoint, remote_address);
	}

	return success;
}

bool network_connection_disconnect(network_connection *connection)
{
	bool success = true;

	if (network_connection_connected(connection))
	{
		if ((connection->flags & FLAG(_connection_create_clientside_client_bit)) || (connection->flags & FLAG(_connection_create_serverside_client_bit)))
		{
			network_connection_idle_client_reliable_endpoint(connection);
		}
		transport_endpoint_disconnect(connection->reliable_endpoint);
	}

	if (connection->unreliable_endpoint && connection->well_known_port)
	{
		transport_endpoint_delete(connection->unreliable_endpoint);
		connection->unreliable_endpoint = transport_endpoint_create(_transport_type_udp);
		if (connection->unreliable_endpoint)
		{
			transport_address address;

			transport_get_listen_address(&address, connection->well_known_port);
			if (transport_endpoint_bind(connection->unreliable_endpoint, &address) &&
				transport_endpoint_set_blocking(connection->unreliable_endpoint, false))
			{
				success = true;
			}
			else
			{
				success = false;
			}
		}
		else
		{
			success = false;
		}
	}

	return success;
}

void network_connection_set_connection_rejection_procedure(network_connection *connection, network_connection_rejection_procedure connection_rejection_procedure)
{
	match_assert(THIS_FILE, 743, connection);

	connection->rejection_proc = connection_rejection_procedure;
}

bool network_connection_server_accept_client_connection(network_connection *server_connection, network_connection *client_connection)
{
	bool success;

	match_assert(THIS_FILE, 755, server_connection);
	match_assert(THIS_FILE, 756, server_connection->flags&FLAG(_connection_create_server_bit));
	match_assert(THIS_FILE, 757, client_connection);

	success = transport_endpoint_set_add_endpoint(((server_network_connection *)server_connection)->endpoint_set, client_connection->reliable_endpoint) != false;

	return success;
}

bool network_connection_active(network_connection *connection)
{
	match_assert(THIS_FILE, 767, connection);

	return !TEST_FLAG(connection->flags, _connection_closed_bit);
}

bool network_connection_going_stale(network_connection *connection)
{
	match_assert(THIS_FILE, 775, connection);

	return TEST_FLAG(connection->flags, _connection_going_stale_bit);
}

/* ---------- private code */

static network_connection *network_connection_create_client_from_endpoint(transport_endpoint *reliable_endpoint)
{
	network_connection *connection = NULL;
	long reliable_queue_size = CLIENT_RELIABLE_INCOMING_QUEUE_SIZE;

	match_assert(THIS_FILE, 788, reliable_endpoint);

	connection = (network_connection *)calloc(1, sizeof(network_connection));
	if (connection)
	{
		bool success = true;

		connection->flags = FLAG(_connection_create_serverside_client_bit);
		connection->reliable_endpoint = reliable_endpoint;

		if (success && reliable_queue_size)
		{
			connection->reliable_incoming_queue = circular_queue_new("incoming-reliable", reliable_queue_size);
			if (!connection->reliable_incoming_queue)
			{
				success = false;
			}
		}

		if (!success)
		{
			network_connection_delete(connection);
			connection = NULL;
		}
		else
		{
			network_connection_log_traffic_event(connection, _network_connection_traffic_event_open, 1);
		}
	}

	return connection;
}

static bool network_client_reliable_connection_read(network_connection *connection, message_header *message, word *buffer_size, transport_address *source_address)
{
	bool success = false;
	message_header header;

	match_assert(THIS_FILE, 832, connection && connection->reliable_incoming_queue);
	match_assert(THIS_FILE, 833, message);
	match_assert(THIS_FILE, 834, buffer_size);
	match_assert(THIS_FILE, 835, *buffer_size>sizeof(message_header));

	if (circular_queue_dequeue_data(connection->reliable_incoming_queue, &header, sizeof(header), false))
	{
		bool reset_queue = false;
		word length;

		byte_swap_message_header(&header, _byte_order_host);
		length = GET_MESSAGE_SIZE(header);

		if (length > RELIABLE_MESSAGE_MAXIMUM_SIZE)
		{
			error(_error_silent, "got an unusually large message (#d bytes); resetting reliable incoming queue", length);
			reset_queue = true;
		}
		else if (length > *buffer_size)
		{
			error(_error_silent, "packet in queue is #%d bytes, but we can only handle #%d bytes!; resetting reliable incoming queue", length, *buffer_size);
			reset_queue = true;
		}
		else if (length <= circular_queue_size(connection->reliable_incoming_queue) &&
			circular_queue_dequeue_data(connection->reliable_incoming_queue, message, length, true))
		{
			long message_flags = GET_MESSAGE_FLAGS(header);

			*message = header;
			if (message_flags & FLAG(_message_flag_encrypted_bit))
			{
				match_vassert(THIS_FILE, 866, false, "encryption should not be active");
			}

			if (source_address)
			{
				transport_get_endpoint_address(connection->reliable_endpoint, source_address);
			}

			*buffer_size = length;
			success = true;
			network_connection_log_traffic_event(connection, _network_connection_traffic_event_stream_message_received, 1);
		}

		if (reset_queue == true)
		{
			circular_queue_reset(connection->reliable_incoming_queue);
		}
	}

	return success;
}

static bool network_client_unreliable_connection_read(network_connection *connection, message_header *message, word *buffer_size, transport_address *source_address)
{
	bool success = false;
	message_header header;

	match_assert(THIS_FILE, 900, connection && connection->unreliable_incoming_queue && !(connection->flags&FLAG(_connection_create_serverside_client_bit)));
	match_assert(THIS_FILE, 901, message);
	match_assert(THIS_FILE, 902, buffer_size);
	match_assert(THIS_FILE, 903, *buffer_size>sizeof(message_header));

	if (circular_queue_dequeue_data(connection->unreliable_incoming_queue, &header, sizeof(header), false))
	{
		bool reset_queue = false;
		word length;
		unsigned long ipv4_address;

		byte_swap_message_header(&header, _byte_order_host);
		length = GET_MESSAGE_SIZE(header);

		if (length > DATAGRAM_MAXIMUM_SIZE)
		{
			error(_error_silent, "got an unusually large datagram (#d bytes); resetting unreliable incoming queue", length);
			reset_queue = true;
		}
		else if (length > *buffer_size)
		{
			error(_error_silent, "packet in queue is #%d bytes, but we can only handle #%d bytes!; resetting unreliable incoming queue", length, *buffer_size);
			reset_queue = true;
		}
		else if (length + sizeof(ipv4_address) <= circular_queue_size(connection->unreliable_incoming_queue) &&
			circular_queue_dequeue_data(connection->unreliable_incoming_queue, message, length, true) &&
			circular_queue_dequeue_data(connection->unreliable_incoming_queue, &ipv4_address, sizeof(ipv4_address), true))
		{
			long message_flags = GET_MESSAGE_FLAGS(header);

			*message = header;
			if (message_flags & FLAG(_message_flag_encrypted_bit))
			{
				match_vassert(THIS_FILE, 936, false, "encryption is not supported");
			}

			if (source_address)
			{
				transport_address_ipv4_build(source_address, ipv4_address, 0);
			}

			*buffer_size = length;
			success = true;
		}
		else
		{
			error(_error_silent, "partial datagram in queue (#%d of #%d bytes); resetting queue", circular_queue_size(connection->unreliable_incoming_queue), length);
			reset_queue = true;
		}

		if (reset_queue == true)
		{
			circular_queue_reset(connection->unreliable_incoming_queue);
		}
	}

	return success;
}

static bool network_connection_idle_server_reliable_endpoint(server_network_connection *connection, network_connection **new_client_connection)
{
	bool success = true;

	match_assert(THIS_FILE, 971, connection != NULL);
	match_assert(THIS_FILE, 972, connection->connection.reliable_endpoint);
	match_assert(THIS_FILE, 973, connection->endpoint_set);
	match_assert(THIS_FILE, 974, new_client_connection);

	*new_client_connection = NULL;

	if (transport_endpoint_set_poll(connection->endpoint_set, 0))
	{
		transport_endpoint *endpoint;

		transport_endpoint_set_rewind(connection->endpoint_set);

		while (success && (endpoint = transport_endpoint_set_get_next_endpoint(connection->endpoint_set)) != NULL)
		{
			if (transport_endpoint_readable(endpoint))
			{
				if (endpoint == connection->connection.reliable_endpoint)
				{
					if (connection->accepting_connections && transport_endpoint_set_count_endpoints(connection->endpoint_set) < MAXIMUM_SERVER_ENDPOINTS)
					{
						network_connection *client_connection;

						endpoint = transport_endpoint_accept(endpoint);
						if (endpoint &&
							transport_endpoint_set_blocking(endpoint, false) &&
							(client_connection = network_connection_create_client_from_endpoint(endpoint)) != NULL)
						{
							long client_index;

							for (client_index = 0; client_index < MAXIMUM_SERVER_CLIENT_CONNECTIONS; client_index++)
							{
								if (!connection->client_list[client_index])
								{
									*new_client_connection = client_connection;
									connection->client_list[client_index] = client_connection;
									break;
								}
							}

							if (client_index >= MAXIMUM_SERVER_CLIENT_CONNECTIONS)
							{
								error(_error_silent, "error adding new client");
							}
						}
						else
						{
							error(_error_silent, "accept_endpoint() returned NULL");
						}
					}
					else
					{
						endpoint = transport_endpoint_accept(endpoint);
						if (endpoint)
						{
							if (connection->connection.rejection_proc)
							{
								connection->connection.rejection_proc(endpoint);
							}
							transport_endpoint_delete(endpoint);
						}
					}
				}
				else
				{
					long client_index;

					for (client_index = 0; client_index < MAXIMUM_SERVER_CLIENT_CONNECTIONS; client_index++)
					{
						if (!connection->client_list[client_index])
						{
							continue;
						}

						if (connection->client_list[client_index]->reliable_endpoint == endpoint)
						{
							success = network_connection_idle_client_reliable_endpoint(connection->client_list[client_index]);
							if (!success)
							{
								if (!transport_endpoint_set_remove_endpoint(connection->endpoint_set, connection->client_list[client_index]->reliable_endpoint))
								{
									error(_error_silent, "failed to remove a client endpoint from the server's endpoint set");
								}
								connection->client_list[client_index]->flags |= FLAG(_connection_closed_bit);
								success = true;
							}
							break;
						}
					}

					match_vassert(THIS_FILE, 1067, client_index < MAXIMUM_SERVER_CLIENT_CONNECTIONS, "rogue endpoint connected to the server");
				}
			}
		}
	}
	else
	{
		error(_error_silent, "transport_endpoint_set_poll() failed");
		success = false;
	}

	return success;
}

static bool network_connection_idle_client_reliable_endpoint(network_connection *connection)
{
	unsigned long initial_time = system_milliseconds();
	bool success = true;

	match_assert(THIS_FILE, 1087, connection);
	match_assert(THIS_FILE, 1088, connection->reliable_endpoint);
	match_assert(THIS_FILE, 1089, connection->reliable_incoming_queue);

	if (success == true)
	{
		byte buffer[RELIABLE_MESSAGE_MAXIMUM_SIZE];
		long free_space = circular_queue_free_space(connection->reliable_incoming_queue);

		while (success &&
			transport_endpoint_connected(connection->reliable_endpoint) &&
			transport_endpoint_readable(connection->reliable_endpoint) &&
			free_space > 0)
		{
			long bytes_read;
			long bytes_to_read = MIN(RELIABLE_MESSAGE_MAXIMUM_SIZE, free_space);

			bytes_read = transport_endpoint_read(connection->reliable_endpoint, buffer, bytes_to_read);
			if (bytes_read > 0)
			{
				network_connection_keep_alive(connection);
				network_connection_log_traffic_event(connection, _network_connection_traffic_event_stream_bytes_received, bytes_read);
				if (!circular_queue_queue_data(connection->reliable_incoming_queue, buffer, bytes_read))
				{
					error(_error_silent, "circular_queue_queue_data() failed");
					success = false;
				}
				free_space = circular_queue_free_space(connection->reliable_incoming_queue);
			}
			else if (bytes_read == _transport_readwrite_error_would_block)
			{
				break;
			}
			else if (bytes_read == _transport_readwrite_error_endpoint_closed)
			{
				SET_FLAG(connection->flags, _connection_closed_bit, true);
				success = false;
			}
			else
			{
				success = false;
			}
		}
	}

	if (system_milliseconds() - initial_time > CONNECTION_BLOCKED_WARNING_MILLISECONDS)
	{
		error(_error_silent, "blocked in network_connection_idle_client_reliable_endpoint");
	}

	return success;
}

static void network_connection_log_traffic_event(network_connection *connection, int event, int amount)
{
	match_assert(THIS_FILE, 1154, connection);

	if (amount > 0)
	{
		switch (event)
		{
		case _network_connection_traffic_event_open:
		{
			transport_address address;
			char file_name[TRAFFIC_LOG_NAME_LENGTH];

			if (!transport_get_endpoint_address(connection->reliable_endpoint, &address))
			{
				transport_get_endpoint_address(connection->unreliable_endpoint, &address);
			}

			csnzprintf(file_name, sizeof(file_name), "%s_traffic_log.xls", transport_address_get_string(&address));
			connection->traffic_log = fopen(file_name, "w");
			if (connection->traffic_log)
			{
				fprintf(connection->traffic_log, "time, seconds\tudp bytes out\tudp bytes in\ttcp bytes out\ttcp bytes in\n");
				fflush(connection->traffic_log);
			}
			connection->traffic_log_start_time = system_milliseconds();
			break;
		}
		case _network_connection_traffic_event_close:
		{
			if (connection->traffic_log)
			{
				transport_address address;
				char address_text[64];

				if (!transport_get_endpoint_address(connection->reliable_endpoint, &address))
				{
					transport_get_endpoint_address(connection->unreliable_endpoint, &address);
				}

				fprintf(connection->traffic_log, "\n\n");
				fprintf(connection->traffic_log, "datagrams sent\t%ld\n", connection->datagrams_sent);
				fprintf(connection->traffic_log, "datagrams received\t%ld\n", connection->datagrams_received);
				fprintf(connection->traffic_log, "stream messages sent\t%ld\n", connection->stream_messages_sent);
				fprintf(connection->traffic_log, "stream messages received\t%ld\n", connection->stream_messages_received);
				fprintf(connection->traffic_log, "datagram overhead (headers)\t%ld\tbytes per packet\n", transport_get_packet_overhead(_transport_type_udp));
				fprintf(connection->traffic_log, "stream overhead (headers)\t%ld\tbytes per chunk\n", transport_get_packet_overhead(_transport_type_tcp));
				fprintf(connection->traffic_log, "NOTE: header overhead is not included in the above traffic graph\n");
				fprintf(connection->traffic_log, "connection lifetime\t%g\tseconds\n", TRAFFIC_LOG_SECONDS(connection));
				fprintf(connection->traffic_log, "connection's remote address was: %s\n", transport_address_to_string(&address, address_text, sizeof(address_text), true, true));
				fclose(connection->traffic_log);
				connection->traffic_log = NULL;
			}
			break;
		}
		case _network_connection_traffic_event_datagram_sent:
		{
			if (connection->traffic_log)
			{
				double seconds = TRAFFIC_LOG_SECONDS(connection);

				fprintf(connection->traffic_log, "%g\t%ld\t%ld\t%ld\t%ld\n", seconds, amount, 0, 0, 0);
				fflush(connection->traffic_log);
			}
			connection->datagrams_sent++;
			break;
		}
		case _network_connection_traffic_event_datagram_received:
		{
			if (connection->traffic_log)
			{
				double seconds = TRAFFIC_LOG_SECONDS(connection);

				fprintf(connection->traffic_log, "%g\t%ld\t%ld\t%ld\t%ld\n", seconds, 0, amount, 0, 0);
				fflush(connection->traffic_log);
			}
			connection->datagrams_received++;
			break;
		}
		case _network_connection_traffic_event_stream_bytes_sent:
		{
			if (connection->traffic_log)
			{
				double seconds = TRAFFIC_LOG_SECONDS(connection);

				fprintf(connection->traffic_log, "%g\t%ld\t%ld\t%ld\t%ld\n", seconds, 0, 0, amount, 0);
				fflush(connection->traffic_log);
			}
			break;
		}
		case _network_connection_traffic_event_stream_bytes_received:
		{
			if (connection->traffic_log)
			{
				double seconds = TRAFFIC_LOG_SECONDS(connection);

				fprintf(connection->traffic_log, "%g\t%ld\t%ld\t%ld\t%ld\n", seconds, 0, 0, 0, amount);
				fflush(connection->traffic_log);
			}
			break;
		}
		case _network_connection_traffic_event_stream_message_sent:
			connection->stream_messages_sent++;
			break;
		case _network_connection_traffic_event_stream_message_received:
			connection->stream_messages_received++;
			break;
		default:
			match_assert(THIS_FILE, 1279, !"unknown traffic event");
			break;
		}
	}
}

void network_connection_keep_alive(network_connection *connection)
{
	connection->last_activity = system_milliseconds();
}
