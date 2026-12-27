/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_hint_definitions.h"
#include "ai/path.h"
#include "ai/path_smoothing.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cseries/profile.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\path_smoothing.cpp"

/* ---------- prototypes */

static void find_tangent_point(real_point2d const *point, real_point2d const *center, real radius, bool clockwise, real_point2d *tangent_point);
static void find_avoidance_point(real_point2d const *tangent_points, real_point2d const *center, real_point2d const *start_point, real radius, real_point2d *avoidance_point);
static bool choose_turning_point(real_point2d const *start_point, real_point2d const *clockwise_turning_point, real_point2d const *counterclockwise_turning_point, real_point2d const *unobstructed_path_point, real_point2d const *obstructed_path_point, real_point2d *result);
static bool find_turning_point(pathfinding_data const *pf_data, real_point2d const *p, real radius, long first_link_index, long first_sector_index, bool clockwise, bool ignore_broken_surfaces, real_point2d *result);

/* ---------- public code */

void path_smooth(path_state *state, short raw_step_count, path_step const *raw_steps, short *smoothed_step_count, path_step *smoothed_steps, bool *steps_finish_path)
{
	static profile_section profile_section_ai_path_smoothing = { "ai_path_smoothing", NONE, true };

	profile_enter(profile_section_ai_path_smoothing);

	real radius = state->input.pathfinding_radius;
	real tangent_radius = radius + 0.05;

	match_assert(THIS_FILE, 41, raw_step_count > 0);
	match_assert(THIS_FILE, 42, raw_steps);
	match_assert(THIS_FILE, 43, smoothed_step_count);
	match_assert(THIS_FILE, 44, smoothed_steps);
	match_assert(THIS_FILE, 45, steps_finish_path);

	scenario *scenario = global_scenario_get();

	if (global_structure_bsp_index >= scenario->ai_pathfinding_data.count)
	{
		*smoothed_step_count = 0;
		*steps_finish_path = false;
		return;
	}

	pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);

	if (raw_step_count > 1)
	{
		bool finished_raw_path;
		long start_sector_index;
		real_point2d start_point;
		short raw_step_index;
		short step_count;

		step_count = 0;
		finished_raw_path = false;
		start_point = *(real_point2d const *)&state->input.start_point;
		start_sector_index = raw_steps[0].sector_index;
		raw_step_index = 0;

		while (true)
		{
			long collision_link_index = NONE;
			long collision_sector_index = NONE;
			short collision_step_index = NONE;
			bool collision = false;

			for (short end_point_step_index = raw_step_index; end_point_step_index < raw_step_count; end_point_step_index++)
			{
				real_vector2d direction;
				real distance;
				pathfinding_test_pill2d_result test_result;

				vector_from_points2d(&start_point, (real_point2d const *)&raw_steps[end_point_step_index].point, &direction);
				distance = normalize2d(&direction);

				if (pathfinding_test_pill2d(
					pf_data,
					false,
					NULL,
					NONE,
					&start_point,
					start_sector_index,
					raw_steps[end_point_step_index].sector_index,
					&direction,
					radius,
					distance,
					false,
					end_point_step_index == raw_step_count - 1,
					false,
					&test_result))
				{
					if (!collision)
					{
						collision_step_index = end_point_step_index;
						collision_link_index = test_result.link_index;
						collision_sector_index = test_result.sector_index;
						collision = true;
					}
				}
				else if (collision)
				{
					collision_step_index = NONE;
					collision_link_index = NONE;
					collision_sector_index = NONE;
					collision = false;
				}
			}

			if (collision)
			{
				bool success = false;
				bool clockwise;
				real_point2d turning_point;
				real_point2d avoidance_point;

				if (collision_link_index != NONE)
				{
					bool clockwise_turning_point_valid;
					real_point2d counterclockwise_turning_point;
					real_point2d clockwise_turning_point;
					bool counterclockwise_turning_point_valid;

					clockwise_turning_point_valid = find_turning_point(state->pf_data, &start_point, radius, collision_link_index, collision_sector_index, true, state->input.ignore_broken_surfaces, &clockwise_turning_point);
					counterclockwise_turning_point_valid = find_turning_point(state->pf_data, &start_point, radius, collision_link_index, collision_sector_index, false, state->input.ignore_broken_surfaces, &counterclockwise_turning_point);

					if (!counterclockwise_turning_point_valid || !clockwise_turning_point_valid)
					{
						success = false;
					}
					else
					{
						real_point2d const *last_unobstructed_point;

						if (collision_step_index > 0)
						{
							last_unobstructed_point = (real_point2d const *)&raw_steps[collision_step_index - 1].point;
						}
						else
						{
							last_unobstructed_point = (real_point2d const *)&state->input.start_point;
						}

						clockwise = choose_turning_point(
							&start_point,
							&clockwise_turning_point,
							&counterclockwise_turning_point,
							last_unobstructed_point,
							(real_point2d const *)&raw_steps[collision_step_index].point,
							&turning_point);
						success = true;
					}
				}

				if (success)
				{
					real_point2d tangent_points[2];

					success = false;

					find_tangent_point(&start_point, &turning_point, tangent_radius, clockwise, &tangent_points[0]);
					find_tangent_point((real_point2d const *)&raw_steps[collision_step_index].point, &turning_point, tangent_radius, !clockwise, &tangent_points[1]);
					find_avoidance_point(tangent_points, &turning_point, &start_point, tangent_radius, &avoidance_point);

					{
						real_point3d avoidance_point3d;
						real_point3d start_point3d;
						path_collision_result result;

						set_real_point3d(&avoidance_point3d, avoidance_point.x, avoidance_point.y, 0.0f);
						set_real_point3d(&start_point3d, start_point.x, start_point.y, 0.0f);

						pathfinding_test_line_segment2d(pf_data, &start_point3d, start_sector_index, &avoidance_point3d, NONE, &result);

						if (!result.collision)
						{
							long new_sector_index = result.sector_index;
							path_collision_result segment_result;

							match_assert(THIS_FILE, 253, (new_sector_index > 0) && (new_sector_index < UNSIGNED_SHORT_MAX));

							if (pathfinding_test_line_segment2d(pf_data, &avoidance_point3d, new_sector_index, &raw_steps[collision_step_index].point, raw_steps[collision_step_index].sector_index, &segment_result))
							{
								success = false;
							}
							else
							{
								start_sector_index = new_sector_index;
								success = true;
							}
						}
						else
						{
							success = false;
						}
					}
				}

				if (!success)
				{
					if (collision_step_index == 0)
					{
						avoidance_point = *(real_point2d const *)&raw_steps[collision_step_index].point;
						start_sector_index = raw_steps[collision_step_index].sector_index;
					}
					else
					{
						avoidance_point = *(real_point2d const *)&raw_steps[collision_step_index - 1].point;
						start_sector_index = raw_steps[collision_step_index - 1].sector_index;
					}

					collision_step_index = raw_step_index + 1;
				}

				start_point = avoidance_point;

				{
					path_step *path_step = &smoothed_steps[step_count++];

					set_real_point3d(&path_step->point, start_point.x, start_point.y, raw_steps[raw_step_index].point.z);
					path_step->sector_index = start_sector_index;
				}

				if (step_count >= MAXIMUM_SMOOTHED_PATH_STEPS)
				{
					break;
				}

				raw_step_index = collision_step_index;
			}
			else
			{
				smoothed_steps[step_count++] = raw_steps[raw_step_count - 1];
				finished_raw_path = true;
				break;
			}
		}

		*smoothed_step_count = step_count;

		if (!finished_raw_path)
		{
			*steps_finish_path = false;
		}
	}
	else
	{
		*smoothed_step_count = 1;
		smoothed_steps[0] = raw_steps[0];
	}

	profile_exit(profile_section_ai_path_smoothing);
}

/* ---------- private code */

static void find_tangent_point(real_point2d const *point, real_point2d const *center, real radius, bool clockwise, real_point2d *tangent_point)
{
	real_vector2d center_to_point;
	vector_from_points2d(center, point, &center_to_point);

	real center_to_point_magnitude_squared = magnitude_squared2d(&center_to_point);

	real factor;
	if (center_to_point_magnitude_squared > 0.0f)
	{
		factor = radius / center_to_point_magnitude_squared;
	}
	else
	{
		factor = 0.0f;
	}

	real radical = center_to_point_magnitude_squared - radius * radius;
	if (radical > 0.0f)
	{
		radical = square_root(radical);

		real_point2d tangent_points[2];
		set_real_point2d(
			&tangent_points[0],
			(center_to_point.i * radius + center_to_point.j * radical) * factor + center->x,
			(center_to_point.j * radius - center_to_point.i * radical) * factor + center->y);
		set_real_point2d(
			&tangent_points[1],
			(center_to_point.i * radius - center_to_point.j * radical) * factor + center->x,
			(center_to_point.j * radius + center_to_point.i * radical) * factor + center->y);

		real_vector2d tangent_vectors[2];
		vector_from_points2d(point, &tangent_points[0], &tangent_vectors[0]);
		vector_from_points2d(point, &tangent_points[1], &tangent_vectors[1]);

		*tangent_point = tangent_points[(cross_product2d(&tangent_vectors[0], &tangent_vectors[1]) > 0.0f) != clockwise];
	}
	else
	{
		real_vector2d radius_vector;
		vector_from_points2d(center, point, &radius_vector);
		if (normalize2d(&radius_vector) == 0.0f)
		{
			radius_vector = *global_left2d;
		}
		point_from_line2d(center, &radius_vector, radius, tangent_point);
	}
}

static void find_avoidance_point(real_point2d const *tangent_points, real_point2d const *center, real_point2d const *start_point, real radius, real_point2d *avoidance_point)
{
	bool avoidance_point_valid;
	real maximum_distance = radius;
	avoidance_point_valid = false;

	real_vector2d tangent_vectors[2];
	vector_from_points2d(center, &tangent_points[0], &tangent_vectors[0]);
	vector_from_points2d(center, &tangent_points[1], &tangent_vectors[1]);

	real factor = cross_product2d(&tangent_vectors[0], &tangent_vectors[1]);
	if (!realcmp(factor, 0.0f))
	{
		factor = radius * radius / factor;
		set_real_point2d(
			avoidance_point,
			center->x - (tangent_vectors[0].j - tangent_vectors[1].j) * factor,
			(tangent_vectors[0].i - tangent_vectors[1].i) * factor + center->y);
		avoidance_point_valid = true;
	}

	if (!avoidance_point_valid || distance_squared2d(center, avoidance_point) > 4.0f * radius * radius)
	{
		real_vector2d tangent_vector;
		vector_from_points2d(start_point, &tangent_points[0], &tangent_vector);
		if (normalize2d(&tangent_vector) == 0.0f)
		{
			tangent_vector = *global_left2d;
		}
		point_from_line2d(&tangent_points[0], &tangent_vector, maximum_distance, avoidance_point);
	}
}

static bool choose_turning_point(real_point2d const *start_point, real_point2d const *clockwise_turning_point, real_point2d const *counterclockwise_turning_point, real_point2d const *unobstructed_path_point, real_point2d const *obstructed_path_point, real_point2d *result)
{
	real_vector2d clockwise_to_start;
	real_vector2d clockwise_to_unobstructed;
	real_vector2d clockwise_to_obstructed;
	real_vector2d counterclockwise_to_start;
	real_vector2d counterclockwise_to_unobstructed;
	real_vector2d counterclockwise_to_obstructed;
	real clockwise_angle;
	real counterclockwise_angle;
	real cw1;
	real cw2;
	real ccw1;
	real ccw2;

	normalize2d(vector_from_points2d(clockwise_turning_point, start_point, &clockwise_to_start));
	normalize2d(vector_from_points2d(clockwise_turning_point, unobstructed_path_point, &clockwise_to_unobstructed));
	normalize2d(vector_from_points2d(clockwise_turning_point, obstructed_path_point, &clockwise_to_obstructed));
	normalize2d(vector_from_points2d(counterclockwise_turning_point, start_point, &counterclockwise_to_start));
	normalize2d(vector_from_points2d(counterclockwise_turning_point, unobstructed_path_point, &counterclockwise_to_unobstructed));
	normalize2d(vector_from_points2d(counterclockwise_turning_point, obstructed_path_point, &counterclockwise_to_obstructed));

	cw1 = signed_angle_between_vectors2d(&clockwise_to_start, &clockwise_to_unobstructed);
	cw2 = signed_angle_between_vectors2d(&clockwise_to_unobstructed, &clockwise_to_obstructed);
	ccw1 = signed_angle_between_vectors2d(&counterclockwise_to_start, &counterclockwise_to_unobstructed);
	ccw2 = signed_angle_between_vectors2d(&counterclockwise_to_unobstructed, &counterclockwise_to_obstructed);

	if (ccw2 > 0.0f)
	{
		ccw2 -= k_2pi;
	}
	if (cw2 < 0.0f)
	{
		cw2 += k_2pi;
	}

	clockwise_angle = cw1 + cw2;
	counterclockwise_angle = -(ccw1 + ccw2);

	if (clockwise_angle < counterclockwise_angle)
	{
		*result = *clockwise_turning_point;
		return true;
	}
	else
	{
		*result = *counterclockwise_turning_point;
		return false;
	}
}

static bool find_turning_point(pathfinding_data const *pf_data, real_point2d const *p, real radius, long first_link_index, long first_sector_index, bool clockwise, bool ignore_broken_surfaces, real_point2d *result)
{
	long first_vertex_index = NONE;
	long last_vertex_index = NONE;
	long link_index;

	match_assert(THIS_FILE, 658, clockwise==TRUE || clockwise==FALSE);

	link_index = first_link_index;

	while (true)
	{
		long next_vertex_index;
		sector_link *collision_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		bool link_reversed = TEST_FLAG(TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, collision_link->sectors[0], sector)->flags, _sector_walkable);

		if (last_vertex_index != NONE && collision_link->hint_index != NONE && pf_data->hints.count > 0)
		{
			pathfinding_hint_data *collision_hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, collision_link->hint_index, pathfinding_hint_data);
			long walkable_sector_index = collision_link->sectors[!link_reversed];
			sector_link *other_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, collision_hint->intersection.link_index, sector_link);
			long other_sector_index = other_link->sectors[other_link->sectors[1] != walkable_sector_index];
			sector *destination_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, other_sector_index, sector);

			if (TEST_BIT(destination_sector->flags, _sector_walkable))
			{
				*result = *(real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, last_vertex_index, sector_vertex)->point;
				return true;
			}
		}

		{
			long i0;
			long i1;
			real_point2d const *e0;
			real_point2d const *e1;
			bool advance_to_next_vertex;
			real_vector2d e0e1;
			real_point2d p_plus_r;
			real_point2d p_minus_r;
			real_vector2d p_plus_re0;
			real_vector2d p_minus_re0;
			bool clockwise_vertex;

			if (link_reversed)
			{
				i0 = collision_link->index2;
				i1 = collision_link->index;
			}
			else
			{
				i0 = collision_link->index;
				i1 = collision_link->index2;
			}

			e0 = (real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, i0, sector_vertex)->point;
			e1 = (real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, i1, sector_vertex)->point;
			advance_to_next_vertex = false;

			vector_from_points2d(e0, e1, &e0e1);

			{
				real_vector2d e0e1_perpendicular;

				set_real_vector2d(&e0e1_perpendicular, e0e1.j, -e0e1.i);
				normalize2d(&e0e1_perpendicular);
				point_from_line2d(p, &e0e1_perpendicular, radius, &p_plus_r);
				point_from_line2d(p, &e0e1_perpendicular, -radius, &p_minus_r);
			}

			vector_from_points2d(&p_plus_r, e0, &p_plus_re0);
			vector_from_points2d(&p_minus_r, e0, &p_minus_re0);

			if ((dot_product2d(&p_plus_re0, &e0e1) < 0.0f) == clockwise)
			{
				if (cross_product2d(&p_plus_re0, &e0e1) < 0.0f)
				{
					advance_to_next_vertex = true;
				}
			}

			if (cross_product2d(&p_minus_re0, &e0e1) < 0.0f)
			{
				advance_to_next_vertex = true;
			}

			if (first_vertex_index == NONE)
			{
				advance_to_next_vertex = true;
			}

			clockwise_vertex = (advance_to_next_vertex != link_reversed) == clockwise;

			if (clockwise_vertex)
			{
				next_vertex_index = collision_link->index2;
			}
			else
			{
				next_vertex_index = collision_link->index;
			}

			if (next_vertex_index == last_vertex_index)
			{
				*result = *(real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, next_vertex_index, sector_vertex)->point;
				return true;
			}

			if (next_vertex_index == first_vertex_index)
			{
				return false;
			}

			if (first_vertex_index == NONE)
			{
				if (TEST_BIT(collision_link->flags, _sector_link_intersection_edge))
				{
					*result = *(real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, next_vertex_index, sector_vertex)->point;
					return true;
				}

				first_vertex_index = next_vertex_index;
			}
		}

		long walkable_sector_index = collision_link->sectors[!link_reversed];
		sector *walkable_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, walkable_sector_index, sector);

		if (!TEST_BIT(walkable_sector->flags, _sector_source_environment))
		{
			long hint_index = walkable_sector->hint_index;
			bool found_hint = false;

			while (hint_index != NONE && pf_data->hints.count > 0)
			{
				pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);

				if (hint->type == _hint_type_intersection)
				{
					long hint_link_index = hint->intersection.link_index;
					sector_link *hint_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, hint_link_index, sector_link);

					if (hint->intersection.adjacent_object_links[!clockwise] == link_index)
					{
						match_assert(THIS_FILE, 847, hint->intersection.environment_link_index != NONE);

						link_index = hint->intersection.environment_link_index;

						if (clockwise)
						{
							last_vertex_index = hint_link->index;
						}
						else
						{
							last_vertex_index = hint_link->index2;
						}

						first_vertex_index = NONE;
						found_hint = true;
						break;
					}
				}

				hint_index = hint->next_hint;
			}

			if (found_hint)
			{
				continue;
			}
		}

		{
			long start_link_index = link_index;
			sector_link *first_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, start_link_index, sector_link);

			match_assert(THIS_FILE, 872, first_link->index != NONE);

			while (true)
			{
				bool edge_forward = next_vertex_index == collision_link->index2;
				long next_sector_index = collision_link->sectors[!edge_forward];
				sector *next_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, next_sector_index, sector);
				bool walkable = TEST_FLAG(next_sector->flags, _sector_walkable);

				if (walkable == clockwise)
				{
					break;
				}

				link_index = collision_link->links[!edge_forward];

				if (link_index == NONE)
				{
					return false;
				}

				collision_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);

				if (link_index == start_link_index)
				{
					return false;
				}

				match_assert(THIS_FILE, 906, collision_link->index==next_vertex_index || collision_link->index2==next_vertex_index);
			}
		}

		last_vertex_index = next_vertex_index;
	}
}

long find_sector_index(real_point3d const *start_point, long start_sector_index, real_point3d const *end_point, path_collision_result *result)
{
	scenario *scenario = global_scenario_get();

	if (global_structure_bsp_index >= scenario->ai_pathfinding_data.count)
	{
		return NONE;
	}

	pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);

	return find_sector_index(pf_data, start_point, start_sector_index, end_point, result);
}

long find_sector_index(pathfinding_data *pf_data, real_point3d const *start_point, long start_sector_index, real_point3d const *end_point, path_collision_result *result)
{
	sector *current_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, start_sector_index, sector);
	real_vector3d sector_normal;
	real_vector3d decision_plane_normal;
	real_vector3d path_direction;
	real_plane3d decision_plane;
	long next_sector_index;
	long current_sector_index;

	result->collision = false;
	result->sector_index = NONE;
	result->link_index = NONE;

	get_sector_normal(current_sector, &sector_normal);
	vector_from_points3d(start_point, end_point, &path_direction);
	normalize3d(&path_direction);
	cross_product3d(&sector_normal, &path_direction, &decision_plane_normal);
	plane3d_from_point_and_normal(&decision_plane, start_point, &decision_plane_normal);

	next_sector_index = start_sector_index;
	current_sector_index = NONE;

	while (next_sector_index != NONE)
	{
		runtime_link_iterator iterator;
		sector_link *slink;
		long sector_link_index;

		current_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, next_sector_index, sector);
		sector_link_index = current_sector->first_link_index;
		current_sector_index = next_sector_index;
		next_sector_index = NONE;

		runtime_link_iterator_new(&iterator, pf_data, current_sector_index, true);

		while ((slink = runtime_link_iterator_next(&iterator)) != NULL)
		{
			long left_vertex;
			long right_vertex;
			real_point3d const *pleft;
			real_point3d const *pright;

			if (iterator.reversed)
			{
				left_vertex = slink->index;
				right_vertex = slink->index2;
			}
			else
			{
				left_vertex = slink->index2;
				right_vertex = slink->index;
			}

			pleft = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, left_vertex, sector_vertex)->point;
			pright = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, right_vertex, sector_vertex)->point;

			if (plane3d_distance_to_point(&decision_plane, pleft) >= 0.0 && plane3d_distance_to_point(&decision_plane, pright) <= 0.0)
			{
				real_vector3d link_normal;
				real_vector3d end_vector;
				real i;
				long other_sector_index;
				sector *other_sector;

				vector_from_points3d(pleft, pright, &link_normal);
				i = link_normal.i;
				link_normal.i = -link_normal.j;
				link_normal.j = i;

				vector_from_points3d(pleft, end_point, &end_vector);

				if (dot_product2d((real_vector2d const *)&link_normal, (real_vector2d const *)&end_vector) <= 0.0)
				{
					return current_sector_index;
				}

				other_sector_index = slink->sectors[!iterator.reversed];
				other_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, other_sector_index, sector);

				if (TEST_BIT(other_sector->flags, _sector_walkable))
				{
					next_sector_index = other_sector_index;
					break;
				}
				else
				{
					if (result != NULL)
					{
						real_vector3d link_direction;
						real t;

						result->collision = true;
						result->sector_index = current_sector_index;
						result->link_index = sector_link_index;

						vector_from_points3d(pleft, pright, &link_direction);
						t = vector_intersect_plane3d(pleft, &link_direction, &decision_plane);
						scale_vector3d(&link_direction, t, &link_direction);
						add_vectors3d(&link_direction, (real_vector3d const *)pleft, (real_vector3d *)&result->point);
					}

					return NONE;
				}
			}
		}
	}

	if (result != NULL)
	{
		result->collision = false;
		result->sector_index = current_sector_index;
	}

	return NONE;
}
