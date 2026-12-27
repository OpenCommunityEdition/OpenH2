#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h> /* only for the number of its declarations: it decides the registers in some functions */
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_dialogue_definitions.h"
#include "ai/ai_dialogue_queue.h"
#include "ai/ai_orders.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/joint_behavior.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/damage_reporting.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/dialogue_definitions.h"
#include "units/emotion_animation.h"
#include "units/unit_control.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* the original reads some header that brings this one: with its type aligned to 16 cl passes no parameter of a static function in ebx. Which header it was is not known */
#include <xmmintrin.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai_dialogue.cpp"

enum
{
	k_max_dialogue_records = 300,
	k_max_vocalization_records = 15,
	k_maximum_dialogue_options = 100,
	k_object_dialogue_mask = _object_mask_unit | _object_mask_projectile | _object_mask_creature,
	k_max_unit_seats = 64
};

extern string_id const g_involuntary_vocalization_names[] =
{
	_string_id_dth,
	_string_id_dth_fall,
	_string_id_dth_mjr,
	_string_id_dth_slw,
	_string_id_dth_hdsht,
	_string_id_dth_slnt,
	_string_id_dth_drama,
	_string_id_pain,
	_string_id_pain_mdm,
	_string_id_pain_mjr,
	_string_id_pain_shld,
	_string_id_pain_fall,
	_string_id_flee,
	_string_id_cower,
	_string_id_fall,
	_string_id_srprs,
	_string_id_brsrk,
	_string_id_pstcmbt,
	_string_id_melee,
	_string_id_meleeleap,
	_string_id_panic,
	_string_id_reanimate
};

static long const g_dialogue_animation_names[k_dialogue_animation_count] =
{
	_string_id_empty_string,
	_string_id_shakefist,
	_string_id_cheer,
	_string_id_surprise_front,
	_string_id_surprise_back,
	_string_id_taunt,
	_string_id_brace,
	_string_id_point,
	_string_id_hold,
	_string_id_wave,
	_string_id_advance,
	_string_id_fallback
};

static real const k_vocalization_specificity_penalty = 0.8f;
static real const k_max_dialogue_player_unit_distance = 8.0f;
static real const k_max_dialogue_respond_distance = 8.0f;
static real const k_dialogue_record_life = 1.5f;
static real const k_response_delay = 0.2f;
static real_argb_color const k_dialogue_subject_color = { 1.0f, 1.0f, 0.0f, 0.0f };
static real_argb_color const k_dialogue_subject_color_dim = { 1.0f, 0.3f, 0.0f, 0.0f };
static real_argb_color const k_dialogue_cause_color = { 1.0f, 0.0f, 1.0f, 0.0f };
static real_argb_color const k_dialogue_cause_color_dim = { 1.0f, 0.0f, 0.3f, 0.0f };
static real_argb_color const k_dialogue_speaker_color = { 1.0f, 0.0f, 0.0f, 1.0f };
static real_argb_color const k_dialogue_speaker_color_dim = { 1.0f, 0.0f, 0.0f, 0.3f };

/* ---------- types */

struct s_dialogue_trigger_record
{
	short dialogue_type;
	long subject_unit_index;
	long cause_object_index;
	long speaker_unit_index;
	short vocalization_index;
	long creation_time;
};

struct dialogue_option
{
	short vocalization_index;
	long speaker_unit_index;
	long listener_object_index;
	long sound_definition_index;
	real weight;
};

/* ---------- prototypes */

void ai_dialogue_event_internal(ai_dialogue_definitions *dialogue_globals, short dialogue_type, long subject_unit_index, long cause_object_index, long reply_record_index, long ai_index, short damage_type, dialogue_option *options, short max_num_options, short *num_options);
void ai_dialogue_event_evaluate_pattern(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long subject_unit_index, long cause_object_index, long reply_record_index, long ai_index, short hostility, short subject_actor_type, short cause_actor_type, short damage_type, dialogue_option *options, short max_num_options, short *num_options);
bool pattern_match_object_type(short type, long object_index, real *pattern_specificity);
bool vehicle_is_turret(long vehicle_index);
bool pattern_match_ai_type_name(long object_index, string_id type_name, real *pattern_specificity);
bool dialogue_speak(ai_dialogue_definitions *dialogue_globals, long vocalization_start_time, short dialogue_type, dialogue_option *option, ai_information_data *info, long reply_record_index, long *record_index_out);
bool dialogue_reply_event(long speaker_unit_index, long listener_object_index, long original_record_index, dialogue_option *option_out, long *reply_record_index_out);
static short dialogue_unit_can_vocalize(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long unit_index, long subject_unit_index, long cause_object_index, long reply_record_index, long *sound_definition_index_reference, real *vocalization_factor_reference);
__declspec(noinline) long dialogue_find_speaker_ai_index(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long ai_index, long reply_record_index, long *sound_definition_index, short *chosen_vocalization_index, real *vocalization_factor, real *player_factor);
long dialogue_find_speaker(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long subject_unit_index, long cause_object_index, long reply_record_index, long ai_index, bool friendly, bool leader, bool peer, long *sound_definition_index, short *chosen_vocalization_index, real *vocalization_factor, real *player_factor);
static long dialogue_find_speaker_enemy_ai_index(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long ai_index, long reply_record_index, long *sound_definition_index, short *chosen_vocalization_index, real *vocalization_factor, real *player_factor);
long dialogue_find_speaker_vehicle(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long subject_unit_index, long cause_object_index, long reply_record_index, bool friendly, long *sound_definition_index, short *chosen_vocalization_index, real *vocalization_factor, real *player_factor);
long dialogue_find_speaker_joint(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long subject_unit_index, long cause_object_index, long reply_record_index, bool leader, long *sound_definition_index, short *chosen_vocalization_index, real *vocalization_factor, real *player_factor);
long dialogue_find_speaker_clump(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long subject_unit_index, long cause_object_index, long reply_record_index, long *sound_definition_index, short *chosen_vocalization_index, real *vocalization_factor, real *player_factor);
long dialogue_get_team_vocalization_delay(ai_dialogue_definitions *dialogue_globals, team_dialogue_state *team_dialogue_state, short vocalization_index);
short dialogue_choose_option(dialogue_option *options, short num_options);
s_dialogue_trigger_record *dialogue_record_new(void);

/* ---------- globals */

char const *g_dialogue_names[k_dialogue_type_count] =
{
	"death",
	"unused",
	"unused",
	"damage",
	"damage unused 1",
	"damage unused 2",
	"sighted_new",
	"sighted_new major",
	"unused",
	"sighted_old",
	"sighted_first",
	"sighted_special",
	"unused",
	"heard_new",
	"unused",
	"heard_old",
	"unused",
	"unused",
	"unused",
	"acknowledge_multiple",
	"unused",
	"unused",
	"unused",
	"found_unit",
	"found_unit_presearch",
	"found_unit_pursuit",
	"found_unit_self_preserving",
	"found_unit_retreating",
	"throwing_grenade",
	"noticed_grenade",
	"fighting",
	"charging",
	"suppressing_fire",
	"grenade_uncover",
	"unused",
	"unused",
	"dive",
	"evade",
	"avoid",
	"surprised",
	"unused",
	"unused",
	"presearch",
	"presearch_start",
	"search",
	"search_start",
	"investigate_failed",
	"uncover_failed",
	"pursuit_failed",
	"investigate_start",
	"abandoned_search_space",
	"abandoned_search_time",
	"presearch_failed",
	"abandoned_search_restricted",
	"investigate_pursuit_start",
	"postcombat_inspect_body",
	"vehicle_slow_down",
	"vehicle_get_in",
	"idle",
	"taunt",
	"taunt_reply",
	"retreat",
	"retreat_from_scary_target",
	"retreat_from_dead_leader",
	"retreat_from_proximity",
	"retreat_from_low_shield",
	"flee",
	"cowering",
	"unused",
	"unused",
	"unused",
	"cover",
	"covered",
	"unused",
	"unused",
	"unused",
	"pursuit_start",
	"pursuit_sync_start",
	"pursuit_sync_join",
	"pursuit_sync_quorum",
	"melee",
	"unused",
	"unused",
	"unused",
	"vehicle_falling",
	"vehicle_woohoo",
	"vehicle_scared",
	"vehicle_crazy",
	"unused",
	"unused",
	"leap",
	"unused",
	"unused",
	"postcombat_win",
	"postcombat_lose",
	"postcombat_neutral",
	"shoot_corpse",
	"postcombat start",
	"inspect_body_start",
	"postcombat_status",
	"unused",
	"vehicle_entry_start_driver",
	"vehicle_enter",
	"vehicle_entry_start_gun",
	"vehicle_entry_start_passenger",
	"vehicle_exit",
	"evict_driver",
	"evict_gunner",
	"evict_passenger",
	"unused",
	"unused",
	"new_order_advance",
	"new_order_charge",
	"new_order_fallback",
	"new_order_retreat",
	"new_order_moveon",
	"new_order_arrival",
	"new_order_entervcl",
	"new_order_exitvcl",
	"new_order_fllplr",
	"new_order_leaveplr",
	"new_order_support",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused",
	"emerge",
	"unused",
	"unused",
	"unused",
	"curse",
	"unused",
	"unused",
	"unused",
	"threaten",
	"unused",
	"unused",
	"unused",
	"cover_friend",
	"unused",
	"unused",
	"unused",
	"strike",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused",
	"gloat",
	"unused",
	"unused",
	"unused",
	"greet",
	"unused",
	"unused",
	"unused",
	"unused",
	"player_look",
	"player_look_longtime",
	"unused",
	"unused",
	"unused",
	"unused",
	"panic_grenade_attached",
	"unused",
	"unused",
	"unused",
	"unused",
	"help response",
	"unused",
	"unused",
	"unused",
	"remind",
	"unused",
	"unused",
	"unused",
	"unused",
	"weapon_trade_better",
	"weapon_trade_worse",
	"weapon_reade_equal",
	"unused",
	"unused",
	"unused",
	"betray",
	"unused",
	"forgive",
	"unused",
	"reanimate",
	"unused"
};

static profile_section profile_section_ai_dialogue_event = { "ai_dialogue_event", NONE, true };
static profile_section profile_section_ai_dialogue_event_internal = { "ai_dialogue_event_internal", NONE, true };

s_dialogue_trigger_record g_dialogue_record[k_max_dialogue_records];
s_data_array *vocalization_record_data;
team_dialogue_state *g_team_dialogue_state;
short g_vocalization_log_by_team[k_dialogue_team_count][k_max_vocalizations];
short g_vocalization_log[k_max_vocalizations];

/* ---------- code */

void ai_dialogue_initialize(void)
{
	g_team_dialogue_state = (team_dialogue_state *)game_state_malloc("vocalization timers", NULL, sizeof(team_dialogue_state) * k_dialogue_team_count);
	vocalization_record_data = data_new("vocalization records", k_max_vocalization_records, sizeof(s_vocalization_record), 0, THIS_FILE, 543, (c_allocation_base *)g_gamestate_allocation);
	match_assert(THIS_FILE, 544, vocalization_record_data);
}

void ai_dialogue_initialize_for_new_map(void);

void ai_dialogue_dispose_from_old_map(void);

void ai_dialogue_handle_ai_reset(void);

ai_dialogue_definitions *ai_dialogue_globals_get(void);

short ai_dialogue_get_involuntary_vocalization_index(short type);

bool ai_dialogue_event(short dialogue_type, long subject_unit_index, long cause_object_index, long ai_index, short damage_type, ai_information_data *info);

bool vehicle_is_turret(long vehicle_index);

bool pattern_match_object_type(short type, long object_index, real *pattern_specificity);

bool pattern_match_ai_type_name(long object_index, string_id type_name, real *pattern_specificity);

void ai_dialogue_event_evaluate_pattern(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long subject_unit_index, long cause_object_index, long reply_record_index, long ai_index, short hostility, short subject_actor_type, short cause_actor_type, short damage_type, dialogue_option *options, short max_num_options, short *num_options);

void ai_dialogue_event_internal(ai_dialogue_definitions *dialogue_globals, short dialogue_type, long subject_unit_index, long cause_object_index, long reply_record_index, long ai_index, short damage_type, dialogue_option *options, short max_num_options, short *num_options);

bool dialogue_reply_event(long speaker_unit_index, long listener_object_index, long original_record_index, dialogue_option *option_out, long *reply_record_index_out);

bool dialogue_speak(ai_dialogue_definitions *dialogue_globals, long vocalization_start_time, short dialogue_type, dialogue_option *option, ai_information_data *info, long reply_record_index, long *record_index_out);

void ai_dialogue_started(long unit_index, short priority, short vocalization_index, long record_index, ai_information_packet *ai_packet);

void ai_dialogue_notify(long unit_index, short priority, short vocalization_index, long record_index, ai_information_packet *ai_information);

void dialogue_emotion(long actor_index, short emotion, short duration)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	if (emotion >= 0 && emotion < k_emotion_state_count)
	{
		unit_set_emotional_state(actor->meta.unit_index, emotion, 1.0f, 0.5f);
		actor->control.emotion_ticks = duration;
	}
}

void ai_dialogue_finished(long unit_index, short priority, short vocalization_index, long record_index, ai_information_packet *ai_information)
{
	if (record_index != NONE)
	{
		ai_dialogue_queue_vocalization_finished(unit_index, record_index);
	}
}

static short dialogue_unit_can_vocalize(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long unit_index, long subject_unit_index, long cause_object_index, long reply_record_index, long *sound_definition_index_reference, real *vocalization_factor_reference)
{
	bool success = true;
	unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);
	real vocalization_factor = 1.0f;
	team_dialogue_state *team_state;
	long current_time;
	actor_datum *actor = NULL;
	long cause_unit_index = NONE;
	unit_datum *cause_unit = NULL;
	object_datum *cause_object = NULL;
	short vocalization_index = pattern->vocalization_index;
	unit_datum *subject_unit = NULL;
	long sound_definition_index;
	vocalization *vocalization;

	if (subject_unit_index != NONE)
	{
		subject_unit = (unit_datum *)object_get_and_verify_type(subject_unit_index, _object_mask_unit);
	}

	if (cause_object_index != NONE)
	{
		cause_object = (object_datum *)object_get_and_verify_type(cause_object_index, _object_mask_all);
		if (TEST_BIT(_object_mask_unit, cause_object->object.object_identifier.get_type()))
		{
			cause_unit_index = cause_object_index;
			cause_unit = (unit_datum *)cause_object;
		}
	}

	if (vocalization_index < 0 || vocalization_index >= dialogue_globals->vocalizations.count)
	{
		vocalization_index = NONE;
		success = false;
	}
	else
	{
		vocalization = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->vocalizations, vocalization_index, struct vocalization);
		short priority = vocalization->priority;

		match_assert(THIS_FILE, 2290, sound_definition_index_reference);
		match_assert(THIS_FILE, 2291, vocalization_factor_reference);
		match_assert(THIS_FILE, 2292, vocalization != NULL);

		current_time = game_time_get();
		team_state = team_dialogue_state_get(unit->unit.team_index);
		if (unit->unit.actor_index != NONE)
		{
			actor = DATUM_GET(actor_data, unit->unit.actor_index, actor_datum);
		}

		if (success && actor)
		{
			if (actor->state.suppress_combat)
			{
				success = false;
			}
			else if ((actor->state.berserk || actor_executing(unit->unit.actor_index, _retreat_behavior)) && priority < _dialogue_priority_scream)
			{
				success = false;
			}
		}

		if (unit->unit.flags.test(_unit_active_camouflaged_bit))
		{
			success = false;
		}

		if (unit->object.object_identifier.get_type() == _object_type_biped)
		{
			biped_datum *biped = (biped_datum *)unit;
			if (biped->biped.stun_ticks > 0)
			{
				success = false;
			}
		}

		if (success && reply_record_index != NONE)
		{
			s_vocalization_record *original_record = DATUM_GET(vocalization_record_data, reply_record_index, s_vocalization_record);
			if (unit_get_dialogue_variant(unit_index) == original_record->variant_designator)
			{
				success = false;
			}
		}

		if (pattern && success)
		{
			if (actor)
			{
				long condition_flags = behavior_build_condition_flags(unit->unit.actor_index);
				if ((condition_flags & pattern->condition_flags) != condition_flags)
				{
					vocalization_index = NONE;
					success = false;
				}
				else if (actor->commands.first_command_script_index != NONE)
				{
					command_script_datum *cs = DATUM_GET(command_script_data, actor->commands.first_command_script_index, command_script_datum);
					success = cs->enable_dialogue;
				}
			}

			if (success && TEST_BIT(pattern->flags, _pattern_subject_visible_bit) && unit_index != subject_unit_index && actor)
			{
				bool subject_visible = false;
				if (subject_unit_index != NONE)
				{
					long pref_index = prop_ref_get_acknowledged_by_object_index(unit->unit.actor_index, subject_unit_index);
					if (pref_index != NONE)
					{
						prop_ref_datum *pref = DATUM_GET(prop_ref_data, pref_index, prop_ref_datum);
						subject_visible = pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned;
					}
				}
				if (!subject_visible)
				{
					vocalization_index = NONE;
					success = false;
				}
			}

			if (success && TEST_BIT(pattern->flags, _pattern_cause_visible_bit) && unit_index != cause_unit_index && actor)
			{
				bool cause_visible = false;
				if (cause_unit_index != NONE)
				{
					long pref_index = prop_ref_get_acknowledged_by_object_index(unit->unit.actor_index, cause_unit_index);
					if (pref_index != NONE)
					{
						prop_ref_datum *pref = DATUM_GET(prop_ref_data, pref_index, prop_ref_datum);
						cause_visible = pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned;
					}
				}
				if (!cause_visible)
				{
					vocalization_index = NONE;
					success = false;
				}
			}

			if (success)
			{
				bool friends_present = false;
				bool pattern_friends_present = TEST_BIT(pattern->flags, _pattern_friends_present_bit);
				if (!game_team_is_enemy(unit->unit.team_index, _campaign_team_player))
				{
					friends_present = true;
				}
				else if (actor && actor->meta.clump_index != NONE)
				{
					clump_datum *clump = DATUM_GET(clump_data, actor->meta.clump_index, clump_datum);
					if (clump->num_members > 1)
					{
						friends_present = true;
					}
				}

				if (pattern_friends_present && !friends_present)
				{
					vocalization_index = NONE;
					success = false;
				}
				else if (!pattern_friends_present && friends_present)
				{
					vocalization_factor *= 0.6f;
				}
			}

			if (success && TEST_BIT(pattern->flags, _pattern_subject_is_target_bit) && actor)
			{
				bool subject_is_target = false;
				if (subject_unit_index != NONE && actor->target.target_prop_index != NONE)
				{
					prop_ref_datum *target = DATUM_GET(prop_ref_data, actor->target.target_prop_index, prop_ref_datum);
					subject_is_target = target->object_index == subject_unit_index;
				}
				if (!subject_is_target)
				{
					vocalization_index = NONE;
					success = false;
				}
				else
				{
					vocalization_factor *= 1.1f;
				}
			}

			if (success && TEST_BIT(pattern->flags, _pattern_cause_is_target_bit) && actor)
			{
				bool cause_is_target = false;
				if (cause_unit_index != NONE && actor->target.target_prop_index != NONE)
				{
					prop_ref_datum *target = DATUM_GET(prop_ref_data, actor->target.target_prop_index, prop_ref_datum);
					cause_is_target = target->object_index == cause_unit_index;
				}
				if (!cause_is_target)
				{
					vocalization_index = NONE;
					success = false;
				}
				else
				{
					vocalization_factor *= 1.1f;
				}
			}

			if (success && TEST_BIT(pattern->flags, _pattern_cause_is_player_or_speaker_is_player_ally_bit))
			{
				if (cause_unit && cause_unit->unit.player_index != NONE)
				{
				}
				else if (!game_team_is_enemy(unit->unit.team_index, _campaign_team_player))
				{
				}
				else
				{
					success = false;
				}
			}

			if (success && TEST_BIT(pattern->flags, _pattern_speaker_is_searching_bit))
			{
				if (actor)
				{
					if (actor_executing(unit->unit.actor_index, _search_behavior) || actor_executing(unit->unit.actor_index, _presearch_behavior))
					{
					}
					else
					{
						success = false;
					}
				}
				else
				{
					success = false;
				}
			}

			if (success && TEST_BIT(pattern->flags, _pattern_speaker_is_following_player_bit))
			{
				success = false;
				if (actor && actor->meta.squad_index != NONE)
				{
					squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_datum);
					orders_definition *orders = squad_get_orders(squad);
					if (orders)
					{
						success = TEST_BIT(orders->flags, _order_follow_player);
					}
				}
				else
				{
					success = false;
				}
			}

			if (success && TEST_BIT(pattern->flags, _pattern_cause_is_primary_player_ally_bit))
			{
				success = false;
				if (cause_unit && cause_unit->unit.player_index != NONE)
				{
					if (unit->unit.team_index == _campaign_team_player)
					{
						success = true;
					}
					else if (!game_team_is_enemy(unit->unit.team_index, _campaign_team_player))
					{
						player_datum *player = DATUM_GET(player_data, cause_unit->unit.player_index, player_datum);
						switch (unit->unit.team_index)
						{
						case _campaign_team_human:
							success = player->configuration.appearance.player_character_type == _player_character_type_masterchief;
							break;
						case _campaign_team_covenant:
						case _campaign_team_prophet:
							success = player->configuration.appearance.player_character_type == _player_character_type_dervish;
							break;
						default:
							success = false;
							break;
						}
					}
				}
			}

			if (success && pattern->danger_level > _danger_none)
			{
				real danger_threshold = ai_danger_level(pattern->danger_level);
				if (actor && actor->emotions.perceived_danger < danger_threshold)
				{
					vocalization_index = NONE;
					success = false;
				}
			}

			if (success)
			{
				if (actor)
				{
					long actor_index = unit->unit.actor_index;
					short actor_attitude = actor_get_attitude(actor_index);
					if (pattern->attitude == actor_attitude)
					{
					}
					else if (pattern->attitude == 0)
					{
						vocalization_factor *= 0.6f;
					}
					else
					{
						vocalization_index = NONE;
						success = false;
					}
				}
				else if (pattern->attitude != 0)
				{
					vocalization_index = NONE;
					success = false;
				}
			}

			if (unit->unit.actor_index != NONE)
			{
				actor_datum *speaking_actor = DATUM_GET(actor_data, unit->unit.actor_index, actor_datum);
				if (speaking_actor->state.combat_status <= vocalization->max_combat_status)
				{
				}
				else
				{
					vocalization_index = NONE;
					success = false;
				}
			}

			if (success)
			{
				vocalization_factor *= ai_dialogue_queue_unit_vocalization_weight(unit_index, vocalization_index);
			}
		}

		if (success)
		{
			if (unit->unit.player_index != NONE)
			{
				vocalization_index = NONE;
				success = false;
			}
			else
			{
				real character_skip_fraction = vocalization->skip_fraction;
				if ((subject_unit && subject_unit->unit.player_index != NONE) || (cause_unit && cause_unit->unit.player_index != NONE))
				{
					character_skip_fraction = vocalization->player_skip_fraction;
				}

				success = false;
				real skip_roll = _real_random(get_random_seed_address(), "ai-dialogue-skip-fraction", THIS_FILE, 2699);
				if (skip_roll < character_skip_fraction)
				{
				}
				else
				{
					while (vocalization_index != NONE && vocalization)
					{
						sound_definition_index = NONE;
						if (match_assert_return(THIS_FILE, 2711, team_state)->dialogue_vocalization_suppression_timer[vocalization_index] <= current_time && unit_can_vocalize(unit_index, vocalization_index, &sound_definition_index))
						{
							success = true;
							break;
						}
						vocalization_factor *= k_vocalization_specificity_penalty;
						vocalization_index = vocalization->parent_index;
						if (vocalization_index != NONE)
						{
							vocalization = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->vocalizations, vocalization_index, struct vocalization);
						}
					}
				}
			}
		}
	}

	if (!success)
	{
		*vocalization_factor_reference = 0.0f;
		*sound_definition_index_reference = NONE;
	}
	else
	{
		match_assert(THIS_FILE, 2744, (vocalization_index != NONE) && (vocalization != NULL));
		*vocalization_factor_reference = vocalization_factor;
		*sound_definition_index_reference = sound_definition_index;
	}

	return vocalization_index;
}

real dialogue_player_weighting(long unit_index)
{
	real weight = 0.0f;
	unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);
	actor_datum *actor = NULL;
	bool found_weight = false;

	if (unit->unit.actor_index != NONE)
	{
		actor = DATUM_GET(actor_data, unit->unit.actor_index, actor_datum);
		if (actor->input.player_weighting_valid)
		{
			weight = actor->input.player_weighting;
			found_weight = true;
		}
	}

	if (!found_weight && actor)
	{
		real best_weight = 0.0f;
		bool found_player = false;
		c_data_iterator<player_datum> player_iterator;
		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			if (player->unit_index != NONE)
			{
				weight = 0.0f;
				found_player = true;
				real_point3d player_origin;
				object_get_origin(player->unit_index, &player_origin);
				real distance_sq = distance_squared3d(&actor->input.position.body_position, &player_origin);
				if (distance_sq > k_max_dialogue_player_unit_distance * k_max_dialogue_player_unit_distance)
				{
					weight = 0.0f;
				}
				else
				{
					real_vector3d aiming_vector;
					real_vector3d player_to_actor;
					unit_get_aiming_vector(player->unit_index, &aiming_vector);
					vector_from_points3d(&player_origin, &actor->input.position.body_position, &player_to_actor);
					if (normalize3d(&player_to_actor) > 0.0f)
					{
						weight = 1.0f - (distance_sq / (k_max_dialogue_player_unit_distance * k_max_dialogue_player_unit_distance));
						real dot = dot_product3d(&aiming_vector, &player_to_actor);
						if (dot < 0.0f)
						{
							weight *= 0.5f * PIN(dot + 1.0f, 0.0f, 1.0f) + 0.5f;
						}
						long player_pref_index = prop_ref_get_by_object_index(unit->unit.actor_index, player->unit_index, false);
						if (player_pref_index != NONE)
						{
							prop_ref_datum *pref = DATUM_GET(prop_ref_data, player_pref_index, prop_ref_datum);
							if (pref->visibility < _actor_perception_partial)
							{
								weight *= 0.5f;
							}
						}
					}
					weight = 0.3f * weight + 0.7f;
				}
			}
			if (weight > best_weight)
			{
				best_weight = weight;
			}
		}

		if (!found_player)
		{
			best_weight = 1.0f;
		}
		actor->input.player_weighting = best_weight;
		actor->input.player_weighting_valid = true;
		weight = best_weight;
	}

	return weight;
}

long dialogue_find_speaker_ai_index(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long ai_index, long reply_record_index, long *sound_definition_index, short *chosen_vocalization_index, real *vocalization_factor, real *player_factor)
{
	long result = NONE;
	real best_weighting = 0.0f;
	long best_sound_definition_index = NONE;
	long best_vocalization = NONE;
	long best_unit_index = NONE;
	real best_vocalization_factor = 0.0f;
	real best_player_factor = 0.0f;

	ai_index_actor_iterator iterator;
	ai_index_actor_iterator_new(ai_index, &iterator);
	actor_datum *actor;
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		short temp_chosen_vocalization = NONE;
		long temp_sound_definition_index = NONE;
		real temp_vocalization_factor = 0.0f;
		if (actor->meta.unit_index != NONE)
		{
			temp_chosen_vocalization = dialogue_unit_can_vocalize(dialogue_globals, pattern, actor->meta.unit_index, NONE, NONE, reply_record_index, &temp_sound_definition_index, &temp_vocalization_factor);
			if (temp_chosen_vocalization != NONE && temp_vocalization_factor > 0.0f)
			{
				real temp_player_factor = dialogue_player_weighting(actor->meta.unit_index);
				real temp_weighting = temp_player_factor * temp_vocalization_factor;
				if (temp_weighting > best_weighting)
				{
					best_weighting = temp_weighting;
					best_vocalization_factor = temp_vocalization_factor;
					best_player_factor = temp_player_factor;
					best_unit_index = actor->meta.unit_index;
					best_vocalization = temp_chosen_vocalization;
					best_sound_definition_index = temp_sound_definition_index;
				}
			}
		}
	}

	*sound_definition_index = best_sound_definition_index;
	*chosen_vocalization_index = (short)best_vocalization;
	*vocalization_factor = best_vocalization_factor;
	*player_factor = best_player_factor;
	result = best_unit_index;
	return result;
}

static long dialogue_find_speaker_enemy_ai_index(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long ai_index, long reply_record_index, long *sound_definition_index, short *chosen_vocalization_index, real *vocalization_factor, real *player_factor);

long dialogue_find_speaker(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long subject_unit_index, long cause_object_index, long reply_record_index, long ai_index, bool friendly, bool leader, bool peer, long *sound_definition_index, short *chosen_vocalization_index, real *vocalization_factor, real *player_factor);

long dialogue_find_speaker_vehicle(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long subject_unit_index, long cause_object_index, long reply_record_index, bool friendly, long *sound_definition_index, short *chosen_vocalization_index, real *vocalization_factor, real *player_factor)
{
	long best_unit_index = NONE;
	real best_weighting = 0.0f;
	real best_vocalization_factor = 0.0f;
	real best_player_factor = 0.0f;
	short best_vocalization = NONE;
	long best_sound_definition_index = NONE;
	unit_datum *subject_unit = (unit_datum *)object_get_and_verify_type(subject_unit_index, _object_mask_unit);
	long result = NONE;

	match_assert(THIS_FILE, 3193, sound_definition_index);
	match_assert(THIS_FILE, 3194, chosen_vocalization_index);
	match_assert(THIS_FILE, 3195, vocalization_factor);
	match_assert(THIS_FILE, 3196, player_factor);

	if (subject_unit->object.parent_object_index != NONE && subject_unit->unit.parent_seat_index != NONE && object_get_type(subject_unit->object.parent_object_index) == _object_type_vehicle)
	{
		long vehicle_index = vehicle_get_ultimate_parent(subject_unit->object.parent_object_index);
		unit_seat_source seat_array[k_max_unit_seats];
		short num_seats = 0;
		num_seats = unit_get_all_seats(vehicle_index, seat_array, k_max_unit_seats);
		for (short seat_array_index = 0; seat_array_index < num_seats; seat_array_index++)
		{
			long occupant_unit_index = unit_seat_get_occupant(seat_array[seat_array_index].unit_index, seat_array[seat_array_index].seat_index);
			if (occupant_unit_index == subject_unit_index || occupant_unit_index == cause_object_index)
			{
				/* neither participant can reply */
			}
			else if (occupant_unit_index != NONE)
			{
				unit_datum *occupant_unit = (unit_datum *)object_get_and_verify_type(occupant_unit_index, _object_mask_unit);
				if (game_team_is_enemy(occupant_unit->unit.team_index, subject_unit->unit.team_index))
				{
					/* ignore enemy occupants */
				}
				else if (occupant_unit->unit.actor_index != NONE)
				{
					long temp_sound_definition_index;
					real temp_vocalization_factor;
					short temp_chosen_vocalization = dialogue_unit_can_vocalize(dialogue_globals, pattern, occupant_unit_index, subject_unit_index, cause_object_index, reply_record_index, &temp_sound_definition_index, &temp_vocalization_factor);
					if (temp_chosen_vocalization != NONE && temp_vocalization_factor > 0.0f)
					{
						real temp_player_factor = dialogue_player_weighting(occupant_unit_index);
						real temp_weighting = temp_player_factor * temp_vocalization_factor;
						if (temp_weighting > best_weighting)
						{
							best_weighting = temp_weighting;
							best_vocalization_factor = temp_vocalization_factor;
							best_player_factor = temp_player_factor;
							best_vocalization = temp_chosen_vocalization;
							best_sound_definition_index = temp_sound_definition_index;
							best_unit_index = occupant_unit_index;
						}
					}
				}
			}
		}
	}

	*sound_definition_index = best_sound_definition_index;
	*chosen_vocalization_index = best_vocalization;
	*vocalization_factor = best_vocalization_factor;
	*player_factor = best_player_factor;
	result = best_unit_index;
	return result;
}

long dialogue_find_speaker_joint(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long subject_unit_index, long cause_object_index, long reply_record_index, bool leader, long *sound_definition_index, short *chosen_vocalization_index, real *vocalization_factor, real *player_factor);

long dialogue_find_speaker_clump(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long subject_unit_index, long cause_object_index, long reply_record_index, long *sound_definition_index, short *chosen_vocalization_index, real *vocalization_factor, real *player_factor);

bool reply_filter_close(long original_unit_index, ai_information_packet *communication, long reply_actor_index);

long dialogue_get_team_vocalization_delay(ai_dialogue_definitions *dialogue_globals, struct team_dialogue_state *team_dialogue_state, short vocalization_index);

short dialogue_team_get(short team_index)
{
	short result = _dialogue_team_player_enemy;
	if (team_index == _campaign_team_player || game_team_is_ally(team_index, _campaign_team_player))
	{
		result = _dialogue_team_player_friend;
	}
	else
	{
		result = _dialogue_team_player_enemy;
	}
	return result;
}

team_dialogue_state *team_dialogue_state_get(short team_index)
{
	return &g_team_dialogue_state[dialogue_team_get(team_index)];
}

short dialogue_choose_option(dialogue_option *options, short num_options);

s_dialogue_trigger_record *dialogue_record_new(void)
{
	s_dialogue_trigger_record *result = NULL;
	for (short c = 0; c < k_max_dialogue_records; c++)
	{
		s_dialogue_trigger_record *record = &g_dialogue_record[c];
		if (record->dialogue_type == NONE)
		{
			result = record;
			break;
		}
	}
	return result;
}

void ai_dialogue_debug_triggers(void);

void vocalization_get_name(short vocalization_index, char *buffer, long buffer_length);

char const *vocalization_get_line(short vocalization_index);

char const *dialogue_priority_get_name(short priority);

short dialogue_priority_get_by_name(char const *speech_priority_name);

void ai_dialogue_render_player_weights(void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.unit_index != NONE)
		{
			real_argb_color const *color;
			if (dialogue_team_get(actor->meta.team_index) == _dialogue_team_player_enemy)
			{
				color = global_real_argb_red;
			}
			else
			{
				color = global_real_argb_green;
			}
			real weight = dialogue_player_weighting(actor->meta.unit_index);
			char buffer[50];
			csnzprintf(buffer, sizeof(buffer), "%.2f", weight);
			render_debug_string_at_point(&actor->input.position.head_position, buffer, color);
		}
	}
}

void ai_dialogue_log_reset(void)
{
	for (short i = 0; i < k_max_vocalizations; i++)
	{
		g_vocalization_log[i] = 0;
	}

	for (short team_index = 0; team_index < k_dialogue_team_count; team_index++)
	{
		for (short vocalization_index = 0; vocalization_index < k_max_vocalizations; vocalization_index++)
		{
			g_vocalization_log_by_team[team_index][vocalization_index] = 0;
		}
	}
}

void ai_dialogue_log_dump(char const *filename);

short dialogue_choose_option(dialogue_option *options, short num_options)
{
	short result = NONE;

	if (num_options == 1)
	{
		result = 0;
	}
	else
	{
		real best_weight = 0.0f;
		real weight_total = 0.0f;

		for (short option_index = 0; option_index < num_options; option_index++)
		{
			if (options[option_index].weight > best_weight)
			{
				best_weight = options[option_index].weight;
			}
		}

		for (short option_index = 0; option_index < num_options; option_index++)
		{
			if (options[option_index].weight >= 0.8f * best_weight)
			{
				weight_total += options[option_index].weight;
			}
			else
			{
				options[option_index].weight = 0.0f;
			}
		}

		real random_selection = _real_random_range(get_random_seed_address(), "choose-random-vocalization", THIS_FILE, 3572, 0.0f, weight_total);
		weight_total = 0.0f;

		for (short option_index = 0; option_index < num_options; option_index++)
		{
			if (options[option_index].weight > 0.0f)
			{
				weight_total += options[option_index].weight;
				if (random_selection <= weight_total)
				{
					result = option_index;
					break;
				}
			}
		}
	}

	return result;
}

void ai_dialogue_handle_ai_reset(void)
{
	c_data_iterator<s_vocalization_record> iterator;
	iterator.begin(vocalization_record_data);
	while (iterator.next())
	{
		s_vocalization_record *record = iterator.get_datum();
		if (record->speaker_unit_index != NONE)
		{
			unit_datum *unit = (unit_datum *)object_get_and_verify_type(record->speaker_unit_index, _object_mask_unit);
			s_unit_speech *speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(record->speaker_unit_index, unit, &unit->unit.speech_storage);
			if (speech->current.vocalization_record_index == iterator.get_index())
			{
				speech->current.vocalization_record_index = NONE;
			}
		}
	}
}

long dialogue_find_speaker(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long subject_unit_index, long cause_object_index, long reply_record_index, long ai_index, bool friendly, bool leader, bool peer, long *sound_definition_index, short *chosen_vocalization_index, real *vocalization_factor, real *player_factor)
{
	long result = NONE;

	if (subject_unit_index == NONE)
	{
		if (ai_index != NONE)
		{
			if (friendly)
			{
				result = dialogue_find_speaker_ai_index(dialogue_globals, pattern, ai_index, reply_record_index, sound_definition_index, chosen_vocalization_index, vocalization_factor, player_factor);
			}
			else
			{
				result = dialogue_find_speaker_enemy_ai_index(dialogue_globals, pattern, ai_index, reply_record_index, sound_definition_index, chosen_vocalization_index, vocalization_factor, player_factor);
			}
		}
	}
	else
	{
		long best_unit_index = NONE;
		real best_weighting = 0.0f;
		real best_vocalization_factor = 0.0f;
		real best_player_factor = 0.0f;
		short best_vocalization = NONE;
		long best_sound_definition_index = NONE;
		unit_datum *subject_unit = (unit_datum *)object_get_and_verify_type(subject_unit_index, _object_mask_unit);
		actor_datum *subject_actor = NULL;
		if (subject_unit->unit.actor_index != NONE)
		{
			subject_actor = DATUM_GET(actor_data, subject_unit->unit.actor_index, actor_datum);
		}

		match_assert(THIS_FILE, 3078, sound_definition_index);
		match_assert(THIS_FILE, 3079, chosen_vocalization_index);
		match_assert(THIS_FILE, 3080, vocalization_factor);
		match_assert(THIS_FILE, 3081, player_factor);

		real_point3d origin;
		object_get_origin(subject_unit_index, &origin);
		actor_nearby_actors_iterator iterator;
		actor_nearby_actors_iterator_new(&iterator, &origin, k_max_dialogue_respond_distance, subject_unit->unit.team_index, !friendly);

		actor_datum *other_actor;
		while ((other_actor = actor_nearby_actors_iterator_next(&iterator)) != NULL)
		{
			real temp_vocalization_factor;
			short temp_chosen_vocalization;
			long temp_sound_definition_index;

			if (other_actor->meta.unit_index == subject_unit_index || other_actor->meta.unit_index == cause_object_index)
			{
				/* neither participant can reply */
			}
			else if (other_actor->meta.unit_index != NONE)
			{
				bool allowed = true;
				if (!subject_actor)
				{
					allowed = true;
				}
				else if (leader)
				{
					allowed = actor_is_leader(subject_unit->unit.actor_index, iterator.actor_index);
				}
				else if (peer)
				{
					allowed = subject_actor->meta.type == other_actor->meta.type;
				}

				if (allowed)
				{
					temp_chosen_vocalization = dialogue_unit_can_vocalize(dialogue_globals, pattern, other_actor->meta.unit_index, subject_unit_index, cause_object_index, reply_record_index, &temp_sound_definition_index, &temp_vocalization_factor);
					if (temp_chosen_vocalization != NONE && temp_vocalization_factor > 0.0f)
					{
						real temp_player_factor = dialogue_player_weighting(other_actor->meta.unit_index);
						real temp_weighting = temp_player_factor * temp_vocalization_factor;
						real dist_sq = distance_squared3d(&other_actor->input.position.body_position, &origin);
						dist_sq = PIN(dist_sq, 0.0f, k_max_dialogue_respond_distance * k_max_dialogue_respond_distance);
						temp_weighting *= ((1.0f - (dist_sq / (k_max_dialogue_respond_distance * k_max_dialogue_respond_distance))) * 0.5f + 1.0f);
						if (temp_weighting > best_weighting)
						{
							best_weighting = temp_weighting;
							best_vocalization_factor = temp_vocalization_factor;
							best_player_factor = temp_player_factor;
							best_unit_index = other_actor->meta.unit_index;
							best_vocalization = temp_chosen_vocalization;
							best_sound_definition_index = temp_sound_definition_index;
						}
					}
				}
			}
		}

		*sound_definition_index = best_sound_definition_index;
		*chosen_vocalization_index = best_vocalization;
		*vocalization_factor = best_vocalization_factor;
		*player_factor = best_player_factor;
		result = best_unit_index;
	}

	return result;
}

void ai_dialogue_event_evaluate_pattern(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long subject_unit_index, long cause_object_index, long reply_record_index, long ai_index, short hostility, short subject_actor_type, short cause_actor_type, short damage_type, dialogue_option *options, short max_num_options, short *num_options);
void ai_dialogue_event_internal(ai_dialogue_definitions *dialogue_globals, short dialogue_type, long subject_unit_index, long cause_object_index, long reply_record_index, long ai_index, short damage_type, dialogue_option *options, short max_num_options, short *num_options);
bool dialogue_speak(ai_dialogue_definitions *dialogue_globals, long vocalization_start_time, short dialogue_type, dialogue_option *option, ai_information_data *info, long reply_record_index, long *record_index_out);


ai_dialogue_definitions *ai_dialogue_globals_get(void)
{
	ai_dialogue_definitions *result = NULL;
	s_game_globals *game_globals = scenario_get_game_globals();
	if (game_globals && game_globals->ai_globals.count > 0)
	{
		s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
		if (sglobals->global_dialogue.index != NONE)
		{
			result = (ai_dialogue_definitions *)tag_get(AI_DIALOGUE_DEFINITION_TAG, sglobals->global_dialogue.index);
		}
	}

	return result;
}

short ai_dialogue_get_involuntary_vocalization_index(short type)
{
	short result = NONE;
	ai_dialogue_definitions *dialogue_globals = ai_dialogue_globals_get();
	if (dialogue_globals && type >= 0 && type < dialogue_globals->involuntary_data.count)
	{
		struct involuntary_data *involuntary_data = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->involuntary_data, type, struct involuntary_data);
		result = involuntary_data->vocalization_index;
	}

	return result;
}

bool vehicle_is_turret(long vehicle_index)
{
	bool result = false;
	object_datum *vehicle = (object_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);
	vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
	if (match_assert_return(THIS_FILE, 745, vehicle_definition)->vehicle.type == _vehicle_type_turret)
	{
		result = true;
	}

	return result;
}

bool pattern_match_object_type(short type, long object_index, real *pattern_specificity)
{
	bool match = true;

	if (object_index != NONE)
	{
		object_datum *object = (object_datum *)object_get_and_verify_type(object_index, _object_mask_all);
		unit_datum *unit = NULL;
		actor_datum *actor = NULL;

		if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
		{
			unit = (unit_datum *)object;
			if (unit->unit.actor_index != NONE)
			{
				actor = DATUM_GET(actor_data, unit->unit.actor_index, actor_datum);
			}
		}

		match = false;

		switch (type)
		{
		case _pattern_cause_type_none:
			if (pattern_specificity)
			{
				*pattern_specificity *= 0.8f;
			}
			match = true;
			break;
		case _pattern_cause_type_player:
			if (unit)
			{
				match = unit->unit.player_index != NONE;
			}
			break;
		case _pattern_cause_type_actor:
			match = actor != NULL;
			break;
		case _pattern_cause_type_biped:
			match = object->object.object_identifier.get_type() == _object_type_biped && !object->object.damage_flags.test(_object_dead_bit);
			break;
		case _pattern_cause_type_body:
			match = object->object.object_identifier.get_type() == _object_type_biped && object->object.damage_flags.test(_object_dead_bit);
			break;
		case _pattern_cause_type_vehicle:
			match = object->object.object_identifier.get_type() == _object_type_vehicle && !vehicle_is_turret(object_index);
			break;
		case _pattern_cause_type_projectile:
			match = object->object.object_identifier.get_type() == _object_type_projectile;
			break;
		case _pattern_cause_type_player_or_actor:
			if (unit)
			{
				match = unit->unit.player_index != NONE || unit->unit.actor_index != NONE;
			}
			break;
		case _pattern_cause_type_turret:
			if (unit && unit->object.object_identifier.get_type() == _object_type_vehicle)
			{
				long vehicle_index = ai_get_root_vehicle(object_index);
				match = vehicle_is_turret(vehicle_index);
			}
			break;
		case _pattern_cause_type_unit_in_vehicle:
			if (unit)
			{
				match = unit->unit.parent_seat_index != NONE;
			}
			break;
		case _pattern_cause_type_unit_in_turret:
			if (unit && unit->unit.parent_seat_index != NONE && object_get_type(unit->object.parent_object_index) == _object_type_vehicle)
			{
				long vehicle_index = ai_get_root_vehicle(unit->object.parent_object_index);
				match = vehicle_is_turret(vehicle_index);
			}
			break;
		case _pattern_cause_type_driver:
			if (unit && unit->unit.parent_seat_index != NONE && object_get_type(unit->object.parent_object_index) == _object_type_vehicle)
			{
				unit_datum *vehicle = (unit_datum *)object_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);
				match = vehicle->unit.motion_control_unit_index == object_index;
			}
			break;
		case _pattern_cause_type_gunner:
			if (unit && unit->unit.parent_seat_index != NONE && object_get_type(unit->object.parent_object_index) == _object_type_vehicle)
			{
				unit_datum *vehicle = (unit_datum *)object_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);
				match = vehicle->unit.weapon_control_unit_index == object_index;
			}
			break;
		case _pattern_cause_type_passenger:
			if (unit && unit->unit.parent_seat_index != NONE && object_get_type(unit->object.parent_object_index) == _object_type_vehicle)
			{
				unit_datum *vehicle = (unit_datum *)object_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);
				match = vehicle->unit.motion_control_unit_index != object_index && vehicle->unit.weapon_control_unit_index != object_index;
			}
			break;
		case _pattern_cause_type_postcombat:
			if (actor && actor->meta.clump_index != NONE)
			{
				match = (DATUM_GET(clump_data, actor->meta.clump_index, clump_datum))->behavior_state == _clump_state_postcombat;
			}
			break;
		case _pattern_cause_type_postcombat_won:
			if (actor && actor->meta.clump_index != NONE)
			{
				match = (DATUM_GET(clump_data, actor->meta.clump_index, clump_datum))->behavior_state == _clump_state_postcombat && clump_calculate_postombat_result(actor->meta.clump_index) == _clump_postcombat_won;
			}
			break;
		case _pattern_cause_type_postcombat_lost:
			if (actor && actor->meta.clump_index != NONE)
			{
				match = (DATUM_GET(clump_data, actor->meta.clump_index, clump_datum))->behavior_state == _clump_state_postcombat && clump_calculate_postombat_result(actor->meta.clump_index) == _clump_postcombat_lost;
			}
			break;
		case _pattern_cause_type_player_masterchief:
			if (unit && unit->unit.player_index != NONE)
			{
				player_datum *player = DATUM_GET(player_data, unit->unit.player_index, player_datum);
				match = player->configuration.appearance.player_character_type == _player_character_type_masterchief;
			}
			break;
		case _pattern_cause_type_player_dervish:
			if (unit && unit->unit.player_index != NONE)
			{
				player_datum *player = DATUM_GET(player_data, unit->unit.player_index, player_datum);
				match = player->configuration.appearance.player_character_type == _player_character_type_dervish;
			}
			break;
		case _pattern_cause_type_heretic:
			if (actor)
			{
				match = actor->meta.team_index == _campaign_team_heretic;
			}
			break;
		case _pattern_cause_type_majorly_scary:
			if (actor)
			{
				match = actor_is_majorly_scary(unit->unit.actor_index);
			}
			break;
		case _pattern_cause_type_last_man_in_vehicle:
			if (unit && unit->unit.parent_seat_index != NONE && object_get_type(unit->object.parent_object_index) == _object_type_vehicle)
			{
				unit_datum *parent_vehicle = (unit_datum *)object_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);
				if (parent_vehicle->unit.weapon_control_unit_index == object_index || parent_vehicle->unit.motion_control_unit_index == object_index)
				{
					match = true;
					long vehicle_index = vehicle_get_ultimate_parent(unit->object.parent_object_index);
					short num_seats;
					unit_seat_source seat_array[k_max_unit_seats];
					num_seats = unit_get_all_seats(vehicle_index, seat_array, k_max_unit_seats);
					for (short seat_index = 0; seat_index < num_seats; seat_index++)
					{
						long occupant_index = unit_seat_get_occupant(seat_array[seat_index].unit_index, seat_array[seat_index].seat_index);
						if (occupant_index != NONE && occupant_index != object_index)
						{
							unit_datum *vehicle_unit = (unit_datum *)object_get_and_verify_type(seat_array[seat_index].unit_index, _object_mask_unit);
							if (vehicle_unit->unit.weapon_control_unit_index == occupant_index || vehicle_unit->unit.motion_control_unit_index == occupant_index)
							{
								match = false;
								break;
							}
						}
					}
				}
			}
			break;
		case _pattern_cause_type_male:
			if (unit)
			{
				long dialogue_index = unit_get_dialogue(object_index);
				if (dialogue_index != NONE)
				{
					s_dialogue_definition *dialogue_definition = dialogue_definition_get(dialogue_index);
					match = !TEST_BIT(dialogue_definition->flags, _dialogue_flags_female_bit);
				}
			}
			break;
		case _pattern_cause_type_female:
			if (unit)
			{
				long dialogue_index = unit_get_dialogue(object_index);
				if (dialogue_index != NONE)
				{
					s_dialogue_definition *dialogue_definition = dialogue_definition_get(dialogue_index);
					match = TEST_BIT(match_assert_return(THIS_FILE, 971, dialogue_definition)->flags, _dialogue_flags_female_bit);
				}
			}
			break;
		case _pattern_cause_type_grenade:
			if (object->object.object_identifier.get_type() == _object_type_projectile)
			{
				struct projectile_definition *projectile_definition = (struct projectile_definition *)tag_get(PROJECTILE_DEFINITION_TAG, object->definition_index);
				if (match_assert_return(THIS_FILE, 980, projectile_definition)->projectile.damage_reporting_type == _damage_reporting_type_frag_grenade || projectile_definition->projectile.damage_reporting_type == _damage_reporting_type_plasma_grenade)
				{
					match = true;
				}
			}
			break;
		}
	}
	else if (type != _pattern_cause_type_none)
	{
		match = false;
	}

	return match;
}

bool pattern_match_ai_type_name(long object_index, string_id type_name, real *pattern_specificity)
{
	bool match = false;

	if (object_index != NONE)
	{
		object_datum *object = (object_datum *)object_get_and_verify_type(object_index, _object_mask_all);
		struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

		if (match_assert_return(THIS_FILE, 1009, object_definition)->object.ai_properties.count > 0)
		{
			object_ai_properties *properties = TAG_BLOCK_GET_ELEMENT(&object_definition->object.ai_properties, 0, object_ai_properties);
			if (properties->type_name == type_name)
			{
				match = true;
			}
		}

		if (!match && TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
		{
			unit_datum *unit = (unit_datum *)object;
			if (unit->unit.parent_seat_index != NONE && object_get_type(unit->object.parent_object_index) == _object_type_vehicle)
			{
				long root_vehicle_index = ai_get_root_vehicle(unit->object.parent_object_index);
				if (root_vehicle_index != NONE)
				{
					object_datum *vehicle = (object_datum *)object_get_and_verify_type(root_vehicle_index, _object_mask_vehicle);
					struct vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
					if (vehicle_definition->object.ai_properties.count > 0)
					{
						object_ai_properties *properties = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->object.ai_properties, 0, object_ai_properties);
						if (properties->type_name == type_name)
						{
							match = true;
						}
					}
				}
			}

			if (!match)
			{
				long weapon_index = unit_inventory_get_weapon(object_index, ((unit_datum *)object_get_and_verify_type(object_index, _object_mask_unit))->unit.current_weapon_set.weapon_indices[0]);
				if (weapon_index != NONE)
				{
					object_datum *weapon = (object_datum *)object_get_and_verify_type(weapon_index, _object_mask_weapon);
					struct object_definition *weapon_definition = (struct object_definition *)tag_get(WEAPON_DEFINITION_TAG, weapon->definition_index);
					if (weapon_definition->object.ai_properties.count > 0)
					{
						object_ai_properties *properties = TAG_BLOCK_GET_ELEMENT(&weapon_definition->object.ai_properties, 0, object_ai_properties);
						if (properties->type_name == type_name)
						{
							match = true;
						}
					}
				}
			}
		}

		if (match && pattern_specificity)
		{
			*pattern_specificity *= 2.0f;
		}
	}

	return match;
}

bool dialogue_reply_event(long speaker_unit_index, long listener_object_index, long original_record_index, dialogue_option *option_out, long *reply_record_index_out)
{
	bool result = false;
	short num_options = 0;
	short best_option_index = NONE;
	dialogue_option options[k_maximum_dialogue_options];
	ai_dialogue_definitions *dialogue_globals = ai_dialogue_globals_get();
	s_vocalization_record *record = DATUM_GET(vocalization_record_data, original_record_index, s_vocalization_record);
	long vocalization_index = record->vocalization_index;
	object_datum *listener_object = (object_datum *)object_try_and_get_and_verify_type(listener_object_index, _object_mask_all);

	while (vocalization_index != NONE)
	{
		vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1666, dialogue_globals)->vocalizations, vocalization_index, struct vocalization);
		if (vocalization->responses.count > 0)
		{
			for (short response_index = 0; response_index < vocalization->responses.count && num_options < k_maximum_dialogue_options; response_index++)
			{
				response *response = TAG_BLOCK_GET_ELEMENT(&vocalization->responses, response_index, struct response);
				if (response->vocalization_index != NONE)
				{
					vocalization_pattern pattern;
					pattern.dialogue_type = NONE;
					pattern.vocalization_name = response->vocalization_name;
					pattern.vocalization_index = response->vocalization_index;
					pattern.flags = 0;
					pattern.hostility = _dialogue_hostility_none;
					pattern.damage_type = NONE;
					pattern.danger_level = NONE;
					pattern.subject_actor_type = 0;
					pattern.cause_actor_type = 0;
					pattern.cause_type = _pattern_cause_type_none;
					pattern.condition_flags = NONE;
					pattern.subject_type = _pattern_cause_type_none;
					pattern.subject_ai_type_name = _string_id_empty_string;
					pattern.cause_ai_type_name = _string_id_empty_string;
					pattern.spatial_relation = _pattern_spatial_none;
					pattern.attitude = 0;

					switch (response->response_type)
					{
					case _response_type_friend:
						pattern.speaker_type = _speaker_type_friend;
						break;
					case _response_type_enemy:
						pattern.speaker_type = _speaker_type_enemy;
						break;
					case _response_type_listener:
						pattern.speaker_type = _speaker_type_cause;
						break;
					case _response_type_joint:
						pattern.speaker_type = _speaker_type_joint;
						break;
					case _response_type_peer:
						pattern.speaker_type = _speaker_type_peer;
						break;
					}

					pattern.listener_type = _speaker_type_subject;
					ai_dialogue_event_evaluate_pattern(dialogue_globals, &pattern, speaker_unit_index, listener_object ? listener_object_index : NONE, original_record_index, NONE, 0, NONE, NONE, NONE, options, k_maximum_dialogue_options, &num_options);
				}
				else if (TEST_BIT(response->flags, _response_trigger_bit) && response->dialogue_index != NONE && listener_object && TEST_BIT(_object_mask_unit, listener_object->object.object_identifier.get_type()))
				{
					ai_dialogue_event_internal(dialogue_globals, response->dialogue_index, listener_object_index, speaker_unit_index, original_record_index, NONE, NONE, options, k_maximum_dialogue_options, &num_options);
				}
			}
		}

		if (num_options > 0)
		{
			break;
		}

		vocalization_index = vocalization->parent_index;
	}

	best_option_index = dialogue_choose_option(options, num_options);
	if (best_option_index != NONE)
	{
		long start_time = record->start_time + record->duration + game_seconds_to_ticks_round(k_response_delay);
		long reply_record_index;
		if (dialogue_speak(dialogue_globals, start_time, NONE, &options[best_option_index], NULL, original_record_index, &reply_record_index))
		{
			match_assert(THIS_FILE, 1794, reply_record_index != NONE);
			if (option_out)
			{
				*option_out = options[best_option_index];
			}
			if (reply_record_index_out)
			{
				*reply_record_index_out = reply_record_index;
			}
			result = true;
		}
	}

	return result;
}

void vocalization_get_name(short vocalization_index, char *buffer, long buffer_length)
{
	bool found = false;
	ai_dialogue_definitions *dialogue_globals = ai_dialogue_globals_get();
	if (dialogue_globals && vocalization_index != NONE)
	{
		vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->vocalizations, vocalization_index, struct vocalization);
		if (match_assert_return(THIS_FILE, 3721, vocalization)->vocalization_name != _string_id_invalid)
		{
			string_id_get_string(vocalization->vocalization_name, buffer);
			found = true;
		}
	}
	if (!found)
	{
		csstrnzcpy(buffer, "INVALID", buffer_length);
	}
}

char const *vocalization_get_line(short vocalization_index)
{
	ai_dialogue_definitions *dialogue_globals = ai_dialogue_globals_get();
	if (dialogue_globals && vocalization_index != NONE)
	{
		struct vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->vocalizations, vocalization_index, struct vocalization);
		return string_id_get_string_const(match_assert_return(THIS_FILE, 3745, vocalization)->sample_line);
	}
	return "NULL";
}




void ai_dialogue_log_dump(char const *filename)
{
	ai_dialogue_definitions *dialogue_globals = ai_dialogue_globals_get();
	if (dialogue_globals)
	{
		bool valid = false;
		unsigned long file_error_code;
		s_file_reference log_file;
		file_reference_create_from_path(&log_file, filename, false);
		if (file_exists(&log_file))
		{
			valid = file_open(&log_file, FLAG(_permission_read_bit) | FLAG(_permission_write_bit), &file_error_code);
		}
		else
		{
			valid = file_create(&log_file);
		}

		if (valid)
		{
			for (short vocalization_index = 0; vocalization_index < dialogue_globals->vocalizations.count; vocalization_index++)
			{
				vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->vocalizations, vocalization_index, struct vocalization);
				char vocalization_name[128];
				string_id_get_string(vocalization->vocalization_name, vocalization_name);
				file_printf(&log_file, "%s, %i\n", vocalization_name, g_vocalization_log[vocalization_index]);
			}

			for (short team_index = 0; team_index < k_dialogue_team_count; team_index++)
			{
				file_printf(&log_file, "\n");
				file_printf(&log_file, "\n");
				file_printf(&log_file, "TEAM %i\n", team_index);
				file_printf(&log_file, "\n");

				for (short vocalization_index = 0; vocalization_index < dialogue_globals->vocalizations.count; vocalization_index++)
				{
					vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->vocalizations, vocalization_index, struct vocalization);
					char vocalization_name[128];
					string_id_get_string(vocalization->vocalization_name, vocalization_name);
					file_printf(&log_file, "%s, %i\n", vocalization_name, g_vocalization_log_by_team[team_index][vocalization_index]);
				}
			}

			file_close(&log_file);
		}
	}
}

static long dialogue_find_speaker_enemy_ai_index(ai_dialogue_definitions *dialogue_globals, vocalization_pattern *pattern, long ai_index, long reply_record_index, long *sound_definition_index, short *chosen_vocalization_index, real *vocalization_factor, real *player_factor)
{
	ai_index_actor_iterator ai_iterator;
	long result = NONE;
	real best_weighting = 0.0f;
	long best_sound_definition_index = NONE;
	long best_vocalization = NONE;
	long best_unit_index = NONE;
	real best_vocalization_factor = 0.0f;
	real best_player_factor = 0.0f;

	ai_index_actor_iterator_new(ai_index, &ai_iterator);
	actor_datum *sample_actor = ai_index_actor_iterator_next(&ai_iterator);
	if (sample_actor)
	{
		actor_iterator iterator;
		actor_iterator_new(&iterator, true);
		short team_index = sample_actor->meta.team_index;
		actor_datum *actor;
		while ((actor = actor_iterator_next(&iterator)) != NULL)
		{
			if (team_index != actor->meta.team_index && game_team_is_enemy(team_index, actor->meta.team_index))
			{
				short temp_chosen_vocalization = NONE;
				long temp_sound_definition_index = NONE;
				real temp_vocalization_factor = 0.0f;
				if (actor->meta.unit_index != NONE)
				{
					temp_chosen_vocalization = dialogue_unit_can_vocalize(dialogue_globals, pattern, actor->meta.unit_index, NONE, NONE, reply_record_index, &temp_sound_definition_index, &temp_vocalization_factor);
					if (temp_chosen_vocalization != NONE && temp_vocalization_factor > 0.0f)
					{
						real temp_player_factor = dialogue_player_weighting(actor->meta.unit_index);
						real temp_weighting = temp_player_factor * temp_vocalization_factor;
						if (temp_weighting > best_weighting)
						{
							best_weighting = temp_weighting;
							best_vocalization_factor = temp_vocalization_factor;
							best_player_factor = temp_player_factor;
							best_unit_index = actor->meta.unit_index;
							best_vocalization = temp_chosen_vocalization;
							best_sound_definition_index = temp_sound_definition_index;
						}
					}
				}
			}
		}
	}

	*sound_definition_index = best_sound_definition_index;
	*chosen_vocalization_index = (short)best_vocalization;
	*vocalization_factor = best_vocalization_factor;
	*player_factor = best_player_factor;
	result = best_unit_index;
	return result;
}
