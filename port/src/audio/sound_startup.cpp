/* ---------- headers */

#include "cseries/cseries.h"
#include "audio/sound_startup.h"
#include "cache/sound_cache.h"
#include "cseries/debug_memory.h"
#include "cseries/runtime_state.h"
#include "math/random_math.h"
#include "shell/shell.h"
#include "sound/looping_sound_manager.h"
#include "sound/sound_effect_manager.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_voice_manager.h"

/* ---------- code */

#include "sound_startup.inc"

static_assert(sizeof(s_sound_manager_globals) == 0x20C);
static_assert(__builtin_offsetof(s_sound_manager_globals, fully_initialized) == 0x78);
static_assert(__builtin_offsetof(s_sound_manager_globals, active_reverbs) +
	__builtin_offsetof(s_sound_manager_reverb, sound_environment_index) == 0x1B0);
static_assert(__builtin_offsetof(s_sound_manager_globals, channel_count) == 0x208);
static_assert(sizeof(sound_datum) == 0xBC && sizeof(sound_channel_datum) == 0x24);
static_assert(sizeof(c_sound_playback_controller) == 0x1C);
static_assert(sizeof(s_dsound_effect_high_level_definition) == 0x34);
static_assert(__builtin_offsetof(s_dsound_effect_high_level_definition, parameters) == 4);

void sound_dispose_after_fault(void)
{
	if (g_sound_manager_reference_count || g_sound_data)
	{
		/* The shell is releasing all owners. A platform fault can leave
		   the sound arrays live before the first reference is counted. */
		g_sound_manager_reference_count = 1;
		sound_dispose();
	}
	else if (g_sound_manager_globals)
	{
		/* Cache allocation can fail before sound_initialize adds its reference. */
		sound_cache_delete();
		g_sound_manager_globals = NULL;
	}
}
