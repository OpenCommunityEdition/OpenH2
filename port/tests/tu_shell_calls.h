#pragma once

/* ---------- headers */

#include "cseries/async_helpers.h"
#include "main/console.h"
#include "files/dvd.h"
#include "files/utility_drive.h"
#include "main/game_preferences.h"
#include "game/campaign.h"
#include "saved_games/saved_game_files.h"
#include "text/font_fallback.h"
#include "xbox/shell_storage.h"
#include "cache/cache_files.h"
#include "shell/shell.h"
#include "tu_storage_calls.h"

/* Opening preferences or the cache must not load a game variant. */
bool game_variant_get_by_name(wchar_t const *, s_game_variant *, long *) { abort(); }
s_game_variant *build_default_game_variant(s_game_variant *, e_game_variant_type) { abort(); }
bool game_engine_variant_is_valid(s_game_variant const *) { abort(); }

#include "tu_paths.inc"
#include "tu_cache.inc"
#define game_state_initialize host_game_state_initialize
#include "tu_state_startup.inc"
#undef game_state_initialize

#include <stdarg.h>

decltype(tag_files_open) host_tag_files_open;
decltype(tag_files_close) host_tag_files_close;
void check_map_slots(bool mounted);

/* ---------- constants */

enum
{
	k_fault_at_errors_initialize = 3,
	k_before_font_cache = 4,
	k_before_tag_files = 7,
	k_before_animation_cache = 8,
	k_before_game_state = 9,
	/* The TU allocation trace includes the table header, buckets and entries. */
	k_font_hash_table_size = 0x303C
};

/* ---------- globals */

static long next_call;
static long next_empty_slot;
static bool animation_status_registered;
static bool ready;
static long fault;
static s_event_handle finish;
static bool volatile worker_done;
static bool volatile text_done;
static long volatile text_bytes;
extern s_thread_handle async_thread;

/* ---------- code */

/* Observe missing services in the order required by TU shell_initialize and shell_dispose. */
static void called(char const *name)
{
	static char const *const calls[] =
	{
		"rasterizer_preinitialize", "cseries_initialize",
		"errors_initialize", "real_math_initialize", "async_initialize", "global_preferences_initialize",
		"font_initialize", "tag_files_open", "animation_cache_new", "game_state_initialize",
		"rasterizer_initialize", "rasterizer_is_initialized", "input_initialize", "sound_initialize",
		"main_loop", "game_state_dispose", "sound_dispose", "input_dispose", "rasterizer_dispose",
		"animation_cache_delete", "real_math_dispose", "tag_files_close", "errors_dispose",
		"font_dispose", "async_dispose", "cseries_dispose"
	};
	CHECK(next_call < NUMBEROF(calls) && !strcmp(name, calls[next_call]));
	next_call++;

	/* A held game state file provides the real failure after animation startup. */
	if (next_call == k_before_game_state && fault == next_call)
		return;

	/* Hold one request until the last normal service, rejection or fault. */
	if ((next_call == fault && fault != k_fault_at_errors_initialize) ||
		!strcmp(name, "errors_dispose") || (!ready && !strcmp(name, "rasterizer_is_initialized")))
	{
		CHECK(event_valid(finish) && !worker_done);
		event_set(finish);
	}
	if (next_call == fault)
		throw 1;
}

#define OBSERVE(name) void name(void) { called(#name); }
OBSERVE(rasterizer_initialize)
OBSERVE(input_dispose)
OBSERVE(rasterizer_dispose)
#undef OBSERVE

/* The read-only disc cannot create an animation log. */
bool file_open(s_file_reference *, unsigned long, unsigned long *) { abort(); }

/* Shell startup must not select a player profile. */
bool player_profile_get_by_name(wchar_t const *, s_player_profile *, long *) { abort(); }

/* Startup installs the eviction callback but never times a blocked eviction. */
real profile_time_to_msec(__int64, __int64) { abort(); }

static void check_animation_cache_disposed(void)
{
	s_xbox_animation_cache_globals &cache = xbox_animation_cache_globals;
	CHECK(!g_animation_cache_initialized && !g_animation_cache_opened);
	CHECK(!cache.animation_blocks && !cache.predicted_animation && !cache.cache);
}

#ifndef OPENH2_TEST_RESTART
/* Only the voice test borrows texture storage. Startup has no save in flight. */
void texture_cache_free(void *, char const *, long) { abort(); }
#endif

static void check_game_state_disposed(void)
{
	s_game_state_globals &state = game_state_globals;
	CHECK(!state.initialized && !state.base_address && !state.header && !g_gamestate_allocation);
	CHECK(!state.cpu_allocation_size && !state.gpu_allocation_size && !state.allocation_size_checksum);
#ifdef DEBUG
	CHECK(!state.game_state_backup_address);
#endif
	CHECK(!xbox_game_state_globals.buffer_allocated && !xbox_game_state_globals.file_open);
}

void sound_dispose(void)
{
	check_game_state_disposed();
	called("game_state_dispose");
	called("sound_dispose");
}

void game_state_initialize(void)
{
	s_xbox_animation_cache_globals &cache = xbox_animation_cache_globals;
	CHECK(animation_status_registered && g_animation_cache_initialized && !g_animation_cache_opened);
	CHECK(!cache.cache_base_address && !cache.animation_cache_size_bytes && !cache.animation_cache_page_count);
	CHECK(cache.animation_blocks && !cache.animation_blocks->valid);
	CHECK(cache.animation_blocks->maximum_count == k_maximum_animation_blocks);
	CHECK(cache.predicted_animation && !cache.predicted_animation->valid);
	CHECK(cache.predicted_animation->maximum_count == k_maximum_predicted_animations);
	s_lruv_cache *lruv = cache.cache;
	CHECK(lruv && !lruv->page_count && lruv->page_size_bits == k_animation_cache_page_size_bits);
	CHECK(lruv->blocks->valid && lruv->blocks->maximum_count == k_maximum_animation_blocks);
	CHECK(lruv->delete_block_proc == animation_cache_delete_block_proc);
	CHECK(lruv->locked_block_proc == animation_cache_locked_block_proc);
	called("animation_cache_new");
	check_game_state_disposed();
	HANDLE held = INVALID_HANDLE_VALUE;
	if (fault == k_before_game_state)
	{
		held = CreateFileA("N:\\SAVEGAME1.BIN", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL);
		CHECK(held != INVALID_HANDLE_VALUE);
	}
#ifndef DEBUG
	if (!strcmp(SDL_getenv("OPENH2_TEST_ENTRY"), "pressure"))
	{
		/* Freed pages remain reserved until the shell pops this stage. */
		long size = physical_memory_get_remaining() - k_game_state_file_size + k_physical_memory_page_size;
		void *pages = _physical_memory_malloc(_memory_stage_game_initialize, "test", size, 0, __FILE__, __LINE__);
		CHECK(pages);
		physical_memory_free(pages);
		CHECK(physical_memory_get_remaining() == k_game_state_file_size - k_physical_memory_page_size);
		fault = k_before_game_state;
	}
#endif
	try
	{
		host_game_state_initialize();
	}
	catch (...)
	{
		if (held != INVALID_HANDLE_VALUE)
			CHECK(CloseHandle(held));
		check_game_state_disposed();
		event_set(finish);
		throw;
	}
	CHECK(held == INVALID_HANDLE_VALUE && fault != k_before_game_state);
	s_game_state_globals &state = game_state_globals;
	CHECK(state.initialized && state.base_address == xbox_game_state_globals.buffer);
	CHECK(state.header && state.header == state.base_address && xbox_game_state_globals.file_open);
	static_assert(sizeof(game_state_header) == 0x1288 && sizeof(c_gamestate_allocation) == 4);
	CHECK(g_gamestate_allocation == (void *)(state.header + 1));
	CHECK(state.cpu_allocation_size == 0x128C && !state.gpu_allocation_size);
#ifdef DEBUG
	CHECK(state.game_state_backup_address);
#endif
	for (s_file_handle file : xbox_game_state_globals.files)
		CHECK(file_handle_is_valid(file) && GetFileSize(file.handle, NULL) == k_game_state_temporary_storage_file_size);
	/* game_initialize calls the initializer a second time before allocating game globals. */
	host_game_state_initialize();
	CHECK(state.cpu_allocation_size == 0x128C && state.allocation_size_checksum == 0x6520A449);
	called("game_state_initialize");
}

/* Keep the console's registrations for the lifetime of this test process. */
void status_lines_initialize(s_status_line *lines, bool *flag, long count)
{
	CHECK(!lines->in_use && flag && count > 0);
	if (flag == &animation_cache_debug_options.status)
	{
		CHECK(!animation_status_registered && count == 27);
		animation_status_registered = true;
	}
	lines->in_use = flag;
}

static e_async_completion check_runtime_buffer(s_async_task *task, void *data, long size)
{
	CHECK(!is_main_thread());
	/* Let blocking game state opens and closes pass this pending read. */
	if (!event_wait_timeout(finish, 0))
		return _async_completion_retry;
	CHECK(dvd_file_count());
	long used;
	void const *base = runtime_state_get_buffer_address(&used);
	CHECK(base && size == sizeof(base) && !csmemcmp(&base, data, size));
	return _async_completion_done;
}

/* Glyph fallback and media failure remain outside the successful load. */
s_font_header const *k_fallback_font_header = NULL;
void damaged_media_halt_and_display_error(void) { abort(); }
void font_cache_flush(void) { abort(); }
void font_cache_idle(void) { abort(); }

void errors_dispose(void)
{
	CHECK(font_cache_globals.pixel_base_address && !text_done);
	called("errors_dispose");
}

static void check_font_table(void)
{
	char const *mode = SDL_getenv("OPENH2_TEST_TU_FONTS");
	bool partial = !strcmp(mode, "partial");
	e_language language = partial ? _language_english : get_current_language();
	CHECK(global_preferences_get_last_font_language() == language);
	s_file_last_modification_date date;
	global_preferences_get_last_fonts_modification_date(&date);
	Uint64 creation = dvd_creation_date();
	CHECK(!memcmp(&date, &creation, sizeof(date)));

	for (long i = 0; i < k_public_font_id_count; i++)
	{
		e_font_id id = (e_font_id)i;
		e_font_index index = font_get_font_index(id);
		if (partial && i >= 3)
		{
			CHECK(index == _font_index_fallback);
			continue;
		}
		CHECK(index >= 0 && index < k_maximum_font_index_count);
		CHECK(file_handle_is_valid(font_index_get_file(index)));
		CHECK(font_get_header(id) && font_get_header(id)->version == k_font_version);
		CHECK(font_get_line_height(id) > 0);
		if (strcmp(mode, "retail"))
		{
			CHECK(index == (i & 1));
			CHECK(font_get_line_height(id) == (partial || language == _language_japanese ? 15 - index : 14 + index));
		}
	}
}

static void check_other_error(char const *message);

void error(e_error_priority priority, char const *format, ...)
{
	CHECK(priority == _error_log);
	char message[256];
	va_list args;
	va_start(args, format);
	int length = vsnprintf(message, sizeof(message), format, args);
	va_end(args);
	CHECK(length >= 0 && length < (int)sizeof(message));
	if (next_call == k_before_tag_files)
	{
		char expected[128];
		CHECK(next_empty_slot < k_utility_slot_count);
		SDL_snprintf(expected, sizeof(expected), "the cache file '%c:\\cache%03ld.map' does not have valid signatures",
			next_empty_slot < 2 ? 'z' : 'n', next_empty_slot);
		CHECK(!strcmp(expected, message));
		next_empty_slot++;
	}
	else
		check_other_error(message);
}

void tag_files_open(void)
{
	static bool saved = !strcmp(SDL_getenv("OPENH2_TEST_TU_FONTS"), "warm");
	CHECK(thread_valid(async_thread) && dvd_file_count() && !blocking_io && !blocking_section);
	called("async_initialize");
	long solo;
	global_preferences_get_last_campaign_difficulty(&solo);
	CHECK(solo == (saved ? _campaign_difficulty_level_hard : _campaign_difficulty_level_normal));
	called("global_preferences_initialize");
	check_font_table();
	called("font_initialize");
	/* TU reports the empty headers on warm startup. The populated fixture supplies slots 0 through 2. */
	next_empty_slot = !strcmp(SDL_getenv("OPENH2_TEST_MAP_SLOTS"), "111000") ? 3 : 0;
	host_tag_files_open();
	CHECK(next_empty_slot == (saved ? k_utility_slot_count : 0));
	CHECK(global_preferences_get_last_language() == get_current_language());
	CHECK(global_preferences_get_build_number() == BUILD_NUMBER);
	check_map_slots(true);

	/* Flush a test change here so restart can check it without running a frame. */
	global_preferences_set_last_campaign_difficulty(_campaign_difficulty_level_hard);
	global_preferences_flush();
	CHECK(!async_tasks_in_queue());
	saved = utility_saved_games_directory("n:\\sgf");

	long used;
	void const *base = runtime_state_get_buffer_address(&used);
	CHECK(base && !event_valid(finish));
	finish = event_create();
	CHECK(event_valid(finish));
	CHECK(async_queue_simple_callback(check_runtime_buffer, &base, sizeof(base), _async_priority_important_non_blocking,
		&worker_done) != NONE);
	CHECK(async_tasks_in_queue() == 1);

	s_font_cache_globals &cache = font_cache_globals;
	CHECK(!cache.time && cache.character_hash_table.created());
	CHECK(cache.character_data->valid && cache.character_data->maximum_count == k_font_cache_maximum_character_count);
	CHECK(cache.predicted_data->valid && cache.predicted_data->maximum_count == k_font_cache_maximum_predicted_count);
	CHECK(cache.pixel_data->valid && cache.pixel_data->maximum_count == k_font_cache_maximum_character_count);
	CHECK(cache.pixel_cache && cache.pixel_cache->page_count == k_font_pixel_cache_page_count);
	CHECK(cache.pixel_base_address && system_get_used_memory_size(cache.pixel_base_address) >= k_font_pixel_cache_size);
	cache.time = 1;
	text_bytes = 0;
	s_file_handle file = font_index_get_file(font_get_font_index((e_font_id)0));
	CHECK(async_read_position(file, cache.pixel_base_address, 4, 0, _async_category_text,
		_async_priority_important_non_blocking, &text_bytes, &text_done) != INVALID_ASYNC_TASK_ID);
	CHECK(async_category_in_queue(_async_category_text) && !text_done);
	called("tag_files_open");
}

void tag_files_close(void)
{
	host_tag_files_close();
	called("tag_files_close");
}

static void check_font_cache_disposed(void)
{
	s_font_cache_globals &cache = font_cache_globals;
	CHECK(!cache.time && !cache.character_hash_table.created());
	CHECK(!cache.character_data && !cache.predicted_data);
	CHECK(!cache.pixel_cache && !cache.pixel_data && !cache.pixel_base_address);
}

static void check_worker_disposed(void)
{
	CHECK(!thread_valid(async_thread));
	if (fault == k_fault_at_errors_initialize || fault == k_before_font_cache)
	{
		CHECK(!event_valid(finish));
		return;
	}
	CHECK(worker_done && event_valid(finish));
	CHECK(text_done && text_bytes == 4);
	event_dispose(finish);
	finish = k_invalid_event_handle;
	if (ready && !fault)
	{
		check_font_cache_disposed();
		called("font_dispose");
		called("async_dispose");
	}
}

/* TU calls these at the end of real_math_initialize and from real_math_dispose. */
void periodic_functions_initialize(void)
{
	CHECK(!thread_valid(async_thread));
	unsigned short control;
	__asm__ volatile("fnstcw %0" : "=m"(control));
#ifdef DEBUG
	CHECK((control & 0x1F3F) == 0x0232);
#else
	CHECK((control & 0x1F3F) == 0x023F);
#endif
	called("real_math_initialize");
}

void periodic_functions_dispose(void)
{
	check_animation_cache_disposed();
	called("animation_cache_delete");
	called("real_math_dispose");
}
