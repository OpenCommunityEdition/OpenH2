#ifndef __DIALOGUE_DEFINITIONS_H__
#define __DIALOGUE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define DIALOGUE_DEFINITION_TAG 'udlg'

enum
{
	_dialogue_flags_female_bit = 0,
	k_dialogue_flags_count
};

/* ---------- macros */

#define dialogue_definition_get(index) ((s_dialogue_definition *)tag_get(DIALOGUE_DEFINITION_TAG, index))

/* ---------- forward declarations */

enum string_id;

/* ---------- types */

struct s_vocalization_sound
{
	short flags;
	short vocalization_index;
	string_id vocalization_name;
	tag_reference sound;
};

struct s_dialogue_definition
{
	tag_reference global_dialogue_reference;
	unsigned long flags;
	tag_block vocalizations; /* s_vocalization_sound */
	string_id designator;
};

#endif // __DIALOGUE_DEFINITIONS_H__
