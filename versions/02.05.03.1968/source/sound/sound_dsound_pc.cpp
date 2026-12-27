/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/platform_sound.h"

/* ---------- public code */

bool platform_sound_initialize(sound_preferences const *preferences)
{
	return false;
}

void platform_sound_dispose(void)
{
}

void platform_sound_begin_scene(void)
{
}

void platform_sound_end_scene(void)
{
}

void platform_sound_flush(void)
{
}

void platform_sound_set_pause(bool paused)
{
}

void platform_sound_get_status(s_platform_sound_status *out_platform_status)
{
}

void platform_sound_synch_playback(long hardware_synch_id)
{
}

void platform_sound_set_global_doppler_factor(real doppler_factor)
{
}

void platform_sound_source_set_output(short source_index, s_platform_sound_source_properties const *source_properties)
{
}

void platform_sound_source_queue_sound(short source_index, sound_permutation const *sound)
{
}

bool platform_sound_source_verify_sounds(short source_index, sound_permutation const *sound, sound_permutation const *queued_sound)
{
	return true;
}

bool platform_sound_source_is_idle_async(short source_index)
{
	return false;
}

void platform_sound_source_stop(short source_index)
{
}

short platform_sound_source_get_state(short source_index)
{
	return NONE;
}

void platform_sound_source_initialize_properties(short source_index, s_platform_sound_source_properties const *source_properties)
{
}

void platform_sound_source_update_properties(short source_index, s_platform_sound_source_properties const *source_properties, bool gain_only)
{
}

void platform_sound_listener_set_properties(platform_sound_listener_properties const *properties)
{
}

bool platform_sound_voice_is_idle_async(short voice_index)
{
	return true;
}

void platform_sound_voice_set_location(short voice_index, bool spatialized, sound_location const *location, real obstruction, real occlusion, bool underwater)
{
}

void platform_sound_voice_set_properties(short voice_index, s_platform_sound_voice_properties const *voice_properties, bool initialize)
{
}

void platform_sound_voice_initialize_properties(short voice_index, s_platform_sound_voice_properties const *voice_properties)
{
}

void platform_sound_debug_render(void)
{
}
