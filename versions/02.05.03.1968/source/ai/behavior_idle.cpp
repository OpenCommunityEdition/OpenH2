/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_idle.h"

/* ---------- globals */

child_entry behavior_idle_children[] =
{
	{ _patrol_behavior, true, NONE, NONE },
	{ _wander_behavior, true, NONE, NONE },
	{ _guard_behavior, true, NONE, NONE }
};

long idle_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_idle) | ALL_VEHICLE_CONDITIONS;

Mutex_group idle_behavior(_idle_behavior, idle_condition_flags, behavior_idle_get_desire, behavior_idle_next, behavior_idle_activate, NULL, NONE, behavior_decide_prioritized, NUMBEROF(behavior_idle_children), behavior_idle_children);

/* ---------- code */

short behavior_idle_get_desire(long actor_index)
{
	return _desire_possible;
}

short behavior_idle_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_continue;
}

bool behavior_idle_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->state.mode = _actor_mode_alert;
	return true;
}
