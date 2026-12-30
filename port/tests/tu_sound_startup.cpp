/* ---------- headers */

#include "tu_runtime_state.h"
#include "cache/sound_cache.h"
#include "shell/shell.h"
#include "sound/looping_sound_manager.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_effect_manager.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_playback_controller.h"
#include "sound/sound_voice_manager.h"
#include "tu_memset.inc"
#include "tu_memcpy.inc"
#include "tu_strings.inc"
#include "tu_system.inc"
#include "tu_data.inc"
#undef THIS_FILE
#include "tu_sound_startup.inc"

/* ---------- globals */

bool g_catch_exceptions = true;
static bool platform_success;
static int step;
static s_sound_preferences const *preferences;
#ifdef DEBUG
static void const *tracked;
static bool platform_ready;
#endif

/* ---------- code */

struct profile_section;
void profile_enter_private(profile_section *) { abort(); }
void profile_exit_private(profile_section *) { abort(); }

#ifdef DEBUG
bool is_debugger_present(void) { return false; }
void display_assert(char const *, char const *, long, bool) { CHECK(false); }

void debug_track_nonheap_alloc(void const *base, unsigned int size, debug_memory_type type,
	char const *, long, char const *, char const *, char const *)
{
	CHECK(!tracked && base && size == k_runtime_state_size && type == _debug_memory_type_normal);
	tracked = base;
}

void debug_track_nonheap_free(void const *base, char const *, long)
{
	CHECK(tracked && base == tracked);
	tracked = NULL;
}

void system_debug_memory_internal(char const *, char const *, long line)
{
	CHECK(!platform_ready && step == 3 && platform_success && line == 325);
	platform_ready = true;
}
#endif

void memory_set_protection(void *, long, e_memory_protection) { abort(); }

void system_exit(int) { CHECK(false); }
void error(e_error_priority, char const *, ...) { CHECK(false); }

/* Keep cache storage, the clock and the device outside this test. */
void sound_cache_new(void)
{
	CHECK(++step == 1 && g_sound_manager_globals->active && !g_sound_data && !g_sound_channels);
}

unsigned long generate_random_seed(void)
{
	CHECK(++step == 2 && g_sound_playback_controller_data->valid && g_default_playback_controller);
	return 0x12345678;
}

static void check_array(s_data_array const *data, long offset, long count, long size)
{
	CHECK(data && data->valid && data->maximum_count == count && data->size == size);
	CHECK((byte const *)data == (byte const *)g_sound_manager_globals + offset);
}

bool platform_sound_initialize(s_sound_preferences const *value)
{
	CHECK(++step == 3 && value == preferences);
	CHECK(g_default_playback_controller->get_identifier() == NONE);
	check_array(g_sound_data, 524, 384, 188);
	check_array(g_sound_playback_controller_data, 77448, 64, 28);
	check_array(g_looping_sound_data, 79352, 128, 212);
	check_array(g_sound_effect_data, 106580, 16, 20);
	check_array(g_voice_data, 106980, 51, 108);
	return platform_success;
}

void sound_cache_delete(void) { CHECK(++step == 4 && g_sound_data->valid); }
void platform_sound_dispose(void) { CHECK(++step == 5 && g_voice_data->valid); }

static void check_startup(bool success)
{
	platform_success = success;
	step = 0;
#ifdef DEBUG
	platform_ready = false;
#endif
	runtime_state_shell_initialize();
	sound_initialize();
	s_data_array *sources = g_sound_data;
	s_data_array *voices = g_voice_data;
	sound_initialize();
	sound_dispose();
	CHECK(step == 3 && g_voice_data == voices && voices->valid);
	CHECK(g_sound_manager_reference_count == 1 && g_sound_data == sources && sources->valid);
	long size;
	byte const *base = (byte const *)runtime_state_get_buffer_address(&size);
	CHECK(size == 112572 && (byte const *)g_sound_manager_globals == base);
	CHECK((byte const *)sources == base + 524 && (byte const *)g_sound_channels == base + 72840);
	CHECK(g_sound_manager_globals->fully_initialized == success);
	CHECK(g_sound_manager_globals->voice_count == (success ? 51 : 0));
	CHECK(g_sound_manager_globals->channel_count == (success ? 73 : 0));
#ifdef DEBUG
	CHECK(platform_ready == success);
#endif
	for (short i = 0; i < g_sound_manager_globals->channel_count; i++)
	{
		sound_channel_datum const *channel = channel_get(i);
		CHECK(channel->type_index == (i < 36 ? _sound_channel_source_mono :
			i < 72 ? _sound_channel_source_stereo : _sound_channel_source_codec));
		CHECK(channel->sound_index == NONE && channel->managed_voice_index == NONE);
		CHECK(channel->hardware_source_index == NONE && channel->hardware_voice_index == NONE);
		CHECK(!channel->paused && !channel->playing_permutation && !channel->queued_permutation);
	}
	sound_dispose();
	CHECK(step == 5 && !g_sound_manager_reference_count && !sources->valid && !voices->valid);
	CHECK(!g_sound_playback_controller_data && !g_default_playback_controller);
	CHECK(!g_looping_sound_data && !g_sound_effect_data && !g_voice_data);
	CHECK(!g_sound_manager_globals && !g_sound_channels && !g_sound_data);
	runtime_state_shell_dispose();
	CHECK(!runtime_state_get_buffer_address(&size) && !size);
#ifdef DEBUG
	CHECK(!tracked);
#endif
}

int main(void)
{
	read_sound_preferences(&preferences);
	check_startup(false);
	check_startup(true);
	puts("Verified TU sound manager startup, platform failure and last release");
	return EXIT_SUCCESS;
}
