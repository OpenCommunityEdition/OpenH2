#ifndef __SOUND_EFFECT_DEFINITIONS_H__
#define __SOUND_EFFECT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/game_sound_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* s_sound_effect_component_definition.flags */
enum
{
	_sound_effect_component_dont_play_at_start_bit = 0,
	_sound_effect_component_play_on_stop_bit,
	_sound_effect_component_play_on_abnormal_stop_bit,
	_sound_effect_component_play_as_alternate_bit,
	_sound_effect_component_treat_abnormal_termination_as_alternate_bit,
	_sound_effect_component_transition_with_origin_looping_sound_bit,
	k_number_of_sound_effect_component_flags
};

/* ---------- types */

struct s_sound_effect_component_definition
{
	tag_reference sound;
	real_decibel gain_db;
	unsigned long flags;
};

struct s_sound_effect_definition
{
	tag_reference effect_template;
	tag_block component_sounds;                   /* s_sound_effect_component_definition */
	tag_block effect_template_overrides;
	tag_data unused_tag_data;
	tag_block platform_effect;
};

#endif // __SOUND_EFFECT_DEFINITIONS_H__
