#ifndef __AI_MISSION_DIALOGUE_H__
#define __AI_MISSION_DIALOGUE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* ai_scene.flags */
enum
{
	_ai_scene_enable_combat_dialogue_bit = 1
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

/* ---------- prototypes */

#ifdef OPENH2_NATIVE
/* port: check authored AI data during scenario loading. */
struct scenario;
bool mission_dialogue_scenes_valid(scenario const *scenario);
#endif

void mission_dialogue_initialize(void);
void mission_dialogue_initialize_for_new_map(void);
bool mission_dialogue_start_scene(string_id scene_name, long cs_index, long ai_index0, long ai_index1, long ai_index2);
bool mission_dialogue_scene_played(string_id scene_name);
bool mission_dialogue_play_line(long actor_index, long cs_index, string_id line_name, real *duration_reference);
bool mission_dialogue_play_line_on_object(long object_index, string_id line_name, real *duration);

#endif // __AI_MISSION_DIALOGUE_H__
