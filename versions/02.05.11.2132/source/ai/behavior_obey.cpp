/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_obey.h"
#include "ai/cl_engine.h"

/* ---------- globals */

long obey_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;

Mutex_group obey_behavior(_obey_behavior, obey_condition_flags, behavior_obey_get_desire, behavior_obey_next, behavior_obey_activate, behavior_obey_deactivate, NONE, behavior_obey_decide, 0, NULL);

/* ---------- code */

short behavior_obey_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->commands.active_list != NONE)
	{
		result = _desire_important;
	}
	return result;
}

bool behavior_obey_activate(long actor_index, behavior_state *data)
{
	data->obey.child_running = false;
	data->obey.finished = false;
	return true;
}

void behavior_obey_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (!data->obey.finished && actor->commands.active_list != NONE)
	{
		cs_actor_interrupt_command_script(actor_index, actor->commands.active_list);
	}
}

short behavior_obey_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_continue;
	if (actor->commands.active_list == NONE)
	{
		data->obey.finished = true;
		result = k_behavior_return_none;
	}
	return result;
}

short behavior_obey_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	short result = _null_behavior;
	actor_datum *actor = actor_get(actor_index);
	behavior_state *bstate = (layer < MAX_BEHAVIOR_LAYERS) ? &actor->state.behavior_states[layer] : NULL;

	if (bstate->obey.child_running)
	{
		behavior_state *child_state = (layer + 1 < MAX_BEHAVIOR_LAYERS) ? &actor->state.behavior_states[layer + 1] : NULL;
		short bindex = child_state->behavior_index;
		if (action_valid(bindex))
		{
			Behavior_header *child_header = global_behavior_list[bindex];
			if (behavior_allowed(child_header) &&
				BIT_VECTOR_TEST_FLAG(global_style_vector, bindex) &&
				child_state->status == _behavior_status_executing)
			{
				Behavior *bchild = (Behavior *)child_header;
				short next = bchild->next(actor_index, child_state, new_state_data);
				if (next != k_behavior_return_continue)
				{
					bstate->obey.child_running = false;
				}
				else
				{
					result = k_behavior_return_continue;
				}
			}
			else
			{
				bstate->obey.child_running = false;
			}
		}
		else
		{
			bstate->obey.child_running = false;
		}
	}

	if (!bstate->obey.child_running)
	{
		short cs_status = cs_actor_execute_command_script(actor_index, actor->commands.active_list, &result, new_state_data);
		if (cs_status == _cs_finished || cs_status == _cs_failed)
		{
			bstate->obey.finished = true;
			result = _null_behavior;
		}
		else if (result != _null_behavior)
		{
			bstate->obey.child_running = true;
		}
	}

	return result;
}
