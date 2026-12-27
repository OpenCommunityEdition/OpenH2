/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/behavior.h"
#include "ai/behavior_uncover.h"
#include "ai/character_definitions.h"
#include "ai/firing_positions.h"
#include "ai/path.h"
#include "ai/props.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_uncover.cpp"

/* ---------- globals */

long uncover_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);

Primitive_behavior uncover_behavior(_uncover_behavior, uncover_condition_flags, behavior_uncover_get_desire, behavior_uncover_next, behavior_uncover_activate, behavior_uncover_deactivate, NONE, action_uncover_perform, action_uncover_update, action_uncover_control);

/* ---------- code */

short behavior_uncover_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_none;
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && pref->status >= _prop_status_orphan && !view->orphan_inspected && !view->tried_to_uncover)
		{
			result = _desire_important;
		}
	}
	return result;
}

bool behavior_uncover_activate(long actor_index, behavior_state *state)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->perception < _actor_perception_full)
		{
			uncover_behavior_state_data *state_data = &state->uncover;
			if (state_data->started)
			{
				result = true;
			}
			else
			{
				prop_view *view = prop_view_get(pref);
				match_assert(THIS_FILE, 0x4d, view);
				csmemset(state_data, 0, sizeof(uncover_behavior_state_data));
				if (!view->orphan_inspected && !view->tried_to_uncover)
				{
					state_data->pursuit_location.type = _pursuit_location_target;
					state_data->started = true;
					result = true;
				}
			}
		}
	}
	return result;
}

void behavior_uncover_deactivate(long actor_index, behavior_state *data)
{
}

bool action_uncover_perform(long actor_index, behavior_state *state)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	uncover_behavior_state_data *state_data = &state->uncover;

	match_assert(THIS_FILE, 0x6f, !actor->meta.swarm);

	if (actor->target.target_prop_index == NONE)
	{
		result = false;
	}
	else if (actor->meta.timeslice)
	{
		firing_position_evaluation_context evaluation_context;
		firing_position new_firing_position;
		path_state path_state;
		bool area_path_valid;
		long previous_owner;
		firing_position_ref new_firing_position_index;

		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.evaluation_mode = _firing_point_evaluation_mode_uncover;
		if (state_data->pursuit_location.type == _pursuit_location_position)
		{
			evaluation_context.specific_target_enable = true;
			evaluation_context.specific_target_point = state_data->pursuit_location.position;
			evaluation_context.specific_target_sector_index = state_data->pursuit_location.sector_index;
			evaluation_context.specific_target_cluster_index = state_data->pursuit_location.cluster_index;
		}
		else
		{
			evaluation_context.use_last_visible_target_position = false;
		}

		character_search_properties *search_properties = character_definition_search_properties_get(actor_index, actor->meta.character_definition_index);
		if (search_properties != NULL)
		{
			evaluation_context.target_distance_min = (long)search_properties->uncover_distance_min;
			evaluation_context.target_distance_max = (long)search_properties->uncover_distance_max;
		}
		else
		{
			evaluation_context.target_distance_min = 0;
			evaluation_context.target_distance_max = 100;
		}

		if (state_data->uncover_distance_bounds != 0.0f)
		{
			evaluation_context.maximum_search_range = state_data->uncover_distance_bounds;
		}

		if (actor->control.path.path.valid && !actor->control.path.at_destination && !fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
		{
			evaluation_context.former_position_valid = true;
			evaluation_context.former_position_index = actor->firing_positions.current_position_index;
		}

		new_firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context, &new_firing_position, &previous_owner, &path_state, &area_path_valid);
		if (!fp_ref_equals(new_firing_position_index, FP_REF_NONE) && new_firing_position.line_of_sight <= _ai_line_of_sight_occluded)
		{
			new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, &path_state, area_path_valid);
			if (!fp_ref_equals(new_firing_position_index, FP_REF_NONE))
			{
				state->uncover.path_begun = true;
			}
			else
			{
				state->uncover.finished = true;
				global_behavior_list[_uncover_behavior]->disallowed = action_selection_nonce;
			}
		}
		else
		{
			state->uncover.finished = true;
			global_behavior_list[_uncover_behavior]->disallowed = action_selection_nonce;
		}
	}

	return result;
}

void action_uncover_update(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	uncover_behavior_state_data *state_data = &state->uncover;

	if (!state_data->finished)
	{
		if (state_data->pursuit_location.type == _pursuit_location_target)
		{
			if (actor->target.target_prop_index != NONE)
			{
				prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
				state_data->finished = pref_inspected_orphan(pref);
				if (!state_data->finished)
				{
					prop_view *view = prop_view_get(pref);
					if (view->orphan_inspection_ticks == 0 && state_data->path_begun && actor->control.path.at_destination)
					{
						state_data->finished = true;
					}
				}
			}
			else
			{
				state_data->finished = true;
			}
			if (state_data->finished)
			{
				actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
			}
		}
		else
		{
			state_data->finished = state_data->path_begun && actor->control.path.at_destination;
			if (state_data->finished)
			{
				actor_discard_firing_position(actor_index, state_data->pursuit_location.firing_position_index, false);
			}
		}
	}
}

void action_uncover_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	uncover_behavior_state_data *state_data = &state->uncover;

	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		bool shooting_at_target = false;
		prop_view *view = prop_view_get(pref);

		match_assert(THIS_FILE, 0x166, view);

		if (state_data->pursuit_location.type == _pursuit_location_target)
		{
			if (actor->input.vehicle_gunner_bombardment)
			{
				actor->orders.combat.shoot_at_target = true;
				actor->orders.combat.bombard_target = true;
				shooting_at_target = true;
			}
			else
			{
				actor->orders.combat.shoot_at_target = target_get_prop_class(actor) >= _prop_class_certain_orphan;
			}
		}

		if (state_data->pursuit_location.type == _pursuit_location_target)
		{
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_target;
		}
		else if (state_data->pursuit_location.type == _pursuit_location_position)
		{
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_point;
			actor->orders.look.aim_direction.point = state_data->pursuit_location.position;
		}

		if (!view->orphan_inspected)
		{
			actor->orders.look.aim_type = _aim_type_facing;
		}
		else
		{
			actor->orders.look.aim_type = _aim_type_default;
		}
	}

	actor->orders.move.panicked = false;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = true;
}

short behavior_uncover_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = k_behavior_return_continue;
	if (data->uncover.finished)
	{
		actor_datum *actor = actor_get(actor_index);
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL)
		{
			view->tried_to_uncover = true;
			if (!data->uncover.presearch && (!view->tried_to_search || data->uncover.pursuit_location.type == _pursuit_location_position))
			{
				csmemcpy(next_data, data, sizeof(behavior_state));
				next_data->uncover.finished = false;
				next_data->uncover.path_begun = false;
				result = _investigate_behavior;
			}
			else
			{
				result = k_behavior_return_none;
			}
		}
	}
	else if (data->uncover.failed)
	{
		result = k_behavior_return_none;
	}
	return result;
}
