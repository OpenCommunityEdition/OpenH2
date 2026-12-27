#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_memory.h"
#include "networking/replication/replication_event.h"
#include "networking/replication/replication_event_manager.h"
#include "networking/replication/replication_event_manager_view.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\replication\\replication_event_manager.cpp"

/* ---------- public code */

c_replication_event_manager::c_replication_event_manager()
{
}

void c_replication_event_manager::reset()
{
	validate();
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		if (m_views[view_index] != NULL)
		{
			m_views[view_index]->reset();
		}
	}
	match_assert(THIS_FILE, 60, m_outgoing_event_count==0);
	match_assert(THIS_FILE, 61, m_outgoing_event_list==NULL);
}

void c_replication_event_manager::destroy()
{
	validate();
	match_assert(THIS_FILE, 73, m_view_mask==0);
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		match_assert(THIS_FILE, 76, m_views[view_index]==NULL);
	}
	match_assert(THIS_FILE, 80, m_outgoing_event_count==0);
	match_assert(THIS_FILE, 81, m_outgoing_event_list==NULL);
}

void c_replication_event_manager::register_view(long view_index, c_replication_event_manager_view *view)
{
	match_assert(THIS_FILE, 90, view_index>=0 && view_index<k_network_maximum_views_per_simulation);
	match_assert(THIS_FILE, 92, !TEST_BIT(m_view_mask, view_index));
	match_assert(THIS_FILE, 93, m_views[view_index]==NULL);
	SET_FLAG(m_view_mask, view_index, true);
	m_views[view_index] = view;
}

long c_replication_event_manager::read_incoming_event(long event_type, long const *entity_reference_indices, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet)
{
	match_assert(THIS_FILE, 241, m_client);
	long result = m_client->read_incoming_event(event_type, entity_reference_indices, maximum_block_count, block_count, blocks, packet);
	return result;
}

void c_replication_event_manager::process_incoming_event(long event_type, long const *entity_reference_indices, long block_count, s_replication_allocation_block *blocks)
{
	match_assert(THIS_FILE, 254, m_client!=NULL);
	m_client->process_incoming_event(event_type, entity_reference_indices, block_count, blocks);
}

void c_replication_event_manager::write_outgoing_event(long event_type, long payload_size, void const *payload_data, c_bitstream *stream)
{
	match_assert(THIS_FILE, 266, m_client!=NULL);
	m_client->write_outgoing_event(event_type, payload_size, payload_data, stream);
}

void c_replication_event_manager::calculate_requirements(c_replication_outgoing_event *event, void const *telemetry_data, real *priority, long *minimum_required_bits)
{
	match_assert(THIS_FILE, 279, m_client!=NULL);
	m_client->calculate_requirements(event, telemetry_data, priority, minimum_required_bits);
}

void c_replication_event_manager::write_description_to_string(c_replication_outgoing_event *event, void const *telemetry_data, long buffer_length, char *buffer)
{
	match_assert(THIS_FILE, 292, m_client!=NULL);
	m_client->write_description_to_string(event, telemetry_data, buffer_length, buffer);
}
