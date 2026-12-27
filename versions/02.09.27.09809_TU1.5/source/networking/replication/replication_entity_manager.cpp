/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_event.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_entity_manager_view.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\replication\\replication_entity_manager.cpp"

enum
{
	k_entity_description_buffer_length = 256,
};

typedef char t_replication_entity_data_layout[sizeof(s_replication_entity_data) == 8 ? 1 : -1];

/* ---------- public code */

c_replication_entity_manager::c_replication_entity_manager()
{
}

c_replication_entity_manager::~c_replication_entity_manager()
{
}

void c_replication_entity_manager::initialize()
{
	m_client = NULL;
	m_view_mask = 0;
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		m_views[view_index] = NULL;
	}
	reset();
}

void c_replication_entity_manager::reset()
{
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		if (m_views[view_index] != NULL)
		{
			m_views[view_index]->reset();
		}
	}
	csmemset(m_entity_data, 0, sizeof(m_entity_data));
	m_entity_creation_start_position = 0;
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

long c_replication_entity_manager::create_local_entity()
{
	long new_entity_index = NONE;
	match_assert(THIS_FILE, 113, m_client!=NULL);
	long new_absolute_index = preallocate_entity();
	if (new_absolute_index != NONE)
	{
		new_entity_index = create_local_entity_internal(new_absolute_index);
		NETWORK_EVENT(_network_event_level_status, ("replication:entity: local entity created %lx", new_entity_index));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("replication:entity: unable to create local entity, table is full"));
	}
	return new_entity_index;
}

bool c_replication_entity_manager::create_local_entity_collection(long entity_count, long *out_entity_indices)
{
	bool success = true;
	long absolute_indices[k_replication_entity_manager_maximum_collection_size];
	long entity_num;

	match_assert(THIS_FILE, 142, entity_count>=2 && entity_count<=k_replication_entity_manager_maximum_collection_size);
	match_assert(THIS_FILE, 143, out_entity_indices);

	for (entity_num = 0; entity_num < entity_count; entity_num++)
	{
		absolute_indices[entity_num] = preallocate_entity();
		if (absolute_indices[entity_num] == NONE)
		{
			success = false;
			break;
		}
	}

	if (success)
	{
		for (entity_num = entity_count - 1; entity_num >= 0; entity_num--)
		{
			out_entity_indices[entity_num] = create_local_entity_internal(absolute_indices[entity_num]);
			s_replication_entity_data *entity = get_entity(out_entity_indices[entity_num]);
			if (entity_num == 0)
			{
				SET_FLAG(entity->flags, _replication_entity_collection_master_flag, true);
			}
			else
			{
				SET_FLAG(entity->flags, _replication_entity_collection_slave_flag, true);
			}
			entity->collection_next_entity_index = (entity_num + 1 < entity_count) ? out_entity_indices[entity_num + 1] : NONE;
		}

		{
			char description[k_entity_description_buffer_length];
			csnzprintf(description, sizeof(description), "count %d:", entity_count);
			for (entity_num = 0; entity_num < entity_count; entity_num++)
			{
				csnzappendf(description, sizeof(description), " %lx", out_entity_indices[entity_num]);
			}

			NETWORK_EVENT(_network_event_level_status, ("replication:entity: local entity collection created (%s)", description));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("replication:entity: unable to create local entity collection count [%d], table is full", entity_count));
	}

	return success;
}

void c_replication_entity_manager::delete_local_entity(long entity_index)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 208, TEST_BIT(entity->flags, _replication_entity_local_flag));
	match_assert(THIS_FILE, 209, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	match_assert(THIS_FILE, 210, !TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
	match_assert(THIS_FILE, 211, !TEST_BIT(entity->flags, _replication_entity_collection_master_flag));
	match_assert(THIS_FILE, 212, !TEST_BIT(entity->flags, _replication_entity_collection_slave_flag));
	match_assert(THIS_FILE, 213, entity->deletion_mask==0);
	SET_FLAG(entity->flags, _replication_entity_marked_for_deletion_flag, true);
	NETWORK_EVENT(_network_event_level_status, ("replication:entity: local entity marked for deletion %lx", entity_index));
	match_assert(THIS_FILE, 219, m_client);
	m_client->notify_mark_entity_for_deletion(entity_index);
	if (m_view_mask != 0)
	{
		for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
		{
			if (TEST_BIT(m_view_mask, view_index))
			{
				match_assert(THIS_FILE, 230, m_views[view_index]!=NULL);
				m_views[view_index]->mark_entity_for_deletion(entity_index);
			}
		}
	}
	if (entity->deletion_mask == 0)
	{
		delete_entity_internal(entity_index);
	}
}

void c_replication_entity_manager::delete_local_entity_collection(long entity_index)
{
	s_replication_entity_data *master_entity = get_entity(entity_index);
	long entity_indices[k_replication_entity_manager_maximum_collection_size];
	long entity_count = build_entity_collection_indices(entity_index, entity_indices);
	long entity_num;

	for (entity_num = entity_count - 1; entity_num >= 0; entity_num--)
	{
		s_replication_entity_data *entity = get_entity(entity_indices[entity_num]);
		match_assert(THIS_FILE, 264, entity->deletion_mask==0);
		match_assert(THIS_FILE, 265, !TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
		SET_FLAG(entity->flags, _replication_entity_marked_for_deletion_flag, true);
		m_client->notify_mark_entity_for_deletion(entity_indices[entity_num]);
	}

	{
		char description[k_entity_description_buffer_length];
		csnzprintf(description, sizeof(description), "count %d:", entity_count);
		for (entity_num = 0; entity_num < entity_count; entity_num++)
		{
			csnzappendf(description, sizeof(description), " %lx", entity_indices[entity_num]);
		}

		NETWORK_EVENT(_network_event_level_status, ("replication:entity: local entity collection marked for deletion (%s)", description));
	}

	if (m_view_mask != 0)
	{
		for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
		{
			if (TEST_BIT(m_view_mask, view_index))
			{
				match_assert(THIS_FILE, 294, m_views[view_index]!=NULL);
				for (entity_num = entity_count - 1; entity_num >= 0; entity_num--)
				{
					m_views[view_index]->mark_entity_for_deletion(entity_indices[entity_num]);
				}
			}
		}
	}

	for (entity_num = entity_count - 1; entity_num > 0; entity_num--)
	{
		s_replication_entity_data *entity = get_entity(entity_indices[entity_num]);
		match_assert(THIS_FILE, 310, entity->deletion_mask==master_entity->deletion_mask);
	}

	if (master_entity->deletion_mask == 0)
	{
		for (entity_num = entity_count - 1; entity_num >= 0; entity_num--)
		{
			delete_entity_internal(entity_indices[entity_num]);
		}
	}
}

void c_replication_entity_manager::set_entity_dirty(long entity_index, unsigned long update_mask)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 427, update_mask!=0);
	match_assert(THIS_FILE, 428, TEST_BIT(entity->flags, _replication_entity_local_flag));
	match_assert(THIS_FILE, 429, !TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		if (m_views[view_index] != NULL)
		{
			m_views[view_index]->set_entity_dirty(entity_index, update_mask);
		}
	}
}

void c_replication_entity_manager::register_view(long view_index, c_replication_entity_manager_view *view)
{
	match_assert(THIS_FILE, 447, m_client!=NULL);
	match_assert(THIS_FILE, 448, view_index>=0 && view_index<k_network_maximum_views_per_simulation);
	match_assert(THIS_FILE, 449, m_views[view_index]==NULL);
	m_views[view_index] = view;
	m_view_mask |= FLAG(view_index);
	for (long absolute_index = 0; absolute_index < k_replication_entity_table_length; absolute_index++)
	{
		if (TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_allocated_flag)
			&& TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_local_flag)
			&& !TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_marked_for_deletion_flag))
		{
			long entity_index = absolute_index | (m_entity_data[absolute_index].seed << 28);
			m_views[view_index]->create_entity(entity_index);
			unsigned long initial_update_mask = m_client->generate_current_entity_update_mask(entity_index);
			if (initial_update_mask != 0)
			{
				m_views[view_index]->set_entity_dirty(entity_index, initial_update_mask);
			}
		}
	}
}

void c_replication_entity_manager::deregister_view(long view_index)
{
	match_assert(THIS_FILE, 484, view_index>=0 && view_index<k_network_maximum_views_per_simulation);
	match_assert(THIS_FILE, 485, m_views[view_index]!=NULL);
	m_views[view_index]->reset();
	for (long absolute_index = 0; absolute_index < k_replication_entity_table_length; absolute_index++)
	{
		if (TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_allocated_flag)
			&& TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_marked_for_deletion_flag))
		{
			long entity_index = absolute_index | (m_entity_data[absolute_index].seed << 28);
			s_replication_entity_data *entity = get_entity(entity_index);
			match_assert(THIS_FILE, 500, !TEST_BIT(entity->deletion_mask, view_index));
		}
	}
	m_views[view_index] = NULL;
	m_view_mask &= ~FLAG(view_index);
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

void c_replication_entity_manager::make_all_local()
{
	match_assert(THIS_FILE, 779, m_view_mask==0);
	match_assert(THIS_FILE, 780, m_client!=NULL);

	for (long absolute_entity_index = 0; absolute_entity_index < k_replication_entity_table_length; absolute_entity_index++)
	{
		s_replication_entity_data *entity = &m_entity_data[absolute_entity_index];
		if (TEST_BIT(entity->flags, _replication_entity_allocated_flag)
			&& !TEST_BIT(entity->flags, _replication_entity_local_flag))
		{
			if (TEST_BIT(entity->flags, _replication_entity_collection_master_flag))
			{
				long master_entity_index = absolute_entity_index | (entity->seed << 28);
				long entity_indices[k_replication_entity_manager_maximum_collection_size];
				long entity_count = build_entity_collection_indices(master_entity_index, entity_indices);
				bool promotion_ok = true;

				for (long i = 0; i < entity_count; i++)
				{
					long collection_absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_indices[i]);
					s_replication_entity_data *collection_entity = &m_entity_data[collection_absolute_index];
					SET_FLAG(collection_entity->flags, _replication_entity_local_flag, true);
					if (m_client->notify_promote_to_authority(entity_indices[i]))
					{
						NETWORK_EVENT(_network_event_level_status, ("replication:entity:local entity promoted collection(%d/%d) 0x%08x", i, entity_count, entity_indices[i]));
					}
					else
					{
						NETWORK_EVENT(_network_event_level_status, ("replication:entity:local entity failed to promote collection(%d/%d) 0x%08x", i, entity_count, entity_indices[i]));
						promotion_ok = false;
						break;
					}
				}

				if (!promotion_ok)
				{
					NETWORK_EVENT(_network_event_level_status, ("replication:entity:local entity promotion denied for collection(%d) 0x%08x, deleting", entity_count, master_entity_index));
					delete_local_entity_collection(master_entity_index);
				}
			}
			else if (TEST_BIT(entity->flags, _replication_entity_collection_slave_flag))
			{
			}
			else
			{
				long entity_index = absolute_entity_index | (entity->seed << 28);
				SET_FLAG(entity->flags, _replication_entity_local_flag, true);
				if (m_client->notify_promote_to_authority(entity_index))
				{
					NETWORK_EVENT(_network_event_level_status, ("replication:entity:local entity promoted 0x%08x", entity_index));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_status, ("replication:entity:local entity promotion denied for 0x%08x", entity_index));
					delete_local_entity(entity_index);
				}
			}
		}
	}

	for (long absolute_entity_index = 0; absolute_entity_index < k_replication_entity_table_length; absolute_entity_index++)
	{
		s_replication_entity_data *entity = &m_entity_data[absolute_entity_index];
		if (TEST_BIT(entity->flags, _replication_entity_allocated_flag))
		{
			match_assert(THIS_FILE, 870, TEST_BIT(entity->flags, _replication_entity_local_flag));
			entity->seed = rotate_seed(entity->seed);
			if (entity->collection_next_entity_index != NONE)
			{
				entity->collection_next_entity_index = rotate_entity_index(entity->collection_next_entity_index);
			}
		}
	}

	m_client->rotate_entity_seeds();
}

byte c_replication_entity_manager::rotate_seed(byte seed)
{
	match_assert(THIS_FILE, 891, seed>=0 && seed<1<<k_replication_entity_seed_bits);
	return (seed + 1) % (1 << k_replication_entity_seed_bits);
}

long c_replication_entity_manager::rotate_entity_index(long entity_index)
{
	byte new_seed;
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	long new_entity_index;
	byte seed = static_cast<byte>(ENTITY_INDEX_TO_SEED(entity_index));
	match_assert(THIS_FILE, 904, entity_index!=NONE);
	match_assert(THIS_FILE, 905, absolute_index>=0 && absolute_index<k_replication_entity_table_length);
	new_seed = rotate_seed(seed);
	new_entity_index = absolute_index | (new_seed << 28);
	return new_entity_index;
}

void c_replication_entity_manager::notify_entity_collision(long old_entity_index, long entity_index, long entity_type, s_replication_allocation_block const *block)
{
	match_assert(THIS_FILE, 338, m_client!=NULL);
	m_client->notify_entity_collision(old_entity_index, entity_index, entity_type, block);
}

void c_replication_entity_manager::notify_delete_remote_entity(long entity_index)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 350, m_client!=NULL);
	match_assert(THIS_FILE, 351, !TEST_BIT(entity->flags, _replication_entity_local_flag));
	match_assert(THIS_FILE, 352, !TEST_BIT(entity->flags, _replication_entity_collection_master_flag));
	match_assert(THIS_FILE, 353, !TEST_BIT(entity->flags, _replication_entity_collection_slave_flag));
	NETWORK_EVENT(_network_event_level_status, ("replication:entity: remote entity deleted %lx", entity_index));
	SET_FLAG(entity->flags, _replication_entity_marked_for_deletion_flag, true);
	entity->deletion_mask = 0;
	m_client->notify_mark_entity_for_deletion(entity_index);
	delete_entity_internal(entity_index);
}

void c_replication_entity_manager::notify_delete_remote_entity_collection(long entity_count, long const *entity_indices)
{
	match_assert(THIS_FILE, 376, m_client!=NULL);
	match_assert(THIS_FILE, 377, entity_count>=2 && entity_count<=k_replication_entity_manager_maximum_collection_size);
	match_assert(THIS_FILE, 378, entity_indices);

	long entity_num;
	for (entity_num = 0; entity_num < entity_count; entity_num++)
	{
		s_replication_entity_data *entity = get_entity(entity_indices[entity_num]);
		match_assert(THIS_FILE, 386, !TEST_BIT(entity->flags, _replication_entity_local_flag));
		if (entity_num == 0)
		{
			match_assert(THIS_FILE, 389, TEST_BIT(entity->flags, _replication_entity_collection_master_flag));
		}
		else
		{
			match_assert(THIS_FILE, 393, TEST_BIT(entity->flags, _replication_entity_collection_slave_flag));
		}
		if (entity_num + 1 < entity_count)
		{
			match_assert(THIS_FILE, 397, entity->collection_next_entity_index==entity_indices[entity_num+1]);
		}
	}

	for (entity_num = entity_count - 1; entity_num >= 0; entity_num--)
	{
		s_replication_entity_data *entity = get_entity(entity_indices[entity_num]);
		SET_FLAG(entity->flags, _replication_entity_collection_master_flag, false);
		SET_FLAG(entity->flags, _replication_entity_collection_slave_flag, false);
		entity->collection_next_entity_index = NONE;
	}

	for (entity_num = entity_count - 1; entity_num >= 0; entity_num--)
	{
		notify_delete_remote_entity(entity_indices[entity_num]);
	}
}

void c_replication_entity_manager::calculate_creation_requirements(long entity_index, unsigned long update_mask, void const *telemetry_data, real *priority, long *minimum_required_bits)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 522, m_client!=NULL);
	match_assert(THIS_FILE, 523, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	m_client->calculate_creation_requirements(entity_index, update_mask, telemetry_data, priority, minimum_required_bits);
}

void c_replication_entity_manager::write_creation_description_to_string(long entity_index, void const *telemetry_data, long buffer_length, char *buffer)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 537, m_client!=NULL);
	match_assert(THIS_FILE, 538, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	m_client->write_creation_description_to_string(entity_index, telemetry_data, buffer_length, buffer);
}

bool c_replication_entity_manager::write_creation_to_packet(long entity_index, unsigned long update_mask, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits, unsigned long *out_update_mask)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 554, m_client!=NULL);
	match_assert(THIS_FILE, 555, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	return m_client->write_creation_to_packet(entity_index, update_mask, telemetry_data, packet, must_leave_space_bits, out_update_mask);
}

void c_replication_entity_manager::process_creation(long entity_index, long entity_type, unsigned long initial_update_mask, long block_count, s_replication_allocation_block *blocks)
{
	create_remote_entity_internal(entity_index);
	NETWORK_EVENT(_network_event_level_status, ("replication:entity: remote entity creation %lx type %d", entity_index, entity_type));
	match_assert(THIS_FILE, 570, m_client!=NULL);
	m_client->process_creation(entity_index, entity_type, initial_update_mask, block_count, blocks);
}

void c_replication_entity_manager::process_bulk_creation(long entity_count, long const *entity_indices, long const *entity_types, unsigned long const *entity_initial_update_masks, long block_count, s_replication_allocation_block *blocks)
{
	long entity_num;

	match_assert(THIS_FILE, 586, entity_count>=2 && entity_count<=k_replication_entity_manager_maximum_collection_size);
	match_assert(THIS_FILE, 587, entity_types);
	match_assert(THIS_FILE, 588, entity_indices);
	match_assert(THIS_FILE, 589, entity_initial_update_masks);
	match_assert(THIS_FILE, 593, block_count==2*entity_count);
	match_assert(THIS_FILE, 594, blocks);

	for (entity_num = 0; entity_num < entity_count; entity_num++)
	{
		create_remote_entity_internal(entity_indices[entity_num]);
		s_replication_entity_data *entity = get_entity(entity_indices[entity_num]);
		if (entity_num == 0)
		{
			SET_FLAG(entity->flags, _replication_entity_collection_master_flag, true);
		}
		else
		{
			SET_FLAG(entity->flags, _replication_entity_collection_slave_flag, true);
		}
		entity->collection_next_entity_index = (entity_num + 1 < entity_count) ? entity_indices[entity_num + 1] : NONE;
	}

	{
		char description[k_entity_description_buffer_length];
		csnzprintf(description, sizeof(description), "count %d:", entity_count);
		for (entity_num = 0; entity_num < entity_count; entity_num++)
		{
			csnzappendf(description, sizeof(description), " %lx", entity_indices[entity_num]);
		}

		NETWORK_EVENT(_network_event_level_status, ("replication:entity: remote entity collection created (%s)", description));
	}

	match_assert(THIS_FILE, 632, m_client!=NULL);
	for (entity_num = 0; entity_num < entity_count; entity_num++)
	{
		m_client->process_creation(entity_indices[entity_num], entity_types[entity_num], entity_initial_update_masks[entity_num], 2, &blocks[2 * entity_num]);
	}
}

long c_replication_entity_manager::read_creation_from_packet(long entity_index, long *entity_type, unsigned long *entity_initial_update_mask, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet)
{
	match_assert(THIS_FILE, 650, m_client!=NULL);
	return m_client->read_creation_from_packet(entity_index, entity_type, entity_initial_update_mask, maximum_block_count, block_count, blocks, packet);
}

void c_replication_entity_manager::calculate_update_requirements(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *telemetry_data, real *priority, long *minimum_required_bits)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 665, m_client!=NULL);
	match_assert(THIS_FILE, 666, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	m_client->calculate_update_requirements(entity_index, update_mask, update_timestamp, telemetry_data, priority, minimum_required_bits);
}

void c_replication_entity_manager::write_update_description_to_string(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *telemetry_data, long buffer_length, char *buffer)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 683, m_client!=NULL);
	match_assert(THIS_FILE, 684, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	m_client->write_update_description_to_string(entity_index, update_mask, update_timestamp, telemetry_data, buffer_length, buffer);
}

bool c_replication_entity_manager::write_update_to_packet(long entity_index, unsigned long update_mask, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits, unsigned long *out_update_mask)
{
	match_assert(THIS_FILE, 699, m_client!=NULL);
	return m_client->write_update_to_packet(entity_index, update_mask, telemetry_data, packet, must_leave_space_bits, out_update_mask);
}

long c_replication_entity_manager::read_update_from_packet(long entity_index, unsigned long *update_mask, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet)
{
	match_assert(THIS_FILE, 711, m_client!=NULL);
	return m_client->read_update_from_packet(entity_index, update_mask, maximum_block_count, block_count, blocks, packet);
}

void c_replication_entity_manager::process_update(long entity_index, unsigned long update_mask, long block_count, s_replication_allocation_block *blocks)
{
	match_assert(THIS_FILE, 721, m_client!=NULL);
	m_client->process_update(entity_index, update_mask, block_count, blocks);
}

void c_replication_entity_manager::calculate_deletion_requirements(long entity_index, void const *telemetry_data, real *priority)
{
	match_assert(THIS_FILE, 732, m_client!=NULL);
	m_client->calculate_deletion_requirements(entity_index, telemetry_data, priority);
}

void c_replication_entity_manager::acknowledge_entity_deletion(long view_index, long entity_index)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 758, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	match_assert(THIS_FILE, 759, TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
	match_assert(THIS_FILE, 760, TEST_BIT(entity->flags, _replication_entity_local_flag));
	match_assert(THIS_FILE, 763, !TEST_BIT(entity->deletion_mask, view_index));
	if (entity->deletion_mask == 0)
	{
		NETWORK_EVENT(_network_event_level_status, ("replication:entity:local entity deleted %lx after view %d acknowledge", entity_index, view_index));
		delete_entity_internal(entity_index);
	}
}

long c_replication_entity_manager::preallocate_entity()
{
	long new_entity_index = NONE;
	for (long entity_index = m_entity_creation_start_position; entity_index < k_replication_entity_table_length; entity_index++)
	{
		if (!TEST_BIT(m_entity_data[entity_index].flags, _replication_entity_allocated_flag))
		{
			new_entity_index = entity_index;
			break;
		}
	}
	if (new_entity_index == NONE)
	{
		for (long entity_index = 0; entity_index < m_entity_creation_start_position; entity_index++)
		{
			if (!TEST_BIT(m_entity_data[entity_index].flags, _replication_entity_allocated_flag))
			{
				new_entity_index = entity_index;
				break;
			}
		}
	}
	if (new_entity_index != NONE)
	{
		m_entity_data[new_entity_index].flags = FLAG(_replication_entity_allocated_flag);
		m_entity_creation_start_position = (new_entity_index + 1) % k_replication_entity_table_length;
	}
	return new_entity_index;
}

void c_replication_entity_manager::unpreallocate_entity(long absolute_index)
{
	match_assert(THIS_FILE, 959, m_entity_data[absolute_index].flags==FLAG(_replication_entity_allocated_flag));
	m_entity_data[absolute_index].flags = 0;
}

long c_replication_entity_manager::create_local_entity_internal(long absolute_index)
{
	s_replication_entity_data *entity = &m_entity_data[absolute_index];
	match_assert(THIS_FILE, 973, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));
	match_assert(THIS_FILE, 974, m_entity_data[absolute_index].flags==FLAG(_replication_entity_allocated_flag));
	SET_FLAG(entity->flags, _replication_entity_local_flag, true);
	entity->collection_next_entity_index = NONE;
	entity->seed = (entity->seed + 1) % (1 << k_replication_entity_seed_bits);
	long entity_index = absolute_index | (entity->seed << 28);
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		if (m_views[view_index] != NULL)
		{
			m_views[view_index]->create_entity(entity_index);
		}
	}
	return entity_index;
}

void c_replication_entity_manager::create_remote_entity_internal(long entity_index)
{
	long absolute_entity_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	s_replication_entity_data *entity = &m_entity_data[absolute_entity_index];
	match_assert(THIS_FILE, 1008, try_and_get_entity(entity_index)==NULL);
	match_assert(THIS_FILE, 1009, !TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	entity->flags = FLAG(_replication_entity_allocated_flag);
	entity->seed = static_cast<byte>(ENTITY_INDEX_TO_SEED(entity_index));
	entity->deletion_mask = 0;
}

void c_replication_entity_manager::delete_entity_internal(long entity_index)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 1024, m_client!=NULL);
	match_assert(THIS_FILE, 1025, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	match_assert(THIS_FILE, 1026, TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
	match_assert(THIS_FILE, 1027, entity->deletion_mask==0);
	m_client->notify_delete_entity(entity_index);
	SET_FLAG(entity->flags, _replication_entity_allocated_flag, false);
	NETWORK_EVENT(_network_event_level_status, ("replication:entity: entity deleted %lx", entity_index));
}

long c_replication_entity_manager::build_entity_collection_indices(long master_entity_index, long *out_entity_indices) const
{
	long current_entity_index = master_entity_index;
	long entity_count = 0;
	match_assert(THIS_FILE, 1051, out_entity_indices);
	while (current_entity_index != NONE)
	{
		s_replication_entity_data *entity = get_entity(current_entity_index);
		match_assert(THIS_FILE, 1057, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
		if (entity_count == 0)
		{
			match_assert(THIS_FILE, 1060, TEST_BIT(entity->flags, _replication_entity_collection_master_flag));
		}
		else
		{
			match_assert(THIS_FILE, 1064, TEST_BIT(entity->flags, _replication_entity_collection_slave_flag));
		}
		match_assert(THIS_FILE, 1068, entity_count<k_replication_entity_manager_maximum_collection_size);
		out_entity_indices[entity_count] = current_entity_index;
		entity_count++;
		current_entity_index = entity->collection_next_entity_index;
	}
	match_assert(THIS_FILE, 1075, entity_count>1);
	return entity_count;
}

long c_replication_entity_manager::build_entity_collection_indices_from_slave(long slave_entity_index, long *out_entity_indices) const
{
	long entity_count = 0;
	{
		s_replication_entity_data *entity = get_entity(slave_entity_index);
		match_assert(THIS_FILE, 1092, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
		match_assert(THIS_FILE, 1093, TEST_BIT(entity->flags, _replication_entity_collection_slave_flag));
	}
	for (long absolute_index = 0; absolute_index < k_replication_entity_table_length; absolute_index++)
	{
		if (TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_allocated_flag)
			&& TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_collection_master_flag))
		{
			long master_entity_index = absolute_index | (m_entity_data[absolute_index].seed << 28);
			bool found = false;
			long collection_entity_count = build_entity_collection_indices(master_entity_index, out_entity_indices);
			long entity_num;
			for (entity_num = 0; entity_num < collection_entity_count; entity_num++)
			{
				if (out_entity_indices[entity_num] == slave_entity_index)
				{
					found = true;
					break;
				}
			}
			if (found)
			{
				entity_count = collection_entity_count;
				break;
			}
		}
	}
	match_assert(THIS_FILE, 1134, entity_count>0);
	return entity_count;
}
