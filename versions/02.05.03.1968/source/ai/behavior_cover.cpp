/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_cover.h"
#include "ai/character_definitions.h"
#include "ai/props.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_cover.cpp"

/* ---------- globals */

long danger_cover_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_definite, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
long cover_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);

Behavior_impulse danger_cover_impulse(_danger_cover_impulse, danger_cover_condition_flags, danger_cover_get_impulse);
Primitive_behavior cover_behavior(_cover_behavior, cover_condition_flags, behavior_cover_get_desire, behavior_cover_next, behavior_cover_activate, behavior_cover_deactivate, NONE, behavior_cover_perform, behavior_cover_update, behavior_cover_control);

/* ---------- code */

short danger_cover_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		character_cover_properties *defense_properties = character_definition_cover_properties_get(actor_index, actor->meta.character_definition_index);
		if (BEHAVIOR_TIMER_EXPIRED(actor, _cover_check_timer, defense_properties->cover_check_delay) &&
			actor->emotions.perceived_danger >= defense_properties->cover_danger_threshold &&
			actor->input.body_vitality <= defense_properties->cover_vitality_threshold &&
			actor->input.shield_vitality <= defense_properties->shield_fraction_hide)
		{
			Behavior_header *header = global_behavior_list[_self_preservation_behavior];
			if (behavior_allowed(header))
			{
				real t;
				if (actor->emotions.perceived_danger > defense_properties->cover_danger_upper_threshold)
				{
					t = 1.0f;
				}
				else
				{
					real delta_danger = defense_properties->cover_danger_upper_threshold - defense_properties->cover_danger_threshold;
					if (delta_danger <= 0.0f)
					{
						t = 0.0f;
					}
					else
					{
						t = (actor->emotions.perceived_danger - defense_properties->cover_danger_threshold) / delta_danger;
					}
				}
				real chance_of_covering_in_1_second = (defense_properties->cover_chance_upper_bound - defense_properties->cover_chance_lower_bound) * t;
				chance_of_covering_in_1_second += defense_properties->cover_chance_lower_bound;
				real chance_of_covering_right_now = 1.0f - pow(1.0f - chance_of_covering_in_1_second, 1.0f / TICKS_PER_SECOND);
				real chance = _real_random(get_global_random_seed_address(), THIS_FILE, 0x74);
				if (chance < chance_of_covering_right_now)
				{
					BEHAVIOR_TIMER_SET(actor, _cover_check_timer);
					result = _self_preservation_behavior;
				}
			}
		}
	}
	return result;
}

short behavior_cover_get_desire(long actor_index)
{
	short desire = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE && !actor->meta.swarm)
	{
		desire = _desire_possible;
	}
	return desire;
}

short behavior_cover_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	if (data->cover.finished)
	{
		return k_behavior_return_none;
	}
	else
	{
		return k_behavior_return_continue;
	}
}

bool behavior_cover_perform(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	cover_state_data *data = &state->cover;
	bool result = true;

	if (actor->meta.swarm)
	{
		return false;
	}

	if (data->finished)
	{
		result = false;
	}
	else
	{
		if (!data->find_new_firing_position && actor->control.path.at_destination && !data->at_cover_point && actor->target.target_prop_index != NONE)
		{
			prop_ref_datum *target = prop_ref_get(actor->target.target_prop_index);
			prop_view *view = prop_view_get(target);
			if (view->ticks_since_damage > 1)
			{
				view->currently_damaging_me = false;
			}
		}

		if (fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
		{
			data->find_new_firing_position = true;
		}
		else if (data->at_cover_point && actor->target.target_prop_index != NONE)
		{
			prop_ref_datum *target = prop_ref_get(actor->target.target_prop_index);
			prop_view *view = prop_view_get(target);
			if (target->perception >= _actor_perception_full || view->currently_damaging_me)
			{
				data->find_new_firing_position = true;
			}
		}

		if (!data->find_new_firing_position)
		{
			data->at_cover_point = actor->control.path.at_destination;
		}
		else if (actor->meta.timeslice)
		{
			firing_position_evaluation_context evaluation_context;
			path_state area_path_state;
			firing_position_ref new_firing_position_index;
			long previous_owner;
			bool area_path_valid;

			data->at_cover_point = false;
			if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
			{
				actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
			}
			csmemset(&evaluation_context, 0, sizeof(evaluation_context));
			evaluation_context.evaluation_mode = _firing_point_evaluation_mode_cover;
			evaluation_context.allow_outside_range = true;
			new_firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, &area_path_state, &area_path_valid);
			new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, &area_path_state, area_path_valid);
			data->find_new_firing_position = false;
			if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
			{
				actor_relinquish_timeslice(actor_index);
				result = false;
			}
			else
			{
				data->cover_position = new_firing_position_index;
			}
		}
	}

	return result;
}

void behavior_cover_update(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	character_cover_properties *cover_properties = character_definition_cover_properties_get(actor_index, actor->meta.character_definition_index);
	cover_state_data *data = &state->cover;
	if (data->at_cover_point)
	{
		data->cover_ticks--;
		data->finished = actor->emotions.berserk || (actor->input.shield_vitality >= cover_properties->shield_fraction_emerge_attack && data->cover_ticks <= 0);
		if (data->finished)
		{
			actor_set_dormant(actor_index, false);
		}
	}
}

void behavior_cover_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	cover_state_data *data = &state->cover;

	if (actor->meta.timeslice && !fp_ref_equals(data->cover_position, FP_REF_NONE))
	{
		if (!actor_move_to_firing_position(actor_index, data->cover_position, NULL, false))
		{
			actor_discard_firing_position(actor_index, data->cover_position, false);
			actor_set_current_firing_position(actor_index, FP_REF_NONE);
		}
		else
		{
			actor_set_current_firing_position(actor_index, data->cover_position);
			actor->firing_positions.current_position_found_outside_range = false;
		}
	}

	actor->orders.move.moving_crouch = false;
	if (data->at_cover_point)
	{
		actor->orders.move.stationary_crouch = true;
	}
	else
	{
		actor->orders.move.stationary_crouch = false;
	}
	actor->orders.move.panicked = false;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = false;

	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->perception >= _actor_perception_full)
		{
			actor->orders.combat.shoot_at_target = true;
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_target;
		}
		else
		{
			actor->orders.look.aim_type = _aim_type_default;
			actor->orders.look.aim_direction.type = _direction_specification_target;
		}
	}
}

bool behavior_cover_activate(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	character_cover_properties *cover_properties = character_definition_cover_properties_get(actor_index, actor->meta.character_definition_index);
	cover_state_data *data = &state->cover;
	csmemset(data, 0, sizeof(cover_state_data));
	data->find_new_firing_position = true;
	data->finished = false;
	data->at_cover_point = false;
	data->cover_position = FP_REF_NONE;
	data->cover_ticks = (short)(_real_random_range(get_global_random_seed_address(), THIS_FILE, 0x19b, cover_properties->hide_time_lower_bound, cover_properties->hide_time_upper_bound) * TICKS_PER_SECOND);
	return true;
}

void behavior_cover_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	BEHAVIOR_TIMER_SET(actor, _cover_check_timer);
}
