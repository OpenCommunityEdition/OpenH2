#ifndef __AI_SCENARIO_DEFINITIONS_H__
#define __AI_SCENARIO_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

struct cs_point_set;
struct scenario;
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

#ifdef TAG_BUILD
void ai_scenario_postprocess(scenario *scenario, bool editing);
bool test_point_set_attachment(cs_point_set *point_set, short structure_bsp_index, structure_bsp *structure_bsp);
void ai_scenario_attach_structure_bsp(scenario *scenario, short structure_bsp_index, structure_bsp *structure_bsp);
#endif
short ai_scenario_find_cluster_index(structure_bsp *structure_bsp, real_point3d const *position);

/* ---------- globals */

#ifdef TAG_BUILD
extern enum_definition ai_sound_volume_enum;
extern tag_block_definition actor_palette_block;
extern tag_block_definition character_palette_block;
extern tag_block_definition firing_positions_block;
extern tag_block_definition ai_animation_reference_block;
extern tag_block_definition ai_script_reference_block;
extern tag_block_definition ai_recording_reference_block;
extern tag_block_definition ai_conversation_block;
#endif

#endif // __AI_SCENARIO_DEFINITIONS_H__
