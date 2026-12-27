#ifndef __SECTOR_GEOMETRY_H__
#define __SECTOR_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct collision_bsp;
struct obstacles;
struct path_collision_result;
struct pathfinding_data;
struct pathfinding_test_line2d_result;
struct pathfinding_test_pill2d_result;
struct real_plane3d;
union real_point2d;
union real_point3d;
union real_vector2d;
union real_vector3d;

/* ---------- prototypes */

bool pathfinding_test_line2d(pathfinding_data const *pf_data, long sector_index, real_point2d const *point, real_vector2d const *direction, pathfinding_test_line2d_result *result);
bool pathfinding_test_ray2d_helper(pathfinding_data const *pf_data, long current_sector_index, long link_index, real_point3d const *start_point, real_vector2d const *direction, real_plane3d const *decision_plane, long *next_sector_index, bool rev, real cw_distance, real ccw_distance, real_point3d *pright, real_point3d *pleft, path_collision_result *result);
bool pathfinding_test_line_segment2d(pathfinding_data const *pf_data, real_point3d const *start, long start_sector_index, real_point3d const *end_point, long end_sector_index, path_collision_result *result);
bool pathfinding_test_ray2d(pathfinding_data const *pf_data, real_point3d const *start, long start_sector_index, long end_sector_index, real_vector3d const *direction, real distance, path_collision_result *result);
bool pathfinding_test_pill2d(pathfinding_data const *pf_data, bool ignore_broken_surfaces, obstacles const *obstacles, short ignore_disc_index, real_point2d const *point, long sector_index, long end_sector_index, real_vector2d const *direction, real radius, real distance, bool ignore_structure, bool endpoint_is_goal, bool ignore_optional, pathfinding_test_pill2d_result *result);
long sector_index_from_point(pathfinding_data const *pf_data, collision_bsp const *bsp, real_point3d *point);
void ai_render_sector_geometry_errors(void);

/* ---------- globals */

extern bool new_test_ray_2d_failure_valid;
extern bool test_ray_2d_failure_valid;
extern real_point3d test_ray_2d_failure_start_point;
extern real_vector3d test_ray_2d_failure_direction;
extern long test_ray_2d_failure_start_sector;
extern real test_ray_2d_failure_distance;
extern real test_ray_2d_failure_error_distance;

#endif // __SECTOR_GEOMETRY_H__
