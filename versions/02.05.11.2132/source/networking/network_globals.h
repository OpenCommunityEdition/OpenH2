#ifndef __NETWORK_GLOBALS_H__
#define __NETWORK_GLOBALS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* network_send */
enum
{
	_network_send_always = 0,
	_network_send_client,
	_network_send_host
};

/* ---------- forward declarations */

class c_network_channel;
class c_network_connection;
class c_network_link;
class c_network_message_gateway;
class c_network_message_queue;
struct s_network_message_test;
struct s_network_simulation_parameters;
struct transport_address;

/* ---------- types */

struct s_network_globals
{
	bool initialized;
	bool time_locked;
	unsigned long time_locked_timestamp;
	long bitstream_debug_mode;
	bool disable_timeout;
	bool print_all_traffic;
	bool enable_traffic_warnings;
	bool use_experimental_packets;
};

/* ---------- prototypes */

void network_initialize();
void network_dispose();
bool network_initialized();
long network_channel_new(char const *name, unsigned long flags);
void network_channel_delete(long channel_index);
c_network_channel *network_channel_get(long channel_index);
long network_connection_new(char const *channel_name);
void network_connection_delete(long connection_index);
c_network_connection *network_connection_get(long connection_index);
long network_message_queue_new(char const *channel_name);
void network_message_queue_delete(long message_queue_index);
c_network_message_queue *network_message_queue_get(long message_queue_index);
c_network_link *network_link_get();
c_network_message_gateway *network_message_gateway_get();
void network_update();
void network_receive();
void network_send(long send_phase);
void network_simulation_update();
void network_simulation_reset();
void network_simulation_start_loss_spike();
void network_simulation_start_latency_spike();
void network_status_lines_update();
void network_test_handle_ping_reply(transport_address const *remote_address);
void network_test_channels_loopback();
void network_test_ping();
void network_test_channels_delete();
void network_test_messages_handle_message(long channel_index, bool test_message_in_sequence, long test_message_identifier);
void network_test_messages_note_test_event(char const *event, s_network_message_test const *message);

/* ---------- globals */

extern s_network_globals network_globals;
extern s_network_simulation_parameters g_network_simulation_parameters;
extern bool g_network_status_link;
extern bool g_network_status_simulation;
extern bool g_network_status_channels;
extern bool g_network_status_connections;
extern bool g_network_status_message_queues;
extern bool g_network_test;
extern long g_network_test_rate;
extern bool g_network_test_legacy_update_server_latency;
extern bool g_network_test_legacy_update_client_latency;
extern bool g_network_test_channel_create_from_ping;
extern bool g_network_test_channel_ignore;
extern bool g_network_test_channel_accept;

#endif // __NETWORK_GLOBALS_H__
