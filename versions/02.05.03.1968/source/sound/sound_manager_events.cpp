/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_manager_events.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\sound\\sound_manager_events.cpp"

/* ---------- public code */

void sound_manager_event_fire(long sound_definition_index, sound_permutation const *permutation, long event_type, long event_reason)
{
	match_warn(THIS_FILE, 10, IN_RANGE(event_type, 0, k_number_of_sound_events-1));
}
