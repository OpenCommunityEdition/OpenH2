/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/players.h"
#include "memory/data.h"
#include "networking/network_event.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/simulation.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_event_handler.h"
#include "simulation/simulation_world.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\simulation\\game_interface\\simulation_game_events.cpp"

/* ---------- public code */

void simulation_event_generate(long event_type, long object_reference_count, long const *object_reference_indices, long exclude_player_index, long event_payload_size, void const *event_payload, long cancel_timer_milliseconds)
{
	c_simulation_world *world = simulation_get_world();

	if (world->is_distributed())
	{
		c_simulation_event_handler *event_handler = world->get_event_handler();
		long reference_entity_indices[k_simulation_event_maximum_entity_references];

#ifdef OPENH2_NATIVE
		/* port: check the reference list before resolving any objects. */
		if (object_reference_count < 0 || object_reference_count > k_simulation_event_maximum_entity_references ||
			(object_reference_count && !object_reference_indices))
			return;
#endif
		match_assert(THIS_FILE, 38, object_reference_count<=k_simulation_event_maximum_entity_references);
		for (long reference_index = 0; reference_index < object_reference_count; reference_index++)
		{
			match_assert(THIS_FILE, 41, object_reference_indices);
			if (world->is_authority())
			{
				reference_entity_indices[reference_index] = simulation_object_get_authoritative_entity(object_reference_indices[reference_index]);
			}
			else
			{
				reference_entity_indices[reference_index] = simulation_object_get_predictive_entity(object_reference_indices[reference_index]);
			}
		}

		if (object_reference_count > 0 && reference_entity_indices[0] == NONE)
		{
			bool object_reference_marked_for_deletion = false;
			if (*object_reference_indices != NONE)
			{
				object_reference_marked_for_deletion = TEST_BIT((DATUM_GET(object_header_data, *object_reference_indices, object_header_datum))->flags, _object_header_being_deleted_bit);
			}

			if (!object_reference_marked_for_deletion)
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:event: generating event %d/%s on object [0x%08X] without a simulation entity", event_type, event_handler->get_event_type_name(event_type), *object_reference_indices));
			}
		}
		else
		{
			unsigned long send_machine_mask = 0xFFFFFFFF;

			if (object_reference_count > 0)
			{
				NETWORK_EVENT(_network_event_level_verbose, ("simulation:event: generating event %d/%s on object 0x%08X", event_type, event_handler->get_event_type_name(event_type), *object_reference_indices));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_verbose, ("simulation:event: generating event %d/%s", event_type, event_handler->get_event_type_name(event_type)));
			}

			if (world->is_authority() && exclude_player_index != NONE)
			{
				player_datum *player = DATUM_GET(player_data, exclude_player_index, player_datum);
				if (player->machine_index != NONE)
				{
					s_machine_identifier const *player_machine_identifier = players_get_machine_identifier(player->machine_index);
					long simulation_machine_index = world->get_machine_index_by_identifier(player_machine_identifier);
					if (simulation_machine_index != NONE)
					{
						SET_BIT(send_machine_mask, simulation_machine_index, false);
					}
				}
			}

			event_handler->send_event(event_type, object_reference_count, object_reference_count > 0 ? reference_entity_indices : NULL, send_machine_mask, event_payload_size, event_payload, cancel_timer_milliseconds);
		}
	}
}

void simulation_event_generate_exclusive(long event_type, long object_reference_count, long const *object_reference_indices, long exclusive_player_index, long event_payload_size, void const *event_payload, long cancel_timer_milliseconds)
{
	c_simulation_world *world = simulation_get_world();

	if (world->is_distributed())
	{
		c_simulation_event_handler *event_handler = world->get_event_handler();
		long reference_entity_indices[k_simulation_event_maximum_entity_references];

#ifdef OPENH2_NATIVE
		/* port: check the reference list before resolving any objects. */
		if (object_reference_count < 0 || object_reference_count > k_simulation_event_maximum_entity_references ||
			(object_reference_count && !object_reference_indices))
			return;
#endif
		match_assert(THIS_FILE, 145, object_reference_count<=k_simulation_event_maximum_entity_references);
		for (long reference_index = 0; reference_index < object_reference_count; reference_index++)
		{
			match_assert(THIS_FILE, 148, object_reference_indices);
			if (world->is_authority())
			{
				reference_entity_indices[reference_index] = simulation_object_get_authoritative_entity(object_reference_indices[reference_index]);
			}
			else
			{
				reference_entity_indices[reference_index] = simulation_object_get_predictive_entity(object_reference_indices[reference_index]);
			}
		}

		if (object_reference_count > 0 && reference_entity_indices[0] == NONE)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: generating exclusive event %d/%s on object [0x%08X] without a simulation entity", event_type, event_handler->get_event_type_name(event_type), *object_reference_indices));
		}
		else
		{
			if (object_reference_count > 0)
			{
				NETWORK_EVENT(_network_event_level_verbose, ("simulation:event: generating exclusive event %d/%s on object 0x%08X", event_type, event_handler->get_event_type_name(event_type), *object_reference_indices));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_verbose, ("simulation:event: generating exclusive event %d/%s", event_type, event_handler->get_event_type_name(event_type)));
			}

			if (world->is_authority())
			{
				if (exclusive_player_index == NONE)
				{
					NETWORK_EVENT(_network_event_level_warning, ("simulation:event: not sending exclusive event %d/%s for player_index NONE", event_type, event_handler->get_event_type_name(event_type)));
				}
				else
				{
					player_datum *player = DATUM_GET(player_data, exclusive_player_index, player_datum);
					long simulation_machine_index = NONE;
					if (player->machine_index != NONE)
					{
						s_machine_identifier const *player_machine_identifier = players_get_machine_identifier(player->machine_index);
						simulation_machine_index = world->get_machine_index_by_identifier(player_machine_identifier);
					}

					if (simulation_machine_index == NONE)
					{
						NETWORK_EVENT(_network_event_level_warning, ("simulation:event: not sending exclusive event %d/%s as player machine_index not found in simulation (machine %d/%d)", event_type, event_handler->get_event_type_name(event_type), player->machine_index, simulation_machine_index));
					}
					else
					{
						event_handler->send_event(event_type, object_reference_count, object_reference_count > 0 ? reference_entity_indices : NULL, FLAG(simulation_machine_index), event_payload_size, event_payload, cancel_timer_milliseconds);
					}
				}
			}
		}
	}
}
