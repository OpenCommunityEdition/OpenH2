/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_alert.h"

/* ---------- code */

short behavior_alert_get_desire(long actor_index)
{
	short result = _desire_possible;
	return result;
}

short behavior_alert_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_continue;
}

bool behavior_alert_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->state.mode = _actor_mode_combat;
	return true;
}

/* ---------- globals */

child_entry behavior_alert_children[] =
{
	/* the timer is left at 0, so this entry also sets the timer of the vehicle entry */
	{ _guard_behavior }
};

long alert_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;

Mutex_group alert_behavior(
	_alert_behavior,
	alert_condition_flags,
	behavior_alert_get_desire,
	behavior_alert_next,
	behavior_alert_activate,
	NULL,
	NONE,
	behavior_decide_prioritized,
	NUMBEROF(behavior_alert_children),
	behavior_alert_children);
