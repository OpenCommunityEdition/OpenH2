#ifndef __AI_HINT_DEFINITIONS_H__
#define __AI_HINT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_hint_constants.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

struct hint_intersection_data
{
	long link_index;
	long environment_link_index;
	long adjacent_object_links[2];
	real_vector3d link_vector;
};

struct pathfinding_hint_data
{
	short type;
	word pad;
	short unknown4;
	word pad2;
	union
	{
		hint_intersection_data intersection;
		byte unknown8[0x50];
	};
	short next_hint;
};

#endif // __AI_HINT_DEFINITIONS_H__
