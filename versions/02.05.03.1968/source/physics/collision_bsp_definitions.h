#ifndef __COLLISION_BSP_DEFINITIONS_H__
#define __COLLISION_BSP_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_BSP2D_REFERENCES_PER_COLLISION_BSP = 131072,
	MAXIMUM_SURFACES_PER_COLLISION_BSP = 131072,
	MAXIMUM_EDGES_PER_COLLISION_BSP = 262144,
	MAXIMUM_VERTICES_PER_COLLISION_BSP = 131072,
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

/* The highest bit of a child marks a leaf, and NONE is outside of the bsp. */
struct small_bsp3d_node
{
	short plane_index;
	word pad;
	short child_indices[2];
};

struct large_bsp3d_node
{
	long plane_index;
	long child_indices[2];
};

struct bsp2d
{
	tag_block nodes;
};

struct small_bsp2d_node
{
	real_plane2d plane;
	short child_indices[2];
};

struct large_bsp2d_node
{
	real_plane2d plane;
	long child_indices[2];
};

struct collision_bsp
{
	bsp3d bsp3d;
	tag_block leaves;
	tag_block bsp2d_references;
	bsp2d bsp2d;
	tag_block surfaces;
	tag_block edges;
	tag_block vertices;
};

struct small_collision_leaf
{
	byte flags;
	byte bsp2d_reference_count;
	word first_bsp2d_reference_index;
};

struct large_collision_leaf
{
	word flags;
	short bsp2d_reference_count;
	long first_bsp2d_reference_index;
};

struct small_bsp2d_reference
{
	short plane_designator;
	short root_index;
};

struct large_bsp2d_reference
{
	long plane_designator;
	long root_index;
};

struct small_collision_surface
{
	short plane_designator;
	word first_edge_index;
	byte flags;
	byte breakable_surface_index;
	short material_index;
};

struct large_collision_surface
{
	long plane_designator;
	long first_edge_index;
	byte flags;
	byte breakable_surface_index;
	short material_index;
};

struct small_collision_edge
{
	word vertex_indices[2];
	word edge_indices[2];
	short surface_indices[2];
	long unknown_0C;
};

struct large_collision_edge
{
	long vertex_indices[2];
	long edge_indices[2];
	long surface_indices[2];
};

struct small_collision_vertex
{
	real_point3d point;
	word first_edge_index;
	short sink;
};

struct large_collision_vertex
{
	real_point3d point;
	long first_edge_index;
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition global_collision_bsp_block;
extern tag_struct_definition global_collision_bsp_struct;
#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
bool shrink_bsp3d_nodes(long count, small_bsp3d_node *small_nodes, large_bsp3d_node const *large_nodes);
bool shrink_bsp2d_nodes_absolute(long count, small_bsp2d_node *small_nodes, large_bsp2d_node const *large_nodes);
bool shrink_bsp2d_references(long count, small_bsp2d_reference *small_references, large_bsp2d_reference const *large_references);
bool shrink_collision_leaves(long count, small_collision_leaf *small_leaves, large_collision_leaf const *large_leaves);
bool shrink_collision_surfaces(long count, small_collision_surface *small_surfaces, large_collision_surface const *large_surfaces);
bool shrink_collision_edges(long count, small_collision_edge *small_edges, large_collision_edge const *large_edges);
bool shrink_collision_vertices(long count, small_collision_vertex *small_vertices, large_collision_vertex const *large_vertices);
#endif

#endif // __COLLISION_BSP_DEFINITIONS_H__
