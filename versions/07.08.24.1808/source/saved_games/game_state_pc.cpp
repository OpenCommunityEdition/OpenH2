/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "filesys/pc_file_system.h"
#include "memory/static_arrays.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_xbox.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/files.h"

#ifndef TAG_BUILD
#include "achievements/achievement_live_interface.h"
#include "achievements/achievement_manager.h"
#include "game/game_time.h"
#include "input/controllers.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "networking/panorama/panorama.h"
#include "networking/panorama/panorama_user_history.h"
#endif

#include "cseries/system_headers.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "..\\saved_games\\game_state_pc.cpp"

/* The game state contains pointers into itself, so a core can only be loaded at the address where it was saved. */
#define GAME_STATE_BASE_ADDRESS ((void *)0x30000000)

enum
{
	NUMBER_OF_SAVED_GAME_FILES = 2,
	k_game_state_temporary_storage_file_size = 0x40B000
};

/* ---------- types */

struct s_pc_game_state_globals
{
	bool buffer_allocated;
	bool buffer_allocated_at_fixed_address;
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

void game_state_write_to_file_internal(short file_index);
static void game_state_yield_until_done(void);
static void game_state_idle_save_game_block(void *buffer, void *user_data);
static void game_state_terminate_save_game_block(void *buffer, void *user_data);
static bool game_state_get_persistent_storage_path(long saved_game_file_index, c_static_wchar_string<256> *out_path_string);

/* ---------- globals */

static s_pc_game_state_globals pc_game_state_globals;

/* ---------- code */

void *game_state_allocate_buffer(long cpu_size, long gpu_size)
{
	void *result;

	match_assert(THIS_FILE, 69, !pc_game_state_globals.buffer_allocated);

	match_assert(THIS_FILE, 71, cpu_size>0);
	match_assert(THIS_FILE, 72, gpu_size>0);

	result = VirtualAlloc(GAME_STATE_BASE_ADDRESS, cpu_size + gpu_size, MEM_RESERVE, PAGE_NOACCESS);
	if (result)
	{
		result = VirtualAlloc(GAME_STATE_BASE_ADDRESS, cpu_size + gpu_size, MEM_COMMIT, PAGE_READWRITE);
		match_assert(THIS_FILE, 78, result);
		debug_track_nonheap_alloc(result, cpu_size + gpu_size, (debug_memory_type)0, THIS_FILE, 79, "game state buffer", "", NULL);
		pc_game_state_globals.buffer_allocated_at_fixed_address = true;
	}
	else
	{
		error(_error_silent, "### WARNING: allocating game state failed (%d)", GetLastError());
		result = match_malloc(THIS_FILE, 86, cpu_size + gpu_size);
		pc_game_state_globals.buffer_allocated_at_fixed_address = false;
	}

	pc_game_state_globals.buffer_allocated = true;
	pc_game_state_globals.buffer = result;
	pc_game_state_globals.buffer_size = cpu_size + gpu_size;

	return result;
}

void game_state_set_buffer_protection(void *buffer, long cpu_size, long gpu_size)
{
	unsigned long ignored;

	VirtualProtect(buffer, cpu_size + gpu_size, PAGE_READWRITE, &ignored);
}

void game_state_free_buffer(void)
{
	match_assert(THIS_FILE, 113, pc_game_state_globals.buffer_allocated);

	game_state_reset_mapping(0);

	if (pc_game_state_globals.buffer_allocated_at_fixed_address)
	{
		debug_track_nonheap_free(pc_game_state_globals.buffer, THIS_FILE, 119);
		VirtualFree(pc_game_state_globals.buffer, 0, MEM_RELEASE);
	}
	else
	{
		match_free(THIS_FILE, 124, pc_game_state_globals.buffer);
	}

	pc_game_state_globals.buffer_allocated = false;
}

void game_state_create_or_open_file(void)
{
	match_assert(THIS_FILE, 137, pc_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 138, !pc_game_state_globals.file_open);

	for (short file_index = 0; file_index < NUMBER_OF_SAVED_GAME_FILES; file_index++)
	{
		wchar_t filename[18];
		wchar_t full_path[MAX_PATH];
		bool volatile done;
		bool volatile success;

		if (_wtmpnam_s(filename, NUMBEROF(filename)) != 0)
		{
			success = false;
		}
		else if (!pc_file_system_get_path(_file_type_secondary, filename, full_path, false))
		{
			success = false;
		}
		else
		{
			async_create_file(full_path, FLAG(_permission_read_bit) | FLAG(_permission_write_bit), _open_disposition_open_always, FLAG(3) | FLAG(4),
				_async_category_saved_games, _async_priority_blocking_generic, &pc_game_state_globals.files[file_index], &done);
			async_yield_until_done(&done, false);

			success = file_handle_is_valid(pc_game_state_globals.files[file_index]);
		}

		if (success)
		{
			async_set_file_size(pc_game_state_globals.files[file_index], k_game_state_temporary_storage_file_size, _async_category_saved_games,
				_async_priority_blocking_generic, &success, &done);
			async_yield_until_done(&done, false);
		}

		match_vassert(THIS_FILE, 177, success, csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "couldn't open or create saved game file (#%d)", GetLastError()));
	}

	pc_game_state_globals.file_open = true;
}

void game_state_close_file(void)
{
	match_assert(THIS_FILE, 191, pc_game_state_globals.file_open);

	bool volatile done;

	for (short file_index = 0; file_index < NUMBER_OF_SAVED_GAME_FILES; file_index++)
	{
		async_close_file(pc_game_state_globals.files[file_index], _async_category_saved_games, _async_priority_blocking_generic, &done);
		async_yield_until_done(&done, false);
	}

	pc_game_state_globals.file_open = false;
}

void game_state_write_to_file_internal(short file_index)
{
	match_assert(THIS_FILE, 252, file_index>=0 && file_index<NUMBER_OF_SAVED_GAME_FILES);
	match_assert(THIS_FILE, 253, pc_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 254, pc_game_state_globals.buffer_allocated_at_fixed_address);
	match_assert(THIS_FILE, 255, pc_game_state_globals.file_open);

	game_state_yield_until_done();
	pc_game_state_globals.file_valid_for_read[file_index] = false;

	pc_game_state_globals.stolen_buffer = match_malloc(THIS_FILE, 260, pc_game_state_globals.buffer_size);
	pc_game_state_globals.current_file_index = file_index;

	void *buffer = pc_game_state_globals.buffer;
	e_async_priority priority = _async_priority_blocking_below_sound;

	/* With a copy of the game state the game can go on while it is written. */
	if (pc_game_state_globals.stolen_buffer)
	{
		csmemcpy(pc_game_state_globals.stolen_buffer, buffer, pc_game_state_globals.buffer_size);
		buffer = pc_game_state_globals.stolen_buffer;
		priority = _async_priority_important_non_blocking;
	}

	async_write_position(pc_game_state_globals.files[file_index], buffer, pc_game_state_globals.buffer_size, 0,
		_async_category_saved_games, priority, &pc_game_state_globals.bytes_written, &pc_game_state_globals.write_done);

#ifndef TAG_BUILD
	if (achievement_manager::get()->get_checkpoint_mode() == _achievement_checkpoint_mode_earning)
	{
		panorama_user_history_get()->set_checkpoint(buffer, pc_game_state_globals.buffer_size, file_index);
	}

#endif
	if (!pc_game_state_globals.stolen_buffer)
	{
		async_yield_until_done(&pc_game_state_globals.write_done, true);
		pc_game_state_globals.file_valid_for_read[file_index] = pc_game_state_globals.bytes_written == pc_game_state_globals.buffer_size;
		match_assert(THIS_FILE, 288, pc_game_state_globals.file_valid_for_read[file_index]);
	}
}

static void game_state_yield_until_done(void)
{
	if (pc_game_state_globals.stolen_buffer)
	{
		game_state_terminate_save_game_block(pc_game_state_globals.stolen_buffer, NULL);
	}

	match_assert(THIS_FILE, 211, pc_game_state_globals.stolen_buffer==NULL);
}

static void game_state_idle_save_game_block(void *buffer, void *user_data)
{
	match_assert(THIS_FILE, 219, pc_game_state_globals.stolen_buffer == buffer);
	match_assert(THIS_FILE, 220, buffer != NULL);

	if (pc_game_state_globals.write_done)
	{
		pc_game_state_globals.file_valid_for_read[pc_game_state_globals.current_file_index] = pc_game_state_globals.bytes_written == pc_game_state_globals.buffer_size;
		match_assert(THIS_FILE, 225, pc_game_state_globals.file_valid_for_read[pc_game_state_globals.current_file_index]);
		match_free(THIS_FILE, 226, pc_game_state_globals.stolen_buffer);
		pc_game_state_globals.stolen_buffer = NULL;
	}
}

static void game_state_terminate_save_game_block(void *buffer, void *user_data)
{
	while (pc_game_state_globals.stolen_buffer)
	{
		game_state_idle_save_game_block(buffer, user_data);
		if (pc_game_state_globals.stolen_buffer)
		{
			SwitchToThread();
		}
	}
}

void game_state_write_to_file(short file_index)
{
#ifdef TAG_BUILD
	game_state_write_to_file_internal(file_index);
#else
	switch (achievement_manager::get()->get_checkpoint_mode())
	{
	case _achievement_checkpoint_mode_disabled:
	case _achievement_checkpoint_mode_earning:
		game_state_write_to_file_internal(file_index);
		break;
	case _achievement_checkpoint_mode_connection_lost:
	case _achievement_checkpoint_mode_not_earning:
		game_time_set_paused(true);
		display_error_dialog_ok_cancel(_user_interface_channel_game_error, _ui_error_live_checkpoint_connection_dropped, _console_window, 0xFF,
			checkpoint_connection_dropped_retry, checkpoint_connection_dropped_continue_without_achievements, NULL);
		break;
	}
#endif
}

bool game_state_file_is_valid(short file_index)
{
	match_assert(THIS_FILE, 333, file_index>=0 && file_index<NUMBER_OF_SAVED_GAME_FILES);

	game_state_yield_until_done();

	return pc_game_state_globals.file_valid_for_read[file_index];
}

bool game_state_read_from_file(short file_index)
{
	long volatile bytes_read;
	bool success = false;
	bool volatile done;

	match_assert(THIS_FILE, 346, file_index>=0 && file_index<NUMBER_OF_SAVED_GAME_FILES);
	match_assert(THIS_FILE, 347, pc_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 348, pc_game_state_globals.file_open);

	game_state_yield_until_done();
	match_assert(THIS_FILE, 352, pc_game_state_globals.stolen_buffer==NULL);

	if (pc_game_state_globals.file_valid_for_read[file_index])
	{
		async_read_position(pc_game_state_globals.files[file_index], pc_game_state_globals.buffer, pc_game_state_globals.buffer_size, 0,
			_async_category_saved_games, _async_priority_blocking_generic, &bytes_read, &done);
		async_yield_until_done(&done, false);
		success = bytes_read == pc_game_state_globals.buffer_size;

#ifndef TAG_BUILD
		if (success)
		{
			bool signed_in_to_live = achievement_live_interface::signed_in_to_live();
			bool checkpoint_valid = panorama_user_history_get()->checkpoint_matches(pc_game_state_globals.buffer, pc_game_state_globals.buffer_size);

			achievement_manager::get()->checkpoint_loaded(checkpoint_valid);

			if (signed_in_to_live && !checkpoint_valid)
			{
				game_time_set_paused(true);
				display_error_dialog_ok_cancel(_user_interface_channel_game_error, _ui_error_live_checkpoint_hash_mismatch, _console_window, 0xFF,
					revert_hash_mismatch_restart_level, revert_hash_mismatch_continue_without_achievements, NULL);
			}
		}
#endif
	}

	if (!success)
	{
		match_vassert(THIS_FILE, 392, false, csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "couldn't read saved game file"));
	}

	return success;
}

bool game_state_persistent_storage_exists(long saved_game_file_index)
{
	c_static_wchar_string<256> path;
	bool exists = game_state_get_persistent_storage_path(saved_game_file_index, &path) && GetFileAttributesW(path) != NONE;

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

#ifndef TAG_BUILD
	if (achievement_manager::get()->get_checkpoint_mode() == _achievement_checkpoint_mode_earning)
	{
		panorama_user_history_get()->set_checkpoint(buffer, buffer_size, 0);
	}
#endif

	return success;
}

static bool game_state_get_persistent_storage_path(long saved_game_file_index, c_static_wchar_string<256> *out_path_string)
{
	match_assert(THIS_FILE, 435, out_path_string);

	return saved_game_file_get_auxilary_file_path(saved_game_file_index, out_path_string);
}
