#include "mcc/vista.h"

/*
NETWORK_GLOBALS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "data_mining/data_mining.h"
#include "game/game.h"
#include "input/controllers.h"
#include "interface/user_interface_automation.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/random_math.h"
#include "memory/bitstream.h"
#include "memory/static_arrays.h"
#include "networking/couch/virtual_couch.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_connection.h"
#include "networking/delivery/network_link.h"
#include "networking/locator/network_locator_advertisement.h"
#include "networking/locator/network_locator_service.h"
#include "networking/logic/network_bandwidth.h"
#include "networking/logic/network_broadcast_search.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_search.h"
#include "networking/logic/network_session_interface.h"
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
#include "networking/messages/network_messages_text_chat.h"
#include "networking/network_configuration.h"
#include "networking/network_connectivity_model.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_map_download.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_cheater.h"
#include "networking/online/online_strings.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/voice_xbox.h"
#include "networking/panorama/panorama.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_text_chat_manager.h"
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
#include "text/unicode.h"

#include <windows.h>

/* ---------- constants */

enum
{
	k_network_maximum_channels = 16,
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
};

enum
{
	k_network_status_display_observer_period_msec = 5000,
	k_network_automation_stuck_timeout_msec = 600000,
};

enum
{
	k_kilo = 1024,
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\network_globals.cpp"

/* ---------- types */

struct object_datum;

/* ---------- prototypes */

void network_status_display_update();
static bool network_status_display_build_observer_string(char *buffer, long buffer_length, bool multiline);
#ifdef DEBUG
void network_verify();
#else
#define network_verify() ((void)0)
#endif
void network_startup_transport(void *context);
void network_shutdown_transport(void *context);

/* ---------- globals */

s_network_simulation_parameters g_network_simulation_parameters = { false, 200, 50, 10000, 30, 10, 600, 450, 20, 10, 500, 800, 0, 100, 0, 100 };
long g_network_test_rate = 5;
long g_network_test_matchmaking_playlist_index = NONE;

unsigned long g_network_status_display_last_observer_timestamp = 0;
unsigned long g_network_test_last_timestamp = 0;
char g_network_status_filter_name[256] = { 0 };
static s_network_simulation_parameters g_current_simulation_parameters = { 0 };
s_network_globals network_globals = { 0 };
static c_network_link *g_network_link = NULL;
static c_network_message_type_collection *g_network_message_types = NULL;
c_network_message_gateway *g_network_message_gateway = NULL;
static c_network_message_handler *g_network_message_handler = NULL;
static c_network_observer *g_network_observer = NULL;
static c_network_session *g_network_sessions = NULL;
static c_network_session_manager *g_network_session_manager = NULL;
static c_network_text_chat_manager *g_network_text_chat_manager = NULL;
static bool g_network_session_class_active[k_network_session_class_count] = { false };
static long g_network_active_session_class = _network_session_class_offline;
static bool g_network_voice_enabled = true;

bool g_network_status_memory = false;
bool g_network_status_link = false;
bool g_network_status_simulation = false;
bool g_network_status_channels = false;
bool g_network_status_connections = false;
bool g_network_status_message_queues = false;
bool g_network_status_observer = false;
bool g_network_status_sessions = false;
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

/* ---------- code */

void network_dispose()
{
	if (network_globals.initialized)
	{
		match_assert(THIS_FILE, 378, g_network_link!=NULL);
		match_assert(THIS_FILE, 379, g_network_message_types!=NULL);
		match_assert(THIS_FILE, 380, g_network_message_gateway!=NULL);
		match_assert(THIS_FILE, 381, g_network_message_handler!=NULL);
		match_assert(THIS_FILE, 382, g_network_observer!=NULL);
		match_assert(THIS_FILE, 383, g_network_sessions!=NULL);

		network_connectivity_model_dispose();
		voice_dispose();
		network_storage_dispose();
		online_strings_dispose();
		network_locator_advertisement_dispose();
		online_dispose();
		virtual_couch_dispose();
		panorama_dispose();
		online_cheater_dispose();
		network_bandwidth_dispose();
		network_session_interface_dispose();
		network_life_cycle_dispose();
		network_search_dispose();
		network_broadcast_search_dispose();
		network_locator_service_dispose();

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

/* empty, and nothing calls it any more */

/* The classes of sessions that somebody uses decide about the ports, the voice and the bandwidth: LIVE comes first, then the local network. The name is ours. */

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

void network_status_filter(char const *filter_name)
{
	match_assert(THIS_FILE, 854, filter_name);
	csstrnzcpy(g_network_status_filter_name, filter_name, sizeof(g_network_status_filter_name));
}

void network_status_display_update()
{
	if (network_time_since(g_network_status_display_last_observer_timestamp) >= k_network_status_display_observer_period_msec)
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
void network_verify()
{
	long channel_index = NONE;
	while ((channel_index = network_channel_iterate(channel_index)) != NONE)
	{
		c_network_channel *channel = network_channel_get(channel_index);
		bool created_by_observer = channel->observer_attached();
		bool owned_by_observer = g_network_observer->owns_network_channel(channel_index);
		match_assert(THIS_FILE, 1527, created_by_observer==owned_by_observer);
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
			match_assert(THIS_FILE, 1803, handoff_peer_index>=0 && handoff_peer_index<membership->peer_count);
			if (handoff_peer_index != local_peer_index)
			{
				session->host_delegate_host(handoff_peer_index, false);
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

void network_startup_transport(void *context)
{
	if (network_globals.initialized && g_network_link != NULL)
	{
		g_network_link->create_endpoints();
	}
}

void network_shutdown_transport(void *context)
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
