#ifndef __PATH_H__
#define __PATH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/ai_hint_definitions.h"
#include "ai/firing_positions.h"
#include "cseries/cseries_errors.h"
#include "math/real_math_types.h"

/* ---------- constants */

#define PATH_H "..\\..\\source\\ai\\path.h"

enum
{
	PATH_NODE_LIST_SIZE = 0x400,
	PATH_HASH_TABLE_SIZE = 0x1000
};

enum
{
	MAXIMUM_RAW_PATH_STEPS = 64,
	MAXIMUM_SMOOTHED_PATH_STEPS = 4,
	MAXIMUM_DISC_COUNT = 128,
	MAXIMUM_OBSTACLE_AVOIDANCE_STEPS = 128
};

enum
{
	_path_traverse_result_none = 0,
	_path_traverse_result_initial_not_pathfindable,
	_path_traverse_result_never_close_enough,
	_path_traverse_result_exhausted_search,
	_path_traverse_result_overflowed_nodes,
	_path_traverse_result_success,
	NUMBER_OF_PATH_TRAVERSE_RESULTS
};

enum
{
	_path_build_result_none = 0,
	_path_build_result_no_destination,
	_path_build_result_cached_node_missing,
	_path_build_result_not_close_enough_to_destination,
	_path_build_result_obstacle_avoidance_failed,
	_path_build_result_success,
	NUMBER_OF_PATH_BUILD_RESULTS
};

enum
{
	_disc_optional_bit = 0,
	_disc_contains_goal_bit,
	NUMBER_OF_DISC_FLAGS
};

/* ---------- macros */

#ifndef DEBUG
#define path_get_node(state, node_index) (&(state)->node_list[node_index])
#endif

/* ---------- forward declarations */

struct path_debug_storage;
struct pathfinding_data;
struct structure_bsp;

/* ---------- types */

struct path_destination
{
	real_point3d point;
	long sector_index;
	real target_radius;
};

struct path_step
{
	long sector_index;
	long sector_link_index;
	real_point3d point;
};

struct path_result
{
	bool valid;
	path_destination endpoint;
	real_point3d start_point;
	bool steps_finish_path;
	char step_count;
	char step_index;
	path_step steps[MAXIMUM_SMOOTHED_PATH_STEPS];
};

struct path_input
{
	real pathfinding_radius;
	bool ignore_broken_surfaces;
	long ignore_source_object_index;
	long ignore_target_object_index;
	bool start_valid;
	real_point3d start_point;
	long start_sector_index;
	bool attractor_valid;
	real_point3d attractor_point;
	long attractor_object_index;
	real attractor_radius;
	real attractor_weight;
	bool search_bounded;
	real search_maximum_distance;
};

struct path_node
{
	short child_node_index;
	short parent_node_index;
	long parent_node_sector_index;
	long sector_index;
	long sector_link_index;
	real_point3d entry_point;
	real linear_distance_to_entry_point;
	real closest_approach_to_attractor;
	real path_distance_from_origin;
	real cumulative_cost;
	real total_cost_estimate;
	short quantized_cost_estimate;
	short depth;
	short heap_location;
	short debug_render_traverse_index;
#ifdef DEBUG
	real closest_distance;
	real_point3d closest_point;
#endif
};

struct path_heap_element
{
	short node_index;
	short quantized_cost_estimate;
};

struct path_state
{
	path_input input;
	path_debug_storage *debug;
	bool destination_valid;
	path_destination destination;
	pathfinding_data const *pf_data;
	short closest_node_index;
	real closest_distance;
	real closest_cost_estimate;
	real_point3d closest_point;
	short node_count;
	path_node node_list[PATH_NODE_LIST_SIZE];
	short heap_count;
	path_heap_element heap[PATH_NODE_LIST_SIZE + 1];
	short hash_table[PATH_HASH_TABLE_SIZE];
};

struct disc
{
	short flags;
	short obstacle_index;
	long object_index;
	real_point2d center;
	real radius;
	real z;
};

struct obstacles
{
	short obstacle_count;
	short disc_count;
	short disc_optional_count;
	disc discs[MAXIMUM_DISC_COUNT];
};

struct obstacles_test_pill_result
{
	real distance;
	short disc_index;
	short obstacle_index;
};

struct step
{
	real_point2d point;
	long sector_index;
	real_vector2d direction;
	real distance;
	short obstacle_index;
	bool obstacle_direction_index;
	short obstructed_goal_step_indices[2];
	real total_distance;
	short previous_step_index;
};

struct obstacle_path
{
	real radius;
	bool ignore_broken_surfaces;
	obstacles const *obstacles;
	structure_bsp const *structure;
	real_point2d goal;
	long goal_sector_index;
	short goal_obstacle_index;
	short goal_step_index;
	short best_goal_blocked_step_index;
	real best_goal_blocked_distance;
	bool goal_found_exactly;
	bool finishing;
	bool ignore_optional;
	short step_count;
	step steps[MAXIMUM_OBSTACLE_AVOIDANCE_STEPS];
	short heap_count;
	short heap[MAXIMUM_OBSTACLE_AVOIDANCE_STEPS];
};

struct path_debug_storage
{
	long actor_index;
	long path_time;
	long last_render_id;
	bool valid;
	bool failure;
	short structure_bsp_index;
	short path_traverse_result;
	short path_build_result;
	path_state path_state;
	path_result result;
	short raw_step_count;
	path_step raw_steps[MAXIMUM_RAW_PATH_STEPS];
	short smoothed_step_count;
	path_step smoothed_steps[MAXIMUM_SMOOTHED_PATH_STEPS];
	short avoided_step_count;
	path_step avoided_steps[MAXIMUM_SMOOTHED_PATH_STEPS];
	bool debug_use_stored_obstacles;
	short stored_obstacle_step_count;
	obstacles path_obstacles[MAXIMUM_SMOOTHED_PATH_STEPS];
	obstacle_path path_obstacle_paths[MAXIMUM_SMOOTHED_PATH_STEPS];
};

/* ---------- prototypes */

void path_input_new(path_input *input, real pathfinding_radius, bool ignore_broken_surfaces, long source_object_index);
void path_input_set_attractor(path_input *input, real_point3d const *attractor_point, real radius, long object_index, real weight);
void path_input_set_search_bounds(path_input *input, real maximum_distance);
void path_input_set_start(path_input *input, real_point3d const *start_point, long start_sector_index);
bool path_state_estimated_distance(path_state *state, real_point3d const *end_point, long end_sector_index, real *distance_reference, real *closest_approach_to_attractor_reference, real_vector3d *estimated_direction_reference);
bool path_state_find(path_state *state);
void path_state_new(path_input const *input, path_state *state, path_debug_storage *debug);
void path_input_set_target_object(path_input *input, long target_object_index);
bool path_state_build_path(long actor_index, path_state *state, path_result *path);
bool path_3d_available(structure_bsp *structure_bsp, real_point3d const *start_point, real avoidance_distance, real_point3d const *end_point, bool *finishing_path_reference, real_point3d *path_endpoint);
bool path_3d_build_path(structure_bsp *structure_bsp, real_point3d const *start_point, real avoidance_distance, real_point3d const *end_point, path_result *path);
void path_state_destination(path_state *state, real_point3d const *destination_point, long destination_sector_index, real destination_accept_radius);
void paths_initialize(void);
void paths_dispose(void);
void paths_initialize_for_new_map(void);
void paths_dispose_from_old_map(void);
bool path_state_approach_point(path_state *state, real_point3d const *end_point, long end_sector_index, bool *straight_line_reference, real_point3d *approach_point_reference);
short path_node_from_hash_table(path_state *state, long sector_index);
void closest_point_to_attractor(real_point3d const *p0, real_point3d const *p1, real_point3d const *attractor_point, real_point3d *result);
real path_attractor_weight(path_state const *state, real_point3d const *p0, real_point3d const *p1, real *distance_reference);

#ifdef DEBUG
path_node *path_get_node(path_state *state, short node_index);
#endif

/* ---------- public code */

inline disc const *obstacles_get_disc(obstacles const *obstacles, short disc_index)
{
	match_assert(PATH_H, 432, disc_index>=0 && disc_index<obstacles->disc_count && obstacles->disc_count<=MAXIMUM_DISC_COUNT);

	return &obstacles->discs[disc_index];
}

inline short obstacle_from_disc(obstacles const *obstacles, short disc_index)
{
	return disc_index != NONE ? obstacles_get_disc(obstacles, disc_index)->obstacle_index : NONE;
}

#endif // __PATH_H__
