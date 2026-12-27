#ifndef __NETWORK_MEMORY_H__
#define __NETWORK_MEMORY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_network_memory_block_type
{
	_network_memory_block_message_outgoing = 0,
	_network_memory_block_message_incoming,
	_network_memory_block_replication_entity_status,
	_network_memory_block_replication_entity_update,
	_network_memory_block_replication_entity_packet,
	_network_memory_block_replication_event_header,
	_network_memory_block_replication_event_payload,
	_network_memory_block_replication_event_record,
	_network_memory_block_replication_event_packet,
	_network_memory_block_replication_control_motion,
	_network_memory_block_replication_control_prediction,
	_network_memory_block_simulation_synchronous_client,
	_network_memory_block_simulation_entity_creation,
	_network_memory_block_simulation_entity_state,
	_network_memory_block_simulation_event,
	_network_memory_block_logic_session_array,
	_network_memory_block_logic_unsuitable_session_array,
	_network_memory_block_join_request,
	k_network_memory_block_count
};

/* ---------- forward declarations */

class c_fixed_memory_rockall_heap;
enum e_map_memory_configuration;
class c_network_channel;
class c_network_connection;
class c_network_link;
class c_network_message_gateway;
class c_network_message_handler;
class c_network_message_queue;
class c_network_message_type_collection;
class c_network_observer;
class c_network_session;
class c_network_session_manager;
class c_network_text_chat_manager;
class c_simulation_distributed_view;
class c_simulation_distributed_world;
class c_simulation_type_collection;
class c_simulation_view;
class c_simulation_watcher;
class c_simulation_world;

/* ---------- prototypes */

long network_memory_get_size(void);
void network_memory_get_address_range(void **low_address, void **high_address);
c_fixed_memory_rockall_heap *get_networking_rockall_heap(void);
void network_memory_shared_initialize(e_map_memory_configuration memory_configuration);
void network_memory_shared_dispose(void);
c_network_channel *network_channel_get(long channel_index);
long network_connection_new(char const *channel_name);
void network_connection_delete(long connection_index);
c_network_connection *network_connection_get(long connection_index);
long network_message_queue_new(char const *channel_name);
void network_message_queue_delete(long message_queue_index);
c_network_message_queue *network_message_queue_get(long message_queue_index);
void network_channel_delete(long channel_index);
void *network_heap_allocate_block(char const *source_file, long source_line, long block_type, long block_size);
void network_heap_free_block(char const *source_file, long source_line, long block_type, void *block);
char *network_heap_describe(char *buffer, long buffer_length);
void network_heap_verify_block(char const *source_file, long source_line, long block_type, void const *block);
bool network_memory_base_initialize(c_network_link **link, c_network_message_type_collection **message_types, c_network_message_gateway **message_gateway, c_network_message_handler **message_handler, c_network_observer **observer, c_network_session **sessions, c_network_session_manager **session_manager, c_network_text_chat_manager **text_chat_manager);
void network_memory_base_dispose(void);
void network_memory_verify(void);
void network_heap_get_status(long *allocation_count, long *allocated_bytes, long *used_bytes, long *used_percentage, real *current_allocations_per_second, real *current_bytes_per_second);
long network_channel_iterate(long previous_channel_index);
long network_channel_new(char const *name, unsigned long flags);
long network_connection_iterate(long previous_connection_index);
long network_message_queue_iterate(long previous_message_queue_index);
bool network_memory_simulation_initialize(c_simulation_world **world, c_simulation_watcher **watcher, c_simulation_type_collection **type_collection);
void network_memory_simulation_dispose(void);
long network_memory_allocate_simulation_view(c_simulation_view **out_view, c_simulation_distributed_view **out_distributed_view);
void network_memory_delete_simulation_view(c_simulation_view *view);
c_simulation_distributed_world *network_allocate_simulation_distributed_world(void);

#endif // __NETWORK_MEMORY_H__
