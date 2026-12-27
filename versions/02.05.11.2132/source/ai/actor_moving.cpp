/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_moving_vehicle_directional_flying.h"
#include "ai/actor_moving_vehicle_directional_ground.h"
#include "ai/actor_moving_vehicle_nondirectional_flying.h"
#include "ai/actor_moving_vehicle_nondirectional_ground.h"
#include "ai/actor_perception.h"
#include "ai/actor_structures.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/firing_positions.h"
#include "ai/path.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_time.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collision_bsp.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "\\prophets\\source\\ai\\actor_moving.cpp"

/* ---------- globals */

obstacles g_obstacles_cache;

/* ---------- code */

void actor_destination_update(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.timeslice && !actor->control.path.refreshed_this_tick && !actor->meta.dormant)
	{
		actor_path_refresh(actor_index, false, NULL);
	}

	actor_test_destination(actor_index);

	if (actor->control.path.path.valid)
	{
		path_result *path = &actor->control.path.path;
		bool final_step = false;
		bool advance_step;

		do
		{
			real_vector2d actor_to_point;
			real_vector2d next_step;

			if (path->step_index + 1 >= path->step_count)
			{
				final_step = true;
				break;
			}

			vector_from_points2d(
				(real_point2d *)&actor->input.position.body_position,
				(real_point2d *)&path->steps[path->step_index].point,
				&actor_to_point);
			vector_from_points2d(
				(real_point2d *)&path->steps[path->step_index].point,
				(real_point2d *)&path->steps[path->step_index + 1].point,
				&next_step);
			advance_step = false;

			if (actor->control.movement_complete)
			{
				advance_step = true;
			}
			else if (actor->control.moving && actor->control.movement_thwarted)
			{
				real forward_dot = dot_product2d((real_vector2d *)&actor->input.facing_vector, &next_step);
				real step_dot = dot_product2d(&actor_to_point, &next_step);

				if (forward_dot > 0.0f && step_dot < 0.0f)
				{
					point_from_line2d((real_point2d *)&actor_to_point, &next_step, -step_dot, (real_point2d *)&actor_to_point);
					if (magnitude_squared2d(&actor_to_point) < 0.25f * 0.25f)
					{
						advance_step = true;
					}
				}
			}
			else if (magnitude_squared2d(&actor_to_point) < 0.15f * 0.15f)
			{
				advance_step = true;
			}

			if (advance_step)
			{
				path->step_index += 1;
				actor->control.movement_complete = false;
			}
		} while (advance_step);

		if (actor->control.movement_complete)
		{
			match_assert(THIS_FILE, 128, final_step);

			if (actor->control.path.path.steps_finish_path)
			{
				actor_path_clear(actor_index);
			}
			else if (ai_debug.print_unfinished_paths)
			{
				char actorbuf[512];

				ai_debug_describe_actor(actor_index, NONE, true, actorbuf, sizeof(actorbuf));
				error(_error_silent, "%s: fell off end of unfinished path %d/%d", actorbuf, actor->control.path.path.step_count, MAXIMUM_SMOOTHED_PATH_STEPS);
			}
		}
	}

	if (actor->control.path.path.valid && (actor->control.moving || !actor->control.path.at_destination))
	{
		actor->control.moving = true;
		vector_from_points3d(&actor->input.position.body_position, &actor->control.path.path.steps[actor->control.path.path.step_index].point, &actor->control.moving_towards_vector);
	}
	else if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying)
	{
		bool reverse = actor->control.vector_avoidance_rotation_emergency_instantaneous > 0.9f;

		actor->control.moving = true;
		actor->control.movement_complete = false;
		scale_vector3d(&actor->input.facing_vector, (reverse ? -1 : 1) * 3.0f, &actor->control.moving_towards_vector);
	}
	else
	{
		actor->control.moving = false;
		actor->control.movement_complete = false;
		actor->control.path.at_destination = true;
		actor_path_clear(actor_index);
	}
}

bool actor_test_destination(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->control.path.destination_orders.destination_type == _destination_none ||
		actor->control.path.destination_orders.destination_type == _destination_halt)
	{
		actor->control.path.at_destination = true;
	}
	else
	{
		real dist_squared = distance_squared3d(&actor->input.position.body_position, &actor->control.path.destination.point);
		real destination_tolerance = actor_destination_tolerance(actor_index);

		if (dist_squared < destination_tolerance * destination_tolerance)
		{
			actor->control.path.at_destination = true;
		}
		else if (actor->control.path.destination_orders.keep_moving && dist_squared < (destination_tolerance + 0.5f) * (destination_tolerance + 0.5f))
		{
			unit_datum *unit = unit_get(actor->meta.unit_index);
			real_vector3d vector_to_destination;

			vector_from_points3d(&actor->input.position.body_position, &actor->control.path.destination.point, &vector_to_destination);
			if (dot_product3d(&unit->object.translational_velocity, &vector_to_destination) < 0.0f)
			{
				actor->control.path.at_destination = true;
			}
		}
	}

	return actor->control.path.at_destination;
}

void actor_move_update(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	match_assert_valid_real_normal3d(THIS_FILE, 230, &actor->input.facing_vector);

	actor->control.face_exactly = false;
	actor->control.free_facing_vector = true;
	actor->control.desired_facing_vector = actor->input.facing_vector;

	if (actor->orders.move.override_movement_direction)
	{
		actor->control.moving_towards_vector = actor->orders.move.override_movement_direction_vector;
		actor->control.moving = true;
		actor->control.free_facing_vector = false;
		actor->control.vector_avoidance_rotation = *global_zero_vector3d;
		actor->control.vector_avoidance_rotation_emergency = 0.0f;
		actor->control.vector_avoidance_rotation_emergency_instantaneous = 0.0f;
	}

	if (actor->orders.move.scripted_disallow_movement)
	{
		actor->control.moving = false;
	}

	switch (actor->input.vehicle_driver_type)
	{
	case _actor_vehicle_driver_directional_ground:
		actor_move_calculate_directional_ground_movement(
			actor_index,
			&actor->control.moving_towards_vector,
			&actor->control.desired_facing_vector,
			&actor->control.moving_facing_direction,
			&actor->output.throttle,
			&actor->control.movement_thwarted,
			&actor->control.movement_complete);
		break;
	case _actor_vehicle_driver_directional_flying:
		actor_move_calculate_directional_flying_movement(
			actor_index,
			&actor->control.moving_towards_vector,
			&actor->control.desired_facing_vector,
			&actor->control.moving_facing_direction,
			&actor->output.throttle,
			&actor->control.movement_thwarted,
			&actor->control.movement_complete);
		break;
	case _actor_vehicle_driver_nondirectional_flying:
		actor_move_calculate_nondirectional_flying_movement(
			actor_index,
			&actor->control.moving_towards_vector,
			&actor->control.desired_facing_vector,
			&actor->control.moving_facing_direction,
			&actor->output.throttle,
			&actor->control.movement_thwarted,
			&actor->control.movement_complete);
		break;
	case _actor_vehicle_driver_nondirectional_ground:
		actor_move_calculate_nondirectional_ground_movement(
			actor_index,
			&actor->control.moving_towards_vector,
			&actor->control.desired_facing_vector,
			&actor->control.moving_facing_direction,
			&actor->output.throttle,
			&actor->control.movement_thwarted,
			&actor->control.movement_complete);
		break;
	case _actor_vehicle_driver_none:
		actor_move_calculate_movement(
			actor_index,
			&actor->control.moving_towards_vector,
			&actor->control.desired_facing_vector,
			&actor->control.moving_facing_direction,
			&actor->output.throttle,
			&actor->control.movement_thwarted,
			&actor->control.movement_complete);
		break;
	default:
		actor->control.moving = false;
		actor->control.moving_facing_direction = _actor_facing_forward;
		actor->control.free_facing_vector = actor->meta.type == _actor_mounted_weapon || actor->input.vehicle_gunner;
		break;
	}

	if (actor->control.movement_complete)
	{
		actor->control.moving = false;
	}

	if (actor->control.moving)
	{
		actor->control.free_facing_vector = false;
	}

	match_assert_valid_real_normal3d(THIS_FILE, 333, &actor->control.desired_facing_vector);

	{
		bool busy = actor_move_animation_busy(actor_index) || actor->input.vehicle_index != NONE || actor->input.in_midair;

		if (!busy && actor->emotions.berserk && !actor->emotions.played_berserk_animation)
		{
			real_vector2d alignment_vector = *(real_vector2d *)&actor->input.facing_vector;
			long target_unit_index = NONE;

			if (actor->target.target_prop_index != NONE)
			{
				prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
				prop_view *view = prop_view_get(pref);

				if (view != NULL)
				{
					target_unit_index = pref->object_index;
					alignment_vector = *(real_vector2d *)&view->actor_to_prop;
					if (normalize2d(&alignment_vector) == 0.0f)
					{
						alignment_vector = *(real_vector2d *)&actor->input.facing_vector;
					}
				}
			}

			unit_action_submit_impulse(actor->meta.unit_index, _string_id_berserk, &alignment_vector);
			ai_communication_event(_ai_communication_berserk, actor->meta.unit_index, target_unit_index, _comm_hostility_enemy, NONE, NULL);
			actor->emotions.played_berserk_animation = true;
			busy = true;
		}
	}

	if (actor->input.in_midair || actor->input.vehicle_index != NONE)
	{
		actor->control.jumping_targeted = false;
	}
	else if (actor_move_animation_busy(actor_index))
	{
	}
	else if (actor->orders.move.jump)
	{
		bool leaping = false;

		if (actor->orders.move.jump_leap)
		{
			real_vector2d alignment_vector;

			if (actor->orders.move.jump_targeted)
			{
				alignment_vector = actor->orders.move.jump_alignment_vector;
			}
			else
			{
				alignment_vector = *(real_vector2d *)&actor->input.facing_vector;
				if (normalize2d(&alignment_vector) == 0.0f)
				{
					alignment_vector = *global_forward2d;
				}
			}

			leaping = unit_leap_begin(actor->meta.unit_index, &alignment_vector);
		}

		if (leaping)
		{
			ai_communication_event(_ai_communication_leap, actor->meta.unit_index, NONE, NONE, NONE, NULL);
		}
		else
		{
			actor_unit_control_jump(actor_index);
		}

		if (actor->orders.move.jump_targeted)
		{
			actor->control.jumping_targeted = true;
			actor->control.jump_alignment_vector = actor->orders.move.jump_alignment_vector;
			actor->control.jump_target_horizontal_vel = actor->orders.move.jump_target_horizontal_vel;
			actor->control.jump_target_vertical_vel = actor->orders.move.jump_target_vertical_vel;
		}
	}

	actor->output.animation = actor->orders.move.animation;
}

void actor_get_stopping_distances(long actor_index, real *current_stopping_distance_reference, real *maximum_stopping_distance_reference)
{
	actor_datum *actor = actor_get(actor_index);
	real current_velocity = 0.0f;
	real maximum_velocity = 2.5f / TICKS_PER_SECOND;
	real acceleration_delta = 0.5f / TICKS_PER_SECOND;
	real deceleration_delta = 0.8f / TICKS_PER_SECOND;

	if (actor->input.vehicle_index != NONE)
	{
		switch (actor->input.vehicle_driver_type)
		{
		case _actor_vehicle_driver_nondirectional_ground:
			{
				vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
				vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

				current_velocity = dot_product3d(&vehicle->object.translational_velocity, &vehicle->object.forward);
				maximum_velocity = vehicle_definition->vehicle.speed.maximum_forward_speed;
				acceleration_delta = vehicle_definition->vehicle.speed.acceleration;
				deceleration_delta = acceleration_delta;
			}
			break;
		}
	}
	else if (actor->meta.unit_index != NONE)
	{
		biped_datum *biped = biped_try_and_get(actor->meta.unit_index);

		if (biped)
		{
			biped_definition *biped_definition = biped_definition_get(biped->definition_index);

			current_velocity = dot_product3d(&biped->object.translational_velocity, &biped->object.forward);
			if (TEST_FLAG(biped_definition->biped.flags, _biped_flying_bit))
			{
				maximum_velocity = biped_definition->biped.flying_velocity / TICKS_PER_SECOND;
				acceleration_delta = biped_definition->biped.flying_acceleration / TICKS_PER_SECOND;
				deceleration_delta = biped_definition->biped.flying_deceleration / TICKS_PER_SECOND;
				if (actor->control.crouching && biped_definition->biped.flying_crouch_velocity_modifier > 0.0f)
				{
					maximum_velocity *= biped_definition->biped.flying_crouch_velocity_modifier;
					acceleration_delta *= biped_definition->biped.flying_crouch_velocity_modifier;
					deceleration_delta *= biped_definition->biped.flying_crouch_velocity_modifier;
				}
			}
		}
	}

	if (current_stopping_distance_reference)
	{
		*current_stopping_distance_reference = (current_velocity * current_velocity) / (2.0f * deceleration_delta);
	}

	if (maximum_stopping_distance_reference)
	{
		maximum_velocity = MAX(current_velocity, maximum_velocity);
		*maximum_stopping_distance_reference =
			(maximum_velocity * maximum_velocity - current_velocity * current_velocity) / (2.0f * acceleration_delta) +
			(maximum_velocity * maximum_velocity) / (2.0f * deceleration_delta);
	}
}

bool actor_move_halt(long actor_index)
{
	bool success;
	actor_datum *actor = actor_get(actor_index);

	if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying && actor->control.moving)
	{
		success = actor_fly_to_point(actor_index, &actor->input.position.body_position, NONE, true);
	}
	else
	{
		actor_set_current_firing_position(actor_index, FP_REF_NONE);
		if (actor->control.path.destination_orders.destination_type != _destination_halt)
		{
			actor->orders.move.destination.destination_type = _destination_halt;
			actor->control.path.destination_orders = actor->orders.move.destination;
		}
		success = actor_path_refresh(actor_index, true, NULL);
	}

	return success;
}

bool actor_move_halt_at_firing_position(long actor_index)
{
	bool success;
	actor_datum *actor = actor_get(actor_index);

	if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying)
	{
		if (fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
		{
			success = actor_move_halt(actor_index);
		}
		else
		{
			success = actor_move_to_firing_position(actor_index, actor->firing_positions.current_position_index, NULL, false);
		}
	}
	else
	{
		if (actor->control.path.destination_orders.destination_type != _destination_halt)
		{
			actor->orders.move.destination.destination_type = _destination_halt;
			actor->control.path.destination_orders = actor->orders.move.destination;
		}
		success = actor_path_refresh(actor_index, true, NULL);
	}

	return success;
}

bool actor_move_to_point(long actor_index, real_point3d *destination, long sector_index, long ignore_target_object_index, bool keep_moving)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = true;

	match_assert(THIS_FILE, 605, destination);
	match_assert(THIS_FILE, 606, sector_index != NONE);

	actor_set_current_firing_position(actor_index, FP_REF_NONE);
	actor_set_dormant(actor_index, false);

	if (actor->control.path.destination_orders.destination_type != _destination_raw_location ||
		actor->control.path.destination_orders.raw.sector_index != sector_index ||
		distance_squared3d(destination, &actor->control.path.destination_orders.raw.point) > 0.1f * 0.1f)
	{
		actor->orders.move.destination.destination_type = _destination_raw_location;
		actor->orders.move.destination.keep_moving = keep_moving;
		actor->orders.move.destination.raw.point = *destination;
		actor->orders.move.destination.raw.sector_index = sector_index;
		actor->orders.move.destination.ignore_target_object_index = ignore_target_object_index;
		actor->control.path.destination_orders = actor->orders.move.destination;
		success = actor_path_refresh(actor_index, true, NULL);
	}
	else if (actor->meta.timeslice && !actor->control.path.refreshed_this_tick)
	{
		success = actor_path_refresh(actor_index, false, NULL);
	}

	return success;
}

bool actor_fly_to_point(long actor_index, real_point3d *destination, long ignore_target_object_index, bool keep_moving)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;

	match_assert(THIS_FILE, 646, destination);

	actor_set_current_firing_position(actor_index, FP_REF_NONE);

	if (actor->state.flying)
	{
		actor_set_dormant(actor_index, false);

		if (actor->control.path.destination_orders.destination_type != _destination_raw_location ||
			distance_squared3d(destination, &actor->control.path.destination_orders.raw.point) > 0.1f * 0.1f)
		{
			actor->orders.move.destination.destination_type = _destination_raw_location;
			actor->orders.move.destination.keep_moving = keep_moving;
			actor->orders.move.destination.raw.point = *destination;
			actor->orders.move.destination.raw.sector_index = NONE;
			actor->orders.move.destination.ignore_target_object_index = ignore_target_object_index;
			actor->control.path.destination_orders = actor->orders.move.destination;
			actor->control.flying_turn.movement_mode = _movement_mode_none;
			success = actor_path_refresh(actor_index, true, NULL);
		}
		else if (actor->meta.timeslice && !actor->control.path.refreshed_this_tick)
		{
			success = actor_path_refresh(actor_index, false, NULL);
		}
	}

	return success;
}

bool actor_move_to_firing_position(long actor_index, firing_position_ref fp_ref, path_state *cached_path_state, bool keep_moving)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = true;

	actor_set_dormant(actor_index, false);

	if (actor->control.path.destination_orders.destination_type != _destination_firing_position ||
		!fp_ref_equals(actor->control.path.destination_orders.firing_position.firing_position_index, fp_ref))
	{
		actor->orders.move.destination.destination_type = _destination_firing_position;
		actor->orders.move.destination.keep_moving = keep_moving;
		actor->orders.move.destination.firing_position.firing_position_index = fp_ref;
		actor->orders.move.destination.ignore_target_object_index = NONE;
		actor->firing_positions.moved_away_from_firing_position = false;
		actor->control.path.destination_orders = actor->orders.move.destination;
		success = actor_path_refresh(actor_index, true, cached_path_state);
	}
	else if (actor->meta.timeslice && !actor->control.path.refreshed_this_tick)
	{
		success = actor_path_refresh(actor_index, false, cached_path_state);
	}

	return success;
}

bool actor_move_to_prop(long actor_index, long prop_ref_index, real distance, bool keep_moving)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = true;

	actor_set_current_firing_position(actor_index, FP_REF_NONE);
	actor_set_dormant(actor_index, false);

	if (actor->control.path.destination_orders.destination_type != _destination_prop ||
		actor->control.path.destination_orders.prop.prop_index != prop_ref_index ||
		actor->control.path.destination_orders.prop.accept_radius != distance)
	{
		prop_ref_datum *prop_ref = prop_ref_get(prop_ref_index);
		prop_state *state = prop_state_get(prop_ref);

		actor->orders.move.destination.destination_type = _destination_prop;
		actor->orders.move.destination.keep_moving = keep_moving;
		actor->orders.move.destination.prop.prop_index = prop_ref_index;
		actor->orders.move.destination.prop.accept_radius = distance;
		actor->orders.move.destination.ignore_target_object_index = state->vehicle_index == NONE ? prop_ref->object_index : state->vehicle_index;
		actor->control.path.destination_orders = actor->orders.move.destination;
		success = actor_path_refresh(actor_index, true, NULL);
	}
	else if (actor->meta.timeslice && !actor->control.path.refreshed_this_tick)
	{
		success = actor_path_refresh(actor_index, false, NULL);
	}

	return success;
}

bool actor_move_force_stop(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;

	if (!actor_move_animation_busy(actor_index))
	{
		actor->control.moving = false;
		actor->output.throttle = *global_zero_vector3d;
		actor_unit_control_stop_animation_impulse(actor_index);
		success = true;
	}

	return success;
}

bool actor_move_animation_busy(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool busy = actor->orders.move.animation.impulse != NONE || (actor->meta.unit_index != NONE && unit_is_busy(actor->meta.unit_index));

	return busy;
}

bool actor_move_try_evasion_vector(long actor_index, real_vector2d *evasion_vector, real evade_distance, real maximum_ledge_height, bool *evasion_is_ledge_reference, path_collision_result *result)
{
	actor_datum *actor = actor_get(actor_index);
	bool found_evasion = false;
	bool evasion_is_ledge = false;

	match_assert(THIS_FILE, 831, evasion_vector && result);

	if (actor->state.flying)
	{
	}
	else
	{
		real_point2d evasion_point;
		real_vector3d evasion_vector3d;

		point_from_line2d((real_point2d *)&actor->input.position.body_position, evasion_vector, evade_distance, &evasion_point);
		actor_find_pathfinding_location(actor_index);
		evasion_vector3d.i = evasion_vector->i;
		evasion_vector3d.j = evasion_vector->j;
		evasion_vector3d.k = 0.0f;

		if (global_scenario_get()->ai_pathfinding_data.count > 0 &&
			!pathfinding_test_ray2d(global_pathfinding_data_get(), &actor->input.pathfinding_point, actor->input.pathfinding_sector_index, NONE, &evasion_vector3d, evade_distance, result) &&
			result->sector_index != NONE)
		{
			real height_difference = result->point.z - actor->input.position.body_position.z;

			found_evasion = true;
			if (height_difference > evade_distance * 0.5f)
			{
				found_evasion = false;
			}
			else if (maximum_ledge_height == 0.0f && height_difference < -evade_distance * 0.5f)
			{
				found_evasion = false;
			}
		}

		if (!found_evasion && maximum_ledge_height > 0.0f)
		{
			collision_bsp *collision_bsp = global_collision_bsp_get();
			collision_bsp_test_vector_result result;
			real_point3d actor_midpoint;
			real_vector3d collision_vector;

			midpoint3d(&actor->input.position.body_position, &actor->input.position.head_position, &actor_midpoint);
			scale_vector2d(evasion_vector, evade_distance, (real_vector2d *)&collision_vector);
			collision_vector.k = 0.0f;
			if (!collision_bsp_test_vector(FLAG(_collision_bsp_test_front_facing_surfaces_bit) | FLAG(_collision_bsp_test_back_facing_surfaces_bit), collision_bsp, 0, NULL, &actor_midpoint, &collision_vector, REAL_MAX, &result))
			{
				found_evasion = true;
				evasion_is_ledge = true;
				if (maximum_ledge_height < REAL_MAX)
				{
					real_point3d down_ray_start;
					real_vector3d down_ray_vector;

					point_from_line3d(&actor_midpoint, &collision_vector, 1.0f, &down_ray_start);
					scale_vector3d(global_down3d, maximum_ledge_height, &down_ray_vector);
					if (!collision_bsp_test_vector(FLAG(_collision_bsp_test_front_facing_surfaces_bit) | FLAG(_collision_bsp_test_back_facing_surfaces_bit), collision_bsp, 0, NULL, &down_ray_start, &down_ray_vector, REAL_MAX, &result))
					{
						found_evasion = false;
					}
				}
			}
		}
	}

	if (evasion_is_ledge_reference)
	{
		*evasion_is_ledge_reference = evasion_is_ledge;
	}

	return found_evasion;
}

bool actor_move_try_evasion_direction(long actor_index, real_vector2d *alignment_vector, real evade_distance, short *evade_direction_reference, real maximum_ledge_height, bool *evasion_is_ledge_reference, path_collision_result *result)
{
	bool success = false;
	short attempt_count = 1;
	real_vector2d evasion_vector;
	short evade_direction;

	match_assert(THIS_FILE, 941, alignment_vector && evade_direction_reference && result);

	evade_direction = *evade_direction_reference;

	switch (evade_direction)
	{
	case _actor_evade_left:
		set_real_vector2d(&evasion_vector, -alignment_vector->j, alignment_vector->i);
		break;
	case _actor_evade_right:
		set_real_vector2d(&evasion_vector, alignment_vector->j, -alignment_vector->i);
		break;
	case _actor_evade_forward:
		set_real_vector2d(&evasion_vector, alignment_vector->i, alignment_vector->j);
		break;
	case _actor_evade_back:
		set_real_vector2d(&evasion_vector, -alignment_vector->i, -alignment_vector->j);
		break;
	case _actor_evade_random_side:
		if (_random_boolean(get_global_random_seed_address(), THIS_FILE, 963))
		{
			evade_direction = _actor_evade_left;
			set_real_vector2d(&evasion_vector, -alignment_vector->j, alignment_vector->i);
		}
		else
		{
			evade_direction = _actor_evade_right;
			set_real_vector2d(&evasion_vector, alignment_vector->j, -alignment_vector->i);
		}
		attempt_count = 2;
		break;
	default:
		match_halt(THIS_FILE, 977);
		break;
	}

	for (short attempt_index = 0; attempt_index < attempt_count; )
	{
		if (actor_move_try_evasion_vector(actor_index, &evasion_vector, evade_distance, maximum_ledge_height, evasion_is_ledge_reference, result))
		{
			success = true;
			break;
		}

		negate_vector2d(&evasion_vector, &evasion_vector);
		attempt_index++;
		evade_direction ^= 1;
	}

	*evade_direction_reference = success ? evade_direction : NONE;

	return success;
}

bool actor_aim_jump(long actor_index, long unit_index, bool leap, real jump_magnitude, real_vector3d *jump_velocity)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->input.vehicle_index != NONE)
	{
	}
	else if (actor->meta.swarm)
	{
	}
	else if (actor->control.jumping_targeted)
	{
		real desired_jump_magnitude;

		if (global_behavior_list[actor->state.behavior_states[actor->state.leaf_layer].behavior_index]->index == _melee_leaping_charge_behavior)
		{
			leap = true;
		}

		set_real_vector3d(
			jump_velocity,
			actor->control.jump_target_horizontal_vel * actor->control.jump_alignment_vector.i,
			actor->control.jump_target_horizontal_vel * actor->control.jump_alignment_vector.j,
			actor->control.jump_target_vertical_vel);
		desired_jump_magnitude = magnitude3d(jump_velocity);

		if (!leap && desired_jump_magnitude > jump_magnitude)
		{
			scale_vector3d(jump_velocity, jump_magnitude / desired_jump_magnitude, jump_velocity);
		}
	}

	actor->control.jumping_targeted = false;

	return true;
}

void actor_move_calculate_movement(long actor_index, real_vector3d const *desired_movement_vector, real_vector3d *desired_facing_vector, short *desired_facing_direction, real_vector3d *desired_throttle, bool *movement_thwarted, bool *movement_complete)
{
	real_vector3d free_throttle;
	real_vector3d facing_vector;
	actor_datum *actor = actor_get(actor_index);
	bool crouch = false;
	real steering_maximum_angle = 0.0f;
	real oversteer_maximum_angle = 0.0f;
	real oversteer_minimum_angle = 0.0f;
	real maximum_throttle = 1.0f;
	real rotation_emergency_amount = 0.0f;
	real angle_tolerance = _cosine30;
	short facing_direction = NONE;
	short override_facing = actor->orders.move.override_movement_facing;
	bool allow_all_moving_turns = false;
	bool free_movement = false;
	bool vehicle_jump_control = false;
	real free_movement_dist_sq = 0.0f;
	real_vector3d throttle;

	if (actor->orders.move.override_movement_type != NONE)
	{
		actor->output.movement_type = actor->orders.move.override_movement_type;
	}
	else
	{
		short movement_type = _actor_movement_type_combat;

		if (actor->orders.move.flaming)
		{
			movement_type = _actor_movement_type_flaming;
		}
		else if (actor->orders.move.panicked)
		{
			movement_type = _actor_movement_type_panic;
		}
		else
		{
			switch (actor->state.mode)
			{
			case _actor_mode_asleep:
				movement_type = _actor_movement_type_asleep;
				break;
			case _actor_mode_alert:
				movement_type = _actor_movement_type_alert;
				break;
			case _actor_mode_combat:
				movement_type = _actor_movement_type_combat;
				break;
			}
		}

		actor->output.movement_type = movement_type;
	}

	if (actor->input.vehicle_driver_type > _actor_vehicle_driver_none)
	{
		vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

		free_movement = true;
		free_movement_dist_sq = (vehicle_definition->vehicle.ai_sideslip_distance) * (vehicle_definition->vehicle.ai_sideslip_distance);
	}
	else if (actor->input.vehicle_driver_type == _actor_vehicle_driver_none)
	{
		if (actor->input.vehicle_passenger)
		{
			actor->control.moving = false;
			actor->control.moving_facing_direction = _actor_facing_forward;
			actor->control.free_facing_vector = actor->meta.type == _actor_mounted_weapon || actor->input.vehicle_gunner;
		}
		else if (actor->orders.move.animation.impulse != NONE)
		{
			actor->control.moving = false;
			actor->control.free_facing_vector = false;
		}
		else if (actor->output.movement_type == _actor_movement_type_asleep)
		{
			actor->control.moving = false;
			actor->control.free_facing_vector = false;
		}
		else if (actor->input.in_midair && !actor->state.flying)
		{
			actor->control.moving = false;
			actor->control.free_facing_vector = true;
		}
		else if (actor->control.grenade_trying_to_throw)
		{
			real_vector3d grenade_direction;

			actor->control.moving = false;
			vector_from_points3d(&actor->input.position.body_position, &actor->control.grenade_current_target, &grenade_direction);
			if (normalize3d(&grenade_direction) != 0.0f)
			{
				actor->control.desired_facing_vector = grenade_direction;
				actor->control.free_facing_vector = false;
				actor->control.face_exactly = true;
			}
			else
			{
				actor->control.free_facing_vector = true;
			}
		}
		else
		{
			character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);

			if (TEST_FLAG(general_properties->flags, _character_general_flying_bit))
			{
				free_movement = true;
			}

			if (actor->output.movement_type != _actor_movement_type_combat)
			{
				actor->control.moving_forced_by_aiming = false;
			}
		}
	}

	if (!actor->control.moving || actor->control.movement_complete)
	{
	}
	else
	{

		if (actor->input.vehicle_driver_type > _actor_vehicle_driver_none)
		{
			vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
			vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

			steering_maximum_angle = vehicle_definition->vehicle.ai_steering_max_angle;
			maximum_throttle = 1.0f;
			if (vehicle_definition->vehicle.ai_max_throttle > 0.0f)
			{
				maximum_throttle = vehicle_definition->vehicle.ai_max_throttle;
			}
			oversteer_minimum_angle = vehicle_definition->vehicle.ai_oversteer_angle_lower_bound;
			oversteer_maximum_angle = vehicle_definition->vehicle.ai_oversteer_angle_upper_bound;
		}

		if (actor->orders.move.move_face_exactly)
		{
			actor->control.face_exactly = true;
		}

		if (override_facing >= _actor_facing_forward && override_facing <= _actor_facing_right)
		{
			real_vector3d movement_vector;

			facing_direction = override_facing;
			movement_vector = *desired_movement_vector;
			movement_vector.k = 0.0f;
			if (normalize3d(&movement_vector) == 0.0f)
			{
				movement_vector = actor->input.facing_vector;
			}

			switch (facing_direction)
			{
			case _actor_facing_forward:
				set_real_vector3d(&facing_vector, movement_vector.i, movement_vector.j, movement_vector.k);
				break;
			case _actor_facing_backward:
				set_real_vector3d(&facing_vector, -movement_vector.i, -movement_vector.j, movement_vector.k);
				break;
			case _actor_facing_left:
				set_real_vector3d(&facing_vector, -movement_vector.j, movement_vector.i, movement_vector.k);
				break;
			case _actor_facing_right:
				set_real_vector3d(&facing_vector, movement_vector.j, -movement_vector.i, movement_vector.k);
				break;
			default:
				match_unreachable(THIS_FILE, 1253);
				break;
			}

			if (free_movement)
			{
				actor_move_calculate_free(false, &movement_vector, &facing_vector, &free_throttle);
				facing_direction = _actor_facing_free;
			}
		}
		else
		{
			real movement_distance_squared = magnitude_squared3d(desired_movement_vector);

			if (movement_distance_squared > 0.8f * 0.8f)
			{
				angle_tolerance = 0.0f;
			}

			if (free_movement && movement_distance_squared < free_movement_dist_sq)
			{
				real_vector3d movement_vector = *desired_movement_vector;
				real_vector3d current_facing_vector;
				bool use_current_facing_vector = false;

				if (actor->control.moving_forced_by_aiming)
				{
					facing_vector = actor->control.moving_forced_aim_direction;
					if (actor->input.vehicle_driver_type > _actor_vehicle_driver_none)
					{
						use_current_facing_vector = true;
					}
				}
				else
				{
					facing_vector = actor->input.facing_vector;
				}

				movement_vector.k = 0.0f;
				facing_vector.k = 0.0f;
				if (normalize3d(&facing_vector) == 0.0f)
				{
					facing_vector = actor->input.facing_vector;
				}
				if (normalize3d(&movement_vector) == 0.0f)
				{
					movement_vector = facing_vector;
				}

				if (use_current_facing_vector)
				{
					current_facing_vector = actor->input.facing_vector;
					current_facing_vector.k = 0.0f;
					if (normalize3d(&current_facing_vector) == 0.0f)
					{
						current_facing_vector = facing_vector;
					}
				}

				actor_move_calculate_free(false, &movement_vector, use_current_facing_vector ? &current_facing_vector : &facing_vector, &free_throttle);
				facing_direction = _actor_facing_free;
			}
			else if (actor->control.moving_forced_by_aiming)
			{
				actor_move_calculate_controlled_by_aiming(
					actor_index,
					false,
					desired_movement_vector,
					&actor->control.moving_forced_aim_direction,
					&actor->input.facing_vector,
					&facing_vector,
					&facing_direction);
			}
			else
			{
				facing_vector = *desired_movement_vector;
				facing_vector.k = 0.0f;
				if (normalize3d(&facing_vector) == 0.0f)
				{
					facing_vector = actor->input.facing_vector;
				}
				facing_direction = _actor_facing_forward;
			}
		}

		match_assert_valid_real_normal3d(THIS_FILE, 1351, &facing_vector);

		{
			real facing_projection = dot_product3d(&facing_vector, &actor->input.facing_vector);
			bool allow_movement = false;

			if (allow_all_moving_turns || actor->output.movement_type == _actor_movement_type_flaming)
			{
				allow_movement = true;
			}
			else
			{
				if (!actor->state.flying)
				{
					actor_find_pathfinding_location(actor_index);

					if (actor->input.pathfinding_surface_index != NONE)
					{
						bool movement_vector_valid = true;
						real_vector3d current_movement_vector;

						switch (facing_direction)
						{
						case _actor_facing_forward:
							set_real_vector3d(&current_movement_vector, actor->input.facing_vector.i, actor->input.facing_vector.j, actor->input.facing_vector.k);
							break;
						case _actor_facing_backward:
							set_real_vector3d(&current_movement_vector, -actor->input.facing_vector.i, -actor->input.facing_vector.j, actor->input.facing_vector.k);
							break;
						case _actor_facing_left:
							set_real_vector3d(&current_movement_vector, actor->input.facing_vector.j, -actor->input.facing_vector.i, actor->input.facing_vector.k);
							break;
						case _actor_facing_right:
							set_real_vector3d(&current_movement_vector, -actor->input.facing_vector.j, actor->input.facing_vector.i, actor->input.facing_vector.k);
							break;
						default:
							movement_vector_valid = false;
							break;
						}

						if (movement_vector_valid)
						{
							if (normalize2d((real_vector2d *)&current_movement_vector) > 0.0f)
							{
								path_collision_result result;

								current_movement_vector.k = 0.0f;
								if (pathfinding_test_ray2d(global_pathfinding_data_get(), &actor->input.position.body_position, actor->input.pathfinding_sector_index, NONE, &current_movement_vector, 0.4f, &result))
								{
									angle_tolerance = MAX(angle_tolerance, 0.95f);
								}
							}
						}
					}
				}

				allow_movement = facing_projection > angle_tolerance;
			}

			{
				real destination_tolerance = actor_destination_tolerance(actor_index);
				real current_distance_sq = magnitude_squared3d(desired_movement_vector);
				real current_stop_distance;
				real max_stop_distance;

				*movement_complete = current_distance_sq < destination_tolerance * destination_tolerance;
				actor_get_stopping_distances(actor_index, &current_stop_distance, &max_stop_distance);

				if (!actor->control.path.destination_orders.keep_moving && current_stop_distance * current_stop_distance > current_distance_sq)
				{
					real current_distance = square_root(current_distance_sq);

					if (max_stop_distance + 0.05f < current_distance && current_stop_distance > max_stop_distance)
					{
						real throttle_fraction = (current_distance - max_stop_distance) / (current_stop_distance - max_stop_distance);

						maximum_throttle = MIN(maximum_throttle, throttle_fraction);
					}
					else
					{
						maximum_throttle = 0.0f;
					}

					match_assert(THIS_FILE, 1455, (maximum_throttle >= 0.0f) && (maximum_throttle <= 1.0f));
				}
			}

			throttle = *global_zero_vector3d;

			if (allow_movement)
			{
				switch (facing_direction)
				{
				case _actor_facing_forward:
					throttle.i = 1.0f;
					break;
				case _actor_facing_backward:
					throttle.i = -1.0f;
					break;
				case _actor_facing_left:
					throttle.j = -1.0f;
					break;
				case _actor_facing_right:
					throttle.j = 1.0f;
					break;
				case _actor_facing_free:
					throttle = free_throttle;
					break;
				default:
					match_halt(THIS_FILE, 1470);
					break;
				}

				scale_vector3d(&throttle, maximum_throttle, &throttle);
				*movement_thwarted = false;
			}
			else
			{
				actor->control.face_exactly = true;
				*movement_thwarted = true;
			}

			if (!game_is_networked() && ai_debug.oversteer_disable)
			{
				oversteer_minimum_angle = oversteer_maximum_angle = 0.0f;
			}

			if (steering_maximum_angle > 0.0f || oversteer_maximum_angle > 0.0f)
			{
				real current_angle;
				real steering_angle;

				if (facing_projection >= 1.0f)
				{
					current_angle = 0.0f;
				}
				else if (facing_projection <= -1.0f)
				{
					current_angle = _pi;
				}
				else
				{
					current_angle = arccosine(facing_projection);
				}

				steering_angle = current_angle;

				if (steering_maximum_angle > 0.0f)
				{
					real emergency_angle = steering_maximum_angle * rotation_emergency_amount;
					real limit_angle = steering_maximum_angle;

					if (rotation_emergency_amount > 1.0f)
					{
						limit_angle *= MIN(rotation_emergency_amount, 1.5f);
					}

					emergency_angle = MIN(3.0f * steering_angle, emergency_angle);
					steering_angle = PIN(steering_angle, emergency_angle, limit_angle);
				}

				if (steering_angle > actor->control.face_exactly_oversteer_angle)
				{
					if (actor->control.face_exactly && steering_angle > oversteer_minimum_angle)
					{
						actor->control.face_exactly_oversteer_angle = MIN(steering_angle, oversteer_maximum_angle);
						if (ai_debug.print_oversteer)
						{
							console_printf("steer %.4f (set oversteer %.4f)", steering_angle, actor->control.face_exactly_oversteer_angle);
						}
					}
					else if (ai_debug.print_oversteer)
					{
						console_printf("steer %.4f", steering_angle);
					}
				}
				else if (actor->control.face_exactly_oversteer_angle > 0.0f)
				{
					if (steering_angle < oversteer_minimum_angle)
					{
						if (ai_debug.print_oversteer)
						{
							console_printf("steer %.4f < %.4f - clear oversteer %.4f", steering_angle, oversteer_minimum_angle, actor->control.face_exactly_oversteer_angle);
						}
						actor->control.face_exactly_oversteer_angle = 0.0f;
					}
					else
					{
						if (ai_debug.print_oversteer)
						{
							console_printf("steer %.4f - oversteer to %.4f", steering_angle, actor->control.face_exactly_oversteer_angle);
						}
						steering_angle = actor->control.face_exactly_oversteer_angle;
					}
				}

				{
					real angle_delta = steering_angle - current_angle;

					if (fabs(angle_delta) > _real_epsilon)
					{
						real_vector3d rotation_axis;

						cross_product3d(&actor->input.facing_vector, &facing_vector, &rotation_axis);
						if (normalize3d(&rotation_axis) > 0.0f)
						{
							rotate_vector_about_axis(&facing_vector, &rotation_axis, sine(angle_delta), cosine(angle_delta));
							if (ai_debug.print_oversteer)
							{
								console_printf("adjust angle %.4f -> %.4f (%.4f)", current_angle, steering_angle, angle_delta);
							}
						}
					}
				}
			}

			if (!actor->control.moving_forced_by_aiming && actor->orders.move.override_movement_facing == NONE)
			{
				match_assert(THIS_FILE, 1598, (facing_direction == _actor_facing_forward) || (facing_direction == _actor_facing_free));
			}
		}

		*desired_facing_direction = facing_direction;
		*desired_facing_vector = facing_vector;
		*desired_throttle = throttle;
	}

	if (actor->input.vehicle_index == NONE)
	{
		if (!game_is_networked() && ai_debug.force_crouch)
		{
			crouch = true;
		}
		else if (actor_path_has_path(actor_index) && actor->control.path.destination_original_distance >= 0.0f)
		{
			crouch = actor->orders.move.moving_crouch;
		}
		else
		{
			crouch = actor->orders.move.stationary_crouch;
		}

		actor->control.crouching = crouch;
		actor_unit_control_crouch(actor_index, crouch);
	}

	if (vehicle_jump_control)
	{
		actor_unit_control_jump(actor_index);
	}
}

void actor_move_calculate_controlled_by_aiming(long actor_index, bool move_in_3d, real_vector3d const *movement_vector, real_vector3d const *forced_aim_direction, real_vector3d const *current_facing_vector, real_vector3d *desired_facing_vector, short *desired_facing_direction)
{
	actor_datum *actor = actor_get(actor_index);
	real_vector3d facings[NUMBER_OF_ACTOR_FACINGS - 1];
	short best_facing_index;
	short facing_index;
	real best_desired_projection;
	real best_facing_projection;

	if (move_in_3d)
	{
		facings[_actor_facing_forward] = *movement_vector;
		if (normalize3d(&facings[_actor_facing_forward]) == 0.0f)
		{
			facings[_actor_facing_forward] = *current_facing_vector;
		}
		facings[_actor_facing_left] = *global_zero_vector3d;
	}
	else
	{
		facings[_actor_facing_forward] = *movement_vector;
		facings[_actor_facing_forward].k = 0.0f;
		if (normalize3d(&facings[_actor_facing_forward]) == 0.0f)
		{
			facings[_actor_facing_forward] = *current_facing_vector;
		}
		set_real_vector3d(&facings[_actor_facing_left], -facings[_actor_facing_forward].j, facings[_actor_facing_forward].i, 0.0f);
	}

	negate_vector3d(&facings[_actor_facing_forward], &facings[_actor_facing_backward]);
	negate_vector3d(&facings[_actor_facing_left], &facings[_actor_facing_right]);

	best_facing_index = NONE;

	for (facing_index = 0; facing_index < NUMBER_OF_ACTOR_FACINGS - 1; facing_index++)
	{
		real desired_aiming_projection;
		real facing_projection;

		if (move_in_3d)
		{
			desired_aiming_projection = dot_product3d(&facings[facing_index], forced_aim_direction);
			facing_projection = dot_product3d(&facings[facing_index], current_facing_vector);
		}
		else
		{
			desired_aiming_projection = dot_product2d((real_vector2d *)&facings[facing_index], (real_vector2d *)forced_aim_direction);
			facing_projection = dot_product2d((real_vector2d *)&facings[facing_index], (real_vector2d *)current_facing_vector);
		}

		if (facing_index == actor->control.moving_facing_direction && desired_aiming_projection > 0.5f)
		{
			best_facing_index = facing_index;
			best_desired_projection = desired_aiming_projection;
			best_facing_projection = facing_projection;
			break;
		}

		if (best_facing_index != NONE)
		{
			if (desired_aiming_projection > best_desired_projection)
			{
				if (facing_projection > best_facing_projection || best_desired_projection < 0.5f)
				{
					best_facing_index = NONE;
				}
			}
			else if (facing_projection > best_facing_projection && desired_aiming_projection > 0.5f)
			{
				best_facing_index = NONE;
			}
		}

		if (best_facing_index == NONE)
		{
			best_facing_index = facing_index;
			best_desired_projection = desired_aiming_projection;
			best_facing_projection = facing_projection;
		}
	}

	*desired_facing_direction = best_facing_index;
	*desired_facing_vector = facings[best_facing_index];

	match_assert_valid_real_normal3d(THIS_FILE, 1758, desired_facing_vector);
}

void actor_move_calculate_free(bool move_in_3d, real_vector3d const *movement_direction, real_vector3d const *facing_direction, real_vector3d *throttle)
{
	if (move_in_3d)
	{
		real_vector3d facing_left_direction;
		real_vector3d facing_up_direction;

		match_assert_valid_real_normal3d(THIS_FILE, 1775, movement_direction);
		match_assert_valid_real_normal3d(THIS_FILE, 1776, facing_direction);

		biped_build_flying_axes(facing_direction, &facing_left_direction, &facing_up_direction);
		throttle->i = dot_product3d(movement_direction, facing_direction);
		throttle->j = dot_product3d(movement_direction, &facing_left_direction);
		throttle->k = dot_product3d(movement_direction, &facing_up_direction);
		normalize3d(throttle);
	}
	else
	{
		real_vector3d facing_left_direction;

		match_assert_valid_real_normal2d(THIS_FILE, 1791, (real_vector2d *) movement_direction);
		match_assert_valid_real_normal2d(THIS_FILE, 1792, (real_vector2d *) facing_direction);
		match_assert_valid_realcmp(THIS_FILE, 1793, movement_direction->k, 0.0f);
		match_assert_valid_realcmp(THIS_FILE, 1794, facing_direction->k, 0.0f);

		set_real_vector3d(&facing_left_direction, -facing_direction->j, facing_direction->i, 0.0f);
		throttle->i = dot_product2d((real_vector2d *)movement_direction, (real_vector2d *)facing_direction);
		throttle->j = dot_product2d((real_vector2d *)movement_direction, (real_vector2d *)&facing_left_direction);
		throttle->k = 0.0f;
		normalize3d(throttle);
	}
}

void actor_path_clear(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	actor->control.path.path.valid = false;
	actor->control.path.at_destination = true;
	actor->control.path.destination_original_distance = 0.0f;
}

bool actor_path_refresh(long actor_index, bool new_destination, path_state *cached_path_state)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = true;

	if (actor->input.vehicle_passenger)
	{
		success = false;
		actor_path_clear(actor_index);
	}
	else if (actor->control.path.destination_orders.destination_type == _destination_none ||
		actor->control.path.destination_orders.destination_type == _destination_halt ||
		(actor->control.path.destination_orders.destination_type == _destination_firing_position && actor->firing_positions.moved_away_from_firing_position))
	{
		actor_path_clear(actor_index);
	}
	else
	{
		bool had_previous_destination = false;
		real_point3d previous_destination_point;

		if (actor->control.path.destination_orders.destination_type != _destination_none &&
			actor->control.path.destination_orders.destination_type != _destination_halt)
		{
			had_previous_destination = true;
			previous_destination_point = actor->control.path.destination.point;
		}

		actor->control.path.path.valid = false;
		actor->control.path.at_destination = false;
		actor->control.path.destination_original_distance = 0.0f;
		actor->control.movement_complete = false;

		switch (actor->control.path.destination_orders.destination_type)
		{
		case _destination_raw_location:
			actor->control.path.destination.point = actor->control.path.destination_orders.raw.point;
			actor->control.path.destination.sector_index = actor->control.path.destination_orders.raw.sector_index;
			actor->control.path.destination.target_radius = 0.0f;
			break;
		case _destination_move_position:
			success = false;
			break;
		case _destination_firing_position:
			{
				firing_position_definition *firing_position = firing_position_ref_get_definition(actor->control.path.destination_orders.firing_position.firing_position_index);

				actor->control.path.destination.point = firing_position->position;
				actor->control.path.destination.sector_index = firing_position->sector_index;
				actor->control.path.destination.target_radius = 0.0f;
			}
			break;
		case _destination_prop:
			{
				prop_ref_datum *pref = prop_ref_get(actor->control.path.destination_orders.prop.prop_index);
				prop_state *state;

				prop_find_pathfinding_location(actor->control.path.destination_orders.prop.prop_index);
				state = prop_state_get(pref);
				if (actor->state.flying)
				{
					actor->control.path.destination.point = state->center_of_mass;
				}
				else
				{
					actor->control.path.destination.point = state->pathfinding_point;
				}
				actor->control.path.destination.sector_index = state->pathfinding_sector_index;
				actor->control.path.destination.target_radius = actor->control.path.destination_orders.prop.accept_radius;
				success = actor->control.path.destination.sector_index != NONE;
			}
			break;
		default:
			success = false;
			match_halt(THIS_FILE, 1926);
			break;
		}

		if (success)
		{
			real avoidance_distance = 0.0f;
			bool destination_valid = true;

			if (actor->state.flying)
			{
				real available_avoidance_distance = 0.0f;

				destination_valid = actor_path_3d_available(actor_index, &actor->control.path.destination.point, &available_avoidance_distance);
			}
			else if (actor->control.path.destination.target_radius == 0.0f)
			{
				destination_valid = actor->control.path.destination.sector_index != NONE;
			}

			if (!destination_valid)
			{
				success = false;
			}
			else
			{
				bool refresh = true;

				if (actor_test_destination(actor_index))
				{
					refresh = had_previous_destination &&
						distance_squared3d(&previous_destination_point, &actor->control.path.destination.point) > 0.1f * 0.1f;
				}

				if (refresh)
				{
					real current_distance = distance3d(&actor->input.position.body_position, &actor->control.path.destination.point);

					{
						actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

						actor_debug->last_path_refresh = game_time_get();
						if (ai_globals->built_path_this_tick)
						{
							/* built a path twice in one tick */
						}
						ai_globals->built_path_this_tick = true;
					}

					if (actor->state.flying)
					{
						success = path_3d_build_path(
							global_structure_bsp_get(),
							&actor->input.position.body_position,
							avoidance_distance,
							&actor->control.path.destination.point,
							&actor->control.path.path);
					}
					else if (cached_path_state)
					{
						match_assert(THIS_FILE, 1992, actor->control.path.destination_orders.ignore_target_object_index == NONE);

						path_state_destination(
							cached_path_state,
							&actor->control.path.destination.point,
							actor->control.path.destination.sector_index,
							actor->control.path.destination.target_radius);
						success = path_state_build_path(actor_index, cached_path_state, &actor->control.path.path);
					}
					else
					{
						path_input input;
						path_state state;

						actor_path_input_new(actor_index, &input);

						if (actor->control.path.destination_orders.ignore_target_object_index != NONE)
						{
							path_input_set_target_object(&input, actor->control.path.destination_orders.ignore_target_object_index);
						}

						if (actor->danger_zone.danger_type > _actor_danger_zone_none && !actor->danger_zone.attached_to_us)
						{
							path_input_set_attractor(
								&input,
								&actor->danger_zone.position,
								actor->danger_zone.danger_radius,
								actor->danger_zone.object_index,
								10.0f);
						}

						path_state_new(&input, &state, ai_debug_get_path_storage(actor_index));
						path_state_destination(
							&state,
							&actor->control.path.destination.point,
							actor->control.path.destination.sector_index,
							actor->control.path.destination.target_radius);
						success = false;

						if (path_state_find(&state) && path_state_build_path(actor_index, &state, &actor->control.path.path))
						{
							success = true;
						}
					}

					actor->control.path.refreshed_this_tick = true;

					if (new_destination)
					{
						actor->control.path.destination_original_distance = current_distance;
					}

					if (success &&
						actor->control.path.path.endpoint.target_radius > 0.0f &&
						current_distance < actor->control.path.destination.target_radius &&
						current_distance - actor->control.path.path.endpoint.target_radius < 0.5f)
					{
						actor_path_clear(actor_index);
					}
				}
			}
		}

		if (!success)
		{
			actor_path_clear(actor_index);
		}
	}

	return success;
}

bool actor_path_has_path(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	return actor->control.path.path.valid;
}

bool actor_path_at_destination(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	return !actor->control.path.path.valid || actor->control.path.at_destination;
}

firing_position_ref actor_path_get_destination_firing_position_index(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	firing_position_ref firing_position_index = FP_REF_NONE;

	if (actor->control.path.destination_orders.destination_type == _destination_firing_position)
	{
		firing_position_index = actor->control.path.destination_orders.firing_position.firing_position_index;
	}

	return firing_position_index;
}

void actor_path_input_new(long actor_index, path_input *input)
{
	actor_datum *actor = actor_get(actor_index);
	character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
	real pathfinding_radius = movement_properties->pathfinding_radius;
	long ignore_object_index = actor->meta.unit_index;

	if (actor->input.vehicle_driver_type > _actor_vehicle_driver_none)
	{
		vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

		ignore_object_index = actor->input.vehicle_index;
		if (vehicle_definition->vehicle.ai_pathfinding_radius > 0.0f)
		{
			pathfinding_radius = vehicle_definition->vehicle.ai_pathfinding_radius;
		}
	}

	actor_find_pathfinding_location(actor_index);
	path_input_new(input, pathfinding_radius, actor->emotions.ignorant_of_broken_surfaces, ignore_object_index);
	path_input_set_start(input, &actor->input.pathfinding_point, actor->input.pathfinding_sector_index);
}

bool actor_path_3d_available(long actor_index, real_point3d const *destination_point, real *avoidance_distance_reference)
{
	actor_datum *actor = actor_get(actor_index);
	real avoidance_distance = 0.0f;
	bool available = true;

	if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying)
	{
		vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

		avoidance_distance = vehicle_definition->vehicle.ai_avoidance_distance;
	}

	if (avoidance_distance > 0.0f && actor->control.vector_avoidance_rotation_emergency_instantaneous > 0.9f)
	{
		real_vector3d path_direction;

		vector_from_points3d(&actor->input.position.body_position, destination_point, &path_direction);
		if (normalize3d(&path_direction) > 0.0f && dot_product3d(&path_direction, &actor->input.facing_vector) > 0.984f)
		{
			available = false;
		}
	}

	if (avoidance_distance_reference)
	{
		*avoidance_distance_reference = avoidance_distance;
	}

	return available;
}

bool actor_moving_vehicle_test_destination(long actor_index, real_point3d *position, real distance, bool *last_step_ref, bool *next_step_valid_ref, real_vector3d *next_step_direction_ref)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	path_result *path = &actor->control.path.path;
	vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	bool last_step = path->step_index + 1 >= path->step_count;
	bool next_step_valid;
	real_vector3d next_step_direction;

	match_assert(THIS_FILE, 2190, last_step_ref);
	match_assert(THIS_FILE, 2191, next_step_valid_ref);
	match_assert(THIS_FILE, 2192, next_step_direction_ref);

	next_step_valid = false;

	if (!last_step)
	{
		vector_from_points3d(&path->steps[path->step_index].point, &path->steps[path->step_index + 1].point, &next_step_direction);
		if (normalize3d(&next_step_direction) > 0.0001f)
		{
			next_step_valid = true;
		}
	}
	else
	{
		real destination_tolerance;

		if (actor->control.path.destination_orders.desired_facing_valid || actor->control.path.destination_orders.desired_facing_go_by)
		{
			next_step_direction = actor->control.path.destination_orders.desired_facing;
			if (normalize3d(&next_step_direction) != 0.0f)
			{
				next_step_valid = true;
			}
		}

		destination_tolerance = actor_destination_tolerance(actor_index);
		if (distance < destination_tolerance)
		{
			result = true;
		}
	}

	if (!result && next_step_valid)
	{
		if (!last_step || actor->control.path.destination_orders.desired_facing_go_by)
		{
			real_vector3d *decision_vector = NULL;
			real_vector3d prev_to_next;

			if (!last_step)
			{
				real_point3d const *prev_point;
				real prev_to_next_distance;

				if (path->step_index > 0)
				{
					prev_point = &path->steps[path->step_index - 1].point;
				}
				else
				{
					prev_point = &path->start_point;
				}

				vector_from_points3d(prev_point, &path->steps[path->step_index].point, &prev_to_next);
				prev_to_next_distance = normalize3d(&prev_to_next);
				if (prev_to_next_distance > 0.0f)
				{
					decision_vector = &prev_to_next;
				}
			}
			else
			{
				match_assert(THIS_FILE, 2254, next_step_valid);
				decision_vector = &next_step_direction;
			}

			if (decision_vector != NULL)
			{
				real d_next_point = dot_product3d((real_vector3d const *)&path->steps[path->step_index].point, decision_vector);
				real d_position = dot_product3d((real_vector3d const *)position, decision_vector);

				if (d_next_point - d_position < 1.2f * vehicle_definition->object.bounding_radius)
				{
					result = true;
				}
			}
		}
	}

	*last_step_ref = last_step;
	if (last_step && !actor->control.path.destination_orders.desired_facing_valid)
	{
		*next_step_valid_ref = false;
	}
	else
	{
		*next_step_valid_ref = next_step_valid;
		*next_step_direction_ref = next_step_direction;
	}

	return result;
}

real actor_moving_vehicle_round_turn(long actor_index, short type, real_point2d *position, real_point2d *target_point, real_vector2d *next_step_direction, obstacles *obstacles)
{
	bool found_aim_point;
	actor_datum *actor = actor_get(actor_index);
	vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real rounding_correction;
	real ideal_turning_radius;
	real_vector2d v1;
	real_vector2d left_v1;
	bool left_turn_ahead;
	real_point2d center;
	real distance_to_orthogonal;
	real_point2d aim_point;
	real distance_to_v1;

	match_assert(THIS_FILE, 2305, (type == _actor_moving_round_turn_out) || (next_step_direction != NULL));

	rounding_correction = 0.0f;
	found_aim_point = false;
	ideal_turning_radius = vehicle_definition->vehicle.ai_ideal_turning_radius;
	vector_from_points2d(position, target_point, &v1);
	normalize2d(&v1);
	left_v1.i = -v1.j;
	left_v1.j = v1.i;
	left_turn_ahead = dot_product2d(&left_v1, next_step_direction) > 0.0f;

	if (type == _actor_moving_round_turn_in)
	{
		real_vector2d left_next_step;

		left_next_step.i = -next_step_direction->j;
		left_next_step.j = next_step_direction->i;
		if (left_turn_ahead)
		{
			point_from_line2d(target_point, &left_next_step, ideal_turning_radius, &center);
		}
		else
		{
			point_from_line2d(target_point, &left_next_step, -ideal_turning_radius, &center);
		}
	}
	else if (type == _actor_moving_round_turn_average)
	{
		real_vector2d v2;

		vector_from_points2d((real_point2d const *)next_step_direction, (real_point2d const *)&v1, &v2);
		normalize2d(&v2);
		point_from_line2d(target_point, &v2, -ideal_turning_radius, &center);
	}
	else
	{
		goto done;
	}

	round_turn_center.x = center.x;
	round_turn_center.y = center.y;
	round_turn_center.z = actor->input.position.body_position.z;
	round_turn_radius = ideal_turning_radius;

	if (true)
	{
		if (left_turn_ahead)
		{
			point_from_line2d(&center, &left_v1, -ideal_turning_radius, &aim_point);
		}
		else
		{
			point_from_line2d(&center, &left_v1, ideal_turning_radius, &aim_point);
		}

		{
			real d_forward = dot_product2d(&v1, (real_vector2d const *)position);
			real d_left = dot_product2d(&left_v1, (real_vector2d const *)position);

			distance_to_v1 = dot_product2d(&left_v1, (real_vector2d const *)&aim_point) - d_left;
			distance_to_orthogonal = dot_product2d(&v1, (real_vector2d const *)&aim_point) - d_forward;
		}

		valid_ideal_round_turn = true;
		round_turn_center.x = center.x;
		round_turn_center.y = center.y;
		round_turn_center.z = actor->input.position.body_position.z;
		round_turn_radius = ideal_turning_radius;
		point_from_line2d(&aim_point, &left_v1, 0.5f * distance_to_v1, (real_point2d *)&ideal_round_aim_point);
		ideal_round_aim_point.z = actor->input.position.body_position.z;

		if (distance_to_orthogonal > 0.11f * ideal_turning_radius)
		{
			real aim_attenuation_factor = 1.0f;

			if (distance_to_orthogonal > 1.3f * ideal_turning_radius)
			{
				aim_attenuation_factor = 1.0f;
			}
			else
			{
				aim_attenuation_factor = (distance_to_orthogonal - 0.11f * ideal_turning_radius) / ((1.3f - 0.11f) * ideal_turning_radius);
			}
			point_from_line2d(&aim_point, &left_v1, (1.5f * aim_attenuation_factor - 1.0f) * distance_to_v1, &aim_point);
			found_aim_point = true;
		}
	}

	if (found_aim_point)
	{
		real_vector2d vector_to_turn_point;
		real distance_to_turn_point;
		pathfinding_test_pill2d_result collision_result;

		valid_round_turn = true;
		round_aim_point.x = aim_point.x;
		round_aim_point.y = aim_point.y;
		round_aim_point.z = actor->input.position.body_position.z;

		vector_from_points2d(position, &aim_point, &vector_to_turn_point);
		distance_to_turn_point = normalize2d(&vector_to_turn_point);

		if (actor->input.pathfinding_surface_index != NONE &&
			pathfinding_test_pill2d(global_pathfinding_data_get(), false, obstacles, NONE, position, actor->input.pathfinding_sector_index, NONE, &vector_to_turn_point, vehicle_definition->vehicle.ai_pathfinding_radius, distance_to_turn_point, false, false, false, &collision_result))
		{
			point_from_line2d(position, &vector_to_turn_point, collision_result.distance, (real_point2d *)&round_turn_collision_point);
			round_turn_collision_point.z = actor->input.position.body_position.z;
			round_turn_collision_valid = true;
		}
		else
		{
			real cos_angle;

			round_turn_collision_valid = false;
			cos_angle = dot_product2d(&vector_to_turn_point, &v1);
			rounding_correction = arccosine(cos_angle > 1.0f ? 1.0 : cos_angle);
			if (left_turn_ahead)
			{
				rounding_correction = -rounding_correction;
			}
		}
	}

done:
	return rounding_correction;
}

real actor_moving_vehicle_desired_speed(long actor_index, real_point2d const *position, real_vector2d const *desired_facing_vector, real_vector2d const *current_facing_vector, real_vector2d const *next_step_direction, real distance)
{
	actor_datum *actor = actor_get(actor_index);
	vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real desired_speed;
	real direction_attenuation = 1.0f;
	real waypoint_attenuation = 1.0f;
	real goal_attenuation = 1.0f;
	real skid_attenuation;
	path_result *path = &actor->control.path.path;
	real decel_distance;
	real min_throttle_scale_direction;
	real_vector2d velocity2d;

	if (actor->control.path.destination_orders.scripted_speed != 0.0f)
	{
		desired_speed = actor->control.path.destination_orders.scripted_speed;
	}
	else
	{
		desired_speed = 1.0f;
	}

	min_throttle_scale_direction = vehicle_definition->vehicle.ai_min_throttle_scale_direction;
	direction_attenuation = dot_product2d(desired_facing_vector, current_facing_vector);
	direction_attenuation = FLOOR(direction_attenuation, 0.0f);
	direction_attenuation = (1.0f - min_throttle_scale_direction) * direction_attenuation + min_throttle_scale_direction;

	velocity2d = *(real_vector2d *)&vehicle->object.translational_velocity;
	normalize2d(&velocity2d);
	skid_attenuation = dot_product2d(&velocity2d, current_facing_vector);
	skid_attenuation = (2.0f + skid_attenuation) / 3.0f;

	decel_distance = vehicle_definition->vehicle.ai_decel_distance;

	if (next_step_direction != NULL && distance < 2.0f * decel_distance)
	{
		real min_throttle_scale_turn = vehicle_definition->vehicle.ai_min_throttle_scale_turn;
		real temp;

		temp = dot_product2d(current_facing_vector, next_step_direction);
		temp = PIN(temp, -1.0, 1.0);
		temp = arccosine(temp) / _pi;
		if (temp > 1.0f)
		{
			temp = 1.0f;
		}
		temp = 1.0f - temp;
		temp = temp * temp * (1.0f - min_throttle_scale_turn) + min_throttle_scale_turn;
		waypoint_attenuation = ((1.0f - temp) * distance) / (2.0f * decel_distance) + temp;
	}

	goal_attenuation = 1.0f;
	if (!actor->control.path.destination_orders.keep_moving)
	{
		real distance_to_goal = distance2d(position, (real_point2d *)&path->endpoint.point);

		if (distance_to_goal < decel_distance)
		{
			real min_throttle_scale_goal = vehicle_definition->vehicle.ai_min_throttle_scale_goal;

			goal_attenuation *= ((1.0f - min_throttle_scale_goal) * distance_to_goal / decel_distance) + min_throttle_scale_goal;
		}
	}
	else if (actor->control.path.destination_orders.scripted_goal_throttle != 0.0f)
	{
		real distance_to_goal = distance2d(position, (real_point2d *)&path->endpoint.point);

		if (distance_to_goal < decel_distance)
		{
			real min_throttle_scale_goal = actor->control.path.destination_orders.scripted_goal_throttle / desired_speed;

			goal_attenuation = ((goal_attenuation - min_throttle_scale_goal) * distance_to_goal / decel_distance) + min_throttle_scale_goal;
		}
	}

	desired_speed *= skid_attenuation * MIN(direction_attenuation, MIN(waypoint_attenuation, goal_attenuation));

	debug_throttle_turn_attenuation = waypoint_attenuation;
	debug_throttle_direction_attenuation = direction_attenuation;
	debug_throttle_goal_attenuation = goal_attenuation;
	debug_throttle_desired_speed = desired_speed;

	return desired_speed;
}
