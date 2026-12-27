#ifndef __MULTIPLAYER_SCENARIO_DESCRIPTION_H__
#define __MULTIPLAYER_SCENARIO_DESCRIPTION_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define MULTIPLAYER_SCENARIO_DESCRIPTION_TAG 'mply'

enum
{
	MAXIMUM_NUMBER_OF_MULTIPLAYER_SCENARIOS = 32
};

/* ---------- types */

struct multiplayer_scenario_description_item
{
	tag_reference descriptive_bitmap;             /* bitmap_group */
	tag_reference displayed_map_name;             /* s_multilingual_unicode_string_list_group_header */
	char scenario_tag_directory_path[TAG_STRING_LENGTH + 1];
	long unused[1];
};

struct multiplayer_scenario_description
{
	tag_block multiplayer_scenarios;              /* multiplayer_scenario_description_item */
};

/* ---------- prototypes */

multiplayer_scenario_description_item *multiplayer_scenario_description_get_list(unsigned short *count);
unsigned char map_name_from_multiplayer_scenario_description_item(multiplayer_scenario_description_item *item, char *buffer, int buffer_size);

#endif // __MULTIPLAYER_SCENARIO_DESCRIPTION_H__
