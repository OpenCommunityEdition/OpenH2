/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/path.h"
#include "ai/path_obstacle_avoidance.h"
#include "ai/path_obstacles.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "render/old_render_debug.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\path_obstacle_avoidance.cpp"

/* ---------- prototypes */

static void error_heap(error_priority priority, obstacle_path *path);
static bool heap_verify(obstacle_path *path, char const *string);
static void heap_up(obstacle_path *path, short heap_index);
static void heap_down(obstacle_path *path, short heap_index);
static bool heap_insert(obstacle_path *path, short step_index);
static short heap_remove(obstacle_path *path);
static short path_add_step(obstacle_path *path, real_point2d const *point, long sector_index, short obstacle_index, bool obstacle_direction_index, real previous_distance, short previous_step_index);
static void path_new(obstacle_path *path, obstacles const *obstacles, structure_bsp const *structure, bool ignore_broken_surfaces, real radius, real_point2d const *start, long start_sector_index, real_point2d const *goal, long goal_sector_index, bool finishing_path, bool ignore_optional);
static void path_add_steps(pathfinding_data const *pf_data, obstacle_path *path, short step_index, short seed_disc_index);
static bool path_iterate(pathfinding_data const *pf_data, obstacle_path *path);
static bool path_find(pathfinding_data const *pf_data, obstacle_path *path, bool ignore_broken_surfaces, obstacles const *obstacles, real radius, real_point2d const *start, long start_sector_index, real_point2d const *goal, long goal_sector_index, bool finishing_path, bool ignore_optional);

/* ---------- globals */

bool debug_obstacle_path_on_failure = false;
bool debug_obstacle_path = false;
real_point3d debug_obstacle_path_start_point;
long debug_obstacle_path_start_sector_index;
real_point3d debug_obstacle_path_goal_point;
long debug_obstacle_path_goal_sector_index;
real debug_obstacle_path_radius;
bool debug_obstacle_path_finishing;
bool debug_ignore_broken_surfaces;

static obstacles debug_obstacles;
static obstacle_path debug_path;

/* ---------- code */

inline step *path_get_step(obstacle_path *path, short step_index)
{
	match_assert(THIS_FILE, 46, step_index>=0 && step_index<path->step_count && path->step_count<=MAXIMUM_OBSTACLE_AVOIDANCE_STEPS);

	return &path->steps[step_index];
}

inline short path_get_step_index(obstacle_path *path, short heap_index)
{
	match_assert(THIS_FILE, 55, heap_index>=0 && heap_index<path->heap_count && path->heap_count<=MAXIMUM_OBSTACLE_AVOIDANCE_STEPS);

	return path->heap[heap_index];
}

inline short heap_parent_index(short heap_index)
{
	match_assert(THIS_FILE, 63, heap_index>0);

	return (heap_index - 1) >> 1;
}

inline short heap_left_index(short heap_index)
{
	return heap_index * 2 + 1;
}

inline short heap_right_index(short heap_index)
{
	return heap_index * 2 + 2;
}

inline real heap_cost(obstacle_path *path, short heap_index)
{
	step *step = path_get_step(path, path_get_step_index(path, heap_index));

	return step->total_distance;
}

static void error_heap(error_priority priority, obstacle_path *path)
{
	for (short heap_index = 0; heap_index < path->heap_count; heap_index++)
	{
		real cost = heap_cost(path, heap_index);

		error(priority, "%3d. %.12g (%x)", heap_index, cost, *(unsigned long *)&cost);
	}
}

static bool heap_verify(obstacle_path *path, char const *string)
{
	for (short heap_index = 1; heap_index < path->heap_count; heap_index++)
	{
		if (heap_cost(path, heap_parent_index(heap_index)) > heap_cost(path, heap_index))
		{
			error(_error_silent, "heap_verify failed (%s)", string);
			error(_error_silent, "please give this debug.txt to chucky");
			error_heap(_error_log, path);

			return false;
		}
	}

	return true;
}

static void heap_up(obstacle_path *path, short heap_index)
{
	while (heap_index > 0)
	{
		short parent_heap_index = heap_parent_index(heap_index);

		if (heap_cost(path, parent_heap_index) > heap_cost(path, heap_index))
		{
			short parent_step_index = path->heap[parent_heap_index];

			path->heap[parent_heap_index] = path->heap[heap_index];
			path->heap[heap_index] = parent_step_index;
			heap_index = parent_heap_index;
		}
		else
		{
			break;
		}
	}
}

static void heap_down(obstacle_path *path, short heap_index)
{
	if (heap_index < path->heap_count)
	{
		while (true)
		{
			short best_heap_index = heap_index;
			short left_heap_index = heap_left_index(heap_index);
			short right_heap_index = heap_right_index(heap_index);

			if (left_heap_index < path->heap_count && heap_cost(path, best_heap_index) > heap_cost(path, left_heap_index))
			{
				best_heap_index = left_heap_index;
			}

			if (right_heap_index < path->heap_count && heap_cost(path, best_heap_index) > heap_cost(path, right_heap_index))
			{
				best_heap_index = right_heap_index;
			}

			if (best_heap_index != heap_index)
			{
				short best_step_index = path->heap[best_heap_index];

				path->heap[best_heap_index] = path->heap[heap_index];
				path->heap[heap_index] = best_step_index;
				heap_index = best_heap_index;
			}
			else
			{
				break;
			}
		}
	}
}

static bool heap_insert(obstacle_path *path, short step_index)
{
	heap_verify(path, "heap_insert input");

	if (path->heap_count < MAXIMUM_OBSTACLE_AVOIDANCE_STEPS)
	{
		short heap_index = path->heap_count++;

		path->heap[heap_index] = step_index;
		heap_up(path, heap_index);
		heap_verify(path, "heap_insert output");

		return true;
	}

	return false;
}

static short heap_remove(obstacle_path *path)
{
	heap_verify(path, "heap_remove input");

	if (path->heap_count > 0)
	{
		short step_index = path->heap[0];

		path->heap_count--;
		path->heap[0] = path->heap[path->heap_count];
		heap_down(path, 0);
		heap_verify(path, "heap_remove output");

		return step_index;
	}

	return NONE;
}

static short path_add_step(
	obstacle_path *path,
	real_point2d const *point,
	long sector_index,
	short obstacle_index,
	bool obstacle_direction_index,
	real previous_distance,
	short previous_step_index)
{
	static profile_section profile_section_ai_path_obstacle_avoidance_add_step = { "ai_path_obstacle_avoidance_add_step", NONE, true };

	short step_index = NONE;

	profile_enter(profile_section_ai_path_obstacle_avoidance_add_step);

	if (path->step_count < MAXIMUM_OBSTACLE_AVOIDANCE_STEPS)
	{
		bool blocked_by_goal = false;
		real_vector2d desired_direction;
		bool allow_step = true;

		vector_from_points2d(point, &path->goal, &desired_direction);
		real this_distance = normalize2d(&desired_direction);

		for (short ancestor_step_index = previous_step_index; ancestor_step_index != NONE; )
		{
			step *ancestor_step = path_get_step(path, ancestor_step_index);

			if (ancestor_step->obstacle_index == obstacle_index)
			{
				if (ancestor_step->obstacle_direction_index != obstacle_direction_index)
				{
					allow_step = false;
					break;
				}

				if (obstacle_index == path->goal_obstacle_index &&
					path->goal_obstacle_index != NONE &&
					ancestor_step->distance < this_distance)
				{
					allow_step = false;
					break;
				}
			}
			else
			{
				if (obstacle_index == path->goal_obstacle_index && path->goal_obstacle_index != NONE)
				{
					blocked_by_goal = true;
					short other_direction_furthest_step_index = ancestor_step->obstructed_goal_step_indices[obstacle_direction_index == false];

					if (other_direction_furthest_step_index != NONE)
					{
						step *other_direction_furthest_step = path_get_step(path, other_direction_furthest_step_index);
						step *immediately_previous_step = path_get_step(path, previous_step_index);

						if (dot_product2d(&other_direction_furthest_step->direction, &desired_direction) > 0.0f &&
							cross_product2d(&other_direction_furthest_step->direction, &desired_direction) * cross_product2d(&other_direction_furthest_step->direction, &immediately_previous_step->direction) < 0.0f)
						{
							allow_step = false;
						}
					}

					if (allow_step &&
						(ancestor_step->obstructed_goal_step_indices[obstacle_direction_index] == previous_step_index ||
						ancestor_step->obstructed_goal_step_indices[obstacle_direction_index] == NONE))
					{
						ancestor_step->obstructed_goal_step_indices[obstacle_direction_index] = path->step_count;
					}
				}

				break;
			}

			ancestor_step_index = ancestor_step->previous_step_index;
		}

		if (allow_step)
		{
			step_index = path->step_count++;
			step *step = path_get_step(path, step_index);

			step->point = *point;
			step->sector_index = sector_index;
			step->direction = desired_direction;
			step->distance = this_distance;
			step->obstacle_index = obstacle_index;
			step->obstacle_direction_index = obstacle_direction_index;
			step->total_distance = previous_distance + step->distance;
			step->previous_step_index = previous_step_index;
			csmemset(step->obstructed_goal_step_indices, NONE, sizeof(step->obstructed_goal_step_indices));

			if (blocked_by_goal && step->distance < path->best_goal_blocked_distance)
			{
				path->best_goal_blocked_distance = step->distance;
				path->best_goal_blocked_step_index = step_index;
			}

			if (!heap_insert(path, step_index))
			{
				match_halt(THIS_FILE, 436);
			}
		}
	}

	profile_exit(profile_section_ai_path_obstacle_avoidance_add_step);

	return step_index;
}

static void path_new(
	obstacle_path *path,
	struct obstacles const *obstacles,
	structure_bsp const *structure,
	bool ignore_broken_surfaces,
	real radius,
	real_point2d const *start,
	long start_sector_index,
	real_point2d const *goal,
	long goal_sector_index,
	bool finishing_path,
	bool ignore_optional)
{
	match_assert_valid_real(THIS_FILE, 458, radius);
	match_assert_valid_real_point2d(THIS_FILE, 459, start);
	match_assert_valid_real_point2d(THIS_FILE, 460, goal);

	path->radius = radius;
	path->obstacles = obstacles;
	path->structure = structure;
	path->ignore_broken_surfaces = ignore_broken_surfaces;
	path->goal_found_exactly = false;
	path->goal = *goal;
	path->goal_sector_index = goal_sector_index;
	path->goal_obstacle_index = obstacle_from_disc(obstacles, obstacles_test_circle(obstacles, NONE, goal, radius));
	path->goal_step_index = NONE;
	path->best_goal_blocked_distance = REAL_MAX;
	path->best_goal_blocked_step_index = NONE;
	path->finishing = finishing_path;
	path->ignore_optional = ignore_optional;
	path->step_count = 0;
	path->heap_count = 0;

	path_add_step(path, start, start_sector_index, NONE, false, 0.0f, NONE);

	for (short c = 0; c < obstacles->disc_count; c++)
	{
		disc *disc = (struct disc *)&obstacles->discs[c];

		if (distance2d(goal, &disc->center) < radius + disc->radius)
		{
			SET_FLAG(disc->flags, _disc_contains_goal_bit, true);
		}
	}
}

static void path_add_steps(
	pathfinding_data const *pf_data,
	obstacle_path *path,
	short step_index,
	short seed_disc_index)
{
	step *step = path_get_step(path, step_index);
	byte visited_disc_flags[MAXIMUM_DISC_COUNT / CHAR_BITS];
	short stack[MAXIMUM_DISC_COUNT];
	short stack_top = 0;

	match_assert(THIS_FILE, 521, path->obstacles->disc_count>=0 && path->obstacles->disc_count<=MAXIMUM_DISC_COUNT);
	csmemset(visited_disc_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(path->obstacles->disc_count) * sizeof(unsigned long));

	match_assert(THIS_FILE, 524, seed_disc_index>=0 && seed_disc_index<path->obstacles->disc_count);
	BIT_VECTOR_SET_FLAG((unsigned long *)visited_disc_flags, seed_disc_index, true);

	match_assert(THIS_FILE, 527, stack_top<MAXIMUM_DISC_COUNT);
	stack[stack_top++] = seed_disc_index;

	while (stack_top > 0)
	{
		short disc_index = stack[--stack_top];
		short obstacle_index = obstacle_from_disc(path->obstacles, disc_index);
		real_vector2d direction[2];
		real tangent_distance;
		disc const *disc;

		obstacles_disc_tangents(path->obstacles, disc_index, &step->point, path->radius, &direction[0], &direction[1], &tangent_distance);

		if (tangent_distance < path->radius)
		{
			tangent_distance = path->radius;
		}

		disc = obstacles_get_disc(path->obstacles, disc_index);
		real distance = tangent_distance + disc->radius + path->radius;

		for (short direction_index = 0; direction_index < 2; direction_index++)
		{
			pathfinding_test_pill2d_result result;

			pathfinding_test_pill2d(
				pf_data,
				path->ignore_broken_surfaces,
				path->obstacles,
				disc_index,
				&step->point,
				step->sector_index,
				NONE,
				&direction[direction_index],
				path->radius,
				distance,
				false,
				false,
				path->ignore_optional,
				&result);

			if (result.disc_index != NONE)
			{
				match_assert(THIS_FILE, 567, result.disc_index>=0 && result.disc_index<path->obstacles->disc_count);

				if (!BIT_VECTOR_TEST_FLAG((unsigned long *)visited_disc_flags, result.disc_index))
				{
					BIT_VECTOR_SET_FLAG((unsigned long *)visited_disc_flags, result.disc_index, true);
					match_assert(THIS_FILE, 573, stack_top<MAXIMUM_DISC_COUNT);
					stack[stack_top++] = result.disc_index;
				}

				if (TEST_FLAG(path->obstacles->discs[result.disc_index].flags, _disc_contains_goal_bit))
				{
					struct disc const *result_disc = &path->obstacles->discs[result.disc_index];
					real_vector2d disc_to_goal;
					real_vector2d disc_to_step;

					vector_from_points2d(&result_disc->center, &path->goal, &disc_to_goal);
					vector_from_points2d(&result_disc->center, &step->point, &disc_to_step);

					if (dot_product2d(&disc_to_goal, &disc_to_step) > 0.0)
					{
						path_collision_result structure_result;
						real_vector2d goal_direction;

						vector_from_points2d(&step->point, &path->goal, &goal_direction);
						real goal_dist = normalize2d(&goal_direction);
						bool add_step = true;

						if (path->goal_step_index != NONE)
						{
							struct step *goal_step = path_get_step(path, path->goal_step_index);

							if (step->total_distance + goal_dist > goal_step->total_distance)
							{
								add_step = false;
							}
						}

						if (add_step)
						{
							real_point3d p;
							real_vector3d direction_unprojected;

							p.x = step->point.x;
							p.y = step->point.y;
							p.z = 0.0f;
							direction_unprojected.i = goal_direction.i;
							direction_unprojected.j = goal_direction.j;
							direction_unprojected.k = 0.0f;

							pathfinding_test_ray2d(pf_data, &p, step->sector_index, NONE, &direction_unprojected, goal_dist, &structure_result);
							path->goal_step_index = path_add_step(
								path,
								&path->goal,
								structure_result.sector_index,
								obstacle_index,
								direction_index > 0,
								step->total_distance - step->distance + distance,
								step_index);
							break;
						}
					}
				}
			}

			if (result.distance > tangent_distance && result.obstacle_index != obstacle_index)
			{
				distance = (tangent_distance + result.distance) * 0.5f;
				real_point3d p;
				real_vector3d direction_unprojected;
				path_collision_result structure_result;

				p.x = step->point.x;
				p.y = step->point.y;
				p.z = 0.0f;
				direction_unprojected.i = direction[direction_index].i;
				direction_unprojected.j = direction[direction_index].j;
				direction_unprojected.k = 0.0f;

				pathfinding_test_ray2d(pf_data, &p, step->sector_index, NONE, &direction_unprojected, distance, &structure_result);
				path_add_step(
					path,
					(real_point2d const *)&structure_result.point,
					structure_result.sector_index,
					obstacle_index,
					direction_index > 0,
					step->total_distance - step->distance + distance,
					step_index);
			}
		}
	}
}

static bool path_iterate(pathfinding_data const *pf_data, obstacle_path *path)
{
	short step_index = heap_remove(path);

	if (step_index != NONE)
	{
		pathfinding_test_pill2d_result path_result;
		step *step = path_get_step(path, step_index);
		bool first_step = step->previous_step_index == NONE;

		pathfinding_test_pill2d(
			pf_data,
			path->ignore_broken_surfaces,
			path->obstacles,
			NONE,
			&step->point,
			step->sector_index,
			path->goal_sector_index,
			&step->direction,
			path->radius,
			step->distance,
			first_step,
			true,
			path->ignore_optional,
			&path_result);

		if (path_result.link_index == NONE)
		{
			if (path_result.disc_index == NONE)
			{
				bool reached_goal = false;

				if (path_result.sector_index == path->goal_sector_index)
				{
					reached_goal = true;
				}

				if (reached_goal)
				{
					real_point2d point;

					point_from_line2d(&step->point, &step->direction, path_result.distance, &point);
					path->goal_step_index = path_add_step(path, &point, path_result.sector_index, NONE, false, (step->total_distance - step->distance) + path_result.distance, step_index);
				}
			}
			else
			{
				if (path_result.obstacle_index == path->goal_obstacle_index && step->distance < path->best_goal_blocked_distance)
				{
					path->best_goal_blocked_distance = step->distance;
					path->best_goal_blocked_step_index = step_index;
				}

				path_add_steps(pf_data, path, step_index, path_result.disc_index);
			}
		}
	}

	return path->goal_step_index == NONE && path->heap_count > 0;
}

static bool path_find(
	pathfinding_data const *pf_data,
	obstacle_path *path,
	bool ignore_broken_surfaces,
	struct obstacles const *obstacles,
	real radius,
	real_point2d const *start,
	long start_sector_index,
	real_point2d const *goal,
	long goal_sector_index,
	bool finishing_path,
	bool ignore_optional)
{
	path_new(
		path,
		obstacles,
		(global_structure_bsp_get)(),
		ignore_broken_surfaces,
		radius,
		start,
		start_sector_index,
		goal,
		goal_sector_index,
		finishing_path,
		ignore_optional);

	while (path_iterate(pf_data, path))
	{
	}

	if (path->step_count > 100)
	{
		error(_error_silent, "AI WARNING: Obstacle avoidance ran for %i steps", path->step_count);
	}

	if (path->goal_step_index != NONE)
	{
		path->goal_found_exactly = true;
	}
	else if (path->best_goal_blocked_step_index != NONE)
	{
		path->goal_step_index = path->best_goal_blocked_step_index;
	}

	return path->goal_step_index != NONE;
}

bool path_avoid_obstacles(
	long actor_index,
	path_state *state,
	short input_step_count,
	path_step const *input_steps,
	short *avoided_step_count,
	path_step *avoided_steps,
	bool *steps_finish_path)
{
	static profile_section profile_section_ai_path_obstacle_avoidance = { "ai_path_obstacle_avoidance", NONE, true };

	bool found = true;
	real_point3d last_step_end_point;
	long last_step_end_sector_index;

	profile_enter(profile_section_ai_path_obstacle_avoidance);

	pathfinding_data const *pf_data = state->pf_data;
	real pathfinding_radius = MAX(state->input.pathfinding_radius, 0.2f);
	real obstacle_radius = 4.0f;
	actor_datum *actor = NULL;

	if (actor_index != NONE)
	{
		actor = actor_try_and_get(actor_index);
	}

	if (actor != NULL && actor->input.vehicle_index != NONE)
	{
		obstacle_radius = 20.0f;
	}

	if (state->debug != NULL && !state->debug->debug_use_stored_obstacles)
	{
		state->debug->stored_obstacle_step_count = 0;
	}

	for (short input_step_index = 0; input_step_index < input_step_count && *avoided_step_count < MAXIMUM_SMOOTHED_PATH_STEPS; input_step_index++)
	{
		real_point3d const *goal_point;
		real_vector3d movement_direction;
		obstacles local_obstacles;
		struct obstacle_path local_obstacle_path;
		real_point3d const *start_point;
		long start_sector_index;
		bool avoidance_success;

		obstacles *obstacles = &local_obstacles;
		obstacle_path *obstacle_path = &local_obstacle_path;
		bool final_step = input_step_index == input_step_count - 1;
		bool finishing_path = final_step && *steps_finish_path;

		if (input_step_index > 0)
		{
			start_point = &last_step_end_point;
			start_sector_index = last_step_end_sector_index;
		}
		else
		{
			start_point = &state->input.start_point;
			start_sector_index = state->input.start_sector_index;
		}

		goal_point = &input_steps[input_step_index].point;
		long goal_sector_index = input_steps[input_step_index].sector_index;

		vector_from_points3d(start_point, goal_point, &movement_direction);
		normalize3d(&movement_direction);

		bool recompute = true;

		if (state->debug != NULL)
		{
			obstacles = &state->debug->path_obstacles[input_step_index];
			obstacle_path = &state->debug->path_obstacle_paths[input_step_index];

			if (state->debug->debug_use_stored_obstacles && input_step_index < state->debug->stored_obstacle_step_count)
			{
				recompute = false;
			}
		}

		if (recompute)
		{
			obstacles_new(obstacles);
			obstacles_get_discs_in_sphere(obstacles, start_point, obstacle_radius, &movement_direction, state->input.ignore_source_object_index, state->input.ignore_target_object_index);

			if (state->input.attractor_valid)
			{
				obstacles_add_disc(obstacles, state->input.attractor_object_index, FLAG(_disc_optional_bit), &state->input.attractor_point, state->input.attractor_radius);
			}

			obstacles_recompute(obstacles, pathfinding_radius);

			if (state->debug != NULL && !state->debug->debug_use_stored_obstacles)
			{
				state->debug->stored_obstacle_step_count = state->debug->stored_obstacle_step_count + 1;
			}
		}

		if (obstacles->disc_count > 0)
		{
			avoidance_success = path_find(
				pf_data,
				obstacle_path,
				state->input.ignore_broken_surfaces,
				obstacles,
				pathfinding_radius,
				(real_point2d const *)start_point,
				start_sector_index,
				(real_point2d const *)goal_point,
				goal_sector_index,
				finishing_path,
				false);

			if (!avoidance_success && obstacles->disc_optional_count > 0)
			{
				avoidance_success = path_find(
					pf_data,
					obstacle_path,
					state->input.ignore_broken_surfaces,
					obstacles,
					pathfinding_radius,
					(real_point2d const *)start_point,
					start_sector_index,
					(real_point2d const *)goal_point,
					goal_sector_index,
					finishing_path,
					true);
			}

			if (AI_DEBUG_ENABLED(inspect_avoidance_failure) && !avoidance_success)
			{
				debug_obstacle_path_on_failure = false;
				debug_obstacle_path = true;
				debug_obstacle_path_start_point = *start_point;
				debug_obstacle_path_start_sector_index = start_sector_index;
				debug_obstacle_path_goal_point = *goal_point;
				debug_obstacle_path_goal_sector_index = goal_sector_index;
				debug_obstacle_path_radius = pathfinding_radius;
				debug_obstacle_path_finishing = finishing_path;
				debug_ignore_broken_surfaces = state->input.ignore_broken_surfaces;
				debug_obstacles = *obstacles;
				debug_path = *obstacle_path;
			}

			if (avoidance_success)
			{
				bool segment_truncated = false;
				path_step temporary_steps[MAXIMUM_OBSTACLE_AVOIDANCE_STEPS];
				short temporary_step_count = 0;

				if (obstacle_path->goal_found_exactly)
				{
					last_step_end_point = *goal_point;
					last_step_end_sector_index = goal_sector_index;
				}
				else
				{
					step *goal_step = path_get_step(obstacle_path, obstacle_path->goal_step_index);

					last_step_end_sector_index = goal_step->sector_index;
					last_step_end_point.x = goal_step->point.x;
					last_step_end_point.y = goal_step->point.y;
					last_step_end_point.z = goal_point->z;
				}

				for (short obstacle_step_index = obstacle_path->goal_step_index; obstacle_step_index != 0; )
				{
					path_step *temporary_step = &temporary_steps[temporary_step_count++];
					step *obstacle_step = path_get_step(obstacle_path, obstacle_step_index);

					temporary_step->sector_index = obstacle_step->sector_index;
					temporary_step->point.x = obstacle_step->point.x;
					temporary_step->point.y = obstacle_step->point.y;
					temporary_step->point.z = goal_point->z;
					obstacle_step_index = obstacle_step->previous_step_index;

					if (temporary_step_count >= MAXIMUM_OBSTACLE_AVOIDANCE_STEPS)
					{
						segment_truncated = true;
						break;
					}
				}

				{
					short temporary_step_index = *avoided_step_count;

					for (short output_step_index = temporary_step_count - 1; output_step_index >= 0; output_step_index--)
					{
						if (temporary_step_index >= MAXIMUM_SMOOTHED_PATH_STEPS)
						{
							segment_truncated = true;
							break;
						}

						avoided_steps[temporary_step_index++] = temporary_steps[output_step_index];
					}

					*avoided_step_count = temporary_step_index;
				}

				if (segment_truncated)
				{
					*steps_finish_path = false;
					break;
				}
			}
			else
			{
				if (debug_obstacle_path_on_failure)
				{
					error(_error_silent, "obstacle path failure!");
					debug_obstacle_path_on_failure = false;
					debug_obstacle_path = true;
					debug_obstacle_path_start_point = *start_point;
					debug_obstacle_path_start_sector_index = start_sector_index;
					debug_obstacle_path_goal_point = *goal_point;
					debug_obstacle_path_goal_sector_index = goal_sector_index;
					debug_obstacle_path_radius = pathfinding_radius;
					debug_obstacle_path_finishing = finishing_path;
					debug_ignore_broken_surfaces = state->input.ignore_broken_surfaces;
					debug_obstacles = *obstacles;
					debug_path = *obstacle_path;
				}

				found = false;
				break;
			}
		}
		else
		{
			path_step *simple_step = &avoided_steps[*avoided_step_count];

			*simple_step = input_steps[input_step_index];
			*avoided_step_count = *avoided_step_count + 1;
			last_step_end_point = simple_step->point;
			last_step_end_sector_index = simple_step->sector_index;
		}
	}

	profile_exit(profile_section_ai_path_obstacle_avoidance);
	match_assert(THIS_FILE, 1088, (*avoided_step_count >= 0) && (*avoided_step_count <= MAXIMUM_SMOOTHED_PATH_STEPS));

	return found;
}

void render_debug_obstacle_path(void)
{
	if (debug_obstacle_path)
	{
		if (!console_is_active())
		{
			if (input_key_is_down(_key_r))
			{
				debug_obstacle_path_on_failure = true;
				debug_obstacle_path = false;
			}

			if (input_key_is_down(_key_g))
			{
				debug_obstacle_path_on_failure = false;
				debug_obstacle_path = false;
			}

			if (input_key_is_down(_key_n))
			{
				path_new(
					&debug_path,
					&debug_obstacles,
					(global_structure_bsp_get)(),
					debug_ignore_broken_surfaces,
					debug_obstacle_path_radius,
					(real_point2d const *)&debug_obstacle_path_start_point,
					debug_obstacle_path_start_sector_index,
					(real_point2d const *)&debug_obstacle_path_goal_point,
					debug_obstacle_path_goal_sector_index,
					debug_obstacle_path_finishing,
					false);
			}

			if (input_key_is_down(_key_i))
			{
				scenario *scenario = global_scenario_get();

				if (global_structure_bsp_index < scenario->ai_pathfinding_data.count)
				{
					pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);

					path_iterate(pf_data, &debug_path);
				}
			}
		}

		render_debug_obstacles(&debug_obstacles, debug_obstacle_path_radius);
		render_debug_path(&debug_path);
	}
}

void render_debug_path(obstacle_path const *path)
{
	if (path->step_count > 0)
	{
		byte goal_step_flags[MAXIMUM_OBSTACLE_AVOIDANCE_STEPS / CHAR_BITS];
		short step_index = path->goal_step_index;

		csmemset(goal_step_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(path->step_count) * sizeof(unsigned long));

		while (step_index != NONE)
		{
			step *step = path_get_step((obstacle_path *)path, step_index);

			BIT_VECTOR_SET_FLAG((unsigned long *)goal_step_flags, step_index, true);
			step_index = step->previous_step_index;
		}

		for (short step_index = 0; step_index < path->step_count; step_index++)
		{
			step *step = path_get_step((obstacle_path *)path, step_index);

			if (step->previous_step_index != NONE)
			{
				struct step *previous_step = path_get_step((obstacle_path *)path, step->previous_step_index);
				real zzz1 = 0.0f;
				real zzz2 = 0.0f;

				for (short c = 0; c < path->obstacles->disc_count; c++)
				{
					if (path->obstacles->discs[c].obstacle_index == step->obstacle_index)
					{
						zzz1 = path->obstacles->discs[c].z;
						break;
					}
				}

				for (short c = 0; c < path->obstacles->disc_count; c++)
				{
					if (path->obstacles->discs[c].obstacle_index == previous_step->obstacle_index)
					{
						zzz2 = path->obstacles->discs[c].z;
						break;
					}
				}

				real_point3d p0;
				real_point3d p1;
				p0.x = previous_step->point.x;
				p0.y = previous_step->point.y;
				p0.z = zzz2;
				p1.x = step->point.x;
				p1.y = step->point.y;
				p1.z = zzz1;

				real_argb_color const *color = BIT_VECTOR_TEST_FLAG((unsigned long *)goal_step_flags, step_index)
					? global_real_argb_white
					: (step->obstacle_direction_index ? global_real_argb_green : global_real_argb_red);

				OLD_render_debug_line(true, &p0, &p1, color);
				OLD_render_debug_string_at_point(&p1, csprintf(temporary, "%.4f", step->total_distance), color);
			}
		}
	}
}
