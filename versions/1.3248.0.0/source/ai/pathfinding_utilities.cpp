#include "mcc/vista.h"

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
