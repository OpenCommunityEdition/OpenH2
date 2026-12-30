/* ---------- headers */

#include "cache/cache_file_dynamic.h"
#include "cache/cache_files_windows.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "main/game_preferences.h"
#include "shell/shell.h"
#include "tag_files/tag_files.h"
#include "xbox/files.h"

#include <SDL3/SDL_stdinc.h>
#include <stdio.h>

using namespace xbox;

#include "entry_maps.inc"

/* ---------- tests */

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "tag files line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

static_assert(sizeof(s_cache_file_globals) == 0x385C);
static_assert(sizeof(s_cache_file_copy_globals) == 0xB40);

void check_map_slots(bool mounted)
{
	char const *expected = SDL_getenv("OPENH2_TEST_MAP_SLOTS");
	CHECK(!expected || strlen(expected) == k_cached_map_files_count);
	if (mounted)
	{
		CHECK(!async_tasks_in_queue());
		CHECK(cache_file_globals.open_map_file_index == k_no_cached_map_file_index);
		CHECK(cache_file_copy_globals.copy_state == _cache_copy_state_idle);
		CHECK(cache_file_copy_globals.copy_task_is_done && cache_file_copy_globals.copy_task_id == NONE);
		CHECK(cache_file_copy_globals.copying_to_map_file_index == k_no_cached_map_file_index);
	}
	for (e_map_file_index i = k_first_cached_map_file; i < k_cached_map_files_count; i++)
	{
		s_file_handle file = cached_map_file_get_handle(i);
		if (!mounted)
		{
			if (file.handle && file_handle_is_valid(file))
				CHECK(GetFileSize(file.handle, NULL) == INVALID_FILE_SIZE && GetLastError() == ERROR_INVALID_HANDLE);
			continue;
		}
		CHECK(file_handle_is_valid(file) == !SDL_getenv("OPENH2_TEST_NO_UTILITY"));
		if (file_handle_is_valid(file))
		{
			CHECK(GetFileSize(file.handle, NULL) == cached_map_file_get_size(i));
			char path[32];
			cached_map_file_get_path(i, path, NUMBEROF(path));
			CHECK(CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS,
				FILE_FLAG_NO_BUFFERING, NULL) == INVALID_HANDLE_VALUE);
		}
		CHECK(cache_map_file_is_loaded(i) == (expected && expected[i] == '1'));
	}
}
