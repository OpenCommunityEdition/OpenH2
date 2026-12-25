#ifndef __SIMULATION_EVENT_HANDLER_H__
#define __SIMULATION_EVENT_HANDLER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/replication/replication_event_manager.h"

/* ---------- forward declarations */

class c_bitstream;
class c_replication_outgoing_event;
class c_simulation_entity_database;
class c_simulation_type_collection;
class c_simulation_world;
struct s_replication_allocation_block;

/* ---------- types */

class c_simulation_event_handler :
	public c_replication_event_manager_client
{
public:
	c_simulation_event_handler()
	{
		m_initialized = false;
		m_world = NULL;
		m_event_manager = NULL;
		m_type_collection = NULL;
		m_entity_database = NULL;
	}

	~c_simulation_event_handler()
	{
	}

	void initialize(c_simulation_world *world, c_replication_event_manager *event_manager, c_simulation_type_collection *type_collection, c_simulation_entity_database *entity_database);
	void reset();
	void destroy();
	char const *get_event_type_name(long event_type) const;
	virtual long read_incoming_event(long event_type, long const *entity_reference_indices, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet);
	virtual void process_incoming_event(long event_type, long const *entity_reference_indices, long block_count, s_replication_allocation_block *blocks);
	virtual void write_outgoing_event(long event_type, long payload_size, void const *payload, c_bitstream *packet);
	virtual void notify_outgoing_event_retired(c_replication_outgoing_event const *event);
	virtual void calculate_requirements(c_replication_outgoing_event *event, void const *in_telemetry_data, real *priority, long *minimum_required_bits);
	virtual void write_description_to_string(c_replication_outgoing_event const *event, void const *in_telemetry_data, long buffer_length, char *buffer);
	void send_event(long event_type, long entity_reference_count, long *entity_reference_indices, unsigned long send_machine_mask, long event_payload_size, void const *event_payload, long cancel_timer_milliseconds) const;

private:
	bool m_initialized;
	c_simulation_world *m_world;
	c_replication_event_manager *m_event_manager;
	c_simulation_type_collection *m_type_collection;
	c_simulation_entity_database *m_entity_database;
};

#endif // __SIMULATION_EVENT_HANDLER_H__
