/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actor_moving_vehicle_nondirectional_flying.h"
#include "ai/actor_structures.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "render/old_render_debug.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "\\prophets\\source\\ai\\actor_moving_vehicle_nondirectional_flying.cpp"

/* ---------- globals */

char *g_movement_mode_names[k_nondirectional_flying_mode_count] =
{
	"none",
	"stop and turn",
	"move and turn",
	"move and turn independant",
};

static real const k_rad = 0.01745329238474369f;

/* ---------- public code */

void actor_move_calculate_nondirectional_flying_movement(long actor_index, real_vector3d const *desired_movement_vector, real_vector3d *desired_facing_vector, short *desired_facing_direction, real_vector3d *desired_throttle, bool *movement_thwarted, bool *movement_complete)
{
	actor_datum *actor = actor_get(actor_index);
	real_point3d destination;
	real current_distance;
	short movement_mode = NONE;
	bool forward = true;
	vehicle_datum *vehicle;
	vehicle_definition *vehicle_definition;
	real_vector2d facing2d;
	real_vector3d facing_vector;
	real current_distance2d;
	real_vector3d movement_vector;
	real_vector2d movement_vector2d;
	real current_distance_sq;
	real near_destination_tolerance;
	real_vector2d left_vector;
	real_point3d position;
	real_vector3d throttle;

	actor->control.free_facing_vector = false;

	if (!actor->control.moving || actor->control.movement_complete)
	{
		actor->control.flying_turn.finished_turn = true;

		if (actor->control.path.destination_orders.desired_facing_valid)
		{
			facing_vector = actor->control.path.destination_orders.desired_facing;
		}
		else
		{
			facing_vector = actor->input.facing_vector;
		}

		facing_vector.k = 0.0f;
		if (normalize3d(&facing_vector) == 0.0f)
		{
			facing_vector.k = 1.0f;
		}

		*desired_facing_vector = facing_vector;
		return;
	}

	match_assert(THIS_FILE, 133, actor->input.vehicle_index != NONE);
	match_assert(THIS_FILE, 134, actor->input.vehicle_driver_type == _actor_vehicle_driver_nondirectional_flying);

	vehicle = vehicle_get(actor->input.vehicle_index);
	vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	actor_find_pathfinding_location(actor_index);
	current_distance_sq = magnitude_squared3d(desired_movement_vector);
	object_get_origin(actor->input.vehicle_index, &position);
	point_from_line3d(&position, desired_movement_vector, 1.0f, &destination);

	movement_vector = *desired_movement_vector;
	current_distance = normalize3d(&movement_vector);

	movement_vector2d = *(real_vector2d const *)desired_movement_vector;
	current_distance2d = normalize2d(&movement_vector2d);

	facing2d = *(real_vector2d const *)&actor->input.facing_vector;
	normalize2d(&facing2d);

	left_vector.i = -facing2d.j;
	left_vector.j = facing2d.i;

	near_destination_tolerance = vehicle_definition->vehicle.ai_decel_distance / 2.0;

	if (actor->control.flying_turn.servo_to_target)
	{
		real facing_angle = dot_product2d(&movement_vector2d, &facing2d);

		if (facing_angle < 0.95)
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
		real turning_radius = vehicle_definition->vehicle.ai_turning_radius;
		real_point2d center;

		if (left)
		{
			point_from_line2d((real_point2d const *)&position, &left_vector, turning_radius, &center);
		}
		else
		{
			point_from_line2d((real_point2d const *)&position, &left_vector, -turning_radius, &center);
		}

		if (distance2d(&center, (real_point2d const *)&destination) < turning_radius &&
			(actor->control.flying_turn.movement_mode != _movement_mode_move_and_turn || !actor->control.path.destination_orders.keep_moving))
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
			bool destination_left;

			vector_from_points2d(&center, (real_point2d const *)&destination, &center_to_destination);
			destination_left = dot_product2d(&center_to_destination, &left_vector) > 0.0f;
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

	if (!actor->control.path.destination_orders.keep_moving &&
		current_distance2d < vehicle_definition->vehicle.ai_decel_distance &&
		(!forward || actor->control.path.destination_orders.desired_facing_valid))
	{
		movement_mode = _movement_mode_move_and_turn_independant;
		actor->control.flying_turn.finished_turn = false;

		if (actor->control.path.destination_orders.desired_facing_valid)
		{
			facing_vector = actor->control.path.destination_orders.desired_facing;
		}
		else
		{
			facing_vector = actor->input.facing_vector;
		}
		facing_vector.k = 0.0f;
	}
	else if (forward)
	{
		movement_mode = _movement_mode_move_and_turn;
		facing_vector = *desired_movement_vector;
		actor->control.flying_turn.finished_turn = false;

		if (!actor->control.path.destination_orders.keep_moving && current_distance2d < vehicle_definition->vehicle.ai_decel_distance)
		{
			facing_vector.k *= 1.0f - (vehicle_definition->vehicle.ai_decel_distance - current_distance2d) / (vehicle_definition->vehicle.ai_decel_distance - near_destination_tolerance);
		}
	}
	else
	{
		movement_mode = _movement_mode_stop_and_turn;
		facing_vector = *desired_movement_vector;
		facing_vector.k = 0.0f;
	}

	if (normalize3d(&facing_vector) == 0.0f)
	{
		facing_vector = actor->input.facing_vector;
	}

	if (movement_mode == _movement_mode_stop_and_turn)
	{
		*movement_thwarted = false;
		throttle = *global_zero_vector3d;
		actor->control.flying_turn.servo_to_target = true;
	}
	else
	{
		real throttle_scale = vehicle_definition->vehicle.ai_max_throttle;

		if (!actor->control.path.destination_orders.keep_moving && current_distance < vehicle_definition->vehicle.ai_decel_distance)
		{
			real min_throttle_scale_goal = vehicle_definition->vehicle.ai_min_throttle_scale_goal;

			throttle_scale *= ((1.0f - min_throttle_scale_goal) * current_distance / vehicle_definition->vehicle.ai_decel_distance) + min_throttle_scale_goal;
		}

		if (actor->control.path.destination_orders.scripted_speed != 0.0f && actor->control.path.destination_orders.scripted_speed < throttle_scale)
		{
			throttle_scale = actor->control.path.destination_orders.scripted_speed;
		}

		actor_move_calculate_free(true, &movement_vector, &facing_vector, &throttle);

		if (movement_mode == _movement_mode_move_and_turn)
		{
			actor->control.flying_turn.servo_to_target = false;
			throttle.j = 0.0f;
			*movement_thwarted = false;
		}

		scale_vector2d((real_vector2d *)&throttle, throttle_scale, (real_vector2d *)&throttle);
		throttle.i = PIN(throttle.i, -1.0f, 1.0f);
		throttle.j = PIN(throttle.j, -1.0f, 1.0f);
		throttle.k = PIN(throttle.k, -1.0f, 1.0f);
	}

	actor->control.flying_turn.movement_mode = movement_mode;

	if (movement_mode == _movement_mode_move_and_turn)
	{
		real_vector3d left_vector3d;
		real up_dot;
		real_vector3d facing_up;

		set_real_vector3d(&left_vector3d, left_vector.i, left_vector.j, 0.0f);
		up_dot = dot_product3d(global_up3d, &facing_vector);
		scale_vector3d(global_up3d, up_dot, &facing_up);
		facing_vector.k = 0.0f;
		normalize3d(&facing_vector);

		if (normalize3d(&facing_vector) != 0.0f)
		{
			real yaw_angle = signed_angle_between_vectors2d(&facing2d, (real_vector2d const *)&facing_vector);
			real urgency;
			real delta_angle;

			if (actor->orders.move.scripted_turn_urgency != 0.0f)
			{
				urgency = actor->orders.move.scripted_turn_urgency;
			}
			else
			{
				real distance_urgency = ((vehicle_definition->vehicle.ai_decel_distance / 2.0f) * (vehicle_definition->vehicle.ai_decel_distance / 2.0f)) / (current_distance2d * current_distance2d) * 0.5f;
				real angle_urgency = (1.0f - MAX(dot_product2d(&movement_vector2d, &facing2d), 0.0f)) * 0.5f;

				urgency = 4.0f * distance_urgency * angle_urgency;
			}

			urgency = PIN(urgency, 0.05f, 1.0f);
			yaw_angle = PIN(yaw_angle, -k_half_pi, k_half_pi);
			delta_angle = yaw_angle - actor->control.flying_turn.last_yaw_angle;

			if (delta_angle * actor->control.flying_turn.last_yaw_angle < 0.0f)
			{
				delta_angle = PIN(delta_angle, -k_rad * 3.0f, k_rad * 3.0f);
			}
			else
			{
				real pinned_delta = urgency * k_rad * 3.0f;

				delta_angle = PIN(delta_angle, -pinned_delta, pinned_delta);
			}

			yaw_angle = delta_angle + actor->control.flying_turn.last_yaw_angle;

			match_assert(THIS_FILE, 493, fabs(yaw_angle) < 10.0f);
			set_real_vector3d(&facing_vector, facing2d.i, facing2d.j, 0.0f);
			rotate_vector_about_axis(&facing_vector, global_up3d, sine(yaw_angle), cosine(yaw_angle));
			match_assert(THIS_FILE, 499, fabs(yaw_angle) < 10.0f);

			actor->control.flying_turn.urgency = urgency;
			actor->control.flying_turn.last_yaw_angle = yaw_angle;
		}

		add_vectors3d(&facing_vector, &facing_up, &facing_vector);
		if (normalize3d(&facing_vector) == 0.0f)
		{
			facing_vector = actor->input.facing_vector;
		}
	}
	else
	{
		actor->control.flying_turn.last_yaw_angle = 0.0f;

		if (dot_product3d(&actor->input.facing_vector, &facing_vector) < 0.0f)
		{
			unit_datum *unit = unit_get(actor->input.vehicle_index);
			bool left;
			real_vector3d left_vector3d;
			real_vector3d facing_up;
			real up_dot;

			cross_product3d(&unit->object.up, &actor->input.facing_vector, &left_vector3d);
			normalize3d(&left_vector3d);
			up_dot = dot_product3d(&facing_vector, &unit->object.up);
			left = dot_product3d(&left_vector3d, &facing_vector) > 0.0f;

			if (left)
			{
				facing_vector = left_vector3d;
			}
			else
			{
				scale_vector3d(&left_vector3d, -1.0f, &facing_vector);
			}

			scale_vector3d(&unit->object.up, up_dot, &facing_up);
			add_vectors3d(&facing_vector, &facing_up, &facing_vector);
			if (normalize3d(&facing_vector) == 0.0f)
			{
				facing_vector = actor->input.facing_vector;
			}
		}
	}

	*desired_facing_direction = _actor_facing_forward;
	*desired_facing_vector = facing_vector;
	*desired_throttle = throttle;
}

void debug_nondirectional_flying_turn_info(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short movement_mode = actor->control.flying_turn.movement_mode;

	if (movement_mode >= 0 && movement_mode < k_nondirectional_flying_mode_count)
	{
		csprintf(temporary, "Yaw: %f", actor->control.flying_turn.last_yaw_angle);
		OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_green);
		csprintf(temporary, "Urgency: %f", actor->control.flying_turn.urgency);
		OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_green);
		OLD_render_debug_string_at_point(ai_debug_drawstack(), g_movement_mode_names[movement_mode], global_real_argb_green);
	}
}
