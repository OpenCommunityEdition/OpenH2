/* ---------- headers */

#include "cseries/cseries.h"
#include "math/random_math.h"
#include "networking/network_event.h"
#include "networking/network_memory.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_event.h"
#include "networking/replication/replication_event_manager.h"
#include "networking/replication/replication_scheduler.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_event_handler.h"
#include "simulation/simulation_priority.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_world.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\simulation\\simulation_event_handler.cpp"

/* ---------- public code */

void c_simulation_event_handler::initialize(c_simulation_world *world, c_replication_event_manager *event_manager, c_simulation_type_collection *type_collection, c_simulation_entity_database *entity_database)
{
	match_assert(THIS_FILE, 32, !m_initialized);
	match_assert(THIS_FILE, 33, world);
	match_assert(THIS_FILE, 34, event_manager);
	match_assert(THIS_FILE, 35, type_collection);
	match_assert(THIS_FILE, 36, entity_database);

	m_world = world;
	m_event_manager = event_manager;
	m_type_collection = type_collection;
	m_entity_database = entity_database;
	m_event_manager->register_client(this);
	m_initialized = true;
}

void c_simulation_event_handler::reset()
{
}

void c_simulation_event_handler::destroy()
{
	match_assert(THIS_FILE, 64, m_initialized);

	m_event_manager->deregister_client(this);
	m_world = NULL;
	m_event_manager = NULL;
	m_type_collection = NULL;
	m_initialized = false;
}

char const *c_simulation_event_handler::get_event_type_name(long event_type) const
{
	match_assert(THIS_FILE, 83, m_initialized);
	match_assert(THIS_FILE, 84, m_type_collection);

	return m_type_collection->get_event_type_name(event_type);
}

long c_simulation_event_handler::read_incoming_event(long event_type, long const *entity_reference_indices, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet)
{
	void *payload = NULL;
	long result = _network_read_result_ok;

	if (event_type >= 0 && event_type < m_type_collection->get_event_definition_count())
	{
		c_simulation_event_definition *event_definition = m_type_collection->get_event_definition(event_type);
		long payload_size = event_definition->payload_size();
		if (payload_size > 0)
		{
			payload = network_heap_allocate_block(THIS_FILE, 111, _network_memory_block_simulation_event, payload_size);
			if (payload != NULL)
			{
				bandwidth_profiler_record_push(_bandwidth_usage_type_simulation_event, packet);
				if (event_definition->event_payload_decode(payload_size, payload, packet))
				{
					match_assert(THIS_FILE, 121, block_count);
					match_assert(THIS_FILE, 122, *block_count<maximum_block_count);

					s_replication_allocation_block *payload_block = &blocks[(*block_count)++];
					payload_block->block_size = (short)payload_size;
					payload_block->block_type = _network_memory_block_simulation_event;
					payload_block->block_data = payload;
					payload = NULL;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:event: event type %d/%s payload [%d] bytes failed to decode", event_type, event_definition->event_type_name(), payload_size));
					result = _network_read_result_corrupt;
				}
				bandwidth_profiler_record_pop(_bandwidth_usage_type_simulation_event, packet);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:event: OUT OF MEMORY allocating event type %d/%s payload [%d] bytes", event_type, event_definition->event_type_name(), payload_size));
				result = _network_read_result_discard;
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:event: unknown event type %d, failed to read event", event_type));
		result = _network_read_result_corrupt;
	}

	if (payload != NULL)
	{
		network_heap_free_block(THIS_FILE, 161, _network_memory_block_simulation_event, payload);
		payload = NULL;
	}

	return result;
}

void c_simulation_event_handler::process_incoming_event(long event_type, long const *entity_reference_indices, long block_count, s_replication_allocation_block *blocks)
{
	match_assert(THIS_FILE, 181, event_type>=0 && event_type<m_type_collection->get_event_definition_count());
	match_assert(THIS_FILE, 182, entity_reference_indices);

	c_simulation_event_definition *event_definition = m_type_collection->get_event_definition(event_type);
	match_assert(THIS_FILE, 185, event_definition);

	long reference_count = event_definition->number_of_entity_references();
	long const *references = reference_count > 0 ? entity_reference_indices : NULL;
	long payload_size;
	void *payload;
	if (event_definition->payload_size() > 0)
	{
		s_replication_allocation_block *payload_block = blocks;
		match_assert(THIS_FILE, 194, block_count==1);
		match_assert(THIS_FILE, 195, payload_block->block_size==event_definition->payload_size());
		match_assert(THIS_FILE, 196, payload_block->block_type==_network_memory_block_simulation_event);
		match_assert(THIS_FILE, 197, payload_block->block_data!=NULL);

		payload_size = payload_block->block_size;
		payload = payload_block->block_data;
		payload_block->block_data = NULL;
	}
	else
	{
		match_assert(THIS_FILE, 206, block_count==0);

		payload_size = 0;
		payload = NULL;
	}

	random_seed_allow_use();
	event_definition->apply_game_event(reference_count, references, payload_size, payload);
	random_seed_disallow_use();

	if (payload != NULL)
	{
		network_heap_free_block(THIS_FILE, 220, _network_memory_block_simulation_event, payload);
		payload = NULL;
	}
}

void c_simulation_event_handler::write_outgoing_event(long event_type, long payload_size, void const *payload, c_bitstream *packet)
{
	c_simulation_event_definition *event_definition = m_type_collection->get_event_definition(event_type);
	match_assert(THIS_FILE, 236, payload_size==event_definition->payload_size());

	event_definition->event_payload_encode(payload_size, payload, packet);
}

void c_simulation_event_handler::calculate_requirements(c_replication_outgoing_event *event, void const *in_telemetry_data, real *priority, long *minimum_required_bits)
{
	c_simulation_event_definition *event_definition = m_type_collection->get_event_definition(event->get_type());
	s_simulation_view_telemetry_data const *telemetry_data = (s_simulation_view_telemetry_data const *)in_telemetry_data;
	bool event_can_be_transmitted = true;

	match_assert(THIS_FILE, 252, telemetry_data);
	match_assert(THIS_FILE, 253, telemetry_data->provider);
	match_assert(THIS_FILE, 254, event->get_payload_size()==event_definition->payload_size());

	{
		long reference_count = event_definition->number_of_entity_references();
		for (long reference_num = 0; reference_num < reference_count; reference_num++)
		{
			long entity_index = event->get_entity_reference(reference_num);
			if (entity_index != NONE && !telemetry_data->provider->entity_is_active(entity_index))
			{
				if (event_definition->reference_delays_entity_deletion() && telemetry_data->provider->entity_is_marked_for_deletion(entity_index))
				{
					// the entity stays until this event no longer references it
				}
				else
				{
					event_can_be_transmitted = false;
					break;
				}
			}
		}
	}

	event_can_be_transmitted = event_can_be_transmitted && event_definition->event_can_be_transmitted(event, telemetry_data);
	if (event_can_be_transmitted)
	{
		event_definition->minimum_required_bits(event, telemetry_data, minimum_required_bits);
		*priority = simulation_calculate_event_priority(event_definition, event, telemetry_data);
	}
	else
	{
		*priority = 0.0f;
		*minimum_required_bits = 0;
	}
}

void c_simulation_event_handler::write_description_to_string(c_replication_outgoing_event const *event, void const *in_telemetry_data, long buffer_length, char *buffer)
{
	long event_type = event->get_type();
	c_simulation_event_definition *event_definition = m_type_collection->get_event_definition(event_type);
	s_simulation_view_telemetry_data const *telemetry_data = (s_simulation_view_telemetry_data const *)in_telemetry_data;
	real zero_relevance_distance = simulation_get_event_zero_relevance_distance(event_definition);

	match_assert(THIS_FILE, 316, event->get_payload_size()==event_definition->payload_size());

	event_definition->write_description_to_string(event, telemetry_data, zero_relevance_distance, buffer_length, buffer);
}

void c_simulation_event_handler::notify_outgoing_event_retired(c_replication_outgoing_event const *event)
{
	c_simulation_event_definition *event_definition = m_type_collection->get_event_definition(event->get_type());
	match_assert(THIS_FILE, 329, event_definition);

	if (event_definition->reference_delays_entity_deletion())
	{
		for (long reference_num = 0; reference_num < k_event_entity_reference_count; reference_num++)
		{
			long entity_index = event->get_entity_reference(reference_num);
			if (entity_index != NONE)
			{
				m_entity_database->event_reference_remove(entity_index, event);
			}
		}
	}
}

void c_simulation_event_handler::send_event(long event_type, long entity_reference_count, long *entity_reference_indices, unsigned long send_machine_mask, long event_payload_size, void const *event_payload, long cancel_timer_milliseconds) const
{
	unsigned long outgoing_view_mask = 0;
	bool success = true;

	match_assert(THIS_FILE, 363, m_world);
	match_assert(THIS_FILE, 364, m_world->is_distributed());

	{
		s_simulation_world_view_iterator iterator;
		c_simulation_view *view;

		m_world->iterator_begin(&iterator, UNSIGNED_LONG_MAX);
		while (m_world->iterator_next(&iterator, &view))
		{
			match_assert(THIS_FILE, 374, view);
			if (view->established())
			{
				long machine_index = view->get_machine_index();
				if (machine_index >= 0 && machine_index < k_network_maximum_machines_per_session && TEST_BIT(send_machine_mask, machine_index))
				{
					SET_BIT(outgoing_view_mask, view->get_world_view_index(), true);
				}
			}
		}
	}

	if (outgoing_view_mask != 0)
	{
		match_assert(THIS_FILE, 394, m_event_manager);

		c_replication_outgoing_event *event = m_event_manager->new_outgoing_event();
		if (event != NULL)
		{
			long reference_num;
			c_simulation_event_definition *event_definition = m_type_collection->get_event_definition(event_type);

			match_assert(THIS_FILE, 402, event_payload_size==event_definition->payload_size());
			match_assert(THIS_FILE, 403, entity_reference_count==event_definition->number_of_entity_references());
			match_assert(THIS_FILE, 405, (entity_reference_count==0) == (entity_reference_indices==NULL));
			match_assert(THIS_FILE, 406, (event_payload_size==0) == (event_payload==NULL));

			event->set_type(event_type);
			event->set_cancel_timer(cancel_timer_milliseconds);

			if (entity_reference_count > 0 && entity_reference_indices[0] != NONE)
			{
				event->set_entity_reference(0, entity_reference_indices[0]);
			}

			for (reference_num = 1; reference_num < entity_reference_count; reference_num++)
			{
				if (entity_reference_indices[reference_num] != NONE)
				{
					match_vassert(THIS_FILE, 423, entity_reference_indices[0] != NONE, "c_simulation_event_handler::send_event: tried to reference an entity without having a primary entity");
					event->set_entity_reference(reference_num, entity_reference_indices[reference_num]);
				}
			}

			if (event_payload_size > 0)
			{
				if (event->set_payload((byte *)event_payload, event_payload_size))
				{
				}
				else
				{
					char heapbuf[1024];
					NETWORK_EVENT(_network_event_level_error, ("simulation:event: OUT OF MEMORY unable to allocate payload for new outgoing event of type %d/%s [%d] bytes, heap [%s]", event_type, m_type_collection->get_event_type_name(event_type), event_payload_size, network_heap_describe(heapbuf, NUMBEROF(heapbuf))));
					success = false;
				}
			}

			if (success)
			{
				if (event_definition->reference_delays_entity_deletion())
				{
					for (reference_num = 0; reference_num < entity_reference_count; reference_num++)
					{
						if (entity_reference_indices[reference_num] != NONE)
						{
							m_entity_database->event_reference_add(entity_reference_indices[reference_num], event);
						}
					}
				}
				m_event_manager->send_event(outgoing_view_mask, event);
			}
			else
			{
				m_event_manager->delete_outgoing_event(event);
			}

			m_event_manager->validate();
		}
		else
		{
			char heapbuf[1024];
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: OUT OF MEMORY unable to allocate new outgoing event of type %d/%s [%s]", event_type, m_type_collection->get_event_type_name(event_type), network_heap_describe(heapbuf, NUMBEROF(heapbuf))));
			success = false;
		}
	}
}
