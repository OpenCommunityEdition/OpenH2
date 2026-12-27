/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_search.h"
#include "ai/character_definitions.h"
#include "ai/firing_positions.h"
#include "ai/path.h"
#include "ai/props.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_search.cpp"

/* ---------- globals */

long find_pursuit_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);

child_entry behavior_search_children[] =
{
	{ _uncover_behavior, false, NONE, NONE },
	{ _investigate_behavior, false, NONE, NONE },
	{ _find_pursuit_behavior, false, NONE, NONE }
};

long search_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);

Primitive_behavior find_pursuit_behavior(_find_pursuit_behavior, find_pursuit_condition_flags, behavior_find_pursuit_get_desire, behavior_find_pursuit_next, NULL, NULL, NONE, behavior_find_pursuit_perform, NULL, behavior_find_pursuit_control);
Mutex_group search_behavior(_search_behavior, search_condition_flags, behavior_search_get_desire, behavior_search_next, behavior_search_activate, NULL, NONE, behavior_search_decide, NUMBEROF(behavior_search_children), behavior_search_children);

/* ---------- code */

short behavior_find_pursuit_get_desire(long actor_index)
{
	return _desire_important;
}

bool find_pursuit_position(long actor_index, long prop_ref_index, uncover_behavior_state_data *uncover_data)
{
	firing_position_ref current_pursuit_position = FP_REF_NONE;
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(prop_ref_index);
	prop_view *view = prop_view_get(pref);
	firing_position_evaluation_context evaluation_context;
	firing_position new_firing_position;
	path_state path_state;
	bool path_state_valid;
	long previous_owner;

	csmemset(&evaluation_context, 0, sizeof(evaluation_context));
	evaluation_context.evaluation_mode = _firing_point_evaluation_mode_pursue;
	evaluation_context.evaluation_data.pursue.orphan_prop_index = actor->target.target_prop_index;
	evaluation_context.evaluation_data.pursue.last_perceived_time = view->last_perceived_time;
	evaluation_context.evaluation_data.pursue.tenacious = false;
	evaluation_context.find_path_direction_from_target = actor->target.target_prop_index != NONE;
	evaluation_context.maximum_search_range = 20.0f;
	current_pursuit_position = actor_select_firing_position(actor_index, &evaluation_context, &new_firing_position, &previous_owner, &path_state, &path_state_valid);
	if (!fp_ref_equals(current_pursuit_position, FP_REF_NONE))
	{
		uncover_data->started = true;
		uncover_data->pursuit_location.firing_position_index = current_pursuit_position;
		uncover_data->pursuit_location.position = new_firing_position.definition->position;
		uncover_data->pursuit_location.cluster_index = new_firing_position.definition->cluster_index;
		uncover_data->pursuit_location.sector_index = new_firing_position.definition->sector_index;
		result = true;
	}
	else
	{
		result = false;
	}
	return result;
}

short behavior_find_pursuit_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_continue;
	if (actor->meta.timeslice)
	{
		Behavior_header *uncover_header;
		result = k_behavior_return_none;
		bool allow_uncover = false;
		bool allow_investigate = false;
		if (actor->target.target_prop_index != NONE)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			if (pref->status >= _prop_status_orphan)
			{
				uncover_header = global_behavior_list[_uncover_behavior];
				allow_uncover = behavior_allowed(uncover_header) && BIT_VECTOR_TEST_FLAG(global_style_vector, _uncover_behavior);
				if (!allow_uncover)
				{
					Behavior_header *investigate_header = global_behavior_list[_investigate_behavior];
					allow_investigate = behavior_allowed(investigate_header) && BIT_VECTOR_TEST_FLAG(global_style_vector, _investigate_behavior);
				}
				if (allow_uncover || allow_investigate)
				{
					bool relinquish = true;
					if (find_pursuit_position(actor_index, actor->target.target_prop_index, &new_data->uncover))
					{
						new_data->uncover.finished = false;
						new_data->uncover.path_begun = false;
						new_data->uncover.pursuit_location.type = _pursuit_location_position;
						if (allow_uncover)
						{
							result = _uncover_behavior;
						}
						else
						{
							relinquish = false;
							result = _investigate_behavior;
						}
					}
					if (relinquish)
					{
						actor_relinquish_timeslice(actor_index);
					}
				}
			}
		}
	}
	return result;
}

bool behavior_find_pursuit_perform(long actor_index, behavior_state *data)
{
	return true;
}

void behavior_find_pursuit_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_default;
	actor->orders.look.aim_direction.type = _direction_specification_target;
}

short behavior_search_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && pref->status >= _prop_status_orphan && !view->abandoned_search)
		{
			result = _desire_important;
		}
	}
	return result;
}

short behavior_search_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->status >= _prop_status_orphan)
		{
			prop_view *view = prop_view_get(pref);
			if (view != NULL && !view->abandoned_search)
			{
				if (data->search.start_time + data->search.search_desired_time < game_time_get())
				{
					view->abandoned_search = true;
				}
				else
				{
					result = k_behavior_return_continue;
				}
			}
		}
	}
	return result;
}

bool behavior_search_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	character_search_properties *search_properties = character_definition_search_properties_get(actor_index, actor->meta.character_definition_index);
	if (search_properties != NULL)
	{
		data->search.search_desired_time = (long)(_real_random_range(get_global_random_seed_address(), THIS_FILE, 0x10e, search_properties->search_time_lower_bound, search_properties->search_time_upper_bound) * TICKS_PER_SECOND);
	}
	else
	{
		data->search.search_desired_time = 8 * TICKS_PER_SECOND;
	}
	data->search.start_time = game_time_get();
	data->search.search_done = false;
	data->search.cached_target_prop = NONE;
	actor->state.searching = true;
	return true;
}

short behavior_search_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	short result = k_behavior_return_continue;
	actor_datum *actor = actor_get(actor_index);
	behavior_state *data = &actor->state.behavior_states[layer];
	search_state_data *state_data = &data->search;
	if (state_data->cached_target_prop != actor->target.target_prop_index)
	{
		state_data->cached_target_prop = actor->target.target_prop_index;
		data->selected_child = NONE;
	}
	result = behavior_decide_prioritized(actor_index, layer, new_state_data);
	if (result == k_behavior_return_none)
	{
		actor_datum *actor = actor_get(actor_index);
		if (actor->target.target_prop_index != NONE)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			prop_view *view = prop_view_get(pref);
			if (view != NULL)
			{
				view->abandoned_search = true;
			}
		}
	}
	return result;
}
