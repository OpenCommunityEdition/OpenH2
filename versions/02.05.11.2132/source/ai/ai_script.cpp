/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actions.h"
#include "ai/actor_combat.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/ai_orders.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/behavior_vehicle.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "hs/object_lists.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicles.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\ai_script.cpp"

#define AI_INDEX_SQUAD_FROM_STARTING_LOCATION(index) ((short)(((index) & 0x3FFF0000) >> 16))
#define AI_INDEX_STARTING_LOCATION_INDEX(index) ((short)((index) & 0xFFFF))

enum e_ai_count_type
{
	_ai_count_living = 0,
	_ai_count_swarm,
	_ai_count_nonswarm,
	NUMBER_OF_AI_COUNT_TYPES
};

enum
{
	MAXIMUM_VEHICLE_CANDIDATES = 64
};

/* ---------- types */

struct ai_script_vehicle_candidate
{
	long actor_index;
	real dist_sq;
	bool already_entering_vehicle;
};

/* ---------- prototypes */

static void ai_scripting_kill_internal(long ai_index, bool silent);
static long ai_scripting_count_internal(long ai_index, short count_type, long *original_count_reference, real *strength_reference);
static void ai_scripting_migrate_internal(long source_ai_index, long target_squad_index, bool generate_stimulus, bool advancing_stimulus);
static void ai_scripting_migrate_by_unit_internal(long unit_index, long ai_index, bool generate_stimulus, bool advancing_stimulus);
static void ai_scripting_go_to_vehicle_internal(long ai_index, long unit_index, char const *seat_substring_name, bool override_previous_vehicles);
static int __cdecl ai_scripting_vehicle_candidate_qsort(void const *p1, void const *p2);
static void ai_scripting_teleport_starting_location_private(long ai_index, bool only_if_unsupported);

/* ---------- globals */

ai_script_context global_script_context;

/* ---------- code */

void ai_script_initialize(void)
{
}

void ai_script_dispose(void)
{
}

void ai_script_initialize_for_new_map(void)
{
}

void ai_script_dispose_from_old_map(void)
{
}

bool ai_index_from_string(scenario *scenario, char const *ai_string, long *ai_index_reference)
{
	bool success = false;
	long ai_index = NONE;
	long squad_index = NONE;
	long squad_group_index = NONE;

	match_assert(THIS_FILE, 106, ai_string && ai_index_reference);

	if (csstricmp(ai_string, "none") == 0)
	{
		success = true;
	}
	else if (csstricmp(ai_string, "*") == 0)
	{
		if (ai_globals->last_squad_placed != NONE)
		{
			ai_index = ai_globals->last_squad_placed;
			success = true;
		}
		else
		{
			success = false;
		}
	}
	else
	{
		char const *separator = strrchr(ai_string, '/');
		if (separator == NULL || separator - ai_string > 31)
		{
			squad_index = squad_get_by_name(scenario, ai_string);
			if (squad_index != NONE)
			{
				ai_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index) | (_ai_index_squad << 30);
				success = true;
			}
			else
			{
				squad_group_index = squad_group_get_by_name(scenario, ai_string);
				if (squad_group_index != NONE)
				{
					ai_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index) | (_ai_index_squad_group << 30);
					success = true;
				}
			}
		}
		else
		{
			char namebuf[32];
			strncpy_debug(namebuf, ai_string, separator - ai_string);
			namebuf[separator - ai_string] = '\0';
			squad_index = squad_get_by_name(scenario, namebuf);
			if (squad_index != NONE)
			{
				squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
				for (short starting_location_index = 0; starting_location_index < squad_definition->starting_locations.count; starting_location_index++)
				{
					actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, starting_location_index, actor_starting_location_definition);
					if (starting_location->name.is_string(separator + 1))
					{
						ai_index = ((squad_index & 0x3FFF) << 16)
							| (_ai_index_starting_location << 30)
							| DATUM_INDEX_TO_ABSOLUTE_INDEX(starting_location_index);
						success = true;
						break;
					}
				}
			}
		}
	}

	*ai_index_reference = ai_index;
	return success;
}

void ai_index_to_string(long ai_index, scenario *scenario, char *buffer, long bufsize)
{
	if (ai_index == NONE)
	{
		strncpy_debug(buffer, "none", bufsize);
	}
	else
	{
		switch (AI_INDEX_GET_TYPE(ai_index))
		{
		case _ai_index_squad:
			{
				squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index)), struct squad_definition);
				_snprintf(buffer, bufsize, "%s", squad_definition->name);
			}
			break;
		case _ai_index_squad_group:
			{
				squad_group_definition *squad_group_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squad_groups, DATUM_INDEX_TO_ABSOLUTE_INDEX(DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index)), struct squad_group_definition);
				_snprintf(buffer, bufsize, "%s", squad_group_definition->name);
			}
			break;
		case _ai_index_actor:
		case _ai_index_starting_location:
			/* an original bug: the break is missing, so the name of an actor is always "<error>" */
			_snprintf(buffer, bufsize, "Actor (%i)", ai_index_get_actor(ai_index));
		default:
			strncpy_debug(buffer, "<error>", bufsize);
			break;
		}
	}
}

long ai_index_get_actor(long ai_index)
{
	long actor_index = NONE;

	if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_actor)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
		actor_datum *actor = DATUM_GET(actor_data, absolute_index, actor_datum);
		actor_index = absolute_index | (actor->identifier << 16);
	}
	else if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_starting_location)
	{
		short squad_index = AI_INDEX_SQUAD_FROM_STARTING_LOCATION(ai_index);
		if (squad_index >= 0 && squad_index < global_scenario_get()->ai_squads.count)
		{
			squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
			short start_location_index = AI_INDEX_STARTING_LOCATION_INDEX(ai_index);
			if (start_location_index >= 0 && start_location_index < squad_definition->starting_locations.count)
			{
				actor_starting_location_definition *start_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, start_location_index, actor_starting_location_definition);
				squad_actor_iterator iterator;
				squad_actor_iterator_new(&iterator, squad_index);
				actor_datum *actor;
				while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
				{
					if (actor->meta.starting_location_name == start_location->name.m_id)
					{
						actor_index = iterator.index;
						break;
					}
				}
			}
			else
			{
				error(_error_silent, "AI WARNING: Bad starting location index (%i) in ai_index", start_location_index);
			}
		}
		else
		{
			error(_error_silent, "AI WARNING: Bad squad_index (%i) in ai_index", squad_index);
		}
	}
	else
	{
		error(_error_silent, "AI WARNING: Attempted to call ai_index_get_actor on a non-actor ai_index");
	}

	return actor_index;
}

void ai_index_squad_iterator_new(long ai_index, ai_index_squad_iterator *iterator)
{
	match_assert(THIS_FILE, 292, iterator);

	if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad_group)
	{
		iterator->squad_group_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
		squad_group_squad_iterator_new(&iterator->iterator, iterator->squad_group_index);
	}
	else if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad)
	{
		iterator->squad_group_index = NONE;
		iterator->next_squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
	}
	else
	{
		iterator->squad_group_index = NONE;
		iterator->next_squad_index = NONE;
	}
}

squad_datum *ai_index_squad_iterator_next(ai_index_squad_iterator *iterator)
{
	if (iterator->squad_group_index == NONE)
	{
		if (iterator->next_squad_index != NONE)
		{
			iterator->squad_index = iterator->next_squad_index;
			iterator->next_squad_index = NONE;
			return DATUM_GET(squad_data, iterator->squad_index, squad_datum);
		}
		else
		{
			return NULL;
		}
	}
	else
	{
		squad_datum *result = squad_group_squad_iterator_next(&iterator->iterator);
		iterator->squad_index = iterator->iterator.squad_index;
		return result;
	}
}

void ai_index_actor_iterator_new(long ai_index, ai_index_actor_iterator *iterator)
{
	iterator->one_time_return = false;
	short type = (short)AI_INDEX_GET_TYPE(ai_index);

	if (type == _ai_index_squad_group)
	{
		iterator->squad_group_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
		squad_group_squad_iterator_new(&iterator->squad_group_iterator, iterator->squad_group_index);
		squad_group_squad_iterator_next(&iterator->squad_group_iterator);
		iterator->squad_index = iterator->squad_group_iterator.squad_index;
		squad_actor_iterator_new(&iterator->actor_iterator, iterator->squad_index);
		iterator->actor_index = NONE;
	}
	else if (type == _ai_index_squad)
	{
		iterator->squad_group_index = NONE;
		iterator->squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
		iterator->actor_index = NONE;
		squad_actor_iterator_new(&iterator->actor_iterator, iterator->squad_index);
	}
	else if (type == _ai_index_actor || type == _ai_index_starting_location)
	{
		iterator->squad_index = NONE;
		iterator->squad_group_index = NONE;
		iterator->actor_index = ai_index_get_actor(ai_index);
		iterator->one_time_return = true;
	}
	else
	{
		iterator->squad_index = NONE;
		iterator->squad_group_index = NONE;
		iterator->actor_index = NONE;
	}
}

actor_datum *ai_index_actor_iterator_next(ai_index_actor_iterator *iterator)
{
	actor_datum *result = NULL;

	if (iterator->squad_index == NONE)
	{
		if (iterator->one_time_return)
		{
			if (iterator->actor_index != NONE)
			{
				result = DATUM_GET(actor_data, iterator->actor_index, actor_datum);
			}
			iterator->one_time_return = false;
			return result;
		}
		return NULL;
	}

	result = squad_actor_iterator_next(&iterator->actor_iterator);
	iterator->actor_index = iterator->actor_iterator.index;
	if (result == NULL)
	{
		iterator->actor_index = NONE;
		if (iterator->squad_group_index != NONE)
		{
			squad_datum *squad = squad_group_squad_iterator_next(&iterator->squad_group_iterator);
			iterator->squad_index = iterator->squad_group_iterator.squad_index;
			if (squad != NULL)
			{
				squad_actor_iterator_new(&iterator->actor_iterator, iterator->squad_group_iterator.squad_index);
				return ai_index_actor_iterator_next(iterator);
			}
			else
			{
				return NULL;
			}
		}
		else
		{
			return result;
		}
	}

	return result;
}

long object_list_from_ai_reference(long ai_index)
{
	long object_list_index = NONE;

	if (ai_index != NONE)
	{
		object_list_index = object_list_new();
		if (object_list_index != NONE)
		{
			ai_index_actor_iterator iterator;
			ai_index_actor_iterator_new(ai_index, &iterator);
			actor_datum *actor;
			while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
			{
				if (actor->meta.unit_index != NONE)
				{
					object_list_add(object_list_index, actor->meta.unit_index);
				}
				long swarm_unit_index = actor->meta.swarm_unit_index;
				while (swarm_unit_index != NONE)
				{
					unit_datum *swarm_unit = (unit_datum *)object_get_and_verify_type(swarm_unit_index, _object_mask_unit);
					object_list_add(object_list_index, swarm_unit_index);
					swarm_unit_index = swarm_unit->unit.swarm_next_unit_index;
				}
			}
		}
	}

	return object_list_index;
}

void ai_scripting_attach_unit(long unit_index, long ai_index)
{
	scenario *scenario = global_scenario_get();

	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, scenario, aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_attach_unit 0x%04X %s",
			hs_runtime_get_executing_thread_name(),
			DATUM_INDEX_TO_ABSOLUTE_INDEX(unit_index),
			aibuf);
	}

	if (AI_INDEX_GET_TYPE(ai_index) != _ai_index_squad)
	{
		error(_error_silent, "Error: could not attach because the ai_index was not that of a squad.");
	}

	if (ai_globals->ai_initialized_for_map && unit_index != NONE && ai_index != NONE)
	{
		long squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
		if (squad_index >= 0 && squad_index < scenario->ai_squads.count)
		{
			squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
			bool found_actor_variant = false;
			if (squad_definition->character_palette_index != NONE)
			{
				tag_reference *character_palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->ai_character_palette, squad_definition->character_palette_index, tag_reference);
				if (character_palette_entry->index != NONE)
				{
					character_general_properties *general_properties = character_definition_general_properties_get(character_palette_entry->index);
					match_assert(THIS_FILE, 508, general_properties);
					found_actor_variant = true;
					actor_create_for_unit(TEST_FLAG(general_properties->flags, _character_general_swarm_bit), unit_index, character_palette_entry->index, squad_index, false, NONE, TEST_FLAG(squad_definition->flags, _squad_braindead_bit));
					squads_update_dirty_status();
				}
			}
			if (!found_actor_variant)
			{
				error(_error_silent, "ai_attach: no actor variant specified for %s, cannot create actor to attach to biped", squad_definition->name);
			}
		}
	}
}

void ai_scripting_attach_units(long object_list_index, long ai_index)
{
	long object_list_reference_index;
	long object_index = object_list_get_first(object_list_index, &object_list_reference_index);
	while (object_index != NONE)
	{
		ai_scripting_attach_unit(object_index, ai_index);
		object_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}
}

void ai_scripting_detach_unit(long unit_index)
{
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_detach_unit 0x%04X",
			hs_runtime_get_executing_thread_name(),
			DATUM_INDEX_TO_ABSOLUTE_INDEX(unit_index));
	}

	if (unit_index != NONE)
	{
		unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);
		if (unit->unit.actor_index != NONE)
		{
			actor_delete(unit->unit.actor_index, false);
		}
	}
}

void ai_scripting_detach_units(long object_list_index)
{
	long object_list_reference_index;
	long object_index = object_list_get_first(object_list_index, &object_list_reference_index);
	while (object_index != NONE)
	{
		ai_scripting_detach_unit(object_index);
		object_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}
}

void ai_scripting_place(long ai_index)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_place %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}

	if (ai_index != NONE)
	{
#ifdef TAG_BUILD
		squads_build_hierarchy();
#endif

		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			squad_create(iterator.squad_index);
		}
		ai_globals->last_squad_placed = ai_index;
	}
}

void ai_scripting_place_in_vehicle(long ai_index, long parent_ai_index)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_place %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}

	if (ai_index != NONE)
	{
		if (parent_ai_index != NONE && AI_INDEX_GET_TYPE(parent_ai_index) == _ai_index_squad)
		{
#ifdef TAG_BUILD
			squads_build_hierarchy();
#endif

			long parent_squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(parent_ai_index);
			ai_index_squad_iterator iterator;
			ai_index_squad_iterator_new(ai_index, &iterator);
			squad_datum *squad;
			while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
			{
				squad_create(iterator.squad_index);
				squad_load_in_squad(iterator.squad_index, parent_squad_index);
			}
			ai_globals->last_squad_placed = ai_index;
		}
		else
		{
			error(_error_silent, "AI WARNING: Invalid parent vehicle-ai-index in ai_place_in_vehicle (must be a SQUAD)");
		}
	}
}

long ai_scripting_get_unit(long ai_index)
{
	return ai_scripting_get_object(ai_index);
}

long ai_scripting_get_object(long ai_index)
{
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor = ai_index_actor_iterator_next(&iterator);
	return actor->meta.unit_index;
}

void ai_scripting_kill(long ai_index)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_kill %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}

	ai_scripting_kill_internal(ai_index, false);
}

static void ai_scripting_kill_internal(long ai_index, bool silent)
{
	if (ai_index != NONE)
	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(ai_index, &iterator);
		actor_datum *actor;
		while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			actor_kill(iterator.actor_index, silent, false);
		}
	}
}

void ai_scripting_kill_silent(long ai_index)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_kill_silent %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}

	ai_scripting_kill_internal(ai_index, true);
}

void ai_scripting_erase(long ai_index)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_erase %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}

	if (ai_index != NONE)
	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(ai_index, &iterator);
		actor_datum *actor;
		while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			if (iterator.actor_index == global_updating_actor_index)
			{
				actor->meta.erase_next_tick = true;
			}
			else
			{
				actor_erase(iterator.actor_index, false);
			}
		}

		{
			ai_index_squad_iterator squad_iterator;
			ai_index_squad_iterator_new(ai_index, &squad_iterator);
			squad_datum *squad;
			while ((squad = ai_index_squad_iterator_next(&squad_iterator)) != NULL)
			{
				long new_vehicle_list = NONE;
				long next_vehicle_index = squad->first_vehicle_index;
				while (next_vehicle_index != NONE)
				{
					long current_vehicle_index = next_vehicle_index;
					vehicle_datum *vehicle = (vehicle_datum *)object_try_and_get_and_verify_type(current_vehicle_index, _object_mask_vehicle);
					if (vehicle != NULL)
					{
						match_assert(THIS_FILE, 755, vehicle->vehicle.squad_index == squad_iterator.squad_index);
						next_vehicle_index = vehicle->vehicle.next_vehicle_index;
						if (!object_is_or_contains_player(current_vehicle_index))
						{
							vehicle->vehicle.squad_index = NONE;
							object_delete(current_vehicle_index);
						}
						else
						{
							vehicle->vehicle.next_vehicle_index = new_vehicle_list;
							new_vehicle_list = current_vehicle_index;
						}
					}
					else
					{
						error(_error_silent, "AI ERROR: Tried to delete the same vehicle twice %i", current_vehicle_index);
						match_vwarn(THIS_FILE, 774, false, NULL);
						break;
					}
				}
				squad->first_vehicle_index = new_vehicle_list;
			}
		}
	}
}

void ai_scripting_erase_all(void)
{
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_erase_all",
			hs_runtime_get_executing_thread_name());
	}

	ai_erase(NONE, false);
}

void ai_scripting_deselect(void)
{
	if (ai_globals->ai_initialized_for_map)
	{
		ai_debug_select_actor(NONE, NONE);
	}
}

void ai_scripting_select_squad(long ai_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		if (AI_INDEX_GET_TYPE(ai_index) != _ai_index_squad)
		{
			error(_error_silent, "%s: ai_scripting_select_squad cannot select anything but a squad!",
				hs_runtime_get_executing_thread_name());
		}
		else
		{
			ai_debug_select_squad(ai_index);
		}
	}
}

void ai_scripting_set_deaf(long ai_index, bool deaf)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_set_deaf %s %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			deaf ? "on" : "off");
	}

	if (ai_index != NONE)
	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			squad_set_deaf(iterator.squad_index, deaf);
		}
	}
}

void ai_scripting_set_blind(long ai_index, bool blind)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_set_blind %s %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			blind ? "on" : "off");
	}

	if (ai_index != NONE)
	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			squad_set_blind(iterator.squad_index, blind);
		}
	}
}

void ai_scripting_magically_see_squads(long ai_index, long target_ai_index)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		char target_aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		ai_index_to_string(target_ai_index, global_scenario_get(), target_aibuf, sizeof(target_aibuf));
		error(_error_silent, "%s: ai_magically_see_encounter %s %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			target_aibuf);
	}

	if (ai_index != NONE && target_ai_index != NONE)
	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(target_ai_index, &iterator);
		actor_datum *actor;
		while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			if (actor->meta.unit_index != NONE)
			{
				ai_scripting_magically_see_unit(ai_index, actor->meta.unit_index);
			}
			else if (actor->meta.swarm_unit_index != NONE)
			{
				ai_scripting_magically_see_unit(ai_index, actor->meta.swarm_unit_index);
			}
		}
	}
}

void ai_scripting_magically_see_players(long ai_index)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_magically_see_players %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}

	if (ai_index != NONE)
	{
		c_data_iterator<player_datum> iterator;
		iterator.begin(player_data);
		while (iterator.next())
		{
			player_datum *player = iterator.get_datum();
			ai_scripting_magically_see_unit(ai_index, player->unit_index);
		}
	}
}

void ai_scripting_magically_see_unit(long ai_index, long unit_index)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_magically_see_unit %s 0x%04X",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			DATUM_INDEX_TO_ABSOLUTE_INDEX(unit_index));
	}

	if (ai_index != NONE && unit_index != NONE)
	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(ai_index, &iterator);
		actor_datum *actor;
		while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			if (actor->meta.squad_index != NONE)
			{
				squad_force_activate(actor->meta.squad_index);
			}
			error(_error_silent, "WARNING: MAGIC SIGHT NOT CURRENTLY IMPLEMENTED");
		}
	}
}

void ai_scripting_magically_see_units(long ai_index, long object_list_index)
{
	long object_list_reference_index;
	long unit_index = object_list_get_first(object_list_index, &object_list_reference_index);
	while (unit_index != NONE)
	{
		ai_scripting_magically_see_unit(ai_index, unit_index);
		unit_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}
}

void ai_magically_see_squad(long ai_index, long target_ai_index)
{
	if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad && AI_INDEX_GET_TYPE(target_ai_index) == _ai_index_squad)
	{
		unsigned long clumps_visited[BIT_VECTOR_SIZE_IN_LONGS(20)];
		csmemset(clumps_visited, 0, sizeof(clumps_visited));
		long squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
		long target_squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(target_ai_index);
		squad_actor_iterator iterator;
		squad_actor_iterator_new(&iterator, squad_index);
		actor_datum *actor;
		while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
		{
			if (!BIT_VECTOR_TEST_FLAG(clumps_visited, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.clump_index)))
			{
				BIT_VECTOR_SET_FLAG(clumps_visited, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.clump_index), true);
				clump_datum *clump = DATUM_GET(clump_data, actor->meta.clump_index, clump_datum);
				long next_cprop_index = clump->first_prop_index;
				while (next_cprop_index != NONE)
				{
					prop_datum *cprop = prop_get(next_cprop_index);
					if (cprop->actor_index != NONE)
					{
						actor_datum *cprop_actor = DATUM_GET(actor_data, cprop->actor_index, actor_datum);
						if (cprop_actor->meta.squad_index == target_squad_index)
						{
							long prop_ref_index = cprop->first_prop_ref_index;
							while (prop_ref_index != NONE)
							{
								prop_ref_datum *prop_ref = DATUM_GET(prop_ref_data, prop_ref_index, prop_ref_datum);
								actor_datum *pref_actor = DATUM_GET(actor_data, prop_ref->actor_index, actor_datum);
								if (pref_actor->meta.squad_index == squad_index)
								{
									actor_handle_magic_sight(prop_ref->actor_index, prop_ref_index);
								}
								prop_ref_index = prop_ref->clump_next_prop_ref_index;
							}
						}
					}
					next_cprop_index = cprop->next_prop_index;
				}
			}
		}
	}
	else
	{
		error(_error_silent, "AI WARNING: ai_magically_see_squad can only be called on two squads!");
	}
}

void ai_magically_see_object(long ai_index, long object_index)
{
	if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad)
	{
		unsigned long clumps_visited[BIT_VECTOR_SIZE_IN_LONGS(20)];
		csmemset(clumps_visited, 0, sizeof(clumps_visited));
		long squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
		squad_actor_iterator iterator;
		squad_actor_iterator_new(&iterator, squad_index);
		actor_datum *actor;
		while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
		{
			if (!BIT_VECTOR_TEST_FLAG(clumps_visited, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.clump_index)))
			{
				BIT_VECTOR_SET_FLAG(clumps_visited, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.clump_index), true);
				clump_datum *clump = DATUM_GET(clump_data, actor->meta.clump_index, clump_datum);
				long next_cprop_index = clump->first_prop_index;
				while (next_cprop_index != NONE)
				{
					prop_datum *cprop = prop_get(next_cprop_index);
					if (cprop->object_index == object_index)
					{
						long prop_ref_index = cprop->first_prop_ref_index;
						while (prop_ref_index != NONE)
						{
							prop_ref_datum *prop_ref = DATUM_GET(prop_ref_data, prop_ref_index, prop_ref_datum);
							actor_datum *pref_actor = DATUM_GET(actor_data, prop_ref->actor_index, actor_datum);
							if (pref_actor->meta.squad_index == squad_index)
							{
								actor_handle_magic_sight(prop_ref->actor_index, prop_ref_index);
							}
							prop_ref_index = prop_ref->clump_next_prop_ref_index;
						}
					}
					next_cprop_index = cprop->next_prop_index;
				}
			}
		}
	}
	else
	{
		error(_error_silent, "AI WARNING: ai_magically_see_squad can only be called on two squads!");
	}
}

void ai_scripting_timer_start(long ai_index)
{
	error(_error_silent, "###AI WARNING: ai_timer_start DEPRECATED");
}

void ai_scripting_timer_expire(long ai_index)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_timer_expire %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}

	if (ai_index != NONE)
	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			squad_timer_expire(iterator.squad_index);
		}
	}
}

long ai_scripting_swarm_count(long ai_index)
{
	return ai_scripting_count_internal(ai_index, _ai_count_swarm, NULL, NULL);
}

static long ai_scripting_count_internal(long ai_index, short count_type, long *original_count_reference, real *strength_reference)
{
	long count = 0;
	long original_count = 0;
	real strength = 0.0f;

	match_assert(THIS_FILE, 1223, (count_type >= 0) && (count_type < NUMBER_OF_AI_COUNT_TYPES));

	short index_type = (short)AI_INDEX_GET_TYPE(ai_index);
	if (index_type == _ai_index_actor || index_type == _ai_index_starting_location)
	{
		long actor_index = ai_index_get_actor(ai_index);
		if (actor_index != NONE)
		{
			actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
			object_datum *unit = (object_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
			count = 1;
			original_count = 1;
			strength = unit->object.body_vitality;
		}
	}
	else
	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			switch (count_type)
			{
			case _ai_count_living:
				count += squad->current_count;
				break;
			case _ai_count_swarm:
				count += squad->current_swarm_count;
				break;
			case _ai_count_nonswarm:
				count += (squad->current_count - squad->current_swarm_count) < 0 ? 0 : (squad->current_count - squad->current_swarm_count);
				break;
			default:
				match_unreachable(THIS_FILE, 1264);
				break;
			}
			original_count += squad->original_count;
			strength += squad->original_count * squad->current_strength_fraction;
		}
	}

	if (original_count_reference != NULL)
	{
		*original_count_reference = original_count;
	}
	if (strength_reference != NULL)
	{
		*strength_reference = strength / (real)original_count;
	}

	return count;
}

long ai_scripting_nonswarm_count(long ai_index)
{
	return ai_scripting_count_internal(ai_index, _ai_count_nonswarm, NULL, NULL);
}

long ai_scripting_living_count(long ai_index)
{
	return ai_scripting_count_internal(ai_index, _ai_count_living, NULL, NULL);
}

real ai_scripting_living_fraction(long ai_index)
{
	real living_fraction = 0.0f;
	long original_count;
	long living_count = ai_scripting_count_internal(ai_index, _ai_count_living, &original_count, NULL);
	if (original_count > 0)
	{
		living_fraction = (real)living_count / (real)original_count;
	}

	return living_fraction;
}

real ai_scripting_strength(long ai_index)
{
	real strength = 0.0f;
	ai_scripting_count_internal(ai_index, _ai_count_living, NULL, &strength);
	return strength;
}

bool ai_scripting_is_attacking(long ai_index)
{
	bool attacking = false;
	error(_error_silent, "AI WARNING: ai_scripting_is_attacking is nonfunctional");
	return attacking;
}

void ai_scripting_migrate(long source_index, long target_index)
{
	if (ai_debug.print_migration || ai_debug.print_scripting)
	{
		char source_name[512];
		char target_name[512];
		ai_index_to_string(source_index, global_scenario_get(), source_name, sizeof(source_name));
		ai_index_to_string(target_index, global_scenario_get(), target_name, sizeof(target_name));
		error(_error_silent, "%s: ai_migrate %s %s",
			hs_runtime_get_executing_thread_name(),
			source_name,
			target_name);
	}

	if (AI_INDEX_GET_TYPE(target_index) == _ai_index_squad)
	{
		ai_scripting_migrate_internal(source_index, DATUM_INDEX_TO_ABSOLUTE_INDEX(target_index), false, false);
	}
	else
	{
		error(_error_silent, "AI WARNING: Migration target is not a squad");
	}
}

static void ai_scripting_migrate_internal(long source_ai_index, long target_squad_index, bool generate_stimulus, bool advancing_stimulus)
{
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(source_ai_index, &iterator);
	while (ai_index_actor_iterator_next(&iterator) != NULL)
	{
		actor_change_squad(iterator.actor_index, (short)target_squad_index);
	}
	squads_update_dirty_status();
}

void ai_scripting_migrate_by_unit(long object_list_index, long ai_index)
{
	if (ai_debug.print_migration || ai_debug.print_scripting)
	{
		char target_name[512];
		ai_index_to_string(ai_index, global_scenario_get(), target_name, sizeof(target_name));
		error(_error_silent, "%s: ai_migrate_by_unit <some guys> %s",
			hs_runtime_get_executing_thread_name(),
			target_name);
	}

	if (object_list_index != NONE && ai_index != NONE)
	{
		long object_list_reference_index;
		long object_index = object_list_get_first(object_list_index, &object_list_reference_index);
		while (object_index != NONE)
		{
			object_datum *unit = (object_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_unit);
			if (unit != NULL)
			{
				ai_scripting_migrate_by_unit_internal(object_index, ai_index, false, false);
				long child_object_index = unit->object.first_child_object_index;
				while (child_object_index != NONE)
				{
					object_datum *child_object = (object_datum *)object_get_and_verify_type(child_object_index, _object_mask_all);
					if (TEST_BIT(_object_mask_unit, child_object->object.type))
					{
						ai_scripting_migrate_by_unit_internal(child_object_index, ai_index, false, false);
					}
					child_object_index = child_object->object.next_object_index;
				}
			}
			object_index = object_list_get_next(object_list_index, &object_list_reference_index);
		}
		ai_update_team_status();
		squads_update_dirty_status();
	}
}

static void ai_scripting_migrate_by_unit_internal(long unit_index, long ai_index, bool generate_stimulus, bool advancing_stimulus)
{
}

void ai_scripting_migrate_and_speak(long source_index, long target_index, char const *speech_type)
{
	if (ai_debug.print_migration || ai_debug.print_scripting)
	{
		char source_name[512];
		char target_name[512];
		ai_index_to_string(source_index, global_scenario_get(), source_name, sizeof(source_name));
		ai_index_to_string(target_index, global_scenario_get(), target_name, sizeof(target_name));
		/* an original bug: speech_type is not passed, so the last %s reads garbage from the stack */
		error(_error_silent, "%s: ai_migrate_and_speak %s %s %s",
			hs_runtime_get_executing_thread_name(),
			source_name,
			target_name);
	}

	bool advancing;
	if (csstricmp(speech_type, "advance") == 0)
	{
		advancing = true;
	}
	else if (csstricmp(speech_type, "retreat") == 0)
	{
		advancing = false;
	}
	else
	{
		error(_error_silent, "ai_migrate_and_speak: unknown speech type '%s' (must be 'advance' or 'retreat')", speech_type);
		advancing = false;
	}

	ai_scripting_migrate_internal(source_index, target_index, true, advancing);
}

void ai_scripting_allegiance(short team1_index, short team2_index)
{
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_allegiance %d %d",
			hs_runtime_get_executing_thread_name(),
			team1_index,
			team2_index);
	}

	if (team1_index != NONE && team2_index != NONE)
	{
		short player_ally_team_index = NONE;
		short incident_threshold = NONE;
		short incident_decay_timer = NONE;
		bool allegiance_requires_communication = false;
		bool ally_suspicious = false;

		if (team1_index == _campaign_team_player)
		{
			player_ally_team_index = team2_index;
		}
		else if (team2_index == _campaign_team_player)
		{
			player_ally_team_index = team1_index;
		}

		switch (player_ally_team_index)
		{
		case _campaign_team_human:
		case _campaign_team_sentinel:
			{
				short const traitor_timer[] = { 300, 450, 1200, 2700 };
				ally_suspicious = true;
				incident_threshold = 5;
				incident_decay_timer = traitor_timer[game_difficulty_level_get()];
				allegiance_requires_communication = player_ally_team_index == _campaign_team_human;
			}
			break;
		}

		game_allegiance_create(
			team1_index,
			ally_suspicious && team1_index == player_ally_team_index,
			team2_index,
			ally_suspicious && team2_index == player_ally_team_index,
			incident_threshold,
			incident_decay_timer,
			allegiance_requires_communication);
	}
}

void ai_scripting_allegiance_remove(short team1_index, short team2_index)
{
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_allegiance_remove %d %d",
			hs_runtime_get_executing_thread_name(),
			team1_index,
			team2_index);
	}

	if (team1_index != NONE && team2_index != NONE)
	{
		game_allegiance_remove(team1_index, team2_index);
	}
}

bool ai_scripting_allegiance_broken(short team1_index, short team2_index)
{
	bool result = false;

	if (team1_index != NONE && team2_index != NONE)
	{
		result = game_team_is_ally(team1_index, team2_index) && game_team_is_enemy(team1_index, team2_index);
	}

	return result;
}

void ai_scripting_go_to_vehicle(long ai_index, long unit_index, char const *seat_substring_name)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_go_to_vehicle %s 0x%04X %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			DATUM_INDEX_TO_ABSOLUTE_INDEX(unit_index),
			seat_substring_name);
	}

	ai_scripting_go_to_vehicle_internal(ai_index, unit_index, seat_substring_name, false);
}

static void ai_scripting_go_to_vehicle_internal(long ai_index, long unit_index, char const *seat_substring_name, bool override_previous_vehicles)
{
	unit_datum *unit = (unit_datum *)object_try_and_get_and_verify_type(unit_index, _object_mask_unit);

	if (ai_index != NONE && unit != NULL)
	{
		ai_script_vehicle_candidate candidates[MAXIMUM_VEHICLE_CANDIDATES];
		ai_index_actor_iterator iterator;
		actor_datum *actor;
		real_point3d vehicle_position;
		short candidate_count = 0;
		short seat_indices[32];
		short available_seat_count = 0;

		object_get_origin(unit_index, &vehicle_position);
		available_seat_count = vehicle_scripting_find_available_seats(unit_index, seat_substring_name, NONE, seat_indices, NUMBEROF(seat_indices));
		if (available_seat_count > 0)
		{
			ai_index_actor_iterator_new(ai_index, &iterator);
			while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
			{
				if (candidate_count < NUMBEROF(candidates))
				{
					candidates[candidate_count].actor_index = iterator.actor_index;
					candidates[candidate_count].dist_sq = distance_squared3d(&actor->input.position.body_position, &vehicle_position);
					candidates[candidate_count].already_entering_vehicle = false;
					candidate_count++;
				}
			}

			qsort(candidates, candidate_count, sizeof(ai_script_vehicle_candidate), ai_scripting_vehicle_candidate_qsort);

			for (short candidate_index = 0; candidate_index < candidate_count; candidate_index++)
			{
				if (candidates[candidate_index].already_entering_vehicle && !override_previous_vehicles)
				{
					break;
				}

				behavior_state new_state;
				csmemset(&new_state, 0, sizeof(new_state));
				actor_action_try_to_enter_vehicle(candidates[candidate_index].actor_index, unit_index, NULL, NONE, available_seat_count, seat_indices, &new_state);
				behavior_change(candidates[candidate_index].actor_index, 1, _vehicle_behavior, &new_state);
			}
		}
	}
}

static int __cdecl ai_scripting_vehicle_candidate_qsort(void const *p1, void const *p2)
{
	ai_script_vehicle_candidate const *candidate1 = (ai_script_vehicle_candidate const *)p1;
	ai_script_vehicle_candidate const *candidate2 = (ai_script_vehicle_candidate const *)p2;

	if (candidate1->already_entering_vehicle != candidate2->already_entering_vehicle)
	{
		return candidate1->already_entering_vehicle ? 1 : -1;
	}
	if (candidate1->dist_sq < candidate2->dist_sq)
	{
		return -1;
	}
	if (candidate1->dist_sq > candidate2->dist_sq)
	{
		return 1;
	}

	return 0;
}

void ai_scripting_go_to_vehicle_override(long ai_index, long unit_index, char const *seat_substring_name)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_go_to_vehicle_override %s 0x%04X %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			DATUM_INDEX_TO_ABSOLUTE_INDEX(unit_index),
			seat_substring_name);
	}

	ai_scripting_go_to_vehicle_internal(ai_index, unit_index, seat_substring_name, true);
}

short ai_scripting_going_to_vehicle(long unit_index)
{
	error(_error_silent, "ai_go_to_vehicle DEPRECATED");
	return 0;
}

void ai_scripting_exit_vehicle(long ai_index)
{
	char aibuf[256];
	if (ai_debug.print_scripting)
	{
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_exit_vehicle %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}

	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->input.vehicle_index != NONE && actor->meta.unit_index != NONE)
		{
			unit_action_submit(actor->meta.unit_index, _unit_action_vehicle_exit);
		}
	}
}

void ai_scripting_braindead(long ai_index, bool braindead)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_braindead %s %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			braindead ? "on" : "off");
	}

	if (ai_index != NONE)
	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(ai_index, &iterator);
		while (ai_index_actor_iterator_next(&iterator) != NULL)
		{
			actor_braindead(iterator.actor_index, braindead);
		}
	}
}

void ai_scripting_braindead_by_unit(long object_list_index, bool braindead)
{
	long object_list_reference_index;
	long object_index = object_list_get_first(object_list_index, &object_list_reference_index);

	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_braindead_by_unit <some guys> %s",
			hs_runtime_get_executing_thread_name(),
			braindead ? "on" : "off");
	}

	while (object_index != NONE)
	{
		unit_datum *unit = (unit_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_unit);
		if (unit != NULL)
		{
			long actor_index = unit->unit.actor_index != NONE ? unit->unit.actor_index : unit->unit.swarm_actor_index;
			if (actor_index != NONE)
			{
				actor_braindead(actor_index, braindead);
			}
			long child_object_index = unit->object.first_child_object_index;
			while (child_object_index != NONE)
			{
				object_datum *child_object = (object_datum *)object_get_and_verify_type(child_object_index, _object_mask_all);
				if (TEST_BIT(_object_mask_unit, child_object->object.type))
				{
					unit_datum *child_unit = (unit_datum *)child_object;
					long child_actor_index = child_unit->unit.actor_index != NONE ? child_unit->unit.actor_index : child_unit->unit.swarm_actor_index;
					if (child_actor_index != NONE)
					{
						actor_braindead(child_actor_index, braindead);
					}
				}
				child_object_index = child_object->object.next_object_index;
			}
		}
		object_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}
}

void ai_scripting_ignore(long object_list_index, bool ignore)
{
	long object_list_reference_index;
	long object_index = object_list_get_first(object_list_index, &object_list_reference_index);

	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_disregard <some guys> %s",
			hs_runtime_get_executing_thread_name(),
			ignore ? "on" : "off");
	}

	while (object_index != NONE)
	{
		unit_datum *unit = (unit_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_unit);
		if (unit != NULL)
		{
			SET_FLAG(unit->unit.flags, _unit_ignored_by_actors_bit, ignore);
		}
		object_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}
}

void ai_scripting_prefer_target(long object_list_index, bool prefer)
{
	long object_list_reference_index;
	long object_index = object_list_get_first(object_list_index, &object_list_reference_index);

	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_prefer_target <some guys> %s",
			hs_runtime_get_executing_thread_name(),
			prefer ? "on" : "off");
	}

	while (object_index != NONE)
	{
		unit_datum *unit = (unit_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_unit);
		if (unit != NULL)
		{
			SET_FLAG(unit->unit.flags, _unit_preferred_target_bit, prefer);
		}
		object_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}
}

void ai_scripting_teleport_starting_location_if_unsupported(long ai_index)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_teleport_starting_location_if_unsupported %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}

	ai_scripting_teleport_starting_location_private(ai_index, true);
}

static void ai_scripting_teleport_starting_location_private(long ai_index, bool only_if_unsupported)
{
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.unit_index == NONE)
		{
			continue;
		}
	}
}

void ai_scripting_teleport_starting_location(long ai_index)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_teleport_starting_location %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}

	ai_scripting_teleport_starting_location_private(ai_index, false);
}

void ai_scripting_renew(long ai_index)
{
	char aibuf[256];
	if (ai_debug.print_scripting)
	{
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_renew %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}

	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.unit_index != NONE)
		{
			character_grenade_properties *grenade_properties = actor_grenade_properties_get(iterator.actor_index);
			object_datum *unit = (object_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
			unit->object.body_vitality = unit->object.maximum_body_vitality > 0.0f ? 1.0f : 0.0f;
			unit->object.shield_vitality = unit->object.maximum_shield_vitality > 0.0f ? 1.0f : 0.0f;
			if (grenade_properties != NULL)
			{
				short grenade_count = _random_range(
					get_global_random_seed_address(),
					THIS_FILE,
					2073,
					grenade_properties->grenades_lower_bound,
					grenade_properties->grenades_upper_bound + 1);
				short current_grenade_count = unit_get_grenade_count(actor->meta.unit_index, unit_get_current_grenade_type(actor->meta.unit_index));
				if (current_grenade_count < grenade_count)
				{
					unit_add_grenade_type_to_inventory(actor->meta.unit_index, grenade_properties->grenade_type, grenade_count - current_grenade_count);
				}
			}
		}
	}
}

void ai_scripting_force_active(long ai_index, bool active)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[512];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_force_active %s %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			active ? "true" : "false");
	}

	if (ai_globals->ai_initialized_for_map && ai_index != NONE)
	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			squad->force_active = active;
		}
	}
}

void ai_scripting_force_active_by_unit(long unit_index, bool active)
{
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_force_active_by_unit <some unit> %s",
			hs_runtime_get_executing_thread_name(),
			active ? "true" : "false");
	}

	if (unit_index != NONE)
	{
		unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);
		if (unit->unit.actor_index != NONE)
		{
			actor_datum *actor = DATUM_GET(actor_data, unit->unit.actor_index, actor_datum);
			if (actor->meta.squadless)
			{
				actor->meta.force_active = active;
			}
			else
			{
				squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_definition);
				error(_error_silent, "ai_force_active_by_unit: unit is a member of squad %s, you must use ai_force_active instead",
					squad->name);
			}
		}
	}
}

void ai_scripting_reconnect(void)
{
#ifdef TAG_BUILD
	ai_scenario_attach_structure_bsp(global_scenario_get(), global_structure_bsp_index_get(), global_structure_bsp_get(), false);
#endif
}

void ai_scripting_playfight(long ai_index, bool playfight)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[512];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_playfight %s %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			playfight ? "on" : "off");
	}

	if (ai_index != NONE)
	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			squad->playfighting = playfight;
		}
	}
}

ai_vehicle_enterable *ai_scripting_find_vehicle_enterable(long vehicle_index)
{
	ai_vehicle_enterable *enterable = NULL;

	if (vehicle_index != NONE)
	{
		short enterable_index;
		for (enterable_index = 0; enterable_index < ai_globals->enterable_vehicle_count; enterable_index++)
		{
			if (ai_globals->enterable_vehicles[enterable_index].vehicle_index == vehicle_index)
			{
				break;
			}
		}

		if (enterable_index >= MAXIMUM_ENTERABLE_VEHICLES)
		{
			error(_error_silent, "ai_vehicle_enterable: too many enterable vehicles (max is %d)", MAXIMUM_ENTERABLE_VEHICLES);
		}
		else
		{
			enterable = &ai_globals->enterable_vehicles[enterable_index];
			if (enterable_index >= ai_globals->enterable_vehicle_count)
			{
				csmemset(enterable, 0, sizeof(*enterable));
				enterable->vehicle_index = vehicle_index;
				enterable->radius = 8.0f;
				ai_globals->enterable_vehicle_count++;
			}
		}
	}

	return enterable;
}

void ai_scripting_vehicle_enterable_distance(long unit_index, real distance)
{
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_vehicle_enterable_distance <some vehicle>",
			hs_runtime_get_executing_thread_name());
	}

	if (unit_index != NONE)
	{
		ai_vehicle_enterable *enterable = ai_scripting_find_vehicle_enterable(unit_index);
		if (enterable != NULL)
		{
			enterable->radius = distance;
		}
	}
}

void ai_scripting_vehicle_enterable_team(long unit_index, short team_index)
{
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_vehicle_enterable_team <some vehicle> %d",
			hs_runtime_get_executing_thread_name(),
			team_index);
	}

	if (unit_index != NONE)
	{
		ai_vehicle_enterable *enterable = ai_scripting_find_vehicle_enterable(unit_index);
		if (enterable != NULL)
		{
			SET_FLAG(enterable->team_bitmask, team_index, true);
		}
	}
}

void ai_scripting_vehicle_enterable_actor_type(long unit_index, short actor_type)
{
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_vehicle_enterable_actor_type <some vehicle> %d",
			hs_runtime_get_executing_thread_name(),
			actor_type);
	}

	if (unit_index != NONE)
	{
		ai_vehicle_enterable *enterable = ai_scripting_find_vehicle_enterable(unit_index);
		if (enterable != NULL)
		{
			SET_FLAG(enterable->actor_type_bitmask, actor_type, true);
		}
	}
}

void ai_scripting_vehicle_enterable_actors(long unit_index, long ai_index)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[512];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_vehicle_enterable_actors <some vehicle> %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}

	if (unit_index != NONE && ai_index != NONE)
	{
		ai_vehicle_enterable *enterable = ai_scripting_find_vehicle_enterable(unit_index);
		if (enterable != NULL)
		{
			if (enterable->ai_indices_count < (long)NUMBEROF(enterable->ai_indices))
			{
				enterable->ai_indices[enterable->ai_indices_count++] = ai_index;
			}
			else
			{
				error(_error_silent, "ai_vehicle_enterable_actors: too many groups of actors (max is %d)", NUMBEROF(enterable->ai_indices));
			}
		}
	}
}

void ai_scripting_vehicle_enterable_disable(long unit_index)
{
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_vehicle_enterable_disable <some vehicle>",
			hs_runtime_get_executing_thread_name());
	}

	if (unit_index != NONE)
	{
		for (short enterable_index = 0; enterable_index < ai_globals->enterable_vehicle_count; enterable_index++)
		{
			if (ai_globals->enterable_vehicles[enterable_index].vehicle_index == unit_index)
			{
				ai_globals->enterable_vehicle_count -= 1;
				if (enterable_index < ai_globals->enterable_vehicle_count)
				{
					ai_globals->enterable_vehicles[enterable_index] = ai_globals->enterable_vehicles[ai_globals->enterable_vehicle_count];
				}
				break;
			}
		}
	}
}

void ai_scripting_look_at_object(long unit_index, long object_index)
{
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_look_at_object <some unit> <some object>",
			hs_runtime_get_executing_thread_name());
	}

	if (unit_index != NONE && object_index != NONE)
	{
		unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);
		if (unit->unit.actor_index != NONE)
		{
			direction_specification direction;
			direction.type = _direction_specification_object;
			direction.object_index = object_index;
			actor_look_secondary(unit->unit.actor_index, _secondary_look_scripted, _secondary_look_priority_default, &direction);
		}
	}
}

void ai_scripting_stop_looking(long unit_index)
{
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_stop_looking <some unit>",
			hs_runtime_get_executing_thread_name());
	}

	if (unit_index != NONE)
	{
		unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);
		if (unit->unit.actor_index != NONE)
		{
			actor_look_secondary_stop(unit->unit.actor_index);
		}
	}
}

void ai_scripting_automatic_migration_target(long ai_index, bool enable)
{
	error(_error_silent, "###AI WARNING: Auto-migration DEPRECATED");
}

bool ai_scripting_conversation(short conversation_index)
{
	if (ai_debug.print_scripting)
	{
		scenario *scenario = global_scenario_get();
		char const *conversation_name = "<error>";
		if (conversation_index >= 0 && conversation_index < scenario->ai_conversations.count)
		{
			struct ai_conversation *conversation = TAG_BLOCK_GET_ELEMENT(&scenario->ai_conversations, conversation_index, struct ai_conversation);
			conversation_name = conversation->name;
		}
		error(_error_silent, "%s: ai_conversation %s",
			hs_runtime_get_executing_thread_name(),
			conversation_name);
	}

	return ai_conversation(conversation_index, true);
}

void ai_scripting_conversation_stop(short conversation_index)
{
	if (ai_debug.print_scripting)
	{
		scenario *scenario = global_scenario_get();
		char const *conversation_name = "<error>";
		if (conversation_index >= 0 && conversation_index < scenario->ai_conversations.count)
		{
			struct ai_conversation *conversation = TAG_BLOCK_GET_ELEMENT(&scenario->ai_conversations, conversation_index, struct ai_conversation);
			conversation_name = conversation->name;
		}
		error(_error_silent, "%s: ai_conversation_stop %s",
			hs_runtime_get_executing_thread_name(),
			conversation_name);
	}

	ai_conversation_stop(conversation_index);
}

void ai_scripting_conversation_advance(short conversation_index)
{
	if (ai_debug.print_scripting)
	{
		scenario *scenario = global_scenario_get();
		char const *conversation_name = "<error>";
		if (conversation_index >= 0 && conversation_index < scenario->ai_conversations.count)
		{
			struct ai_conversation *conversation = TAG_BLOCK_GET_ELEMENT(&scenario->ai_conversations, conversation_index, struct ai_conversation);
			conversation_name = conversation->name;
		}
		error(_error_silent, "%s: ai_conversation_advance %s",
			hs_runtime_get_executing_thread_name(),
			conversation_name);
	}

	ai_conversation_advance(conversation_index);
}

short ai_scripting_conversation_line(short conversation_index)
{
	return ai_conversation_line(conversation_index);
}

short ai_scripting_conversation_status(short conversation_index)
{
	return ai_conversation_status(conversation_index);
}

void ai_scripting_berserk(long ai_index, bool berserk)
{
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_berserk %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}

	if (ai_index != NONE)
	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(ai_index, &iterator);
		actor_datum *actor;
		while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			actor_berserk(iterator.actor_index, berserk);
		}
	}
}

void ai_scripting_set_team(long ai_index, short team_index)
{
	if (AI_INDEX_GET_TYPE(ai_index) > _ai_index_squad_group)
	{
		error(_error_silent, "ai_set_team takes a reference to a squad or squad group only");
	}
	else if (ai_index != NONE && team_index != NONE)
	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			squad->team_index = team_index;
			squad_actor_iterator actor_iterator;
			squad_actor_iterator_new(&actor_iterator, iterator.squad_index);
			actor_datum *actor;
			while ((actor = squad_actor_iterator_next(&actor_iterator)) != NULL)
			{
				actor_set_team(actor_iterator.index, team_index);
			}
		}
		ai_update_team_status();
	}
}

void ai_scripting_allow_dormant(long ai_index, bool allow_dormant)
{
	char aibuf[256];
	if (ai_debug.print_scripting)
	{
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_allow_dormant %s %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			allow_dormant ? "true" : "false");
	}

	ai_index_squad_iterator iterator;
	ai_index_squad_iterator_new(ai_index, &iterator);
	squad_datum *squad;
	while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
	{
		squad->disable_dormant = !allow_dormant;
	}
}

void ai_scripting_set_orders(long ai_index, short order_index)
{
	long squad_index = NONE;
	long squad_group_index = NONE;

	if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad)
	{
		squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
	}
	else
	{
		squad_group_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
	}

	if (order_index >= 0 && order_index < global_scenario_get()->ai_orders.count)
	{
		if (squad_index != NONE)
		{
			squad_debug_print_orders(squad_index, order_index);
			squad_change_orders(squad_index, order_index, true);
		}
		else if (squad_group_index != NONE)
		{
			squad_group_debug_print_orders(squad_group_index, order_index);
			hierarchical_set_orders(squad_group_index, order_index);
		}
		else
		{
			error(_error_silent, "AI ERROR: ai_set_order: invalid Ai index");
		}
	}
	else
	{
		error(_error_silent, "AI ERROR: ai_set_order: invalid order");
	}
}

bool ai_vehicle_overturned(long vehicle_index)
{
	if (vehicle_index != NONE)
	{
		vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);
		return vehicle->object.up.k < 0.5f;
	}
	else
	{
		return false;
	}
}

void ai_vehicle_flip(long vehicle_index)
{
	if (ai_vehicle_overturned(vehicle_index))
	{
		vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);
		if (fabs(vehicle->object.forward.k) > 0.7071067690849304f)
		{
			vehicle->vehicle.upending_type = _vehicle_upending_along_left + (vehicle->object.forward.k < 0.0f ? 1 : 0);
		}
		else
		{
			vehicle->vehicle.upending_type = _vehicle_upending_along_back;
		}
		SET_FLAG(vehicle->vehicle.flags, _vehicle_upending_bit, true);
		vehicle->vehicle.upending_ticks = 0;
	}
}

long ai_vehicle_get(long ai_index)
{
	long result = NONE;
	if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_actor || AI_INDEX_GET_TYPE(ai_index) == _ai_index_starting_location)
	{
		long actor_index = ai_index_get_actor(ai_index);
		if (actor_index != NONE)
		{
			actor_datum *actor = (actor_datum *)datum_try_and_get(actor_data, actor_index);
			if (actor != NULL)
			{
				result = actor->input.vehicle_index;
			}
		}
	}
	else
	{
		error(_error_silent, "AI WARNING: Unable to retrieve vehicle for squads or squad-groups (only individual actors)");
	}

	return result;
}

void ai_queue_cs(long ai_index, short script_index)
{
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		cs_queue_command_script(iterator.actor_index, script_index);
	}
}

void ai_stack_cs(long ai_index, short script_index)
{
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		cs_stack_command_script(iterator.actor_index, script_index);
	}
}

void ai_attach_cs(long ai_index, short script_index)
{
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		cs_attach_command_script(iterator.actor_index, script_index);
	}
}

bool ai_attach_joint_cs2(short script_index, long ai_index_0, long ai_index_1)
{
	bool result = true;
	long actor_indices[2];
	ai_index_actor_iterator iterator;
	actor_datum *actor;

	ai_index_actor_iterator_new(ai_index_0, &iterator);
	actor = ai_index_actor_iterator_next(&iterator);
	if (actor != NULL)
	{
		actor_indices[0] = iterator.actor_index;
	}
	else
	{
		result = false;
		goto done;
	}

	ai_index_actor_iterator_new(ai_index_1, &iterator);
	actor = ai_index_actor_iterator_next(&iterator);
	if (actor != NULL)
	{
		actor_indices[1] = iterator.actor_index;
	}
	else
	{
		result = false;
		goto done;
	}

	result = cs_attach_joint_command_script(script_index, actor_indices, 2);

done:
	if (!result)
	{
		hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, script_index, hs_script);
		error(_error_silent, "CS WARNING: Unable to attach joint command script %s", script->name);
	}

	return result;
}

bool ai_attach_joint_cs3(short script_index, long ai_index_0, long ai_index_1, long ai_index_2)
{
	bool result = true;
	long actor_indices[3];
	ai_index_actor_iterator iterator;
	actor_datum *actor;

	ai_index_actor_iterator_new(ai_index_0, &iterator);
	actor = ai_index_actor_iterator_next(&iterator);
	if (actor != NULL)
	{
		actor_indices[0] = iterator.actor_index;
	}
	else
	{
		result = false;
		goto done;
	}

	ai_index_actor_iterator_new(ai_index_1, &iterator);
	actor = ai_index_actor_iterator_next(&iterator);
	if (actor != NULL)
	{
		actor_indices[1] = iterator.actor_index;
	}
	else
	{
		result = false;
		goto done;
	}

	ai_index_actor_iterator_new(ai_index_2, &iterator);
	actor = ai_index_actor_iterator_next(&iterator);
	if (actor != NULL)
	{
		actor_indices[2] = iterator.actor_index;
	}
	else
	{
		result = false;
		goto done;
	}

	result = cs_attach_joint_command_script(script_index, actor_indices, 3);

done:
	if (!result)
	{
		hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, script_index, hs_script);
		error(_error_silent, "CS WARNING: Unable to attach joint command script %s", script->name);
	}

	return result;
}

void ai_scripting_render_paths_all(void)
{
	ai_debug.render_paths = true;
	ai_debug.render_paths_raw = true;
	ai_debug.render_paths_smoothed = true;
	ai_debug.render_paths_avoided = true;
	ai_debug.render_paths_avoidance_obstacles = true;
}

void ai_scripting_load_magic(long vehicle_index, char const *seat_substring_name, long ai_index)
{
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor = ai_index_actor_iterator_next(&iterator);
	if (actor != NULL)
	{
		unit_scripting_enter_vehicle(actor->meta.unit_index, vehicle_index, seat_substring_name);
	}
}

bool cs_command_script_running(long ai_index, long script_index)
{
	bool result = false;
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->commands.active_list != NONE)
		{
			command_script_datum *cs = DATUM_GET(command_script_data, actor->commands.active_list, command_script_datum);
			if (cs->script_index == script_index)
			{
				result = true;
				break;
			}
		}
	}

	return result;
}

bool cs_command_script_queued(long ai_index, long script_index)
{
	bool result = false;
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		long cs_index = actor->commands.first_command_script_index;
		while (cs_index != NONE)
		{
			command_script_datum *cs = DATUM_GET(command_script_data, cs_index, command_script_datum);
			if (cs->script_index == script_index)
			{
				result = true;
				break;
			}
			cs_index = cs->next_cs;
		}
		if (result)
		{
			break;
		}
	}

	return result;
}

short cs_number_queued(long ai_index)
{
	short result = 0;
	if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_actor || AI_INDEX_GET_TYPE(ai_index) == _ai_index_starting_location)
	{
		long actor_index = ai_index_get_actor(ai_index);
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		long cs_index = actor->commands.first_command_script_index;
		while (cs_index != NONE)
		{
			command_script_datum *cs = DATUM_GET(command_script_data, cs_index, command_script_datum);
			result++;
			cs_index = cs->next_cs;
		}
	}
	else
	{
		error(_error_silent, "AI WARNING: Can't call cs_number_queued on a squad or squad_group");
	}

	return result;
}

void cs_transfer_helper(long ai_index, short mode)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_finished;
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(ai_index, &iterator);
		if (ai_index_actor_iterator_next(&iterator) != NULL)
		{
			if (cs_globals.actor_index != iterator.actor_index)
			{
				bool success = cs_transfer(cs_globals.cs_index, mode, cs_globals.actor_index, iterator.actor_index);
				if (!success)
				{
					hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
					error(_error_silent, "CS WARNING: Transfer failed in joint command script %s", script->name);
				}
			}
			else
			{
				hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
				error(_error_silent, "CS WARNING: Attempted to cs_transfer to actor already running the script %s", script->name);
			}
		}
		else
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
			error(_error_silent, "CS WARNING: Invalid transfer target in command script %s", script->name);
		}
	}
}

void cs_transfer_replace(long ai_index)
{
	cs_transfer_helper(ai_index, _cs_transfer_replace);
}

void cs_transfer_stack(long ai_index)
{
	cs_transfer_helper(ai_index, _cs_transfer_stack);
}

void cs_transfer_queue(long ai_index)
{
	cs_transfer_helper(ai_index, _cs_transfer_queue);
}

void cs_switch(short member_index)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_switch;
		if (cs->joint_cs_index != NONE)
		{
			bool success = cs_joint_switch(cs->joint_cs_index, member_index);
			if (!success)
			{
				hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
				error(_error_silent, "CS WARNING: Switch failed in joint command script %s", script->name);
			}
		}
		else
		{
			error(_error_silent, "CS WARNING: Cannot call cs_switch on anything BUT a joint command script");
		}
	}
}

void cs_fly_to(long point_ref)
{
	cs_fly_to2(point_ref, 0.0f);
}

void cs_fly_to2(long point_ref, real tolerance)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_fly_to;
		cs->command.ref_index = point_ref;
		cs->command.parameter1 = tolerance;
	}
}

void cs_fly_to_and_face(long point_ref, long point_ref2)
{
	cs_fly_to_and_face2(point_ref, point_ref2, 0.0f);
}

void cs_fly_to_and_face2(long point_ref, long point_ref2, real tolerance)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_fly_to_and_face;
		cs->command.ref_index = point_ref;
		cs->command.ref_index2 = point_ref2;
		cs->command.parameter1 = tolerance;
	}
}

void cs_fly_by(long point_ref)
{
	cs_fly_by2(point_ref, 0.0f);
}

void cs_fly_by2(long point_ref, real tolerance)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_fly_by;
		cs->command.ref_index = point_ref;
		cs->command.parameter1 = tolerance;
	}
}

void cs_go_to(long point_ref)
{
	cs_go_to2(point_ref, 0.0f);
}

void cs_go_to2(long point_ref, real throttle_scale)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_go_to;
		cs->command.ref_index = point_ref;
		cs->command.parameter1 = throttle_scale;
	}
}

void cs_go_by(long p1, long p2)
{
	cs_go_by2(p1, p2, 0.0f);
}

void cs_go_by2(long p1, long p2, real throttle_scale)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_go_by;
		cs->command.ref_index = p1;
		cs->command.ref_index2 = p2;
		cs->command.parameter1 = throttle_scale;
	}
}

void cs_go_to_and_face(long p1, long p2)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_go_to_and_face;
		cs->command.ref_index = p1;
		cs->command.ref_index2 = p2;
	}
}

long cs_find_player_unit(long actor_index)
{
	real closest_distance = REAL_MAX;
	long unit_index = NONE;

	actor_prop_ref_iterator iterator;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	prop_ref_datum *pref;
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		if (pref->status >= _prop_status_acknowledged && prop_get(pref->prop_index)->player)
		{
			if (pref->distance < closest_distance)
			{
				unit_index = pref->object_index;
				closest_distance = pref->distance;
			}
		}
	}

	if (unit_index == NONE)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		real closest_distance_squared = REAL_MAX;
		c_data_iterator<player_datum> player_iterator;
		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			if (player->unit_index != NONE)
			{
				real_point3d head_position;
				unit_get_head_position(player->unit_index, &head_position);
				real dist_sq = distance_squared3d(&head_position, &actor->input.position.head_position);
				if (dist_sq < closest_distance_squared)
				{
					unit_index = player->unit_index;
					closest_distance_squared = dist_sq;
				}
			}
		}
	}

	return unit_index;
}

void cs_face(bool face, long point_ref)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs_aim(face, point_ref);
		if (face)
		{
			cs->face_exactly = true;
		}
	}
}

void cs_face_object(bool face, long object_index)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs_aim_object(face, object_index);
		if (face)
		{
			cs->face_exactly = true;
		}
	}
}

void cs_face_player(bool face)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs_aim_player(face);
		if (face)
		{
			cs->face_exactly = true;
		}
	}
}

void cs_aim(bool aim, long point_ref)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->aim_at_target = aim;
		if (aim)
		{
			cs->aim_target.type = _cs_target_specification_point;
			cs->aim_target.index = point_ref;
		}
		cs_look(aim, point_ref);
	}
}

void cs_aim_player(bool aim)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE && cs_globals.actor_index != NONE)
	{
		long actor_index = cs_globals.actor_index;
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		if (aim)
		{
			long unit_index = cs_find_player_unit(actor_index);
			if (unit_index != NONE)
			{
				cs->aim_at_target = true;
				cs->aim_target.type = _cs_target_specification_object;
				cs->aim_target.index = unit_index;
				cs_look_object(true, unit_index);
				}
			else
			{
				cs->aim_at_target = false;
				cs_look_object(false, NONE);
			}
		}
		else
		{
			cs->aim_at_target = false;
			cs_look_object(false, NONE);
		}
	}
}

void cs_aim_object(bool aim, long object_index)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->aim_at_target = aim;
		if (aim)
		{
			cs->look_at_target = false;
			cs->aim_target.type = _cs_target_specification_object;
			cs->aim_target.index = object_index;
		}
		cs_look_object(aim, object_index);
	}
}

void cs_look(bool look, long point_ref)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->look_at_target = look;
		if (look)
		{
			cs->look_target.type = _cs_target_specification_point;
			cs->look_target.index = point_ref;
		}
	}
}

void cs_look_player(bool look)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE && cs_globals.actor_index != NONE)
	{
		long actor_index = cs_globals.actor_index;
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		if (look)
		{
			long unit_index = cs_find_player_unit(actor_index);
			if (unit_index != NONE)
			{
				cs->look_at_target = true;
				cs->look_target.type = _cs_target_specification_object;
				cs->look_target.index = unit_index;
			}
			else
			{
				cs->look_at_target = false;
			}
		}
		else
		{
			cs->look_at_target = false;
		}
	}
}

void cs_look_object(bool look, long object_index)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->look_at_target = look;
		if (look)
		{
			cs->look_target.type = _cs_target_specification_object;
			cs->look_target.index = object_index;
		}
	}
}

void cs_move_in_direction(real angle, real distance, real facing)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_move_direction;
		cs->command.ref_index = NONE;
		cs->command.parameter1 = distance;
		cs->command.parameter2 = angle;

		if (abs(facing) <= 45.0f)
		{
			cs->command.atom_modifier = _ai_atom_move_direction_modifier_forward;
		}
		else if (facing > 0.0f && facing < 135.0f)
		{
			cs->command.atom_modifier = _ai_atom_move_direction_modifier_left;
		}
		else if (facing < 0.0f && facing > -135.0f)
		{
			cs->command.atom_modifier = _ai_atom_move_direction_modifier_right;
		}
		else if (abs(facing) >= 135.0f)
		{
			cs->command.atom_modifier = _ai_atom_move_direction_modifier_backward;
		}
	}
}

void cs_shoot_at_target(bool shoot)
{
	cs_shoot_at_target2(shoot, NONE);
}

void cs_shoot_at_target2(bool shoot, long object_index)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->shoot_at_target = shoot;
		if (shoot && object_index != NONE)
		{
			cs->aim_at_target = true;
			cs->aim_target.type = _cs_target_specification_object;
			cs->aim_target.index = object_index;
			cs->look_at_target = false;
		}
	}
}

void cs_pause(real time)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_pause;
		cs->command.parameter1 = time * TICKS_PER_SECOND;
	}
}

void cs_grenade(long point, short mod)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_grenade;
		cs->command.ref_index = point;
		cs->command.atom_modifier = mod;
	}
}

void cs_jump(real angle, real velocity)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_jump;
		cs->command.parameter1 = angle;
		cs->command.parameter2 = velocity;
	}
}

void cs_jump_to_point(real hor_vel, real vert_vel)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_targeted_jump;
		cs->command.parameter1 = hor_vel;
		cs->command.parameter2 = vert_vel;
	}
}

void cs_vocalize(short type)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_vocalize;
		cs->command.atom_modifier = type;
	}
}

void cs_play_sound(long sound_definition_index)
{
	cs_play_sound3(sound_definition_index, 1.0f, 1.0f);
}

void cs_play_sound2(long sound_definition_index, real blocking_fraction)
{
	cs_play_sound3(sound_definition_index, blocking_fraction, 1.0f);
}

void cs_play_sound3(long sound_definition_index, real blocking_fraction, real scale)
{
	match_assert(THIS_FILE, 3605, cs_globals.actor_index != NONE);
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		actor_datum *actor = DATUM_GET(actor_data, cs_globals.actor_index, actor_datum);
		scripted_sound_new(sound_definition_index, actor->meta.unit_index, scale);
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_pause;
		cs->command.parameter1 = (real)(long)(scripted_sound_time(sound_definition_index) * blocking_fraction);
	}
}

void cs_stop_sound(long sound_definition_index)
{
	scripted_sound_stop(sound_definition_index);
}

void cs_start_custom_animation(long animation_graph_index, char const *animation_name, real blocking_fraction, bool interpolate)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		actor_datum *actor = DATUM_GET(actor_data, cs_globals.actor_index, actor_datum);
		real duration = 0.0f;
		bool started = unit_start_user_animation(actor->meta.unit_index, animation_graph_index, animation_name, interpolate);
		if (started)
		{
			short time = unit_get_custom_animation_time(actor->meta.unit_index);
			duration = time * blocking_fraction;
		}
		else
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
			error(_error_silent, "AI WARNING: Unable to run custom animation in command script %s", script->name);
		}
		cs->command.atom_type = _ai_atom_pause;
		cs->command.parameter1 = duration;
	}
}

void cs_stop_custom_animation(void)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		actor_datum *actor = DATUM_GET(actor_data, cs_globals.actor_index, actor_datum);
		unit_datum *unit = (unit_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
		if (unit->object.animation.get_state_name() == _string_id_user_animation)
		{
			unit_scripting_stop_custom_animation(actor->meta.unit_index);
		}
		else
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
			error(_error_silent, "AI WARNING: cs_stop_custom_animation called on actor not running a custom animation in script %s", script->name);
		}
	}
}

void cs_die(short type)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_die;
		cs->command.atom_modifier = type;
	}
}

void cs_teleport(long point1, long point2)
{
	if (cs_globals.actor_index != NONE && valid_point_ref(point1))
	{
		cs_point *point = cs_point_get(point1);
		actor_datum *actor = DATUM_GET(actor_data, cs_globals.actor_index, actor_datum);
		long unit_index = actor->meta.unit_index;
		real_vector3d forward_vector;
		unit_get_facing_vector(unit_index, &forward_vector);

		if (valid_point_ref(point2))
		{
			cs_point *facing_point = cs_point_get(point2);
			biped_datum *biped = (biped_datum *)object_try_and_get_and_verify_type(unit_index, _object_mask_biped);
			vector_from_points3d(&point->position, &facing_point->position, &forward_vector);

			if (actor->state.flying)
			{
				if (normalize3d(&forward_vector) == 0.0f)
				{
					unit_get_facing_vector(unit_index, &forward_vector);
				}
			}
			else
			{
				forward_vector.k = 0.0f;
				if (normalize2d((real_vector2d *)&forward_vector) == 0.0f)
				{
					unit_get_facing_vector(unit_index, &forward_vector);
				}
			}

			long parent_index = biped->object.parent_object_index;
			long object_index = unit_index;
			while (parent_index != NONE)
			{
				object_index = parent_index;
				object_datum *parent_object = (object_datum *)object_get_and_verify_type(parent_index, _object_mask_all);
				parent_index = parent_object->object.parent_object_index;
			}
			match_assert(THIS_FILE, 3753, object_index != NONE);

			object_set_position(object_index, &point->position, &forward_vector, NULL);
			object_reset(object_index);
			object_compute_node_matrices_recursive(object_index);
			actor_input_sample_position(cs_globals.actor_index, actor->meta.unit_index, &actor->input.position);
			actor_move_halt(cs_globals.actor_index);
		}
	}
}

void cs_animate(long animation_graph_index, short animation_index)
{
	error(_error_silent, "CS WARNING: cs_animate is DEPRECATED. Use cs_custom_animation instead.");
}

void cs_animation_mode(short mode)
{
	error(_error_silent, "CS WARNING: cs_animation_mode is DEPRECATED.");
}

void cs_crouch(bool crouch)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->crouch = crouch;
	}
}

void cs_set_pathfinding_radius(real radius)
{
	error(_error_silent, "CS WARNING cs_set_pathfinding_radius is DEPRECATED");
}

void cs_go_to_vehicle(long vehicle_index)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_vehicle;
		cs->command.ref_index = vehicle_index;
	}
}

void cs_set_behavior(short behavior)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_behavior;
		cs->command.atom_modifier = behavior;
	}
}

void cs_formation(short formation_type, long ai_index, long point_ref, long point_ref_destination)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		if (formation_type >= 0 && formation_type < k_formation_type_count)
		{
			cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
			cs->command.atom_type = _ai_atom_formation;
			cs->command.atom_modifier = formation_type;
			cs->command.integer_parameter1 = ai_index;
			cs->command.ref_index = point_ref;
			cs->command.ref_index2 = point_ref_destination;
		}
		else
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
			error(_error_silent, "CS ERROR: Invalid formation type for cs_formation in script %s", script->name);
			error(_error_silent, "CS ERROR: Valid values are from 0 to 5");
		}
	}
}

void cs_ignore_obstacles(bool ignore)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->ignore_obstacles = ignore;
	}
}

void cs_turn_sharpness(bool valid, real sharpness)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		if (cs_globals.actor_index != NONE)
		{
			actor_datum *actor = DATUM_GET(actor_data, cs_globals.actor_index, actor_datum);
			if (actor->input.vehicle_driver_type != _actor_vehicle_driver_nondirectional_flying)
			{
				hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
				error(_error_silent, "CS WARNING: cs_set_turn_sharpness only applicable to nondirectional flying vehicles (e.g. dropships) in script %s", script->name);
			}
		}
		cs->turn_urgency_valid = valid;
		if (valid)
		{
			cs->turn_urgency = sharpness;
		}
	}
}

void cs_vehicle_speed(real speed)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		if (speed > 0.0f)
		{
			cs->vehicle_speed_valid = true;
			cs->vehicle_speed = speed;
		}
		else
		{
			cs->vehicle_speed_valid = false;
		}
	}
}

void cs_vehicle_speed_instantaneous(real speed)
{
	command_script_datum *cs = NULL;
	if (cs_globals.actor_index != NONE && cs_globals.cs_index != NONE)
	{
		actor_datum *actor = DATUM_GET(actor_data, cs_globals.actor_index, actor_datum);
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		if (actor->input.vehicle_driver_type > _actor_vehicle_driver_none)
		{
			vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(actor->input.vehicle_index, _object_mask_vehicle);
			real new_throttle;
			real speed_per_tick = speed / TICKS_PER_SECOND;
			object_scripting_set_velocity(actor->input.vehicle_index, speed);
			vehicle->vehicle.speed = speed_per_tick;
			cs->vehicle_speed_valid = true;
			cs->vehicle_speed = speed;
			if (fabs(speed_per_tick) < 0.05f)
			{
				new_throttle = 0.0f;
			}
			else
			{
				new_throttle = (real)(speed > 0.0f ? 1.0 : -1.0);
			}
			switch (actor->input.vehicle_driver_type)
			{
			case _actor_vehicle_driver_nondirectional_ground:
				actor->control.hovering_turn.last_throttle_scale = new_throttle;
				break;
			case _actor_vehicle_driver_directional_ground:
				actor->control.turn.last_throttle = new_throttle;
				break;
			}
		}
		else
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
			error(_error_silent, "CS WARNING: cs_vehicle_speed_instantaneous called on non-driver in script %s", script->name);
		}
	}
}

void cs_abort_on_alert(bool abort)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->abort_on_alert = abort;
	}
}

void cs_abort_on_damage(bool abort)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->abort_on_damage = abort;
	}
}

void cs_enable_targeting(bool enable)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->enable_targeting = enable;
		if (enable)
		{
			cs->enable_looking = enable;
		}
	}
}

void cs_enable_looking(bool enable)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->enable_looking = enable;
	}
}

void cs_enable_moving(bool enable)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->enable_moving = enable;
	}
}

void cs_set_style(long style_index)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->style_index = style_index;
		cs->style_index_valid = true;
	}
}

void cs_force_combat_status(short combat_status)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		if (combat_status >= 0 && combat_status < 5)
		{
			cs->forced_combat_status = combat_status;
		}
		else
		{
			error(_error_silent, "CS ERROR: cs_force_combat_status takes an integer between 0 (no override) and %i (active)", 5);
		}
	}
}

void cs_enable_pathfinding_failsafe(bool enable)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->failsafe_pathfinding = enable;
	}
}
