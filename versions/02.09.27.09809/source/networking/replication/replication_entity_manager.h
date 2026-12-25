#ifndef __REPLICATION_ENTITY_MANAGER_H__
#define __REPLICATION_ENTITY_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/replication/replication_entity.h"

/* ---------- constants */

#define REPLICATION_ENTITY_MANAGER_H "..\\..\\source\\networking\\replication\\replication_entity_manager.h"

enum
{
	k_network_maximum_views_per_simulation = 15,
	k_replication_entity_manager_maximum_collection_size = 4
};

/* ---------- forward declarations */

class c_bitstream;
class c_replication_entity_manager_view;
struct s_replication_allocation_block;

/* ---------- types */

class c_replication_entity_manager_client
{
public:
	virtual bool write_creation_to_packet(long entity_index, unsigned long update_mask, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits, unsigned long *out_update_mask) = 0;
	virtual long read_creation_from_packet(long entity_index, long *entity_type, unsigned long *entity_initial_update_mask, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet) = 0;
	virtual void process_creation(long entity_index, long entity_type, unsigned long initial_update_mask, long block_count, s_replication_allocation_block *blocks) = 0;
	virtual void calculate_creation_requirements(long entity_index, unsigned long update_mask, void const *telemetry_data, real *priority, long *minimum_required_bits) = 0;
	virtual void write_creation_description_to_string(long entity_index, void const *telemetry_data, long buffer_length, char *buffer) = 0;
	virtual bool write_update_to_packet(long entity_index, unsigned long update_mask, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits, unsigned long *out_update_mask) = 0;
	virtual long read_update_from_packet(long entity_index, unsigned long *update_mask, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet) = 0;
	virtual void process_update(long entity_index, unsigned long update_mask, long block_count, s_replication_allocation_block *blocks) = 0;
	virtual void calculate_update_requirements(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *telemetry_data, real *priority, long *minimum_required_bits) = 0;
	virtual void write_update_description_to_string(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *telemetry_data, long buffer_length, char *buffer) = 0;
	virtual void calculate_deletion_requirements(long entity_index, void const *telemetry_data, real *priority) = 0;
	virtual void notify_mark_entity_for_deletion(long entity_index) = 0;
	virtual void notify_entity_collision(long old_entity_index, long entity_index, long entity_type, s_replication_allocation_block const *block) = 0;
	virtual void notify_delete_entity(long entity_index) = 0;
	virtual bool notify_promote_to_authority(long entity_index) = 0;
	virtual void rotate_entity_seeds() = 0;
	virtual unsigned long generate_current_entity_update_mask(long entity_index) = 0;
};

class c_replication_entity_manager
{
	friend class c_replication_entity_manager_view;

public:
	c_replication_entity_manager();
	~c_replication_entity_manager();
	void initialize();
	void reset();
	void destroy();
	void attach_client(c_replication_entity_manager_client *client);
	void detach_client(c_replication_entity_manager_client *client);
	long create_local_entity();
	bool create_local_entity_collection(long entity_count, long *out_entity_indices);
	void delete_local_entity(long entity_index);
	void delete_local_entity_collection(long entity_index);
	void set_entity_dirty(long entity_index, unsigned long update_mask);
	void register_view(long view_index, c_replication_entity_manager_view *view);
	void deregister_view(long view_index);
#ifdef DEBUG
	void validate() const;
#else
	void validate() const {}
#endif
	void make_all_local();
	byte rotate_seed(byte seed);
	long rotate_entity_index(long entity_index);

	bool is_entity_allocated(long entity_index) const
	{
		return try_and_get_entity(entity_index) != NULL;
	}

	bool is_entity_local(long entity_index) const
	{
		s_replication_entity_data *entity = get_entity(entity_index);
		return TEST_BIT(entity->flags, _replication_entity_local_flag);
	}

	bool is_entity_being_deleted(long entity_index) const
	{
		s_replication_entity_data *entity = get_entity(entity_index);
		return TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag);
	}

	bool is_entity_collection_master(long entity_index) const
	{
		s_replication_entity_data *entity = get_entity(entity_index);
		return TEST_BIT(entity->flags, _replication_entity_collection_master_flag);
	}

	bool is_entity_collection_slave(long entity_index) const
	{
		s_replication_entity_data *entity = get_entity(entity_index);
		return TEST_BIT(entity->flags, _replication_entity_collection_slave_flag);
	}

private:
	c_replication_entity_manager_client *m_client;
	c_replication_entity_manager_view *m_views[k_network_maximum_views_per_simulation];
	unsigned long m_view_mask;
	s_replication_entity_data m_entity_data[k_replication_entity_table_length];
	long m_entity_creation_start_position;

	s_replication_entity_data *get_entity(long entity_index) const
	{
		long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
		s_replication_entity_data *entity = const_cast<s_replication_entity_data *>(&m_entity_data[absolute_index]);
		match_assert(REPLICATION_ENTITY_MANAGER_H, 208, entity_index!=NONE);
		match_assert(REPLICATION_ENTITY_MANAGER_H, 209, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));
		match_assert(REPLICATION_ENTITY_MANAGER_H, 210, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
		match_assert(REPLICATION_ENTITY_MANAGER_H, 211, entity->seed==ENTITY_INDEX_TO_SEED(entity_index));
		return entity;
	}

	s_replication_entity_data *try_and_get_entity(long entity_index) const
	{
		long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
		s_replication_entity_data *result = NULL;
		if (absolute_index >= 0 && absolute_index < NUMBEROF(m_entity_data))
		{
			s_replication_entity_data *test_entity = const_cast<s_replication_entity_data *>(&m_entity_data[absolute_index]);
			if (TEST_BIT(test_entity->flags, _replication_entity_allocated_flag) && test_entity->seed == ENTITY_INDEX_TO_SEED(entity_index))
			{
				result = test_entity;
			}
		}
		return result;
	}

	void notify_entity_collision(long old_entity_index, long entity_index, long entity_type, s_replication_allocation_block const *block);
	void notify_delete_remote_entity(long entity_index);
	void notify_delete_remote_entity_collection(long entity_count, long const *entity_indices);
	void calculate_creation_requirements(long entity_index, unsigned long update_mask, void const *telemetry_data, real *priority, long *minimum_required_bits);
	void write_creation_description_to_string(long entity_index, void const *telemetry_data, long buffer_length, char *buffer);
	bool write_creation_to_packet(long entity_index, unsigned long update_mask, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits, unsigned long *out_update_mask);
	void process_creation(long entity_index, long entity_type, unsigned long initial_update_mask, long block_count, s_replication_allocation_block *blocks);
	void process_bulk_creation(long entity_count, long const *entity_indices, long const *entity_types, unsigned long const *entity_initial_update_masks, long block_count, s_replication_allocation_block *blocks);
	long read_creation_from_packet(long entity_index, long *entity_type, unsigned long *entity_initial_update_mask, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet);
	void calculate_update_requirements(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *telemetry_data, real *priority, long *minimum_required_bits);
	void write_update_description_to_string(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *telemetry_data, long buffer_length, char *buffer);
	bool write_update_to_packet(long entity_index, unsigned long update_mask, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits, unsigned long *out_update_mask);
	long read_update_from_packet(long entity_index, unsigned long *update_mask, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet);
	void process_update(long entity_index, unsigned long update_mask, long block_count, s_replication_allocation_block *blocks);
	void calculate_deletion_requirements(long entity_index, void const *telemetry_data, real *priority);
	void acknowledge_entity_deletion(long view_index, long entity_index);
	long preallocate_entity();
	void unpreallocate_entity(long absolute_index);
	long create_local_entity_internal(long absolute_index);
	void create_remote_entity_internal(long entity_index);
	void delete_entity_internal(long entity_index);
	long build_entity_collection_indices(long master_entity_index, long *out_entity_indices) const;
	long build_entity_collection_indices_from_slave(long slave_entity_index, long *out_entity_indices) const;
};

#endif // __REPLICATION_ENTITY_MANAGER_H__
