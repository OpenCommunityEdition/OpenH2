#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_constants.h"
#include "ai/ai_reference_frame.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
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
#include "render/render_debug.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\path_obstacle_avoidance.cpp"

/* ---------- prototypes */

bool path_find(pathfinding_data const *pf_data, path_state const *state, obstacle_path *path, bool ignore_broken_surfaces, struct obstacles const *obstacles, real radius, real_point2d const *start, long start_sector_index, real_point2d const *goal, long goal_sector_index, bool final_step, bool ignore_optional);
void path_new(obstacle_path *path, struct obstacles const *obstacles, structure_bsp const *structure, bool ignore_broken_surfaces, real radius, real_point2d const *start, long start_sector_index, real_point2d const *goal, long goal_sector_index, bool ignore_optional);
static bool path_iterate(pathfinding_data const *pf_data, obstacle_path *path, bool final_step);
static short path_add_steps(pathfinding_data const *pf_data, obstacle_path *path, short step_index, short seed_disc_index);
static short path_add_step(obstacle_path *path, real_point2d const *point, long sector_index, short obstacle_index, bool obstacle_direction_index, short disc_index, real previous_distance, short previous_step_index);
static void step_failed(obstacle_path *path, short step_index, short blocking_obstacle_index);
bool heap_insert(obstacle_path *path, short step_index);
static short heap_remove(obstacle_path *path);
static void heap_up(obstacle_path *path, short heap_index);
void heap_down(obstacle_path *path, short heap_index);
#ifdef DEBUG
bool heap_verify(obstacle_path *path, char const *string);
static void error_heap(e_error_priority priority, obstacle_path *path);
#else
#define heap_verify(path, string) ((void)0)
#endif
inline real heap_cost(obstacle_path *path, short heap_index);
inline short heap_parent_index(short heap_index);
inline short heap_left_index(short heap_index);
inline short heap_right_index(short heap_index);
inline short path_get_step_index(obstacle_path *path, short heap_index);
inline step *path_get_step(obstacle_path *path, short step_index);

/* ---------- globals */

real debug_obstacle_path_radius = 0.0f;
bool debug_ignore_broken_surfaces = false;
bool debug_obstacle_path_finishing = false;
long debug_obstacle_path_goal_sector_index = 0;
real_point3d debug_obstacle_path_goal_point = { 0.0f, 0.0f, 0.0f };
long debug_obstacle_path_start_sector_index = 0;
real_point3d debug_obstacle_path_start_point = { 0.0f, 0.0f, 0.0f };
bool debug_obstacle_path_on_failure = false;
bool debug_obstacle_path = false;
static obstacles debug_obstacles;
static obstacle_path debug_obstacle_path_data;

static profile_section ai_path_obstacle_avoidance_section = { "ai_path_obstacle_avoidance", NONE, true };
static profile_section ai_path_obstacle_avoidance_add_step_section = { "ai_path_obstacle_avoidance_add_step", NONE, true };
static profile_section ai_path_obstacle_avoidance_iterate_section = { "ai_path_obstacle_avoidance_iterate", NONE, true };

/* ---------- code */

bool path_avoid_obstacles(
	long actor_index,
	path_state *state,
	short input_step_count,
	path_step const *input_steps,
	bool allow_high_threshold_hints,
	short *avoided_step_count,
	path_step *avoided_steps,
	bool *steps_finish_path,
	long *ignorable_obstacle_ref,
	short *ignorable_obstacle_type_ref,
	bool *obstacle_on_goal);

void render_debug_obstacle_path(void)
{
	if (debug_obstacle_path)
	{
		if (!console_is_active())
		{
			if (input_key_frames_down(_key_r) > 0)
			{
				debug_obstacle_path_on_failure = true;
				debug_obstacle_path = false;
			}
			if (input_key_frames_down(_key_g) > 0)
			{
				debug_obstacle_path_on_failure = false;
				debug_obstacle_path = false;
			}
			if (input_key_frames_down(_key_n) > 0)
			{
				path_new(
					&debug_obstacle_path_data,
					&debug_obstacles,
					global_structure_bsp_get(),
					debug_ignore_broken_surfaces,
					debug_obstacle_path_radius,
					(real_point2d const *)&debug_obstacle_path_start_point,
					debug_obstacle_path_start_sector_index,
					(real_point2d const *)&debug_obstacle_path_goal_point,
					debug_obstacle_path_goal_sector_index,
					false);
			}
			if (input_key_frames_down(_key_i) > 0)
			{
				pathfinding_data *pf_data = global_pathfinding_data_get();
				if (pf_data != NULL)
				{
					path_iterate(pf_data, &debug_obstacle_path_data, false);
				}
			}
		}

		render_debug_obstacles(&debug_obstacles, debug_obstacle_path_radius);
		render_debug_path(&debug_obstacle_path_data);
	}
}

inline step *path_get_step(obstacle_path *path, short step_index)
{
	match_assert(THIS_FILE, 43, step_index>=0 && step_index<path->step_count && path->step_count<=MAXIMUM_OBSTACLE_AVOIDANCE_STEPS);

	return &path->steps[step_index];
}

inline short path_get_step_index(obstacle_path *path, short heap_index)
{
	match_assert(THIS_FILE, 52, heap_index>=0 && heap_index<path->heap_count && path->heap_count<=MAXIMUM_OBSTACLE_AVOIDANCE_STEPS);

	return path->heap[heap_index];
}

inline short heap_parent_index(short heap_index)
{
	match_assert(THIS_FILE, 60, heap_index>0);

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
	struct step *step = path_get_step(path, path_get_step_index(path, heap_index));
	return step->total_distance;
}

#ifdef DEBUG
static void error_heap(e_error_priority priority, obstacle_path *path)
{
	for (short heap_index = 0; heap_index < path->heap_count; heap_index++)
	{
		real cost = heap_cost(path, heap_index);
		error(priority, "%3d. %.12g (%x)", heap_index, cost, *(unsigned long *)&cost);
	}
}

bool heap_verify(obstacle_path *path, char const *string)
{
	for (short heap_index = 1; heap_index < path->heap_count; heap_index++)
	{
		if (heap_cost(path, heap_parent_index(heap_index)) > heap_cost(path, heap_index))
		{
			error(_error_silent, "heap_verify failed (%s)", string);
			error(_error_silent, "please give this debug.txt to chucky");
			error_heap(_error_delayed, path);
			return false;
		}
	}

	return true;
}
#endif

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

void heap_down(obstacle_path *path, short heap_index)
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

bool heap_insert(obstacle_path *path, short step_index)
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

bool path_find(
	pathfinding_data const *pf_data,
	path_state const *state,
	obstacle_path *path,
	bool ignore_broken_surfaces,
	struct obstacles const *obstacles,
	real radius,
	real_point2d const *start,
	long start_sector_index,
	real_point2d const *goal,
	long goal_sector_index,
	bool final_step,
	bool ignore_optional)
{
	path_new(
		path,
		obstacles,
		global_structure_bsp_get(),
		ignore_broken_surfaces,
		radius,
		start,
		start_sector_index,
		goal,
		goal_sector_index,
		ignore_optional);

	while (path_iterate(pf_data, path, final_step))
	{
	}

#ifdef DEBUG
	if (path->step_count > 100)
	{
		error(_error_silent, "AI WARNING: Obstacle avoidance ran for %i steps", path->step_count);
	}
#endif

	if (path->goal_step_index != NONE)
	{
		path->goal_found_exactly = true;
	}
	else if (path->best_goal_blocked_step_index != NONE)
	{
		if (final_step)
		{
			step *parent_step = path_get_step(path, path->best_goal_blocked_step_index);
			bool accept = false;

			if (state->destination.target_radius > 0.0f && parent_step->distance < state->destination.target_radius)
			{
				accept = true;
			}

			if (!accept)
			{
				struct disc const *disc = obstacles_get_disc(obstacles, parent_step->disc_index);
				real penetration = disc->radius - distance2d(&disc->center, goal);
				if (parent_step->distance < disc->radius && penetration < 0.5f * disc->radius)
				{
					accept = true;
				}
			}

			if (accept)
			{
				real_point2d point;
				point_from_line2d(&parent_step->point, &parent_step->direction, parent_step->distance, &point);
				path->goal_step_index = path_add_step(path, &point, path->goal_sector_index, NONE, false, NONE, parent_step->distance, path->best_goal_blocked_step_index);
			}
		}
		else
		{
			path->goal_step_index = path->best_goal_blocked_step_index;
		}
	}

	return path->goal_step_index != NONE;
}

void path_new(
	obstacle_path *path,
	struct obstacles const *obstacles,
	structure_bsp const *structure,
	bool ignore_broken_surfaces,
	real radius,
	real_point2d const *start,
	long start_sector_index,
	real_point2d const *goal,
	long goal_sector_index,
	bool ignore_optional)
{
	match_assert_valid_real(THIS_FILE, 455, radius);
	match_assert_valid_real_point2d(THIS_FILE, 456, start);
	match_assert_valid_real_point2d(THIS_FILE, 457, goal);

	path->radius = radius;
	path->obstacles = obstacles;
	path->structure = structure;
	path->ignore_broken_surfaces = ignore_broken_surfaces;
	path->goal_found_exactly = false;
	path->goal = *goal;
	path->goal_sector_index = goal_sector_index;
	path->goal_obstacle_index = obstacle_from_disc(obstacles, obstacles_test_circle(obstacles, NONE, goal, radius));
	path->goal_step_index = NONE;
	path->best_goal_blocked_distance = k_real_max;
	path->best_goal_blocked_step_index = NONE;
	path->ignore_optional = ignore_optional;
	path->step_count = 0;
	path->heap_count = 0;
	path->blocking_obstacle_index = NONE;

	path_add_step(path, start, start_sector_index, NONE, false, NONE, 0.0f, NONE);

	for (short c = 0; c < obstacles->disc_count; c++)
	{
		struct disc *disc = (struct disc *)&obstacles->discs[c];
		real distance = distance2d(goal, &disc->center);
		real avoidance_radius = disc->radius + radius;
		if (distance < avoidance_radius)
		{
			SET_BIT(disc->flags, _disc_contains_goal_bit, true);
		}
	}
}

static short path_add_step(
	obstacle_path *path,
	real_point2d const *point,
	long sector_index,
	short obstacle_index,
	bool obstacle_direction_index,
	short disc_index,
	real previous_distance,
	short previous_step_index)
{
	short step_index = NONE;
	profile_enter(ai_path_obstacle_avoidance_add_step_section);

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
					short other_direction_furthest_step_index = ancestor_step->obstructed_goal_step_indices[obstacle_direction_index ? 0 : 1];
					if (other_direction_furthest_step_index != NONE)
					{
						step *other_direction_furthest_step = path_get_step(path, other_direction_furthest_step_index);
						step *immediately_previous_step = path_get_step(path, previous_step_index);
						if (dot_product2d(&other_direction_furthest_step->direction, &desired_direction) > 0.0f)
						{
							if (cross_product2d(&other_direction_furthest_step->direction, &desired_direction) * cross_product2d(&other_direction_furthest_step->direction, &immediately_previous_step->direction) < 0.0f)
							{
								allow_step = false;
							}
						}
					}
					if (allow_step && (ancestor_step->obstructed_goal_step_indices[obstacle_direction_index] == previous_step_index || ancestor_step->obstructed_goal_step_indices[obstacle_direction_index] == NONE))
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
			struct step *step = path_get_step(path, step_index);
			step->point = *point;
			step->sector_index = sector_index;
			step->direction = desired_direction;
			step->distance = this_distance;
			step->obstacle_index = obstacle_index;
			step->obstacle_direction_index = obstacle_direction_index;
			step->disc_index = disc_index;
			step->total_distance = previous_distance + step->distance;
			step->previous_step_index = previous_step_index;
			step->child_count = 0;
			step->children_failed_count = 0;
			step->blocking_obstacle_index = NONE;
			step->failed = false;
			csmemset(step->obstructed_goal_step_indices, NONE, sizeof(step->obstructed_goal_step_indices));

			if (blocked_by_goal && step->distance < path->best_goal_blocked_distance)
			{
				path->best_goal_blocked_distance = step->distance;
				path->best_goal_blocked_step_index = step_index;
			}

			if (!heap_insert(path, step_index))
			{
				match_vassert(THIS_FILE, 434, false, "halt()");
			}
		}
	}

	profile_exit(ai_path_obstacle_avoidance_add_step_section);
	return step_index;
}

static bool path_iterate(pathfinding_data const *pf_data, obstacle_path *path, bool final_step)
{
	profile_enter(ai_path_obstacle_avoidance_iterate_section);

	short step_index = heap_remove(path);
	if (step_index != NONE)
	{
		struct step *step = path_get_step(path, step_index);
		bool first_step = step->previous_step_index == NONE;
		short added_step_count = 0;
		pathfinding_test_pill2d_result path_result;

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

		if (path_result.link_index == UNSIGNED_SHORT_MAX)
		{
			if (path_result.disc_index == NONE)
			{
				if (path_result.sector_index == path->goal_sector_index || step->distance < 0.2f)
				{
					real_point2d point;
					point_from_line2d(&step->point, &step->direction, path_result.distance, &point);
					path->goal_step_index = path_add_step(
						path,
						&point,
						path->goal_sector_index,
						NONE,
						false,
						NONE,
						(step->total_distance - step->distance) + path_result.distance,
						step_index);
					added_step_count = 1;
				}
			}
			else
			{
				struct disc const *disc = obstacles_get_disc(path->obstacles, path_result.disc_index);
				bool found_goal = false;

				if (final_step && path_result.obstacle_index == path->goal_obstacle_index)
				{
					real penetration = disc->radius - distance2d(&disc->center, &path->goal);
					real_vector2d offset;
					scale_vector2d(&step->direction, path_result.distance, &offset);
					real_point2d point = step->point;
					point.x += offset.i;
					point.y += offset.j;
					real distance_sq = distance_squared2d(&path->goal, &point);
					if (distance_sq < SQR(disc->radius) && penetration < 0.5f * disc->radius)
					{
						path->goal_step_index = path_add_step(
							path,
							&point,
							path->goal_sector_index,
							NONE,
							false,
							NONE,
							step->total_distance,
							step_index);
						added_step_count = 1;
						found_goal = true;
					}
				}

				if (!found_goal)
				{
					if (path_result.obstacle_index == path->goal_obstacle_index &&
						step->distance < path->best_goal_blocked_distance &&
						step->obstacle_index == path_result.obstacle_index)
					{
						path->best_goal_blocked_distance = step->distance;
						path->best_goal_blocked_step_index = step_index;
					}

					added_step_count = path_add_steps(pf_data, path, step_index, path_result.disc_index);
				}
			}
		}
		else if (step->disc_index != NONE)
		{
			added_step_count = path_add_steps(pf_data, path, step_index, step->disc_index);
			path_result.disc_index = step->disc_index;
		}
		else if (AI_DEBUG_ENABLED(naimad_spew))
		{
			error(_error_silent, "AI WARNING: Obstacle avoidance failed on the first step of an input segment");
		}

		step->child_count = added_step_count;
		if (added_step_count == 0)
		{
			short obstacle_index = NONE;
			if (path_result.disc_index != NONE)
			{
				obstacle_index = obstacle_from_disc(path->obstacles, path_result.disc_index);
			}
			step_failed(path, step_index, obstacle_index);
		}
	}

	profile_exit(ai_path_obstacle_avoidance_iterate_section);
	return path->goal_step_index == NONE && path->heap_count > 0;
}

static short path_add_steps(pathfinding_data const *pf_data, obstacle_path *path, short step_index, short seed_disc_index)
{
	struct step *step;
	short added_step_count = 0;
	short stack_top = 0;
	step = path_get_step(path, step_index);
	c_static_flags<MAXIMUM_DISC_COUNT> visited_disc_flags;
	short stack[MAXIMUM_DISC_COUNT];

	match_assert(THIS_FILE, 516, path->obstacles->disc_count>=0 && path->obstacles->disc_count<=MAXIMUM_DISC_COUNT);
	visited_disc_flags.clear_range(path->obstacles->disc_count);

	match_assert(THIS_FILE, 519, seed_disc_index>=0 && seed_disc_index<path->obstacles->disc_count);
	visited_disc_flags.set(seed_disc_index, true);

	match_assert(THIS_FILE, 522, stack_top<MAXIMUM_DISC_COUNT);
	stack[stack_top++] = seed_disc_index;

	while (stack_top > 0)
	{
		short disc_index = stack[--stack_top];
		short obstacle_index = obstacle_from_disc(path->obstacles, disc_index);
		struct disc const *disc;
		real_vector2d direction[2];
		real tangent_distance;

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
			bool obstructed = pathfinding_test_pill2d(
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
				match_assert(THIS_FILE, 562, result.disc_index>=0 && result.disc_index<path->obstacles->disc_count);
				if (!visited_disc_flags.test(result.disc_index))
				{
					visited_disc_flags.set(result.disc_index, true);
					match_assert(THIS_FILE, 567, stack_top<MAXIMUM_DISC_COUNT);
					stack[stack_top++] = result.disc_index;
				}
			}
			else if (obstructed)
			{
				// A hit on the structure has no obstacle disc to visit.
			}

			if (result.distance > tangent_distance && result.obstacle_index != obstacle_index)
			{
				short new_step_index = NONE;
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
				new_step_index = path_add_step(
					path,
					(real_point2d const *)&structure_result.point,
					structure_result.sector_index,
					obstacle_index,
					direction_index > 0,
					seed_disc_index,
					step->total_distance - step->distance + distance,
					step_index);

				if (new_step_index != NONE)
				{
					added_step_count++;
				}
			}
		}
	}

	return added_step_count;
}

static void step_failed(obstacle_path *path, short step_index, short blocking_obstacle_index)
{
	while (step_index != NONE)
	{
		struct step *step = path_get_step(path, step_index);
		step->failed = true;
		step_index = NONE;

		if (step->blocking_obstacle_index == NONE && blocking_obstacle_index != NONE)
		{
			step->blocking_obstacle_index = blocking_obstacle_index;
		}

		if (step->previous_step_index != NONE)
		{
			struct step *parent_step = path_get_step(path, step->previous_step_index);
			parent_step->children_failed_count++;
			if (parent_step->children_failed_count >= parent_step->child_count)
			{
				step_index = step->previous_step_index;
			}
		}
		else
		{
			path->blocking_obstacle_index = step->blocking_obstacle_index;
		}
	}
}

void render_debug_path(obstacle_path const *path)
{
	if (path->step_count > 0)
	{
		c_static_flags<MAXIMUM_OBSTACLE_AVOIDANCE_STEPS> goal_step_flags;
		short step_index = path->goal_step_index;

		goal_step_flags.clear_range(path->step_count);
		while (step_index != NONE)
		{
			struct step *step = path_get_step((obstacle_path *)path, step_index);
			goal_step_flags.set(step_index, true);
			step_index = step->previous_step_index;
		}

		for (short step_index = 0; step_index < path->step_count; step_index++)
		{
			struct step *step = path_get_step((obstacle_path *)path, step_index);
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

				real_argb_color const *color = goal_step_flags.test(step_index)
					? global_real_argb_white
					: (step->obstacle_direction_index ? global_real_argb_green : global_real_argb_red);

				render_debug_line(true, &p0, &p1, color);
#ifdef DEBUG
				render_debug_string_at_point(&p1, csnzprintf(temporary, sizeof(temporary), "%.4f", step->total_distance), color);
#endif
			}
		}
	}
}
