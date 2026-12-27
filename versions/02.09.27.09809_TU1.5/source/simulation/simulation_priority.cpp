/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_configuration.h"
#include "networking/network_time.h"
#include "networking/replication/replication_event.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_object_constants.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_priority.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\simulation\\simulation_priority.cpp"

/* ---------- globals */

static real const k_invalid_relevance = -1.0f;

/* ---------- public code */

real simulation_calculate_event_priority(c_simulation_event_definition *event_definition, c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	real priority = 0.0f;
	s_simulation_event_configuration const *simulation_event_configuration = NULL;
	long event_type = NONE;

	match_assert(THIS_FILE, 32, event_definition);
	match_assert(THIS_FILE, 33, event);
	match_assert(THIS_FILE, 34, telemetry_data);

	event_type = event->get_type();
	simulation_event_configuration = network_configuration_get_event_configuration(event_type);
	if (simulation_event_configuration->constant_priority > 0.0f)
	{
		priority = simulation_event_configuration->constant_priority;
	}
	else
	{
		real relevance_scale = 0.0f;
		real relevance = 0.0f;

		relevance_scale = simulation_event_configuration->maximum_priority - simulation_event_configuration->minimum_priority;
		if (relevance_scale > 0.0f)
		{
			relevance = event_definition->calculate_relevance(event, telemetry_data, simulation_event_configuration->zero_relevance_distance);
		}
		priority = relevance_scale * relevance + simulation_event_configuration->minimum_priority;
	}

	return priority;
}

real simulation_get_event_zero_relevance_distance(c_simulation_event_definition *event_definition)
{
	return network_configuration_get_event_zero_relevance_distance(event_definition->event_type());
}

real simulation_calculate_entity_creation_priority(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, real *out_relevance)
{
	real priority = 0.0f;
	s_simulation_entity_creation_configuration const *simulation_entity_creation_configuration = NULL;
	short entity_type = NONE;

	match_assert(THIS_FILE, 80, entity);
	match_assert(THIS_FILE, 81, telemetry_data);

	if (out_relevance)
	{
		*out_relevance = k_invalid_relevance;
	}

	entity_type = entity->entity_type;
	simulation_entity_creation_configuration = network_configuration_get_entity_creation_configuration(entity_type);
	if (simulation_entity_creation_configuration->constant_priority > 0.0f)
	{
		priority = simulation_entity_creation_configuration->constant_priority;
	}
	else
	{
		real relevance = 0.0f;
		real relevance_scale = 0.0f;

		relevance_scale = simulation_entity_creation_configuration->creation_maximum_priority - simulation_entity_creation_configuration->creation_minimum_priority;
		relevance = simulation_calculate_entity_relevance(1, &entity->entity_index, simulation_entity_creation_configuration->creation_zero_relevance_distance, telemetry_data, NULL);
		if (out_relevance)
		{
			*out_relevance = relevance;
		}
		priority = relevance_scale * relevance + simulation_entity_creation_configuration->creation_minimum_priority;
	}

	return priority;
}

real simulation_calculate_entity_update_priority(s_simulation_entity const *entity, s_entity_update_data const *update_data, real *out_relevance, long *out_update_period)
{
	real priority = 0.0f;
	s_simulation_entity_update_configuration const *simulation_entity_update_configuration = NULL;
	short entity_type = NONE;

	match_assert(THIS_FILE, 121, entity);
	match_assert(THIS_FILE, 122, update_data);

	if (out_relevance)
	{
		*out_relevance = k_invalid_relevance;
	}
	if (out_update_period)
	{
		*out_update_period = NONE;
	}

	entity_type = entity->entity_type;
	simulation_entity_update_configuration = network_configuration_get_entity_update_configuration(entity_type);
	if (simulation_entity_update_configuration->constant_priority > 0.0f)
	{
		priority = simulation_entity_update_configuration->constant_priority;
	}
	else
	{
		real relevance = 0.0f;
		long update_period = 0;
		long time_since_last_update = 0;
		bool entity_is_player = false;
		unsigned long update_mask = update_data->update_mask;

		relevance = simulation_calculate_entity_relevance(1, &entity->entity_index, simulation_entity_update_configuration->zero_relevance_distance, update_data->telemetry, &entity_is_player);
		if (out_relevance)
		{
			*out_relevance = relevance;
		}

		if (entity_type == _simulation_entity_type_unit && entity_is_player)
		{
			priority = simulation_entity_update_configuration->player_priority;
		}
		else if (entity_type == _simulation_entity_type_unit && TEST_BIT(update_mask, _simulation_object_update_dead_bit))
		{
			priority = simulation_entity_update_configuration->dead_priority;
		}
		else
		{
			update_period = simulation_calculate_transmission_period(relevance, simulation_entity_update_configuration->maximum_relevance, simulation_entity_update_configuration->minimum_relevance, simulation_entity_update_configuration->minimum_period, simulation_entity_update_configuration->maximum_period);
			if (out_update_period)
			{
				*out_update_period = update_period;
			}

			time_since_last_update = network_time_since(update_data->update_timestamp);
			if (time_since_last_update < update_period)
			{
				real relevance_scale = simulation_entity_update_configuration->normal_maximum_priority - simulation_entity_update_configuration->normal_minimum_priority;
				priority = relevance_scale * relevance + simulation_entity_update_configuration->normal_minimum_priority;
			}
			else if (time_since_last_update < simulation_entity_update_configuration->delayed_time_threshold)
			{
				real delayed_priority_difference = simulation_entity_update_configuration->delayed_maximum_priority - simulation_entity_update_configuration->delayed_minimum_priority;
				priority = delayed_priority_difference * relevance + simulation_entity_update_configuration->delayed_minimum_priority;
			}
			else
			{
				priority = simulation_entity_update_configuration->maximum_priority;
			}

			if (entity_type == _simulation_entity_type_vehicle && entity->object_index != NONE)
			{
				unit_datum *unit = (unit_datum *)object_get_and_verify_type(entity->object_index, _object_mask_unit);
				if (unit->unit.motion_control_unit_index != NONE)
				{
					priority += simulation_entity_update_configuration->in_motion_by_unit;
				}
			}
		}
	}

	return priority;
}
