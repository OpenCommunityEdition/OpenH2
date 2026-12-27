/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actor_moving_vehicle_directional_ground.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/character_definitions.h"
#include "ai/path.h"
#include "ai/path_obstacles.h"
#include "ai/pathfinding_utilities.h"
#include "cseries/profile.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\ai\\actor_moving_vehicle_nondirectional_ground.cpp"

enum
{
	_ghost_mode_move_and_turn_independant = 0,
	_ghost_mode_direct_to_target,
	k_ghost_mode_count
};

/* ---------- prototypes */

static void steering_control(long actor_index, long unit_index, real angle_bonus, real_vector2d *current_facing_vector, real_vector3d *desired_facing_vector, real_vector3d *output_facing_vector);
static void stationary_steering_control(long actor_index, long unit_index, real_vector2d *current_facing_vector, real_vector3d *output_facing_vector);

/* ---------- globals */

char *g_ghost_mode_names[k_ghost_mode_count] =
{
	"move and turn independant",
	"direct to target",
};

static profile_section ai_moving_nondirectional_ground_section = { "ai_moving_nondirectional_ground", NONE, true };

static real const k_speed_error_scale = 4.02f;
static real const k_vehicle_maximum_speed = 6.0f;
static real const k_rad = 0.01745329238474369f;

/* ---------- public code */

void actor_move_calculate_nondirectional_ground_movement(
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

	profile_enter(ai_moving_nondirectional_ground_section);
	{
		real_vector3d facing_vector;
		bool next_step_valid;
		bool allow_all_moving_turns;
		bool vehicle_jump_control;
		real free_dist;
		short movement_mode;
		struct obstacles *obstacles;
		bool last_step;
		path_result *path;
		real_point3d position;
		real_vector3d current_facing_vector;
		real_vector3d movement_vector2d;
		real_vector3d left_vector2d;
		real_vector3d free_throttle;
		real_vector3d next_step_direction;
		real_vector3d throttle;
		real distance;
		real rounding_correction;
		bool normal_movement;

		allow_all_moving_turns = false;
		vehicle_jump_control = false;
		free_dist = 0.0f;
		movement_mode = NONE;
		obstacles = NULL;
		next_step_valid = false;
		last_step = true;
		path = &actor->control.path.path;

		actor->control.free_facing_vector = false;

		if (iteration_index == 0)
		{
			actor->control.hovering_turn.last_yaw_angle = actor->control.hovering_turn.current_yaw_angle;
			actor->control.hovering_turn.last_throttle_scale = actor->control.hovering_turn.current_throttle_scale;
		}

		if (unit->object.object_identifier.get_type() == _object_type_vehicle)
		{
			vehicle_datum *vehicle = (vehicle_datum *)unit;

			if (vehicle->vehicle.airborne_ticks > 0)
			{
				vehicle_jump_control = true;
				actor->control.moving = false;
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
		}

		object_get_origin(unit_index, &position);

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

		movement_vector2d = *desired_movement_vector;
		movement_vector2d.k = 0.0f;
		if (normalize3d(&movement_vector2d) == 0.0f)
		{
			actor->control.moving = false;
		}

		left_vector2d.i = -current_facing_vector.j;
		left_vector2d.j = current_facing_vector.i;
		left_vector2d.k = 0.0f;

		distance = magnitude3d(desired_movement_vector);
		throttle = *global_zero_vector3d;
		facing_vector = current_facing_vector;

		if (vehicle_properties == NULL)
		{
			actor->control.hovering_turn.current_throttle_scale = 0.0f;
		}
		else if (!actor->control.moving || actor->control.movement_complete)
		{
			actor->control.hovering_turn.current_throttle_scale = 0.0f;
			stationary_steering_control(actor_index, unit_index, (real_vector2d *)&current_facing_vector, &facing_vector);
		}
		else
		{
			if (actor_moving_vehicle_test_destination(actor_index, unit_index, &position, distance, &last_step, &next_step_valid, &next_step_direction))
			{
				actor->control.hovering_turn.current_throttle_scale = 0.0f;
				stationary_steering_control(actor_index, unit_index, (real_vector2d *)&current_facing_vector, &facing_vector);
				*at_destination = true;
			}
			else
			{
				if (next_step_valid)
				{
					next_step_direction.k = 0.0f;
					if (normalize3d(&next_step_direction) == 0.0f)
					{
						next_step_valid = false;
					}
				}

				free_dist = vehicle_properties->ai_sideslip_distance;

				bool forced_by_aiming = actor->control.moving_forced_by_aiming;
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
						match_assert(THIS_FILE, 324, false);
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

					actor_move_calculate_free(actor_index, false, &movement_vector, &current_facing_vector, &free_throttle);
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

				match_assert_valid_real_normal3d(THIS_FILE, 350, &facing_vector);

#ifdef DEBUG
				obstacles = &g_obstacles_cache;
#else
				struct obstacles obstacles_storage;
				obstacles = &obstacles_storage;
#endif
				if (actor->orders.move.ignore_obstacles)
				{
					obstacles = NULL;
				}
				else
				{
					special_movement movement;
					actor_special_movement_new(actor_index, &movement);
					obstacles_new(obstacles);
					obstacles_get_discs_in_sphere(actor_index, 1, &movement, obstacles, NULL, &position, 20.0f, desired_movement_vector, NULL, unit_index, NONE);
					obstacles_recompute(obstacles, vehicle_properties->ai_pathfinding_radius);
				}

				normal_movement = true;
				if (allow_all_moving_turns)
				{
					normal_movement = true;
				}
				else if (movement_mode == _ghost_mode_direct_to_target)
				{
					actor_find_pathfinding_location(actor_index);
					if (actor->input.pathfinding_location_valid && actor->input.pathfinding_sector_index != NONE)
					{
						turn_info turn;
						real angle = angle_between_vectors2d((real_vector2d const *)&current_facing_vector, (real_vector2d const *)&movement_vector2d);

						turn.left = dot_product2d((real_vector2d const *)&movement_vector2d, (real_vector2d const *)&left_vector2d) > 0.0f;
						turn.rev = false;
						turn.angle = angle;
						turn.rating = 1.0f;
						turn.valid = true;

						test_turn(actor_index, &turn, unit, vehicle_properties, &position, &current_facing_vector, &left_vector2d, vehicle_properties->ai_turning_radius, obstacles);
						if (turn.rating < 0.9f)
						{
							movement_mode = _ghost_mode_move_and_turn_independant;
							actor_move_calculate_free(actor_index, false, &movement_vector2d, &current_facing_vector, &free_throttle);
							actor_unit_control_boost(actor_index, false);
						}
					}
				}

				rounding_correction = 0.0f;
				if (next_step_valid && movement_mode == _ghost_mode_direct_to_target)
				{
					rounding_correction = actor_moving_vehicle_round_turn(
						actor_index,
						unit_index,
						last_step ? _actor_moving_round_turn_in : _actor_moving_round_turn_average,
						(real_point2d *)&position,
						(real_point2d *)&path->steps[path->step_index].point.point,
						(real_vector2d *)&next_step_direction,
						obstacles);
				}

				steering_control(actor_index, unit_index, rounding_correction, (real_vector2d *)&current_facing_vector, &facing_vector, &facing_vector);

				if (normal_movement)
				{
					real throttle_scale = 1.0f;

					if (movement_mode == _ghost_mode_move_and_turn_independant)
					{
						throttle = free_throttle;
					}
					else
					{
						match_assert(THIS_FILE, 482, movement_mode == _ghost_mode_direct_to_target);

						real desired_speed = actor_moving_vehicle_desired_speed(
							actor_index,
							unit_index,
							(real_point2d const *)&position,
							(real_vector2d const *)&movement_vector2d,
							(real_vector2d const *)&facing_vector,
							(real_vector2d const *)&current_facing_vector,
							next_step_valid ? (real_vector2d const *)&next_step_direction : NULL,
							distance,
							movement_mode != _ghost_mode_direct_to_target);
						real vehicle_speed = dot_product3d(&unit->object.translational_velocity, &facing_vector);
						real error_scale;
						real maximum_speed;

						if (vehicle_properties->theoretical_max_speed > 0.0f)
						{
							error_scale = vehicle_properties->throttle_error_scale;
							maximum_speed = vehicle_properties->theoretical_max_speed;
						}
						else
						{
							error_scale = k_speed_error_scale;
							maximum_speed = k_vehicle_maximum_speed;
						}

						throttle_scale = (desired_speed - vehicle_speed / maximum_speed) * error_scale + desired_speed;

						if (throttle_scale > 0.0f && vehicle_properties->ai_acceleration_scale > 0.0f)
						{
							real delta_throttle = throttle_scale - actor->control.hovering_turn.last_throttle_scale;
							delta_throttle = MIN(delta_throttle, vehicle_properties->ai_acceleration_scale);
							throttle_scale = actor->control.hovering_turn.last_throttle_scale + delta_throttle;
						}

						actor->control.hovering_turn.current_throttle_scale = MAX(0.0f, throttle_scale);
						throttle_scale = PIN(throttle_scale, -vehicle_properties->ai_max_throttle, vehicle_properties->ai_max_throttle);
						throttle.i = 1.0f;
					}

					scale_vector3d(&throttle, throttle_scale, &throttle);
					throttle.i = PIN(throttle.i, -1.0f, 1.0f);
					throttle.j = PIN(throttle.j, -1.0f, 1.0f);
					throttle.k = PIN(throttle.k, -1.0f, 1.0f);
					*movement_thwarted = false;
				}
				else
				{
					actor->control.face_exactly = true;
					*movement_thwarted = true;
				}

				actor->control.hovering_turn.last_mode = movement_mode;
			}
		}

		*desired_facing_direction = _actor_facing_forward;
		*desired_facing_vector = facing_vector;
		*desired_throttle = throttle;

		if (*movement_thwarted || !actor->control.moving)
		{
			actor_unit_control_boost(actor_index, false);
		}

		if (vehicle_jump_control)
		{
			actor_unit_control_jump(actor_index);
		}
	}
	profile_exit(ai_moving_nondirectional_ground_section);
}

void debug_nondirectional_ground_turn_info(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->input.root_vehicle_index != NONE)
	{
		vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
		character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);

		if (vehicle_properties != NULL)
		{
			real_point3d position;
			object_get_origin(actor->input.root_vehicle_index, &position);

			short movement_mode = actor->control.hovering_turn.last_mode;
			if (movement_mode >= 0 && movement_mode < k_ghost_mode_count)
			{
				csnzprintf(temporary, sizeof(temporary), "Yaw: %f", actor->control.hovering_turn.last_yaw_angle);
				render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_green);
				render_debug_string_at_point(ai_debug_drawstack(), g_ghost_mode_names[movement_mode], global_real_argb_green);
			}

			render_debug_obstacles(&g_obstacles_cache, vehicle_properties->ai_pathfinding_radius);
			render_debug_vector(true, &position, &actor->control.moving_towards_vector, 1.0f, global_real_argb_white);

			if (valid_ideal_round_turn || valid_round_turn)
			{
				real_plane3d plane;
				plane.n.i = 0.0f;
				plane.n.j = 0.0f;
				plane.n.k = 1.0f;
				plane.d = round_turn_center.z;
				render_debug_circle(true, &plane, _z, true, (real_point2d const *)&round_turn_center, round_turn_radius, global_real_argb_blue, 0.015625f);
			}

			if (valid_ideal_round_turn)
			{
				render_debug_sphere(true, &ideal_round_aim_point, 0.5f, global_real_argb_blue);
			}

			if (valid_round_turn)
			{
				render_debug_sphere(true, &round_aim_point, 0.5f, global_real_argb_blue);
			}

			if (round_turn_collision_valid)
			{
				render_debug_sphere(true, &round_turn_collision_point, 0.5f, global_real_argb_red);
			}
		}
	}
}

/* ---------- private code */

static void steering_control(
	long actor_index,
	long unit_index,
	real angle_bonus,
	real_vector2d *current_facing_vector,
	real_vector3d *desired_facing_vector,
	real_vector3d *output_facing_vector)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(unit_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, unit->definition_index);

	real yaw_angle = signed_angle_between_vectors2d(current_facing_vector, (real_vector2d const *)desired_facing_vector);
	yaw_angle += angle_bonus;

	if (vehicle_properties->ai_oversteer_scale > 0.0f)
	{
		yaw_angle *= vehicle_properties->ai_oversteer_scale;
	}

	real steering_maximum_angle;
	if (vehicle_properties->ai_max_steering_trigger_angle > 0.0f)
	{
		steering_maximum_angle = k_rad * vehicle_properties->ai_max_steering_trigger_angle;
	}
	else
	{
		steering_maximum_angle = k_half_pi;
	}
	yaw_angle = PIN(yaw_angle, -steering_maximum_angle, steering_maximum_angle);

	real delta_angle = yaw_angle - actor->control.hovering_turn.last_yaw_angle;
	real max_delta = 2.0f * _pi;
	if (vehicle_properties->ai_max_angle_delta > 0.0f)
	{
		max_delta = k_rad * vehicle_properties->ai_max_angle_delta;
	}
	delta_angle = PIN(delta_angle, -max_delta, max_delta);

	yaw_angle = delta_angle + actor->control.hovering_turn.last_yaw_angle;

	real_vector3d facing_vector;
	facing_vector.i = current_facing_vector->i;
	facing_vector.j = current_facing_vector->j;
	facing_vector.k = 0.0f;
	rotate_vector_about_axis(&facing_vector, global_up3d, sine(yaw_angle), cosine(yaw_angle));

	actor->control.hovering_turn.current_yaw_angle = yaw_angle;
	*output_facing_vector = facing_vector;
}

static void stationary_steering_control(
	long actor_index,
	long unit_index,
	real_vector2d *current_facing_vector,
	real_vector3d *output_facing_vector)
{
	actor_datum *actor = actor_get(actor_index);
	real_vector3d facing_vector;

	if (actor->control.moving_forced_by_aiming)
	{
		facing_vector = actor->control.moving_forced_aim_direction;
		facing_vector.k = 0.0f;
		if (normalize3d(&facing_vector) == 0.0f)
		{
			facing_vector = actor->input.facing_vector;
		}
	}
	else
	{
		facing_vector = actor->input.facing_vector;
	}

	steering_control(actor_index, unit_index, 0.0f, current_facing_vector, &facing_vector, output_facing_vector);
}
