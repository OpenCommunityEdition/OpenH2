/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actors.h"
#include "ai/ai_information.h"
#include "ai/behavior.h"
#include "ai/behavior_crossfire.h"
#include "ai/clump.h"
#include "ai/joint_behavior.h"
#include "ai/props.h"
#include "game/game_time.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_crossfire.cpp"

/* ---------- globals */

long behavior_crossfire_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_visible, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);

Joint_primitive_behavior crossfire_behavior(_crossfire_behavior, behavior_crossfire_condition_flags, behavior_crossfire_get_desire, behavior_crossfire_next, behavior_crossfire_activate, behavior_crossfire_deactivate, NONE, behavior_crossfire_perform, behavior_crossfire_update, behavior_crossfire_control, behavior_crossfire_select_actors, 2, 2, 2);

/* ---------- code */

short behavior_crossfire_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor_invited(actor_index, _crossfire_behavior))
	{
		joint_invitation_iterator iterator;
		joint_invitation_iterator_new(actor_index, _crossfire_behavior, &iterator);
		invitation_data *invitation;
		while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
		{
			invitation_data *actor_invitation = &actor->state.invitation[iterator.invitation_index];
			joint_state_datum *jstate = joint_state_get(actor_invitation->jindex);
			if (jstate->participants[actor_invitation->slot].joint_priority > result)
			{
				result = jstate->participants[actor_invitation->slot].joint_priority;
			}
		}
	}
	else if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		if (clump->num_members > 1 && clump_allow_group_behavior(actor->meta.clump_index, _crossfire_behavior))
		{
			result = _desire_important;
		}
	}
	return result;
}

short behavior_crossfire_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	joint_state_datum *jdata = joint_state_get(data->joint.jindex);
	if (jdata->status <= _joint_status_started)
	{
		actor_datum *actor = actor_get(actor_index);
		if (actor->target.target_prop_index != NONE)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			if (pref->object_index == jdata->crossfire.target_object_index)
			{
				result = k_behavior_return_continue;
			}
		}
	}
	if (result == k_behavior_return_none)
	{
		jdata->status = _joint_status_finished;
	}
	return result;
}

long behavior_crossfire_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	long jindex = NONE;
	actor_datum *actor = actor_get(actor_index);
	joint_state_datum *jdata;
	joint_invitation_iterator iterator;
	joint_invitation_iterator_new(actor_index, _crossfire_behavior, &iterator);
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
			if (actor->target.target_prop_index != NONE)
			{
				prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
				prop_view *view = prop_view_get(pref);
				if (view != NULL)
				{
					scale_vector3d(&view->actor_to_prop, -1.0f, &jdata->crossfire.target_vector);
					jdata->crossfire.target_object_index = pref->object_index;
					jdata->crossfire.fire_ticks = 4 * TICKS_PER_SECOND;
					jdata->crossfire.in_position = false;
					jdata->crossfire.move_ticks = 4 * TICKS_PER_SECOND;
					result = true;
				}
			}
		}
		else
		{
			result = true;
		}
	}

	if (!result && jindex != NONE)
	{
		joint_withdraw(actor_index, data);
		jindex = NONE;
	}
	return jindex;
}

void behavior_crossfire_deactivate(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	if (data->joint.initiator)
	{
		jdata->status = _joint_status_finished;
	}
}

bool behavior_crossfire_perform(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	match_assert(THIS_FILE, 0xb7, !actor->meta.swarm);
	if (actor->meta.timeslice)
	{
		firing_position_evaluation_context evaluation_context;
		path_state path_state;
		firing_position_ref new_firing_position_index;
		long previous_owner;
		bool area_path_valid;

		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.evaluation_mode = _firing_point_evaluation_mode_fight;
		if (!data->joint.initiator)
		{
			real_vector3d *target_vector = &jdata->crossfire.target_vector;
			evaluation_context.find_path_direction_from_target = true;
			evaluation_context.target_has_hint_vector = true;
			evaluation_context.target_hint_vector.i = target_vector->j;
			evaluation_context.target_hint_vector.j = -target_vector->i;
			evaluation_context.target_hint_vector.k = target_vector->k;
		}
		new_firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, &path_state, &area_path_valid);
		if (!fp_ref_equals(actor->firing_positions.current_position_index, new_firing_position_index))
		{
			jdata->crossfire.in_position = false;
			jdata->crossfire.move_ticks = 4 * TICKS_PER_SECOND;
		}
		new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, &path_state, area_path_valid);
		if (!fp_ref_equals(new_firing_position_index, FP_REF_NONE))
		{
			data->joint.crossfire.moving_to_position = true;
		}
	}
	return true;
}

void behavior_crossfire_update(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	if (data->joint.initiator)
	{
		if (jdata->crossfire.in_position)
		{
			if (jdata->crossfire.fire_ticks > 0)
			{
				jdata->crossfire.fire_ticks--;
			}
			else
			{
				jdata->status = _joint_status_finished;
			}
		}
		else
		{
			if (jdata->crossfire.move_ticks > 0)
			{
				jdata->crossfire.move_ticks--;
			}
			else
			{
				jdata->status = _joint_status_finished;
			}
		}
	}
	else if (data->joint.crossfire.moving_to_position && actor->control.path.at_destination)
	{
		jdata->crossfire.in_position = true;
	}
}

void behavior_crossfire_control(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_default;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	actor->orders.move.panicked = false;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = false;
	if (data->joint.initiator || jdata->crossfire.in_position)
	{
		actor->orders.combat.shoot_at_target = true;
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
}

short behavior_crossfire_select_actors(long actor_index, long jindex, behavior_state *data, ai_information_data *info)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *prop = prop_ref_get(actor->target.target_prop_index);
	short invite_count = 0;
	info->pref_index = actor->target.target_prop_index;
	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		clump_actor_iterator iterator;
		clump_actor_iterator_new(&iterator, clump);
		actor_datum *other_actor;
		while ((other_actor = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (other_actor != actor && other_actor->target.target_prop_index != NONE)
			{
				prop_ref_datum *other_pref = prop_ref_get(other_actor->target.target_prop_index);
				if (other_pref->object_index == prop->object_index)
				{
					real distance = distance3d(&actor->input.position.body_position, &other_actor->input.position.body_position);
					if (invite_actor(actor_index, iterator.index, jindex, _desire_important, 1.0 / (distance + 1.0)))
					{
						invite_count++;
					}
				}
			}
		}
	}
	return invite_count;
}
