/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving_flying_vehicle_obstacle_avoidance.h"
#include "ai/character_definitions.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\ai\\actor_moving_flying_vehicle_obstacle_avoidance.cpp"

#define _full_circle (2.0f * _pi)

enum
{
	_ray_up = 0,
	_ray_left,
	_ray_down,
	_ray_right,
	k_num_avoidance_rays,
};

static real const k_degrees_to_radians = _pi / 180.0f;

/* ---------- types */

struct vector_avoidance_ray
{
	real length;
	real_vector3d offset;
	real_vector3d divergence;
};

/* ---------- globals */

vector_avoidance_ray sense_rays[VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS];
real_vector3d avoidance_directions[VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS];
vector_avoidance_ray avoidance_rays[VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS][VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS];
long g_debug_nondirectional_flying_actor_index;
real_point3d g_debug_nondirectional_flying_ray_points[k_num_avoidance_rays];
real_vector3d g_debug_nondirectional_flying_ray_directions[k_num_avoidance_rays];
real g_debug_nondirectional_flying_ray_distances[k_num_avoidance_rays];
short g_debug_nondirectional_flying_hits;

static real const sense_ray_length = 1.0f;
static real const sense_ray_offset = 0.7f;
static real const sense_ray_offsets[VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS] = { 0.0f, 0.5f, 0.5f, 0.5f, 0.5f, 1.0f, 1.0f, 1.0f, 1.0f };
static real const sense_ray_divergences[VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS] = { 0.0f, 0.3f, 0.3f, 0.3f, 0.3f, 1.0f, 1.0f, 1.0f, 1.0f };
static real const sense_ray_angles[VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS] = { 0.0f, 0.0f, 0.5f * _pi, _pi, 1.5f * _pi, 0.0f, 0.5f * _pi, _pi, 1.5f * _pi };
static real const avoidance_ray_length = 0.7f;
static real const avoidance_ray_angles[VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS] = { 0.0f, 0.25f * _pi, 0.5f * _pi, 0.75f * _pi, _pi, 1.25f * _pi, 1.5f * _pi, 1.75f * _pi };
static real const avoidance_ray_offsets[VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS] = { 0.7f, 1.0f };
static real sense_ray_divergence = 3.0f * k_degrees_to_radians;
static real avoidance_ray_divergence[VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS] = { 30.0f * k_degrees_to_radians, 55.0f * k_degrees_to_radians };

static profile_section ai_moving_vector_avoidance = { "ai_moving_vector_avoidance", NONE, true };

/* ---------- public code */

void actor_move_transform_avoidance_vector(
	vector_avoidance_data *data,
	real_vector3d const *in_vector,
	real_vector3d *out_vector)
{
	*out_vector = *global_zero_vector3d;
	/* the parentheses are needed for the match */
	point_from_line3d((real_point3d const *)out_vector, &data->forward, in_vector->i, (real_point3d *)out_vector);
	point_from_line3d((real_point3d const *)out_vector, &data->left, (in_vector->j), (real_point3d *)out_vector);
	point_from_line3d((real_point3d const *)out_vector, &data->up, (in_vector->k), (real_point3d *)out_vector);
}

void actor_move_initialize(void)
{
	for (short index = 0; index < (short)NUMBEROF(sense_rays); index++)
	{
		real sine_angle = sine(sense_ray_angles[index]);
		real cosine_angle = cosine(sense_ray_angles[index]);
		real sine_divergence = sine(sense_ray_divergence * sense_ray_divergences[index]);
		real cosine_divergence = cosine(sense_ray_divergence * sense_ray_divergences[index]);

		sense_rays[index].length = sense_ray_length;
		sense_rays[index].offset.i = 0.0f;
		sense_rays[index].offset.j = sense_ray_offset * sense_ray_offsets[index] * cosine_angle;
		sense_rays[index].offset.k = sense_ray_offset * sense_ray_offsets[index] * sine_angle;
		sense_rays[index].divergence.i = cosine_divergence;
		sense_rays[index].divergence.j = sine_divergence * cosine_angle;
		sense_rays[index].divergence.k = sine_divergence * sine_angle;
	}

	for (short ring_index = 0; ring_index < (short)NUMBEROF(avoidance_ray_offsets); ring_index++)
	{
		real sine_divergence = sine(avoidance_ray_divergence[ring_index]);
		real cosine_divergence = cosine(avoidance_ray_divergence[ring_index]);

		for (short index = 0; index < (short)NUMBEROF(avoidance_directions); index++)
		{
			real sine_angle = sine(avoidance_ray_angles[index]);
			real cosine_angle = cosine(avoidance_ray_angles[index]);

			avoidance_directions[index].i = 0.0f;
			avoidance_directions[index].j = cosine_angle;
			avoidance_directions[index].k = sine_angle;

			avoidance_rays[index][ring_index].length = avoidance_ray_length;
			scale_vector3d(&avoidance_directions[index], avoidance_ray_offsets[ring_index], &avoidance_rays[index][ring_index].offset);
			scale_vector3d(&avoidance_directions[index], sine_divergence, &avoidance_rays[index][ring_index].divergence);
			avoidance_rays[index][ring_index].divergence.i = cosine_divergence;
		}
	}
}

bool actor_moving_nondirectional_flying_vector_avoidance(
	long actor_index,
	long unit_index,
	real_vector3d *facing_vector,
	real_vector3d *avoidance_impulse,
	real *throttle_scale,
	real *urgency,
	bool forward_movement)
{
	bool result = true;
	profile_enter(ai_moving_vector_avoidance);

	{
		unit_datum *unit = unit_get(unit_index);
		character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, unit->definition_index);
		real nearest_distance = k_real_max;
		real_vector3d desired_facing_vector = *facing_vector;
		real_vector3d const *forward;
		real_vector3d const *left;
		real_vector3d const *up;
		real_vector3d forward_vector;
		real_vector3d left_vector;
		real_vector3d up_vector;
		real avoidance_distance;
		real ray_distances[k_num_avoidance_rays];
		real collision_distance[k_num_avoidance_rays];
		real_point3d position;
		bool collided[k_num_avoidance_rays] = { false, false, false, false };
		real_point3d ray_points[k_num_avoidance_rays];

		avoidance_distance = 0.0f;

		match_assert(THIS_FILE, 431, urgency);
		*urgency = 0.0f;

		if (vehicle_properties->ai_avoidance_distance > 0.0f)
		{
			avoidance_distance = vehicle_properties->ai_avoidance_distance;
		}
		else
		{
			return true;
		}

		set_real_vector3d(avoidance_impulse, 0.0f, 0.0f, 0.0f);

		if (forward_movement)
		{
			forward = &unit->object.forward;
			up = &unit->object.up;
			cross_product3d(up, forward, &left_vector);
			left = &left_vector;
		}
		else
		{
			forward_vector = *facing_vector;
			if (normalize3d(&forward_vector) == 0.0f)
			{
				forward_vector = *global_forward3d;
			}
			cross_product3d(global_up3d, &forward_vector, &left_vector);
			if (normalize3d(&left_vector) == 0.0f)
			{
				left_vector = *global_left3d;
			}
			cross_product3d(&forward_vector, &left_vector, &up_vector);
			if (normalize3d(&up_vector) == 0.0f)
			{
				up_vector = *global_up3d;
			}
			forward = &forward_vector;
			up = &up_vector;
			left = &left_vector;
		}

		position = unit->object.bounding_sphere_center;
		*throttle_scale = 1.0f;

		point_from_line3d(&position, up, (vehicle_properties->ai_pathfinding_radius), &ray_points[_ray_up]);
		point_from_line3d(&position, left, (vehicle_properties->ai_pathfinding_radius), &ray_points[_ray_left]);
		point_from_line3d(&position, up, (-vehicle_properties->ai_pathfinding_radius), &ray_points[_ray_down]);
		point_from_line3d(&position, left, (-vehicle_properties->ai_pathfinding_radius), &ray_points[_ray_right]);

		g_debug_nondirectional_flying_hits = 0;
		g_debug_nondirectional_flying_actor_index = actor_index;
		g_debug_nondirectional_flying_ray_points[_ray_up] = ray_points[_ray_up];
		g_debug_nondirectional_flying_ray_points[_ray_left] = ray_points[_ray_left];
		g_debug_nondirectional_flying_ray_points[_ray_down] = ray_points[_ray_down];
		g_debug_nondirectional_flying_ray_points[_ray_right] = ray_points[_ray_right];

		ray_distances[_ray_up] = avoidance_distance + vehicle_properties->ai_pathfinding_radius;
		ray_distances[_ray_left] = avoidance_distance + vehicle_properties->ai_pathfinding_radius;
		ray_distances[_ray_down] = avoidance_distance + vehicle_properties->ai_pathfinding_radius;
		ray_distances[_ray_right] = avoidance_distance + vehicle_properties->ai_pathfinding_radius;
		g_debug_nondirectional_flying_ray_distances[_ray_up] = ray_distances[_ray_up];
		g_debug_nondirectional_flying_ray_distances[_ray_left] = ray_distances[_ray_left];
		g_debug_nondirectional_flying_ray_distances[_ray_down] = ray_distances[_ray_down];
		g_debug_nondirectional_flying_ray_distances[_ray_right] = ray_distances[_ray_right];

		collision_result collision_result;
		for (short ray_index = 0; ray_index < k_num_avoidance_rays; ray_index++)
		{
			real_vector3d test_vector;
			scale_vector3d(forward, ray_distances[ray_index], &test_vector);
			g_debug_nondirectional_flying_ray_directions[ray_index] = *forward;

			collision_log_begin_user(THIS_FILE, 518, _collision_user_ai_move);
			bool obstructed = collision_test_vector(k_movement_collision_flags, &ray_points[ray_index], &test_vector, unit_index, NONE, &collision_result);
			collision_log_end_user(THIS_FILE, 526);

			if (obstructed)
			{
				real distance;

				match_assert(THIS_FILE, 533, collision_result.t <= 1.01f);

				distance = collision_result.t * ray_distances[ray_index];
				distance -= vehicle_properties->ai_pathfinding_radius;
				if (distance / avoidance_distance < 0.1f)
				{
					distance = 0.1f * avoidance_distance;
					result = false;
				}
				collision_distance[ray_index] = distance;
				collided[ray_index] = true;
				if (collision_distance[ray_index] < nearest_distance)
				{
					nearest_distance = collision_distance[ray_index];
				}
				SET_BIT(g_debug_nondirectional_flying_hits, ray_index, true);
				g_debug_nondirectional_flying_ray_distances[ray_index] = distance;
			}
		}

		if (result)
		{
			real horizontal_angle = 0.0f;
			real vertical_angle = 0.0f;
			real steering_maximum_angle;

			if (vehicle_properties->ai_max_steering_trigger_angle > 0.0f)
			{
				steering_maximum_angle = k_degrees_to_radians * vehicle_properties->ai_max_steering_trigger_angle;
			}
			else
			{
				steering_maximum_angle = k_half_pi;
			}

			if (nearest_distance < k_real_max)
			{
				*throttle_scale = 0.3f + 0.7f * nearest_distance / avoidance_distance;
				*urgency = 1.0f - CLAMP(nearest_distance / avoidance_distance, 0.0f, 1.0f);
			}

			if (collided[_ray_up])
			{
				real fraction = FLOOR(1.0f - collision_distance[_ray_up] / avoidance_distance, 0.0f);
				real angle = steering_maximum_angle * sqrt(fraction);

				angle = CLAMP(angle, 0.0f, steering_maximum_angle);
				vertical_angle += angle;
				avoidance_impulse->k -= sqrt(fraction) * 1.0f;
			}

			if (collided[_ray_left])
			{
				real fraction = FLOOR(1.0f - collision_distance[_ray_left] / avoidance_distance, 0.0f);
				real angle = steering_maximum_angle * sqrt(fraction);

				angle = CLAMP(angle, 0.0f, steering_maximum_angle);
				horizontal_angle -= angle;
				avoidance_impulse->j -= sqrt(fraction) * 1.0f;
			}

			if (collided[_ray_down])
			{
				real fraction = FLOOR(1.0f - collision_distance[_ray_down] / avoidance_distance, 0.0f);
				real angle = steering_maximum_angle * sqrt(fraction);

				angle = CLAMP(angle, 0.0f, steering_maximum_angle);
				vertical_angle -= angle;
				avoidance_impulse->k += sqrt(fraction) * 1.0f;
			}

			if (collided[_ray_right])
			{
				real fraction = FLOOR(1.0f - collision_distance[_ray_right] / avoidance_distance, 0.0f);
				real angle = steering_maximum_angle * sqrt(fraction);

				angle = CLAMP(angle, 0.0f, steering_maximum_angle);
				horizontal_angle += angle;
				avoidance_impulse->j += sqrt(fraction) * 1.0f;
			}

			rotate_vector_about_axis(&desired_facing_vector, left, sine(vertical_angle), cosine(vertical_angle));
			rotate_vector_about_axis(&desired_facing_vector, up, sine(horizontal_angle), cosine(horizontal_angle));
		}

		if (forward_movement)
		{
			*facing_vector = desired_facing_vector;
		}
		else
		{
			real_vector3d forward_component;
			real_vector3d component;
			real_vector3d world_throttle;
			real_vector3d object_left;

			scale_vector3d(forward, avoidance_impulse->i, &forward_component);
			scale_vector3d(left, avoidance_impulse->j, &component);
			add_vectors3d(&forward_component, &component, &world_throttle);
			scale_vector3d(up, avoidance_impulse->k, &component);
			add_vectors3d(&world_throttle, &component, &world_throttle);
			cross_product3d(&unit->object.up, &unit->object.forward, &object_left);
			set_real_vector3d(
				avoidance_impulse,
				dot_product3d(&world_throttle, &unit->object.forward),
				dot_product3d(&world_throttle, &object_left),
				dot_product3d(&world_throttle, &unit->object.up));
		}
	}

	profile_exit(ai_moving_vector_avoidance);
	return result;
}

void debug_nondirectional_flying_vector_avoidance(
	long actor_index)
{
	if (actor_index == g_debug_nondirectional_flying_actor_index)
	{
		match_assert(THIS_FILE, 665, k_num_avoidance_rays < SHORT_BITS);
		for (short ray_index = 0; ray_index < k_num_avoidance_rays; ray_index++)
		{
			real_point3d point;

			point_from_line3d(
				&g_debug_nondirectional_flying_ray_points[ray_index],
				&g_debug_nondirectional_flying_ray_directions[ray_index],
				(g_debug_nondirectional_flying_ray_distances[ray_index]),
				&point);

			if (TEST_BIT(g_debug_nondirectional_flying_hits, ray_index))
			{
				render_debug_line(true, &g_debug_nondirectional_flying_ray_points[ray_index], &point, global_real_argb_red);
			}
			else
			{
				render_debug_line(true, &g_debug_nondirectional_flying_ray_points[ray_index], &point, global_real_argb_white);
			}
		}
	}
}

void actor_move_get_avoidance_direction(
	vector_avoidance_data *data,
	real direction,
	real_vector3d *out_vector)
{
	real angle = k_real_max;

	if (direction < 0.0f || direction >= (real)NUMBEROF(avoidance_directions))
	{
		direction = 0.0f;
	}

	for (short index = 0; index < (short)NUMBEROF(avoidance_directions); index++)
	{
		if (direction < index + 1.0f)
		{
			real fraction = direction - index;
			angle = avoidance_ray_angles[index];
			real next_angle = (index == NUMBEROF(avoidance_directions) - 1) ? avoidance_ray_angles[0] : avoidance_ray_angles[index + 1];
			angle = next_angle * fraction + (1.0f - fraction) * angle;
			break;
		}
	}

	if (angle == k_real_max)
	{
		angle = 0.0f;
		error(_error_silent, "warning: actor_move_get_avoidance_vector couldn't find out-of-bounds direction %.4f", (double)direction);
	}

	match_assert(THIS_FILE, 742, (angle >= 0.0f) && (angle < _full_circle));

	real_vector3d local_vector;
	set_real_vector3d(&local_vector, 0.0f, cosine(angle), sine(angle));
	actor_move_transform_avoidance_vector(data, &local_vector, out_vector);
}
