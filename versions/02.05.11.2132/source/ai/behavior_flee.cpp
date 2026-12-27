/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/behavior.h"
#include "ai/behavior_flee.h"
#include "ai/character_definitions.h"
#include "ai/path.h"
#include "ai/props.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "objects/objects.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_flee.cpp"

enum
{
	FLEE_FORCED_TICKS = 6 * TICKS_PER_SECOND,
	FLEE_STATIONARY_TICKS = 45,
	FLEE_COMMUNICATION_TICKS = 2 * TICKS_PER_SECOND,
	FLEE_WITH_FRIENDS_DISABLE_TICKS = 25 * TICKS_PER_SECOND
};

/* ---------- prototypes */

static bool action_flee_at_flee_position(long actor_index, flee_state_data *state_data);
static bool action_flee_current_position_exposed(long actor_index, flee_state_data *flee_state_data);
static void action_flee_find_flee_position(long actor_index, bool currently_fleeing, flee_state_data *flee_state_data);

/* ---------- code */

short behavior_flee_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short desire = _desire_possible;

	if (!actor->meta.swarm)
	{
		character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);
		short minimum_panic_level;

		switch (general_properties->type)
		{
		case _actor_elite:
			minimum_panic_level = _actor_panic_grenade_attached_to_us;
			break;
		case _actor_jackal:
			minimum_panic_level = _actor_panic_damage;
			break;
		case _actor_grunt:
			minimum_panic_level = _actor_panic_damage;
			break;
		case _actor_engineer:
			minimum_panic_level = _actor_panic_damage;
			break;
		case _actor_marine:
			minimum_panic_level = _actor_panic_damage;
			break;
		case _actor_crew:
			minimum_panic_level = _actor_panic_damage;
			break;
		default:
			return _desire_none;
		}

		if (actor->stimuli.panic_type >= minimum_panic_level &&
			(actor->emotions.last_flee_failed_time == NONE || actor->emotions.last_flee_failed_time + 7 < game_time_get()))
		{
			desire = _desire_important;
		}
	}

	return desire;
}

bool behavior_flee_setup(flee_state_data *flee_data, long actor_index, long flee_from_actor_index, long ticks, short panic_type)
{
	flee_data->initialized = true;
	flee_data->flee_actor_index = flee_from_actor_index;
	flee_data->forced_flee_ticks = (short)ticks;
	flee_data->panic_type = panic_type;
	flee_data->flee_prop_index = NONE;
	return true;
}

bool behavior_flee_activate(long actor_index, behavior_state *state)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);
	flee_state_data *state_data = &state->flee;

	state_data->flee_firing_position_index = FP_REF_NONE;
	if (!state_data->initialized)
	{
		short force_panic_level;

		switch (general_properties->type)
		{
		case _actor_elite:
			force_panic_level = _actor_panic_melee_attached_to_us;
			break;
		case _actor_jackal:
			force_panic_level = _actor_panic_no_cover_available;
			break;
		case _actor_grunt:
			force_panic_level = _actor_panic_surprise;
			break;
		case _actor_engineer:
			force_panic_level = _actor_panic_grenade_attached_to_us;
			break;
		case _actor_marine:
			force_panic_level = _actor_panic_never;
			break;
		case _actor_crew:
			force_panic_level = _actor_panic_grenade_attached_to_us;
			break;
		default:
			match_vassert(THIS_FILE, 146, false, "FALSE");
		}

		state_data->panic_type = actor->stimuli.panic_type;
		state_data->forced_flee_ticks = actor->stimuli.panic_type >= force_panic_level ? FLEE_FORCED_TICKS : 0;
		state_data->flee_prop_index = NONE;
		if (actor->stimuli.panic_type > _actor_panic_none && actor->stimuli.panic_prop_index != NONE)
		{
			state_data->flee_prop_index = actor->stimuli.panic_prop_index;
		}
		else if (actor->target.target_prop_index != NONE)
		{
			state_data->flee_prop_index = actor->target.target_prop_index;
		}
		else
		{
			result = false;
			goto finished;
		}

		if (state_data->flee_prop_index != NONE)
		{
			if (state_data->flee_prop_index != actor->target.target_prop_index)
			{
				match_vassert(THIS_FILE, 176, PROP_REF_TRY_AND_GET(state_data->flee_prop_index) != NULL, "prop_ref_try_and_get(state_data->flee_prop_index) != NULL");
				actor_situation_try_new_target(actor_index, state_data->flee_prop_index);
			}

			prop_ref_datum *pref = prop_ref_get(state_data->flee_prop_index);
			prop_datum *cprop = prop_get(pref->prop_index);
			state_data->flee_actor_index = cprop->actor_index;
		}

		state_data->initialized = true;
	}

	if (state_data->flee_actor_index == NONE)
	{
		result = false;
		goto finished;
	}

	state_data->flee_from_last_visible_location = false;
	state_data->allow_occluded_points = false;
	if (actor->stimuli.panic_type >= _actor_panic_grenade_attached_to_us &&
		actor->stimuli.panic_type <= _actor_panic_burning_to_death &&
		_real_random(get_global_random_seed_address(), THIS_FILE, 200) < 0.4f)
	{
		state_data->flee_stationary_ticks = FLEE_STATIONARY_TICKS;
	}
	actor->stimuli.panic_type = _actor_panic_none;

finished:
	return result;
}

void behavior_flee_deactivate(long actor_index, behavior_state *data)
{
}

bool behavior_flee_blind_panic(short panic_type)
{
	return panic_type >= _actor_panic_grenade_attached_to_us && panic_type <= _actor_panic_burning_to_death;
}

bool behavior_flee_perform(long actor_index, behavior_state *state)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	flee_state_data *state_data = &state->flee;

	if (state_data->flee_actor_index != NONE && !actor_try_and_get(state_data->flee_actor_index))
	{
		result = false;
	}
	else
	{
		if (!actor->meta.swarm)
		{
			if (behavior_flee_blind_panic(state_data->panic_type))
			{
				state_data->forced_flee_ticks = FLEE_FORCED_TICKS;
			}

			if (state_data->flee_stationary_ticks > 0)
			{
				state_data->flee_firing_position_index = FP_REF_NONE;
			}
			else if (fp_ref_equals(state_data->flee_firing_position_index, FP_REF_NONE))
			{
				state_data->find_new_flee_position = true;
			}
			else if (fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
			{
				state_data->flee_firing_position_index = FP_REF_NONE;
				state_data->find_new_flee_position = true;
			}
			else if (action_flee_at_flee_position(actor_index, state_data))
			{
				match_assert(THIS_FILE, 269, !fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE));

				if (state_data->forced_flee_ticks)
				{
					state_data->find_new_flee_position = true;
				}
				else
				{
					state_data->flee_firing_position_index = actor->firing_positions.current_position_index;
					state_data->flee_firing_position_found_randomly = actor->firing_positions.current_position_found_outside_range;
					state_data->done_fleeing = true;
					state_data->find_new_flee_position = false;
				}
			}

			switch (state_data->panic_type)
			{
			case _actor_panic_grenade_attached_to_us:
			case _actor_panic_delayed_projectile_attached_to_us:
				if (actor->input.attached_projectile_index == NONE)
				{
					state_data->done_fleeing = true;
				}
				break;
			case _actor_panic_melee_attached_to_us:
				if (!actor->input.attached_melee_attackers)
				{
					state_data->done_fleeing = true;
				}
				break;
			case _actor_panic_burning_to_death:
				if (!actor->input.burning_to_death)
				{
					state_data->done_fleeing = true;
				}
				break;
			}

			if (actor->meta.timeslice && !state_data->done_fleeing)
			{
				if (!fp_ref_equals(state_data->flee_firing_position_index, FP_REF_NONE) && !state_data->forced_flee_ticks)
				{
					bool exposed = action_flee_current_position_exposed(actor_index, state_data);

					if (exposed)
					{
						state_data->flee_firing_position_index = FP_REF_NONE;
						state_data->find_new_flee_position = true;
					}
				}

				if (actor->input.vehicle_passenger)
				{
					state_data->find_new_flee_position = false;
					state_data->unable_to_flee = true;
					actor->emotions.last_flee_failed_time = game_time_get();
				}
				else if (state_data->find_new_flee_position)
				{
					action_flee_find_flee_position(actor_index, true, state_data);
					if (fp_ref_equals(state_data->flee_firing_position_index, FP_REF_NONE))
					{
						state_data->unable_to_flee = true;
						actor->emotions.last_flee_failed_time = game_time_get();
					}
				}
			}
		}

		if (behavior_flee_blind_panic(state_data->panic_type) &&
			actor->meta.unit_index != NONE &&
			!unit_is_speaking(actor->meta.unit_index))
		{
			state_data->communicated_flee = false;
		}

		if (state_data->panic_type > _actor_panic_none &&
			!fp_ref_equals(state_data->flee_firing_position_index, FP_REF_NONE) &&
			!state_data->unable_to_flee &&
			actor->meta.unit_index != NONE)
		{
			long current_time = game_time_get();

			if (!state_data->communicated_flee || state_data->last_communication_time + FLEE_COMMUNICATION_TICKS >= current_time)
			{
				if (state_data->panic_type == _actor_panic_burning_to_death || state_data->panic_type == _actor_panic_melee_attached_to_us)
				{
					unit_scream(actor->meta.unit_index, _unit_scream_burning_to_death);
				}
				else if (state_data->panic_type == _actor_panic_grenade_attached_to_us || state_data->panic_type == _actor_panic_delayed_projectile_attached_to_us)
				{
					unit_scream(actor->meta.unit_index, _unit_scream_grenade_attached_to_us);
				}
				else
				{
					long flee_unit_index = NONE;

					if (state_data->flee_actor_index != NONE)
					{
						actor_datum *flee_actor = actor_get(state_data->flee_actor_index);
						flee_unit_index = flee_actor->meta.unit_index;
					}

					if (!state_data->communicated_flee)
					{
						short communication_type = state_data->panic_type == _actor_panic_friend_leader_type_killed ? _ai_communication_flee_leader_died : _ai_communication_flee;
						ai_information_data information_data = { _ai_information_flee, NONE };

						ai_communication_event(communication_type, actor->meta.unit_index, flee_unit_index, NONE, NONE, &information_data);
						state_data->communicated_flee = true;
					}
					else
					{
						ai_communication_event(_ai_communication_flee_idle, actor->meta.unit_index, flee_unit_index, NONE, NONE, NULL);
					}
				}

				state_data->last_communication_time = current_time;
			}
		}

		if (!actor->meta.swarm)
		{
			match_assert(THIS_FILE, 430, (!actor->meta.timeslice && state_data->find_new_flee_position) || (state_data->flee_stationary_ticks > 0) || !fp_ref_equals(state_data->flee_firing_position_index, FP_REF_NONE) || state_data->unable_to_flee || state_data->done_fleeing);
		}
	}

	return result && !state_data->unable_to_flee;
}

void behavior_flee_update(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	flee_state_data *state_data = &state->flee;

	state_data->flee_ticks++;
	if (state_data->forced_flee_ticks > 0)
	{
		state_data->forced_flee_ticks -= 1;
	}

	if (state_data->flee_stationary_ticks > 0)
	{
		state_data->flee_stationary_ticks -= 1;
		if (state_data->flee_stationary_ticks == 0 &&
			actor->meta.unit_index != NONE &&
			behavior_flee_blind_panic(state_data->panic_type))
		{
			unit_start_running_blindly(actor->meta.unit_index);
		}
	}

	if (state_data->panic_type > _actor_panic_none)
	{
		actor->emotions.flee_with_friends_disable_time = game_time_get() + FLEE_WITH_FRIENDS_DISABLE_TICKS;
	}
}

void behavior_flee_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	flee_state_data *state_data = &state->flee;

	if (state_data->panic_type > _actor_panic_none)
	{
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_movement;
		actor->orders.combat.abort_burst = true;
	}
	else
	{
		bool target_visible = false;

		if (actor->target.target_prop_index != NONE)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			prop_view *view = prop_view_get(pref);

			match_assert(THIS_FILE, 506, view);
			if (view->visibility > _actor_perception_none)
			{
				target_visible = true;
			}
		}

		if (target_visible)
		{
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_target;
			actor->orders.combat.shoot_at_target = true;
		}
		else if (state_data->flee_prop_index != NONE)
		{
			actor->orders.look.aim_type = _aim_type_default;
			actor->orders.look.aim_direction.type = _direction_specification_prop;
			actor->orders.look.aim_direction.prop_index = state_data->flee_prop_index;
		}
		else if (state_data->flee_actor_index != NONE)
		{
			actor_datum *flee_actor = actor_get(state_data->flee_actor_index);

			actor->orders.look.aim_type = _aim_type_default;
			actor->orders.look.aim_direction.type = _direction_specification_object;
			actor->orders.look.aim_direction.object_index = flee_actor->meta.unit_index;
		}
	}

	actor->orders.move.panicked = state_data->panic_type > _actor_panic_none;
	actor->orders.move.flaming = behavior_flee_blind_panic(state_data->panic_type);
	actor->orders.move.stationary_crouch = true;
	actor->orders.move.moving_crouch = false;
	actor->orders.move.dive_into_cover = true;
	actor->orders.move.emerge_from_cover = false;

	if (fp_ref_equals(state_data->flee_firing_position_index, FP_REF_NONE))
	{
		actor_move_halt(actor_index);
	}
	else if (actor->meta.timeslice)
	{
		bool moving = actor_move_to_firing_position(actor_index, state_data->flee_firing_position_index, NULL, false);

		if (moving)
		{
			actor_set_current_firing_position(actor_index, state_data->flee_firing_position_index);
			actor->firing_positions.current_position_found_outside_range = state_data->flee_firing_position_found_randomly;
		}
		else
		{
			if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
			{
				actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
				actor_move_halt(actor_index);
				actor_set_current_firing_position(actor_index, FP_REF_NONE);
			}
			state_data->flee_firing_position_index = FP_REF_NONE;
			state_data->find_new_flee_position = true;
		}
	}
}

short behavior_flee_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result;

	if (data->flee.unable_to_flee || data->flee.done_fleeing)
	{
		result = k_behavior_return_none;
	}
	else
	{
		result = k_behavior_return_continue;
	}

	return result;
}

/* ---------- private code */

static bool action_flee_at_flee_position(long actor_index, flee_state_data *state_data)
{
	actor_datum *actor = actor_get(actor_index);
	bool at_position = false;

	match_assert(THIS_FILE, 624, !actor->meta.swarm);

	if (actor_firing_points_available(actor) && !fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
	{
		firing_position_definition *firing_position = firing_position_ref_get_definition(actor->firing_positions.current_position_index);

		if (actor_path_at_destination(actor_index) &&
			actor->control.path.destination_orders.destination_type == _destination_firing_position &&
			fp_ref_equals(actor->control.path.destination_orders.firing_position.firing_position_index, actor->firing_positions.current_position_index))
		{
			at_position = true;
		}
		else
		{
			real tolerance = actor_destination_tolerance(actor_index);

			if (distance_squared3d(&actor->input.position.body_position, &firing_position->position) < tolerance * tolerance)
			{
				bool exposed = false;

				if (state_data->flee_prop_index != NONE)
				{
					prop_view *view = prop_view_get(state_data->flee_prop_index);

					if (view)
					{
						exposed = view->line_of_sight == _ai_line_of_sight_clear || view->line_of_sight == _ai_line_of_sight_occluded;
					}
				}

				at_position = !exposed;
			}
		}
	}

	return at_position;
}

static bool action_flee_current_position_exposed(long actor_index, flee_state_data *flee_state_data)
{
	actor_datum *actor = actor_get(actor_index);
	bool exposed = false;

	match_assert(THIS_FILE, 674, !actor->meta.swarm);

	if (flee_state_data->flee_prop_index != NONE &&
		actor_firing_points_available(actor) &&
		!fp_ref_equals(flee_state_data->flee_firing_position_index, FP_REF_NONE))
	{
		firing_position_definition *firing_position = firing_position_ref_get_definition(flee_state_data->flee_firing_position_index);
		prop_ref_datum *pref = prop_ref_get(flee_state_data->flee_prop_index);
		prop_state *state = prop_state_get(pref);
		real_point3d actor_head_position_at_firing_position;
		short line_of_sight;

		unit_estimate_position(
			actor->meta.unit_index,
			_unit_estimate_head_crouching,
			&firing_position->position,
			NULL,
			NULL,
			&actor_head_position_at_firing_position);
		line_of_sight = ai_test_line_of_sight(
			&actor_head_position_at_firing_position,
			firing_position->cluster_index,
			&state->head_position,
			state->body_location.cluster_index,
			_ai_line_of_sight_expand_source,
			false,
			state->vehicle_index,
			actor->input.vehicle_index != NONE,
			false);

		if (prop_acknowledged(pref))
		{
			exposed = line_of_sight == _ai_line_of_sight_clear;
		}

		if (line_of_sight == _ai_line_of_sight_clear || line_of_sight == _ai_line_of_sight_to_cover)
		{
			flee_state_data->has_approach_point = true;
			flee_state_data->approach_point = state->body_position;
		}
	}

	return exposed;
}

static void action_flee_find_flee_position(long actor_index, bool currently_fleeing, flee_state_data *flee_state_data)
{
	actor_datum *actor = actor_get(actor_index);
	firing_position_evaluation_context evaluation_context;
	firing_position new_firing_position;
	long previous_owner;
	bool path_state_valid;
	path_state path_state;

	match_assert(THIS_FILE, 722, !actor->meta.swarm);

	csmemset(&evaluation_context, 0, sizeof(evaluation_context));
	if (flee_state_data->flee_prop_index != NONE)
	{
		evaluation_context.use_last_visible_target_position = flee_state_data->flee_from_last_visible_location;
	}
	else
	{
		match_assert(THIS_FILE, 732, flee_state_data->flee_actor_index);

		actor_datum *flee_actor = actor_get(flee_state_data->flee_actor_index);
		object_datum *object = object_get(flee_actor->meta.unit_index);

		actor_find_pathfinding_location(flee_state_data->flee_actor_index);
		evaluation_context.specific_target_enable = true;
		evaluation_context.specific_target_point = flee_actor->input.position.head_position;
		evaluation_context.specific_target_sector_index = flee_actor->input.pathfinding_sector_index;
		evaluation_context.specific_target_cluster_index = object->object.location.cluster_index;
		evaluation_context.use_last_visible_target_position = false;
	}

	if (flee_state_data->panic_type > _actor_panic_none)
	{
		evaluation_context.evaluation_mode = _firing_point_evaluation_mode_panic;
		if (flee_state_data->forced_flee_ticks > 0)
		{
			evaluation_context.allow_rejected_positions = true;
			evaluation_context.allow_outside_range = true;
		}
		evaluation_context.attractor_enable = true;
		evaluation_context.attractor_weight = 10.0f;
		evaluation_context.attractor_radius = 6.0f;
	}
	else
	{
		evaluation_context.evaluation_mode = _firing_point_evaluation_mode_cover;
		evaluation_context.evaluation_data.cover.allow_occluded_points = flee_state_data->allow_occluded_points;
		evaluation_context.maximum_search_range = 6.0f;
	}

	flee_state_data->flee_firing_position_index = actor_select_firing_position(
		actor_index,
		&evaluation_context,
		&new_firing_position,
		&previous_owner,
		&path_state,
		&path_state_valid);
	flee_state_data->flee_firing_position_index = actor_change_firing_position(
		actor_index,
		flee_state_data->flee_firing_position_index,
		previous_owner,
		&path_state,
		path_state_valid);
	flee_state_data->flee_firing_position_found_randomly = !fp_ref_equals(flee_state_data->flee_firing_position_index, FP_REF_NONE) && !path_state_valid;

	flee_state_data->has_approach_point = false;
	if (!fp_ref_equals(flee_state_data->flee_firing_position_index, FP_REF_NONE) && flee_state_data->flee_prop_index != NONE)
	{
		character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
		prop_ref_datum *target_pref = prop_ref_get(flee_state_data->flee_prop_index);
		prop_state *target_state = prop_state_get(target_pref);
		path_input input;
		::path_state state;
		bool dummy_straight_line;

		if (prop_acknowledged(target_pref))
		{
			prop_find_pathfinding_location(flee_state_data->flee_prop_index);
		}

		path_input_new(
			&input,
			movement_properties->pathfinding_radius,
			false,
			(target_state->vehicle_index == NONE) ? target_pref->object_index : target_state->vehicle_index);
		path_input_set_start(&input, &target_state->pathfinding_point, target_state->pathfinding_sector_index);
		path_input_set_target_object(&input, actor->meta.unit_index);
		path_state_new(&input, &state, NULL);
		path_state_destination(
			&state,
			&new_firing_position.definition->position,
			new_firing_position.definition->sector_index,
			0.0f);

		if (path_state_find(&state))
		{
			flee_state_data->has_approach_point = path_state_approach_point(
				&state,
				&new_firing_position.definition->position,
				new_firing_position.definition->sector_index,
				&dummy_straight_line,
				&flee_state_data->approach_point);
		}
	}

	flee_state_data->find_new_flee_position = false;
}

/* ---------- globals */

long flee_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);

Primitive_behavior flee_behavior(
	_flee_behavior,
	flee_condition_flags,
	behavior_flee_get_desire,
	behavior_flee_next,
	behavior_flee_activate,
	behavior_flee_deactivate,
	NONE,
	behavior_flee_perform,
	behavior_flee_update,
	behavior_flee_control);
