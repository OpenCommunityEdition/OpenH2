/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actor_type_grunt.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/clump.h"
#include "ai/joint_behavior.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "tag_files/string_ids.h"
#include "units/unit_action_system.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\actor_type_grunt.cpp"

/* ---------- globals */

long behavior_scared_by_leader_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_idle) | VEHICLE_CONDITION(_vehicle_none);

actor_type_definition actor_type_grunt =
{
	"grunt",
	_race_covenant,
	false
};

Joint_primitive_behavior scared_by_leader_behavior(
	_scared_by_leader_behavior,
	behavior_scared_by_leader_condition_flags,
	behavior_scared_by_leader_get_desire,
	behavior_scared_by_leader_next,
	behavior_scared_by_leader_activate,
	behavior_scared_by_leader_deactivate,
	NONE,
	behavior_scared_by_leader_perform,
	behavior_scared_by_leader_update,
	behavior_scared_by_leader_control,
	behavior_scared_by_leader_select_actors,
	2,
	2,
	30);

/* ---------- public code */

short behavior_scared_by_leader_get_desire(long actor_index)
{
	short desire = _desire_none;
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);

		if (actor->meta.type == _actor_grunt)
		{
			if (clump->behavior_check_timer[_scared_by_leader_check_timer] == NONE
				|| game_time_get() - clump->behavior_check_timer[_scared_by_leader_check_timer] > 30 * TICKS_PER_SECOND)
			{
				desire = _desire_important;
			}
		}
		else
		{
			match_assert(THIS_FILE, 46, actor->meta.type == _actor_elite);

			if (actor_invited(actor_index, _scared_by_leader_behavior))
			{
				desire = _desire_important;
			}
		}
	}

	return desire;
}

short behavior_scared_by_leader_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	actor_datum *actor = actor_get(actor_index);
	joint_state_datum *jdata = joint_state_get(data->joint.jindex);

	if (jdata->scared_by_leader.scared_actor_index == NONE || jdata->scared_by_leader.leader_actor_index == NONE)
	{
		result = k_behavior_return_none;
	}
	else if (data->joint.initiator)
	{
		if (jdata->scared_by_leader.played_berserk)
		{
			if (behavior_flee_setup(&new_data->flee, actor_index, jdata->scared_by_leader.leader_actor_index, 3 * TICKS_PER_SECOND, 7))
			{
				result = _flee_behavior;
			}
			else
			{
				result = k_behavior_return_none;
			}
		}
	}
	else
	{
		actor_datum *other_actor = actor_get(jdata->scared_by_leader.scared_actor_index);
		real_vector2d leader_to_grunt;

		vector_from_points2d(
			(real_point2d const *)&actor->input.position.body_position,
			(real_point2d const *)&other_actor->input.position.body_position,
			&leader_to_grunt);
		normalize2d(&leader_to_grunt);

		if (dot_product2d(&leader_to_grunt, (real_vector2d const *)&actor->input.facing_vector) > 0.8)
		{
			jdata->scared_by_leader.played_berserk = true;
			unit_action_submit_impulse(actor->meta.unit_index, _string_id_berserk, &leader_to_grunt);
			result = k_behavior_return_none;
		}
	}

	return result;
}

long behavior_scared_by_leader_activate(long actor_index, behavior_state *data)
{
	long jindex = NONE;
	actor_datum *actor = actor_get(actor_index);
	clump_datum *clump;

	if (actor->meta.type == _actor_grunt)
	{
		if (actor->meta.clump_index != NONE)
		{
			clump = clump_get(actor->meta.clump_index);

			clump_actor_iterator iterator;
			long nearest_actor_index = NONE;
			real nearest_distance = REAL_MAX;
			actor_datum *other_actor;

			clump_actor_iterator_new(&iterator, clump);
			while ((other_actor = clump_actor_iterator_next(&iterator)) != NULL)
			{
				if (other_actor != actor && other_actor->meta.type == _actor_elite)
				{
					real distance = distance3d(&actor->input.position.body_position, &other_actor->input.position.body_position);

					if (distance < 1.0f && distance < nearest_distance)
					{
						nearest_distance = distance;
						nearest_actor_index = iterator.index;
					}
				}
			}

			if (nearest_actor_index != NONE)
			{
				jindex = joint_new(actor_index, data);
				if (jindex != NONE)
				{
					joint_state_datum *jdata = joint_state_get(jindex);

					jdata->scared_by_leader.scared_actor_index = actor_index;
					jdata->scared_by_leader.leader_actor_index = nearest_actor_index;

					if (VALID_INDEX(_scared_by_leader_check_timer, k_clump_behavior_check_timer_count))
					{
						clump->behavior_check_timer[_scared_by_leader_check_timer] = game_time_get();
					}
				}
			}
		}
	}
	else if (actor->meta.type == _actor_elite)
	{
		joint_invitation_iterator iterator;
		invitation_data *invitation;

		joint_invitation_iterator_new(actor_index, _scared_by_leader_behavior, &iterator);
		while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
		{
			joint_state_datum *jdata = joint_state_get(invitation->jindex);

			match_assert(THIS_FILE, 183, jdata->scared_by_leader.leader_actor_index == actor_index);

			if (joint_accept(actor_index, iterator.invitation_index, data))
			{
				jindex = invitation->jindex;
				break;
			}
		}
	}

	return jindex;
}

void behavior_scared_by_leader_deactivate(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);

		if (VALID_INDEX(_scared_by_leader_check_timer, k_clump_behavior_check_timer_count))
		{
			clump->behavior_check_timer[_scared_by_leader_check_timer] = game_time_get();
		}
	}
}

bool behavior_scared_by_leader_perform(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);

	if (jdata->scared_by_leader.scared_actor_index == NONE || jdata->scared_by_leader.leader_actor_index == NONE)
	{
		result = false;
	}
	else
	{
		if (data->joint.initiator)
		{
			match_assert(THIS_FILE, 231, actor->meta.type == _actor_grunt);

			if (actor->meta.timeslice)
			{
				actor_datum *leader = actor_get(jdata->scared_by_leader.leader_actor_index);

				actor_find_pathfinding_location(jdata->scared_by_leader.leader_actor_index);
				result = actor_move_to_point(
					actor_index,
					&leader->input.position.body_position,
					leader->input.pathfinding_sector_index,
					NONE,
					false);
			}
		}
		else
		{
			match_assert(THIS_FILE, 243, actor->meta.type == _actor_elite);

			actor_move_halt(actor_index);
		}
	}

	return result;
}

void behavior_scared_by_leader_update(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
}

void behavior_scared_by_leader_control(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	long other_actor_index = data->joint.initiator ? jdata->scared_by_leader.leader_actor_index : jdata->scared_by_leader.scared_actor_index;
	actor_datum *other_actor = actor_get(other_actor_index);
	real_vector3d other_actor_vector;

	vector_from_points3d(&actor->input.position.head_position, &other_actor->input.position.head_position, &other_actor_vector);
	normalize3d(&other_actor_vector);
	actor->orders.look.aim_type = _aim_type_facing;
	actor->orders.look.aim_direction.type = _direction_specification_vector;
	actor->orders.look.aim_direction.vector = other_actor_vector;
}

short behavior_scared_by_leader_select_actors(long actor_index, long jindex, behavior_state *data, ai_information_data *information)
{
	joint_state_datum *jdata = joint_state_get(jindex);
	short actor_count = 0;

	if (invite_actor(actor_index, jdata->scared_by_leader.leader_actor_index, jindex, _desire_important, 1.0f))
	{
		actor_count++;
	}

	return actor_count;
}
