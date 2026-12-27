/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/behavior.h"
#include "ai/behavior_suppress.h"
#include "ai/props.h"
#include "math/real_math.h"

/* ---------- globals */

long suppress_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_active, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;

Primitive_behavior suppress_behavior(_suppress_behavior, suppress_condition_flags, behavior_suppress_get_desire, behavior_suppress_next, behavior_suppress_activate, NULL, NONE, behavior_suppress_perform, NULL, behavior_suppress_control);

/* ---------- code */

short behavior_suppress_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_none;
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && view->line_of_sight == _ai_line_of_sight_to_cover)
		{
			result = _desire_possible;
		}
	}
	return result;
}

bool behavior_suppress_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
	prop_state *state = prop_state_get(pref);
	point_from_line3d(&state->head_position, &state->velocity, -9.0f, &data->suppressing.target_point);
	actor_move_halt(actor_index);
	return true;
}

short behavior_suppress_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	return result;
}

bool behavior_suppress_perform(long actor_index, behavior_state *data)
{
	return true;
}

void behavior_suppress_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_facing;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	actor->orders.combat.shoot_at_target = true;
	actor->orders.combat.disregard_visibility = true;
	actor->orders.combat.use_manual_target_point = true;
	actor->orders.combat.target_point = data->suppressing.target_point;
}
