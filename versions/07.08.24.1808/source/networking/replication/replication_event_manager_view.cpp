/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_event.h"
#include "networking/replication/replication_event_manager.h"
#include "networking/replication/replication_event_manager_view.h"
#include "simulation/simulation_type_collection.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\replication\\replication_event_manager_view.cpp"

/* ---------- types */

struct s_replication_event_request_data
{
	long entity_reference_indices[k_event_entity_reference_count];
};

/* ---------- public code */

void c_replication_event_manager_view::initialize(long view_index, c_replication_event_manager *event_manager)
{
	match_assert(THIS_FILE, 37, !m_initialized);
	m_view_index = view_index;
	m_event_manager = event_manager;
	m_packet_list = NULL;
	m_packet_list_length = 0;
	m_initialized = true;
	m_fatal_error = false;
	m_statistics.events_pending = 0;
	m_statistics.events_sent = 0;
	m_statistics.events_in_transit = 0;
}

void c_replication_event_manager_view::reset()
{
	c_replication_outgoing_event *event;
	c_packet_record *packet_record = m_packet_list;
	m_packet_list = NULL;

	while (packet_record != NULL)
	{
		c_packet_record *packet_record_next = packet_record->m_next;
		c_event_record *outgoing_event_record = packet_record->m_event_list;

		while (outgoing_event_record != NULL)
		{
			c_event_record *outgoing_event_record_next = outgoing_event_record->m_next;
			event = outgoing_event_record->m_event;

			match_assert(THIS_FILE, 76, event->get_pending_acknowledgement_bit(m_view_index));
			event->clear_pending_acknowledgement_bit(m_view_index);
			delete outgoing_event_record;

			outgoing_event_record = outgoing_event_record_next;
		}

		delete packet_record;
		packet_record = packet_record_next;
	}

	event = m_event_manager->get_first_outgoing_event();

	while (event != NULL)
	{
		c_replication_outgoing_event *event_next = event->m_next;

		match_assert(THIS_FILE, 95, !event->get_pending_acknowledgement_bit(m_view_index));
		if (event->get_outgoing_bit(m_view_index))
		{
			m_event_manager->notify_outgoing_event_retired(m_view_index, event, false);
		}

		event = event_next;
	}

	m_statistics.events_pending = 0;
	m_statistics.events_sent = 0;
	m_statistics.events_in_transit = 0;
}

void c_replication_event_manager_view::destroy()
{
	match_assert(THIS_FILE, 113, m_initialized);
	reset();
	match_assert(THIS_FILE, 119, m_packet_list==NULL);

#ifdef DEBUG
	c_replication_outgoing_event *event = m_event_manager->get_first_outgoing_event();

	while (event != NULL)
	{
		c_replication_outgoing_event *event_next = event->m_next;

		match_assert(THIS_FILE, 131, !event->get_outgoing_bit(m_view_index));
		match_assert(THIS_FILE, 132, !event->get_pending_acknowledgement_bit(m_view_index));

		event = event_next;
	}
#endif

	m_initialized = false;
}

void c_replication_event_manager_view::send_event(c_replication_outgoing_event *event)
{
	match_assert(THIS_FILE, 146, m_initialized);
	match_assert(THIS_FILE, 147, event);
	match_assert(THIS_FILE, 148, !event->get_outgoing_bit(m_view_index));
	match_assert(THIS_FILE, 149, !event->get_pending_acknowledgement_bit(m_view_index));

	event->set_outgoing_bit(m_view_index);
	m_statistics.events_pending++;
}

bool c_replication_event_manager_view::has_data_to_transmit()
{
	return m_statistics.events_pending > 0;
}

long c_replication_event_manager_view::build_outgoing_requests(void const *telemetry_data, long maximum_number_of_requests, s_replication_outgoing_request *requests)
{
	long number_of_requests = 0;

	match_assert(THIS_FILE, 169, m_initialized);

#ifdef DEBUG
	{
		long events_in_transit = 0;
		long events_pending = 0;
		c_replication_outgoing_event *event = m_event_manager->get_first_outgoing_event();

		while (event != NULL)
		{
			if (event->get_outgoing_bit(m_view_index))
			{
				if (event->get_pending_acknowledgement_bit(m_view_index))
				{
					events_in_transit++;
				}
				else
				{
					events_pending++;
				}
			}
			else
			{
				match_assert(THIS_FILE, 194, !event->get_pending_acknowledgement_bit(m_view_index));
			}
			event = event->m_next;
		}

		match_assert(THIS_FILE, 199, events_in_transit==m_statistics.events_in_transit);
		match_assert(THIS_FILE, 200, events_pending==m_statistics.events_pending);
	}
#endif

	{
		c_replication_outgoing_event *event = m_event_manager->get_first_outgoing_event();

		while (event != NULL)
		{
			c_replication_outgoing_event *next_event = event->m_next;

			if (number_of_requests >= maximum_number_of_requests)
			{
				break;
			}

			if (event->get_outgoing_bit(m_view_index) && !event->get_pending_acknowledgement_bit(m_view_index))
			{
				if (event->m_cancel_timer_milliseconds != NONE && network_time_since(event->m_timestamp) >= event->m_cancel_timer_milliseconds)
				{
					m_statistics.events_pending--;
					m_event_manager->notify_outgoing_event_retired(m_view_index, event, false);
				}
				else
				{
					real priority;
					long required_bits;
					m_event_manager->calculate_requirements(event, telemetry_data, &priority, &required_bits);
					if (priority > 0.0f)
					{
						s_replication_outgoing_request *request = &requests[number_of_requests++];
						match_assert(THIS_FILE, 239, number_of_requests<=maximum_number_of_requests);

						required_bits += k_simulation_event_type_bits + 1;
						for (long entity_reference = 0; entity_reference < k_event_entity_reference_count; entity_reference++)
						{
							required_bits++;
							if (event->get_entity_reference(entity_reference) != NONE)
							{
								required_bits += k_replication_entity_index_encoding_bits;
							}
						}

						request->client_index = m_client_index;
						request->priority = priority;
						request->request_identifier = (long)event;
						request->request_type = NONE;
						request->minimum_bits_required = required_bits;
					}
					else
					{
						long event_lifespan_msec = network_time_since(event->m_timestamp);
						if (event_lifespan_msec >= g_network_configuration.replication.event_manager_view.replication_event_maximum_blocked_time && event->m_cancel_timer_milliseconds == NONE)
						{
							static c_network_event network_event;
							if (network_event.query(_network_event_level_error))
							{
								network_event.generate("replication:event: event type %d is blocked (views [0x%08X] priority [%f] lifespan [%d>%dms]) without a cancel timer, killing",
									event->get_type(), event->get_outgoing_mask(), priority, event_lifespan_msec, g_network_configuration.replication.event_manager_view.replication_event_maximum_blocked_time);
							}
							event->timeout();
						}
					}
				}
			}

			event = next_event;
		}
	}

	return number_of_requests;
}

void c_replication_event_manager_view::write_request_description_to_string(s_replication_outgoing_request const *request, void const *telemetry_data, long buffer_length, char *buffer)
{
	c_replication_outgoing_event *event = (c_replication_outgoing_event *)request->request_identifier;
	long time_since_posted = network_time_since(event->m_timestamp);
	char client_description_buffer[1024];

	m_event_manager->write_description_to_string(event, telemetry_data, NUMBEROF(client_description_buffer), client_description_buffer);
	csnzprintf(buffer, buffer_length, "event:time=%d:%s", time_since_posted, client_description_buffer);
}

long c_replication_event_manager_view::terminator_required_bits() const
{
	return 1;
}

void c_replication_event_manager_view::write_to_packet(long request_identifier, long request_type, void const *telemetry_data, long packet_sequence_number, c_bitstream *packet, long must_leave_space_bits)
{
	c_packet_record *packet_record = NULL;

	match_assert(THIS_FILE, 317, m_initialized);
	match_assert(THIS_FILE, 318, packet_sequence_number!=NONE);

	if (m_packet_list != NULL && m_packet_list->m_packet_sequence_number == packet_sequence_number)
	{
		packet_record = m_packet_list;
	}

	if (!m_fatal_error && packet_record == NULL)
	{
		packet_record = new c_packet_record;
		if (packet_record != NULL)
		{
			packet_record->m_next = m_packet_list;
			m_packet_list = packet_record;
			m_packet_list_length++;
			packet_record->m_event_list = NULL;
			packet_record->m_packet_sequence_number = packet_sequence_number;
		}
		else
		{
			static c_network_event network_event;
			if (network_event.query(_network_event_level_error))
			{
				char heapbuf[1024];
				network_event.generate("replication:event: OUT OF MEMORY allocating outgoing packet record [%s]",
					network_heap_describe(heapbuf, NUMBEROF(heapbuf)));
			}
			m_fatal_error = true;
		}
	}

	if (!m_fatal_error && packet_record != NULL)
	{
		c_replication_outgoing_event *event = (c_replication_outgoing_event *)request_identifier;

		match_assert(THIS_FILE, 361, event->get_outgoing_bit(m_view_index));
		match_assert(THIS_FILE, 362, !event->get_pending_acknowledgement_bit(m_view_index));

		c_event_record *outgoing_event_record = new c_event_record;
		if (outgoing_event_record != NULL)
		{
			packet->push_position();
			packet->write_bool("event-exists", true);
			packet->write_integer("event-type", event->get_type(), k_simulation_event_type_bits);

			for (long entity_reference = 0; entity_reference < k_event_entity_reference_count; entity_reference++)
			{
				long entity_index = event->get_entity_reference(entity_reference);
				packet->write_bool("entity-reference-exists", entity_index != NONE);
				if (entity_index != NONE)
				{
					replication_entity_index_encode(packet, entity_index);
				}
			}

			if (event->get_payload_size() > 0)
			{
				m_event_manager->write_outgoing_event(event->get_type(), event->get_payload_size(), event->get_payload_data(), packet);
			}

			if (packet->get_space_left_in_bits() >= must_leave_space_bits)
			{
				packet->pop_position(false);

				outgoing_event_record->m_next = packet_record->m_event_list;
				packet_record->m_event_list = outgoing_event_record;
				outgoing_event_record->m_event = event;

				m_statistics.events_pending--;
				m_statistics.events_in_transit++;
				event->set_pending_acknowledgement_bit(m_view_index);
			}
			else
			{
				packet->pop_position(true);
				delete outgoing_event_record;
			}
		}
		else
		{
			static c_network_event network_event;
			if (network_event.query(_network_event_level_error))
			{
				char heapbuf[1024];
				network_event.generate("replication:event: OUT OF MEMORY allocating outgoing event record [%s]",
					network_heap_describe(heapbuf, NUMBEROF(heapbuf)));
			}
			m_fatal_error = true;
		}
	}
}

void c_replication_event_manager_view::write_terminator_to_packet(long packet_sequence_number, c_bitstream *packet)
{
	match_assert(THIS_FILE, 438, m_initialized);
	packet->write_bool("event-exists", false);
}

long c_replication_event_manager_view::read_from_packet(long packet_sequence_number, c_bitstream *packet, long maximum_number_of_requests, s_replication_incoming_request *requests, long *out_number_of_requests)
{
	long result = _network_read_result_ok;
	long number_of_requests = 0;

	match_assert(THIS_FILE, 454, m_initialized);

	if (m_fatal_error)
	{
		result = _network_read_result_discard;
	}

	while (result == _network_read_result_ok)
	{
		if (!packet->read_bool("event-exists"))
		{
			break;
		}
		if (number_of_requests >= maximum_number_of_requests)
		{
			NETWORK_EVENT(_network_event_level_error, ("replication:event:read_from_packet: ran out of requests"));
			result = _network_read_result_corrupt;
			break;
		}

		long event_type = packet->read_integer("event-type", k_simulation_event_type_bits);
		if (event_type >= 0 && event_type < k_replication_event_maximum_type_count)
		{
			s_replication_allocation_block event_blocks[1];
			long event_block_count = 0;
			s_replication_event_request_data request_data;

			for (long reference_num = 0; reference_num < k_event_entity_reference_count; reference_num++)
			{
				if (packet->read_bool("entity-reference-exists"))
				{
					replication_entity_index_decode(packet, &request_data.entity_reference_indices[reference_num]);
				}
				else
				{
					request_data.entity_reference_indices[reference_num] = NONE;
				}
			}

			result = m_event_manager->read_incoming_event(event_type, request_data.entity_reference_indices, 1, &event_block_count, event_blocks, packet);
			if (result == _network_read_result_ok)
			{
				s_replication_incoming_request *request = &requests[number_of_requests++];
				match_assert(THIS_FILE, 507, number_of_requests<=maximum_number_of_requests);

				request->request_identifier = NONE;
				request->request_type = event_type;
				request->block_count = event_block_count;
				if (event_block_count > 0)
				{
					match_assert(THIS_FILE, 518, event_block_count<=NUMBEROF(request->blocks) && event_block_count<=_countof(event_blocks));
					csmemcpy(request->blocks, event_blocks, event_block_count * sizeof(s_replication_allocation_block));
				}
				match_assert(THIS_FILE, 522, sizeof(request_data)<=sizeof(request->storage));
				csmemcpy(request->storage, &request_data, sizeof(request_data));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("replication:event:read_from_packet: unknown event type %d", event_type));
			result = _network_read_result_corrupt;
		}
	}

	*out_number_of_requests = number_of_requests;
	return result;
}

void c_replication_event_manager_view::process_incoming_request(s_replication_incoming_request *request)
{
	s_replication_event_request_data *request_data = (s_replication_event_request_data *)request->storage;

	match_assert(THIS_FILE, 544, m_initialized);
	match_assert(THIS_FILE, 545, !m_fatal_error);

	m_event_manager->process_incoming_event(request->request_type, request_data->entity_reference_indices, request->block_count, request->blocks);
}

void c_replication_event_manager_view::notify_packet_acknowledged(long outgoing_packet_sequence_number)
{
	mark_packet_delivered(outgoing_packet_sequence_number, true);
}

void c_replication_event_manager_view::notify_packet_retired(long outgoing_packet_sequence_number, bool delivered)
{
	mark_packet_delivered(outgoing_packet_sequence_number, delivered);
}

void c_replication_event_manager_view::mark_packet_delivered(long outgoing_packet_sequence_number, bool delivered)
{
	match_assert(THIS_FILE, 579, m_initialized);

	c_packet_record **packet_record_previous_next = &m_packet_list;
	c_packet_record *packet_record = *packet_record_previous_next;

	while (packet_record != NULL)
	{
		if (packet_record->m_packet_sequence_number == outgoing_packet_sequence_number)
		{
			break;
		}
		packet_record_previous_next = &packet_record->m_next;
		packet_record = *packet_record_previous_next;
	}

	if (packet_record != NULL)
	{
		c_event_record *outgoing_event_record = packet_record->m_event_list;

		while (outgoing_event_record != NULL)
		{
			c_replication_outgoing_event *event = outgoing_event_record->m_event;
			c_event_record *outgoing_event_record_next = outgoing_event_record->m_next;

			match_assert(THIS_FILE, 608, event->get_outgoing_bit(m_view_index));
			match_assert(THIS_FILE, 609, event->get_pending_acknowledgement_bit(m_view_index));
			match_assert(THIS_FILE, 610, m_statistics.events_in_transit>0);

			event->clear_pending_acknowledgement_bit(m_view_index);
			m_statistics.events_in_transit--;

			if (!delivered)
			{
				m_statistics.events_pending++;
			}
			else
			{
				m_statistics.events_sent++;
				m_event_manager->notify_outgoing_event_retired(m_view_index, event, true);
			}

			delete outgoing_event_record;
			outgoing_event_record = outgoing_event_record_next;
		}

		*packet_record_previous_next = packet_record->m_next;
		match_assert(THIS_FILE, 636, m_packet_list_length>0);
		m_packet_list_length--;
		delete packet_record;
	}
}

#ifdef DEBUG
void c_replication_event_manager_view::validate() const
{
	c_packet_record *packet_record = m_packet_list;
	long packet_count = 0;

	match_assert(THIS_FILE, 651, m_initialized);

	while (packet_record != NULL)
	{
		packet_count++;
		packet_record->validate();
		packet_record = packet_record->m_next;
	}

	match_assert(THIS_FILE, 659, packet_count==m_packet_list_length);
}
#endif
