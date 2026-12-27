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

#define THIS_FILE "..\\networking\\replication\\replication_entity_manager_view.cpp"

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

void c_replication_entity_manager_view::initialize(long view_index, c_replication_entity_manager *entity_manager)
{
	match_assert(THIS_FILE, 57, !m_initialized);
	match_assert(THIS_FILE, 60, view_index>=0 && view_index<k_short_bits);

	NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity view allocated", view_index));

	m_entity_manager = entity_manager;
	m_packet_list = NULL;
	m_outgoing_packet = NULL;
	m_view_index = view_index;
	m_view_mask = FLAG(m_view_index);

	for (long absolute_index = 0; absolute_index < k_replication_entity_table_length; absolute_index++)
	{
		m_entity_data[absolute_index].entity_index = NONE;
		m_entity_data[absolute_index].update_mask = 0;
		m_entity_data[absolute_index].state = _replication_entity_view_state_none;
		m_entity_data[absolute_index].next_active_entity_absolute_index = NONE;
		m_entity_data[absolute_index].update_timestamp = 0;
		m_entity_data[absolute_index].flags = 0;
	}

	m_first_active_entity_absolute_index = NONE;
	m_statistics.creations_pending = 0;
	m_statistics.creations_sent = 0;
	m_statistics.deletions_pending = 0;
	m_statistics.deletions_sent = 0;
	m_statistics.updates_pending = 0;
	m_statistics.updates_sent = 0;
	m_replicating = false;
	m_fatal_error = false;
	m_initialized = true;
}

void c_replication_entity_manager_view::reset()
{
	match_assert(THIS_FILE, 101, m_initialized);

	NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity view cleaning up", m_view_index));

	while (m_packet_list != NULL)
	{
		notify_packet_retired(m_packet_list->m_packet_sequence_number, false);
	}

	for (long absolute_index = 0; absolute_index < k_replication_entity_table_length; absolute_index++)
	{
		if (m_entity_data[absolute_index].state != _replication_entity_view_state_none)
		{
			long entity_index = m_entity_data[absolute_index].entity_index;
			s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

			if (m_fatal_error)
			{
			}
			else
			{
				match_assert(THIS_FILE, 128, m_entity_data[absolute_index].state!=_replication_entity_view_state_replicating);
				match_assert(THIS_FILE, 129, m_entity_data[absolute_index].state!=_replication_entity_view_state_deleting);
			}

			if (TEST_BIT(entity->deletion_mask, m_view_index))
			{
				SET_FLAG(entity->deletion_mask, m_view_index, false);
				m_entity_manager->acknowledge_entity_deletion(m_view_index, entity_index);
			}

			m_entity_data[absolute_index].state = _replication_entity_view_state_none;
			m_entity_data[absolute_index].entity_index = NONE;
			m_entity_data[absolute_index].next_active_entity_absolute_index = NONE;
			m_entity_data[absolute_index].flags = 0;
		}
		match_assert(THIS_FILE, 145, m_entity_data[absolute_index].next_active_entity_absolute_index==NONE);
	}

	m_first_active_entity_absolute_index = NONE;
	m_statistics.creations_pending = 0;
	m_statistics.creations_sent = 0;
	m_statistics.updates_pending = 0;
	m_statistics.updates_sent = 0;
}

void c_replication_entity_manager_view::destroy()
{
	NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity view deallocated", m_view_index));

	match_assert(THIS_FILE, 163, m_packet_list==NULL);

	for (long absolute_index = 0; absolute_index < k_replication_entity_table_length; absolute_index++)
	{
		match_assert(THIS_FILE, 169, m_entity_data[absolute_index].state==_replication_entity_view_state_none);
	}

	m_initialized = false;
}

void c_replication_entity_manager_view::set_entity_dirty(long entity_index, unsigned long update_mask)
{
	s_replication_entity_view_data *view_entity = get_entity(entity_index);
	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

	match_assert(THIS_FILE, 186, update_mask!=0);

	if (view_entity->state == _replication_entity_view_state_active &&
		!TEST_BIT(entity->deletion_mask, m_view_index) &&
		view_entity->update_mask == 0)
	{
		m_statistics.updates_pending++;
		match_assert(THIS_FILE, 195, m_statistics.updates_pending<=k_replication_entity_table_length);
	}
	view_entity->update_mask |= update_mask;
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

long c_replication_entity_manager_view::build_outgoing_requests(void const *telemetry_data, long maximum_number_of_requests, s_replication_outgoing_request *requests)
{
	long number_of_requests = 0;
	long deletions_pending = 0;
	long creations_pending = 0;
	long updates_pending = 0;

	match_assert(THIS_FILE, 231, has_data_to_transmit());
	match_assert(THIS_FILE, 232, m_initialized);
	match_assert(THIS_FILE, 233, m_entity_manager!=NULL);

	if (m_replicating)
	{
		long absolute_index = m_first_active_entity_absolute_index;
		while (absolute_index != NONE)
		{
			match_assert(THIS_FILE, 241, absolute_index>=0&&absolute_index<k_replication_entity_table_length);
			if (number_of_requests >= maximum_number_of_requests)
			{
				break;
			}

			if (m_entity_data[absolute_index].state != _replication_entity_view_state_none)
			{
				long entity_index = m_entity_data[absolute_index].entity_index;
				s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);
				long request_type = NONE;
				long minimum_required_bits;
				long entity_count;
				real priority;

				match_assert(THIS_FILE, 258, entity_index!=NONE);
				match_assert(THIS_FILE, 259, entity!=NULL);

				if (m_entity_data[absolute_index].state == _replication_entity_view_state_ready)
				{
					match_assert(THIS_FILE, 264, entity->deletion_mask==0);
					match_assert(THIS_FILE, 265, !TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));

					if (TEST_BIT(entity->flags, _replication_entity_collection_master_flag))
					{
						long entity_indices[k_replication_entity_manager_maximum_collection_size];
						bool blocked = false;
						request_type = _replication_entity_packet_code_bulk_creation;
						entity_count = m_entity_manager->build_entity_collection_indices(entity_index, entity_indices);
						match_assert(THIS_FILE, 276, entity_count>1);

						priority = 0.0f;
						minimum_required_bits = 0;

						for (long i = 0; i < entity_count; i++)
						{
							long collection_absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_indices[i]);
							real entity_priority;
							long client_minimum_required_bits;

							m_entity_manager->calculate_creation_requirements(
								entity_indices[i],
								m_entity_data[collection_absolute_index].update_mask,
								telemetry_data,
								&entity_priority,
								&client_minimum_required_bits);

							if (entity_priority > 0.0f)
							{
								priority = MAX(priority, entity_priority);
							}
							else
							{
								blocked = true;
							}
							minimum_required_bits += client_minimum_required_bits;
						}

						if (blocked)
						{
							priority = 0.0f;
						}
					}
					else if (TEST_BIT(entity->flags, _replication_entity_collection_slave_flag))
					{
					}
					else
					{
						request_type = _replication_entity_packet_code_creation;
						entity_count = 1;
						m_entity_manager->calculate_creation_requirements(
							entity_index,
							m_entity_data[absolute_index].update_mask,
							telemetry_data,
							&priority,
							&minimum_required_bits);
					}
					creations_pending++;
				}
				else if (m_entity_data[absolute_index].state == _replication_entity_view_state_active)
				{
					if (TEST_BIT(entity->deletion_mask, m_view_index))
					{
						if (TEST_BIT(entity->flags, _replication_entity_collection_master_flag))
						{
							long entity_indices[k_replication_entity_manager_maximum_collection_size];
							bool blocked = false;
							request_type = _replication_entity_packet_code_bulk_deletion;
							entity_count = m_entity_manager->build_entity_collection_indices(entity_index, entity_indices);
							match_assert(THIS_FILE, 336, entity_count>1);

							priority = 0.0f;
							minimum_required_bits = 0;

							for (long i = 0; i < entity_count; i++)
							{
								real entity_priority;
								m_entity_manager->calculate_deletion_requirements(
									entity_indices[i],
									telemetry_data,
									&entity_priority);

								if (entity_priority > 0.0f)
								{
									priority = MAX(priority, entity_priority);
								}
								else
								{
									blocked = true;
								}
							}

							if (blocked)
							{
								priority = 0.0f;
							}
						}
						else if (TEST_BIT(entity->flags, _replication_entity_collection_slave_flag))
						{
						}
						else
						{
							request_type = _replication_entity_packet_code_deletion;
							entity_count = 1;
							m_entity_manager->calculate_deletion_requirements(
								entity_index,
								telemetry_data,
								&priority);
							minimum_required_bits = 0;
						}
						deletions_pending++;
					}
					else if (m_entity_data[absolute_index].update_mask != 0)
					{
						request_type = _replication_entity_packet_code_update;
						entity_count = 1;
						m_entity_manager->calculate_update_requirements(
							entity_index,
							m_entity_data[absolute_index].update_mask,
							m_entity_data[absolute_index].update_timestamp,
							telemetry_data,
							&priority,
							&minimum_required_bits);
						updates_pending++;
					}
				}

				if (request_type != NONE && priority > 0.0f)
				{
					s_replication_outgoing_request *request = &requests[number_of_requests];
					number_of_requests++;
					match_assert(THIS_FILE, 397, number_of_requests<=maximum_number_of_requests);

					request->client_index = m_client_index;
					request->priority = priority;
					request->request_identifier = absolute_index;
					request->request_type = request_type;
					request->minimum_bits_required =
						k_replication_entity_packet_code_bits +
						(entity_count > 1 ? 2 : 0) +
						entity_count * k_replication_entity_index_encoding_bits +
						minimum_required_bits;
				}
			}

			absolute_index = m_entity_data[absolute_index].next_active_entity_absolute_index;
		}
	}

	if (number_of_requests < maximum_number_of_requests)
	{
		match_assert(THIS_FILE, 424, m_statistics.creations_pending==creations_pending);
		match_assert(THIS_FILE, 425, m_statistics.deletions_pending==deletions_pending);
		match_assert(THIS_FILE, 426, m_statistics.updates_pending==updates_pending);
	}

	return number_of_requests;
}

void c_replication_entity_manager_view::write_request_description_to_string(s_replication_outgoing_request const *request, void const *telemetry_data, long buffer_length, char *buffer)
{
	char client_description_buffer[k_entity_description_buffer_length];
	long absolute_index = request->request_identifier;
	match_assert(THIS_FILE, 445, m_entity_data[absolute_index].state!=_replication_entity_view_state_none);

	long entity_index = m_entity_data[absolute_index].entity_index;
	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

	switch (request->request_type)
	{
	case _replication_entity_packet_code_creation:
		match_assert(THIS_FILE, 453, m_entity_data[absolute_index].state==_replication_entity_view_state_ready);
		match_assert(THIS_FILE, 454, !TEST_BIT(entity->flags, _replication_entity_collection_master_flag));
		match_assert(THIS_FILE, 455, !TEST_BIT(entity->flags, _replication_entity_collection_slave_flag));
		match_assert(THIS_FILE, 456, !TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
		match_assert(THIS_FILE, 457, entity->deletion_mask==0);
		m_entity_manager->write_creation_description_to_string(entity_index, telemetry_data, sizeof(client_description_buffer), client_description_buffer);
		csnzprintf(buffer, buffer_length, "creation:entity_index=0x%08x:%s", entity_index, client_description_buffer);
		break;

	case _replication_entity_packet_code_deletion:
		match_assert(THIS_FILE, 466, m_entity_data[absolute_index].state==_replication_entity_view_state_active);
		match_assert(THIS_FILE, 467, TEST_BIT(entity->deletion_mask, m_view_index));
		match_assert(THIS_FILE, 468, TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
		match_assert(THIS_FILE, 469, !TEST_BIT(entity->flags, _replication_entity_collection_master_flag));
		match_assert(THIS_FILE, 470, !TEST_BIT(entity->flags, _replication_entity_collection_slave_flag));
		csnzprintf(buffer, buffer_length, "deletion:entity_index=0x%08x:", entity_index);
		break;

	case _replication_entity_packet_code_bulk_creation:
		{
			long collection_entity_indices[k_replication_entity_manager_maximum_collection_size];
			long collection_entity_count = m_entity_manager->build_entity_collection_indices(entity_index, collection_entity_indices);
			long i;
			match_assert(THIS_FILE, 483, collection_entity_count>1);
			csnzprintf(buffer, buffer_length, "bulk_creation:entity_indices(%d)=", collection_entity_count);
			for (i = 0; i < collection_entity_count; i++)
			{
				long collection_absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(collection_entity_indices[i]);
				match_assert(THIS_FILE, 493, m_entity_data[collection_absolute_index].state==_replication_entity_view_state_ready);
				m_entity_manager->write_creation_description_to_string(collection_entity_indices[i], telemetry_data, sizeof(client_description_buffer), client_description_buffer);
				csnzappendf(buffer, buffer_length, " 0x%08x:%s", collection_entity_indices[i], client_description_buffer);
			}
		}
		break;

	case _replication_entity_packet_code_bulk_deletion:
		{
			long collection_entity_indices[k_replication_entity_manager_maximum_collection_size];
			long collection_entity_count = m_entity_manager->build_entity_collection_indices(entity_index, collection_entity_indices);
			long i;
			match_assert(THIS_FILE, 509, collection_entity_count>1);
			csnzprintf(buffer, buffer_length, "bulk_deletion:entity_indices(%d)=", collection_entity_count);
			for (i = 0; i < collection_entity_count; i++)
			{
				long collection_absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(collection_entity_indices[i]);
				s_replication_entity_data *collection_entity = m_entity_manager->get_entity(collection_entity_indices[i]);
				match_assert(THIS_FILE, 521, m_entity_data[collection_absolute_index].state==_replication_entity_view_state_active);
				match_assert(THIS_FILE, 522, TEST_BIT(collection_entity->deletion_mask, m_view_index));
				csnzappendf(buffer, buffer_length, " 0x%08x", collection_entity_indices[i]);
			}
		}
		break;

	case _replication_entity_packet_code_update:
		match_assert(THIS_FILE, 531, m_entity_data[absolute_index].state==_replication_entity_view_state_active);
		match_assert(THIS_FILE, 532, !TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
		match_assert(THIS_FILE, 533, !TEST_BIT(entity->deletion_mask, m_view_index));
		match_assert(THIS_FILE, 534, m_entity_data[absolute_index].update_mask!=0);
		m_entity_manager->write_update_description_to_string(
			entity_index,
			m_entity_data[absolute_index].update_mask,
			m_entity_data[absolute_index].update_timestamp,
			telemetry_data,
			sizeof(client_description_buffer),
			client_description_buffer);
		csnzprintf(buffer, buffer_length, "update:entity_index=0x%08x:time=%d:%s", entity_index, network_time_since(m_entity_data[absolute_index].update_timestamp), client_description_buffer);
		break;

	default:
		match_unreachable(THIS_FILE, 545);
		break;
	}
}

long c_replication_entity_manager_view::terminator_required_bits() const
{
	return k_replication_entity_packet_code_bits;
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

void c_replication_entity_manager_view::write_to_packet(long request_identifier, long request_type, void const *telemetry_data, long packet_sequence_number, c_bitstream *packet, long must_leave_space_bits)
{
	match_assert(THIS_FILE, 591, m_initialized);
	match_assert(THIS_FILE, 592, packet_sequence_number!=NONE);
	match_assert(THIS_FILE, 593, m_replicating);

	if (m_outgoing_packet == NULL)
	{
		m_outgoing_packet = new c_replication_entity_packet_record();
		if (m_outgoing_packet != NULL)
		{
			m_outgoing_packet->m_packet_sequence_number = packet_sequence_number;
			m_outgoing_packet->m_status_list = NULL;
			m_outgoing_packet->m_update_list = NULL;
			m_outgoing_packet->m_packet_next = NULL;

			c_replication_entity_packet_record **next_packet = &m_packet_list;
			while (*next_packet != NULL)
			{
				next_packet = &(*next_packet)->m_packet_next;
			}
			*next_packet = m_outgoing_packet;
		}
		else
		{
			static c_network_event event;
			if (event.query(_network_event_level_error))
			{
				char heapbuf[k_network_heap_description_buffer_length];
				event.generate("replication:entity: OUT OF MEMORY allocating outgoing entity packet record [%s]", network_heap_describe(heapbuf, sizeof(heapbuf)));
			}
			m_fatal_error = true;
		}
	}

	if (!m_fatal_error)
	{
		long absolute_index = request_identifier;
		match_assert(THIS_FILE, 631, absolute_index>=0 && absolute_index<k_replication_entity_table_length);
		long entity_index = m_entity_data[absolute_index].entity_index;
		match_assert(THIS_FILE, 634, entity_index!=NONE);
		s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

		switch (request_type)
		{
		case _replication_entity_packet_code_creation:
			write_creation_to_packet(request_identifier, telemetry_data, packet, must_leave_space_bits);
			break;
		case _replication_entity_packet_code_deletion:
			write_deletion_to_packet(request_identifier, telemetry_data, packet, must_leave_space_bits);
			break;
		case _replication_entity_packet_code_bulk_creation:
			write_bulk_creation_to_packet(request_identifier, telemetry_data, packet, must_leave_space_bits);
			break;
		case _replication_entity_packet_code_bulk_deletion:
			write_bulk_deletion_to_packet(request_identifier, telemetry_data, packet, must_leave_space_bits);
			break;
		case _replication_entity_packet_code_update:
			write_update_to_packet(request_identifier, telemetry_data, packet, must_leave_space_bits);
			break;
		default:
			match_unreachable(THIS_FILE, 660);
			break;
		}
	}
}

bool c_replication_entity_manager_view::write_creation_to_packet(long request_identifier, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits)
{
	bool wrote_creation = false;
	unsigned long update_mask_written = 0;
	long absolute_index = request_identifier;

	match_assert(THIS_FILE, 681, packet);
	match_assert(THIS_FILE, 682, m_outgoing_packet);
	match_assert(THIS_FILE, 683, absolute_index>=0 && absolute_index<k_replication_entity_table_length);

	long entity_index = m_entity_data[absolute_index].entity_index;
	match_assert(THIS_FILE, 687, entity_index!=NONE);

	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);
	match_assert(THIS_FILE, 691, m_entity_data[absolute_index].state==_replication_entity_view_state_ready);
	match_assert(THIS_FILE, 692, entity->deletion_mask==0);
	match_assert(THIS_FILE, 693, !TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
	match_assert(THIS_FILE, 694, !TEST_BIT(entity->flags, _replication_entity_collection_master_flag));
	match_assert(THIS_FILE, 695, !TEST_BIT(entity->flags, _replication_entity_collection_slave_flag));

	packet->push_position();
	packet->push_structure("entity-control", NONE, 0);
	packet->write_integer("code", _replication_entity_packet_code_creation, k_replication_entity_packet_code_bits);
	packet->pop_structure("entity-control", NONE);

	packet->push_structure("entity-index", NONE, 0);
	replication_entity_index_encode(packet, entity_index);
	packet->pop_structure("entity-index", NONE);

	packet->push_structure("entity-creation", entity_index, 0);
	bool write_success = m_entity_manager->write_creation_to_packet(
		entity_index,
		m_entity_data[absolute_index].update_mask,
		telemetry_data,
		packet,
		must_leave_space_bits,
		&update_mask_written);
	packet->pop_structure("entity-creation", entity_index);

	if (write_success && packet->get_space_left_in_bits() >= must_leave_space_bits)
	{
		packet->pop_position(false);
		record_entity_creation(entity_index);
		if (update_mask_written != 0)
		{
			record_entity_update(entity_index, update_mask_written);
		}
		wrote_creation = true;
	}
	else
	{
		packet->pop_position(true);
	}

	return wrote_creation;
}

bool c_replication_entity_manager_view::write_deletion_to_packet(long request_identifier, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits)
{
	bool wrote_deletion = false;
	long absolute_index = request_identifier;

	match_assert(THIS_FILE, 743, packet);
	match_assert(THIS_FILE, 744, m_outgoing_packet);
	match_assert(THIS_FILE, 745, absolute_index>=0 && absolute_index<k_replication_entity_table_length);

	long entity_index = m_entity_data[absolute_index].entity_index;
	match_assert(THIS_FILE, 749, entity_index!=NONE);

	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);
	match_assert(THIS_FILE, 753, m_entity_data[absolute_index].state==_replication_entity_view_state_active);
	match_assert(THIS_FILE, 754, TEST_BIT(entity->deletion_mask, m_view_index));
	match_assert(THIS_FILE, 755, !TEST_BIT(entity->flags, _replication_entity_collection_master_flag));
	match_assert(THIS_FILE, 756, !TEST_BIT(entity->flags, _replication_entity_collection_slave_flag));

	packet->push_position();
	packet->push_structure("entity-control", NONE, 0);
	packet->write_integer("code", _replication_entity_packet_code_deletion, k_replication_entity_packet_code_bits);
	packet->pop_structure("entity-control", NONE);

	packet->push_structure("entity-index", NONE, 0);
	replication_entity_index_encode(packet, entity_index);
	packet->pop_structure("entity-index", NONE);

	if (packet->get_space_left_in_bits() >= must_leave_space_bits)
	{
		packet->pop_position(false);
		record_entity_deletion(entity_index);
		wrote_deletion = true;
	}
	else
	{
		packet->pop_position(true);
	}

	return wrote_deletion;
}

bool c_replication_entity_manager_view::write_bulk_creation_to_packet(long request_identifier, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits)
{
	bool write_success = true;
	bool wrote_creations = false;
	long collection_entity_indices[k_replication_entity_manager_maximum_collection_size];
	long collection_entity_count;
	long entity_num;

	match_assert(THIS_FILE, 798, packet);
	match_assert(THIS_FILE, 799, m_outgoing_packet);

	{
		unsigned long collection_masks[k_replication_entity_manager_maximum_collection_size];
		long absolute_index = request_identifier;
		match_assert(THIS_FILE, 806, absolute_index>=0 && absolute_index<k_replication_entity_table_length);

		long entity_index = m_entity_data[absolute_index].entity_index;
		match_assert(THIS_FILE, 808, entity_index!=NONE);

		collection_entity_count = m_entity_manager->build_entity_collection_indices(entity_index, collection_entity_indices);
		match_assert(THIS_FILE, 812, collection_entity_count>1);

		csmemset(collection_masks, 0, sizeof(collection_masks));

		packet->push_position();
		packet->push_structure("entity-control", NONE, 0);
		packet->write_integer("code", _replication_entity_packet_code_bulk_creation, k_replication_entity_packet_code_bits);
		packet->write_integer("count", collection_entity_count - 2, 2);
		packet->pop_structure("entity-control", NONE);

		for (entity_num = 0; write_success && entity_num < collection_entity_count; entity_num++)
		{
			long collection_entity_index = collection_entity_indices[entity_num];
			long collection_absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(collection_entity_index);
			match_assert(THIS_FILE, 830, m_entity_data[collection_absolute_index].state==_replication_entity_view_state_ready);

			packet->push_structure("entity-index", NONE, 0);
			replication_entity_index_encode(packet, collection_entity_index);
			packet->pop_structure("entity-index", NONE);

			packet->push_structure("entity-creation", collection_entity_index, 0);
			write_success = write_success && m_entity_manager->write_creation_to_packet(
				collection_entity_index,
				m_entity_data[collection_absolute_index].update_mask,
				telemetry_data,
				packet,
				must_leave_space_bits,
				&collection_masks[entity_num]);
			packet->pop_structure("entity-creation", collection_entity_index);
		}

		if (write_success && packet->get_space_left_in_bits() >= must_leave_space_bits)
		{
			packet->pop_position(false);
			for (entity_num = 0; entity_num < collection_entity_count; entity_num++)
			{
				record_entity_creation(collection_entity_indices[entity_num]);
				if (collection_masks[entity_num] != 0)
				{
					record_entity_update(collection_entity_indices[entity_num], collection_masks[entity_num]);
				}
			}
			wrote_creations = true;
		}
		else
		{
			packet->pop_position(true);
		}
	}

	return wrote_creations;
}

bool c_replication_entity_manager_view::write_bulk_deletion_to_packet(long request_identifier, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits)
{
	bool wrote_deletion = false;
	long collection_entity_indices[k_replication_entity_manager_maximum_collection_size];
	long collection_entity_count;
	long i;

	match_assert(THIS_FILE, 880, packet);
	match_assert(THIS_FILE, 881, m_outgoing_packet);

	{
		long absolute_index = request_identifier;
		match_assert(THIS_FILE, 888, absolute_index>=0 && absolute_index<k_replication_entity_table_length);

		long entity_index = m_entity_data[absolute_index].entity_index;
		match_assert(THIS_FILE, 890, entity_index!=NONE);

		collection_entity_count = m_entity_manager->build_entity_collection_indices(entity_index, collection_entity_indices);
		match_assert(THIS_FILE, 894, collection_entity_count>1);

		packet->push_position();
		packet->push_structure("entity-control", NONE, 0);
		packet->write_integer("code", _replication_entity_packet_code_bulk_deletion, k_replication_entity_packet_code_bits);
		packet->write_integer("count", collection_entity_count - 2, 2);
		packet->pop_structure("entity-control", NONE);

		for (i = 0; i < collection_entity_count; i++)
		{
			long collection_entity_index = collection_entity_indices[i];
			long collection_absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(collection_entity_index);
			s_replication_entity_data *collection_entity = m_entity_manager->get_entity(collection_entity_index);
			match_assert(THIS_FILE, 914, m_entity_data[collection_absolute_index].state==_replication_entity_view_state_active);
			match_assert(THIS_FILE, 915, TEST_BIT(collection_entity->deletion_mask, m_view_index));

			packet->push_structure("entity-index", NONE, 0);
			replication_entity_index_encode(packet, collection_entity_index);
			packet->pop_structure("entity-index", NONE);
		}

		if (packet->get_space_left_in_bits() >= must_leave_space_bits)
		{
			packet->pop_position(false);
			for (i = 0; i < collection_entity_count; i++)
			{
				record_entity_deletion(collection_entity_indices[i]);
			}
			wrote_deletion = true;
		}
		else
		{
			packet->pop_position(true);
		}
	}

	return wrote_deletion;
}

bool c_replication_entity_manager_view::write_update_to_packet(long request_identifier, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits)
{
	long absolute_index = request_identifier;
	bool write_update_success = false;
	unsigned long update_mask_written;
	bool update_written;
	update_written = false;
	update_mask_written = 0;

	match_assert(THIS_FILE, 958, packet);
	match_assert(THIS_FILE, 959, m_outgoing_packet);
	match_assert(THIS_FILE, 960, absolute_index>=0 && absolute_index<k_replication_entity_table_length);

	long entity_index = m_entity_data[absolute_index].entity_index;
	match_assert(THIS_FILE, 964, entity_index!=NONE);

	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);
	match_assert(THIS_FILE, 968, m_entity_data[absolute_index].state==_replication_entity_view_state_active);
	match_assert(THIS_FILE, 969, !TEST_BIT(entity->deletion_mask, m_view_index));
	match_assert(THIS_FILE, 970, m_entity_data[absolute_index].update_mask!=0);

	packet->push_position();
	packet->push_structure("entity-control", NONE, 0);
	packet->write_integer("code", _replication_entity_packet_code_update, k_replication_entity_packet_code_bits);
	packet->pop_structure("entity-control", NONE);

	packet->push_structure("entity-index", NONE, 0);
	replication_entity_index_encode(packet, entity_index);
	packet->pop_structure("entity-index", NONE);

	packet->push_structure("entity-update", entity_index, 0);
	update_written = m_entity_manager->write_update_to_packet(
		entity_index,
		m_entity_data[absolute_index].update_mask,
		telemetry_data,
		packet,
		must_leave_space_bits,
		&update_mask_written);
	packet->pop_structure("entity-update", entity_index);

	if (update_written && packet->get_space_left_in_bits() >= must_leave_space_bits)
	{
		match_assert(THIS_FILE, 989, update_mask_written!=0);
		packet->pop_position(false);
		record_entity_update(entity_index, update_mask_written);
		write_update_success = true;
	}
	else
	{
		packet->pop_position(true);
	}

	return write_update_success;
}

void c_replication_entity_manager_view::write_terminator_to_packet(long packet_sequence_number, c_bitstream *packet)
{
	match_assert(THIS_FILE, 1011, m_initialized);
	packet->push_structure("entity-control", NONE, 0);
	packet->write_integer("code", _replication_entity_packet_code_done, k_replication_entity_packet_code_bits);
	packet->pop_structure("entity-control", NONE);
	m_outgoing_packet = NULL;
}

void c_replication_entity_manager_view::record_entity_creation(long entity_index)
{
	c_replication_entity_status_record *new_status_record = new c_replication_entity_status_record();
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);

	match_assert(THIS_FILE, 1029, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));
	match_assert(THIS_FILE, 1030, m_entity_data[absolute_index].state==_replication_entity_view_state_ready);

	if (new_status_record != NULL)
	{
		match_assert(THIS_FILE, 1036, m_outgoing_packet!=NULL);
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
	match_assert(THIS_FILE, 1078, m_entity_data[absolute_index].state==_replication_entity_view_state_active);
	match_assert(THIS_FILE, 1079, TEST_BIT(entity->deletion_mask, m_view_index));

	if (new_status_record != NULL)
	{
		match_assert(THIS_FILE, 1085, m_outgoing_packet!=NULL);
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

	match_assert(THIS_FILE, 1127, m_entity_data[absolute_index].state==_replication_entity_view_state_active || m_entity_data[absolute_index].state==_replication_entity_view_state_replicating);
	match_assert(THIS_FILE, 1128, entity->deletion_mask==0);
	match_assert(THIS_FILE, 1129, update_mask_written!=0);
	match_assert(THIS_FILE, 1130, (m_entity_data[absolute_index].update_mask&update_mask_written) == update_mask_written);

	if (new_update_record != NULL)
	{
		match_assert(THIS_FILE, 1138, m_outgoing_packet!=NULL);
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
			match_assert(THIS_FILE, 1164, previous_update_record->m_entity_next==NULL);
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
		match_assert(THIS_FILE, 1193, m_statistics.updates_pending>=0);
	}

	NETWORK_EVENT(_network_event_level_verbose, ("replication:entity:[%d] entity update sent: index=0x%08X, update=0x%08X, packet=%d", m_view_index, entity_index, update_mask_written, m_outgoing_packet->m_packet_sequence_number));
}

long c_replication_entity_manager_view::read_from_packet(long packet_sequence_number, c_bitstream *packet, long maximum_number_of_requests, s_replication_incoming_request *requests, long *out_number_of_requests)
{
	long result = _network_read_result_ok;
	long number_of_requests = 0;

	match_assert(THIS_FILE, 1212, m_initialized);

	if (m_fatal_error)
	{
		result = _network_read_result_discard;
	}

	while (result == _network_read_result_ok)
	{
		unsigned long code;
		long entity_count;

		packet->push_structure("entity-control", NONE, 0);
		code = packet->read_integer("code", k_replication_entity_packet_code_bits);
		if (code >= 0 && code < k_replication_entity_packet_code_count)
		{
			switch (code)
			{
			case _replication_entity_packet_code_done:
				entity_count = 0;
				break;
			case _replication_entity_packet_code_bulk_creation:
			case _replication_entity_packet_code_bulk_deletion:
				entity_count = packet->read_integer("count", 2) + 2;
				if (entity_count >= 1 && entity_count <= k_replication_entity_manager_maximum_collection_size)
				{
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("replication:entity:read_from_packet: invalid bulk entity count [%d]", entity_count));
					result = _network_read_result_corrupt;
				}
				break;
			default:
				entity_count = 1;
				break;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("replication:entity:read_from_packet: invalid entity code (%d)", code));
			result = _network_read_result_corrupt;
		}
		packet->pop_structure("entity-control", NONE);

		if (result == _network_read_result_ok && number_of_requests >= maximum_number_of_requests && entity_count > 0)
		{
			NETWORK_EVENT(_network_event_level_error, ("replication:entity:read_from_packet: ran out of requests"));
			result = _network_read_result_corrupt;
		}

		if (result != _network_read_result_ok || entity_count == 0)
		{
			break;
		}

		match_assert(THIS_FILE, 1285, entity_count>=1 && entity_count<=k_replication_entity_manager_maximum_collection_size);

		s_replication_entity_request_data request_data;
		csmemset(&request_data, 0, sizeof(request_data));
		request_data.entity_count = entity_count;

		long entity_block_count = 0;
		s_replication_allocation_block entity_blocks[k_maximum_blocks_per_incoming_request];

		for (long i = 0; i < entity_count && result == _network_read_result_ok; i++)
		{
			long entity_index;
			packet->push_structure("entity-index", NONE, 0);
			replication_entity_index_decode(packet, &entity_index);
			packet->pop_structure("entity-index", NONE);

			request_data.entity_indices[i] = entity_index;
			long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
			match_assert(THIS_FILE, 1301, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));

			switch (code)
			{
			case _replication_entity_packet_code_creation:
			case _replication_entity_packet_code_bulk_creation:
				packet->push_structure("entity-creation", entity_index, 0);
				result = m_entity_manager->read_creation_from_packet(
					entity_index,
					&request_data.entity_types[i],
					&request_data.entity_update_masks[i],
					NUMBEROF(entity_blocks),
					&entity_block_count,
					entity_blocks,
					packet);
				if (result == _network_read_result_ok)
				{
					packet->pop_structure("entity-creation", entity_index);
				}
				break;

			case _replication_entity_packet_code_deletion:
			case _replication_entity_packet_code_bulk_deletion:
				break;

			case _replication_entity_packet_code_update:
				if (m_entity_data[absolute_index].entity_index == entity_index &&
					m_entity_data[absolute_index].state == _replication_entity_view_state_active)
				{
					packet->push_structure("entity-update", entity_index, 0);
					result = m_entity_manager->read_update_from_packet(
						entity_index,
						&request_data.entity_update_masks[0],
						NUMBEROF(entity_blocks),
						&entity_block_count,
						entity_blocks,
						packet);
					if (result == _network_read_result_ok)
					{
						match_assert(THIS_FILE, 1329, request_data.entity_update_masks[0]!=0);
						packet->pop_structure("entity-update", entity_index);
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("replication:entity:[%d] update for non-existant entity=%08X, packet discarded", m_view_index, entity_index));
					result = _network_read_result_discard;
				}
				break;

			default:
				{
					NETWORK_EVENT(_network_event_level_error, ("replication:entity:read_from_packet: unexepected request code %d", code));
					result = _network_read_result_corrupt;
				}
				break;
			}

			match_assert(THIS_FILE, 1346, entity_block_count>=0 && entity_block_count<=NUMBEROF(entity_blocks));
		}

		if (result == _network_read_result_ok)
		{
			s_replication_incoming_request *request = &requests[number_of_requests];
			number_of_requests++;
			match_assert(THIS_FILE, 1352, number_of_requests<=maximum_number_of_requests);

			request->request_type = code;
			request->request_identifier = request_data.entity_indices[0];
			match_assert(THIS_FILE, 1358, sizeof(request_data)<=sizeof(request->storage));
			csmemcpy(request->storage, &request_data, sizeof(request_data));
			match_assert(THIS_FILE, 1362, NUMBEROF(request->blocks)==NUMBEROF(entity_blocks));
			request->block_count = entity_block_count;
			csmemcpy(request->blocks, entity_blocks, sizeof(entity_blocks));
		}
		else
		{
			for (long i = 0; i < entity_block_count; i++)
			{
				if (entity_blocks[i].block_data != NULL)
				{
					network_heap_free_block(THIS_FILE, 1375, entity_blocks[i].block_type, entity_blocks[i].block_data);
					entity_blocks[i].block_data = NULL;
				}
			}
		}
	}

	*out_number_of_requests = number_of_requests;
	return result;
}

void c_replication_entity_manager_view::process_incoming_request(s_replication_incoming_request *request)
{
	s_replication_entity_request_data *request_data = reinterpret_cast<s_replication_entity_request_data *>(request->storage);

	match_assert(THIS_FILE, 1396, m_initialized);
	match_assert(THIS_FILE, 1397, !m_fatal_error);
	match_assert(THIS_FILE, 1400, request);

	long entity_index = request->request_identifier;
	match_assert(THIS_FILE, 1402, entity_index!=NONE);
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 1404, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));

	switch (request->request_type)
	{
	case _replication_entity_packet_code_creation:
	case _replication_entity_packet_code_bulk_creation:
		bool creation_success;
		long i;
		byte table_seed;
		bool entity_available;
		s_replication_allocation_block *entity_blocks;
		creation_success = true;
		match_assert(THIS_FILE, 1414, request_data->entity_count>=1 && request_data->entity_count<=k_replication_entity_manager_maximum_collection_size);

		for (i = 0; i < request_data->entity_count; i++)
		{
			match_assert(THIS_FILE, 1424, request->block_count==2*request_data->entity_count);
			entity_blocks = &request->blocks[2 * i];
			entity_available = handle_incoming_creation(request_data->entity_indices[i], request_data->entity_types[i], entity_blocks);
			if (!entity_available)
			{
				if (request_data->entity_count > 1)
				{
					NETWORK_EVENT(_network_event_level_warning, ("replication:entity: [%d] creation of entities %d/0x%08X rejected due to entity %d/0x%08X unavailability", m_view_index, request_data->entity_count, request_data->entity_indices[0], i, request_data->entity_indices[i]));
				}
				creation_success = false;
			}
		}

		if (creation_success)
		{
			if (request_data->entity_count == 1)
			{
				m_entity_manager->process_creation(
					entity_index,
					request_data->entity_types[0],
					request_data->entity_update_masks[0],
					request->block_count,
					request->blocks);
			}
			else
			{
				m_entity_manager->process_bulk_creation(
					request_data->entity_count,
					request_data->entity_indices,
					request_data->entity_types,
					request_data->entity_update_masks,
					request->block_count,
					request->blocks);
			}

			for (i = 0; i < request_data->entity_count; i++)
			{
				set_state(request_data->entity_indices[i], _replication_entity_view_state_active);
			}
		}
		break;

	case _replication_entity_packet_code_deletion:
	case _replication_entity_packet_code_bulk_deletion:
		if (m_entity_data[absolute_index].state == _replication_entity_view_state_none)
		{
			table_seed = m_entity_manager->m_entity_data[absolute_index].seed;
			if (table_seed == ENTITY_INDEX_TO_SEED(entity_index))
			{
				NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] discarded entity deletion 0x%08X, duplicate deletion (manager seed %d)", m_view_index, entity_index, table_seed));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("replication:entity:[%d] discarded entity deletion 0x%08X, no such entity (manager seed %d)", m_view_index, entity_index, table_seed));
			}
		}
		else if (m_entity_data[absolute_index].entity_index != entity_index)
		{
			NETWORK_EVENT(_network_event_level_warning, ("replication:entity:[%d] discarded entity deletion 0x%08X, is actually 0x%08X", m_view_index, entity_index, m_entity_data[absolute_index].entity_index));
		}
		else if (m_entity_data[absolute_index].state != _replication_entity_view_state_active)
		{
			NETWORK_EVENT(_network_event_level_warning, ("replication:entity:[%d] discarded entity deletion 0x%08X, not active (%d)", m_view_index, entity_index, m_entity_data[absolute_index].state));
		}
		else if (request->request_type == _replication_entity_packet_code_deletion)
		{
			match_assert(THIS_FILE, 1500, request_data->entity_count==1);
			if (m_entity_manager->is_entity_collection_master(entity_index) ||
				m_entity_manager->is_entity_collection_slave(entity_index))
			{
				NETWORK_EVENT(_network_event_level_warning, ("replication:entity:[%d] discarded entity deletion 0x%08X, tried to individual-delete a collection", m_view_index, entity_index));
			}
			else
			{
				set_state(entity_index, _replication_entity_view_state_none);
				m_entity_manager->notify_delete_remote_entity(entity_index);
			}
		}
		else
		{
			match_assert(THIS_FILE, 1518, request_data->entity_count>=2 && request_data->entity_count<=k_replication_entity_manager_maximum_collection_size);
			if (!m_entity_manager->is_entity_collection_master(entity_index))
			{
				NETWORK_EVENT(_network_event_level_warning, ("replication:entity:[%d] discarded entity deletion 0x%08X, tried to bulk-delete an individual", m_view_index, entity_index));
			}
			else
			{
				long collection_indices[k_replication_entity_manager_maximum_collection_size];
				long count = m_entity_manager->build_entity_collection_indices(entity_index, collection_indices);
				if (request_data->entity_count != count ||
					csmemcmp(request_data->entity_indices, collection_indices, request_data->entity_count * sizeof(long)) != 0)
				{
					NETWORK_EVENT(_network_event_level_warning, ("replication:entity:[%d] discarded entity deletion 0x%08X, collection mismatch (%d/%d)", m_view_index, entity_index, request_data->entity_count, count));
				}
				else
				{
					for (long i = 0; i < request_data->entity_count; i++)
					{
						set_state(request_data->entity_indices[i], _replication_entity_view_state_none);
					}
					m_entity_manager->notify_delete_remote_entity_collection(request_data->entity_count, request_data->entity_indices);
				}
			}
		}
		break;

	case _replication_entity_packet_code_update:
		match_assert(THIS_FILE, 1558, request_data->entity_count==1);
		match_assert(THIS_FILE, 1559, request_data->entity_update_masks[0]!=0);
		m_entity_manager->process_update(
			entity_index,
			request_data->entity_update_masks[0],
			request->block_count,
			request->blocks);
		break;

	default:
		match_unreachable(THIS_FILE, 1564);
		break;
	}
}

bool c_replication_entity_manager_view::handle_incoming_creation(long entity_index, long entity_type, s_replication_allocation_block const *block)
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	bool entity_available = false;

	if (m_entity_data[absolute_index].state != _replication_entity_view_state_none)
	{
		long existing_entity_index = m_entity_data[absolute_index].entity_index;
		bool delete_existing_entity = true;
		byte existing_seed;
		byte incoming_seed;
		incoming_seed = static_cast<byte>(ENTITY_INDEX_TO_SEED(entity_index));
		existing_seed = static_cast<byte>(ENTITY_INDEX_TO_SEED(existing_entity_index));
		long seed_range = 1 << k_replication_entity_seed_bits;
		long seed_difference = (incoming_seed + seed_range) - existing_seed;

		if (seed_difference > seed_range / 2)
		{
			seed_difference -= seed_range;
		}

		if (seed_difference >= 0 && seed_difference < seed_range / 4)
		{
		}
		else if (seed_difference > (-seed_range) / 4)
		{
			NETWORK_EVENT(_network_event_level_warning, ("replication:entity: [%d] keeping existing entity 0x%08X and ignoring colliding creation of 0x%08X, seed delta %d", m_view_index, existing_entity_index, entity_index, seed_difference));
			delete_existing_entity = false;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("replication:entity: [%d] entity 0x%08X has colliding creation of 0x%08X, large seed delta %d", m_view_index, existing_entity_index, entity_index, seed_difference));
		}

		if (delete_existing_entity)
		{
			m_entity_manager->notify_entity_collision(existing_entity_index, entity_index, entity_type, block);
			if (m_entity_manager->is_entity_collection_master(existing_entity_index) ||
				m_entity_manager->is_entity_collection_slave(existing_entity_index))
			{
				long collection_indices[k_replication_entity_manager_maximum_collection_size];
				long collection_count;
				long i;
				if (m_entity_manager->is_entity_collection_master(existing_entity_index))
				{
					collection_count = m_entity_manager->build_entity_collection_indices(existing_entity_index, collection_indices);
				}
				else
				{
					collection_count = m_entity_manager->build_entity_collection_indices_from_slave(existing_entity_index, collection_indices);
				}

				for (i = 0; i < collection_count; i++)
				{
					set_state(collection_indices[i], _replication_entity_view_state_none);
				}
				m_entity_manager->notify_delete_remote_entity_collection(collection_count, collection_indices);
			}
			else
			{
				set_state(existing_entity_index, _replication_entity_view_state_none);
				m_entity_manager->notify_delete_remote_entity(existing_entity_index);
			}
			entity_available = true;
		}
	}
	else
	{
		entity_available = true;
	}

	if (entity_available)
	{
		match_assert(THIS_FILE, 1679, m_entity_data[absolute_index].entity_index==NONE);
		match_assert(THIS_FILE, 1680, m_entity_data[absolute_index].state==_replication_entity_view_state_none);
	}

	return entity_available;
}

void c_replication_entity_manager_view::notify_packet_acknowledged(long outgoing_packet_sequence_number)
{
}

void c_replication_entity_manager_view::notify_packet_retired(long outgoing_packet_sequence_number, bool delivered)
{
	match_assert(THIS_FILE, 1728, m_initialized);

	c_replication_entity_packet_record *packet_record;
	c_replication_entity_packet_record **packet_record_previous_next = &m_packet_list;
	packet_record = *packet_record_previous_next;

	while (packet_record != NULL)
	{
		if (packet_record->m_packet_sequence_number == outgoing_packet_sequence_number)
		{
			break;
		}
		packet_record_previous_next = &packet_record->m_packet_next;
		packet_record = *packet_record_previous_next;
	}

	if (packet_record != NULL)
	{
		NETWORK_EVENT(_network_event_level_verbose, ("replication:entity:[%d] packet_retired %d found", m_view_index, outgoing_packet_sequence_number));

		c_replication_entity_update_record *update_record = packet_record->m_update_list;
		while (update_record != NULL)
		{
			c_replication_entity_packet_record *previous_packet_record;
			long entity_index = update_record->m_entity_index;
			long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
			c_replication_entity_update_record *update_record_next = update_record->m_packet_next;

			match_assert(THIS_FILE, 1771, m_entity_data[absolute_index].entity_index==entity_index);
			s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

			if (!delivered)
			{
				unsigned long update_mask = update_record->m_update_mask;
				c_replication_entity_packet_record *next_packet_record = packet_record->m_packet_next;
				while (next_packet_record != NULL)
				{
					c_replication_entity_update_record *next_update_record = next_packet_record->m_update_list;
					while (next_update_record != NULL)
					{
						if (next_update_record->m_entity_index == entity_index)
						{
							update_mask &= ~next_update_record->m_update_mask;
						}
						next_update_record = next_update_record->m_packet_next;
					}
					next_packet_record = next_packet_record->m_packet_next;
				}

				if (update_mask != 0 &&
					m_entity_data[absolute_index].update_mask == 0 &&
					m_entity_data[absolute_index].state == _replication_entity_view_state_active &&
					!TEST_BIT(entity->deletion_mask, m_view_index))
				{
					m_statistics.updates_pending++;
					match_assert(THIS_FILE, 1811, m_statistics.updates_pending<=k_replication_entity_table_length);
				}
				m_entity_data[absolute_index].update_mask |= update_mask;
			}
			else
			{
				m_statistics.updates_sent++;
			}

			previous_packet_record = m_packet_list;
			while (previous_packet_record != NULL)
			{
				if (previous_packet_record == packet_record)
				{
					break;
				}
				c_replication_entity_update_record *previous_update_record = previous_packet_record->m_update_list;
				previous_packet_record = previous_packet_record->m_packet_next;

				while (previous_update_record != NULL)
				{
					if (previous_update_record->m_entity_index == entity_index)
					{
						match_assert(THIS_FILE, 1842, previous_update_record!=update_record);
						if (previous_update_record->m_entity_next == update_record)
						{
							previous_update_record->m_entity_next = update_record->m_entity_next;
							previous_packet_record = NULL;
							break;
						}
					}
					previous_update_record = previous_update_record->m_packet_next;
				}
			}

			delete update_record;
			update_record = update_record_next;
		}

		c_replication_entity_status_record *status_record = packet_record->m_status_list;
		while (status_record != NULL)
		{
			long entity_index = status_record->m_entity_index;
			long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
			c_replication_entity_status_record *status_record_next = status_record->m_packet_next;

			match_assert(THIS_FILE, 1873, m_entity_data[absolute_index].entity_index==entity_index);
			s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

			if (status_record->m_type == _replication_entity_status_type_creation)
			{
				match_assert(THIS_FILE, 1878, m_entity_data[absolute_index].state==_replication_entity_view_state_replicating);
				if (!delivered)
				{
					if (TEST_BIT(entity->deletion_mask, m_view_index))
					{
						match_assert(THIS_FILE, 1892, TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
						set_state(entity_index, _replication_entity_view_state_active);
						NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity creation undelivered, entity is now active and marked for deletion 0x%08X", m_view_index, entity_index));
					}
					else
					{
						set_state(entity_index, _replication_entity_view_state_ready);
						NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity creation undelivered, back to ready 0x%08X", m_view_index, entity_index));
					}
				}
				else
				{
					set_state(entity_index, _replication_entity_view_state_active);
					m_statistics.creations_sent++;
					NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity is active%s 0x%08X", m_view_index, TEST_BIT(entity->deletion_mask, m_view_index) ? " (and marked for deletion)" : "", entity_index));
				}
			}
			else
			{
				match_assert(THIS_FILE, 1914, status_record->m_type==_replication_entity_status_type_deletion);
				match_assert(THIS_FILE, 1915, m_entity_data[absolute_index].state==_replication_entity_view_state_deleting);
				match_assert(THIS_FILE, 1916, TEST_BIT(entity->deletion_mask, m_view_index));
				if (!delivered)
				{
					set_state(entity_index, _replication_entity_view_state_active);
					NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity deletion undelivered, set back to active 0x%08X", m_view_index, entity_index));
				}
				else
				{
					set_state(entity_index, _replication_entity_view_state_none);
					SET_FLAG(entity->deletion_mask, m_view_index, false);
					m_entity_manager->acknowledge_entity_deletion(m_view_index, entity_index);
					m_statistics.deletions_sent++;
					NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity deleted 0x%08X", m_view_index, entity_index));
				}
			}

			delete status_record;
			status_record = status_record_next;
		}

		*packet_record_previous_next = packet_record->m_packet_next;
		delete packet_record;
	}
}

#ifdef DEBUG
void c_replication_entity_manager_view::validate() const
{
	c_replication_entity_packet_record *packet_record = m_packet_list;
	match_assert(THIS_FILE, 1955, m_initialized);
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
	match_assert(THIS_FILE, 1975, m_entity_data[absolute_index].state==_replication_entity_view_state_none);
	set_state(entity_index, _replication_entity_view_state_ready);
}

void c_replication_entity_manager_view::mark_entity_for_deletion(long entity_index)
{
	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	s_replication_entity_view_data *view_entity = &m_entity_data[absolute_index];

	match_assert(THIS_FILE, 1991, view_entity->state!=_replication_entity_view_state_none && view_entity->state!=_replication_entity_view_state_deleting);
	match_assert(THIS_FILE, 1992, !TEST_BIT(entity->deletion_mask, m_view_index));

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
				match_assert(THIS_FILE, 2024, m_statistics.updates_pending>=0);
			}
			m_statistics.deletions_pending++;
		}
	}
}

bool c_replication_entity_manager_view::entity_is_active(long entity_index) const
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	bool active = false;

	match_assert(THIS_FILE, 2040, m_entity_manager);

	if (absolute_index >= 0 &&
		absolute_index < NUMBEROF(m_entity_data) &&
		m_entity_data[absolute_index].entity_index == entity_index)
	{
		match_assert(THIS_FILE, 2047, TEST_BIT(m_entity_manager->m_entity_data[absolute_index].flags, _replication_entity_allocated_flag));
		match_assert(THIS_FILE, 2048, m_entity_manager->m_entity_data[absolute_index].seed==ENTITY_INDEX_TO_SEED(entity_index));

		if (m_entity_manager->is_entity_local(entity_index))
		{
			active = (m_entity_data[absolute_index].state == _replication_entity_view_state_active &&
				!m_entity_manager->is_entity_being_deleted(entity_index));
		}
		else
		{
			active = true;
		}
	}

	return active;
}

bool c_replication_entity_manager_view::entity_is_marked_for_deletion(long entity_index) const
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	bool marked_for_deletion = false;

	match_assert(THIS_FILE, 2073, m_entity_manager);

	if (absolute_index >= 0 &&
		absolute_index < NUMBEROF(m_entity_data) &&
		m_entity_data[absolute_index].entity_index == entity_index)
	{
		match_assert(THIS_FILE, 2080, TEST_BIT(m_entity_manager->m_entity_data[absolute_index].flags, _replication_entity_allocated_flag));
		match_assert(THIS_FILE, 2081, m_entity_manager->m_entity_data[absolute_index].seed==ENTITY_INDEX_TO_SEED(entity_index));

		if (m_entity_manager->is_entity_local(entity_index))
		{
			marked_for_deletion = m_entity_manager->is_entity_being_deleted(entity_index);
		}
	}

	return marked_for_deletion;
}

void c_replication_entity_manager_view::start_replication()
{
	match_assert(THIS_FILE, 2217, !m_replicating);
	m_replicating = true;
}

void c_replication_entity_manager_view::stop_replication()
{
	match_assert(THIS_FILE, 2224, m_replicating);
	m_replicating = false;
}

s_replication_entity_view_data *c_replication_entity_manager_view::get_entity(long entity_index)
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 2097, m_entity_data[absolute_index].entity_index==entity_index);
	match_assert(THIS_FILE, 2098, TEST_BIT(m_entity_manager->m_entity_data[absolute_index].flags, _replication_entity_allocated_flag));
	match_assert(THIS_FILE, 2099, m_entity_manager->m_entity_data[absolute_index].seed==ENTITY_INDEX_TO_SEED(entity_index));
	return &m_entity_data[absolute_index];
}

void c_replication_entity_manager_view::set_state(long entity_index, long state)
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 2111, absolute_index>=0 && absolute_index<k_replication_entity_table_length);

	if (state != m_entity_data[absolute_index].state)
	{
		s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

		if (m_entity_data[absolute_index].state == _replication_entity_view_state_ready)
		{
			m_statistics.creations_pending--;
			match_assert(THIS_FILE, 2123, m_statistics.creations_pending>=0);
		}
		else if (m_entity_data[absolute_index].state == _replication_entity_view_state_active)
		{
			if (TEST_BIT(entity->deletion_mask, m_view_index))
			{
				m_statistics.deletions_pending--;
				match_assert(THIS_FILE, 2131, m_statistics.deletions_pending>=0);
			}
			else if (m_entity_data[absolute_index].update_mask != 0)
			{
				m_statistics.updates_pending--;
				match_assert(THIS_FILE, 2136, m_statistics.updates_pending>0);
			}
		}

		if (state == _replication_entity_view_state_ready)
		{
			m_statistics.creations_pending++;
			match_assert(THIS_FILE, 2144, m_statistics.creations_pending<=k_replication_entity_table_length);
		}
		else if (state == _replication_entity_view_state_active)
		{
			if (TEST_BIT(entity->deletion_mask, m_view_index))
			{
				m_statistics.deletions_pending++;
				match_assert(THIS_FILE, 2152, m_statistics.deletions_pending<=k_replication_entity_table_length);
			}
			else if (m_entity_data[absolute_index].update_mask != 0)
			{
				m_statistics.updates_pending++;
				match_assert(THIS_FILE, 2157, m_statistics.updates_pending<=k_replication_entity_table_length);
			}
		}

		if (state == _replication_entity_view_state_none)
		{
			match_assert(THIS_FILE, 2166, m_entity_data[absolute_index].state!=_replication_entity_view_state_none);
			m_entity_data[absolute_index].entity_index = NONE;

			if (m_first_active_entity_absolute_index == absolute_index)
			{
				m_first_active_entity_absolute_index = m_entity_data[absolute_index].next_active_entity_absolute_index;
			}
			else
			{
				long previous_entity_index;
				for (previous_entity_index = 0; previous_entity_index < k_replication_entity_table_length; previous_entity_index++)
				{
					if (m_entity_data[previous_entity_index].next_active_entity_absolute_index == absolute_index)
					{
						m_entity_data[previous_entity_index].next_active_entity_absolute_index = m_entity_data[absolute_index].next_active_entity_absolute_index;
						break;
					}
				}
				match_assert(THIS_FILE, 2185, previous_entity_index!=k_replication_entity_table_length);
			}

			m_entity_data[absolute_index].next_active_entity_absolute_index = NONE;
			m_entity_data[absolute_index].flags = 0;
		}
		else if (m_entity_data[absolute_index].state == _replication_entity_view_state_none)
		{
			m_entity_data[absolute_index].entity_index = entity_index;
			m_entity_data[absolute_index].update_mask = 0;
			m_entity_data[absolute_index].update_timestamp = 0;
			m_entity_data[absolute_index].next_active_entity_absolute_index = static_cast<short>(m_first_active_entity_absolute_index);
			m_first_active_entity_absolute_index = absolute_index;
		}
		else
		{
			match_assert(THIS_FILE, 2204, m_entity_data[absolute_index].state!=_replication_entity_view_state_none);
			match_assert(THIS_FILE, 2205, m_entity_data[absolute_index].entity_index==entity_index);
		}

		m_entity_data[absolute_index].state = static_cast<short>(state);
	}
}
