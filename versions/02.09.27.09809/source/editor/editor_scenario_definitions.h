#ifndef __EDITOR_SCENARIO_DEFINITIONS_H__
#define __EDITOR_SCENARIO_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- constants */

enum
{
	k_maximum_scenario_editor_folders = 32767
};

/* ---------- types */

/* a folder of the hierarchy that sapien shows; the objects of a scenario name theirs */
struct s_scenario_editor_folder
{
	long parent_folder_index;
	c_static_string<256> name;
};

/* ---------- globals */

extern tag_block_definition g_scenario_editor_folder_block;
extern tag_struct_definition g_scenario_editor_folder_index_overlay_struct;

#endif // TAG_BUILD

#endif // __EDITOR_SCENARIO_DEFINITIONS_H__
