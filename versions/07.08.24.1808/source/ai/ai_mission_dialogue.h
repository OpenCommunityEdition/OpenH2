#ifndef __AI_MISSION_DIALOGUE_H__
#define __AI_MISSION_DIALOGUE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#ifndef TAG_BUILD
#define MISSION_DIALOGUE_DEFINITION_TAG 'mdlg'
#endif

/* ai_scene.flags */
enum
{
	_ai_scene_enable_combat_dialogue_bit = 1,
#ifdef TAG_BUILD
	k_ai_scene_flags_count
#endif
};

/* ---------- types */

struct ai_scene
{
	string_id name;
	unsigned long flags;
	tag_block trigger_conditions;
	tag_block roles;
};

struct ai_scene_role
{
	string_id name;
	short group;
	tag_block role_variants;
};

#ifndef TAG_BUILD
/* game_engine_fix_multiplayer_tags uses them too; the tools have them in architect_ai_mission_dialogue.cpp */
struct ai_scenario_mission_dialogue
{
	tag_reference mission_dialogue;
};

struct mission_dialogue_variant
{
	string_id variant_name;
	tag_reference sound;
	string_id sound_effect_id;
};

struct mission_dialogue_line
{
	string_id name;
	tag_block variants;
	string_id default_sound_effect_id;
};

struct ai_mission_dialogue
{
	tag_block lines;
};
#endif

/* ---------- prototypes */

void mission_dialogue_initialize(void);
void mission_dialogue_initialize_for_new_map(void);
bool mission_dialogue_start_scene(string_id scene_name, long cs_index, long ai_index0, long ai_index1, long ai_index2);
bool mission_dialogue_scene_played(string_id scene_name);
bool mission_dialogue_play_line(long actor_index, long cs_index, string_id line_name, real *duration_reference);
bool mission_dialogue_play_line_on_object(long object_index, string_id line_name, real *duration);

#ifdef TAG_BUILD
void import_mission_dialogue(char **arguments);
#endif

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_group ai_mission_dialogue_group;
extern tag_block_definition ai_scene_block;
extern tag_block_definition ai_scenario_mission_dialogue_block;
#endif

#endif // __AI_MISSION_DIALOGUE_H__
