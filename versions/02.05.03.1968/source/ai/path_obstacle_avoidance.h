#ifndef __PATH_OBSTACLE_AVOIDANCE_H__
#define __PATH_OBSTACLE_AVOIDANCE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- forward declarations */

struct path_state;
struct path_step;
struct obstacle_path;
struct step;

/* ---------- prototypes */

void render_debug_obstacle_path(void);
bool path_avoid_obstacles(long actor_index, path_state *state, short input_step_count, path_step const *input_steps, short *avoided_step_count, path_step *avoided_steps, bool *steps_finish_path);
void render_debug_path(obstacle_path const *path);
step *path_get_step(obstacle_path *path, short step_index);
short path_get_step_index(obstacle_path *path, short heap_index);
short heap_parent_index(short heap_index);
short heap_left_index(short heap_index);
short heap_right_index(short heap_index);
real heap_cost(obstacle_path *path, short heap_index);

/* ---------- globals */

extern bool debug_obstacle_path;
extern long debug_obstacle_path_goal_sector_index;
extern bool debug_obstacle_path_on_failure;
extern long debug_obstacle_path_start_sector_index;
extern real_point3d debug_obstacle_path_goal_point;
extern real_point3d debug_obstacle_path_start_point;

#endif // __PATH_OBSTACLE_AVOIDANCE_H__
