/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/path.h"
#include "ai/path_obstacles.h"
#include "cache/cache_files.h"
#include "devices/device_machines.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collision_model_definitions.h"
#include "physics/collisions.h"
#include "render/old_render_debug.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\path_obstacles.cpp"

/* ---------- prototypes */

static bool circle_intersect_ray(real_point2d const *center, real radius, real_point2d const *point, real_vector2d const *direction, real *distance);
static void circle_tangents(real_vector2d const *direction, real distance, real radius, real_vector2d *right_direction, real_vector2d *left_direction, real *tangent_distance);

/* ---------- code */

void obstacles_new(
	obstacles *obstacles)
{
	obstacles->obstacle_count = 0;
	obstacles->disc_count = 0;
	obstacles->disc_optional_count = 0;
}

bool obstacles_add_disc(
	obstacles *obstacles,
	long object_index,
	short flags,
	real_point3d const *center,
	real radius)
{
	disc *disc;

	match_assert(THIS_FILE, 112, obstacles->disc_count>=0 && obstacles->disc_count<=MAXIMUM_DISC_COUNT);
	match_assert(THIS_FILE, 113, obstacles->obstacle_count>=0 && obstacles->obstacle_count<=obstacles->disc_count);

	if (obstacles->disc_count == MAXIMUM_DISC_COUNT)
	{
		return false;
	}

	disc = &obstacles->discs[obstacles->disc_count++];

	if (TEST_FLAG(flags, _disc_optional_bit))
	{
		obstacles->disc_optional_count++;
	}

	disc->flags = flags;
	disc->obstacle_index = NONE;
	disc->object_index = object_index;
	project_point3d(center, _z, true, &disc->center);
	disc->radius = radius;
	disc->z = center->z;

	return true;
}

void obstacles_get_discs_in_sphere(
	obstacles *obstacles,
	real_point3d const *center,
	real radius,
	real_vector3d const *movement_direction,
	long ignore_source_object_index,
	long ignore_target_object_index)
{
	long object_indices[256];
	short object_count;
	short object_num;

	match_vassert(THIS_FILE, 157, ignore_source_object_index != NONE, "matt is bad.");

	object_count = objects_in_sphere(
		FLAG(_object_class_collideable),
		_object_mask_unit | _object_mask_scenery | _object_mask_machine,
		&object_get(ignore_source_object_index)->object.location,
		center,
		radius,
		object_indices,
		NUMBEROF(object_indices));

	for (object_num = 0; object_num < object_count; object_num++)
	{
		long object_index = object_indices[object_num];
		object_datum *object = object_get(object_index);

		if (object_index == ignore_source_object_index || object_index == ignore_target_object_index)
		{
			continue;
		}

		if (TEST_FLAG(object->object.flags, _object_static_pathfinding_bit))
		{
			continue;
		}

		if (TEST_FLAG(object->object.flags, _object_hidden_bit))
		{
			continue;
		}

		if (object->object.type == _object_type_biped && TEST_FLAG(object->object.damage_flags, _object_dead_bit))
		{
			continue;
		}

		if (object->object.type == _object_type_machine)
		{
			machine_definition *machine_definition = machine_definition_get(object->definition_index);

			if (!TEST_FLAG(machine_definition->machine.flags, _machine_is_pathfinding_obstacle_bit) ||
				(TEST_FLAG(machine_definition->machine.flags, _machine_is_not_pathfinding_obstacle_when_open_bit) && ((machine_datum *)object)->device.position == 1.0f))
			{
				continue;
			}
		}

		if (point_in_sphere(center, &object->object.bounding_sphere_center, (object->object.bounding_sphere_radius) + radius))
		{
			object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

			if (TEST_FLAG(object_definition->object.flags, _object_not_pathfinding_obstacle_bit))
			{
			}
			else if (object_definition->object.model.index != NONE)
			{
				s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

				if (model_definition->collision_model.index != NONE)
				{
					collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, model_definition->collision_model.index);

					if (collision_model->pathfinding_spheres.count > 0)
					{
						real_matrix4x3 world_matrix;
						short sphere_index;

						object_get_world_matrix(object_index, &world_matrix);

						for (sphere_index = 0; sphere_index < collision_model->pathfinding_spheres.count; sphere_index++)
						{
							real_point3d transformed_center;
							real transformed_radius;
							real_vector3d p;
							real r;
							collision_model_pathfinding_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&collision_model->pathfinding_spheres, sphere_index, collision_model_pathfinding_sphere);

							if (sphere->node_index != NONE)
							{
								real_matrix4x3 *matrix = object_get_node_matrix(object_index, sphere->node_index);

								matrix4x3_transform_point(matrix, &sphere->center, &transformed_center);
								transformed_radius = matrix->scale * sphere->radius;
							}
							else
							{
								matrix4x3_transform_point(&world_matrix, &sphere->center, &transformed_center);
								transformed_radius = world_matrix.scale * sphere->radius;
							}

							if (transformed_center.z + transformed_radius + 1.0f < center->z && movement_direction->k > -0.2f)
							{
							}
							else if (transformed_center.z - transformed_radius - 1.0f > center->z && movement_direction->k < 0.2f)
							{
							}
							else
							{
								vector_from_points3d(center, &transformed_center, &p);
								r = radius + transformed_radius;

								if (p.i * p.i + p.j * p.j + 4.0f * p.k * p.k <= r * r)
								{
									short flags = 0;

									if (object->object.type == _object_type_biped &&
										dot_product3d(&p, movement_direction) > 0.0f &&
										dot_product3d(&object->object.translational_velocity, movement_direction) > 2.0f / TICKS_PER_SECOND)
									{
										SET_FLAG(flags, _disc_optional_bit, true);
									}

									obstacles_add_disc(obstacles, object_index, flags, &transformed_center, transformed_radius);
								}
							}
						}
					}
				}
			}
		}
	}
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
			disc const *disc = obstacles_get_disc(obstacles, disc_index);

			if (point_in_circle(center, &disc->center, (disc->radius) + radius))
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
			disc const *disc = obstacles_get_disc(obstacles, disc_index);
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
	disc const *disc = obstacles_get_disc(obstacles, disc_index);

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

void obstacles_disc_neighborhood(
	obstacles const *obstacles,
	real radius,
	short seed_disc_index,
	byte *disc_flags)
{
	match_assert(THIS_FILE, 435, obstacles->disc_count>=0 && obstacles->disc_count<=MAXIMUM_DISC_COUNT);

	csmemset(disc_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(obstacles->disc_count) * sizeof(unsigned long));

	if (seed_disc_index != NONE)
	{
		short stack[MAXIMUM_DISC_COUNT];
		short stack_top = 0;

		match_assert(THIS_FILE, 444, seed_disc_index>=0 && seed_disc_index<obstacles->disc_count);
		BIT_VECTOR_SET_FLAG((unsigned long *)disc_flags, seed_disc_index, true);
		match_assert(THIS_FILE, 448, stack_top<MAXIMUM_DISC_COUNT);
		stack[stack_top++] = seed_disc_index;

		while (stack_top > 0)
		{
			short disc_index;
			disc const *seed_disc = obstacles_get_disc(obstacles, stack[--stack_top]);

			for (disc_index = 0; disc_index < obstacles->disc_count; disc_index++)
			{
				if (!BIT_VECTOR_TEST_FLAG((unsigned long *)disc_flags, disc_index))
				{
					disc const *disc = obstacles_get_disc(obstacles, disc_index);

					if (point_in_circle(&seed_disc->center, &disc->center, (radius + seed_disc->radius) + (radius + disc->radius)))
					{
						BIT_VECTOR_SET_FLAG((unsigned long *)disc_flags, disc_index, true);
						match_assert(THIS_FILE, 469, stack_top<MAXIMUM_DISC_COUNT);
						stack[stack_top++] = disc_index;
					}
				}
			}
		}
	}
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
			disc *disc = &obstacles->discs[disc_index];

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
				byte obstacle_flags[MAXIMUM_DISC_COUNT / CHAR_BITS];
				short disc_index;

				obstacles_disc_neighborhood(obstacles, radius, seed_disc_index, obstacle_flags);

				for (disc_index = 0; disc_index < obstacles->disc_count; disc_index++)
				{
					if (BIT_VECTOR_TEST_FLAG((unsigned long *)obstacle_flags, disc_index))
					{
						obstacles->discs[disc_index].obstacle_index = obstacle_index;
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
	real_argb_color red = { 1.0f, 1.0f, 0.0f, 0.0f };
	short disc_index;

	for (disc_index = 0; disc_index < obstacles->disc_count; disc_index++)
	{
		disc const *disc = obstacles_get_disc(obstacles, disc_index);
		unsigned long flags = FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit);
		collision_result collision;
		real_point3d point;
		real_vector3d vector;
		real_argb_color const *cur_color;

		match_assert(THIS_FILE, 579, disc->obstacle_index>=0 && disc->obstacle_index<obstacles->obstacle_count);
		set_real_point3d(&point, disc->center.x, disc->center.y, disc->z);
		set_real_vector3d(&vector, 0.0f, 0.0f, (disc->radius + radius) * -2.0f);

		cur_color = colors;
		if (TEST_FLAG(disc->flags, _disc_contains_goal_bit))
		{
			cur_color = &red;
		}

		if (collision_test_vector(flags, &point, &vector, NONE, &collision))
		{
			OLD_render_debug_circle(true, &collision.plane, _z, true, &disc->center, disc->radius, cur_color, 1.0f / 64.0f);

			if (radius > 0.0f)
			{
				OLD_render_debug_circle(true, &collision.plane, _z, true, &disc->center, disc->radius + radius, cur_color, 1.0f / 64.0f);
			}
		}
		else
		{
			OLD_render_debug_sphere(true, &point, disc->radius, cur_color);

			if (radius > 0.0f)
			{
				OLD_render_debug_sphere(true, &point, disc->radius + radius, cur_color);
			}
		}
	}
}
