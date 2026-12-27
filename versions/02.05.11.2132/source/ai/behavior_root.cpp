/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actions.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actors.h"
#include "ai/ai_communication.h"
#include "ai/behavior.h"
#include "ai/behavior_root.h"
#include "math/real_math.h"

/* ---------- globals */

long dive_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long danger_avoid_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);

child_entry behavior_root_children[] =
{
	{ _stunned_behavior, true, NONE, NONE },
	{ _dive_impulse, true, NONE, NONE },
	{ _obey_behavior, true, NONE, NONE },
	{ _danger_avoid_impulse, true, NONE, NONE },
	{ _follow_behavior, true, _follow_check_timer, 90 },
	{ _self_preservation_behavior, true, NONE, NONE },
	{ _vehicle_entry_impulse, true, _vehicle_impulse_check_timer, 45 },
	{ _vehicle_behavior, true, NONE, NONE },
	{ _vehicle_pickup_behavior, true, _vehicle_pickup_timer, 75 },
	{ _engage_behavior, true, NONE, NONE },
	{ _postcombat_behavior, true, NONE, NONE },
	{ _alert_behavior, true, NONE, NONE },
	{ _idle_behavior, false, NONE, NONE }
};

long root_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;

Behavior_impulse dive_impulse(_dive_impulse, dive_condition_flags, dive_get_impulse);
Behavior_impulse danger_avoid_impulse(_danger_avoid_impulse, danger_avoid_condition_flags, danger_avoid_get_impulse);
Mutex_group root_behavior(_root_behavior, root_condition_flags, behavior_root_get_desire, behavior_root_next, NULL, NULL, NONE, behavior_decide_prioritized, NUMBEROF(behavior_root_children), behavior_root_children);

/* ---------- code */

short dive_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->danger_zone.danger_type == _actor_danger_zone_none ||
		!actor->danger_zone.noticed_danger ||
		actor->danger_zone.attached_to_us ||
		actor->danger_zone.current_distance_from_center > SQR(actor->danger_zone.bounding_sphere_radius + 3.0f) ||
		actor_move_animation_busy(actor_index))
	{
		// There is nothing to dive away from, or we are busy.
	}
	else
	{
		real_vector3d danger_vector;
		vector_from_points3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &danger_vector);
		real distance_squared_to_danger = point_to_line_distance_squared3d(&actor->input.position.body_position, &actor->danger_zone.position, &danger_vector);
		bool inside_danger_zone = distance_squared_to_danger < SQR(actor->danger_zone.danger_radius);
		if (inside_danger_zone)
		{
			bool imminent = false;
			real ticks_to_impact = fast_vector_intersection_with_sphere(&actor->danger_zone.position, &danger_vector, &actor->input.position.body_position, (actor->danger_zone.danger_radius));
			if (ticks_to_impact < REAL_MAX)
			{
				ticks_to_impact *= 45.0f;
			}
			switch (actor->danger_zone.danger_type)
			{
			case _actor_danger_zone_projectile:
				if (ticks_to_impact == 0.0f && actor->danger_zone.time_until_explosion != NONE && actor->danger_zone.time_until_explosion < 20)
				{
					imminent = true;
				}
				break;
			case _actor_danger_zone_vehicle:
				if (ticks_to_impact < 30.0f)
				{
					imminent = true;
				}
				break;
			case _actor_danger_zone_suicide:
				if (ticks_to_impact == 0.0f && actor->danger_zone.time_until_explosion != NONE && actor->danger_zone.time_until_explosion < 30)
				{
					imminent = true;
				}
				break;
			}
			if ((actor->danger_zone.hostility == _actor_danger_hostility_enemy || imminent) && !actor->danger_zone.communicated)
			{
				short hostility = NONE;
				switch (actor->danger_zone.hostility)
				{
				case _actor_danger_hostility_enemy:
					hostility = _comm_hostility_enemy;
					break;
				case _actor_danger_hostility_friend:
					hostility = _comm_hostility_friend;
					break;
				case _actor_danger_hostility_self:
					hostility = _comm_hostility_self;
					break;
				}
				if (actor->danger_zone.danger_type == _actor_danger_zone_projectile)
				{
					ai_communication_event(_ai_communication_grenade_danger, actor->meta.unit_index, NONE, hostility, NONE, NULL);
				}
				actor->danger_zone.communicated = true;
			}

			short escape_direction;
			real dive_distance;
			real_vector2d alignment_vector;
			bool escape_is_ledge;
			bool can_escape = actor_action_find_escape_from_danger(actor_index, &escape_direction, &dive_distance, &alignment_vector, &escape_is_ledge);
			if (escape_direction != NONE && actor->danger_zone.allow_dive_evasion && actor->input.vehicle_index == NONE)
			{
				bool dive = false;
				switch (actor->danger_zone.danger_type)
				{
				case _actor_danger_zone_projectile:
					if ((can_escape || escape_is_ledge) && ticks_to_impact < 7.0f)
					{
						dive = true;
					}
					else if (imminent)
					{
						dive = true;
					}
					break;
				case _actor_danger_zone_vehicle:
					if (imminent)
					{
						dive = true;
					}
					break;
				case _actor_danger_zone_suicide:
					if ((can_escape || escape_is_ledge) && ticks_to_impact == 0.0f)
					{
						dive = true;
					}
					else if (imminent)
					{
						dive = true;
					}
					break;
				}
				if (dive)
				{
					actor_action_try_to_dive(actor_index, escape_direction, dive_distance, &alignment_vector, 0.0f);
				}
			}
		}
	}
	return k_behavior_return_none;
}

short danger_avoid_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	bool near_danger_zone = false;
	bool moving_into_danger = false;
	short result = k_behavior_return_none;
	if (actor->danger_zone.danger_type == _actor_danger_zone_none ||
		!actor->danger_zone.noticed_danger ||
		actor->danger_zone.attached_to_us ||
		actor->danger_zone.current_distance_from_center > SQR(actor->danger_zone.bounding_sphere_radius + 3.0f) ||
		actor_move_animation_busy(actor_index))
	{
		// There is nothing to avoid, or we are busy.
	}
	else
	{
		bool destination_inside_danger_zone;
		real_vector3d danger_vector;
		vector_from_points3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &danger_vector);
		real distance_squared_to_danger = point_to_line_distance_squared3d(&actor->input.position.body_position, &actor->danger_zone.position, &danger_vector);
		bool inside_danger_zone = distance_squared_to_danger < SQR(actor->danger_zone.danger_radius);
		near_danger_zone = distance_squared_to_danger < SQR(actor->danger_zone.danger_radius + 3.5f);
		if (actor_path_has_path(actor_index))
		{
			real destination_distance_squared = point_to_line_distance_squared3d(&actor->control.path.path.endpoint.point, &actor->danger_zone.position, &danger_vector);
			destination_inside_danger_zone = destination_distance_squared < SQR(actor->danger_zone.danger_radius);
			if (actor->control.moving && !inside_danger_zone && !destination_inside_danger_zone)
			{
				real_vector3d movement_vector;
				scale_vector3d(&actor->control.moving_towards_vector, 3.0f, &movement_vector);
				real distance_squared_to_movement = vector_to_line_distance_squared3d(&actor->input.position.body_position, &movement_vector, &actor->danger_zone.position, &danger_vector);
				moving_into_danger = distance_squared_to_movement < SQR(actor->danger_zone.danger_radius);
			}
		}
		else
		{
			destination_inside_danger_zone = inside_danger_zone;
			moving_into_danger = false;
		}
		if ((destination_inside_danger_zone || (moving_into_danger && !inside_danger_zone)) && !fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
		{
			actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, true);
		}
		if (near_danger_zone &&
			(actor_path_at_destination(actor_index) || !actor->control.moving || moving_into_danger) &&
			!actor->input.vehicle_passenger &&
			!actor->emotions.berserk)
		{
			result = _avoid_behavior;
		}
	}
	return result;
}

short behavior_root_get_desire(long actor_index)
{
	return _desire_possible;
}

short behavior_root_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_continue;
}
