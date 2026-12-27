/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/ai_information.h"
#include "ai/behavior.h"
#include "ai/behavior_surprise.h"
#include "ai/clump.h"
#include "ai/joint_behavior.h"
#include "ai/props.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "objects/objects.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_surprise.cpp"

/* ---------- globals */

long behavior_surprise_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_visible, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);

Joint_primitive_behavior surprise_behavior(_surprise_behavior, behavior_surprise_condition_flags, behavior_surprise_get_desire, behavior_surprise_next, behavior_surprise_activate, behavior_surprise_deactivate, NONE, behavior_surprise_perform, behavior_surprise_update, behavior_surprise_control, behavior_surprise_select_actors, 1, 10, 30);

/* ---------- code */

short behavior_surprise_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	prop_view *view = NULL;
	prop_state *state = NULL;
	prop_ref_datum *pref = NULL;
	if (actor_invited(actor_index, _surprise_behavior))
	{
		joint_invitation_iterator iterator;
		joint_invitation_iterator_new(actor_index, _surprise_behavior, &iterator);
		invitation_data *invitation;
		while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
		{
			joint_state_datum *jstate = joint_state_get(actor->state.invitation[iterator.invitation_index].jindex);
			long pref_index = prop_ref_get_base_by_unit_index(actor_index, jstate->surprise.target_object_index, false, false);
			if (pref_index != NONE)
			{
				pref = prop_ref_get(pref_index);
				view = prop_view_get(pref);
				state = prop_state_get(pref);
				result = jstate->participants[actor->state.invitation[iterator.invitation_index].slot].joint_priority;
				break;
			}
		}
	}
	else if (actor->meta.clump_index != NONE && actor->target.target_prop_index != NONE)
	{
		pref = prop_ref_get(actor->target.target_prop_index);
		view = prop_view_get(pref);
		state = prop_state_get(pref);
		result = _desire_important;
	}

	if (view != NULL)
	{
		real_vector3d velocity;
		object_get_velocities(pref->object_index, &velocity, NULL);
		if (pref->distance > 1.6f &&
			magnitude3d(&velocity) < 1.0f / TICKS_PER_SECOND &&
			view->awareness_of_me < 0.31 &&
			pref->distance <= 15.0f)
		{
			// The target has not noticed us yet.
		}
		else
		{
			result = _desire_none;
		}
	}
	else
	{
		result = _desire_none;
	}
	return result;
}

long behavior_surprise_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	long jindex = NONE;
	actor_datum *actor = actor_get(actor_index);
	joint_state_datum *jdata;
	joint_invitation_iterator iterator;
	joint_invitation_iterator_new(actor_index, _surprise_behavior, &iterator);
	invitation_data *invitation;
	while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
	{
		if (joint_accept(actor_index, iterator.invitation_index, data))
		{
			jindex = invitation->jindex;
			break;
		}
	}
	if (jindex == NONE)
	{
		jindex = joint_new(actor_index, data);
	}
	if (jindex == NONE)
	{
		// No joint was available.
	}
	else
	{
		jdata = joint_state_get(jindex);
		if (data->joint.initiator)
		{
			prop_ref_datum *target = prop_ref_get(actor->target.target_prop_index);
			jdata->surprise.target_object_index = target->object_index;
			data->joint.surprise.pref_index = actor->target.target_prop_index;
			result = true;
		}
		else
		{
			long pref_index = prop_ref_get_base_by_unit_index(actor_index, jdata->surprise.target_object_index, false, false);
			if (pref_index != NONE)
			{
				data->joint.surprise.pref_index = pref_index;
				result = true;
				if (pref_index != actor->target.target_prop_index)
				{
					actor_perception_set_target(actor_index, pref_index);
				}
			}
		}
	}

	if (result)
	{
		match_assert(THIS_FILE, 0xa5, jindex != NONE);
		data->joint.surprise.timer = 10 * TICKS_PER_SECOND;
	}
	else if (jindex != NONE)
	{
		joint_withdraw(actor_index, data);
		jindex = NONE;
	}
	return jindex;
}

void behavior_surprise_deactivate(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
}

short behavior_surprise_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	if (data->joint.surprise.timer > 0)
	{
		actor_datum *actor = actor_get(actor_index);
		if (actor->target.target_prop_index == data->joint.surprise.pref_index)
		{
			prop_ref_datum *target = prop_ref_get(actor->target.target_prop_index);
			if (target->distance < 0.8f)
			{
				result = _melee_charge_behavior;
			}
			else
			{
				prop_view *view = prop_view_get(target);
				real_vector3d velocity;
				object_get_velocities(target->object_index, &velocity, NULL);
				if (view != NULL &&
					magnitude3d(&velocity) < 1.0f / TICKS_PER_SECOND &&
					view->awareness_of_me < 0.31 &&
					target->distance <= 15.0f)
				{
					result = k_behavior_return_continue;
				}
			}
		}
	}
	return result;
}

bool behavior_surprise_perform(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != data->joint.surprise.pref_index)
	{
		return false;
	}
	if (actor->meta.timeslice)
	{
		if (data->joint.initiator)
		{
			result = actor_move_to_prop(actor_index, actor->target.target_prop_index, 1.0f, false);
		}
		else
		{
			result = actor_move_to_prop(actor_index, actor->target.target_prop_index, 3.5f, false);
		}
	}
	return result;
}

void behavior_surprise_update(long actor_index, behavior_state *state, joint_state_datum *jdata)
{
	state->joint.surprise.timer--;
}

void behavior_surprise_control(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_facing;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	actor->orders.move.stationary_crouch = true;
	actor->orders.move.moving_crouch = true;
	actor->orders.move.panicked = false;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = false;
	actor->orders.combat.shoot_at_target = false;
}

short behavior_surprise_select_actors(long actor_index, long jindex, behavior_state *state, ai_information_data *info)
{
	short invite_count = 0;
	actor_datum *actor = actor_get(actor_index);
	info->pref_index = state->joint.surprise.pref_index;
	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		clump_actor_iterator iterator;
		clump_actor_iterator_new(&iterator, clump);
		actor_datum *other_actor;
		while ((other_actor = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (actor != other_actor && invite_actor(actor_index, iterator.index, jindex, _desire_important, 1.0f))
			{
				invite_count++;
			}
		}
	}
	return invite_count;
}
