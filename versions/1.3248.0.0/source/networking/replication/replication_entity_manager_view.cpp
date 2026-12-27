#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_scheduler.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\replication\\replication_entity_manager_view.cpp"

enum
{
	k_entity_description_buffer_length = 1024,
	k_network_heap_description_buffer_length = 1024,
	k_replication_entity_packet_code_bits = 3,
	k_short_bits = 16,
};

enum e_replication_entity_packet_code
{
	_replication_entity_packet_code_done = 0,
	_replication_entity_packet_code_creation,
	_replication_entity_packet_code_deletion,
	_replication_entity_packet_code_bulk_creation,
	_replication_entity_packet_code_bulk_deletion,
	_replication_entity_packet_code_update,
	k_replication_entity_packet_code_count,
};

/* ---------- types */

struct s_replication_entity_request_data
{
	long entity_count;
	long entity_indices[k_replication_entity_manager_maximum_collection_size];
	long entity_types[k_replication_entity_manager_maximum_collection_size];
	unsigned long entity_update_masks[k_replication_entity_manager_maximum_collection_size];
};

/* ---------- public code */

void c_replication_entity_manager_view::destroy()
{
	NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity view deallocated", m_view_index));

	match_assert(THIS_FILE, 160, m_packet_list==NULL);

	for (long absolute_index = 0; absolute_index < k_replication_entity_table_length; absolute_index++)
	{
		match_assert(THIS_FILE, 166, m_entity_data[absolute_index].state==_replication_entity_view_state_none);
	}

	m_initialized = false;
}

bool c_replication_entity_manager_view::has_data_to_transmit()
{
	bool has_data = false;
	if (m_replicating)
	{
		has_data |= (m_statistics.updates_pending != 0);
		has_data |= (m_statistics.creations_pending != 0);
		has_data |= (m_statistics.deletions_pending != 0);
	}
	return has_data;
}

long c_replication_entity_manager_view::pending_creations_iterate(long entity_index) const
{
	long absolute_index = (entity_index == NONE) ? 0 : (ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index) + 1);
	entity_index = NONE;

	while (absolute_index < k_replication_entity_table_length)
	{
		if (m_entity_data[absolute_index].state == _replication_entity_view_state_ready ||
			m_entity_data[absolute_index].state == _replication_entity_view_state_replicating)
		{
			entity_index = m_entity_data[absolute_index].entity_index;
			break;
		}
		absolute_index++;
	}

	return entity_index;
}

void c_replication_entity_manager_view::record_entity_creation(long entity_index)
{
	c_replication_entity_status_record *new_status_record = new c_replication_entity_status_record();
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);

	match_assert(THIS_FILE, 1029, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));
	match_assert(THIS_FILE, 712, m_entity_data[absolute_index].state==_replication_entity_view_state_ready);

	if (new_status_record != NULL)
	{
		match_assert(THIS_FILE, 718, m_outgoing_packet!=NULL);
		new_status_record->m_packet_next = m_outgoing_packet->m_status_list;
		m_outgoing_packet->m_status_list = new_status_record;
		new_status_record->m_entity_index = entity_index;
		new_status_record->m_type = _replication_entity_status_type_creation;
	}
	else
	{
		static c_network_event event;
		if (event.query(_network_event_level_error))
		{
			char heapbuf[k_network_heap_description_buffer_length];
			event.generate("replication:entity: OUT OF MEMORY allocating entity status record for entity [0x%08X] creation [%s]", entity_index, network_heap_describe(heapbuf, sizeof(heapbuf)));
		}
		m_fatal_error = true;
	}

	SET_FLAG(m_entity_data[absolute_index].flags, _replication_entity_view_data_entity_creation_sent_flag, true);
	set_state(entity_index, _replication_entity_view_state_replicating);

	NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity creation sent: entity=0x%08X, packet=%d", m_view_index, entity_index, m_outgoing_packet->m_packet_sequence_number));
}

void c_replication_entity_manager_view::record_entity_deletion(long entity_index)
{
	c_replication_entity_status_record *new_status_record = new c_replication_entity_status_record();
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

	match_assert(THIS_FILE, 1077, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));
	match_assert(THIS_FILE, 760, m_entity_data[absolute_index].state==_replication_entity_view_state_active);
	match_assert(THIS_FILE, 761, TEST_BIT(entity->deletion_mask, m_view_index));

	if (new_status_record != NULL)
	{
		match_assert(THIS_FILE, 767, m_outgoing_packet!=NULL);
		new_status_record->m_packet_next = m_outgoing_packet->m_status_list;
		m_outgoing_packet->m_status_list = new_status_record;
		new_status_record->m_entity_index = entity_index;
		new_status_record->m_type = _replication_entity_status_type_deletion;
	}
	else
	{
		static c_network_event event;
		if (event.query(_network_event_level_error))
		{
			char heapbuf[k_network_heap_description_buffer_length];
			event.generate("replication:entity: OUT OF MEMORY allocating entity status record for entity [0x%08X] deletion [%s]", entity_index, network_heap_describe(heapbuf, sizeof(heapbuf)));
		}
		m_fatal_error = true;
	}

	set_state(entity_index, _replication_entity_view_state_deleting);

	NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity deletion sent: entity=0x%08X, packet=%d", m_view_index, entity_index, m_outgoing_packet->m_packet_sequence_number));
}

void c_replication_entity_manager_view::record_entity_update(long entity_index, unsigned long update_mask_written)
{
	c_replication_entity_update_record *new_update_record = new c_replication_entity_update_record();
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

	match_assert(THIS_FILE, 809, m_entity_data[absolute_index].state==_replication_entity_view_state_active || m_entity_data[absolute_index].state==_replication_entity_view_state_replicating);
	match_assert(THIS_FILE, 810, entity->deletion_mask==0);
	match_assert(THIS_FILE, 811, update_mask_written!=0);
	match_assert(THIS_FILE, 812, (m_entity_data[absolute_index].update_mask&update_mask_written) == update_mask_written);

	if (new_update_record != NULL)
	{
		match_assert(THIS_FILE, 820, m_outgoing_packet!=NULL);
		new_update_record->m_packet_next = m_outgoing_packet->m_update_list;
		m_outgoing_packet->m_update_list = new_update_record;

		c_replication_entity_update_record *previous_update_record = NULL;
		c_replication_entity_packet_record *packet_record = m_packet_list;
		while (packet_record != NULL)
		{
			c_replication_entity_update_record *update_record = packet_record->m_update_list;
			while (update_record != NULL)
			{
				if (update_record->m_entity_index == entity_index)
				{
					previous_update_record = update_record;
					break;
				}
				update_record = update_record->m_packet_next;
			}
			packet_record = packet_record->m_packet_next;
		}

		if (previous_update_record != NULL)
		{
			match_assert(THIS_FILE, 846, previous_update_record->m_entity_next==NULL);
			previous_update_record->m_entity_next = new_update_record;
		}

		new_update_record->m_entity_index = entity_index;
		new_update_record->m_update_mask = update_mask_written;
		new_update_record->m_entity_next = NULL;
	}
	else
	{
		static c_network_event event;
		if (event.query(_network_event_level_error))
		{
			char heapbuf[k_network_heap_description_buffer_length];
			event.generate("replication:entity: OUT OF MEMORY allocating entity update record for entity [0x%08X] [%s]", entity_index, network_heap_describe(heapbuf, sizeof(heapbuf)));
		}
		m_fatal_error = true;
	}

	m_entity_data[absolute_index].update_mask &= ~update_mask_written;
	m_entity_data[absolute_index].update_timestamp = network_time_get();

	if (m_entity_data[absolute_index].state == _replication_entity_view_state_active &&
		m_entity_data[absolute_index].update_mask == 0)
	{
		m_statistics.updates_pending--;
		match_assert(THIS_FILE, 875, m_statistics.updates_pending>=0);
	}

	NETWORK_EVENT(_network_event_level_verbose, ("replication:entity:[%d] entity update sent: index=0x%08X, update=0x%08X, packet=%d", m_view_index, entity_index, update_mask_written, m_outgoing_packet->m_packet_sequence_number));
}

#ifdef DEBUG
void c_replication_entity_manager_view::validate() const
{
	c_replication_entity_packet_record *packet_record = m_packet_list;
	match_assert(THIS_FILE, 1545, m_initialized);
	while (packet_record != NULL)
	{
		packet_record->validate();
		packet_record = packet_record->m_packet_next;
	}
}
#endif

void c_replication_entity_manager_view::create_entity(long entity_index)
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 1974, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));
	match_assert(THIS_FILE, 1565, m_entity_data[absolute_index].state==_replication_entity_view_state_none);
	set_state(entity_index, _replication_entity_view_state_ready);
}

void c_replication_entity_manager_view::mark_entity_for_deletion(long entity_index)
{
	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	s_replication_entity_view_data *view_entity = &m_entity_data[absolute_index];

	match_assert(THIS_FILE, 1581, view_entity->state!=_replication_entity_view_state_none && view_entity->state!=_replication_entity_view_state_deleting);
	match_assert(THIS_FILE, 1582, !TEST_BIT(entity->deletion_mask, m_view_index));

	if (view_entity->state == _replication_entity_view_state_ready &&
		!TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_view_data_entity_creation_sent_flag))
	{
		set_state(entity_index, _replication_entity_view_state_none);
		m_statistics.deletions_sent++;
		NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity deleted from ready state 0x%08X", m_view_index, entity_index));
	}
	else
	{
		if (view_entity->state == _replication_entity_view_state_ready)
		{
			match_assert(THIS_FILE, 2009, TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_view_data_entity_creation_sent_flag));
			set_state(entity_index, _replication_entity_view_state_active);
			NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] creation sent for entity marked for deletion (ready->active) 0x%08X", m_view_index, entity_index));
		}

		SET_FLAG(entity->deletion_mask, m_view_index, true);
		if (view_entity->state == _replication_entity_view_state_active)
		{
			if (view_entity->update_mask != 0)
			{
				m_statistics.updates_pending--;
				match_assert(THIS_FILE, 1614, m_statistics.updates_pending>=0);
			}
			m_statistics.deletions_pending++;
		}
	}
}

void c_replication_entity_manager_view::start_replication()
{
	match_assert(THIS_FILE, 1807, !m_replicating);
	m_replicating = true;
}

void c_replication_entity_manager_view::stop_replication()
{
	match_assert(THIS_FILE, 1814, m_replicating);
	m_replicating = false;
}
