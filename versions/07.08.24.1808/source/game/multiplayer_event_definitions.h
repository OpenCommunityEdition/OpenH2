#ifndef __MULTIPLAYER_EVENT_DEFINITIONS_H__
#define __MULTIPLAYER_EVENT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_game_engine_event_responses_per_type = 128
};

/* ---------- types */

struct s_multiplayer_event_sound_response_definition
{
	word flags;
	word pad;
	tag_reference sounds[k_language_count];
	real probability;
};

struct s_multiplayer_event_response_definition
{
	word flags;
	short event_type;
	short event;
	short audience;
	byte unknown8[0x4];
	string_id display_string;
	short required_input;
	short excluded_input;
	string_id primary_string;
	long primary_string_duration_in_seconds;
	string_id display_string_plural_string;
	byte unknown20[0x1C];
	real announcer_sound_delay_in_seconds;
	s_multiplayer_event_sound_response_definition default_sound;
	byte unknown90[0x10];
	tag_block sound_permutations;                 /* s_multiplayer_event_sound_response_definition */
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition game_engine_general_event_block;
extern tag_block_definition game_engine_flavor_event_block;
extern tag_block_definition game_engine_slayer_event_block;
extern tag_block_definition game_engine_ctf_event_block;
extern tag_block_definition game_engine_assault_event_block;
extern tag_block_definition game_engine_oddball_event_block;
extern tag_block_definition game_engine_king_event_block;
extern tag_block_definition game_engine_juggernaut_event_block;
extern tag_block_definition game_engine_territories_event_block;
#endif

#endif // __MULTIPLAYER_EVENT_DEFINITIONS_H__
