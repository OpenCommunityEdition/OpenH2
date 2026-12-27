#ifndef __SECTOR_ENVIRONMENT_OBJECTS_H__
#define __SECTOR_ENVIRONMENT_OBJECTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "scenario/scenario.h"

/* ---------- forward declarations */

struct pathfinding_data;

/* ---------- prototypes */

bool console_intersect_sectors(long sector_index0, long sector_index1);
#ifdef TAG_BUILD
bool generate_sectors_from_environment_objects(scenario *scenario, short structure_bsp_index);
bool generate_intersection_links(scenario *scenario, short structure_bsp_index);
void mark_interior_sectors(void);
void environment_objects_fix_sector_indices(pathfinding_data *pf_data, long *sector_indices);
void test_link(pathfinding_data *pf_data, long link_index);
long first_sector_index(pathfinding_data const *pf_data, short object_ref_index);
long last_sector_index(pathfinding_data const *pf_data, short object_ref_index);
bool quick_sphere_sector_intersection(real_point3d *center, real radius, long sector_index);
bool sectors_generate_intersection(pathfinding_data *pf_data, short object_ref_index, long sector1_index, real_vector3d *normal1, long sector2_index, real_vector3d *normal2);
bool break_intersection_links(pathfinding_data *pf_data, long sector_index, real_vector3d *normal, long first_link_index, short link_count, real_point3d *intersection_point1, real_point3d *intersection_point2, bool point1_bounded, bool point2_bounded, long other_sector_index, bool other_sector_incident);
void generate_pathfinding_hints(pathfinding_data *pf_data);
bool test_collinearity(real_point3d const *point0, real_point3d const *point1, real_point3d const *point2);
bool create_sector_cap(long sector_index, long link_index, real_point3d *point, long *new_vertex_index, long *new_link_index);
bool split_sector2(long sector_index, real_vector3d const *normal, real_plane3d const *cutting_plane, long *new_link_index, bool point1_bounded, bool point2_bounded, real_point3d *intersection_point1, real_point3d *intersection_point2);
#endif

#endif // __SECTOR_ENVIRONMENT_OBJECTS_H__
