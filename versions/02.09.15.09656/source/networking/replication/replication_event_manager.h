#ifndef __REPLICATION_EVENT_MANAGER_H__
#define __REPLICATION_EVENT_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/replication/replication_entity_manager.h"

/* ---------- constants */

#define REPLICATION_EVENT_MANAGER_H "..\\..\\source\\networking\\replication\\replication_event_manager.h"

/* ---------- forward declarations */

class c_bitstream;
class c_replication_event_manager_view;
class c_replication_outgoing_event;
struct s_replication_allocation_block;

/* ---------- types */

class c_replication_event_manager_client
{
public:
	virtual long read_incoming_event(long event_type, long const *entity_reference_indices, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet) = 0;
	virtual void process_incoming_event(long event_type, long const *entity_reference_indices, long block_count, s_replication_allocation_block *blocks) = 0;
	virtual void write_outgoing_event(long event_type, long payload_size, void const *payload_data, c_bitstream *stream) = 0;
	virtual void notify_outgoing_event_retired(c_replication_outgoing_event const *event) = 0;
	virtual void calculate_requirements(c_replication_outgoing_event *event, void const *telemetry_data, real *priority, long *minimum_required_bits) = 0;
	virtual void write_description_to_string(c_replication_outgoing_event const *event, void const *telemetry_data, long buffer_length, char *buffer) = 0;
};

class c_replication_event_manager
{
	friend class c_replication_event_manager_view;

public:
	c_replication_event_manager();
	~c_replication_event_manager();
	void initialize(c_replication_entity_manager *entity_manager);
	void reset();
	void destroy();

	void register_client(c_replication_event_manager_client *client)
	{
		match_assert(REPLICATION_EVENT_MANAGER_H, 122, client!=NULL);
		match_assert(REPLICATION_EVENT_MANAGER_H, 123, m_client==NULL);
		m_client = client;
	}

	void deregister_client(c_replication_event_manager_client *client)
	{
		match_assert(REPLICATION_EVENT_MANAGER_H, 132, client!=NULL);
		match_assert(REPLICATION_EVENT_MANAGER_H, 133, m_client==client);
		m_client = NULL;
	}

	void register_view(long view_index, c_replication_event_manager_view *view);
	void deregister_view(long view_index);
	c_replication_outgoing_event *new_outgoing_event();
	void delete_outgoing_event(c_replication_outgoing_event *outgoing_event);
	void send_event(unsigned long outgoing_mask, c_replication_outgoing_event *outgoing_event);
#ifdef DEBUG
	void validate() const;
#else
	void validate() const {}
#endif

private:
	c_replication_entity_manager *m_entity_manager;
	c_replication_event_manager_client *m_client;
	unsigned long m_view_mask;
	c_replication_event_manager_view *m_views[k_network_maximum_views_per_simulation];
	long m_outgoing_event_count;
	c_replication_outgoing_event *m_outgoing_event_list;

	c_replication_outgoing_event *get_first_outgoing_event()
	{
		return m_outgoing_event_list;
	}

	long read_incoming_event(long event_type, long const *entity_reference_indices, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet);
	void process_incoming_event(long event_type, long const *entity_reference_indices, long block_count, s_replication_allocation_block *blocks);
	void write_outgoing_event(long event_type, long payload_size, void const *payload_data, c_bitstream *stream);
	void calculate_requirements(c_replication_outgoing_event *event, void const *telemetry_data, real *priority, long *minimum_required_bits);
	void write_description_to_string(c_replication_outgoing_event *event, void const *telemetry_data, long buffer_length, char *buffer);
	void notify_outgoing_event_retired(long view_index, c_replication_outgoing_event *event, bool delivered);
};

#endif // __REPLICATION_EVENT_MANAGER_H__
