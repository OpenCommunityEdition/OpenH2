#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/console.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_events.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_manager_events.cpp"

/* ---------- globals */

char const *k_stopped_sound_reasons[k_number_of_sound_stop_reasons] =
{
	"unknown",
	"scripting",
	"ended",
	"inaudible",
	"fade_out",
	"too_many_same_attached_to_object",
	"too_many_same_playing",
	"no_free_channel",
	"killed_by_loop",
	"preempted_less_important",
	"all",
	"dialogue_game_over",
	"dialogue_game_over_to_player",
	"preempted_speech",
	"not_cached",
	"promotion"
};

char const *k_started_sound_reasons[k_number_of_sound_start_reasons] =
{
	"nothing_special",
	"promoted",
	"delayed_for_cache",
	"new_loop"
};

bool g_debug_sound_events = false;

/* ---------- public code */

void sound_manager_event_fire(long sound_definition_index, s_sound_permutation const *permutation, short chunk_index, long event_type, long event_reason)
{
	match_warn(THIS_FILE, 45, IN_RANGE(event_type, 0, k_number_of_sound_events-1));

	if (g_debug_sound_events && event_type == _sound_event_stopped && event_reason != _sound_stopped_ended && event_reason != _sound_stopped_all)
	{
		char const *sound_name = sound_definition_get_debug_name(sound_definition_index);

		console_printf("SOUND: stop: %s '%s:%s'", k_stopped_sound_reasons[event_reason], sound_name, string_id_get_string_const(sound_permutation_get_name(permutation)));
	}
}
