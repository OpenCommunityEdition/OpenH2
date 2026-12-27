#ifndef __COLLISION_MODEL_DEFINITIONS_H__
#define __COLLISION_MODEL_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "physics/collision_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_collision_model_nodes = 255
};

#ifdef TAG_BUILD
enum
{
	MAXIMUM_BSPS_PER_COLLISION_REGION = 64,
	MAXIMUM_PATHFINDING_SPHERES_PER_COLLISION_MODEL = 32
};

/* collision_model_definition.flags */
enum
{
	_collision_model_contains_open_edges_bit = 0,
	NUMBER_OF_COLLISION_MODEL_FLAGS
};

/* collision_model_pathfinding_sphere.flags */
enum
{
	_collision_model_pathfinding_sphere_remains_when_open_bit = 0,
	_collision_model_pathfinding_sphere_vehicle_only_bit,
	_collision_model_pathfinding_sphere_with_sectors_bit,
	NUMBER_OF_COLLISION_MODEL_PATHFINDING_SPHERE_FLAGS
};
#endif

/* ---------- types */

struct collision_model_definition
{
	tag_block import_info;
	tag_block errors;
	unsigned long flags;
	tag_block materials;
	tag_block regions;
	tag_block pathfinding_spheres;
	tag_block nodes;
};

#ifdef TAG_BUILD
struct collision_model_material
{
	string_id name;
};

struct collision_model_node
{
	string_id name;
	short pad;
	short parent_node_index;
	short next_sibling_node_index;
	short first_child_node_index;
};
#endif

struct collision_model_region
{
	string_id name;
	tag_block permutations;
};

struct collision_model_permutation
{
	string_id name;
	tag_block bsps;
	tag_block bsp_physics;
};

struct collision_model_bsp
{
	short node_index;
	word pad;
	collision_bsp bsp;
};

struct collision_model_pathfinding_sphere
{
	short node_index;
	word flags;
	real_point3d center;
	real radius;
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_group collision_model_group;
extern tag_struct_definition OLD_global_damage_resistance_struct;
#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
long collision_model_count_bad_surfaces(long collision_model_definition_index);
void collision_model_build_bsp_physics(long collision_model_definition_index, long model_definition_index);
#endif
void collision_model_fixup(long collision_model_definition_index);
void collision_model_flag_deterministic_nodes(long collision_model_definition_index, c_static_flags<k_maximum_collision_model_nodes> *flags);

#endif // __COLLISION_MODEL_DEFINITIONS_H__
