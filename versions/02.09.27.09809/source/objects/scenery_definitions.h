#ifndef __SCENERY_DEFINITIONS_H__
#define __SCENERY_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_definitions.h"
#include "objects/object_scenario_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_scenario_scenery_pathfinding_default = 0,
	_scenario_scenery_pathfinding_dynamic,
	_scenario_scenery_pathfinding_cut_out,
	_scenario_scenery_pathfinding_static
};

#ifdef TAG_BUILD
/* _scenery_definition.pathfinding_policy */
enum
{
	_scenery_pathfinding_policy_cut_out = 0,
	_scenery_pathfinding_policy_static,
	_scenery_pathfinding_policy_dynamic,
	_scenery_pathfinding_policy_none,
	NUMBER_OF_SCENERY_PATHFINDING_POLICIES
};
#endif

/* s_scenario_scenery_datum.game_engine_flags: the scenery is only placed in these games. No flag at all means every game. */
enum
{
	_scenario_scenery_ctf_bit = 0,
	_scenario_scenery_slayer_bit,
	_scenario_scenery_oddball_bit,
	_scenario_scenery_king_bit,
	_scenario_scenery_juggernaut_bit,
	_scenario_scenery_territories_bit,
	_scenario_scenery_assault_bit,
	k_scenario_scenery_game_engine_flags_count
};

/* ---------- macros */

#define SCENERY_DEFINITION_TAG 'scen'

#ifdef TAG_BUILD
/* _scenery_definition.flags */
enum
{
	_scenery_physically_simulates_bit = 0
};
#endif

/* ---------- types */

struct _scenery_definition
{
	short pathfinding_policy;
	word flags;
	short lightmapping_policy;
	word pad;
};

struct scenery_definition
{
	_object_definition object;
	_scenery_definition scenery;
};

struct s_scenario_scenery_datum
{
	short pathfinding_policy;
	short lightmapping_policy;
	tag_block pathfinding_object_indices; /* pathfinding_object_index_list */
	short havok_mopp_index;
	word game_engine_flags;
};

struct s_scenario_scenery
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_object_permutation permutation;
	s_scenario_scenery_datum scenery;
};

#endif // __SCENERY_DEFINITIONS_H__
