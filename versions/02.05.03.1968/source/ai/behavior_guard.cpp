/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actors.h"
#include "ai/ai_communication.h"
#include "ai/behavior.h"
#include "ai/behavior_guard.h"
#include "ai/props.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_guard.cpp"

/* ---------- prototypes */

static bool action_guard_speak_post_combat(long actor_index, guard_state_data *state_data);

/* ---------- globals */

long guard_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;

Primitive_behavior guard_behavior(_guard_behavior, guard_condition_flags, behavior_guard_get_desire, behavior_guard_next, behavior_guard_activate, NULL, NONE, behavior_guard_perform, behavior_guard_update, behavior_guard_control);

/* ---------- code */

short behavior_guard_get_desire(long actor_index)
{
	return _desire_possible;
}

short behavior_guard_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	if (data->guard.wait_ticks == 0)
	{
		return k_behavior_return_none;
	}
	else
	{
		return k_behavior_return_continue;
	}
}

bool behavior_guard_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	guard_state_data *state_data = &data->guard;

	if (actor->meta.swarm)
	{
		state_data->guard_location_type = _actor_guard_location_current;
	}
	else if (!actor->input.vehicle_passenger)
	{
		if (!state_data->find_new_guard_position && state_data->guard_location_type == _actor_guard_location_firing_position)
		{
			if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
			{
				state_data->find_new_guard_position = !firing_position_valid(actor_index, actor->firing_positions.current_position_index);
			}
			else
			{
				state_data->find_new_guard_position = true;
			}
		}

		if (actor->meta.timeslice && state_data->find_new_guard_position)
		{
			firing_position_evaluation_context evaluation_context;
			path_state area_path_state;
			real guard_seconds;
			bool area_path_valid;
			long previous_owner;
			firing_position_ref new_firing_position_index;

			csmemset(&evaluation_context, 0, sizeof(evaluation_context));
			evaluation_context.evaluation_mode = _firing_point_evaluation_mode_guard;
			evaluation_context.allow_outside_range = true;
			new_firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, &area_path_state, &area_path_valid);
			new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, &area_path_state, area_path_valid);
			state_data->find_new_guard_position = false;
			if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
			{
				state_data->guard_location_type = _actor_guard_location_current;
			}
			else
			{
				state_data->guard_location_type = _actor_guard_location_firing_position;
				state_data->guard_firing_position_index = new_firing_position_index;
			}
			guard_seconds = _real_random_range(get_global_random_seed_address(), THIS_FILE, 0x63, 5.0f, 5.0f);
			state_data->wait_ticks = (short)(guard_seconds * TICKS_PER_SECOND);
		}
	}

	return true;
}

void behavior_guard_update(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	guard_state_data *state_data = &data->guard;

	if (!actor->meta.dormant)
	{
		switch (state_data->guard_location_type)
		{
		case _actor_guard_location_point:
		case _actor_guard_location_firing_position:
			if (actor->control.path.at_destination && state_data->wait_ticks > 0)
			{
				state_data->wait_ticks -= 1;
				if (state_data->wait_ticks == 0 && !actor->input.vehicle_passenger && !actor->meta.swarm)
				{
					if (state_data->post_combat)
					{
						action_guard_speak_post_combat(actor_index, state_data);
						state_data->post_combat = false;
						state_data->post_combat_shooting = false;
						state_data->guard_look_prop_index = NONE;
					}
					state_data->find_new_guard_position = true;
				}
			}
			break;
		case _actor_guard_location_current:
			if (state_data->wait_ticks > 0)
			{
				state_data->wait_ticks -= 1;
			}
			break;
		}
	}

	if (state_data->look_ticks > 0)
	{
		if (state_data->guard_look_until_reached_point && !actor->control.path.at_destination)
		{
			// Keep looking until we get there.
		}
		else
		{
			state_data->look_ticks -= 1;
			if (state_data->look_ticks == 0)
			{
				state_data->guard_look_prop_index = NONE;
			}
		}
	}

	if (state_data->path_begun && actor->control.path.at_destination)
	{
		bool cower_finished = false;

		if (state_data->cower_from_retreat)
		{
			state_data->cower_from_retreat = actor->emotions.unopposable_retreat_timer > 0;
			cower_finished = !state_data->cower_from_retreat;
		}
		else if (state_data->cower_ticks > 0)
		{
			state_data->cower_ticks -= 1;
			cower_finished = state_data->cower_ticks == 0;
		}

		if (cower_finished)
		{
			actor_set_dormant(actor_index, false);
			state_data->cower = false;
			state_data->cower_panicked = false;
			state_data->cower_from_retreat = false;
			state_data->cower_ticks = 0;

			if (actor->state.combat_status >= _actor_combat_status_active && actor->meta.unit_index != NONE)
			{
				ai_communication_event(_ai_communication_hiding_finished, actor->meta.unit_index, actor_target_unit_index(actor_index), NONE, NONE, NULL);
			}

			if (state_data->guard_location_type == _actor_guard_location_firing_position)
			{
				actor_discard_firing_position(actor_index, state_data->guard_firing_position_index, false);
				state_data->guard_firing_position_index = FP_REF_NONE;
			}
			actor_set_current_firing_position(actor_index, FP_REF_NONE);

			if (actor->input.vehicle_passenger)
			{
				state_data->guard_location_type = _actor_guard_location_current;
			}
			else
			{
				state_data->guard_location_type = _actor_guard_location_none;
				state_data->find_new_guard_position = true;
			}
		}
	}
}

static bool action_guard_speak_post_combat(long actor_index, guard_state_data *state_data)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	match_assert(THIS_FILE, 0x73, state_data->post_combat);

	if (!state_data->post_combat_vocalized)
	{
		short communication_type = NONE;

		if (communication_type != NONE)
		{
			long cause_unit_index = NONE;
			short hostility = NONE;

			if (state_data->guard_look_prop_index != NONE)
			{
				prop_ref_datum *pref = prop_ref_get(state_data->guard_look_prop_index);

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

			ai_communication_event(communication_type, actor->meta.unit_index, cause_unit_index, hostility, NONE, NULL);
			result = true;
		}

		state_data->post_combat_vocalized = true;
	}

	return result;
}

void behavior_guard_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	guard_state_data *state_data = &data->guard;

	actor->orders.move.moving_crouch = false;
	actor->orders.move.stationary_crouch = false;
	actor->orders.move.panicked = false;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = false;

	if (state_data->post_combat_shooting)
	{
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_target;
		actor->orders.combat.shoot_at_target = true;
		actor->orders.combat.use_manual_target_point = true;
		point_from_line3d(&state_data->guard_point.position, global_up3d, 0.05f, &actor->orders.combat.target_point);
	}
	else if (state_data->guard_look_prop_index != NONE)
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_prop;
		actor->orders.look.aim_direction.prop_index = state_data->guard_look_prop_index;
	}
	else if (actor->state.combat_status > _actor_combat_status_idle && actor->target.target_prop_index != NONE)
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
}

bool behavior_guard_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	guard_state_data *state_data = &data->guard;
	match_assert(THIS_FILE, 0x179, state_data);
	if (state_data->guard_location_type == _actor_guard_location_none)
	{
		state_data->guard_location_type = _actor_guard_location_firing_position;
	}
	state_data->guard_look_prop_index = NONE;
	state_data->guard_firing_position_index = FP_REF_NONE;
	actor->state.searching = false;
	return true;
}
