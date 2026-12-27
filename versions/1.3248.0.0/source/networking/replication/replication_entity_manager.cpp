#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_entity_manager_view.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\replication\\replication_entity_manager.cpp"

enum
{
	k_entity_description_buffer_length = 256,
};

/* ---------- public code */

c_replication_entity_manager::c_replication_entity_manager()
{
}

void c_replication_entity_manager::destroy()
{
	match_assert(THIS_FILE, 74, m_view_mask==0);
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		match_assert(THIS_FILE, 77, m_views[view_index]==NULL);
	}
}

void c_replication_entity_manager::attach_client(c_replication_entity_manager_client *client)
{
	match_assert(THIS_FILE, 87, client);
	match_assert(THIS_FILE, 88, m_client==NULL);
	match_assert(THIS_FILE, 89, m_view_mask==0);
	m_client = client;
}

void c_replication_entity_manager::detach_client(c_replication_entity_manager_client *client)
{
	match_assert(THIS_FILE, 100, client==m_client);
	m_client = NULL;
}

void c_replication_entity_manager::notify_entity_collision(long old_entity_index, long entity_index, long entity_type, s_replication_allocation_block const *block)
{
	match_assert(THIS_FILE, 185, m_client!=NULL);
	m_client->notify_entity_collision(old_entity_index, entity_index, entity_type, block);
}

void c_replication_entity_manager::set_entity_dirty(long entity_index, unsigned long update_mask)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 223, update_mask!=0);
	match_assert(THIS_FILE, 224, TEST_BIT(entity->flags, _replication_entity_local_flag));
	match_assert(THIS_FILE, 225, !TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		if (m_views[view_index] != NULL)
		{
			m_views[view_index]->set_entity_dirty(entity_index, update_mask);
		}
	}
}

void c_replication_entity_manager::calculate_creation_requirements(long entity_index, unsigned long update_mask, void const *telemetry_data, real *priority, long *minimum_required_bits)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 320, m_client!=NULL);
	match_assert(THIS_FILE, 321, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	m_client->calculate_creation_requirements(entity_index, update_mask, telemetry_data, priority, minimum_required_bits);
}

void c_replication_entity_manager::write_creation_description_to_string(long entity_index, void const *telemetry_data, long buffer_length, char *buffer)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 337, m_client!=NULL);
	match_assert(THIS_FILE, 338, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	m_client->write_creation_description_to_string(entity_index, telemetry_data, buffer_length, buffer);
}

bool c_replication_entity_manager::write_creation_to_packet(long entity_index, unsigned long update_mask, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits, unsigned long *out_update_mask)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 356, m_client!=NULL);
	match_assert(THIS_FILE, 357, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	return m_client->write_creation_to_packet(entity_index, update_mask, telemetry_data, packet, must_leave_space_bits, out_update_mask);
}

long c_replication_entity_manager::read_creation_from_packet(long entity_index, long *entity_type, unsigned long *entity_initial_update_mask, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet)
{
	match_assert(THIS_FILE, 387, m_client!=NULL);
	return m_client->read_creation_from_packet(entity_index, entity_type, entity_initial_update_mask, maximum_block_count, block_count, blocks, packet);
}

void c_replication_entity_manager::calculate_update_requirements(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *telemetry_data, real *priority, long *minimum_required_bits)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 404, m_client!=NULL);
	match_assert(THIS_FILE, 405, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	m_client->calculate_update_requirements(entity_index, update_mask, update_timestamp, telemetry_data, priority, minimum_required_bits);
}

void c_replication_entity_manager::write_update_description_to_string(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *telemetry_data, long buffer_length, char *buffer)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 424, m_client!=NULL);
	match_assert(THIS_FILE, 425, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	m_client->write_update_description_to_string(entity_index, update_mask, update_timestamp, telemetry_data, buffer_length, buffer);
}

bool c_replication_entity_manager::write_update_to_packet(long entity_index, unsigned long update_mask, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits, unsigned long *out_update_mask)
{
	match_assert(THIS_FILE, 440, m_client!=NULL);
	return m_client->write_update_to_packet(entity_index, update_mask, telemetry_data, packet, must_leave_space_bits, out_update_mask);
}

long c_replication_entity_manager::read_update_from_packet(long entity_index, unsigned long *update_mask, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet)
{
	match_assert(THIS_FILE, 452, m_client!=NULL);
	return m_client->read_update_from_packet(entity_index, update_mask, maximum_block_count, block_count, blocks, packet);
}

void c_replication_entity_manager::process_update(long entity_index, unsigned long update_mask, long block_count, s_replication_allocation_block *blocks)
{
	match_assert(THIS_FILE, 462, m_client!=NULL);
	m_client->process_update(entity_index, update_mask, block_count, blocks);
}

void c_replication_entity_manager::calculate_deletion_requirements(long entity_index, void const *telemetry_data, real *priority)
{
	match_assert(THIS_FILE, 473, m_client!=NULL);
	m_client->calculate_deletion_requirements(entity_index, telemetry_data, priority);
}

#ifdef DEBUG
void c_replication_entity_manager::validate() const
{
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		if (m_views[view_index] != NULL)
		{
			m_views[view_index]->validate();
		}
	}
}
#endif

void c_replication_entity_manager::acknowledge_entity_deletion(long view_index, long entity_index)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 499, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	match_assert(THIS_FILE, 500, TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
	match_assert(THIS_FILE, 501, TEST_BIT(entity->flags, _replication_entity_local_flag));
	match_assert(THIS_FILE, 504, !TEST_BIT(entity->deletion_mask, view_index));
	if (entity->deletion_mask == 0)
	{
		NETWORK_EVENT(_network_event_level_status, ("replication:entity:local entity deleted %lx after view %d acknowledge", entity_index, view_index));
		delete_entity_internal(entity_index);
	}
}

byte c_replication_entity_manager::rotate_seed(byte seed)
{
	match_assert(THIS_FILE, 568, seed>=0 && seed<1<<k_replication_entity_seed_bits);
	return (seed + 1) % (1 << k_replication_entity_seed_bits);
}

long c_replication_entity_manager::rotate_entity_index(long entity_index)
{
	byte new_seed;
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	long new_entity_index;
	byte seed = static_cast<byte>(ENTITY_INDEX_TO_SEED(entity_index));
	match_assert(THIS_FILE, 581, entity_index!=NONE);
	match_assert(THIS_FILE, 917, absolute_index>=0 && absolute_index<k_replication_entity_table_length);
	new_seed = rotate_seed(seed);
	new_entity_index = absolute_index | (new_seed << 28);
	return new_entity_index;
}

void c_replication_entity_manager::delete_entity_internal(long entity_index)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 700, m_client!=NULL);
	match_assert(THIS_FILE, 701, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	match_assert(THIS_FILE, 702, TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
	match_assert(THIS_FILE, 703, entity->deletion_mask==0);
	m_client->notify_delete_entity(entity_index);
	SET_FLAG(entity->flags, _replication_entity_allocated_flag, false);
	NETWORK_EVENT(_network_event_level_status, ("replication:entity: entity deleted %lx", entity_index));
}
