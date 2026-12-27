#ifndef __EVENT_HANDLING_H__
#define __EVENT_HANDLING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_information.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	_recipients_joint = 0,
	_recipients_clump,
	_recipients_friends,
	_recipients_all,
	NUMBER_OF_COMM_RANGES
};

enum e_sound_type
{
	_sound_type_speech = 0,
	_sound_type_shooting,
	_sound_type_weapon_impact,
	_sound_type_weapon_detonation,
	_sound_type_environmental_noise,
	k_sound_type_count
};

/* ---------- types */

struct ai_spatial_effect
{
	short count;
	real_point3d position;
	long last_tick;
};

struct ai_sound_data
{
	short type;
	short volume;
	union
	{
		ai_spatial_effect spatial;
		ai_information_data comm;
	};
};

/* ---------- prototypes */

void ai_information_packet_new(ai_information_packet *information);
bool actor_say(short dialogue_type, long subject_actor_index, long cause_object_index, short damage_type, ai_information_data *information_data);
void actor_handle_bump(long actor_index, long source_unit_index);
void event_handling_initialize(void);
void handle_sound(long actor_source_index, long object_source_index, short recipients, bool test_audibility, ai_sound_data *sound);
void actor_handle_magic_sight(long actor_index, long pref_index);
bool squad_say(short dialogue_index, long squad_index);
bool squad_group_say(short dialogue_index, long group_index);

#endif // __EVENT_HANDLING_H__
