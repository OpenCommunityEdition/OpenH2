/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_null.h"

/* ---------- globals */

long null_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;

Primitive_behavior null_behavior(_null_behavior, null_condition_flags, behavior_null_get_desire, behavior_null_next, NULL, NULL, NONE, behavior_null_perform, behavior_null_update, behavior_null_control);

/* ---------- code */

short behavior_null_get_desire(long actor_index)
{
	return _desire_possible;
}

short behavior_null_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_continue;
}

bool behavior_null_perform(long actor_index, behavior_state *data)
{
	return true;
}

void behavior_null_update(long actor_index, behavior_state *data)
{
}

void behavior_null_control(long actor_index, behavior_state *data)
{
}
