/* ---------- headers */

#include "tu_runtime_state.h"
#include "cache/physical_memory_map.h"
#include "cache/sound_cache.h"
#include "cseries/cseries_system_memory.h"
#include "main/console.h"
#include "shell/shell.h"
#include "sound/looping_sound_manager.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_effect_manager.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_playback_controller.h"
#include "sound/sound_voice_manager.h"
#include "xbox/system_pages.h"
#include <stdexcept>
#include "tu_memset.inc"
#include "tu_memcpy.inc"
#include "tu_strings.inc"
#include "tu_system.inc"
#include "tu_data.inc"
#include "tu_sound_startup.inc"

/* ---------- globals */

bool g_catch_exceptions = true;
static real_rgb_color const white = { 1.0f, 1.0f, 1.0f };
real_rgb_color const *global_real_rgb_white = &white;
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

void *debug_malloc(unsigned int size, long alignment, char const *, long, char const *, char const *, char const *)
{
	CHECK(!alignment);
	return system_malloc(size);
}

void debug_free(void *pointer, char const *, long) { system_free(pointer); }
char const *tag_get_name(long) { abort(); }
char const *sound_permutation_chunk_get_debug_name(s_sound_permutation_chunk *) { abort(); }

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

void system_exit(int) { CHECK(false); }
void error(e_error_priority, char const *, ...) { CHECK(false); }

void status_lines_initialize(s_status_line *lines, bool *flag, long count)
{
	CHECK(++step == 1 && g_sound_manager_globals->active && !g_sound_data && !g_sound_channels);
	CHECK(lines == sound_cache_lines && flag == &debug_sound_cache && count == 4);
	CHECK(xbox_sound_cache_globals.cache_sounds && xbox_sound_cache_globals.cache);
	CHECK(XQueryMemoryProtect(xbox_sound_cache_globals.base_address) == PAGE_READWRITE);
	console_status_lines_initialize(lines, flag, count);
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

void platform_sound_dispose(void)
{
	CHECK(++step == 4 && g_sound_data->valid && g_voice_data->valid);
	CHECK(!xbox_sound_cache_globals.base_address);
	CHECK(!physical_memory_get_next_journal_entry(_memory_stage_game_initialize, NULL));
}

static void check_startup(bool success)
{
	platform_success = success;
	/* Registration is the first step and survives a manager restart. */
	step = sound_cache_lines[0].in_use ? 1 : 0;
#ifdef DEBUG
	platform_ready = false;
#endif
	physical_memory_initialize();
	physical_memory_stage_push(_memory_stage_game_initialize);
	long remaining = physical_memory_get_remaining();
	long const cache_size = 192 * 16384;
	runtime_state_shell_initialize();
	sound_initialize();
	byte *sound_pages = (byte *)xbox_sound_cache_globals.base_address;
	CHECK(sound_pages && physical_memory_get_journal_entry(sound_pages));
	CHECK(physical_memory_get_remaining() == remaining - cache_size);
	CHECK(XQueryMemoryProtect(sound_pages) == PAGE_READONLY);
	CHECK(XQueryMemoryProtect(sound_pages + cache_size - 1) == PAGE_READONLY);
	s_data_array *sources = g_sound_data;
	s_data_array *voices = g_voice_data;
	sound_initialize();
	sound_dispose();
	CHECK(step == 3 && g_voice_data == voices && voices->valid);
	CHECK(xbox_sound_cache_globals.base_address == sound_pages && physical_memory_get_journal_entry(sound_pages));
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
	CHECK(step == 4 && !g_sound_manager_reference_count && !sources->valid && !voices->valid);
	CHECK(!g_sound_playback_controller_data && !g_default_playback_controller);
	CHECK(!g_looping_sound_data && !g_sound_effect_data && !g_voice_data);
	CHECK(!g_sound_manager_globals && !g_sound_channels && !g_sound_data);
	runtime_state_shell_dispose();
	physical_memory_stage_pop(_memory_stage_game_initialize);
	CHECK(physical_memory_get_remaining() == remaining);
	physical_memory_dispose();
	CHECK(!XQueryMemoryProtect(sound_pages));
	CHECK(!runtime_state_get_buffer_address(&size) && !size);
#ifdef DEBUG
	CHECK(!tracked);
#endif
}

int main(void)
{
	read_sound_preferences(&preferences);
	check_startup(false);
	static s_status_line following;
	console_status_lines_initialize(&following, NULL, 1);
	check_startup(true);
	CHECK(g_status_line_head == sound_cache_lines && !g_status_line_head->prev);
	for (long i = 0; i < k_sound_cache_line_count; i++)
	{
		s_status_line *line = &sound_cache_lines[i];
		CHECK(line->in_use == &debug_sound_cache);
		CHECK(line->next == (i + 1 == k_sound_cache_line_count ? &following : line + 1));
		CHECK(line->next->prev == line);
	}
	CHECK(g_status_line_tail == &following && !following.next);
	puts("Verified TU sound manager startup, platform failure and last release");
	return EXIT_SUCCESS;
}
