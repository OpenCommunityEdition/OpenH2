#ifndef __COLLISION_MODEL_DEFINITIONS_H__
#define __COLLISION_MODEL_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "physics/collision_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_MATERIALS_PER_MODEL = 32,
	MAXIMUM_BSPS_PER_COLLISION_REGION = 64,
	MAXIMUM_PATHFINDING_SPHERES_PER_COLLISION_MODEL = 32
};

/* ---------- macros */

#define collision_model_definition_get(index) ((struct collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, index))

/* ---------- types */

struct collision_model_definition
{
	tag_block import_info;
	tag_block errors;
	unsigned long flags;
	byte unused1c[0x7C];
	tag_block materials;                          /* collision_model_material */
	tag_block regions;                            /* collision_model_region */
	tag_block pathfinding_spheres;                /* collision_model_pathfinding_sphere */
	tag_block nodes;                              /* collision_model_node */
};

struct collision_model_material
{
	string_id name;
};

struct collision_model_region
{
	string_id name;
	tag_block permutations;
};

struct collision_model_permutation
{
	string_id name;
	byte unused04[0x18];
	tag_block bsps;
};

struct collision_model_bsp
{
	short node_index;
	word pad;
	byte unused04[0x10];
	collision_bsp bsp;
};

struct collision_model_pathfinding_sphere
{
	short node_index;
	word flags;
	long unused4[3];
	real_point3d center;
	real radius;
};

struct collision_model_node
{
	c_old_string_id name;
	short region_index;
	short parent_node_index;
	short next_sibling_node_index;
	short first_child_node_index;
	long unused[6];
};

#endif // __COLLISION_MODEL_DEFINITIONS_H__
