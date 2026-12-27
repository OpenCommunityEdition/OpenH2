/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/ai_communication.h"
#include "ai/behavior.h"
#include "ai/behavior_charge.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/props.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "items/projectiles.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_charge.cpp"

/* the character definitions have no charge properties yet */
#define MELEE_ATTACK_RANGE 1.5f
#define MELEE_ATTACK_DELAY 4.0f
#define MELEE_ATTACK_CHARGE_TIMER 2.5f
#define MELEE_ABORT_RANGE 2.5f
#define MELEE_POINT_BLANK_RANGE 0.8f
#define MELEE_LEAP_RANGE_LOWER_BOUND 0.0f
#define MELEE_LEAP_RANGE_UPPER_BOUND 0.0f
#define MELEE_LEAP_CHANCE 0.0f
#define MELEE_LEAP_VELOCITY 0.1f
#define MELEE_LEAP_MINIMUM_RANGE 4.0f
#define MELEE_SUICIDE_SENSING_DISTANCE 0.0f
#define CHARGE_DELAY_TICKS 30

/* ---------- prototypes */

static bool action_charge_valid_melee_destination(long actor_index, real_point3d *melee_target_point);

/* ---------- globals */

long melee_charge_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_certain, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long leaping_melee_charge_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_certain, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long vehicle_charge_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_certain, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver);

child_entry behavior_charge_children[] =
{
	{ _melee_leaping_charge_behavior, false, NONE, NONE },
	{ _melee_charge_behavior, false, NONE, NONE },
	{ _vehicle_charge_behavior, false, NONE, NONE }
};

long charge_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_certain, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);

Primitive_behavior melee_charge_behavior(_melee_charge_behavior, melee_charge_condition_flags, behavior_melee_charge_get_desire, charge_children_next, behavior_melee_charge_activate, NULL, NONE, behavior_melee_charge_perform, NULL, behavior_melee_charge_control);
Primitive_behavior melee_leaping_charge_behavior(_melee_leaping_charge_behavior, leaping_melee_charge_condition_flags, behavior_melee_leaping_charge_get_desire, charge_children_next, behavior_melee_leaping_charge_activate, NULL, NONE, behavior_melee_leaping_charge_perform, behavior_melee_leaping_charge_update, behavior_melee_leaping_charge_control);
Primitive_behavior vehicle_charge_behavior(_vehicle_charge_behavior, vehicle_charge_condition_flags, behavior_vehicle_charge_get_desire, charge_children_next, behavior_vehicle_charge_activate, NULL, NONE, behavior_vehicle_charge_perform, NULL, behavior_vehicle_charge_control);
Mutex_group charge_behavior(_charge_behavior, charge_condition_flags, behavior_charge_get_desire, behavior_charge_next, behavior_charge_activate, behavior_charge_deactivate, NONE, behavior_charge_decide, NUMBEROF(behavior_charge_children), behavior_charge_children);

/* ---------- code */

short berserk_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_berserk(actor_index, true);
	return _melee_charge_behavior;
}

short charge_children_next(long actor_index, behavior_state *state, behavior_state *new_state_data)
{
	if (action_valid(state->charge.next_charge))
	{
		return state->charge.next_charge;
	}
	else if (global_behavior_list[state->behavior_index]->disallowed == action_selection_nonce)
	{
		return k_behavior_return_none;
	}
	else
	{
		return k_behavior_return_continue;
	}
}

static bool action_charge_valid_melee_destination(long actor_index, real_point3d *melee_target_point)
{
	actor_datum *actor = actor_get(actor_index);
	bool valid = true;
	real_point3d estimated_position;

	if (actor->control.path.at_destination)
	{
		estimated_position = actor->input.position.head_position;
	}
	else if (actor->control.path.path.valid)
	{
		unit_estimate_position(actor->meta.unit_index, _unit_estimate_head_standing, &actor->control.path.path.endpoint.point, NULL, NULL, &estimated_position);
	}
	else
	{
		valid = false;
	}

	if (valid)
	{
		unsigned long collision_flags =
			FLAG(_collision_test_front_facing_surfaces_bit) |
			FLAG(_collision_test_back_facing_surfaces_bit) |
			FLAG(_collision_test_ignore_breakable_surfaces_bit) |
			FLAG(_collision_test_structure_bit);
		collision_result collision;

		collision_log_begin_user(THIS_FILE, 91, _collision_user_ai_melee);
		if (!collision_test_line(collision_flags, &estimated_position, melee_target_point, NONE, &collision))
		{
			valid = true;
		}
		collision_log_end_user(THIS_FILE, 99);
	}

	return valid;
}

void charge_movement_helper(long actor_index, real minimum_range, real target_range, bool *moving, bool *unreachable)
{
	actor_datum *actor = actor_get(actor_index);
	if (!actor->meta.swarm && actor->meta.timeslice)
	{
		*unreachable = false;
		if (*moving)
		{
			real accept_distance = MAX(minimum_range, target_range);
			bool success = actor_move_to_prop(actor_index, actor->target.target_prop_index, accept_distance, true);
			if (!success)
			{
				*unreachable = true;
				*moving = false;
				actor_move_halt(actor_index);
			}
		}
	}
}

void charge_mark_unreachable_helper(long actor_index, real range, bool failed)
{
	actor_datum *actor = actor_get(actor_index);
	if (!actor->meta.swarm && actor->meta.timeslice && target_get_prop_class(actor) >= _prop_class_visible_enemy)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		bool unreachable = false;
		bool out_of_range = false;

		if (pref->distance > range)
		{
			out_of_range = true;
		}

		if (out_of_range)
		{
			if (failed || !actor_path_has_path(actor_index) || actor->control.path.path.endpoint.target_radius > range)
			{
				unreachable = true;
			}
		}

		actor_perception_unreachable(actor_index, actor->target.target_prop_index, unreachable);
	}
}

short behavior_melee_charge_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short desire = _desire_none;
	prop_ref_datum *target_prop = NULL;
	real target_range = REAL_MAX;

	if (actor->meta.swarm)
	{
		return desire;
	}

	if (actor->target.target_prop_index == NONE)
	{
		return desire;
	}

	unit_datum *unit = unit_get(actor->meta.unit_index);
	if (TEST_FLAG(unit->object.damage_flags, _object_melee_attack_inhibited_bit))
	{
		return desire;
	}

	target_prop = prop_ref_get(actor->target.target_prop_index);
	target_range = target_prop->distance;

	if ((!actor_has_ranged_weapon(actor_index) || !prop_get(target_prop->prop_index)->swarm) && !actor->meta.swarm)
	{
		long time = game_time_get();
		real attack_delay = MELEE_ATTACK_DELAY;
		attack_delay = game_difficulty_get_value(_game_difficulty_melee_delay_bonus) + game_difficulty_get_value(_game_difficulty_melee_delay_scale) * attack_delay;
		real attack_range = MELEE_ATTACK_RANGE;

		if (target_range > attack_range ||
			(actor->emotions.last_melee_check_time != NONE && actor->emotions.last_melee_check_time + attack_delay * TICKS_PER_SECOND >= time))
		{
			// We are too far away, or attacked a moment ago.
		}
		else
		{
			desire = _desire_very_important;
		}
	}

	return desire;
}

bool behavior_melee_charge_perform(long actor_index, behavior_state *data)
{
	bool result;
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.swarm || actor->target.target_prop_index == NONE)
	{
		error(_error_silent, "ERROR: Can't be performing a melee as a swarm!");
		return false;
	}

	if (data->charge.finished_melee_attack || data->charge.aborted_melee_attack || data->charge.unable_to_advance)
	{
		result = false;
	}
	else
	{
		prop_ref_datum *target_prop = NULL;
		charge_state_data *charge_data = &data->charge;

		if (actor->target.target_prop_index != NONE)
		{
			target_prop = prop_ref_get(actor->target.target_prop_index);
			prop_state *state = prop_state_get(target_prop);
			prop_view *view = prop_view_get(target_prop);
			match_assert(THIS_FILE, 293, view);

			if (actor->input.attached_projectile_index != NONE)
			{
				charge_data->advancing = true;
			}

			real abort_melee_range = REAL_MAX;
			bool can_change_action = true;
			bool going_berserk = false;

			if (actor->emotions.berserk)
			{
				going_berserk = true;
			}

			if (!actor_has_ranged_weapon(actor_index))
			{
				going_berserk = true;
			}

			match_assert(THIS_FILE, 312, !actor->meta.swarm);

			if (charge_data->launched_melee_attack)
			{
				can_change_action = false;
			}
			else if (actor->emotions.berserk || !actor_has_ranged_weapon(actor_index))
			{
				abort_melee_range = MELEE_ABORT_RANGE;
			}

			if (can_change_action && target_prop->distance > abort_melee_range)
			{
				charge_data->aborted_melee_attack = true;
			}
			else
			{
				actor->emotions.last_melee_check_time = game_time_get();
				charge_data->advancing = true;

				if (can_change_action)
				{
					if (MELEE_LEAP_RANGE_UPPER_BOUND == 0.0f || MELEE_LEAP_CHANCE == 0.0f)
					{
						charge_data->leap_possible_if_at_range = false;
					}
					else if (state->flying || view->unreachable_ticks > 0)
					{
						charge_data->leap_possible_if_at_range = true;
					}

					if (charge_data->leap_possible_if_at_range &&
						(view->unreachable_ticks > 0 || target_prop->distance > MELEE_LEAP_RANGE_LOWER_BOUND * 1.5f))
					{
						charge_data->next_charge = _melee_leaping_charge_behavior;
					}
				}
			}
		}
		else
		{
			charge_data->advancing = false;
		}

		if (charge_data->launched_melee_attack)
		{
			charge_data->finished_melee_attack = !unit_is_busy(actor->meta.unit_index);
		}
		else if (target_prop != NULL)
		{
			prop_state *state = prop_state_get(target_prop);
			prop_view *view = prop_view_get(target_prop);
			bool initiate_attack = false;
			real_vector3d vector_to_target;

			match_assert(THIS_FILE, 388, !actor->meta.swarm);

			if (target_prop->distance < MELEE_POINT_BLANK_RANGE)
			{
				vector_to_target = view->actor_to_prop;
				initiate_attack = true;
			}
			else
			{
				real target_distance;
				unit_datum *actor_unit = unit_get(actor->meta.unit_index);
				real_point3d estimated_target_position;

				point_from_line3d(&state->body_position, &state->velocity, (real)charge_data->melee_ticks_until_dangerous, &estimated_target_position);
				vector_from_points3d(&actor->input.position.body_position, &estimated_target_position, &vector_to_target);

				if (dot_product3d(&view->actor_to_prop, &vector_to_target) < 0.0f)
				{
					target_distance = 0.0f;
					vector_to_target = view->actor_to_prop;
				}
				else
				{
					if ((target_distance = normalize3d(&vector_to_target)) == 0.0f)
					{
						vector_to_target = view->actor_to_prop;
					}
				}

				if (charge_data->melee_suicide)
				{
					if (target_distance < MELEE_ATTACK_RANGE)
					{
						initiate_attack = true;
					}
					else if (target_distance < MELEE_SUICIDE_SENSING_DISTANCE)
					{
						real_vector3d target_relative_velocity;
						subtract_vectors3d(&state->velocity, &actor_unit->object.translational_velocity, &target_relative_velocity);
						real relative_velocity_away = dot_product3d(&target_relative_velocity, &vector_to_target);
						if (relative_velocity_away > 0.7f / TICKS_PER_SECOND)
						{
							initiate_attack = true;
						}
					}
				}
				else if (target_distance < charge_data->melee_danger_range)
				{
					initiate_attack = true;
				}
			}

			if (initiate_attack && !charge_data->melee_suicide)
			{
				real_vector2d target_alignment_vector = *(real_vector2d *)&vector_to_target;
				if (normalize2d(&target_alignment_vector) > 0.0f)
				{
					real minimum_dot = _cosine30;
					real deviation_angle = dot_product2d(&target_alignment_vector, (real_vector2d *)&actor->input.facing_vector);
					if (deviation_angle < minimum_dot)
					{
						initiate_attack = false;
						charge_data->alignment_incorrect = true;
					}
				}
			}

			if (initiate_attack)
			{
				real_vector2d alignment_vector = *(real_vector2d *)&vector_to_target;
				if (normalize2d(&alignment_vector) == 0.0f)
				{
					alignment_vector = *(real_vector2d *)&actor->input.facing_vector;
				}

				if (unit_ai_melee_attack_begin(actor->meta.unit_index, false, &alignment_vector))
				{
					ai_communication_event(_ai_communication_melee, actor->meta.unit_index, target_prop->object_index, _comm_hostility_enemy, NONE, NULL);
					charge_data->launched_melee_attack = true;
				}
			}
		}

		long current_time = game_time_get();
		if (charge_data->launched_melee_attack)
		{
			// The attack finishes when the actor_unit is no longer busy.
		}
		else if (MELEE_ATTACK_CHARGE_TIMER > 0.0f &&
			(real)current_time >= charge_data->charge_start_time + MELEE_ATTACK_CHARGE_TIMER * TICKS_PER_SECOND)
		{
			charge_data->aborted_melee_attack = true;
		}

		if (charge_data->melee_suicide)
		{
			charge_data->acceptable_target_range = MELEE_ATTACK_RANGE;
		}
		else
		{
			real range = charge_data->melee_danger_range + MELEE_ATTACK_RANGE;
			charge_data->acceptable_target_range = MAX(0.0, range);
		}

		if (charge_data->launched_melee_attack)
		{
			charge_data->unable_to_advance = false;
			actor_move_halt(actor_index);
		}
		else
		{
			charge_movement_helper(actor_index, MELEE_ATTACK_RANGE, charge_data->acceptable_target_range, &charge_data->advancing, &charge_data->unable_to_advance);
		}

		if (!charge_data->launched_melee_attack)
		{
			charge_mark_unreachable_helper(actor_index, charge_data->acceptable_target_range, charge_data->unable_to_advance);
		}

		result = !charge_data->aborted_melee_attack && !charge_data->finished_melee_attack && !charge_data->unable_to_advance;
	}

	return result;
}

void behavior_melee_charge_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	charge_state_data *charge_data = &data->charge;

	actor->orders.look.aim_type = _aim_type_facing;
	actor->orders.look.aim_direction.type = _direction_specification_target;

	if (charge_data->alignment_incorrect && !actor->control.moving && !actor_path_has_path(actor_index))
	{
		actor->orders.look.face_exactly = true;
	}

	actor->orders.move.stationary_crouch = false;
	actor->orders.move.moving_crouch = false;
	actor->orders.move.move_face_exactly = true;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = false;
	actor->orders.combat.shoot_at_target = false;
}

bool melee_activate_helper(long actor_index, behavior_state *data, bool leaping)
{
	short damage_tick;
	short melee_end_tick;
	real melee_start_range;
	real melee_end_range;
	actor_datum *actor = actor_get(actor_index);
	charge_state_data *charge_data = &data->charge;

	csmemset(charge_data, 0, sizeof(*charge_data));
	charge_data->next_charge = NONE;

	bool result = false;
	charge_data->charge_start_time = game_time_get();

	if (unit_get_melee_range_and_ticks(actor->meta.unit_index, leaping, &damage_tick, &melee_start_range, &melee_end_tick, &melee_end_range))
	{
		if (damage_tick == 0)
		{
			damage_tick = melee_end_tick / 2;
			melee_start_range = melee_end_range / 2.0f;
		}

		charge_data->melee_ticks_until_dangerous = damage_tick;
		charge_data->melee_danger_range = melee_end_range - melee_start_range;

		bool valid = false;

		if (leaping)
		{
			charge_data->acceptable_target_range = MELEE_LEAP_RANGE_UPPER_BOUND;
		}

		if (charge_data->melee_suicide)
		{
			charge_data->acceptable_target_range = MAX(charge_data->acceptable_target_range, MELEE_ATTACK_RANGE);
		}
		else
		{
			real range = charge_data->melee_danger_range + MELEE_ATTACK_RANGE;
			charge_data->acceptable_target_range = MAX(charge_data->acceptable_target_range, range);
		}

		real minimum_range = leaping ? MELEE_LEAP_MINIMUM_RANGE : MELEE_ATTACK_RANGE;
		real accept_distance = MAX(minimum_range, charge_data->acceptable_target_range);

		if (actor_move_to_prop(actor_index, actor->target.target_prop_index, accept_distance, true))
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			prop_state *state = prop_state_get(pref);
			valid = action_charge_valid_melee_destination(actor_index, &state->center_of_mass);
		}

		if (valid)
		{
			result = true;
		}
	}

	return result;
}

bool behavior_melee_charge_activate(long actor_index, behavior_state *state_data)
{
	return melee_activate_helper(actor_index, state_data, false);
}

short behavior_melee_leaping_charge_get_desire(long actor_index)
{
	short desire = behavior_melee_charge_get_desire(actor_index);

	if (desire >= _desire_none)
	{
		actor_datum *actor = actor_get(actor_index);
		prop_ref_datum *target_prop = prop_ref_get(actor->target.target_prop_index);
		prop_state *state = prop_state_get(target_prop);
		prop_view *view = prop_view_get(target_prop);

		if (MELEE_LEAP_RANGE_UPPER_BOUND == 0.0f || MELEE_LEAP_CHANCE == 0.0f)
		{
			desire = _desire_none;
		}
		else if (state->flying || (view != NULL && view->unreachable_ticks > 0))
		{
			desire = _desire_very_important;
		}
		else if (target_prop->distance < MELEE_LEAP_RANGE_LOWER_BOUND)
		{
			desire = _desire_none;
		}
		else
		{
			if (_real_random(get_global_random_seed_address(), THIS_FILE, 785) < MELEE_LEAP_CHANCE)
			{
				desire = _desire_very_important;
			}
		}
	}

	return desire;
}

bool behavior_melee_leaping_charge_perform(long actor_index, behavior_state *data)
{
	bool result = true;

	if (data->charge.finished_melee_attack || data->charge.aborted_melee_attack || data->charge.unable_to_advance)
	{
		result = false;
	}
	else
	{
		result = true;
	}

	if (result)
	{
		actor_datum *actor = actor_get(actor_index);
		prop_ref_datum *target_prop = NULL;
		charge_state_data *charge_data = &data->charge;

		if (actor->target.target_prop_index != NONE)
		{
			target_prop = prop_ref_get(actor->target.target_prop_index);
			prop_view *view = prop_view_get(target_prop);
			match_assert(THIS_FILE, 831, view);

			if (actor->input.attached_projectile_index != NONE)
			{
				charge_data->advancing = true;
			}
			else
			{
				real abort_melee_range = REAL_MAX;
				bool can_change_action = true;
				bool going_berserk = actor->emotions.berserk;

				if (!actor_has_ranged_weapon(actor_index))
				{
					going_berserk = true;
				}

				match_assert(THIS_FILE, 852, !actor->meta.swarm);

				if (charge_data->launched_melee_attack || charge_data->launched_leap || charge_data->leap_pending)
				{
					can_change_action = false;
				}
				else if (actor->emotions.berserk || !actor_has_ranged_weapon(actor_index))
				{
					abort_melee_range = MELEE_ABORT_RANGE;
				}

				if (can_change_action && target_prop->distance > abort_melee_range)
				{
					charge_data->aborted_melee_attack = true;
				}
				else
				{
					actor->emotions.last_melee_check_time = game_time_get();
					charge_data->advancing = true;

					if (can_change_action && target_prop->distance < MELEE_LEAP_RANGE_LOWER_BOUND)
					{
						charge_data->next_charge = _melee_charge_behavior;
						charge_data->aborted_melee_attack = true;
					}
				}
			}
		}
		else
		{
			charge_data->advancing = false;
		}

		if (charge_data->launched_melee_attack)
		{
			charge_data->finished_melee_attack = actor->meta.unit_index == NONE || !unit_is_busy(actor->meta.unit_index);
		}
		else if (charge_data->leap_pending)
		{
			// Wait for the leap to start.
		}
		else
		{
			prop_state *state = prop_state_get(target_prop);
			prop_view *view = prop_view_get(target_prop);
			bool initiate_attack = false;
			real_vector3d vector_to_target;

			match_assert(THIS_FILE, 918, !actor->meta.swarm);

			if (target_prop->distance < MELEE_POINT_BLANK_RANGE)
			{
				vector_to_target = view->actor_to_prop;
				initiate_attack = true;
			}
			else
			{
				real target_distance;
				unit_datum *actor_unit = unit_get(actor->meta.unit_index);
				real lead_amount = 0.0f;
				real velocity_magnitude = magnitude3d(&state->velocity);
				real_point3d estimated_target_position;

				if (velocity_magnitude > 0.0f)
				{
					lead_amount = dot_product3d(&state->velocity, &view->actor_to_prop) / velocity_magnitude;
					lead_amount = 0.5f * lead_amount + 0.5f;
				}

				point_from_line3d(&state->body_position, &state->velocity, ((real)charge_data->melee_ticks_until_dangerous * lead_amount), &estimated_target_position);
				vector_from_points3d(&actor->input.position.body_position, &estimated_target_position, &vector_to_target);

				if (dot_product3d(&view->actor_to_prop, &vector_to_target) < 0.0f)
				{
					target_distance = 0.0f;
					vector_to_target = view->actor_to_prop;
				}
				else
				{
					if ((target_distance = normalize3d(&vector_to_target)) == 0.0f)
					{
						vector_to_target = view->actor_to_prop;
					}
				}

				if (!charge_data->launched_leap)
				{
					if (target_distance < MELEE_LEAP_RANGE_LOWER_BOUND && view->unreachable_ticks == 0 && !state->flying)
					{
						charge_data->aborted_melee_attack = true;
						actor->emotions.last_melee_check_time = NONE;
					}
					else if (target_distance < MELEE_LEAP_RANGE_UPPER_BOUND)
					{
						real_vector2d target_alignment_vector = *(real_vector2d *)&vector_to_target;
						if (normalize2d(&target_alignment_vector) == 0.0f)
						{
							target_alignment_vector = *(real_vector2d *)&actor->input.facing_vector;
							if (normalize2d(&target_alignment_vector) == 0.0f)
							{
								target_alignment_vector = *global_forward2d;
							}
						}

						bool has_trajectory = false;
						real_point3d target_point = state->body_position;
						target_point.z += 0.4f;
						real minimum_velocity = MELEE_LEAP_VELOCITY * 0.3f;
						real_vector3d aim_vector;
						real vertical_velocity;
						real horizontal_velocity;

						has_trajectory = projectile_aim_ballistic(MELEE_LEAP_VELOCITY, 1.0f, &actor->input.position.body_position, &state->body_position, &minimum_velocity, NULL, NULL, false, &aim_vector, NULL, NULL, NULL, &vertical_velocity, &horizontal_velocity);
						if (has_trajectory)
						{
							if (normalize2d((real_vector2d *)&aim_vector) == 0.0f)
							{
								aim_vector = actor->input.facing_vector;
								if (normalize2d((real_vector2d *)&aim_vector) == 0.0f)
								{
									aim_vector = *global_forward3d;
								}
							}

							charge_data->leap_pending = true;
							charge_data->leap_alignment_vector = *(real_vector2d *)&aim_vector;
							charge_data->leap_horizontal_velocity = horizontal_velocity;
							charge_data->leap_vertical_velocity = vertical_velocity;
						}
					}
				}
				else if (charge_data->melee_suicide)
				{
					if (target_distance < MELEE_ATTACK_RANGE)
					{
						initiate_attack = true;
					}
					else if (target_distance < MELEE_SUICIDE_SENSING_DISTANCE)
					{
						real_vector3d target_relative_velocity;
						subtract_vectors3d(&state->velocity, &actor_unit->object.translational_velocity, &target_relative_velocity);
						real relative_velocity_away = dot_product3d(&target_relative_velocity, &vector_to_target);
						if (relative_velocity_away > 0.7f / TICKS_PER_SECOND)
						{
							initiate_attack = true;
						}
					}
				}
				else
				{
					if (charge_data->launched_leap)
					{
						real closing_velocity = dot_product3d(&vector_to_target, &actor_unit->object.translational_velocity);
						target_distance = target_distance - (real)charge_data->melee_ticks_until_dangerous * closing_velocity;
					}

					if (target_distance < charge_data->melee_danger_range + MELEE_ATTACK_RANGE)
					{
						initiate_attack = true;
					}
				}
			}

			if (charge_data->leap_pending || (initiate_attack && !charge_data->melee_suicide))
			{
				real_vector2d target_alignment_vector = *(real_vector2d *)&vector_to_target;
				if (normalize2d(&target_alignment_vector) > 0.0f)
				{
					real required_cosine = charge_data->launched_leap ? 0.0f : _cosine30;
					real facing_alignment = dot_product2d(&target_alignment_vector, (real_vector2d *)&actor->input.facing_vector);
					if (facing_alignment < required_cosine)
					{
						initiate_attack = false;
						charge_data->leap_pending = false;
						charge_data->alignment_incorrect = true;
					}
				}
			}

			if (initiate_attack)
			{
				real_vector2d alignment_vector = *(real_vector2d *)&vector_to_target;
				if (normalize2d(&alignment_vector) == 0.0f)
				{
					alignment_vector = *(real_vector2d *)&actor->input.facing_vector;
				}

				if (unit_ai_melee_attack_begin(actor->meta.unit_index, false, &alignment_vector))
				{
					ai_communication_event(_ai_communication_melee, actor->meta.unit_index, target_prop->object_index, _comm_hostility_enemy, NONE, NULL);
					charge_data->launched_melee_attack = true;
				}
			}
		}

		{
			long current_time = game_time_get();
			if (charge_data->launched_melee_attack)
			{
				// The attack finishes when the actor_unit is no longer busy.
			}
			else if (charge_data->leap_pending)
			{
				// The leap timer starts at launch.
			}
			else if (charge_data->launched_leap)
			{
				if (charge_data->leap_failure_timer > 15)
				{
					charge_data->aborted_melee_attack = true;
				}
			}
			else if ((real)current_time >= charge_data->charge_start_time + MELEE_ATTACK_CHARGE_TIMER * TICKS_PER_SECOND)
			{
				charge_data->aborted_melee_attack = true;
			}
		}

		charge_data->acceptable_target_range = MELEE_LEAP_RANGE_UPPER_BOUND;
		if (charge_data->melee_suicide)
		{
			charge_data->acceptable_target_range = MAX(charge_data->acceptable_target_range, MELEE_ATTACK_RANGE);
		}
		else
		{
			real range = charge_data->melee_danger_range + MELEE_ATTACK_RANGE;
			charge_data->acceptable_target_range = MAX(charge_data->acceptable_target_range, range);
		}

		if (charge_data->launched_melee_attack || charge_data->launched_leap || charge_data->leap_pending)
		{
			actor_move_halt(actor_index);
		}
		else
		{
			charge_movement_helper(actor_index, MELEE_LEAP_MINIMUM_RANGE, charge_data->acceptable_target_range, &charge_data->advancing, &charge_data->unable_to_advance);
		}

		if (!charge_data->launched_leap && !charge_data->leap_pending && !charge_data->launched_melee_attack)
		{
			charge_mark_unreachable_helper(actor_index, charge_data->acceptable_target_range, charge_data->unable_to_advance);
		}

		// A completed or aborted attack is rejected on the next call.
		bool charge_complete = charge_data->aborted_melee_attack || charge_data->finished_melee_attack || charge_data->unable_to_advance;
	}

	return result;
}

void behavior_melee_leaping_charge_update(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	charge_state_data *charge_data = &state->charge;
	if (charge_data->launched_leap && !charge_data->launched_melee_attack && !actor->input.in_midair)
	{
		charge_data->leap_failure_timer += 1;
	}
}

void behavior_melee_leaping_charge_control(long actor_index, behavior_state *state)
{
	behavior_melee_charge_control(actor_index, state);

	actor_datum *actor = actor_get(actor_index);
	charge_state_data *charge_data = &state->charge;
	if (charge_data->leap_pending)
	{
		actor->orders.move.jump = true;
		actor->orders.move.jump_leap = 0.7f * charge_data->leap_horizontal_velocity > charge_data->leap_vertical_velocity;
		actor->orders.move.jump_targeted = true;
		actor->orders.move.jump_alignment_vector = charge_data->leap_alignment_vector;
		actor->orders.move.jump_target_horizontal_vel = charge_data->leap_horizontal_velocity;
		actor->orders.move.jump_target_vertical_vel = charge_data->leap_vertical_velocity;
		charge_data->launched_leap = true;
		charge_data->leap_pending = false;
		charge_data->leap_start_time = game_time_get();
		charge_data->leap_failure_timer = 0;
	}
}

bool behavior_melee_leaping_charge_activate(long actor_index, behavior_state *state_data)
{
	return melee_activate_helper(actor_index, state_data, true);
}

short behavior_vehicle_charge_get_desire(long actor_index)
{
	short desire = _desire_none;
	actor_datum *actor = actor_get(actor_index);

	if (actor->target.target_prop_index == NONE)
	{
		return desire;
	}

	match_assert(THIS_FILE, 1277, actor->input.vehicle_driver_type > _actor_vehicle_driver_unknown);

	prop_ref_datum *target_prop = prop_ref_get(actor->target.target_prop_index);
	real target_range = target_prop->distance;
	vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying)
	{
		if (actor->emotions.last_vehicle_charge_time == NONE ||
			actor->emotions.last_vehicle_charge_time + vehicle_definition->vehicle.ai_charge_repeat_time * TICKS_PER_SECOND < game_time_get())
		{
			prop_view *view = prop_view_get(target_prop);
			if (target_range > 1.5f && view != NULL && view->line_of_sight == _ai_line_of_sight_clear)
			{
				desire = _desire_very_important;
			}
		}
	}

	return desire;
}

bool behavior_vehicle_charge_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->target.target_prop_index == NONE)
	{
		return false;
	}

	if (actor->input.vehicle_driver_type <= _actor_vehicle_driver_unknown)
	{
		return false;
	}

	vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	prop_ref_datum *target_prop = prop_ref_get(actor->target.target_prop_index);
	real target_range = target_prop->distance;
	bool result = true;
	charge_state_data *charge_data = &data->charge;

	if (data->charge.unable_to_advance)
	{
		result = false;
	}
	else if ((actor->control.path.at_destination &&
		actor->control.path.destination_orders.destination_type == _destination_prop &&
		actor->control.path.destination_orders.prop.prop_index == actor->target.target_prop_index) ||
		target_range < vehicle_definition->vehicle.ai_strafing_stop_range)
	{
		result = false;
	}
	else
	{
		prop_view *view = prop_view_get(target_prop);
		match_assert(THIS_FILE, 1335, view);

		if (dot_product3d(&actor->input.facing_vector, &view->actor_to_prop) < 0.5f)
		{
			result = false;
		}
		else
		{
			charge_data->advancing = true;
			long current_time = game_time_get();
			actor->emotions.last_vehicle_charge_time = current_time;

			if (actor_has_ranged_weapon(actor_index) && target_get_prop_class(actor) >= _prop_class_visible_enemy)
			{
				charge_data->acceptable_target_range = FLOOR(actor->control.weapon_maximum_range, 0.0);
			}

			charge_movement_helper(actor_index, MELEE_ATTACK_RANGE, charge_data->acceptable_target_range, &charge_data->advancing, &charge_data->unable_to_advance);
			charge_mark_unreachable_helper(actor_index, charge_data->acceptable_target_range, charge_data->unable_to_advance);
			result = !charge_data->unable_to_advance;
		}
	}

	return result;
}

void behavior_vehicle_charge_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);

	actor->orders.look.aim_type = _aim_type_facing;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	actor->orders.move.stationary_crouch = false;
	actor->orders.move.moving_crouch = false;
	actor->orders.move.panicked = false;
	actor->orders.move.move_face_exactly = true;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = false;
	actor->orders.combat.shoot_at_target = true;
}

bool behavior_vehicle_charge_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	charge_state_data *charge_data = &data->charge;
	charge_data->next_charge = NONE;
	character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);

	if (weapon_properties != NULL &&
		weapon_properties->special_fire_situation == _actor_special_fire_situation_strafing &&
		actor->control.special_fire_deny_attempts > 0)
	{
		actor->control.special_fire_deny_attempts -= 1;
	}

	return true;
}

short behavior_charge_next(long actor_index, behavior_state *data, behavior_state *new_state_data)
{
	return k_behavior_return_continue;
}

bool behavior_charge_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	data->charge.next_charge = k_behavior_return_none;
	BEHAVIOR_TIMER_SET(actor, _charge_execute_timer);
	return true;
}

void behavior_charge_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	BEHAVIOR_TIMER_SET(actor, _charge_execute_timer);
}

short behavior_charge_get_desire(long actor_index)
{
	short desire = _desire_none;
	actor_datum *actor = actor_get(actor_index);

	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->perception >= _actor_perception_full)
		{
			if (actor->emotions.berserk)
			{
				desire = _desire_important;
			}
			else if (actor->state.behavior_check_timer[_charge_execute_timer] == NONE ||
				game_time_get() - actor->state.behavior_check_timer[_charge_execute_timer] > CHARGE_DELAY_TICKS)
			{
				desire = _desire_important;
			}
			else if (!actor_has_ranged_weapon(actor_index))
			{
				desire = _desire_very_important;
			}
		}
	}

	return desire;
}

short behavior_charge_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_none;
	short child_index = actor->state.behavior_states[layer + 1].behavior_index;

	if (action_valid(child_index))
	{
		Behavior *behavior = (Behavior *)global_behavior_list[child_index];
		result = behavior->next(actor_index, &actor->state.behavior_states[layer + 1], new_state_data);
	}
	else
	{
		Mutex_group *mutex = (Mutex_group *)global_behavior_list[actor->state.behavior_states[layer].behavior_index];
		for (short c = 0; c < mutex->num_children; c++)
		{
			short temp_index = mutex->children[c].behavior_index;
			Behavior_header *header = global_behavior_list[temp_index];
			if (header->type != _behavior_type_impulse)
			{
				Behavior *btemp = (Behavior *)header;
				if (behavior_allowed(header) && BIT_VECTOR_TEST_FLAG(global_style_vector, temp_index))
				{
					short desire = btemp->get_desire(actor_index);
					if (desire > _desire_none)
					{
						result = mutex->children[c].behavior_index;
						break;
					}
				}
			}
		}
	}

	return result;
}
