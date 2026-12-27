/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_memory.h"
#include "networking/replication/replication_event.h"
#include "networking/replication/replication_event_manager.h"
#include "networking/replication/replication_event_manager_view.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\replication\\replication_event_manager.cpp"

/* ---------- public code */

c_replication_event_manager::c_replication_event_manager()
{
}

c_replication_event_manager::~c_replication_event_manager()
{
}

void c_replication_event_manager::initialize(c_replication_entity_manager *entity_manager)
{
	m_entity_manager = entity_manager;
	m_client = NULL;
	m_view_mask = 0;
	csmemset(m_views, 0, sizeof(m_views));
	m_outgoing_event_count = 0;
	m_outgoing_event_list = NULL;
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

void c_replication_event_manager::deregister_view(long view_index)
{
	match_assert(THIS_FILE, 104, view_index>=0 && view_index<k_network_maximum_views_per_simulation);
	match_assert(THIS_FILE, 106, TEST_BIT(m_view_mask, view_index));
	match_assert(THIS_FILE, 107, m_views[view_index]!=NULL);
	m_views[view_index]->reset();
#ifdef DEBUG
	c_replication_outgoing_event *event = get_first_outgoing_event();
	while (event != NULL)
	{
		match_assert(THIS_FILE, 119, !event->get_pending_acknowledgement_bit(view_index));
		match_assert(THIS_FILE, 120, !event->get_outgoing_bit(view_index));
		event = event->m_next;
	}
#endif
	SET_FLAG(m_view_mask, view_index, false);
	m_views[view_index] = NULL;
}

c_replication_outgoing_event *c_replication_event_manager::new_outgoing_event()
{
	c_replication_outgoing_event *outgoing_event = new c_replication_outgoing_event();
	if (outgoing_event != NULL)
	{
		c_replication_outgoing_event **previous_next = &m_outgoing_event_list;
		while (*previous_next != NULL)
		{
			previous_next = &(*previous_next)->m_next;
		}
		*previous_next = outgoing_event;
		outgoing_event->m_next = NULL;
		m_outgoing_event_count++;
	}
	return outgoing_event;
}

void c_replication_event_manager::delete_outgoing_event(c_replication_outgoing_event *outgoing_event)
{
	bool found_event = false;
	match_assert(THIS_FILE, 166, outgoing_event);
	match_assert(THIS_FILE, 167, !outgoing_event->awaiting_acknowledgement());
	match_assert(THIS_FILE, 168, outgoing_event->get_outgoing_mask()==0);
	match_assert(THIS_FILE, 170, m_outgoing_event_count>0);
	c_replication_outgoing_event **next_event = &m_outgoing_event_list;
	while (*next_event != NULL)
	{
		if (*next_event == outgoing_event)
		{
			*next_event = outgoing_event->m_next;
			found_event = true;
			break;
		}
		next_event = &(*next_event)->m_next;
	}
	match_assert(THIS_FILE, 186, found_event);
	m_outgoing_event_count--;
	delete outgoing_event;
}

void c_replication_event_manager::send_event(unsigned long outgoing_mask, c_replication_outgoing_event *outgoing_event)
{
	bool event_sent = false;
	match_assert(THIS_FILE, 200, m_client!=NULL);
	outgoing_event->make_ready();
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		if (TEST_BIT(outgoing_mask, view_index) && m_views[view_index] != NULL)
		{
			m_views[view_index]->send_event(outgoing_event);
			event_sent = true;
		}
	}
	if (event_sent)
	{
		match_assert(THIS_FILE, 219, outgoing_event->get_outgoing_mask()!=0);
	}
	else
	{
		m_client->notify_outgoing_event_retired(outgoing_event);
		delete_outgoing_event(outgoing_event);
	}
}

#ifdef DEBUG
void c_replication_event_manager::validate() const
{
	c_replication_outgoing_event const *event = m_outgoing_event_list;
	long event_count = 0;
	while (event != NULL)
	{
		event->validate();
		match_assert(THIS_FILE, 338, event->m_outgoing_mask!=0);
		match_assert(THIS_FILE, 341, (event->m_outgoing_mask & m_view_mask)==event->m_outgoing_mask);
		match_assert(THIS_FILE, 342, (event->m_pending_acknowledgement_mask & m_view_mask)==event->m_pending_acknowledgement_mask);
		match_assert(THIS_FILE, 345, (event->m_pending_acknowledgement_mask & event->m_outgoing_mask)==event->m_pending_acknowledgement_mask);
		event_count++;
		event = event->m_next;
	}
	match_assert(THIS_FILE, 351, event_count==m_outgoing_event_count);
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		if (m_views[view_index] != NULL)
		{
			m_views[view_index]->validate();
		}
	}
}
#endif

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

void c_replication_event_manager::notify_outgoing_event_retired(long view_index, c_replication_outgoing_event *event, bool delivered)
{
	match_assert(THIS_FILE, 304, view_index>=0 && view_index<k_network_maximum_views_per_simulation);
	match_assert(THIS_FILE, 305, TEST_BIT(m_view_mask, view_index));
	match_assert(THIS_FILE, 307, event);
	match_assert(THIS_FILE, 308, event->get_outgoing_bit(view_index));
	match_assert(THIS_FILE, 309, !event->get_pending_acknowledgement_bit(view_index));
	event->clear_outgoing_bit(view_index);
	if (event->get_outgoing_mask() == 0)
	{
		m_client->notify_outgoing_event_retired(event);
		delete_outgoing_event(event);
	}
}
