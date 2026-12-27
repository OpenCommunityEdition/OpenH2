/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "math/real_math.h"
#include "memory/crc.h"
#include "rasterizer/rasterizer_profile.h"
#include "shell/shell.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"

#include <stdio.h>
#include <string.h>
#include "cseries/cseries_platform.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\cache\\cache_files_windows.cpp"

enum
{
	CACHE_FILE_PAGE_SIZE = 512,
	CACHE_FILE_PAGE_SIZE_MASK = CACHE_FILE_PAGE_SIZE - 1,

	k_cache_copy_progress_line_count = 4
};

/* ---------- globals */

status_line g_cache_copy_progress_line[k_cache_copy_progress_line_count];
bool display_precache_progress;

#ifdef _XBOX

/* ---------- constants */

enum
{
	k_maximum_cached_map_files_count = 20
};

/* The big ones are for the campaign, the medium one for the main menu, the small ones for multiplayer. */
enum
{
	_first_large_cached_map_file = 0,
	_last_large_cached_map_file = 1,
	_first_medium_cached_map_file = 2,
	_last_medium_cached_map_file = 2,
	_first_small_cached_map_file = 3,
	_last_small_cached_map_file = 5,
	k_cached_map_files_count
};

enum
{
	k_large_cached_map_file_size = 0x10600000,
	k_medium_cached_map_file_size = 0x1900000,
	k_small_cached_map_file_size = 0x3D00000
};

enum cache_copy_state
{
	_cache_copy_state_idle = 0,
	_cache_copy_state_open_source_file,
	_cache_copy_state_read_dvd_header,
	_cache_copy_state_clear_header,
	_cache_copy_state_copy_map_data,
	_cache_copy_state_write_header,
	_cache_copy_state_failed,
	_cache_copy_state_halted
};

/* ---------- types */

struct cached_map_file
{
	file_handle handle;
	cache_file_header header;
};

/* ---------- prototypes */

static void cache_requests_flush(void);
static void cache_files_zap_if_language_has_changed(void);
static void cached_map_files_delete(short map_file_index);
static void cached_map_files_open_all(void);
static bool cache_file_read_header_from_dvd(char const *name, cache_file_header *header);
static void cached_map_file_read_header(short map_file_index);
static short cached_map_files_find_map(char const *name);
static short cached_map_files_find_free_map(long size, short scenario_type);
static cached_map_file *cached_map_file_get(short map_file_index);
static void cached_map_file_invalidate(short map_file_index);
static file_handle cached_map_file_get_handle(short map_file_index);
static unsigned long cached_map_file_get_size(short map_file_index);
static void cached_map_file_get_path(short map_file_index, char *path);
static bool scenario_name_matches_cache_file_path(char const *map_name, char const *path);

/* ---------- globals */

static struct
{
	cached_map_file cached_map_files[k_cached_map_files_count];

	/* the map that is copied to the hard disk */
	cache_file_header copy_file_header;
	cache_file_priority copy_priority;
	async_copy_progress volatile copy_progress;
	long volatile copy_bytes_transferred;
	long copy_task_id;
	cache_copy_state copy_state;
	bool volatile copy_canceled;
	bool volatile copy_task_is_done;
	short copying_to_map_file_index;
	file_handle volatile source_file_handle;
	char copying_map_file_path[256];
	char copying_map_name[32];

	/* the map that is copied next */
	bool copy_requested;
	char requested_map_name[32];
	cache_file_priority requested_priority;

	short open_map_file_index;
	bool copy_is_blocking;
} cache_file_globals;

/* ---------- code */

void cache_files_initialize(void)
{
	csmemset(&cache_file_globals, 0, sizeof(cache_file_globals));

	cache_file_globals.copy_task_id = NONE;
	cache_file_globals.open_map_file_index = NONE;
	cache_file_globals.copying_to_map_file_index = NONE;
	cache_file_globals.copy_is_blocking = false;

	cache_files_zap_if_language_has_changed();
	cached_map_files_open_all();

	system_debug_memory("after cached_map_files_open_all()");
	status_line_initialize(g_cache_copy_progress_line, &display_precache_progress, k_cache_copy_progress_line_count);
}

void cache_files_dispose(void)
{
	match_assert(THIS_FILE, 172, cache_file_globals.open_map_file_index==NONE);
}

bool cache_file_open(char const *scenario_name, void *void_header)
{
	cache_file_header *header = (cache_file_header *)void_header;
	short map_file_index = cached_map_files_find_map(scenario_name);

	match_assert(THIS_FILE, 184, scenario_name);
	match_assert(THIS_FILE, 185, header);
	match_assert(THIS_FILE, 187, cache_file_globals.open_map_file_index==NONE);
	match_assert(THIS_FILE, 188, map_file_index!=NONE);

	cache_file_globals.open_map_file_index = map_file_index;

	{
		cached_map_file *map_file = cached_map_file_get(map_file_index);

		csmemcpy(header, &map_file->header, sizeof(map_file->header));
	}

	return true;
}

void cache_file_close(void)
{
	if (cache_file_globals.open_map_file_index != NONE)
	{
		cache_requests_flush();
		cache_file_globals.open_map_file_index = NONE;
	}
}

long cache_file_read(long tag_index, long offset, long size, void *buffer, bool *completion_flag_reference, async_priority priority)
{
	file_handle handle = cached_map_file_get_handle(cache_file_globals.open_map_file_index);
	long task_id;

	match_vassert(THIS_FILE, 230, (offset & CACHE_FILE_PAGE_SIZE_MASK) == 0, "offset must be positive multiple of CACHE_FILE_PAGE_SIZE when reading from the cache");
	match_vassert(THIS_FILE, 231, (size & CACHE_FILE_PAGE_SIZE_MASK) == 0, "size must be positive multiple of CACHE_FILE_PAGE_SIZE when reading from the cache");

	task_id = async_read_position(handle, buffer, size, offset, _async_category_background_copy, priority, NULL, completion_flag_reference);

	return task_id;
}

void cache_file_block_until_not_busy(void)
{
	while (async_category_in_queue(_async_category_background_copy))
	{
		SwitchToThread();
	}
}

void tags_header_register_vertex_buffers(cache_file_tags_header *tags_header)
{
	short vertex_buffer_index;

	for (vertex_buffer_index = 0; vertex_buffer_index < tags_header->vertex_buffer_count; vertex_buffer_index++)
	{
		D3DVertexBuffer *vertex_buffer = &tags_header->vertex_buffers[vertex_buffer_index];

		vertex_buffer->Common = D3DCOMMON_TYPE_VERTEXBUFFER | 1;
		vertex_buffer->D3DResource::Lock = 0;
		IDirect3DVertexBuffer8_Register(vertex_buffer, NULL);
	}
}

void tags_header_deregister_vertex_buffers(cache_file_tags_header *tags_header)
{
	short vertex_buffer_index;

	for (vertex_buffer_index = 0; vertex_buffer_index < tags_header->vertex_buffer_count; vertex_buffer_index++)
	{
		D3DVertexBuffer *vertex_buffer = &tags_header->vertex_buffers[vertex_buffer_index];

		IDirect3DVertexBuffer8_BlockUntilNotBusy(vertex_buffer);
		match_assert(THIS_FILE, 310, !IDirect3DVertexBuffer8_IsBusy(vertex_buffer));
	}
}

void structure_bsp_header_register_vertex_buffers(cache_file_structure_bsp_header *structure_bsp_header)
{
	short vertex_buffer_index;

	for (vertex_buffer_index = 0; vertex_buffer_index < structure_bsp_header->vertex_buffer_count; vertex_buffer_index++)
	{
		D3DVertexBuffer *vertex_buffer = &structure_bsp_header->vertex_buffers[vertex_buffer_index];

		vertex_buffer->Common = D3DCOMMON_TYPE_VERTEXBUFFER | 1;
		vertex_buffer->D3DResource::Lock = 0;
		IDirect3DVertexBuffer8_Register(vertex_buffer, NULL);
	}
}

void structure_bsp_header_deregister_vertex_buffers(cache_file_structure_bsp_header *structure_bsp_header)
{
	short vertex_buffer_index;

	rasterizer_profile_lock_begin(0x11);

	for (vertex_buffer_index = 0; vertex_buffer_index < structure_bsp_header->vertex_buffer_count; vertex_buffer_index++)
	{
		D3DVertexBuffer *vertex_buffer = &structure_bsp_header->vertex_buffers[vertex_buffer_index];

		IDirect3DVertexBuffer8_BlockUntilNotBusy(vertex_buffer);
	}

	rasterizer_profile_lock_end();
}

static void cache_requests_flush(void)
{
	match_assert(THIS_FILE, 397, cache_file_globals.open_map_file_index!=NONE);

	while (async_category_in_queue(_async_category_background_copy))
	{
		SwitchToThread();
	}
}

static void cache_files_zap_if_language_has_changed(void)
{
	global_preferences *preferences = global_preferences_get();
	long current_language = XGetLanguage();
	long last_language = preferences->last_language;

	if (last_language != current_language)
	{
		short map_file_index;

		for (map_file_index = NONE; map_file_index < k_cached_map_files_count; map_file_index++)
		{
			cached_map_files_delete(map_file_index);
		}

		preferences->last_language = current_language;
		global_preferences_write();
	}
}

/* Deletes the files after this one. */
static void cached_map_files_delete(short map_file_index)
{
	short index;
	char path[256];

	for (index = map_file_index + 1; index < k_maximum_cached_map_files_count; index++)
	{
		cached_map_file_get_path(index, path);
		DeleteFileA(path);
	}

	SetLastError(ERROR_SUCCESS);
}

static void cached_map_files_open_all(void)
{
	bool deleted_files = false;
	short map_file_index;
	bool volatile success;
	bool volatile complete;

	cached_map_files_delete(k_cached_map_files_count);

	for (map_file_index = 0; map_file_index < k_cached_map_files_count; map_file_index++)
	{
		cached_map_file *map_file = cached_map_file_get(map_file_index);
		bool valid = false;
		char path[256];
		long maximum_size;
		file_handle volatile handle;
		bool volatile done;

		cached_map_file_get_path(map_file_index, path);
		maximum_size = cached_map_file_get_size(map_file_index);

		async_create_file(path, FLAG(_permission_read_bit) | FLAG(_permission_write_bit), _open_disposition_open_always,
			FLAG(_file_flag_no_buffering_bit), _async_category_none, _async_priority_generic_blocking, &handle, &done);
		async_yield_until_done(&done, false);

		if (file_handle_is_valid(*(file_handle *)&handle))
		{
			unsigned long volatile file_size;

			async_get_file_size(*(file_handle *)&handle, &file_size, _async_category_none, _async_priority_generic_blocking, &done);
			async_yield_until_done(&done, false);

			if (file_size != maximum_size)
			{
				if (!deleted_files)
				{
					cached_map_files_delete(map_file_index);
					deleted_files = true;
				}

				valid = false;

				async_set_file_size(*(file_handle *)&handle, maximum_size, _async_category_background_copy, _async_priority_generic_blocking, &success, &complete);
				async_yield_until_done(&complete, false);

				if (success)
				{
					cache_file_header header;
					long volatile bytes_written;

					async_write_position(*(file_handle *)&handle, &header, sizeof(header), 0, _async_category_background_copy, _async_priority_generic_blocking, &bytes_written, &complete);
					async_yield_until_done(&complete, false);

					valid = bytes_written == sizeof(header);
				}
			}
			else
			{
				valid = true;
			}
		}
		else
		{
			match_vassert(THIS_FILE, 532, false, csprintf(temporary, "couldn't open or create new cache file (#%d)", GetLastError()));
		}

		if (!valid && file_handle_is_valid(*(file_handle *)&handle))
		{
			async_close_file(*(file_handle *)&handle, _async_category_none, _async_priority_generic_blocking, &done);
			async_yield_until_done(&done, false);
			invalidate_file_handle((file_handle *)&handle);
		}

		map_file->handle = *(file_handle *)&handle;

		if (valid)
		{
			cached_map_file *read_map_file = cached_map_file_get(map_file_index);
			cache_file_header dvd_header;

			cached_map_file_read_header(map_file_index);

			if (strcmp(read_map_file->header.build_number, BUILD_STRING) != 0)
			{
				valid = false;
			}

			if (cache_file_read_header_from_dvd(read_map_file->header.name, &dvd_header) && read_map_file->header.checksum == dvd_header.checksum)
			{
				/* it is the same map as the one on the dvd */
			}
			else
			{
				valid = false;
			}
		}

		if (!valid)
		{
			csmemset(&map_file->header, 0, sizeof(map_file->header));
		}
	}
}

static bool cache_file_read_header_from_dvd(char const *name, cache_file_header *header)
{
	bool success = false;
	char path[256];
	HANDLE handle;
	unsigned long bytes_read;

	cache_file_get_path(name, path);

	handle = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
	if (handle != INVALID_HANDLE_VALUE)
	{
		if (ReadFile(handle, header, sizeof(cache_file_header), &bytes_read, NULL)
			&& bytes_read == sizeof(cache_file_header)
			&& cache_file_header_verify(header, path, true))
		{
			success = true;
		}

		CloseHandle(handle);
	}

	return success;
}

bool cache_files_copy_start(char const *map_name, cache_file_priority priority)
{
	cache_file_status status = cache_files_get_file_status(map_name);

	if (status == _cache_file_not_loaded)
	{
		csstrnzcpy(cache_file_globals.requested_map_name, tag_name_strip_path(map_name), sizeof(cache_file_globals.requested_map_name));
		cache_file_globals.copy_requested = true;
		cache_file_globals.requested_priority = priority;

		if (priority == _cache_file_priority_blocking)
		{
			cache_file_globals.copy_canceled = true;
		}
	}

	return status != _cache_file_failed_to_load;
}

cache_file_status cache_files_get_file_status(char const *map_name)
{
	cache_file_status file_status = _cache_file_not_loaded;
	char const *stripped_map_name = tag_name_strip_path(map_name);

	if (cached_map_files_find_map(stripped_map_name) != NONE)
	{
		file_status = _cache_file_loaded;
	}
	else if (cache_file_globals.copy_state != _cache_copy_state_idle
		&& ((cache_file_globals.copying_to_map_file_index != NONE && strcmp(cache_file_globals.copy_file_header.name, stripped_map_name) == 0)
			|| scenario_name_matches_cache_file_path(stripped_map_name, cache_file_globals.copying_map_file_path)))
	{
		if (cache_file_globals.copy_state == _cache_copy_state_failed || cache_file_globals.copy_state == _cache_copy_state_halted)
		{
			file_status = _cache_file_failed_to_load;
		}
		else
		{
			file_status = _cache_file_loading;
		}
	}
	else if (cache_file_globals.copy_requested && strcmp(cache_file_globals.requested_map_name, stripped_map_name) == 0)
	{
		file_status = _cache_file_loading;
	}
	else
	{
		file_status = _cache_file_not_loaded;
	}

	return file_status;
}

void cache_files_copy_set_priority(bool blocking)
{
	if (cache_file_globals.copy_is_blocking != blocking)
	{
		cache_file_globals.copy_is_blocking = blocking;
	}
}

void cache_files_copy_do_work(void)
{
	bool success = true;
	bool finished = false;
	cache_copy_state next_state = cache_file_globals.copy_state;

	switch (cache_file_globals.copy_state)
	{
	case _cache_copy_state_idle:
		if (cache_file_globals.copy_requested && cache_files_get_file_status(cache_file_globals.requested_map_name) != _cache_file_loaded)
		{
			char const *map_name = tag_name_strip_path(cache_file_globals.requested_map_name);

			csstrnzcpy(cache_file_globals.copying_map_name, map_name, sizeof(cache_file_globals.copying_map_name));
			cache_file_get_path(map_name, cache_file_globals.copying_map_file_path);
			cache_file_globals.copy_priority = cache_file_globals.requested_priority;
			cache_file_globals.copy_task_id = async_create_file(cache_file_globals.copying_map_file_path, FLAG(_permission_read_bit), _open_disposition_open_existing,
				FLAG(_file_flag_no_buffering_bit), _async_category_background_copy, _async_priority_background, &cache_file_globals.source_file_handle, &cache_file_globals.copy_task_is_done);
			next_state = _cache_copy_state_open_source_file;
		}
		else
		{
			cache_file_globals.copying_map_file_path[0] = '\0';
		}

		cache_file_globals.requested_map_name[0] = '\0';
		cache_file_globals.copy_requested = false;
		break;

	case _cache_copy_state_open_source_file:
		if (cache_file_globals.copy_task_is_done)
		{
			success = file_handle_is_valid(*(file_handle *)&cache_file_globals.source_file_handle);

			if (success)
			{
				cache_file_globals.copy_task_is_done = false;
				csmemset(&cache_file_globals.copy_file_header, 0, sizeof(cache_file_globals.copy_file_header));
				cache_file_globals.copy_task_id = async_read_position(*(file_handle *)&cache_file_globals.source_file_handle, &cache_file_globals.copy_file_header, sizeof(cache_file_globals.copy_file_header), 0,
					_async_category_background_copy, _async_priority_background, &cache_file_globals.copy_bytes_transferred, &cache_file_globals.copy_task_is_done);
				next_state = _cache_copy_state_read_dvd_header;
			}
			else
			{
				error(_error_silent, "cache_files_copy_do_work: source file invalid copying '%s'", cache_file_globals.copying_map_file_path);
			}
		}
		break;

	case _cache_copy_state_read_dvd_header:
		if (cache_file_globals.copy_task_is_done)
		{
			get_current_file_time(&cache_file_globals.copy_file_header.slot_modification_date);
			success = cache_file_globals.copy_bytes_transferred == sizeof(cache_file_globals.copy_file_header)
				&& cache_file_header_verify(&cache_file_globals.copy_file_header, cache_file_globals.copying_map_name, cache_file_globals.copy_priority == _cache_file_priority_blocking);

			if (success)
			{
				cache_file_header *header = &cache_file_globals.copy_file_header;
				cached_map_file *map_file;

				cache_file_globals.copying_to_map_file_index = cached_map_files_find_free_map(header->size, header->scenario_type);
				map_file = cached_map_file_get(cache_file_globals.copying_to_map_file_index);
				csmemset(&map_file->header, 0, sizeof(map_file->header));
				cache_file_globals.copy_task_id = async_write_position(map_file->handle, &map_file->header, sizeof(map_file->header), 0,
					_async_category_background_copy, _async_priority_background, &cache_file_globals.copy_bytes_transferred, &cache_file_globals.copy_task_is_done);
				next_state = _cache_copy_state_clear_header;
			}
			else
			{
				error(_error_silent, "cache_files_copy_do_work: header read from dvd was invalid!");
			}

			cache_file_globals.copying_map_file_path[0] = '\0';
		}
		break;

	case _cache_copy_state_clear_header:
		if (cache_file_globals.copy_task_is_done)
		{
			success = cache_file_globals.copy_bytes_transferred == sizeof(cache_file_globals.copy_file_header);

			if (success)
			{
				cached_map_file *map_file = cached_map_file_get(cache_file_globals.copying_to_map_file_index);

				cache_file_globals.copy_canceled = false;
				cache_file_globals.copy_progress.fraction_done = 0.0f;
				cache_file_globals.copy_progress.read_milliseconds = 0;
				cache_file_globals.copy_progress.write_milliseconds = 0;
				cache_file_globals.copy_progress.status = _async_copy_in_progress;
				cache_file_globals.copy_progress.bytes_copied = sizeof(cache_file_globals.copy_file_header);
				((async_copy_progress *)&cache_file_globals.copy_progress)->total_bytes = NONE;
				cache_file_globals.copy_task_id = async_background_copy_file_from_existing_file(*(file_handle *)&cache_file_globals.source_file_handle, map_file->handle,
					_async_category_background_copy, _async_priority_background, (async_copy_progress *)&cache_file_globals.copy_progress, &cache_file_globals.copy_canceled, &cache_file_globals.copy_task_is_done);
				next_state = _cache_copy_state_copy_map_data;
			}
			else
			{
				error(_error_silent, "cache_files_copy_do_work: failed to write header for hdd copy of cache file");
				success = false;
			}
		}
		break;

	case _cache_copy_state_copy_map_data:
		if (cache_file_globals.copy_task_is_done)
		{
			get_current_file_time(&cache_file_globals.copy_file_header.slot_modification_date);
			success = cache_file_globals.copy_file_header.size <= cache_file_globals.copy_progress.bytes_copied
				&& cache_file_header_verify(&cache_file_globals.copy_file_header, cache_file_globals.copying_map_name, cache_file_globals.copy_priority == _cache_file_priority_blocking);

			if (success)
			{
				cached_map_file *map_file = cached_map_file_get(cache_file_globals.copying_to_map_file_index);

				cache_file_globals.copy_task_id = async_write_position(map_file->handle, &cache_file_globals.copy_file_header, sizeof(cache_file_globals.copy_file_header), 0,
					_async_category_background_copy, _async_priority_background, &cache_file_globals.copy_bytes_transferred, &cache_file_globals.copy_task_is_done);
				next_state = _cache_copy_state_write_header;
			}
			else
			{
				error(_error_silent, "cache_files_copy_do_work: failed to copy cache file to hdd");
			}
		}
		break;

	case _cache_copy_state_write_header:
		if (cache_file_globals.copy_task_is_done)
		{
			success = cache_file_globals.copy_bytes_transferred == sizeof(cache_file_globals.copy_file_header);

			if (success)
			{
				cached_map_file *map_file = cached_map_file_get(cache_file_globals.copying_to_map_file_index);

				csmemcpy(&map_file->header, &cache_file_globals.copy_file_header, sizeof(map_file->header));
				csmemset(&cache_file_globals.copy_file_header, 0, sizeof(cache_file_globals.copy_file_header));
			}
			else
			{
				error(_error_silent, "cache_files_copy_do_work: failed to finalize valid cache file header on hdd");
			}

			cache_file_globals.copy_task_id = NONE;
			next_state = _cache_copy_state_idle;
			finished = true;
			cache_file_globals.copying_to_map_file_index = NONE;
		}
		break;

	case _cache_copy_state_failed:
	case _cache_copy_state_halted:
		if (cache_file_globals.copy_requested && cache_file_globals.copy_task_is_done)
		{
			next_state = _cache_copy_state_idle;
		}
		break;

	default:
		match_vassert(THIS_FILE, 935, false, "unhandled cache copy state");
	}

	if (!success)
	{
		error(_error_silent, "cache_files_copy_do_work: copy failed (state %d)", cache_file_globals.copy_state);

		if (file_handle_is_valid(*(file_handle *)&cache_file_globals.source_file_handle))
		{
			bool volatile done;

			async_close_file(*(file_handle *)&cache_file_globals.source_file_handle, _async_category_none, _async_priority_generic_blocking, &done);
			async_yield_until_done(&done, false);
			invalidate_file_handle((file_handle *)&cache_file_globals.source_file_handle);
		}

		if (!cache_file_globals.copy_requested)
		{
			next_state = _cache_copy_state_failed;
		}
		else
		{
			next_state = _cache_copy_state_idle;
		}

		finished = true;
	}

	cache_file_globals.copy_state = next_state;

	if (finished)
	{
		cache_files_copy_set_priority(false);
	}

	if (display_precache_progress)
	{
		real progress;

		if (cache_files_copy_in_progress(&progress))
		{
			short percentage = (short)real_to_long_round(progress * 100.0f);

			sprintf(g_cache_copy_progress_line[0].text, "copying map: %s", tag_name_strip_path(cache_file_globals.copying_map_file_path));
			sprintf(g_cache_copy_progress_line[1].text, "copy progress: %d", percentage);
			sprintf(g_cache_copy_progress_line[2].text, "total read time: %.2f sec, read speed: %.2f kB/s",
				cache_file_globals.copy_progress.read_milliseconds / 1000.0f, cache_file_globals.copy_progress.read_bytes_per_millisecond);
			sprintf(g_cache_copy_progress_line[3].text, "total write time: %.2f sec, write speed: %.2f kB/s",
				cache_file_globals.copy_progress.write_milliseconds / 1000.0f, cache_file_globals.copy_progress.write_bytes_per_millisecond);
		}
		else
		{
			sprintf(g_cache_copy_progress_line[0].text, "copying map: NONE");
			g_cache_copy_progress_line[1].text[0] = '\0';
			sprintf(g_cache_copy_progress_line[2].text, "total read time: %.2f sec", cache_file_globals.copy_progress.read_milliseconds / 1000.0f);
			sprintf(g_cache_copy_progress_line[3].text, "total write time: %.2f sec", cache_file_globals.copy_progress.write_milliseconds / 1000.0f);
		}
	}
}

bool cache_files_copy_in_progress(real *progress)
{
	bool in_progress = cache_file_globals.copy_state != _cache_copy_state_idle;

	if (progress)
	{
		*progress = cache_file_globals.copy_progress.fraction_done;
	}

	return in_progress;
}

void cache_files_copy_halt(void)
{
	cache_file_globals.copy_canceled = true;
	cache_file_globals.copy_state = _cache_copy_state_halted;
}

static void cached_map_file_read_header(short map_file_index)
{
	cached_map_file *map_file = cached_map_file_get(map_file_index);
	bool success = false;
	char path[256];

	cached_map_file_get_path(map_file_index, path);

	{
		bool volatile read_complete = false;
		long volatile bytes_read = 0;

		async_read_position(map_file->handle, &map_file->header, sizeof(map_file->header), 0, _async_category_background_copy, _async_priority_generic_blocking, &bytes_read, &read_complete);
		async_yield_until_done(&read_complete, false);

		success = bytes_read >= sizeof(map_file->header);
	}

	if (success)
	{
		if (cache_file_header_verify(&map_file->header, path, false))
		{
			/* the header is used as it is */
		}
		else
		{
			csmemset(&map_file->header, 0, sizeof(map_file->header));
		}
	}
	else
	{
		match_vassert(THIS_FILE, 1054, false, csprintf(temporary, "couldn't read header from cache file (#%d)", GetLastError()));
		cached_map_file_invalidate(map_file_index);
	}
}

static short cached_map_files_find_map(char const *name)
{
	short map_file_index;

	for (map_file_index = 0; map_file_index < k_cached_map_files_count; map_file_index++)
	{
		cached_map_file *map_file = cached_map_file_get(map_file_index);

		if (csstricmp(name, map_file->header.name) == 0)
		{
			return map_file_index;
		}
	}

	return NONE;
}

static short cached_map_files_find_free_map(long size, short scenario_type)
{
	cached_map_file *best_map_file = NULL;
	short best_map_file_index = NONE;
	short first_map_file_index;
	short last_map_file_index;

	switch (scenario_type)
	{
	case _scenario_type_solo:
		first_map_file_index = _first_large_cached_map_file;
		last_map_file_index = _last_large_cached_map_file;
		break;

	case _scenario_type_main_menu:
		first_map_file_index = _first_medium_cached_map_file;
		last_map_file_index = _last_medium_cached_map_file;
		break;

	case _scenario_type_multiplayer:
		first_map_file_index = _first_small_cached_map_file;
		last_map_file_index = _last_small_cached_map_file;
		break;

	default:
		match_halt(THIS_FILE, 1106);
	}

	for (short map_file_index = first_map_file_index; map_file_index <= last_map_file_index; map_file_index++)
	{
		if (cache_file_globals.open_map_file_index != map_file_index)
		{
			cached_map_file *map_file = cached_map_file_get(map_file_index);

			/* the smallest one that is big enough, and of those the oldest one */
			if (cached_map_file_get_size(map_file_index) >= size
				&& (best_map_file_index == NONE
					|| cached_map_file_get_size(map_file_index) < cached_map_file_get_size(best_map_file_index)
					|| file_compare_last_modification_dates(&best_map_file->header.slot_modification_date, &map_file->header.slot_modification_date) > 0))
			{
				best_map_file_index = map_file_index;
				best_map_file = map_file;
			}
		}
	}

	match_assert(THIS_FILE, 1135, cache_file_globals.open_map_file_index!=best_map_file_index);

	return best_map_file_index;
}

static cached_map_file *cached_map_file_get(short map_file_index)
{
	match_assert(THIS_FILE, 1143, map_file_index>=0 && map_file_index<k_cached_map_files_count);

	return &cache_file_globals.cached_map_files[map_file_index];
}

static void cached_map_file_invalidate(short map_file_index)
{
	cached_map_file *map_file = cached_map_file_get(map_file_index);

	invalidate_file_handle(&map_file->handle);
}

static file_handle cached_map_file_get_handle(short map_file_index)
{
	return cached_map_file_get(map_file_index)->handle;
}

static unsigned long cached_map_file_get_size(short map_file_index)
{
	match_assert(THIS_FILE, 1167, map_file_index>=0 && map_file_index<k_cached_map_files_count);

	return map_file_index <= _last_large_cached_map_file ? k_large_cached_map_file_size
		: map_file_index <= _last_medium_cached_map_file ? k_medium_cached_map_file_size : k_small_cached_map_file_size;
}

static void cached_map_file_get_path(short map_file_index, char *path)
{
	sprintf(path, "z:\\cache%03d%s", map_file_index, k_cache_file_extension);
}

long cache_file_round_up_read_size(long size)
{
	long rounded_size = size;

	if ((size & CACHE_FILE_PAGE_SIZE_MASK) != 0)
	{
		rounded_size = (size | CACHE_FILE_PAGE_SIZE_MASK) + 1;
	}

	return rounded_size;
}

static bool scenario_name_matches_cache_file_path(char const *map_name, char const *path)
{
	bool result = false;
	char const *stripped_path = tag_name_strip_path(path);
	char const *stripped_name = tag_name_strip_path(map_name);
	char const *extension = strstr(stripped_path, k_cache_file_extension);

	if (extension && strncmp(stripped_name, stripped_path, extension - stripped_path) == 0)
	{
		long length = extension - stripped_path;

		match_assert(THIS_FILE, 1198, 0 == strlen(""));

		if (strlen(stripped_name) == length)
		{
			result = true;
		}
	}

	return result;
}

#endif // _XBOX

#ifdef TAG_BUILD

/* ---------- constants */

#define TEMPORARY_CACHE_FILE_NAME "temporary uncompressed cache file.bin"

/* ---------- prototypes */

static void build_cache_file_error(char const *message);
static bool build_cache_file_write(void const *buffer, unsigned long buffer_size, long *file_offset);

/* ---------- globals */

static struct
{
	bool building;
	char scenario_name[256];
	unsigned long checksum;
	HANDLE file;
	long file_size;
} build_cache_file_globals;

/* ---------- code */

bool build_cache_file_begin(char const *scenario_name)
{
	bool success = false;
	HANDLE file;

	match_assert(THIS_FILE, 1242, !build_cache_file_globals.building);

	file = CreateFileA(TEMPORARY_CACHE_FILE_NAME, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

	if (file != INVALID_HANDLE_VALUE)
	{
		byte default_header[sizeof(cache_file_header)];

		build_cache_file_globals.building = true;
		build_cache_file_globals.file_size = 0;
		build_cache_file_globals.file = file;
		crc_new(&build_cache_file_globals.checksum);
		strcpy(build_cache_file_globals.scenario_name, scenario_name);

		/* the header is written at the end, when everything in it is known */
		csmemset(default_header, NONE, sizeof(default_header));
		build_cache_file_write(default_header, sizeof(default_header), NULL);

		success = true;
	}
	else
	{
		build_cache_file_error("couldn't create new cache file");
	}

	return success;
}

bool build_cache_file_add_resource(void const *buffer, long buffer_size, long *file_offset)
{
	match_assert(THIS_FILE, 1277, build_cache_file_globals.building);

	crc_checksum_buffer(&build_cache_file_globals.checksum, buffer, buffer_size);

	return build_cache_file_write(buffer, buffer_size, file_offset);
}

long build_cache_file_size(void)
{
	return GetFileSize(build_cache_file_globals.file, NULL);
}

unsigned long build_cache_file_checksum(void)
{
	return build_cache_file_globals.checksum;
}

bool build_cache_file_end(void const *header)
{
	bool success = false;

	match_assert(THIS_FILE, 1307, build_cache_file_globals.building);

	if (SetFilePointer(build_cache_file_globals.file, 0, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER)
	{
		if (build_cache_file_write(header, sizeof(cache_file_header), NULL))
		{
			char compressed_path[256];

			CloseHandle(build_cache_file_globals.file);
			cache_file_get_path(build_cache_file_globals.scenario_name, compressed_path);
			success = MoveFileExA(TEMPORARY_CACHE_FILE_NAME, compressed_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED) != FALSE;
		}
	}
	else
	{
		build_cache_file_error("couldn't seek to start of new cache file");
	}

	return success;
}

void build_cache_file_cancel(void)
{
	if (build_cache_file_globals.building)
	{
		CloseHandle(build_cache_file_globals.file);
		DeleteFileA(TEMPORARY_CACHE_FILE_NAME);
		build_cache_file_globals.building = false;
	}
}

static void build_cache_file_error(char const *message)
{
	error(_error_silent, "%s (#%d)", message, GetLastError());
	SetLastError(ERROR_SUCCESS);
}

static bool build_cache_file_write(void const *buffer, unsigned long buffer_size, long *file_offset)
{
	bool success = false;
	unsigned long pad_size = (0 - buffer_size) & CACHE_FILE_PAGE_SIZE_MASK;
	byte pad[CACHE_FILE_PAGE_SIZE];
	unsigned long bytes_written;

	match_assert(THIS_FILE, 1356, pad_size>=0 && pad_size<CACHE_FILE_PAGE_SIZE);
	match_assert(THIS_FILE, 1357, ((buffer_size+pad_size)&CACHE_FILE_PAGE_SIZE_MASK)==0);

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
		build_cache_file_error("couldn't write to cache file");
	}

	return success;
}

/* There are no map files: everything is read from the tag at once. */
long cache_file_read(long tag_index, long offset, long size, void *buffer, bool *completion_flag_reference, async_priority priority)
{
	match_assert(THIS_FILE, 1402, buffer);
	match_assert(THIS_FILE, 1403, tag_index!=NONE);
	match_assert(THIS_FILE, 1404, offset>=0 && size>=0);
	match_assert(THIS_FILE, 1405, completion_flag_reference);

	if (tag_file_open(tag_get_group_tag(tag_index), tag_get_name(tag_index), NULL, NULL, false, NULL))
	{
		tag_file_read(offset, size, false, buffer);
		tag_files_flush();
		*completion_flag_reference = true;
	}

	return NONE;
}

long cache_file_round_up_read_size(long size)
{
	return size;
}

#endif // TAG_BUILD
