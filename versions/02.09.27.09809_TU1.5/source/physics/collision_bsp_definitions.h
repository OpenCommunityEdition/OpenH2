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
	MAXIMUM_EDGES_PER_COLLISION_SURFACE = 8,
	k_collision_bsp_physics_definition_size = 0x70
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
#ifdef OPENH2_NATIVE
		/* port: read the signed children without assuming an aligned word. */
		return above ? above_child_index : below_child_index;
#else
		extract_24_from_32 const *child_index = (extract_24_from_32 const *)((byte const *)this + 3 * above + 1);

		return child_index->data;
#endif
	}
};

struct bsp2d
{
	tag_block nodes;
};

struct bsp2d_node
{
	real_plane2d plane;
	short child_indices[2];
};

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

struct bsp2d_reference
{
	short plane_designator;
	short root_index;
};

struct collision_surface
{
	short plane_designator;
	word first_edge_index;
	byte flags;
	byte breakable_surface_index;
	short material_index;
};

struct collision_edge
{
	word vertex_indices[2];
	word edge_indices[2];
	short surface_indices[2];
};

struct collision_vertex
{
	real_point3d point;
	word first_edge_index;
	short sink;
};

/* ---------- prototypes */

struct s_collision_bsp_physics_definition;

void collision_bsp_physics_fixup(s_collision_bsp_physics_definition *collision_bsp_physics_definition, collision_bsp const *bsp);

/* Only the fixup code needs the Havok shapes stored in the block. */
inline s_collision_bsp_physics_definition *collision_bsp_physics_get(tag_block const *block, long index)
{
	return (s_collision_bsp_physics_definition *)tag_block_get_element_with_size(block, index, k_collision_bsp_physics_definition_size);
}

#endif // __COLLISION_BSP_DEFINITIONS_H__
