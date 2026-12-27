#ifndef __SIMULATION_ENTITY_DATABASE_H__
#define __SIMULATION_ENTITY_DATABASE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/replication/replication_entity_manager.h"

/* ---------- constants */

enum
{
	k_simulation_entity_database_maximum_entities = 1024,
	k_simulation_entity_maximum_event_reference_debug_types = 4,
	k_simulation_entity_maximum_creation_data_size = 128,
	k_simulation_entity_maximum_state_data_size = 1024
};

/* ---------- forward declarations */

class c_bitstream;
class c_replication_outgoing_event;
class c_simulation_type_collection;
class c_simulation_world;
struct s_replication_allocation_block;

/* ---------- types */

struct s_simulation_entity
{
	long entity_index;
	short entity_type;
	bool exists_in_gameworld;
	char event_reference_count;
	long object_index;
	unsigned long pending_update_mask;
	unsigned long pending_forced_update_mask;
	long creation_data_size;
	void *creation_data;
	long state_data_size;
	void *state_data;
#ifdef DEBUG
	long event_reference_debug_type_count;
	char event_reference_debug_types[k_simulation_entity_maximum_event_reference_debug_types];
#endif
};

class c_simulation_entity_database :
	public c_replication_entity_manager_client
{
public:
	c_simulation_entity_database()
	{
		m_initialized = false;
		m_world = NULL;
		m_entity_manager = NULL;
		m_type_collection = NULL;
	}

	~c_simulation_entity_database()
	{
	}

	void initialize(c_simulation_world *world, c_replication_entity_manager *entity_manager, c_simulation_type_collection *type_collection);
	void reset();
	void destroy();
	void process_pending_updates();
	char const *get_entity_type_name(long entity_type) const;
	s_simulation_entity const *entity_get(long entity_index) const;
	s_simulation_entity *entity_get(long entity_index);
	s_simulation_entity const *entity_try_and_get(long entity_index) const;
	s_simulation_entity *entity_try_and_get(long entity_index);
	bool entity_is_required_to_join(long entity_index) const;
	bool entity_is_local(long entity_index) const;
	long entity_create(long entity_type);
	bool entity_create_collection(long entity_count, long const *entity_types, long *out_entity_indices);
	void entity_capture_creation_data(long entity_index);
	void entity_delete(long entity_index);
	void entity_update(long entity_index, unsigned long update_mask, bool force_update);
	void rotate_entity_index(long *entity_index) const;
	void event_reference_add(long entity_index, c_replication_outgoing_event const *event);
	void event_reference_remove(long entity_index, c_replication_outgoing_event const *event);
	virtual bool write_creation_to_packet(long entity_index, unsigned long update_mask, void const *in_telemetry_data, c_bitstream *packet, long must_leave_space_bits, unsigned long *out_update_mask);
	virtual long read_creation_from_packet(long entity_index, long *out_entity_type, unsigned long *out_entity_initial_update_mask, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet);
	virtual void process_creation(long entity_index, long entity_type, unsigned long initial_update_mask, long block_count, s_replication_allocation_block *blocks);
	virtual void calculate_creation_requirements(long entity_index, unsigned long update_mask, void const *in_telemetry_data, real *priority, long *minimum_required_bits);
	virtual void write_creation_description_to_string(long entity_index, void const *in_telemetry_data, long buffer_length, char *buffer);
	virtual bool write_update_to_packet(long entity_index, unsigned long update_mask, void const *in_telemetry_data, c_bitstream *packet, long must_leave_space_bits, unsigned long *out_update_mask);
	virtual long read_update_from_packet(long entity_index, unsigned long *out_update_mask, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet);
	virtual void process_update(long entity_index, unsigned long update_mask, long block_count, s_replication_allocation_block *blocks);
	virtual void calculate_update_requirements(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *in_telemetry_data, real *priority, long *minimum_required_bits);
	virtual void write_update_description_to_string(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *in_telemetry_data, long buffer_length, char *buffer);
	virtual void calculate_deletion_requirements(long entity_index, void const *in_telemetry_data, real *priority);
	virtual void notify_mark_entity_for_deletion(long entity_index);
	virtual void notify_entity_collision(long old_entity_index, long entity_index, long entity_type, s_replication_allocation_block const *block);
	virtual void notify_delete_entity(long entity_index);
	virtual bool notify_promote_to_authority(long entity_index);
	virtual void rotate_entity_seeds();
	virtual unsigned long generate_current_entity_update_mask(long entity_index);
	void debug_render();

private:
	bool m_initialized;
	bool m_resetting;
	c_simulation_world *m_world;
	c_replication_entity_manager *m_entity_manager;
	c_simulation_type_collection *m_type_collection;
	s_simulation_entity m_entity_data[k_simulation_entity_database_maximum_entities];

	void entity_create_internal(long entity_index, long entity_type, long creation_data_size, void *creation_data, long state_data_size, void *state_data);
	void entity_delete_gameworld(long entity_index);
	void entity_delete_internal(long entity_index);
#ifdef DEBUG
	void entity_validate_creation_data(long entity_index) const;
	void entity_validate_state_data(long entity_index) const;
#else
	void entity_validate_creation_data(long entity_index) const {}
	void entity_validate_state_data(long entity_index) const {}
#endif
	bool entity_allocate_creation_data(long entity_type, long *out_creation_data_size, void **out_creation_data) const;
	bool entity_allocate_state_data(long entity_type, long *out_state_data_size, void **out_state_data) const;
};

#endif // __SIMULATION_ENTITY_DATABASE_H__
