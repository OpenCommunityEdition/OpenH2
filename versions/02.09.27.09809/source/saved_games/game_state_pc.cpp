/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_xbox.h"
#include "tag_files/files.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\saved_games\\game_state_pc.cpp"

/* The game state contains pointers into itself, so a core can only be loaded at the address where it was saved. */
#define GAME_STATE_BASE_ADDRESS ((void *)0x30000000)

/* ---------- types */

struct s_pc_game_state_globals
{
	bool buffer_allocated;
	bool buffer_at_fixed_address;
	void *buffer;
	long buffer_size;
	bool file_valid_for_read;
};

/* ---------- prototypes */

static void game_state_get_scratch_file_reference(s_file_reference *scratch_file_reference);

/* ---------- globals */

static s_pc_game_state_globals pc_game_state_globals;

/* ---------- code */

void *game_state_allocate_buffer(long cpu_size, long gpu_size)
{
	void *result;

	match_assert(THIS_FILE, 38, !pc_game_state_globals.buffer_allocated);

	match_assert(THIS_FILE, 40, cpu_size>0);
	match_assert(THIS_FILE, 41, gpu_size>0);

	if (VirtualAlloc(GAME_STATE_BASE_ADDRESS, cpu_size + gpu_size, MEM_RESERVE, PAGE_NOACCESS))
	{
		result = VirtualAlloc(GAME_STATE_BASE_ADDRESS, cpu_size + gpu_size, MEM_COMMIT, PAGE_READWRITE);
		match_assert(THIS_FILE, 47, result);
		debug_track_nonheap_alloc(result, cpu_size + gpu_size, (debug_memory_type)0, THIS_FILE, 48, "game state buffer", "", NULL);
		pc_game_state_globals.buffer_at_fixed_address = true;
	}
	else
	{
		error(_error_silent, "### WARNING: allocating game state failed (%d)", GetLastError());
		result = match_malloc(THIS_FILE, 55, cpu_size + gpu_size);
		pc_game_state_globals.buffer_at_fixed_address = false;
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
	match_assert(THIS_FILE, 82, pc_game_state_globals.buffer_allocated);

	game_state_reset_mapping(0);

	if (pc_game_state_globals.buffer_at_fixed_address)
	{
		debug_track_nonheap_free(pc_game_state_globals.buffer, THIS_FILE, 88);
		VirtualFree(pc_game_state_globals.buffer, 0, MEM_RELEASE);
	}
	else
	{
		match_free(THIS_FILE, 93, pc_game_state_globals.buffer);
	}

	pc_game_state_globals.buffer_allocated = false;
}

void game_state_create_or_open_file(void)
{
}

void game_state_close_file(void)
{
}

/* A PC has one file, so all functions ignore the index. */
void game_state_write_to_file(short file_index)
{
	bool success = false;

	if (pc_game_state_globals.buffer_allocated && pc_game_state_globals.buffer_at_fixed_address)
	{
		s_file_reference scratch_file_reference;
		unsigned long file_error_code;

		game_state_get_scratch_file_reference(&scratch_file_reference);
		file_create_parent_directories_if_not_present(&scratch_file_reference);
		if (!file_exists(&scratch_file_reference))
		{
			file_create(&scratch_file_reference);
		}

		if (file_open(&scratch_file_reference, FLAG(_permission_write_bit), &file_error_code))
		{
			success = file_write(&scratch_file_reference, pc_game_state_globals.buffer_size, pc_game_state_globals.buffer);
			file_close(&scratch_file_reference);
		}
	}
	else
	{
		error(_error_silent, "### ERROR: can't save game state on PC if it's not allocated or not at a fixed address");
	}

	pc_game_state_globals.file_valid_for_read = success;
}

bool game_state_file_is_valid(short file_index)
{
	return pc_game_state_globals.file_valid_for_read;
}

bool game_state_read_from_file(short file_index)
{
	bool success = false;

	if (pc_game_state_globals.buffer_allocated && pc_game_state_globals.buffer_at_fixed_address)
	{
		s_file_reference scratch_file_reference;
		unsigned long file_error_code;

		game_state_get_scratch_file_reference(&scratch_file_reference);
		if (file_open(&scratch_file_reference, FLAG(_permission_read_bit), &file_error_code))
		{
			success = file_read(&scratch_file_reference, pc_game_state_globals.buffer_size, false, pc_game_state_globals.buffer);
			file_close(&scratch_file_reference);
		}
	}
	else
	{
		error(_error_silent, "### ERROR: can't load game state on PC if it's not allocated or not at a fixed address");
	}

	return success;
}

/* there is no persistent storage on a PC */

bool game_state_read_header_from_persistent_storage_nonblocking(long saved_game_file_index, void *header, unsigned long header_size, unsigned long buffer_size, s_saved_game_io_completion *completion)
{
	return false;
}

bool game_state_write_to_persistent_storage_nonblocking(long saved_game_file_index, void *buffer, unsigned long header_size, unsigned long buffer_size, s_saved_game_io_completion *completion)
{
	return false;
}

bool game_state_persistent_storage_exists(long saved_game_file_index)
{
	return false;
}

static void game_state_get_scratch_file_reference(s_file_reference *scratch_file_reference)
{
	match_assert(THIS_FILE, 209, scratch_file_reference);

	file_reference_create_from_path(scratch_file_reference, "core\\scratch_save_file.bin", false);
}
