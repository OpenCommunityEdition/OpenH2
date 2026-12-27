/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_cover.h"
#include "ai/behavior_self_preserve.h"

/* ---------- globals */

child_entry behavior_self_preservation_children[] =
{
	{ _self_preserve_vehicle_exit_impulse, false, _self_preserve_vehicle_exit_timer, 30 },
	{ _cover_behavior, false, NONE, NONE },
	{ _flee_behavior, false, NONE, NONE }
};

long self_preservation_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;

Mutex_group self_preservation_behavior(_self_preservation_behavior, self_preservation_condition_flags, behavior_self_preservation_get_desire, behavior_self_preservation_next, behavior_self_preservation_activate, NULL, _root_behavior, behavior_self_preservation_decide, NUMBEROF(behavior_self_preservation_children), behavior_self_preservation_children);

/* ---------- code */

short behavior_self_preservation_get_desire(long actor_index)
{
	return _desire_possible;
}

short behavior_self_preservation_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_continue;
}

bool behavior_self_preservation_activate(long actor_index, behavior_state *data)
{
	data->self_preservation.started = true;
	actor_datum *actor = actor_get(actor_index);
	actor->state.searching = false;
	actor->state.mode = _actor_mode_combat;
	return true;
}

short behavior_self_preservation_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	bool child_finished = false;
	behavior_state *bstate = &actor->state.behavior_states[layer];
	if (bstate->selected_child != NONE)
	{
		behavior_state *child_data = &actor->state.behavior_states[layer + 1];
		Behavior *child = (Behavior *)global_behavior_list[child_data->behavior_index];
		result = child->next(actor_index, child_data, new_state_data);
		if (result == k_behavior_return_none)
		{
			child_finished = true;
		}
	}
	if (!child_finished)
	{
		result = behavior_decide_prioritized(actor_index, layer, new_state_data);
	}
	return result;
}
