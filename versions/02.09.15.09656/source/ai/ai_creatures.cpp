/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_creatures.h"
#include "ai/ai_flocks.h"
#include "ai/swarms.h"
#include "creatures/creatures.h"
#include "objects/objects.h"

/* ---------- public code */

void ai_handle_creature_death(
	long creature_index,
	long damage_owner_object_index,
	short damage_category)
{
	creature_datum *creature = creature_get(creature_index);
	switch (creature->creature.ai_state_type)
	{
	case _ai_creature_state_swarm:
		swarm_handle_creature_death(creature_index, damage_owner_object_index, damage_category);
		break;
	case _ai_creature_state_flock:
		flock_handle_creature_death(creature_index, damage_owner_object_index, damage_category);
		break;
	}
}

void ai_handle_creature_delete(
	long creature_index)
{
	creature_datum *creature = creature_get(creature_index);
	switch (creature->creature.ai_state_type)
	{
	case _ai_creature_state_swarm:
		swarm_handle_delete_object(creature_index);
		break;
	case _ai_creature_state_flock:
		flock_handle_creature_delete(creature_index);
		break;
	}
}

bool ai_creature_aim_jump(
	long creature_index,
	real_vector3d *jump_velocity)
{
	bool result = false;
	creature_datum *creature = creature_get(creature_index);
	switch (creature->creature.ai_state_type)
	{
	case _ai_creature_state_swarm:
		result = swarm_creature_aim_jump(creature_index, jump_velocity);
		break;
	}
	return result;
}

void ai_creature_handle_action_finished(
	long creature_index,
	string_id mode_name,
	string_id state_name)
{
	creature_datum *creature = creature_get(creature_index);
	switch (creature->creature.ai_state_type)
	{
	case _ai_creature_state_swarm:
		swarm_creature_handle_action_finished(creature_index, mode_name, state_name);
		break;
	}
}
