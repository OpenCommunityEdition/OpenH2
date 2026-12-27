/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_patrol.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "math/real_math.h"
#include "scenario/scenario.h"

/* ---------- prototypes */

static bool patrol_choose_next_area(long actor_index, patrol_state_data *data);

/* ---------- globals */

long patrol_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);

Primitive_behavior patrol_behavior(_patrol_behavior, patrol_condition_flags, behavior_patrol_get_desire, behavior_patrol_next, behavior_patrol_activate, NULL, NONE, behavior_patrol_perform, NULL, behavior_patrol_control);

/* ---------- code */

short behavior_patrol_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	squad_area_iterator iterator;
	squad_area_iterator_new(&iterator, (short)actor->meta.squad_index, actor->state.searching);
	short count = 0;
	while (squad_area_iterator_next(&iterator) != NONE)
	{
		count++;
		if (count >= 2)
		{
			result = _desire_possible;
			break;
		}
	}
	return result;
}

bool behavior_patrol_activate(long actor_index, behavior_state *data)
{
	data->patrol.visited_areas = 0;
	patrol_choose_next_area(actor_index, &data->patrol);
	return true;
}

static bool patrol_choose_next_area(long actor_index, patrol_state_data *data)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	squad_area_iterator iterator;
	short area_index;
	short current_flag_index;
	squad_area_iterator_new(&iterator, (short)actor->meta.squad_index, actor->state.searching);
	short bit_index = 0;
	short best_area_index = NONE;
	short best_zone_index = NONE;
	short best_index = NONE;
	real best_score = -REAL_MAX;
	current_flag_index = NONE;
	while ((area_index = squad_area_iterator_next(&iterator)) != NONE)
	{
		if (bit_index >= 32)
		{
			break;
		}

		if (!TEST_BIT(data->visited_areas, bit_index))
		{
			zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_zones, DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.zone_index), zone_definition);
			area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);
			real score = 0.0f;
			real_vector3d vector_to_area;
			vector_from_points3d(&actor->input.position.body_position, &area->mean_point, &vector_to_area);
			real distance = normalize3d(&vector_to_area);
			score = dot_product3d(&vector_to_area, &actor->input.facing_vector);
			score -= distance / 10.0;
			if (score > best_score)
			{
				best_index = bit_index;
				best_area_index = iterator.area_index;
				best_zone_index = iterator.zone_index;
				best_score = score;
			}
		}
		else if (area_index == data->area_index && iterator.zone_index == data->zone_index)
		{
			current_flag_index = bit_index;
		}
		bit_index++;
	}

	if (bit_index < 2)
	{
		result = false;
	}
	else if (best_index != NONE)
	{
		data->zone_index = best_zone_index;
		data->area_index = best_area_index;
		SET_BIT(data->visited_areas, best_index, true);
	}
	else
	{
		data->visited_areas = FLAG(current_flag_index);
		patrol_choose_next_area(actor_index, data);
	}

	return result;
}

bool behavior_patrol_perform(long actor_index, behavior_state *state)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.timeslice)
	{
		if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) && actor->control.path.at_destination)
		{
			actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
			result = patrol_choose_next_area(actor_index, &state->patrol);
		}
		if (result)
		{
			firing_position_evaluation_context evaluation_context;
			path_state area_path_state;
			csmemset(&evaluation_context, 0, sizeof(evaluation_context));
			evaluation_context.evaluation_mode = _firing_point_evaluation_mode_guard;
			evaluation_context.directional_driving = true;
			evaluation_context.guard_area_valid = true;
			evaluation_context.guard_zone_index = state->patrol.zone_index;
			evaluation_context.guard_area_index = state->patrol.area_index;
			evaluation_context.maximum_search_range = 50.0f;

			bool area_path_valid;
			long previous_owner;
			firing_position_ref new_firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, &area_path_state, &area_path_valid);
			new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, &area_path_state, area_path_valid);
			if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
			{
				result = patrol_choose_next_area(actor_index, &state->patrol);
			}
		}
	}
	return result;
}

void behavior_patrol_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.move.destination.keep_moving = true;
}

short behavior_patrol_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_continue;
}
