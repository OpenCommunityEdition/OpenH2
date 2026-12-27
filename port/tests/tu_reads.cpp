/* ---------- headers */

#include "files/dvd.h"
#include "xbox/files.h"
#include "xbox/async.h"
#include "xbox/physical_memory.h"
#include "tag_files/string_ids.h"
#include "main/levels.h"
#include "cache/cache_files_windows.h"
#include "cache/texture_cache.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"

#include <stdio.h>
#include <stdlib.h>

using namespace xbox;

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s (%s)\n", __LINE__, #test, SDL_GetError()); exit(1); } } while (0)

/* ---------- globals */

bool g_catch_exceptions = true;
bool profile_global_enable = false;
static bool expect_protection_fault;
static SDL_ThreadID main_thread;
static long retries;
static long completions;
static long errors;

/* ---------- test services */

void profile_enter_private(profile_section *) { abort(); }
void profile_exit_private(profile_section *) { abort(); }
void sound_idle(void) { abort(); }

void display_assert(char const *, char const *file, long line, bool fatal)
{
	CHECK(expect_protection_fault && fatal && line == 123 && SDL_strstr(file, "async_helpers.cpp"));
	expect_protection_fault = false;
}

void system_exit(int code)
{
	CHECK(!expect_protection_fault && code == NONE);
	throw code;
}

bool is_debugger_present(void) { return false; }
__int64 c_stop_watch::get_absolute_time() { return SDL_GetPerformanceCounter(); }
unsigned long system_milliseconds(void) { return (unsigned long)SDL_GetTicks(); }

void error(e_error_priority priority, char const *, ...)
{
	CHECK(priority == _error_silent && GetLastError() == ERROR_INVALID_HANDLE);
	errors++;
}

void async_io_observe(e_async_completion result, long)
{
	CHECK(SDL_GetCurrentThreadID() != main_thread);
	if (result == _async_completion_retry)
		retries++;
	else
	{
		CHECK(result == _async_completion_done);
		completions++;
	}
}

/* TU Debug tests these bits and reports the negative seek error by name. */
enum { PAGE_NOACCESS = 1, PAGE_GUARD = 0x100, ERROR_NEGATIVE_SEEK = 131 };

#include "tu_memset.inc"
#include "tu_reads.inc"

/* ---------- private code */

static_assert(sizeof(s_read_position_task) == sizeof(s_async_task));
static_assert(CACHE_FILE_PAGE_SIZE == 512 && sizeof(s_cache_file_header) == 2048);

enum { k_transfer_size = 0x40000 + CACHE_FILE_PAGE_SIZE };
static byte expected[k_transfer_size];

static void check_read(byte *buffer, char const *path, unsigned long offset, long size, long count)
{
	SDL_memset(buffer, 0xCC, sizeof(expected));
	SDL_memset(expected, 0xCC, sizeof(expected));
	if (path)
		CHECK(dvd_read(path, offset & 0x3FFFFFFF, expected, count));

	long volatile bytes = NONE;
	bool volatile done = true;
	retries = completions = errors = 0;
	CHECK(cache_file_read_ex(NONE, offset, size, buffer, &bytes, &done, _async_category_cache_misc,
		_async_priority_blocking_generic) != NONE);
	async_yield_until_done(&done, false);
	CHECK(done && bytes == count && completions == 1);
	CHECK(errors == (path ? 0 : 1) && retries == (size > 0x40000 ? 1 : 0));
	CHECK(!SDL_memcmp(buffer, expected, sizeof(expected)) && !async_tasks_in_queue());
}

static void check_protection(byte *buffer)
{
	/* The final page of a two-part transfer must be checked before enqueue. */
	bool volatile done = true;
	CHECK(XPhysicalProtect(buffer + 0x40000, CACHE_FILE_PAGE_SIZE, PAGE_READONLY));
	expect_protection_fault = true;
	try
	{
		cache_file_read_ex(NONE, 0, k_transfer_size, buffer, NULL, &done, _async_category_cache_misc,
			_async_priority_blocking_generic);
		CHECK(false);
	}
	catch (int code)
	{
		CHECK(code == NONE && !expect_protection_fault && done && !async_tasks_in_queue());
	}
	CHECK(XPhysicalProtect(buffer + 0x40000, CACHE_FILE_PAGE_SIZE, PAGE_READWRITE));
}

static void check_map(byte *buffer, char const *scenario)
{
	char const *const paths[] = {
		scenario, "D:\\maps\\mainmenu.map", "D:\\maps\\shared.map", "D:\\maps\\single_player_shared.map"
	};
	e_map_file_index const slots[] = { _first_single_player_cached_map_file, _first_ui_cached_map_file,
		_first_multiplayer_shared_cached_map_file, _first_single_player_shared_cached_map_file };

	cache_file_globals.open_map_file_index = slots[0];
	for (unsigned long i = 0; i < NUMBEROF(slots); i++)
	{
		s_file_handle &file = cached_map_file_get(slots[i])->handle;
		file.handle = CreateFileA(paths[i], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
		CHECK(file.handle != INVALID_HANDLE_VALUE);
	}
	check_protection(buffer);
	for (unsigned long i = 0; i < NUMBEROF(paths); i++)
		check_read(buffer, paths[i], i << 30, sizeof(s_cache_file_header), sizeof(s_cache_file_header));

	check_read(buffer, scenario, CACHE_FILE_PAGE_SIZE, k_transfer_size, k_transfer_size);
	unsigned long size = GetFileSize(cached_map_file_get_handle(slots[0]).handle, NULL);
	CHECK(size != INVALID_FILE_SIZE && !(size % CACHE_FILE_PAGE_SIZE));
	check_read(buffer, scenario, size - CACHE_FILE_PAGE_SIZE, 2 * CACHE_FILE_PAGE_SIZE, CACHE_FILE_PAGE_SIZE);

	for (e_map_file_index slot : slots)
		CHECK(CloseHandle(cached_map_file_get_handle(slot).handle));

	/* Failed seek leaves the caller's count untouched. */
	check_read(buffer, NULL, 0, CACHE_FILE_PAGE_SIZE, NONE);
	for (e_map_file_index slot : slots)
		invalidate_file_handle(&cached_map_file_get(slot)->handle);
	cache_file_globals.open_map_file_index = k_no_cached_map_file_index;
}

/* ---------- public code */

int main(int argc, char **argv)
{
	CHECK(argc >= 3);
	main_thread = SDL_GetCurrentThreadID();
	for (long pass = 0; pass < 2; pass++)
	{
		CHECK(dvd_open(argv[1]));
		byte *buffer = (byte *)XPhysicalAlloc(0x41000, 0x61000, 0, PAGE_READWRITE);
		CHECK(buffer && XQueryMemoryProtect(buffer) == PAGE_READWRITE);
		async_initialize();
		for (long i = 2; i < argc; i++)
			check_map(buffer, argv[i]);
		async_dispose();
		CHECK(XPhysicalFree(buffer));
		dvd_close();
	}
	printf("Verified TU queued reads and restart for %d scenarios\n", argc - 2);
	return 0;
}
