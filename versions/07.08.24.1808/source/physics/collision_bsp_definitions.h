#ifndef __COLLISION_BSP_DEFINITIONS_H__
#define __COLLISION_BSP_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_VERTICES_PER_COLLISION_SURFACE = 8,
	MAXIMUM_EDGES_PER_COLLISION_SURFACE = 8
};

/* collision_leaf.flags */
enum
{
	_collision_leaf_contains_two_sided_bit = 0,

	NUMBER_OF_COLLISION_LEAF_FLAGS
};

/* collision_surface.flags */
enum
{
	_collision_surface_two_sided_bit = 0,
	_collision_surface_invisible_bit,
	_collision_surface_climbable_bit,
	_collision_surface_breakable_bit,
	_collision_surface_invalid_bit,
	_collision_surface_conveyor_bit,

	NUMBER_OF_COLLISION_SURFACE_FLAGS
};

/* ---------- types */

struct bsp3d
{
	tag_block nodes;
	tag_block planes;
};

/* The children are 24 bits wide. The highest bit marks a leaf, and NONE is outside of the bsp. */
struct bsp3d_node
{
	struct extract_24_from_32
	{
		long padding : 8;
		long data : 24;
	};

	__int64 plane_index : 16;
	__int64 below_child_index : 24;
	__int64 above_child_index : 24;

	long get_child_index(bool above) const
	{
		return ((extract_24_from_32 const *)(above ? (byte const *)this + 4 : (byte const *)this + 1))->data;
	}
};

#ifdef TAG_BUILD
struct small_bsp3d_node
{
	short plane_index;
	short pad;
	short child_indices[2];
};

struct large_bsp3d_node
{
	long plane_index;
	long child_indices[2];
};
#endif

struct bsp2d
{
	tag_block nodes;
};

struct bsp2d_node
{
	real_plane2d plane;
	short child_indices[2];
};

#ifdef TAG_BUILD
struct large_bsp2d_node
{
	real_plane2d plane;
	long child_indices[2];
};
#endif

struct collision_bsp
{
	struct bsp3d bsp3d;
	tag_block leaves;
	tag_block bsp2d_references;
	struct bsp2d bsp2d;
	tag_block surfaces;
	tag_block edges;
	tag_block vertices;
};

struct collision_leaf
{
	byte flags;
	byte bsp2d_reference_count;
	word first_bsp2d_reference_index;
};

#ifdef TAG_BUILD
struct large_collision_leaf
{
	word flags;
	word bsp2d_reference_count;
	long first_bsp2d_reference_index;
};
#endif

struct bsp2d_reference
{
	short plane_designator;
	short root_index;
};

#ifdef TAG_BUILD
struct large_bsp2d_reference
{
	long plane_designator;
	long root_index;
};
#endif

struct collision_surface
{
	short plane_designator;
	word first_edge_index;
	byte flags;
	byte breakable_surface_index;
	short material_index;
};

#ifdef TAG_BUILD
struct large_collision_surface
{
	long plane_designator;
	long first_edge_index;
	byte flags;
	byte breakable_surface_index;
	short material_index;
};
#endif

struct collision_edge
{
	word vertex_indices[2];
	word edge_indices[2];
	short surface_indices[2];
};

#ifdef TAG_BUILD
struct large_collision_edge
{
	long vertex_indices[2];
	long edge_indices[2];
	long surface_indices[2];
};
#endif

struct collision_vertex
{
	real_point3d point;
	word first_edge_index;
	short sink;
};

#ifdef TAG_BUILD
struct large_collision_vertex
{
	real_point3d point;
	long first_edge_index;
};
#endif

/* ---------- macros */

#define collision_bsp_get_surface(bsp, surface_index) TAG_BLOCK_GET_ELEMENT(&(bsp)->surfaces, surface_index, collision_surface)

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition global_collision_bsp_block;
extern tag_struct_definition global_collision_bsp_struct;
#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
bool shrinkable_bsp3d(long node_count, long plane_count, long leaf_count);
bool shrinkable_bsp2d(long reference_count, long node_count, bool node_offsets);
bool shrinkable_geometry(long surface_count, long edge_count, long vertex_count);
bool shrink_bsp3d_nodes(long count, bsp3d_node *nodes, large_bsp3d_node const *large_nodes);
bool shrink_collision_leaves(long count, collision_leaf *leaves, large_collision_leaf const *large_leaves);
bool shrink_bsp2d_references(long count, bsp2d_reference *references, large_bsp2d_reference const *large_references);
bool shrink_bsp2d_nodes_absolute(long count, bsp2d_node *nodes, large_bsp2d_node const *large_nodes);
bool shrink_bsp2d_nodes_node_offset(long count, bsp2d_node *nodes, large_bsp2d_node const *large_nodes);
bool shrink_collision_surfaces(long count, collision_surface *surfaces, large_collision_surface const *large_surfaces);
bool shrink_collision_edges(long count, collision_edge *edges, large_collision_edge const *large_edges);
bool shrink_collision_vertices(long count, collision_vertex *vertices, large_collision_vertex const *large_vertices);
long collision_bsp_count_bad_surfaces(collision_bsp const *bsp);
#endif

#endif // __COLLISION_BSP_DEFINITIONS_H__
