#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_definitions.h"
#include "sound/sound_environment_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

enum { MAXIMUM_SOUND_ENVIRONMENT_PRIORITY = 25 };

void fix_sound_environment(sound_environment *environment)
{
	environment->room_intensity_db = _tmpl_PIN(environment->room_intensity_db, convert_real_to_decibels_direct(-100.0f), convert_real_to_decibels_direct(0.0f));
	environment->room_intensity_hf_db = _tmpl_PIN(environment->room_intensity_hf_db, convert_real_to_decibels_direct(-100.0f), convert_real_to_decibels_direct(0.0f));
	environment->room_rolloff_factor = PIN(environment->room_rolloff_factor, 0.0f, 10.0f);
	environment->decay_time = PIN(environment->decay_time, 0.1f, 20.0f);
	environment->decay_hf_ratio = PIN(environment->decay_hf_ratio, 0.1f, 2.0f);
	environment->reflections_intensity_db = _tmpl_PIN(environment->reflections_intensity_db, convert_real_to_decibels_direct(-100.0f), convert_real_to_decibels_direct(10.0f));
	environment->reflections_delay = PIN(environment->reflections_delay, 0.0f, 0.3f);
	environment->reverb_intensity_db = _tmpl_PIN(environment->reverb_intensity_db, convert_real_to_decibels_direct(-100.0f), convert_real_to_decibels_direct(20.0f));
	environment->reverb_delay = PIN(environment->reverb_delay, 0.0f, 0.1f);
	environment->diffusion = PIN(environment->diffusion, 0.0f, 1.0f);
	environment->density = PIN(environment->density, 0.0f, 1.0f);
	environment->hf_reference = PIN(environment->hf_reference, 20.0f, 20000.0f);
	environment->priority = PIN(environment->priority, NONE, MAXIMUM_SOUND_ENVIRONMENT_PRIORITY);
}
