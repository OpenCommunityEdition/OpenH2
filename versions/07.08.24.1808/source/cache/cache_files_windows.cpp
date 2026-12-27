/* ---------- headers */

#include "cseries/cseries.h"

/* first: the winsock2.h in it does not like a windows.h before it */
#include "cseries/system_headers.h"

#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_files_windows.h"
#ifndef TAG_BUILD
#include "cache/cache_file_verification.h"
#include "cache/map_file_validation.h"
#include "cache/tnp_cache_engine.h"
#endif
#include "cache/texture_cache.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#ifndef TAG_BUILD
#include "game/game.h"
#endif
#include "main/console.h"
#include "main/game_preferences.h"
#ifndef TAG_BUILD
#include "main/levels.h"
#include "main/main.h"
#include "main/map_manager.h"
#include "main/multiplayer_map_names.h"
#include "math/crypto_windows.h"
#endif
#include "memory/crc.h"
#ifndef TAG_BUILD
#include "networking/logic/network_session_interface.h"
#endif
#include "networking/network_event.h"
#ifndef TAG_BUILD
#include "networking/online/online_cheater.h"
#endif
#include "shell/shell.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"

#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "..\\cache\\cache_files_windows.cpp"

enum
{
	k_cache_file_multiplayer_maximum_size = 0x5000000,
	k_cache_file_single_player_maximum_size = 0x40000000,
	k_cache_file_ui_maximum_size = 0x6400000,
	k_cache_file_multiplayer_shared_maximum_size = 0xDC00000,
	k_cache_file_single_player_shared_maximum_size = 0x40000000
};

#ifndef TAG_BUILD

enum
{
	CACHE_FILE_PAGE_SIZE = 512,
	CACHE_FILE_PAGE_SIZE_MASK = CACHE_FILE_PAGE_SIZE - 1,

	k_current_map_geometry_max_size = 0x4000000,
	k_shared_map_geometry_alignment = 8192,

	k_maximum_failed_maps_count = 8,
	k_copy_polls_before_next_file = 10
};

/* the maps whose resources others use; they stay open. The names of all shared_map_file functions are ours. */
enum e_shared_map_file_index
{
	_shared_map_file_multiplayer = 0,
	_shared_map_file_single_player,
	_shared_map_file_ui,
	k_shared_map_files_count,
	k_no_shared_map_file_index = NONE
};

enum e_cache_copy_state
{
	_cache_copy_state_idle = 0,
	_cache_copy_state_create_source_file,
	_cache_copy_state_verify_create_source_file,
	_cache_copy_state_read_dvd_header,
	_cache_copy_state_verify_read_dvd_header,
	_cache_copy_state_get_dvd_file_size,
	_cache_copy_state_verify_get_dvd_file_size,
	_cache_copy_state_create_dest_temp_file,
	_cache_copy_state_verify_create_dest_temp_file,
	_cache_copy_state_flush_dest_temp_file,
	_cache_copy_state_start_copying_map_data,
	_cache_copy_state_copy_map_data,
	_cache_copy_state_verify_copy_map_data,
	_cache_copy_state_flush_after_copy,
	_cache_copy_state_write_header,
	_cache_copy_state_verify_write_header,
	_cache_copy_state_mark_file_as_loaded,
	_cache_copy_state_halt,
	_cache_copy_state_close_source_file,
	_cache_copy_state_close_dest_file,
	_cache_copy_state_finish,
	k_number_of_cache_copy_states
};

enum e_cache_copy_finish_reason
{
	_cache_copy_finish_reason_invalid = 0,
	_cache_copy_finish_reason_copied,
	_cache_copy_finish_reason_canceled,
	_cache_copy_finish_reason_failed
};

/* ---------- types */

struct s_failed_map
{
	c_static_string<256> map_name;
	long time_in_milliseconds;
	long count;
};

struct s_cache_file_globals
{
	s_file_handle hOpenMapFile;
	void *open_map_geometry;
	s_file_extent open_map_geometry_extent;
	s_file_handle shared_map_files[k_shared_map_files_count];
	void *shared_map_geometry[k_shared_map_files_count];
	s_file_extent shared_map_geometry_extents[k_shared_map_files_count];
	s_cache_file_header shared_map_headers[k_shared_map_files_count];
	s_failed_map failed_maps[k_maximum_failed_maps_count];
};

struct s_cache_copy_request
{
	c_static_string<256> map_name;
	e_cache_file_load_action action;
};

struct s_cache_file_copy_globals
{
	s_cache_file_header copy_file_header;
	long copy_bytes_transferred;
	long intended_copy_bytes_transferred;
	long total_copy_bytes_transferred;
	unsigned long volatile source_file_size;
	long copy_task_id;
	e_cache_copy_state copy_state;
	e_cache_copy_finish_reason finish_reason;
	bool volatile copy_task_is_done;
	s_file_handle dest_file_handle;
	s_file_handle source_file_handle;
	void *buffer;
	long buffer_size;
	bool release_buffer;
	c_static_string<256> copying_map_file_path;
	wchar_t copying_map_file_wide_path[260];
	c_static_string<256> file_path;                /* the source file first, then the temporary one */
	wchar_t file_wide_path[260];
	c_static_string<256> source_file_path;
	wchar_t source_file_wide_path[260];
	s_cache_copy_request current_request;
	s_cache_copy_request pending_request;
	unsigned long running_realtime_checksum;
};

/* for the thread that hashes a custom map */
struct s_map_file_hash_data
{
	HANDLE *file;
	crypto_hash *hash;
	bool done;
	bool success;
};

struct s_map_file_hash_task
{
	s_map_file_hash_data *data;
};

/* ---------- prototypes */

e_map_id network_session_interface_get_current_map_id();
static bool shared_map_files_open(void);
static void shared_map_file_open(e_shared_map_file_index shared_map_file_index, char const *path);
static HANDLE cache_file_create_handle(char const *path);
static bool cache_file_load_geometry(s_file_handle file_handle, s_cache_file_header const *header, void *geometry_data, s_file_extent *geometry_extent);
static void cache_requests_flush(void);
static bool pending_cache_file_request(void);
static bool current_cache_file_request(void);
static e_cache_file_load_action cache_files_get_current_load_action(char const *map_name);
static e_cache_file_load_action cache_files_get_pending_load_action(char const *map_name);
static s_failed_map *find_failed_map(char const *map_name);
static bool cache_file_copy_do_action(void);
static void cache_file_copy_allocate_buffer(long desired_buffer_size);
static void cache_file_copy_release_buffer(void);
static void cache_file_map_has_failed(char const *map_name);
static void cache_file_map_clear_failure(char const *map_name);
static char const *cache_file_get_copy_state_string(void);
static bool cache_files_copy_in_progress_internal(real *out_progress);
static bool cache_files_copy_halting(void);
static e_shared_map_file_index shared_map_file_get_index(e_shared_resource_database_type shared_type);
static void copy_and_strip_suffix(char const *source, char *destination);
static bool map_names_are_equal(char const *name1, char const *name2);
static bool cache_file_copy_checksum_is_valid(void);
static e_async_completion map_file_hash_callback(s_async_task *in_task);

/* ---------- globals */

bool display_precache_progress = false;
bool g_log_precache_progress = false;

static e_async_priority const k_action_to_async_priority[k_cache_file_load_action_count] =
{
	_async_priority_background_loading,
	_async_priority_important_non_blocking,
	_async_priority_important_non_blocking,
	_async_priority_important_non_blocking,
	_async_priority_important_non_blocking,
	_async_priority_important_non_blocking,
	_async_priority_important_non_blocking
};

static long const k_action_to_copy_buffer_size[k_cache_file_load_action_count] =
{
	256 * 1024,
	MEG,
	MEG,
	MEG,
	MEG,
	MEG,
	MEG
};

static s_cache_file_globals cache_file_globals;
static s_cache_file_copy_globals cache_file_copy_globals;

/* ---------- code */

bool cache_files_initialize(void)
{
	csmemset(&cache_file_globals, 0, sizeof(cache_file_globals));
	csmemset(&cache_file_copy_globals, 0, sizeof(cache_file_copy_globals));

	cache_file_copy_globals.copy_task_is_done = true;
	cache_file_copy_globals.copy_task_id = NONE;

	cache_file_globals.open_map_geometry = VirtualAlloc(NULL, k_current_map_geometry_max_size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	if (cache_file_globals.open_map_geometry == NULL)
	{
		error(_error_log, "VirtualAlloc for %d section for cache file geometry failed", k_current_map_geometry_max_size);

		return false;
	}

	return shared_map_files_open();
}

void cache_files_dispose(void)
{
	if (cache_file_globals.open_map_geometry != NULL)
	{
		VirtualFree(cache_file_globals.open_map_geometry, 0, MEM_RELEASE);
		cache_file_globals.open_map_geometry = NULL;
	}

	for (long index = 0; index < NUMBEROF(cache_file_globals.shared_map_geometry); index++)
	{
		if (cache_file_globals.shared_map_geometry[index] != NULL)
		{
			VirtualFree(cache_file_globals.shared_map_geometry[index], 0, MEM_RELEASE);
			cache_file_globals.shared_map_geometry[index] = NULL;
		}
	}
}

/* reopen: the header has been read already, only the handle is replaced */
bool cache_file_open_handle(wchar_t const *cache_file_path, s_cache_file_header *header, s_file_handle *out_file_handle, bool reopen)
{
	match_assert(THIS_FILE, 407, cache_file_path);
	match_assert(THIS_FILE, 408, header);
	match_assert(THIS_FILE, 409, out_file_handle);

	if (!reopen)
	{
		unsigned long bytes_read;
		HANDLE file = CreateFileW(cache_file_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);

		out_file_handle->handle = file;
		if (file == INVALID_HANDLE_VALUE)
		{
			return false;
		}

		if (!read_file_overlapped_blocking(file, header, sizeof(s_cache_file_header), &bytes_read, 0) || bytes_read != sizeof(s_cache_file_header))
		{
			invalidate_file_handle(out_file_handle);
			CloseHandle(file);

			return false;
		}
	}
	else
	{
		HANDLE file = CreateFileW(cache_file_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);

		CloseHandle(out_file_handle->handle);
		out_file_handle->handle = file;
		if (file == INVALID_HANDLE_VALUE)
		{
			return false;
		}
	}

	return true;
}

/* a custom map whose signature is right */
bool cache_file_open_custom_map(wchar_t const *cache_file_path, s_cache_file_header *header, bool reopen)
{
	if (!cache_file_open_handle(cache_file_path, header, &cache_file_globals.hOpenMapFile, reopen))
	{
		return false;
	}

	if (header->geometry_data_size > k_current_map_geometry_max_size)
	{
		error(_error_delayed, "geometry data in map '%S' is %d bytes, which is too large; perf will suck", cache_file_path, header->geometry_data_size);
		header->geometry_data_size = k_current_map_geometry_max_size;
	}

	if (!cache_file_load_geometry(cache_file_globals.hOpenMapFile, header, cache_file_globals.open_map_geometry, &cache_file_globals.open_map_geometry_extent))
	{
		error(_error_delayed, "geometry load pronto failed for map '%S', perf will suck", cache_file_path);
		cache_file_globals.open_map_geometry_extent.size = 0;
	}

	return true;
}

bool cache_file_open_scenario(char const *scenario_name, void *void_header)
{
	s_cache_file_header *header = (s_cache_file_header *)void_header;
	bool success;
	unsigned long bytes_read;
	HANDLE file = cache_file_scenario_verify_get_file_handle(scenario_name);

	if (file != INVALID_HANDLE_VALUE
		&& SetFilePointer(file, 0, NULL, FILE_BEGIN) == 0
		&& read_file_overlapped_blocking(file, header, sizeof(s_cache_file_header), &bytes_read, 0)
		&& bytes_read == sizeof(s_cache_file_header))
	{
		cache_file_globals.hOpenMapFile.handle = file;
		success = true;

		if (header->geometry_data_size > k_current_map_geometry_max_size)
		{
			error(_error_delayed, "geometry data in scenario '%s' is %d bytes, which is too large; perf will suck", scenario_name, header->geometry_data_size);
			header->geometry_data_size = k_current_map_geometry_max_size;
		}

		if (!cache_file_load_geometry(cache_file_globals.hOpenMapFile, header, cache_file_globals.open_map_geometry, &cache_file_globals.open_map_geometry_extent))
		{
			error(_error_delayed, "geometry load pronto failed for scenario '%s', perf will suck", scenario_name);
			cache_file_globals.open_map_geometry_extent.size = 0;
		}
	}
	else
	{
		success = false;
		cache_file_scenario_verify_close_file_handle(file);
	}

	return success;
}

/* The first call has index 0 and starts to hash the map; the following ones wait for that. */
bool cache_file_open_secure(s_map_id const *secure_map_id, void *void_header, long index, bool *done)
{
	static HANDLE file = INVALID_HANDLE_VALUE;
	static long last_index = NONE;
	static map_descriptor *map_details = NULL;
	static s_map_file_hash_data hash_data;
	static crypto_hash hash;

	bool success;

	match_assert(THIS_FILE, 563, secure_map_id);
	match_assert(THIS_FILE, 564, void_header);

	success = true;
	*done = false;

	if (index == 0)
	{
		match_assert(THIS_FILE, 579, last_index == NONE);

		last_index = index;
		csmemset(&hash, 0, sizeof(hash));
		file = INVALID_HANDLE_VALUE;
		csmemset(&hash_data, 0, sizeof(hash_data));

		if (!g_map_manager.get_map_details(secure_map_id, &map_details))
		{
			error(_error_delayed, "cache files: failed to get details about the custom map '%S'", secure_map_id->map_name);
			success = false;
		}
		else
		{
			file = CreateFileW(map_details->file_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
			if (file == INVALID_HANDLE_VALUE)
			{
				error(_error_silent, "cache files: failed to re-open the cache file for hashing '%S'", map_details->file_path);
				success = false;
			}
			else
			{
				s_map_file_hash_task task;

				csmemset(&hash_data, 0, sizeof(hash_data));
				hash_data.file = &file;
				hash_data.hash = &hash;
				hash_data.done = false;
				hash_data.success = false;
				task.data = &hash_data;

				success = async_task_add(_async_priority_important_non_blocking, (s_async_task *)&task, _async_category_map_file_hash, map_file_hash_callback, &hash_data.done) != INVALID_ASYNC_TASK_ID;
			}
		}
	}
	else
	{
		match_assert(THIS_FILE, 625, last_index + 1 == index);

		last_index = index;

		if (hash_data.done)
		{
			*done = true;
			success = hash_data.success;

			if (success)
			{
				if (!crypto_hashes_equal(&secure_map_id->hash, &hash))
				{
					error(_error_delayed, "cache files: secure map hash doesn't match that in map repository for map '%S'", secure_map_id->map_name);
					success = false;
				}
				else
				{
					success = cache_file_open_custom_map(map_details->file_path, (s_cache_file_header *)void_header, false);
				}
			}

			CloseHandle(file);
			file = INVALID_HANDLE_VALUE;
		}
	}

	if (!success)
	{
		*done = true;
	}

	if (*done)
	{
		if (file != INVALID_HANDLE_VALUE)
		{
			CloseHandle(file);
			file = INVALID_HANDLE_VALUE;
		}

		map_details = NULL;
		csmemset(&hash, 0, sizeof(hash));
		csmemset(&hash_data, 0, sizeof(hash_data));
		last_index = NONE;
	}

	return success;
}

bool cache_file_open(char const *scenario_name, void *void_header, long index, bool *done)
{
	*done = true;

	byte hash[k_crypto_hash_size] = { 0 };

	match_assert(THIS_FILE, 684, scenario_name);
	match_assert(THIS_FILE, 685, void_header);
	match_assert(THIS_FILE, 686, index == 0);

	bool valid = true;

	if (cache_file_scenario_verify_signature_needed(scenario_name))
	{
		c_static_string<256> path;
		wchar_t wide_path[256];
		s_cache_file_scenario_verify_failure failure;

		canonicalize_map_path(scenario_name, &path);
		MultiByteToWideChar(CP_UTF8, 0, path.get_string(), 256, wide_path, NUMBEROF(wide_path));

		if (!crypto_hash_file(wide_path, (crypto_hash *)hash))
		{
			valid = false;
		}
		else if (!cache_file_scenario_verify_signature(scenario_name, (crypto_hash const *)hash, &failure))
		{
			online_cheater_caught(failure.type, failure.reason);
			valid = false;
		}
	}

	if (valid && cache_file_open_scenario(scenario_name, void_header))
	{
		return true;
	}

	return false;
}

void cache_file_close_handle(s_file_handle *file_handle)
{
	match_assert(THIS_FILE, 719, file_handle);

	if (file_handle->handle != NULL)
	{
		if (file_handle == &cache_file_globals.hOpenMapFile)
		{
			cache_file_globals.open_map_geometry_extent.size = 0;
			cache_requests_flush();
		}

		cache_file_scenario_verify_close_file_handle(file_handle->handle);
		file_handle->handle = NULL;
	}
}

void cache_file_close(void)
{
	cache_file_globals.open_map_geometry_extent.size = 0;
	cache_file_close_handle(&cache_file_globals.hOpenMapFile);
}

bool cache_file_get_size(s_file_handle const *file_handle, long *out_size_high, unsigned long *out_size_low)
{
	HANDLE handle = file_handle->handle;
	LARGE_INTEGER file_size;

	if (GetFileSizeEx(handle, &file_size))
	{
		*out_size_high = file_size.HighPart;
		*out_size_low = file_size.LowPart;

		return true;
	}

	*out_size_high = 0;
	*out_size_low = 0;

	return false;
}

bool cache_file_blocking_read_from_file(s_file_handle const *file_handle, long tag_index, long offset, long size, void *buffer, bool blocking)
{
	bool success = false;
	long volatile bytes_read;
	bool volatile done;

	cache_file_read_ex(file_handle, tag_index, offset, size, buffer, &bytes_read, &done, _async_category_cache_misc, _async_priority_blocking_generic, blocking);
	async_yield_until_done(&done, false);

	if (bytes_read == size)
	{
		success = true;
	}
	else
	{
		error(_error_log, "### ERROR cache file blocking read failed (tag '%s', %d bytes from offset %d to address 0x%08X)",
			tag_index == NONE ? "none" : tag_get_name(tag_index), size, offset, buffer);
	}

	return success;
}

bool shared_cache_file_blocking_read(e_shared_resource_database_type database_type, long tag_index, long offset, long size, void *buffer, bool blocking)
{
	s_file_handle const *file_handle = NULL;

	switch (database_type)
	{
	case _shared_resource_database_type_ui:
		file_handle = &cache_file_globals.shared_map_files[_shared_map_file_ui];
		break;

	case _shared_resource_database_type_multiplayer:
		file_handle = &cache_file_globals.shared_map_files[_shared_map_file_multiplayer];
		break;

	case _shared_resource_database_type_single_player:
		file_handle = &cache_file_globals.shared_map_files[_shared_map_file_single_player];
		break;

	default:
		match_assert(THIS_FILE, 801, database_type == _shared_resource_database_type_none);
		break;
	}

	return file_handle != NULL ? cache_file_blocking_read_from_file(file_handle, tag_index, offset, size, buffer, blocking) : false;
}

bool cache_file_blocking_read(long tag_index, long offset, long volatile request_size, void *buffer)
{
	e_shared_resource_database_type database_type = cache_file_offset_get_shared_type(offset);
	long file_offset = cache_file_offset_make_not_shared(offset);
	long size = request_size;
	s_file_extent extent;

	extent.offset = file_offset;
	extent.size = size;

	switch (database_type)
	{
	case _shared_resource_database_type_ui:
		if (extent_within(&cache_file_globals.shared_map_geometry_extents[_shared_map_file_ui], &extent))
		{
			csmemcpy(buffer, (byte const *)cache_file_globals.shared_map_geometry[_shared_map_file_ui] - cache_file_globals.shared_map_geometry_extents[_shared_map_file_ui].offset + file_offset, size);

			return true;
		}
		break;

	case _shared_resource_database_type_multiplayer:
		if (extent_within(&cache_file_globals.shared_map_geometry_extents[_shared_map_file_multiplayer], &extent))
		{
			csmemcpy(buffer, (byte const *)cache_file_globals.shared_map_geometry[_shared_map_file_multiplayer] - cache_file_globals.shared_map_geometry_extents[_shared_map_file_multiplayer].offset + file_offset, size);

			return true;
		}
		break;

	case _shared_resource_database_type_single_player:
		if (extent_within(&cache_file_globals.shared_map_geometry_extents[_shared_map_file_single_player], &extent))
		{
			csmemcpy(buffer, (byte const *)cache_file_globals.shared_map_geometry[_shared_map_file_single_player] - cache_file_globals.shared_map_geometry_extents[_shared_map_file_single_player].offset + file_offset, size);

			return true;
		}
		break;

	default:
		match_assert(THIS_FILE, 868, database_type == _shared_resource_database_type_none);

		if (extent_within(&cache_file_globals.open_map_geometry_extent, &extent))
		{
			csmemcpy(buffer, (byte const *)cache_file_globals.open_map_geometry - cache_file_globals.open_map_geometry_extent.offset + file_offset, size);

			return true;
		}
		break;
	}

	return cache_file_blocking_read_from_file(&cache_file_globals.hOpenMapFile, tag_index, offset, size, buffer, false);
}

long cache_file_read_from_file(s_file_handle const *file_handle, long tag_index, long offset, long size, void *buffer, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority)
{
	return cache_file_read_ex(file_handle, tag_index, offset, size, buffer, NULL, completion_flag_reference, category, priority, false);
}

long cache_file_read(long tag_index, long offset, long volatile request_size, void *buffer, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority)
{
	e_shared_resource_database_type database_type = cache_file_offset_get_shared_type(offset);
	long file_offset = cache_file_offset_make_not_shared(offset);
	long size = request_size;
	s_file_extent extent;

	extent.offset = file_offset;
	extent.size = size;

	switch (database_type)
	{
	case _shared_resource_database_type_ui:
		if (extent_within(&cache_file_globals.shared_map_geometry_extents[_shared_map_file_ui], &extent))
		{
			csmemcpy(buffer, (byte const *)cache_file_globals.shared_map_geometry[_shared_map_file_ui] - cache_file_globals.shared_map_geometry_extents[_shared_map_file_ui].offset + file_offset, size);
			*completion_flag_reference = true;

			return NONE;
		}
		break;

	case _shared_resource_database_type_multiplayer:
		if (extent_within(&cache_file_globals.shared_map_geometry_extents[_shared_map_file_multiplayer], &extent))
		{
			csmemcpy(buffer, (byte const *)cache_file_globals.shared_map_geometry[_shared_map_file_multiplayer] - cache_file_globals.shared_map_geometry_extents[_shared_map_file_multiplayer].offset + file_offset, size);
			*completion_flag_reference = true;

			return NONE;
		}
		break;

	case _shared_resource_database_type_single_player:
		if (extent_within(&cache_file_globals.shared_map_geometry_extents[_shared_map_file_single_player], &extent))
		{
			csmemcpy(buffer, (byte const *)cache_file_globals.shared_map_geometry[_shared_map_file_single_player] - cache_file_globals.shared_map_geometry_extents[_shared_map_file_single_player].offset + file_offset, size);
			*completion_flag_reference = true;

			return NONE;
		}
		break;

	default:
		match_assert(THIS_FILE, 959, database_type == _shared_resource_database_type_none);

		if (extent_within(&cache_file_globals.open_map_geometry_extent, &extent))
		{
			csmemcpy(buffer, (byte const *)cache_file_globals.open_map_geometry - cache_file_globals.open_map_geometry_extent.offset + file_offset, size);
			*completion_flag_reference = true;

			return NONE;
		}
		break;
	}

	return cache_file_read_ex(&cache_file_globals.hOpenMapFile, tag_index, offset, size, buffer, NULL, completion_flag_reference, category, priority, false);
}

long cache_file_read_ex(s_file_handle const *file_handle, long tag_index, long offset, long size, void *buffer, long volatile *bytes_read, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority, bool blocking)
{
	match_assert(THIS_FILE, 990, file_handle);

	s_file_handle handle = *file_handle;
	long task_id = NONE;

	match_vassert(THIS_FILE, 996, (offset & CACHE_FILE_PAGE_SIZE_MASK) == 0, "offset must be positive multiple of CACHE_FILE_PAGE_SIZE when reading from the cache");
	match_vassert(THIS_FILE, 997, (size & CACHE_FILE_PAGE_SIZE_MASK) == 0, "size must be positive multiple of CACHE_FILE_PAGE_SIZE when reading from the cache");

	{
		e_shared_resource_database_type database_type = cache_file_offset_get_shared_type(offset);

		switch (database_type)
		{
		case _shared_resource_database_type_ui:
			handle = cache_file_globals.shared_map_files[_shared_map_file_ui];
			break;

		case _shared_resource_database_type_multiplayer:
			handle = cache_file_globals.shared_map_files[_shared_map_file_multiplayer];
			break;

		case _shared_resource_database_type_single_player:
			handle = cache_file_globals.shared_map_files[_shared_map_file_single_player];
			break;

		default:
			match_assert(THIS_FILE, 1018, database_type == _shared_resource_database_type_none);
			break;
		}
	}

	offset = cache_file_offset_make_not_shared(offset);

	if (!blocking)
	{
		task_id = async_read_position(handle, buffer, size, offset, category, priority, bytes_read, completion_flag_reference);
	}
	else
	{
		async_read_position_blocking(handle, buffer, size, offset, category, priority, bytes_read, completion_flag_reference);

		match_assert(THIS_FILE, 1039, *completion_flag_reference);
	}

	return task_id;
}

void cache_file_block_until_not_busy(void)
{
	e_async_category categories[] =
	{
		_async_category_cache_misc,
		_async_category_cache_file_texture,
		_async_category_cache_file_geometry,
		_async_category_cache_file_sound,
		_async_category_cache_file_animation
	};

	for (long index = 0; index < NUMBEROF(categories); index++)
	{
		while (async_category_in_queue(categories[index]))
		{
			SwitchToThread();
		}
	}
}

static void cache_requests_flush(void)
{
	match_assert(THIS_FILE, 1073, cache_file_globals.hOpenMapFile.handle != NULL);

	cache_file_block_until_not_busy();
}

/* copies map_name if it is missing, otherwise the next file of the disc */
bool cache_files_copy_next_map(char const *map_name, e_cache_file_load_action action)
{
	static unsigned long idle_count = 0;
	bool started = false;

	if (map_name != NULL && map_name[0] != '\0' && cache_files_get_file_status(map_name) == _cache_file_not_loaded)
	{
		started = cache_files_copy_map(map_name, action);
	}
	else
	{
		if (cache_file_copy_globals.copy_state == _cache_copy_state_idle)
		{
			idle_count++;
		}

		if (idle_count > k_copy_polls_before_next_file)
		{
			wchar_t next_file[260];
			HRESULT hr;

			idle_count = 0;

			hr = g_tnp_cache_engine.get_next_file(next_file);
			if (SUCCEEDED(hr) && next_file[0] != L'\0')
			{
				c_static_string<256> next_map_name;
				e_cache_file_status file_status;

				next_map_name.set(next_file);
				file_status = cache_files_get_file_status(next_map_name);

				if (file_status == _cache_file_not_loaded)
				{
					started = cache_files_copy_map(next_map_name, action);
				}
				else if (file_status == _cache_file_loaded)
				{
					hr = g_tnp_cache_engine.skip_next_file();

					match_assert(THIS_FILE, 1147, SUCCEEDED(hr));
				}
			}
		}
	}

	return started;
}

bool cache_files_copy_map(char const *map_name, e_cache_file_load_action action)
{
	bool started = false;
	e_cache_file_status file_status = cache_files_get_file_status(map_name);
	c_static_string<256> canonical_map_name;

	canonicalize_map_path(map_name, &canonical_map_name);

	if (file_status == _cache_file_not_loaded)
	{
		bool queue_this_request = false;

		if (pending_cache_file_request())
		{
			if (action >= cache_file_copy_globals.pending_request.action)
			{
				queue_this_request = true;
			}
		}
		else
		{
			queue_this_request = true;
		}

		if (queue_this_request)
		{
			csmemset(&cache_file_copy_globals.pending_request, 0, sizeof(cache_file_copy_globals.pending_request));
			cache_file_copy_globals.pending_request.map_name.set(canonical_map_name);
			cache_file_copy_globals.pending_request.action = action;
			started = true;
		}
	}
	else if (file_status == _cache_file_loading)
	{
		if (map_names_are_equal(canonical_map_name, cache_file_copy_globals.current_request.map_name))
		{
			cache_file_copy_globals.current_request.action = action;
		}
		else
		{
			match_vwarn(THIS_FILE, 1201, false, "cache_files_copy_map: map was loading but was not requested or pending");
		}

		started = true;
	}
	else if (file_status == _cache_file_pending)
	{
		if (map_names_are_equal(canonical_map_name, cache_file_copy_globals.pending_request.map_name))
		{
			cache_file_copy_globals.pending_request.action = action;
		}
		else
		{
			match_vwarn(THIS_FILE, 1214, false, "cache_files_copy_map: map was loading but was not requested or pending");
		}

		started = true;
	}
	else if (file_status == _cache_file_loaded)
	{
		started = true;
	}

	if (current_cache_file_request()
		&& pending_cache_file_request()
		&& cache_file_copy_globals.pending_request.action >= cache_file_copy_globals.current_request.action)
	{
		cache_files_copy_halt();
	}

	return started;
}

static bool pending_cache_file_request(void)
{
	bool result = cache_file_copy_globals.pending_request.map_name[0] != '\0';

	return result;
}

static bool current_cache_file_request(void)
{
	bool result = cache_file_copy_globals.current_request.map_name[0] != '\0';

	return result;
}

void cache_files_copy_stop(char const *map_name)
{
	e_cache_file_status file_status = cache_files_get_file_status(map_name);

	if (file_status == _cache_file_loading || file_status == _cache_file_pending)
	{
		if (map_names_are_equal(map_name, cache_file_copy_globals.current_request.map_name))
		{
			cache_files_copy_halt();
		}
		else if (map_names_are_equal(map_name, cache_file_copy_globals.pending_request.map_name))
		{
			/* an original bug: the name of the map stays, so the request is still pending and is copied later */
			csmemset(&cache_file_copy_globals.pending_request.action, 0, sizeof(cache_file_copy_globals.pending_request.action));
		}
		else
		{
			match_vwarn(THIS_FILE, 1253, false, "cache_files_copy_stop: map was loading but was not requested or pending");
		}
	}
}

static e_cache_file_load_action cache_files_get_current_load_action(char const *map_name)
{
	e_cache_file_load_action load_action = _cache_file_load_action_none;
	c_static_string<256> canonical_map_name;

	canonicalize_map_path(map_name, &canonical_map_name);

	{
		c_static_string<256> canonical_copying_map_file_path;

		canonicalize_map_path(cache_file_copy_globals.copying_map_file_path, &canonical_copying_map_file_path);
		if (csstricmp(canonical_map_name, canonical_copying_map_file_path) == 0)
		{
			load_action = cache_file_copy_globals.current_request.action;
		}
	}

	return load_action;
}

static e_cache_file_load_action cache_files_get_pending_load_action(char const *map_name)
{
	e_cache_file_load_action load_action = _cache_file_load_action_none;
	c_static_string<256> canonical_map_name;

	canonicalize_map_path(map_name, &canonical_map_name);

	{
		c_static_string<256> canonical_pending_copying_map_file_name;

		canonicalize_map_path(cache_file_copy_globals.pending_request.map_name, &canonical_pending_copying_map_file_name);
		if (csstricmp(canonical_map_name, canonical_pending_copying_map_file_name) == 0)
		{
			load_action = cache_file_copy_globals.pending_request.action;
		}
	}

	return load_action;
}

e_cache_file_load_action cache_files_get_load_action(char const *map_name)
{
	e_cache_file_load_action load_action = _cache_file_load_action_none;

	load_action = cache_files_get_current_load_action(map_name);
	if (load_action == _cache_file_load_action_none)
	{
		load_action = cache_files_get_pending_load_action(map_name);
	}

	return load_action;
}

e_cache_file_status cache_files_get_file_status(char const *map_name)
{
	c_static_string<256> canonical_map_name;

	canonicalize_map_path(map_name, &canonical_map_name);

	if (GetFileAttributesA(canonical_map_name) != INVALID_FILE_ATTRIBUTES)
	{
		return _cache_file_loaded;
	}

	if (cache_files_get_current_load_action(map_name) != _cache_file_load_action_none)
	{
		return _cache_file_loading;
	}

	if (cache_files_get_pending_load_action(map_name) != _cache_file_load_action_none)
	{
		return _cache_file_pending;
	}

	return _cache_file_not_loaded;
}

e_cache_file_status cache_files_get_secure_file_status(s_map_id const *secure_map_id)
{
	e_cache_file_status file_status;
	map_descriptor *map_details = NULL;

	if (g_map_manager.get_map_details(secure_map_id, &map_details))
	{
		match_assert(THIS_FILE, 1326, map_details!=NULL);

		if (GetFileAttributesW(map_details->file_path) != INVALID_FILE_ATTRIBUTES)
		{
			file_status = _cache_file_loaded;
		}
		else
		{
			error(_error_silent, "cache file load status: map no longer present on disk");
			file_status = _cache_file_failed_to_load;
		}
	}
	else
	{
		error(_error_silent, "cache file load status: map details could not be fetched from repository.");
		file_status = _cache_file_failed_to_load;
	}

	return file_status;
}

long cache_files_get_moved_file_count(void)
{
	return g_tnp_cache_engine.get_moved_file_count();
}

void cache_file_copy_texture_cache_termination_proc(void *ptr, void *user_data)
{
	match_assert(THIS_FILE, 1396, cache_file_copy_globals.buffer == ptr);

	while (cache_file_copy_globals.buffer != NULL)
	{
		match_assert(THIS_FILE, 1400, cache_file_copy_globals.copy_state != _cache_copy_state_idle);

		cache_file_copy_globals.release_buffer = true;
		cache_files_copy_do_work();
	}
}

static void cache_file_copy_allocate_buffer(long desired_buffer_size)
{
	if (cache_file_copy_globals.buffer_size != desired_buffer_size)
	{
		cache_file_copy_release_buffer();

		cache_file_copy_globals.buffer = texture_cache_malloc(desired_buffer_size, _texture_cache_allocation_fast, THIS_FILE, 1417, NULL, NULL, cache_file_copy_texture_cache_termination_proc);
		if (cache_file_copy_globals.buffer != NULL)
		{
			cache_file_copy_globals.buffer_size = desired_buffer_size;
		}
	}
}

static void cache_file_copy_release_buffer(void)
{
	if (cache_file_copy_globals.buffer != NULL)
	{
		texture_cache_free(cache_file_copy_globals.buffer, THIS_FILE, 1433);
		cache_file_copy_globals.buffer = NULL;
		cache_file_copy_globals.buffer_size = 0;
	}
}

void cache_file_map_clear_all_failures(void)
{
	csmemset(cache_file_globals.failed_maps, 0, sizeof(cache_file_globals.failed_maps));
}

static s_failed_map *find_failed_map(char const *map_name)
{
	c_static_string<256> canonical_map_name;
	s_failed_map *result = NULL;

	canonicalize_map_path(map_name, &canonical_map_name);

	for (long failed_index = 0; failed_index < NUMBEROF(cache_file_globals.failed_maps); failed_index++)
	{
		s_failed_map *current_failure = &cache_file_globals.failed_maps[failed_index];

		if (strcmp(canonical_map_name, current_failure->map_name) == 0)
		{
			result = current_failure;
			break;
		}
	}

	return result;
}

/* The names of this function and of cache_files_exit_game are guesses: nothing calls them. */
bool cache_files_running_off_dvd(void)
{
	return false;
}

char const *shared_database_type_get_string(e_shared_resource_database_type database_type)
{
	char const *result = "<unknown>";

	switch (database_type)
	{
	case _shared_resource_database_type_ui:
		result = "ui";
		break;

	case _shared_resource_database_type_multiplayer:
		result = "multiplayer";
		break;

	case _shared_resource_database_type_single_player:
		result = "single player";
		break;
	}

	return result;
}

bool cache_files_exit_game(void)
{
	main_exit_game();

	return true;
}

static bool cache_file_copy_do_action(void)
{
	bool success = true;
	e_cache_copy_state next_state = cache_file_copy_globals.copy_state;
	e_async_priority priority = k_action_to_async_priority[cache_file_copy_globals.current_request.action];

	match_assert(THIS_FILE, 1597, cache_file_copy_globals.copy_task_is_done);

	if (g_log_precache_progress && current_cache_file_request())
	{
		error(_error_silent, "copying %s state %s", cache_file_copy_globals.current_request.map_name.get_string(), cache_file_get_copy_state_string());
	}

	switch (cache_file_copy_globals.copy_state)
	{
	case _cache_copy_state_idle:
		{
			if (pending_cache_file_request())
			{
				if (cache_files_get_file_status(cache_file_copy_globals.pending_request.map_name) == _cache_file_loaded)
				{
					/* nothing to do */
				}
				else
				{
					canonicalize_map_path(cache_file_copy_globals.pending_request.map_name, &cache_file_copy_globals.copying_map_file_path);
					cache_file_copy_globals.current_request = cache_file_copy_globals.pending_request;
					next_state = _cache_copy_state_create_source_file;
				}
			}

			csmemset(&cache_file_copy_globals.pending_request, 0, sizeof(cache_file_copy_globals.pending_request));
			cache_file_copy_globals.finish_reason = _cache_copy_finish_reason_invalid;
		}
		break;

	case _cache_copy_state_create_source_file:
		{
			wchar_t *cache_directory;

			g_tnp_cache_engine.get_cache_directory(&cache_directory);
			cache_file_copy_globals.file_path.set(cache_directory);
			cache_file_copy_globals.file_path.append(cache_file_copy_globals.copying_map_file_path);

			if (!MultiByteToWideChar(CP_UTF8, 0, cache_file_copy_globals.copying_map_file_path, -1, cache_file_copy_globals.copying_map_file_wide_path, NUMBEROF(cache_file_copy_globals.copying_map_file_wide_path)))
			{
				match_assert(THIS_FILE, 1651, false);
			}

			if (!MultiByteToWideChar(CP_UTF8, 0, cache_file_copy_globals.file_path, -1, cache_file_copy_globals.file_wide_path, NUMBEROF(cache_file_copy_globals.file_wide_path)))
			{
				match_assert(THIS_FILE, 1656, false);
			}

			cache_file_copy_globals.source_file_path.set(cache_file_copy_globals.file_path);
			wcscpy_s(cache_file_copy_globals.source_file_wide_path, NUMBEROF(cache_file_copy_globals.source_file_wide_path), cache_file_copy_globals.file_wide_path);
			g_tnp_cache_engine.get_source_path(cache_file_copy_globals.file_wide_path, cache_file_copy_globals.file_wide_path, NUMBEROF(cache_file_copy_globals.file_wide_path));

			cache_file_copy_globals.copy_task_id = async_create_file(cache_file_copy_globals.file_wide_path,
				FLAG(_permission_read_bit), _open_disposition_open_existing, FLAG(_file_flag_no_buffering_bit),
				_async_category_background_copy, priority,
				&cache_file_copy_globals.source_file_handle, &cache_file_copy_globals.copy_task_is_done);
			main_debug_flag_set(0, false);
			next_state = _cache_copy_state_verify_create_source_file;
		}
		break;

	case _cache_copy_state_verify_create_source_file:
		{
			success = file_handle_is_valid(cache_file_copy_globals.source_file_handle);
			if (!success)
			{
				main_debug_flag_set(0, true);
				error(_error_silent, "failed to open map %s", cache_file_copy_globals.copying_map_file_path.get_string());
			}
			else
			{
				main_debug_flag_set(0, false);
			}

			next_state = _cache_copy_state_read_dvd_header;
		}
		break;

	case _cache_copy_state_read_dvd_header:
		{
			csmemset(&cache_file_copy_globals.copy_file_header, 0, sizeof(cache_file_copy_globals.copy_file_header));
			cache_file_copy_globals.copy_task_id = async_read_position(cache_file_copy_globals.source_file_handle,
				&cache_file_copy_globals.copy_file_header, sizeof(cache_file_copy_globals.copy_file_header), 0,
				_async_category_background_copy, priority,
				&cache_file_copy_globals.copy_bytes_transferred, &cache_file_copy_globals.copy_task_is_done);
			next_state = _cache_copy_state_verify_read_dvd_header;
			main_debug_flag_set(0, false);
		}
		break;

	case _cache_copy_state_verify_read_dvd_header:
		{
			get_current_file_time(&cache_file_copy_globals.copy_file_header.slot_modification_date);
			cache_file_copy_globals.copy_file_header.path.set(cache_file_copy_globals.copying_map_file_path);

			success = cache_file_copy_globals.copy_bytes_transferred == sizeof(cache_file_copy_globals.copy_file_header);
			success = success && cache_file_header_verify(&cache_file_copy_globals.copy_file_header, cache_file_copy_globals.copying_map_file_path, false);

			if (success)
			{
				for (e_shared_resource_database_type shared_type = _shared_resource_database_type_first; shared_type < k_shared_resource_database_type_count; shared_type++)
				{
					if (cache_file_copy_globals.copy_file_header.uses_shared_map[shared_type])
					{
						e_shared_map_file_index shared_map_file_index = shared_map_file_get_index(shared_type);

						if (!file_handle_is_valid(cache_file_globals.shared_map_files[shared_map_file_index]))
						{
							error(_error_silent, "failed to load %s due to dependency", cache_file_copy_globals.copying_map_file_path.get_string());
							error(_error_silent, "    on shared map %s", shared_database_type_get_string(shared_type));
							success = false;
						}
					}
				}
			}

			main_debug_flag_set(0, false);
			next_state = _cache_copy_state_get_dvd_file_size;
		}
		break;

	case _cache_copy_state_get_dvd_file_size:
		{
			bool file_size_known = false;

			/* the size of a compressed file on the disc is not that of the map */
			if (wcsstr(cache_file_copy_globals.file_wide_path, L".dtz") != NULL)
			{
				long file_size_high = 0;
				unsigned long file_size = 0;
				HRESULT hr = g_tnp_cache_engine.get_file_size(cache_file_copy_globals.copying_map_file_wide_path, &file_size_high, &file_size);

				if (SUCCEEDED(hr) && file_size > 0)
				{
					cache_file_copy_globals.source_file_size = file_size;
					file_size_known = true;
				}
			}

			if (!file_size_known)
			{
				cache_file_copy_globals.copy_task_id = async_get_file_size(cache_file_copy_globals.source_file_handle,
					&cache_file_copy_globals.source_file_size, _async_category_background_copy, priority, &cache_file_copy_globals.copy_task_is_done);
			}

			main_debug_flag_set(0, false);
			next_state = _cache_copy_state_verify_get_dvd_file_size;
		}
		break;

	case _cache_copy_state_verify_get_dvd_file_size:
		{
			success = cache_file_copy_globals.source_file_size != NONE;
			success = success && cache_file_copy_globals.source_file_size > sizeof(s_cache_file_header);
			cache_file_copy_globals.running_realtime_checksum = 0;
			main_debug_flag_set(0, false);
			next_state = _cache_copy_state_create_dest_temp_file;
		}
		break;

	case _cache_copy_state_create_dest_temp_file:
		{
			cache_file_copy_globals.file_path.set(cache_file_copy_globals.copying_map_file_path);
			cache_file_copy_globals.file_path.append("tnptemp");

			if (!MultiByteToWideChar(CP_UTF8, 0, cache_file_copy_globals.file_path, -1, cache_file_copy_globals.file_wide_path, NUMBEROF(cache_file_copy_globals.file_wide_path)))
			{
				match_assert(THIS_FILE, 1814, false);
			}

			cache_file_copy_globals.copy_task_id = async_create_file(cache_file_copy_globals.file_wide_path,
				FLAG(_permission_write_bit), _open_disposition_open_always, FLAG(_file_flag_no_buffering_bit),
				_async_category_background_copy, priority,
				&cache_file_copy_globals.dest_file_handle, &cache_file_copy_globals.copy_task_is_done);
			next_state = _cache_copy_state_verify_create_dest_temp_file;
		}
		break;

	case _cache_copy_state_verify_create_dest_temp_file:
		{
			success = file_handle_is_valid(cache_file_copy_globals.dest_file_handle);
			if (!success)
			{
				error(_error_silent, "failed to open map %s", cache_file_copy_globals.copying_map_file_path.get_string());
			}
		}
		/* no break in the original: the file is flushed at once */

	case _cache_copy_state_flush_dest_temp_file:
		{
			cache_file_copy_globals.copy_task_id = async_flush_file(cache_file_copy_globals.dest_file_handle, _async_category_background_copy, priority, &cache_file_copy_globals.copy_task_is_done);
			next_state = _cache_copy_state_start_copying_map_data;
		}
		break;

	case _cache_copy_state_start_copying_map_data:
		{
			cache_file_copy_globals.copy_bytes_transferred = 0;
			cache_file_copy_globals.total_copy_bytes_transferred = sizeof(s_cache_file_header);
			next_state = _cache_copy_state_copy_map_data;
		}
		break;

	case _cache_copy_state_copy_map_data:
		{
			long desired_buffer_size = k_action_to_copy_buffer_size[cache_file_copy_globals.current_request.action];

			cache_file_copy_allocate_buffer(desired_buffer_size);
			if (cache_file_copy_globals.buffer != NULL)
			{
				long bytes_remaining = cache_file_copy_globals.source_file_size - cache_file_copy_globals.total_copy_bytes_transferred;

				cache_file_copy_globals.intended_copy_bytes_transferred = MIN(cache_file_copy_globals.buffer_size, bytes_remaining);

				if (g_log_precache_progress)
				{
					error(_error_silent, "copy block: offset %d intended %d", cache_file_copy_globals.total_copy_bytes_transferred, cache_file_copy_globals.intended_copy_bytes_transferred);
				}

				cache_file_copy_globals.copy_task_id = async_copy_position(cache_file_copy_globals.source_file_handle, cache_file_copy_globals.dest_file_handle,
					cache_file_copy_globals.buffer, cache_file_copy_globals.intended_copy_bytes_transferred,
					cache_file_copy_globals.total_copy_bytes_transferred, cache_file_copy_globals.total_copy_bytes_transferred,
					_async_category_background_copy, priority,
					&cache_file_copy_globals.copy_bytes_transferred, &cache_file_copy_globals.copy_task_is_done);
				next_state = _cache_copy_state_verify_copy_map_data;
			}
			else
			{
				next_state = _cache_copy_state_copy_map_data;
			}
		}
		break;

	case _cache_copy_state_verify_copy_map_data:
		{
			if (g_log_precache_progress)
			{
				error(_error_silent, "copy block (verify): intended %d copied %d", cache_file_copy_globals.intended_copy_bytes_transferred, cache_file_copy_globals.copy_bytes_transferred);
			}

			success = cache_file_copy_globals.intended_copy_bytes_transferred == cache_file_copy_globals.copy_bytes_transferred;
			cache_file_copy_globals.running_realtime_checksum ^= compute_realtime_checksum((char *)cache_file_copy_globals.buffer, cache_file_copy_globals.copy_bytes_transferred);

			if (success)
			{
				cache_file_copy_globals.total_copy_bytes_transferred += cache_file_copy_globals.copy_bytes_transferred;
				g_tnp_cache_engine.add_bytes_copied(cache_file_copy_globals.total_copy_bytes_transferred);

				match_assert(THIS_FILE, 1922, cache_file_copy_globals.total_copy_bytes_transferred <= cache_file_copy_globals.source_file_size);

				if (g_log_precache_progress)
				{
					error(_error_silent, "total bytes copied %d", cache_file_copy_globals.total_copy_bytes_transferred);
				}

				if (cache_file_copy_globals.total_copy_bytes_transferred >= cache_file_copy_globals.source_file_size)
				{
					success = cache_file_copy_globals.running_realtime_checksum == cache_file_copy_globals.copy_file_header.realtime_checksum;
					success = success && cache_file_copy_checksum_is_valid();
					next_state = _cache_copy_state_flush_after_copy;
				}
				else
				{
					next_state = _cache_copy_state_copy_map_data;
				}
			}
			else
			{
				if (g_log_precache_progress)
				{
					error(_error_silent, "success= false in _cache_copy_state_verify_copy_map_data");
				}
			}

			if (cache_file_copy_globals.release_buffer)
			{
				cache_file_copy_release_buffer();
				cache_file_copy_globals.release_buffer = false;
			}
		}
		break;

	case _cache_copy_state_flush_after_copy:
		{
			cache_file_copy_globals.copy_task_id = async_flush_file(cache_file_copy_globals.dest_file_handle, _async_category_background_copy, priority, &cache_file_copy_globals.copy_task_is_done);
			next_state = _cache_copy_state_write_header;
		}
		break;

	case _cache_copy_state_write_header:
		{
			/* the copy has to have the same signature as the file on the disc */
			csmemset(&cache_file_copy_globals.copy_file_header.path, 0, sizeof(cache_file_copy_globals.copy_file_header.path));
			csmemset(&cache_file_copy_globals.copy_file_header.slot_modification_date, 0, sizeof(cache_file_copy_globals.copy_file_header.slot_modification_date));
			cache_file_copy_globals.copy_task_id = async_write_position(cache_file_copy_globals.dest_file_handle,
				&cache_file_copy_globals.copy_file_header, sizeof(cache_file_copy_globals.copy_file_header), 0,
				_async_category_background_copy, _async_priority_background_loading,
				&cache_file_copy_globals.copy_bytes_transferred, &cache_file_copy_globals.copy_task_is_done);
			next_state = _cache_copy_state_verify_write_header;
		}
		break;

	case _cache_copy_state_verify_write_header:
		{
			success = cache_file_copy_globals.copy_bytes_transferred == sizeof(s_cache_file_header);
			next_state = _cache_copy_state_mark_file_as_loaded;
		}
		break;

	case _cache_copy_state_mark_file_as_loaded:
		{
			cache_file_copy_globals.finish_reason = _cache_copy_finish_reason_copied;
			next_state = _cache_copy_state_halt;
		}
		break;

	case _cache_copy_state_halt:
		{
			next_state = _cache_copy_state_close_source_file;
		}
		break;

	case _cache_copy_state_close_source_file:
		{
			if (file_handle_is_valid(cache_file_copy_globals.source_file_handle))
			{
				cache_file_copy_globals.copy_task_id = async_close_file(cache_file_copy_globals.source_file_handle,
					_async_category_none, _async_priority_blocking_generic, &cache_file_copy_globals.copy_task_is_done);
			}

			next_state = _cache_copy_state_close_dest_file;
		}
		break;

	case _cache_copy_state_close_dest_file:
		{
			if (file_handle_is_valid(cache_file_copy_globals.dest_file_handle))
			{
				cache_file_copy_globals.copy_task_id = async_close_file(cache_file_copy_globals.dest_file_handle,
					_async_category_none, _async_priority_blocking_generic, &cache_file_copy_globals.copy_task_is_done);
			}

			next_state = _cache_copy_state_finish;
		}
		break;

	case _cache_copy_state_finish:
		{
			char copied_map_file_path[260];

			strcpy_s(copied_map_file_path, NUMBEROF(copied_map_file_path), cache_file_copy_globals.copying_map_file_path);

			s_cache_copy_request old_request = cache_file_copy_globals.current_request;
			short scenario_type = cache_file_copy_globals.copy_file_header.scenario_type;

			cache_file_copy_release_buffer();

			cache_file_copy_globals.dest_file_handle.handle = NULL;
			csmemset(&cache_file_copy_globals.copy_file_header, 0, sizeof(cache_file_copy_globals.copy_file_header));
			csmemset(&cache_file_copy_globals.current_request, 0, sizeof(cache_file_copy_globals.current_request));
			cache_file_copy_globals.copying_map_file_path.clear();
			invalidate_file_handle(&cache_file_copy_globals.source_file_handle);

			switch (cache_file_copy_globals.finish_reason)
			{
			case _cache_copy_finish_reason_copied:
				{
					size_t converted_count;
					wchar_t temporary_wide_path[260];
					wchar_t copied_wide_path[260];

					mbstowcs_s(&converted_count, temporary_wide_path, NUMBEROF(temporary_wide_path), cache_file_copy_globals.file_path, 260);
					mbstowcs_s(&converted_count, copied_wide_path, NUMBEROF(copied_wide_path), copied_map_file_path, 260);

					g_tnp_cache_engine.file_copy_done();
					g_tnp_cache_engine.move_file(temporary_wide_path, copied_wide_path);

					switch (scenario_type)
					{
					case _scenario_type_main_menu:
						shared_map_file_open(_shared_map_file_ui, copied_map_file_path);
						break;

					case _scenario_type_multiplayer_shared:
						shared_map_file_open(_shared_map_file_multiplayer, copied_map_file_path);
						break;

					case _scenario_type_single_player_shared:
						shared_map_file_open(_shared_map_file_single_player, copied_map_file_path);
						break;
					}

					cache_file_map_clear_failure(old_request.map_name);
				}
				break;

			case _cache_copy_finish_reason_failed:
				cache_files_copy_map(old_request.map_name, old_request.action);
				break;
			}

			next_state = _cache_copy_state_idle;
		}
		break;

	default:
		match_unreachable(THIS_FILE, 2114);
		break;
	}

	if (success)
	{
		cache_file_copy_globals.copy_state = next_state;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("map copy failed (map %s state %d %s)", cache_file_copy_globals.copying_map_file_path.get_string(), cache_file_copy_globals.copy_state, cache_file_get_copy_state_string()));

		cache_file_map_has_failed(cache_file_copy_globals.copying_map_file_path);

		error(_error_silent, "cache_file_copy_do_action: failed");
		error(_error_silent, "    (state %d %s)", cache_file_copy_globals.copy_state, cache_file_get_copy_state_string());

		cache_file_copy_globals.copy_state = _cache_copy_state_halt;
		cache_file_copy_globals.finish_reason = _cache_copy_finish_reason_failed;
	}

	return success;
}

void cache_files_copy_do_work(void)
{
	if (cache_file_copy_globals.copy_task_is_done)
	{
		cache_file_copy_do_action();
	}

	if (display_precache_progress)
	{
		real progress = 0.0f;
		bool copying = cache_files_copy_in_progress_internal(&progress);

		if (copying)
		{
			if (current_cache_file_request())
			{
				status_printf("copying %s", cache_file_copy_globals.current_request.map_name.get_string());
			}

			status_printf("copy state = %s", cache_file_get_copy_state_string());

			if (pending_cache_file_request())
			{
				status_printf("pending %s", cache_file_copy_globals.pending_request.map_name.get_string());
			}

			status_printf("copy progress = %.2f%%", progress * 100.0f);
			status_printf("buffer size = %dk", cache_file_copy_globals.buffer_size / 1024);
		}
	}
}

static void cache_file_map_has_failed(char const *map_name)
{
	c_static_string<256> canonical_map_name;
	s_failed_map *failure = NULL;

	canonicalize_map_path(map_name, &canonical_map_name);

	failure = find_failed_map(canonical_map_name);
	if (failure == NULL)
	{
		for (long failed_index = 0; failed_index < NUMBEROF(cache_file_globals.failed_maps); failed_index++)
		{
			s_failed_map *current_failure = &cache_file_globals.failed_maps[failed_index];

			if (current_failure->map_name[0] == '\0')
			{
				failure = current_failure;
				break;
			}

			if (failure == NULL)
			{
				failure = current_failure;
			}
			else if (current_failure->time_in_milliseconds < failure->time_in_milliseconds)
			{
				failure = current_failure;
			}
		}

		if (failure != NULL)
		{
			failure->map_name = canonical_map_name;
			failure->count = 0;
		}
	}

	if (failure != NULL)
	{
		failure->time_in_milliseconds = system_milliseconds();
		failure->count++;
	}
}

static void cache_file_map_clear_failure(char const *map_name)
{
	s_failed_map *failure = find_failed_map(map_name);

	if (failure != NULL)
	{
		csmemset(failure, 0, sizeof(s_failed_map));
	}
}

static char const *cache_file_get_copy_state_string(void)
{
	char const *result = "";

	switch (cache_file_copy_globals.copy_state)
	{
	case _cache_copy_state_idle:
		result = "idle";
		break;

	case _cache_copy_state_create_source_file:
		result = "create_source_file";
		break;

	case _cache_copy_state_verify_create_source_file:
		result = "verify_create_source_file";
		break;

	case _cache_copy_state_read_dvd_header:
		result = "read_dvd_header";
		break;

	case _cache_copy_state_verify_read_dvd_header:
		result = "verify_read_dvd_header";
		break;

	case _cache_copy_state_get_dvd_file_size:
		result = "get_dvd_file_size";
		break;

	case _cache_copy_state_verify_get_dvd_file_size:
		result = "verify_get_dvd_file_size";
		break;

	case _cache_copy_state_create_dest_temp_file:
		result = "create_dest_temp_file";
		break;

	case _cache_copy_state_verify_create_dest_temp_file:
		result = "verify_create_dest_temp_file";
		break;

	case _cache_copy_state_start_copying_map_data:
		result = "start_copying_map_data";
		break;

	case _cache_copy_state_copy_map_data:
		result = "copy_map_data";
		break;

	case _cache_copy_state_verify_copy_map_data:
		result = "verify_copy_map_data";
		break;

	case _cache_copy_state_write_header:
		result = "write_header";
		break;

	case _cache_copy_state_verify_write_header:
		result = "verify_write_header";
		break;

	case _cache_copy_state_mark_file_as_loaded:
		result = "mark_file_as_loaded";
		break;

	case _cache_copy_state_halt:
		result = "halt";
		break;

	case _cache_copy_state_close_source_file:
		result = "close_source_file";
		break;

	case _cache_copy_state_close_dest_file:
		result = "close_dest_file";
		break;

	case _cache_copy_state_finish:
		result = "finish";
		break;
	}

	return result;
}

static bool cache_files_copy_in_progress_internal(real *out_progress)
{
	bool copy_in_progress = false;
	real progress = 0.0f;

	if (cache_file_copy_globals.copy_state != _cache_copy_state_idle)
	{
		if (cache_file_copy_globals.copy_state < _cache_copy_state_copy_map_data)
		{
			progress = 0.0f;
		}
		else if (cache_file_copy_globals.copy_state > _cache_copy_state_verify_copy_map_data)
		{
			progress = 1.0f;
		}
		else if (cache_file_copy_globals.source_file_size > 0)
		{
			progress = ((real)cache_file_copy_globals.total_copy_bytes_transferred) / ((real)cache_file_copy_globals.source_file_size);
		}

		copy_in_progress = true;
	}
	else if (pending_cache_file_request())
	{
		progress = 0.0f;
		copy_in_progress = true;
	}

	progress = PIN(progress, 0.0f, 1.0f);

	if (out_progress != NULL)
	{
		*out_progress = progress;
	}

	return copy_in_progress;
}

bool cache_files_copy_in_progress(void)
{
	bool copy_in_progress = cache_files_copy_in_progress_internal(NULL);

	return copy_in_progress;
}

real cache_files_individual_map_progress(char const *map_name)
{
	real progress = 0.0f;
	e_cache_file_status status = cache_files_get_file_status(map_name);

	if (status == _cache_file_loaded)
	{
		progress = 1.0f;
	}
	else if (status == _cache_file_loading)
	{
		if (map_names_are_equal(cache_file_copy_globals.copying_map_file_path, map_name))
		{
			cache_files_copy_in_progress_internal(&progress);
		}
	}
	else
	{
		progress = 0.0f;
	}

	return progress;
}

static bool cache_files_copy_halting(void)
{
	bool halting = cache_file_copy_globals.copy_state >= _cache_copy_state_halt;

	return halting;
}

void cache_files_copy_halt(void)
{
	if (cache_file_copy_globals.copy_state != _cache_copy_state_idle)
	{
		if (!cache_files_copy_halting())
		{
			cache_file_copy_globals.finish_reason = _cache_copy_finish_reason_canceled;
			cache_file_copy_globals.copy_state = _cache_copy_state_halt;
		}
	}
}

static e_shared_map_file_index shared_map_file_get_index(e_shared_resource_database_type shared_type)
{
	e_shared_map_file_index result = k_no_shared_map_file_index;

	switch (shared_type)
	{
	case _shared_resource_database_type_ui:
		result = _shared_map_file_ui;
		break;

	case _shared_resource_database_type_multiplayer:
		result = _shared_map_file_multiplayer;
		break;

	case _shared_resource_database_type_single_player:
		result = _shared_map_file_single_player;
		break;
	}

	return result;
}

static HANDLE cache_file_create_handle(char const *path)
{
	return CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
}

/* reads the geometry that every frame of the map needs in one piece */
static bool cache_file_load_geometry(s_file_handle file_handle, s_cache_file_header const *header, void *geometry_data, s_file_extent *geometry_extent)
{
	match_assert(THIS_FILE, 2347, geometry_data);
	match_assert(THIS_FILE, 2348, geometry_extent);
	match_assert(THIS_FILE, 2349, header->geometry_data_size<=k_current_map_geometry_max_size);

	geometry_extent->offset = NONE;
	geometry_extent->size = 0;

	if (header->geometry_data_size > k_current_map_geometry_max_size)
	{
		return false;
	}

	if (header->geometry_data_offset != NONE && header->geometry_data_size > 0)
	{
		unsigned long bytes_read;

		if (!read_file_overlapped_blocking(file_handle.handle, geometry_data, header->geometry_data_size, &bytes_read, header->geometry_data_offset) || bytes_read != header->geometry_data_size)
		{
			return false;
		}

		geometry_extent->offset = header->geometry_data_offset;
		geometry_extent->size = bytes_read;
	}

	return true;
}

static void shared_map_file_open(e_shared_map_file_index shared_map_file_index, char const *path)
{
	if (cache_file_globals.shared_map_files[shared_map_file_index].handle != NULL && file_handle_is_valid(cache_file_globals.shared_map_files[shared_map_file_index]))
	{
		CloseHandle(cache_file_globals.shared_map_files[shared_map_file_index].handle);
		invalidate_file_handle(&cache_file_globals.shared_map_files[shared_map_file_index]);
	}

	if (cache_file_globals.shared_map_geometry[shared_map_file_index] != NULL)
	{
		VirtualFree(cache_file_globals.shared_map_geometry[shared_map_file_index], 0, MEM_RELEASE);
		cache_file_globals.shared_map_geometry[shared_map_file_index] = NULL;
		cache_file_globals.shared_map_geometry_extents[shared_map_file_index].offset = NONE;
		cache_file_globals.shared_map_geometry_extents[shared_map_file_index].size = 0;
	}

	HANDLE file = cache_file_create_handle(path);

	cache_file_globals.shared_map_files[shared_map_file_index].handle = file;
	if (file != INVALID_HANDLE_VALUE)
	{
		unsigned long bytes_read = 0;

		if (!read_file_overlapped_blocking(file, &cache_file_globals.shared_map_headers[shared_map_file_index], sizeof(s_cache_file_header), &bytes_read, 0))
		{
			invalidate_file_handle(&cache_file_globals.shared_map_files[shared_map_file_index]);
			CloseHandle(file);

			return;
		}

		if (bytes_read != sizeof(s_cache_file_header))
		{
			invalidate_file_handle(&cache_file_globals.shared_map_files[shared_map_file_index]);
			CloseHandle(file);

			return;
		}

		long geometry_data_offset = cache_file_globals.shared_map_headers[shared_map_file_index].geometry_data_offset;
		long geometry_data_size = cache_file_globals.shared_map_headers[shared_map_file_index].geometry_data_size;

		cache_file_globals.shared_map_geometry_extents[shared_map_file_index].offset = NONE;
		cache_file_globals.shared_map_geometry_extents[shared_map_file_index].size = 0;

		if (geometry_data_offset != NONE && geometry_data_size != 0)
		{
			long allocation_size = geometry_data_size;

			if ((allocation_size & (k_shared_map_geometry_alignment - 1)) != 0)
			{
				allocation_size = (allocation_size | (k_shared_map_geometry_alignment - 1)) + 1;
			}

			cache_file_globals.shared_map_geometry[shared_map_file_index] = VirtualAlloc(NULL, allocation_size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
			if (cache_file_globals.shared_map_geometry[shared_map_file_index] == NULL)
			{
				error(_error_silent, "VirtualAlloc failed to allocate %d bytes for '%s' geometry data", allocation_size, path);
				invalidate_file_handle(&cache_file_globals.shared_map_files[shared_map_file_index]);
				CloseHandle(file);

				return;
			}

			if (!read_file_overlapped_blocking(file, cache_file_globals.shared_map_geometry[shared_map_file_index], geometry_data_size, &bytes_read, geometry_data_offset))
			{
				invalidate_file_handle(&cache_file_globals.shared_map_files[shared_map_file_index]);
				CloseHandle(file);
				VirtualFree(cache_file_globals.shared_map_geometry[shared_map_file_index], 0, MEM_RELEASE);
				cache_file_globals.shared_map_geometry[shared_map_file_index] = NULL;

				return;
			}

			if (bytes_read != geometry_data_size)
			{
				invalidate_file_handle(&cache_file_globals.shared_map_files[shared_map_file_index]);
				CloseHandle(file);
				VirtualFree(cache_file_globals.shared_map_geometry[shared_map_file_index], 0, MEM_RELEASE);
				cache_file_globals.shared_map_geometry[shared_map_file_index] = NULL;

				return;
			}

			cache_file_globals.shared_map_geometry_extents[shared_map_file_index].offset = geometry_data_offset;
			cache_file_globals.shared_map_geometry_extents[shared_map_file_index].size = geometry_data_size;
		}
	}
}

static bool shared_map_files_open(void)
{
	shared_map_file_open(_shared_map_file_multiplayer, "maps\\shared.map");
	shared_map_file_open(_shared_map_file_single_player, "maps\\single_player_shared.map");
	shared_map_file_open(_shared_map_file_ui, "maps\\mainmenu.map");

	return file_handle_is_valid(cache_file_globals.shared_map_files[_shared_map_file_ui]);
}

long cache_file_round_up_read_size(long size)
{
	long rounded_size = size;

	if ((size & (CACHE_FILE_PAGE_SIZE - 1)) != 0)
	{
		rounded_size = (size | (CACHE_FILE_PAGE_SIZE - 1)) + 1;
	}

	return rounded_size;
}

void canonicalize_map_path(char const *source, c_static_string<256> *out_destination)
{
	char const *stripped_source = tag_name_strip_path(source);
	char map_name[256];

	copy_and_strip_suffix(stripped_source, map_name);
	out_destination->print("maps\\%s.map", map_name);
}

static void copy_and_strip_suffix(char const *source, char *destination)
{
	csstrtok_data token_data;

	csstrnzcpy(destination, source, 256);
	csstrtok(destination, ".", true, &token_data);
	csstrnlwr(destination, 256);
}

static bool map_names_are_equal(char const *name1, char const *name2)
{
	bool equal = false;
	c_static_string<256> canonical_name_1;
	c_static_string<256> canonical_name_2;

	canonicalize_map_path(name1, &canonical_name_1);
	canonicalize_map_path(name2, &canonical_name_2);

	if (strcmp(canonical_name_1, canonical_name_2) == 0)
	{
		equal = true;
	}

	return equal;
}

/* False if the map of the running game has been copied and is not the one whose patches the game knows. The name is a guess. */
static bool cache_file_copy_checksum_is_valid(void)
{
	bool valid = true;

	if (game_in_progress())
	{
		e_map_id map_id = network_session_interface_get_current_map_id();

		if (map_id != NONE && multiplayer_map_is_new(map_id) && !cache_file_copy_globals.copy_file_header.path.is_empty())
		{
			char const *path = levels_get_path(_campaign_id_none, map_id);
			c_static_string<260> map_name;

			if (path != NULL)
			{
				map_name.print("%s.map", path);

				if (!map_name.is_empty()
					&& csstricmp(map_name, cache_file_copy_globals.copy_file_header.path) == 0
					&& !levels_patch_checksum_matches(map_id, cache_file_copy_globals.running_realtime_checksum))
				{
					valid = false;
				}
			}
		}
	}

	return valid;
}

#endif // TAG_BUILD

#ifdef TAG_BUILD

/* ---------- constants */

#define TEMPORARY_CACHE_FILE_NAME L"temporary uncompressed cache file.bin"

enum
{
	CACHE_FILE_PAGE_SIZE = 512,
	CACHE_FILE_PAGE_SIZE_MASK = CACHE_FILE_PAGE_SIZE - 1,

	k_realtime_checksum_buffer_size = 0x100000
};

/* ---------- prototypes */

static bool build_cache_file_realtime_checksum(HANDLE file, s_cache_file_header *header);
static void build_cache_file_error(wchar_t const *message);
static bool build_cache_file_write(void const *buffer, unsigned long buffer_size, long *file_offset);
static void copy_and_strip_suffix(char const *source, char *destination);

/* ---------- globals */

static struct
{
	bool building;
	wchar_t scenario_name[256];
	unsigned long checksum;
	HANDLE file;
	long file_size;
} build_cache_file_globals;

/* ---------- code */

/* The name is a guess. */
wchar_t const *build_cache_file_get_temporary_path(void)
{
	static wchar_t temporary_path[MAX_PATH];

	csnzprintf(temporary_path, NUMBEROF(temporary_path), L"%s\\maps\\", architect_root_directory());
	if (!PathFileExistsW(temporary_path))
	{
		SHCreateDirectoryExW(NULL, temporary_path, NULL);
	}
	wcscat_s(temporary_path, NUMBEROF(temporary_path), TEMPORARY_CACHE_FILE_NAME);

	return temporary_path;
}

bool build_cache_file_begin(wchar_t const *scenario_name)
{
	bool success = false;
	HANDLE file;

	match_assert(THIS_FILE, 2554, !build_cache_file_globals.building);

	file = CreateFileW(build_cache_file_get_temporary_path(), GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

	if (file != INVALID_HANDLE_VALUE)
	{
		byte default_header[sizeof(s_cache_file_header)];

		build_cache_file_globals.building = true;
		build_cache_file_globals.file_size = 0;
		build_cache_file_globals.file = file;
		crc_new(&build_cache_file_globals.checksum);
		csstrnzcpy(build_cache_file_globals.scenario_name, scenario_name, NUMBEROF(build_cache_file_globals.scenario_name));

		/* the header is written at the end, when everything in it is known */
		csmemset(default_header, NONE, sizeof(default_header));
		build_cache_file_write(default_header, sizeof(default_header), NULL);

		success = true;
	}
	else
	{
		build_cache_file_error(c_string_resource(2570).c_str());
	}

	return success;
}

bool build_cache_file_add_resource(void const *buffer, long buffer_size, long *file_offset)
{
	match_assert(THIS_FILE, 2598, build_cache_file_globals.building);

	crc_checksum_buffer(&build_cache_file_globals.checksum, buffer, buffer_size);

	return build_cache_file_write(buffer, buffer_size, file_offset);
}

/* The name is a guess. */
long build_cache_file_get_offset(void)
{
	return build_cache_file_globals.file_size;
}

void build_cache_file_cancel(void)
{
	if (build_cache_file_globals.building)
	{
		CloseHandle(build_cache_file_globals.file);
		DeleteFileW(build_cache_file_get_temporary_path());
		build_cache_file_globals.building = false;
	}
}

bool build_cache_file_end(s_cache_file_header *header)
{
	bool success = false;

	match_assert(THIS_FILE, 2638, build_cache_file_globals.building);

	success = build_cache_file_realtime_checksum(build_cache_file_globals.file, header);
	if (success)
	{
		success = false;
		if (SetFilePointer(build_cache_file_globals.file, 0, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER)
		{
			if (build_cache_file_write(header, sizeof(s_cache_file_header), NULL))
			{
				wchar_t compressed_path[256];

				CloseHandle(build_cache_file_globals.file);
				cache_file_get_path(build_cache_file_globals.scenario_name, compressed_path, NUMBEROF(compressed_path));
				success = MoveFileExW(build_cache_file_get_temporary_path(), compressed_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED) != FALSE;
			}
		}
		else
		{
			build_cache_file_error(c_string_resource(2571).c_str());
		}
	}

	return success;
}

long build_cache_file_size(void)
{
	return GetFileSize(build_cache_file_globals.file, NULL);
}

unsigned long build_cache_file_checksum(void)
{
	return build_cache_file_globals.checksum;
}

static bool build_cache_file_realtime_checksum(HANDLE file, s_cache_file_header *header)
{
	unsigned long checksum = 0;
	char *readbuf = (char *)system_malloc(k_realtime_checksum_buffer_size);
	bool success = false;
	unsigned long bytes_read = 1;
	BOOL read_success = TRUE;

	match_malloc_assert(THIS_FILE, 2700, (readbuf != 0) && ((unsigned int)readbuf % 8 == 0));

	if (SetFilePointer(file, sizeof(s_cache_file_header), NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER)
	{
		system_free(readbuf);

		return success;
	}

	while (bytes_read > 0 && read_success)
	{
		read_success = ReadFile(file, readbuf, k_realtime_checksum_buffer_size, &bytes_read, NULL);
		if (!read_success || bytes_read == 0)
		{
			break;
		}

		checksum ^= compute_realtime_checksum(readbuf, bytes_read);
	}

	if (read_success)
	{
		success = true;
	}

	system_free(readbuf);
	wprintf(c_string_resource(2572).c_str(), checksum);
	header->realtime_checksum = checksum;

	return success;
}

static bool build_cache_file_write(void const *buffer, unsigned long buffer_size, long *file_offset)
{
	bool success = false;
	byte pad[CACHE_FILE_PAGE_SIZE];
	unsigned long pad_size = (CACHE_FILE_PAGE_SIZE - (buffer_size & CACHE_FILE_PAGE_SIZE_MASK)) & CACHE_FILE_PAGE_SIZE_MASK;
	unsigned long bytes_written;

	match_assert(THIS_FILE, 2741, pad_size>=0 && pad_size<=CACHE_FILE_PAGE_SIZE);
	match_assert(THIS_FILE, 2742, ((buffer_size+pad_size)&CACHE_FILE_PAGE_SIZE_MASK)==0);

	csmemset(pad, 0, pad_size);

	if (WriteFile(build_cache_file_globals.file, buffer, buffer_size, &bytes_written, NULL) && bytes_written == buffer_size
		&& WriteFile(build_cache_file_globals.file, pad, pad_size, &bytes_written, NULL) && bytes_written == pad_size)
	{
		if (file_offset)
		{
			*file_offset = build_cache_file_globals.file_size;
		}

		build_cache_file_globals.file_size += buffer_size + pad_size;
		success = true;
	}
	else
	{
		build_cache_file_error(c_string_resource(2573).c_str());
	}

	return success;
}

static void build_cache_file_error(wchar_t const *message)
{
	error(_error_silent, c_string_resource(2574).c_str(), message, GetLastError());
	SetLastError(ERROR_SUCCESS);
}

/* There are no map files: everything is read from the tag at once. */
long cache_file_read_ex(long tag_index, long offset, long size, void *buffer, long volatile *bytes_read, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority, long unused)
{
	long task_id = NONE;

	match_assert(THIS_FILE, 2799, buffer);
	match_assert(THIS_FILE, 2800, tag_index!=NONE);
	match_assert(THIS_FILE, 2801, offset>=0 && size>=0);
	match_assert(THIS_FILE, 2802, completion_flag_reference);

	if (bytes_read)
	{
		*bytes_read = 0;
	}

	if (tag_file_open(tag_get_group_tag(tag_index), tag_get_name(tag_index), NULL, NULL, false, NULL))
	{
		tag_file_read(offset, size, false, buffer);
		tag_files_flush();
		*completion_flag_reference = true;

		if (bytes_read)
		{
			*bytes_read = size;
		}
	}

	return task_id;
}

long cache_file_read(long tag_index, long offset, long size, void *buffer, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority)
{
	return cache_file_read_ex(tag_index, offset, size, buffer, NULL, completion_flag_reference, category, priority, 0);
}

long cache_file_round_up_read_size(long size)
{
	long rounded_size = size;

	return rounded_size;
}

void canonicalize_map_path(char const *source, c_static_string<256> *out_destination)
{
	char const *stripped_source = tag_name_strip_path(source);
	char buffer[256];

	copy_and_strip_suffix(stripped_source, buffer);
	out_destination->print("maps\\%s.map", buffer);
}

static void copy_and_strip_suffix(char const *source, char *destination)
{
	csstrtok_data strtok_data;

	csstrnzcpy(destination, source, 256);
	csstrtok(destination, ".", true, &strtok_data);
	csstrnlwr(destination, 256);
}

#endif // TAG_BUILD

long cache_file_get_maximum_size(e_scenario_type scenario_type)
{
	long maximum_size = 0;

	switch (scenario_type)
	{
	case _scenario_type_multiplayer:
		maximum_size = k_cache_file_multiplayer_maximum_size;
		break;

	case _scenario_type_solo:
		maximum_size = k_cache_file_single_player_maximum_size;
		break;

	case _scenario_type_main_menu:
		maximum_size = k_cache_file_ui_maximum_size;
		break;

	case _scenario_type_multiplayer_shared:
		maximum_size = k_cache_file_multiplayer_shared_maximum_size;
		break;

	case _scenario_type_single_player_shared:
		maximum_size = k_cache_file_single_player_shared_maximum_size;
		break;

	default:
		match_halt(THIS_FILE, 2953);
		break;
	}

	return maximum_size;
}

#ifndef TAG_BUILD

static e_async_completion map_file_hash_callback(s_async_task *in_task)
{
	s_map_file_hash_data *data = ((s_map_file_hash_task *)in_task)->data;

	data->success = crypto_hash_file_handle(data->file, data->hash);
	if (!data->success)
	{
		error(_error_silent, "cache_file_async_map: failed to hash map");
	}

	data->done = true;

	return _async_completion_done;
}

#endif
