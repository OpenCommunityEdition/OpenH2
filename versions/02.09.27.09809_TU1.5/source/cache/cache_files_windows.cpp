/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files_windows.h"
#include "cache/texture_cache.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "game/game.h"
#include "game/multiplayer_game_hopper.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/levels.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "shell/shell.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"

#ifdef OPENH2_NATIVE
/* port: use the mounted disc, utility slots and desktop thread services. */
#include "cseries/threads.h"
#include "xbox/async.h"
#include "xbox/files.h"
using namespace xbox;
static auto const SwitchToThread = switch_to_thread;
#else
#include <xtl.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\cache\\cache_files_windows.cpp"

#define PRIMARY_UTILITY_DRIVE_ROOT "z:\\"
#define SECONDARY_UTILITY_DRIVE_ROOT "n:\\"

enum
{
	CACHE_FILE_PAGE_SIZE = 512,

	k_maximum_cached_map_files_count = 20,
	k_maximum_failed_maps_count = 8,
	k_maximum_cache_file_copy_failures = 3,
	k_find_free_map_warning_milliseconds = 30000
};

enum
{
	k_cache_file_single_player_maximum_size = 0x11800000,
	k_cache_file_multiplayer_maximum_size = 0x5000000,
	k_cache_file_ui_maximum_size = 0x5000000,
	k_cache_file_multiplayer_shared_maximum_size = 0xB400000,
	k_cache_file_single_player_shared_maximum_size = 0x20800000
};

/* The first two are on the primary utility drive, the others on the secondary one. */
enum e_map_file_index
{
	k_first_cached_map_file = 0,

	_first_primary_utility_drive_cached_map_file = 0,
	_first_multiplayer_shared_cached_map_file = 0,
	_last_multiplayer_shared_cached_map_file = 0,
	_first_single_player_shared_cached_map_file = 1,
	_last_single_player_shared_cached_map_file = 1,
	_last_primary_utility_drive_cached_map_file = 1,

	_first_secondary_utility_drive_cached_map_file = 2,
	_first_ui_cached_map_file = 2,
	_last_ui_cached_map_file = 2,
	_first_multiplayer_cached_map_file = 3,
	_last_multiplayer_cached_map_file = 3,
	_first_single_player_cached_map_file = 4,
	_last_single_player_cached_map_file = 5,
	_last_secondary_utility_drive_cached_map_file = 5,

	k_cached_map_files_count = 6,
	k_no_cached_map_file_index = NONE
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
	_cache_copy_state_find_free_map_and_clear_header,
	_cache_copy_state_verify_find_free_map_and_clear_header,
	_cache_copy_state_flush_clear_header,
	_cache_copy_state_start_copying_map_data,
	_cache_copy_state_copy_map_data,
	_cache_copy_state_verify_copy_map_data,
	_cache_copy_state_flush_after_copy,
	_cache_copy_state_write_header,
	_cache_copy_state_verify_write_header,
	_cache_copy_state_mark_file_as_loaded,
	_cache_copy_state_halt,
	_cache_copy_state_close_source_file,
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

struct s_map_file_table
{
	e_map_file_index map_file_index_start;
	e_map_file_index map_file_index_end;
	unsigned long size;
};

struct s_cached_map_file
{
	s_file_handle handle;
	s_cache_file_header header;
};

struct s_failed_map
{
	c_static_string<256> map_name;
	long time_in_milliseconds;
	long count;
};

struct s_cache_file_globals
{
	s_cached_map_file cached_map_files[k_cached_map_files_count];
	e_map_file_index open_map_file_index;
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
	e_map_file_index copying_to_map_file_index;
	s_file_handle source_file_handle;
	void *buffer;
	long buffer_size;
	bool release_buffer;
	c_static_string<256> copying_map_file_path;
	s_cache_copy_request current_request;
	s_cache_copy_request pending_request;
	unsigned long running_realtime_checksum;
};

inline e_map_file_index &operator++(e_map_file_index &value)
{
	value = (e_map_file_index)(value + 1);

	return value;
}

inline ENUM_POSTFIX_INCREMENT(e_map_file_index)

/* ---------- prototypes */

static void cache_requests_flush(void);
static void cache_files_delete_if_language_has_changed(void);
static void cache_files_delete_all(void);
static void cached_map_files_delete(e_map_file_index start_map_file_index, e_map_file_index final_map_file_index);
static void cache_files_delete_if_build_number_has_changed(void);
static void cached_map_files_open_all(void);
static bool cache_file_read_header_from_dvd(char const *map_name, s_cache_file_header *header);
static bool pending_cache_file_request(void);
static bool current_cache_file_request(void);
static e_cache_file_load_action cache_files_get_current_load_action(char const *map_name);
static e_cache_file_load_action cache_files_get_pending_load_action(char const *map_name);
static bool cache_files_has_map_terminal_failure(char const *map_name);
static long cache_file_get_failed_count(char const *map_name);
static s_failed_map *find_failed_map(char const *map_name);
static bool cache_file_copy_do_action(void);
static void cache_file_copy_allocate_buffer(long desired_buffer_size);
static void cache_file_copy_release_buffer(void);
static void cache_file_map_has_failed(char const *map_name);
static void cache_file_map_clear_failure(char const *map_name);
static char const *cache_file_get_copy_state_string(void);
static bool cache_files_copy_in_progress_internal(real *out_progress);
static bool cache_files_copy_halting(void);
static bool cached_map_file_read_header(e_map_file_index map_file_index);
static bool cache_map_file_is_loaded(e_map_file_index map_file_index);
static e_map_file_index cached_map_files_find_map(char const *path);
static e_map_file_index cached_map_files_find_free_map(long size, short scenario_type);
static bool new_slot_is_better_fit(e_map_file_index current_slot_index, e_map_file_index new_slot_index);
static s_cached_map_file *cached_map_file_get(e_map_file_index map_file_index);
static s_cached_map_file *cached_map_file_get_shared(e_shared_resource_database_type shared_type);
static e_map_file_index cached_map_file_get_shared_index(e_shared_resource_database_type shared_type);
static s_file_handle cached_map_file_get_handle(e_map_file_index map_file_index);
static unsigned long cached_map_file_get_size(e_map_file_index map_file_index);
static s_map_file_table const *find_map_file_table_entry(e_map_file_index map_file_index);
static void cached_map_file_get_path_explicit_drive(e_map_file_index map_file_index, char const *root, char *path, unsigned int count);
static void cached_map_file_get_path(e_map_file_index map_file_index, char *path, unsigned int count);
static void canonicalize_map_path(char const *source, c_static_string<256> *out_destination);
static void copy_and_strip_suffix(char const *source, char *destination);
static bool map_names_are_equal(char const *name1, char const *name2);
static bool cache_file_verify_downloaded_map_checksum(void);

/* ---------- globals */

bool display_precache_progress = false;
bool g_log_precache_progress = false;

static s_map_file_table const g_map_file_table[] =
{
	{ _first_ui_cached_map_file, _last_ui_cached_map_file, k_cache_file_ui_maximum_size },
	{ _first_multiplayer_shared_cached_map_file, _last_multiplayer_shared_cached_map_file, k_cache_file_multiplayer_shared_maximum_size },
	{ _first_single_player_shared_cached_map_file, _last_single_player_shared_cached_map_file, k_cache_file_single_player_shared_maximum_size },
	{ _first_multiplayer_cached_map_file, _last_multiplayer_cached_map_file, k_cache_file_multiplayer_maximum_size },
	{ _first_single_player_cached_map_file, _last_single_player_cached_map_file, k_cache_file_single_player_maximum_size }
};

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

void cache_files_initialize(void)
{
	csmemset(&cache_file_globals, 0, sizeof(cache_file_globals));
	csmemset(&cache_file_copy_globals, 0, sizeof(cache_file_copy_globals));

	cache_file_globals.open_map_file_index = k_no_cached_map_file_index;

	cache_file_copy_globals.copy_task_is_done = true;
	cache_file_copy_globals.copy_task_id = NONE;
	cache_file_copy_globals.copying_to_map_file_index = k_no_cached_map_file_index;

	cache_files_delete_if_language_has_changed();
	cache_files_delete_if_build_number_has_changed();
	cached_map_files_open_all();

	system_debug_memory_internal("after cached_map_files_open_all()", THIS_FILE, 323);
}

void cache_files_dispose(void)
{
	match_assert(THIS_FILE, 331, cache_file_globals.open_map_file_index==NONE);
}

bool cache_file_open(char const *scenario_name, void *void_header)
{
	s_cache_file_header *header = (s_cache_file_header *)void_header;
	e_map_file_index map_file_index = cached_map_files_find_map(scenario_name);

	match_assert(THIS_FILE, 343, scenario_name);
	match_assert(THIS_FILE, 344, header);
	match_assert(THIS_FILE, 346, cache_file_globals.open_map_file_index==NONE);
	match_assert(THIS_FILE, 347, map_file_index!=NONE);

	cache_file_globals.open_map_file_index = map_file_index;

	{
		s_cached_map_file *map_file = cached_map_file_get(map_file_index);

		csmemcpy(header, &map_file->header, sizeof(map_file->header));
	}

	return true;
}

void cache_file_close(void)
{
	if (cache_file_globals.open_map_file_index != k_no_cached_map_file_index)
	{
		cache_requests_flush();
		cache_file_globals.open_map_file_index = k_no_cached_map_file_index;
	}
}

long cache_file_read_ex(long tag_index, long offset, long size, void *buffer, long volatile *bytes_read, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority)
{
	s_file_handle handle = cached_map_file_get_handle(cache_file_globals.open_map_file_index);

	match_vassert(THIS_FILE, 390, (offset & (CACHE_FILE_PAGE_SIZE - 1)) == 0, "offset must be positive multiple of CACHE_FILE_PAGE_SIZE when reading from the cache");
	match_vassert(THIS_FILE, 391, (size & (CACHE_FILE_PAGE_SIZE - 1)) == 0, "size must be positive multiple of CACHE_FILE_PAGE_SIZE when reading from the cache");

	{
		e_shared_resource_database_type database_type = cache_file_offset_get_shared_type(offset);

		switch (database_type)
		{
		case _shared_resource_database_type_ui:
			handle = cached_map_file_get_handle(_first_ui_cached_map_file);
			break;

		case _shared_resource_database_type_multiplayer:
			handle = cached_map_file_get_handle(_first_multiplayer_shared_cached_map_file);
			break;

		case _shared_resource_database_type_single_player:
			handle = cached_map_file_get_handle(_first_single_player_shared_cached_map_file);
			break;

		default:
			match_assert(THIS_FILE, 412, database_type == _shared_resource_database_type_none);
			break;
		}
	}

	offset = cache_file_offset_make_not_shared(offset);

	long task_id = async_read_position(handle, buffer, size, offset, category, priority, bytes_read, completion_flag_reference);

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
	match_assert(THIS_FILE, 485, cache_file_globals.open_map_file_index!=NONE);

	cache_file_block_until_not_busy();
}

static void cache_files_delete_if_language_has_changed(void)
{
	e_language current_language = get_current_language();
	e_language last_language = global_preferences_get_last_language();

	if (last_language != current_language)
	{
		cache_files_delete_all();
		global_preferences_set_last_language(current_language);
	}
}

static void cache_files_delete_all(void)
{
	cached_map_files_delete(k_first_cached_map_file, k_cached_map_files_count);
}

static void cached_map_files_delete(e_map_file_index start_map_file_index, e_map_file_index final_map_file_index)
{
	for (e_map_file_index map_file_index = start_map_file_index; map_file_index < final_map_file_index; ++map_file_index)
	{
		char path[256];

		cached_map_file_get_path_explicit_drive(map_file_index, PRIMARY_UTILITY_DRIVE_ROOT, path, NUMBEROF(path));
		DeleteFileA(path);

		cached_map_file_get_path_explicit_drive(map_file_index, SECONDARY_UTILITY_DRIVE_ROOT, path, NUMBEROF(path));
		DeleteFileA(path);
	}

	SetLastError(ERROR_SUCCESS);
}

static void cache_files_delete_if_build_number_has_changed(void)
{
	long current_build_number = BUILD_NUMBER;

	if (current_build_number != global_preferences_get_build_number())
	{
		cache_files_delete_all();
		global_preferences_set_build_number(current_build_number);
	}
}

static void cached_map_files_open_all(void)
{
	bool no_rotten_cache_files = true;
	c_static_array<bool, k_shared_resource_database_type_count> shared_files_valid;

	shared_files_valid.set_all(true);
	cached_map_files_delete(k_cached_map_files_count, (e_map_file_index)k_maximum_cached_map_files_count);

	for (e_map_file_index map_file_index = k_first_cached_map_file; map_file_index < k_cached_map_files_count; map_file_index++)
	{
		s_cached_map_file *map_file = cached_map_file_get(map_file_index);
		bool map_file_opened = false;
		bool valid = false;
		char path[256];
		bool volatile success;
		bool volatile done;

		cached_map_file_get_path(map_file_index, path, NUMBEROF(path));

		unsigned long desired_size = cached_map_file_get_size(map_file_index);

		async_create_file(path, FLAG(_permission_read_bit) | FLAG(_permission_write_bit), _open_disposition_open_always,
			FLAG(_file_flag_no_buffering_bit), _async_category_none, _async_priority_blocking_generic, &map_file->handle, &done);
		async_yield_until_done(&done, false);

		if (file_handle_is_valid(map_file->handle))
		{
			unsigned long volatile file_size;

			async_get_file_size(map_file->handle, &file_size, _async_category_none, _async_priority_blocking_generic, &done);
			async_yield_until_done(&done, false);

			if (file_size != desired_size)
			{
				if (no_rotten_cache_files)
				{
					cached_map_files_delete((e_map_file_index)(map_file_index + 1), k_cached_map_files_count);
					no_rotten_cache_files = false;
				}

				async_set_file_size(map_file->handle, desired_size, _async_category_none, _async_priority_blocking_generic, &success, &done);
				async_yield_until_done(&done, false);

				if (success)
				{
					s_cache_file_header header;
					long volatile bytes_written;

					async_write_position(map_file->handle, &header, sizeof(header), 0, _async_category_none, _async_priority_blocking_generic, &bytes_written, &done);
					async_yield_until_done(&done, false);

					if (bytes_written == sizeof(header))
					{
						map_file_opened = true;
					}
				}
			}
			else
			{
				map_file_opened = true;
				valid = true;
			}
		}
		else
		{
			match_vassert(THIS_FILE, 632, false, csnzprintf(temporary, sizeof(temporary), "couldn't open or create new cache file (#%d)", GetLastError()));
		}

		if (valid)
		{
			if (cached_map_file_read_header(map_file_index))
			{
				s_cached_map_file *cached_map_file = cached_map_file_get(map_file_index);
				s_cache_file_header dvd_header;

				valid = cache_file_read_header_from_dvd(cached_map_file->header.path, &dvd_header);
				if (valid)
				{
					valid = cached_map_file->header.checksum == dvd_header.checksum;
				}

				if (valid && map_file_index != _first_multiplayer_shared_cached_map_file && map_file_index != _first_single_player_shared_cached_map_file)
				{
					for (e_shared_resource_database_type shared_type = _shared_resource_database_type_first; shared_type < k_shared_resource_database_type_count; shared_type++)
					{
						if (cached_map_file->header.shared_map_usage[shared_type])
						{
							valid = shared_files_valid[shared_type];
							if (valid)
							{
								s_cached_map_file *shared_map_file = cached_map_file_get_shared(shared_type);

								valid = file_compare_last_modification_dates(&shared_map_file->header.creation_date, &cached_map_file->header.shared_creation_dates[shared_type]) == 0;
							}
						}
					}
				}
			}
			else
			{
				valid = false;
			}
		}

		if (!map_file_opened && file_handle_is_valid(map_file->handle))
		{
			async_close_file(map_file->handle, _async_category_none, _async_priority_blocking_generic, &done);
			async_yield_until_done(&done, false);
			invalidate_file_handle(&map_file->handle);
		}

		if (!valid)
		{
			csmemset(&map_file->header, 0, sizeof(map_file->header));

			switch (map_file_index)
			{
			case _first_ui_cached_map_file:
				shared_files_valid[_shared_resource_database_type_ui] = false;
				break;

			case _first_multiplayer_shared_cached_map_file:
				shared_files_valid[_shared_resource_database_type_multiplayer] = false;
				break;

			case _first_single_player_shared_cached_map_file:
				shared_files_valid[_shared_resource_database_type_single_player] = false;
				break;
			}
		}
	}
}

static bool cache_file_read_header_from_dvd(char const *map_name, s_cache_file_header *header)
{
	c_static_string<256> canonical_map_name;
	bool success = false;
	unsigned long bytes_read;

	canonicalize_map_path(map_name, &canonical_map_name);

	HANDLE handle = CreateFileA(canonical_map_name.get_string(), GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
	if (handle != INVALID_HANDLE_VALUE)
	{
		if (ReadFile(handle, header, sizeof(s_cache_file_header), &bytes_read, NULL) && bytes_read == sizeof(s_cache_file_header))
		{
			if (cache_file_header_verify(header, canonical_map_name.get_string(), true))
			{
				success = true;
			}
		}

		CloseHandle(handle);
	}

	return success;
}

bool cache_files_copy_map_start_only(char const *map_name, e_cache_file_load_action action)
{
	bool started = false;

	if (cache_files_get_file_status(map_name) == _cache_file_not_loaded)
	{
		started = cache_files_copy_map(map_name, action);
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
			match_vwarn(THIS_FILE, 808, false, "cache_files_copy_map: map was loading but was not requested or pending");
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
			match_vwarn(THIS_FILE, 821, false, "cache_files_copy_map: map was loading but was not requested or pending");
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
			match_vwarn(THIS_FILE, 860, false, "cache_files_copy_stop: map was loading but was not requested or pending");
		}
	}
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

e_cache_file_status cache_files_get_file_status(char const *map_name)
{
	e_cache_file_status file_status = _cache_file_not_loaded;
	c_static_string<256> canonical_map_name;

	canonicalize_map_path(map_name, &canonical_map_name);

	if (cached_map_files_find_map(canonical_map_name) != k_no_cached_map_file_index)
	{
		file_status = _cache_file_loaded;
	}
	else if (cache_files_has_map_terminal_failure(map_name))
	{
		file_status = _cache_file_failed_to_load;
	}
	else if (cache_files_get_current_load_action(map_name) != _cache_file_load_action_none)
	{
		file_status = _cache_file_loading;
	}
	else if (cache_files_get_pending_load_action(map_name) != _cache_file_load_action_none)
	{
		file_status = _cache_file_pending;
	}
	else
	{
		file_status = _cache_file_not_loaded;
	}

	return file_status;
}

void cache_file_copy_texture_cache_termination_proc(void *ptr, void *user_data)
{
	match_assert(THIS_FILE, 964, cache_file_copy_globals.buffer == ptr);

	while (cache_file_copy_globals.buffer != NULL)
	{
		match_assert(THIS_FILE, 968, cache_file_copy_globals.copy_state != _cache_copy_state_idle);

		cache_file_copy_globals.release_buffer = true;
		cache_files_copy_do_work();
	}
}

void cache_file_map_clear_all_failures(void)
{
	csmemset(cache_file_globals.failed_maps, 0, sizeof(cache_file_globals.failed_maps));
}

static bool cache_files_has_map_terminal_failure(char const *map_name)
{
	long const maximum_failed_count = k_maximum_cache_file_copy_failures;
	bool terminal_failure = cache_file_get_failed_count(map_name) >= maximum_failed_count;

	return terminal_failure;
}

static long cache_file_get_failed_count(char const *map_name)
{
	s_failed_map *failure = find_failed_map(map_name);
	long failed_count = 0;

	if (failure != NULL)
	{
		failed_count = failure->count;
	}

	return failed_count;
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

void cache_files_copy_do_work(void)
{
	bool success = true;

#ifdef OPENH2_NATIVE
	/* port: acquire the worker's results before advancing the copy state. */
	if (xbox::async_test_completion_flag(&cache_file_copy_globals.copy_task_is_done))
#else
	if (cache_file_copy_globals.copy_task_is_done)
#endif
	{
		success = cache_file_copy_do_action();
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

static void cache_file_copy_allocate_buffer(long desired_buffer_size)
{
	if (cache_file_copy_globals.buffer_size != desired_buffer_size)
	{
		cache_file_copy_release_buffer();

		match_assert(THIS_FILE, 971, cache_file_copy_globals.buffer == NULL);

		cache_file_copy_globals.buffer = texture_cache_malloc(desired_buffer_size, _texture_cache_allocation_fast, THIS_FILE, 985, NULL, NULL, cache_file_copy_texture_cache_termination_proc);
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
		texture_cache_free(cache_file_copy_globals.buffer, THIS_FILE, 1001);
		cache_file_copy_globals.buffer = NULL;
		cache_file_copy_globals.buffer_size = 0;
	}
}

static bool cache_file_copy_do_action(void)
{
	bool success = true;
	e_cache_copy_state next_state = cache_file_copy_globals.copy_state;
	e_async_priority priority = k_action_to_async_priority[cache_file_copy_globals.current_request.action];

	match_assert(THIS_FILE, 1162, cache_file_copy_globals.copy_task_is_done);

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
				if (cache_files_has_map_terminal_failure(cache_file_copy_globals.pending_request.map_name))
				{
					/* it failed too often: drop the request */
				}
				else if (cache_files_get_file_status(cache_file_copy_globals.pending_request.map_name) == _cache_file_loaded)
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
			cache_file_copy_globals.copy_task_id = async_create_file(cache_file_copy_globals.copying_map_file_path,
				FLAG(_permission_read_bit), _open_disposition_open_existing, FLAG(_file_flag_no_buffering_bit),
				_async_category_background_copy, priority,
				&cache_file_copy_globals.source_file_handle, &cache_file_copy_globals.copy_task_is_done);
			next_state = _cache_copy_state_verify_create_source_file;
		}
		break;

	case _cache_copy_state_verify_create_source_file:
		{
			success = file_handle_is_valid(cache_file_copy_globals.source_file_handle);
			if (!success)
			{
				error(_error_silent, "failed to open map %s", cache_file_copy_globals.copying_map_file_path.get_string());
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
					if (cache_file_copy_globals.copy_file_header.shared_map_usage[shared_type])
					{
						bool shared_file_valid = false;
						e_map_file_index map_file_index = cached_map_file_get_shared_index(shared_type);

						if (cache_map_file_is_loaded(map_file_index))
						{
							s_cached_map_file *map_file = cached_map_file_get(map_file_index);

							if (file_compare_last_modification_dates(&map_file->header.creation_date, &cache_file_copy_globals.copy_file_header.shared_creation_dates[shared_type]) == 0)
							{
								shared_file_valid = true;
							}
						}

						if (!shared_file_valid)
						{
							error(_error_silent, "failed to load %s due to dependency", cache_file_copy_globals.copying_map_file_path.get_string());
							error(_error_silent, "    on shared map %s", shared_database_type_get_string(shared_type));
							success = false;
						}
					}
				}
			}

			next_state = _cache_copy_state_get_dvd_file_size;
		}
		break;

	case _cache_copy_state_get_dvd_file_size:
		{
			cache_file_copy_globals.copy_task_id = async_get_file_size(cache_file_copy_globals.source_file_handle,
				&cache_file_copy_globals.source_file_size, _async_category_background_copy, priority, &cache_file_copy_globals.copy_task_is_done);
			next_state = _cache_copy_state_verify_get_dvd_file_size;
		}
		break;

	case _cache_copy_state_verify_get_dvd_file_size:
		{
			success = cache_file_copy_globals.source_file_size != NONE;
			success = success && cache_file_copy_globals.source_file_size > sizeof(s_cache_file_header);
			cache_file_copy_globals.running_realtime_checksum = 0;
			next_state = _cache_copy_state_find_free_map_and_clear_header;
		}
		break;

	case _cache_copy_state_find_free_map_and_clear_header:
		{
			s_cache_file_header *header = &cache_file_copy_globals.copy_file_header;
			e_map_file_index free_map_file_index = cached_map_files_find_free_map(header->size, header->scenario_type);

			if (free_map_file_index != k_no_cached_map_file_index)
			{
				s_cached_map_file *map_file = cached_map_file_get(free_map_file_index);

				cache_file_copy_globals.copying_to_map_file_index = free_map_file_index;
				csmemset(&map_file->header, 0, sizeof(map_file->header));
				cache_file_copy_globals.copy_task_id = async_write_position(map_file->handle, &map_file->header, sizeof(map_file->header), 0,
					_async_category_background_copy, priority,
					&cache_file_copy_globals.copy_bytes_transferred, &cache_file_copy_globals.copy_task_is_done);
				next_state = _cache_copy_state_verify_find_free_map_and_clear_header;
			}
			else
			{
				static unsigned long next_warning_time = 0;

				if (system_milliseconds() > next_warning_time)
				{
					error(_error_silent, "cached_map_files_find_free_map() failed: scenario %s type %d open map %d",
						cache_file_copy_globals.copy_file_header.path.get_string(), header->scenario_type, cache_file_globals.open_map_file_index);
					next_warning_time = system_milliseconds() + k_find_free_map_warning_milliseconds;
				}
			}
		}
		break;

	case _cache_copy_state_verify_find_free_map_and_clear_header:
		{
			success = cache_file_copy_globals.copy_bytes_transferred == sizeof(s_cache_file_header);
			next_state = _cache_copy_state_flush_clear_header;
		}
		break;

	case _cache_copy_state_flush_clear_header:
		{
			s_cached_map_file *map_file = cached_map_file_get(cache_file_copy_globals.copying_to_map_file_index);

			cache_file_copy_globals.copy_task_id = async_flush_file(map_file->handle, _async_category_background_copy, priority, &cache_file_copy_globals.copy_task_is_done);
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

				cache_file_copy_globals.copy_task_id = async_copy_position(cache_file_copy_globals.source_file_handle,
					cached_map_file_get(cache_file_copy_globals.copying_to_map_file_index)->handle,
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

				match_assert(THIS_FILE, 1432, cache_file_copy_globals.total_copy_bytes_transferred <= cache_file_copy_globals.source_file_size);

				if (g_log_precache_progress)
				{
					error(_error_silent, "total bytes copied %d", cache_file_copy_globals.total_copy_bytes_transferred);
				}

				if (cache_file_copy_globals.total_copy_bytes_transferred >= cache_file_copy_globals.source_file_size)
				{
					success = cache_file_copy_globals.running_realtime_checksum == cache_file_copy_globals.copy_file_header.realtime_checksum &&
						cache_file_verify_downloaded_map_checksum();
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
			s_cached_map_file *map_file = cached_map_file_get(cache_file_copy_globals.copying_to_map_file_index);

			cache_file_copy_globals.copy_task_id = async_flush_file(map_file->handle, _async_category_background_copy, priority, &cache_file_copy_globals.copy_task_is_done);
			next_state = _cache_copy_state_write_header;
		}
		break;

	case _cache_copy_state_write_header:
		{
			s_cached_map_file *map_file = cached_map_file_get(cache_file_copy_globals.copying_to_map_file_index);

			get_current_file_time(&cache_file_copy_globals.copy_file_header.slot_modification_date);
			cache_file_copy_globals.copy_task_id = async_write_position(map_file->handle,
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
			s_cached_map_file *map_file = cached_map_file_get(cache_file_copy_globals.copying_to_map_file_index);

			csmemcpy(&map_file->header, &cache_file_copy_globals.copy_file_header, sizeof(map_file->header));
			csmemset(&cache_file_copy_globals.copy_file_header, 0, sizeof(cache_file_copy_globals.copy_file_header));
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

			next_state = _cache_copy_state_finish;
		}
		break;

	case _cache_copy_state_finish:
		{
			s_cache_copy_request old_request = cache_file_copy_globals.current_request;

			cache_file_copy_release_buffer();

			cache_file_copy_globals.copying_to_map_file_index = k_no_cached_map_file_index;
			csmemset(&cache_file_copy_globals.copy_file_header, 0, sizeof(cache_file_copy_globals.copy_file_header));
			csmemset(&cache_file_copy_globals.current_request, 0, sizeof(cache_file_copy_globals.current_request));
			cache_file_copy_globals.copying_map_file_path.clear();
			invalidate_file_handle(&cache_file_copy_globals.source_file_handle);

			switch (cache_file_copy_globals.finish_reason)
			{
			case _cache_copy_finish_reason_copied:
				cache_file_map_clear_failure(old_request.map_name);
				break;

			case _cache_copy_finish_reason_failed:
				if (!cache_files_has_map_terminal_failure(old_request.map_name))
				{
					cache_files_copy_map(old_request.map_name, old_request.action);
				}
				break;
			}

			next_state = _cache_copy_state_idle;
		}
		break;

	default:
		match_unreachable(THIS_FILE, 1568);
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

		if (cache_files_has_map_terminal_failure(map_name))
		{
			NETWORK_EVENT(_network_event_level_message, ("map copy fatally failed map %s", canonical_map_name.get_string()));
		}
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

	case _cache_copy_state_find_free_map_and_clear_header:
		result = "find_free_map_and_clear_header";
		break;

	case _cache_copy_state_verify_find_free_map_and_clear_header:
		result = "verify_find_free_map_and_clear_header";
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

static bool cache_files_copy_halting(void)
{
	bool halting = cache_file_copy_globals.copy_state >= _cache_copy_state_halt;

	return halting;
}

static bool cached_map_file_read_header(e_map_file_index map_file_index)
{
	bool success = false;
	s_cached_map_file *map_file = cached_map_file_get(map_file_index);
	bool volatile read_complete = false;
	long volatile bytes_read = 0;
	char path[256];

	cached_map_file_get_path(map_file_index, path, NUMBEROF(path));

	async_read_position(map_file->handle, &map_file->header, sizeof(map_file->header), 0, _async_category_none, _async_priority_blocking_generic, &bytes_read, &read_complete);
	async_yield_until_done(&read_complete, false);

	if (bytes_read == sizeof(map_file->header))
	{
		if (cache_file_header_verify(&map_file->header, path, false))
		{
			success = true;
		}
	}
	else
	{
		match_vassert(THIS_FILE, 1781, false, csnzprintf(temporary, sizeof(temporary), "couldn't read header from cache file (#%d)", GetLastError()));
	}

	return success;
}

static bool cache_map_file_is_loaded(e_map_file_index map_file_index)
{
	s_cached_map_file *map_file = cached_map_file_get(map_file_index);
	bool loaded = !map_file->header.path.is_empty();

	return loaded;
}

static e_map_file_index cached_map_files_find_map(char const *path)
{
	e_map_file_index result = k_no_cached_map_file_index;
	c_static_string<256> canonical_path;

	canonicalize_map_path(path, &canonical_path);

	for (e_map_file_index map_file_index = k_first_cached_map_file; map_file_index < k_cached_map_files_count; ++map_file_index)
	{
		s_cached_map_file *map_file = cached_map_file_get(map_file_index);

		if (csstricmp(canonical_path.get_string(), map_file->header.path.get_string()) == 0)
		{
			result = map_file_index;
			break;
		}
	}

	return result;
}

static e_map_file_index cached_map_files_find_free_map(long size, short scenario_type)
{
	s_cached_map_file *best_map_file = NULL;
	e_map_file_index best_map_file_index = k_no_cached_map_file_index;
	e_map_file_index first_map_file_index;
	e_map_file_index last_map_file_index;

	switch (scenario_type)
	{
	case _scenario_type_multiplayer_shared:
		first_map_file_index = _first_multiplayer_shared_cached_map_file;
		last_map_file_index = _last_multiplayer_shared_cached_map_file;
		break;

	case _scenario_type_single_player_shared:
		first_map_file_index = _first_single_player_shared_cached_map_file;
		last_map_file_index = _last_single_player_shared_cached_map_file;
		break;

	case _scenario_type_multiplayer:
		first_map_file_index = _first_multiplayer_cached_map_file;
		last_map_file_index = _last_multiplayer_cached_map_file;
		break;

	case _scenario_type_solo:
		first_map_file_index = _first_single_player_cached_map_file;
		last_map_file_index = _last_single_player_cached_map_file;
		break;

	case _scenario_type_main_menu:
		first_map_file_index = _first_ui_cached_map_file;
		last_map_file_index = _last_ui_cached_map_file;
		break;

	default:
		match_unreachable(THIS_FILE, 1898);
		break;
	}

	for (e_map_file_index map_file_index = first_map_file_index; map_file_index <= last_map_file_index; ++map_file_index)
	{
		if (cache_file_globals.open_map_file_index != map_file_index)
		{
			s_cached_map_file *map_file = cached_map_file_get(map_file_index);

			if (cached_map_file_get_size(map_file_index) >= size && new_slot_is_better_fit(best_map_file_index, map_file_index))
			{
				best_map_file_index = map_file_index;
				best_map_file = map_file;
			}
		}
	}

	match_assert(THIS_FILE, 1923, cache_file_globals.open_map_file_index!=best_map_file_index);

	return best_map_file_index;
}

static bool new_slot_is_better_fit(e_map_file_index current_slot_index, e_map_file_index new_slot_index)
{
	bool new_slot_is_better = false;
	s_file_last_modification_date current_date;

	get_current_file_time(&current_date);

	if (current_slot_index == k_no_cached_map_file_index)
	{
		new_slot_is_better = true;
	}
	else if (new_slot_index == k_no_cached_map_file_index)
	{
		new_slot_is_better = false;
	}
	else
	{
		s_cached_map_file *current_map_file = cached_map_file_get(current_slot_index);
		s_cached_map_file *new_map_file = cached_map_file_get(new_slot_index);

		if (file_compare_last_modification_dates(&current_map_file->header.slot_modification_date, &current_date) > 0)
		{
			new_slot_is_better = false;
		}
		else if (file_compare_last_modification_dates(&new_map_file->header.slot_modification_date, &current_date) > 0)
		{
			error(_error_silent, "found a map file that had a date earlier then our current date picking it as a slot");
			new_slot_is_better = true;
		}
		else if (cached_map_file_get_size(current_slot_index) < cached_map_file_get_size(new_slot_index))
		{
			new_slot_is_better = true;
		}
		else if (file_compare_last_modification_dates(&new_map_file->header.slot_modification_date, &current_map_file->header.slot_modification_date) < 0)
		{
			new_slot_is_better = true;
		}
	}

	return new_slot_is_better;
}

static s_cached_map_file *cached_map_file_get(e_map_file_index map_file_index)
{
	match_assert(THIS_FILE, 1931, map_file_index>=0 && map_file_index<k_cached_map_files_count);

	return &cache_file_globals.cached_map_files[map_file_index];
}

/* Keep the shared-map lookup out of line as in the Xbox build. */
static __declspec(noinline) s_cached_map_file *cached_map_file_get_shared(e_shared_resource_database_type shared_type)
{
	s_cached_map_file *result = NULL;
	e_map_file_index map_file_index = cached_map_file_get_shared_index(shared_type);

	if (map_file_index != k_no_cached_map_file_index)
	{
		result = cached_map_file_get(map_file_index);
	}

	return result;
}

static e_map_file_index cached_map_file_get_shared_index(e_shared_resource_database_type shared_type)
{
	e_map_file_index result = k_no_cached_map_file_index;

	switch (shared_type)
	{
	case _shared_resource_database_type_ui:
		result = _first_ui_cached_map_file;
		break;

	case _shared_resource_database_type_multiplayer:
		result = _first_multiplayer_shared_cached_map_file;
		break;

	case _shared_resource_database_type_single_player:
		result = _first_single_player_shared_cached_map_file;
		break;
	}

	return result;
}

static s_file_handle cached_map_file_get_handle(e_map_file_index map_file_index)
{
	return cached_map_file_get(map_file_index)->handle;
}

static unsigned long cached_map_file_get_size(e_map_file_index map_file_index)
{
	unsigned long size = 0;
	s_map_file_table const *entry = find_map_file_table_entry(map_file_index);

	if (entry != NULL)
	{
		size = entry->size;
	}

	return size;
}

static s_map_file_table const *find_map_file_table_entry(e_map_file_index map_file_index)
{
	s_map_file_table const *result = NULL;

	for (long table_index = 0; table_index < NUMBEROF(g_map_file_table); table_index++)
	{
		s_map_file_table const *entry = &g_map_file_table[table_index];

		match_assert(THIS_FILE, 2002, entry->map_file_index_end >= entry->map_file_index_start);

		if (map_file_index >= entry->map_file_index_start && map_file_index <= entry->map_file_index_end)
		{
			result = entry;
			break;
		}
	}

	match_assert(THIS_FILE, 2011, result != NULL);

	return result;
}

static void cached_map_file_get_path_explicit_drive(e_map_file_index map_file_index, char const *root, char *path, unsigned int count)
{
	csnzprintf(path, count, "%scache%03d%s", root, map_file_index, k_cache_file_extension);
}

static void cached_map_file_get_path(e_map_file_index map_file_index, char *path, unsigned int count)
{
	s_map_file_table const *entry = find_map_file_table_entry(map_file_index);

	csstrnzcpy(path, "", count);

	if (entry != NULL)
	{
		char const *utility_drive_root = NULL;

		if (map_file_index >= _first_primary_utility_drive_cached_map_file && map_file_index <= _last_primary_utility_drive_cached_map_file)
		{
			utility_drive_root = PRIMARY_UTILITY_DRIVE_ROOT;
		}
		else if (map_file_index >= _first_secondary_utility_drive_cached_map_file && map_file_index <= _last_secondary_utility_drive_cached_map_file)
		{
			utility_drive_root = SECONDARY_UTILITY_DRIVE_ROOT;
		}
		else
		{
			match_vassert(THIS_FILE, 2064, false, "could not figure out what utility drive a slot belonged to");
		}

		cached_map_file_get_path_explicit_drive(map_file_index, utility_drive_root, path, count);
	}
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

static void canonicalize_map_path(char const *source, c_static_string<256> *out_destination)
{
	/* Paths on these two drives are used as they are. */
	if ((source[0] == 't' && source[1] == ':' && source[2] == '\\') || (source[0] == 'w' && source[1] == ':' && source[2] == '\\'))
	{
		char map_name[256];

		copy_and_strip_suffix(source, map_name);
		out_destination->print("%s.map", map_name);
	}
	else
	{
		char const *stripped_source = tag_name_strip_path(source);
		char map_name[256];

		copy_and_strip_suffix(stripped_source, map_name);
		out_destination->print("d:\\maps\\%s.map", map_name);
	}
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

static bool cache_file_verify_downloaded_map_checksum(void)
{
	bool valid = true;
	if (game_in_progress())
	{
		e_map_id map_id = network_get_last_session_map_id();
		if (map_id != _map_id_none && multiplayer_game_hopper_map_is_downloadable(map_id) &&
			!cache_file_copy_globals.copy_file_header.path.is_empty())
		{
			char const *path = levels_get_path(_campaign_id_none, map_id);
			c_static_string<260> map_name;
			if (path)
			{
				map_name.print("%s.map", path);
				if (!map_name.is_empty() && csstricmp(map_name.get_string(), cache_file_copy_globals.copy_file_header.path.get_string()) == 0 &&
					!levels_verify_downloaded_map_checksum(map_id, cache_file_copy_globals.running_realtime_checksum))
				{
					valid = false;
				}
			}
		}
	}
	return valid;
}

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
		match_halt(THIS_FILE, 2456);
		break;
	}

	return maximum_size;
}
