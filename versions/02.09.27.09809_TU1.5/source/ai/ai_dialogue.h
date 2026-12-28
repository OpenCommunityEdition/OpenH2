#ifndef __AI_DIALOGUE_H__
#define __AI_DIALOGUE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_information.h"
#include "sound/game_sound_deterministic.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define AI_DIALOGUE_DEFINITION_TAG 'adlg'

enum e_dialogue_event
{
	_dialogue_death = 0,
	_dialogue_damage = 3,
	_dialogue_sighted_new = 6,
	_dialogue_sighted_new_major,
	_dialogue_sighted_old = 9,
	_dialogue_sighted_first,
	_dialogue_sighted_special,
	_dialogue_heard_new = 13,
	_dialogue_heard_old = 15,
	_dialogue_acknowledge_multiple = 19,
	_dialogue_found_unit = 23,
	_dialogue_found_unit_presearch,
	_dialogue_found_unit_pursuit,
	_dialogue_found_unit_self_preserving,
	_dialogue_found_unit_retreating,
	_dialogue_throwing_grenade,
	_dialogue_noticed_grenade,
	_dialogue_fighting,
	_dialogue_charging,
	_dialogue_suppressing_fire,
	_dialogue_grenade_uncover,
	_dialogue_dive = 36,
	_dialogue_evade,
	_dialogue_avoid,
	_dialogue_surprised,
	_dialogue_presearch = 42,
	_dialogue_presearch_start,
	_dialogue_search,
	_dialogue_search_start,
	_dialogue_investigate_failed,
	_dialogue_uncover_failed,
	_dialogue_pursuit_failed,
	_dialogue_investigate_start,
	_dialogue_abandoned_search_space,
	_dialogue_abandoned_search_time,
	_dialogue_presearch_failed,
	_dialogue_abandoned_search_restricted,
	_dialogue_investigate_pursuit_start,
	_dialogue_postcombat_inspect_body,
	_dialogue_vehicle_slow_down,
	_dialogue_vehicle_get_in,
	_dialogue_idle,
	_dialogue_taunt,
	_dialogue_taunt_reply,
	_dialogue_retreat,
	_dialogue_retreat_from_scary_target,
	_dialogue_retreat_from_dead_leader,
	_dialogue_retreat_from_proximity,
	_dialogue_retreat_from_low_shield,
	_dialogue_flee,
	_dialogue_cowering,
	_dialogue_cover = 71,
	_dialogue_covered,
	_dialogue_pursuit_start = 76,
	_dialogue_pursuit_sync_start,
	_dialogue_pursuit_sync_join,
	_dialogue_pursuit_sync_quorum,
	_dialogue_melee,
	_dialogue_vehicle_falling = 84,
	_dialogue_vehicle_woohoo,
	_dialogue_vehicle_scared,
	_dialogue_vehicle_crazy,
	_dialogue_leap = 90,
	_dialogue_postcombat_win = 93,
	_dialogue_postcombat_lose,
	_dialogue_postcombat_neutral,
	_dialogue_shoot_corpse,
	_dialogue_postcombat_start,
	_dialogue_inspect_body_start,
	_dialogue_postcombat_status,
	_dialogue_vehicle_entry_start_driver = 101,
	_dialogue_vehicle_enter,
	_dialogue_vehicle_entry_start_gun,
	_dialogue_vehicle_entry_start_passenger,
	_dialogue_vehicle_exit,
	_dialogue_evict_driver,
	_dialogue_evict_gunner,
	_dialogue_evict_passenger,
	_dialogue_new_order_advance = 111,
	_dialogue_new_order_charge,
	_dialogue_new_order_fallback,
	_dialogue_new_order_retreat,
	_dialogue_new_order_moveon,
	_dialogue_new_order_arrival,
	_dialogue_new_order_entervcl,
	_dialogue_new_order_exitvcl,
	_dialogue_new_order_fllplr,
	_dialogue_new_order_leaveplr,
	_dialogue_new_order_support,
	_dialogue_emerge = 134,
	_dialogue_curse = 138,
	_dialogue_threaten = 142,
	_dialogue_cover_friend = 146,
	_dialogue_strike = 150,
	_dialogue_gloat = 159,
	_dialogue_greet = 163,
	_dialogue_player_look = 168,
	_dialogue_player_look_longtime,
	_dialogue_panic_grenade_attached = 174,
	_dialogue_help_response = 179,
	_dialogue_remind = 183,
	_dialogue_weapon_trade_better = 188,
	_dialogue_weapon_trade_worse,
	_dialogue_weapon_trade_equal,
	_dialogue_betray = 194,
	_dialogue_forgive = 196,
	_dialogue_reanimate = 198,
	k_number_of_dialogue_events = 200
};

enum
{
	_dialogue_team_player_friend = 0,
	_dialogue_team_player_enemy,
	k_dialogue_team_count
};

enum
{
	k_max_vocalizations = 500
};

/* ---------- types */

struct vocalization
{
	string_id vocalization_name;
	byte unknown04[0x4];
	short parent_index;
	short priority;
	long flags;
	short glance_type;
	short listener_glance_type;
	short perception_type;
	short max_combat_status;
	short animation_impulse;
	short overlap_priority;
	real sound_disallowed_delay;
	real allowable_queue_delay;
	real pre_delay;
	real notification_delay;
	real post_delay;
	real repeat_delay;
	real weight;
	real speaker_freeze_time;
	real listener_freeze_time;
	short speaker_emotion;
	short listener_emotion;
	real player_skip_fraction;
	real skip_fraction;
	string_id sample_line;
	tag_block responses;                          /* response */
	byte unknown58[0x8];
};

struct ai_dialogue_definitions
{
	tag_block vocalizations;                      /* vocalization */
	tag_block patterns;                           /* vocalization_pattern */
	long pad1[3];
	tag_block dialogue_data;                      /* dialogue_data */
	tag_block involuntary_data;                   /* involuntary_data */
};

struct s_vocalization_record
{
	short identifier;
	short vocalization_index;
	long speaker_unit_index;
	long sound_definition_index;
	short dialogue_team_index;
	bool same_team_response;
	long creation_time;
	long start_time;
	short notification_delay;
	short post_delay;
	short duration;
	short allowable_queue_delay;
	s_game_sound_deterministic_permutation deterministic_permutation;
	short priority;
	ai_information_packet ai_packet;
	bool started;
	bool notified;
	long responding_to_record_index;
	bool remove;
	string_id variant_designator;
	long next_record_index;
};

struct team_dialogue_state
{
	long dialogue_vocalization_suppression_timer[k_max_vocalizations];
	long first_record_index;
	short queued_records;
	long obsess_unit_index;
};

/* ---------- forward declarations */

struct s_data_array;

/* ---------- prototypes */

#ifdef OPENH2_NATIVE
/* port: check authored AI data during scenario loading. */
bool ai_dialogue_definitions_valid(ai_dialogue_definitions const *definition);
#endif

ai_dialogue_definitions *ai_dialogue_globals_get(void);
short ai_dialogue_get_involuntary_vocalization_index(short type);
void ai_dialogue_started(long unit_index, short priority, short vocalization_index, long record_index, ai_information_packet *ai_packet);
void ai_dialogue_notify(long unit_index, short priority, short vocalization_index, long record_index, ai_information_packet *ai_information);
void ai_dialogue_finished(long unit_index, short priority, short vocalization_index, long record_index, ai_information_packet *ai_information);
void vocalization_get_name(short vocalization_index, char *buffer, long buffer_length);
real dialogue_player_weighting(long unit_index);
void dialogue_emotion(long actor_index, short emotion, short duration);
void ai_dialogue_initialize(void);
void ai_dialogue_initialize_for_new_map(void);
void ai_dialogue_dispose_from_old_map(void);
void ai_dialogue_handle_ai_reset(void);
bool ai_dialogue_event(short dialogue_type, long subject_unit_index, long cause_object_index, long ai_index, short damage_type, ai_information_data *info);
void ai_dialogue_debug_triggers(void);
void ai_dialogue_render_player_weights(void);
char const *dialogue_priority_get_name(short priority);
char const *vocalization_get_line(short vocalization_index);
short dialogue_team_get(short team_index);
team_dialogue_state *team_dialogue_state_get(short team_index);
void ai_dialogue_log_reset(void);
void ai_dialogue_log_dump(char const *filename);

/* ---------- globals */

extern team_dialogue_state *g_team_dialogue_state;
extern s_data_array *vocalization_record_data;

#endif // __AI_DIALOGUE_H__
