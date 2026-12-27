/*
NETWORK_GLOBALS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "data_mining/data_mining.h"
#include "game/game.h"
#include "game/multiplayer_game_hopper.h"
#include "input/controllers.h"
#include "interface/user_interface_automation.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/random_math.h"
#include "memory/bitstream.h"
#include "memory/static_arrays.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_connection.h"
#include "networking/delivery/network_link.h"
#include "networking/logic/network_bandwidth.h"
#include "networking/logic/network_broadcast_search.h"
#include "networking/logic/network_leaderboard.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_matchmaking_search.h"
#include "networking/logic/network_search.h"
#include "networking/logic/network_session_interface.h"
#include "networking/logic/player_configuration_cache.h"
#include "networking/logic/storage/network_storage_queue.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "networking/messages/network_message_queue.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_connect.h"
#include "networking/messages/network_messages_out_of_band.h"
#include "networking/messages/network_messages_session_membership.h"
#include "networking/messages/network_messages_session_parameters.h"
#include "networking/messages/network_messages_session_protocol.h"
#include "networking/messages/network_messages_simulation.h"
#include "networking/messages/network_messages_simulation_distributed.h"
#include "networking/messages/network_messages_simulation_synchronous.h"
#include "networking/messages/network_messages_test.h"
#include "networking/network_configuration.h"
#include "networking/network_connectivity_model.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_cheater.h"
#include "networking/online/online_lsp_xbox.h"
#include "networking/online/online_statistics.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/voice_xbox.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"
#include "networking/session/network_session_membership.h"
#include "networking/tools/network_webstats.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "objects/object_placement.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "shell/shell.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/simulation.h"
#include "test/web_functions.h"
#include "text/unicode.h"

/* ---------- constants */

enum
{
	k_network_maximum_channels = 15,
	k_network_maximum_local_players = 4,
};

enum
{
	k_network_simulation_status_line_count = 2,
	k_network_channel_status_line_count = k_network_maximum_channels,
	k_network_connection_status_line_count = k_network_maximum_channels * 2,
	k_network_message_queue_status_line_count = k_network_maximum_channels,
	k_network_observer_status_line_count = 1 + k_network_maximum_channels * 2,
	k_network_session_status_line_count = k_network_session_type_count * 2,
	k_network_leaderboard_status_line_count = k_network_maximum_local_players * k_network_game_hopper_count,
};

enum
{
	k_network_status_display_observer_period_msec = 15000,
	k_network_automation_stuck_timeout_msec = 600000,
};

enum
{
	k_kilo = 1024,
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\networking\\network_globals.cpp"

/* ---------- types */

struct object_datum;

/* ---------- prototypes */

static void network_status_lines_update();
static void network_status_display_update();
static bool network_status_display_build_observer_string(char *buffer, long buffer_length, bool multiline);
#ifdef DEBUG
static void network_verify();
#else
#define network_verify() ((void)0)
#endif
static void network_test();
static void network_test_bitstream();
static void network_test_packet_write(c_bitstream *packet);
static bool network_test_packet_read(c_bitstream *packet);
static void network_test_delete_closed_channels();
static void network_test_peer_updates();
static void network_automation_observer_update();
static void network_startup_transport(void *context);
static void network_shutdown_transport(void *context);

/* ---------- globals */

s_network_simulation_parameters g_network_simulation_parameters = { false, 200, 50, 10000, 30, 10, 600, 450, 20, 10, 500, 800, 0, 100, 0, 100 };
unsigned long g_network_status_leaderboard_mask = (unsigned long)NONE;
long g_network_test_rate = 5;
long g_network_test_matchmaking_playlist_index = NONE;

unsigned long g_network_status_display_last_observer_timestamp = 0;
unsigned long g_network_test_last_timestamp = 0;
char g_network_status_filter_name[256] = { 0 };
static s_network_simulation_parameters g_current_simulation_parameters = { 0 };
s_network_globals network_globals = { 0 };
static c_network_link *g_network_link = NULL;
static c_network_message_type_collection *g_network_message_types = NULL;
static c_network_message_gateway *g_network_message_gateway = NULL;
static c_network_message_handler *g_network_message_handler = NULL;
static c_network_observer *g_network_observer = NULL;
static c_network_session *g_network_sessions = NULL;
static c_network_session_manager *g_network_session_manager = NULL;

bool g_network_status_memory = false;
bool g_network_status_link = false;
bool g_network_status_simulation = false;
bool g_network_status_channels = false;
bool g_network_status_connections = false;
bool g_network_status_message_queues = false;
bool g_network_status_observer = false;
bool g_network_status_sessions = false;
bool g_network_status_leaderboard = false;
bool g_network_test = false;
bool g_network_test_legacy_update_server_latency = false;
bool g_network_test_legacy_update_client_latency = false;
bool g_network_test_replication_scheduler = false;
bool g_network_test_debug_spheres = false;

s_status_line g_network_memory_status_line;
s_status_line g_network_link_status_line;
s_status_line g_network_simulation_status_lines[k_network_simulation_status_line_count];
s_status_line g_network_channel_status_lines[k_network_channel_status_line_count];
s_status_line g_network_connection_status_lines[k_network_connection_status_line_count];
s_status_line g_network_message_queue_status_lines[k_network_message_queue_status_line_count];
s_status_line g_network_observer_status_lines[k_network_observer_status_line_count];
s_status_line g_network_session_status_lines[k_network_session_status_line_count];
s_status_line g_network_leaderboard_status_lines[k_network_leaderboard_status_line_count];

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
#ifdef DEBUG
		network_globals.enable_bitstream_structure_capture = true;
#endif
		network_configuration_initialize();
		c_bitstream::set_debug_parameters(&network_globals.display_bitstream_errors);
		network_event_initialize();

		if (network_memory_base_initialize(
			&g_network_link,
			&g_network_message_types,
			&g_network_message_gateway,
			&g_network_message_handler,
			&g_network_observer,
			&g_network_sessions,
			&g_network_session_manager))
		{
			bool success = true;

			match_assert(THIS_FILE, 208, g_network_link!=NULL);
			match_assert(THIS_FILE, 209, g_network_message_types!=NULL);
			match_assert(THIS_FILE, 210, g_network_message_gateway!=NULL);
			match_assert(THIS_FILE, 211, g_network_message_handler!=NULL);
			match_assert(THIS_FILE, 212, g_network_observer!=NULL);
			match_assert(THIS_FILE, 213, g_network_sessions!=NULL);
			match_assert(THIS_FILE, 214, g_network_session_manager!=NULL);

			success = success && g_network_link->initialize_link();
			g_network_message_types->clear_message_types();
			network_message_types_register_out_of_band(g_network_message_types);
			network_message_types_register_connect(g_network_message_types);
			network_message_types_register_session_protocol(g_network_message_types);
			network_message_types_register_session_membership(g_network_message_types);
			network_message_types_register_session_parameters(g_network_message_types);
			network_message_types_register_simulation(g_network_message_types);
			network_message_types_register_simulation_synchronous(g_network_message_types);
			network_message_types_register_simulation_distributed(g_network_message_types);
			network_message_types_register_test(g_network_message_types);

			success = success && g_network_message_gateway->initialize_gateway(g_network_link, g_network_message_types);
			success = success && g_network_message_handler->initialize_handler(g_network_link, g_network_message_types, g_network_message_gateway);
			success = success && g_network_observer->initialize_observer(g_network_link, g_network_message_types, g_network_message_gateway, &g_network_configuration.observer);

			g_network_message_handler->register_observer(g_network_observer);
			success = success && g_network_session_manager->initialize_session_manager();
			network_session_time_register_session_manager(g_network_session_manager);
			g_network_message_handler->register_session_manager(g_network_session_manager);

			success = success && g_network_sessions[0].initialize_session(0, _network_session_type_squad, 0, g_network_message_gateway, g_network_observer, g_network_session_manager);
			success = success && g_network_sessions[1].initialize_session(1, _network_session_type_squad, 1, g_network_message_gateway, g_network_observer, g_network_session_manager);
			success = success && g_network_sessions[2].initialize_session(2, _network_session_type_group, 2, g_network_message_gateway, g_network_observer, g_network_session_manager);

			success = success && network_broadcast_search_initialize(g_network_link, g_network_message_gateway);
			success = success && network_matchmaking_session_search_initialize();
			success = success && network_search_initialize();
			success = success && network_life_cycle_initialize(g_network_message_gateway, g_network_observer, g_network_session_manager, &g_network_sessions[0], &g_network_sessions[1], &g_network_sessions[2]);
			success = success && network_session_interface_initialize(g_network_session_manager);
			success = success && network_leaderboard_initialize();
			success = success && network_bandwidth_initialize(g_network_observer, &g_network_configuration.bandwidth);

			if (success)
			{
				transport_register_transition_functions(network_startup_transport, network_shutdown_transport, NULL, NULL);
				online_initialize();
				transport_register_transition_functions(NULL, online_transport_shutdown, NULL, NULL);
				player_configuration_cache_initialize();
				network_storage_initialize();
				voice_initialize();
				online_lsp_initialize();

				status_lines_initialize(&g_network_memory_status_line, &g_network_status_memory, 1);
				status_lines_initialize(&g_network_link_status_line, &g_network_status_link, 1);
				status_lines_initialize(g_network_simulation_status_lines, &g_network_status_simulation, k_network_simulation_status_line_count);
				status_lines_initialize(g_network_channel_status_lines, &g_network_status_channels, k_network_channel_status_line_count);
				status_lines_initialize(g_network_connection_status_lines, &g_network_status_connections, k_network_connection_status_line_count);
				status_lines_initialize(g_network_message_queue_status_lines, &g_network_status_message_queues, k_network_message_queue_status_line_count);
				status_lines_initialize(g_network_observer_status_lines, &g_network_status_observer, k_network_observer_status_line_count);
				status_lines_initialize(g_network_session_status_lines, &g_network_status_sessions, k_network_session_status_line_count);
				status_lines_initialize(g_network_leaderboard_status_lines, &g_network_status_leaderboard, k_network_leaderboard_status_line_count);

				network_connectivity_model_initialize();
			}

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
		else
		{
			error(_error_silent, "network_globals_initialize(): failed to initialize base networking memory layer");
		}
	}
}

void network_dispose()
{
	if (network_globals.initialized)
	{
		match_assert(THIS_FILE, 332, g_network_link!=NULL);
		match_assert(THIS_FILE, 333, g_network_message_types!=NULL);
		match_assert(THIS_FILE, 334, g_network_message_gateway!=NULL);
		match_assert(THIS_FILE, 335, g_network_message_handler!=NULL);
		match_assert(THIS_FILE, 336, g_network_observer!=NULL);
		match_assert(THIS_FILE, 337, g_network_sessions!=NULL);

		network_connectivity_model_dispose();
		network_storage_dispose();
		online_lsp_dispose();
		online_dispose();
		network_bandwidth_dispose();
		network_leaderboard_destory();
		network_session_interface_dispose();
		network_life_cycle_dispose();
		network_search_dispose();
		network_matchmaking_session_search_dispose();
		network_broadcast_search_dispose();

		for (long session_index = 0; session_index < k_network_session_type_count; session_index++)
		{
			g_network_sessions[session_index].destroy_session();
		}

		g_network_observer->destroy_observer();
		g_network_session_manager->destroy_session_manager();
		network_memory_shared_dispose();
		g_network_message_handler->destroy_handler();
		g_network_message_gateway->destroy_gateway();
		g_network_message_types->clear_message_types();
		g_network_link->destroy_link();

		network_globals.initialized = false;
		g_network_link = NULL;
		g_network_message_types = NULL;
		g_network_message_gateway = NULL;
		g_network_message_handler = NULL;
		g_network_observer = NULL;
		g_network_sessions = NULL;

		network_memory_base_dispose();
		network_event_dispose();
		network_configuration_dispose();
	}
}

bool network_initialized()
{
	return network_globals.initialized;
}

void network_update()
{
	c_profile_attribute_scoped profile(_profile_system_frame, _profile_frame_subsystem_networking);

	transport_global_update();
	if (network_initialized())
	{
		network_time_lock(true);
		network_bandwidth_update();
		network_broadcast_search_update();
		network_matchmaking_session_search_update();
		network_session_interface_update();
		network_simulation_update();
		online_update();
		voice_update();
		network_leaderboard_update();
		player_configuration_cache_update();
		network_storage_queue_update();
		network_automation_observer_update();
		data_mine_update();
		online_cheater_update();
		network_webstats_update();
		test_telnet_update();
		network_test();
		network_verify();
		network_time_lock(false);
	}
}

void network_receive()
{
	c_profile_attribute_scoped profile(_profile_system_frame, _profile_frame_subsystem_networking);

	if (network_initialized())
	{
		collision_log_begin_period(_collision_period_network_receive);
		network_time_lock(true);
		g_network_link->process_incoming_packets();
		network_verify();
		network_time_lock(false);
		collision_log_end_period();
	}
}

void network_send()
{
	c_profile_attribute_scoped profile(_profile_system_frame, _profile_frame_subsystem_networking);

	if (network_initialized())
	{
		collision_log_begin_period(_collision_period_network_send);
		network_time_lock(true);
		for (long session_index = 0; session_index < k_network_session_type_count; session_index++)
		{
			g_network_sessions[session_index].idle();
		}
		g_network_observer->monitor();
		simulation_prepare_to_send();
		g_network_link->process_all_channels();
		g_network_message_gateway->send_all_pending_messages();
		network_verify();
		network_status_lines_update();
		network_status_display_update();
		network_time_lock(false);
		collision_log_end_period();
	}
}

void network_set_online_environment(bool online_environment)
{
	network_bandwidth_set_online_network_environment(online_environment);
	transport_reset();
}

bool network_simulation_enabled()
{
	bool simulation_enabled = false;
	if (network_initialized())
	{
		s_network_simulation_parameters parameters;
		g_network_link->get_simulation_parameters(&parameters);
		simulation_enabled = parameters.enabled;
	}
	return simulation_enabled;
}

void network_simulation_update()
{
	if (network_initialized())
	{
		if (csmemcmp(&g_network_simulation_parameters, &g_current_simulation_parameters, sizeof(g_current_simulation_parameters)) != 0)
		{
			g_network_link->set_simulation_parameters(&g_network_simulation_parameters);
			g_current_simulation_parameters = g_network_simulation_parameters;
		}
	}
}

void network_simulation_reset()
{
	if (network_initialized())
	{
		g_network_link->reset_simulation_state();
	}
}

void network_simulation_start_loss_spike()
{
	if (network_initialized())
	{
		g_network_link->start_loss_spike();
	}
}

void network_simulation_start_latency_spike()
{
	if (network_initialized())
	{
		g_network_link->start_latency_spike();
	}
}

void network_status_filter(char const *filter_name)
{
	match_assert(THIS_FILE, 612, filter_name);
	csstrnzcpy(g_network_status_filter_name, filter_name, sizeof(g_network_status_filter_name));
}

static void network_status_lines_update()
{
	match_assert(THIS_FILE, 621, network_initialized());

	if (g_network_status_memory)
	{
		s_status_line *line = &g_network_memory_status_line;
		line->flags.set(_status_line_inhibit_drawing_bit, false);
		line->flags.set(_status_line_left_justify_bit, true);

		long allocation_count;
		long allocated_bytes;
		long used_bytes;
		long used_percentage;
		real current_allocations_per_second;
		real current_bytes_per_second;
		network_heap_get_status(
			&allocation_count,
			&allocated_bytes,
			&used_bytes,
			&used_percentage,
			&current_allocations_per_second,
			&current_bytes_per_second);
		line->text.print(
			"mem: alloc%4ld/%4.1fk used%4.1fk/%02d%% alloc/sec%4.0f/%4.1fk",
			allocation_count,
			(real)allocated_bytes / (real)k_kilo,
			(real)used_bytes / (real)k_kilo,
			used_percentage,
			current_allocations_per_second,
			current_bytes_per_second / (real)k_kilo);
	}

	if (g_network_status_link)
	{
		s_status_line *line = &g_network_link_status_line;
		line->flags.set(_status_line_inhibit_drawing_bit, false);
		line->flags.set(_status_line_left_justify_bit, true);

		unsigned __int64 packets_transmitted;
		real packets_transmitted_per_second;
		real bytes_transmitted_per_second;
		unsigned __int64 packets_received;
		real packets_received_per_second;
		real bytes_received_per_second;
		real current_upstream_bits_per_second;
		real current_downstream_bits_per_second;
		g_network_link->get_link_status(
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

		line->text.print(
			"link: tx%5ld/%4.1f/%4.1f rx%5ld/%4.1f/%4.1f up/dn %4.1fkbps/%4.1fkbps",
			packets_tx,
			packets_transmitted_per_second,
			packet_size_tx,
			packets_rx,
			packets_received_per_second,
			packet_size_rx,
			current_upstream_bits_per_second / (real)k_kilo,
			current_downstream_bits_per_second / (real)k_kilo);
	}

	if (g_network_status_simulation)
	{
		s_status_line *line1 = &g_network_simulation_status_lines[0];
		s_status_line *line2 = &g_network_simulation_status_lines[1];

		s_network_simulation_parameters parameters;
		g_network_link->get_simulation_parameters(&parameters);
		c_network_simulation_state const *state = g_network_link->get_simulation_state();

		if (parameters.enabled)
		{
			line1->flags.set(_status_line_inhibit_drawing_bit, false);
			line2->flags.set(_status_line_inhibit_drawing_bit, false);
			line1->flags.set(_status_line_left_justify_bit, true);
			line2->flags.set(_status_line_left_justify_bit, true);

			char in_packetbuf[256];
			if (state->m_last_incoming_packet_lost)
			{
				csstrnzcpy(in_packetbuf, "----", sizeof(in_packetbuf));
			}
			else
			{
				csnzprintf(in_packetbuf, sizeof(in_packetbuf), "%4d", state->m_last_incoming_packet_latency_msec);
			}

			char out_packetbuf[256];
			if (state->m_last_outgoing_packet_lost)
			{
				csstrnzcpy(out_packetbuf, "----", sizeof(out_packetbuf));
			}
			else
			{
				csnzprintf(out_packetbuf, sizeof(out_packetbuf), "%4d", state->m_last_outgoing_packet_latency_msec);
			}

			char bandwidthbuf[256];
			if (parameters.bandwidth_limit_incoming_kbps > 0 || parameters.bandwidth_limit_outgoing_kbps > 0)
			{
				bool both = parameters.bandwidth_limit_incoming_kbps > 0 && parameters.bandwidth_limit_outgoing_kbps > 0;
				csnzprintf(
					bandwidthbuf,
					sizeof(bandwidthbuf),
					" bw %s%s%s ",
					parameters.bandwidth_limit_incoming_kbps > 0 ? "dn" : "",
					both ? "/" : "",
					parameters.bandwidth_limit_outgoing_kbps > 0 ? "up" : "");

				if (parameters.bandwidth_limit_incoming_kbps > 0)
				{
					if (parameters.bandwidth_limit_incoming_buffer_kbytes > 0)
					{
						csnzappendf(
							bandwidthbuf,
							sizeof(bandwidthbuf),
							"%4.1f:%5.1f/%3d:%3d",
							state->m_current_bandwidth_incoming_kbps,
							(real)state->m_current_bandwidth_incoming_buffer_bytes / (real)k_kilo,
							parameters.bandwidth_limit_incoming_kbps,
							parameters.bandwidth_limit_incoming_buffer_kbytes);
					}
					else
					{
						csnzappendf(
							bandwidthbuf,
							sizeof(bandwidthbuf),
							"%4.1f/%3d",
							state->m_current_bandwidth_incoming_kbps,
							parameters.bandwidth_limit_incoming_kbps);
					}
				}

				if (both)
				{
					csstrnzcat(bandwidthbuf, " ", sizeof(bandwidthbuf));
				}

				if (parameters.bandwidth_limit_outgoing_kbps > 0)
				{
					if (parameters.bandwidth_limit_outgoing_buffer_kbytes > 0)
					{
						csnzappendf(
							bandwidthbuf,
							sizeof(bandwidthbuf),
							"%4.1f:%5.1f/%3d:%3d",
							state->m_current_bandwidth_outgoing_kbps,
							(real)state->m_current_bandwidth_outgoing_buffer_bytes / (real)k_kilo,
							parameters.bandwidth_limit_outgoing_kbps,
							parameters.bandwidth_limit_outgoing_buffer_kbytes);
					}
					else
					{
						csnzappendf(
							bandwidthbuf,
							sizeof(bandwidthbuf),
							"%4.1f/%3d",
							state->m_current_bandwidth_outgoing_kbps,
							parameters.bandwidth_limit_outgoing_kbps);
					}
				}
			}
			else
			{
				csstrnzcpy(bandwidthbuf, "", sizeof(bandwidthbuf));
			}

			char spikebuf[256];
			if (state->m_latency_spiking)
			{
				csnzprintf(
					spikebuf,
					sizeof(spikebuf),
					" spike %d %d",
					parameters.latency_spike_amount_msec,
					network_time_difference_msec(network_time_get(), state->m_latency_spike_end_timestamp));
			}
			else
			{
				csstrnzcpy(spikebuf, "", sizeof(spikebuf));
			}

			char dropspikebuf[256];
			if (state->m_loss_spiking)
			{
				csnzprintf(
					dropspikebuf,
					sizeof(dropspikebuf),
					" drop %.1f%% %d",
					(real)(parameters.loss_spike_amount_ppt * 100) / 1000.0f,
					network_time_difference_msec(network_time_get(), state->m_loss_spike_end_timestamp));
			}
			else
			{
				csstrnzcpy(dropspikebuf, "", sizeof(dropspikebuf));
			}

			line1->text.print(
				"sim: [%s/%s] rx/tx/drop %6d/%6d/%6d ping %4d/%4d/%4d",
				in_packetbuf,
				out_packetbuf,
				state->m_total_packet_received_count,
				state->m_total_packet_sent_count,
				state->m_total_packet_lost_count,
				state->m_total_latency_min_msec,
				state->m_total_latency_packet_count == 0 ? 0 : state->m_total_latency_sum_msec / state->m_total_latency_packet_count,
				state->m_total_latency_max_msec);
			line2->text.print(
				"sim: ping %d/%d/%d loss %.1f%%%s%s%s",
				parameters.latency_base_msec,
				state->m_last_latency_variation_msec,
				parameters.latency_random_msec,
				(real)(parameters.loss_base_amount_ppt * 100) / 1000.0f,
				bandwidthbuf,
				spikebuf,
				dropspikebuf);
		}
		else
		{
			line1->flags.set(_status_line_inhibit_drawing_bit, true);
			line2->flags.set(_status_line_inhibit_drawing_bit, true);
		}
	}

	if (g_network_status_channels)
	{
		long channel_index = NONE;
		status_lines_set_flags(g_network_channel_status_lines, _status_line_inhibit_drawing_bit, true, k_network_channel_status_line_count);
		while ((channel_index = network_channel_iterate(channel_index)) != NONE)
		{
			c_network_channel *channel = network_channel_get(channel_index);
			if (g_network_status_filter_name[0] == '\0' || csstristr(channel->get_name(), g_network_status_filter_name) != NULL)
			{
				s_status_line *line = &g_network_channel_status_lines[channel_index];
				transport_address address;
				bool has_address = channel->get_remote_address(&address);
				long packets_sent;
				long packets_received;
				channel->get_channel_stats(&packets_sent, &packets_received);

				match_assert(THIS_FILE, 825, channel->allocated());
				line->text.print(
					"chan %s: %s %s tx/rx%4d/%4d",
					channel->get_name(),
					c_network_channel::get_state_string(channel->get_state()),
					has_address ? transport_address_get_string(&address) : "",
					packets_sent,
					packets_received);
				line->flags.set(_status_line_inhibit_drawing_bit, false);
				line->flags.set(_status_line_left_justify_bit, true);
			}
		}
	}

	if (g_network_status_connections)
	{
		long connection_index;
		for (connection_index = 0; connection_index < k_network_maximum_channels; connection_index++)
		{
			g_network_connection_status_lines[connection_index * 2].flags.set(_status_line_inhibit_drawing_bit, true);
			g_network_connection_status_lines[connection_index * 2 + 1].flags.set(_status_line_inhibit_drawing_bit, true);
		}

		connection_index = NONE;
		while ((connection_index = network_connection_iterate(connection_index)) != NONE)
		{
			c_network_connection *connection = network_connection_get(connection_index);
			if (g_network_status_filter_name[0] == '\0' || csstristr(connection->get_name(), g_network_status_filter_name) != NULL)
			{
				s_status_line *line1 = &g_network_connection_status_lines[connection_index * 2];
				s_status_line *line2 = &g_network_connection_status_lines[connection_index * 2 + 1];

				if (!connection->connection_lost(NULL))
				{
					long in_sequence_number;
					long in_trailing_edge;
					long in_window_size;
					long out_sequence_number;
					long out_trailing_edge;
					long out_unretired_size;
					long out_window_size;
					long out_window_size_bytes;
					long safe_sequence_range;
					long safe_sequence_range_remaining;
					connection->get_connection_status(
						&in_sequence_number,
						&in_trailing_edge,
						&in_window_size,
						&out_sequence_number,
						&out_trailing_edge,
						&out_unretired_size,
						&out_window_size,
						&out_window_size_bytes,
						&safe_sequence_range,
						&safe_sequence_range_remaining);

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

					line1->flags.set(_status_line_inhibit_drawing_bit, false);
					line2->flags.set(_status_line_inhibit_drawing_bit, false);

					line1->text.print(
						"conn %s: %5d/%4d/%3d I%03d/%03d/%2d O%03d/%03d/%3d/%2d S%3d/%3d",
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
						safe_sequence_range_remaining,
						safe_sequence_range);
					line2->text.print(
						"conn %s: ack %3d(%4d@%4d) rtt %4d/%4d/%4d rto %4d/%4d",
						connection->get_name(),
						last_acknowledgement_sequence_number % 1000,
						last_acknowledged_latency,
						last_acknowledgement_timestamp == 0 ? 0 : network_time_since(last_acknowledgement_timestamp),
						connection->get_latency_minimum(),
						connection->get_latency_average(),
						connection->get_latency_deviation(),
						connection->get_timeout(),
						connection->get_timeout_backoff());
					line1->flags.set(_status_line_inhibit_drawing_bit, false);
					line2->flags.set(_status_line_inhibit_drawing_bit, false);
					line1->flags.set(_status_line_left_justify_bit, true);
					line2->flags.set(_status_line_left_justify_bit, true);
				}
				else
				{
					line1->flags.set(_status_line_inhibit_drawing_bit, false);
					line1->flags.set(_status_line_left_justify_bit, true);
					line1->text.print("conn %s: connection lost", connection->get_name());
				}
			}
		}
	}

	if (g_network_status_message_queues)
	{
		status_lines_set_flags(g_network_message_queue_status_lines, _status_line_inhibit_drawing_bit, true, k_network_message_queue_status_line_count);
		long message_queue_index = NONE;
		while ((message_queue_index = network_message_queue_iterate(message_queue_index)) != NONE)
		{
			c_network_message_queue *message_queue = network_message_queue_get(message_queue_index);
			match_assert(THIS_FILE, 929, message_queue_index>=0 && message_queue_index<k_network_maximum_channels);
			if (g_network_status_filter_name[0] == '\0' || csstristr(message_queue->get_name(), g_network_status_filter_name) != NULL)
			{
				s_status_line *line = &g_network_message_queue_status_lines[message_queue_index];
				if (!message_queue->connection_lost(NULL))
				{
					long in_sequence_number;
					long in_trailing_edge;
					long in_window_size;
					long in_payload_bytes;
					long out_sequence_number;
					long out_trailing_edge;
					long out_window_size;
					long out_payload_bytes;
					message_queue->get_connection_status(
						&in_sequence_number,
						&in_trailing_edge,
						&in_window_size,
						&in_payload_bytes,
						&out_sequence_number,
						&out_trailing_edge,
						&out_window_size,
						&out_payload_bytes);
					line->flags.set(_status_line_inhibit_drawing_bit, false);
					line->flags.set(_status_line_left_justify_bit, true);
					line->text.print(
						"msgq %s: in %3d/%3d/%3d %4.1fk out %3d/%3d/%3d %4.1fk",
						message_queue->get_name(),
						in_sequence_number % 1000,
						in_trailing_edge % 1000,
						in_window_size,
						(real)in_payload_bytes / (real)k_kilo,
						out_sequence_number % 1000,
						out_trailing_edge % 1000,
						out_window_size,
						(real)out_payload_bytes / (real)k_kilo);
				}
				else
				{
					line->flags.set(_status_line_inhibit_drawing_bit, false);
					line->flags.set(_status_line_left_justify_bit, true);
					line->text.print("conn %s: message_queue lost", message_queue->get_name());
				}
			}
		}
	}

	if (g_network_status_observer)
	{
		{
			s_status_line *observer_global_status_line = &g_network_observer_status_lines[0];
			observer_global_status_line->flags.set(_status_line_inhibit_drawing_bit, true);
			observer_global_status_line->flags.set(_status_line_left_justify_bit, true);

			long estimated_bps;
			bool bandwidth_estimate_reliable;
			long maximum_throughput_bps;
			long congestion_bps;
			real transmission_rate;
			long transmission_bps;
			if (g_network_observer->get_global_status(
				&estimated_bps,
				&bandwidth_estimate_reliable,
				&maximum_throughput_bps,
				&congestion_bps,
				&transmission_rate,
				&transmission_bps))
			{
				observer_global_status_line->text.print(
					"est/tp/con %5.1f(%c)/%5.1f/%5.1fkb tx%4.1f/%5.1fkb",
					(real)estimated_bps / (real)k_kilo,
					bandwidth_estimate_reliable ? 'R' : 'U',
					(real)maximum_throughput_bps / (real)k_kilo,
					(real)congestion_bps / (real)k_kilo,
					transmission_rate,
					(real)transmission_bps / (real)k_kilo);
				observer_global_status_line->flags.set(_status_line_inhibit_drawing_bit, false);
			}
		}

		long observer_index;
		for (observer_index = 0; observer_index < k_network_maximum_channels; observer_index++)
		{
			s_status_line *line1 = &g_network_observer_status_lines[observer_index * 2 + 1];
			s_status_line *line2 = &g_network_observer_status_lines[observer_index * 2 + 2];
			line1->flags.set(_status_line_inhibit_drawing_bit, true);
			line2->flags.set(_status_line_inhibit_drawing_bit, true);
			line1->flags.set(_status_line_left_justify_bit, true);
			line2->flags.set(_status_line_left_justify_bit, true);

			char const *channel_name;
			char const *state_string;
			char const *brief_state_string;
			real target_packet_rate;
			long target_bandwidth_bps;
			long target_packet_window_bytes;
			real packets_received_per_second;
			real incoming_bandwidth_bps;
			real packets_transmitted_per_second;
			real outgoing_bandwidth_bps;
			long outgoing_window_size_packets;
			long outgoing_window_size_bytes;
			long flood_packet_window_size;
			real flood_aperture_seconds;
			real window_loss_percent;
			real latency_average_msec;
			real flood_warning;
			char const *expansion_state_string;
			long known_good_rtt_msec;
			long known_good_rtt_blocking_events;
			long current_rtt_msec;
			long current_transmission_bps;
			long current_throughput_bps;
			bool throttled;
			long throttle_restore_bps;
			long throttle_restore_window_size;
			real throttle_restore_packet_rate;
			long throttle_cookie_count;
			bool growing;
			bool growth_baseline_valid;
			long growth_baseline_bps;
			long growth_baseline_window_size;
			real growth_baseline_packet_rate;
			long growth_baseline_rtt;
			long growth_baseline_throughput_bps;

			if (g_network_observer->get_observer_status(
				observer_index,
				&channel_name,
				&state_string,
				&brief_state_string,
				&target_packet_rate,
				&target_bandwidth_bps,
				&target_packet_window_bytes,
				&packets_received_per_second,
				&incoming_bandwidth_bps,
				&packets_transmitted_per_second,
				&outgoing_bandwidth_bps,
				&outgoing_window_size_packets,
				&outgoing_window_size_bytes,
				&flood_packet_window_size,
				&flood_aperture_seconds,
				&window_loss_percent,
				&latency_average_msec,
				&flood_warning,
				&expansion_state_string,
				&known_good_rtt_msec,
				&known_good_rtt_blocking_events,
				&current_rtt_msec,
				&current_transmission_bps,
				&current_throughput_bps,
				&throttled,
				&throttle_restore_bps,
				&throttle_restore_window_size,
				&throttle_restore_packet_rate,
				&throttle_cookie_count,
				&growing,
				&growth_baseline_valid,
				&growth_baseline_bps,
				&growth_baseline_window_size,
				&growth_baseline_packet_rate,
				&growth_baseline_rtt,
				&growth_baseline_throughput_bps)
				&& (g_network_status_filter_name[0] == '\0' || csstristr(channel_name, g_network_status_filter_name) != NULL))
			{
				char target_packet_rate_string[256];
				if (target_packet_rate < 0.0f)
				{
					csstrnzcpy(target_packet_rate_string, "----", sizeof(target_packet_rate_string));
				}
				else
				{
					csnzprintf(target_packet_rate_string, sizeof(target_packet_rate_string), "%4.1f", target_packet_rate);
				}

				char target_bandwidth_string[256];
				if (target_bandwidth_bps == NONE)
				{
					csstrnzcpy(target_bandwidth_string, "---", sizeof(target_bandwidth_string));
				}
				else
				{
					csnzprintf(target_bandwidth_string, sizeof(target_bandwidth_string), "%4.1f", (real)target_bandwidth_bps / (real)k_kilo);
				}

				char target_window_size_string[256];
				if (target_packet_window_bytes == NONE)
				{
					csstrnzcpy(target_window_size_string, "----", sizeof(target_window_size_string));
				}
				else
				{
					csnzprintf(target_window_size_string, sizeof(target_window_size_string), "%4d", target_packet_window_bytes);
				}

				char throttled_status_string[256];
				if (throttled)
				{
					csnzprintf(
						throttled_status_string,
						sizeof(throttled_status_string),
						" thr%4.1f/%4.1f/%d",
						throttle_restore_packet_rate,
						(real)throttle_restore_bps / (real)k_kilo,
						throttle_restore_window_size);
				}
				else
				{
					csstrnzcpy(throttled_status_string, "", sizeof(throttled_status_string));
				}

				char probe_status_string[256];
				if (growing || growth_baseline_valid)
				{
					csnzprintf(
						probe_status_string,
						sizeof(probe_status_string),
						" %c-%4.1f/%4.1f/%4d rtt%3d/tp%4.1f",
						growing ? 'G' : 'B',
						growth_baseline_packet_rate,
						(real)growth_baseline_bps / (real)k_kilo,
						growth_baseline_window_size,
						growth_baseline_rtt,
						(real)growth_baseline_throughput_bps / (real)k_kilo);
				}
				else
				{
					csstrnzcpy(probe_status_string, "", sizeof(probe_status_string));
				}

				line1->text.print(
					"obsv %s: %4s %s/%s/%s %4.1f/%4.1f/%2d/%4d %4.0fms/%4.1f%%",
					channel_name,
					brief_state_string,
					target_packet_rate_string,
					target_bandwidth_string,
					target_window_size_string,
					packets_transmitted_per_second,
					outgoing_bandwidth_bps / (real)k_kilo,
					outgoing_window_size_packets,
					outgoing_window_size_bytes,
					latency_average_msec,
					window_loss_percent);

				if (expansion_state_string != NULL && expansion_state_string[0] != '\0')
				{
					line2->text.print(
						"obsv %s: %4s g%3d:%02d/c%3d/tp%4.1f/c%02d%s%s",
						channel_name,
						expansion_state_string,
						known_good_rtt_msec,
						known_good_rtt_blocking_events,
						current_rtt_msec,
						(real)current_throughput_bps / (real)k_kilo,
						throttle_cookie_count,
						throttled_status_string,
						probe_status_string);
				}
				else
				{
					line2->text.print(
						"obsv %s: wn%2d/%4.1fsec/%5.1f%%/%4.0fms W%4.2f",
						channel_name,
						flood_packet_window_size,
						flood_aperture_seconds,
						window_loss_percent,
						latency_average_msec,
						flood_warning);
				}

				line1->flags.set(_status_line_inhibit_drawing_bit, false);
				line2->flags.set(_status_line_inhibit_drawing_bit, false);
			}
		}
	}

	if (g_network_status_sessions)
	{
		for (long session_index = 0; session_index < k_network_session_type_count; session_index++)
		{
			c_network_session *session = &g_network_sessions[session_index];
			s_status_line *line1 = &g_network_session_status_lines[session_index * 2];
			s_status_line *line2 = &g_network_session_status_lines[session_index * 2 + 1];

			line1->flags.set(_status_line_inhibit_drawing_bit, true);
			line1->flags.set(_status_line_left_justify_bit, true);
			line2->flags.set(_status_line_inhibit_drawing_bit, true);
			line2->flags.set(_status_line_left_justify_bit, true);

			if (!session->disconnected())
			{
				char propertiesbuf[256];
				csstrnzcpy(propertiesbuf, "", sizeof(propertiesbuf));

				if (!session->established())
				{
					csstrnzcpy(propertiesbuf, "not-established", sizeof(propertiesbuf));
				}
				else
				{
					long local_peer_index;
					long host_peer_index;
					s_network_session_membership const *membership = session->get_session_membership(&local_peer_index, &host_peer_index);
					long parameters_update_number = session->get_session_parameters_update_number();
					match_assert(THIS_FILE, 1166, membership!=NULL);

					csnzprintf(
						propertiesbuf,
						sizeof(propertiesbuf),
						"mem/par #%3d/#%3d: us/host/ldr #%2d/#%2d/#%2d peer/plyr %2d/%2d",
						membership->update_number,
						parameters_update_number,
						local_peer_index,
						host_peer_index,
						membership->leader_peer_index,
						membership->peer_count,
						membership->player_count);
				}

				line1->text.print(
					"%s: %s%s %s",
					c_network_session::get_type_string(session->session_type()),
					session->get_state_string(),
					session->leaving_session() ? "(leaving)" : "",
					session->get_mode_string());
				line2->text.print(
					"%s: %s",
					c_network_session::get_type_string(session->session_type()),
					propertiesbuf);
				line1->flags.set(_status_line_inhibit_drawing_bit, false);
				line2->flags.set(_status_line_inhibit_drawing_bit, false);
			}
		}
	}

	if (g_network_status_leaderboard && g_network_status_leaderboard_mask != 0)
	{
		for (long user_index = 0; user_index < k_network_maximum_local_players; user_index++)
		{
			for (long hopper_index = 0; hopper_index < k_network_game_hopper_count; hopper_index++)
			{
				if (g_network_status_leaderboard_mask & FLAG(hopper_index))
				{
					s_status_line *line = &g_network_leaderboard_status_lines[user_index * k_network_game_hopper_count + hopper_index];
					line->flags.set(_status_line_inhibit_drawing_bit, true);
					line->flags.set(_status_line_left_justify_bit, true);

					long leaderboard_statistics[k_leaderboard_statistic_count];
					if (network_leaderboard_get_user_statistics(user_index, (e_network_game_hopper)hopper_index, leaderboard_statistics))
					{
						c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration((e_network_game_hopper)hopper_index);
						match_assert(THIS_FILE, 1202, hopper_configuration!=NULL);

						wchar_t hopper_name[16];
						hopper_configuration->get_name(get_current_language(), hopper_name);

						line->text.print(
							"%d %s: usr %d: exp %d skl %d/%d pld %d cmp %d won %d",
							hopper_index,
							hopper_name,
							user_index,
							leaderboard_statistics[_leaderboard_statistic_experience],
							leaderboard_statistics[_leaderboard_statistic_skill_level],
							leaderboard_statistics[_leaderboard_statistic_max_skill_level],
							leaderboard_statistics[_leaderboard_statistic_games_played],
							leaderboard_statistics[_leaderboard_statistic_games_completed],
							leaderboard_statistics[_leaderboard_statistic_games_won]);
						line->flags.set(_status_line_inhibit_drawing_bit, false);
					}
				}
			}
		}
	}
}

static void network_status_display_update()
{
	if (network_event_level_query(_network_event_level_message)
		&& network_time_since(g_network_status_display_last_observer_timestamp) >= k_network_status_display_observer_period_msec)
	{
		char status_string[8192];
		if (network_status_display_build_observer_string(status_string, sizeof(status_string), false))
		{
			NETWORK_EVENT(_network_event_level_message, ("observer:status: %s", status_string));
		}
		g_network_status_display_last_observer_timestamp = network_time_get();
	}
}

static bool network_status_display_build_observer_string(char *buffer, long buffer_length, bool multiline)
{
	long observer_count = 0;
	long observer_index;

	{
		long estimated_bps;
		bool bandwidth_estimate_reliable;
		long maximum_throughput_bps;
		long congestion_bps;
		real transmission_rate;
		long transmission_bps;
		g_network_observer->get_global_status(
			&estimated_bps,
			&bandwidth_estimate_reliable,
			&maximum_throughput_bps,
			&congestion_bps,
			&transmission_rate,
			&transmission_bps);

		csnzprintf(
			buffer,
			buffer_length,
			"est%.1fkb(%c) max-tp%.1fkb con%.1fkb tx%.1f/%.1fkb",
			(real)estimated_bps / (real)k_kilo,
			bandwidth_estimate_reliable ? 'R' : 'U',
			(real)maximum_throughput_bps / (real)k_kilo,
			(real)congestion_bps / (real)k_kilo,
			transmission_rate,
			(real)transmission_bps / (real)k_kilo);
	}

	{
		char voice_status[256];
		if (voice_build_status_string(voice_status, sizeof(voice_status), multiline))
		{
			csnzappendf(buffer, buffer_length, "%s", voice_status);
		}
	}

	for (observer_index = 0; observer_index < k_network_maximum_channels; observer_index++)
	{
		char observer_status[1024];
		if (g_network_observer->format_observer_status(observer_index, observer_status, sizeof(observer_status)))
		{
			csnzappendf(buffer, buffer_length, "%s[%s]", multiline ? "|n" : " ", observer_status);
			observer_count++;
		}
	}

	return observer_count > 0;
}

#ifdef DEBUG
static void network_verify()
{
	long channel_index = NONE;
	while ((channel_index = network_channel_iterate(channel_index)) != NONE)
	{
		c_network_channel *channel = network_channel_get(channel_index);
		bool created_by_observer = channel->observer_attached();
		bool owned_by_observer = g_network_observer->owns_network_channel(channel_index);
		match_assert(THIS_FILE, 1326, created_by_observer==owned_by_observer);
	}

	network_memory_verify();
}
#endif

void network_test_channels_loopback()
{
	if (network_initialized())
	{
		transport_address client_address;
		transport_address server_address;
		transport_get_loopback_address(&client_address, k_network_port_loopback_client);
		transport_get_loopback_address(&server_address, k_network_port_loopback_server);

		long client_channel_index = g_network_link->get_associated_channel(_network_packet_mode_loopback_client, &client_address);
		long server_channel_index = g_network_link->get_associated_channel(_network_packet_mode_loopback_server, &server_address);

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
			client_channel->establish(server_channel->get_identifier());
			server_channel->establish(client_channel->get_identifier());
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("test: could not create new loopback channels"));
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
		NETWORK_EVENT(_network_event_level_error, ("test: networking is not initialized"));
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

		NETWORK_EVENT(_network_event_level_message, ("test:ping: ping #%d sent at local %dms", message.unique_identifier, network_time_get_exact()));

		g_network_message_gateway->send_message_broadcast(_network_message_ping, sizeof(message), &message);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("test: networking is not initialized"));
	}
}

void network_test_channels_delete()
{
	if (network_initialized())
	{
		long channel_index = NONE;
		while ((channel_index = network_channel_iterate(channel_index)) != NONE)
		{
			network_channel_delete(channel_index);
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("test: networking is not initialized"));
	}
}

void network_test_messages_handle_message(long channel_index, bool test_message_in_sequence, long test_message_identifier)
{
}

void network_test_messages_note_test_event(char const *event, s_network_message_test const *message)
{
}

void network_test_leave_squad()
{
	network_life_cycle_leave_squad(false);
	network_life_cycle_leave_group(false);
}

void network_test_delegate_leadership(long player_index)
{
	network_squad_session_delegate_leadership(player_index);
}

void network_test_host_handoff(long player_index)
{
	c_network_session *session;
	if (network_life_cycle_in_squad_session(&session) && session->is_host())
	{
		long local_peer_index;
		s_network_session_membership const *membership = session->get_session_membership(&local_peer_index, NULL);
		if (player_index >= 0 && (unsigned long)player_index < k_network_maximum_players_per_session && TEST_FLAG(membership->player_valid_flags, player_index))
		{
			long handoff_peer_index = membership->players[player_index].peer_index;
			match_assert(THIS_FILE, 1602, handoff_peer_index>=0 && handoff_peer_index<membership->peer_count);
			if (handoff_peer_index != local_peer_index)
			{
				session->host_delegate_host(handoff_peer_index);
			}
			else
			{
				error(_error_silent, "can't handoff, player #%d is on peer #%d == local peer #%d", player_index, handoff_peer_index, local_peer_index);
			}
		}
		else
		{
			error(_error_silent, "can't handoff, invalid player #%d (valid player flags 0x%04X)", player_index, membership->player_valid_flags);
		}
	}
}

void network_test_set_player_color(long primary_color_index)
{
	for (long user_index = 0; user_index < k_network_maximum_local_players; user_index++)
	{
		e_controller_index controller_index;
		s_player_configuration player_data;
		unsigned long player_voice_settings;
		if (network_session_interface_get_local_user_properties(user_index, &controller_index, &player_data, &player_voice_settings))
		{
			player_data.appearance.change_color_index[_object_change_color_primary].set_raw_value((char)primary_color_index);
			player_data.appearance.change_color_index[_object_change_color_secondary].set_raw_value((char)primary_color_index);
			network_session_interface_set_local_user_properties(user_index, controller_index, &player_data, player_voice_settings);
		}
	}
}

void network_test_set_map_name(char const *map_name)
{
	if (network_squad_session_set_map(_campaign_id_none, _map_id_use_scenario_path, map_name))
	{
		console_printf("set %s successfully", map_name);
	}
	else
	{
		error(_error_silent, "unable to set map %s", map_name);
	}
}

void network_test_set_campaign_difficulty(short campaign_difficulty)
{
	if (network_squad_session_set_campaign_difficulty(campaign_difficulty))
	{
		console_printf("set campaign difficulty %d successfully", campaign_difficulty);
	}
	else
	{
		error(_error_silent, "unable to set campaign difficulty %d", campaign_difficulty);
	}
}

void network_test_reset_objects()
{
	c_object_iterator<object_datum> iterator;
	iterator.begin((unsigned long)NONE, 0);
	while (iterator.next())
	{
		if (simulation_query_object_is_predicted(iterator.get_index()))
		{
		}
		else
		{
			object_delete_immediately(iterator.get_index());
		}
	}
	object_placement_create_global_objects(game_mode_get(), false);
	object_placement_create_bsp_objects();
}

void network_test_hopper_list()
{
	long available_count = 0;
	for (long hopper_index = 0; hopper_index < k_network_game_hopper_count; hopper_index++)
	{
		e_network_game_hopper hopper = (e_network_game_hopper)hopper_index;
		if (multiplayer_game_hopper_is_valid(hopper))
		{
			c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);
			e_hopper_status status = multiplayer_game_hopper_get_status(hopper);
			wchar_t name[16];
			hopper_configuration->get_name(_language_english, name);
			error(
				_error_silent,
				"hopper #%d (%s): %S (%d entries)",
				hopper_index,
				multiplayer_game_hopper_get_status_string(status),
				name,
				multiplayer_game_hopper_get_game_count(hopper));
			if (status == _hopper_status_ok)
			{
				available_count++;
			}
		}
	}
	error(_error_silent, "there are %d hoppers available", available_count);
}

void network_test_hopper_print(long hopper_index)
{
	e_network_game_hopper hopper = (e_network_game_hopper)hopper_index;
	if (multiplayer_game_hopper_is_valid(hopper))
	{
		c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);
		e_hopper_status status = multiplayer_game_hopper_get_status(hopper);
		if (status == _hopper_status_ok)
		{
			long entry_count = multiplayer_game_hopper_get_game_count(hopper);
			match_assert(THIS_FILE, 1751, hopper_configuration!=NULL);
			wchar_t display_name[16];
			hopper_configuration->get_name(_language_english, display_name);
			error(_error_silent, "hopper #%d: %S (%d entries)", hopper_index, display_name, multiplayer_game_hopper_get_game_count(hopper));

			long game_index;
			for (game_index = 0; game_index < entry_count; game_index++)
			{
				e_map_id map_id;
				s_game_variant game_variant;
				long preference;
				if (multiplayer_game_hopper_retrieve_game(hopper, game_index, &map_id, &game_variant, &preference))
				{
					s_multiplayer_ui_level_definition const *level_definition = levels_get_multiplayer_ui_level(map_id);
					wchar_t const *map_name = level_definition == NULL ? L"<unknown>" : level_definition->name[0];
					error(
						_error_silent,
						"entry #%d: variant %S map 0x%08X %S preference %d",
						game_index,
						game_variant.name,
						map_id,
						map_name,
						preference);
				}
				else
				{
					error(_error_silent, "entry #%d: invalid", game_index);
				}
			}
		}
		else
		{
			error(_error_silent, "hopper #%d is not available (status %s)", hopper_index, multiplayer_game_hopper_get_status_string(status));
		}
	}
	else
	{
		error(_error_silent, "invalid hopper #%d", hopper_index);
	}
}

void network_test_hopper_set_game(long hopper_index, long game_index)
{
	e_network_game_hopper hopper = (e_network_game_hopper)hopper_index;
	if (multiplayer_game_hopper_is_valid(hopper))
	{
		e_hopper_status status = multiplayer_game_hopper_get_status(hopper);
		if (status == _hopper_status_ok)
		{
			long game_count = multiplayer_game_hopper_get_game_count(hopper);
			if (game_index >= 0 && game_index < game_count)
			{
				e_map_id map_id;
				s_game_variant game_variant;
				long preference;
				if (multiplayer_game_hopper_retrieve_game(hopper, game_index, &map_id, &game_variant, &preference))
				{
					s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(map_id);
					if (level != NULL)
					{
						error(
							_error_silent,
							"hopper #%d game #%d: variant %S map %S preference %d",
							hopper_index,
							game_index,
							game_variant.name,
							level->name[0],
							preference);
						if (network_squad_session_set_map(_campaign_id_none, map_id, level->scenario_file)
							&& network_squad_session_set_game_variant(&game_variant))
						{
						}
						else
						{
							error(_error_silent, "hopper #%d game #%d failed to setup game settings", hopper_index, game_index);
						}
					}
					else
					{
						error(_error_silent, "hopper #%d game #%d map 0x%08X was not found", hopper_index, game_index, map_id);
					}
				}
				else
				{
					error(_error_silent, "hopper #%d game #%d is invalid", hopper_index, game_index);
				}
			}
			else
			{
				error(_error_silent, "hopper #%d has only %d games (invalid game index #%d)", hopper_index, game_count, game_index);
			}
		}
		else
		{
			error(_error_silent, "hopper #%d is not available (status %s)", hopper_index, multiplayer_game_hopper_get_status_string(status));
		}
	}
	else
	{
		error(_error_silent, "invalid hopper #%d", hopper_index);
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
				network_test_peer_updates();
			}
			network_test_delete_closed_channels();
			g_network_test_last_timestamp = network_time_get();
		}
	}
}

static void network_test_bitstream()
{
	byte stream_buffer[8192];
	c_bitstream stream(stream_buffer, sizeof(stream_buffer));

	{
		stream.begin_writing(8, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
		network_test_packet_write(&stream);
		long bits_wasted;
		stream.finish_writing(&bits_wasted);
	}

	if (stream.begin_consistency_check())
	{
		bool read_success = true;
		read_success = read_success && network_test_packet_read(&stream);
		match_assert(THIS_FILE, 1880, read_success);
		stream.finish_consistency_check();
	}

	{
		transport_address broadcast_address;
		transport_address loopback_address;
		transport_get_broadcast_address(&broadcast_address, k_network_port_out_of_band);
		transport_get_loopback_address(&loopback_address, k_network_port_out_of_band);
		g_network_link->send_out_of_band(&stream, &broadcast_address, NULL);
		g_network_link->send_out_of_band(&stream, &loopback_address, NULL);
	}
}

static void network_test_packet_write(c_bitstream *packet)
{
	unsigned long val1 = 7;
	bool bool1 = false;
	unsigned long val2 = 29;
	long val3 = -3;
	unsigned long info_count = 10;

	packet->push_structure("test", NONE, 0);
	packet->write_integer("val1", val1, 3);
	packet->write_bool("bool1", bool1);
	packet->write_integer("val2", val2, 5);
	packet->write_signed_integer("val3", val3, 8);
	packet->pop_structure("test", NONE);

	packet->push_structure("subsystem", NONE, 0);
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
	packet->pop_structure("subsystem", NONE);
}

static bool network_test_packet_read(c_bitstream *packet)
{
	bool read_success = true;

	packet->push_structure("test", NONE, 0);
	unsigned long val1 = packet->read_integer("val1", 3);
	bool bool1 = packet->read_bool("bool1");
	unsigned long val2 = packet->read_integer("val2", 5);
	long val3 = packet->read_signed_integer("val3", 8);
	packet->pop_structure("test", NONE);

	packet->push_structure("subsystem", NONE, 0);
	if (packet->read_bool("subsystem"))
	{
		long info_count = (long)packet->read_integer("info count", 16);
		long info_index;
		for (info_index = 0; info_index < info_count; info_index++)
		{
			long info = (long)packet->read_integer("info", 16);
			match_assert(THIS_FILE, 1424, info==987);
		}
	}
	packet->pop_structure("subsystem", NONE);

	read_success = read_success && val1 == 7;
	read_success = read_success && !bool1;
	read_success = read_success && val2 == 29;
	read_success = read_success && val3 == -3;
	return read_success;
}

static void network_test_delete_closed_channels()
{
	long channel_index = NONE;
	while ((channel_index = network_channel_iterate(channel_index)) != NONE)
	{
		c_network_channel *channel = network_channel_get(channel_index);
		if (channel->closed() && !g_network_observer->owns_network_channel(channel_index))
		{
			NETWORK_EVENT(_network_event_level_error, ("test: noticed external channel [%s] is closed, deleting it", channel->get_name()));
			network_channel_delete(channel_index);
		}
	}
}

static void network_test_peer_updates()
{
	wchar_t machine_name[16];
	if (network_get_machine_name(machine_name, 16))
	{
	}
	else
	{
		ustrnzcpy(machine_name, L"unknown", 16);
	}

	wchar_t peer_name[16];
	usnzprintf(
		peer_name,
		16,
		L"%s-%02d",
		machine_name,
		_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1936, 0, 100));

	wchar_t peer_session_name[32];
	usnzprintf(
		peer_session_name,
		32,
		L"%s-%02d-session",
		machine_name,
		_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1937, 0, 100));

	network_session_interface_set_local_name(peer_name, peer_session_name);
}

void network_test_leaderboard_clear(long hopper_index, long user_index)
{
	if (network_initialized())
	{
		network_leaderboard_clear((e_network_game_hopper)hopper_index, user_index);
	}
}

void network_test_leaderboard_set(long hopper_index, long user_index, long statistic, long value)
{
	if (network_initialized())
	{
		network_leaderboard_set((e_network_game_hopper)hopper_index, user_index, (e_leaderboard_statistic)statistic, value);
	}
}

static void network_automation_observer_update()
{
	if (network_globals.matchmaking_observer_enabled)
	{
		static unsigned long last_check_timestamp;
		if (user_interface_get_automation_mode() == _automation_mode_matchmaking)
		{
			if (last_check_timestamp == 0)
			{
				last_check_timestamp = network_time_get();
			}
			if (network_time_since(last_check_timestamp) > k_network_automation_stuck_timeout_msec)
			{
				long time_since_last_match = network_life_cycle_time_since_last_match_played();
				if (time_since_last_match == NONE || time_since_last_match > k_network_automation_stuck_timeout_msec)
				{
					NETWORK_EVENT(_network_event_level_error, ("automation:matchmaking: time since last game played= [%d msecs], halting", time_since_last_match));
					char message[256];
					match_vassert(
						THIS_FILE,
						2067,
						false,
						csnzprintf(message, sizeof(message), "automation appears stuck with time since last game=%d msec", time_since_last_match));
				}
			}
		}
		else
		{
			last_check_timestamp = 0;
		}
	}
}

static void network_startup_transport(void *context)
{
	if (network_globals.initialized && g_network_link != NULL)
	{
		g_network_link->create_endpoints();
	}
}

static void network_shutdown_transport(void *context)
{
	if (network_globals.initialized)
	{
		NETWORK_EVENT(_network_event_level_error, ("global: network terminating due to transport shutdown"));
		if (g_network_link != NULL)
		{
			g_network_link->destroy_all_channels();
			g_network_link->destroy_endpoints();
		}
		if (g_network_observer != NULL)
		{
			g_network_observer->set_online_network_environment(false);
		}
	}
}
