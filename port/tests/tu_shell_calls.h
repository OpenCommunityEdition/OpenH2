#pragma once

/* ---------- headers */

#include "cseries/async_helpers.h"
#include "main/console.h"
#include "files/dvd.h"
#include "files/utility_drive.h"
#include "main/game_preferences.h"
#include "xbox/shell_storage.h"
#include "tu_storage_calls.h"
#include "tu_paths.inc"

/* ---------- constants */

enum { k_fault_at_errors_initialize = 3 };

/* ---------- globals */

static long next_call;
static bool ready;
static long fault;
static s_event_handle finish;
static bool volatile worker_done;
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

	/* Hold one request until the last normal service, rejection or fault. */
	if ((next_call == fault && fault != k_fault_at_errors_initialize) ||
		!strcmp(name, "font_dispose") || (!ready && !strcmp(name, "rasterizer_is_initialized")))
	{
		CHECK(event_valid(finish) && !worker_done);
		event_set(finish);
	}
	if (next_call == fault)
		throw 1;
}

#define OBSERVE(name) void name(void) { called(#name); }
OBSERVE(tag_files_open)
OBSERVE(animation_cache_new)
OBSERVE(game_state_initialize)
OBSERVE(rasterizer_initialize)
OBSERVE(game_state_dispose)
OBSERVE(sound_dispose)
OBSERVE(input_dispose)
OBSERVE(rasterizer_dispose)
OBSERVE(animation_cache_delete)
OBSERVE(tag_files_close)
OBSERVE(errors_dispose)
OBSERVE(font_dispose)
#undef OBSERVE

/* Keep the console's registrations for the lifetime of this test process. */
void status_lines_initialize(s_status_line *lines, bool *flag, long count)
{
	CHECK(!lines->in_use && flag && count > 0);
	lines->in_use = flag;
}

static e_async_completion check_runtime_buffer(s_async_task *task, void *data, long size)
{
	CHECK(!is_main_thread() && event_wait_timeout(finish, 5000));
	CHECK(dvd_file_count());
	long used;
	void const *base = runtime_state_get_buffer_address(&used);
	CHECK(base && size == sizeof(base) && !csmemcmp(&base, data, size));
	return _async_completion_done;
}

void font_initialize(void)
{
	/* Flush a test change here so restart can check it without running a frame. */
	static bool saved;
	CHECK(thread_valid(async_thread) && dvd_file_count() && !blocking_io && !blocking_section);
	called("async_initialize");
	CHECK(global_preferences_get_last_font_language() == (saved ? _language_english : _language_invalid));
	global_preferences_set_last_font_language(_language_english);
	global_preferences_flush();
	CHECK(!async_tasks_in_queue());
	saved = utility_saved_games_directory("n:\\sgf");
	called("global_preferences_initialize");

	long used;
	void const *base = runtime_state_get_buffer_address(&used);
	CHECK(base && !event_valid(finish));
	finish = event_create();
	CHECK(event_valid(finish));
	CHECK(async_queue_simple_callback(check_runtime_buffer, &base, sizeof(base), _async_priority_important_non_blocking,
		&worker_done) != NONE);
	CHECK(async_tasks_in_queue() == 1);
	called("font_initialize");
}

static void check_worker_disposed(void)
{
	CHECK(!thread_valid(async_thread));
	if (fault == k_fault_at_errors_initialize)
	{
		CHECK(!event_valid(finish));
		return;
	}
	CHECK(worker_done && event_valid(finish));
	event_dispose(finish);
	finish = k_invalid_event_handle;
	if (ready && !fault)
		called("async_dispose");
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
	called("real_math_dispose");
}
