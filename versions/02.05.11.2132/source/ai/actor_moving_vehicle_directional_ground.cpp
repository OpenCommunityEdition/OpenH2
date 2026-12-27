/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actor_moving_vehicle_directional_ground.h"
#include "ai/actor_structures.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/path.h"
#include "ai/path_obstacles.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "game/game_allegiance.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "\\prophets\\source\\ai\\actor_moving_vehicle_directional_ground.cpp"

enum
{
	k_maximum_turns = 8,
};

/* ---------- prototypes */

static void generate_turns(long actor_index, vehicle_datum *vehicle, vehicle_definition *vehicle_definition, real_point3d *position, real_vector2d *current_facing, real_vector2d *left_vector, real_vector2d *next_step_direction, real turning_radius, real_vector3d const *desired_movement_vector);
static void rate_turn(long actor_index, vehicle_datum *vehicle, vehicle_definition *vehicle_definition, turn_info *turn, real distance, real_point2d *center, real_vector2d *forward, real forward_speed, real_vector2d *desired_alignment);
static bool test_turn(long actor_index, turn_info *turn, vehicle_datum *vehicle, real_point3d *position, real_vector3d *facing, real_vector3d *left_vector, real turning_radius, obstacles *obstacles);

/* ---------- globals */

turn_info turns[k_maximum_turns] = { 0 };
short turn_index = 0;
real debug_throttle_desired_speed = 0.0f;
real debug_throttle_goal_attenuation = 0.0f;
real debug_throttle_direction_attenuation = 0.0f;
real debug_throttle_turn_attenuation = 0.0f;
real debug_throttle = 0.0f;
bool debug_throttle_valid = false;
bool round_turn_collision_valid = false;
real_point3d round_turn_collision_point = { 0.0f, 0.0f, 0.0f };
real round_turn_radius = 0.0f;
real_point3d ideal_round_aim_point = { 0.0f, 0.0f, 0.0f };
real_point3d round_aim_point = { 0.0f, 0.0f, 0.0f };
bool valid_ideal_round_turn = false;
bool valid_round_turn = false;
real_point3d round_turn_center = { 0.0f, 0.0f, 0.0f };

static real const k_rad = 0.01745329238474369f;

/* ---------- public code */

void actor_move_calculate_directional_ground_movement(long actor_index, real_vector3d const *desired_movement_vector, real_vector3d *desired_facing_vector, short *desired_facing_direction, real_vector3d *desired_throttle, bool *movement_thwarted, bool *movement_complete)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit;
	bool last_step = false;
	path_result *path;
	vehicle_datum *vehicle;
	vehicle_definition *vehicle_definition;
	real turning_radius;
	turn_info *turn;
	real current_world_orientation;
	bool next_step_valid = false;
	bool regenerate_turn;
	real distance;
	real_vector3d left_vector;
	obstacles *obstacles;
	real_vector3d right_vector;
	real_vector3d next_step_direction;
	bool found_valid_path;
	real_point3d position;
	real_vector3d facing;

	actor->control.free_facing_vector = false;

	facing = actor->input.facing_vector;
	facing.k = 0.0f;
	normalize3d(&facing);
	current_world_orientation = signed_angle_between_vectors2d(global_forward2d, (real_vector2d const *)&facing);

	if (!actor->control.moving || actor->control.movement_complete)
	{
		actor->control.turn.last_throttle = 0.0f;
		actor->control.turn.valid = false;
	}
	else
	{
		unit = unit_get(actor->meta.unit_index);
		match_assert(THIS_FILE, 653, unit->object.parent_object_index != NONE);
		vehicle = vehicle_get(unit->object.parent_object_index);
		vehicle_definition = vehicle_definition_get(vehicle->definition_index);
		object_get_origin(unit->object.parent_object_index, &position);
		path = &actor->control.path.path;
		distance = magnitude3d(desired_movement_vector);
		obstacles = NULL;
		turning_radius = vehicle_definition->vehicle.ai_turning_radius;

		actor_find_pathfinding_location(actor_index);

		if (actor_moving_vehicle_test_destination(actor_index, &position, distance, &last_step, &next_step_valid, &next_step_direction))
		{
			*movement_complete = true;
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

			left_vector.i = -facing.j;
			left_vector.j = facing.i;
			left_vector.k = 0.0f;

			right_vector.i = facing.j;
			right_vector.j = -facing.i;
			right_vector.k = 0.0f;
			normalize3d(&right_vector);

#ifdef DEBUG
			obstacles = &g_obstacles_cache;
#else
			::obstacles obstacles_storage;
			obstacles = &obstacles_storage;
#endif
			if (actor->orders.move.ignore_obstacles)
			{
				obstacles = NULL;
			}
			else
			{
				obstacles_new(obstacles);
				obstacles_get_discs_in_sphere(obstacles, &position, 3.0f * turning_radius, desired_movement_vector, unit->object.parent_object_index, NONE);
				obstacles_recompute(obstacles, vehicle_definition->vehicle.ai_pathfinding_radius);
			}

			turn = &actor->control.turn;
			regenerate_turn = false;
			found_valid_path = true;

			if (actor->meta.timeslice)
			{
				regenerate_turn = true;
			}
			else if (!turn->valid)
			{
				regenerate_turn = true;
			}
			else
			{
				real dot = dot_product2d(&turn->expected_facing, (real_vector2d const *)&facing);

				if (dot > 0.0f)
				{
					if (dot > 0.93f)
					{
						regenerate_turn = true;
					}
					else
					{
						bool on_left = dot_product2d(&turn->expected_facing, (real_vector2d const *)&left_vector) > 0.0f;

						regenerate_turn =
							((turn->left && ((turn->angle > 0.0f && !on_left) || (turn->angle < 0.0f && on_left))) ||
							(!turn->left && ((turn->angle > 0.0f && on_left) || (turn->angle < 0.0f && !on_left))));
					}
				}
			}

			if (regenerate_turn)
			{
				short collided_turns;
				short best_index;

				generate_turns(
					actor_index,
					vehicle,
					vehicle_definition,
					&position,
					(real_vector2d *)&facing,
					(real_vector2d *)&left_vector,
					next_step_valid ? (real_vector2d *)&next_step_direction : NULL,
					turning_radius,
					desired_movement_vector);

				turns[turn->turn_index].rating *= 1.25f;

				collided_turns = 0;
				found_valid_path = false;

				while (!found_valid_path)
				{
					real best_rating;

					best_index = NONE;
					best_rating = 0.0f;

					for (short index = 0; index < turn_index; index++)
					{
						if (turns[index].rating > best_rating)
						{
							best_rating = turns[index].rating;
							best_index = index;
						}
					}

					if (best_index != NONE)
					{
						if (TEST_BIT(collided_turns, best_index))
						{
							if (turns[best_index].rating > 0.0f)
							{
								found_valid_path = true;
							}
							else
							{
								break;
							}
						}
						if (test_turn(actor_index, &turns[best_index], vehicle, &position, &facing, &left_vector, turning_radius, obstacles))
						{
							found_valid_path = true;
						}
						else
						{
							SET_BIT(collided_turns, best_index, true);
						}
					}
					else
					{
						break;
					}
				}

				if (found_valid_path)
				{
					turn->left = turns[best_index].left;
					turn->rev = turns[best_index].rev;
					turn->angle = turns[best_index].angle;
					turn->rating = turns[best_index].rating;
					turn->expected_facing = turns[best_index].expected_facing;
					turn->turn_index = turns[best_index].turn_index;
					turn->valid = true;
				}
			}
			else
			{
				real orientation_delta = current_world_orientation - actor->control.turn.world_orientation;

				if (turn->left)
				{
					turn->angle -= orientation_delta;
				}
				else
				{
					turn->angle += orientation_delta;
				}
				turn->angle = PIN(turn->angle, -k_pi, k_pi);
			}

			if (found_valid_path)
			{
				real throttle;
				real forward_velocity;
				real rounding_correction;

#ifdef DEBUG
				if (ai_debug.render_vehicle_turns)
				{
					ai_debug.valid_turn_info = true;
				}
				valid_round_turn = false;
#endif

				rounding_correction = 0.0f;
				if (next_step_valid && turn->angle > 0.0f && !turn->rev)
				{
					rounding_correction = actor_moving_vehicle_round_turn(
						actor_index,
						last_step ? _actor_moving_round_turn_in : _actor_moving_round_turn_average,
						(real_point2d *)&position,
						(real_point2d *)&path->steps[path->step_index].point,
						(real_vector2d *)&next_step_direction,
						obstacles);
				}

				{
					real max_turn = k_rad * vehicle_definition->vehicle.ai_max_steering_trigger_angle;
					real steering_error_scale = vehicle_definition->vehicle.ai_oversteer_scale;
					real turn_angle;

					if (turn->left)
					{
						turn_angle = (rounding_correction + turn->angle) * steering_error_scale;
						if (turn->angle < 0.0f && turn->rev)
						{
							turn_angle = -max_turn;
						}
					}
					else
					{
						turn_angle = (rounding_correction - turn->angle) * steering_error_scale;
						if (turn->angle < 0.0f && actor->control.turn.rev)
						{
							turn_angle = max_turn;
						}
					}

					turn_angle = PIN(turn_angle, -max_turn, max_turn);
					rotate_vector2d((real_vector2d const *)&facing, sine(turn_angle), cosine(turn_angle), (real_vector2d *)desired_facing_vector);
					desired_facing_vector->k = 0.0f;
					if (normalize3d(desired_facing_vector) == 0.0f)
					{
						*desired_facing_vector = actor->input.facing_vector;
					}
				}

				throttle = 1.0f;
				if (turn->angle >= 0.0f)
				{
					throttle = actor_moving_vehicle_desired_speed(
						actor_index,
						(real_point2d const *)&position,
						(real_vector2d const *)desired_facing_vector,
						(real_vector2d const *)&facing,
						next_step_valid ? (real_vector2d const *)&next_step_direction : NULL,
						distance);
				}
				else
				{
					throttle *= -1.0f;
				}

				forward_velocity = dot_product3d(&vehicle->object.translational_velocity, &facing);

				{
					real new_throttle = (0.2f * throttle - forward_velocity) * 20.0f + throttle;

					if (new_throttle > 0.0f && vehicle_definition->vehicle.ai_acceleration_scale > 0.0f)
					{
						real throttle_delta = new_throttle - actor->control.turn.last_throttle;

						throttle_delta = MIN(throttle_delta, vehicle_definition->vehicle.ai_acceleration_scale);
						new_throttle = actor->control.turn.last_throttle + throttle_delta;
					}

					actor->control.turn.last_throttle = FLOOR(new_throttle, 0.0f);
					desired_throttle->i = new_throttle;
				}

				desired_throttle->i = desired_throttle->i > vehicle_definition->vehicle.ai_max_throttle ? vehicle_definition->vehicle.ai_max_throttle : (desired_throttle->i < -vehicle_definition->vehicle.ai_max_throttle ? -vehicle_definition->vehicle.ai_max_throttle : desired_throttle->i);
				desired_throttle->i = desired_throttle->i > 1.0f ? 1.0f : (desired_throttle->i < -1.0f ? -1.0f : desired_throttle->i);
#ifdef DEBUG
				debug_throttle_valid = true;
				debug_throttle = desired_throttle->i;
#endif
				*movement_thwarted = false;
			}
			else
			{
#ifdef DEBUG
				debug_throttle_valid = false;
#endif
				actor->control.moving = false;
				actor->control.moving_facing_direction = _actor_facing_forward;
				actor->control.free_facing_vector = false;
				*movement_thwarted = true;
			}

			*desired_facing_direction = _actor_facing_forward;
		}
	}

	actor->control.turn.world_orientation = current_world_orientation;
}

static void generate_turns(long actor_index, vehicle_datum *vehicle, vehicle_definition *vehicle_definition, real_point3d *position, real_vector2d *current_facing, real_vector2d *left_vector, real_vector2d *next_step_direction, real turning_radius, real_vector3d const *desired_movement_vector)
{
	real_point2d destination;
	point_from_line2d((real_point2d *)position, (real_vector2d *)desired_movement_vector, 1.0f, &destination);

	real_vector2d destination_vector;
	destination_vector.i = desired_movement_vector->i;
	destination_vector.j = desired_movement_vector->j;
	normalize2d(&destination_vector);

	real_point2d centers[2];
	point_from_line2d((real_point2d *)position, left_vector, (-turning_radius), &centers[0]);
	point_from_line2d((real_point2d *)position, left_vector, turning_radius, &centers[1]);

	bool above = dot_product2d(current_facing, &destination_vector) >= 0.0;
	turn_index = 0;
	real forward_speed = dot_product2d((real_vector2d *)&vehicle->object.translational_velocity, current_facing);

	for (short side = 0; side < 2; side++)
	{
		real distance = distance2d(&centers[side], &destination);
		real cos_alpha;
		real alpha;
		real_vector2d center_to_destination;
		real left_dot;
		real dest_angle;
		real angles[2];

		if (distance < vehicle_definition->vehicle.ai_inner_turning_radius)
		{
			turns[turn_index].angle = 0.5f * _pi;
			if (side == 0)
			{
				rotate_vector2d(current_facing, sine(-(0.5f * _pi)), cosine(0.5f * _pi), &turns[turn_index].expected_facing);
			}
			else
			{
				rotate_vector2d(current_facing, sine(0.5f * _pi), cosine(0.5f * _pi), &turns[turn_index].expected_facing);
			}
			turns[turn_index].left = (side == 1);
			turns[turn_index].rev = false;
			turns[turn_index].rating = 1.0f;
			turns[turn_index].turn_index = turn_index;
			turn_index++;

			turns[turn_index].angle = -(0.5f * _pi);
			if (side == 0)
			{
				rotate_vector2d(current_facing, sine(0.5f * _pi), cosine(-(0.5f * _pi)), &turns[turn_index].expected_facing);
			}
			else
			{
				rotate_vector2d(current_facing, sine(-(0.5f * _pi)), cosine(-(0.5f * _pi)), &turns[turn_index].expected_facing);
			}
			turns[turn_index].left = (side == 1);
			turns[turn_index].rev = false;
			turns[turn_index].rating = 1.0f;
			turns[turn_index].turn_index = turn_index;
			turn_index++;
			continue;
		}

		cos_alpha = turning_radius / distance;
		if (cos_alpha > 1.0)
		{
			cos_alpha = 1.0f;
		}
		alpha = arccosine(cos_alpha);
		vector_from_points2d(&centers[side], &destination, &center_to_destination);
		normalize2d(&center_to_destination);

		left_dot = dot_product2d(left_vector, &center_to_destination);
		if (left_dot > 1.0)
		{
			left_dot = 1.0f;
		}
		else if (left_dot < -1.0)
		{
			left_dot = -1.0f;
		}

		dest_angle = arccosine(left_dot);
		if (side != 0)
		{
			if (above)
			{
				dest_angle = _pi - dest_angle;
			}
			else
			{
				dest_angle = _pi + dest_angle;
			}
		}
		else
		{
			if (!above)
			{
				dest_angle = 2.0f * _pi - dest_angle;
			}
		}

		angles[0] = dest_angle + alpha;
		if (angles[0] > 2.0f * _pi)
		{
			angles[0] -= 2.0f * _pi;
		}
		angles[1] = dest_angle - alpha;

		for (short tangent_index = 0; tangent_index < 2; tangent_index++)
		{
			real complement;
			if (angles[tangent_index] >= 0.0f)
			{
				complement = angles[tangent_index] - 2.0f * _pi;
			}
			else
			{
				complement = angles[tangent_index] + 2.0f * _pi;
			}

			real_vector2d expected_alignment;
			if (side == 0)
			{
				rotate_vector2d(current_facing, sine(-complement), cosine(complement), &expected_alignment);
			}
			else
			{
				rotate_vector2d(current_facing, sine(complement), cosine(complement), &expected_alignment);
			}

			bool left = (side == 1);
			real_vector2d turn_direction;

			turns[turn_index].angle = angles[tangent_index];
			turns[turn_index].left = left;
			if (angles[tangent_index] < 0.0f)
			{
				scale_vector2d(&expected_alignment, -1.0f, &turn_direction);
			}
			else
			{
				turn_direction = expected_alignment;
			}
			turns[turn_index].rev = dot_product2d(&turn_direction, &destination_vector) < 0.0f;
			turns[turn_index].expected_facing = expected_alignment;
			rate_turn(actor_index, vehicle, vehicle_definition, &turns[turn_index], distance, &centers[side], current_facing, forward_speed, next_step_direction);
			turns[turn_index].turn_index = turn_index;
			turn_index++;

			turns[turn_index].angle = complement;
			turns[turn_index].left = left;
			if (complement < 0.0f)
			{
				scale_vector2d(&expected_alignment, -1.0f, &turn_direction);
			}
			else
			{
				turn_direction = expected_alignment;
			}
			turns[turn_index].rev = dot_product2d(&turn_direction, &destination_vector) < 0.0f;
			turns[turn_index].expected_facing = expected_alignment;
			rate_turn(actor_index, vehicle, vehicle_definition, &turns[turn_index], distance, &centers[side], current_facing, forward_speed, next_step_direction);
			turns[turn_index].turn_index = turn_index;
			turn_index++;
		}
	}
}

static void rate_turn(long actor_index, vehicle_datum *vehicle, vehicle_definition *vehicle_definition, turn_info *turn, real distance, real_point2d *center, real_vector2d *forward, real forward_speed, real_vector2d *desired_alignment)
{
	real max_forward_speed = vehicle_definition->vehicle.speed.maximum_forward_speed;
	bool reverse = turn->angle < 0.0f;
	bool currently_going_forward = forward_speed > 0.0;
	real rating = 10.0f;

	if ((reverse || turn->rev) && currently_going_forward)
	{
		rating /= (forward_speed / max_forward_speed) * 0.5 + 1.0;
	}
	if (reverse || turn->rev)
	{
		rating /= distance / 30.0f * vehicle_definition->vehicle.ai_turning_radius + 1.0;
	}
	if (turn->rev)
	{
		rating *= 0.8f;
	}
	rating /= fabs(turn->angle) / 5.0 + 1.0;
	if (desired_alignment != NULL)
	{
		rating = (dot_product2d(&turn->expected_facing, desired_alignment) + 3.0f) / 4.0f * rating;
	}
	turn->rating = rating;
}

static bool test_turn(long actor_index, turn_info *turn, vehicle_datum *vehicle, real_point3d *position, real_vector3d *facing, real_vector3d *left_vector, real turning_radius, obstacles *obstacles)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real_point3d last_right_point;
	real vehicle_radius;
	path_collision_result middle;
	real_vector2d center_to_right;
	bool left_collision;
	real_point3d middle_point;
	real left_sector_index;
	path_collision_result right;
	real middle_sector_index;
	real right_radius;
	real_point3d left_point;
	path_collision_result left;
	real_point3d right_point;
	real_point3d last_left_point;
	short num_steps;
	real_vector3d right_vector;
	real_point3d last_middle_point;
	bool middle_collision;
	real_vector2d center_to_left;
	real right_sector;
	bool right_collision;
	real_vector2d center_to_middle;
	real left_radius;
	real_point2d center;

	if (turn->left)
	{
		point_from_line2d((real_point2d *)position, (real_vector2d *)left_vector, turning_radius, &center);
	}
	else
	{
		point_from_line2d((real_point2d *)position, (real_vector2d *)left_vector, -turning_radius, &center);
	}

	vehicle_radius = vehicle_definition->vehicle.ai_pathfinding_radius;
	scale_vector3d(left_vector, -1.0f, &right_vector);

	right_collision = false;
	middle_collision = false;
	left_collision = false;
	middle_sector_index = actor->input.pathfinding_sector_index;

	if (middle_sector_index != NONE)
	{
		pathfinding_test_ray2d(global_pathfinding_data_get(), position, (long)middle_sector_index, NONE, left_vector, vehicle_radius, &left);
		left_sector_index = left.sector_index;
		pathfinding_test_ray2d(global_pathfinding_data_get(), position, (long)middle_sector_index, NONE, &right_vector, vehicle_radius, &right);
		right_sector = right.sector_index;
	}
	else
	{
		return true;
	}

	if (turn->left)
	{
		left_radius = (turning_radius - left.t);
		right_radius = turning_radius + right.t;
		scale_vector2d((real_vector2d *)left_vector, -left_radius, &center_to_left);
		scale_vector2d((real_vector2d *)left_vector, -right_radius, &center_to_right);
		scale_vector2d((real_vector2d *)left_vector, -turning_radius, &center_to_middle);
	}
	else
	{
		left_radius = turning_radius + left.t;
		right_radius = (turning_radius - right.t);
		scale_vector2d((real_vector2d *)left_vector, left_radius, &center_to_left);
		scale_vector2d((real_vector2d *)left_vector, right_radius, &center_to_right);
		scale_vector2d((real_vector2d *)left_vector, turning_radius, &center_to_middle);
	}

	last_middle_point = *position;
	point_from_line2d((real_point2d *)position, (real_vector2d *)left_vector, left.t, (real_point2d *)&last_left_point);
	last_left_point.z = position->z;
	point_from_line2d((real_point2d *)position, (real_vector2d *)left_vector, -right.t, (real_point2d *)&last_right_point);
	last_right_point.z = position->z;

	num_steps = (short)ceil(fabs(turn->angle) / (0.25f * _pi));
	for (short i = 1; i <= num_steps; i++)
	{
		real cur_angle;
		real sine_cur_angle;
		real cosine_cur_angle;
		real middle_arc_distance;
		real_vector3d cur_facing;

		if (turn->angle < 0.0f)
		{
			cur_angle = -i * (0.25f * _pi);
		}
		else
		{
			cur_angle = i * (0.25f * _pi);
		}
		if (i == num_steps)
		{
			cur_angle = turn->angle;
		}
		if (!turn->left)
		{
			cur_angle *= -1.0f;
		}

		sine_cur_angle = sine(cur_angle);
		cosine_cur_angle = cosine(cur_angle);

		if (!left_collision)
		{
			rotate_vector2d(&center_to_left, sine_cur_angle, cosine_cur_angle, (real_vector2d *)&left_point);
			point_from_line2d(&center, (real_vector2d *)&left_point, 1.0f, (real_point2d *)&left_point);
			left_point.z = position->z;
		}

		rotate_vector2d(&center_to_middle, sine_cur_angle, cosine_cur_angle, (real_vector2d *)&middle_point);
		point_from_line2d(&center, (real_vector2d *)&middle_point, 1.0f, (real_point2d *)&middle_point);
		middle_point.z = position->z;

		if (!right_collision)
		{
			rotate_vector2d(&center_to_right, sine_cur_angle, cosine_cur_angle, (real_vector2d *)&right_point);
			point_from_line2d(&center, (real_vector2d *)&right_point, 1.0f, (real_point2d *)&right_point);
			right_point.z = position->z;
		}

		vector_from_points3d(&last_middle_point, &middle_point, &cur_facing);
		middle_arc_distance = normalize3d(&cur_facing);

		if (!left_collision)
		{
			real left_arc_distance = distance3d(&left_point, &last_left_point);
			left_collision = pathfinding_test_ray2d(global_pathfinding_data_get(), &last_left_point, (long)left_sector_index, NONE, &cur_facing, left_arc_distance, &left);
			if (!left_collision)
			{
				left_sector_index = left.sector_index;
			}
			else
			{
				turn->rating *= 0.8f;
			}
		}

		middle_collision = pathfinding_test_ray2d(global_pathfinding_data_get(), &last_middle_point, (long)middle_sector_index, NONE, &cur_facing, middle_arc_distance, &middle);
		if (!middle_collision)
		{
			middle_sector_index = middle.sector_index;
		}

		if (!right_collision)
		{
			real right_arc_distance = distance3d(&right_point, &last_right_point);
			right_collision = pathfinding_test_ray2d(global_pathfinding_data_get(), &last_right_point, (long)right_sector, NONE, &cur_facing, right_arc_distance, &right);
			if (!right_collision)
			{
				right_sector = right.sector_index;
			}
			else
			{
				turn->rating *= 0.8f;
			}
		}

		if (middle_collision || (left_collision && right_collision))
		{
			turn->angle = turn->left ? cur_angle : -cur_angle;
			turn->rating *= (real)(i - 1) / (real)num_steps;
			result = false;
			goto done;
		}

		last_middle_point = middle_point;
		last_left_point = left_point;
		last_right_point = right_point;
	}

	if (obstacles != NULL)
	{
		short worst_index = NONE;
		real maximum_overlap = 0.0f;

		for (short i = 0; i < obstacles->disc_count; i++)
		{
			object_datum *object;
			real distance;
			disc *disc;
			real non_overlap_distance;
			real non_overlap_distance_inner;

			disc = &obstacles->discs[i];
			object = object_get(disc->object_index);

			if (object->object.type == _object_type_biped)
			{
				biped_datum *biped = (biped_datum *)object;
				if (biped->unit.actor_index != NONE)
				{
					actor_datum *other_actor = actor_get(biped->unit.actor_index);
					if (game_team_is_enemy(actor->meta.team_index, other_actor->meta.team_index))
					{
						continue;
					}
				}
			}

			distance = distance2d(&disc->center, &center);
			non_overlap_distance = disc->radius + turning_radius + vehicle_radius;
			non_overlap_distance_inner = turning_radius - vehicle_radius - disc->radius;

			if (distance < non_overlap_distance && distance > non_overlap_distance_inner)
			{
				real overlap;
				real_vector2d vector_to_obstacle;
				bool intersects;
				bool above;
				real dot_with_left;
				real alpha;

				vector_from_points2d(&center, &disc->center, &vector_to_obstacle);
				normalize2d(&vector_to_obstacle);

				above = dot_product2d(&vector_to_obstacle, (real_vector2d *)facing) >= 0.0f;
				dot_with_left = dot_product2d(&vector_to_obstacle, (real_vector2d *)left_vector);
				dot_with_left = (dot_with_left > 1.0) ? 1.0 : ((dot_with_left < -1.0) ? -1.0 : dot_with_left);
				alpha = arccosine(dot_with_left);

				if (turn->left)
				{
					if (above)
					{
						alpha = _pi - alpha;
					}
					else
					{
						alpha = _pi + alpha;
					}
				}
				else
				{
					if (!above)
					{
						alpha = 2.0f * _pi - alpha;
					}
				}

				intersects = false;
				if (turn->angle > 0.0)
				{
					intersects = turn->angle > alpha;
				}
				else
				{
					intersects = turn->angle + 2.0f * _pi < alpha;
				}

				overlap = 0.0f;
				if (intersects)
				{
					if (distance < turning_radius)
					{
						overlap = distance - non_overlap_distance_inner;
					}
					else
					{
						overlap = non_overlap_distance - distance;
					}
				}
				else
				{
					real_vector2d endpoint;
					if (turn->left)
					{
						rotate_vector2d((real_vector2d *)left_vector, sine(_pi + turn->angle), cosine(_pi + turn->angle), &endpoint);
					}
					else
					{
						rotate_vector2d((real_vector2d *)left_vector, sine(-turn->angle), cosine(-turn->angle), &endpoint);
					}
					scale_vector2d(&endpoint, turning_radius, &endpoint);
					point_from_line2d(&center, &endpoint, 1.0f, (real_point2d *)&endpoint);
					distance = distance2d(&disc->center, (real_point2d *)&endpoint);
					overlap = disc->radius + vehicle_radius - distance;
					if (overlap > 0.0f)
					{
						intersects = true;
					}
				}

				if (intersects)
				{
					real overlap_ratio = overlap / vehicle_radius;
					if (worst_index == NONE || maximum_overlap < overlap_ratio)
					{
						worst_index = i;
						maximum_overlap = overlap_ratio;
					}
				}
			}
		}

		if (worst_index != NONE)
		{
			result = false;
			if (maximum_overlap > 1.0)
			{
				turn->rating = 0.0f;
			}
			else
			{
				turn->rating *= 1.0f - maximum_overlap;
			}
		}
	}

done:
	return result;
}

void debug_warthog_turn_info(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	turn_info *turn = &actor->control.turn;
	vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real turning_radius = vehicle_definition->vehicle.ai_turning_radius;
	real_vector2d facing = *(real_vector2d const *)&actor->input.facing_vector;
	normalize2d(&facing);

	real_point3d position;
	object_get_origin(actor->input.vehicle_index, &position);

	real_vector2d left;
	left.i = -facing.j;
	left.j = facing.i;

	real_point3d center;
	if (turn->left)
	{
		point_from_line2d((real_point2d *)&position, &left, turning_radius, (real_point2d *)&center);
	}
	else
	{
		point_from_line2d((real_point2d *)&position, &left, -turning_radius, (real_point2d *)&center);
	}
	center.z = position.z + 0.1;

	csprintf(
		temporary,
		"%s %f %s %f",
		turn->left ? "LEFT" : "RIGHT",
		turn->angle,
		turn->rev ? "(REV)" : "    ",
		turn->rating);
	OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_green);

	short num_segments;
	real_plane3d plane;
	plane.n.i = 0.0f;
	plane.n.j = 0.0f;
	plane.n.k = 1.0f;
	plane.d = position.z + 0.1;
	OLD_render_debug_circle(true, &plane, _z, true, (real_point2d const *)&center, turning_radius, global_real_argb_darkgreen, 0.015625f);
	render_debug_obstacles(&g_obstacles_cache, vehicle_definition->vehicle.ai_pathfinding_radius);

	real_vector3d offset;
	offset.k = 0.0f;
	if (turn->left)
	{
		scale_vector2d(&left, -turning_radius, &left);
	}
	else
	{
		scale_vector2d(&left, turning_radius, &left);
	}
	real_point3d prev_point;
	point_from_line2d((real_point2d *)&center, &left, 1.0f, (real_point2d *)&prev_point);
	prev_point.z = center.z;

	num_segments = (short)ceil((double)(fabs(turn->angle) / (_pi / 18.0)));
	real_point3d next_point;
	for (short segment_index = 1; segment_index <= num_segments; segment_index++)
	{
		real current_angle;
		if (segment_index == num_segments)
		{
			current_angle = turn->angle;
		}
		else
		{
			current_angle = (turn->angle >= 0.0f) ? ((real)segment_index * _pi / 18.0f) : ((real)segment_index * -_pi / 18.0f);
		}
		current_angle = turn->left ? current_angle : -current_angle;
		rotate_vector2d(&left, sine(current_angle), cosine(current_angle), (real_vector2d *)&offset);
		add_vectors3d(&offset, (real_vector3d *)&center, (real_vector3d *)&next_point);
		OLD_render_debug_line(true, &prev_point, &next_point, global_real_argb_green);
		prev_point = next_point;
	}

	OLD_render_debug_vector(true, &position, &actor->control.moving_towards_vector, 1.0f, global_real_argb_white);
	OLD_render_debug_vector(true, &position, &actor->control.desired_facing_vector, 2.0f, global_real_argb_magenta);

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

	if (debug_throttle_valid)
	{
		real_point3d *draw_pos;
		real_vector3d forward;
		matrix4x3_transform_vector(&render.projection.view_to_world, global_forward3d, &forward);
		real_point3d end_pos;

		draw_pos = ai_debug_drawstack();
		point_from_line3d(draw_pos, &forward, debug_throttle, &end_pos);
		OLD_render_debug_line(true, draw_pos, &end_pos, global_real_argb_red);

		draw_pos = ai_debug_drawstack();
		point_from_line3d(draw_pos, &forward, debug_throttle_desired_speed, &end_pos);
		OLD_render_debug_line(true, draw_pos, &end_pos, global_real_argb_red);

		draw_pos = ai_debug_drawstack();
		point_from_line3d(draw_pos, &forward, debug_throttle_goal_attenuation, &end_pos);
		OLD_render_debug_line(true, draw_pos, &end_pos, global_real_argb_red);

		draw_pos = ai_debug_drawstack();
		point_from_line3d(draw_pos, &forward, debug_throttle_direction_attenuation, &end_pos);
		OLD_render_debug_line(true, draw_pos, &end_pos, global_real_argb_red);

		draw_pos = ai_debug_drawstack();
		point_from_line3d(draw_pos, &forward, debug_throttle_turn_attenuation, &end_pos);
		OLD_render_debug_line(true, draw_pos, &end_pos, global_real_argb_red);
	}
}
