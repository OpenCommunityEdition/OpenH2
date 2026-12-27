/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/path_obstacles.h"
#include "ai/path.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/collisions.h"
#include "render/old_render_debug.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\sector_geometry.cpp"

/* ---------- types */

/* where a line enters and leaves a sector */
struct pathfinding_test_line2d_result
{
	real enter_t;
	long enter_link_index;
	long enter_sector_index;
	real exit_t;
	long exit_link_index;
	long exit_sector_index;
};

/* ---------- prototypes */

bool pathfinding_test_ray2d_helper(
	pathfinding_data const *pf_data,
	long current_sector_index,
	long link_index,
	real_point3d const *start_point,
	real_vector2d const *direction,
	real_plane3d const *decision_plane,
	long *next_sector_index,
	bool rev,
	real cw_distance,
	real ccw_distance,
	real_point3d *pright,
	real_point3d *pleft,
	path_collision_result *result);
static bool pill2d_verify_collision_helper(
	pathfinding_data const *pf_data,
	real_point3d const *collision_point,
	long collision_sector_index,
	real_point3d const *end_point,
	long end_sector_index);

/* ---------- globals */

static profile_section profile_section_ai_path_test_ray2d_sector = { "ai_path_test_ray2d_sector", NONE, true };
static profile_section profile_section_ai_path_test_ray2d = { "ai_path_test_ray2d", NONE, true };

bool new_test_ray_2d_failure_valid;
bool test_ray_2d_failure_valid;
real_point3d test_ray_2d_failure_start_point;
real_vector3d test_ray_2d_failure_direction;
long test_ray_2d_failure_start_sector;
real test_ray_2d_failure_distance;
real test_ray_2d_failure_error_distance;

/* ---------- code */

bool pathfinding_test_line2d(
	pathfinding_data const *pf_data,
	long sector_index,
	real_point2d const *point,
	real_vector2d const *direction,
	pathfinding_test_line2d_result *result)
{
	runtime_link_iterator iterator;
	sector_link *slink;

	result->enter_t = -REAL_MAX;
	result->exit_t = REAL_MAX;
	result->enter_link_index = NONE;
	result->enter_sector_index = NONE;
	result->exit_link_index = NONE;
	result->exit_sector_index = NONE;

	runtime_link_iterator_new(&iterator, pf_data, sector_index, true);

	while ((slink = runtime_link_iterator_next(&iterator)) != NULL)
	{
		bool link_reversed = iterator.reversed;
		real_point3d *p0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, slink->index, sector_vertex)->point;
		real_point3d *p1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, slink->index2, sector_vertex)->point;
		real_vector2d w;
		real_vector2d x;
		real vw;
		real wx;

		vector_from_points2d((real_point2d const *)p0, (real_point2d const *)p1, &w);
		vector_from_points2d((real_point2d const *)p0, point, &x);
		vw = cross_product2d(direction, &w);
		wx = cross_product2d(&w, &x);

		if (vw != 0.0f)
		{
			real t = wx / vw;

			if ((vw < 0.0f) != link_reversed)
			{
				if (result->enter_t < t)
				{
					result->enter_t = t;
					result->enter_link_index = iterator.link_index;
					result->enter_sector_index = slink->sectors[!link_reversed];
				}
			}
			else
			{
				if (result->exit_t > t)
				{
					result->exit_t = t;
					result->exit_link_index = iterator.link_index;
					result->exit_sector_index = slink->sectors[!link_reversed];
				}
			}
		}
		else if ((wx < 0.0f) != link_reversed)
		{
			result->enter_t = REAL_MAX;
			result->exit_t = -REAL_MAX;
			result->enter_link_index = iterator.link_index;
			result->enter_sector_index = slink->sectors[!link_reversed];
			result->exit_link_index = iterator.link_index;
			result->exit_sector_index = slink->sectors[!link_reversed];
		}
	}

	return result->enter_t > result->exit_t;
}

bool pathfinding_test_ray2d_helper(
	pathfinding_data const *pf_data,
	long current_sector_index,
	long link_index,
	real_point3d const *start_point,
	real_vector2d const *direction,
	real_plane3d const *decision_plane,
	long *next_sector_index,
	bool rev,
	real cw_distance,
	real ccw_distance,
	real_point3d *pright,
	real_point3d *pleft,
	path_collision_result *result)
{
	bool return_value = false;

	profile_function_enter(ai_path_test_ray2d_helper);

	if (ccw_distance >= 0.0f && cw_distance <= 0.0f)
	{
		sector_link *slink = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		long other_sector_index = slink->sectors[!rev];
		sector *next_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, other_sector_index, sector);

		result->collision = !TEST_FLAG(next_sector->flags, _sector_walkable);
		result->sector_index = current_sector_index;
		result->link_index = link_index;

		{
			real_vector2d w;
			real_vector2d x;
			real vw;
			real wx;

			vector_from_points2d((real_point2d const *)pleft, (real_point2d const *)pright, &w);
			vector_from_points2d((real_point2d const *)pleft, (real_point2d const *)start_point, &x);
			vw = cross_product2d(direction, &w);
			wx = cross_product2d(&w, &x);

			if (vw != 0.0f)
			{
				result->t = wx / vw;
				point_from_line2d((real_point2d const *)start_point, direction, result->t, (real_point2d *)&result->point);
				result->point.z = start_point->z;
				result->t = FLOOR(result->t, 0.0f);
			}
			else
			{
				result->t = 0.0f;
				result->point = *start_point;
			}
		}

		if (!result->collision && next_sector_index != NULL)
		{
			*next_sector_index = other_sector_index;
		}

		return_value = true;
	}

	profile_function_exit(ai_path_test_ray2d_helper);

	return return_value;
}

bool pathfinding_test_line_segment2d(
	pathfinding_data const *pf_data,
	real_point3d const *start,
	long start_sector_index,
	real_point3d const *end_point,
	long end_sector_index,
	path_collision_result *result)
{
	real_vector3d direction;
	real distance;

	vector_from_points3d(start, end_point, &direction);
	direction.k = 0.0f;
	distance = normalize3d(&direction);

	return pathfinding_test_ray2d(pf_data, start, start_sector_index, end_sector_index, &direction, distance, result);
}

bool pathfinding_test_ray2d(
	pathfinding_data const *pf_data,
	real_point3d const *start,
	long start_sector_index,
	long end_sector_index,
	real_vector3d const *direction,
	real distance,
	path_collision_result *result)
{
	short iteration_count;
	bool return_value = false;
	long current_sector_index;
	long last_sector_index;
	real current_t;

	profile_enter(profile_section_ai_path_test_ray2d);

	current_sector_index = start_sector_index;
	last_sector_index = NONE;
	iteration_count = 0;

	result->collision = false;
	result->sector_index = NONE;
	result->link_index = NONE;
	result->t = distance;

	current_t = -0.1f;

	if (start_sector_index != end_sector_index)
	{
		sector *current_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, start_sector_index, sector);
		real_vector3d decision_plane_normal;

		cross_product3d(global_up3d, direction, &decision_plane_normal);

		real mag = magnitude3d(&decision_plane_normal);
		if (mag > 0.00001)
		{
			real_plane3d decision_plane;
			long next_sector_index;

			plane3d_from_point_and_normal(&decision_plane, start, &decision_plane_normal);

			next_sector_index = start_sector_index;

			while (next_sector_index != NONE)
			{
				sector_link *slink;
				bool success;
				bool first_environment_link;
				runtime_link_iterator iterator;
				real_point3d *pright;
				real_point3d *pleft;
				real cw_distance;
				real ccw_distance;

				profile_enter(profile_section_ai_path_test_ray2d_sector);
				profile_exit(profile_section_ai_path_test_ray2d_sector);

				last_sector_index = current_sector_index;
				current_sector_index = next_sector_index;
				next_sector_index = NONE;

				if (current_sector_index == end_sector_index)
				{
					break;
				}

				current_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, current_sector_index, sector);
				success = false;
				first_environment_link = true;
				runtime_link_iterator_new(&iterator, pf_data, current_sector_index, true);

				while ((slink = runtime_link_iterator_next(&iterator)) != NULL)
				{
					bool is_hanging_link = TEST_FLAG(slink->flags, _sector_link_magic_hanging_link);

					success = true;

					if (TEST_FLAG(current_sector->flags, _sector_source_environment) && is_hanging_link)
					{
						long other_sector_index = slink->sectors[slink->sectors[1] != current_sector_index];
						sector *other_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, other_sector_index, sector);

						match_assert(THIS_FILE, 507, !TEST_FLAG(other_sector->flags, _sector_source_environment));
						success = TEST_FLAG(other_sector->flags, _sector_walkable);
					}

					if (success)
					{
						if (is_hanging_link)
						{
							pleft = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, iterator.vertex_index, sector_vertex)->point;

							if (iterator.reversed)
							{
								pright = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, slink->index2, sector_vertex)->point;
							}
							else
							{
								pright = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, slink->index, sector_vertex)->point;
							}

							cw_distance = plane3d_distance_to_point(&decision_plane, pright);
							ccw_distance = plane3d_distance_to_point(&decision_plane, pleft);
						}
						else
						{
							if (first_environment_link)
							{
								if (iterator.reversed)
								{
									pright = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, slink->index2, sector_vertex)->point;
								}
								else
								{
									pright = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, slink->index, sector_vertex)->point;
								}

								cw_distance = plane3d_distance_to_point(&decision_plane, pright);
								first_environment_link = false;
							}
							else
							{
								cw_distance = ccw_distance;
								pright = pleft;
							}

							pleft = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, iterator.vertex_index, sector_vertex)->point;
							ccw_distance = plane3d_distance_to_point(&decision_plane, pleft);
						}

						success = pathfinding_test_ray2d_helper(
							pf_data,
							current_sector_index,
							iterator.link_index,
							start,
							(real_vector2d const *)direction,
							&decision_plane,
							&next_sector_index,
							iterator.reversed,
							cw_distance,
							ccw_distance,
							pright,
							pleft,
							result);
					}

					if (success)
					{
						if (next_sector_index != last_sector_index)
						{
							if ((result->t - current_t) < -0.1 && iteration_count > 0)
							{
								error(_error_silent, "AI WARNING: pathfinding_test_ray2d found non-convex sector %i ! Tell Damian!", current_sector_index);
								return_value = false;
								goto successful_exit;
							}

							current_t = result->t;

							if ((result->t - distance) > 0.0001)
							{
								if (end_sector_index == NONE || end_sector_index == result->sector_index)
								{
									result->collision = false;
									result->link_index = NONE;
									result->sector_index = current_sector_index;
									result->t = distance;
									point_from_line3d(start, direction, distance, &result->point);
									return_value = false;
									goto exit;
								}
								else
								{
									result->collision = true;
									result->link_index = NONE;
									result->sector_index = current_sector_index;
									result->t = 0.0f;
									point_from_line3d(start, direction, distance, &result->point);
									return_value = true;
									goto exit;
								}
							}

							if (result->collision)
							{
								return_value = true;
								goto exit;
							}

							if (iteration_count > 1000)
							{
								error(_error_silent, "AI WARNING: pathfinding_test_ray2d ran for > 1000 iterations! Tell Damian!");
								return_value = false;
								goto successful_exit;
							}

							iteration_count++;
							break;
						}
					}

					success = false;
				}

				if (!success)
				{
					result->collision = true;
					result->link_index = NONE;
					result->sector_index = current_sector_index;
					result->t = distance;
					point_from_line3d(start, direction, distance, &result->point);
					return_value = true;
					goto exit;
				}
			}
		}
	}

successful_exit:
	result->collision = false;
	result->link_index = NONE;
	result->sector_index = current_sector_index;
	result->t = distance;
	point_from_line3d(start, direction, distance, &result->point);

exit:
	profile_exit(profile_section_ai_path_test_ray2d);

	return return_value;
}

static bool pill2d_verify_collision_helper(
	pathfinding_data const *pf_data,
	real_point3d const *collision_point,
	long collision_sector_index,
	real_point3d const *end_point,
	long end_sector_index)
{
	bool collided = true;
	real_vector3d temp_direction;
	real temp_distance;

	vector_from_points3d(collision_point, end_point, &temp_direction);
	temp_distance = normalize3d(&temp_direction);

	if (temp_distance > 0.0f)
	{
		path_collision_result temp_result;

		collided = pathfinding_test_ray2d(pf_data, collision_point, collision_sector_index, end_sector_index, &temp_direction, temp_distance, &temp_result);
	}
	else
	{
		collided = false;
	}

	return collided;
}

bool pathfinding_test_pill2d(
	pathfinding_data const *pf_data,
	bool ignore_broken_surfaces,
	obstacles const *obstacles,
	short ignore_disc_index,
	real_point2d const *point,
	long sector_index,
	long end_sector_index,
	real_vector2d const *direction,
	real radius,
	real distance,
	bool ignore_structure,
	bool endpoint_is_goal,
	bool ignore_optional,
	pathfinding_test_pill2d_result *result)
{
	bool obstructed = false;
	real accept_distance;
	real_point3d start_point3d;
	real_vector3d dir;

	result->distance = distance;
	result->sector_index = NONE;
	result->link_index = NONE;
	result->disc_index = NONE;
	result->obstacle_index = NONE;

	accept_distance = endpoint_is_goal ? distance - radius : distance;

	start_point3d.x = point->x;
	start_point3d.y = point->y;
	start_point3d.z = 0.0f;

	dir.i = direction->i;
	dir.j = direction->j;
	dir.k = 0.0f;

	if (!ignore_structure)
	{
		path_collision_result left;
		real_vector3d offset;
		real_point3d end_point;
		path_collision_result middle;
		path_collision_result temp_collision;
		path_collision_result right;

		point_from_line3d(&start_point3d, &dir, distance, &end_point);

		if (pathfinding_test_ray2d(pf_data, &start_point3d, sector_index, end_sector_index, &dir, distance, &middle) &&
			middle.t < accept_distance)
		{
			obstructed = true;
			result->distance = middle.t;
			result->link_index = middle.link_index;
		}

		perpendicular2d(direction, (real_vector2d *)&offset);
		offset.k = 0.0f;

		pathfinding_test_ray2d(pf_data, &start_point3d, sector_index, NONE, &offset, radius, &temp_collision);

		if (pathfinding_test_ray2d(pf_data, &temp_collision.point, temp_collision.sector_index, NONE, &dir, result->distance, &left) &&
			left.t < result->distance &&
			left.t < accept_distance)
		{
			bool collided = true;

			if (endpoint_is_goal && !middle.collision)
			{
				collided = pill2d_verify_collision_helper(pf_data, &left.point, left.sector_index, &end_point, end_sector_index);
			}

			if (collided)
			{
				obstructed = true;
				result->distance = left.t;
				result->link_index = left.link_index;
			}
		}

		scale_vector3d(&offset, -1.0f, &offset);
		pathfinding_test_ray2d(pf_data, &start_point3d, sector_index, NONE, &offset, radius, &temp_collision);

		if (pathfinding_test_ray2d(pf_data, &temp_collision.point, temp_collision.sector_index, NONE, &dir, result->distance, &right) &&
			right.t < result->distance &&
			right.t < accept_distance)
		{
			bool collided = true;

			if (endpoint_is_goal && !middle.collision)
			{
				collided = pill2d_verify_collision_helper(pf_data, &right.point, right.sector_index, &end_point, end_sector_index);
			}

			if (collided)
			{
				obstructed = true;
				result->distance = right.t;
				result->link_index = right.link_index;
			}
		}
	}

	if (obstacles != NULL)
	{
		obstacles_test_pill_result obstacle;

		if (obstacles_test_pill(obstacles, ignore_disc_index, point, direction, radius, distance, ignore_optional, &obstacle) &&
			obstacle.distance < result->distance &&
			obstacle.distance < accept_distance)
		{
			obstructed = true;
			result->distance = obstacle.distance;
			result->link_index = NONE;
			result->disc_index = obstacle.disc_index;
			result->obstacle_index = obstacle.obstacle_index;
		}
	}

	{
		path_collision_result final_result;

		pathfinding_test_ray2d(pf_data, &start_point3d, sector_index, end_sector_index, &dir, result->distance, &final_result);
		result->sector_index = final_result.sector_index;
	}

	return obstructed;
}

long sector_index_from_point(
	pathfinding_data const *pf_data,
	collision_bsp const *bsp,
	real_point3d *point)
{
	long sector_index = NONE;
	unsigned long flags =
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_ignore_nonpathfindable_objects_bit);
	real_point3d collision_origin;
	real_vector3d collision_vector;
	collision_result result;
	bool success;

	point_from_line3d(point, global_up3d, 0.5f, &collision_origin);
	scale_vector3d(global_down3d, 4.0f, &collision_vector);
	success = collision_test_vector(flags, &collision_origin, &collision_vector, NONE, &result);

	if (success)
	{
		sector_index = collision_surface_get_sector(result.surface_index, result.object_index, result.bsp_reference, &collision_origin);
	}

	return sector_index;
}

void ai_render_sector_geometry_errors(void)
{
	if (test_ray_2d_failure_valid)
	{
		real_point3d point = test_ray_2d_failure_start_point;

		ai_debug_drawstack_setup(&point);
		OLD_render_debug_vector(true, &test_ray_2d_failure_start_point, &test_ray_2d_failure_direction, test_ray_2d_failure_distance, global_real_argb_red);
		OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "Error distance: %f", test_ray_2d_failure_error_distance), global_real_argb_green);
		OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "Start sector: %i", test_ray_2d_failure_start_sector), global_real_argb_green);
	}
}
