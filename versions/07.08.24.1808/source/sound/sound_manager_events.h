#ifndef __SOUND_MANAGER_EVENTS_H__
#define __SOUND_MANAGER_EVENTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_sound_event_stopped = 0,
	_sound_event_started,
	_sound_event_suppressed,
	_sound_event_delayed,
	k_number_of_sound_events
};

enum e_sound_event_stop_reason
{
	_sound_stopped_unknown = 0,
	_sound_stopped_scripting,
	_sound_stopped_ended,
	_sound_stopped_inaudible,
	_sound_stopped_fade_out,
	_sound_stopped_too_many_same_attached_to_object,
	_sound_stopped_too_many_same_playing,
	_sound_stopped_no_free_channel,
	_sound_stopped_killed_by_loop,
	_sound_stopped_preempted_less_important,
	_sound_stopped_all,
	_sound_stopped_dialogue_game_over,
	_sound_stopped_dialogue_game_over_to_player,
	_sound_stopped_preempted_speech,
	_sound_stopped_not_cached,
	_sound_stopped_promotion_suppressed,
	k_number_of_sound_stop_reasons
};

enum
{
	_sound_started_nothing_special = 0,
	_sound_started_promoted,
	_sound_started_delayed_for_cache,
	_sound_started_new_loop,
	k_number_of_sound_start_reasons
};

/* ---------- forward declarations */

#ifdef TAG_BUILD
struct s_sound_permutation;
#else
typedef struct s_cache_file_sound_permutation s_sound_permutation;
#endif

/* ---------- prototypes */

void sound_manager_event_fire(long sound_definition_index, s_sound_permutation const *permutation, short chunk_index, long event_type, long event_reason);

/* ---------- globals */

extern char const *k_stopped_sound_reasons[k_number_of_sound_stop_reasons];
extern char const *k_started_sound_reasons[k_number_of_sound_start_reasons];

#endif // __SOUND_MANAGER_EVENTS_H__
