#ifndef __AI_INFORMATION_H__
#define __AI_INFORMATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_ai_information_type
{
	_ai_information_none = 0,
	_ai_information_allegiance,
	_ai_information_combat_stimulus,
	_ai_information_target_knowledge,
	_ai_information_flee,
	_ai_information_joint_invitation,
	_ai_information_death_scream,
	NUMBER_OF_AI_INFORMATION_TYPES
};

enum
{
	_ai_information_look_none = 0,
	_ai_information_look_unit,
	_ai_information_look_object
};

/* ---------- types */

struct ai_allegiance_information_data
{
	short team1_index;
	short team2_index;
	bool broken;
};

struct ai_information_target_knowledge_data
{
	long object_index;
};

struct invitation_data
{
	short invited_to_join;
	long jindex;
	short slot;
	long expiration_time;
};

struct ai_information_data
{
	short information_type;
	long pref_index;
	union
	{
		invitation_data invitation;
		ai_allegiance_information_data allegiance;
		ai_information_target_knowledge_data target_knowledge;
	};
};

struct ai_information_look_data
{
	union
	{
		long unit_index;
		long object_index;
	};
};

struct ai_information_packet
{
	long target_unit_index;
	short communication_type;
	short dialogue_type_index;
	short damage_category;
	bool updated_dialogue_timers;
	short look_priority;
	short look_type;
	ai_information_look_data look_data;
	ai_information_data information_data;
};

#endif // __AI_INFORMATION_H__
