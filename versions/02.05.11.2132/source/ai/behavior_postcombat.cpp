/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actors.h"
#include "ai/ai_communication.h"
#include "ai/ai_information.h"
#include "ai/behavior.h"
#include "ai/behavior_postcombat.h"
#include "ai/clump.h"
#include "ai/props.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_postcombat.cpp"

enum
{
	k_postcombat_ticks = 4 * TICKS_PER_SECOND
};

/* ---------- prototypes */

static bool action_guard_speak_post_combat(long actor_index, guard_state_data *state_data);

/* ---------- globals */

long shoot_corpse_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long check_friend_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);

child_entry behavior_postcombat_children[] =
{
	{ _check_friend_behavior, false, NONE, NONE },
	{ _shoot_corpse_behavior, false, NONE, NONE }
};

long postcombat_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_alert) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);

Primitive_behavior shoot_corpse_behavior(_shoot_corpse_behavior, shoot_corpse_condition_flags, behavior_shoot_corpse_get_desire, post_combat_behavior_next, behavior_shoot_corpse_activate, NULL, NONE, postcombat_behavior_perform, postcombat_behavior_update, behavior_shoot_corpse_control);
Primitive_behavior check_friend_behavior(_check_friend_behavior, check_friend_condition_flags, behavior_check_friend_get_desire, post_combat_behavior_next, behavior_check_friend_activate, NULL, NONE, postcombat_behavior_perform, postcombat_behavior_update, behavior_check_friend_control);
Mutex_group postcombat_behavior(_postcombat_behavior, postcombat_condition_flags, behavior_postcombat_get_desire, behavior_postcombat_next, behavior_postcombat_activate, NULL, NONE, behavior_postcombat_decide, NUMBEROF(behavior_postcombat_children), behavior_postcombat_children);

/* ---------- code */

short post_combat_behavior_next(long actor_index, behavior_state *state, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	guard_state_data *data = &state->guard;
	if (data->wait_ticks <= 0)
	{
		result = k_behavior_return_none;
	}
	return result;
}

bool postcombat_behavior_perform(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	guard_state_data *data = &state->guard;
	bool result = true;

	if (actor->meta.timeslice && !data->path_begun)
	{
		if (data->guard_point.sector_index != NONE)
		{
			result = actor_move_to_point(actor_index, &data->guard_point.position, data->guard_point.sector_index, NONE, false);
		}
		else
		{
			result = false;
		}
		if (result)
		{
			data->path_begun = true;
		}
	}
	return result;
}

void postcombat_behavior_update(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	guard_state_data *data = &state->guard;
	if (!actor->meta.dormant && actor->control.path.at_destination && data->path_begun && data->wait_ticks > 0)
	{
		data->wait_ticks -= 1;
		if (data->wait_ticks == 0 && data->post_combat)
		{
			action_guard_speak_post_combat(actor_index, data);
			data->post_combat = false;
		}
	}
}

static bool action_guard_speak_post_combat(long actor_index, guard_state_data *state_data)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	match_assert(THIS_FILE, 0x24, state_data->post_combat);

	if (!state_data->post_combat_vocalized)
	{
		short communication_type = NONE;

		if (communication_type != NONE)
		{
			long cause_unit_index = NONE;
			short hostility = NONE;

			if (state_data->guard_look_prop_index != NONE)
			{
				prop_ref_datum *pref = PROP_REF_TRY_AND_GET(state_data->guard_look_prop_index);

				if (pref != NULL)
				{
					cause_unit_index = pref->object_index;
					if (prop_get(pref->prop_index)->enemy)
					{
						hostility = game_team_is_ally(actor->meta.team_index, prop_get(pref->prop_index)->team_index) ? _comm_hostility_traitor : _comm_hostility_enemy;
					}
					else
					{
						hostility = _comm_hostility_friend;
					}
				}
			}

			ai_communication_event(communication_type, actor->meta.unit_index, cause_unit_index, hostility, NONE, NULL);
			result = true;
		}

		state_data->post_combat_vocalized = true;
	}

	return result;
}

short behavior_shoot_corpse_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (!actor->meta.swarm && actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->type == _prop_type_enemy_body)
		{
			result = _desire_important;
		}
	}
	return result;
}

bool behavior_shoot_corpse_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	guard_state_data *state_data = &data->guard;

	match_assert(THIS_FILE, 0xfc, state_data);
	csmemset(state_data, 0, sizeof(guard_state_data));
	state_data->wait_ticks = k_postcombat_ticks;
	state_data->guard_look_prop_index = actor->target.target_prop_index;
	state_data->look_ticks = k_postcombat_ticks;
	state_data->guard_look_until_reached_point = true;
	state_data->guard_point.radius = 1.5f;
	prop_find_pathfinding_location(actor->target.target_prop_index);
	prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
	prop_state *state = prop_state_get(pref);
	state_data->guard_location_type = _actor_guard_location_point;
	state_data->guard_point.position = state->pathfinding_point;
	state_data->guard_point.sector_index = state->pathfinding_sector_index;
	state_data->post_combat = true;
	state_data->path_begun = false;
	return true;
}

void behavior_shoot_corpse_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	guard_state_data *data = &state->guard;
	actor->orders.move.stationary_crouch = false;
	actor->orders.move.moving_crouch = false;
	actor->orders.move.panicked = false;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = false;
	if (actor->target.target_prop_index != data->guard_look_prop_index)
	{
		prop_ref_datum *pref = PROP_REF_TRY_AND_GET(data->guard_look_prop_index);
		if (pref != NULL)
		{
			actor_perception_set_target(actor_index, data->guard_look_prop_index);
		}
	}
	real dist_sq = distance_squared3d(&actor->input.position.body_position, &data->guard_point.position);
	if (dist_sq < SQR(data->guard_point.radius))
	{
		actor_move_halt(actor_index);
	}
	bool at_position = dist_sq < 2.25;
	if (at_position)
	{
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
	else
	{
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_prop;
		actor->orders.look.aim_direction.prop_index = data->guard_look_prop_index;
		actor->orders.combat.shoot_at_target = false;
	}
}

short behavior_check_friend_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_prop_ref_iterator iterator;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	prop_ref_datum *pref;
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		if (pref->type == _prop_type_friend_body && pref->distance < 2.0)
		{
			return _desire_important;
		}
	}
	return result;
}

void behavior_check_friend_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	guard_state_data *state_data = &state->guard;
	actor->orders.move.panicked = false;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = false;
	real dist_sq = distance_squared3d(&actor->input.position.body_position, &state_data->guard_point.position);
	if (dist_sq < SQR(state_data->guard_point.radius))
	{
		actor_move_halt(actor_index);
	}
	if (dist_sq < 9.0f)
	{
		prop_ref_datum *dead_prop = PROP_REF_TRY_AND_GET(state_data->guard_look_prop_index);
		if (dead_prop != NULL)
		{
			actor_stimulus_suspicion(actor_index, _actor_combat_status_active, 20 * TICKS_PER_SECOND);
			ai_information_data information = { _ai_information_combat_stimulus, NONE };
			ai_communication_event(_ai_communication_found_dead_friend, actor->meta.unit_index, dead_prop->object_index, NONE, NONE, &information);
		}
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_prop;
		actor->orders.look.aim_direction.prop_index = state_data->guard_look_prop_index;
		actor->orders.combat.shoot_at_target = false;
		actor->orders.move.stationary_crouch = true;
		actor->orders.move.moving_crouch = false;
	}
	else
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_prop;
		actor->orders.look.aim_direction.prop_index = state_data->guard_look_prop_index;
		actor->orders.combat.shoot_at_target = false;
	}
}

bool behavior_check_friend_activate(long actor_index, behavior_state *data)
{
	guard_state_data *state_data = &data->guard;
	actor_prop_ref_iterator iterator;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	long chosen_prop_index = NONE;
	prop_ref_datum *pref;
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		if (pref->type == _prop_type_friend_body && pref->distance < 2.0)
		{
			chosen_prop_index = iterator.index;
			break;
		}
	}
	if (chosen_prop_index == NONE)
	{
		return false;
	}
	match_assert(THIS_FILE, 0x209, state_data);
	csmemset(state_data, 0, sizeof(guard_state_data));
	state_data->wait_ticks = k_postcombat_ticks;
	state_data->guard_look_prop_index = chosen_prop_index;
	state_data->look_ticks = k_postcombat_ticks;
	state_data->guard_look_until_reached_point = false;
	state_data->guard_point.radius = 1.0f;
	prop_find_pathfinding_location(chosen_prop_index);
	pref = prop_ref_get(chosen_prop_index);
	prop_state *state = prop_state_get(pref);
	state_data->guard_location_type = _actor_guard_location_point;
	state_data->guard_point.position = state->pathfinding_point;
	state_data->guard_point.sector_index = state->pathfinding_sector_index;
	state_data->post_combat = true;
	state_data->path_begun = false;
	return true;
}

short behavior_postcombat_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_continue;
}

bool behavior_postcombat_activate(long actor_index, behavior_state *data)
{
	return true;
}

short behavior_postcombat_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		if (clump->behavior_state == _clump_state_postcombat)
		{
			result = _desire_important;
		}
	}
	return result;
}

short behavior_postcombat_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	actor_datum *actor = actor_get(actor_index);
	behavior_state *data = &actor->state.behavior_states[layer];
	long behavior_index = data->behavior_index;
	short result = k_behavior_return_none;
	bool need_new_child = true;
	Behavior *current_child = NULL;

	if (action_valid(actor->state.behavior_states[layer + 1].behavior_index))
	{
		current_child = (Behavior *)global_behavior_list[actor->state.behavior_states[layer + 1].behavior_index];
		if (behavior_allowed(current_child))
		{
			result = current_child->next(actor_index, &actor->state.behavior_states[layer + 1], new_state_data);
			if (result == k_behavior_return_continue)
			{
				need_new_child = false;
			}
			else if (result == k_behavior_return_none)
			{
				need_new_child = false;
				if (actor->meta.clump_index != NONE)
				{
					clump_datum *clump = clump_get(actor->meta.clump_index);
					if (clump->behavior_state == _clump_state_postcombat)
					{
						need_new_child = true;
					}
				}
			}
			else
			{
				match_assert(THIS_FILE, 0x284, action_valid(result));
				need_new_child = false;
			}
		}
		else
		{
			need_new_child = true;
			result = k_behavior_return_none;
		}
	}

	if (need_new_child)
	{
		short child;
		Mutex_group *group = (Mutex_group *)global_behavior_list[behavior_index];
		for (short child_index = 0; child_index < group->num_children; child_index++)
		{
			child = group->children[child_index].behavior_index;
			Behavior_header *header = global_behavior_list[child];
			if (behavior_allowed(header))
			{
				if (header->type == _behavior_type_impulse)
				{
					Behavior_impulse *impulse = (Behavior_impulse *)header;
					short impulse_result = impulse->get_impulse(actor_index, new_state_data);
					if (action_valid(impulse_result) && behavior_allowed(global_behavior_list[impulse_result]))
					{
						result = impulse_result;
						impulse->disallowed = action_selection_nonce;
						break;
					}
				}
				else
				{
					Behavior *behavior = (Behavior *)header;
					if (behavior->get_desire(actor_index) != _desire_none)
					{
						result = child;
						data->selected_child = child_index;
						break;
					}
				}
			}
		}
	}

	return result;
}
