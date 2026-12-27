/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "game/game.h"
#include "game/game_time.h"
#include "main/console.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_connection.h"
#include "networking/delivery/network_link.h"
#include "networking/logic/network_broadcast_search.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "networking/messages/network_message_queue.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_connect.h"
#include "networking/messages/network_messages_out_of_band.h"
#include "networking/messages/network_messages_session.h"
#include "networking/network_constants.h"
#include "networking/network_game_globals.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "render/render.h"
#include "shell/shell.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\network_globals.cpp"

enum
{
	k_network_maximum_channels = 1,
	k_network_maximum_connections = 1,
	k_network_maximum_message_queues = 1,
	k_network_simulation_status_line_count = 2,
	k_network_status_lines_per_connection = 2
};

/* ---------- types */

struct s_network_internal_globals
{
	c_network_link link;
	c_network_channel channels[k_network_maximum_channels];
	c_network_connection connections[k_network_maximum_connections];
	c_network_message_type_collection message_types;
	c_network_message_gateway message_gateway;
	c_network_message_handler message_handler;
	c_network_message_queue message_queues[k_network_maximum_message_queues];
	c_network_observer observer;
	c_network_session squad_session;
	c_network_session game_session;
};

struct s_network_channel_test_message_status
{
	long next_outgoing_identifier;
	long last_incoming_identifier;
};

/* ---------- prototypes */

static void network_test();
static void network_test_messages();
static void network_test_bitstream();
static void network_test_packet_write(c_bitstream *packet);
static bool network_test_packet_read(c_bitstream *packet);
static void network_test_delete_closed_channels();

/* ---------- globals */

s_network_globals network_globals = { 0 };

s_network_simulation_parameters g_network_simulation_parameters =
{
	false,
	200,
	50,
	10000,
	30,
	10,
	600,
	450,
	20,
	10,
	500,
	800
};
static s_network_simulation_parameters g_current_simulation_parameters = { 0 };

bool g_network_status_link = false;
bool g_network_status_simulation = false;
bool g_network_status_channels = false;
bool g_network_status_connections = false;
bool g_network_status_message_queues = false;

bool g_network_test = false;
long g_network_test_rate = 5;
bool g_network_test_legacy_update_server_latency = false;
bool g_network_test_legacy_update_client_latency = false;
unsigned long g_network_test_last_timestamp = 0;
bool g_network_test_channel_create_from_ping = false;
bool g_network_test_channel_ignore = false;
bool g_network_test_channel_accept = false;

status_line g_network_link_status_line;
status_line g_network_simulation_status_lines[k_network_simulation_status_line_count];
status_line g_network_channel_status_lines[k_network_maximum_channels];
status_line g_network_connection_status_lines[k_network_maximum_connections * k_network_status_lines_per_connection];
status_line g_network_message_queue_status_lines[k_network_maximum_message_queues];

s_network_channel_test_message_status g_network_channel_test_message_status[k_network_maximum_channels];

s_network_internal_globals network_internal_globals;

/* ---------- code */

void network_initialize()
{
	bool initialize_networking = !network_globals.initialized;

	if (shell_application_type() != _shell_application_game)
	{
		initialize_networking = false;
	}

	if (initialize_networking)
	{
		bool success = true;

		success = success && network_internal_globals.link.initialize_link();

		network_internal_globals.message_types.clear_message_types();
		network_message_types_register_out_of_band(&network_internal_globals.message_types);
		network_message_types_register_connect(&network_internal_globals.message_types);
		network_message_types_register_session(&network_internal_globals.message_types);

		success = success && network_internal_globals.message_gateway.initialize_gateway(&network_internal_globals.link, &network_internal_globals.message_types);
		success = success && network_internal_globals.message_handler.initialize_handler(&network_internal_globals.link, &network_internal_globals.message_types, &network_internal_globals.message_gateway);
		success = success && network_internal_globals.observer.initialize_observer(&network_internal_globals.link);
		success = success && network_internal_globals.squad_session.initialize_session(_network_session_type_squad, &network_internal_globals.message_gateway, &network_internal_globals.message_handler, &network_internal_globals.observer);
		success = success && network_internal_globals.game_session.initialize_session(_network_session_type_game, &network_internal_globals.message_gateway, &network_internal_globals.message_handler, &network_internal_globals.observer);
		success = success && network_broadcast_search_initialize(&network_internal_globals.link, &network_internal_globals.message_gateway);
		success = success && network_life_cycle_initialize(&network_internal_globals.message_gateway, &network_internal_globals.observer, &network_internal_globals.squad_session, &network_internal_globals.game_session);

		status_line_initialize(&g_network_link_status_line, &g_network_status_link, 1);
		status_line_initialize(g_network_simulation_status_lines, &g_network_status_simulation, NUMBEROF(g_network_simulation_status_lines));
		status_line_initialize(g_network_channel_status_lines, &g_network_status_channels, NUMBEROF(g_network_channel_status_lines));
		status_line_initialize(g_network_connection_status_lines, &g_network_status_connections, NUMBEROF(g_network_connection_status_lines));
		status_line_initialize(g_network_message_queue_status_lines, &g_network_status_message_queues, NUMBEROF(g_network_message_queue_status_lines));

		if (success)
		{
			network_globals.initialized = true;
		}
		else
		{
			error(_error_silent, "network_globals_initialize(): failed to initialize networking");
			network_dispose();
		}
	}
}

void network_dispose()
{
	if (network_globals.initialized)
	{
		long channel_index;
		long connection_index;
		long message_queue_index;

		network_life_cycle_dispose();
		network_broadcast_search_dispose();
		network_internal_globals.game_session.destroy_session();
		network_internal_globals.squad_session.destroy_session();
		network_internal_globals.observer.destroy_observer();

		for (channel_index = 0; channel_index < k_network_maximum_channels; channel_index++)
		{
			if (network_internal_globals.channels[channel_index].allocated())
			{
				network_channel_delete(channel_index);
			}
		}

		for (connection_index = 0; connection_index < k_network_maximum_connections; connection_index++)
		{
			if (network_internal_globals.connections[connection_index].allocated())
			{
				network_connection_delete(connection_index);
			}
		}

		for (message_queue_index = 0; message_queue_index < k_network_maximum_message_queues; message_queue_index++)
		{
			if (network_internal_globals.message_queues[message_queue_index].allocated())
			{
				network_message_queue_delete(message_queue_index);
			}
		}

		network_internal_globals.message_handler.destroy_handler();
		network_internal_globals.message_gateway.destroy_gateway();
		network_internal_globals.message_types.clear_message_types();
		network_internal_globals.link.destroy_link();

		network_globals.initialized = false;
	}
}

bool network_initialized()
{
	return network_globals.initialized;
}

long network_channel_new(char const *name, unsigned long flags)
{
	long new_channel_index = NONE;

	if (network_initialized())
	{
		for (long channel_index = 0; channel_index < k_network_maximum_channels; channel_index++)
		{
			if (!network_internal_globals.channels[channel_index].allocated())
			{
				if (network_internal_globals.channels[channel_index].allocate(channel_index, flags, name, &network_internal_globals.link, &network_internal_globals.message_gateway, &network_internal_globals.message_handler))
				{
					s_network_channel_test_message_status *status = &g_network_channel_test_message_status[channel_index];

					status->next_outgoing_identifier = 0;
					status->last_incoming_identifier = NONE;
					new_channel_index = channel_index;
				}
				else
				{
					error(_error_silent, "### NET channel '%s' failed to allocate, cannot create channel (flags 0x%08X)", name, flags);
				}
				break;
			}
		}
	}

	return new_channel_index;
}

void network_channel_delete(long channel_index)
{
	match_assert(THIS_FILE, 306, network_initialized());
	match_assert(THIS_FILE, 307, channel_index>=0 && channel_index<k_network_maximum_channels);
	match_assert(THIS_FILE, 308, network_internal_globals.channels[channel_index].allocated());

	network_internal_globals.channels[channel_index].deallocate();
}

c_network_channel *network_channel_get(long channel_index)
{
	match_assert(THIS_FILE, 319, network_initialized());
	match_assert(THIS_FILE, 320, channel_index>=0 && channel_index<k_network_maximum_channels);
	match_assert(THIS_FILE, 321, network_internal_globals.channels[channel_index].allocated());

	return &network_internal_globals.channels[channel_index];
}

long network_connection_new(char const *channel_name)
{
	long new_connection_index = NONE;

	if (network_initialized())
	{
		for (long connection_index = 0; connection_index < k_network_maximum_connections; connection_index++)
		{
			if (!network_internal_globals.connections[connection_index].allocated())
			{
				network_internal_globals.connections[connection_index].allocate(channel_name);
				new_connection_index = connection_index;
				break;
			}
		}
	}

	return new_connection_index;
}

void network_connection_delete(long connection_index)
{
	match_assert(THIS_FILE, 356, network_initialized());
	match_assert(THIS_FILE, 357, connection_index>=0 && connection_index<k_network_maximum_connections);
	match_assert(THIS_FILE, 358, network_internal_globals.connections[connection_index].allocated());

	network_internal_globals.connections[connection_index].deallocate();
}

c_network_connection *network_connection_get(long connection_index)
{
	match_assert(THIS_FILE, 369, network_initialized());
	match_assert(THIS_FILE, 370, connection_index>=0 && connection_index<k_network_maximum_connections);
	match_assert(THIS_FILE, 371, network_internal_globals.connections[connection_index].allocated());

	return &network_internal_globals.connections[connection_index];
}

long network_message_queue_new(char const *channel_name)
{
	long new_message_queue_index = NONE;

	if (network_initialized())
	{
		for (long message_queue_index = 0; message_queue_index < k_network_maximum_message_queues; message_queue_index++)
		{
			if (!network_internal_globals.message_queues[message_queue_index].allocated())
			{
				network_internal_globals.message_queues[message_queue_index].allocate(channel_name, &network_internal_globals.message_types);
				new_message_queue_index = message_queue_index;
				break;
			}
		}
	}

	return new_message_queue_index;
}

void network_message_queue_delete(long message_queue_index)
{
	match_assert(THIS_FILE, 406, network_initialized());
	match_assert(THIS_FILE, 407, message_queue_index>=0 && message_queue_index<k_network_maximum_message_queues);
	match_assert(THIS_FILE, 408, network_internal_globals.message_queues[message_queue_index].allocated());

	network_internal_globals.message_queues[message_queue_index].deallocate();
}

c_network_message_queue *network_message_queue_get(long message_queue_index)
{
	match_assert(THIS_FILE, 419, network_initialized());
	match_assert(THIS_FILE, 420, message_queue_index>=0 && message_queue_index<k_network_maximum_message_queues);
	match_assert(THIS_FILE, 421, network_internal_globals.message_queues[message_queue_index].allocated());

	return &network_internal_globals.message_queues[message_queue_index];
}

c_network_link *network_link_get()
{
	match_assert(THIS_FILE, 433, network_initialized());

	return &network_internal_globals.link;
}

c_network_message_gateway *network_message_gateway_get()
{
	match_assert(THIS_FILE, 440, network_initialized());

	return &network_internal_globals.message_gateway;
}

void network_update()
{
	transport_global_update();
	if (network_initialized())
	{
		network_time_lock(true);
		network_test();
		network_broadcast_search_update();
		network_simulation_update();
		network_time_lock(false);
	}
}

void network_receive()
{
	if (network_initialized())
	{
		network_time_lock(true);
		network_internal_globals.link.process_incoming_packets();
		network_time_lock(false);
	}
}

void network_send(long send_phase)
{
	if (network_initialized())
	{
		bool is_host = true;
		bool send_packets = false;

		match_assert(THIS_FILE, 489, network_globals.initialized);

		if (network_internal_globals.game_session.established() && !network_internal_globals.game_session.is_host())
		{
			is_host = false;
		}
		else if (global_network_game_client_get() && !global_network_game_server_get())
		{
			is_host = false;
		}

		switch (send_phase)
		{
		case _network_send_always:
			send_packets = true;
			break;
		case _network_send_client:
			send_packets = !is_host;
			break;
		case _network_send_host:
			send_packets = is_host;
			break;
		default:
			match_unreachable(THIS_FILE, 525);
			break;
		}

		if (send_packets)
		{
			network_time_lock(true);
			network_internal_globals.game_session.idle();
			network_internal_globals.squad_session.idle();
			network_internal_globals.observer.track_all_channels();
			network_internal_globals.link.process_all_channels();
			network_internal_globals.message_gateway.send_pending_messages();
			network_time_lock(false);
		}

		network_status_lines_update();
	}
}

void network_simulation_update()
{
	if (network_initialized())
	{
		if (csmemcmp(&g_network_simulation_parameters, &g_current_simulation_parameters, sizeof(g_current_simulation_parameters)) != 0)
		{
			network_internal_globals.link.set_simulation_parameters(&g_network_simulation_parameters);
			g_current_simulation_parameters = g_network_simulation_parameters;
		}
	}
}

void network_simulation_reset()
{
	if (network_initialized())
	{
		network_internal_globals.link.reset_simulation_state();
	}
}

void network_simulation_start_loss_spike()
{
	if (network_initialized())
	{
		network_internal_globals.link.start_loss_spike();
	}
}

void network_simulation_start_latency_spike()
{
	if (network_initialized())
	{
		network_internal_globals.link.start_latency_spike();
	}
}

void network_status_lines_update()
{
	match_assert(THIS_FILE, 615, network_initialized());

	{
		status_line *line = &g_network_link_status_line;
		SET_FLAG(line->flags, _status_line_inhibit_drawing_bit, false);
		SET_FLAG(line->flags, _status_line_left_justify_bit, true);

		unsigned __int64 packets_transmitted;
		real packets_transmitted_per_second;
		real bytes_transmitted_per_second;
		unsigned __int64 packets_received;
		real packets_received_per_second;
		real bytes_received_per_second;
		real current_upstream_bits_per_second;
		real current_downstream_bits_per_second;
		network_internal_globals.link.get_link_status(
			&packets_transmitted,
			&packets_transmitted_per_second,
			&bytes_transmitted_per_second,
			&packets_received,
			&packets_received_per_second,
			&bytes_received_per_second,
			&current_upstream_bits_per_second,
			&current_downstream_bits_per_second);

		long packets_tx = (long)packets_transmitted;
		long packets_rx = (long)packets_received;
		real packet_size_tx = packets_transmitted_per_second > 0.0f ? bytes_transmitted_per_second / packets_transmitted_per_second : 0.0f;
		real packet_size_rx = packets_received_per_second > 0.0f ? bytes_received_per_second / packets_received_per_second : 0.0f;

		csnzprintf(
			line->text,
			sizeof(line->text),
			"link: tx%5ld/%4.1f/%4.1f rx%5ld/%4.1f/%4.1f up/dn %4.1fkbps/%4.1fkbps",
			packets_tx,
			packets_transmitted_per_second,
			packet_size_tx,
			packets_rx,
			packets_received_per_second,
			packet_size_rx,
			current_upstream_bits_per_second / 1024.0f,
			current_downstream_bits_per_second / 1024.0f);
	}

	{
		status_line *line1 = &g_network_simulation_status_lines[0];
		status_line *line2 = &g_network_simulation_status_lines[1];

		s_network_simulation_parameters parameters;
		s_network_simulation_state state;
		network_internal_globals.link.get_simulation_parameters(&parameters);
		network_internal_globals.link.get_simulation_state(&state);

		if (parameters.enabled)
		{
			SET_FLAG(line1->flags, _status_line_inhibit_drawing_bit, false);
			SET_FLAG(line2->flags, _status_line_inhibit_drawing_bit, false);
			SET_FLAG(line1->flags, _status_line_left_justify_bit, true);
			SET_FLAG(line2->flags, _status_line_left_justify_bit, true);

			char in_packetbuf[256];
			if (state.last_incoming_packet_lost)
			{
				csstrnzcpy(in_packetbuf, "----", sizeof(in_packetbuf));
			}
			else
			{
				csnzprintf(in_packetbuf, sizeof(in_packetbuf), "%4d", state.last_incoming_packet_latency_msec);
			}

			char out_packetbuf[256];
			if (state.last_outgoing_packet_lost)
			{
				csstrnzcpy(out_packetbuf, "----", sizeof(out_packetbuf));
			}
			else
			{
				csnzprintf(out_packetbuf, sizeof(out_packetbuf), "%4d", state.last_outgoing_packet_latency_msec);
			}

			char spikebuf[256];
			if (state.latency_spiking)
			{
				csnzprintf(
					spikebuf,
					sizeof(spikebuf),
					" spike %d %d",
					parameters.latency_spike_amount_msec,
					network_time_difference_msec(network_time_get(), state.latency_spike_end_timestamp));
			}
			else
			{
				csstrnzcpy(spikebuf, "", sizeof(spikebuf));
			}

			char dropspikebuf[256];
			if (state.loss_spiking)
			{
				csnzprintf(
					dropspikebuf,
					sizeof(dropspikebuf),
					" drop %.1f%% %d",
					(real)(parameters.loss_spike_amount_ppt * 100) / 1000.0f,
					network_time_difference_msec(network_time_get(), state.loss_spike_end_timestamp));
			}
			else
			{
				csstrnzcpy(dropspikebuf, "", sizeof(dropspikebuf));
			}

			csnzprintf(
				line1->text,
				sizeof(line1->text),
				"sim: [%s/%s] rx/tx/drop %6d/%6d/%6d ping %4d/%4d/%4d",
				in_packetbuf,
				out_packetbuf,
				state.total_packet_received_count,
				state.total_packet_sent_count,
				state.total_packet_lost_count,
				state.total_latency_min_msec,
				state.total_latency_packet_count == 0 ? 0 : state.total_latency_sum_msec / state.total_latency_packet_count,
				state.total_latency_max_msec);
			csnzprintf(
				line2->text,
				sizeof(line2->text),
				"sim: ping %d/%d/%d loss %.1f%%%s%s",
				parameters.latency_base_msec,
				state.last_latency_variation_msec,
				parameters.latency_random_msec,
				(real)(parameters.loss_base_amount_ppt * 100) / 1000.0f,
				spikebuf,
				dropspikebuf);
		}
		else
		{
			SET_FLAG(line1->flags, _status_line_inhibit_drawing_bit, true);
			SET_FLAG(line2->flags, _status_line_inhibit_drawing_bit, true);
		}
	}

	for (long channel_index = 0; channel_index < k_network_maximum_channels; channel_index++)
	{
		c_network_channel *channel = &network_internal_globals.channels[channel_index];
		status_line *line = &g_network_channel_status_lines[channel_index];

		if (channel->allocated())
		{
			transport_address address;
			bool has_address = channel->get_remote_address(&address);

			SET_FLAG(line->flags, _status_line_inhibit_drawing_bit, false);
			SET_FLAG(line->flags, _status_line_left_justify_bit, true);
			csnzprintf(
				line->text,
				sizeof(line->text),
				"chan %s: %s %s",
				channel->get_name(),
				c_network_channel::get_state_string(channel->get_state()),
				has_address ? transport_address_get_string(&address) : "");
		}
		else
		{
			SET_FLAG(line->flags, _status_line_inhibit_drawing_bit, true);
		}
	}

	for (long connection_index = 0; connection_index < k_network_maximum_connections; connection_index++)
	{
		c_network_connection *connection = &network_internal_globals.connections[connection_index];
		status_line *line1 = &g_network_connection_status_lines[connection_index * k_network_status_lines_per_connection];
		status_line *line2 = &g_network_connection_status_lines[connection_index * k_network_status_lines_per_connection + 1];

		SET_FLAG(line1->flags, _status_line_inhibit_drawing_bit, true);
		SET_FLAG(line2->flags, _status_line_inhibit_drawing_bit, true);
		SET_FLAG(line1->flags, _status_line_left_justify_bit, true);
		SET_FLAG(line2->flags, _status_line_left_justify_bit, true);

		if (connection->allocated())
		{
			if (!connection->connection_lost(NULL))
			{
				long in_sequence_number;
				long in_trailing_edge;
				long in_window_size;
				long out_sequence_number;
				long out_trailing_edge;
				long out_unretired_size;
				long out_window_size;
				connection->get_connection_status(
					&in_sequence_number,
					&in_trailing_edge,
					&in_window_size,
					&out_sequence_number,
					&out_trailing_edge,
					&out_unretired_size,
					&out_window_size);

				long packets_generated;
				long packets_delivered;
				long packets_lost;
				long packets_acknowledged_after_lost;
				connection->get_connection_stats(
					&packets_generated,
					&packets_delivered,
					&packets_lost,
					&packets_acknowledged_after_lost);

				long last_acknowledged_latency;
				long last_acknowledgement_sequence_number;
				unsigned long last_acknowledgement_timestamp = connection->get_last_acknowledgement_timestamp(
					&last_acknowledged_latency,
					&last_acknowledgement_sequence_number);

				SET_FLAG(line1->flags, _status_line_inhibit_drawing_bit, false);
				SET_FLAG(line2->flags, _status_line_inhibit_drawing_bit, false);

				csnzprintf(
					line1->text,
					sizeof(line1->text),
					"conn %s: sum%5d/%4d/%3d in %3d/%3d/%3d out %3d/%3d/%3d/%3d",
					connection->get_name(),
					packets_delivered,
					packets_lost,
					packets_acknowledged_after_lost,
					in_sequence_number % 1000,
					in_trailing_edge % 1000,
					in_window_size,
					out_sequence_number % 1000,
					out_trailing_edge % 1000,
					out_unretired_size,
					out_window_size - out_unretired_size,
					connection->get_latency_average(),
					connection->get_latency_deviation(),
					connection->get_timeout(),
					connection->get_timeout_backoff());
				csnzprintf(
					line2->text,
					sizeof(line2->text),
					"conn %s: ack %3d(%4d@%4d) rtt %4d/%4d rto %4d/%4d",
					connection->get_name(),
					last_acknowledgement_sequence_number % 1000,
					last_acknowledged_latency,
					last_acknowledgement_timestamp == 0 ? 0 : network_time_since(last_acknowledgement_timestamp),
					connection->get_latency_average(),
					connection->get_latency_deviation(),
					connection->get_timeout(),
					connection->get_timeout_backoff());
			}
			else
			{
				SET_FLAG(line1->flags, _status_line_inhibit_drawing_bit, false);
				csnzprintf(line1->text, sizeof(line1->text), "conn %s: connection lost", connection->get_name());
			}
		}
	}

	for (long message_queue_index = 0; message_queue_index < k_network_maximum_message_queues; message_queue_index++)
	{
		c_network_message_queue *message_queue = &network_internal_globals.message_queues[message_queue_index];
		status_line *line = &g_network_message_queue_status_lines[message_queue_index];

		SET_FLAG(line->flags, _status_line_inhibit_drawing_bit, true);
		SET_FLAG(line->flags, _status_line_left_justify_bit, true);

		if (message_queue->allocated())
		{
			if (!message_queue->connection_lost(NULL))
			{
				long in_sequence_number;
				long in_trailing_edge;
				long in_window_size;
				long in_payload_queue_size;
				long in_payload_percentage;
				long out_sequence_number;
				long out_trailing_edge;
				long out_window_size;
				long out_payload_percentage;
				message_queue->get_connection_status(
					&in_sequence_number,
					&in_trailing_edge,
					&in_window_size,
					&in_payload_queue_size,
					&in_payload_percentage,
					&out_sequence_number,
					&out_trailing_edge,
					&out_window_size,
					&out_payload_percentage);

				SET_FLAG(line->flags, _status_line_inhibit_drawing_bit, false);
				csnzprintf(
					line->text,
					sizeof(line->text),
					"msgq %s: in %3d/%3d/%3d %2d/%02d%% out %3d/%3d/%3d %02d%%",
					message_queue->get_name(),
					in_sequence_number % 1000,
					in_trailing_edge % 1000,
					in_window_size,
					in_payload_queue_size,
					in_payload_percentage,
					out_sequence_number % 1000,
					out_trailing_edge % 1000,
					out_window_size,
					out_payload_percentage);
			}
			else
			{
				SET_FLAG(line->flags, _status_line_inhibit_drawing_bit, false);
				csnzprintf(line->text, sizeof(line->text), "conn %s: message_queue lost", message_queue->get_name());
			}
		}
	}
}

void network_test_handle_ping_reply(transport_address const *remote_address)
{
	if (g_network_test_channel_create_from_ping && !transport_address_is_loopback(remote_address))
	{
		long channel_index = network_internal_globals.link.get_associated_channel(_network_packet_mode_channel, remote_address);
		bool created_channel = false;

		if (channel_index == NONE)
		{
			char const *channel_name = NULL;
			unsigned long channel_flags = FLAG(_network_channel_delivery_notification_bit) | FLAG(_network_channel_reliable_messages_bit);
			char channel_name_buffer[256];

			csnzprintf(channel_name_buffer, sizeof(channel_name_buffer), "test%d", channel_index);
			channel_name = channel_name_buffer;

			channel_index = network_channel_new(channel_name, channel_flags);
			if (channel_index == NONE)
			{
				error(_error_silent, "### NET could not create new channel for '%s'", transport_address_get_string(remote_address));
			}
			else
			{
				error(_error_silent, "### NET created new channel #%d '%s' to '%s'", channel_index, channel_name, transport_address_get_string(remote_address));
				created_channel = true;
			}
		}

		if (channel_index != NONE)
		{
			c_network_channel *channel = network_channel_get(channel_index);

			if (channel->closed())
			{
				error(_error_silent, "### NET trying to %s channel to '%s'", created_channel ? "open" : "re-open", transport_address_get_string(remote_address));
				channel->open(remote_address, true);
			}
		}
	}
}

void network_test_channels_loopback()
{
	if (network_initialized())
	{
		transport_address client_address;
		transport_address server_address;
		transport_get_loopback_address(&client_address, k_network_port_loopback_client);
		transport_get_loopback_address(&server_address, k_network_port_loopback_server);

		long client_channel_index = network_internal_globals.link.get_associated_channel(_network_packet_mode_loopback_client, &client_address);
		long server_channel_index = network_internal_globals.link.get_associated_channel(_network_packet_mode_loopback_server, &server_address);

		if (client_channel_index != NONE)
		{
			network_channel_delete(client_channel_index);
			client_channel_index = NONE;
		}
		if (server_channel_index != NONE)
		{
			network_channel_delete(server_channel_index);
			server_channel_index = NONE;
		}

		client_channel_index = network_channel_new("loopcln", FLAG(_network_channel_delivery_notification_bit) | FLAG(_network_channel_reliable_messages_bit));
		server_channel_index = network_channel_new("loopsrv", FLAG(_network_channel_delivery_notification_bit) | FLAG(_network_channel_reliable_messages_bit));

		if (client_channel_index != NONE && server_channel_index != NONE)
		{
			c_network_channel *client_channel = network_channel_get(client_channel_index);
			c_network_channel *server_channel = network_channel_get(server_channel_index);
			client_channel->open_loopback(true);
			server_channel->open_loopback(false);
		}
		else
		{
			error(_error_silent, "### NET could not create new loopback channels");
			if (client_channel_index != NONE)
			{
				network_channel_delete(client_channel_index);
				client_channel_index = NONE;
			}
			if (server_channel_index != NONE)
			{
				network_channel_delete(server_channel_index);
				server_channel_index = NONE;
			}
		}
	}
	else
	{
		error(_error_silent, "### NET networking is not initialized");
	}
}

void network_test_ping()
{
	if (network_initialized())
	{
		static word ping_id;
		s_network_message_ping message;
		message.unique_identifier = ping_id++;
		message.origin_timestamp = network_time_get();
		message.request_qos = false;

		network_internal_globals.message_gateway.send_message_broadcast(_network_message_ping, sizeof(message), &message);
	}
	else
	{
		error(_error_silent, "### NET networking is not initialized");
	}
}

void network_test_channels_delete()
{
	if (network_initialized())
	{
		for (long channel_index = 0; channel_index < k_network_maximum_channels; channel_index++)
		{
			if (network_internal_globals.channels[channel_index].allocated())
			{
				network_channel_delete(channel_index);
			}
		}
	}
}

void network_test_messages_handle_message(long channel_index, bool test_message_in_sequence, long test_message_identifier)
{
	if (test_message_in_sequence)
	{
		s_network_channel_test_message_status *status = &g_network_channel_test_message_status[channel_index];

		if (test_message_identifier != status->last_incoming_identifier + 1)
		{
			error(_error_silent, "### NET test message %d received out-of-sequence (last %d)", test_message_identifier, status->last_incoming_identifier);
		}
		status->last_incoming_identifier = test_message_identifier;
	}
}

void network_test_messages_note_test_event(char const *event, s_network_message_test const *message)
{
	if (!message->in_sequence)
	{
		error(
			_error_silent,
			"### NET test %d %s: msec %d timestamp %d frame %d game %d",
			message->identifier,
			event,
			system_milliseconds(),
			network_time_get(),
			render_globals.frame_index,
			game_in_progress() ? game_time_get() : 0);
	}
}

static void network_test()
{
	if (g_network_test)
	{
		unsigned long period_msec = g_network_test_rate == 0 ? 0 : 1000 / g_network_test_rate;
		if ((unsigned long)network_time_since(g_network_test_last_timestamp) >= period_msec)
		{
			if (false)
			{
				network_test_bitstream();
			}
			if (false)
			{
				network_test_ping();
			}
			if (true)
			{
				network_test_messages();
			}
			network_test_delete_closed_channels();
			g_network_test_last_timestamp = network_time_get();
		}
	}
}

static void network_test_messages()
{
	for (long channel_index = 0; channel_index < k_network_maximum_channels; channel_index++)
	{
		c_network_channel *channel = &network_internal_globals.channels[channel_index];

		if (channel->allocated() && channel->has_reliable_messaging())
		{
			s_network_channel_test_message_status *status = &g_network_channel_test_message_status[channel_index];
			s_network_message_test message;

			message.in_sequence = true;
			message.identifier = status->next_outgoing_identifier++;
			channel->send_message(_network_message_test, sizeof(message), &message);
		}
	}
}

static void network_test_bitstream()
{
	byte stream_buffer[8192];
	c_bitstream stream(stream_buffer, sizeof(stream_buffer));

	{
		stream.begin_writing(8, network_globals.bitstream_debug_mode);
		network_test_packet_write(&stream);
		long bits_wasted;
		stream.finish_writing(&bits_wasted);
	}

	if (stream.begin_consistency_check())
	{
		bool read_success = true;
		read_success = read_success && network_test_packet_read(&stream);
		match_assert(THIS_FILE, 1197, read_success);
		stream.finish_consistency_check();
	}

	{
		transport_address broadcast_address;
		transport_address loopback_address;
		transport_get_broadcast_address(&broadcast_address, k_network_port_out_of_band);
		transport_get_loopback_address(&loopback_address, k_network_port_out_of_band);
		network_internal_globals.link.send_out_of_band(&stream, &broadcast_address);
		network_internal_globals.link.send_out_of_band(&stream, &loopback_address);
	}
}

static void network_test_packet_write(c_bitstream *packet)
{
	unsigned long val1 = 7;
	bool bool1 = false;
	unsigned long val2 = 29;
	long val3 = -3;
	unsigned long info_count = 10;

	packet->write_identifier("test");
	packet->write_integer("val1", val1, 3);
	packet->write_bool("bool1", bool1);
	packet->write_integer("val2", val2, 5);
	packet->write_signed_integer("val3", val3, 8);
	packet->write_identifier("endtest");

	packet->write_identifier("subsystem");
	packet->push_position();
	packet->write_bool("subsystem", true);
	packet->write_integer("info count", info_count, 16);
	for (unsigned long info_index = 0; info_index < info_count; info_index++)
	{
		packet->write_integer("info", 987, 16);
	}
	if (packet->overflowed())
	{
		packet->pop_position(true);
		packet->write_bool("subsystem", false);
	}
	else
	{
		packet->pop_position(false);
	}
}

static bool network_test_packet_read(c_bitstream *packet)
{
	bool read_success = true;

	packet->read_identifier("test");
	unsigned long val1 = packet->read_integer("val1", 3);
	bool bool1 = packet->read_bool("bool1");
	unsigned long val2 = packet->read_integer("val2", 5);
	long val3 = packet->read_signed_integer("val3", 8);
	packet->read_identifier("endtest");

	packet->read_identifier("subsystem");
	if (packet->read_bool("subsystem"))
	{
		long info_count = (long)packet->read_integer("info count", 16);
		long info_index;
		for (info_index = 0; info_index < info_count; info_index++)
		{
			long info = (long)packet->read_integer("info", 16);
			match_assert(THIS_FILE, 954, info==987);
		}
	}

	read_success = read_success && val1 == 7;
	read_success = read_success && !bool1;
	read_success = read_success && val2 == 29;
	read_success = read_success && val3 == -3;
	return read_success;
}

static void network_test_delete_closed_channels()
{
	for (long channel_index = 0; channel_index < k_network_maximum_channels; channel_index++)
	{
		if (network_internal_globals.channels[channel_index].allocated())
		{
			c_network_channel *channel = network_channel_get(channel_index);

			if (channel->closed())
			{
				error(_error_silent, "### NET globals noticed channel '%s' is closed, deleting it", channel->get_name());
				network_channel_delete(channel_index);
			}
		}
	}
}
