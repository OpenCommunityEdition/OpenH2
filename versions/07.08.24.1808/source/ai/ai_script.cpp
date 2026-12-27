/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_moving.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_flocks.h"
#include "ai/ai_mission_dialogue.h"
#include "ai/ai_orders.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "hs/hs_unit_seats.h"
#include "hs/object_lists.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/damage.h"
#include "objects/object_scripting.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/unit_scripting.h"
#include "units/units.h"
#include "units/vehicles.h"

#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "..\\ai\\ai_script.cpp"

#define AI_INDEX_SQUAD_FROM_STARTING_LOCATION(index) ((short)(((index) & 0x3FFF0000) >> 16))
#define AI_INDEX_STARTING_LOCATION_INDEX(index) ((short)((index) & 0xFFFF))

enum
{
	k_ai_index_none_squad_index = 999
};

enum e_ai_count_type
{
	_ai_count_living = 0,
	_ai_count_swarm,
	_ai_count_nonswarm,
	NUMBER_OF_AI_COUNT_TYPES
};

/* ---------- types */

struct ai_vehicle_candidate
{
	long actor_index;
	real distance_squared;
	bool executing;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
void squads_build_hierarchy(void);
#endif

void cs_transfer_helper(long ai_index, short mode);
long cs_find_player_unit(long actor_index);

static void ai_scripting_kill_internal(long ai_index, bool silent);
static long ai_scripting_count_internal(long ai_index, short count_type, long *original_count_reference, real *strength_reference);
static void ai_scripting_migrate_internal(long source_ai_index, long target_squad_index, bool generate_stimulus, bool advancing_stimulus);
static void ai_scripting_migrate_by_unit_internal(long unit_index, long ai_index, bool generate_stimulus, bool advancing_stimulus);
static short unit_get_driver_seat(long unit_index);
static bool seat_occupied(long vehicle_index, short seat_index, unit_datum *vehicle_unit);
static void ai_vehicle_enter_internal(long ai_index, long vehicle_index, long hs_unit_seat_designator, bool immediate);
static int __cdecl ai_scripting_vehicle_candidate_qsort(void const *p1, void const *p2);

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
	global_script_context.current_actor_index = NONE;
	global_script_context.current_squad_index = NONE;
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

	match_assert(THIS_FILE, 122, ai_string && ai_index_reference);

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
		if (separator == NULL || separator - ai_string >= 32)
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
			strncpy_s(namebuf, sizeof(namebuf), ai_string, separator - ai_string);
			namebuf[separator - ai_string] = '\0';
			squad_index = squad_get_by_name(scenario, namebuf);
			if (squad_index != NONE)
			{
				struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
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
		csstrnzcpy(buffer, "none", bufsize);
	}
	else
	{
		switch (AI_INDEX_GET_TYPE(ai_index))
		{
		case _ai_index_squad:
			{
				struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index)), struct squad_definition);
				csnzprintf(buffer, bufsize, "%s", squad_definition->name);
			}
			break;
		case _ai_index_squad_group:
			{
				struct squad_group_definition *squad_group_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squad_groups, DATUM_INDEX_TO_ABSOLUTE_INDEX(DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index)), struct squad_group_definition);
				csnzprintf(buffer, bufsize, "%s", squad_group_definition->name);
			}
			break;
		case _ai_index_actor:
		case _ai_index_starting_location:
			csnzprintf(buffer, bufsize, "Actor (%i)", ai_index_get_actor(ai_index));
			break;
		default:
			csstrnzcpy(buffer, "<error>", bufsize);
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
		actor_index = datum_absolute_index_to_index(actor_data, absolute_index);
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	}
	else if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_starting_location)
	{
		short squad_index = AI_INDEX_SQUAD_FROM_STARTING_LOCATION(ai_index);
		if (squad_index >= 0 && squad_index < global_scenario_get()->ai_squads.count)
		{
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
			short start_location_index = AI_INDEX_STARTING_LOCATION_INDEX(ai_index);
			if (start_location_index >= 0 && start_location_index < squad_definition->starting_locations.count)
			{
				actor_starting_location_definition *start_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, start_location_index, actor_starting_location_definition);
				squad_actor_iterator iterator;
				squad_actor_iterator_new(&iterator, squad_index);
				actor_datum *actor;
				while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
				{
					if (actor->meta.starting_location_name == *(long *)&start_location->name)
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
		else if (squad_index != k_ai_index_none_squad_index)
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

bool squad_member_of_ai_index(long squad_index, long ai_index)
{
	bool result = false;

	switch (AI_INDEX_GET_TYPE(ai_index))
	{
	case _ai_index_squad:
		result = squad_index == DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
		break;
	case _ai_index_squad_group:
		result = squad_ancestor_of_squad_group(squad_index, DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index));
		break;
	case _ai_index_actor:
	case _ai_index_starting_location:
		result = false;
		break;
	}

	return result;
}

bool actor_member_of_ai_index(long actor_index, long ai_index)
{
	bool result = false;

	switch (AI_INDEX_GET_TYPE(ai_index))
	{
	case _ai_index_squad:
	case _ai_index_squad_group:
		{
			actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
			if (actor->meta.squad_index != NONE)
			{
				result = squad_member_of_ai_index(actor->meta.squad_index, ai_index);
			}
		}
		break;
	case _ai_index_actor:
	case _ai_index_starting_location:
		result = actor_index == ai_index_get_actor(ai_index);
		break;
	}

	return result;
}

long ai_index_get_vehicle(long ai_index)
{
	long vehicle_index = NONE;

	if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_starting_location)
	{
		short squad_index = AI_INDEX_SQUAD_FROM_STARTING_LOCATION(ai_index);
		if (squad_index >= 0 && squad_index < global_scenario_get()->ai_squads.count)
		{
			squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_datum);
			squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
			short start_location_index = AI_INDEX_STARTING_LOCATION_INDEX(ai_index);
			if (start_location_index >= 0 && start_location_index < squad_definition->starting_locations.count)
			{
				actor_starting_location_definition *start_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, start_location_index, actor_starting_location_definition);
				long current_vehicle_index = squad->first_vehicle_index;
				while (current_vehicle_index != NONE)
				{
					vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(current_vehicle_index, _object_mask_vehicle);
					if (vehicle->vehicle.starting_location_name == *(long *)&start_location->name)
					{
						vehicle_index = current_vehicle_index;
						break;
					}
					current_vehicle_index = vehicle->vehicle.next_vehicle_index;
				}
			}
		}
	}

	return vehicle_index;
}

void ai_index_squad_iterator_new(long ai_index, ai_index_squad_iterator *iterator)
{
	match_assert(THIS_FILE, 410, iterator);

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
	squad_datum *result = NULL;

	if (iterator->squad_group_index == NONE)
	{
		if (iterator->next_squad_index != NONE)
		{
			iterator->squad_index = iterator->next_squad_index;
			iterator->next_squad_index = NONE;
			result = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator->squad_index), squad_datum);
		}
	}
	else
	{
		result = squad_group_squad_iterator_next(&iterator->iterator);
		iterator->squad_index = iterator->iterator.squad_index;
	}

	return result;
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
				if (actor->meta.swarm_index != NONE)
				{
					swarm_creature_iterator creature_iterator;
					swarm_creature_iterator_new(actor->meta.swarm_index, &creature_iterator);
					creature_datum *creature;
					while ((creature = swarm_creature_iterator_next(&creature_iterator)) != NULL)
					{
						object_list_add(object_list_index, creature_iterator.creature_index);
					}
				}
			}
		}
	}

	return object_list_index;
}

long object_get_ai(long object_index)
{
	bool valid = false;
	long ai_index;

	if (object_index != NONE)
	{
		object_datum *object = (object_datum *)object_get_and_verify_type(object_index, _object_mask_all);
		if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
		{
			unit_datum *unit = (unit_datum *)object;
			if (unit->unit.actor_index != NONE)
			{
				ai_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.actor_index) | (_ai_index_actor << 30);
				valid = true;
			}
		}
	}

	if (!valid)
	{
		ai_index = AI_INDEX_NONE_ACTOR;
	}

	return ai_index;
}

void ai_scripting_attach_unit(long unit_index, long ai_index)
{
	scenario *scenario = global_scenario_get();

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, scenario, aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_attach_unit 0x%04X %s",
			hs_runtime_get_executing_thread_name(),
			DATUM_INDEX_TO_ABSOLUTE_INDEX(unit_index),
			aibuf);
	}
#endif

	if (AI_INDEX_GET_TYPE(ai_index) != _ai_index_squad)
	{
		error(_error_silent, "Error: could not attach because the ai_index was not that of a squad.");
	}

	if (ai_globals->ai_initialized_for_map && unit_index != NONE && ai_index != NONE)
	{
		long squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
		if (squad_index >= 0 && squad_index < scenario->ai_squads.count)
		{
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
			bool found_actor_variant = false;
			if (squad_definition->character_palette_index != NONE)
			{
				tag_reference *character_palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->ai_character_palette, squad_definition->character_palette_index, tag_reference);
				if (match_assert_return(THIS_FILE, 649, character_palette_entry)->index != NONE)
				{
					character_general_properties *general_properties = character_definition_general_properties_get(character_palette_entry->index);
					match_assert(THIS_FILE, 655, general_properties);
					found_actor_variant = true;
					actor_create(unit_index, character_palette_entry->index, squad_index, TEST_FLAG(squad_definition->flags, _squad_braindead_bit));
					squads_update_dirty_status();
				}
			}
#ifdef DEBUG
			if (!found_actor_variant)
			{
				error(_error_silent, "ai_attach: no actor variant specified for %s, cannot create actor to attach to biped", squad_definition->name);
			}
#endif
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
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_detach_unit 0x%04X",
			hs_runtime_get_executing_thread_name(),
			DATUM_INDEX_TO_ABSOLUTE_INDEX(unit_index));
	}
#endif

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

void ai_scripting_cannot_die(long ai_index, bool cannot_die)
{
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.unit_index != NONE)
		{
			object_scripting_cannot_die(actor->meta.unit_index, cannot_die);
		}
		else if (actor->meta.swarm_index != NONE)
		{
			swarm_creature_iterator creature_iterator;
			swarm_creature_iterator_new(actor->meta.swarm_index, &creature_iterator);
			creature_datum *creature;
			while ((creature = swarm_creature_iterator_next(&creature_iterator)) != NULL)
			{
				object_scripting_cannot_die(creature_iterator.creature_index, cannot_die);
			}
		}
	}
}

void ai_scripting_overcomes_oversteer(long ai_index, bool overcomes_oversteer)
{
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		actor->control.overcomes_oversteer = overcomes_oversteer;
	}
}

bool ai_scripting_vitality_pinned(long ai_index)
{
	bool result = true;
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.unit_index != NONE)
		{
			result = object_scripting_vitality_pinned(actor->meta.unit_index);
		}
		else if (actor->meta.swarm_index != NONE)
		{
			swarm_creature_iterator creature_iterator;
			swarm_creature_iterator_new(actor->meta.swarm_index, &creature_iterator);
			creature_datum *creature;
			while ((creature = swarm_creature_iterator_next(&creature_iterator)) != NULL)
			{
				result = object_scripting_vitality_pinned(creature_iterator.creature_index);
				if (!result)
				{
					break;
				}
			}
		}
		if (!result)
		{
			break;
		}
	}

	return result;
}

void ai_scripting_place(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_place %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}
#endif

	if (ai_index != NONE)
	{
#ifdef TAG_BUILD
		squads_build_hierarchy();
#endif
		if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad || AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad_group)
		{
			ai_index_squad_iterator iterator;
			ai_index_squad_iterator_new(ai_index, &iterator);
			squad_datum *squad;
			while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
			{
				squad_create(iterator.squad_index, NONE, NONE, false, true);
			}
			ai_globals->last_squad_placed = ai_index;
		}
		else if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_starting_location)
		{
			short squad_index = AI_INDEX_SQUAD_FROM_STARTING_LOCATION(ai_index);
			if (squad_index >= 0 && squad_index < global_scenario_get()->ai_squads.count)
			{
				squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_definition);
				short start_location_index = AI_INDEX_STARTING_LOCATION_INDEX(ai_index);
				if (start_location_index >= 0 && start_location_index < squad->starting_locations.count)
				{
					squad_create(squad_index, start_location_index, 1, false, true);
					ai_globals->last_squad_placed = DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index) | (_ai_index_squad << 30);
				}
			}
		}
	}
}

void ai_scripting_place2(long ai_index, short count)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_place %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}
#endif

	if (ai_index != NONE)
	{
#ifdef TAG_BUILD
		squads_build_hierarchy();
#endif
		if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad)
		{
			if (count > 0)
			{
				short squad_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
				squad_create(squad_index, NONE, count, false, true);
			}
		}
		else
		{
			error(_error_silent, "AI WARNING: ai_place <squad> <count> must take a SQUAD");
		}
		ai_globals->last_squad_placed = ai_index;
	}
}

void ai_scripting_place_in_vehicle(long ai_index, long parent_ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_place %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}
#endif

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
				squad_create(iterator.squad_index, NONE, NONE, false, true);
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
	long result = NONE;

	if (ai_index != NONE)
	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(ai_index, &iterator);
		actor_datum *actor = ai_index_actor_iterator_next(&iterator);
		if (actor != NULL)
		{
			result = actor->meta.unit_index;
		}
	}

	return result;
}

void ai_scripting_kill(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_kill %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}
#endif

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
			bool delayed = iterator.actor_index == global_updating_actor_index;
			actor_kill(iterator.actor_index, silent, delayed);
		}
	}
}

void ai_scripting_kill_silent(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_kill_silent %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}
#endif

	ai_scripting_kill_internal(ai_index, true);
}

void ai_scripting_erase(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_erase %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}
#endif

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
						match_assert(THIS_FILE, 1045, DATUM_INDEX_TO_ABSOLUTE_INDEX(vehicle->vehicle.squad_index) == squad_iterator.squad_index);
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
						error(_error_category_ai, _error_silent, "AI ERROR: Tried to delete the same vehicle twice %i", current_vehicle_index);
						match_vwarn(THIS_FILE, 1064, false, NULL);
						break;
					}
				}
				squad->first_vehicle_index = new_vehicle_list;
			}
		}
	}
}

void ai_scripting_disposable(long ai_index, bool disposable)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_disposable %s %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			disposable ? "true" : "false");
	}
#endif

	if (ai_index != NONE)
	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(ai_index, &iterator);
		actor_datum *actor;
		while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			actor->meta.disposable = disposable;
			if (disposable && actor->meta.clump_index != NONE)
			{
				clump_datum *clump = DATUM_GET(clump_data, actor->meta.clump_index, clump_datum);
				clump->contains_disposable = true;
			}
		}
	}
}

void ai_scripting_erase_all(void)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_erase_all",
			hs_runtime_get_executing_thread_name());
	}
#endif

	ai_erase(NONE, false);
}

void ai_scripting_deselect(void)
{
#ifdef DEBUG
	if (ai_globals->ai_initialized_for_map)
	{
		ai_debug_select_actor(NONE, NONE);
	}
#endif
}

void ai_scripting_select_squad(long ai_index)
{
#ifdef DEBUG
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
#endif
}

void ai_scripting_set_deaf(long ai_index, bool deaf)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_set_deaf %s %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			deaf ? "on" : "off");
	}
#endif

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
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_set_blind %s %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			blind ? "on" : "off");
	}
#endif

	if (ai_index != NONE)
	{
		switch (AI_INDEX_GET_TYPE(ai_index))
		{
		case _ai_index_squad:
		case _ai_index_squad_group:
			{
				ai_index_squad_iterator iterator;
				ai_index_squad_iterator_new(ai_index, &iterator);
				squad_datum *squad;
				while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
				{
					squad_set_blind(iterator.squad_index, blind);
				}
			}
			break;
		case _ai_index_actor:
		case _ai_index_starting_location:
			{
				long actor_index = ai_index_get_actor(ai_index);
				if (actor_index != NONE)
				{
					actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
					actor->state.blind = blind;
				}
			}
			break;
		}
	}
}

void ai_magically_see(long ai_index, long target_ai_index)
{
	ai_index_actor_iterator iterator;
	actor_datum *actor;
	c_static_flags<20> clumps_visited;

	clumps_visited.clear();
	ai_index_actor_iterator_new(ai_index, &iterator);
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.clump_index != NONE)
		{
			if (!clumps_visited.test(DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.clump_index)))
			{
				clumps_visited.set(DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.clump_index), true);
				clump_datum *clump = DATUM_GET(clump_data, actor->meta.clump_index, clump_datum);
				long prop_index = clump->first_prop_index;
				while (prop_index != NONE)
				{
					prop_datum *cprop = prop_get(prop_index);
					if (cprop->actor_index != NONE && actor_member_of_ai_index(cprop->actor_index, target_ai_index))
					{
						long prop_ref_index = cprop->first_prop_ref_index;
						while (prop_ref_index != NONE)
						{
							prop_ref_datum *prop_ref = DATUM_GET(prop_ref_data, prop_ref_index, prop_ref_datum);
							if (actor_member_of_ai_index(prop_ref->actor_index, ai_index))
							{
								actor_handle_magic_sight(prop_ref->actor_index, prop_ref_index);
							}
							prop_ref_index = prop_ref->clump_next_prop_ref_index;
						}
					}
					prop_index = cprop->next_prop_index;
				}
			}
		}
		else
		{
			error(_error_category_design, _error_silent, "DESIGNER W.A.S. ALERT!");
			error(_error_category_design, _error_silent, "ai_magically_see called on a guy or guys with no clump");
			error(_error_category_design, _error_silent, "Did you call me on the same ticks that you placed these guys?");
			error(_error_category_design, _error_silent, "Because you CAN'T DO THAT");
			error(_error_category_design, _error_silent, "try sleeping a few seconds after placement");
		}
	}
}

void ai_magically_see_object(long ai_index, long object_index)
{
	if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad)
	{
		c_static_flags<20> clumps_visited;
		clumps_visited.clear();
		long squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
		squad_actor_iterator iterator;
		squad_actor_iterator_new(&iterator, squad_index);
		actor_datum *actor;
		while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
		{
			if (actor->meta.clump_index != NONE)
			{
				if (!clumps_visited.test(DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.clump_index)))
				{
					clumps_visited.set(DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.clump_index), true);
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
			else
			{
				error(_error_category_design, _error_silent, "DESIGNER W.A.S. ALERT!");
				error(_error_category_design, _error_silent, "ai_magically_see called on a guy or guys with no clump");
				error(_error_category_design, _error_silent, "Did you call me on the same ticks that you placed these guys?");
				error(_error_category_design, _error_silent, "Because you CAN'T DO THAT");
				error(_error_category_design, _error_silent, "try sleeping a few seconds after placement");
			}
		}
	}
	else
	{
		error(_error_silent, "AI WARNING: ai_magically_see can only be called on two squads!");
	}
}

void ai_scripting_set_active_camo(long ai_index, bool camo)
{
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		actor_set_active_camo(iterator.actor_index, camo);
	}
}

void ai_scripting_suppress_combat(long ai_index, bool suppress)
{
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		actor->state.suppress_combat = suppress;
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

	match_assert(THIS_FILE, 1397, (count_type >= 0) && (count_type < NUMBER_OF_AI_COUNT_TYPES));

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
				match_unreachable(THIS_FILE, 1438);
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
		if (original_count > 0)
		{
			*strength_reference = strength / (real)original_count;
		}
		else
		{
			*strength_reference = 0.0f;
		}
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

short ai_fighting_count(long ai_index)
{
	short result = 0;

	switch (AI_INDEX_GET_TYPE(ai_index))
	{
	case _ai_index_actor:
	case _ai_index_starting_location:
		{
			long actor_index = ai_index_get_actor(ai_index);
			if (actor_index != NONE && actor_in_combat(actor_index))
			{
				result = 1;
			}
		}
		break;
	case _ai_index_squad:
		{
			long squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
			scenario *scenario = global_scenario_get();
			if (squad_index >= 0 && squad_index < scenario->ai_squads.count)
			{
				squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_datum);
				result = squad->current_in_combat_count;
			}
		}
		break;
	case _ai_index_squad_group:
		{
			long group_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
			scenario *scenario = global_scenario_get();
			if (group_index >= 0 && group_index < scenario->ai_squad_groups.count)
			{
				squad_group_datum *group = DATUM_GET_ABSOLUTE(squad_group_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(group_index), squad_group_datum);
				result = group->current_in_combat_count;
			}
		}
		break;
	}

	return result;
}

void ai_scripting_migrate(long source_index, long target_index)
{
#ifdef DEBUG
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
#endif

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
	short migration_count = 0;

	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(source_ai_index, &iterator);
		while (ai_index_actor_iterator_next(&iterator) != NULL)
		{
			actor_change_squad(iterator.actor_index, (short)target_squad_index);
			migration_count++;
		}
	}

	{
		long squadless_actor_index = ai_globals->first_squadless_actor_index;
		while (squadless_actor_index != NONE)
		{
			actor_datum *actor = DATUM_GET(actor_data, squadless_actor_index, actor_datum);
			if (actor->meta.target_squad_index != NONE && squad_member_of_ai_index(actor->meta.target_squad_index, source_ai_index))
			{
				actor->meta.target_squad_index = target_squad_index;
			}
			squadless_actor_index = actor->meta.next_actor_index;
		}
	}

	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(source_ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			long next_vehicle_index = NONE;
			long vehicle_index = squad->first_vehicle_index;
			while (vehicle_index != NONE)
			{
				vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);
				match_assert(THIS_FILE, 1607, DATUM_INDEX_TO_ABSOLUTE_INDEX(vehicle->vehicle.squad_index) == iterator.squad_index);
				next_vehicle_index = vehicle->vehicle.next_vehicle_index;
				squad_vehicle_change_squad(vehicle_index, target_squad_index);
				vehicle_index = next_vehicle_index;
			}
		}
	}

	if (migration_count > 0 && target_squad_index != NONE)
	{
		ai_handle_squad_placement(target_squad_index);
	}

	squads_update_dirty_status();
}

void ai_scripting_migrate_by_unit(long object_list_index, long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_migration || ai_debug.print_scripting)
	{
		char target_name[512];
		ai_index_to_string(ai_index, global_scenario_get(), target_name, sizeof(target_name));
		error(_error_silent, "%s: ai_migrate_by_unit <some guys> %s",
			hs_runtime_get_executing_thread_name(),
			target_name);
	}
#endif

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
					if (TEST_BIT(_object_mask_unit, child_object->object.object_identifier.get_type()))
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
	error(_error_silent, "AI WARNING: ai scripting migrate by unit is DEPRECATED");
}

void ai_scripting_migrate_and_speak(long source_index, long target_index, char const *speech_type)
{
#ifdef DEBUG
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
#endif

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
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_allegiance %d %d",
			hs_runtime_get_executing_thread_name(),
			team1_index,
			team2_index);
	}
#endif

	if (team1_index != NONE && team2_index != NONE)
	{
		short player_ally_team_index = NONE;
		short incident_threshold = NONE;
		short incident_decay_timer = NONE;
		bool ally_suspicious = false;

		if (team1_index == _campaign_team_player)
		{
			player_ally_team_index = team2_index;
		}
		else if (team2_index == _campaign_team_player)
		{
			player_ally_team_index = team1_index;
		}

		if (player_ally_team_index != NONE)
		{
			real traitor_timer[4] = { 10.0f, 15.0f, 40.0f, 90.0f };
			long difficulty_level = game_difficulty_level_get();
			ally_suspicious = true;
			incident_threshold = 5;
			match_assert(THIS_FILE, 1786, difficulty_level>=0 && difficulty_level<NUMBEROF(traitor_timer));
			incident_decay_timer = (short)game_seconds_to_ticks_round(traitor_timer[difficulty_level]);
		}

		game_allegiance_create(
			team1_index,
			ally_suspicious && team1_index == player_ally_team_index,
			team2_index,
			ally_suspicious && team2_index == player_ally_team_index,
			incident_threshold,
			incident_decay_timer);
	}
}

void ai_scripting_allegiance_remove(short team1_index, short team2_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_allegiance_remove %d %d",
			hs_runtime_get_executing_thread_name(),
			team1_index,
			team2_index);
	}
#endif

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

short ai_enter_squad_vehicles(long ai_index)
{
	enum
	{
		k_max_squad_seats = 320
	};

	unit_seat_source seat_array[k_max_squad_seats];
	unsigned long seat_taken[BIT_VECTOR_SIZE_IN_LONGS(k_max_squad_seats)];
	short num_seats = 0;
	short seats_assigned_count = 0;
	short unassigned_actor_count = 0;

	csmemset(seat_taken, 0, sizeof(seat_taken));

	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			long vehicle_index = squad->first_vehicle_index;
			while (vehicle_index != NONE && num_seats < k_max_squad_seats)
			{
				vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);
				num_seats += unit_get_all_seats(vehicle_index, &seat_array[num_seats], k_max_squad_seats - num_seats);
				vehicle_index = vehicle->vehicle.next_vehicle_index;
			}
			if (num_seats >= k_max_squad_seats)
			{
				break;
			}
		}
	}

	for (short i = 0; i < num_seats; i++)
	{
		unit_datum *unit = (unit_datum *)object_get_and_verify_type(seat_array[i].unit_index, _object_mask_unit);
		short seat_index = seat_array[i].seat_index;
		if (seat_occupied(seat_array[i].unit_index, seat_index, unit))
		{
			BIT_VECTOR_SET_FLAG(seat_taken, i, true);
		}
	}

	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(ai_index, &iterator);
		while (ai_index_actor_iterator_next(&iterator) != NULL)
		{
			if (!actor_executing(iterator.actor_index, _vehicle_behavior))
			{
				unassigned_actor_count++;
			}
		}
	}

	while (true)
	{
		short best_seat_array_index = NONE;
		real best_seat_preference = 0.0f;
		long last_new_vehicle_index = NONE;
		bool driver_seat_filled = false;

		for (short i = 0; i < num_seats; i++)
		{
			if (seat_array[i].unit_index != last_new_vehicle_index)
			{
				last_new_vehicle_index = seat_array[i].unit_index;
				long root_unit_index = ai_get_root_vehicle(last_new_vehicle_index);
				unit_datum *root_unit = (unit_datum *)object_get_and_verify_type(root_unit_index, _object_mask_unit);
				match_assert(THIS_FILE, 1958, TEST_BIT(_object_mask_unit, object_get_type(root_unit_index)));
				short current_driver_seat_index = unit_get_driver_seat(root_unit_index);
				driver_seat_filled = seat_occupied(root_unit_index, current_driver_seat_index, root_unit);
			}

			if (!BIT_VECTOR_TEST_FLAG(seat_taken, i))
			{
				unit_seat const *definition = seat_array[i].seat;
				real priority = 0.0f;

				if (definition->flags.test(_unit_seat_driver_bit))
				{
					if (definition->flags.test(_unit_seat_gunner_bit))
					{
						priority += 3.0f;
					}
					else if (unassigned_actor_count > 0)
					{
						priority += 5.0f;
					}
					else
					{
						priority += 0.0f;
					}
				}
				else if (definition->flags.test(_unit_seat_gunner_bit))
				{
					if (driver_seat_filled)
					{
						priority += 20.0f;
					}
					else
					{
						priority = 0.0f;
					}
				}
				else if (!definition->flags.test(_unit_seat_boarding_bit))
				{
					if (driver_seat_filled)
					{
						priority += 1.0f;
					}
					else
					{
						priority = 0.0f;
					}
				}

				if (priority > best_seat_preference)
				{
					best_seat_preference = priority;
					best_seat_array_index = i;
				}
			}
		}

		if (best_seat_array_index != NONE)
		{
			long unit_index = seat_array[best_seat_array_index].unit_index;
			short seat_index = seat_array[best_seat_array_index].seat_index;
			long best_actor_index = NONE;
			real best_actor_distance_sq = k_real_max;

			if (best_seat_preference == 0.0f)
			{
				break;
			}

			real_point3d unit_position;
			object_get_origin(unit_index, &unit_position);

			{
				ai_index_actor_iterator iterator;
				ai_index_actor_iterator_new(ai_index, &iterator);
				actor_datum *actor;
				while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
				{
					if (!actor_executing(iterator.actor_index, _vehicle_behavior) && actor->input.root_vehicle_index == NONE)
					{
						real distance_sq = distance_squared3d(&actor->input.position.body_position, &unit_position);
						if (distance_sq < best_actor_distance_sq)
						{
							best_actor_distance_sq = distance_sq;
							best_actor_index = iterator.actor_index;
						}
					}
				}
			}

			if (best_actor_index != NONE)
			{
				behavior_state state;
				csmemset(&state, 0, sizeof(state));
				behavior_vehicle_setup_scripted(unit_index, seat_index, &state.joint.vehicle);
				if (behavior_change(best_actor_index, 1, _vehicle_behavior, &state))
				{
					seats_assigned_count++;
					unassigned_actor_count--;
				}
			}

			BIT_VECTOR_SET_FLAG(seat_taken, best_seat_array_index, true);
		}
		else
		{
			break;
		}
	}

	return seats_assigned_count;
}

static short unit_get_driver_seat(long unit_index)
{
	unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);
	struct unit_definition *unit_definition = (struct unit_definition *)tag_get(UNIT_DEFINITION_TAG, unit->definition_index);
	match_assert(THIS_FILE, 1842, unit_definition);

	short driver_seat_index = NONE;

	for (short seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
	{
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, unit_seat);
		if (seat->flags.test(_unit_seat_driver_bit))
		{
			driver_seat_index = seat_index;
			break;
		}
	}

	return driver_seat_index;
}

static bool seat_occupied(long vehicle_index, short seat_index, unit_datum *vehicle_unit)
{
	bool occupied = false;

	if (unit_seat_filled(vehicle_index, seat_index))
	{
		occupied = true;
	}
	else if (vehicle_unit->object.object_identifier.get_type() == _object_type_vehicle)
	{
		vehicle_datum *vehicle = (vehicle_datum *)vehicle_unit;
		if ((FLAG(seat_index) & vehicle->vehicle.disallowed_seats) != 0
			|| (FLAG(seat_index) & vehicle->vehicle.reserved_seats) != 0)
		{
			occupied = true;
		}
	}

	return occupied;
}

void ai_vehicle_enter(long ai_index, long unit_index, long hs_unit_seat_designator)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_go_to_vehicle %s 0x%04X hs_seat_designator: 0x%x08",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			DATUM_INDEX_TO_ABSOLUTE_INDEX(unit_index),
			hs_unit_seat_designator);
	}
#endif

	ai_vehicle_enter_internal(ai_index, unit_index, hs_unit_seat_designator, false);
}

static void ai_vehicle_enter_internal(long ai_index, long vehicle_index, long hs_unit_seat_designator, bool immediate)
{
	unit_datum *vehicle = (unit_datum *)object_try_and_get_and_verify_type(vehicle_index, _object_mask_unit);

	if (ai_index != NONE && vehicle != NULL)
	{
		real_point3d vehicle_position;
		ai_vehicle_candidate candidates[64];
		ai_index_actor_iterator iterator;
		actor_datum *actor;
		unit_seat_source seat_array[64];
		short candidate_count = 0;
		short seat_count = 0;

		vehicle_index = vehicle_get_ultimate_parent(vehicle_index);
		object_get_origin(vehicle_index, &vehicle_position);

		seat_count = (short)hs_get_unit_seats(
			vehicle_index,
			hs_unit_seat_designator,
			_vehicle_seat_desire_any,
			_unit_seat_empty,
			seat_array,
			NUMBEROF(seat_array));

		if (seat_count > 0)
		{
			ai_index_actor_iterator_new(ai_index, &iterator);
			while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
			{
				if (actor->input.root_vehicle_index == vehicle_index)
				{
					// Already in this vehicle.
				}
				else if (candidate_count < NUMBEROF(candidates))
				{
					candidates[candidate_count].actor_index = iterator.actor_index;
					candidates[candidate_count].distance_squared = distance_squared3d(&actor->input.position.body_position, &vehicle_position);
					candidates[candidate_count].executing = actor_executing(iterator.actor_index, _vehicle_behavior);
					candidate_count++;
				}
			}

			qsort(candidates, candidate_count, sizeof(ai_vehicle_candidate), ai_scripting_vehicle_candidate_qsort);

			for (short i = 0; i < candidate_count; i++)
			{
				actor_datum *actor = DATUM_GET(actor_data, candidates[i].actor_index, actor_datum);
				real best_priority = 0.0f;
				short best_seat = NONE;

				for (short j = 0; j < seat_count; j++)
				{
					unit_seat_source *seat = &seat_array[j];
					if (seat->unit_index != NONE
						&& seat->seat_index != NONE
						&& unit_has_animation_to_enter_seat(actor->meta.unit_index, seat->unit_index, seat->seat_index))
					{
						real priority;
						if (seat->seat->flags.test(_unit_seat_driver_bit))
						{
							priority = 3.0f;
						}
						else if (seat->seat->flags.test(_unit_seat_gunner_bit))
						{
							priority = 2.0f;
						}
						else if (!seat->seat->flags.test(_unit_seat_boarding_bit))
						{
							priority = 1.0f;
						}
						else
						{
							priority = 0.1f;
						}

						if (priority > best_priority)
						{
							best_priority = priority;
							best_seat = j;
						}
					}
				}

				if (best_seat != NONE)
				{
					unit_seat_source *source = &seat_array[best_seat];
					unit_datum *unit = (unit_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
					bool success = false;

					if (unit->object.parent_object_index != NONE
						&& unit->unit.parent_seat_index != NONE
						&& unit->object.parent_object_index != source->unit_index)
					{
						unit_action_submit(actor->meta.unit_index, immediate ? _unit_action_vehicle_exit_immediate : _unit_action_vehicle_exit);
					}

					if (immediate)
					{
						unit_action_request request;
						request.type = _unit_action_vehicle_enter;
						request.vehicle_enter.vehicle_index = source->unit_index;
						request.vehicle_enter.seat_index = source->seat_index;
						request.vehicle_enter.immediate = true;
						request.vehicle_enter.force_entry = false;
						success = unit_action_submit(actor->meta.unit_index, &request);
					}
					else
					{
						behavior_state state;
						csmemset(&state, 0, sizeof(state));
						behavior_vehicle_setup_scripted(source->unit_index, source->seat_index, &state.joint.vehicle);
						success = behavior_change(candidates[i].actor_index, 1, _vehicle_behavior, &state);
					}

					if (success)
					{
						source->unit_index = NONE;
						source->seat_index = NONE;
					}
				}
			}
		}
	}
}

static int __cdecl ai_scripting_vehicle_candidate_qsort(void const *p1, void const *p2)
{
	ai_vehicle_candidate const *candidate1 = (ai_vehicle_candidate const *)p1;
	ai_vehicle_candidate const *candidate2 = (ai_vehicle_candidate const *)p2;

	if (candidate1->executing != candidate2->executing)
	{
		return candidate1->executing ? 1 : -1;
	}
	if (candidate1->distance_squared < candidate2->distance_squared)
	{
		return -1;
	}
	if (candidate1->distance_squared > candidate2->distance_squared)
	{
		return 1;
	}

	return 0;
}

void ai_vehicle_enter2(long ai_index, long unit_index)
{
	ai_vehicle_enter(ai_index, unit_index, NONE);
}

void ai_vehicle_enter_immediate(long ai_index, long vehicle_index, long hs_unit_seat_designator)
{
	ai_vehicle_enter_internal(ai_index, vehicle_index, hs_unit_seat_designator, true);
}

void ai_vehicle_enter_immediate2(long ai_index, long vehicle_index)
{
	ai_vehicle_enter_immediate(ai_index, vehicle_index, NONE);
}

void ai_scripting_exit_vehicle(long ai_index, long hs_unit_seat_designator)
{
	char aibuf[256];
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_exit_vehicle %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}
#endif

	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		bool match = hs_unit_seat_designator == NONE;
		if (!match && actor->input.root_vehicle_index != NONE)
		{
			match = hs_unit_in_seat(actor->meta.unit_index, hs_unit_seat_designator);
		}
		if (match && actor->input.root_vehicle_index != NONE && actor->meta.unit_index != NONE)
		{
			unit_action_submit(actor->meta.unit_index, _unit_action_vehicle_exit);
		}
	}
}

void ai_scripting_exit_vehicle2(long ai_index)
{
	ai_scripting_exit_vehicle(ai_index, NONE);
}

void ai_scripting_braindead(long ai_index, bool braindead)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_braindead %s %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			braindead ? "on" : "off");
	}
#endif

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

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_braindead_by_unit <some guys> %s",
			hs_runtime_get_executing_thread_name(),
			braindead ? "on" : "off");
	}
#endif

	while (object_index != NONE)
	{
		unit_datum *unit = (unit_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_unit);
		if (unit != NULL)
		{
			long actor_index = unit->unit.actor_index;
			if (actor_index != NONE)
			{
				actor_braindead(actor_index, braindead);
			}
			long child_object_index = unit->object.first_child_object_index;
			while (child_object_index != NONE)
			{
				object_datum *child_object = (object_datum *)object_get_and_verify_type(child_object_index, _object_mask_all);
				if (TEST_BIT(_object_mask_unit, child_object->object.object_identifier.get_type()))
				{
					unit_datum *child_unit = (unit_datum *)child_object;
					long child_actor_index = child_unit->unit.actor_index;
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

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_disregard <some guys> %s",
			hs_runtime_get_executing_thread_name(),
			ignore ? "on" : "off");
	}
#endif

	while (object_index != NONE)
	{
		unit_datum *unit = (unit_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_unit);
		if (unit != NULL)
		{
			unit->unit.flags.set(_unit_ignored_by_actors_bit, ignore);
		}
		object_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}
}

void ai_scripting_prefer_target(long object_list_index, bool prefer)
{
	long object_list_reference_index;
	long object_index = object_list_get_first(object_list_index, &object_list_reference_index);

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_prefer_target <some guys> %s",
			hs_runtime_get_executing_thread_name(),
			prefer ? "on" : "off");
	}
#endif

	while (object_index != NONE)
	{
		unit_datum *unit = (unit_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_unit);
		if (unit != NULL)
		{
			unit->unit.flags.set(_unit_preferred_target_bit, prefer);
		}
		object_index = object_list_get_next(object_list_index, &object_list_reference_index);
	}
}

void ai_scripting_teleport_to_starting_location_if_outside_bsp(long ai_index)
{
	if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad || AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad_group)
	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.squad_index), struct squad_definition);
			if (match_assert_return(THIS_FILE, 2485, squad_definition)->starting_locations.count > 0)
			{
				long actor_indices[256];
				long actor_count = 0;
				short teleported_count = 0;
				unsigned long used_locations[1];
				csmemset(used_locations, 0, sizeof(used_locations));

				{
					squad_actor_iterator actor_iterator;
					squad_actor_iterator_new(&actor_iterator, iterator.squad_index);
					actor_datum *actor;
					while ((actor = squad_actor_iterator_next(&actor_iterator)) != NULL)
					{
						if (!actor_runtime_within_structure_bsp(actor_iterator.index) && actor->meta.unit_index != NONE)
						{
							actor_indices[actor_count++] = actor_iterator.index;
						}
					}
				}

				{
					long squadless_actor_index = ai_globals->first_squadless_actor_index;
					while (squadless_actor_index != NONE)
					{
						actor_datum *squadless_actor = DATUM_GET(actor_data, squadless_actor_index, actor_datum);
						if (!actor_runtime_within_structure_bsp(squadless_actor_index)
							&& squadless_actor->meta.unit_index != NONE
							&& squadless_actor->meta.target_squad_index == iterator.squad_index)
						{
							actor_indices[actor_count++] = squadless_actor_index;
						}
						squadless_actor_index = squadless_actor->meta.next_actor_index;
					}
				}

				for (short c = 0; c < actor_count; c++)
				{
					long actor_index = actor_indices[c];
					actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
					real best_distance_sq = k_real_max;
					short best_location_index = NONE;

					for (short attempt_index = 0; attempt_index < 2; attempt_index++)
					{
						best_distance_sq = k_real_max;
						best_location_index = NONE;

						for (short location_index = 0; location_index < squad_definition->starting_locations.count; location_index++)
						{
							if (!BIT_VECTOR_TEST_FLAG(used_locations, location_index))
							{
								actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, location_index, actor_starting_location_definition);
								real distance_sq = ai_distance_squared3d(&starting_location->position, &actor->input.position.body_position);
								if (distance_sq < best_distance_sq)
								{
									best_distance_sq = distance_sq;
									best_location_index = location_index;
								}
							}
						}

						if (best_location_index != NONE)
						{
							break;
						}
						csmemset(used_locations, 0, sizeof(used_locations));
					}

					if (best_location_index != NONE)
					{
						actor_starting_location_definition *starting_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, best_location_index, actor_starting_location_definition);
						real_point3d point;
						ai_point_get_position(&starting_location->position, &point);
						object_stop_having_parent(actor->meta.unit_index);
						object_set_position(actor->meta.unit_index, &point, NULL, NULL, NULL);
						BIT_VECTOR_SET_FLAG(used_locations, best_location_index, true);
						teleported_count++;

						if (actor_switch_bsp(actor_index))
						{
							if (actor->meta.target_squad_index == iterator.squad_index)
							{
								squadless_detach_actor(actor_index);
								squad_attach_actor(actor_index, (short)iterator.squad_index, true);
							}
						}
						else if (actor->meta.squad_index == iterator.squad_index)
						{
							actor->meta.target_squad_index = iterator.squad_index;
							squad_detach_actor(actor_index, false);
							squadless_attach_actor(actor_index);
						}
					}
				}

				if (teleported_count > 0)
				{
					ai_handle_squad_placement(iterator.squad_index);
				}
			}
		}
	}
	else
	{
		error(_error_category_design, _error_silent, "AI WARNING: Can call ai_teleport_to_starting_location_if_outside_map on a squad or squad_group ONLY");
	}
}

void ai_scripting_renew(long ai_index)
{
	char aibuf[256];
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_renew %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}
#endif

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
					get_random_seed_address(),
					"ai-grenade-count",
					THIS_FILE,
					2642,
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
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[512];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_force_active %s %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			active ? "true" : "false");
	}
#endif

	if (ai_globals->ai_initialized_for_map && ai_index != NONE)
	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			SET_FLAG(squad->flags, _squad_runtime_force_active_bit, active);
		}
	}
}

void ai_scripting_force_active_by_unit(long unit_index, bool active)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_force_active_by_unit <some unit> %s",
			hs_runtime_get_executing_thread_name(),
			active ? "true" : "false");
	}
#endif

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
#ifdef DEBUG
			else
			{
				squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_definition);
				error(_error_silent, "ai_force_active_by_unit: unit is a member of squad %s, you must use ai_force_active instead",
					squad->name);
			}
#endif
		}
	}
}

void ai_scripting_reconnect(void)
{
#ifdef TAG_BUILD
	ai_scenario_attach_structure_bsp(global_scenario_get(), global_structure_bsp_index_get(), global_structure_bsp_get());
#endif
}

void ai_scripting_playfight(long ai_index, bool playfight)
{
	error(_error_silent, "AI WARNING: ai_scripting_playfight is DEPRECATED");
}

void ai_scripting_berserk(long ai_index, bool berserk)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_berserk %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}
#endif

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
			squad->team_index = (char)team_index;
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
	error(_error_silent, "AI WARNING: ai_scripting_allow_dormant is DEPRECATED!");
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
			error(_error_category_ai, _error_silent, "AI ERROR: ai_set_order: invalid Ai index");
		}
	}
	else
	{
		error(_error_category_ai, _error_silent, "AI ERROR: ai_set_order: invalid order");
	}
}

bool ai_scripting_trigger_test(char const *trigger_name, long ai_index)
{
	bool result = false;
	long trigger_index = trigger_get_by_name(trigger_name);

	if (trigger_index != NONE)
	{
		if (ai_index != NONE)
		{
			e_ai_index_type ai_type = (e_ai_index_type)AI_INDEX_GET_TYPE(ai_index);
			if (ai_type == _ai_index_squad)
			{
				long squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
				result = trigger_test((short)trigger_index, squad_index, NONE);
			}
			else if (ai_type == _ai_index_squad_group)
			{
				long squad_group_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
				result = trigger_test((short)trigger_index, NONE, squad_group_index);
			}
			else
			{
				match_assert(THIS_FILE, 2879, ai_type==_ai_index_actor || ai_type==_ai_index_starting_location);
				error(_error_silent, "AI ERROR: Unable to test trigger %s on unsupported ai type %s",
					trigger_name,
					ai_type == _ai_index_actor ? "actor" : "starting location");
			}
		}
	}
	else
	{
		error(_error_silent, "AI ERROR: Unable to find trigger %s", trigger_name);
	}

	return result;
}

short ai_spawn_count(long ai_index)
{
	short result = 0;
	ai_index_squad_iterator iterator;
	ai_index_squad_iterator_new(ai_index, &iterator);
	squad_datum *squad;
	while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
	{
		result += squad->spawn_count;
	}

	return result;
}

void ai_scripting_verify_tags(void)
{
	ai_verify_tags();
	console_printf("AI tags verified");
}

bool ai_vehicle_overturned(long vehicle_index)
{
	bool overturned = false;
	if (vehicle_index != NONE)
	{
		overturned = vehicle_is_flipped(vehicle_index);
	}

	return overturned;
}

void ai_vehicle_flip(long vehicle_index)
{
	unit_action_request request;
	request.type = _unit_action_vehicle_flip;
	request.vehicle_flip.flipper_unit_index = NONE;
	unit_action_submit(vehicle_index, &request);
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
				unit_datum *unit = (unit_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
				if (unit->object.parent_object_index != NONE)
				{
					object_datum *parent_object = (object_datum *)object_get_and_verify_type(unit->object.parent_object_index, _object_mask_all);
					if (parent_object->object.object_identifier.get_type() == _object_type_vehicle)
					{
						result = unit->object.parent_object_index;
					}
				}
			}
		}
	}
	else
	{
		error(_error_silent, "AI WARNING: Unable to retrieve vehicle for squads or squad-groups (only individual actors)");
	}

	return result;
}

long ai_vehicle_get_from_starting_location(long ai_index)
{
	long result = NONE;
	if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_starting_location)
	{
		result = ai_index_get_vehicle(ai_index);
	}
	else
	{
		error(_error_silent, "AI WARNING: ai_vehicle_get_from_starting_location can only take a starting location");
	}

	return result;
}

bool ai_vehicle_reserve_seat(long vehicle_index, string_id hs_unit_seat_designator, bool reserve)
{
	bool success = false;
	if (vehicle_index != NONE)
	{
		unit_seat_source seat_array[64];
		short num_seats = unit_get_all_seats(vehicle_index, seat_array, NUMBEROF(seat_array));
		for (short seat_index = 0; seat_index < num_seats; seat_index++)
		{
			unit_seat_source *source = &seat_array[seat_index];
			if (source->seat->label == hs_unit_seat_designator && object_get_type(source->unit_index) == _object_type_vehicle)
			{
				vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(source->unit_index, _object_mask_vehicle);
				reserve
					? (vehicle->vehicle.disallowed_seats |= FLAG(source->seat_index))
					: (vehicle->vehicle.disallowed_seats &= ~FLAG(source->seat_index));
				success = true;
				break;
			}
		}
	}

	return success;
}

bool ai_vehicle_reserve(long vehicle_index, bool reserve)
{
	bool success = false;
	if (vehicle_index != NONE)
	{
		unit_seat_source seat_array[64];
		short num_seats = unit_get_all_seats(vehicle_index, seat_array, NUMBEROF(seat_array));
		long previous_vehicle_index = NONE;
		for (short seat_index = 0; seat_index < num_seats; seat_index++)
		{
			unit_seat_source *source = &seat_array[seat_index];
			if (previous_vehicle_index != source->unit_index)
			{
				if (object_get_type(source->unit_index) == _object_type_vehicle)
				{
					vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(source->unit_index, _object_mask_vehicle);
					if (reserve)
					{
						vehicle->vehicle.disallowed_seats = 0xFFFFFFFF;
					}
					else
					{
						vehicle->vehicle.disallowed_seats = 0;
					}
				}
				previous_vehicle_index = source->unit_index;
			}
		}
		success = true;
	}

	return success;
}

short ai_scripting_combat_status(long ai_index)
{
	short result = 0;
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->state.combat_status > result)
		{
			result = actor->state.combat_status;
		}
	}

	return result;
}

real ai_scripting_play_sound_internal(long actor_index, long cs_index, long sound_definition_index, string_id sound_effect_id, real blocking_fraction, real scale)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	real total_playing_seconds;
	real result = 0.0f;

	scripted_sound_new_with_effect_id(sound_definition_index, actor->meta.unit_index, scale, sound_effect_id, &total_playing_seconds);
	total_playing_seconds *= blocking_fraction;
	long playing_ticks = game_seconds_to_ticks_round(total_playing_seconds);
	result = total_playing_seconds;

	if (cs_index != NONE)
	{
		command_script_datum *cs = DATUM_GET(command_script_data, cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_pause;
		cs->command.parameter1 = (real)playing_ticks;
	}
	else
	{
		actor_suppress_shooting(actor_index, (short)playing_ticks);
	}

	return result;
}

short ai_play_line(long ai_index, string_id line_name)
{
	real max_duration = 0.0f;
	if (line_name != _string_id_invalid)
	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(ai_index, &iterator);
		if (ai_index_actor_iterator_next(&iterator) != NULL)
		{
			real duration;
			mission_dialogue_play_line(iterator.actor_index, NONE, line_name, &duration);
			if (duration > max_duration)
			{
				max_duration = duration;
			}
		}
	}

	return (short)hs_seconds_to_ticks(max_duration);
}

short ai_play_line_at_player(long ai_index, string_id line_name)
{
	real max_duration = 0.0f;
	if (line_name != _string_id_invalid)
	{
		ai_index_actor_iterator actor_iterator;
		ai_index_actor_iterator_new(ai_index, &actor_iterator);
		if (ai_index_actor_iterator_next(&actor_iterator) != NULL)
		{
			real const k_max_range = 15.0f;
			prop_ref_datum *pref;
			real best_score = 0.0f;
			long best_pref_index = NONE;
			long actor_index = actor_iterator.actor_index;
			real duration = 0.0f;

			mission_dialogue_play_line(actor_index, NONE, line_name, &duration);
			if (duration > max_duration)
			{
				max_duration = duration;
			}

			actor_prop_ref_iterator iterator;
			actor_prop_ref_iterator_new(&iterator, actor_index);
			while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
			{
				prop_datum *prop = prop_get(pref->prop_index);
				if (prop->player)
				{
					real score = 0.1f;
					if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
					{
						score += 15.0f;
					}
					if (pref->distance < k_max_range)
					{
						score += k_max_range - pref->distance;
					}
					if (score > best_score)
					{
						best_score = score;
						best_pref_index = iterator.index;
					}
				}
			}

			if (best_pref_index != NONE)
			{
				actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
				prop_ref_datum *best_pref = DATUM_GET(prop_ref_data, best_pref_index, prop_ref_datum);
				if (actor->control.glance_priority <= _glance_priority_aim)
				{
					actor->control.glance_timer = (short)game_seconds_to_ticks_round(2.0f);
					actor->control.glance_direction.type = _direction_specification_object;
					actor->control.glance_direction.object_index = best_pref->object_index;
					actor->control.glance_priority = _glance_priority_aim;
				}
			}
			else
			{
				error(_error_silent, "AI WARNING: ai_play_line_at_player unable to find player to play line AT");
			}
		}
	}

	return (short)hs_seconds_to_ticks(max_duration);
}

short ai_play_line_on_object(long object_index, string_id line_name)
{
	real duration = 0.0f;
	if (line_name != _string_id_invalid)
	{
		mission_dialogue_play_line_on_object(object_index, line_name, &duration);
	}

	return (short)hs_seconds_to_ticks(duration);
}

bool ai_scripting_wall_lean(long ai_index)
{
	bool result = false;
	long actor_index = ai_index_get_actor(ai_index);
	if (actor_index != NONE)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		result = unit_action_submit(actor->meta.unit_index, _unit_action_wall_lean);
	}

	return result;
}

bool ai_scripting_pathfinding_generate_all(void)
{
	bool result = pathfinding_data_generate_all();
	return result;
}

bool flock_start(string_id flock_name)
{
	bool result = false;
	long flock_index = flock_get_by_name(flock_name);
	if (flock_index != NONE)
	{
		flock_datum *flock = DATUM_GET(flocks_data, flock_index, flock_datum);
		flock->emitting = true;
		result = true;
	}

	return result;
}

bool flock_stop(string_id flock_name)
{
	bool result = false;
	long flock_index = flock_get_by_name(flock_name);
	if (flock_index != NONE)
	{
		flock_datum *flock = DATUM_GET(flocks_data, flock_index, flock_datum);
		flock->emitting = false;
		result = true;
	}

	return result;
}

bool ai_scripting_flock_create(string_id flock_name)
{
	bool placed = false;
	short flock_definition_index = flock_definition_get_by_name(flock_name);
	if (flock_definition_index != NONE)
	{
		flock_definition *definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3299, global_scenario_get())->ai_flocks, flock_definition_index, flock_definition);
		if (definition->bsp_index == global_structure_bsp_index_get())
		{
			placed = flock_place(flock_definition_index);
		}
		else
		{
			error(_error_silent, "AI WARNING: Can't create flock on an inactive bsp");
		}
	}

	return placed;
}

bool ai_scripting_flock_delete(string_id flock_name)
{
	bool result = false;
	long flock_index = flock_get_by_name(flock_name);
	if (flock_index != NONE)
	{
		flock_delete(flock_index);
		result = true;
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

	result = cs_attach_joint_command_script(script_index, NONE, actor_indices, 2);

done:
#ifdef DEBUG
	if (!result)
	{
		hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, script_index, hs_script);
		error(_error_silent, "CS WARNING: Unable to attach joint command script %s", script->name);
	}
#endif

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

	result = cs_attach_joint_command_script(script_index, NONE, actor_indices, 3);

done:
#ifdef DEBUG
	if (!result)
	{
		hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, script_index, hs_script);
		error(_error_silent, "CS WARNING: Unable to attach joint command script %s", script->name);
	}
#endif

	return result;
}

bool ai_scene_start1(string_id scene_name, long cs_index, long ai_index0)
{
	bool result = false;
	if (scene_name != _string_id_invalid)
	{
		result = mission_dialogue_start_scene(scene_name, cs_index, ai_index0, NONE, NONE);
	}

	return result;
}

bool ai_scene_start2(string_id scene_name, long cs_index, long ai_index0, long ai_index1)
{
	bool result = false;
	if (scene_name != _string_id_invalid)
	{
		result = mission_dialogue_start_scene(scene_name, cs_index, ai_index0, ai_index1, NONE);
	}

	return result;
}

bool ai_scene_start3(string_id scene_name, long cs_index, long ai_index0, long ai_index1, long ai_index2)
{
	bool result = false;
	if (scene_name != _string_id_invalid)
	{
		result = mission_dialogue_start_scene(scene_name, cs_index, ai_index0, ai_index1, ai_index2);
	}

	return result;
}

bool ai_scene_played(string_id scene_name)
{
	bool result = false;
	if (scene_name != _string_id_invalid)
	{
		result = mission_dialogue_scene_played(scene_name);
	}

	return result;
}

void ai_scripting_render_paths_all(void)
{
#ifdef DEBUG
	ai_debug.render_paths = true;
	ai_debug.render_paths_raw = true;
	ai_debug.render_paths_smoothed = true;
	ai_debug.render_paths_avoided = true;
	ai_debug.render_paths_avoidance_obstacles = true;
	ai_debug.render_paths_error_thresholds = true;
#endif
}

bool ai_index_player_nearby(long ai_index, real radius)
{
	real distance_sq = radius * radius;
	bool result = false;
	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		c_data_iterator<player_datum> player_iterator;
		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			if (player->unit_index != NONE)
			{
				object_datum *unit = (object_datum *)object_get_and_verify_type(player->unit_index, _object_mask_unit);
				if (distance_squared3d(&actor->input.position.body_position, &unit->object.bounding_sphere_center) < distance_sq)
				{
					result = true;
					break;
				}
			}
		}
		if (result)
		{
			break;
		}
	}

	return result;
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
		if (actor_index != NONE)
		{
			actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
			long cs_index = actor->commands.first_command_script_index;
			while (cs_index != NONE)
			{
				command_script_datum *cs = DATUM_GET(command_script_data, cs_index, command_script_datum);
				result++;
				cs_index = cs->next_cs;
			}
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
#ifdef DEBUG
				if (!success)
				{
					hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
					error(_error_silent, "CS WARNING: Transfer failed in joint command script %s", script->name);
				}
#endif
			}
#ifdef DEBUG
			else
			{
				hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
				error(_error_silent, "CS WARNING: Attempted to cs_transfer to actor already running the script %s", script->name);
			}
#endif
		}
#ifdef DEBUG
		else
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
			error(_error_silent, "CS WARNING: Invalid transfer target in command script %s", script->name);
		}
#endif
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

void cs_switch_by_index(short switch_index)
{
	command_script_datum *cs = NULL;
	bool success = false;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_switch;
		if (cs->joint_cs_index != NONE)
		{
			success = cs_joint_switch(cs->joint_cs_index, switch_index);
#ifdef DEBUG
			if (!success)
			{
				hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
				error(_error_silent, "CS WARNING: Switch failed in joint command script %s", script->name);
			}
#endif
		}
		else
		{
			error(_error_silent, "CS WARNING: Cannot call cs_switch on anything BUT a joint command script");
		}
	}
}

void cs_switch(string_id switch_name)
{
	command_script_datum *cs = NULL;
	bool success = false;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_switch;
		if (cs->joint_cs_index != NONE)
		{
			joint_command_script_datum *joint_cs = DATUM_GET(joint_command_script_data, cs->joint_cs_index, joint_command_script_datum);
			if (joint_cs->scene_index != NONE)
			{
				scenario *scenario = global_scenario_get();
				if (joint_cs->scene_index >= 0 && joint_cs->scene_index < scenario->ai_mission_dialogue_scenes.count)
				{
					ai_scene *scene = TAG_BLOCK_GET_ELEMENT(&scenario->ai_mission_dialogue_scenes, joint_cs->scene_index, ai_scene);
					short switch_index = NONE;
					if (switch_name != _string_id_invalid)
					{
						for (short i = 0; i < scene->roles.count; i++)
						{
							ai_scene_role *role = TAG_BLOCK_GET_ELEMENT(&scene->roles, i, ai_scene_role);
							if (role->name == switch_name)
							{
								switch_index = i;
								break;
							}
						}
						if (switch_index != NONE)
						{
							success = cs_joint_switch(cs->joint_cs_index, switch_index);
						}
					}
				}
			}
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

void cs_start_to(long point_ref)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_start_to;
		cs->command.ref_index = point_ref;
	}
}

void cs_go_to_nearest(long point_set_ref)
{
	if (cs_globals.actor_index != NONE)
	{
		scenario *scenario = global_scenario_get();
		if (scenario->cs_script_data.count > 0)
		{
			actor_datum *actor = DATUM_GET(actor_data, cs_globals.actor_index, actor_datum);
			short point_set_index = (short)CS_POINT_REF_SET_INDEX(point_set_ref);
			if (point_set_index >= 0 && point_set_index < cs_scenario_get_script_data(scenario)->point_sets.count)
			{
				cs_point_set *point_set = cs_get_point_set(point_set_index);
				real best_distance_sq = k_real_max;
				short best_index = NONE;

				match_assert(THIS_FILE, 3958, point_set);

				for (short point_index = 0; point_index < point_set->point_data.count; point_index++)
				{
					cs_point *point = TAG_BLOCK_GET_ELEMENT(&point_set->point_data, point_index, cs_point);
					real distance_sq = ai_distance_squared3d(&point->position, &actor->input.position.body_position);
					if (distance_sq < best_distance_sq)
					{
						best_distance_sq = distance_sq;
						best_index = point_index;
					}
				}

				if (best_index != NONE)
				{
					long new_point_ref = CS_POINT_REF_NEW(point_set_index, best_index);
					cs_go_to(new_point_ref);
				}
			}
		}
	}
}

bool cs_moving(void)
{
	bool result = false;
	if (cs_globals.actor_index != NONE)
	{
		result = actor_path_executing(cs_globals.actor_index);
	}

	return result;
}

void cs_approach(long object_index, real distance, real max_distance, real follow_distance)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs_approach_reset(cs_globals.cs_index);
		cs->command.atom_type = _ai_atom_approach;
		cs->approach_pending = true;
		cs->approach_blocking = true;
		cs->approach_object_index = object_index;
		cs->approach_distance_sq = SQR(distance);
		cs->approach_max_distance_sq = SQR(max_distance);
		cs->approach_follow_distance_sq = SQR(follow_distance);
		if (object_index != NONE)
		{
			cs_face_object(true, object_index);
		}
	}
}

void cs_start_approach(long object_index, real distance, real max_distance, real follow_distance)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_approach;
		cs->approach_pending = true;
		cs->approach_blocking = false;
		cs->approach_object_index = object_index;
		cs->approach_distance_sq = SQR(distance);
		cs->approach_max_distance_sq = SQR(max_distance);
		cs->approach_follow_distance_sq = SQR(follow_distance);
		if (object_index != NONE)
		{
			cs_face_object(true, object_index);
		}
	}
}

void cs_approach_player(real distance, real max_distance, real follow_distance)
{
	cs_approach(NONE, distance, max_distance, follow_distance);
}

void cs_start_approach_player(real distance, real max_distance, real follow_distance)
{
	cs_start_approach(NONE, distance, max_distance, follow_distance);
}

void cs_approach_stop(void)
{
	if (cs_globals.cs_index != NONE)
	{
		cs_approach_reset(cs_globals.cs_index);
	}
}

long cs_find_player_unit(long actor_index)
{
	real closest_distance = k_real_max;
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
		real closest_distance_squared = k_real_max;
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
			cs->face_lower_weapon = true;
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
			cs->face_lower_weapon = true;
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
			cs->face_lower_weapon = true;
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
			cs->face_lower_weapon = false;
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
				cs->face_lower_weapon = false;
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
			cs->face_lower_weapon = false;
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

void cs_shoot_at_point(bool shoot, long point_ref)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->shoot_at_target = shoot;
		if (shoot && point_ref != NONE)
		{
			cs->aim_at_target = true;
			cs->aim_target.type = _cs_target_specification_point;
			cs->aim_target.index = point_ref;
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
		cs->command.parameter1 = (real)game_seconds_to_ticks_round(time);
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
	match_assert(THIS_FILE, 4481, cs_globals.actor_index != NONE);
	if (cs_globals.cs_index != NONE)
	{
		ai_scripting_play_sound_internal(cs_globals.actor_index, cs_globals.cs_index, sound_definition_index, _string_id_empty_string, blocking_fraction, scale);
	}
}

void cs_stop_sound(long sound_definition_index)
{
	scripted_sound_stop(sound_definition_index);
}

void cs_play_line(string_id line_name)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE && cs_globals.actor_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		mission_dialogue_play_line(cs_globals.actor_index, cs_globals.cs_index, line_name, NULL);
	}
}

void cs_start_custom_animation(long animation_graph_index, string_id animation_name_id, real blocking_fraction, bool interpolate)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		actor_datum *actor = DATUM_GET(actor_data, cs_globals.actor_index, actor_datum);
		real duration = 0.0f;
		bool started = unit_start_user_animation(actor->meta.unit_index, animation_graph_index, animation_name_id, interpolate);
		if (started)
		{
			real time_remaining = unit_get_custom_animation_time_remaining(actor->meta.unit_index);
			duration = (real)game_seconds_to_ticks_round(blocking_fraction * time_remaining);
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
		if (unit_is_playing_custom_animation(actor->meta.unit_index))
		{
			unit_stop_custom_animation(actor->meta.unit_index, _string_id_current);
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
		real_point3d world_point0;
		long unit_index = actor->meta.unit_index;
		ai_point_get_position(&point->position, &world_point0);

		real_vector3d forward_vector;
		unit_get_facing_vector(unit_index, &forward_vector);
		real_vector3d up_vector;

		if (valid_point_ref(point2))
		{
			cs_point *facing_point = cs_point_get(point2);
			real_point3d world_point1;
			ai_point_get_position(&facing_point->position, &world_point1);
			vector_from_points3d(&world_point0, &world_point1, &forward_vector);

			if (actor->state.flying)
			{
				if (normalize3d(&forward_vector) == 0.0f)
				{
					unit_get_facing_vector(unit_index, &forward_vector);
				}
				generate_up_vector3d(&forward_vector, &up_vector);
			}
			else
			{
				forward_vector.k = 0.0f;
				if (normalize2d((real_vector2d *)&forward_vector) == 0.0f)
				{
					unit_get_facing_vector(unit_index, &forward_vector);
					forward_vector.k = 0.0f;
					if (normalize2d((real_vector2d *)&forward_vector) == 0.0f)
					{
						forward_vector = *global_forward3d;
					}
				}
				up_vector = *global_up3d;
			}

			long ultimate_parent_index = object_get_ultimate_parent(unit_index);
			object_set_position(ultimate_parent_index, &world_point0, &forward_vector, &up_vector, NULL);
			object_reset(ultimate_parent_index);
			actor_move_halt(cs_globals.actor_index);
		}
	}
}

void cs_animate(long animation_graph_index, short animation_index)
{
	error(_error_silent, "CS WARNING: cs_animate is DEPRECATED. Use cs_custom_animation instead.");
}

void cs_movement_mode(short mode)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		if (mode >= 0 && mode < k_actor_movement_mode_count)
		{
			cs->animation_mode = g_movement_mode_names[mode];
		}
		else
		{
			cs->animation_mode = NONE;
		}
	}
}

void cs_crouch(bool crouch)
{
	cs_crouch2(crouch, 0.0f);
}

void cs_crouch2(bool crouch, real interval)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->crouch = crouch;
		if (interval > _real_epsilon)
		{
			cs->crouch_speed = 1.0f / interval;
		}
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
			cs->crouch = true;
		}
		else
		{
			cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
			error(_error_silent, "CS ERROR: Invalid formation type for cs_formation in script %s", script->name);
			error(_error_silent, "CS ERROR: Valid values are from 0 to 5");
		}
	}
}

void cs_deploy_turret(long point_ref)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_deploy_turret;
		cs->command.ref_index = point_ref;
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
#ifdef DEBUG
		if (cs_globals.actor_index != NONE)
		{
			actor_datum *actor = DATUM_GET(actor_data, cs_globals.actor_index, actor_datum);
			if (actor->input.vehicle_driver_type != _actor_vehicle_driver_nondirectional_flying)
			{
				hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
				error(_error_silent, "CS WARNING: cs_set_turn_sharpness only applicable to nondirectional flying vehicles (e.g. dropships) in script %s", script->name);
			}
		}
#endif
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
		if (actor->input.driver)
		{
			vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(actor->input.root_vehicle_index, _object_mask_vehicle);
			object_scripting_set_velocity(actor->input.root_vehicle_index, speed);
			vehicle->vehicle.speed = speed;
			cs->vehicle_speed_valid = true;
			cs->vehicle_speed = speed;
			real new_throttle;
			if (fabs(speed) < 1.5f)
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

void cs_boost(bool boost)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->boosting = boost;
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

void cs_abort_on_combat_status(short combat_status)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->abort_on_combat_status = combat_status;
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

void cs_enable_dialogue(bool enable)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->enable_dialogue = enable;
	}
}

void cs_suppress_dialogue_global(bool suppress)
{
	command_script_datum *cs = NULL;
	if (cs_globals.cs_index != NONE)
	{
		cs = DATUM_GET(command_script_data, cs_globals.cs_index, command_script_datum);
		cs->suppress_global_dialogue = suppress;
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
