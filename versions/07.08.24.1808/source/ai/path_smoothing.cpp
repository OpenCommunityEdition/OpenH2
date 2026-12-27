/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/path.h"
#include "ai/path_smoothing.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cseries/profile.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\path_smoothing.cpp"

enum
{
	k_maximum_link_iterations = 50
};

static real const k_maximum_smoothed_path_length = 20.0f;

/* ---------- macros */

// path.h's sector_index_null compares against untyped NONE; matching the original
// unsigned short codegen requires casting NONE to t_type (static_cast<t_type>(NONE))
template<typename t_type>
static inline bool sector_index_null_local(t_type sector_index)
{
	return sector_index == static_cast<t_type>(NONE) || sector_index == UNSIGNED_SHORT_MAX;
}

// the assertions have the text of the whole expanded expression, so the argument is expanded before it becomes a string
#define EXPANDED_ASSERT_RETURN(line, pointer) match_assert_return(THIS_FILE, line, pointer)

#define SECTOR_PASSABLE_GET(line, sector_index) \
	TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, line, pf_data)->sectors, (sector_index), struct sector)

// the name is ours
#define SECTOR_PASSABLE(line, sector_index) \
	(!sector_index_null_local(sector_index) \
		&& TEST_BIT(EXPANDED_ASSERT_RETURN(line, SECTOR_PASSABLE_GET(line, sector_index))->flags, _sector_walkable) \
		&& (!TEST_BIT(EXPANDED_ASSERT_RETURN(line, SECTOR_PASSABLE_GET(line, sector_index))->flags, _sector_breakable) \
			|| !sector_broken(pf_data, SECTOR_PASSABLE_GET(line, sector_index))))

/* ---------- prototypes */

static void find_tangent_point(real_point2d const *point, real_point2d const *center, real radius, bool clockwise, real_point2d *tangent_point);
static void find_avoidance_point(real_point2d const *tangent_points, real_point2d const *center, real_point2d const *start_point, real radius, real_point2d *avoidance_point);
static bool choose_turning_point(real_point2d const *start_point, real_point2d const *clockwise_turning_point, real_point2d const *counterclockwise_turning_point, real_point2d const *unobstructed_path_point, real_point2d const *obstructed_path_point);
static bool find_turning_point(pathfinding_data const *pf_data, real_point2d const *p, real radius, long first_link_index, bool clockwise, bool ignore_broken_surfaces, real_point2d *result);

/* ---------- globals */

static profile_section ai_path_smoothing_section = { "ai_path_smoothing", NONE, true };

/* ---------- public code */

void path_smooth(
	path_state *state,
	short raw_step_count,
	path_step const *raw_steps,
	short *smoothed_step_count,
	path_step *smoothed_steps,
	bool *steps_finish_path)
{
	profile_enter(ai_path_smoothing_section);

	real radius = state->input.pathfinding_radius;
	real tangent_radius = radius + 0.05;

	match_assert(THIS_FILE, 38, raw_step_count > 0);
	match_assert(THIS_FILE, 39, raw_steps);
	match_assert(THIS_FILE, 40, smoothed_step_count);
	match_assert(THIS_FILE, 41, smoothed_steps);
	match_assert(THIS_FILE, 42, steps_finish_path);

	pathfinding_data *pf_data = global_pathfinding_data_get();
	if (pf_data != NULL)
	{
		if (raw_step_count > 1)
		{
			short raw_step_index;
			short step_count;
			bool finished_raw_path;
			long start_sector_index;
			real_point2d start_point;

			raw_step_index = 0;
			step_count = 0;
			finished_raw_path = false;
			start_point = *(real_point2d const *)&state->input.start_point.point;
			start_sector_index = raw_steps[0].sector_index;

			while (raw_step_index < raw_step_count)
			{
				long collision_link_index = UNSIGNED_SHORT_MAX;
				short collision_step_index = NONE;
				bool collision = false;
				short collision_hint_index = NONE;
				short hint_type = NONE;

				if (raw_steps[raw_step_index].type != NONE)
				{
					collision = true;
					collision_step_index = raw_step_index;
					collision_hint_index = raw_steps[raw_step_index].hint_index;
					hint_type = raw_steps[raw_step_index].type;
				}
				else
				{
					short limit_step_index;
					short current_step_index;
					pathfinding_test_pill2d_result result;

					for (limit_step_index = raw_step_index; limit_step_index < raw_step_count; limit_step_index++)
					{
						if (raw_steps[limit_step_index].type != NONE)
						{
							collision_step_index = limit_step_index;
							collision_link_index = UNSIGNED_SHORT_MAX;
							collision = true;
							break;
						}
					}

					for (current_step_index = limit_step_index - 1; current_step_index >= raw_step_index; current_step_index--)
					{
						real_vector2d direction;
						vector_from_points2d(&start_point, (real_point2d const *)&raw_steps[current_step_index].point.point, &direction);
						real distance = normalize2d(&direction);
						if (distance > 0.0f && pathfinding_test_pill2d(
							pf_data,
							false,
							NULL,
							NONE,
							&start_point,
							start_sector_index,
							raw_steps[current_step_index].sector_index,
							&direction,
							radius,
							distance,
							false,
							current_step_index == raw_step_count - 1,
							false,
							&state->error_info,
							&result))
						{
							collision_step_index = current_step_index;
							collision_link_index = result.link_index;
							collision = true;
						}
						else
						{
							break;
						}
					}
				}

				if (collision)
				{
					bool success = false;
					short reference_frame_index = NONE;
					if (hint_type == NONE && collision_link_index != UNSIGNED_SHORT_MAX && raw_steps[collision_step_index].type == NONE)
					{
						bool clockwise;
						real_point2d counterclockwise_turning_point;
						bool clockwise_turning_point_valid;
						real_point2d turning_point;
						real_point2d avoidance_point;
						real_point2d clockwise_turning_point;
						bool counterclockwise_turning_point_valid;

						clockwise_turning_point_valid = find_turning_point(
							state->pathfinding_data,
							&start_point,
							radius,
							collision_link_index,
							true,
							state->input.ignore_broken_surfaces,
							&clockwise_turning_point);

						counterclockwise_turning_point_valid = find_turning_point(
							state->pathfinding_data,
							&start_point,
							radius,
							collision_link_index,
							false,
							state->input.ignore_broken_surfaces,
							&counterclockwise_turning_point);

						if (counterclockwise_turning_point_valid && clockwise_turning_point_valid)
						{
							real_point2d const *last_unobstructed_point;
							real_point2d tangent_points[2];

							if (collision_step_index > 0)
							{
								last_unobstructed_point = (real_point2d const *)&raw_steps[collision_step_index - 1].point.point;
							}
							else
							{
								last_unobstructed_point = (real_point2d const *)&state->input.start_point.point;
							}

							clockwise = choose_turning_point(
								&start_point,
								&clockwise_turning_point,
								&counterclockwise_turning_point,
								last_unobstructed_point,
								(real_point2d const *)&raw_steps[collision_step_index].point.point);

							for (short turning_point_index = 0; turning_point_index < 2; turning_point_index++)
							{
								if (clockwise)
								{
									turning_point = clockwise_turning_point;
								}
								else
								{
									turning_point = counterclockwise_turning_point;
								}

								find_tangent_point(&start_point, &turning_point, tangent_radius, clockwise, &tangent_points[0]);
								find_tangent_point((real_point2d const *)&raw_steps[collision_step_index].point.point, &turning_point, tangent_radius, !clockwise, &tangent_points[1]);

								find_avoidance_point(tangent_points, &turning_point, &start_point, tangent_radius, &avoidance_point);

								real_point3d avoidance_point3d;
								set_real_point3d(&avoidance_point3d, avoidance_point.x, avoidance_point.y, 0.0f);
								real_point3d start_point3d;
								set_real_point3d(&start_point3d, start_point.x, start_point.y, 0.0f);

								path_collision_result result;
								pathfinding_test_line_segment2d(pf_data, &start_point3d, start_sector_index, &avoidance_point3d, NONE, &state->error_info, &result);
								if (!result.collision)
								{
									long new_sector_index = result.sector_index;
									match_assert(THIS_FILE, 345, (new_sector_index >= 0) && (new_sector_index < UNSIGNED_SHORT_MAX));

									path_collision_result result2;
									if (!pathfinding_test_line_segment2d(
										pf_data,
										&avoidance_point3d,
										new_sector_index,
										&raw_steps[collision_step_index].point.point,
										raw_steps[collision_step_index].sector_index,
										&state->error_info,
										&result2))
									{
										start_sector_index = new_sector_index;
										start_point = avoidance_point;
										reference_frame_index = raw_steps[collision_step_index].point.reference_frame;
										success = true;
										break;
									}
								}

								clockwise = !clockwise;
							}
						}
					}

					if (!success)
					{
						if (collision_step_index == 0 || collision_step_index == raw_step_index)
						{
							start_point = *(real_point2d const *)&raw_steps[collision_step_index].point.point;
							start_sector_index = raw_steps[collision_step_index].sector_index;
							reference_frame_index = raw_steps[collision_step_index].point.reference_frame;
							collision_step_index = raw_step_index + 1;
						}
						else
						{
							match_assert(THIS_FILE, 408, collision_step_index > raw_step_index);
							start_point = *(real_point2d const *)&raw_steps[collision_step_index - 1].point.point;
							reference_frame_index = raw_steps[collision_step_index - 1].point.reference_frame;
							start_sector_index = raw_steps[collision_step_index - 1].sector_index;
						}
					}

					{
						struct path_step *path_step = &smoothed_steps[step_count++];
						path_step->sector_index = start_sector_index;
						set_real_point3d(&path_step->point.point, start_point.x, start_point.y, raw_steps[raw_step_index].point.point.z);
						path_step->point.reference_frame = reference_frame_index;
						path_step->flags = raw_steps[raw_step_index].flags;
						if (hint_type != NONE)
						{
							path_step->type = raw_steps[raw_step_index].type;
							path_step->hint_index = collision_hint_index;
						}
						else
						{
							path_step->type = NONE;
							path_step->hint_index = NONE;
						}

						if (step_count >= MAXIMUM_SMOOTHED_PATH_STEPS)
						{
							break;
						}

						real distance_squared = ai_distance_squared3d(&state->input.start_point, &path_step->point);
						if (distance_squared > k_maximum_smoothed_path_length * k_maximum_smoothed_path_length)
						{
							break;
						}
					}

					raw_step_index = collision_step_index;
				}
				else
				{
					smoothed_steps[step_count] = raw_steps[raw_step_count - 1];
					step_count++;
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
	}
	else
	{
		*smoothed_step_count = 0;
		*steps_finish_path = false;
	}

	profile_exit(ai_path_smoothing_section);
}

/* ---------- private code */

static void find_tangent_point(
	real_point2d const *point,
	real_point2d const *center,
	real radius,
	bool clockwise,
	real_point2d *tangent_point)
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

static void find_avoidance_point(
	real_point2d const *tangent_points,
	real_point2d const *center,
	real_point2d const *start_point,
	real radius,
	real_point2d *avoidance_point)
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

static bool choose_turning_point(
	real_point2d const *start_point,
	real_point2d const *clockwise_turning_point,
	real_point2d const *counterclockwise_turning_point,
	real_point2d const *unobstructed_path_point,
	real_point2d const *obstructed_path_point)
{
	real_vector2d clockwise_to_unobstructed;
	real clockwise_angle;
	real counterclockwise_angle;
	real_vector2d unobstructed_to_obstructed;
	real_vector2d clockwise_to_start;
	real_vector2d counterclockwise_to_unobstructed;
	real_vector2d counterclockwise_to_obstructed;
	bool clockwise;
	real_vector2d clockwise_to_obstructed;
	real_vector2d counterclockwise_to_start;

	vector_from_points2d(unobstructed_path_point, obstructed_path_point, &unobstructed_to_obstructed);
	if (normalize2d(&unobstructed_to_obstructed) <= 0.0f)
	{
		clockwise = true;
	}
	else
	{
		real cw_dot;
		real ccw_dot;
		real_vector2d left_vector;
		real counterclockwise_to_unobstructed_distance;
		real clockwise_to_unobstructed_distance;

		left_vector.i = -unobstructed_to_obstructed.j;
		left_vector.j = unobstructed_to_obstructed.i;

		clockwise_to_unobstructed_distance = normalize2d(vector_from_points2d(clockwise_turning_point, unobstructed_path_point, &clockwise_to_unobstructed));
		counterclockwise_to_unobstructed_distance = normalize2d(vector_from_points2d(counterclockwise_turning_point, unobstructed_path_point, &counterclockwise_to_unobstructed));

		ccw_dot = dot_product2d(&counterclockwise_to_unobstructed, &left_vector);
		cw_dot = dot_product2d(&clockwise_to_unobstructed, &left_vector);
		if (fabs(ccw_dot) < 0.001)
		{
			ccw_dot = 0.0f;
		}
		if (fabs(cw_dot) < 0.001)
		{
			cw_dot = 0.0f;
		}

		if (ccw_dot * cw_dot >= 0.0f)
		{
			real cw2;
			real ccw1;
			real ccw2;
			real cw1;

			normalize2d(vector_from_points2d(clockwise_turning_point, start_point, &clockwise_to_start));
			normalize2d(vector_from_points2d(counterclockwise_turning_point, start_point, &counterclockwise_to_start));
			normalize2d(vector_from_points2d(clockwise_turning_point, obstructed_path_point, &clockwise_to_obstructed));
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
			clockwise = clockwise_angle < counterclockwise_angle;
		}
		else
		{
			real ccw_distance;
			real cw_distance;
			cw_distance = distance2d(start_point, clockwise_turning_point) + distance2d(obstructed_path_point, clockwise_turning_point);
			ccw_distance = distance2d(start_point, counterclockwise_turning_point) + distance2d(obstructed_path_point, counterclockwise_turning_point);
			clockwise = cw_distance < ccw_distance;
		}
	}

	return clockwise;
}

static bool find_turning_point(
	pathfinding_data const *pf_data,
	real_point2d const *p,
	real radius,
	long first_link_index,
	bool clockwise,
	bool ignore_broken_surfaces,
	real_point2d *result)
{
	long next_vertex_index;
	long first_vertex_index = NONE;
	long last_vertex_index = NONE;

	match_assert(THIS_FILE, 820, clockwise==true || clockwise==false);

	long link_index = first_link_index;

	while (true)
	{
		sector_link *collision_link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 825, pf_data)->sector_links, link_index, sector_link);
		match_assert(THIS_FILE, 826, collision_link);

		bool link_reversed = SECTOR_PASSABLE(827, collision_link->sectors[0]);

		long walkable_sector_index = collision_link->sectors[!link_reversed];
		if (!SECTOR_PASSABLE(831, walkable_sector_index))
		{
			return false;
		}

		sector *walkable_sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 836, pf_data)->sectors, walkable_sector_index, sector);

		if (last_vertex_index != NONE && collision_link->hint_index != NONE && pf_data->hints.count > 0)
		{
			pathfinding_hint_data *collision_hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, collision_link->hint_index, pathfinding_hint_data);
			sector_link *other_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, collision_hint->intersection.link_index, sector_link);
			long other_sector_index = other_link->sectors[other_link->sectors[1] != walkable_sector_index];
			if (!sector_index_null(other_sector_index))
			{
				sector *other_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, other_sector_index, sector);
				if (TEST_BIT(match_assert_return(THIS_FILE, 848, other_sector)->flags, _sector_walkable)
					&& (!TEST_BIT(other_sector->flags, _sector_breakable) || !sector_broken(pf_data, other_sector)))
				{
					*result = *(real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, last_vertex_index, sector_vertex)->point;
					return true;
				}
			}
		}

		{
			long i0;
			long i1;
			bool advance_to_next_vertex;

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

			real_point2d const *e0 = (real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 875, pf_data)->sector_vertices, i0, sector_vertex)->point;
			real_point2d const *e1 = (real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 876, pf_data)->sector_vertices, i1, sector_vertex)->point;
			advance_to_next_vertex = false;

			real_point2d p_plus_r;
			real_point2d p_minus_r;
			real_vector2d e0e1;
			vector_from_points2d(e0, e1, &e0e1);

			{
				real_vector2d e0e1_perpendicular;
				set_real_vector2d(&e0e1_perpendicular, e0e1.j, -e0e1.i);
				normalize2d(&e0e1_perpendicular);

				point_from_line2d(p, &e0e1_perpendicular, radius, &p_plus_r);
				point_from_line2d(p, &e0e1_perpendicular, -radius, &p_minus_r);
			}

			real_vector2d p_plus_re0;
			vector_from_points2d(&p_plus_r, e0, &p_plus_re0);
			real_vector2d p_minus_re0;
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

			bool clockwise_vertex = (advance_to_next_vertex != link_reversed) == clockwise;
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
				*result = *(real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 936, pf_data)->sector_vertices, next_vertex_index, sector_vertex)->point;
				return true;
			}

			if (next_vertex_index == first_vertex_index)
			{
				return false;
			}

			if (first_vertex_index == NONE)
			{
				if (TEST_BIT(collision_link->flags, _sector_link_magic_hanging_link))
				{
					*result = *(real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 956, pf_data)->sector_vertices, next_vertex_index, sector_vertex)->point;
					return true;
				}
				first_vertex_index = next_vertex_index;
			}
		}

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
						sector_link *environment_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, hint->intersection.environment_link_index, sector_link);
						if (SECTOR_PASSABLE(995, environment_link->sectors[0])
							|| SECTOR_PASSABLE(996, environment_link->sectors[1]))
						{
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
				}
				hint_index = hint->next_hint;
			}

			if (found_hint)
			{
				continue;
			}
		}

		{
			short iterations = 0;
			long start_link_index = link_index;
			sector_link *first_link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1020, pf_data)->sector_links, start_link_index, sector_link);

			match_assert(THIS_FILE, 1021, first_link->index != static_cast<unsigned short>(NONE));

			while (true)
			{
				bool forward = next_vertex_index == collision_link->index2;
				long other_sector_index = collision_link->sectors[!forward];
				bool walkable;

				if (!sector_index_null(other_sector_index))
				{
					sector *other_sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1032, pf_data)->sectors, other_sector_index, sector);
					walkable = TEST_BIT(match_assert_return(THIS_FILE, 1033, other_sector)->flags, _sector_walkable)
						&& (!TEST_BIT(other_sector->flags, _sector_breakable) || !sector_broken(pf_data, other_sector));
				}
				else
				{
					walkable = false;
				}

				if (walkable == clockwise)
				{
					break;
				}

				link_index = collision_link->links[!forward];
				if (link_index == UNSIGNED_SHORT_MAX)
				{
					return false;
				}

				collision_link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1053, pf_data)->sector_links, link_index, sector_link);
				if (link_index == start_link_index)
				{
					return false;
				}

				match_assert(THIS_FILE, 1063, collision_link->index==next_vertex_index || collision_link->index2==next_vertex_index);

				iterations++;
				if (iterations > k_maximum_link_iterations)
				{
					return false;
				}
			}
		}

		last_vertex_index = next_vertex_index;
	}
}
