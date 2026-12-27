/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actor_moving_flying_vehicle_obstacle_avoidance.h"
#include "ai/actor_moving_vehicle_nondirectional_flying.h"
#include "ai/actor_structures.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/character_definitions.h"
#include "ai/pathfinding_utilities.h"
#include "cseries/profile.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\ai\\actor_moving_vehicle_nondirectional_flying.cpp"

/* ---------- globals */

char *g_nondirectional_flying_movement_mode_names[k_nondirectional_flying_mode_count] =
{
	"none",
	"stop and turn",
	"move and turn",
	"move and turn independant",
};

static real const k_degrees_to_radians = _pi / 180.0f;
static real max_k = 0.5f;
static profile_section ai_moving_nondirectional_flying_section = { "ai_moving_nondirectional_flying", NONE, true };

/* ---------- public code */

void steering_control(
	long actor_index,
	long unit_index,
	real_vector3d *desired_facing,
	real urgency,
	real_vector3d *current_facing,
	real_vector3d *output_facing)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(unit_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, unit->definition_index);
	match_assert(THIS_FILE, 77, vehicle_properties);

	real_vector3d facing_vector = *desired_facing;
	facing_vector.k = 0.0f;
	real length2d = normalize3d(&facing_vector);

	real_vector2d facing2d;
	facing2d.i = current_facing->i;
	facing2d.j = current_facing->j;

	real_vector3d current_facing2d = *current_facing;
	current_facing2d.k = 0.0f;
	if (normalize3d(&current_facing2d) == 0.0f)
	{
		current_facing2d = *current_facing;
	}

	real yaw_angle;
	real pitch_angle;

	if (length2d > 0.0f && normalize2d(&facing2d) != 0.0f)
	{
		yaw_angle = signed_angle_between_vectors2d(&facing2d, (real_vector2d const *)&facing_vector);

		if (vehicle_properties->ai_oversteer_scale > 0.0f)
		{
			yaw_angle *= vehicle_properties->ai_oversteer_scale;
		}

		{
			real desired_absolute_pitch = angle_between_vectors3d(&facing_vector, desired_facing);
			if (desired_facing->k < 0.0f)
			{
				desired_absolute_pitch = -desired_absolute_pitch;
			}

			real current_absolute_pitch = angle_between_vectors3d(current_facing, &current_facing2d);
			if (current_facing->k < 0.0f)
			{
				current_absolute_pitch = -current_absolute_pitch;
			}

			pitch_angle = desired_absolute_pitch - current_absolute_pitch;
		}

		real steering_maximum_angle;
		if (vehicle_properties->ai_max_steering_trigger_angle > 0.0f)
		{
			steering_maximum_angle = k_degrees_to_radians * vehicle_properties->ai_max_steering_trigger_angle;
		}
		else
		{
			steering_maximum_angle = k_half_pi;
		}

		yaw_angle = PIN(yaw_angle, -steering_maximum_angle, steering_maximum_angle);
		pitch_angle = PIN(pitch_angle, -steering_maximum_angle, steering_maximum_angle);

		{
			real delta_angle = yaw_angle - actor->control.flying_turn.last_yaw_angle;
			real max_delta = 2.0f * _pi;
			if (vehicle_properties->ai_max_angle_delta > 0.0f)
			{
				max_delta = k_degrees_to_radians * vehicle_properties->ai_max_angle_delta;
			}

			if (delta_angle * actor->control.flying_turn.last_yaw_angle < 0.0f)
			{
				delta_angle = PIN(delta_angle, -max_delta, max_delta);
			}
			else
			{
				real pinned_delta = urgency * max_delta;
				delta_angle = PIN(delta_angle, -pinned_delta, pinned_delta);
			}

			yaw_angle = delta_angle + actor->control.flying_turn.last_yaw_angle;
		}

		{
			real delta_angle = pitch_angle - actor->control.flying_turn.last_pitch_angle;
			real max_delta = 2.0f * _pi;
			if (vehicle_properties->ai_max_angle_delta > 0.0f)
			{
				max_delta = k_degrees_to_radians * vehicle_properties->ai_max_angle_delta;
			}

			if (delta_angle * actor->control.flying_turn.last_pitch_angle < 0.0f)
			{
				delta_angle = PIN(delta_angle, -max_delta, max_delta);
			}
			else
			{
				real pinned_delta = urgency * max_delta;
				delta_angle = PIN(delta_angle, -pinned_delta, pinned_delta);
			}

			pitch_angle = delta_angle + actor->control.flying_turn.last_pitch_angle;
		}

		facing_vector = *current_facing;
		rotate_vector_about_axis(&facing_vector, global_up3d, sine(yaw_angle), cosine(yaw_angle));

		{
			real_vector3d right_vector;
			cross_product3d(&unit->object.forward, &unit->object.up, &right_vector);
			rotate_vector_about_axis(&facing_vector, &right_vector, sine(pitch_angle), cosine(pitch_angle));
		}
	}
	else
	{
		yaw_angle = 0.0f;
		pitch_angle = 0.0f;
		facing_vector = actor->input.facing_vector;
	}

	actor->control.flying_turn.current_yaw_angle = yaw_angle;
	actor->control.flying_turn.current_pitch_angle = pitch_angle;
	*output_facing = facing_vector;
}

void stationary_steering_control(
	long actor_index,
	long unit_index,
	real_vector3d *current_facing,
	real_vector3d *desired_facing,
	real_vector3d *output_facing)
{
	actor_datum *actor = actor_get(actor_index);
	real_vector3d facing_vector;

	if (actor->control.path.destination_orders.desired_facing_valid)
	{
		facing_vector = actor->control.path.destination_orders.desired_facing;
	}
	else if (actor->control.moving_forced_by_aiming)
	{
		facing_vector = actor->control.moving_forced_aim_direction;
	}
	else if (desired_facing != NULL)
	{
		facing_vector = *desired_facing;
	}
	else
	{
		facing_vector = actor->input.facing_vector;
	}

	facing_vector.k = 0.0f;
	if (normalize3d(&facing_vector) == 0.0f)
	{
		facing_vector = actor->input.facing_vector;
	}

	steering_control(actor_index, unit_index, &facing_vector, 1.0f, current_facing, output_facing);
}

void actor_move_calculate_nondirectional_flying_movement(
	long actor_index,
	long unit_index,
	real_vector3d const *desired_movement_vector,
	real_vector3d *desired_facing_vector,
	short *desired_facing_direction,
	real_vector3d *desired_throttle,
	bool *movement_thwarted,
	bool *at_destination,
	short iteration_index)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(unit_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, unit->definition_index);

	profile_enter(ai_moving_nondirectional_flying_section);
	{
		real_vector2d facing2d;
		real vector_avoidance_throttle_scale;
		real_vector3d avoidance_throttle;
		real current_distance2d;
		real_vector3d facing_vector;
		real_vector3d movement_vector;
		real pathfinding_radius;
		real near_destination_tolerance;
		real_vector2d movement_vector2d;
		real current_distance;
		real_point3d destination;
		short movement_mode;
		real avoidance_urgency;
		bool forward;
		real_vector2d left_vector;
		real_point3d position;
		real_vector3d throttle;
		bool last_step;
		real_vector3d ideal_facing_vector;

		movement_mode = NONE;
		forward = true;
		last_step = false;
		actor->control.free_facing_vector = false;

		if (iteration_index == 0)
		{
			actor->control.flying_turn.last_yaw_angle = actor->control.flying_turn.current_yaw_angle;
			actor->control.flying_turn.last_pitch_angle = actor->control.flying_turn.current_pitch_angle;
			actor->control.flying_turn.last_throttle = actor->control.flying_turn.current_throttle;
		}

		if (actor->input.root_vehicle_index == NONE)
		{
			actor->output.movement_type = actor_get_movement_type(actor_index);
		}

		facing_vector = actor->input.facing_vector;
		throttle = *global_zero_vector3d;
		avoidance_throttle = *global_zero_vector3d;
		object_get_origin(unit_index, &position);
		movement_vector = *desired_movement_vector;
		current_distance = normalize3d(&movement_vector);

		if (vehicle_properties == NULL)
		{
			actor->control.flying_turn.servo_to_target = false;
			goto done;
		}

		if (!actor->control.moving || *at_destination)
		{
			actor->control.flying_turn.finished_turn = true;
			actor->control.flying_turn.servo_to_target = false;
			stationary_steering_control(actor_index, unit_index, &actor->input.facing_vector, NULL, &facing_vector);
			goto done;
		}

		{
			bool next_step_valid;
			real_vector3d next_step_direction;

			if (actor_moving_vehicle_test_destination(actor_index, unit_index, &position, current_distance, &last_step, &next_step_valid, &next_step_direction))
			{
				actor->control.flying_turn.finished_turn = true;
				actor->control.flying_turn.servo_to_target = false;
				*at_destination = true;
				stationary_steering_control(actor_index, unit_index, &actor->input.facing_vector, NULL, &facing_vector);
				goto done;
			}
		}

		actor_find_pathfinding_location(actor_index);
		point_from_line3d(&position, desired_movement_vector, 1.0f, &destination);

		movement_vector2d = *(real_vector2d const *)desired_movement_vector;
		current_distance2d = normalize2d(&movement_vector2d);

		facing2d = *(real_vector2d const *)&actor->input.facing_vector;
		normalize2d(&facing2d);

		left_vector.i = -facing2d.j;
		left_vector.j = facing2d.i;

		near_destination_tolerance = vehicle_properties->ai_decel_distance / 2.0;

		if (vehicle_properties->ai_pathfinding_radius <= 0.0f)
		{
			pathfinding_radius = unit->object.bounding_sphere_radius;
		}
		else
		{
			pathfinding_radius = vehicle_properties->ai_pathfinding_radius;
		}

		vector_avoidance_throttle_scale = 1.0f;

		if (actor->control.flying_turn.servo_to_target)
		{
			real facing_angle = dot_product2d(&movement_vector2d, &facing2d);
			if (facing_angle < 0.99 || (!actor->control.path.destination_orders.keep_moving && current_distance2d < near_destination_tolerance))
			{
				forward = false;
			}
			else
			{
				forward = true;
			}
		}
		else
		{
			bool left = dot_product2d(&left_vector, (real_vector2d const *)desired_movement_vector) > 0.0f;
			real turning_radius = vehicle_properties->ai_turning_radius;
			real_point2d center;

			if (left)
			{
				point_from_line2d((real_point2d const *)&position, &left_vector, turning_radius, &center);
			}
			else
			{
				point_from_line2d((real_point2d const *)&position, &left_vector, -turning_radius, &center);
			}

			if (distance2d(&center, (real_point2d const *)&destination) < turning_radius
				&& (actor->control.flying_turn.movement_mode != _movement_mode_move_and_turn || !actor->control.path.destination_orders.keep_moving))
			{
				forward = false;
			}
			else if (!actor->control.path.destination_orders.keep_moving && current_distance2d < near_destination_tolerance)
			{
				forward = false;
			}
			else if (dot_product2d(&facing2d, (real_vector2d const *)desired_movement_vector) > 0.0f)
			{
				forward = true;
			}
			else
			{
				real_vector2d center_to_destination;
				vector_from_points2d((real_point2d const *)&center, (real_point2d const *)&destination, &center_to_destination);
				bool destination_left = dot_product2d(&center_to_destination, &left_vector) > 0.0f;
				if (!left)
				{
					destination_left = !destination_left;
				}
				if (destination_left)
				{
					forward = true;
				}
				else
				{
					forward = false;
				}
			}
		}

		facing_vector = *desired_movement_vector;

		if (current_distance2d < vehicle_properties->ai_sideslip_distance
			|| !forward
			|| actor->control.path.destination_orders.desired_facing_valid
			|| actor->control.moving_forced_by_aiming)
		{
			movement_mode = _movement_mode_move_and_turn_independant;
			actor->control.flying_turn.finished_turn = false;
			actor->control.flying_turn.servo_to_target = true;

			if (current_distance2d < pathfinding_radius)
			{
				facing_vector = actor->input.facing_vector;
			}

			actor_moving_nondirectional_flying_vector_avoidance(
				actor_index,
				unit_index,
				&facing_vector,
				&avoidance_throttle,
				&vector_avoidance_throttle_scale,
				&avoidance_urgency,
				false);
		}
		else
		{
			bool successful_avoidance = actor_moving_nondirectional_flying_vector_avoidance(
				actor_index,
				unit_index,
				&facing_vector,
				&avoidance_throttle,
				&vector_avoidance_throttle_scale,
				&avoidance_urgency,
				true);

			if (!successful_avoidance)
			{
				movement_mode = _movement_mode_move_and_turn_independant;
				actor->control.flying_turn.finished_turn = false;
				actor->control.flying_turn.servo_to_target = true;
			}
			else
			{
				movement_mode = _movement_mode_move_and_turn;
				actor->control.flying_turn.finished_turn = false;

				if (!actor->control.path.destination_orders.keep_moving && current_distance2d < vehicle_properties->ai_decel_distance)
				{
					facing_vector.k = facing_vector.k * (1.0f - ((vehicle_properties->ai_decel_distance - current_distance2d)
						/ (vehicle_properties->ai_decel_distance - near_destination_tolerance) < 1.0f
						? (vehicle_properties->ai_decel_distance - current_distance2d)
							/ (vehicle_properties->ai_decel_distance - near_destination_tolerance)
						: 1.0f));
				}

				if (normalize3d(&facing_vector) > 0.0f && fabs(facing_vector.k) > max_k)
				{
					real base_length = square_root(1.0f - SQR(max_k));
					if (normalize2d((real_vector2d *)&facing_vector) > 0.0f)
					{
						scale_vector2d((real_vector2d *)&facing_vector, base_length, (real_vector2d *)&facing_vector);
						facing_vector.k = PIN(facing_vector.k, -max_k, max_k);
					}
				}
			}

			if (normalize3d(&facing_vector) == 0.0f)
			{
				facing_vector = actor->input.facing_vector;
			}
		}

		{
			real urgency = 0.0f;

			if (movement_mode == _movement_mode_move_and_turn)
			{
				if (actor->orders.move.scripted_turn_urgency != 0.0f)
				{
					urgency = actor->orders.move.scripted_turn_urgency;
				}
				else
				{
					real current_distance2d_squared = SQR(current_distance2d);
					real distance_urgency = SQR(vehicle_properties->ai_decel_distance / 2.0f) / MAX(current_distance2d_squared, 0.001f) * 0.5f;
					real angle_urgency = (1.0f - MAX(dot_product2d(&movement_vector2d, &facing2d), 0.0f)) * 0.5f;
					urgency = 4.0f * distance_urgency * angle_urgency;
				}

				urgency = PIN(urgency, 0.05f, 1.0f);
				urgency = MAX(urgency, avoidance_urgency);
			}
			else if (movement_mode == _movement_mode_stop_and_turn)
			{
				urgency = 1.0f;
			}

			ideal_facing_vector = facing_vector;

			if (movement_mode == _movement_mode_move_and_turn_independant)
			{
				stationary_steering_control(actor_index, unit_index, &actor->input.facing_vector, &facing_vector, &facing_vector);
			}
			else
			{
				steering_control(actor_index, unit_index, &facing_vector, urgency, &actor->input.facing_vector, &facing_vector);
			}

			actor->control.flying_turn.urgency = urgency;
		}

		if (movement_mode == _movement_mode_stop_and_turn)
		{
			*movement_thwarted = false;
			actor->control.flying_turn.servo_to_target = true;
		}
		else
		{
			real throttle_scale = vehicle_properties->ai_max_throttle;
			real_vector2d ideal_facing_vector2d = *(real_vector2d const *)&ideal_facing_vector;
			normalize2d(&ideal_facing_vector2d);

			throttle_scale *= actor_moving_vehicle_desired_speed(
				actor_index,
				unit_index,
				(real_point2d const *)&position,
				&movement_vector2d,
				&ideal_facing_vector2d,
				&facing2d,
				NULL,
				current_distance,
				movement_mode != _movement_mode_move_and_turn);

			actor_move_calculate_free(actor_index, true, &movement_vector, &actor->input.facing_vector, &throttle);

			if (movement_mode == _movement_mode_move_and_turn)
			{
				actor->control.flying_turn.servo_to_target = false;
				throttle.i = 1.0f;
				throttle.j = 0.0f;

				if (current_distance2d < vehicle_properties->ai_decel_distance)
				{
					throttle.k *= ((vehicle_properties->ai_decel_distance - current_distance2d)
						/ (vehicle_properties->ai_decel_distance - near_destination_tolerance) < 1.0f
						? (vehicle_properties->ai_decel_distance - current_distance2d)
							/ (vehicle_properties->ai_decel_distance - near_destination_tolerance)
						: 1.0f);
				}
				else
				{
					throttle.k = 0.0f;
				}

				*movement_thwarted = false;
			}

			throttle_scale = MIN(throttle_scale, vector_avoidance_throttle_scale);
			scale_vector3d(&throttle, throttle_scale, &throttle);

			if (vehicle_properties->theoretical_max_speed > 0.0f)
			{
				real_vector3d velocity;
				real delta_i;
				real delta_j;
				real_vector3d left;
				real delta_k;

				cross_product3d(&unit->object.up, &actor->input.facing_vector, &left);

				velocity.i = dot_product3d(&unit->object.translational_velocity, &actor->input.facing_vector);
				velocity.j = dot_product3d(&unit->object.translational_velocity, &left);
				velocity.k = dot_product3d(&unit->object.translational_velocity, &unit->object.up);

				delta_i = throttle.i - velocity.i / vehicle_properties->theoretical_max_speed;
				delta_j = throttle.j - velocity.j / vehicle_properties->theoretical_max_speed;
				delta_k = throttle.k - velocity.k / vehicle_properties->theoretical_max_speed;

				throttle.i += vehicle_properties->throttle_error_scale * square_root(abs(delta_i)) * (real)(delta_i < 0.0f ? -1 : 1);
				throttle.j += vehicle_properties->throttle_error_scale * square_root(abs(delta_j)) * (real)(delta_j < 0.0f ? -1 : 1);
				throttle.k += vehicle_properties->throttle_error_scale * square_root(abs(delta_k)) * (real)(delta_k < 0.0f ? -1 : 1);
			}

			add_vectors3d(&throttle, &avoidance_throttle, &throttle);
			actor_moving_fix_throttle(unit_index, &facing_vector, &throttle);
			scale_vector3d(&throttle, 1.0f - vehicle_properties->throttle_blending, &throttle);

			{
				real_vector3d temp_vector;
				scale_vector3d(&actor->control.flying_turn.last_throttle, vehicle_properties->throttle_blending, &temp_vector);
				add_vectors3d(&throttle, &temp_vector, &throttle);
			}

			throttle.i = PIN(throttle.i, -1.0f, 1.0f);
			throttle.j = PIN(throttle.j, -1.0f, 1.0f);
			throttle.k = PIN(throttle.k, -1.0f, 1.0f);
		}

		if (actor->orders.move.smart_boost
			&& actor->control.moving
			&& !unit_is_busy(unit_index)
			&& current_distance > 0.0f
			&& (movement_mode == _movement_mode_move_and_turn || movement_mode == _movement_mode_move_and_turn_independant))
		{
			real_vector3d velocity;
			object_get_velocities(actor->meta.unit_index, &velocity, NULL);

			if (normalize3d(&velocity) > 0.0f)
			{
				real dot = dot_product3d(&movement_vector, &velocity);
				if (dot > 0.85f)
				{
					actor_unit_control_boost(actor_index, true);
				}
			}
		}

		actor->control.flying_turn.movement_mode = movement_mode;

done:
		if (*at_destination
			&& !last_step
			&& actor->control.path.destination_orders.destination_type == _destination_perch)
		{
			actor->control.path.destination_orders.firing_position.hit_waypoint = true;
		}

		actor->control.flying_turn.current_throttle = throttle;
		*desired_facing_direction = _actor_facing_forward;
		*desired_facing_vector = facing_vector;
		*desired_throttle = throttle;
	}
	profile_exit(ai_moving_nondirectional_flying_section);
}

void debug_nondirectional_flying_turn_info(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short movement_mode = actor->control.flying_turn.movement_mode;

	if (movement_mode >= 0 && movement_mode < k_nondirectional_flying_mode_count)
	{
		csnzprintf(temporary, sizeof(temporary), "Yaw: %f", actor->control.flying_turn.last_yaw_angle);
		render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_green);
		csnzprintf(temporary, sizeof(temporary), "Urgency: %f", actor->control.flying_turn.urgency);
		render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_green);
		render_debug_string_at_point(ai_debug_drawstack(), g_nondirectional_flying_movement_mode_names[movement_mode], global_real_argb_green);
	}

	debug_nondirectional_flying_vector_avoidance(actor_index);
}
