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

/* ---------- types */

struct ai_allegiance_information_data
{
	short team1_index;
	short team2_index;
	short type;
};

struct ai_information_target_knowledge_data
{
	long object_index;
};

struct invitation_data
{
	short invited_to_join;
	short slot;
	long jindex;
	long expiration_time;
};

struct ai_information_data
{
	long information_type;
	long pref_index;
	union
	{
		invitation_data invitation;
		ai_allegiance_information_data allegiance;
		ai_information_target_knowledge_data target_knowledge;
	};
};

struct ai_information_packet
{
	short dialogue_index;
	long listener_object_index;
	ai_information_data information_data;
};

#endif // __AI_INFORMATION_H__
