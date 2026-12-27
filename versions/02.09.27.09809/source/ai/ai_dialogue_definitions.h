#ifndef __AI_DIALOGUE_DEFINITIONS_H__
#define __AI_DIALOGUE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_dialogue.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_involuntary_vocalization_count = 22
};

enum
{
	_dialogue_hostility_none = 0,
	_dialogue_hostility_self,
	_dialogue_hostility_neutral,
	_dialogue_hostility_friend,
	_dialogue_hostility_enemy,
	_dialogue_hostility_traitor,
	k_dialogue_hostility_count
};

enum
{
	_dialogue_perception_type_none = 0,
	_dialogue_perception_type_speaker,
	_dialogue_perception_type_listener,
	k_dialogue_perception_type_count
};

enum
{
	_speaker_type_subject = 0,
	_speaker_type_cause,
	_speaker_type_friend,
	_speaker_type_target,
	_speaker_type_enemy,
	_speaker_type_vehicle,
	_speaker_type_joint,
	_speaker_type_squad,
	_speaker_type_leader,
	_speaker_type_joint_leader,
	_speaker_type_clump,
	_speaker_type_peer,
	k_speaker_type_count
};

enum
{
	_pattern_cause_type_none = 0,
	_pattern_cause_type_player,
	_pattern_cause_type_actor,
	_pattern_cause_type_biped,
	_pattern_cause_type_body,
	_pattern_cause_type_vehicle,
	_pattern_cause_type_projectile,
	_pattern_cause_type_player_or_actor,
	_pattern_cause_type_turret,
	_pattern_cause_type_unit_in_vehicle,
	_pattern_cause_type_unit_in_turret,
	_pattern_cause_type_driver,
	_pattern_cause_type_gunner,
	_pattern_cause_type_passenger,
	_pattern_cause_type_postcombat,
	_pattern_cause_type_postcombat_won,
	_pattern_cause_type_postcombat_lost,
	_pattern_cause_type_player_masterchief,
	_pattern_cause_type_player_dervish,
	_pattern_cause_type_heretic,
	_pattern_cause_type_majorly_scary,
	_pattern_cause_type_last_man_in_vehicle,
	_pattern_cause_type_male,
	_pattern_cause_type_female,
	_pattern_cause_type_grenade,
	k_pattern_cause_type_count
};

enum
{
	_pattern_spatial_none = 0,
	_pattern_spatial_extremely_near,
	_pattern_spatial_near,
	_pattern_spatial_medium,
	_pattern_spatial_far,
	_pattern_spatial_extremely_far,
	_pattern_spatial_in_front_of,
	_pattern_spatial_behind,
	_pattern_spatial_above,
	_pattern_spatial_below,
	k_pattern_spatial_count
};

enum
{
	_pattern_subject_visible_bit = 0,
	_pattern_cause_visible_bit,
	_pattern_friends_present_bit,
	_pattern_subject_is_target_bit,
	_pattern_cause_is_target_bit,
	_pattern_cause_is_player_or_speaker_is_player_ally_bit,
	_pattern_speaker_is_searching_bit,
	_pattern_speaker_is_following_player_bit,
	_pattern_cause_is_primary_player_ally_bit,
	k_pattern_flag_count
};

enum
{
	_response_nonexclusive_bit = 0,
	_response_trigger_bit,
	k_response_flags_count
};

enum
{
	_response_type_friend = 0,
	_response_type_enemy,
	_response_type_listener,
	_response_type_joint,
	_response_type_peer,
	k_response_type_count
};

enum
{
	_dialogue_animation_none = 0,
	_dialogue_animation_shakefist,
	_dialogue_animation_cheer,
	_dialogue_animation_surprise_front,
	_dialogue_animation_surprise_back,
	_dialogue_animation_taunt,
	_dialogue_animation_brace,
	_dialogue_animation_point,
	_dialogue_animation_hold,
	_dialogue_animation_wave,
	_dialogue_animation_advance,
	_dialogue_animation_fallback,
	k_dialogue_animation_count
};

/* ---------- types */

struct response
{
	string_id vocalization_name;
	short flags;
	short vocalization_index;
	short response_type;
	short dialogue_index;
};

struct vocalization_pattern
{
	short dialogue_type;
	short vocalization_index;
	string_id vocalization_name;
	short speaker_type;
	short flags;
	short listener_type;
	short pad0e;
	long pad10;
	short hostility;
	short damage_type;
	short danger_level;
	short attitude;
	long pad1c;
	short subject_actor_type;
	short cause_actor_type;
	short cause_type;
	short subject_type;
	string_id cause_ai_type_name;
	short spatial_relation;
	string_id subject_ai_type_name;
	long pad34[2];                            /* not bytes: those would give dialogue_reply_event a security cookie */
	long condition_flags;
};

struct dialogue_data
{
	short start_index;
	short length;
};

struct involuntary_data
{
	short vocalization_index;
	short pad0;
};

/* ---------- globals */

extern char const *g_dialogue_names[k_dialogue_type_count];
extern string_id const g_involuntary_vocalization_names[k_involuntary_vocalization_count];

#ifdef TAG_BUILD
extern enum_definition dialogue_type_enum;
extern enum_definition response_type_enum;
extern enum_definition dialogue_priority_enum;
extern enum_definition dialogue_perception_type_enum;
extern enum_definition dialogue_combat_status_enum;
extern enum_definition dialogue_animation_enum;
extern enum_definition dialogue_emotion_enum;
extern tag_group ai_dialogue_globals_group;
#endif

#endif // __AI_DIALOGUE_DEFINITIONS_H__
