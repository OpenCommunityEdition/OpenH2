#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_event_handler.cpp"

/* ---------- public code */

void c_simulation_event_handler::destroy()
{
	match_assert(THIS_FILE, 65, m_initialized);

	m_event_manager->deregister_client(this);
	m_world = NULL;
	m_event_manager = NULL;
	m_type_collection = NULL;
	m_initialized = false;
}

void c_simulation_event_handler::initialize(c_simulation_world *world, c_replication_event_manager *event_manager, c_simulation_type_collection *type_collection, c_simulation_entity_database *entity_database)
{
	match_assert(THIS_FILE, 33, !m_initialized);
	match_assert(THIS_FILE, 34, world);
	match_assert(THIS_FILE, 35, event_manager);
	match_assert(THIS_FILE, 36, type_collection);
	match_assert(THIS_FILE, 37, entity_database);

	m_world = world;
	m_event_manager = event_manager;
	m_type_collection = type_collection;
	m_entity_database = entity_database;
	m_event_manager->register_client(this);
	m_initialized = true;
}

char const *c_simulation_event_handler::get_event_type_name(long event_type) const
{
	match_assert(THIS_FILE, 84, m_initialized);
	match_assert(THIS_FILE, 85, m_type_collection);

	return m_type_collection->get_event_type_name(event_type);
}

void c_simulation_event_handler::calculate_requirements(c_replication_outgoing_event *event, void const *in_telemetry_data, real *priority, long *minimum_required_bits)
{
	c_simulation_event_definition *event_definition = m_type_collection->get_event_definition(event->get_type());
	s_simulation_view_telemetry_data const *telemetry_data = (s_simulation_view_telemetry_data const *)in_telemetry_data;
	bool event_can_be_transmitted = true;

	match_assert(THIS_FILE, 257, telemetry_data);
	match_assert(THIS_FILE, 258, telemetry_data->provider);
	match_assert(THIS_FILE, 259, event->get_payload_size()==event_definition->payload_size());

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

	match_assert(THIS_FILE, 321, event->get_payload_size()==event_definition->payload_size());

	event_definition->write_description_to_string(event, telemetry_data, zero_relevance_distance, buffer_length, buffer);
}

void c_simulation_event_handler::notify_outgoing_event_retired(c_replication_outgoing_event const *event)
{
	c_simulation_event_definition *event_definition = m_type_collection->get_event_definition(event->get_type());
	match_assert(THIS_FILE, 334, event_definition);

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
