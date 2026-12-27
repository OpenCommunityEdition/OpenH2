/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/behavior.h"
#include "ai/behavior_investigate.h"
#include "ai/character_definitions.h"
#include "ai/props.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_investigate.cpp"

/* ---------- globals */

long investigate_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);

Primitive_behavior investigate_behavior(_investigate_behavior, investigate_condition_flags, behavior_investigate_get_desire, behavior_investigate_next, behavior_investigate_activate, NULL, NONE, action_investigate_perform, action_investigate_update, action_investigate_control);

/* ---------- code */

short behavior_investigate_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_none;
	if (actor->meta.swarm)
	{
		return _desire_none;
	}
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && pref->status >= _prop_status_orphan && !view->tried_to_search)
		{
			result = _desire_important;
		}
	}
	return result;
}

bool behavior_investigate_activate(long actor_index, behavior_state *data)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	uncover_behavior_state_data *state_data = &data->uncover;
	bool nearby = true;
	real wait_time;
	prop_ref_datum *target_prop = prop_ref_get(actor->target.target_prop_index);
	prop_state *state = prop_state_get(target_prop);
	prop_view *view = prop_view_get(target_prop);

	if (view == NULL)
	{
		result = false;
		goto done;
	}

	if (state_data->started)
	{
		state_data->finished = false;
	}
	else if (!view->orphan_inspected)
	{
		state_data->pursuit_location.type = _pursuit_location_target;
		state_data->started = true;
	}

	if (state_data->pursuit_location.type == _pursuit_location_target)
	{
		if (view->tried_to_search)
		{
			result = false;
		}
		else
		{
			wait_time = 3.0f;
			nearby = actor_nearby_firing_positions(actor_index, &state->pathfinding_point, state->pathfinding_sector_index);
		}
	}
	else
	{
		character_search_properties *search_properties = character_definition_search_properties_get(actor_index, actor->meta.character_definition_index);
		if (search_properties != NULL)
		{
			wait_time = _real_random_range(get_global_random_seed_address(), THIS_FILE, 0x72, search_properties->search_time_lower_bound, search_properties->search_time_upper_bound);
		}
		else
		{
			wait_time = 240.0f;
		}
		nearby = actor_nearby_firing_positions(actor_index, &state_data->pursuit_location.position, state_data->pursuit_location.sector_index);
	}

	if (!nearby)
	{
		result = false;
	}
	else
	{
		state_data->search_ticks = (short)(wait_time * TICKS_PER_SECOND);
		state_data->search_desired_time = state_data->search_ticks;
		state_data->failure_ticks = 0;
		state_data->at_destination = false;
	}

done:
	return result;
}

short behavior_investigate_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	if (data->uncover.finished)
	{
		actor_datum *actor = actor_get(actor_index);
		prop_ref_datum *target_prop = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(target_prop);
		result = k_behavior_return_none;
		if (view != NULL)
		{
			view->tried_to_search = true;
		}
		if (data->uncover.pursuit_location.type == _pursuit_location_position)
		{
			actor_discard_firing_position(actor_index, data->uncover.pursuit_location.firing_position_index, false);
		}
	}
	return result;
}

bool action_investigate_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	uncover_behavior_state_data *state_data = &data->uncover;
	bool result = true;

	if (state_data->finished)
	{
		result = false;
	}
	else if (actor->meta.timeslice)
	{
		state_data->at_destination = true;
		if (state_data->pursuit_location.type == _pursuit_location_target)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			prop_state *state = prop_state_get(pref);
			prop_view *view = prop_view_get(pref);
			match_assert(THIS_FILE, 0xd0, view);
			real range = view->line_of_sight == _ai_line_of_sight_clear ? 1.7f : 0.7f;
			state_data->at_destination = distance_squared3d(&state->body_position, &actor->input.position.body_position) < SQR(range);
		}
		else if (state_data->pursuit_location.type == _pursuit_location_position)
		{
			match_assert(THIS_FILE, 0xd8, !fp_ref_equals(state_data->pursuit_location.firing_position_index, FP_REF_NONE));
			real distance_squared = distance_squared3d(&state_data->pursuit_location.position, &actor->input.position.body_position);
			if (distance_squared < SQR(0.7f))
			{
				state_data->at_destination = true;
			}
			else if (distance_squared > SQR(2.5f))
			{
				state_data->at_destination = false;
			}
			else
			{
				real_point3d head_position;
				unit_estimate_position(actor->meta.unit_index, 1, &state_data->pursuit_location.position, NULL, NULL, &head_position);
				short line_of_sight = ai_test_line_of_sight(&actor->input.position.head_position, actor->input.position.body_location.cluster_index, &head_position, state_data->pursuit_location.cluster_index, _ai_line_of_sight_normal, false, NONE, actor->input.vehicle_index != NONE, true);
				state_data->at_destination = line_of_sight == _ai_line_of_sight_clear;
			}
		}

		if (state_data->at_destination)
		{
			actor_move_halt(actor_index);
		}
		else if (state_data->pursuit_location.type == _pursuit_location_target)
		{
			if (!actor_move_to_prop(actor_index, actor->target.target_prop_index, 2.5f, false))
			{
				state_data->finished = true;
			}
		}
		else if (state_data->pursuit_location.type == _pursuit_location_position)
		{
			actor_set_current_firing_position(actor_index, FP_REF_NONE);
			if (!actor_move_to_firing_position(actor_index, state_data->pursuit_location.firing_position_index, NULL, false))
			{
				state_data->finished = true;
			}
		}
		else
		{
			actor_move_halt(actor_index);
		}
	}

	return result;
}

void action_investigate_update(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	uncover_behavior_state_data *state_data = &state->uncover;

	if (state_data->at_destination)
	{
		state_data->finished = true;
		if (actor->meta.unit_index != NONE)
		{
			if (state_data->pursuit_location.type == _pursuit_location_target)
			{
				if (!actor->firing_positions.pursuit_communicated_lost_contact)
				{
					if (state_data->finished || state_data->search_ticks + 3 * TICKS_PER_SECOND < state_data->search_desired_time)
					{
						ai_communication_event(_ai_communication_lost_contact, actor->meta.unit_index, actor_target_unit_index(actor_index), NONE, NONE, NULL);
						actor->firing_positions.pursuit_communicated_lost_contact = true;
					}
				}
			}
			else if (state_data->search_ticks == 0)
			{
				ai_communication_event(_ai_communication_search_report, actor->meta.unit_index, actor_target_unit_index(actor_index), NONE, NONE, NULL);
			}
		}
	}
	else if (!actor->control.moving)
	{
		state_data->failure_ticks += 1;
		if (state_data->failure_ticks > 4 * TICKS_PER_SECOND)
		{
			state_data->finished = true;
		}
	}
}

void action_investigate_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	uncover_behavior_state_data *state_data = &state->uncover;

	if (actor->control.moving)
	{
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_movement;
	}
	else
	{
		long look_ticks = MAX(state_data->search_desired_time / 3, 3 * TICKS_PER_SECOND);
		if (state_data->search_desired_time - state_data->search_ticks < look_ticks)
		{
			if (state_data->pursuit_location.type == _pursuit_location_target)
			{
				actor->orders.look.aim_type = _aim_type_facing;
				actor->orders.look.aim_direction.type = _direction_specification_target;
			}
			else
			{
				match_assert(THIS_FILE, 0x189, state_data->pursuit_location.type == _pursuit_location_position);
				actor->orders.look.aim_type = _aim_type_facing;
				actor->orders.look.aim_direction.type = _direction_specification_point;
				actor->orders.look.aim_direction.point = state_data->pursuit_location.position;
			}
		}
	}

	if (state_data->pursuit_location.type == _pursuit_location_target)
	{
		actor->orders.combat.shoot_at_target = target_get_prop_class(actor) >= _prop_class_certain_orphan;
	}

	actor->orders.move.panicked = false;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = true;
}
