#ifndef __AI_SCENARIO_DEFINITIONS_H__
#define __AI_SCENARIO_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

struct structure_bsp;
union real_point3d;

/* ---------- types */

struct ai_conversation
{
	char name[32];
	word flags;
	word pad;
	real trigger_dist;
	real run_to_player_dist;
	dword unused[9];
	tag_block participants;
	tag_block lines;
	tag_block unused_block;
};

/* ---------- prototypes */

short ai_scenario_find_cluster_index(structure_bsp *structure_bsp, real_point3d const *position);

#endif // __AI_SCENARIO_DEFINITIONS_H__
