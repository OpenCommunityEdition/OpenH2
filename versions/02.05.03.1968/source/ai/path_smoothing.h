#ifndef __PATH_SMOOTHING_H__
#define __PATH_SMOOTHING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct path_collision_result;
struct path_state;
struct path_step;
struct pathfinding_data;
union real_point3d;

/* ---------- prototypes */

void path_smooth(path_state *state, short raw_step_count, path_step const *raw_steps, short *smoothed_step_count, path_step *smoothed_steps, bool *steps_finish_path);
long find_sector_index(real_point3d const *start_point, long start_sector_index, real_point3d const *end_point, path_collision_result *result);
long find_sector_index(pathfinding_data *pf_data, real_point3d const *start_point, long start_sector_index, real_point3d const *end_point, path_collision_result *result);

#endif // __PATH_SMOOTHING_H__
