/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "cache/texture_cache.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "memory/static_arrays.h"
#include "saved_games/game_state_xbox.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/files.h"

#ifdef OPENH2_NATIVE
/* port: use the desktop file worker and the reserved physical pages. */
#include "cseries/threads.h"
#include "xbox/async.h"
#include "xbox/files.h"
#include "xbox/physical_memory.h"
#include <new>
#include <stdexcept>
using namespace xbox;
static auto const SwitchToThread = switch_to_thread;
#else
#include <xtl.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\saved_games\\game_state_xbox.cpp"

enum
{
	NUMBER_OF_SAVED_GAME_FILES = 2,
	k_game_state_temporary_storage_file_size = 0x40B000
};

/* ---------- types */

struct s_xbox_game_state_globals
{
	bool buffer_allocated;
	void *buffer;
	long buffer_size;
	void *stolen_buffer;
	bool volatile write_done;
	long volatile bytes_written;
	short current_file_index;
	bool file_valid_for_read[NUMBER_OF_SAVED_GAME_FILES];
	bool file_open;
	s_file_handle files[NUMBER_OF_SAVED_GAME_FILES];
};

/* ---------- prototypes */

static void game_state_yield_until_done(void);
static void game_state_idle_save_game_block(void *buffer, void *user_data);
static void game_state_terminate_save_game_block(void *buffer, void *user_data);
static bool game_state_get_persistent_storage_path(long saved_game_file_index, c_static_string<256> *out_path_string);

/* ---------- globals */

char const *k_game_state_temporary_storage_filename_format_string = "n:\\savegame%d.bin";

static s_xbox_game_state_globals xbox_game_state_globals;

/* ---------- code */

void *game_state_allocate_buffer(long cpu_size, long gpu_size)
{
	match_assert(THIS_FILE, 70, !xbox_game_state_globals.buffer_allocated);

	match_assert(THIS_FILE, 72, cpu_size>0);
	match_assert(THIS_FILE, 73, gpu_size>0);

	match_assert(THIS_FILE, 76, !(cpu_size&k_physical_memory_page_mask));
	match_assert(THIS_FILE, 77, !(gpu_size&k_physical_memory_page_mask));

	void *result = _physical_memory_malloc(_memory_stage_game_initialize, "game state", cpu_size + gpu_size, 0, THIS_FILE, 80);

#ifdef OPENH2_NATIVE
	/* port: the caller clears the entire buffer immediately after allocation. */
	if (!result)
		throw std::bad_alloc();
#endif
	xbox_game_state_globals.buffer_allocated = true;
	xbox_game_state_globals.buffer = result;
	xbox_game_state_globals.buffer_size = cpu_size + gpu_size;

	return result;
}

void game_state_set_buffer_protection(void *buffer, long cpu_size, long gpu_size)
{
	XPhysicalProtect(buffer, cpu_size, PAGE_READWRITE);
	XPhysicalProtect((byte *)buffer + cpu_size, gpu_size, PAGE_READWRITE | PAGE_WRITECOMBINE);
}

void game_state_free_buffer(void)
{
	match_assert(THIS_FILE, 107, xbox_game_state_globals.buffer_allocated);

#ifdef OPENH2_NATIVE
	/* port: finish any snapshot before the files close and the buffer size is cleared. */
	game_state_yield_until_done();
#endif
	physical_memory_free(xbox_game_state_globals.buffer);
#ifdef OPENH2_NATIVE
	/* port: a relaunch may reserve different pages. */
	xbox_game_state_globals.buffer = NULL;
	xbox_game_state_globals.buffer_size = 0;
#endif
	xbox_game_state_globals.buffer_allocated = false;
}

void game_state_create_or_open_file(void)
{
	match_assert(THIS_FILE, 121, xbox_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 122, !xbox_game_state_globals.file_open);

	for (short file_index = 0; file_index < NUMBER_OF_SAVED_GAME_FILES; file_index++)
	{
		char filename[200];
		bool volatile success;
		bool volatile done;

		csnzprintf(filename, sizeof(filename), k_game_state_temporary_storage_filename_format_string, file_index);
		async_create_file(filename, FLAG(_permission_read_bit) | FLAG(_permission_write_bit), _open_disposition_open_always, 0,
			_async_category_saved_games, _async_priority_blocking_generic, &xbox_game_state_globals.files[file_index], &done);
		async_yield_until_done(&done, false);

		success = file_handle_is_valid(xbox_game_state_globals.files[file_index]);
		if (success)
		{
			async_set_file_size(xbox_game_state_globals.files[file_index], k_game_state_temporary_storage_file_size, _async_category_saved_games,
				_async_priority_blocking_generic, &success, &done);
			async_yield_until_done(&done, false);
		}

#ifdef OPENH2_NATIVE
		/* port: a rejected pair must leave both slots available for retry. */
		if (!success)
		{
			for (short i = 0; i < NUMBER_OF_SAVED_GAME_FILES; i++)
			{
				s_file_handle *file = &xbox_game_state_globals.files[i];
				if (i <= file_index && file_handle_is_valid(*file))
					CloseHandle(file->handle);
				invalidate_file_handle(file);
			}
			throw std::runtime_error("Cannot open or size temporary game state files");
		}
#else
		match_vassert(THIS_FILE, 150, success, csnzprintf(temporary, sizeof(temporary), "couldn't open or create saved game file (#%d)", GetLastError()));
#endif
	}

	xbox_game_state_globals.file_open = true;
}

void game_state_close_file(void)
{
#ifdef OPENH2_NATIVE
	/* port: the failed open path already closed any acquired file. */
	if (!xbox_game_state_globals.file_open)
		return;
#endif
	match_assert(THIS_FILE, 164, xbox_game_state_globals.file_open);

	for (short file_index = 0; file_index < NUMBER_OF_SAVED_GAME_FILES; file_index++)
	{
		bool volatile done;

		async_close_file(xbox_game_state_globals.files[file_index], _async_category_saved_games, _async_priority_blocking_generic, &done);
		async_yield_until_done(&done, false);
#ifdef OPENH2_NATIVE
		/* port: the next launch can mount a different utility directory. */
		invalidate_file_handle(&xbox_game_state_globals.files[file_index]);
		xbox_game_state_globals.file_valid_for_read[file_index] = false;
#endif
	}

	xbox_game_state_globals.file_open = false;
}

void game_state_write_to_file(short file_index)
{
	match_assert(THIS_FILE, 225, file_index>=0 && file_index<NUMBER_OF_SAVED_GAME_FILES);
	match_assert(THIS_FILE, 226, xbox_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 227, xbox_game_state_globals.file_open);

	game_state_yield_until_done();
	xbox_game_state_globals.file_valid_for_read[file_index] = false;

	xbox_game_state_globals.stolen_buffer = texture_cache_malloc(xbox_game_state_globals.buffer_size, _texture_cache_allocation_fast,
		THIS_FILE, 232, NULL, game_state_idle_save_game_block, game_state_terminate_save_game_block);
	xbox_game_state_globals.current_file_index = file_index;

	void *buffer = xbox_game_state_globals.buffer;
	e_async_priority priority = _async_priority_blocking_below_sound;

	/* With a copy of the game state the game can go on while it is written. */
	if (xbox_game_state_globals.stolen_buffer)
	{
		csmemcpy(xbox_game_state_globals.stolen_buffer, buffer, xbox_game_state_globals.buffer_size);
		buffer = xbox_game_state_globals.stolen_buffer;
		priority = _async_priority_important_non_blocking;
	}

	async_write_position(xbox_game_state_globals.files[file_index], buffer, xbox_game_state_globals.buffer_size, 0,
		_async_category_saved_games, priority, &xbox_game_state_globals.bytes_written, &xbox_game_state_globals.write_done);

	if (!xbox_game_state_globals.stolen_buffer)
	{
		async_yield_until_done(&xbox_game_state_globals.write_done, true);
		xbox_game_state_globals.file_valid_for_read[file_index] = xbox_game_state_globals.bytes_written == xbox_game_state_globals.buffer_size;
		match_assert(THIS_FILE, 253, xbox_game_state_globals.file_valid_for_read[file_index]);
	}
}

static void game_state_yield_until_done(void)
{
	if (xbox_game_state_globals.stolen_buffer)
	{
		game_state_terminate_save_game_block(xbox_game_state_globals.stolen_buffer, NULL);
	}

	match_assert(THIS_FILE, 184, xbox_game_state_globals.stolen_buffer==NULL);
}

static void game_state_idle_save_game_block(void *buffer, void *user_data)
{
	match_assert(THIS_FILE, 192, xbox_game_state_globals.stolen_buffer == buffer);
	match_assert(THIS_FILE, 193, buffer != NULL);

#ifdef OPENH2_NATIVE
	/* port: read the byte count only after the worker publishes completion. */
	if (xbox::async_test_completion_flag(&xbox_game_state_globals.write_done))
#else
	if (xbox_game_state_globals.write_done)
#endif
	{
		xbox_game_state_globals.file_valid_for_read[xbox_game_state_globals.current_file_index] = xbox_game_state_globals.bytes_written == xbox_game_state_globals.buffer_size;
		match_assert(THIS_FILE, 198, xbox_game_state_globals.file_valid_for_read[xbox_game_state_globals.current_file_index]);
		texture_cache_free(xbox_game_state_globals.stolen_buffer, THIS_FILE, 199);
		xbox_game_state_globals.stolen_buffer = NULL;
	}
}

static void game_state_terminate_save_game_block(void *buffer, void *user_data)
{
	while (xbox_game_state_globals.stolen_buffer)
	{
		game_state_idle_save_game_block(buffer, user_data);
		if (xbox_game_state_globals.stolen_buffer)
		{
			SwitchToThread();
		}
	}
}

bool game_state_file_is_valid(short file_index)
{
	match_assert(THIS_FILE, 263, file_index>=0 && file_index<NUMBER_OF_SAVED_GAME_FILES);

	game_state_yield_until_done();

	return xbox_game_state_globals.file_valid_for_read[file_index];
}

bool game_state_read_from_file(short file_index)
{
	bool success = false;

	match_assert(THIS_FILE, 276, file_index>=0 && file_index<NUMBER_OF_SAVED_GAME_FILES);
	match_assert(THIS_FILE, 277, xbox_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 278, xbox_game_state_globals.file_open);

	game_state_yield_until_done();
	match_assert(THIS_FILE, 282, xbox_game_state_globals.stolen_buffer==NULL);

	if (xbox_game_state_globals.file_valid_for_read[file_index])
	{
		long volatile bytes_read;
		bool volatile done;

		async_read_position(xbox_game_state_globals.files[file_index], xbox_game_state_globals.buffer, xbox_game_state_globals.buffer_size, 0,
			_async_category_saved_games, _async_priority_blocking_generic, &bytes_read, &done);
		async_yield_until_done(&done, false);
		success = bytes_read == xbox_game_state_globals.buffer_size;
	}

	if (!success)
	{
		match_vassert(THIS_FILE, 297, false, csnzprintf(temporary, sizeof(temporary), "couldn't read saved game file"));
	}

	return success;
}

bool game_state_persistent_storage_exists(long saved_game_file_index)
{
	c_static_string<256> path;
	bool exists = game_state_get_persistent_storage_path(saved_game_file_index, &path) && GetFileAttributes(path) != NONE;

	return exists;
}

bool game_state_read_header_from_persistent_storage_nonblocking(long saved_game_file_index, void *header, unsigned long header_size, unsigned long buffer_size, s_saved_game_io_completion *completion)
{
	bool success = saved_game_file_read_auxilary_data_nonblocking(saved_game_file_index, header, header_size, NULL, buffer_size - header_size, completion);

	return success;
}

bool game_state_write_to_persistent_storage_nonblocking(long saved_game_file_index, void *buffer, unsigned long header_size, unsigned long buffer_size, s_saved_game_io_completion *completion)
{
	void *header_data = buffer;
	void *remaining_data = buffer ? offset_pointer(buffer, header_size) : NULL;
	bool success = saved_game_file_write_auxilary_data_nonblocking(saved_game_file_index, header_data, header_size, remaining_data, buffer_size - header_size, completion);

	return success;
}

void game_state_create_persistent_storage(char const *name)
{
}

static bool game_state_get_persistent_storage_path(long saved_game_file_index, c_static_string<256> *out_path_string)
{
	match_assert(THIS_FILE, 352, out_path_string);

	return saved_game_file_get_auxilary_file_path(saved_game_file_index, out_path_string);
}
