/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_reference_frame.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "creatures/creatures.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "units/bipeds.h"
#include "units/vehicles.h"

/* ---------- globals */

static profile_section ai_pathfinding_find_object_section = { "ai_pathfinding_find_object", NONE, true };
static profile_section ai_pathfinding_find_actor_section = { "ai_pathfinding_find_actor", NONE, true };
static profile_section ai_pathfinding_find_prop_section = { "ai_pathfinding_find_prop", NONE, true };

/* ---------- public code */

bool biped_pathfinding_available(
	long biped_index)
{
	bool result = false;

	if (biped_get_movement_type(biped_index) == c_character_physics_component::_mode_ground)
	{
		biped_datum *biped = biped_get(biped_index);
		result = !biped->biped.flags.test(_biped_airborne_bit);
	}
	else
	{
		result = true;
	}

	return result;
}

bool creature_pathfinding_available(
	long creature_index)
{
	creature_datum *creature = creature_get(creature_index);
	bool result = false;

	if (creature->creature.physics.get_mode() == c_character_physics_component::_mode_ground)
	{
		result = !creature->creature.flags.test(_creature_no_contact_with_ground_bit);
	}
	else
	{
		result = true;
	}

	return result;
}

bool object_pathfinding_available(
	long object_index)
{
	bool pathfinding_available = false;

	object_index = object_get_ultimate_parent(object_index);
	object_datum *object = object_get(object_index);

	switch (object->object.object_identifier.get_type())
	{
	case _object_type_biped:
		pathfinding_available = biped_pathfinding_available(object_index);
		break;
	case _object_type_creature:
		pathfinding_available = creature_pathfinding_available(object_index);
		break;
	default:
		pathfinding_available = true;
		break;
	}

	return pathfinding_available;
}

bool object_pathfinding_immediate(
	long object_index)
{
	bool pathfinding_immediate = false;

	object_index = object_get_ultimate_parent(object_index);
	object_datum *object = object_get(object_index);

	switch (object->object.object_identifier.get_type())
	{
	case _object_type_biped:
		{
			biped_datum *biped = (biped_datum *)object;
			if (biped->biped.pathfinding_surface_index != NONE ||
				biped->biped.last_pathfinding_attempt_time == game_time_get())
			{
				pathfinding_immediate = true;
			}
		}
		break;
	case _object_type_creature:
		pathfinding_immediate = creature_pathfinding_available(object_index);
		break;
	default:
		pathfinding_immediate = false;
		break;
	}

	return pathfinding_immediate;
}

void object_get_pathfinding_location(
	long object_index,
	long *sector_ref,
	ai_point3d *position_ref)
{
	profile_enter(ai_pathfinding_find_object_section);

	long support_object_index = object_get_ultimate_parent(object_index);
	object_datum *support_object = object_get(support_object_index);
	long sector_index = NONE;
	long pathfinding_object_index = NONE;
	unsigned long bsp_reference = NONE;
	real_point3d origin;

	switch (support_object->object.object_identifier.get_type())
	{
	case _object_type_biped:
		biped_find_pathfinding_location(support_object_index, NULL, &sector_index, &origin, &pathfinding_object_index, &bsp_reference);
		if (position_ref != NULL)
		{
			if (sector_index != NONE)
			{
				ai_point3d_new(&origin, pathfinding_object_index, bsp_reference, position_ref);
			}
			else
			{
				position_ref->point = origin;
				position_ref->reference_frame = NONE;
			}
		}
		break;
	case _object_type_vehicle:
		vehicle_find_pathfinding_location(support_object_index, NULL, &sector_index, &origin, &pathfinding_object_index, &bsp_reference);
		if (position_ref != NULL)
		{
			if (sector_index != NONE)
			{
				ai_point3d_new(&origin, pathfinding_object_index, bsp_reference, position_ref);
			}
			else
			{
				position_ref->point = origin;
				position_ref->reference_frame = NONE;
			}
		}
		break;
	default:
		{
			pathfinding_data *pf_data = global_pathfinding_data_get();
			if (pf_data != NULL)
			{
				origin = support_object->object.bounding_sphere_center;
				sector_index = sector_index_from_point(pf_data, &origin, position_ref);
			}
		}
		break;
	}

	if (sector_ref != NULL)
	{
		*sector_ref = sector_index;
	}

	profile_exit(ai_pathfinding_find_object_section);
}

bool actor_pathfinding_available(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	if (actor->state.flying)
	{
		result = true;
	}
	else if (actor->input.root_vehicle_index != NONE)
	{
		result = true;
	}
	else if (actor->meta.unit_index != NONE && object_get_type(actor->meta.unit_index) == _object_type_biped)
	{
		result = biped_pathfinding_available(actor->meta.unit_index);
	}
	else
	{
		result = true;
	}

	return result;
}

void actor_find_pathfinding_location(
	long actor_index)
{
	profile_enter(ai_pathfinding_find_actor_section);

	actor_datum *actor = actor_get(actor_index);
	if (!actor->input.pathfinding_location_valid)
	{
		actor->input.pathfinding_location_valid = true;
		actor->input.pathfinding_point.point = actor->input.position.body_position;
		actor->input.pathfinding_point.reference_frame = NONE;
		actor->input.pathfinding_sector_index = NONE;

		if (actor->state.flying)
		{
			if (actor->input.root_vehicle_index != NONE)
			{
				ai_get_center_of_mass(actor->input.root_vehicle_index, &actor->input.pathfinding_point.point);
			}
			else
			{
				ai_get_center_of_mass(actor->meta.unit_index, &actor->input.pathfinding_point.point);
			}
		}
		else if (actor->input.root_vehicle_index != NONE)
		{
			object_get_pathfinding_location(actor->input.root_vehicle_index, &actor->input.pathfinding_sector_index, &actor->input.pathfinding_point);
		}
		else if (actor->meta.unit_index != NONE && object_pathfinding_available(actor->meta.unit_index))
		{
			object_get_pathfinding_location(actor->meta.unit_index, &actor->input.pathfinding_sector_index, &actor->input.pathfinding_point);
		}
	}

	profile_exit(ai_pathfinding_find_actor_section);
}

void prop_find_pathfinding_location_internal(
	long object_index,
	prop_state *state)
{
	long prop_actor_index = actor_index_from_object(object_index);
	if (prop_actor_index != NONE)
	{
		actor_datum *prop_actor = actor_get(prop_actor_index);
		actor_find_pathfinding_location(prop_actor_index);
		state->pathfinding_sector_index = prop_actor->input.pathfinding_sector_index;
		state->pathfinding_point = prop_actor->input.pathfinding_point;
	}
	else if (state->vehicle_index != NONE)
	{
		object_get_pathfinding_location(state->vehicle_index, &state->pathfinding_sector_index, &state->pathfinding_point);
	}
	else
	{
		object_get_pathfinding_location(object_index, &state->pathfinding_sector_index, &state->pathfinding_point);
	}
}

void prop_find_pathfinding_location(
	long pref_index)
{
	profile_enter(ai_pathfinding_find_prop_section);

	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	prop_state *state = prop_state_get(pref);

	if (pref->status >= _prop_status_acknowledged &&
		pref->status <= _prop_status_becoming_orphaned &&
		(object_pathfinding_available(pref->object_index) || !state->pathfinding_data_valid))
	{
		prop_find_pathfinding_location_internal(pref->object_index, state);
		state->pathfinding_data_valid = true;
	}
	else if (!state->pathfinding_data_valid)
	{
		state->pathfinding_sector_index = sector_index_from_point(global_pathfinding_data_get(), &state->body_position, &state->pathfinding_point);
		state->pathfinding_data_valid = true;
	}

	profile_exit(ai_pathfinding_find_prop_section);
}
