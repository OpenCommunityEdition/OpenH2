/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actions.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/behavior.h"
#include "ai/behavior_misc.h"
#include "ai/behavior_presearch.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/props.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "objects/objects.h"

/* ---------- globals */

long presearch_uncover_impulse_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_uninspected, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long impulse_grenade_uncover_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_uninspected, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);

child_entry behavior_presearch_children[] =
{
	{ _presearch_uncover_impulse, false, NONE, NONE },
	{ _grenade_uncover_impulse, false, _grenade_uncover_check_timer, 30 },
	{ _suppress_behavior, false, NONE, NONE },
	{ _guard_behavior, false, NONE, NONE }
};

long presearch_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);

Behavior_impulse presearch_uncover_impulse(_presearch_uncover_impulse, presearch_uncover_impulse_condition_flags, presearch_uncover_get_impulse);
Behavior_impulse grenade_uncover_impulse(_grenade_uncover_impulse, impulse_grenade_uncover_condition_flags, impulse_grenade_uncover_get_impulse);
Mutex_group presearch_behavior(_presearch_behavior, presearch_condition_flags, behavior_presearch_get_desire, behavior_presearch_next, behavior_presearch_activate, behavior_presearch_deactivate, NONE, behavior_decide_prioritized, NUMBEROF(behavior_presearch_children), behavior_presearch_children);

/* ---------- code */

short presearch_uncover_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	character_presearch_properties *presearch_properties = character_definition_presearch_properties_get(actor_index, actor->meta.character_definition_index);
	if (presearch_properties != NULL && actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && !view->tried_to_uncover)
		{
			uncover_behavior_state_data *uncover_data = &new_data->uncover;
			csmemset(uncover_data, 0, sizeof(uncover_behavior_state_data));
			uncover_data->uncover_distance_bounds = presearch_properties->max_uncover_distance;
			uncover_data->pursuit_location.type = _pursuit_location_target;
			uncover_data->started = true;
			uncover_data->presearch = true;
			result = _uncover_behavior;
		}
	}
	return result;
}

short impulse_grenade_uncover_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE && ai_globals->grenades_enabled)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && view->line_of_sight == _ai_line_of_sight_to_cover)
		{
			character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
			if (grenade_properties != NULL &&
				grenade_properties->trajectory_type != NONE &&
				clump_request_grenade_throw(actor_index, actor->meta.clump_index))
			{
				prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
				prop_state *state = prop_state_get(pref);
				real_point3d grenade_target;
				point_from_line3d(&state->body_position, &state->velocity, -9.0f, &grenade_target);
				actor_debug_info *debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
				debug->last_grenade_attempt = grenade_target;
				debug->grenade_attempt_valid = true;
				if (behavior_plan_grenade_throw(actor_index, &grenade_target, NONE))
				{
					actor->control.grenade_trying_to_throw = true;
					if (actor_action_try_to_throw_grenade(actor_index, true))
					{
						clump_notify_grenade_throw(actor_index, actor->meta.clump_index);
					}
				}
			}
		}
	}
	return k_behavior_return_none;
}

short behavior_presearch_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && !view->definitely_located && view->prop_class == _prop_class_certain_orphan)
		{
			character_presearch_properties *presearch_properties = character_definition_presearch_properties_get(actor_index, actor->meta.character_definition_index);
			if (presearch_properties != NULL)
			{
				result = _desire_important;
			}
		}
	}
	return result;
}

short behavior_presearch_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	real elapsed_time = game_time_get() - data->presearch.start_time;
	actor_datum *actor = actor_get(actor_index);
	character_presearch_properties *presearch_properties = character_definition_presearch_properties_get(actor_index, actor->meta.character_definition_index);
	if (presearch_properties != NULL)
	{
		if (elapsed_time > presearch_properties->max_presearch_time * TICKS_PER_SECOND)
		{
			result = k_behavior_return_none;
		}
		else if (elapsed_time > presearch_properties->min_presearch_time * TICKS_PER_SECOND)
		{
			if (actor->target.target_prop_index != NONE)
			{
				prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
				prop_state *state = prop_state_get(pref);
				real_point3d position;
				object_get_origin(pref->object_index, &position);
				real distance = distance3d(&state->body_position, &position);
				if (distance > presearch_properties->min_certainty_radius)
				{
					result = k_behavior_return_none;
				}
			}
			else
			{
				result = k_behavior_return_none;
			}
		}
	}
	else
	{
		result = k_behavior_return_none;
	}
	return result;
}

bool behavior_presearch_activate(long actor_index, behavior_state *data)
{
	data->presearch.start_time = (real)game_time_get();
	return true;
}

void behavior_presearch_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL)
		{
			view->definitely_located = true;
			view->tried_to_uncover = false;
		}
	}
}
