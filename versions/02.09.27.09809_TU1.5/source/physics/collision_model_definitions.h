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

/* ---------- prototypes */

#ifdef OPENH2_NATIVE
/* port: validate all BSP references before fixing up the first one. */
bool collision_model_definition_valid(collision_model_definition const *model, long size);
#endif
void collision_model_fixup(long collision_model_definition_index);
void collision_model_flag_deterministic_nodes(long collision_model_definition_index, c_static_flags<k_maximum_collision_model_nodes> *flags);

#endif // __COLLISION_MODEL_DEFINITIONS_H__
