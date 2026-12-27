#ifndef __NETWORK_CONNECTION_H__
#define __NETWORK_CONNECTION_H__
#pragma once

/* ---------- constants */

enum
{
	DATAGRAM_MAXIMUM_SIZE = 400,
	RELIABLE_MESSAGE_MAXIMUM_SIZE = 2048
};

enum
{
	_connection_create_server_bit = 0,
	_connection_create_clientside_client_bit,
	_connection_create_serverside_client_bit,
	k_number_of_connection_create_flags
};

/* ---------- types */

struct network_connection;
struct transport_address;
struct transport_endpoint;

typedef void (*network_connection_rejection_procedure)(transport_endpoint *endpoint);

/* ---------- prototypes */

network_connection *network_connection_new(unsigned long flags, unsigned short well_known_port);
void network_connection_delete(network_connection *connection);
void network_server_allow_client_connections(network_connection *server_connection, bool allow_client_connections);
bool network_connection_connected(network_connection *connection);
bool network_connection_write(network_connection *connection, unsigned short *message, unsigned short buffer_size, transport_address const *dest_address, bool reliable);
bool network_connection_read(network_connection *connection, unsigned short *message, unsigned short *buffer_size, transport_address *source_address);
bool network_server_close_client_connection(network_connection *server_connection, network_connection *client_connection);
bool network_connection_idle(network_connection *connection, long timeout, network_connection **new_client_connection);
void network_connection_get_address(network_connection *connection, transport_address *reliable_address, transport_address *unreliable_address);
bool network_connection_is_loopback(network_connection *connection);
bool network_connection_connect(network_connection *connection, transport_address const *remote_address);
bool network_connection_disconnect(network_connection *connection);
void network_connection_set_connection_rejection_procedure(network_connection *connection, network_connection_rejection_procedure connection_rejection_procedure);
bool network_connection_server_accept_client_connection(network_connection *server_connection, network_connection *client_connection);
bool network_connection_active(network_connection *connection);
bool network_connection_going_stale(network_connection *connection);
void network_connection_keep_alive(network_connection *connection);

/* ---------- globals */

extern bool global_connection_dont_timeout;

#endif // __NETWORK_CONNECTION_H__
