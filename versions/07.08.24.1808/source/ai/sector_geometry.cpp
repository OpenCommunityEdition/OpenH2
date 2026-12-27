/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/ai_reference_frame.h"
#include "ai/path.h"
#include "ai/path_obstacles.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\sector_geometry.cpp"

static real const k_sector_raycast_offset = 0.5f;

/* ---------- prototypes */

bool pathfinding_test_ray2d_helper(
	pathfinding_data const *pf_data,
	long current_sector_index,
	long link_index,
	real_point3d const *start_point,
	real_vector2d const *direction,
	real_plane2d const *decision_plane,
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
	long end_sector_index,
	path_error_info const *error_info);

#ifdef TAG_BUILD
bool pathfinding_test_ray2d_helper(long current_sector_index, long link_index, real_point3d const *start_point, real_vector2d const *direction, real_plane2d const *decision_plane, long *next_sector_index, bool rev, real cw_distance, real ccw_distance, real_point3d *pright, real_point3d *pleft, path_collision_result *result);
#endif

/* ---------- globals */

static profile_section profile_section_ai_path_test_ray2d_sector = { "ai_path_test_ray2d_sector", NONE, true };
static profile_section profile_section_ai_path_test_ray2d = { "ai_path_test_ray2d", NONE, true };

/* ---------- code */

bool pathfinding_test_ray2d_helper(
	pathfinding_data const *pf_data,
	long current_sector_index,
	long link_index,
	real_point3d const *start_point,
	real_vector2d const *direction,
	real_plane2d const *decision_plane,
	long *next_sector_index,
	bool rev,
	real cw_distance,
	real ccw_distance,
	real_point3d *pright,
	real_point3d *pleft,
	path_collision_result *result)
{
	bool return_value = false;

	{
		static profile_section profile_section_ai_path_test_ray2d_helper = { "ai_path_test_ray2d_helper", NONE, true };

		profile_enter(profile_section_ai_path_test_ray2d_helper);

#ifdef DEBUG
		sector *current_sector_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 52, pf_data)->sectors, current_sector_index, sector);
		real_vector3d sector_normal;
		short projection_axis;
		bool projection_sign;
		sector_link *t_slink;
		real_point3d *link_vertex_right;
		real_point3d *link_vertex_left;
		real_point2d right_pt;
		real_point2d left_pt;

		get_sector_normal(current_sector_definition, &sector_normal);
		projection_axis = projection_from_vector3d(&sector_normal);
		projection_sign = projection_sign_from_vector3d(&sector_normal, projection_axis);

		t_slink = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 59, pf_data)->sector_links, link_index, sector_link);

		match_assert(THIS_FILE, 63, t_slink);
		if (rev)
		{
			link_vertex_right = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 67, pf_data)->sector_vertices, t_slink->index, sector_vertex)->point;
			link_vertex_left = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 68, pf_data)->sector_vertices, t_slink->index2, sector_vertex)->point;
		}
		else
		{
			link_vertex_right = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 72, pf_data)->sector_vertices, t_slink->index2, sector_vertex)->point;
			link_vertex_left = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 73, pf_data)->sector_vertices, t_slink->index, sector_vertex)->point;
		}

		project_point3d(link_vertex_right, projection_axis, projection_sign, &right_pt);
		project_point3d(link_vertex_left, projection_axis, projection_sign, &left_pt);
#endif

		if (ccw_distance >= 0.0f && cw_distance <= 0.0f)
		{
			sector_link *slink = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 91, pf_data)->sector_links, link_index, sector_link);
			long other_sector_index = slink->sectors[!rev];

			if (other_sector_index != NONE && other_sector_index != UNSIGNED_SHORT_MAX)
			{
				sector *other_sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 95, pf_data)->sectors, other_sector_index, sector);

				result->collision = !TEST_BIT(match_assert_return(THIS_FILE, 96, other_sector)->flags, _sector_walkable)
					|| (TEST_BIT(other_sector->flags, _sector_breakable) && sector_broken(pf_data, other_sector));
			}
			else
			{
				result->collision = true;
			}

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

			if (next_sector_index != NULL)
			{
				*next_sector_index = other_sector_index;
			}

			return_value = true;
		}

		profile_exit(profile_section_ai_path_test_ray2d_helper);
	}

	return return_value;
}

bool pathfinding_test_line_segment2d(
	pathfinding_data const *pf_data,
	real_point3d const *start,
	long start_sector_index,
	real_point3d const *end_point,
	long end_sector_index,
	path_error_info const *error_info,
	path_collision_result *result)
{
	real_vector3d direction;
	real distance;

	vector_from_points3d(start, end_point, &direction);
	direction.k = 0.0f;
	distance = normalize3d(&direction);

	return pathfinding_test_ray2d(pf_data, start, start_sector_index, end_sector_index, &direction, distance, error_info, result);
}

bool pathfinding_test_ray2d(
	pathfinding_data const *pf_data,
	real_point3d const *start,
	long start_sector_index,
	long end_sector_index,
	real_vector3d const *direction,
	real distance,
	path_error_info const *error_info,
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
	result->link_index = UNSIGNED_SHORT_MAX;
	result->t = distance;
	result->step_collision = false;
	result->step_t = k_real_max;

	current_t = -0.1f;

	if (pf_data != NULL && start_sector_index != end_sector_index && start_sector_index >= 0 && start_sector_index < pf_data->sectors.count)
	{
		sector *current_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, start_sector_index, sector);
		real_vector3d decision_plane_normal;

		cross_product3d(global_up3d, direction, &decision_plane_normal);

		if (magnitude3d(&decision_plane_normal) > 0.00001)
		{
			sector_link *slink = NULL;
			real_plane2d decision_plane;
			long next_sector_index;

			match_assert(THIS_FILE, 230, decision_plane_normal.k == 0.0f);

			plane2d_from_point_and_normal(&decision_plane, (real_point2d const *)start, (real_vector2d const *)&decision_plane_normal);

			next_sector_index = start_sector_index;

			while (next_sector_index != NONE)
			{
				bool first_environment_link = true;
				bool success = false;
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

				current_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, current_sector_index, sector);

				if (!TEST_BIT(match_assert_return(THIS_FILE, 253, current_sector)->flags, _sector_floor) && !result->step_collision)
				{
					if (slink == NULL || TEST_BIT(slink->flags, _sector_link_wall_base))
					{
						result->step_collision = true;
						result->step_t = current_t;
					}
				}

				if (current_sector_index == end_sector_index)
				{
					break;
				}

				runtime_link_iterator_new(&iterator, pf_data, current_sector_index, true);

				while ((slink = runtime_link_iterator_next(&iterator)) != NULL)
				{
					if (iterator.hint_index != NONE)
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

						cw_distance = plane2d_distance_to_point(&decision_plane, (real_point2d const *)pright);
						ccw_distance = plane2d_distance_to_point(&decision_plane, (real_point2d const *)pleft);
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

							cw_distance = plane2d_distance_to_point(&decision_plane, (real_point2d const *)pright);
							first_environment_link = false;
						}
						else
						{
							cw_distance = ccw_distance;
							pright = pleft;
						}

						pleft = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, iterator.vertex_index, sector_vertex)->point;
						ccw_distance = plane2d_distance_to_point(&decision_plane, (real_point2d const *)pleft);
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

					if (success)
					{
						if (!result->collision && next_sector_index == last_sector_index)
						{
							success = false;
						}
						else
						{
							if (result->t - current_t < -0.1 && iteration_count > 0)
							{
								if (AI_DEBUG_ENABLED(naimad_spew))
								{
									error(_error_category_ai, _error_silent, "AI WARNING: pathfinding_test_ray2d found non-convex sector %i ! Tell Damian!", current_sector_index);
								}
								return_value = false;
								goto successful_exit;
							}

							current_t = result->t;

							if ((result->t - distance) > 0.0001)
							{
								if (end_sector_index == NONE || end_sector_index == result->sector_index)
								{
									result->collision = false;
									result->link_index = UNSIGNED_SHORT_MAX;
									result->t = distance;
									point_from_line3d(start, direction, distance, &result->point);
									return_value = false;
									goto exit_profile;
								}
								else if (next_sector_index == end_sector_index && result->t - distance < 0.01)
								{
									result->collision = false;
									result->sector_index = next_sector_index;
									result->link_index = UNSIGNED_SHORT_MAX;
									result->t = distance;
									point_from_line3d(start, direction, distance, &result->point);
									return_value = false;
									goto exit_profile;
								}
								else
								{
									result->collision = true;
									result->link_index = UNSIGNED_SHORT_MAX;
									result->t = 0.0f;
									point_from_line3d(start, direction, distance, &result->point);
									return_value = true;
									goto exit_profile;
								}
							}

							if (result->collision)
							{
								return_value = true;
								goto exit_profile;
							}

							if (error_info != NULL && TEST_BIT(slink->flags, _sector_link_threshold) && path_error_info_contains_link(error_info, iterator.link_index))
							{
								return_value = true;
								result->collision = true;
								goto exit_profile;
							}

							if (iteration_count > 200)
							{
								if (AI_DEBUG_ENABLED(naimad_spew))
								{
									error(_error_category_ai, _error_silent, "AI WARNING: pathfinding_test_ray2d ran for > 200 iterations! Tell Damian!");
								}
								return_value = false;
								goto successful_exit;
							}

							iteration_count++;
							break;
						}
					}
				}

				if (!success)
				{
					result->collision = true;
					result->link_index = UNSIGNED_SHORT_MAX;
					result->sector_index = current_sector_index;
					result->t = distance;
					point_from_line3d(start, direction, distance, &result->point);
					return_value = true;
					goto exit_profile;
				}
			}
		}
	}

successful_exit:
	result->collision = false;
	result->link_index = UNSIGNED_SHORT_MAX;
	result->sector_index = current_sector_index;
	result->t = distance;
	point_from_line3d(start, direction, distance, &result->point);

exit_profile:
	profile_exit(profile_section_ai_path_test_ray2d);

	return return_value;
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
	return pathfinding_test_pill2d(
		pf_data,
		ignore_broken_surfaces,
		obstacles,
		ignore_disc_index,
		point,
		sector_index,
		end_sector_index,
		direction,
		radius,
		distance,
		ignore_structure,
		endpoint_is_goal,
		ignore_optional,
		NULL,
		result);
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
	path_error_info const *error_info,
	pathfinding_test_pill2d_result *result)
{
	bool obstructed = false;

	result->distance = distance;
	result->sector_index = NONE;
	result->link_index = UNSIGNED_SHORT_MAX;
	result->disc_index = NONE;
	result->obstacle_index = NONE;

	if (sector_index_null(sector_index))
	{
		error(_error_category_ai, _error_silent, "AI WARNING: pathfinding_test_pill2d was passed in a sector index of NONE -- probably bad animation content");
		obstructed = true;
	}
	else
	{
		real accept_distance = endpoint_is_goal ? distance - radius : distance;
		real_point3d start_point;
		real_vector3d dir;
		real_vector3d offset;

		start_point.x = point->x;
		start_point.y = point->y;
		start_point.z = 0.0f;

		dir.i = direction->i;
		dir.j = direction->j;
		dir.k = 0.0f;

		if (!ignore_structure)
		{
			sector *start_sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 588, pf_data)->sectors, sector_index, sector);

			if (!TEST_BIT(match_assert_return(THIS_FILE, 590, start_sector)->flags, _sector_floor))
			{
				obstructed = true;
				goto done;
			}
			else
			{
				path_collision_result left;
				real_point3d end_point;
				path_collision_result middle;
				path_collision_result temp_collision;
				path_collision_result right;

				point_from_line3d(&start_point, &dir, distance, &end_point);

				if (pathfinding_test_ray2d(pf_data, &start_point, sector_index, end_sector_index, &dir, distance, error_info, &middle)
					&& (middle.t < accept_distance || (end_sector_index != NONE && middle.sector_index != end_sector_index)))
				{
					obstructed = true;
					result->distance = middle.t;
					result->link_index = middle.link_index;
				}

				perpendicular2d(direction, (real_vector2d *)&offset);
				offset.k = 0.0f;

				pathfinding_test_ray2d(pf_data, &start_point, sector_index, NONE, &offset, radius, &temp_collision);

				if (pathfinding_test_ray2d(pf_data, &temp_collision.point, temp_collision.sector_index, NONE, &dir, result->distance, error_info, &left)
					&& left.t < result->distance
					&& left.t < accept_distance)
				{
					bool collided = true;

					if (!middle.collision)
					{
						collided = pill2d_verify_collision_helper(pf_data, &left.point, left.sector_index, &end_point, end_sector_index, error_info);
					}

					if (collided)
					{
						obstructed = true;
						result->distance = left.t;
						result->link_index = left.link_index;
					}
				}

				scale_vector3d(&offset, -1.0f, &offset);
				pathfinding_test_ray2d(pf_data, &start_point, sector_index, NONE, &offset, radius, &temp_collision);

				if (pathfinding_test_ray2d(pf_data, &temp_collision.point, temp_collision.sector_index, NONE, &dir, result->distance, error_info, &right)
					&& right.t < result->distance
					&& right.t < accept_distance)
				{
					bool collided = true;

					if (!middle.collision)
					{
						collided = pill2d_verify_collision_helper(pf_data, &right.point, right.sector_index, &end_point, end_sector_index, error_info);
					}

					if (collided)
					{
						obstructed = true;
						result->distance = right.t;
						result->link_index = right.link_index;
					}
				}
			}
		}

		if (obstacles != NULL)
		{
			obstacles_test_pill_result obstacle;

			if (obstacles_test_pill(obstacles, ignore_disc_index, point, direction, radius, distance, ignore_optional, &obstacle)
				&& obstacle.distance < result->distance
				&& obstacle.distance < accept_distance)
			{
				obstructed = true;
				result->distance = obstacle.distance;
				result->link_index = UNSIGNED_SHORT_MAX;
				result->disc_index = obstacle.disc_index;
				result->obstacle_index = obstacle.obstacle_index;
			}
		}

		{
			path_collision_result final_result;

			pathfinding_test_ray2d(pf_data, &start_point, sector_index, end_sector_index, &dir, result->distance, error_info, &final_result);
			result->sector_index = final_result.sector_index;
		}
	}

done:
	return obstructed;
}

inline bool pathfinding_test_ray2d(
	pathfinding_data const *pf_data,
	real_point3d const *start,
	long start_sector_index,
	long end_sector_index,
	real_vector3d const *direction,
	real distance,
	path_collision_result *result)
{
	return pathfinding_test_ray2d(pf_data, start, start_sector_index, end_sector_index, direction, distance, NULL, result);
}

static bool pill2d_verify_collision_helper(
	pathfinding_data const *pf_data,
	real_point3d const *collision_point,
	long collision_sector_index,
	real_point3d const *end_point,
	long end_sector_index,
	path_error_info const *error_info)
{
	bool collided = true;
	real_vector3d temp_direction;
	real temp_distance;

	vector_from_points3d(collision_point, end_point, &temp_direction);
	temp_distance = normalize3d(&temp_direction);

	if (temp_distance > 0.0f)
	{
		path_collision_result temp_result;

		collided = pathfinding_test_ray2d(pf_data, collision_point, collision_sector_index, end_sector_index, &temp_direction, temp_distance, error_info, &temp_result);
	}
	else
	{
		collided = false;
	}

	return collided;
}

long sector_index_from_point(
	pathfinding_data const *pf_data,
	real_point3d const *point,
	ai_point3d *position_ref)
{
	collision_result result;

	return sector_index_from_point(pf_data, point, global_up3d, position_ref, result);
}

long sector_index_from_point(
	pathfinding_data const *pf_data,
	real_point3d const *point,
	real_vector3d const *normal,
	ai_point3d *position_ref,
	collision_result &result)
{
	long sector_index = NONE;
	real_point3d collision_origin;
	real_vector3d collision_vector;
	bool success;

	point_from_line3d(point, normal, k_sector_raycast_offset, &collision_origin);
	scale_vector3d(normal, -4.0f, &collision_vector);

	if (global_collision_log_enable)
	{
		match_assert(THIS_FILE, 729, global_current_collision_user_depth < MAXIMUM_COLLISION_USER_STACK_DEPTH);
		global_current_collision_users[global_current_collision_user_depth++] = _collision_user_ai_path;
	}

	success = collision_test_vector(_collision_test_pathfinding_flags, &collision_origin, &collision_vector, NONE, NONE, &result);

	if (global_collision_log_enable)
	{
		match_assert(THIS_FILE, 737, global_current_collision_user_depth > 1);
		global_current_collision_user_depth--;
	}

	if (success)
	{
		sector_index = collision_surface_get_sector(result.surface_index, result.instanced_geometry_instance_index, result.object_index, result.bsp_reference, &collision_origin);

		if (position_ref != NULL)
		{
			if (result.object_index == NONE)
			{
				position_ref->point = result.point;
				position_ref->reference_frame = NONE;
			}
			else
			{
				short ai_reference_frame = ai_reference_frame_get(result.object_index, result.bsp_reference);

				if (ai_reference_frame == NONE)
				{
					position_ref->point = result.point;
					position_ref->reference_frame = NONE;
				}
				else if (ai_reference_frame_inverse_transform_point(ai_reference_frame, &result.point, &position_ref->point))
				{
					position_ref->reference_frame = ai_reference_frame;
				}
				else
				{
					position_ref->point = result.point;
					position_ref->reference_frame = NONE;
				}
			}
		}
	}
	else if (position_ref != NULL)
	{
		position_ref->point = *point;
		position_ref->reference_frame = NONE;
	}

	return sector_index;
}

bool sector_index_from_point_and_sector(
	real_point3d const *start,
	long sector_index,
	real_point3d *end,
	long *sector_index_out)
{
	bool result = false;
	real_vector3d direction;
	real distance;

	vector_from_points3d(start, end, &direction);
	direction.k = 0.0f;
	distance = normalize3d(&direction);

	if (distance > 0.0f)
	{
		path_collision_result collision_result;

		result = !pathfinding_test_ray2d(global_pathfinding_data_get(), start, sector_index, NONE, &direction, distance, NULL, &collision_result);
		if (result)
		{
			*sector_index_out = collision_result.sector_index;
		}
	}
	else
	{
		result = true;
		*sector_index_out = sector_index;
	}

	return result;
}

bool vector_plane_intersection(
	real_point3d const *point,
	real_vector3d const *vector,
	real_plane3d const *plane,
	real *t)
{
	bool result = true;
	real plane_dot_vector = dot_product3d(&plane->n, vector);

	if (fabs(plane_dot_vector) > 0.01)
	{
		*t = -plane3d_distance_to_point(plane, point) / plane_dot_vector;
	}
	else
	{
		result = false;
	}

	return result;
}

#ifdef TAG_BUILD
/* Follows a ray to the border of one sector, on the plane of the sector: the ray may be vertical. */
bool sector_test_ray(pathfinding_data const *pf_data, real_point3d const *start, long sector_index, real_vector3d const *direction, real distance, path_collision_result *result, long *next_sector_index_ref)
{
	sector *current_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
	real_vector3d normal;
	short reference_frame;
	bool found = false;

	match_assert(THIS_FILE, 885, next_sector_index_ref);

	*next_sector_index_ref = NONE;
	result->collision = false;
	result->sector_index = NONE;
	result->link_index = UNSIGNED_SHORT_MAX;
	result->t = distance;

	get_sector_normal(current_sector, &normal);
	reference_frame = sector_find_reference_frame(sector_index);
	if (ai_reference_frame_inverse_transform_vector(reference_frame, &normal, &normal))
	{
		short projection = projection_from_vector3d(&normal);
		bool projection_sign = projection_sign_from_vector3d(&normal, projection);
		real_point2d projected_direction;
		real_point3d projected_start;
		real_vector2d decision_normal;

		project_point3d((real_point3d const *)direction, projection, projection_sign, &projected_direction);
		project_point3d(start, projection, projection_sign, (real_point2d *)&projected_start);
		projected_start.z = start->n[projection];

		decision_normal.i = -projected_direction.y;
		decision_normal.j = projected_direction.x;
		if (normalize2d(&decision_normal) > 0.00001)
		{
			bool first_environment_link = true;
			runtime_link_iterator iterator;
			sector_link *slink;
			real_point3d right;
			real_point3d left;
			real_plane2d decision_plane;
			real cw_distance;
			real ccw_distance;

			plane2d_from_point_and_normal(&decision_plane, (real_point2d *)&projected_start, &decision_normal);

			runtime_link_iterator_new(&iterator, pf_data, sector_index, true);
			while ((slink = runtime_link_iterator_next(&iterator)) != NULL)
			{
				long next_sector_index = NONE;
				bool valid = true;

				if (TEST_BIT(current_sector->flags, _sector_source_environment))
				{
					bool hanging = TEST_BIT(slink->flags, _sector_link_magic_hanging_link);

					if (hanging)
					{
						long other_sector_index = slink->sectors[slink->sectors[1] != sector_index];
						sector *other_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, other_sector_index, sector);

						match_assert(THIS_FILE, 938, !TEST_BIT(other_sector->flags, _sector_source_environment));

						valid = TEST_BIT(other_sector->flags, _sector_walkable);
					}
				}

				if (valid)
				{
					if (iterator.hint_index != NONE)
					{
						real_point3d *left_vertex = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, iterator.vertex_index, sector_vertex)->point;
						real_point3d *right_vertex = iterator.reversed ? &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, slink->index2, sector_vertex)->point : &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, slink->index, sector_vertex)->point;

						project_point3d(left_vertex, projection, projection_sign, (real_point2d *)&left);
						left.z = left_vertex->n[projection];
						project_point3d(right_vertex, projection, projection_sign, (real_point2d *)&right);
						right.z = right_vertex->n[projection];

						cw_distance = plane2d_distance_to_point(&decision_plane, (real_point2d *)&right);
						ccw_distance = plane2d_distance_to_point(&decision_plane, (real_point2d *)&left);
					}
					else
					{
						real_point3d *left_vertex;

						if (first_environment_link)
						{
							real_point3d *right_vertex = iterator.reversed ? &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, slink->index2, sector_vertex)->point : &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, slink->index, sector_vertex)->point;

							project_point3d(right_vertex, projection, projection_sign, (real_point2d *)&right);
							right.z = right_vertex->n[projection];
							first_environment_link = false;
							cw_distance = plane2d_distance_to_point(&decision_plane, (real_point2d *)&right);
						}
						else
						{
							cw_distance = ccw_distance;
							right = left;
						}

						left_vertex = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, iterator.vertex_index, sector_vertex)->point;
						project_point3d(left_vertex, projection, projection_sign, (real_point2d *)&left);
						left.z = left_vertex->n[projection];
						ccw_distance = plane2d_distance_to_point(&decision_plane, (real_point2d *)&left);
					}

					if (pathfinding_test_ray2d_helper(pf_data, sector_index, iterator.link_index, &projected_start, (real_vector2d *)&projected_direction, &decision_plane, &next_sector_index, iterator.reversed, cw_distance, ccw_distance, &right, &left, result))
					{
						found = true;
						if (result->t - distance > 0.0001)
						{
							result->collision = false;
							result->link_index = UNSIGNED_SHORT_MAX;
							result->t = distance;
							*next_sector_index_ref = NONE;
						}
						else
						{
							result->collision = true;
							*next_sector_index_ref = next_sector_index;
						}

						point_from_line3d(start, direction, result->t, &result->point);

						break;
					}
				}
			}
		}
	}

	return found;
}

/* The same while pathfinding data are generated. */
bool sector_test_ray(real_point3d const *start, long sector_index, real_vector3d const *direction, real distance, path_collision_result *result, long *next_sector_index_ref)
{
	sector_constructor *current_sector = sector_constructor_get(sector_index);
	real_vector3d normal;
	bool found = false;

	match_assert(THIS_FILE, 1123, next_sector_index_ref);

	*next_sector_index_ref = NONE;
	result->collision = false;
	result->sector_index = NONE;
	result->link_index = NONE;
	result->t = distance;

	get_sector_normal(current_sector, &normal);

	{
		short projection = projection_from_vector3d(&normal);
		bool projection_sign = projection_sign_from_vector3d(&normal, projection);
		real_point2d projected_direction;
		real_point3d projected_start;
		real_vector2d decision_normal;

		project_point3d((real_point3d const *)direction, projection, projection_sign, &projected_direction);
		project_point3d(start, projection, projection_sign, (real_point2d *)&projected_start);
		projected_start.z = start->n[projection];

		decision_normal.i = -projected_direction.y;
		decision_normal.j = projected_direction.x;
		if (normalize2d(&decision_normal) > 0.00001)
		{
			bool first_link = true;
			sector_link_iterator iterator;
			link_constructor *link;
			real_point3d right;
			real_point3d left;
			real_plane2d decision_plane;
			real cw_distance;
			real ccw_distance;

			plane2d_from_point_and_normal(&decision_plane, (real_point2d *)&projected_start, &decision_normal);

			sector_link_iterator_new(&iterator, sector_index, NONE);
			while ((link = sector_link_iterator_next(&iterator)) != NULL)
			{
				long next_sector_index = NONE;
				real_point3d *left_vertex;

				if (first_link)
				{
					real_point3d *right_vertex = iterator.reversed ? &vertex_constructor_get(link->index2)->point : &vertex_constructor_get(link->index)->point;

					project_point3d(right_vertex, projection, projection_sign, (real_point2d *)&right);
					right.z = right_vertex->n[projection];
					first_link = false;
					cw_distance = plane2d_distance_to_point(&decision_plane, (real_point2d *)&right);
				}
				else
				{
					cw_distance = ccw_distance;
					right = left;
				}

				left_vertex = &vertex_constructor_get(iterator.vertex_index)->point;
				project_point3d(left_vertex, projection, projection_sign, (real_point2d *)&left);
				left.z = left_vertex->n[projection];
				ccw_distance = plane2d_distance_to_point(&decision_plane, (real_point2d *)&left);

				if (pathfinding_test_ray2d_helper(sector_index, iterator.link_index, &projected_start, (real_vector2d *)&projected_direction, &decision_plane, &next_sector_index, iterator.reversed, cw_distance, ccw_distance, &right, &left, result))
				{
					found = true;
					if (result->t - distance > 0.0001)
					{
						result->collision = false;
						result->link_index = NONE;
						result->t = distance;
						*next_sector_index_ref = NONE;
					}
					else
					{
						result->collision = true;
						*next_sector_index_ref = next_sector_index;
					}

					point_from_line3d(start, direction, result->t, &result->point);

					break;
				}
			}
		}
	}

	return found;
}

bool pathfinding_test_ray2d_helper(long current_sector_index, long link_index, real_point3d const *start_point, real_vector2d const *direction, real_plane2d const *decision_plane, long *next_sector_index, bool rev, real cw_distance, real ccw_distance, real_point3d *pright, real_point3d *pleft, path_collision_result *result)
{
	static profile_section profile_section_ai_path_test_ray2d_helper = { "ai_path_test_ray2d_helper", NONE, true };
	bool return_value = false;

	profile_enter(profile_section_ai_path_test_ray2d_helper);

	if (ccw_distance >= 0.0f && cw_distance <= 0.0f)
	{
		link_constructor *link = link_constructor_get(link_index);
		long other_sector_index = link->sectors[!rev];
		real_vector2d w;
		real_vector2d x;
		real vw;
		real wx;

		result->collision = !TEST_BIT(sector_constructor_get(other_sector_index)->flags, _sector_walkable);
		result->sector_index = current_sector_index;
		result->link_index = link_index;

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

		if (next_sector_index)
		{
			*next_sector_index = other_sector_index;
		}

		return_value = true;
	}

	profile_exit(profile_section_ai_path_test_ray2d_helper);

	return return_value;
}
#endif

void ai_render_sector_geometry_errors(void)
{
}
