/* ---------- headers */

#include <stdio.h>

#include "cseries/cseries.h"
#include "ai/actor_looking.h"
#include "ai/actor_perception.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/event_handling.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage_effect_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/dialogue_definitions.h"
#include "units/unit_action_system.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\ai_communication.cpp"

enum
{
	_ai_communication_priority_none = 0,
	_ai_communication_priority_filler,
	_ai_communication_priority_chatter,
	_ai_communication_priority_talk,
	_ai_communication_priority_communicate,
	_ai_communication_priority_shout,
	_ai_communication_priority_yell,
	_ai_communication_priority_exclaim,
	NUMBER_OF_AI_COMMUNICATION_PRIORITIES
};

enum
{
	_comm_team_human = 0,
	_comm_team_covenant,
	NUMBER_OF_AI_COMMUNICATION_TEAMS
};

enum
{
	_comm_enemy_never = 0,
	_comm_enemy_dead,
	_comm_enemy_lost,
	_comm_enemy_not_visible,
	_comm_enemy_not_dangerous,
	_comm_enemy_visible,
	NUMBER_OF_COMMUNICATION_ENEMY_STATUS_TYPES
};

enum
{
	_comm_group_extended = 0,
	_comm_group_tactical,
	NUMBER_OF_COMMUNICATION_GROUP_TYPES
};

enum
{
	_comm_protagonist_subject = 0,
	_comm_protagonist_cause,
	_comm_protagonist_friend,
	_comm_protagonist_target,
	_comm_protagonist_enemy,
	NUMBER_OF_COMMUNICATION_PROTAGONIST_TYPES
};

enum
{
	_comm_look_direction_none = 0,
	_comm_look_direction_subject,
	_comm_look_direction_protagonist,
	_comm_look_direction_target,
	_comm_look_direction_danger,
	NUMBER_OF_AI_COMMUNICATION_LOOK_DIRECTIONS
};

enum
{
	_dialogue_usage_lookup_bit = 0,
	_dialogue_usage_force_bit,
	_dialogue_usage_immediate_notify_bit,
	_dialogue_usage_player_bit,
	_dialogue_usage_same_vehicle_bit,
	_dialogue_usage_allow_subject_bit,
	_dialogue_usage_override_scripted_bit,
	NUMBER_OF_DIALOGUE_USAGE_FLAGS
};

enum
{
	_reply_usage_override_scripted_bit = 0,
	NUMBER_OF_REPLY_USAGE_FLAGS
};

enum
{
	_find_actor_allow_lookup_bit = 0,
	_find_actor_near_to_players_bit,
	_find_actor_same_vehicle_bit,
	_find_actor_allow_subject_bit,
	_find_actor_allow_cause_bit,
	NUMBER_OF_FIND_ACTOR_FLAGS
};

enum
{
	MAXIMUM_COMMUNICATION_POSSIBILITIES = 16
};

enum
{
	_communication_rating_normal = 0,
	_communication_rating_low,
	NUMBER_OF_COMMUNICATION_RATINGS
};

enum
{
	_communication_timer_chatter = 0,
	_communication_timer_talk,
	_communication_timer_unit,
	_communication_timer_shout,
	_communication_timer_overlap,
	NUMBER_OF_COMMUNICATION_TIMERS
};

enum
{
	_speech_disabled_by_chatter = 0,
	_speech_disabled_by_talk,
	_speech_disabled_by_shout,
	NUMBER_OF_SPEECH_DISABLED_REASONS
};

enum
{
	_find_actor_mode_same_team = 0,
	_find_actor_mode_friend,
	_find_actor_mode_enemy,
	NUMBER_OF_FIND_ACTOR_MODES
};

#define FIND_ACTOR_WITNESS_DISTANCE 18.0f
#define FIND_ACTOR_FRIEND_DISTANCE 10.0f
#define FIND_ACTOR_ENEMY_DISTANCE 12.0f
#define FIND_ACTOR_REPLY_DISTANCE 9.0f

enum
{
	_participant_rejected_swarm = 0,
	_participant_rejected_wrong_type,
	_participant_rejected_already_conversing,
	_participant_rejected_nowhere_near_player,
	_participant_rejected_selection,
	_participant_rejected_not_near_player,
	_participant_rejected_no_dialogue_match,
	NUMBER_OF_PARTICIPANT_REJECTION_REASONS
};

/* ---------- macros */

#define SECONDS_PER_TICK (1.0f / TICKS_PER_SECOND)

/* ---------- types */

struct dialogue_usage
{
	short communication_type;
	short communication_priority;
	short vocalization_type;
	long animation_type;
	short protagonist_type;
	short protagonist_look_priority;
	short recipient_look_direction;
	short recipient_look_priority;
	real weight;
	real repeat_delay;
	short flags;
	short required_group;
	short required_hostility;
	short required_enemy_status;
	short required_subject_race;
	short required_cause_race;
	short required_damage;
};

struct reply_usage
{
	short original_vocalization_type;
	short original_damage_category;
	short protagonist_type;
	short vocalization_type;
	short animation_type;
	short communication_priority;
	word flags;
	real chance;
	real player_chance;
	real delay_time;
	real repeat_delay;
	bool (*reply_filter)(long original_unit_index, ai_information_packet *communication, long reply_actor_index);
};

struct dialogue_event_status
{
	long last_time_spoken;
	long disable_until_time;
};

struct communication_possibility
{
	real weight;
	bool force;
	bool spoken_by_player;
	short vocalization_type;
	short unit_speech_priority;
	short animation_type;
	short speech_play_type;
	short play_delay;
	short notification_delay;
	long protagonist_unit_index;
	long protagonist_actor_index;
	long target_unit_index;
	long preselected_reply_actor_index;
	short protagonist_look_priority;
	short recipient_look_priority;
	short recipient_look_type;
	ai_information_look_data recipient_look_data;
	long sound_definition_index;
	short dialogue_index;
};

/* ---------- prototypes */

static long ai_communication_find_actor_to_reply_to_player(long unit_index, long target_unit_index, short vocalization_type, short damage_category, real *reply_rating_reference);
static void actor_reset_idle_vocalization_timer(long actor_index);
static bool reply_filter_close(long original_unit_index, ai_information_packet *communication, long reply_actor_index);
static bool reply_filter_not_close(long original_unit_index, ai_information_packet *communication, long reply_actor_index);
static bool reply_filter_searching(long original_unit_index, ai_information_packet *communication, long reply_actor_index);
static bool reply_filter_same_platoon(long original_unit_index, ai_information_packet *communication, long reply_actor_index);
static bool reply_filter_fighting(long original_unit_index, ai_information_packet *communication, long reply_actor_index);
static bool reply_filter_fighting_close(long original_unit_index, ai_information_packet *communication, long reply_actor_index);
static bool reply_filter_same_target(long original_unit_index, ai_information_packet *communication, long reply_actor_index);
static bool reply_filter_no_certain_target(long original_unit_index, ai_information_packet *communication, long reply_actor_index);
static bool reply_filter_flee_leader(long original_unit_index, ai_information_packet *communication, long reply_actor_index);
static short ai_communication_consider_speech(long unit_index, short communication_priority, short speech_priority, short delay_ticks, bool allow_vocalization_lookup, bool allow_recent_disabling, short *vocalization_type, real *weight, long *sound_definition_index_reference, char *debugstring);
static void ai_communication_update_speech_timers(long unit_index, short priority, short vocalization_type, short dialogue_type_index, short reply_table_index);
static real ai_communication_actor_talk_weight(long actor_index, long subject_unit_index, real_point3d *subject_point, long cause_unit_index, real_point3d *cause_point, real stimulus_range, short ai_communication_type, short ai_communication_priority, short unit_speech_priority, short vocalization_type, short animation_type, short flags);
static long ai_communication_find_specific_actor_to_talk(long ai_index, long subject_unit_index, long cause_unit_index, real max_distance, short ai_communication_type, short ai_communication_priority, short unit_speech_priority, short vocalization_type, short animation_type, short flags);
static long ai_communication_find_global_actor_to_talk(short team_index, short find_actor_mode, long subject_unit_index, long cause_unit_index, real max_distance, short ai_communication_type, short ai_communication_priority, short unit_speech_priority, short vocalization_type, short animation_type, short flags);
static void ai_communication_look_secondary_at_unit(long actor_index, short type, short priority, long look_unit_index, long prop_index);
static bool ai_conversation_begin(long conversation_index, bool *continue_trying);
static long ai_conversation_new(short conversation_definition_index, bool scripted);
static bool ai_conversation_find_participant(long conversation_index, short participant_index, bool *found_specific_unit_reference, bool *try_alternate_reference, bool *success_with_better_player_rating_reference, real *best_distance_reference);

/* ---------- globals */

static short const communication_speech_priorities[NUMBER_OF_AI_COMMUNICATION_PRIORITIES] =
{
	_unit_speech_none,
	_unit_speech_talk,
	_unit_speech_talk,
	_unit_speech_talk,
	_unit_speech_communicate,
	_unit_speech_shout,
	_unit_speech_shout,
	_unit_speech_exclamation
};

static real const communication_notification_delays[NUMBER_OF_AI_COMMUNICATION_PRIORITIES] =
{
	0.5f,
	0.5f,
	0.5f,
	0.5f,
	0.5f,
	0.5f,
	0.5f,
	0.3f
};

static short const communication_protagonist_default_look_priorities[NUMBER_OF_AI_COMMUNICATION_PRIORITIES] =
{
	_secondary_look_priority_none,
	_secondary_look_priority_aim,
	_secondary_look_priority_aim,
	_secondary_look_priority_turn_and_aim,
	_secondary_look_priority_stop_and_aim,
	_secondary_look_priority_stop_and_aim,
	_secondary_look_priority_stop_and_aim,
	_secondary_look_priority_aim
};

static short const communication_recipient_default_look_priorities[NUMBER_OF_AI_COMMUNICATION_PRIORITIES] =
{
	_secondary_look_priority_none,
	_secondary_look_priority_idle_aim,
	_secondary_look_priority_idle_aim,
	_secondary_look_priority_aim,
	_secondary_look_priority_turn_and_aim,
	_secondary_look_priority_turn_and_aim,
	_secondary_look_priority_stop_and_aim,
	_secondary_look_priority_aim
};

static short const communication_player_speaking_priorities[NUMBER_OF_AI_COMMUNICATION_PRIORITIES] =
{
	_ai_communication_priority_none,
	_ai_communication_priority_chatter,
	_ai_communication_priority_talk,
	_ai_communication_priority_communicate,
	_ai_communication_priority_communicate,
	_ai_communication_priority_yell,
	_ai_communication_priority_yell,
	_ai_communication_priority_exclaim
};

static short const communication_unit_prefer_silent_time = 2 * TICKS_PER_SECOND;

static real const communication_timer_tolerances[NUMBER_OF_AI_COMMUNICATION_PRIORITIES][NUMBER_OF_COMMUNICATION_RATINGS][NUMBER_OF_COMMUNICATION_TIMERS] =
{
	{ { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f } },
	{ { 4.0f, 4.5f, 2.5f, 2.0f, 0.0f }, { 5.0f, 5.0f, 3.0f, 2.5f, 0.0f } },
	{ { 3.0f, 3.5f, 2.0f, 1.5f, 0.0f }, { 4.5f, 4.5f, 2.5f, 2.0f, 0.0f } },
	{ { 0.3f, 1.0f, 1.0f, 1.0f, 0.8f }, { 1.0f, 2.0f, 1.5f, 1.5f, 0.3f } },
	{ { 0.0f, 0.5f, 0.5f, 0.5f, 1.3f }, { 0.2f, 1.0f, 1.0f, 1.0f, 0.8f } },
	{ { 0.0f, 0.0f, 1.0f, 1.0f, 1.5f }, { 0.0f, 0.0f, 1.5f, 1.5f, 1.0f } },
	{ { 0.0f, 0.0f, 0.5f, 0.0f, 1.5f }, { 0.0f, 0.0f, 0.5f, 0.0f, 1.5f } },
	{ { 0.0f, 0.0f, 0.5f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.5f, 0.0f, 0.0f } }
};

static real const communication_play_delays[NUMBER_OF_COMMUNICATION_PROTAGONIST_TYPES] =
{
	0.0f,
	0.5f,
	0.8f,
	0.5f,
	0.8f
};

static short const communication_player_additional_delay = TICKS_PER_SECOND;
static short const communication_overlap_time_modifier = (3 * TICKS_PER_SECOND) / 2;
static short const communication_timeout_low_priority_modifier = TICKS_PER_SECOND;
static short const communication_repeat_selection_time = 30 * TICKS_PER_SECOND;
static real const communication_player_absolute_range = 30.0f;
static real const communication_player_ideal_range_min = 3.0f;
static real const communication_player_ideal_range_max = 15.0f;
static real const communication_player_ideal_fov = 0.70710677f;
static real const communication_player_rating_low_priority = 2.0f;

static dialogue_usage const global_dialogue_table[] =
{
	{ _ai_communication_death, _ai_communication_priority_talk, _vocalization_killed_friend, NONE, _comm_protagonist_cause, _secondary_look_priority_stop_and_aim, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, _comm_hostility_friend, NONE, NONE, NONE, NONE },
	{ _ai_communication_death, _ai_communication_priority_yell, _vocalization_killed_friend_player, NONE, _comm_protagonist_cause, _secondary_look_priority_stop_and_aim, _comm_look_direction_target, _secondary_look_priority_stop_and_aim, 20.0f, 0.0f, FLAG(_dialogue_usage_force_bit) | FLAG(_dialogue_usage_override_scripted_bit), NONE, _comm_hostility_friend, NONE, _race_player, NONE, NONE },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_killed_enemy, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, FLAG(_dialogue_usage_player_bit), NONE, _comm_hostility_enemy, NONE, NONE, NONE, NONE },
	{ _ai_communication_death, _ai_communication_priority_yell, _vocalization_killed_enemy_player, NONE, _comm_protagonist_cause, _secondary_look_priority_stop_and_aim, _comm_look_direction_target, _secondary_look_priority_stop_and_aim, 20.0f, 0.0f, FLAG(_dialogue_usage_force_bit) | FLAG(_dialogue_usage_player_bit) | FLAG(_dialogue_usage_override_scripted_bit), NONE, _comm_hostility_enemy, NONE, _race_player, NONE, NONE },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_killed_enemy_covenant, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, FLAG(_dialogue_usage_player_bit), NONE, _comm_hostility_enemy, NONE, _race_covenant, NONE, NONE },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_killed_enemy_floodcombat, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 40.0f, 0.0f, FLAG(_dialogue_usage_player_bit), NONE, _comm_hostility_enemy, NONE, _race_floodcombat, NONE, NONE },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_killed_enemy_floodcarrier, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 40.0f, 0.0f, FLAG(_dialogue_usage_player_bit), NONE, _comm_hostility_enemy, NONE, _race_floodcarrier, NONE, NONE },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_killed_enemy_sentinel, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 40.0f, 0.0f, FLAG(_dialogue_usage_player_bit), NONE, _comm_hostility_enemy, NONE, _race_sentinel, NONE, NONE },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_killed_enemy_bullet, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 10.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_bullet },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_killed_enemy_plasma, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 10.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_plasma },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_killed_enemy_needler, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_needle },
	{ _ai_communication_death, _ai_communication_priority_talk, _vocalization_killed_enemy_sniper, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 20.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_sniper },
	{ _ai_communication_death, _ai_communication_priority_talk, _vocalization_killed_enemy_grenade, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 20.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_grenade },
	{ _ai_communication_death, _ai_communication_priority_talk, _vocalization_killed_enemy_explosion, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 20.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_highexplosive },
	{ _ai_communication_death, _ai_communication_priority_talk, _vocalization_killed_enemy_melee, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 20.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_melee },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_killed_enemy_flame, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 20.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_flame },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_killed_enemy_shotgun, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 20.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_shotgun },
	{ _ai_communication_death, _ai_communication_priority_talk, _vocalization_killed_enemy_vehicle, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 30.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_vehicle },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_killed_enemy_mountedweapon, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 30.0f, 10.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_mountedweapon },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_friend_died, NONE, _comm_protagonist_friend, _secondary_look_priority_default, _comm_look_direction_target, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_death, _ai_communication_priority_yell, _vocalization_friend_player_died, NONE, _comm_protagonist_friend, _secondary_look_priority_stop_and_aim, _comm_look_direction_target, _secondary_look_priority_stop_and_aim, 15.0f, 0.0f, FLAG(_dialogue_usage_force_bit) | FLAG(_dialogue_usage_override_scripted_bit), NONE, NONE, NONE, _race_player, NONE, NONE },
	{ _ai_communication_death, _ai_communication_priority_talk, _vocalization_friend_killed_by_friend, NONE, _comm_protagonist_friend, _secondary_look_priority_turn_and_aim, _comm_look_direction_subject, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, _comm_hostility_friend, NONE, NONE, NONE, NONE },
	{ _ai_communication_death, _ai_communication_priority_communicate, _vocalization_friend_killed_by_friend_player, NONE, _comm_protagonist_friend, _secondary_look_priority_stop_and_aim, _comm_look_direction_target, _secondary_look_priority_turn_and_aim, 20.0f, 0.0f, FLAG(_dialogue_usage_force_bit) | FLAG(_dialogue_usage_override_scripted_bit), NONE, _comm_hostility_friend, NONE, NONE, _race_player, NONE },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_friend_killed_by_enemy, NONE, _comm_protagonist_friend, _secondary_look_priority_default, _comm_look_direction_target, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, NONE },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_friend_killed_by_enemy_player, NONE, _comm_protagonist_friend, _secondary_look_priority_default, _comm_look_direction_target, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, _race_player, NONE },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_friend_killed_by_covenant, NONE, _comm_protagonist_friend, _secondary_look_priority_default, _comm_look_direction_target, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, _race_covenant, NONE },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_friend_killed_by_flood, NONE, _comm_protagonist_friend, _secondary_look_priority_default, _comm_look_direction_target, _secondary_look_priority_default, 40.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, _race_flood, NONE },
	{ _ai_communication_death, _ai_communication_priority_chatter, _vocalization_friend_killed_by_sentinel, NONE, _comm_protagonist_friend, _secondary_look_priority_default, _comm_look_direction_target, _secondary_look_priority_default, 40.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, _race_sentinel, NONE },
	{ _ai_communication_death, _ai_communication_priority_shout, _vocalization_friend_betrayed, NONE, _comm_protagonist_friend, _secondary_look_priority_stop_and_aim, _comm_look_direction_target, _secondary_look_priority_stop_and_aim, 30.0f, 0.0f, FLAG(_dialogue_usage_force_bit), NONE, _comm_hostility_traitor, NONE, NONE, NONE, NONE },
	{ _ai_communication_killing_spree, _ai_communication_priority_communicate, _vocalization_killing_spree, NONE, _comm_protagonist_subject, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 30.0f, 0.0f, FLAG(_dialogue_usage_player_bit), NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_damage, _ai_communication_priority_talk, _vocalization_shot_friend, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, _comm_hostility_friend, NONE, NONE, NONE, NONE },
	{ _ai_communication_damage, _ai_communication_priority_talk, _vocalization_shot_friend_player, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, FLAG(_dialogue_usage_force_bit), NONE, _comm_hostility_friend, NONE, _race_player, NONE, NONE },
	{ _ai_communication_damage, _ai_communication_priority_talk, _vocalization_hurt_friend, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_target, _secondary_look_priority_default, 10.0f, 0.0f, FLAG(_dialogue_usage_player_bit), NONE, _comm_hostility_friend, NONE, NONE, NONE, NONE },
	{ _ai_communication_damage, _ai_communication_priority_talk, _vocalization_hurt_friend_player, NONE, _comm_protagonist_subject, _secondary_look_priority_stop_and_aim, _comm_look_direction_target, _secondary_look_priority_default, 10.0f, 5.0f, 0, NONE, _comm_hostility_friend, NONE, NONE, _race_player, NONE },
	{ _ai_communication_hurt, _ai_communication_priority_filler, _vocalization_shot_enemy, NONE, _comm_protagonist_cause, _secondary_look_priority_default, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 10.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, NONE },
	{ _ai_communication_hurt, _ai_communication_priority_chatter, _vocalization_hurt_enemy, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 10.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, NONE },
	{ _ai_communication_hurt, _ai_communication_priority_chatter, _vocalization_hurt_enemy_bullet, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 10.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_bullet },
	{ _ai_communication_hurt, _ai_communication_priority_chatter, _vocalization_hurt_enemy_needler, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 10.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_needle },
	{ _ai_communication_hurt, _ai_communication_priority_chatter, _vocalization_hurt_enemy_plasma, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 10.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_plasma },
	{ _ai_communication_hurt, _ai_communication_priority_talk, _vocalization_hurt_enemy_sniper, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_none, _secondary_look_priority_none, 20.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_sniper },
	{ _ai_communication_hurt, _ai_communication_priority_chatter, _vocalization_hurt_enemy_explosion, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_none, _secondary_look_priority_none, 20.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_highexplosive },
	{ _ai_communication_hurt, _ai_communication_priority_talk, _vocalization_hurt_enemy_melee, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_none, _secondary_look_priority_none, 20.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_melee },
	{ _ai_communication_hurt, _ai_communication_priority_chatter, _vocalization_hurt_enemy_flame, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_none, _secondary_look_priority_none, 20.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_flame },
	{ _ai_communication_hurt, _ai_communication_priority_chatter, _vocalization_hurt_enemy_shotgun, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_none, _secondary_look_priority_none, 20.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_shotgun },
	{ _ai_communication_hurt, _ai_communication_priority_talk, _vocalization_hurt_enemy_vehicle, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_none, _secondary_look_priority_none, 30.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_vehicle },
	{ _ai_communication_hurt, _ai_communication_priority_chatter, _vocalization_hurt_enemy_mountedweapon, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_none, _secondary_look_priority_none, 30.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, _damage_category_mountedweapon },
	{ _ai_communication_sighted_enemy, _ai_communication_priority_shout, _vocalization_sighted_enemy_new, _string_id_warn, _comm_protagonist_subject, _secondary_look_priority_stop_and_aim, _comm_look_direction_target, _secondary_look_priority_stop_and_aim, 10.0f, 10.0f, 0, NONE, NONE, _comm_enemy_never, NONE, NONE, NONE },
	{ _ai_communication_sighted_enemy, _ai_communication_priority_shout, _vocalization_sighted_enemy_recent, _string_id_warn, _comm_protagonist_subject, _secondary_look_priority_stop_and_aim, _comm_look_direction_target, _secondary_look_priority_stop_and_aim, 10.0f, 25.0f, 0, NONE, NONE, _comm_enemy_lost, NONE, NONE, NONE },
	{ _ai_communication_found_enemy, _ai_communication_priority_shout, _vocalization_sighted_enemy_searching, _string_id_warn, _comm_protagonist_subject, _secondary_look_priority_stop_and_aim, _comm_look_direction_target, _secondary_look_priority_stop_and_aim, 10.0f, 25.0f, 0, NONE, NONE, _comm_enemy_lost, NONE, NONE, NONE },
	{ _ai_communication_unexpected_enemy, _ai_communication_priority_talk, _vocalization_unexpected_enemy, NONE, _comm_protagonist_subject, _secondary_look_priority_stop_and_aim, _comm_look_direction_target, _secondary_look_priority_aim, 10.0f, 8.0f, FLAG(_dialogue_usage_lookup_bit), NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_found_dead_friend, _ai_communication_priority_shout, _vocalization_dead_friend_found, NONE, _comm_protagonist_subject, _secondary_look_priority_stop_and_aim, _comm_look_direction_target, _secondary_look_priority_stop_and_aim, 10.0f, 20.0f, 0, NONE, NONE, _comm_enemy_not_dangerous, NONE, NONE, NONE },
	{ _ai_communication_allegiance_changed, _ai_communication_priority_yell, _vocalization_allegiance_broken, NONE, _comm_protagonist_subject, _secondary_look_priority_stop_and_aim, _comm_look_direction_target, _secondary_look_priority_stop_and_aim, 10.0f, 0.0f, FLAG(_dialogue_usage_immediate_notify_bit) | FLAG(_dialogue_usage_override_scripted_bit), NONE, _comm_hostility_traitor, NONE, NONE, NONE, NONE },
	{ _ai_communication_allegiance_changed, _ai_communication_priority_communicate, _vocalization_allegiance_reformed, NONE, _comm_protagonist_subject, _secondary_look_priority_stop_and_aim, _comm_look_direction_target, _secondary_look_priority_aim, 10.0f, 0.0f, FLAG(_dialogue_usage_override_scripted_bit), NONE, _comm_hostility_friend, NONE, NONE, NONE, NONE },
	{ _ai_communication_sighted_friend_player, _ai_communication_priority_communicate, _vocalization_sighted_friend_player, _string_id_warn, _comm_protagonist_subject, _secondary_look_priority_stop_and_aim, _comm_look_direction_target, _secondary_look_priority_turn_and_aim, 10.0f, 15.0f, 0, NONE, NONE, _comm_enemy_not_dangerous, NONE, NONE, NONE },
	{ _ai_communication_lost_contact, _ai_communication_priority_communicate, _vocalization_lost_contact, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 20.0f, 0, NONE, NONE, _comm_enemy_not_visible, NONE, NONE, NONE },
	{ _ai_communication_lost_contact, _ai_communication_priority_communicate, _vocalization_alert_lost_contact, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_protagonist, _secondary_look_priority_default, 15.0f, 20.0f, 0, _comm_group_extended, NONE, _comm_enemy_not_visible, NONE, NONE, NONE },
	{ _ai_communication_alert_noncombat, _ai_communication_priority_communicate, _vocalization_alert_noncombat, NONE, _comm_protagonist_subject, _secondary_look_priority_aim, _comm_look_direction_protagonist, _secondary_look_priority_turn_and_aim, 10.0f, 20.0f, 0, NONE, NONE, _comm_enemy_lost, NONE, NONE, NONE },
	{ _ai_communication_blocked, _ai_communication_priority_chatter, _vocalization_blocked, _string_id_signal_move, _comm_protagonist_subject, _secondary_look_priority_aim, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, _comm_group_tactical, NONE, NONE, NONE, NONE, _damage_category_none },
	{ _ai_communication_search_start, _ai_communication_priority_talk, _vocalization_search_start, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 8.0f, 0, _comm_group_extended, NONE, _comm_enemy_not_visible, NONE, NONE, NONE },
	{ _ai_communication_search_query, _ai_communication_priority_talk, _vocalization_search_query, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 25.0f, 0, _comm_group_extended, NONE, _comm_enemy_not_visible, NONE, NONE, NONE },
	{ _ai_communication_search_report, _ai_communication_priority_talk, _vocalization_search_report, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 25.0f, 0, _comm_group_extended, NONE, _comm_enemy_not_visible, NONE, NONE, NONE },
	{ _ai_communication_search_abandon, _ai_communication_priority_talk, _vocalization_search_abandon, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 8.0f, 0, _comm_group_extended, NONE, _comm_enemy_not_visible, NONE, NONE, NONE },
	{ _ai_communication_search_group_abandon, _ai_communication_priority_communicate, _vocalization_search_group_abandon, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, _comm_group_extended, NONE, _comm_enemy_not_visible, NONE, NONE, NONE },
	{ _ai_communication_uncover_start, _ai_communication_priority_talk, _vocalization_uncover_start, _string_id_signal_attack, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 30.0f, 0, _comm_group_tactical, NONE, _comm_enemy_not_visible, NONE, NONE, NONE },
	{ _ai_communication_cover, _ai_communication_priority_chatter, _vocalization_cover, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 30.0f, 0, _comm_group_tactical, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_advance, _ai_communication_priority_communicate, _vocalization_advance, _string_id_signal_attack, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_retreat, _ai_communication_priority_communicate, _vocalization_retreat, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_shooting, _ai_communication_priority_filler, _vocalization_shooting, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 10.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_shooting_vehicle, _ai_communication_priority_filler, _vocalization_shooting_vehicle, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 20.0f, 10.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_shooting_berserk, _ai_communication_priority_chatter, _vocalization_shooting_berserk, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 20.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_shooting_group, _ai_communication_priority_chatter, _vocalization_shooting_group, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_shooting_traitor, _ai_communication_priority_filler, _vocalization_shooting_traitor, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 30.0f, 10.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_flee, _ai_communication_priority_talk, _vocalization_flee, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_flee_leader_died, _ai_communication_priority_communicate, _vocalization_flee_leader_died, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_flee_idle, _ai_communication_priority_talk, _vocalization_idle_flee, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_attempted_flee, _ai_communication_priority_chatter, _vocalization_attempted_flee, NONE, _comm_protagonist_subject, _secondary_look_priority_aim, _comm_look_direction_protagonist, _secondary_look_priority_turn_and_aim, 10.0f, 10.0f, 0, _comm_group_tactical, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_hiding_finished, _ai_communication_priority_talk, _vocalization_hiding_finished, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 30.0f, 0, _comm_group_tactical, NONE, _comm_enemy_not_visible, NONE, NONE, NONE },
	{ _ai_communication_vehicle_entry, _ai_communication_priority_talk, _vocalization_vehicle_entry, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 10.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_vehicle_exit, _ai_communication_priority_talk, _vocalization_vehicle_exit, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 10.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_vehicle_woohoo, _ai_communication_priority_chatter, _vocalization_vehicle_woohoo, _string_id_celebrate, _comm_protagonist_friend, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 25.0f, FLAG(_dialogue_usage_same_vehicle_bit) | FLAG(_dialogue_usage_allow_subject_bit), NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_vehicle_scared, _ai_communication_priority_chatter, _vocalization_vehicle_scared, _string_id_panic, _comm_protagonist_friend, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 25.0f, FLAG(_dialogue_usage_same_vehicle_bit) | FLAG(_dialogue_usage_allow_subject_bit), NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_vehicle_falling, _ai_communication_priority_exclaim, _vocalization_scream_fear, _string_id_panic, _comm_protagonist_friend, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 0.0f, FLAG(_dialogue_usage_same_vehicle_bit) | FLAG(_dialogue_usage_allow_subject_bit), NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_grenade_sighted, _ai_communication_priority_talk, _vocalization_grenade_sighted, NONE, _comm_protagonist_subject, _secondary_look_priority_stop_and_aim, _comm_look_direction_danger, _secondary_look_priority_stop_and_aim, 10.0f, 4.0f, 0, _comm_group_extended, _comm_hostility_enemy, NONE, NONE, NONE, NONE },
	{ _ai_communication_grenade_startle, _ai_communication_priority_talk, _vocalization_grenade_startle, NONE, _comm_protagonist_subject, _secondary_look_priority_stop_and_aim, _comm_look_direction_danger, _secondary_look_priority_stop_and_aim, 10.0f, 4.0f, 0, NONE, NONE, _comm_enemy_not_dangerous, NONE, NONE, NONE },
	{ _ai_communication_grenade_danger, _ai_communication_priority_shout, _vocalization_grenade_danger_enemy, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_danger, _secondary_look_priority_turn_and_aim, 10.0f, 4.0f, 0, _comm_group_extended, _comm_hostility_enemy, NONE, NONE, NONE, NONE },
	{ _ai_communication_grenade_danger, _ai_communication_priority_shout, _vocalization_grenade_danger_friend, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_danger, _secondary_look_priority_turn_and_aim, 10.0f, 0.0f, 0, _comm_group_extended, _comm_hostility_friend, NONE, NONE, NONE, NONE },
	{ _ai_communication_grenade_danger, _ai_communication_priority_yell, _vocalization_grenade_danger_self, NONE, _comm_protagonist_subject, _secondary_look_priority_stop_and_aim, _comm_look_direction_danger, _secondary_look_priority_turn_and_aim, 10.0f, 0.0f, 0, NONE, _comm_hostility_self, NONE, NONE, NONE, NONE },
	{ _ai_communication_surprise, _ai_communication_priority_exclaim, _vocalization_surprise, NONE, _comm_protagonist_subject, _secondary_look_priority_stop_and_aim, _comm_look_direction_protagonist, _secondary_look_priority_aim, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_berserk, _ai_communication_priority_exclaim, _vocalization_berserk, NONE, _comm_protagonist_subject, _secondary_look_priority_aim, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_melee, _ai_communication_priority_exclaim, _vocalization_melee, NONE, _comm_protagonist_subject, _secondary_look_priority_aim, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_grenade_throwing, _ai_communication_priority_exclaim, _vocalization_grenade_throwing, NONE, _comm_protagonist_subject, _secondary_look_priority_aim, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_dive, _ai_communication_priority_exclaim, _vocalization_dive, NONE, _comm_protagonist_subject, _secondary_look_priority_aim, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_leap, _ai_communication_priority_exclaim, _vocalization_leap, NONE, _comm_protagonist_subject, _secondary_look_priority_aim, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_falling_to_death, _ai_communication_priority_exclaim, _vocalization_scream_fear, NONE, _comm_protagonist_subject, _secondary_look_priority_aim, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_postcombat_alone, _ai_communication_priority_talk, _vocalization_postcombat_alone, NONE, _comm_protagonist_subject, _secondary_look_priority_turn_and_aim, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_postcombat_unscathed, _ai_communication_priority_talk, _vocalization_postcombat_unscathed, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_postcombat_wounded, _ai_communication_priority_talk, _vocalization_postcombat_wounded, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_postcombat_massacre, _ai_communication_priority_talk, _vocalization_postcombat_massacre, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_postcombat_triumph, _ai_communication_priority_talk, _vocalization_postcombat_triumph, NONE, _comm_protagonist_subject, _secondary_look_priority_none, _comm_look_direction_none, _secondary_look_priority_none, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_postcombat_check_enemy, _ai_communication_priority_talk, _vocalization_check_body_enemy, NONE, _comm_protagonist_subject, _secondary_look_priority_aim, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, _comm_hostility_enemy, NONE, NONE, NONE, NONE },
	{ _ai_communication_postcombat_check_friend, _ai_communication_priority_talk, _vocalization_check_body_friend, NONE, _comm_protagonist_subject, _secondary_look_priority_aim, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, _comm_hostility_friend, NONE, NONE, NONE, NONE },
	{ _ai_communication_postcombat_shoot_corpse, _ai_communication_priority_talk, _vocalization_shoot_corpse, NONE, _comm_protagonist_subject, _secondary_look_priority_aim, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ _ai_communication_postcombat_shoot_corpse, _ai_communication_priority_yell, _vocalization_shoot_corpse_player, NONE, _comm_protagonist_subject, _secondary_look_priority_aim, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, FLAG(_dialogue_usage_force_bit), NONE, NONE, NONE, NONE, _race_player, NONE },
	{ _ai_communication_postcombat_celebrate, _ai_communication_priority_talk, _vocalization_celebrate, NONE, _comm_protagonist_subject, _secondary_look_priority_aim, _comm_look_direction_protagonist, _secondary_look_priority_default, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE, 0.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE }
};

static reply_usage const global_reply_table[] =
{
	{ _vocalization_killing_spree, NONE, _comm_protagonist_friend, _vocalization_player_killing_spree_comment, NONE, _ai_communication_priority_chatter, 0, 0.0f, 1.0f, 0.7f, 30.0f, reply_filter_close },
	{ _vocalization_killed_enemy, _damage_category_bullet, _comm_protagonist_friend, _vocalization_player_kill_bullet_comment, NONE, _ai_communication_priority_chatter, 0, 0.0f, 0.5f, 0.7f, 60.0f, reply_filter_close },
	{ _vocalization_killed_enemy, _damage_category_needle, _comm_protagonist_friend, _vocalization_player_kill_needler_comment, NONE, _ai_communication_priority_chatter, 0, 0.0f, 0.6f, 0.7f, 60.0f, reply_filter_close },
	{ _vocalization_killed_enemy, _damage_category_plasma, _comm_protagonist_friend, _vocalization_player_kill_plasma_comment, NONE, _ai_communication_priority_chatter, 0, 0.0f, 0.6f, 0.7f, 60.0f, reply_filter_close },
	{ _vocalization_killed_enemy, _damage_category_sniper, _comm_protagonist_friend, _vocalization_player_kill_sniper_comment, NONE, _ai_communication_priority_chatter, 0, 0.0f, 0.8f, 0.7f, 60.0f, reply_filter_close },
	{ _vocalization_killed_enemy, _damage_category_grenade, _comm_protagonist_friend, _vocalization_player_kill_grenade_comment, NONE, _ai_communication_priority_chatter, 0, 0.5f, 0.9f, 0.7f, 60.0f, reply_filter_close },
	{ _vocalization_killed_enemy, _damage_category_highexplosive, _comm_protagonist_friend, _vocalization_player_kill_explosion_comment, NONE, _ai_communication_priority_chatter, 0, 0.0f, 1.0f, 0.7f, 60.0f, reply_filter_close },
	{ _vocalization_killed_enemy, _damage_category_melee, _comm_protagonist_friend, _vocalization_player_kill_melee_comment, NONE, _ai_communication_priority_chatter, 0, 0.0f, 1.0f, 0.7f, 60.0f, reply_filter_close },
	{ _vocalization_killed_enemy, _damage_category_flame, _comm_protagonist_friend, _vocalization_player_kill_flame_comment, NONE, _ai_communication_priority_chatter, 0, 0.0f, 0.9f, 0.7f, 60.0f, reply_filter_close },
	{ _vocalization_killed_enemy, _damage_category_shotgun, _comm_protagonist_friend, _vocalization_player_kill_shotgun_comment, NONE, _ai_communication_priority_chatter, 0, 0.0f, 0.6f, 0.7f, 60.0f, reply_filter_close },
	{ _vocalization_killed_enemy, _damage_category_vehicle, _comm_protagonist_friend, _vocalization_player_kill_vehicle_comment, NONE, _ai_communication_priority_chatter, 0, 0.0f, 0.8f, 0.7f, 60.0f, reply_filter_close },
	{ _vocalization_killed_enemy, _damage_category_mountedweapon, _comm_protagonist_friend, _vocalization_player_kill_mountedweapon_comment, NONE, _ai_communication_priority_chatter, 0, 0.0f, 1.0f, 0.7f, 60.0f, reply_filter_close },
	{ _vocalization_killed_enemy_player, NONE, _comm_protagonist_friend, _vocalization_killed_enemy_player_comment, NONE, _ai_communication_priority_communicate, FLAG(_reply_usage_override_scripted_bit), 1.0f, 1.0f, 0.3f, 0.0f, reply_filter_close },
	{ _vocalization_killed_enemy_covenant, NONE, _comm_protagonist_friend, _vocalization_killed_enemy_covenant_comment, NONE, _ai_communication_priority_chatter, 0, 0.8f, 0.6f, 0.5f, 30.0f, reply_filter_close },
	{ _vocalization_killed_enemy_floodcombat, NONE, _comm_protagonist_friend, _vocalization_killed_enemy_floodcombat_comment, NONE, _ai_communication_priority_chatter, 0, 0.8f, 0.6f, 0.5f, 20.0f, reply_filter_close },
	{ _vocalization_killed_enemy_floodcarrier, NONE, _comm_protagonist_friend, _vocalization_killed_enemy_floodcarrier_comment, NONE, _ai_communication_priority_chatter, 0, 0.8f, 0.6f, 0.5f, 20.0f, reply_filter_close },
	{ _vocalization_killed_enemy_sentinel, NONE, _comm_protagonist_friend, _vocalization_killed_enemy_sentinel_comment, NONE, _ai_communication_priority_chatter, 0, 0.8f, 0.6f, 0.5f, 20.0f, reply_filter_close },
	{ _vocalization_killed_enemy, NONE, _comm_protagonist_friend, _vocalization_killed_enemy_comment, NONE, _ai_communication_priority_chatter, 0, 0.6f, 0.4f, 0.5f, 30.0f, reply_filter_close },
	{ _vocalization_killed_enemy, NONE, _comm_protagonist_friend, _vocalization_player_kill_comment, NONE, _ai_communication_priority_chatter, 0, 0.0f, 0.4f, 0.7f, 40.0f, reply_filter_close },
	{ _vocalization_shot_enemy, NONE, _comm_protagonist_friend, _vocalization_shot_enemy_comment, NONE, _ai_communication_priority_filler, 0, 0.8f, 0.0f, 0.7f, 20.0f, NULL },
	{ _vocalization_hurt_enemy, NONE, _comm_protagonist_enemy, _vocalization_hurt_enemy_reply, NONE, _ai_communication_priority_filler, 0, 0.8f, 0.0f, 0.7f, 20.0f, NULL },
	{ _vocalization_hurt_enemy, NONE, _comm_protagonist_friend, _vocalization_hurt_enemy_comment, NONE, _ai_communication_priority_filler, 0, 0.8f, 0.0f, 0.7f, 20.0f, NULL },
	{ _vocalization_killed_friend_player, NONE, _comm_protagonist_friend, _vocalization_killed_friend_player_comment, NONE, _ai_communication_priority_communicate, FLAG(_reply_usage_override_scripted_bit), 1.0f, 0.0f, 0.3f, 0.0f, reply_filter_close },
	{ _vocalization_killed_friend, NONE, _comm_protagonist_friend, _vocalization_killed_friend_comment, NONE, _ai_communication_priority_talk, 0, 0.7f, 0.0f, 0.3f, 20.0f, reply_filter_close },
	{ _vocalization_hurt_friend, NONE, _comm_protagonist_target, _vocalization_hurt_friend_reply, NONE, _ai_communication_priority_chatter, 0, 0.7f, 0.4f, 0.5f, 20.0f, NULL },
	{ _vocalization_sighted_enemy_new, NONE, _comm_protagonist_friend, _vocalization_sighted_enemy_near_reply, NONE, _ai_communication_priority_talk, 0, 0.8f, 0.0f, 0.7f, 20.0f, reply_filter_close },
	{ _vocalization_sighted_enemy_new, NONE, _comm_protagonist_friend, _vocalization_sighted_enemy_far_reply, NONE, _ai_communication_priority_talk, 0, 0.8f, 0.0f, 0.7f, 20.0f, reply_filter_not_close },
	{ _vocalization_sighted_enemy_recent, NONE, _comm_protagonist_friend, _vocalization_sighted_enemy_near_reply, NONE, _ai_communication_priority_talk, 0, 0.8f, 0.0f, 0.7f, 20.0f, reply_filter_close },
	{ _vocalization_sighted_enemy_recent, NONE, _comm_protagonist_friend, _vocalization_sighted_enemy_far_reply, NONE, _ai_communication_priority_talk, 0, 0.8f, 0.0f, 0.7f, 20.0f, reply_filter_not_close },
	{ _vocalization_sighted_enemy_searching, NONE, _comm_protagonist_friend, _vocalization_sighted_enemy_near_reply, NONE, _ai_communication_priority_talk, 0, 0.8f, 0.0f, 0.7f, 20.0f, reply_filter_close },
	{ _vocalization_sighted_enemy_searching, NONE, _comm_protagonist_friend, _vocalization_sighted_enemy_far_reply, NONE, _ai_communication_priority_talk, 0, 0.8f, 0.0f, 0.7f, 20.0f, reply_filter_not_close },
	{ _vocalization_alert_noncombat, NONE, _comm_protagonist_target, _vocalization_alert_noncombat_reply, NONE, _ai_communication_priority_talk, 0, 0.7f, 0.0f, 0.5f, 15.0f, NULL },
	{ _vocalization_alert_lost_contact, NONE, _comm_protagonist_friend, _vocalization_alert_lost_contact_reply, NONE, _ai_communication_priority_talk, 0, 0.7f, 0.0f, 0.5f, 30.0f, reply_filter_no_certain_target },
	{ _vocalization_blocked, NONE, _comm_protagonist_target, _vocalization_blocked_reply, NONE, _ai_communication_priority_talk, 0, 0.5f, 0.0f, 0.5f, 20.0f, NULL },
	{ _vocalization_search_query, NONE, _comm_protagonist_friend, _vocalization_search_query_reply, NONE, _ai_communication_priority_talk, 0, 1.0f, 0.0f, 0.3f, 20.0f, reply_filter_searching },
	{ _vocalization_uncover_start, NONE, _comm_protagonist_friend, _vocalization_uncover_start_reply, NONE, _ai_communication_priority_talk, 0, 1.0f, 0.0f, 0.3f, 20.0f, reply_filter_same_target },
	{ _vocalization_advance, NONE, _comm_protagonist_friend, _vocalization_advance_reply, NONE, _ai_communication_priority_communicate, 0, 0.7f, 0.0f, 0.7f, 20.0f, reply_filter_same_platoon },
	{ _vocalization_retreat, NONE, _comm_protagonist_friend, _vocalization_retreat_reply, NONE, _ai_communication_priority_communicate, 0, 0.7f, 0.0f, 0.7f, 20.0f, reply_filter_same_platoon },
	{ _vocalization_flee, NONE, _comm_protagonist_friend, _vocalization_flee_reply, NONE, _ai_communication_priority_talk, 0, 0.5f, 0.0f, 0.7f, 30.0f, reply_filter_fighting_close },
	{ _vocalization_flee, NONE, _comm_protagonist_enemy, _vocalization_taunt, NONE, _ai_communication_priority_talk, 0, 0.5f, 0.0f, 0.7f, 30.0f, reply_filter_fighting },
	{ _vocalization_flee_leader_died, NONE, _comm_protagonist_enemy, _vocalization_taunt, NONE, _ai_communication_priority_talk, 0, 0.5f, 0.0f, 0.7f, 30.0f, reply_filter_fighting },
	{ _vocalization_attempted_flee, NONE, _comm_protagonist_friend, _vocalization_attempted_flee_reply, NONE, _ai_communication_priority_talk, 0, 0.5f, 0.0f, 0.7f, 20.0f, reply_filter_flee_leader },
	{ _vocalization_postcombat_wounded, NONE, _comm_protagonist_friend, _vocalization_postcombat_wounded_reply, NONE, _ai_communication_priority_talk, 0, 0.8f, 0.0f, 0.5f, 0.0f, NULL },
	{ _vocalization_postcombat_massacre, NONE, _comm_protagonist_friend, _vocalization_postcombat_massacre_reply, NONE, _ai_communication_priority_talk, 0, 0.8f, 0.0f, 0.5f, 0.0f, NULL },
	{ _vocalization_postcombat_triumph, NONE, _comm_protagonist_friend, _vocalization_postcombat_triumph_reply, NONE, _ai_communication_priority_talk, 0, 0.8f, 0.0f, 0.5f, 0.0f, NULL },
	{ NONE, NONE, NONE, NONE, NONE, NONE, 0, 0.0f, 0.0f, 0.0f, 0.0f, NULL }
};

char const *global_communication_priority_names[NUMBER_OF_AI_COMMUNICATION_PRIORITIES] =
{
	"none",
	"filler",
	"chatter",
	"talk",
	"communicate",
	"shout",
	"yell",
	"exclaim"
};

char const *global_communication_team_names[NUMBER_OF_AI_COMMUNICATION_TEAMS][2] =
{
	{ "human", "HUM" },
	{ "covenant", "COV" }
};

char const *global_communication_type_names[NUMBER_OF_AI_COMMUNICATION_TYPES] =
{
	"death",
	"killing_spree",
	"hurt",
	"damage",
	"sighted_enemy",
	"found_enemy",
	"unexpected_enemy",
	"found_dead_friend",
	"allegiance_changed",
	"grenade_throwing",
	"grenade_startle",
	"grenade_sighted",
	"grenade_danger",
	"lost_contact",
	"blocked",
	"alert_noncombat",
	"search_start",
	"search_query",
	"search_report",
	"search_abandon",
	"search_group_abandon",
	"uncover_start",
	"advance",
	"retreat",
	"cover",
	"sighted_friend_player",
	"shooting",
	"shooting_vehicle",
	"shooting_berserk",
	"shooting_group",
	"shooting_traitor",
	"flee",
	"flee_leader_died",
	"flee_idle",
	"attempted_flee",
	"hiding_finished",
	"vehicle_entry",
	"vehicle_exit",
	"vehicle_woohoo",
	"vehicle_scared",
	"vehicle_falling",
	"surprise",
	"berserk",
	"melee",
	"dive",
	"uncover_exclamation",
	"falling",
	"leap",
	"postcombat_alone",
	"postcombat_unscathed",
	"postcombat_wounded",
	"postcombat_massacre",
	"postcombat_triumph",
	"postcombat_check_enemy",
	"postcombat_check_friend",
	"postcombat_shoot_corpse",
	"postcombat_celebrate"
};

short global_dialogue_event_count = 0;
dialogue_event_status *global_dialogue_events = NULL;
short global_reply_event_count = 0;
dialogue_event_status *global_reply_events = NULL;

short global_communication_table_indices[NUMBER_OF_AI_COMMUNICATION_TYPES];
s_data_array *conversation_data;

/* ---------- code */

void ai_communication_initialize(void)
{
	dialogue_usage const *dialogue;
	reply_usage const *reply;
	short communication_type;

	global_dialogue_event_count = 0;

	for (dialogue = global_dialogue_table; dialogue->communication_type != NONE; dialogue++)
	{
		global_dialogue_event_count++;
	}

	if (!global_dialogue_events)
	{
		global_dialogue_events = (dialogue_event_status *)game_state_malloc(
			"ai communication dialogue",
			NULL,
			NUMBER_OF_AI_COMMUNICATION_TEAMS * global_dialogue_event_count * sizeof(*global_dialogue_events));
		match_vassert(THIS_FILE, 655, global_dialogue_events, "ai_communication_initialize: unable to allocate comm dialogue status table");
	}

	global_reply_event_count = 0;

	for (reply = global_reply_table; reply->original_vocalization_type != NONE; reply++)
	{
		global_reply_event_count++;
	}

	if (!global_reply_events)
	{
		global_reply_events = (dialogue_event_status *)game_state_malloc(
			"ai communication replies",
			NULL,
			NUMBER_OF_AI_COMMUNICATION_TEAMS * global_reply_event_count * sizeof(*global_reply_events));
		match_vassert(THIS_FILE, 668, global_reply_events, "ai_communication_initialize: unable to allocate comm reply status table");
	}

	for (communication_type = 0; communication_type < NUMBER_OF_AI_COMMUNICATION_TYPES; communication_type++)
	{
		short dialogue_index;

		global_communication_table_indices[communication_type] = NONE;

		for (dialogue_index = 0, dialogue = global_dialogue_table; dialogue->communication_type != NONE; dialogue++, dialogue_index++)
		{
			if (dialogue->communication_type == communication_type)
			{
				global_communication_table_indices[communication_type] = dialogue_index;
				break;
			}
		}
	}

	conversation_data = game_state_data_new("ai conversation", MAXIMUM_CONVERSATIONS_IN_GAME, sizeof(conversation_datum));
	match_assert(THIS_FILE, 689, conversation_data);
}

void ai_communication_dispose(void)
{
}

void ai_communication_initialize_for_new_map(void)
{
	short event_index;

	ai_globals->dialogue_triggers_enabled = true;
	csmemset(ai_globals->last_chatter_time, 0, sizeof(ai_globals->last_chatter_time));
	csmemset(ai_globals->last_talk_time, 0, sizeof(ai_globals->last_talk_time));
	csmemset(ai_globals->last_shout_time, 0, sizeof(ai_globals->last_shout_time));

	for (event_index = 0; event_index < NUMBER_OF_AI_COMMUNICATION_TEAMS * global_dialogue_event_count; event_index++)
	{
		global_dialogue_events[event_index].disable_until_time = NONE;
		global_dialogue_events[event_index].last_time_spoken = NONE;
	}

	for (event_index = 0; event_index < NUMBER_OF_AI_COMMUNICATION_TEAMS * global_reply_event_count; event_index++)
	{
		global_reply_events[event_index].disable_until_time = NONE;
		global_reply_events[event_index].last_time_spoken = NONE;
	}

	ai_globals->recent_conversation_count = 0;
	ai_globals->recent_conversation_next_index = 0;
	csmemset(ai_globals->recent_conversations, 0, sizeof(ai_globals->recent_conversations));
	data_make_valid(conversation_data);
}

void ai_communication_dispose_from_old_map(void)
{
	data_make_invalid(conversation_data);
}

char const *ai_communication_get_type_name(short communication_type)
{
	char const *name = "<error>";

	if (communication_type >= 0 && communication_type < NUMBER_OF_AI_COMMUNICATION_TYPES)
	{
		name = global_communication_type_names[communication_type];
	}

	return name;
}

short ai_communication_get_type_by_name(char const *name)
{
	short communication_type;
	short result = NONE;

	for (communication_type = 0; communication_type < NUMBER_OF_AI_COMMUNICATION_TYPES; communication_type++)
	{
		if (!strcmp(global_communication_type_names[communication_type], name))
		{
			result = communication_type;
		}
	}

	return result;
}

void ai_communication_packet_new(ai_information_packet *information)
{
	match_assert(THIS_FILE, 777, information);
	csmemset(information, 0, sizeof(*information));
	information->target_unit_index = NONE;
	information->communication_type = NONE;
	information->dialogue_type_index = NONE;
	information->damage_category = NONE;
}

void ai_communication_event(short communication_type, long subject_unit_index, long cause_unit_index, short hostility, short damage_type, ai_information_data *information_data)
{
	communication_possibility possibilities[MAXIMUM_COMMUNICATION_POSSIBILITIES];
	dialogue_usage const *dialogue;
	short dialogue_index;
	char printbuffer[1024];
	char silent_printbuffer[1024];
	long current_time = game_time_get();
	bool spoken = false;
	short num_possibilities = 0;
	real total_possibility_weight = 0.0f;
	bool forced_possibilities = false;
	short time_since_shout[NUMBER_OF_AI_COMMUNICATION_TEAMS];
	short time_since_talk[NUMBER_OF_AI_COMMUNICATION_TEAMS];
	short time_since_chatter[NUMBER_OF_AI_COMMUNICATION_TEAMS];
	real seconds_since_shout[NUMBER_OF_AI_COMMUNICATION_TEAMS];
	real seconds_since_talk[NUMBER_OF_AI_COMMUNICATION_TEAMS];
	real seconds_since_chatter[NUMBER_OF_AI_COMMUNICATION_TEAMS];
	short speech_disabled_reason[NUMBER_OF_AI_COMMUNICATION_TEAMS][NUMBER_OF_AI_COMMUNICATION_PRIORITIES][NUMBER_OF_COMMUNICATION_RATINGS];
	bool enemy_status_enabled[NUMBER_OF_COMMUNICATION_ENEMY_STATUS_TYPES];
	bool hostility_enabled[NUMBER_OF_AI_COMMUNICATION_HOSTILITIES];
	bool subject_comm_groups_enabled[NUMBER_OF_COMMUNICATION_GROUP_TYPES];
	bool cause_comm_groups_enabled[NUMBER_OF_COMMUNICATION_GROUP_TYPES];
	bool speech_disabled[NUMBER_OF_AI_COMMUNICATION_TEAMS][NUMBER_OF_AI_COMMUNICATION_PRIORITIES][NUMBER_OF_COMMUNICATION_RATINGS];
	short speech_enable_after_ticks[NUMBER_OF_AI_COMMUNICATION_TEAMS][NUMBER_OF_AI_COMMUNICATION_PRIORITIES][NUMBER_OF_COMMUNICATION_RATINGS];
	long subject_squad_index = NONE;
	squad_datum *subject_squad = NULL;
	long subject_actor_index = NONE;
	unit_datum *subject_unit = NULL;
	actor_datum *subject_actor = NULL;
	long cause_actor_index = NONE;
	unit_datum *cause_unit = NULL;
	actor_datum *cause_actor = NULL;
	long friend_actor_index = NONE;
	long enemy_actor_index = NONE;
	short subject_team_index = NONE;
	short cause_team_index = NONE;
	short subject_race = _race_none;
	short cause_race = _race_none;
	bool must_find_friend = true;
	bool must_find_enemy = true;
	bool skip_print = false;
	bool by_player = false;
	bool any_filtered_dialogue = false;
	bool any_relevant_dialogue = false;

	match_assert(THIS_FILE, 851, NUMBEROF(global_communication_type_names) == NUMBER_OF_AI_COMMUNICATION_TYPES);
	match_assert(THIS_FILE, 854, (communication_type >= 0) && (communication_type < NUMBER_OF_AI_COMMUNICATION_TYPES));

	if (hostility == NONE)
	{
		hostility = _comm_hostility_none;
	}

	if (damage_type == NONE)
	{
		damage_type = _damage_category_none;
	}

	for (short group_index = 0; group_index < NUMBER_OF_COMMUNICATION_GROUP_TYPES; group_index++)
	{
		subject_comm_groups_enabled[group_index] = false;
		cause_comm_groups_enabled[group_index] = false;
	}

	if (subject_unit_index != NONE)
	{
		subject_unit = unit_get(subject_unit_index);
		subject_actor_index = subject_unit->unit.actor_index;
		subject_team_index = subject_unit->object.owner_team_index;
		subject_race = ai_get_race_from_team_index(subject_team_index);

		if (subject_actor_index != NONE)
		{
			subject_actor = actor_get(subject_actor_index);
			subject_squad_index = subject_actor->meta.squad_index;
			subject_race = actor_type_get_race(subject_actor->meta.type);

			if (subject_actor->situation.close_friends > 0)
			{
				subject_comm_groups_enabled[_comm_group_extended] = true;
				subject_comm_groups_enabled[_comm_group_tactical] = true;
			}
			else if (subject_actor->situation.area_friends > 0)
			{
				subject_comm_groups_enabled[_comm_group_extended] = true;
				subject_comm_groups_enabled[_comm_group_tactical] = false;
			}

			if (subject_squad_index != NONE)
			{
				subject_squad = DATUM_GET(squad_data, subject_squad_index, squad_datum);
			}
		}
		else if (subject_unit->unit.player_index != NONE)
		{
			subject_race = _race_player;
		}
	}

	if (cause_unit_index != NONE)
	{
		cause_unit = unit_get(cause_unit_index);
		cause_actor_index = cause_unit->unit.actor_index;
		cause_team_index = cause_unit->object.owner_team_index;
		cause_race = ai_get_race_from_team_index(cause_team_index);

		if (cause_actor_index != NONE)
		{
			cause_actor = actor_get(cause_actor_index);
			cause_race = actor_type_get_race(cause_actor->meta.type);

			if (cause_actor->situation.close_friends > 0)
			{
				cause_comm_groups_enabled[_comm_group_extended] = true;
				cause_comm_groups_enabled[_comm_group_tactical] = true;
			}
			else if (cause_actor->situation.area_friends > 0)
			{
				cause_comm_groups_enabled[_comm_group_extended] = true;
				cause_comm_groups_enabled[_comm_group_tactical] = false;
			}
		}
		else if (cause_unit->unit.player_index != NONE)
		{
			cause_race = _race_player;
		}
	}

	if (subject_unit && cause_unit && subject_team_index != cause_team_index && game_team_is_ally(subject_team_index, cause_team_index))
	{
		bool betrayal_incident = false;
		bool observed = false;

		if (communication_type == _ai_communication_death)
		{
			if (hostility == _comm_hostility_enemy)
			{
				betrayal_incident = true;
				observed = true;
			}
			else
			{
				if (subject_squad)
				{
					betrayal_incident = subject_squad->enemy_traitor || subject_squad->enemy_visible_timer == NONE || subject_squad->enemy_visible_timer >= 9 * TICKS_PER_SECOND;
				}

				friend_actor_index = ai_communication_find_global_actor_to_talk(
					subject_team_index,
					_find_actor_mode_same_team,
					subject_unit_index,
					cause_unit_index,
					FIND_ACTOR_WITNESS_DISTANCE,
					communication_type,
					_ai_communication_priority_yell,
					NONE,
					NONE,
					NONE,
					0);

				if (friend_actor_index != NONE)
				{
					must_find_friend = false;
					observed = true;
				}

				switch (damage_type)
				{
				case _damage_category_grenade:
				case _damage_category_highexplosive:
				case _damage_category_vehicle:
					if (!betrayal_incident)
					{
						observed = false;
					}
					break;
				}

				if (damage_type == _damage_category_grenade)
				{
					betrayal_incident = false;
				}
			}

			if (betrayal_incident)
			{
				hostility = _comm_hostility_traitor;
			}

			if (ai_debug.print_allegiance)
			{
				console_printf("incident between teams %s and %s: %s, %s",
					global_campaign_team_names[subject_team_index],
					global_campaign_team_names[cause_team_index],
					betrayal_incident ? "betrayal" : "accident",
					observed ? "observed" : "unobserved");
			}

			if (observed)
			{
				bool notify_immediately = false;
				bool broken = game_allegiance_incident(
					cause_team_index,
					subject_team_index,
					betrayal_incident ? _allegiance_incident_betrayal : _allegiance_incident_accident,
					&notify_immediately);

				if (notify_immediately)
				{
					ai_handle_allegiance_broken_notification(cause_team_index, subject_team_index, broken);
				}

				if (ai_debug.print_allegiance && !broken)
				{
					short threshold;
					short incidents = game_allegiance_get_incidents(cause_team_index, subject_team_index, &threshold);

					console_printf("allegiance %s, %d incidents (threshold %d)",
						broken ? "broken" : "still holds",
						incidents,
						(threshold == NONE) ? 999 : threshold);
				}
			}
		}

		if (game_team_is_enemy(subject_team_index, cause_team_index))
		{
			hostility = _comm_hostility_traitor;
		}
	}

	if (ai_debug.print_communication)
	{
		char hostility_chars[NUMBER_OF_AI_COMMUNICATION_HOSTILITIES] = { 'n', 's', 'f', 'e', 't' };

		sprintf(printbuffer, "%s-%c ", global_communication_type_names[communication_type], hostility_chars[hostility]);
		csstrupr(printbuffer);
		strcpy(silent_printbuffer, "");
	}

	if (!subject_actor)
	{
		short status_index;

		for (status_index = 0; status_index < NUMBER_OF_COMMUNICATION_ENEMY_STATUS_TYPES; status_index++)
		{
			enemy_status_enabled[status_index] = true;
		}
	}
	else if (!subject_squad)
	{
		enemy_status_enabled[_comm_enemy_never] = !subject_actor->target.any_target_ever;
		enemy_status_enabled[_comm_enemy_dead] = !subject_actor->target.target_really_alive && subject_actor->target.since_any_target_visible_timer != NONE;
		enemy_status_enabled[_comm_enemy_lost] = subject_actor->target.target_prop_index == NONE || subject_actor->target.since_any_target_visible_timer == NONE || subject_actor->target.since_any_target_visible_timer >= 6 * TICKS_PER_SECOND;
		enemy_status_enabled[_comm_enemy_not_visible] = subject_actor->state.combat_status < _actor_combat_status_definite &&
			(subject_actor->target.since_any_target_visible_timer == NONE || subject_actor->target.since_any_target_visible_timer >= (5 * TICKS_PER_SECOND) / 2) &&
			(subject_actor->target.target_really_alive || subject_actor->state.combat_status > _actor_combat_status_idle);
		enemy_status_enabled[_comm_enemy_not_dangerous] = subject_actor->state.combat_status < _actor_combat_status_dangerous;
		enemy_status_enabled[_comm_enemy_visible] = target_get_prop_class(subject_actor) >= _prop_class_visible_enemy && subject_actor->target.target_really_alive;
	}
	else
	{
		enemy_status_enabled[_comm_enemy_never] = !subject_actor->target.any_target_ever;
		enemy_status_enabled[_comm_enemy_dead] = subject_squad->enemy_visible_timer != NONE && !subject_squad->enemy_alive;
		enemy_status_enabled[_comm_enemy_lost] = (subject_squad->enemy_visible_timer == NONE || subject_squad->enemy_visible_timer >= 6 * TICKS_PER_SECOND) && subject_squad->enemy_alive;
		enemy_status_enabled[_comm_enemy_not_visible] = subject_actor->state.combat_status < _actor_combat_status_definite &&
			(subject_squad->enemy_visible_timer == NONE || subject_squad->enemy_visible_timer >= (5 * TICKS_PER_SECOND) / 2) &&
			(subject_squad->enemy_alive || subject_actor->state.combat_status > _actor_combat_status_idle);
		enemy_status_enabled[_comm_enemy_not_dangerous] = subject_actor->state.combat_status < _actor_combat_status_dangerous &&
			(subject_squad->enemy_visible_timer == NONE || subject_squad->enemy_visible_timer >= (5 * TICKS_PER_SECOND) / 2);
		enemy_status_enabled[_comm_enemy_visible] = subject_squad->enemy_visible && subject_squad->enemy_alive;
	}

	csmemset(hostility_enabled, 0, sizeof(hostility_enabled));

	if (hostility != NONE)
	{
		hostility_enabled[hostility] = true;

		if (hostility == _comm_hostility_traitor)
		{
			hostility_enabled[_comm_hostility_enemy] = true;
		}
	}

	csmemset(speech_disabled_reason, NONE, sizeof(speech_disabled_reason));
	csmemset(speech_disabled, 0, sizeof(speech_disabled));
	csmemset(speech_enable_after_ticks, 0, sizeof(speech_enable_after_ticks));

	for (short team_index = 0; team_index < NUMBER_OF_AI_COMMUNICATION_TEAMS; team_index++)
	{
		short priority;

		time_since_shout[team_index] = (short)MAX(0, current_time - ai_globals->last_shout_time[team_index]);
		time_since_talk[team_index] = (short)MAX(0, current_time - ai_globals->last_talk_time[team_index]);
		time_since_chatter[team_index] = (short)MAX(0, current_time - ai_globals->last_chatter_time[team_index]);
		seconds_since_shout[team_index] = time_since_shout[team_index] * SECONDS_PER_TICK;
		seconds_since_talk[team_index] = time_since_talk[team_index] * SECONDS_PER_TICK;
		seconds_since_chatter[team_index] = time_since_chatter[team_index] * SECONDS_PER_TICK;
		speech_disabled[team_index][_ai_communication_priority_none][_communication_rating_normal] = true;
		speech_disabled[team_index][_ai_communication_priority_none][_communication_rating_low] = true;

		for (priority = _ai_communication_priority_filler; priority <= _ai_communication_priority_shout; priority++)
		{
			short rating;

			for (rating = 0; rating < NUMBER_OF_COMMUNICATION_RATINGS; rating++)
			{
				bool disabled = false;
				short enable_after = 0;
				short disabled_reason = NONE;

				if (communication_timer_tolerances[priority][rating][_communication_timer_chatter] > 0.0f)
				{
					short chatter_ticks = (short)(communication_timer_tolerances[priority][rating][_communication_timer_chatter] * TICKS_PER_SECOND - time_since_chatter[team_index]);

					if (chatter_ticks > 0)
					{
						disabled = true;
						disabled_reason = _speech_disabled_by_chatter;
						enable_after = MAX(enable_after, chatter_ticks);
					}
				}

				if (communication_timer_tolerances[priority][rating][_communication_timer_talk] > 0.0f)
				{
					short talk_ticks = (short)(communication_timer_tolerances[priority][rating][_communication_timer_talk] * TICKS_PER_SECOND - time_since_talk[team_index]);

					if (talk_ticks > 0)
					{
						disabled = true;
						disabled_reason = _speech_disabled_by_talk;
						enable_after = MAX(enable_after, talk_ticks);
					}
				}

				if (communication_timer_tolerances[priority][rating][_communication_timer_shout] > 0.0f)
				{
					short shout_ticks = (short)(communication_timer_tolerances[priority][rating][_communication_timer_shout] * TICKS_PER_SECOND - time_since_shout[team_index]);

					if (shout_ticks > 0)
					{
						disabled = true;
						disabled_reason = _speech_disabled_by_shout;
						enable_after = MAX(enable_after, shout_ticks);
					}
				}

				if (disabled &&
					communication_timer_tolerances[priority][rating][_communication_timer_overlap] > 0.0f &&
					speech_enable_after_ticks[team_index][priority][rating] < communication_timer_tolerances[priority][rating][_communication_timer_overlap] * TICKS_PER_SECOND)
				{
					disabled = false;
				}

				speech_disabled[team_index][priority][rating] = disabled;
				speech_enable_after_ticks[team_index][priority][rating] = enable_after;
				speech_disabled_reason[team_index][priority][rating] = disabled_reason;
			}
		}
	}

	if (!ai_globals->dialogue_triggers_enabled)
	{
		if (ai_debug.print_communication)
		{
			strcat(printbuffer, "DISABLED");

			if (!skip_print)
			{
				error(_error_silent, printbuffer);
			}
		}

		return;
	}

	dialogue_index = global_communication_table_indices[communication_type];

	if (!game_is_networked() && BIT_VECTOR_TEST_FLAG(ai_debug.communication_suppress_flags, communication_type))
	{
		dialogue_index = NONE;
		skip_print = true;
	}
	else
	{
		skip_print = BIT_VECTOR_TEST_FLAG(ai_debug.communication_ignore_flags, communication_type);
	}

	if (ai_debug.communication_focus_enable)
	{
		skip_print = true;
	}

	if (dialogue_index != NONE)
	{
		match_assert(THIS_FILE, 1225, (dialogue_index >= 0) && (dialogue_index < global_dialogue_event_count));

		for (dialogue = &global_dialogue_table[dialogue_index]; dialogue->communication_type == communication_type; dialogue++, dialogue_index++)
		{
			short communication_priority = dialogue->communication_priority;

			if (ai_debug.communication_focus_enable && BIT_VECTOR_TEST_FLAG(ai_debug.vocalization_focus_flags, dialogue->vocalization_type))
			{
				skip_print = false;
			}

			if (dialogue->required_hostility != NONE && !hostility_enabled[dialogue->required_hostility])
			{
				if (ai_debug.print_communication)
				{
					char const *hostility_names[] = { "none", "self", "friend", "enemy", "traitor" };
					match_assert(THIS_FILE, 1245, NUMBEROF(hostility_names) == NUMBER_OF_AI_COMMUNICATION_HOSTILITIES);

					strcat(silent_printbuffer, csprintf(
						temporary,
						"[%s/%d host-%s] ",
						dialogue_get_vocalization_name(dialogue->vocalization_type, true),
						dialogue_index,
						hostility_names[dialogue->required_hostility]));
				}

				any_filtered_dialogue = true;
				continue;
			}

			if (game_sound_scripted_dialog_is_playing() && dialogue->communication_priority < _ai_communication_priority_yell && !TEST_FLAG(dialogue->flags, _dialogue_usage_override_scripted_bit))
			{
				if (ai_debug.print_communication)
				{
					strcat(silent_printbuffer, "[scripted-override] ");
				}

				any_filtered_dialogue = true;
				continue;
			}

			if (dialogue->required_enemy_status != NONE && !enemy_status_enabled[dialogue->required_enemy_status])
			{
				if (ai_debug.print_communication)
				{
					char const *status_names[] = { "never", "dead", "lost", "notvis", "nodanger", "vis" };
					match_assert(THIS_FILE, 1273, NUMBEROF(status_names) == NUMBER_OF_COMMUNICATION_ENEMY_STATUS_TYPES);

					strcat(silent_printbuffer, csprintf(
						temporary,
						"[%s/%d status-%s] ",
						dialogue_get_vocalization_name(dialogue->vocalization_type, true),
						dialogue_index,
						status_names[dialogue->required_enemy_status]));
				}

				any_filtered_dialogue = true;
				continue;
			}

			if (dialogue->required_subject_race != NONE && (subject_unit_index == NONE || !(dialogue->required_subject_race & subject_race)))
			{
				if (ai_debug.print_communication)
				{
					strcat(silent_printbuffer, csprintf(
						temporary,
						"[%s/%d nosubrace] ",
						dialogue_get_vocalization_name(dialogue->vocalization_type, true),
						dialogue_index));
				}

				any_filtered_dialogue = true;
				continue;
			}

			if (dialogue->required_cause_race != NONE && (cause_unit_index == NONE || !(dialogue->required_cause_race & cause_race)))
			{
				if (ai_debug.print_communication)
				{
					strcat(silent_printbuffer, csprintf(
						temporary,
						"[%s/%d nocausrace] ",
						dialogue_get_vocalization_name(dialogue->vocalization_type, true),
						dialogue_index));
				}

				any_filtered_dialogue = true;
				continue;
			}

			if (dialogue->required_damage != NONE && dialogue->required_damage != damage_type)
			{
				if (ai_debug.print_communication)
				{
					strcat(silent_printbuffer, csprintf(
						temporary,
						"[%s/%d nodmg] ",
						dialogue_get_vocalization_name(dialogue->vocalization_type, true),
						dialogue_index));
				}

				any_filtered_dialogue = true;
				continue;
			}

			{
				short unit_speech_priority;
				long protagonist_actor_index;
				long protagonist_unit_index;
				actor_datum *protagonist_actor;
				long target_unit_index;
				short recipient_look_type;
				ai_information_look_data recipient_look_data;
				short protagonist_look_priority;
				short recipient_look_priority;
				bool *group_restrictions;
				bool low_rating;
				bool spoken_by_player;
				long preselected_reply_actor_index;
				short play_delay;
				short notification_delay;
				short enable_after_delay;
				real player_rating;
				real recently_selected_rating;
				real reply_rating;
				char classificationbuf[256];

				unit_speech_priority = communication_speech_priorities[communication_priority];
				protagonist_actor_index = NONE;
				protagonist_unit_index = NONE;
				protagonist_actor = NULL;
				target_unit_index = NONE;
				recipient_look_type = _ai_information_look_none;
				protagonist_look_priority = _secondary_look_priority_none;
				recipient_look_priority = _secondary_look_priority_none;
				group_restrictions = NULL;
				spoken_by_player = false;
				preselected_reply_actor_index = NONE;
				enable_after_delay = 0;
				recently_selected_rating = 1.0f;
				reply_rating = 1.0f;
				strcpy(classificationbuf, "<err>");

				switch (dialogue->protagonist_type)
				{
				case _comm_protagonist_subject:
					group_restrictions = subject_comm_groups_enabled;
					protagonist_unit_index = subject_unit_index;
					protagonist_actor_index = subject_actor_index;
					protagonist_actor = subject_actor;
					target_unit_index = cause_unit_index;
					break;
				case _comm_protagonist_cause:
					group_restrictions = cause_comm_groups_enabled;
					protagonist_unit_index = cause_unit_index;
					protagonist_actor_index = cause_actor_index;
					protagonist_actor = cause_actor;
					target_unit_index = subject_unit_index;
					break;
				case _comm_protagonist_friend:
					target_unit_index = cause_unit_index;

					if (must_find_friend)
					{
						short flags = 0;

						SET_FLAG(flags, _find_actor_allow_lookup_bit, TEST_FLAG(dialogue->flags, _dialogue_usage_lookup_bit));
						SET_FLAG(flags, _find_actor_near_to_players_bit, true);
						SET_FLAG(flags, _find_actor_same_vehicle_bit, TEST_FLAG(dialogue->flags, _dialogue_usage_same_vehicle_bit));
						SET_FLAG(flags, _find_actor_allow_subject_bit, TEST_FLAG(dialogue->flags, _dialogue_usage_allow_subject_bit));
						SET_FLAG(flags, _find_actor_allow_cause_bit, true);

						if (subject_squad_index != NONE)
						{
							friend_actor_index = ai_communication_find_specific_actor_to_talk(
								DATUM_INDEX_TO_ABSOLUTE_INDEX(subject_squad_index),
								subject_unit_index,
								cause_unit_index,
								FIND_ACTOR_FRIEND_DISTANCE,
								communication_type,
								communication_priority,
								unit_speech_priority,
								dialogue->vocalization_type,
								dialogue->animation_type,
								flags);
						}
						else
						{
							friend_actor_index = ai_communication_find_global_actor_to_talk(
								subject_team_index,
								_find_actor_mode_friend,
								subject_unit_index,
								cause_unit_index,
								FIND_ACTOR_FRIEND_DISTANCE,
								communication_type,
								communication_priority,
								unit_speech_priority,
								dialogue->vocalization_type,
								dialogue->animation_type,
								flags);
						}

						must_find_friend = false;
					}

					protagonist_actor_index = friend_actor_index;

					if (protagonist_actor_index != NONE)
					{
						protagonist_actor = actor_get(protagonist_actor_index);
						protagonist_unit_index = protagonist_actor->meta.unit_index;
					}
					break;
				case _comm_protagonist_enemy:
					target_unit_index = cause_unit_index;

					if (must_find_enemy)
					{
						short flags = 0;

						SET_FLAG(flags, _find_actor_allow_lookup_bit, TEST_FLAG(dialogue->flags, _dialogue_usage_lookup_bit));
						SET_FLAG(flags, _find_actor_near_to_players_bit, true);
						SET_FLAG(flags, _find_actor_same_vehicle_bit, TEST_FLAG(dialogue->flags, _dialogue_usage_same_vehicle_bit));
						SET_FLAG(flags, _find_actor_allow_subject_bit, TEST_FLAG(dialogue->flags, _dialogue_usage_allow_subject_bit));
						enemy_actor_index = ai_communication_find_global_actor_to_talk(
							subject_team_index,
							_find_actor_mode_enemy,
							subject_unit_index,
							cause_unit_index,
							FIND_ACTOR_ENEMY_DISTANCE,
							communication_type,
							communication_priority,
							unit_speech_priority,
							dialogue->vocalization_type,
							dialogue->animation_type,
							flags);
						must_find_enemy = false;
					}

					protagonist_actor_index = enemy_actor_index;

					if (protagonist_actor_index != NONE)
					{
						protagonist_actor = actor_get(protagonist_actor_index);
						protagonist_unit_index = protagonist_actor->meta.unit_index;
					}
					break;
				default:
					match_halt(THIS_FILE, 1434);
				}

				{
					bool no_unit = false;

					if (protagonist_unit_index == NONE)
					{
						no_unit = true;
					}
					else
					{
						unit_datum *protagonist_unit = unit_get(protagonist_unit_index);

						if (TEST_FLAG(protagonist_unit->object.damage_flags, _object_dead_bit))
						{
							no_unit = true;
						}
						else if (protagonist_unit->object.type == _object_type_vehicle)
						{
							no_unit = true;
						}
						else if (protagonist_unit->unit.player_index != NONE && protagonist_unit->unit.actor_index == NONE)
						{
							if (TEST_FLAG(dialogue->flags, _dialogue_usage_player_bit))
							{
								spoken_by_player = true;
								by_player = true;
							}
							else
							{
								no_unit = true;
							}
						}
					}

					if (protagonist_actor && protagonist_actor->state.mode == _actor_mode_braindead)
					{
						no_unit = true;
					}

					if (no_unit)
					{
						if (ai_debug.print_communication)
						{
							char protagonist_code = (dialogue->protagonist_type == _comm_protagonist_subject) ? 's' :
								(dialogue->protagonist_type == _comm_protagonist_cause) ? 'c' :
								(dialogue->protagonist_type == _comm_protagonist_friend) ? 'f' :
								(dialogue->protagonist_type == _comm_protagonist_enemy) ? 'e' : '?';

							strcat(printbuffer, csprintf(
								temporary,
								"[%s/%d nounit-%c] ",
								dialogue_get_vocalization_name(dialogue->vocalization_type, true),
								dialogue_index,
								protagonist_code));
						}

						any_relevant_dialogue = true;
						continue;
					}
				}

				if (spoken_by_player)
				{
					preselected_reply_actor_index = ai_communication_find_actor_to_reply_to_player(
						protagonist_unit_index,
						target_unit_index,
						dialogue->vocalization_type,
						damage_type,
						&reply_rating);

					if (protagonist_unit_index == subject_unit_index)
					{
						must_find_friend = false;
						friend_actor_index = preselected_reply_actor_index;
					}

					if (preselected_reply_actor_index == NONE)
					{
						if (ai_debug.print_communication)
						{
							strcat(printbuffer, csprintf(
								temporary,
								"[%s/%d noplyreply] ",
								dialogue_get_vocalization_name(dialogue->vocalization_type, true),
								dialogue_index));
						}

						any_relevant_dialogue = true;
						continue;
					}
				}

				if (dialogue->required_group != NONE && group_restrictions && !group_restrictions[dialogue->required_group])
				{
					if (ai_debug.print_communication)
					{
						char group_code = (dialogue->required_group == _comm_group_extended) ? 'e' :
							(dialogue->required_group == _comm_group_tactical) ? 't' : '?';

						strcat(printbuffer, csprintf(
							temporary,
							"[%s/%d nogrp-%c] ",
							dialogue_get_vocalization_name(dialogue->vocalization_type, true),
							dialogue_index,
							group_code));
					}

					any_relevant_dialogue = true;
					continue;
				}

				if (spoken_by_player)
				{
					communication_priority = communication_player_speaking_priorities[communication_priority];
					low_rating = false;
					player_rating = 2.0f;
					strcpy(classificationbuf, "player");
				}
				else
				{
					short communication_team;

					player_rating = ai_communication_get_player_rating(protagonist_unit_index, true, NULL, NULL);

					if (player_rating == 0.0f)
					{
						if (ai_debug.print_communication)
						{
							strcat(printbuffer, csprintf(
								temporary,
								"[%s/%d 0-playrat] ",
								dialogue_get_vocalization_name(dialogue->vocalization_type, true),
								dialogue_index));
						}

						any_relevant_dialogue = true;
						continue;
					}

					low_rating = player_rating < communication_player_rating_low_priority;
					communication_team = (protagonist_actor_index == NONE) ? NONE : actor_communication_team(protagonist_actor_index);

					if (communication_team == NONE)
					{
						strcpy(classificationbuf, "unteamed");
					}
					else
					{
						match_assert(THIS_FILE, 1587,
							(communication_team >= 0) &&
							(communication_team < NUMBER_OF_AI_COMMUNICATION_TEAMS));
						match_assert(THIS_FILE, 1590,
							(communication_priority > _ai_communication_priority_none) &&
							(communication_priority < NUMBER_OF_AI_COMMUNICATION_PRIORITIES));

						sprintf(
							classificationbuf,
							"%s-%c%c%c%s",
							global_communication_team_names[communication_team][1],
							global_communication_priority_names[communication_priority][0],
							global_communication_priority_names[communication_priority][1],
							global_communication_priority_names[communication_priority][2],
							low_rating ? "-lo" : "-hi");

						if (speech_disabled[communication_team][communication_priority][low_rating])
						{
							match_assert(THIS_FILE, 1601, communication_priority < _ai_communication_priority_yell);

							if (ai_debug.print_communication)
							{
								char disabled_reasonbuf[512];

								if (speech_disabled_reason[communication_team][communication_priority][low_rating] == _speech_disabled_by_chatter)
								{
									sprintf(
										disabled_reasonbuf,
										"chat:%.1f<%.1f",
										seconds_since_chatter[communication_team],
										communication_timer_tolerances[communication_priority][low_rating][_communication_timer_chatter]);
								}
								else if (speech_disabled_reason[communication_team][communication_priority][low_rating] == _speech_disabled_by_talk)
								{
									sprintf(
										disabled_reasonbuf,
										"talk:%.1f<%.1f",
										seconds_since_talk[communication_team],
										communication_timer_tolerances[communication_priority][low_rating][_communication_timer_talk]);
								}
								else if (speech_disabled_reason[communication_team][communication_priority][low_rating] == _speech_disabled_by_shout)
								{
									sprintf(
										disabled_reasonbuf,
										"shout:%.1f<%.1f",
										seconds_since_shout[communication_team],
										communication_timer_tolerances[communication_priority][low_rating][_communication_timer_shout]);
								}
								else
								{
									sprintf(disabled_reasonbuf, "<err>");
								}

								strcat(printbuffer, csprintf(
									temporary,
									"[%s/%d %s %s] ",
									dialogue_get_vocalization_name(dialogue->vocalization_type, true),
									dialogue_index,
									classificationbuf,
									disabled_reasonbuf));
							}

							any_relevant_dialogue = true;
							continue;
						}

						enable_after_delay = speech_enable_after_ticks[communication_team][communication_priority][low_rating];

						if (communication_priority < _ai_communication_priority_exclaim)
						{
							dialogue_event_status *status = &global_dialogue_events[dialogue_index * NUMBER_OF_AI_COMMUNICATION_TEAMS + communication_team];

							if (status->last_time_spoken != NONE)
							{
								long ticks_since_spoken = current_time - status->last_time_spoken;

								recently_selected_rating = (real)ticks_since_spoken / communication_repeat_selection_time;
								recently_selected_rating = PIN(recently_selected_rating, 0.0f, 1.0f);
							}

							if ((game_is_networked() || !ai_debug.communication_timeout_disabled) && status->disable_until_time != NONE)
							{
								long disable_ticks = status->disable_until_time - current_time;

								if (low_rating)
								{
									disable_ticks += communication_timeout_low_priority_modifier;
								}

								if (disable_ticks > 0)
								{
									if (ai_debug.print_communication)
									{
										strcat(printbuffer, csprintf(
											temporary,
											"[%s/%d %s-d-dis/%d] ",
											dialogue_get_vocalization_name(dialogue->vocalization_type, true),
											dialogue_index,
											global_communication_team_names[communication_team][1],
											disable_ticks));
									}

									any_relevant_dialogue = true;
									continue;
								}
							}
						}
					}
				}

				play_delay = (short)(communication_play_delays[dialogue->protagonist_type] * TICKS_PER_SECOND);

				if (subject_race == _race_player && !spoken_by_player)
				{
					play_delay += communication_player_additional_delay;
				}

				notification_delay = (short)(TEST_FLAG(dialogue->flags, _dialogue_usage_immediate_notify_bit) ? 0.0f : communication_notification_delays[communication_priority] * TICKS_PER_SECOND);
				play_delay += enable_after_delay;
				notification_delay += enable_after_delay;
				csmemset(&recipient_look_data, 0, sizeof(recipient_look_data));

				switch (dialogue->recipient_look_direction)
				{
				case _comm_look_direction_subject:
					if (subject_unit_index != NONE)
					{
						recipient_look_type = _ai_information_look_unit;
						recipient_look_data.unit_index = subject_unit_index;
					}
					break;
				case _comm_look_direction_protagonist:
					if (protagonist_unit_index != NONE)
					{
						recipient_look_type = _ai_information_look_unit;
						recipient_look_data.unit_index = protagonist_unit_index;
					}
					break;
				case _comm_look_direction_target:
					if (target_unit_index != NONE)
					{
						recipient_look_type = _ai_information_look_unit;
						recipient_look_data.unit_index = target_unit_index;
					}
					break;
				case _comm_look_direction_danger:
					if (subject_actor_index != NONE)
					{
						actor_datum *subject_actor = actor_get(subject_actor_index);

						if (subject_actor->danger_zone.danger_type > _actor_danger_zone_none)
						{
							match_assert(THIS_FILE, 1722, subject_actor->danger_zone.object_index != NONE);
							recipient_look_type = _ai_information_look_object;
							recipient_look_data.object_index = subject_actor->danger_zone.object_index;
						}
					}
					break;
				}

				if (recipient_look_type > _ai_information_look_none)
				{
					recipient_look_priority = dialogue->recipient_look_priority;

					if (recipient_look_priority == NONE || recipient_look_priority == _secondary_look_priority_default)
					{
						recipient_look_priority = communication_recipient_default_look_priorities[communication_priority];
					}
				}

				protagonist_look_priority = dialogue->protagonist_look_priority;

				if (protagonist_look_priority == NONE || protagonist_look_priority == _secondary_look_priority_default)
				{
					protagonist_look_priority = communication_protagonist_default_look_priorities[communication_priority];
				}

				{
					short play_type;
					short vocalization_type = dialogue->vocalization_type;
					short animation_type = dialogue->animation_type;
					long sound_definition_index = NONE;
					real speech_rating = 1.0f;
					real animation_rating = 1.0f;
					real total_weight;

					if (!spoken_by_player)
					{
						char debugbuf[512];
						char *debug_string = NULL;

						debug_string = debugbuf;
						play_type = ai_communication_consider_speech(
							protagonist_unit_index,
							communication_priority,
							unit_speech_priority,
							play_delay,
							TEST_FLAG(dialogue->flags, _dialogue_usage_lookup_bit),
							false,
							&vocalization_type,
							&speech_rating,
							&sound_definition_index,
							debug_string);

						if (play_type == _unit_play_speech_none)
						{
							if (ai_debug.print_communication)
							{
								strcat(printbuffer, csprintf(
									temporary,
									"[%s/%d u-%s-%s] ",
									dialogue_get_vocalization_name(dialogue->vocalization_type, true),
									dialogue_index,
									(speech_rating > 0.0f) ? "dis" : "n/a",
									debug_string));
							}

							any_relevant_dialogue = true;
							continue;
						}

						if (animation_type != NONE)
						{
							bool animate = unit_action_test_impulse(protagonist_unit_index, animation_type);

							if (animate && protagonist_actor_index != NONE)
							{
								match_assert(THIS_FILE, 1793, protagonist_actor);

								if (protagonist_actor->state.mode == _actor_mode_asleep)
								{
									animate = false;
								}
							}

							if (animate)
							{
								animation_rating = 2.0f;
							}
							else
							{
								animation_type = NONE;
							}
						}
					}

					total_weight = (dialogue->weight * speech_rating * player_rating * animation_rating) * recently_selected_rating * reply_rating;

					if (total_weight > 0.0f)
					{
						if (num_possibilities < MAXIMUM_COMMUNICATION_POSSIBILITIES)
						{
							possibilities[num_possibilities].dialogue_index = dialogue_index;
							possibilities[num_possibilities].weight = total_weight;
							possibilities[num_possibilities].spoken_by_player = spoken_by_player;
							possibilities[num_possibilities].protagonist_unit_index = protagonist_unit_index;
							possibilities[num_possibilities].protagonist_actor_index = protagonist_actor_index;
							possibilities[num_possibilities].animation_type = dialogue->animation_type;
							possibilities[num_possibilities].target_unit_index = target_unit_index;
							possibilities[num_possibilities].preselected_reply_actor_index = preselected_reply_actor_index;
							possibilities[num_possibilities].unit_speech_priority = unit_speech_priority;
							possibilities[num_possibilities].play_delay = play_delay;
							possibilities[num_possibilities].notification_delay = notification_delay;
							possibilities[num_possibilities].speech_play_type = play_type;
							possibilities[num_possibilities].vocalization_type = vocalization_type;
							possibilities[num_possibilities].sound_definition_index = sound_definition_index;
							possibilities[num_possibilities].protagonist_look_priority = protagonist_look_priority;
							possibilities[num_possibilities].recipient_look_priority = recipient_look_priority;
							possibilities[num_possibilities].recipient_look_type = recipient_look_type;
							possibilities[num_possibilities].recipient_look_data = recipient_look_data;
							possibilities[num_possibilities].force = TEST_FLAG(dialogue->flags, _dialogue_usage_force_bit);

							if (possibilities[num_possibilities].force)
							{
								forced_possibilities = true;
							}

							num_possibilities++;

							if (ai_debug.print_communication)
							{
								strcat(printbuffer, csprintf(
									temporary,
									"[%s/%d %s del%d w:%.1f%s s%.1f p%.1f%s a%.1f rc%.1f rp%.1f t%.1f] ",
									dialogue_get_vocalization_name(dialogue->vocalization_type, true),
									dialogue_index,
									classificationbuf,
									enable_after_delay,
									dialogue->weight,
									possibilities[num_possibilities - 1].force ? "F" : "",
									speech_rating,
									player_rating,
									spoken_by_player ? "PLAYER" : "",
									animation_rating,
									recently_selected_rating,
									reply_rating,
									possibilities[num_possibilities - 1].weight));
							}

							any_relevant_dialogue = true;
							total_possibility_weight += total_weight;
						}
						else
						{
							error(
								_error_silent,
								"ai_communication_event: type %d (%s) overflowed MAXIMUM_COMMUNICATION_POSSIBILITIES (%d)",
								communication_type,
								global_communication_type_names[communication_type],
								MAXIMUM_COMMUNICATION_POSSIBILITIES);
							break;
						}
					}
				}
			}
		}
	}

	if (ai_debug.print_communication_player && !by_player)
	{
		skip_print = true;
	}

	if (num_possibilities > 0)
	{
		communication_possibility *selected_possibility = possibilities;

		if (forced_possibilities)
		{
			short possibility_index;
			real unforced_weight = total_possibility_weight;
			short original_count = num_possibilities;
			short num_forced = 0;

			total_possibility_weight = 0.0f;

			for (possibility_index = 0; possibility_index < num_possibilities; possibility_index++)
			{
				if (possibilities[possibility_index].force)
				{
					num_forced += 1;
				}
				else
				{
					possibilities[possibility_index].weight = 0.0f;
				}

				total_possibility_weight += possibilities[possibility_index].weight;
			}

			match_assert(THIS_FILE, 1926, total_possibility_weight > 0.0f);

			if (ai_debug.print_communication)
			{
				strcat(printbuffer, csprintf(
					temporary,
					"[%d/%.1f force %d/%.1f] ",
					original_count,
					unforced_weight,
					num_forced,
					total_possibility_weight));
			}
		}

		if (num_possibilities > 1)
		{
			real cum_weight = 0.0f;
			real random_weight = _real_random(get_global_random_seed_address(), THIS_FILE, 1939) * total_possibility_weight;
			short possibility_index;

			for (possibility_index = 0; possibility_index < num_possibilities - 1; possibility_index++)
			{
				cum_weight += possibilities[possibility_index].weight;

				if (cum_weight >= random_weight)
				{
					break;
				}
			}

			selected_possibility = &possibilities[possibility_index];

			if (ai_debug.print_communication)
			{
				strcat(printbuffer, csprintf(
					temporary,
					"[rnd%.1f tot%.1f cum%.1f@%d] ",
					random_weight,
					total_possibility_weight,
					cum_weight,
					possibility_index));
			}
		}

		{
			ai_information_packet ai_packet;

			ai_packet.communication_type = communication_type;
			ai_packet.damage_category = damage_type;
			ai_packet.target_unit_index = selected_possibility->target_unit_index;
			ai_packet.dialogue_type_index = selected_possibility->dialogue_index;
			ai_packet.updated_dialogue_timers = true;
			ai_packet.look_priority = selected_possibility->recipient_look_priority;
			ai_packet.look_type = selected_possibility->recipient_look_type;
			ai_packet.look_data = selected_possibility->recipient_look_data;

			if (!information_data)
			{
				csmemset(&ai_packet.information_data, 0, sizeof(ai_packet.information_data));
			}
			else
			{
				ai_packet.information_data = *information_data;
			}

			if (selected_possibility->spoken_by_player)
			{
				match_assert(THIS_FILE, 1983, selected_possibility->preselected_reply_actor_index != NONE);
				ai_communication_started(
					selected_possibility->protagonist_unit_index,
					selected_possibility->unit_speech_priority,
					selected_possibility->vocalization_type,
					&ai_packet);
				ai_communication_notify(
					selected_possibility->protagonist_unit_index,
					selected_possibility->unit_speech_priority,
					selected_possibility->vocalization_type,
					&ai_packet);
				ai_communication_finished(
					selected_possibility->protagonist_unit_index,
					selected_possibility->unit_speech_priority,
					selected_possibility->vocalization_type,
					true,
					selected_possibility->preselected_reply_actor_index,
					&ai_packet);
			}
			else
			{
				unit_speech_item speech;

				speech.priority = selected_possibility->unit_speech_priority;
				speech.vocalization_type = selected_possibility->vocalization_type;
				speech.sound_definition_index = selected_possibility->sound_definition_index;
				speech.delay_time = selected_possibility->play_delay;
				speech.ai_notification_delay = selected_possibility->notification_delay;
				speech.pause_time = 24;
				speech.ai = ai_packet;
				unit_speak(selected_possibility->protagonist_unit_index, selected_possibility->speech_play_type, &speech);
				spoken = true;

				if (selected_possibility->animation_type != NONE)
				{
					real_vector2d alignment_vector;
					unit_datum *protagonist_unit = unit_get(selected_possibility->protagonist_unit_index);

					alignment_vector = *(real_vector2d *)&protagonist_unit->object.forward;

					if (selected_possibility->target_unit_index != NONE)
					{
						real_point3d protagonist_head_position;
						real_point3d target_head_position;

						unit_get_head_position(selected_possibility->protagonist_unit_index, &protagonist_head_position);
						unit_get_head_position(selected_possibility->target_unit_index, &target_head_position);
						vector_from_points2d((real_point2d *)&protagonist_head_position, (real_point2d *)&target_head_position, &alignment_vector);

						if (normalize2d(&alignment_vector) == 0.0f)
						{
							alignment_vector = *(real_vector2d *)&protagonist_unit->object.forward;
						}
					}

					unit_action_submit_impulse(selected_possibility->protagonist_unit_index, selected_possibility->animation_type, &alignment_vector);
				}

				if (selected_possibility->protagonist_actor_index != NONE)
				{
					ai_communication_look_secondary_at_unit(
						selected_possibility->protagonist_actor_index,
						_secondary_look_communicated_direction,
						selected_possibility->protagonist_look_priority,
						selected_possibility->target_unit_index,
						NONE);
				}

				ai_communication_update_speech_timers(
					selected_possibility->protagonist_unit_index,
					selected_possibility->unit_speech_priority,
					selected_possibility->vocalization_type,
					selected_possibility->dialogue_index,
					NONE);
			}

			if (ai_debug.print_communication)
			{
				strcat(printbuffer, csstrupr(csprintf(
					temporary,
					">>%s<<",
					dialogue_get_vocalization_name(selected_possibility->vocalization_type, true))));

				if (!skip_print)
				{
					error(_error_silent, printbuffer);
				}
			}
		}

		return;
	}

	if (ai_debug.print_communication)
	{
		if (any_filtered_dialogue && !any_relevant_dialogue)
		{
			strcat(printbuffer, silent_printbuffer);
		}

		if (!ai_debug.communication_focus_enable && any_filtered_dialogue && !any_relevant_dialogue)
		{
		}
		else
		{
			strcat(printbuffer, "NONE");

			if (!skip_print)
			{
				error(_error_silent, printbuffer);
			}
		}
	}
}

void ai_communication_started(long unit_index, short priority, short vocalization_type, ai_information_packet *ai_information)
{
	switch (priority)
	{
	case _unit_speech_none:
	case _unit_speech_idle:
	case _unit_speech_pain:
	case _unit_speech_involuntary:
	case _unit_speech_death:
		break;
	default:
		if (ai_debug.print_vocalizations)
		{
			unit_datum *unit = unit_get(unit_index);
			char buffer[1024];

			if (unit->unit.actor_index != NONE)
			{
				char encounterbuf[256];
				actor_datum *actor = actor_get(unit->unit.actor_index);

				if (actor->meta.squad_index != NONE)
				{
					squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_definition);

					sprintf(encounterbuf, "%s", squad->name);
				}
				else
				{
					sprintf(encounterbuf, "<no squad>");
				}

				sprintf(buffer, "%s/%s: ", encounterbuf, actor_type_get_name(actor->meta.type));
			}
			else if (unit->object.name_index != NONE)
			{
				scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, unit->object.name_index, scenario_object_name);

				sprintf(buffer, "%s: ", object_name->name);
			}
			else if (unit->unit.player_index != NONE)
			{
				sprintf(buffer, "player %d: ", DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index));
			}
			else
			{
				sprintf(buffer, "unit %04X: ", DATUM_INDEX_TO_ABSOLUTE_INDEX(unit_index));
			}

			sprintf(
				temporary,
				"%s %s",
				unit_get_speech_priority_name(priority),
				(vocalization_type == NONE) ? "non-voc" : dialogue_get_vocalization_name(vocalization_type, false));
			strcat(buffer, temporary);

			if (ai_information && ai_information->dialogue_type_index != NONE)
			{
				sprintf(
					temporary,
					" [%d/%s]",
					ai_information->dialogue_type_index,
					ai_communication_get_type_name(global_dialogue_table[ai_information->dialogue_type_index].communication_type));
				strcat(buffer, temporary);
			}

			console_printf(buffer);
		}

		if (ai_debug.print_speech)
		{
			unit_datum *unit = unit_get(unit_index);

			if (unit->unit.speech.current.priority > _unit_speech_none)
			{
				char speechbuf[512];
				char unitbuf[512];

				error(
					_error_silent,
					"%s: %s",
					ai_debug_describe_actor(unit->unit.actor_index, unit_index, false, unitbuf, sizeof(unitbuf)),
					unit_describe_speech(unit_index, true, sizeof(speechbuf), speechbuf));
			}
		}

		if (!ai_information->updated_dialogue_timers)
		{
			ai_communication_update_speech_timers(
				unit_index,
				priority,
				vocalization_type,
				ai_information->dialogue_type_index,
				NONE);
		}
		break;
	}
}

void ai_communication_notify(long unit_index, short priority, short vocalization_type, ai_information_packet *ai_information)
{
	if (ai_information->information_data.information_type != _ai_information_none || ai_information->look_priority > _secondary_look_priority_none)
	{
		unit_datum *speaking_unit = unit_get(unit_index);
		short volume = _ai_sound_volume_medium;

		if (ai_information->dialogue_type_index != NONE)
		{
			match_assert(THIS_FILE, 2215, (ai_information->dialogue_type_index >= 0) && (ai_information->dialogue_type_index < global_dialogue_event_count));

			if (global_dialogue_table[ai_information->dialogue_type_index].communication_priority >= _ai_communication_priority_communicate)
			{
				volume = _ai_sound_volume_shout;
			}
		}

		if (ai_information->information_data.information_type != _ai_information_none)
		{
			ai_sound_data sound;

			sound.type = _sound_type_speech;
			sound.volume = volume;
			sound.comm = ai_information->information_data;
			handle_sound(speaking_unit->unit.actor_index, unit_index, _recipients_clump, true, &sound);
		}
	}
}

static long ai_communication_find_actor_to_reply_to_player(long unit_index, long target_unit_index, short vocalization_type, short damage_category, real *reply_rating_reference)
{
	long reply_actor_index = NONE;
	real reply_rating = 1.0f;

	if (ai_globals->dialogue_triggers_enabled && vocalization_type != NONE)
	{
		char printbuffer[1024];
		reply_usage const *reply;
		short reply_index;
		bool skip_print = ai_debug.communication_focus_enable;

		if (ai_debug.print_communication)
		{
			sprintf(printbuffer, "PLAYER-REPLY %s ", dialogue_get_vocalization_name(vocalization_type, true));
		}

		if (ai_debug.communication_focus_enable && BIT_VECTOR_TEST_FLAG(ai_debug.vocalization_focus_flags, vocalization_type))
		{
			skip_print = false;
		}

		for (reply = global_reply_table, reply_index = 0; reply->original_vocalization_type != NONE; reply++, reply_index++)
		{
			if (reply->original_vocalization_type == vocalization_type &&
				(reply->original_damage_category == NONE || reply->original_damage_category == damage_category))
			{
				short unit_speech_priority = communication_speech_priorities[reply->communication_priority];

				if (ai_debug.communication_focus_enable && BIT_VECTOR_TEST_FLAG(ai_debug.vocalization_focus_flags, reply->vocalization_type))
				{
					skip_print = false;
				}

				if (!game_sound_scripted_dialog_is_playing() || TEST_FLAG(reply->flags, _reply_usage_override_scripted_bit))
				{
					if (reply->player_chance > 0.0f)
					{
						real random = _real_random(get_global_random_seed_address(), THIS_FILE, 2357);

						if ((!game_is_networked() && ai_debug.communication_random_disabled) || random < reply->player_chance)
						{
							switch (reply->protagonist_type)
							{
							case _comm_protagonist_target:
							{
								unit_datum *target_unit = unit_try_and_get(target_unit_index);

								if (target_unit)
								{
									reply_actor_index = target_unit->unit.actor_index;
								}
								break;
							}
							case _comm_protagonist_friend:
							{
								unit_datum *unit = unit_get(unit_index);

								reply_actor_index = ai_communication_find_global_actor_to_talk(
									unit->object.owner_team_index,
									_find_actor_mode_friend,
									unit_index,
									NONE,
									FIND_ACTOR_REPLY_DISTANCE,
									NONE,
									reply->communication_priority,
									unit_speech_priority,
									reply->vocalization_type,
									reply->animation_type,
									0);
								break;
							}
							case _comm_protagonist_enemy:
							{
								unit_datum *unit = unit_get(unit_index);

								reply_actor_index = ai_communication_find_global_actor_to_talk(
									unit->object.owner_team_index,
									_find_actor_mode_enemy,
									unit_index,
									NONE,
									FIND_ACTOR_REPLY_DISTANCE,
									NONE,
									reply->communication_priority,
									unit_speech_priority,
									reply->vocalization_type,
									reply->animation_type,
									0);
								break;
							}
							}

							if (reply_actor_index == NONE)
							{
								if (ai_debug.print_communication)
								{
									strcat(printbuffer, csprintf(
										temporary,
										"[%s nobody] ",
										dialogue_get_vocalization_name(reply->vocalization_type, true)));
								}
							}
							else
							{
								short communication_team = actor_communication_team(reply_actor_index);

								if (communication_team != NONE)
								{
									dialogue_event_status *status = &global_reply_events[reply_index * NUMBER_OF_AI_COMMUNICATION_TEAMS + communication_team];
									long current_time = game_time_get();

									if (status->last_time_spoken != NONE)
									{
										long ticks_since_spoken = current_time - status->last_time_spoken;

									reply_rating = (real)ticks_since_spoken / communication_repeat_selection_time;
										reply_rating = PIN(reply_rating, 0.0f, 1.0f);
									}

									if ((game_is_networked() || !ai_debug.communication_timeout_disabled) && status->disable_until_time != NONE)
									{
										long disable_ticks = status->disable_until_time - current_time;

										if (disable_ticks > 0)
										{
											if (ai_debug.print_communication)
											{
												strcat(
													printbuffer,
													csprintf(
														temporary,
														"[%s %s-d-dis/%d] ",
														dialogue_get_vocalization_name(reply->vocalization_type, true),
														global_communication_team_names[communication_team][1],
														disable_ticks));
											}

											reply_actor_index = NONE;
										}
									}
								}

								if (reply_actor_index != NONE && ai_debug.print_communication)
								{
									strcat(printbuffer, csprintf(
										temporary,
										"[%s found-actor] ",
										dialogue_get_vocalization_name(reply->vocalization_type, true)));
								}
							}
						}
						else if (ai_debug.print_communication)
						{
							strcat(printbuffer, csprintf(
								temporary,
								"[%s rand%.2f>%.2f] ",
								dialogue_get_vocalization_name(reply->vocalization_type, true),
								random,
								reply->player_chance));
						}
					}
					else if (ai_debug.print_communication)
					{
						strcat(printbuffer, csprintf(
							temporary,
							"[%s 0-player-chance] ",
							dialogue_get_vocalization_name(reply->vocalization_type, true)));
					}
				}
				else if (ai_debug.print_communication)
				{
					strcat(printbuffer, "[scripted-override] ");
				}

				if (reply_actor_index != NONE)
				{
					break;
				}
			}
		}

		if (ai_debug.print_communication && !skip_print)
		{
			error(_error_silent, printbuffer);
		}
	}

	if (reply_rating_reference)
	{
		*reply_rating_reference = reply_rating;
	}

	return reply_actor_index;
}

void ai_communication_finished(long unit_index, short priority, short vocalization_type, bool reply_to_player, long preselected_reply_actor_index, ai_information_packet *ai_information)
{
	if (ai_globals->dialogue_triggers_enabled && vocalization_type != NONE)
	{
		char printbuffer[1024];
		reply_usage const *reply;
		short reply_index;
		bool skip_print = false;
		bool any_match = false;

		if (ai_debug.print_communication)
		{
			sprintf(printbuffer, "REPLY %s: ", dialogue_get_vocalization_name(vocalization_type, false));
		}

		if (ai_debug.communication_focus_enable)
		{
			skip_print = !BIT_VECTOR_TEST_FLAG(ai_debug.vocalization_focus_flags, vocalization_type);
		}

		for (reply = global_reply_table, reply_index = 0; reply->original_vocalization_type != NONE; reply++, reply_index++)
		{
			if (reply->original_vocalization_type == vocalization_type)
			{
				unit_datum *unit = unit_get(unit_index);
				actor_datum *actor = (unit->unit.actor_index == NONE) ? NULL : actor_get(unit->unit.actor_index);
				long protagonist_unit_index = NONE;
				short unit_speech_priority = communication_speech_priorities[reply->communication_priority];

				any_match = true;

				if (ai_debug.print_communication)
				{
					strcat(printbuffer, csprintf(
						temporary,
						"%s:",
						dialogue_get_vocalization_name(reply->vocalization_type, false)));
				}

				if (ai_debug.communication_focus_enable && BIT_VECTOR_TEST_FLAG(ai_debug.vocalization_focus_flags, reply->vocalization_type))
				{
					skip_print = false;
				}

				if (reply->original_damage_category == NONE || reply->original_damage_category == ai_information->damage_category)
				{
					if (!game_sound_scripted_dialog_is_playing() || TEST_FLAG(reply->flags, _reply_usage_override_scripted_bit))
					{
						if (preselected_reply_actor_index != NONE)
						{
							protagonist_unit_index = actor_get(preselected_reply_actor_index)->meta.unit_index;
						}
						else
						{
							match_assert(THIS_FILE, 2580, !reply_to_player);

							switch (reply->protagonist_type)
							{
							case _comm_protagonist_target:
							{
								unit_datum *target_unit = unit_try_and_get(ai_information->target_unit_index);

								if (target_unit)
								{
									protagonist_unit_index = ai_information->target_unit_index;
								}
								break;
							}
							case _comm_protagonist_friend:
							{
								long reply_actor_index;

								if (actor && actor->meta.squad_index != NONE)
								{
									reply_actor_index = ai_communication_find_specific_actor_to_talk(
										DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index),
										unit_index,
										NONE,
										FIND_ACTOR_REPLY_DISTANCE,
										NONE,
										reply->communication_priority,
										unit_speech_priority,
										reply->vocalization_type,
										reply->animation_type,
										0);
								}
								else
								{
									reply_actor_index = ai_communication_find_global_actor_to_talk(
										unit->object.owner_team_index,
										_find_actor_mode_friend,
										unit_index,
										NONE,
										FIND_ACTOR_REPLY_DISTANCE,
										NONE,
										reply->communication_priority,
										unit_speech_priority,
										reply->vocalization_type,
										reply->animation_type,
										0);
								}

								if (reply_actor_index != NONE)
								{
									protagonist_unit_index = actor_get(reply_actor_index)->meta.unit_index;
								}
								break;
							}
							case _comm_protagonist_enemy:
							{
								long reply_actor_index = ai_communication_find_global_actor_to_talk(
									unit->object.owner_team_index,
									_find_actor_mode_enemy,
									unit_index,
									NONE,
									FIND_ACTOR_REPLY_DISTANCE,
									NONE,
									reply->communication_priority,
									unit_speech_priority,
									reply->vocalization_type,
									reply->animation_type,
									0);

								if (reply_actor_index != NONE)
								{
									protagonist_unit_index = actor_get(reply_actor_index)->meta.unit_index;
								}
								break;
							}
							}
						}

						if (protagonist_unit_index != NONE)
						{
							unit_datum *protagonist_unit = unit_get(protagonist_unit_index);

							if (protagonist_unit->unit.player_index == NONE)
							{
								bool chance_succeeded = reply_to_player;

								if (!chance_succeeded)
								{
									if (reply->chance > 0.0f)
									{
										real random = _real_random(get_global_random_seed_address(), THIS_FILE, 2664);

										if ((!game_is_networked() && ai_debug.communication_random_disabled) || random < reply->chance)
										{
											chance_succeeded = true;
										}
										else if (ai_debug.print_communication)
										{
											strcat(printbuffer, csprintf(
												temporary,
												"rand %.2f>%.2f ",
												random,
												reply->chance));
										}
									}
									else if (ai_debug.print_communication)
									{
										strcat(printbuffer, "0-chance ");
									}
								}

								if (chance_succeeded)
								{
									if (!reply->reply_filter || reply->reply_filter(unit_index, ai_information, protagonist_unit->unit.actor_index))
									{
										short vocalization_type = reply->vocalization_type;
										long sound_definition_index = NONE;
										real weight = 1.0f;
										short delay_ticks = (short)(reply->delay_time * TICKS_PER_SECOND);
										short play_type;
										char *debugstring = NULL;
										char debugbuf[512];

										debugstring = debugbuf;
										play_type = ai_communication_consider_speech(
											protagonist_unit_index,
											reply->communication_priority,
											unit_speech_priority,
											delay_ticks,
											false,
											false,
											&vocalization_type,
											&weight,
											&sound_definition_index,
											debugstring);

										if (play_type > _unit_play_speech_none)
										{
											unit_speech_item speech;

											speech.priority = unit_speech_priority;
											speech.vocalization_type = vocalization_type;
											speech.sound_definition_index = sound_definition_index;
											speech.delay_time = delay_ticks;
											speech.ai_notification_delay = (short)(communication_notification_delays[reply->communication_priority] * TICKS_PER_SECOND);
											speech.pause_time = 24;
											speech.ai.target_unit_index = unit_index;
											speech.ai.communication_type = NONE;
											speech.ai.dialogue_type_index = NONE;
											speech.ai.damage_category = NONE;
											speech.ai.updated_dialogue_timers = true;
											speech.ai.look_priority = _secondary_look_priority_none;
											speech.ai.look_type = _ai_information_look_none;
											speech.ai.information_data.information_type = _ai_information_none;
											csmemset(&speech.ai.information_data, 0, sizeof(speech.ai.information_data));
											unit_speak(protagonist_unit_index, play_type, &speech);
											ai_communication_update_speech_timers(
												protagonist_unit_index,
												unit_speech_priority,
												vocalization_type,
												NONE,
												reply_index);
											ai_communication_look_secondary_at_unit(
												protagonist_unit->unit.actor_index,
												_secondary_look_communicating_prop,
												communication_protagonist_default_look_priorities[reply->communication_priority],
												unit_index,
												NONE);

											if (ai_debug.print_communication)
											{
												strcat(printbuffer, csstrupr(csprintf(
													temporary,
													">>%s<<",
													dialogue_get_vocalization_name(speech.vocalization_type, true))));
											}
											break;
										}

										if (ai_debug.print_communication)
										{
											strcat(printbuffer, csprintf(
												temporary,
												"u-%s-%s ",
												(weight > 0.0f) ? "dis" : "n/a",
												debugstring));
										}
									}
									else if (ai_debug.print_communication)
									{
										strcat(printbuffer, "filter ");
									}
								}
								else if (ai_debug.print_communication)
								{
									strcat(printbuffer, "rand-failed ");
								}
							}
							else if (ai_debug.print_communication)
							{
								strcat(printbuffer, "playercant ");
							}
						}
						else if (ai_debug.print_communication)
						{
							strcat(printbuffer, "nobody ");
						}
					}
					else if (ai_debug.print_communication)
					{
						strcat(printbuffer, "override-scripted ");
					}
				}
				else if (ai_debug.print_communication)
				{
					strcat(printbuffer, "wrong-dmg ");
				}
			}
		}

		if (any_match && ai_debug.print_communication && !skip_print)
		{
			error(_error_silent, printbuffer);
		}
	}
}

static void actor_reset_idle_vocalization_timer(long actor_index)
{
	real delay_seconds;
	short delay_ticks;
	actor_datum *actor = actor_get(actor_index);
	bool in_combat = actor_in_combat(actor_index);

	delay_ticks = 0;

	if (actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);

		if (unit->unit.speech.current.priority > _unit_speech_none)
		{
			delay_ticks = unit->unit.speech.sound_timer;
		}
	}

	if (in_combat)
	{
		delay_seconds = _real_random_range(get_global_random_seed_address(), THIS_FILE, 2850, 0.0f, 0.0f);
	}
	else
	{
		delay_seconds = _real_random_range(get_global_random_seed_address(), THIS_FILE, 2854, 0.0f, 3.0f);
	}

	actor->control.idle_vocalization_combat = in_combat;
	actor->control.idle_vocalization_timer = (short)((delay_seconds * TICKS_PER_SECOND) + delay_ticks);
}

void actor_communication_update(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->state.mode >= _actor_mode_alert && ai_globals->dialogue_triggers_enabled)
	{
		bool in_combat = actor_in_combat(actor_index);

		if (!actor->control.idle_vocalization_timer || actor->control.idle_vocalization_combat != in_combat)
		{
			actor_reset_idle_vocalization_timer(actor_index);
		}

		if (actor->control.idle_vocalization_timer > 0)
		{
			actor->control.idle_vocalization_timer -= 1;

			if (actor->control.idle_vocalization_timer == 0)
			{
				short vocalization_type = in_combat ? _vocalization_idle_combat : _vocalization_idle_noncombat;
				long sound_definition_index = NONE;
				short play_type = unit_test_speech(
					actor->meta.unit_index,
					_unit_speech_idle,
					true,
					false,
					NULL,
					&vocalization_type,
					&sound_definition_index);

				if (play_type > _unit_play_speech_none)
				{
					unit_speech_item speech;

					csmemset(&speech, 0, sizeof(speech));
					speech.vocalization_type = vocalization_type;
					speech.sound_definition_index = sound_definition_index;
					speech.priority = _unit_speech_idle;
					ai_communication_packet_new(&speech.ai);
					unit_speak(actor->meta.unit_index, play_type, &speech);
				}
			}
		}
	}
}

static bool reply_filter_close(long original_unit_index, ai_information_packet *communication, long reply_actor_index)
{
	bool result = false;

	if (reply_actor_index != NONE)
	{
		long pref_index = prop_ref_get_base_by_unit_index(reply_actor_index, original_unit_index, true, true);

		if (pref_index != NONE)
		{
			prop_ref_datum *pref = prop_ref_get(pref_index);
			prop_view *view = prop_view_get(pref_index);

			if (view != NULL && pref->distance < 5.0f && (view->line_of_sight == _ai_line_of_sight_clear || view->line_of_sight == _ai_line_of_sight_occluded))
			{
				result = true;
			}
		}
	}

	return result;
}

static bool reply_filter_not_close(long original_unit_index, ai_information_packet *communication, long reply_actor_index)
{
	bool result = false;

	if (reply_actor_index != NONE)
	{
		long pref_index = prop_ref_get_base_by_unit_index(reply_actor_index, original_unit_index, true, true);

		if (pref_index != NONE)
		{
			prop_ref_datum *pref = prop_ref_get(pref_index);
			prop_view *view = prop_view_get(pref_index);

			if (view != NULL && (pref->distance > 5.0f || (view->line_of_sight != _ai_line_of_sight_clear && view->line_of_sight != _ai_line_of_sight_occluded)))
			{
				result = true;
			}
		}
	}

	return result;
}

static bool reply_filter_searching(long original_unit_index, ai_information_packet *communication, long reply_actor_index)
{
	bool result = false;

	return result;
}

static bool reply_filter_same_platoon(long original_unit_index, ai_information_packet *communication, long reply_actor_index)
{
	bool result = false;

	if (reply_filter_close(original_unit_index, communication, reply_actor_index))
	{
		unit_datum *original_unit = unit_get(original_unit_index);

		if (original_unit->unit.actor_index != NONE && reply_actor_index != NONE)
		{
			actor_datum *original_actor = actor_get(original_unit->unit.actor_index);
			actor_datum *reply_actor = actor_get(reply_actor_index);

			result = original_actor->meta.squad_index != NONE && original_actor->meta.squad_index == reply_actor->meta.squad_index;
		}
	}

	return result;
}

static bool reply_filter_fighting(long original_unit_index, ai_information_packet *communication, long reply_actor_index)
{
	return actor_is_fighting(reply_actor_index);
}

static bool reply_filter_fighting_close(long original_unit_index, ai_information_packet *communication, long reply_actor_index)
{
	bool result = false;

	if (reply_filter_close(original_unit_index, communication, reply_actor_index) && reply_filter_fighting(original_unit_index, communication, reply_actor_index))
	{
		result = true;
	}

	return result;
}

static bool reply_filter_same_target(long original_unit_index, ai_information_packet *communication, long reply_actor_index)
{
	bool result = false;

	if (reply_filter_close(original_unit_index, communication, reply_actor_index))
	{
		unit_datum *original_unit = unit_get(original_unit_index);

		if (original_unit->unit.actor_index != NONE && reply_actor_index != NONE)
		{
			actor_datum *original_actor = actor_get(original_unit->unit.actor_index);
			actor_datum *reply_actor = actor_get(reply_actor_index);

			if (original_actor->target.target_prop_index != NONE && reply_actor->target.target_prop_index != NONE)
			{
				prop_ref_datum *original_pref = prop_ref_get(original_actor->target.target_prop_index);
				prop_ref_datum *reply_pref = prop_ref_get(reply_actor->target.target_prop_index);

				result = original_pref->object_index == reply_pref->object_index;
			}
		}
	}

	return result;
}

static bool reply_filter_no_certain_target(long original_unit_index, ai_information_packet *communication, long reply_actor_index)
{
	bool result = false;

	if (reply_actor_index != NONE)
	{
		actor_datum *actor = actor_get(reply_actor_index);

		if (actor->state.mode == _actor_mode_combat && actor->state.combat_status < _actor_combat_status_certain)
		{
			result = true;
		}
	}

	return result;
}

static bool reply_filter_flee_leader(long original_unit_index, ai_information_packet *communication, long reply_actor_index)
{
	bool result = false;

	if (reply_filter_fighting(original_unit_index, communication, reply_actor_index))
	{
		actor_datum *actor = actor_get(reply_actor_index);

		if (actor->meta.type == _actor_elite)
		{
			result = true;
		}
	}

	return result;
}

static short ai_communication_consider_speech(long unit_index, short communication_priority, short speech_priority, short delay_ticks, bool allow_vocalization_lookup, bool allow_recent_disabling, short *vocalization_type, real *weight, long *sound_definition_index_reference, char *debugstring)
{
	long last_speech_time;
	short play_type;

	match_assert(THIS_FILE, 3169, vocalization_type && sound_definition_index_reference && weight);

	play_type = unit_test_speech(
		unit_index,
		speech_priority,
		allow_vocalization_lookup,
		true,
		&last_speech_time,
		vocalization_type,
		sound_definition_index_reference);

	if (play_type == _unit_play_speech_none)
	{
		if (debugstring)
		{
			sprintf(debugstring, "nospch-%s", unit_get_speech_priority_name(speech_priority));
		}
	}
	else if (play_type == _unit_play_speech_queue)
	{
		*weight *= 0.3f;
	}

	if ((game_is_networked() || !ai_debug.communication_unit_repeat_disabled) &&
		allow_recent_disabling &&
		communication_priority < _ai_communication_priority_shout &&
		last_speech_time != NONE)
	{
		long current_time = game_time_get();
		short ticks_silent = (short)MAX(0, current_time - last_speech_time);
		short tolerance_ticks = (short)(delay_ticks + communication_timer_tolerances[communication_priority][_communication_rating_normal][_communication_timer_unit] * TICKS_PER_SECOND);

		if (ticks_silent <= tolerance_ticks)
		{
			play_type = _unit_play_speech_none;
			*weight = 0.0f;

			if (debugstring)
			{
				sprintf(debugstring, "spk%d<tol%d+%d", ticks_silent, delay_ticks, tolerance_ticks - delay_ticks);
			}
		}
		else if (ticks_silent < tolerance_ticks + communication_unit_prefer_silent_time)
		{
			*weight = (real)(ticks_silent - tolerance_ticks) / communication_unit_prefer_silent_time * *weight;
		}
	}

	match_assert(THIS_FILE, 3216, (play_type == _unit_play_speech_none) || (*weight > 0.0f));

	return play_type;
}

short actor_communication_team(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short race = actor_type_get_race(actor->meta.type);
	short communication_team_index = NONE;

	if (race & _race_human)
	{
		communication_team_index = _comm_team_human;
	}
	else if (race & _race_covenant)
	{
		communication_team_index = _comm_team_covenant;
	}

	return communication_team_index;
}

static void ai_communication_update_speech_timers(long unit_index, short priority, short vocalization_type, short dialogue_type_index, short reply_table_index)
{
	unit_datum *unit = unit_get(unit_index);
	actor_datum *actor = (unit->unit.actor_index == NONE) ? NULL : actor_get(unit->unit.actor_index);
	long current_time = game_time_get();
	short sound_timer = unit->unit.speech.sound_timer;
	long speech_end_time = current_time + MAX(0, sound_timer - communication_overlap_time_modifier);

	unit->unit.speech.last_speech_finished_time = speech_end_time;

	if (actor)
	{
		actor_reset_idle_vocalization_timer(unit->unit.actor_index);
	}

	{
		short communication_team_index = NONE;

		if (actor)
		{
			communication_team_index = actor_communication_team(unit->unit.actor_index);
		}

		if (communication_team_index != NONE)
		{
			match_assert(THIS_FILE, 3272, (communication_team_index >= 0) && (communication_team_index < NUMBER_OF_AI_COMMUNICATION_TEAMS));

			if (priority <= _unit_speech_shout)
			{
				ai_globals->last_chatter_time[communication_team_index] = MAX(ai_globals->last_chatter_time[communication_team_index], speech_end_time);

				if (priority >= _unit_speech_talk)
				{
					ai_globals->last_talk_time[communication_team_index] = MAX(ai_globals->last_talk_time[communication_team_index], speech_end_time);
				}

				if (priority >= _unit_speech_shout)
				{
					ai_globals->last_shout_time[communication_team_index] = MAX(ai_globals->last_shout_time[communication_team_index], speech_end_time);
				}

				if (ai_debug.print_speech_timers)
				{
					error(
						_error_silent,
						"%s %s %d/%s: %s %d",
						(communication_team_index == NONE) ? "unteamed" : global_communication_team_names[communication_team_index][0],
						unit_get_speech_priority_name(priority),
						dialogue_type_index,
						dialogue_get_vocalization_name(vocalization_type, true),
						(priority >= _unit_speech_talk) ? "talk" : "chatter",
						speech_end_time - current_time);
				}
			}

			if (dialogue_type_index != NONE)
			{
				dialogue_usage const *dialogue;
				dialogue_event_status *status;

				match_assert(THIS_FILE, 3299, (dialogue_type_index >= 0) && (dialogue_type_index < global_dialogue_event_count));
				dialogue = &global_dialogue_table[dialogue_type_index];
				status = &global_dialogue_events[dialogue_type_index * NUMBER_OF_AI_COMMUNICATION_TEAMS + communication_team_index];
				status->last_time_spoken = current_time;

				if (game_is_networked() || !ai_debug.communication_timeout_disabled)
				{
					if (dialogue->repeat_delay > 0.0f)
					{
						status->disable_until_time = (long)(speech_end_time + dialogue->repeat_delay * TICKS_PER_SECOND);
					}
				}
			}

			if (reply_table_index != NONE)
			{
				reply_usage const *reply;
				dialogue_event_status *status;

				match_assert(THIS_FILE, 3318, (reply_table_index >= 0) && (reply_table_index < global_reply_event_count));
				reply = &global_reply_table[reply_table_index];
				status = &global_reply_events[reply_table_index * NUMBER_OF_AI_COMMUNICATION_TEAMS + communication_team_index];
				status->last_time_spoken = current_time;

				if (game_is_networked() || !ai_debug.communication_timeout_disabled)
				{
					if (reply->repeat_delay > 0.0f)
					{
						status->disable_until_time = (long)(speech_end_time + reply->repeat_delay * TICKS_PER_SECOND);
					}
				}
			}
		}
	}
}

static long ai_communication_find_specific_actor_to_talk(long ai_index, long subject_unit_index, long cause_unit_index, real max_distance, short ai_communication_type, short ai_communication_priority, short unit_speech_priority, short vocalization_type, short animation_type, short flags)
{
	long best_actor_index = NONE;
	real best_actor_weight = 0.0f;

	if (ai_index != NONE)
	{
		ai_index_actor_iterator iterator;
		actor_datum *actor;
		real_point3d subject_point;
		real_point3d cause_point;

		if (subject_unit_index != NONE)
		{
			unit_get_head_position(subject_unit_index, &subject_point);
		}

		if (cause_unit_index != NONE)
		{
			unit_get_head_position(cause_unit_index, &cause_point);
		}

		ai_index_actor_iterator_new(ai_index, &iterator);

		while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			real weight = ai_communication_actor_talk_weight(
				iterator.actor_iterator.index,
				subject_unit_index,
				&subject_point,
				cause_unit_index,
				&cause_point,
				max_distance,
				ai_communication_type,
				ai_communication_priority,
				unit_speech_priority,
				vocalization_type,
				animation_type,
				flags);

			if (weight > best_actor_weight)
			{
				best_actor_index = iterator.actor_iterator.index;
				best_actor_weight = weight;
			}
		}
	}

	return best_actor_index;
}

static real ai_communication_actor_talk_weight(long actor_index, long subject_unit_index, real_point3d *subject_point, long cause_unit_index, real_point3d *cause_point, real stimulus_range, short ai_communication_type, short ai_communication_priority, short unit_speech_priority, short vocalization_type, short animation_type, short flags)
{
	actor_datum *actor = actor_get(actor_index);
	bool restrict_by_units = subject_unit_index != NONE || cause_unit_index != NONE;
	bool valid = true;
	real weight = 10.0f;

	if (actor->meta.unit_index == NONE)
	{
		valid = false;
	}

	if (actor->state.mode <= _actor_mode_asleep)
	{
		valid = false;
	}

	if (valid && restrict_by_units)
	{
		valid = (subject_unit_index != NONE && distance_squared3d(&actor->input.position.head_position, subject_point) < stimulus_range * stimulus_range) ||
			(cause_unit_index != NONE && distance_squared3d(&actor->input.position.head_position, cause_point) < stimulus_range * stimulus_range);
	}

	if (valid && TEST_FLAG(flags, _find_actor_near_to_players_bit))
	{
		real player_rating = ai_communication_get_player_rating(actor->meta.unit_index, false, NULL, NULL);

		if (player_rating == 0.0f)
		{
			valid = false;
		}
		else
		{
			weight += 5.0f * player_rating;
		}
	}

	if (valid && TEST_FLAG(flags, _find_actor_same_vehicle_bit) && subject_unit_index != NONE)
	{
		unit_datum *subject_unit = unit_get(subject_unit_index);

		if (subject_unit->object.parent_object_index != actor->input.vehicle_index)
		{
			valid = false;
		}
	}

	if (valid && animation_type != NONE && unit_action_test_impulse(actor->meta.unit_index, animation_type))
	{
		weight += 5.0f;
	}

	if (valid && vocalization_type != NONE)
	{
		short vocalization_lookup_type = vocalization_type;
		long sound_definition_index = NONE;

		short play_type = ai_communication_consider_speech(
			actor->meta.unit_index,
			ai_communication_priority,
			unit_speech_priority,
			0,
			TEST_FLAG(flags, _find_actor_allow_lookup_bit),
			true,
			&vocalization_lookup_type,
			&weight,
			&sound_definition_index,
			NULL);

		if (play_type == _unit_play_speech_none)
		{
			valid = false;
		}
	}

	if (valid && restrict_by_units)
	{
		bool perceived_subject = false;
		bool perceived_cause = false;

		if (subject_unit_index != NONE)
		{
			if (actor->meta.unit_index == subject_unit_index)
			{
				if (TEST_FLAG(flags, _find_actor_allow_subject_bit))
				{
					perceived_subject = true;
				}
				else
				{
					valid = false;
				}
			}
			else
			{
				long pref_index = prop_ref_get_base_by_unit_index(actor_index, subject_unit_index, true, false);

				if (pref_index != NONE)
				{
					prop_ref_datum *pref = prop_ref_get(pref_index);

					if (pref->distance > stimulus_range)
					{
						perceived_subject = false;
					}
					else if (pref->status >= _prop_status_acknowledged)
					{
						perceived_subject = true;
					}
					else if (!prop_get(pref->prop_index)->enemy)
					{
						if (ai_communication_type != _ai_communication_death)
						{
							perceived_subject = true;
						}
						else
						{
							prop_view *view = prop_view_get(pref);
							prop_state *state = prop_state_get(pref);

							if (view != NULL)
							{
								unit_datum *prop_unit = unit_get(pref->object_index);
								bool flashlight = TEST_FLAG(prop_unit->unit.flags, _unit_integrated_light_on_bit);

								if (view->audibility >= _actor_perception_full ||
									view->ineffability >= _actor_perception_full ||
									actor_visibility_at_point(
										actor_index,
										&actor->input.position,
										&state->head_position,
										flashlight ? _prop_lighting_bright : state->lighting,
										view->line_of_sight,
										true,
										false,
										actor_get_perception_knowledge(actor_index, pref_index)) >= _actor_perception_full)
								{
									perceived_subject = true;
								}
							}
						}
					}

					if (perceived_subject)
					{
						weight += (1.0f - pref->distance / stimulus_range) * 10.0f;
					}
				}
			}
		}

		if (cause_unit_index != NONE)
		{
			if (actor->meta.unit_index == cause_unit_index)
			{
				if (TEST_FLAG(flags, _find_actor_allow_cause_bit))
				{
					perceived_cause = true;
				}
				else
				{
					valid = false;
				}
			}
			else
			{
				long pref_index = prop_ref_get_active_by_unit_index(actor_index, cause_unit_index);

				if (pref_index != NONE)
				{
					prop_ref_datum *pref = prop_ref_get(pref_index);

					if (pref->distance > stimulus_range)
					{
						perceived_cause = false;
					}
					else if (pref->status >= _prop_status_acknowledged)
					{
						perceived_cause = true;
					}
					else if (!prop_get(pref->prop_index)->enemy)
					{
						perceived_cause = true;
					}

					if (perceived_cause)
					{
						weight += (1.0f - pref->distance / stimulus_range) * 10.0f;
					}
				}
			}
		}

		if (valid)
		{
			valid = perceived_subject | perceived_cause;
		}
	}

	return valid ? weight : 0.0f;
}

static long ai_communication_find_global_actor_to_talk(short team_index, short find_actor_mode, long subject_unit_index, long cause_unit_index, real max_distance, short ai_communication_type, short ai_communication_priority, short unit_speech_priority, short vocalization_type, short animation_type, short flags)
{
	actor_iterator iterator;
	actor_datum *actor;
	real_point3d subject_point;
	real_point3d cause_point;
	long best_actor_index = NONE;
	real best_actor_weight = 0.0f;

	if (subject_unit_index != NONE)
	{
		unit_get_head_position(subject_unit_index, &subject_point);
	}

	if (cause_unit_index != NONE)
	{
		unit_get_head_position(cause_unit_index, &cause_point);
	}

	actor_iterator_new(&iterator, true);

	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		bool valid = false;

		if (team_index == NONE)
		{
			valid = true;
		}
		else
		{
			bool enemy = game_team_is_enemy(team_index, actor->meta.team_index);

			switch (find_actor_mode)
			{
			case _find_actor_mode_same_team:
				valid = actor->meta.team_index == team_index;
				break;
			case _find_actor_mode_friend:
				valid = !enemy;
				break;
			case _find_actor_mode_enemy:
				valid = enemy;
				break;
			default:
				match_unreachable(THIS_FILE, 3653);
				break;
			}
		}

		if (valid)
		{
			real weight = ai_communication_actor_talk_weight(
				iterator.index,
				subject_unit_index,
				&subject_point,
				cause_unit_index,
				&cause_point,
				max_distance,
				ai_communication_type,
				ai_communication_priority,
				unit_speech_priority,
				vocalization_type,
				animation_type,
				flags);

			if (weight > best_actor_weight)
			{
				best_actor_index = iterator.index;
				best_actor_weight = weight;
			}
		}
	}

	return best_actor_index;
}

static void ai_communication_look_secondary_at_unit(long actor_index, short type, short priority, long look_unit_index, long prop_index)
{
	if (actor_index != NONE && priority > _secondary_look_priority_none && look_unit_index != NONE)
	{
		unit_datum *look_unit = unit_try_and_get(look_unit_index);

		if (look_unit != NULL)
		{
			direction_specification direction;

			if (prop_index == NONE)
			{
				prop_index = prop_ref_get_active_by_unit_index(actor_index, look_unit_index);
			}

			if (prop_index != NONE)
			{
				prop_ref_datum *pref = prop_ref_get(prop_index);

				if (pref->status < _prop_status_acknowledged)
				{
					prop_index = NONE;
				}
			}

			if (prop_index != NONE)
			{
				direction.type = _direction_specification_prop;
				direction.prop_index = prop_index;
			}
			else
			{
				direction.type = _direction_specification_point;
				unit_get_head_position(look_unit_index, &direction.point);
			}

			actor_look_secondary(actor_index, type, priority, &direction);
		}
	}
}

real ai_communication_get_player_rating(long unit_index, bool test_line_of_sight, long *unit_index_reference, real *distance_reference)
{
	c_data_iterator<player_datum> player_iterator;
	real_point3d unit_head_position;
	long best_unit_index = NONE;
	real best_rating = 0.0f;
	real best_distance = REAL_MAX;
	bool found_players = false;

	unit_get_head_position(unit_index, &unit_head_position);
	player_iterator.begin(player_data);

	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			real_point3d player_head_position;
			real_vector3d vector_from_player;
			real dist_sq;

			found_players = true;
			unit_get_head_position(player->unit_index, &player_head_position);
			vector_from_points3d(&player_head_position, &unit_head_position, &vector_from_player);
			dist_sq = magnitude_squared3d(&vector_from_player);

			if (dist_sq < communication_player_absolute_range * communication_player_absolute_range)
			{
				bool not_potentially_visible = false;
				bool obstructed = false;
				bool clear = false;

				if (test_line_of_sight)
				{
					short unit_cluster_index = object_get(object_get_ultimate_parent(unit_index))->object.location.cluster_index;
					short player_cluster_index = object_get(object_get_ultimate_parent(player->unit_index))->object.location.cluster_index;

					if (unit_cluster_index != NONE && player_cluster_index != NONE && !scenario_test_pvs(unit_cluster_index, player_cluster_index))
					{
						not_potentially_visible = true;
					}
					else
					{
						collision_result collision;
						bool blocked;

						ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
						collision_log_begin_user(THIS_FILE, 3800, _collision_user_ai_comms);
						blocked = collision_test_line(
							FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_back_facing_surfaces_bit) | FLAG(_collision_test_ignore_two_sided_surfaces_bit) | FLAG(_collision_test_structure_bit),
							&player_head_position,
							&unit_head_position,
							NONE,
							&collision);
						collision_log_end_user(THIS_FILE, 3806);
						clear = dist_sq < communication_player_ideal_range_min * communication_player_ideal_range_min || !blocked;
					}
				}

				if (!not_potentially_visible)
				{
					real rating = 1.0f;
					real dist = square_root(dist_sq);

					if (dist < communication_player_ideal_range_max)
					{
						if (dist < communication_player_ideal_range_min)
						{
							rating += 1.0f;
						}
						else
						{
							rating += (communication_player_ideal_range_max - dist) * 1.0f / (communication_player_ideal_range_max - communication_player_ideal_range_min);
						}

						if (clear)
						{
							rating += 0.5f;
						}

						if (dist > _real_epsilon)
						{
							real_vector3d player_aiming_vector;
							real cosine;

							unit_get_aiming_vector(player->unit_index, &player_aiming_vector);
							cosine = dot_product3d(&vector_from_player, &player_aiming_vector) / dist;

							if (cosine > communication_player_ideal_fov)
							{
								rating += 0.7f - (1.0f - cosine) / (1.0f - communication_player_ideal_fov) * 0.35f;
							}
						}
					}
					else if (obstructed)
					{
						rating -= 0.5f;
					}

					if (rating > best_rating)
					{
						best_rating = rating;
						best_unit_index = player->unit_index;
						best_distance = dist;
					}
				}
			}
		}
	}

	if (!found_players)
	{
		best_rating = 1.0f;
	}

	if (distance_reference)
	{
		*distance_reference = best_distance;
	}

	if (unit_index_reference)
	{
		*unit_index_reference = best_unit_index;
	}

	return best_rating;
}

bool ai_conversation(short conversation_definition_index, bool scripted)
{
	scenario *scenario = global_scenario_get();
	bool success = false;

	if (conversation_definition_index >= 0 && conversation_definition_index < scenario->ai_conversations.count)
	{
		long conversation_index = ai_conversation_new(conversation_definition_index, scripted);

		if (ai_debug.print_conversations)
		{
			struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation_definition_index);

			console_printf("%s: script tried to start conversation", conversation_definition->name);
		}

		if (conversation_index == NONE)
		{
			error(_error_silent, "WARNING: too many executing conversations (ran out of MAXIMUM_CONVERSATIONS_PER_MAP %d)", MAXIMUM_CONVERSATIONS_PER_MAP);
		}
		else
		{
			bool keep_trying = false;
			bool begun = ai_conversation_begin(conversation_index, &keep_trying);

			if (begun)
			{
				if (ai_debug.print_conversations)
				{
					struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation_definition_index);

					console_printf("%s: begun successfully", conversation_definition->name);
				}

				success = true;
			}
			else if (keep_trying)
			{
				if (ai_debug.print_conversations)
				{
					struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation_definition_index);

					console_printf("%s: can't begin yet but will remember and keep trying it", conversation_definition->name);
				}

				success = true;
			}
			else
			{
				if (ai_debug.print_conversations)
				{
					struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation_definition_index);

					console_printf("%s: could not start, and not set to keep trying... aborting (status 5)", conversation_definition->name);
				}

				ai_conversation_finish(conversation_index, true, false);
			}
		}
	}

	return success;
}

short ai_conversation_status(short conversation_definition_index)
{
	c_data_iterator<conversation_datum> conversation_iterator;
	short status = _ai_conversation_status_none;

	conversation_iterator.begin(conversation_data);
	while (conversation_iterator.next())
	{
		conversation_datum *conversation = conversation_iterator.get_datum();

		if (conversation->conversation_definition_index == conversation_definition_index)
		{
			short conversation_status = _ai_conversation_status_none;

			if (!conversation->begun)
			{
				conversation_status = _ai_conversation_status_trying_to_begin;
			}
			else if (!conversation->any_line_spoken)
			{
				conversation_status = _ai_conversation_status_waiting_for_participants;
			}
			else if (conversation->waiting_to_advance)
			{
				conversation_status = _ai_conversation_status_waiting_to_advance;
			}
			else
			{
				conversation_status = _ai_conversation_status_playing;
			}

			status = MAX(status, conversation_status);
		}
	}

	if (status == _ai_conversation_status_none)
	{
		short recent_index;
		long latest_time = NONE;
		short best_index = NONE;

		for (recent_index = 0; recent_index < ai_globals->recent_conversation_count; recent_index++)
		{
			if (ai_globals->recent_conversations[recent_index].definition_index == conversation_definition_index &&
				ai_globals->recent_conversations[recent_index].finish_time > latest_time)
			{
				best_index = recent_index;
				latest_time = ai_globals->recent_conversations[recent_index].finish_time;
			}
		}

		if (best_index != NONE)
		{
			recent_conversation *recent = &ai_globals->recent_conversations[best_index];

			if (recent->unable_to_begin)
			{
				status = _ai_conversation_status_unable_to_begin;
			}
			else if (recent->finished_successfully)
			{
				status = _ai_conversation_status_finished_successfully;
			}
			else
			{
				status = _ai_conversation_status_finished_prematurely;
			}
		}
	}

	return status;
}

short ai_conversation_line(short conversation_definition_index)
{
	c_data_iterator<conversation_datum> iterator;
	short line_index = 999;

	iterator.begin(conversation_data);
	while (iterator.next())
	{
		conversation_datum *conversation = iterator.get_datum();

		if (conversation->conversation_definition_index == conversation_definition_index)
		{
			line_index = conversation->line_index;
			break;
		}
	}

	return line_index;
}

void ai_conversation_stop(short conversation_definition_index)
{
	c_data_iterator<conversation_datum> iterator;

	iterator.begin(conversation_data);
	while (iterator.next())
	{
		conversation_datum *conversation = iterator.get_datum();

		if (conversation->conversation_definition_index == conversation_definition_index)
		{
			if (ai_debug.print_conversations)
			{
				struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation_definition_index);

				console_printf("%s: told to stop by scripting", conversation_definition->name);
			}

			ai_conversation_finish(iterator.get_index(), false, false);
		}
	}
}

void ai_conversation_advance(short conversation_definition_index)
{
	c_data_iterator<conversation_datum> iterator;

	iterator.begin(conversation_data);
	while (iterator.next())
	{
		conversation_datum *conversation = iterator.get_datum();

		if (conversation->conversation_definition_index == conversation_definition_index)
		{
			if (ai_debug.print_conversations)
			{
				struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation_definition_index);

				console_printf("%s: told to advance by scripting", conversation_definition->name);
			}

			conversation->told_to_advance = true;
		}
	}
}

void ai_conversation_update(void)
{
}

void ai_conversation_actor_deleted(long actor_index)
{
	c_data_iterator<conversation_datum> iterator;

	iterator.begin(conversation_data);
	while (iterator.next())
	{
		conversation_datum *conversation = iterator.get_datum();
		short index;
		struct ai_conversation *conversation_def = ai_conversation_definition_get(conversation->conversation_definition_index);

		for (index = 0; index < conversation_def->participants.count; index++)
		{
			if (conversation->actor_indices[index] == actor_index)
			{
				if (TEST_FLAG(conversation_def->flags, _ai_conversation_stop_if_anyone_dies_bit))
				{
					ai_conversation_finish(iterator.get_index(), false, false);
					break;
				}

				SET_FLAG(conversation->participant_bitmask, index, false);
				conversation->actor_indices[index] = NONE;

				if (conversation->line_participant_index == index)
				{
					conversation->line_advance = true;
				}
			}
		}
	}
}

void ai_conversation_unit_died(long unit_index, bool deleted)
{
	c_data_iterator<conversation_datum> iterator;

	iterator.begin(conversation_data);
	while (iterator.next())
	{
		conversation_datum *conversation = iterator.get_datum();
		struct ai_conversation *conversation_def = ai_conversation_definition_get(conversation->conversation_definition_index);
		bool abort = false;
		short index;

		if (conversation->line_unit_index == unit_index)
		{
			abort = true;
			conversation->line_advance = true;
			conversation->line_unit_index = NONE;
		}

		if (conversation->line_address_unit_index == unit_index)
		{
			abort = true;
			conversation->line_address_unit_index = NONE;
		}

		if (conversation->triggering_player_unit_index == unit_index)
		{
			abort = true;
			conversation->triggering_player_unit_index = NONE;
		}

		if (deleted || TEST_FLAG(conversation_def->flags, _ai_conversation_stop_if_anyone_dies_bit))
		{
			for (index = 0; index < conversation_def->participants.count; index++)
			{
				if (TEST_FLAG(conversation->participant_bitmask, index) && conversation->actor_indices[index] != NONE)
				{
					actor_datum *actor = actor_get(conversation->actor_indices[index]);

					if (actor->meta.unit_index == unit_index)
					{
						abort = true;
					}
					if (deleted)
					{
					}
				}
			}

			if (abort)
			{
				if (ai_debug.print_conversations)
				{
					console_printf("%s: unit died, aborting", conversation_def->name);
				}

				ai_conversation_finish(iterator.get_index(), false, false);
				break;
			}
		}
	}
}

void ai_conversation_finish(long conversation_index, bool unable_to_begin, bool success)
{
	if (conversation_index != NONE)
	{
		conversation_datum *conversation = conversation_get(conversation_index);
		struct ai_conversation *conversation_def = ai_conversation_definition_get(conversation->conversation_definition_index);

		if (ai_debug.print_conversations)
		{
			console_printf("%s: finished %s%s",
				conversation_def->name,
				success ? "successfully" : "prematurely",
				unable_to_begin ? " (unable to begin)" : "");
		}

		{
			conversation_datum *finished_conversation = conversation_get(conversation_index);
			short recent_index = ai_globals->recent_conversation_next_index;

			ai_globals->recent_conversation_next_index++;
			ai_globals->recent_conversation_next_index %= (short)NUMBEROF(ai_globals->recent_conversations);
			ai_globals->recent_conversation_count = MAX(ai_globals->recent_conversation_count, recent_index + 1);
			ai_globals->recent_conversations[recent_index].definition_index = finished_conversation->conversation_definition_index;
			ai_globals->recent_conversations[recent_index].unable_to_begin = unable_to_begin;
			ai_globals->recent_conversations[recent_index].finished_successfully = success;
			ai_globals->recent_conversations[recent_index].finish_time = game_time_get();
		}

		for (short index = 0; index < conversation_def->participants.count; index++)
		{
			if (TEST_FLAG(conversation->participant_bitmask, index))
			{
				long actor_index = conversation->actor_indices[index];
			}
		}

		datum_delete(conversation_data, conversation_index);
	}
}

static bool ai_conversation_begin(long conversation_index, bool *continue_trying)
{
	short index;
	conversation_datum *conversation = conversation_get(conversation_index);
	struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation->conversation_definition_index);
	unsigned long participants_possible_in_future = 0;
	bool try_alternates = false;
	bool found_alternates = false;
	bool found_specific_unit = false;
	bool success = true;
	bool success_possible_in_future = false;
	real best_participant_distance = REAL_MAX;

	conversation->participant_bitmask = 0;
	csmemset(conversation->actor_indices, NONE, sizeof(conversation->actor_indices));
	csmemset(conversation->dialogue_indices, NONE, sizeof(conversation->dialogue_indices));

	for (index = 0; index < conversation_definition->participants.count; index++)
	{
		ai_conversation_participant *participant = TAG_BLOCK_GET_ELEMENT(&conversation_definition->participants, index, ai_conversation_participant);

		if (!TEST_FLAG(participant->flags, _ai_conversation_participant_is_alternate_bit))
		{
			bool possible_in_future = false;

			ai_conversation_find_participant(
				conversation_index,
				index,
				&found_specific_unit,
				&try_alternates,
				&possible_in_future,
				&best_participant_distance);
			SET_FLAG(participants_possible_in_future, index, possible_in_future);
		}
	}

	if (success && try_alternates)
	{
		for (index = 0; index < conversation_definition->participants.count; index++)
		{
			ai_conversation_participant *participant = TAG_BLOCK_GET_ELEMENT(&conversation_definition->participants, index, ai_conversation_participant);

			if (!TEST_FLAG(conversation->participant_bitmask, index) && TEST_FLAG(participant->flags, _ai_conversation_participant_is_alternate_bit))
			{
				bool possible_in_future = false;

				if (ai_conversation_find_participant(conversation_index, index, &found_specific_unit, NULL, &possible_in_future, &best_participant_distance))
				{
					found_alternates = true;
				}
				else
				{
					SET_FLAG(participants_possible_in_future, index, possible_in_future);
				}
			}
		}
	}

	{
		bool participant_not_ready = false;
		bool participant_missing = false;

		for (index = 0; index < conversation_definition->participants.count; index++)
		{
			ai_conversation_participant *participant = TAG_BLOCK_GET_ELEMENT(&conversation_definition->participants, index, ai_conversation_participant);

			if (!TEST_FLAG(participant->flags, _ai_conversation_participant_optional_bit) &&
				!TEST_FLAG(conversation->participant_bitmask, index))
			{
				if (TEST_FLAG(participant->flags, _ai_conversation_participant_has_alternate_bit) && found_alternates)
				{
				}
				else if (TEST_FLAG(participant->flags, _ai_conversation_participant_is_alternate_bit) && !try_alternates)
				{
				}
				else
				{
					if (TEST_FLAG(participants_possible_in_future, index))
					{
						participant_not_ready = true;
					}
					else
					{
						participant_missing = true;
					}

					if (ai_debug.print_conversations)
					{
						char const *name = "none";
						short name_index = (participant->preexisting_object_name_index != NONE) ? participant->preexisting_object_name_index : participant->new_attach_object_name_index;

						if (name_index >= 0 && name_index < global_scenario_get()->object_names.count)
						{
							scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, name_index, scenario_object_name);

							name = object_name->name;
						}

						if (TEST_FLAG(participants_possible_in_future, index))
						{
							console_printf("%s: found participant %d/%s but not ready to talk yet",
								conversation_definition->name,
								index,
								name);
						}
						else
						{
							console_printf("%s: could not find participant %d/%s",
								conversation_definition->name,
								index,
								name);
						}
					}
					break;
				}
			}
		}

		if (participant_missing)
		{
			success = false;
		}
		else if (participant_not_ready)
		{
			success = false;
			success_possible_in_future = true;
		}
	}

	if (success &&
		TEST_FLAG(conversation_definition->flags, _ai_conversation_keep_trying_to_play_bit) &&
		conversation_definition->trigger_dist > 0.0f &&
		found_specific_unit &&
		best_participant_distance > conversation_definition->trigger_dist)
	{
		if (ai_debug.print_conversations)
		{
			console_printf("%s: participants currently outside trigger-dist %.1f > %.1f, must wait",
				conversation_definition->name,
				best_participant_distance,
				conversation_definition->trigger_dist);
		}

		success = false;
		success_possible_in_future = true;
	}

	conversation->triggering_player_unit_index = NONE;

	if (success && TEST_FLAG(conversation_definition->flags, _ai_conversation_player_must_be_visible_bit))
	{
		if (!found_specific_unit)
		{
			success = false;
		}
		else
		{
			c_data_iterator<player_datum> player_iterator;
			real best_player_dist = REAL_MAX;

			player_iterator.begin(player_data);

			while (player_iterator.next())
			{
				player_datum *player = player_iterator.get_datum();

				if (player->unit_index != NONE)
				{
					short index;
					real closest_distance = REAL_MAX;

					for (index = 0; index < conversation_definition->participants.count; index++)
					{
						if (conversation->actor_indices[index] != NONE)
						{
							long pref_index = prop_ref_get_active_by_unit_index(conversation->actor_indices[index], player->unit_index);

							if (pref_index != NONE)
							{
								prop_ref_datum *pref = prop_ref_get(pref_index);

								if (pref->status >= _prop_status_acknowledged)
								{
									closest_distance = MIN(closest_distance, pref->distance);
								}
							}
						}
					}

					if (closest_distance < best_player_dist)
					{
						conversation->triggering_player_unit_index = player->unit_index;
						best_player_dist = closest_distance;
					}
				}
			}

			if (conversation->triggering_player_unit_index == NONE)
			{
				if (ai_debug.print_conversations)
				{
					console_printf("%s: cannot start, nobody can see player", conversation_definition->name);
				}

				success = false;

				if (TEST_FLAG(conversation_definition->flags, _ai_conversation_keep_trying_to_play_bit))
				{
					success_possible_in_future = true;
				}
			}
		}
	}

	if (success && TEST_FLAG(conversation_definition->flags, _ai_conversation_player_must_be_looking_at_bit))
	{
		if (!found_specific_unit)
		{
		}
		else
		{
			c_data_iterator<player_datum> iterator;
			bool in_sight = false;

			iterator.begin(player_data);

			while (iterator.next())
			{
				player_datum *player = iterator.get_datum();

				if (player->unit_index != NONE)
				{
					short index;

					for (index = 0; index < conversation_definition->participants.count; index++)
					{
						if (conversation->actor_indices[index] != NONE)
						{
							actor_datum *actor = actor_get(conversation->actor_indices[index]);

							if (unit_can_see_point(player->unit_index, &actor->input.position.head_position, _pi / 6.0f))
							{
								in_sight = true;
								break;
							}
						}
					}
				}
			}

			if (!in_sight)
			{
				if (ai_debug.print_conversations)
				{
					console_printf("%s: cannot start, players are not looking at us", conversation_definition->name);
				}

				success = false;

				if (TEST_FLAG(conversation_definition->flags, _ai_conversation_keep_trying_to_play_bit))
				{
					success_possible_in_future = true;
				}
			}
		}
	}

	if (success)
	{
		for (index = 0; index < conversation_definition->participants.count; index++)
		{
			if (TEST_FLAG(conversation->participant_bitmask, index) && conversation->actor_indices[index] != NONE)
			{
				ai_conversation_participant *participant = TAG_BLOCK_GET_ELEMENT(&conversation_definition->participants, index, ai_conversation_participant);
				actor_datum *actor = actor_get(conversation->actor_indices[index]);

				if (participant->new_attach_object_name_index != NONE)
				{
					object_set_object_index_for_name_index(participant->new_attach_object_name_index, actor->meta.unit_index);
				}
			}
		}

		conversation->begun = true;
	}
	else
	{
		*continue_trying = success_possible_in_future && TEST_FLAG(conversation_definition->flags, _ai_conversation_keep_trying_to_play_bit);
	}

	return success;
}

static long ai_conversation_new(short conversation_definition_index, bool scripted)
{
	long conversation_index = datum_new(conversation_data);

	if (conversation_index == NONE && scripted)
	{
		c_data_iterator<conversation_datum> conversation_iterator;
		bool best_scripted = true;
		long best_creation_time = LONG_MAX;
		long best_index = NONE;

		conversation_iterator.begin(conversation_data);

		while (conversation_iterator.next())
		{
			conversation_datum *conversation = conversation_iterator.get_datum();

			if (conversation->scripted < best_scripted || conversation->creation_time < best_creation_time)
			{
				best_creation_time = conversation->creation_time;
				best_scripted = conversation->scripted;
				best_index = conversation_iterator.get_index();
			}
		}

		if (best_index != NONE)
		{
			if (ai_debug.print_conversations)
			{
				struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation_definition_index);

				console_printf("%s: this conversation is already running or trying to run, overwrite it", conversation_definition->name);
			}

			ai_conversation_finish(best_index, false, false);
			conversation_index = datum_new_at_index(conversation_data, best_index);
		}
	}

	if (conversation_index != NONE)
	{
		conversation_datum *conversation = conversation_get(conversation_index);

		conversation->conversation_definition_index = conversation_definition_index;
		conversation->line_index = NONE;
		conversation->scripted = scripted;
		conversation->creation_time = game_time_get();
	}

	return conversation_index;
}

static bool ai_conversation_find_participant(long conversation_index, short participant_index, bool *found_specific_unit_reference, bool *try_alternate_reference, bool *success_with_better_player_rating_reference, real *best_distance_reference)
{
	conversation_datum *conversation = conversation_get(conversation_index);
	struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation->conversation_definition_index);
	ai_conversation_participant *participant = TAG_BLOCK_GET_ELEMENT(&conversation_definition->participants, participant_index, ai_conversation_participant);
	short selected_variant_index = NONE;
	long selected_actor_index = NONE;
	real selected_actor_distance = REAL_MAX;
	bool success_with_better_player_rating = false;
	bool success = false;

	match_assert(THIS_FILE, 4825, conversation_definition && conversation);

	if (participant->selection_type == _ai_conversation_selection_disembodied)
	{
		selected_variant_index = 0;
		success = true;
	}
	else
	{
		actor_datum *actor = NULL;
		long actor_index = NONE;
		ai_index_actor_iterator ai_index_actor_iterator;
		actor_iterator actor_iterator;
		bool first_unit;
		short nearby_unit_count;
		real_point3d nearby_unit_positions[MAXIMUM_PARTICIPANTS_PER_CONVERSATION];
		short rejected_counts[NUMBER_OF_PARTICIPANT_REJECTION_REASONS];
		bool ignore_position = false;
		bool select_by_unit = false;
		bool select_by_ai_index = false;
		long select_unit_index = NONE;
		real selected_actor_weight = 0.0f;
		short possible_actor_count = 0;

		csmemset(rejected_counts, 0, sizeof(rejected_counts));

		if (participant->selection_type == _ai_conversation_selection_radio || participant->selection_type == _ai_conversation_selection_radio_sargeant)
		{
			ignore_position = true;
		}

		nearby_unit_count = 0;

		for (short nearby_participant_index = 0; nearby_participant_index < conversation_definition->participants.count; nearby_participant_index++)
		{
			if (conversation->actor_indices[nearby_participant_index] != NONE)
			{
				actor_datum *nearby_actor = actor_get(conversation->actor_indices[nearby_participant_index]);

				match_assert(THIS_FILE, 4876, nearby_unit_count < MAXIMUM_PARTICIPANTS_PER_CONVERSATION);
				nearby_unit_positions[nearby_unit_count++] = nearby_actor->input.position.body_position;
			}
		}

		first_unit = nearby_unit_count == 0;

		if (participant->preexisting_object_name_index != NONE)
		{
			select_unit_index = object_index_from_name_index(participant->preexisting_object_name_index);
			select_by_unit = true;
		}
		else if (participant->runtime_ai_index != NONE)
		{
			ai_index_actor_iterator_new(participant->runtime_ai_index, &ai_index_actor_iterator);
			select_by_ai_index = true;
		}
		else
		{
			actor_iterator_new(&actor_iterator, true);
		}

		while (true)
		{
			real actor_weight = 0.0f;
			real actor_distance = REAL_MAX;
			short actor_variant_index = NONE;
			real player_rating;
			unit_datum *player_unit = NULL;

			if (select_by_unit)
			{
				unit_datum *unit = unit_try_and_get(select_unit_index);

				actor = NULL;
				actor_index = NONE;

				if (unit && unit->unit.actor_index != NONE)
				{
					actor_index = unit->unit.actor_index;
					actor = actor_get(actor_index);
				}

				select_unit_index = NONE;
			}
			else if (select_by_ai_index)
			{
				actor = ai_index_actor_iterator_next(&ai_index_actor_iterator);
				actor_index = ai_index_actor_iterator.actor_iterator.index;
			}
			else
			{
				actor = actor_iterator_next(&actor_iterator);
				actor_index = actor_iterator.index;
			}

			if (!actor)
			{
				break;
			}

			possible_actor_count += 1;

			if (actor->meta.unit_index == NONE)
			{
				rejected_counts[_participant_rejected_swarm] += 1;
				continue;
			}

			if (actor->meta.type != participant->actor_type)
			{
				rejected_counts[_participant_rejected_wrong_type] += 1;
				continue;
			}

			{
				short conversation_participant_index;

				for (conversation_participant_index = 0; conversation_participant_index < conversation_definition->participants.count; conversation_participant_index++)
				{
					if (actor_index == conversation->actor_indices[conversation_participant_index])
					{
						break;
					}
				}

				if (conversation_participant_index < conversation_definition->participants.count)
				{
					rejected_counts[_participant_rejected_already_conversing] += 1;
					continue;
				}
			}

			{
				long player_unit_index;

				player_rating = ai_communication_get_player_rating(actor->meta.unit_index, first_unit, &player_unit_index, &actor_distance);

				if (player_unit_index == NONE)
				{
					if (!ignore_position)
					{
						rejected_counts[_participant_rejected_nowhere_near_player] += 1;
						success_with_better_player_rating = true;
						continue;
					}
				}
				else
				{
					actor_weight += player_rating;
					player_unit = unit_get(player_unit_index);
				}
			}

			{
				bool valid = true;

				switch (participant->selection_type)
				{
				case _ai_conversation_selection_friendly_actor:
				case _ai_conversation_selection_radio:
					if (player_unit && game_team_is_enemy(actor->meta.team_index, player_unit->object.owner_team_index))
					{
						valid = false;
					}
					break;
				case _ai_conversation_selection_in_player_vehicle:
					if (!player_unit)
					{
						valid = false;
					}
					else if (player_unit->object.parent_object_index == NONE || actor->input.vehicle_index != player_unit->object.parent_object_index)
					{
						valid = false;
					}
					else if (actor->input.vehicle_gunner)
					{
						actor_weight += 1.0f;
					}
					break;
				case _ai_conversation_selection_not_in_vehicle:
					if (actor->input.vehicle_index != NONE)
					{
						valid = false;
					}
					break;
				case _ai_conversation_selection_disembodied:
				case _ai_conversation_selection_sargeant:
				case _ai_conversation_selection_any_actor:
					break;
				}

				if (!valid)
				{
					rejected_counts[_participant_rejected_selection] += 1;
					continue;
				}
			}

			if (first_unit && !ignore_position && player_rating < 2.0f && conversation_definition->run_to_player_dist == 0.0f)
			{
				success_with_better_player_rating = true;
				rejected_counts[_participant_rejected_not_near_player] += 1;
				continue;
			}

			if (nearby_unit_count > 0)
			{
				real closest_dist_sq = REAL_MAX;
				short nearby_unit_index;

				for (nearby_unit_index = 0; nearby_unit_index < nearby_unit_count; nearby_unit_index++)
				{
					real distance_squared = distance_squared3d(&actor->input.position.body_position, &nearby_unit_positions[nearby_unit_index]);

					closest_dist_sq = MIN(closest_dist_sq, distance_squared);
				}

				if (closest_dist_sq < 4.5f * 4.5f)
				{
					real closest_distance = square_root(closest_dist_sq);

					actor_weight += 1.0f - (closest_distance - 1.5f) / 3.0f;
				}
			}

			{
				short dialogue_variant = 0;
				short change_variant_indices[MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT];
				short change_variant_indices_count = 0;
				short variant_index;
				short found_variant_index = NONE;
				bool found_match = false;

				for (variant_index = 0; variant_index < MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT; variant_index++)
				{
					if (participant->dialogue_variants[variant_index] != NONE)
					{
						if (participant->dialogue_variants[variant_index] == dialogue_variant)
						{
							found_variant_index = variant_index;
							found_match = true;
							break;
						}

						if (participant->dialogue_variants[variant_index] == 0)
						{
							found_variant_index = variant_index;
							found_match = true;
						}
					}
				}

				if (found_match)
				{
					match_assert(THIS_FILE, 5149, found_variant_index != NONE);
					actor_weight += 0.7f;
					actor_variant_index = found_variant_index;
				}
				else if (change_variant_indices_count > 0)
				{
					if (change_variant_indices_count == 1)
					{
						actor_variant_index = change_variant_indices[0];
					}
					else
					{
						actor_variant_index = change_variant_indices[_random_range(get_global_random_seed_address(), THIS_FILE, 5162, 0, change_variant_indices_count)];
					}

					match_assert(THIS_FILE, 5164, (actor_variant_index >= 0) && (actor_variant_index < MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT));
				}
				else
				{
					rejected_counts[_participant_rejected_no_dialogue_match] += 1;
					continue;
				}
			}

			if (actor_weight > selected_actor_weight)
			{
				selected_actor_index = actor_index;
				selected_actor_weight = actor_weight;
				selected_actor_distance = actor_distance;
				selected_variant_index = actor_variant_index;
				success = true;
			}
		}

		if (!success && ai_debug.print_conversations)
		{
			char potential_desc[256];
			char const *name = "none";
			short name_index = (participant->preexisting_object_name_index != NONE) ? participant->preexisting_object_name_index : participant->new_attach_object_name_index;

			if (name_index >= 0 && name_index < global_scenario_get()->object_names.count)
			{
				scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, name_index, scenario_object_name);

				name = object_name->name;
			}

			if (select_by_unit)
			{
				strcpy(potential_desc, "<specific unit>");
			}
			else if (select_by_ai_index)
			{
				ai_index_to_string(participant->runtime_ai_index, global_scenario_get(), potential_desc, sizeof(potential_desc));
			}
			else
			{
				strcpy(potential_desc, "<everyone>");
			}

			console_printf("%s: didn't find %d/%s in %s (%d possible actors)",
				conversation_definition->name,
				participant_index,
				name,
				potential_desc,
				possible_actor_count);

			if (possible_actor_count > 0)
			{
				char str[512];
				short reason_index;
				char const *rejection_reasons[] =
				{
					"swarm",
					"wrong-type",
					"already-conversing",
					"nowhere-near-player",
					"selection",
					"not-near-player",
					"no-dialogue-match"
				};

				match_assert(THIS_FILE, 5220, NUMBEROF(rejection_reasons) == NUMBER_OF_PARTICIPANT_REJECTION_REASONS);
				strcpy(str, "  reasons: ");

				for (reason_index = 0; reason_index < NUMBER_OF_PARTICIPANT_REJECTION_REASONS; reason_index++)
				{
					if (rejected_counts[reason_index] > 0)
					{
						sprintf(&str[strlen(str)], "%s(%d) ", rejection_reasons[reason_index], rejected_counts[reason_index]);
					}
				}

				console_printf(str);
			}
		}
	}

	if (success)
	{
		SET_FLAG(conversation->participant_bitmask, participant_index, true);
		conversation->actor_indices[participant_index] = selected_actor_index;
		conversation->dialogue_indices[participant_index] = selected_variant_index;

		if (found_specific_unit_reference && selected_actor_index != NONE)
		{
			*found_specific_unit_reference = true;
		}
	}
	else if (TEST_FLAG(participant->flags, _ai_conversation_participant_has_alternate_bit) && try_alternate_reference)
	{
		*try_alternate_reference = true;
	}

	if (success_with_better_player_rating && success_with_better_player_rating_reference)
	{
		*success_with_better_player_rating_reference = true;
	}

	if (best_distance_reference && *best_distance_reference > selected_actor_distance)
	{
		*best_distance_reference = selected_actor_distance;
	}

	return success;
}
