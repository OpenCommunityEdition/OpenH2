/* ---------- headers */

#include "files/dvd.h"
#include "files/utility_drive.h"
#include "cache/retail.h"
#include "scenario/scenario.h"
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

#include <stddef.h>
#include <stdexcept>
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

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

/* Isolate preference storage. The saved build and language match this launch. */
char temporary[256];
e_language get_current_language(void) { return _language_english; }
e_language global_preferences_get_last_language(void) { return _language_english; }
void global_preferences_set_last_language(e_language) { CHECK(false); }
long global_preferences_get_build_number(void) { return 9809; }
void global_preferences_set_build_number(long) { CHECK(false); }
void system_debug_memory_internal(char const *, char const *file, long line)
{
	CHECK(line == 323 && SDL_strstr(file, "cache_files_windows.cpp"));
}

#ifndef _WIN32
#define _vsnprintf vsnprintf
#endif
#include "tu_memset.inc"
#include "tu_reads.inc"

/* ---------- private code */

/* The pinned TU replay reads these fields from guest memory. */
static_assert(offsetof(scenario, structure_bsp_references) == 0x210);
static_assert(sizeof(scenario_structure_bsp_reference) == 68);
static_assert(offsetof(scenario_structure_bsp_reference, structure_bsp) == 16);
static_assert(offsetof(scenario_structure_bsp_reference, structure_lightmap) == 24);
static_assert(offsetof(tag_reference, index) == 4);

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

static void read_block(void)
{
	/* Binary pipes stay local to the replay and its child process. */
#ifdef _WIN32
	CHECK(_setmode(_fileno(stdin), _O_BINARY) != NONE);
	CHECK(_setmode(_fileno(stdout), _O_BINARY) != NONE);
#endif
	long request[3];
	CHECK(fread(request, sizeof(request), 1, stdin) == 1);
	CHECK(request[0] >= 0 && request[0] < k_cached_map_files_count);
	e_map_file_index slot = (e_map_file_index)request[0];
	long offset = request[1], size = request[2];
	s_cached_map_file *file = cached_map_file_get(slot);
	CHECK(cache_map_file_is_loaded(slot));
	CHECK(offset >= (long)sizeof(s_cache_file_header) && size > 0 && size <= file->header.size);
	CHECK(offset <= file->header.size - size && !(offset % CACHE_FILE_PAGE_SIZE) && !(size % CACHE_FILE_PAGE_SIZE));

	unsigned long allocation = (size + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;
	void *buffer = XPhysicalAlloc(allocation, 0x61000, 0, PAGE_READWRITE);
	CHECK(buffer);
	long volatile bytes = NONE;
	bool volatile done = true;
	CHECK(async_read_position(file->handle, buffer, size, offset, _async_category_cache_misc,
		_async_priority_blocking_generic, &bytes, &done) != NONE);
	async_yield_until_done(&done, false);
	CHECK(done && bytes == size && !errors && !async_tasks_in_queue());
	CHECK(fwrite(buffer, 1, bytes, stdout) == bytes && !fflush(stdout));
	CHECK(XPhysicalFree(buffer));
}

static void check_slots(void)
{
	CHECK(!async_tasks_in_queue() && !retries && !errors);
	CHECK(cache_file_globals.open_map_file_index == k_no_cached_map_file_index);
	s_cache_file_header empty;
	SDL_memset(&empty, 0, sizeof(empty));
	for (e_map_file_index i = k_first_cached_map_file; i < k_cached_map_files_count; i++)
	{
		s_cached_map_file *file = cached_map_file_get(i);
		CHECK(file_handle_is_valid(file->handle));
		CHECK(GetFileSize(file->handle.handle, NULL) == cached_map_file_get_size(i));
		bool loaded = cache_map_file_is_loaded(i);
		if (loaded)
		{
			s_cache_file_header disk;
			unsigned long bytes;
			CHECK(SetFilePointer(file->handle.handle, 0, NULL, FILE_BEGIN) == 0);
			CHECK(ReadFile(file->handle.handle, &disk, sizeof(disk), &bytes, NULL) && bytes == sizeof(disk));
			CHECK(!SDL_memcmp(&file->header, &disk, sizeof(disk)));
		}
		else
			CHECK(!SDL_memcmp(&file->header, &empty, sizeof(empty)));
		putchar(loaded ? '1' : '0');
	}
	printf(" %ld\n", completions);
}

/* ---------- public code */

int main(int argc, char **argv)
{
	CHECK(argc >= 3);
	main_thread = SDL_GetCurrentThreadID();
	if (argc == 4 && (!SDL_strcmp(argv[2], "--slots") || !SDL_strcmp(argv[2], "--read")))
	{
		CHECK(dvd_open(argv[1]));
		async_initialize();
		CHECK(retail_mount_utility_drives(argv[3]) && XMountSecondaryUtilityDrive());
		tag_files_open();
		if (!SDL_strcmp(argv[2], "--read"))
			read_block();
		else
			check_slots();
		tag_files_close();
		async_dispose();
		dvd_close();
		return 0;
	}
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
	printf("Verified TU queued reads and restart, scenario count %d\n", argc - 2);
	return 0;
}
