/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actor_moving_vehicle_directional_ground.h"
#include "ai/actor_moving_vehicle_nondirectional_ground.h"
#include "ai/actor_structures.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/path.h"
#include "ai/path_obstacles.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "render/old_render_debug.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "\\prophets\\source\\ai\\actor_moving_vehicle_nondirectional_ground.cpp"

enum
{
	_ghost_mode_move_and_turn_independant = 0,
	_ghost_mode_direct_to_target,
	k_ghost_mode_count
};

/* ---------- globals */

char *g_ghost_mode_names[k_ghost_mode_count] =
{
	"move and turn independant",
	"direct to target",
};

static real const k_rad = 0.01745329238474369f;

/* ---------- public code */

void actor_move_calculate_nondirectional_ground_movement(long actor_index, real_vector3d const *desired_movement_vector, real_vector3d *desired_facing_vector, short *desired_facing_direction, real_vector3d *desired_throttle, bool *movement_thwarted, bool *movement_complete)
{
	real_vector3d facing_vector;
	actor_datum *actor = actor_get(actor_index);
	real angle_tolerance = _cosine30;
	bool allow_all_moving_turns = false;
	bool vehicle_jump_control = false;
	real free_dist = 0.0f;
	short movement_mode = NONE;
	obstacles *obstacles = NULL;
	vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	bool next_step_valid = false;
	bool last_step = true;
	path_result *path;
	real_point3d position;
	real_vector3d current_facing_vector;
	real_vector3d free_throttle;
	real_vector3d next_step_direction;
	real_vector3d throttle;
	real distance;
	real facing_angle;
	bool normal_movement;

	free_dist = vehicle_definition->vehicle.ai_sideslip_distance;
	path = &actor->control.path.path;

	if (vehicle->vehicle.airborne_ticks > 0)
	{
		vehicle_jump_control = true;
		actor->control.moving = false;
		actor->control.free_facing_vector = true;
	}
	else if (vehicle->vehicle.hover < 0.7f)
	{
		vehicle_jump_control = true;
		if (vehicle->object.up.k < 0.8f)
		{
			real_vector3d up = vehicle->object.up;

			up.k = 0.0f;
			if (normalize3d(&up) > 0.0f)
			{
				actor->control.moving = true;
				scale_vector3d(&up, 3.0f, &actor->control.moving_towards_vector);
			}
			else
			{
				actor->control.moving = false;
			}
		}
	}

	if (!actor->control.moving || actor->control.movement_complete)
	{
		actor->control.hovering_turn.last_throttle_scale = 0.0f;
	}
	else
	{
		object_get_origin(actor->input.vehicle_index, &position);

		current_facing_vector = actor->input.facing_vector;
		current_facing_vector.k = 0.0f;
		if (normalize3d(&current_facing_vector) == 0.0f)
		{
			current_facing_vector = *global_forward3d;
		}

		if (actor->orders.move.move_face_exactly)
		{
			actor->control.face_exactly = true;
		}

		distance = magnitude3d(desired_movement_vector);

		if (actor_moving_vehicle_test_destination(actor_index, &position, distance, &last_step, &next_step_valid, &next_step_direction))
		{
			actor->control.hovering_turn.last_throttle_scale = 0.0f;
			*movement_complete = true;
		}
		else
		{
			bool forced_by_aiming;

			if (next_step_valid)
			{
				next_step_direction.k = 0.0f;
				if (normalize3d(&next_step_direction) == 0.0f)
				{
					next_step_valid = false;
				}
			}

			if (distance > 0.8f)
			{
				angle_tolerance = 0.0f;
			}

			forced_by_aiming = actor->control.moving_forced_by_aiming;
			if (forced_by_aiming)
			{
				real dot_product = dot_product2d((real_vector2d const *)&actor->control.moving_forced_aim_direction, (real_vector2d const *)desired_movement_vector);

				dot_product /= distance;
				if (dot_product > 0.5)
				{
					forced_by_aiming = false;
				}
			}

			if (forced_by_aiming || (distance < free_dist && actor->control.path.destination_orders.desired_facing_valid))
			{
				real_vector3d movement_vector = *desired_movement_vector;

				movement_mode = _ghost_mode_move_and_turn_independant;

				if (forced_by_aiming)
				{
					facing_vector = actor->control.moving_forced_aim_direction;
				}
				else if (actor->control.path.destination_orders.desired_facing_valid)
				{
					facing_vector = actor->control.path.destination_orders.desired_facing;
				}
				else
				{
					match_assert(THIS_FILE, 199, false);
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

				actor_move_calculate_free(false, &movement_vector, &current_facing_vector, &free_throttle);
			}
			else
			{
				facing_vector = *desired_movement_vector;
				facing_vector.k = 0.0f;
				if (normalize3d(&facing_vector) == 0.0f)
				{
					facing_vector = actor->input.facing_vector;
				}
				movement_mode = _ghost_mode_direct_to_target;
			}

			match_assert_valid_real_normal3d(THIS_FILE, 225, &facing_vector);

			facing_angle = dot_product3d(&facing_vector, &actor->input.facing_vector);
			normal_movement = true;

			if (allow_all_moving_turns || actor->output.movement_type == _actor_movement_type_flaming)
			{
				normal_movement = true;
			}
			else if (movement_mode == _ghost_mode_move_and_turn_independant)
			{
				actor_find_pathfinding_location(actor_index);

				if (actor->input.pathfinding_surface_index != NONE)
				{
					real_vector3d current_movement_vector;

					set_real_vector3d(&current_movement_vector, actor->input.facing_vector.i, actor->input.facing_vector.j, actor->input.facing_vector.k);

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

				normal_movement = facing_angle > angle_tolerance;
			}

			obstacles = &g_obstacles_cache;
			if (actor->orders.move.ignore_obstacles)
			{
				obstacles = NULL;
			}
			else
			{
				obstacles_new(obstacles);
				obstacles_get_discs_in_sphere(obstacles, &position, 20.0f, desired_movement_vector, actor->input.vehicle_index, NONE);
				obstacles_recompute(obstacles, vehicle_definition->vehicle.ai_pathfinding_radius);
			}

			{
				real yaw_angle = signed_angle_between_vectors2d((real_vector2d const *)&current_facing_vector, (real_vector2d const *)&facing_vector);
				real rounding_correction = 0.0f;
				real steering_maximum_angle;

				if (next_step_valid)
				{
					rounding_correction = actor_moving_vehicle_round_turn(
						actor_index,
						last_step ? _actor_moving_round_turn_in : _actor_moving_round_turn_average,
						(real_point2d *)&position,
						(real_point2d *)&path->steps[path->step_index].point,
						(real_vector2d *)&next_step_direction,
						obstacles);
				}

				yaw_angle += rounding_correction;

				if (vehicle_definition->vehicle.ai_oversteer_scale > 0.0f)
				{
					yaw_angle *= vehicle_definition->vehicle.ai_oversteer_scale;
				}

				if (vehicle_definition->vehicle.ai_max_steering_trigger_angle > 0.0f)
				{
					steering_maximum_angle = k_rad * vehicle_definition->vehicle.ai_max_steering_trigger_angle;
				}
				else
				{
					steering_maximum_angle = k_half_pi;
				}

				yaw_angle = PIN(yaw_angle, -steering_maximum_angle, steering_maximum_angle);
				facing_vector = current_facing_vector;
				rotate_vector_about_axis(&facing_vector, global_up3d, sine(yaw_angle), cosine(yaw_angle));
				actor->control.hovering_turn.last_yaw_angle = yaw_angle;
			}

			throttle = *global_zero_vector3d;

			if (normal_movement)
			{
				real throttle_scale = 1.0f;

				if (movement_mode == _ghost_mode_move_and_turn_independant)
				{
					throttle = free_throttle;
				}
				else
				{
					real desired_speed;
					real vehicle_speed;

					match_assert(THIS_FILE, 383, movement_mode == _ghost_mode_direct_to_target);

					desired_speed = actor_moving_vehicle_desired_speed(
						actor_index,
						(real_point2d const *)&position,
						(real_vector2d const *)&facing_vector,
						(real_vector2d const *)&current_facing_vector,
						next_step_valid ? (real_vector2d const *)&next_step_direction : NULL,
						distance);
					vehicle_speed = dot_product3d(&vehicle->object.translational_velocity, &facing_vector);
					throttle_scale = (0.2f * desired_speed - vehicle_speed) * 20.0f + desired_speed;

					if (throttle_scale > 0.0f && vehicle_definition->vehicle.ai_acceleration_scale > 0.0f)
					{
						real delta_throttle = throttle_scale - actor->control.hovering_turn.last_throttle_scale;

						delta_throttle = MIN(delta_throttle, vehicle_definition->vehicle.ai_acceleration_scale);
						throttle_scale = actor->control.hovering_turn.last_throttle_scale + delta_throttle;
					}

					actor->control.hovering_turn.last_throttle_scale = FLOOR(throttle_scale, 0.0f);
					throttle_scale = PIN(throttle_scale, -vehicle_definition->vehicle.ai_max_throttle, vehicle_definition->vehicle.ai_max_throttle);
					throttle_scale = PIN(throttle_scale, -1.0f, 1.0f);
					throttle.i = 1.0f;
				}

				scale_vector3d(&throttle, throttle_scale, &throttle);
				*movement_thwarted = false;
			}
			else
			{
				actor->control.face_exactly = true;
				*movement_thwarted = true;
			}

			actor->control.hovering_turn.last_mode = movement_mode;
			*desired_facing_direction = _actor_facing_forward;
			*desired_facing_vector = facing_vector;
			*desired_throttle = throttle;
		}
	}

	if (vehicle_jump_control)
	{
		actor_unit_control_jump(actor_index);
	}
}

void debug_nondirectional_ground_turn_info(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real_point3d position;
	short movement_mode;

	object_get_origin(actor->input.vehicle_index, &position);
	movement_mode = actor->control.hovering_turn.last_mode;

	if (movement_mode >= 0 && movement_mode < k_ghost_mode_count)
	{
		csprintf(temporary, "Yaw: %f", actor->control.hovering_turn.last_yaw_angle);
		OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_green);
		OLD_render_debug_string_at_point(ai_debug_drawstack(), g_ghost_mode_names[movement_mode], global_real_argb_green);
	}

	render_debug_obstacles(&g_obstacles_cache, vehicle_definition->vehicle.ai_pathfinding_radius);
	OLD_render_debug_vector(true, &position, &actor->control.moving_towards_vector, 1.0f, global_real_argb_white);

	if (valid_ideal_round_turn || valid_round_turn)
	{
		real_plane3d plane;

		plane.n.i = 0.0f;
		plane.n.j = 0.0f;
		plane.n.k = 1.0f;
		plane.d = round_turn_center.z;
		OLD_render_debug_circle(true, &plane, _z, true, (real_point2d const *)&round_turn_center, round_turn_radius, global_real_argb_blue, 0.015625f);
	}

	if (valid_ideal_round_turn)
	{
		OLD_render_debug_sphere(true, &ideal_round_aim_point, 0.5f, global_real_argb_blue);
	}

	if (valid_round_turn)
	{
		OLD_render_debug_sphere(true, &round_aim_point, 0.5f, global_real_argb_blue);
	}

	if (round_turn_collision_valid)
	{
		OLD_render_debug_sphere(true, &round_turn_collision_point, 0.5f, global_real_argb_red);
	}
}
