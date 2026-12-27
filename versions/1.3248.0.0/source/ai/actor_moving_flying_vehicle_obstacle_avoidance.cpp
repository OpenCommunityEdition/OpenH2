#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_moving_flying_vehicle_obstacle_avoidance.cpp"

#define _full_circle (2.0f * _pi)

enum
{
	_ray_up = 0,
	_ray_left,
	_ray_down,
	_ray_right,
	k_num_avoidance_rays,
};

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

void debug_nondirectional_flying_vector_avoidance(
	long actor_index)
{
	if (actor_index == g_debug_nondirectional_flying_actor_index)
	{
		match_assert(THIS_FILE, 666, k_num_avoidance_rays < SHORT_BITS);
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

	match_assert(THIS_FILE, 743, (angle >= 0.0f) && (angle < _full_circle));

	real_vector3d local_vector;
	set_real_vector3d(&local_vector, 0.0f, cosine(angle), sine(angle));
	actor_move_transform_avoidance_vector(data, &local_vector, out_vector);
}
