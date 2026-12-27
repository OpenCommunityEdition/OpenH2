#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\network_memory.cpp"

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

void network_memory_track_physical_allocation(long allocation_size, void *allocation_base);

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

#define TRACK_NEW(line) new (THIS_FILE, line, 0)
#define TRACK_DELETE(line, pointer) track_delete_internal(THIS_FILE, line, pointer)
#else
#define TRACK_NEW(line) new
#define TRACK_DELETE(line, pointer) delete pointer
#endif

void network_memory_track_physical_allocation(
	long allocation_size,
	void *allocation_base)
{
	void *allocation_end = offset_pointer(allocation_base, allocation_size);

	match_assert(THIS_FILE, 696, allocation_size>0);
	match_assert(THIS_FILE, 697, allocation_base!=NULL);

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

void network_memory_get_address_range(
	void **low_address,
	void **high_address)
{
	match_assert(THIS_FILE, 726, low_address);
	match_assert(THIS_FILE, 727, high_address);

	*low_address = network_shared_memory_globals.physical_memory_low_address;
	*high_address = network_shared_memory_globals.physical_memory_high_address;
}

c_simulation_distributed_world *network_allocate_simulation_distributed_world(
	void)
{
	match_assert(THIS_FILE, 996, network_shared_memory_globals.simulation_distributed_world!=NULL);

	return network_shared_memory_globals.simulation_distributed_world;
}

void network_memory_delete_simulation_view(
	c_simulation_view *view)
{
	c_simulation_distributed_view *distributed_view = view->get_distributed_view();

	match_assert(THIS_FILE, 1011, view);
	match_assert(THIS_FILE, 1044, !view->exists());

	long view_datum_index = view->view_datum_index();
	match_assert(THIS_FILE, 1048, view_datum_index!=NONE);

	view->~c_simulation_view();
	datum_delete(network_shared_memory_globals.simulation_view_data_array, view_datum_index);

	if (distributed_view != NULL)
	{
		match_assert(THIS_FILE, 1059, network_shared_memory_globals.distributed_simulation_available);
		match_assert(THIS_FILE, 1060, network_shared_memory_globals.simulation_distributed_view_data_array);
		match_assert(THIS_FILE, 1061, distributed_view==DATUM_GET(network_shared_memory_globals.simulation_distributed_view_data_array, view_datum_index, c_simulation_distributed_view));

		distributed_view->~c_simulation_distributed_view();
		datum_delete(network_shared_memory_globals.simulation_distributed_view_data_array, view_datum_index);
	}
}
