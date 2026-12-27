#ifndef __SECTOR_SURFACE_BSP_H__
#define __SECTOR_SURFACE_BSP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "memory/array.h"

/* ---------- forward declarations */

struct bsp2d_ref;
struct pathfinding_data;
struct sector_link;
struct small_collision_edge;

/* ---------- types */

/* an edge that splits a surface, while pathfinding data are generated */
struct bsp2d_node_constructor
{
	real_point2d points[2];
	long sector_indices[2];                        /* above and below the edge */
	long next_node_index;
};

/* ---------- prototypes */

bool sector_generate_bsp2ds(pathfinding_data *pf_data, long *vertex_indices, bool verbose);
void bsp2d_node_split_edge(sector_link *link, small_collision_edge *edge, bool reversed);
void bsp2d_node_split_environment_surface(real_point3d *point0, real_point3d *point1, long surface_index, long sector_index0, long sector_index1);
void bsp2d_node_split_surface(real_point3d *point0, real_point3d *point1, long surface_index, long sector_index0, long sector_index1, real_plane3d *plane, bsp2d_ref *ref);
long create_surface_bsp2d_node(long first_node_index);
bool plane_above(real_vector2d *normal, real distance, bsp2d_node_constructor *node);
bool plane_below(real_vector2d *normal, real distance, bsp2d_node_constructor *node);

/* ---------- globals */

extern dynamic_array bsp2d_node_array;
extern long *sector_valid_flags;

#endif // __SECTOR_SURFACE_BSP_H__
