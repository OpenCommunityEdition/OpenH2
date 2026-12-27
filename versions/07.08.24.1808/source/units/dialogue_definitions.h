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

#ifdef TAG_BUILD
enum
{
	k_maximum_vocalization_sounds_per_dialogue = 500
};
#endif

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

#ifdef TAG_BUILD

struct s_vocalization_sound_v1
{
	short flags;
	short vocalization_index;
	unsigned long pad[5];
	string_id vocalization_name;
	tag_reference sound;
};

struct s_dialogue_definition_v1
{
	tag_reference global_dialogue_reference;
	unsigned long flags;
	unsigned long pad[5];
	tag_block vocalizations; /* s_vocalization_sound_v1 */
	string_id designator;
};

#endif

#ifdef DEBUG

/* ---------- prototypes */

void dialogue_definition_update_vocalizations(long dialogue_index);

/* ---------- globals */

extern bool editor_strip_dialogue_sounds;

#endif

#endif // __DIALOGUE_DEFINITIONS_H__
