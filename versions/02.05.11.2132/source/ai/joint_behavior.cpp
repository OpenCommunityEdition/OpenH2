/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_information.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/joint_behavior.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\joint_behavior.cpp"

/* ---------- prototypes */

static long clump_new_joint_behavior(long actor_index, short behavior_index);

/* ---------- globals */

s_data_array *joint_data;

/* ---------- code */

Joint_primitive_behavior::Joint_primitive_behavior(
	short index,
	long condition_flags,
	short (*get_desire)(long),
	short (*next)(long, behavior_state *, behavior_state *),
	long (*activate)(long, behavior_state *),
	void (*deactivate)(long, behavior_state *, joint_state_datum *),
	short parent,
	bool (*perform)(long, behavior_state *, joint_state_datum *),
	void (*update)(long, behavior_state *, joint_state_datum *),
	void (*control)(long, behavior_state *, joint_state_datum *),
	short (*select_actors)(long, long, behavior_state *, ai_information_data *),
	short min,
	short max,
	long wait_ticks) :
	Primitive_behavior(
		index,
		condition_flags,
		get_desire,
		next,
		joint_primitive_behavior_activate,
		joint_primitive_behavior_deactivate,
		parent,
		joint_primitive_behavior_perform,
		joint_primitive_behavior_update,
		joint_primitive_behavior_control)
{
	this->joint_activate = activate;
	this->joint_deactivate = deactivate;
	this->joint_perform = perform;
	this->joint_update = update;
	this->joint_control = control;
	this->select_actors = select_actors;
	this->min_participants = min;
	this->max_participants = max;
	this->wait_ticks = wait_ticks;
}

Joint_mutex_group::Joint_mutex_group(
	short index,
	long condition_flags,
	short (*get_desire)(long),
	short (*next)(long, behavior_state *, behavior_state *),
	bool (*activate)(long, behavior_state *, joint_state_datum *),
	void (*deactivate)(long, behavior_state *, joint_state_datum *),
	short parent,
	short (*decide)(long, short, behavior_state *, joint_state_datum *),
	short num_children,
	child_entry *children,
	short (*select_actors)(long, long, behavior_state *, ai_information_data *),
	short min,
	short max,
	long wait_ticks) :
	Mutex_group(
		index,
		condition_flags,
		get_desire,
		next,
		joint_mutex_group_activate,
		joint_mutex_group_deactivate,
		parent,
		joint_mutex_group_decide,
		num_children,
		children)
{
	this->joint_activate = activate;
	this->joint_deactivate = deactivate;
	this->joint_decide = decide;
	this->select_actors = select_actors;
	this->min_participants = min;
	this->max_participants = max;
	this->wait_ticks = wait_ticks;
}

bool joint_state_update(long actor_index, behavior_state *data, joint_state_datum *jstate)
{
	bool limits_success = true;
	match_assert(THIS_FILE, 0x86, data->joint.status <= jstate->status);
	Joint_primitive_behavior *behavior = (Joint_primitive_behavior *)global_behavior_list[data->behavior_index];

	switch (jstate->status)
	{
	case _joint_status_pending:
		if (data->joint.initiator)
		{
			data->joint.timer--;
			if (data->joint.timer <= 0)
			{
				if (jstate->num_members >= behavior->min_participants)
				{
					if (jstate->num_members >= behavior->max_participants)
					{
						choose_participants(jstate, behavior->min_participants, behavior->max_participants);
					}
					jstate->status = _joint_status_started;
				}
				else
				{
					jstate->status = _joint_status_cancelled;
					limits_success = false;
				}
			}
		}

		// fall through
	case _joint_status_started:
		if (data->joint.status == _joint_status_pending && !data->joint.initiator)
		{
			match_assert(THIS_FILE, 0xab, jstate->participants[data->joint.slot].actor_index == actor_index);
			match_assert(THIS_FILE, 0xac, jstate->participants[data->joint.slot].status != _joint_actor_undecided);
			match_assert(THIS_FILE, 0xad, jstate->participants[data->joint.slot].status != _joint_actor_refused);
			if (jstate->participants[data->joint.slot].status == _joint_actor_refused)
			{
				limits_success = false;
			}
		}
		break;

	case _joint_status_finished:
	case _joint_status_cancelled:
		limits_success = false;
		break;
	}

	data->joint.status = jstate->status;
	return limits_success;
}

long joint_behavior_activate_helper(long actor_index, behavior_state *data)
{
	long jindex = NONE;
	return jindex;
}

bool joint_primitive_behavior_activate(long actor_index, behavior_state *data)
{
	static profile_section profile_section_ai_action_selection_joint_activate = { "ai_action_selection_joint_activate", NONE, true };

	bool result = true;
	long jindex;

	profile_enter(profile_section_ai_action_selection_joint_activate);

	Joint_primitive_behavior *header = (Joint_primitive_behavior *)global_behavior_list[data->behavior_index];
	if (header->joint_activate != NULL)
	{
		jindex = header->joint_activate(actor_index, data);
	}
	else
	{
		jindex = joint_new(actor_index, data);
	}

	if (jindex == NONE)
	{
		result = false;
	}
	else if (data->joint.initiator)
	{
		ai_information_data info = { _ai_information_joint_invitation, NONE };
		info.invitation.jindex = jindex;
		info.invitation.invited_to_join = data->behavior_index;
		info.invitation.expiration_time = game_time_get() + header->wait_ticks;

		short invited = header->select_actors(actor_index, jindex, data, &info);
		result = invited + 1 >= header->min_participants;
		if (result)
		{
			joint_submit_invitation_all(actor_index, &info.invitation);
		}
		else
		{
			joint_withdraw(actor_index, data);
		}
	}

	if (result)
	{
		joint_state_datum *jstate = joint_state_get(jindex);
		data->joint.status = jstate->status;
		data->joint.timer = (short)header->wait_ticks;
	}

	profile_exit(profile_section_ai_action_selection_joint_activate);
	return result;
}

void joint_primitive_behavior_deactivate(long actor_index, behavior_state *data)
{
	joint_state_datum *jstate = joint_state_get(data->joint.jindex);
	if (jstate != NULL)
	{
		Joint_primitive_behavior *jpb = (Joint_primitive_behavior *)global_behavior_list[data->behavior_index];
		if (jpb->joint_deactivate != NULL)
		{
			jpb->joint_deactivate(actor_index, data, jstate);
		}
		joint_withdraw(actor_index, data);
	}
}

bool joint_primitive_behavior_perform(long actor_index, behavior_state *data)
{
	joint_state_datum *jstate = joint_state_get(data->joint.jindex);
	bool result = false;
	if (joint_state_update(actor_index, data, jstate))
	{
		result = ((Joint_primitive_behavior *)global_behavior_list[data->behavior_index])->joint_perform(actor_index, data, jstate);
	}
	return result;
}

void joint_primitive_behavior_update(long actor_index, behavior_state *data)
{
	Joint_primitive_behavior *joint_behavior = (Joint_primitive_behavior *)global_behavior_list[data->behavior_index];
	if (joint_behavior->joint_update != NULL)
	{
		joint_state_datum *jstate = joint_state_get(data->joint.jindex);
		joint_behavior->joint_update(actor_index, data, jstate);
	}
}

void joint_primitive_behavior_control(long actor_index, behavior_state *data)
{
	Joint_primitive_behavior *joint_behavior = (Joint_primitive_behavior *)global_behavior_list[data->behavior_index];
	if (joint_behavior->control != NULL)
	{
		joint_state_datum *jstate = joint_state_get(data->joint.jindex);
		joint_behavior->joint_control(actor_index, data, jstate);
	}
}

bool joint_mutex_group_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	long jindex = joint_behavior_activate_helper(actor_index, data);

	if (jindex != NONE)
	{
		result = true;
		Joint_mutex_group *joint_group = (Joint_mutex_group *)global_behavior_list[data->behavior_index];
		if (joint_group->joint_activate != NULL)
		{
			joint_state_datum *jstate = joint_state_get(jindex);
			result = joint_group->joint_activate(actor_index, data, jstate);
		}

		if (data->joint.initiator && result)
		{
			ai_information_data info = { _ai_information_joint_invitation, NONE };
			info.invitation.jindex = jindex;
			info.invitation.invited_to_join = data->behavior_index;

			short invited = joint_group->select_actors(actor_index, jindex, data, &info);
			result = invited + 1 >= joint_group->min_participants;
			if (result)
			{
				actor_datum *actor = actor_get(actor_index);
				actor_say(NONE, actor->meta.unit_index, NONE, NONE, NONE, 0, false, &info);
			}
		}

		if (result)
		{
			data->joint.timer = (short)joint_group->wait_ticks;
		}
		else
		{
			joint_withdraw(actor_index, data);
		}
	}

	return result;
}

void joint_mutex_group_deactivate(long actor_index, behavior_state *data)
{
	joint_state_datum *jstate = joint_state_get(data->joint.jindex);
	if (jstate != NULL)
	{
		Joint_mutex_group *jmg = (Joint_mutex_group *)global_behavior_list[data->behavior_index];
		if (jmg->joint_deactivate != NULL)
		{
			jmg->joint_deactivate(actor_index, data, jstate);
		}
		joint_withdraw(actor_index, data);
	}
}

short joint_mutex_group_decide(long actor_index, short layer, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	joint_state_datum *jstate = joint_state_get(new_data->joint.jindex);
	if (joint_state_update(actor_index, new_data, jstate))
	{
		result = ((Joint_mutex_group *)global_behavior_list[new_data->behavior_index])->joint_decide(actor_index, layer, new_data, jstate);
	}
	return result;
}

bool clump_allow_group_behavior(long clump_index, short behavior_index)
{
	return true;
}

short find_invitation_index(long actor_index, long jindex)
{
	short result = NONE;
	actor_datum *actor = actor_get(actor_index);
	short invitation_index;
	for (invitation_index = 0; invitation_index < MAX_NUMBER_OF_INVITATIONS; invitation_index++)
	{
		if (actor->state.invitation[invitation_index].invited_to_join != NONE &&
			actor->state.invitation[invitation_index].jindex == jindex)
		{
			result = invitation_index;
			break;
		}
	}
	return result;
}

short find_empty_invitation_index(long actor_index, short priority)
{
	short result = NONE;
	actor_datum *actor = actor_get(actor_index);
	short lowest_priority = 8;
	short lowest_priority_index = NONE;
	short invitation_index;

	for (invitation_index = 0; invitation_index < MAX_NUMBER_OF_INVITATIONS; invitation_index++)
	{
		invitation_data *invitation = &actor->state.invitation[invitation_index];
		if (invitation->invited_to_join == NONE || invitation->expiration_time < game_time_get())
		{
			result = invitation_index;
			break;
		}
		else
		{
			joint_state_datum *jstate = joint_state_get(invitation->jindex);
			if (jstate->participants[invitation->slot].joint_priority < lowest_priority)
			{
				lowest_priority = jstate->participants[invitation->slot].joint_priority;
				lowest_priority_index = invitation_index;
			}
		}
	}

	if (result == NONE && lowest_priority < priority)
	{
		result = lowest_priority_index;
	}

	return result;
}

bool invite_actor(long actor_index, long invited_actor_index, long jindex, short priority, real grade)
{
	bool result = false;
	short invitation_index = find_empty_invitation_index(invited_actor_index, priority);
	if (invitation_index != NONE)
	{
		joint_state_datum *jstate = joint_state_get(jindex);
		short c = 0;
		while (jstate->participants[c].actor_index != NONE && c < MAX_JOINT_PARTICIPANTS)
		{
			c++;
		}

		if (c < MAX_JOINT_PARTICIPANTS)
		{
			jstate->participants[c].actor_index = invited_actor_index;
			jstate->participants[c].grade = grade;
			jstate->participants[c].joint_priority = priority;
			match_assert(THIS_FILE, 0x29e, jstate->participants[c].status == _joint_actor_undecided);
			result = true;
		}
	}
	return result;
}

void joint_submit_invitation(long actor_index, invitation_data *invitation)
{
	actor_datum *invited = actor_get(actor_index);
	joint_state_datum *jstate = joint_state_get(invitation->jindex);
	for (short c = 0; c < MAX_JOINT_PARTICIPANTS; c++)
	{
		if (jstate->participants[c].actor_index == actor_index)
		{
			short invitation_index = find_empty_invitation_index(actor_index, jstate->participants[c].joint_priority);
			if (invitation_index != NONE)
			{
				invited->state.invitation[invitation_index].jindex = invitation->jindex;
				invited->state.invitation[invitation_index].invited_to_join = invitation->invited_to_join;
				invited->state.invitation[invitation_index].expiration_time = invitation->expiration_time;
				invited->state.invitation[invitation_index].slot = c;
				break;
			}
		}
	}
}

void joint_submit_invitation_all(long inviting_actor_index, invitation_data *invitation)
{
	joint_state_datum *jstate = joint_state_get(invitation->jindex);
	for (short c = 0; c < MAX_JOINT_PARTICIPANTS; c++)
	{
		long actor_index = jstate->participants[c].actor_index;
		if (actor_index != NONE && actor_index != inviting_actor_index)
		{
			actor_datum *invited = actor_get(actor_index);
			short invitation_index = find_empty_invitation_index(actor_index, jstate->participants[c].joint_priority);
			if (invitation_index != NONE)
			{
				invited->state.invitation[invitation_index].jindex = invitation->jindex;
				invited->state.invitation[invitation_index].invited_to_join = invitation->invited_to_join;
				invited->state.invitation[invitation_index].expiration_time = invitation->expiration_time;
				invited->state.invitation[invitation_index].slot = c;
			}
		}
	}
}

long joint_new(long actor_index, behavior_state *data)
{
	long result = clump_new_joint_behavior(actor_index, data->behavior_index);
	if (result != NONE)
	{
		data->joint.initiator = true;
		data->joint.jindex = result;
	}
	return result;
}

static long clump_new_joint_behavior(long actor_index, short behavior_index)
{
	long result = NONE;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		clump->last_joint_behavior_time = game_time_get();

		long jindex = datum_new(joint_data);
		if (jindex != NONE)
		{
			joint_state_datum *jstate = joint_state_get(jindex);
			match_assert(THIS_FILE, 0x212, jstate);
			for (short c = 1; c < MAX_JOINT_PARTICIPANTS; c++)
			{
				jstate->participants[c].actor_index = NONE;
				jstate->participants[c].status = _joint_actor_undecided;
			}
			jstate->participants[0].actor_index = actor_index;
			jstate->participants[0].status = _joint_actor_accepted;
			jstate->num_members = 1;
		}
		result = jindex;
	}
	return result;
}

bool joint_accept(long actor_index, short invitation_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	invitation_data *invitation = &actor->state.invitation[invitation_index];
	joint_state_datum *jstate = joint_state_get(invitation->jindex);
	short slot = invitation->slot;

	match_assert(THIS_FILE, 0x300, data->behavior_index == invitation->invited_to_join);
	match_assert(THIS_FILE, 0x301, jstate->participants[slot].actor_index == actor_index);

	jstate->participants[slot].status = _joint_actor_accepted;
	data->joint.slot = slot;
	data->joint.initiator = false;
	data->joint.jindex = invitation->jindex;
	jstate->num_members++;
	actor->state.invitation[invitation_index].invited_to_join = NONE;
	return true;
}

void joint_withdraw(long actor_index, behavior_state *data)
{
	joint_state_datum *jstate = joint_state_get(data->joint.jindex);
	match_assert(THIS_FILE, 0x316, jstate->participants[data->joint.slot].actor_index==actor_index);

	jstate->participants[data->joint.slot].actor_index = NONE;
	jstate->participants[data->joint.slot].status = _joint_actor_refused;
	jstate->num_members--;

	if (jstate->num_members == 0)
	{
		for (short c = 0; c < MAX_JOINT_PARTICIPANTS; c++)
		{
			if (jstate->participants[c].actor_index != NONE &&
				jstate->participants[c].status == _joint_actor_undecided)
			{
				actor_datum *other = (actor_datum *)datum_try_and_get(actor_data, jstate->participants[c].actor_index);
				if (other != NULL)
				{
					short invitation_index = find_invitation_index(jstate->participants[c].actor_index, data->joint.jindex);
					if (invitation_index != NONE)
					{
						other->state.invitation[invitation_index].invited_to_join = NONE;
						other->state.invitation[invitation_index].jindex = NONE;
						other->state.invitation[invitation_index].slot = NONE;
					}
				}
			}
		}
		datum_delete(joint_data, data->joint.jindex);
	}
}

void choose_participants(joint_state_datum *jstate, short min, short max)
{
	short num = jstate->num_members;
	while (num > max)
	{
		real min_grade = REAL_MAX;
		short min_index = NONE;
		for (short c = 1; c < MAX_JOINT_PARTICIPANTS; c++)
		{
			participant_entry *part = &jstate->participants[c];
			if (part->actor_index != NONE && part->status == _joint_actor_accepted && part->grade < min_grade)
			{
				min_grade = part->grade;
				min_index = c;
			}
		}

		if (min_index != NONE)
		{
			jstate->participants[min_index].status = _joint_actor_rejected;
			num--;
		}
		else
		{
			break;
		}
	}
}

invitation_data *actor_get_invitation(long actor_index, short invitation_index)
{
	actor_datum *actor = actor_get(actor_index);
	return &actor->state.invitation[invitation_index];
}

bool actor_invited(long actor_index, short behavior_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	for (short invitation_index = 0; invitation_index < MAX_NUMBER_OF_INVITATIONS; invitation_index++)
	{
		if (actor->state.invitation[invitation_index].invited_to_join == behavior_index)
		{
			result = true;
			break;
		}
	}
	return result;
}

void joint_state_iterator_new(joint_state_iterator *iterator)
{
	iterator->iterator.begin(joint_data);
}

joint_state_datum *joint_state_iterator_next(joint_state_iterator *iterator)
{
	joint_state_datum *joint = NULL;
	if (iterator->iterator.next())
	{
		joint = iterator->iterator.get_datum();
	}
	iterator->index = iterator->iterator.get_index();
	return joint;
}

void joint_invitation_iterator_new(long actor_index, short behavior_index, joint_invitation_iterator *iterator)
{
	iterator->actor_index = actor_index;
	iterator->behavior_index = behavior_index;
	iterator->invitation_index = NONE;
}

invitation_data *joint_invitation_iterator_next(joint_invitation_iterator *iterator)
{
	invitation_data *result = NULL;
	if (iterator->invitation_index < MAX_NUMBER_OF_INVITATIONS)
	{
		if (iterator->invitation_index == NONE)
		{
			iterator->invitation_index = 0;
		}
		else
		{
			iterator->invitation_index++;
		}

		actor_datum *actor = actor_get(iterator->actor_index);
		while (iterator->invitation_index < MAX_NUMBER_OF_INVITATIONS)
		{
			invitation_data *temp_invitation = &actor->state.invitation[iterator->invitation_index];
			if (temp_invitation->invited_to_join == iterator->behavior_index &&
				temp_invitation->expiration_time > game_time_get())
			{
				result = temp_invitation;
				break;
			}
			iterator->invitation_index++;
		}
	}
	return result;
}
