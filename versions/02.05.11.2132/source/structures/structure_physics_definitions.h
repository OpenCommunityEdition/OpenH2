#ifndef __STRUCTURE_PHYSICS_DEFINITIONS_H__
#define __STRUCTURE_PHYSICS_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_mopp_code_size = MEG
};

/* ---------- types */

struct global_structure_physics
{
	tag_data mopp_code;                           /* hkMoppCode */
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition global_structure_physics_block;
#endif

#endif // __STRUCTURE_PHYSICS_DEFINITIONS_H__
