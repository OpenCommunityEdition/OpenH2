/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_avoid.h"
#include "ai/props.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_avoid.cpp"

/* ---------- code */

short behavior_avoid_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);

	if (actor->danger_zone.danger_type > _actor_danger_zone_none)
	{
		real_vector3d danger_vector;
		vector_from_points3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &danger_vector);
		real dist = point_to_line_distance_squared3d(&actor->input.position.body_position, &actor->danger_zone.position, &danger_vector);
		bool in_danger = dist < SQR(actor->danger_zone.danger_radius + 3.5f);
		if (in_danger && (actor_path_at_destination(actor_index) || !actor->control.moving))
		{
			result = _desire_important;
		}
	}

	return result;
}

short behavior_avoid_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->danger_zone.danger_type == _actor_danger_zone_none)
	{
		return k_behavior_return_none;
	}
	else
	{
		return k_behavior_return_continue;
	}
}

bool behavior_avoid_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	match_assert(THIS_FILE, 70, !actor->meta.swarm);

	if (actor->meta.timeslice && actor->danger_zone.danger_type != _actor_danger_zone_none)
	{
		if (actor->input.vehicle_passenger)
		{
			return false;
		}

		path_state pstate;
		firing_position_evaluation_context evaluation_context;
		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.evaluation_mode = _firing_point_evaluation_mode_avoid;
		evaluation_context.allow_rejected_positions = true;
		long previous_owner;
		bool area_path_valid;
		firing_position_ref new_firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, &pstate, &area_path_valid);
		new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, &pstate, area_path_valid);
	}

	return true;
}

void behavior_avoid_update(long actor_index, behavior_state *data)
{
}

void behavior_avoid_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (target_get_prop_class(actor) >= _prop_class_visible_enemy)
	{
		actor->orders.combat.shoot_at_target = true;
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
	else if (actor->danger_zone.danger_type > _actor_danger_zone_none)
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_danger;
	}
	else
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
	actor->orders.move.moving_crouch = false;
	actor->orders.move.panicked = false;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = false;
}

/* ---------- globals */

long avoid_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);

Primitive_behavior avoid_behavior(
	_avoid_behavior,
	avoid_condition_flags,
	behavior_avoid_get_desire,
	behavior_avoid_next,
	NULL,
	NULL,
	NONE,
	behavior_avoid_perform,
	behavior_avoid_update,
	behavior_avoid_control);
