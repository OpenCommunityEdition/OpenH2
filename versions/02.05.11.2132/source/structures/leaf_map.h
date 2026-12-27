#ifndef __LEAF_MAP_H__
#define __LEAF_MAP_H__
#pragma once

/* ---------- headers */

#include "math/real_math_types.h"
#include "physics/collision_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* leaf_map_input_data.flags */
enum
{
	_leaf_map_input_remove_sliver_connections_bit = 0,

	NUMBER_OF_LEAF_MAP_INPUT_FLAGS
};

/* A connection designator is the index of a connection and this flag if the connection is closed. */
enum
{
	k_leaf_connection_designator_closed_flag = FLAG(31),
	k_leaf_connection_designator_index_mask = MASK(31)
};

/* ---------- types */

struct leaf_map
{
	long unused;
	tag_block leaves;                             /* map_leaf */
	tag_block connections;                        /* leaf_connection */
};

struct map_leaf
{
	tag_block faces;                              /* map_leaf_face */
	tag_block connection_designators;             /* long */
};

struct map_leaf_face
{
	long plane_designator;
	tag_block vertices;                           /* real_point3d */
};

struct leaf_connection
{
	long plane_index;
	long leaf_indices[2];
	tag_block vertices;                           /* real_point3d */
	real area;
};

/* The bsp a leaf map is built from. */
struct leaf_map_input_data
{
	unsigned long flags;
	long bsp3d_node_count;
	large_bsp3d_node const *bsp3d_nodes;
	long bsp3d_plane_count;
	real_plane3d const *bsp3d_planes;
	long leaf_count;
	real_rectangle3d world_bounds;
};

/* leaf_map_find_path: a leaf that was reached, and from where */
struct visited_leaf_storage
{
	long leaf_index;
	short previous_entry_index;
	short path_depth;
	long connection_index;
};

/* ---------- prototypes */

void leaf_map_initialize(leaf_map *map);
bool leaf_map_new(leaf_map *map, leaf_map_input_data const *input, real epsilon);
void leaf_map_delete(leaf_map *map);
void leaf_map_update_indices(leaf_map *map, long node_count, long const *sorted_node_indices, long plane_count, long const *sorted_plane_indices, long leaf_count, long const *sorted_leaf_indices);
bool leaf_map_detect_sliver_connection(leaf_map const *map, real area, long vertex_count, real_point3d const *vertices);
void leaf_map_get_leaf_bounds(leaf_map const *map, long leaf_index, real_point3d *bounding_sphere_center, real *bounding_sphere_radius);
void leaf_map_close_connection(leaf_map *map, long connection_index);
long leaf_map_find_path(leaf_map const *map, long leaf0_index, long leaf1_index, long maximum_leaf_storage, visited_leaf_storage *leaf_storage, long maximum_path_length, long *path_leaf_indices, long *path_connection_indices, real_point3d *path_leaf_centroids, real_point3d *path_connection_centroids);
void render_debug_leaf(leaf_map const *map, long leaf_index, bool draw_outline, bool draw_faces, bool draw_connection_outlines, bool draw_connection_faces);
void render_debug_leaf_connection(leaf_map const *map, long connection_index, bool draw_outline, bool draw_faces);
void render_debug_leaf_path(leaf_map const *map, long leaf0_index, long leaf1_index);

#ifdef TAG_BUILD

/* ---------- globals */

extern tag_block_definition global_map_leaf_block;
extern tag_block_definition global_leaf_connection_block;

#endif

#endif // __LEAF_MAP_H__
