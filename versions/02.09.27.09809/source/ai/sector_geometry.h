#ifndef __SECTOR_GEOMETRY_H__
#define __SECTOR_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct ai_point3d;
struct collision_result;
struct obstacles;
struct path_collision_result;
struct path_error_info;
struct pathfinding_data;
struct pathfinding_test_pill2d_result;
struct real_plane3d;
union real_point2d;
union real_point3d;
union real_vector2d;
union real_vector3d;

/* ---------- prototypes */

bool pathfinding_test_line_segment2d(pathfinding_data const *pf_data, real_point3d const *start, long start_sector_index, real_point3d const *end_point, long end_sector_index, path_error_info const *error_info, path_collision_result *result);
bool pathfinding_test_ray2d(pathfinding_data const *pf_data, real_point3d const *start, long start_sector_index, long end_sector_index, real_vector3d const *direction, real distance, path_error_info const *error_info, path_collision_result *result);
bool pathfinding_test_ray2d(pathfinding_data const *pf_data, real_point3d const *start, long start_sector_index, long end_sector_index, real_vector3d const *direction, real distance, path_collision_result *result);
bool pathfinding_test_pill2d(pathfinding_data const *pf_data, bool ignore_broken_surfaces, obstacles const *obstacles, short ignore_disc_index, real_point2d const *point, long sector_index, long end_sector_index, real_vector2d const *direction, real radius, real distance, bool ignore_structure, bool endpoint_is_goal, bool ignore_optional, pathfinding_test_pill2d_result *result);
bool pathfinding_test_pill2d(pathfinding_data const *pf_data, bool ignore_broken_surfaces, obstacles const *obstacles, short ignore_disc_index, real_point2d const *point, long sector_index, long end_sector_index, real_vector2d const *direction, real radius, real distance, bool ignore_structure, bool endpoint_is_goal, bool ignore_optional, path_error_info const *error_info, pathfinding_test_pill2d_result *result);
long sector_index_from_point(pathfinding_data const *pf_data, real_point3d const *point, ai_point3d *position_ref);
long sector_index_from_point(pathfinding_data const *pf_data, real_point3d const *point, real_vector3d const *normal, ai_point3d *position_ref, collision_result &result);
bool sector_index_from_point_and_sector(real_point3d const *start, long sector_index, real_point3d *end, long *sector_index_out);
bool vector_plane_intersection(real_point3d const *point, real_vector3d const *vector, real_plane3d const *plane, real *t);
void ai_render_sector_geometry_errors(void);
#ifdef TAG_BUILD
bool sector_test_ray(pathfinding_data const *pf_data, real_point3d const *start, long sector_index, real_vector3d const *direction, real distance, path_collision_result *result, long *next_sector_index_ref);
bool sector_test_ray(real_point3d const *start, long sector_index, real_vector3d const *direction, real distance, path_collision_result *result, long *next_sector_index_ref);
#endif

#endif // __SECTOR_GEOMETRY_H__
