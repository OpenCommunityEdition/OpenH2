/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actor_moving_flying_vehicle_obstacle_avoidance.h"
#include "ai/actor_moving_vehicle_directional_flying.h"
#include "ai/actor_moving_vehicle_nondirectional_flying.h"
#include "ai/actors.h"
#include "ai/character_definitions.h"
#include "ai/pathfinding_utilities.h"
#include "cseries/profile.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "units/units.h"

/* ---------- globals */

static profile_section ai_moving_directional_flying_section = { "ai_moving_directional_flying", NONE, true };

/* ---------- public code */

void actor_move_calculate_directional_flying_movement(
	long actor_index,
	long unit_index,
	real_vector3d *desired_movement_vector,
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

	profile_enter(ai_moving_directional_flying_section);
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
		real avoidance_urgency;
		real_vector2d left_vector;
		real_point3d position;
		real_vector3d throttle;
		short movement_mode = NONE;
		bool last_step = false;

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
		}
		else
		{
			if (!actor->control.moving || *at_destination)
			{
				scale_vector3d(&actor->input.facing_vector, 2.0f, desired_movement_vector);
			}

			{
				bool next_step_valid;
				real_vector3d next_step_direction;

				if (actor_moving_vehicle_test_destination(actor_index, unit_index, &position, current_distance, &last_step, &next_step_valid, &next_step_direction))
				{
					*at_destination = true;
					scale_vector3d(&actor->input.facing_vector, 2.0f, desired_movement_vector);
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
			facing_vector = *desired_movement_vector;

			{
				bool successful_avoidance = actor_moving_nondirectional_flying_vector_avoidance(
					actor_index,
					unit_index,
					&facing_vector,
					&avoidance_throttle,
					&vector_avoidance_throttle_scale,
					&avoidance_urgency,
					true);

				if (successful_avoidance)
				{
				}
			}

			if (normalize3d(&facing_vector) == 0.0f)
			{
				facing_vector = actor->input.facing_vector;
			}

			real_vector3d ideal_facing_vector;
			{
				real urgency = 0.0f;

				{
					real min_urgency = 0.05f;

					if (actor->orders.move.scripted_turn_urgency != 0.0f)
					{
						urgency = actor->orders.move.scripted_turn_urgency;
					}
					else
					{
						real current_distance2d_squared = current_distance2d * current_distance2d;
						real distance_urgency = ((vehicle_properties->ai_decel_distance / 2.0f) * (vehicle_properties->ai_decel_distance / 2.0f)) / MAX(current_distance2d_squared, 0.001f) * 0.5f;
						real angle_urgency = (1.0f - MAX(dot_product2d(&movement_vector2d, &facing2d), 0.0f)) * 0.5f;
						urgency = 4.0f * distance_urgency * angle_urgency;
					}

					if (vehicle_properties->min_urgency > min_urgency)
					{
						min_urgency = vehicle_properties->min_urgency;
					}
					urgency = PIN(urgency, min_urgency, 1.0f);
				}

				urgency = MAX(urgency, avoidance_urgency);

				ideal_facing_vector = facing_vector;
				steering_control(actor_index, unit_index, &facing_vector, urgency, &actor->input.facing_vector, &facing_vector);
				actor->control.flying_turn.urgency = urgency;
			}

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
					false);

				throttle.i = 1.0f;
				throttle.j = 0.0f;
				throttle.k = 0.0f;
				*movement_thwarted = false;
				throttle_scale = MIN(throttle_scale, vector_avoidance_throttle_scale);
				scale_vector3d(&throttle, throttle_scale, &throttle);

				if (vehicle_properties->theoretical_max_speed > 0.0f)
				{
					real_vector3d velocity;
					velocity.i = dot_product3d(&unit->object.translational_velocity, &actor->input.facing_vector);
					real speed_error = throttle.i - velocity.i / vehicle_properties->theoretical_max_speed;
					throttle.i += square_root(abs(speed_error)) * vehicle_properties->throttle_error_scale * (speed_error < 0.0f ? -1 : 1);
				}

				add_vectors3d(&throttle, &avoidance_throttle, &throttle);
				scale_vector3d(&throttle, 1.0f - vehicle_properties->throttle_blending, &throttle);

				{
					real_vector3d last_throttle;
					scale_vector3d(&actor->control.flying_turn.last_throttle, vehicle_properties->throttle_blending, &last_throttle);
					add_vectors3d(&throttle, &last_throttle, &throttle);
				}

				throttle.i = PIN(throttle.i, -1.0f, 1.0f);
				throttle.j = PIN(throttle.j, -1.0f, 1.0f);
				throttle.k = PIN(throttle.k, -1.0f, 1.0f);
			}

			actor->control.flying_turn.movement_mode = movement_mode;
		}

		actor->control.flying_turn.current_throttle = throttle;
		*desired_facing_direction = _actor_facing_forward;
		*desired_facing_vector = facing_vector;
		*desired_throttle = throttle;
	}
	profile_exit(ai_moving_directional_flying_section);
}
