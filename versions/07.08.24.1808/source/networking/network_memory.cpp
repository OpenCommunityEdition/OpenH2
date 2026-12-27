/*
NETWORK_MEMORY.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/game.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "memory/ring_buffer.h"
#include "memory/rockall_heap.h"
#include "memory/sliding_window.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_connection.h"
#include "networking/delivery/network_link.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "networking/messages/network_message_queue.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_statistics.h"
#include "networking/network_time.h"
#include "networking/replication/replication_control_view.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_event_manager.h"
#include "networking/replication/replication_event_manager_view.h"
#include "networking/replication/replication_scheduler.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"
#include "networking/session/network_text_chat_manager.h"
#include "simulation/simulation_actors.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_event_handler.h"
#include "simulation/simulation_players.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_watcher.h"
#include "simulation/simulation_world.h"

/* ---------- constants */

enum
{
	k_network_maximum_channels = 16,
	k_network_maximum_simulation_views = 16,
	k_network_connection_window_size = 128,
	k_network_simulation_queue_size = 1024,
	k_network_heap_statistics_period = 1000,
#ifndef _XBOX
	k_network_heap_large_size = 0x100000,
	k_network_heap_small_size = 0x10000,
#endif
};

/* ---------- macros */

#define THIS_FILE "..\\networking\\network_memory.cpp"

/* ---------- types */

struct s_network_memory_status
{
	long allocation_count;
	long total_size_bytes;
	c_network_time_statistics allocations;
};

struct s_network_base_memory_globals
{
	c_network_link link;
	c_network_message_type_collection message_types;
	c_network_message_gateway message_gateway;
	c_network_message_handler message_handler;
	c_network_observer observer;
	c_network_session_manager session_manager;
	c_network_text_chat_manager text_chat_manager;
	c_network_session sessions[k_network_maximum_sessions];
	c_simulation_world simulation_world;
	c_simulation_watcher simulation_watcher;
	c_simulation_type_collection simulation_type_collection;
};

struct s_network_shared_memory_globals
{
	long current_configuration;
	long physical_memory_size;
	void *physical_memory_low_address;
	void *physical_memory_high_address;
	long maximum_channel_count;
	c_network_channel *channels;
	c_network_connection *connections;
	c_network_message_queue *message_queues;
	long maximum_simulation_view_count;
	bool distributed_simulation_available;
	c_simulation_distributed_world *simulation_distributed_world;
	s_data_array *simulation_view_data_array;
	s_data_array *simulation_distributed_view_data_array;
	long heap_size;
	c_fixed_memory_rockall_heap *heap;
	void *heap_buffer;
	s_network_memory_status total_status;
	s_network_memory_status block_status[k_network_memory_block_count];
};

/* ---------- prototypes */

static void network_memory_track_physical_allocation(long allocation_size, void *allocation_base);

/* ---------- globals */

char const *k_network_memory_block_names[k_network_memory_block_count] =
{
	"message-outgoing",
	"message-incoming",
	"replication-entity-status",
	"replication-entity-update",
	"replication-entity-packet",
	"replication-event-header",
	"replication-event-payload",
	"replication-event-record",
	"replication-event-payload",
	"replication-control-motion",
	"replication-control-prediction",
	"simulation-synchronous-client",
	"simulation-entity-creation",
	"simulation-entity-state",
	"simulation-event",
	"logic-session-array",
	"logic-unsuitable-session-array",
	"join-request"
};

s_network_base_memory_globals network_base_memory_globals;
s_network_shared_memory_globals network_shared_memory_globals;

/* ---------- code */

#ifdef DEBUG
inline void *operator new(unsigned int size, char const *file, long line, long flags)
{
	return debug_malloc(size, false, file, line, NULL, NULL, NULL);
}

inline void operator delete(void *pointer, char const *file, long line, long flags)
{
	debug_free(pointer, file, line);
}

template<typename t_type>
void track_delete_internal(char const *file, long line, t_type *ptr)
{
	match_assert("e:\\h2v\\main\\source\\cseries\\cseries.h", 1664, ptr);
	ptr->~t_type();
	debug_free(ptr, file, line);
}

#define TRACK_NEW(line) new (THIS_FILE, line, 0)
#define TRACK_DELETE(line, pointer) track_delete_internal(THIS_FILE, line, pointer)
#else
#define TRACK_NEW(line) new
#define TRACK_DELETE(line, pointer) delete pointer
#endif

bool network_memory_base_initialize(
	c_network_link **link,
	c_network_message_type_collection **message_types,
	c_network_message_gateway **message_gateway,
	c_network_message_handler **message_handler,
	c_network_observer **observer,
	c_network_session **sessions,
	c_network_session_manager **session_manager,
	c_network_text_chat_manager **text_chat_manager)
{
	match_assert(THIS_FILE, 167, link);
	match_assert(THIS_FILE, 168, message_types);
	match_assert(THIS_FILE, 169, message_gateway);
	match_assert(THIS_FILE, 170, message_handler);
	match_assert(THIS_FILE, 171, observer);
	match_assert(THIS_FILE, 172, sessions);

	*link = &network_base_memory_globals.link;
	*message_types = &network_base_memory_globals.message_types;
	*message_gateway = &network_base_memory_globals.message_gateway;
	*message_handler = &network_base_memory_globals.message_handler;
	*observer = &network_base_memory_globals.observer;
	*sessions = network_base_memory_globals.sessions;
	*session_manager = &network_base_memory_globals.session_manager;
	*text_chat_manager = &network_base_memory_globals.text_chat_manager;

	return true;
}

void network_memory_base_dispose(
	void)
{
}

bool network_memory_simulation_initialize(
	c_simulation_world **world,
	c_simulation_watcher **watcher,
	c_simulation_type_collection **type_collection)
{
	match_assert(THIS_FILE, 203, world);
	match_assert(THIS_FILE, 204, watcher);
	match_assert(THIS_FILE, 205, type_collection);

	*world = &network_base_memory_globals.simulation_world;
	*watcher = &network_base_memory_globals.simulation_watcher;
	*type_collection = &network_base_memory_globals.simulation_type_collection;

	return true;
}

void network_memory_simulation_dispose(
	void)
{
}

void network_memory_shared_initialize(
	e_map_memory_configuration memory_configuration)
{
	if (!map_memory_configuration_is_campaign(memory_configuration))
	{
		network_shared_memory_globals.maximum_channel_count = k_network_maximum_channels;
		network_shared_memory_globals.maximum_simulation_view_count = k_network_maximum_simulation_views;
#ifdef _XBOX
		network_shared_memory_globals.heap_size = g_network_configuration.memory.network_heap_large_size;
#else
		network_shared_memory_globals.heap_size = k_network_heap_large_size;
#endif
		network_shared_memory_globals.distributed_simulation_available = true;
	}
	else
	{
		network_shared_memory_globals.maximum_channel_count = 1;
		network_shared_memory_globals.maximum_simulation_view_count = 1;
#ifdef _XBOX
		network_shared_memory_globals.heap_size = g_network_configuration.memory.network_heap_small_size;
#else
		network_shared_memory_globals.heap_size = k_network_heap_small_size;
#endif
		network_shared_memory_globals.distributed_simulation_available = false;
	}

	{
		long channel_index;
		long channel_buffer_size = network_shared_memory_globals.maximum_channel_count * sizeof(c_network_channel);
		network_shared_memory_globals.channels = (c_network_channel *)_physical_memory_malloc(_memory_stage_map_configuration, "network channels", channel_buffer_size, 0, THIS_FILE, 263);
		match_vassert(THIS_FILE, 264, network_shared_memory_globals.channels!=NULL, "unable to allocate network channel array");
		network_memory_track_physical_allocation(channel_buffer_size, network_shared_memory_globals.channels);

		for (channel_index = 0; channel_index < network_shared_memory_globals.maximum_channel_count; channel_index++)
		{
			c_network_channel *channel = &network_shared_memory_globals.channels[channel_index];
			new (channel) c_network_channel();
		}
	}

	{
		long connection_index;
		long connection_buffer_size = network_shared_memory_globals.maximum_channel_count * sizeof(c_network_connection);
		network_shared_memory_globals.connections = (c_network_connection *)_physical_memory_malloc(_memory_stage_map_configuration, "network connections", connection_buffer_size, 0, THIS_FILE, 284);
		match_vassert(THIS_FILE, 285, network_shared_memory_globals.connections!=NULL, "unable to allocate network connection array");
		network_memory_track_physical_allocation(connection_buffer_size, network_shared_memory_globals.connections);

		for (connection_index = 0; connection_index < network_shared_memory_globals.maximum_channel_count; connection_index++)
		{
			c_network_connection *connection = &network_shared_memory_globals.connections[connection_index];
			new (connection) c_network_connection();
		}
	}

	{
		long message_queue_index;
		long message_queue_buffer_size = network_shared_memory_globals.maximum_channel_count * sizeof(c_network_message_queue);
		network_shared_memory_globals.message_queues = (c_network_message_queue *)_physical_memory_malloc(_memory_stage_map_configuration, "network message queues", message_queue_buffer_size, 0, THIS_FILE, 305);
		match_vassert(THIS_FILE, 306, network_shared_memory_globals.message_queues!=NULL, "unable to allocate network message queue array");
		network_memory_track_physical_allocation(message_queue_buffer_size, network_shared_memory_globals.message_queues);

		for (message_queue_index = 0; message_queue_index < network_shared_memory_globals.maximum_channel_count; message_queue_index++)
		{
			c_network_message_queue *message_queue = &network_shared_memory_globals.message_queues[message_queue_index];
			new (message_queue) c_network_message_queue();
		}
	}

	{
		long allocation_size = data_allocation_size(network_shared_memory_globals.maximum_simulation_view_count, sizeof(c_simulation_view), 0);
		network_shared_memory_globals.simulation_view_data_array = (s_data_array *)_physical_memory_malloc(_memory_stage_map_configuration, "simulation view data array", allocation_size, 0, THIS_FILE, 325);
		match_vassert(THIS_FILE, 326, network_shared_memory_globals.simulation_view_data_array!=NULL, "unable to allocate simulation view data array");
		network_memory_track_physical_allocation(allocation_size, network_shared_memory_globals.simulation_view_data_array);
		data_initialize(network_shared_memory_globals.simulation_view_data_array, "simulation view", network_shared_memory_globals.maximum_simulation_view_count, sizeof(c_simulation_view), 0, g_no_allocation);
		data_make_valid(network_shared_memory_globals.simulation_view_data_array);
	}

	if (network_shared_memory_globals.distributed_simulation_available)
	{
		{
			long buffer_size = sizeof(c_simulation_distributed_world);
			network_shared_memory_globals.simulation_distributed_world = (c_simulation_distributed_world *)_physical_memory_malloc(_memory_stage_map_configuration, "simulation distributed world", buffer_size, 0, THIS_FILE, 344);
			match_vassert(THIS_FILE, 345, network_shared_memory_globals.simulation_distributed_world!=NULL, "unable to allocate simulation distributed world");
			network_memory_track_physical_allocation(buffer_size, network_shared_memory_globals.simulation_distributed_world);
			new (network_shared_memory_globals.simulation_distributed_world) c_simulation_distributed_world();
		}

		{
			long buffer_size = data_allocation_size(network_shared_memory_globals.maximum_simulation_view_count, sizeof(c_simulation_distributed_view), 0);
			network_shared_memory_globals.simulation_distributed_view_data_array = (s_data_array *)_physical_memory_malloc(_memory_stage_map_configuration, "simulation distributed view data array", buffer_size, 0, THIS_FILE, 360);
			match_vassert(THIS_FILE, 361, network_shared_memory_globals.simulation_distributed_view_data_array!=NULL, "unable to allocate simulation distributed view data array");
			network_memory_track_physical_allocation(buffer_size, network_shared_memory_globals.simulation_distributed_view_data_array);
			data_initialize(network_shared_memory_globals.simulation_distributed_view_data_array, "simulation distributed view", network_shared_memory_globals.maximum_simulation_view_count, sizeof(c_simulation_distributed_view), 0, g_no_allocation);
			data_make_valid(network_shared_memory_globals.simulation_distributed_view_data_array);
		}
	}

	match_assert(THIS_FILE, 371, network_shared_memory_globals.heap==NULL);
	match_assert(THIS_FILE, 372, network_shared_memory_globals.heap_buffer==NULL);

	network_shared_memory_globals.heap_buffer = _physical_memory_malloc(_memory_stage_map_configuration, "network heap", network_shared_memory_globals.heap_size, 0, THIS_FILE, 374);
	match_vassert(THIS_FILE, 375, network_shared_memory_globals.heap_buffer!=NULL, "unable to allocate network heap buffer");
	network_memory_track_physical_allocation(network_shared_memory_globals.heap_size, network_shared_memory_globals.heap_buffer);

	network_shared_memory_globals.heap = TRACK_NEW(378) c_fixed_memory_rockall_heap(network_shared_memory_globals.heap_buffer, network_shared_memory_globals.heap_size, true);
	match_vassert(THIS_FILE, 379, network_shared_memory_globals.heap!=NULL, "unable to allocate network rockall heap");

	csmemset(&network_shared_memory_globals.total_status, 0, sizeof(s_network_memory_status));
	network_shared_memory_globals.total_status.allocations.initialize(k_network_heap_statistics_period);

	for (long block_type = 0; block_type < k_network_memory_block_count; block_type++)
	{
		csmemset(&network_shared_memory_globals.block_status[block_type], 0, sizeof(s_network_memory_status));
		network_shared_memory_globals.block_status[block_type].allocations.initialize(k_network_heap_statistics_period);
	}

	network_base_memory_globals.observer.recreate_channels();
}

void network_memory_shared_dispose(
	void)
{
	network_base_memory_globals.observer.destroy_channels();

	if (network_shared_memory_globals.simulation_distributed_world != NULL)
	{
		network_shared_memory_globals.simulation_distributed_world->~c_simulation_distributed_world();
		match_physical_memory_free(THIS_FILE, 433, network_shared_memory_globals.simulation_distributed_world);
		network_shared_memory_globals.simulation_distributed_world = NULL;
	}

	if (network_shared_memory_globals.simulation_distributed_view_data_array != NULL)
	{
		match_assert(THIS_FILE, 440, network_shared_memory_globals.simulation_distributed_view_data_array->actual_count==0);
		data_make_invalid(network_shared_memory_globals.simulation_distributed_view_data_array);
		match_physical_memory_free(THIS_FILE, 443, network_shared_memory_globals.simulation_distributed_view_data_array);
		network_shared_memory_globals.simulation_distributed_view_data_array = NULL;
	}

	if (network_shared_memory_globals.simulation_view_data_array != NULL)
	{
		match_assert(THIS_FILE, 450, network_shared_memory_globals.simulation_view_data_array->actual_count==0);
		data_make_invalid(network_shared_memory_globals.simulation_view_data_array);
		match_physical_memory_free(THIS_FILE, 453, network_shared_memory_globals.simulation_view_data_array);
		network_shared_memory_globals.simulation_view_data_array = NULL;
	}

	if (network_shared_memory_globals.channels != NULL)
	{
		for (long channel_index = 0; channel_index < network_shared_memory_globals.maximum_channel_count; channel_index++)
		{
			match_assert(THIS_FILE, 464, !network_shared_memory_globals.channels[channel_index].allocated());
		}

		match_physical_memory_free(THIS_FILE, 468, network_shared_memory_globals.channels);
		network_shared_memory_globals.channels = NULL;
	}

	if (network_shared_memory_globals.connections != NULL)
	{
		for (long connection_index = 0; connection_index < network_shared_memory_globals.maximum_channel_count; connection_index++)
		{
			match_assert(THIS_FILE, 479, !network_shared_memory_globals.connections[connection_index].allocated());
		}

		match_physical_memory_free(THIS_FILE, 483, network_shared_memory_globals.connections);
		network_shared_memory_globals.connections = NULL;
	}

	if (network_shared_memory_globals.message_queues != NULL)
	{
		for (long message_queue_index = 0; message_queue_index < network_shared_memory_globals.maximum_channel_count; message_queue_index++)
		{
			match_assert(THIS_FILE, 494, !network_shared_memory_globals.message_queues[message_queue_index].allocated());
		}

		match_physical_memory_free(THIS_FILE, 498, network_shared_memory_globals.message_queues);
		network_shared_memory_globals.message_queues = NULL;
	}

	if (network_shared_memory_globals.total_status.allocation_count > 0)
	{
		error(_error_silent, "### WARNING network memory heap: leaks detected!");
		for (long block_type = 0; block_type < k_network_memory_block_count; block_type++)
		{
			if (network_shared_memory_globals.block_status[block_type].allocation_count > 0)
			{
				error(
					_error_silent,
					"  %s: %d blocks, %d bytes",
					k_network_memory_block_names[block_type],
					network_shared_memory_globals.block_status[block_type].allocation_count,
					network_shared_memory_globals.block_status[block_type].total_size_bytes);
			}
		}
	}

	if (network_shared_memory_globals.heap != NULL)
	{
		TRACK_DELETE(529, network_shared_memory_globals.heap);
		network_shared_memory_globals.heap = NULL;
	}

	if (network_shared_memory_globals.heap_buffer != NULL)
	{
		match_physical_memory_free(THIS_FILE, 536, network_shared_memory_globals.heap_buffer);
		network_shared_memory_globals.heap_buffer = NULL;
	}

	network_shared_memory_globals.maximum_channel_count = 0;
	network_shared_memory_globals.maximum_simulation_view_count = 0;
	network_shared_memory_globals.distributed_simulation_available = false;
	network_shared_memory_globals.physical_memory_size = 0;
	network_shared_memory_globals.physical_memory_low_address = NULL;
	network_shared_memory_globals.physical_memory_high_address = NULL;
}

void network_memory_verify(
	void)
{
	if (network_initialized() && network_shared_memory_globals.current_configuration != 0)
	{
		bool has_messages = false;
		bool life_cycle_exists = false;
		bool distributed_game_exists = false;
		bool synchronous_network_game = false;
		bool playback_exists = false;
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

		if (game_in_progress() || game_in_startup_phase())
		{
			distributed_game_exists = game_is_networked() && game_is_distributed();
			synchronous_network_game = game_is_networked() && !game_is_distributed();
			playback_exists = game_is_playback();
		}

		life_cycle_exists = network_life_cycle_get_state() != _life_cycle_state_none;

		{
			for (long message_queue_index = network_message_queue_iterate(NONE);
				message_queue_index != NONE;
				message_queue_index = network_message_queue_iterate(message_queue_index))
			{
				c_network_message_queue *message_queue = network_message_queue_get(message_queue_index);
				if (message_queue->has_messages())
				{
					has_messages = true;
					break;
				}
			}
		}

		for (long allocation_type = 0; allocation_type < k_network_memory_block_count; allocation_type++)
		{
			long allocation_type_count = network_shared_memory_globals.block_status[allocation_type].allocation_count;
			if (allocation_type_count > 0)
			{
				bool allowable = false;
				switch (allocation_type)
				{
				case _network_memory_block_message_outgoing:
				case _network_memory_block_message_incoming:
					allowable = has_messages;
					break;

				case _network_memory_block_replication_entity_status:
				case _network_memory_block_replication_entity_update:
				case _network_memory_block_replication_entity_packet:
				case _network_memory_block_replication_event_header:
				case _network_memory_block_replication_event_payload:
				case _network_memory_block_replication_event_record:
				case _network_memory_block_replication_event_packet:
				case _network_memory_block_replication_control_motion:
				case _network_memory_block_replication_control_prediction:
				case _network_memory_block_simulation_entity_creation:
				case _network_memory_block_simulation_entity_state:
				case _network_memory_block_simulation_event:
					allowable = distributed_game_exists;
					break;

				case _network_memory_block_simulation_synchronous_client:
					allowable = synchronous_network_game || playback_exists;
					break;

				case _network_memory_block_logic_session_array:
				case _network_memory_block_logic_unsuitable_session_array:
				case _network_memory_block_join_request:
					allowable = life_cycle_exists;
					break;

				default:
					match_unreachable(THIS_FILE, 652);
					break;
				}

				match_vassert(THIS_FILE, 655, allowable,
					csnzprintf(temporary, 256, "network heap block leak (%d %s)", allocation_type_count, k_network_memory_block_names[allocation_type]));
			}
		}

		if (!has_messages && !distributed_game_exists && !synchronous_network_game && !playback_exists && !life_cycle_exists)
		{
			match_vassert(THIS_FILE, 663, allocation_count==0, "network heap should be empty, memory leak!");
		}
	}
}

static void network_memory_track_physical_allocation(
	long allocation_size,
	void *allocation_base)
{
	void *allocation_end = offset_pointer(allocation_base, allocation_size);

	match_assert(THIS_FILE, 677, allocation_size>0);
	match_assert(THIS_FILE, 678, allocation_base!=NULL);

	if (network_shared_memory_globals.physical_memory_size == 0)
	{
		network_shared_memory_globals.physical_memory_low_address = allocation_base;
		network_shared_memory_globals.physical_memory_high_address = allocation_end;
	}
	else
	{
		network_shared_memory_globals.physical_memory_low_address = (network_shared_memory_globals.physical_memory_low_address > allocation_base) ? allocation_base : network_shared_memory_globals.physical_memory_low_address;
		network_shared_memory_globals.physical_memory_high_address = (network_shared_memory_globals.physical_memory_high_address > allocation_end) ? network_shared_memory_globals.physical_memory_high_address : allocation_end;
	}

	network_shared_memory_globals.physical_memory_size += allocation_size;
}

long network_memory_get_size(
	void)
{
	return network_shared_memory_globals.physical_memory_size;
}

void network_memory_get_address_range(
	void **low_address,
	void **high_address)
{
	match_assert(THIS_FILE, 707, low_address);
	match_assert(THIS_FILE, 708, high_address);

	*low_address = network_shared_memory_globals.physical_memory_low_address;
	*high_address = network_shared_memory_globals.physical_memory_high_address;
}

long network_channel_new(
	char const *name,
	unsigned long flags)
{
	long new_channel_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long channel_index = 0; channel_index < network_shared_memory_globals.maximum_channel_count; channel_index++)
		{
			if (!network_shared_memory_globals.channels[channel_index].allocated())
			{
				if (network_shared_memory_globals.channels[channel_index].allocate(
					channel_index,
					flags,
					name,
					&network_base_memory_globals.link,
					&network_base_memory_globals.message_gateway,
					&network_base_memory_globals.message_handler,
					&g_network_configuration.delivery.channel))
				{
					NETWORK_EVENT(_network_event_level_message, ("channel: allocated new channel '%s' (flags 0x%08X)", name, flags));
					new_channel_index = channel_index;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("channel: failed to allocate [%s], out of channels! (flags 0x%08X)", name, flags));
				}
				break;
			}
		}
	}

	return new_channel_index;
}

void network_channel_delete(
	long channel_index)
{
	match_assert(THIS_FILE, 758, network_initialized());
	match_assert(THIS_FILE, 759, channel_index>=0 && channel_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 760, network_shared_memory_globals.channels[channel_index].allocated());

	NETWORK_EVENT(_network_event_level_message, ("channel: deleted '%s'", network_shared_memory_globals.channels[channel_index].get_name()));

	network_shared_memory_globals.channels[channel_index].deallocate();
}

c_network_channel *network_channel_get(
	long channel_index)
{
	match_assert(THIS_FILE, 773, network_initialized());
	match_assert(THIS_FILE, 774, channel_index>=0 && channel_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 775, network_shared_memory_globals.channels[channel_index].allocated());

	return &network_shared_memory_globals.channels[channel_index];
}

long network_channel_iterate(
	long previous_channel_index)
{
	long result_channel_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long channel_index = previous_channel_index + 1; channel_index < network_shared_memory_globals.maximum_channel_count; channel_index++)
		{
			if (network_shared_memory_globals.channels[channel_index].allocated())
			{
				result_channel_index = channel_index;
				break;
			}
		}
	}

	return result_channel_index;
}

long network_connection_new(
	char const *channel_name)
{
	long new_connection_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long connection_index = 0; connection_index < network_shared_memory_globals.maximum_channel_count; connection_index++)
		{
			if (!network_shared_memory_globals.connections[connection_index].allocated())
			{
				network_shared_memory_globals.connections[connection_index].allocate(channel_name);
				new_connection_index = connection_index;
				break;
			}
		}
	}

	return new_connection_index;
}

void network_connection_delete(
	long connection_index)
{
	match_assert(THIS_FILE, 837, network_initialized());
	match_assert(THIS_FILE, 838, connection_index>=0 && connection_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 839, network_shared_memory_globals.connections[connection_index].allocated());

	network_shared_memory_globals.connections[connection_index].deallocate();
}

c_network_connection *network_connection_get(
	long connection_index)
{
	match_assert(THIS_FILE, 850, network_initialized());
	match_assert(THIS_FILE, 851, connection_index>=0 && connection_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 852, network_shared_memory_globals.connections[connection_index].allocated());

	return &network_shared_memory_globals.connections[connection_index];
}

long network_connection_iterate(
	long previous_connection_index)
{
	long next_connection_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long connection_index = previous_connection_index + 1; connection_index < network_shared_memory_globals.maximum_channel_count; connection_index++)
		{
			if (network_shared_memory_globals.connections[connection_index].allocated())
			{
				next_connection_index = connection_index;
				break;
			}
		}
	}

	return next_connection_index;
}

long network_message_queue_new(
	char const *channel_name)
{
	long new_message_queue_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long message_queue_index = 0; message_queue_index < network_shared_memory_globals.maximum_channel_count; message_queue_index++)
		{
			if (!network_shared_memory_globals.message_queues[message_queue_index].allocated())
			{
				network_shared_memory_globals.message_queues[message_queue_index].allocate(channel_name, &network_base_memory_globals.message_types);
				new_message_queue_index = message_queue_index;
				break;
			}
		}
	}

	return new_message_queue_index;
}

void network_message_queue_delete(
	long message_queue_index)
{
	match_assert(THIS_FILE, 914, network_initialized());
	match_assert(THIS_FILE, 915, message_queue_index>=0 && message_queue_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 916, network_shared_memory_globals.message_queues[message_queue_index].allocated());

	network_shared_memory_globals.message_queues[message_queue_index].deallocate();
}

c_network_message_queue *network_message_queue_get(
	long message_queue_index)
{
	match_assert(THIS_FILE, 927, network_initialized());
	match_assert(THIS_FILE, 928, message_queue_index>=0 && message_queue_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 929, network_shared_memory_globals.message_queues[message_queue_index].allocated());

	return &network_shared_memory_globals.message_queues[message_queue_index];
}

long network_message_queue_iterate(
	long previous_message_queue_index)
{
	long next_message_queue_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long message_queue_index = previous_message_queue_index + 1; message_queue_index < network_shared_memory_globals.maximum_channel_count; message_queue_index++)
		{
			if (network_shared_memory_globals.message_queues[message_queue_index].allocated())
			{
				next_message_queue_index = message_queue_index;
				break;
			}
		}
	}

	return next_message_queue_index;
}

c_simulation_distributed_world *network_allocate_simulation_distributed_world(
	void)
{
	match_assert(THIS_FILE, 964, network_shared_memory_globals.simulation_distributed_world!=NULL);

	return network_shared_memory_globals.simulation_distributed_world;
}

long network_memory_allocate_simulation_view(
	c_simulation_view **out_view,
	c_simulation_distributed_view **out_distributed_view)
{
	c_simulation_view *view = NULL;
	c_simulation_distributed_view *distributed_view = NULL;
	long view_datum_index = datum_new(network_shared_memory_globals.simulation_view_data_array);

	if (view_datum_index != NONE)
	{
		view = DATUM_GET(network_shared_memory_globals.simulation_view_data_array, view_datum_index, c_simulation_view);
		new (view) c_simulation_view();

		if (network_shared_memory_globals.distributed_simulation_available)
		{
			long distributed_view_datum_index = datum_new_at_index(network_shared_memory_globals.simulation_distributed_view_data_array, view_datum_index);
			match_assert(THIS_FILE, 986, distributed_view_datum_index==view_datum_index);
			distributed_view = DATUM_GET(network_shared_memory_globals.simulation_distributed_view_data_array, distributed_view_datum_index, c_simulation_distributed_view);
			new (distributed_view) c_simulation_distributed_view();
		}
	}
	else
	{
		match_vwarn(THIS_FILE, 993, view_datum_index!=NONE, "network_memory_allocate_simulation_view ran out of simulation views");
	}

	match_assert(THIS_FILE, 996, out_view);
	match_assert(THIS_FILE, 997, out_distributed_view);

	*out_view = view;
	*out_distributed_view = distributed_view;

	return view_datum_index;
}

void network_memory_delete_simulation_view(
	c_simulation_view *view)
{
	c_simulation_distributed_view *distributed_view = view->get_distributed_view();

	match_assert(THIS_FILE, 1011, view);
	match_assert(THIS_FILE, 1012, !view->exists());

	long view_datum_index = view->view_datum_index();
	match_assert(THIS_FILE, 1016, view_datum_index!=NONE);

	view->~c_simulation_view();
	datum_delete(network_shared_memory_globals.simulation_view_data_array, view_datum_index);

	if (distributed_view != NULL)
	{
		match_assert(THIS_FILE, 1027, network_shared_memory_globals.distributed_simulation_available);
		match_assert(THIS_FILE, 1028, network_shared_memory_globals.simulation_distributed_view_data_array);
		match_assert(THIS_FILE, 1029, distributed_view==DATUM_GET(network_shared_memory_globals.simulation_distributed_view_data_array, view_datum_index, c_simulation_distributed_view));

		distributed_view->~c_simulation_distributed_view();
		datum_delete(network_shared_memory_globals.simulation_distributed_view_data_array, view_datum_index);
	}
}

void *network_heap_allocate_block(
	char const *source_file,
	long source_line,
	long block_type,
	long block_size)
{
	void *block = NULL;

	match_assert(THIS_FILE, 1052, block_size>0);
	match_assert(THIS_FILE, 1054, network_shared_memory_globals.heap);

	block = network_shared_memory_globals.heap->allocate(block_size);
	if (block != NULL)
	{
		long allocation_size = network_shared_memory_globals.heap->get_allocation_size(block);
		match_assert(THIS_FILE, 1086, allocation_size>0);
		match_assert(THIS_FILE, 1087, allocation_size>=block_size);

		network_shared_memory_globals.total_status.allocation_count++;
		network_shared_memory_globals.total_status.total_size_bytes += allocation_size;
		network_shared_memory_globals.total_status.allocations.add_event(allocation_size);

		match_assert(THIS_FILE, 1093, block_type>=0 && block_type<k_network_memory_block_count);
		network_shared_memory_globals.block_status[block_type].allocation_count++;
		network_shared_memory_globals.block_status[block_type].total_size_bytes += allocation_size;
		network_shared_memory_globals.block_status[block_type].allocations.add_event(allocation_size);
	}

	return block;
}

void network_heap_free_block(
	char const *source_file,
	long source_line,
	long block_type,
	void *block)
{
	match_assert(THIS_FILE, 1114, block!=NULL);

	long block_size = network_shared_memory_globals.heap->get_allocation_size(block);
	block_size = network_shared_memory_globals.heap->get_allocation_size(block);
	match_assert(THIS_FILE, 1127, block_size>0);

	match_assert(THIS_FILE, 1129, block_type>=0 && block_type<k_network_memory_block_count);
	match_assert(THIS_FILE, 1130, network_shared_memory_globals.total_status.allocation_count>0);
	match_assert(THIS_FILE, 1131, network_shared_memory_globals.total_status.total_size_bytes>=block_size);
	match_assert(THIS_FILE, 1132, network_shared_memory_globals.block_status[block_type].allocation_count>0);
	match_assert(THIS_FILE, 1133, network_shared_memory_globals.block_status[block_type].total_size_bytes>=block_size);

	network_shared_memory_globals.total_status.allocation_count--;
	network_shared_memory_globals.total_status.total_size_bytes -= block_size;
	network_shared_memory_globals.block_status[block_type].allocation_count--;
	network_shared_memory_globals.block_status[block_type].total_size_bytes -= block_size;

	network_shared_memory_globals.heap->deallocate(block);
}

void network_heap_verify_block(
	char const *source_file,
	long source_line,
	long block_type,
	void const *block)
{
	match_assert(THIS_FILE, 1158, block!=NULL);
	match_assert(THIS_FILE, 1160, network_shared_memory_globals.heap);
	match_assert(THIS_FILE, 1166, block_type>=0 && block_type<k_network_memory_block_count);
	match_assert(THIS_FILE, 1167, network_shared_memory_globals.total_status.allocation_count>0);
	match_assert(THIS_FILE, 1168, network_shared_memory_globals.block_status[block_type].allocation_count>0);
	match_assert(THIS_FILE, 1172, network_shared_memory_globals.heap->verify_pointer((void *) block));
}

void network_heap_get_status(
	long *allocation_count,
	long *allocated_bytes,
	long *used_bytes,
	long *used_percentage,
	real *current_allocations_per_second,
	real *current_bytes_per_second)
{
	match_assert(THIS_FILE, 1192, allocation_count);
	match_assert(THIS_FILE, 1193, allocated_bytes);
	match_assert(THIS_FILE, 1194, used_bytes);
	match_assert(THIS_FILE, 1195, used_percentage);
	match_assert(THIS_FILE, 1196, current_allocations_per_second);
	match_assert(THIS_FILE, 1197, current_bytes_per_second);

	*allocation_count = 0;
	*allocated_bytes = 0;
	*current_allocations_per_second = 0.0f;
	*current_bytes_per_second = 0.0f;

	*allocation_count = network_shared_memory_globals.total_status.allocation_count;
	*allocated_bytes = network_shared_memory_globals.total_status.total_size_bytes;
	*current_allocations_per_second = network_shared_memory_globals.total_status.allocations.average_events_per_second();
	*current_bytes_per_second = network_shared_memory_globals.total_status.allocations.average_values_per_second();

	*used_bytes = 0;
	long free_bytes = 0;
	*used_percentage = 0;
}

char *network_heap_describe(
	char *buffer,
	long buffer_length)
{
	csnzprintf(
		buffer,
		buffer_length,
		"heap %ld/%.1fk/%.1fk",
		network_shared_memory_globals.total_status.allocation_count,
		(real)network_shared_memory_globals.total_status.total_size_bytes / 1024.0f,
		(real)network_shared_memory_globals.heap_size / 1024.0f);

	for (long block_type = 0; block_type < k_network_memory_block_count; block_type++)
	{
		if (network_shared_memory_globals.block_status[block_type].allocation_count > 0)
		{
			csnzappendf(
				buffer,
				buffer_length,
				" %s/%ld/%.1fk/%.1f/sec",
				k_network_memory_block_names[block_type],
				network_shared_memory_globals.block_status[block_type].allocation_count,
				(real)network_shared_memory_globals.block_status[block_type].total_size_bytes / 1024.0f,
				network_shared_memory_globals.block_status[block_type].allocations.average_events_per_second());
		}
	}

	return buffer;
}

c_fixed_memory_rockall_heap *get_networking_rockall_heap(
	void)
{
	c_fixed_memory_rockall_heap *networking_heap = NULL;
	networking_heap = network_shared_memory_globals.heap;
	return networking_heap;
}
