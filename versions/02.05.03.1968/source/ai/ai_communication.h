#ifndef __AI_COMMUNICATION_H__
#define __AI_COMMUNICATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_scenario_definitions.h"

/* ---------- constants */

enum
{
	_ai_communication_death = 0,
	_ai_communication_killing_spree,
	_ai_communication_hurt,
	_ai_communication_damage,
	_ai_communication_sighted_enemy,
	_ai_communication_found_enemy,
	_ai_communication_unexpected_enemy,
	_ai_communication_found_dead_friend,
	_ai_communication_allegiance_changed,
	_ai_communication_grenade_throwing,
	_ai_communication_grenade_startle,
	_ai_communication_grenade_sighted,
	_ai_communication_grenade_danger,
	_ai_communication_lost_contact,
	_ai_communication_blocked,
	_ai_communication_alert_noncombat,
	_ai_communication_search_start,
	_ai_communication_search_query,
	_ai_communication_search_report,
	_ai_communication_search_abandon,
	_ai_communication_search_group_abandon,
	_ai_communication_uncover_start,
	_ai_communication_advance,
	_ai_communication_retreat,
	_ai_communication_cover,
	_ai_communication_sighted_friend_player,
	_ai_communication_shooting,
	_ai_communication_shooting_vehicle,
	_ai_communication_shooting_berserk,
	_ai_communication_shooting_group,
	_ai_communication_shooting_traitor,
	_ai_communication_flee,
	_ai_communication_flee_leader_died,
	_ai_communication_flee_idle,
	_ai_communication_attempted_flee,
	_ai_communication_hiding_finished,
	_ai_communication_vehicle_entry,
	_ai_communication_vehicle_exit,
	_ai_communication_vehicle_woohoo,
	_ai_communication_vehicle_scared,
	_ai_communication_vehicle_falling,
	_ai_communication_surprise,
	_ai_communication_berserk,
	_ai_communication_melee,
	_ai_communication_dive,
	_ai_communication_uncover_exclamation,
	_ai_communication_falling_to_death,
	_ai_communication_leap,
	_ai_communication_postcombat_alone,
	_ai_communication_postcombat_unscathed,
	_ai_communication_postcombat_wounded,
	_ai_communication_postcombat_massacre,
	_ai_communication_postcombat_triumph,
	_ai_communication_postcombat_check_enemy,
	_ai_communication_postcombat_check_friend,
	_ai_communication_postcombat_shoot_corpse,
	_ai_communication_postcombat_celebrate,
	NUMBER_OF_AI_COMMUNICATION_TYPES
};

enum
{
	_ai_conversation_status_none = 0,
	_ai_conversation_status_trying_to_begin,
	_ai_conversation_status_waiting_for_participants,
	_ai_conversation_status_playing,
	_ai_conversation_status_waiting_to_advance,
	_ai_conversation_status_unable_to_begin,
	_ai_conversation_status_finished_successfully,
	_ai_conversation_status_finished_prematurely,
	NUMBER_OF_AI_CONVERSATION_STATUSES
};

enum
{
	_comm_hostility_none = 0,
	_comm_hostility_self,
	_comm_hostility_friend,
	_comm_hostility_enemy,
	_comm_hostility_traitor,
	NUMBER_OF_AI_COMMUNICATION_HOSTILITIES
};

enum
{
	MAXIMUM_CONVERSATIONS_IN_GAME = 8,
	MAXIMUM_CONVERSATIONS_PER_MAP = 128
};

/* ---------- macros */

#define conversation_get(index) (DATUM_GET(conversation_data, index, conversation_datum))

/* ---------- forward declarations */

struct ai_information_data;
struct ai_information_packet;
struct s_data_array;

/* ---------- types */

struct conversation_datum
{
	short identifier;
	short conversation_definition_index;
	bool scripted;
	bool any_line_spoken;
	bool begun;
	bool finished;
	bool waiting_to_advance;
	bool told_to_advance;
	long creation_time;
	long triggering_player_unit_index;
	unsigned long participant_bitmask;
	short dialogue_indices[MAXIMUM_PARTICIPANTS_PER_CONVERSATION];
	long actor_indices[MAXIMUM_PARTICIPANTS_PER_CONVERSATION];
	short line_index;
	short line_participant_index;
	short line_delay_timer;
	word line_flags;
	long line_actor_index;
	long line_unit_index;
	long line_address_unit_index;
	long line_sound_index;
	bool line_unspatialized;
	bool line_spoken;
	bool line_finished;
	bool line_advance;
};

/* ---------- prototypes/AI_COMMUNICATION.CPP */

void ai_communication_initialize(void);
void ai_communication_dispose(void);
void ai_communication_initialize_for_new_map(void);
void ai_communication_dispose_from_old_map(void);
char const *ai_communication_get_type_name(short communication_type);
short ai_communication_get_type_by_name(char const *name);
void ai_communication_packet_new(ai_information_packet *information);
void ai_communication_event(short communication_type, long subject_unit_index, long cause_unit_index, short hostility, short damage_type, ai_information_data *information_data);
void ai_communication_started(long unit_index, short priority, short vocalization_type, ai_information_packet *ai_information);
void ai_communication_notify(long unit_index, short priority, short vocalization_type, ai_information_packet *ai_information);
void ai_communication_finished(long unit_index, short priority, short vocalization_type, bool reply_to_player, long preselected_reply_actor_index, ai_information_packet *ai_information);
void actor_communication_update(long actor_index);
short actor_communication_team(long actor_index);
real ai_communication_get_player_rating(long unit_index, bool test_line_of_sight, long *unit_index_reference, real *distance_reference);
bool ai_conversation(short conversation_definition_index, bool scripted);
short ai_conversation_status(short conversation_definition_index);
short ai_conversation_line(short conversation_definition_index);
void ai_conversation_stop(short conversation_definition_index);
void ai_conversation_advance(short conversation_definition_index);
void ai_conversation_update(void);
void ai_conversation_actor_deleted(long actor_index);
void ai_conversation_unit_died(long unit_index, bool deleted);
void ai_conversation_finish(long conversation_index, bool unable_to_begin, bool success);

/* ---------- globals */

extern s_data_array *conversation_data;

#endif // __AI_COMMUNICATION_H__
