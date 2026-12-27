/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actor_moving_flying_vehicle_obstacle_avoidance.h"
#include "ai/actor_moving_vehicle_directional_flying.h"
#include "ai/actor_structures.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "game/game.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "\\prophets\\source\\ai\\actor_moving_vehicle_directional_flying.cpp"

/* ---------- public code */

void actor_move_calculate_directional_flying_movement(long actor_index, real_vector3d const *desired_movement_vector, real_vector3d *desired_facing_vector, short *desired_facing_direction, real_vector3d *desired_throttle, bool *movement_thwarted, bool *movement_complete)
{
	actor_datum *actor = actor_get(actor_index);
	real angle_tolerance;
	short facing_direction;
	bool allow_all_moving_turns;
	short override_facing;
	vehicle_datum *vehicle;
	vehicle_definition *vehicle_definition;
	real steering_maximum_angle;
	real maximum_throttle;
	real oversteer_minimum_angle;
	real_vector3d throttle;
	real oversteer_maximum_angle;
	real rotation_emergency_amount;
	real_vector3d stuck_direction;
	real maximum_stopping;
	real_vector3d facing_vector;
	real_vector3d movement_vector;
	real facing_angle;
	bool allow_movement;
	real destination_tolerance;
	real current_distance_sq;
	real immediate_stopping;

	if (!actor->control.moving || actor->control.movement_complete)
	{
		return;
	}

	angle_tolerance = _cosine30;
	facing_direction = NONE;
	allow_all_moving_turns = false;
	override_facing = actor->orders.move.override_movement_facing;

	match_assert(THIS_FILE, 48, actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying);

	vehicle = vehicle_get(actor->input.vehicle_index);
	vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	steering_maximum_angle = vehicle_definition->vehicle.ai_steering_max_angle;
	maximum_throttle = 1.0f;
	if (actor->control.path.destination_orders.scripted_speed != 0.0f)
	{
		maximum_throttle = actor->control.path.destination_orders.scripted_speed;
	}
	else if (vehicle_definition->vehicle.ai_max_throttle > 0.0f)
	{
		maximum_throttle = vehicle_definition->vehicle.ai_max_throttle;
	}
	oversteer_minimum_angle = vehicle_definition->vehicle.ai_oversteer_angle_lower_bound;
	oversteer_maximum_angle = vehicle_definition->vehicle.ai_oversteer_angle_upper_bound;
	rotation_emergency_amount = 0.0f;

	movement_vector = actor->control.moving_towards_vector;
	if (normalize3d(&movement_vector) == 0.0f)
	{
		movement_vector = actor->input.facing_vector;
	}

	if (vehicle_stuck(actor->input.vehicle_index, &stuck_direction))
	{
		actor->control.moving = false;
		actor->control.free_facing_vector = false;
		negate_vector3d(&stuck_direction, &actor->control.desired_facing_vector);
	}
	else
	{
		override_facing = _actor_facing_forward;
		allow_all_moving_turns = true;
	}

	if (!actor->orders.move.override_movement_direction)
	{
		real_vector3d instantaneous_rotation_vector;
		real_vector3d fake_movement_vector;
		real alpha;
		real instantaneous_rotation_emergency;

		if (!actor->control.moving)
		{
			scale_vector3d(&actor->input.facing_vector, 3.0f, &fake_movement_vector);
			movement_vector = fake_movement_vector;
			if (normalize3d(&movement_vector) == 0.0f)
			{
				movement_vector = actor->input.facing_vector;
			}
		}

		actor_move_vector_avoidance(actor_index, 1.0f, 1.0f, &movement_vector, &instantaneous_rotation_vector, &instantaneous_rotation_emergency);

		if (magnitude_squared3d(&instantaneous_rotation_vector) > magnitude_squared3d(&actor->control.vector_avoidance_rotation))
		{
			alpha = 0.3f;
		}
		else
		{
			alpha = 0.05f;
		}

		scale_vector3d(&actor->control.vector_avoidance_rotation, 1.0f - alpha, &actor->control.vector_avoidance_rotation);
		point_from_line3d((real_point3d const *)&actor->control.vector_avoidance_rotation, &instantaneous_rotation_vector, alpha, (real_point3d *)&actor->control.vector_avoidance_rotation);

		if (magnitude_squared3d(&actor->control.vector_avoidance_rotation) < _real_epsilon)
		{
			actor->control.vector_avoidance_rotation = *global_zero_vector3d;
		}

		actor->control.vector_avoidance_rotation_emergency_instantaneous = instantaneous_rotation_emergency;
		actor->control.vector_avoidance_rotation_emergency = (1.0f - alpha) * actor->control.vector_avoidance_rotation_emergency + instantaneous_rotation_emergency * alpha;

		if (actor->control.vector_avoidance_rotation_emergency < 0.001f)
		{
			actor->control.vector_avoidance_rotation_emergency = 0.0f;
		}

		if (actor->control.moving)
		{
			real_vector3d rotation_vector = actor->control.vector_avoidance_rotation;
			real rotation_angle_squared = magnitude_squared3d(&rotation_vector);

			if (rotation_angle_squared > _real_epsilon)
			{
				real rotation_angle = square_root(rotation_angle_squared);

				scale_vector3d(&rotation_vector, 1.0f / rotation_angle, &rotation_vector);
				rotate_vector_about_axis(&actor->control.moving_towards_vector, &rotation_vector, sine(rotation_angle), cosine(rotation_angle));
			}

			rotation_emergency_amount = actor->control.vector_avoidance_rotation_emergency;
		}
	}

	if (actor->orders.move.move_face_exactly)
	{
		actor->control.face_exactly = true;
	}

	facing_direction = _actor_facing_forward;
	facing_vector = *desired_movement_vector;
	if (normalize3d(&facing_vector) == 0.0f)
	{
		facing_vector = actor->input.facing_vector;
	}

	match_assert_valid_real_normal3d(THIS_FILE, 178, &facing_vector);

	facing_angle = dot_product3d(&facing_vector, &actor->input.facing_vector);
	allow_movement = false;

	if (allow_all_moving_turns || actor->output.movement_type == _actor_movement_type_flaming)
	{
		allow_movement = true;
	}
	else
	{
		allow_movement = facing_angle > angle_tolerance;
	}

	destination_tolerance = actor_destination_tolerance(actor_index);
	current_distance_sq = magnitude_squared3d(desired_movement_vector);
	*movement_complete = current_distance_sq < destination_tolerance * destination_tolerance;
	actor_get_stopping_distances(actor_index, &immediate_stopping, &maximum_stopping);

	if (!actor->control.path.destination_orders.keep_moving && immediate_stopping * immediate_stopping > current_distance_sq)
	{
		real current_distance = square_root(current_distance_sq);

		if (maximum_stopping + 0.05f < current_distance && immediate_stopping > maximum_stopping)
		{
			real throttle_fraction = (current_distance - maximum_stopping) / (immediate_stopping - maximum_stopping);

			maximum_throttle = MIN(maximum_throttle, throttle_fraction);
		}
		else
		{
			maximum_throttle = 0.0f;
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
			actor_move_calculate_free(true, &movement_vector, &facing_vector, &throttle);
			break;
		default:
			match_halt(THIS_FILE, 234);
			break;
		}

		maximum_throttle = PIN(maximum_throttle, -1.0f, 1.0f);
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

		if (facing_angle >= 1.0f)
		{
			current_angle = 0.0f;
		}
		else if (facing_angle <= -1.0f)
		{
			current_angle = _pi;
		}
		else
		{
			current_angle = arccosine(facing_angle);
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
		match_assert(THIS_FILE, 362, (facing_direction == _actor_facing_forward) || (facing_direction == _actor_facing_free));
	}

	*desired_facing_direction = facing_direction;
	*desired_facing_vector = facing_vector;
	*desired_throttle = throttle;
}
