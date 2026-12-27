#ifndef __UNIT_DIALOGUE_H__
#define __UNIT_DIALOGUE_H__
#pragma once

/* ---------- headers */

#include "ai/ai_information.h"
#include "cseries/cseries.h"

/* ---------- constants */

/* results of unit_test_speech */
enum
{
	_unit_play_speech_none = 0,
	_unit_play_speech_queue,
	_unit_play_speech_immediate,
	_unit_play_speech_immediate_dequeue
};

/* scream_type of unit_scream */
enum
{
	_unit_scream_falling = 0,
	_unit_scream_grenade_attached_to_us,
	_unit_scream_burning_to_death,
	_unit_scream_destroyed_limb,
	_unit_scream_destroyed_head,
	_unit_scream_resurrection,
	NUMBER_OF_UNIT_SCREAM_TYPES
};

/* ---------- forward declarations */

struct damage_data;

/* ---------- types */

struct unit_speech_item
{
	short priority;
	short vocalization_type;
	long sound_definition_index;
	short delay_time;
	short ai_notification_delay;
	short pause_time;
	word pad;
	ai_information_packet ai;
};

struct unit_speech
{
	unit_speech_item current;
	unit_speech_item queued;
	short damage_minor_decay_timer;
	short damage_minor_sounds;
	short damage_minor_timer;
	short damage_major_timer;
	long last_speech_finished_time;
	bool played;
	bool notified_ai;
	bool finished;
	bool pad;
	short pre_delay_timer;
	short sound_timer;
	short ai_delay_timer;
	short post_delay_timer;
	long impulse_sound_index;
};

/* ---------- prototypes */

short unit_test_speech(long unit_index, short priority, bool allow_recursive_lookup, bool allow_queue, long *unit_last_speech_time, short *vocalization_type_reference, long *sound_definition_index_reference);
void unit_speak(long unit_index, short play_type, unit_speech_item *speech_item);
void unit_notify_impulse_sound(long unit_index, long sound_definition_index, long impulse_sound_index);
bool unit_is_speaking(long unit_index);
bool unit_make_damage_sound(long unit_index, damage_data *damage_data, bool died, bool died_instantly, real body_damage, real shield_damage);
bool unit_scream(long unit_index, short scream_type);
void unit_dialogue_update(long unit_index);
void unit_dialogue_determine_variant(long unit_index);
char const *unit_get_speech_priority_name(short priority);
short unit_get_speech_priority_by_name(char const *name);
char *unit_describe_speech(long unit_index, bool verbose, short buffer_length, char *buffer);

#endif // __UNIT_DIALOGUE_H__
