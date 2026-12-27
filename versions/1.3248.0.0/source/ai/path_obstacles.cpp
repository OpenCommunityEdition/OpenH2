#include "mcc/vista.h"

/* ---------- headers */

#define TRANSFORM_COMPARISON_WITH_LOCALS /* see physics/havok_math.h */
#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_hint_definitions.h"
#include "ai/path.h"
#include "ai/path_obstacles.h"
#include "ai/props.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "devices/device_machines.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/character_physics_mode_ground.h"
#include "physics/collision_model_definitions.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "physics/physics_model_definitions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\path_obstacles.cpp"

enum
{
	_object_mask_pathfinding_obstacle = _object_mask_unit | _object_mask_scenery | _object_mask_machine | _object_mask_crate
};

enum
{
	_pathfinding_sphere_remains_when_open_bit = 0,
	_pathfinding_sphere_vehicle_only_bit = 1,
	_pathfinding_sphere_sectors_bit = 2
};

static real const k_hint_facing_dot = 0.95f;
static real const k_hint_broadly_facing_dot = 0.86602539f;

/* ---------- prototypes */

static bool circle_intersect_ray(real_point2d const *center, real radius, real_point2d const *point, real_vector2d const *direction, real *distance);
static void circle_tangents(real_vector2d const *direction, real distance, real radius, real_vector2d *right_direction, real_vector2d *left_direction, real *tangent_distance);
static void obstacles_disc_neighborhood(obstacles const *obstacles, real radius, short seed_disc_index, c_static_flags<MAXIMUM_DISC_COUNT> *disc_flags);

/* ---------- globals */

static profile_section ai_moving_obstacles_in_sphere_section = { "ai_moving_obstacles_in_sphere", NONE, true };

/* ---------- code */

void obstacles_new(
	obstacles *obstacles)
{
	obstacles->obstacle_count = 0;
	obstacles->disc_count = 0;
	obstacles->disc_optional_count = 0;
	obstacles->high_threshold_disc_count = 0;
	obstacles->medium_threshold_disc_count = 0;
}

short obstacles_test_circle(
	obstacles const *obstacles,
	short ignore_disc_index,
	real_point2d const *center,
	real radius)
{
	short disc_index;

	for (disc_index = 0; disc_index < obstacles->disc_count; disc_index++)
	{
		if (disc_index != ignore_disc_index)
		{
			struct disc const *disc = obstacles_get_disc(obstacles, disc_index);

			if (point_in_circle(center, &disc->center, disc->radius + radius))
			{
				return disc_index;
			}
		}
	}

	return NONE;
}

bool obstacles_test_pill(
	obstacles const *obstacles,
	short ignore_disc_index,
	real_point2d const *point,
	real_vector2d const *direction,
	real radius,
	real distance,
	bool ignore_optional,
	obstacles_test_pill_result *result)
{
	short disc_index;

	result->distance = distance;
	result->disc_index = NONE;
	result->obstacle_index = NONE;

	for (disc_index = 0; disc_index < obstacles->disc_count; disc_index++)
	{
		if (disc_index != ignore_disc_index)
		{
			struct disc const *disc = obstacles_get_disc(obstacles, disc_index);
			real disc_distance;

			if (ignore_optional && TEST_FLAG(disc->flags, _disc_optional_bit))
			{
			}
			else if (circle_intersect_ray(&disc->center, disc->radius + radius, point, direction, &disc_distance))
			{
				if (result->distance > disc_distance)
				{
					result->distance = disc_distance;
					result->disc_index = disc_index;
					result->obstacle_index = disc->obstacle_index;
				}
			}
		}
	}

	return result->disc_index != NONE;
}

static bool circle_intersect_ray(
	real_point2d const *center,
	real radius,
	real_point2d const *point,
	real_vector2d const *direction,
	real *distance)
{
	real_vector2d x;
	real xv;

	vector_from_points2d(point, center, &x);
	xv = dot_product2d(&x, direction);

	if (xv > 0.0f)
	{
		real d;
		real xx_rr = magnitude_squared2d(&x) - radius * radius;

		if (xx_rr <= 0.0f)
		{
			*distance = 0.0f;
			return true;
		}

		d = xv * xv - xx_rr;

		if (d >= 0.0f)
		{
			*distance = xv - square_root(d);
			return true;
		}
	}

	return false;
}

void obstacles_disc_tangents(
	obstacles const *obstacles,
	short disc_index,
	real_point2d const *point,
	real radius,
	real_vector2d *right_direction,
	real_vector2d *left_direction,
	real *tangent_distance)
{
	real_vector2d direction;
	real distance;
	real const radius_epsilon = 1.0f / 256.0f;
	struct disc const *disc = obstacles_get_disc(obstacles, disc_index);

	vector_from_points2d(point, &disc->center, &direction);
	distance = normalize2d(&direction);

	if (distance > 0.0f)
	{
		circle_tangents(&direction, distance, disc->radius + radius + radius_epsilon, right_direction, left_direction, tangent_distance);
	}
	else
	{
		set_real_vector2d(right_direction, 0.0f, -1.0f);
		set_real_vector2d(left_direction, 0.0f, 1.0f);
		*tangent_distance = 0.0f;
	}
}

static void circle_tangents(
	real_vector2d const *direction,
	real distance,
	real radius,
	real_vector2d *right_direction,
	real_vector2d *left_direction,
	real *tangent_distance)
{
	real c;
	real s = 1.0f;

	if (distance > 0.0f)
	{
		s = radius / distance;
		s = MIN(s, 1.0f);
	}

	c = square_root(1.0f - s * s);
	rotate_vector2d(direction, -s, c, right_direction);
	rotate_vector2d(direction, s, c, left_direction);
	*tangent_distance = distance * c;
}

void obstacles_recompute(
	obstacles *obstacles,
	real radius)
{
	obstacles->obstacle_count = 0;

	{
		short disc_index;

		for (disc_index = 0; disc_index < obstacles->disc_count; disc_index++)
		{
			struct disc *disc = &obstacles->discs[disc_index];

			disc->obstacle_index = NONE;
		}
	}

	{
		short seed_disc_index;

		for (seed_disc_index = 0; seed_disc_index < obstacles->disc_count; seed_disc_index++)
		{
			if (obstacles->discs[seed_disc_index].obstacle_index == NONE)
			{
				short obstacle_index = obstacles->obstacle_count++;
				c_static_flags<MAXIMUM_DISC_COUNT> obstacle_flags;
				short disc_index;

				obstacles_disc_neighborhood(obstacles, radius, seed_disc_index, &obstacle_flags);

				for (disc_index = 0; disc_index < obstacles->disc_count; disc_index++)
				{
					if (obstacle_flags.test(disc_index))
					{
						obstacles->discs[disc_index].obstacle_index = obstacle_index;
					}
				}
			}
		}
	}
}

static void obstacles_disc_neighborhood(
	obstacles const *obstacles,
	real radius,
	short seed_disc_index,
	c_static_flags<MAXIMUM_DISC_COUNT> *disc_flags)
{
	match_assert(THIS_FILE, 961, obstacles->disc_count>=0 && obstacles->disc_count<=MAXIMUM_DISC_COUNT);

	csmemset(disc_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(obstacles->disc_count) * sizeof(unsigned long));

	if (seed_disc_index != NONE)
	{
		short stack[MAXIMUM_DISC_COUNT];
		short stack_top = 0;

		match_assert(THIS_FILE, 970, seed_disc_index>=0 && seed_disc_index<obstacles->disc_count);
		disc_flags->set(seed_disc_index, true);
		match_assert(THIS_FILE, 974, stack_top<MAXIMUM_DISC_COUNT);
		stack[stack_top++] = seed_disc_index;

		while (stack_top > 0)
		{
			short disc_index;
			disc const *seed_disc = obstacles_get_disc(obstacles, stack[--stack_top]);

			for (disc_index = 0; disc_index < obstacles->disc_count && stack_top < MAXIMUM_DISC_COUNT; disc_index++)
			{
				if (!disc_flags->test(disc_index))
				{
					struct disc const *disc = obstacles_get_disc(obstacles, disc_index);

					if (point_in_circle(&seed_disc->center, &disc->center, (seed_disc->radius + radius) + (disc->radius + radius)))
					{
						disc_flags->set(disc_index, true);
						match_assert(THIS_FILE, 995, stack_top >= 0 && stack_top < _countof(stack));
						stack[stack_top++] = disc_index;
					}
				}
			}
		}
	}
}

void render_debug_obstacles(
	obstacles const *obstacles,
	real radius)
{
	static real_argb_color colors[MAXIMUM_DISC_COUNT] =
	{
		{ 1.0f, 1.0f, 1.0f, 0.5f },
		{ 1.0f, 1.0f, 1.0f, 0.0f },
		{ 1.0f, 1.0f, 0.5f, 1.0f },
		{ 1.0f, 1.0f, 0.5f, 0.5f },
		{ 1.0f, 1.0f, 0.5f, 0.0f },
		{ 1.0f, 1.0f, 0.0f, 1.0f },
		{ 1.0f, 1.0f, 0.0f, 0.5f },
		{ 1.0f, 1.0f, 0.0f, 0.0f },
		{ 1.0f, 0.5f, 1.0f, 1.0f },
		{ 1.0f, 0.5f, 1.0f, 0.5f },
		{ 1.0f, 0.5f, 1.0f, 0.0f },
		{ 1.0f, 0.5f, 0.5f, 1.0f },
		{ 1.0f, 0.5f, 0.5f, 0.5f },
		{ 1.0f, 0.5f, 0.5f, 0.0f },
		{ 1.0f, 0.5f, 0.0f, 1.0f },
		{ 1.0f, 0.5f, 0.0f, 0.5f },
		{ 1.0f, 0.5f, 0.0f, 0.0f },
		{ 1.0f, 0.0f, 1.0f, 1.0f },
		{ 1.0f, 0.0f, 1.0f, 0.5f },
		{ 1.0f, 0.0f, 1.0f, 0.0f },
		{ 1.0f, 0.0f, 0.5f, 1.0f },
		{ 1.0f, 0.0f, 0.5f, 0.5f },
		{ 1.0f, 0.0f, 0.5f, 0.0f },
		{ 1.0f, 0.0f, 0.0f, 1.0f },
		{ 1.0f, 0.0f, 0.0f, 0.5f }
	};
	short disc_index;

	for (disc_index = 0; disc_index < obstacles->disc_count; disc_index++)
	{
		struct disc const *disc = obstacles_get_disc(obstacles, disc_index);
		unsigned long flags = FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit);
		collision_result collision;
		real_point3d point;
		real_vector3d vector;
		real_argb_color const *cur_color;

		match_assert(THIS_FILE, 1101, disc->obstacle_index>=0 && disc->obstacle_index<obstacles->obstacle_count);
		set_real_point3d(&point, disc->center.x, disc->center.y, disc->z);
		set_real_vector3d(&vector, 0.0f, 0.0f, (disc->radius + radius) * -2.0f);

		cur_color = colors;
		if (TEST_FLAG(disc->flags, _disc_blocking_bit))
		{
			cur_color = global_real_argb_red;
		}
		else if (TEST_FLAG(disc->flags, _disc_contains_goal_bit))
		{
			cur_color = global_real_argb_purple;
		}

		if (collision_test_vector(flags, &point, &vector, NONE, NONE, &collision))
		{
			render_debug_circle(true, &collision.plane, _z, true, &disc->center, disc->radius, cur_color, 1.0f / 64.0f);

			if (radius > 0.0f)
			{
				render_debug_circle(true, &collision.plane, _z, true, &disc->center, disc->radius + radius, cur_color, 1.0f / 64.0f);
			}
		}
		else
		{
			render_debug_sphere(true, &point, disc->radius, cur_color);

			if (radius > 0.0f)
			{
				render_debug_sphere(true, &point, disc->radius + radius, cur_color);
			}
		}
	}
}
