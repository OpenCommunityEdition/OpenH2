/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "interface/user_interface_controller.h"
#include "memory/crc.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_xbox.h"
#include "sound/sound_manager.h"
#include "tag_files/files.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\saved_games\\game_state_xbox.cpp"

#define GAME_STATE_TEMPORARY_STORAGE_FILENAME "z:\\savegame.bin"
#define GAME_STATE_PERSISTENT_STORAGE_FILENAME "savegame.bin"
#define GAME_STATE_DEFAULT_DIRECTORY "t:\\"

enum
{
	CPU_PAGE_SIZE = 4096,
	k_game_state_temporary_storage_file_size = 0x40B000
};

/* ---------- types */

struct s_xbox_game_state_globals
{
	bool buffer_allocated;
	void *buffer;
	long buffer_size;
	bool file_open;
	bool file_valid_for_read;
	file_handle file;
};

/* ---------- prototypes */

static void delete_persistent_storage(void);
static bool game_state_get_persistent_storage_path(char *path);
static HANDLE game_state_open_persistent_storage(char const *directory);

/* ---------- globals */

static s_xbox_game_state_globals xbox_game_state_globals;

/* ---------- code */

void *game_state_allocate_buffer(long cpu_size, long gpu_size)
{
	match_assert(THIS_FILE, 50, !xbox_game_state_globals.buffer_allocated);

	match_assert(THIS_FILE, 52, cpu_size>0);
	match_assert(THIS_FILE, 53, gpu_size>0);

	match_assert(THIS_FILE, 56, !(cpu_size&(CPU_PAGE_SIZE-1)));
	match_assert(THIS_FILE, 57, !(gpu_size&(CPU_PAGE_SIZE-1)));

	void *result = _physical_memory_malloc(_memory_stage_game_initialize, "game state", cpu_size + gpu_size, 0, THIS_FILE, 60);

	xbox_game_state_globals.buffer_allocated = true;
	xbox_game_state_globals.buffer = result;
	xbox_game_state_globals.buffer_size = cpu_size + gpu_size;

	return result;
}

void game_state_protect_buffer(void *buffer, long cpu_size, long gpu_size)
{
	XPhysicalProtect(buffer, cpu_size, PAGE_READWRITE);
	XPhysicalProtect((byte *)buffer + cpu_size, gpu_size, PAGE_READWRITE | PAGE_WRITECOMBINE);
}

void game_state_free_buffer(void)
{
	match_assert(THIS_FILE, 88, xbox_game_state_globals.buffer_allocated);

	physical_memory_free(xbox_game_state_globals.buffer);
	xbox_game_state_globals.buffer_allocated = false;
}

void game_state_create_or_open_file(void)
{
	bool volatile success;
	bool volatile done;

	match_assert(THIS_FILE, 102, xbox_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 103, !xbox_game_state_globals.file_open);

	async_create_file(GAME_STATE_TEMPORARY_STORAGE_FILENAME, FLAG(_permission_read_bit) | FLAG(_permission_write_bit), _open_disposition_open_always, 0,
		_async_category_none, _async_priority_generic_blocking, &xbox_game_state_globals.file, &done);
	async_yield_until_done(&done, false);

	success = file_handle_is_valid(xbox_game_state_globals.file);
	if (success)
	{
		async_set_file_size(xbox_game_state_globals.file, k_game_state_temporary_storage_file_size, _async_category_none, _async_priority_generic_blocking, &success, &done);
		async_yield_until_done(&done, false);
	}

	if (success)
	{
		xbox_game_state_globals.file_open = true;
	}
	else
	{
		match_vassert(THIS_FILE, 129, false, csprintf(temporary, "couldn't open or create saved game file (#%d)", GetLastError()));
	}
}

void game_state_close_file(void)
{
	bool volatile done;

	match_assert(THIS_FILE, 140, xbox_game_state_globals.file_open);

	async_close_file(xbox_game_state_globals.file, _async_category_none, _async_priority_generic_blocking, &done);
	async_yield_until_done(&done, false);
	xbox_game_state_globals.file_open = false;
}

unsigned char game_state_write_to_file(void)
{
	long volatile bytes_written;
	bool success = false;
	bool volatile done;

	match_assert(THIS_FILE, 155, xbox_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 156, xbox_game_state_globals.file_open);

	async_write_position(xbox_game_state_globals.file, xbox_game_state_globals.buffer, xbox_game_state_globals.buffer_size, 0,
		_async_category_none, _async_priority_save_game, &bytes_written, &done);
	async_yield_until_done(&done, false);

	if (bytes_written == xbox_game_state_globals.buffer_size)
	{
		xbox_game_state_globals.file_valid_for_read = true;
		success = true;
	}
	else
	{
		match_vassert(THIS_FILE, 172, false, csprintf(temporary, "couldn't write saved game file (#%d)", GetLastError()));
	}

	return success;
}

unsigned char game_state_read_from_file(void)
{
	bool success = true;
	long volatile bytes_read;
	bool volatile done;

	match_assert(THIS_FILE, 183, xbox_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 184, xbox_game_state_globals.file_open);
	match_assert(THIS_FILE, 185, xbox_game_state_globals.file_valid_for_read || recover_saved_games_hack);

	async_read_position(xbox_game_state_globals.file, xbox_game_state_globals.buffer, xbox_game_state_globals.buffer_size, 0,
		_async_category_none, _async_priority_save_game, &bytes_read, &done);
	async_yield_until_done(&done, false);

	if (bytes_read != xbox_game_state_globals.buffer_size)
	{
		success = false;
		match_vassert(THIS_FILE, 196, false, csprintf(temporary, "couldn't read saved game file"));
	}

	return success;
}

bool game_state_read_header_from_persistent_storage(void *header, unsigned long *header_checksum, unsigned long header_size, unsigned long buffer_size, bool *corrupted)
{
	HANDLE handle = game_state_open_persistent_storage(NULL);
	bool success = false;

	if (corrupted)
	{
		*corrupted = false;
	}

	if (handle != INVALID_HANDLE_VALUE)
	{
		unsigned long bytes_read;

		if (SetFilePointer(handle, 0, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER
			&& ReadFile(handle, header, header_size, &bytes_read, NULL)
			&& bytes_read == header_size)
		{
			unsigned long saved_checksum = *header_checksum;
			unsigned long checksum;

			crc_new(&checksum);
			*header_checksum = 0;
			crc_checksum_buffer(&checksum, header, header_size);

			{
				byte checksum_buffer[0x20000];
				long remaining = buffer_size - header_size;

				while (remaining > 0)
				{
					long bytes_to_read = MIN(sizeof(checksum_buffer), remaining);

					if (ReadFile(handle, checksum_buffer, bytes_to_read, &bytes_read, NULL) && bytes_read == bytes_to_read)
					{
						crc_checksum_buffer(&checksum, checksum_buffer, bytes_to_read);
					}

					sound_idle();
					remaining -= bytes_to_read;
				}
			}

			if (checksum == saved_checksum)
			{
				success = true;
			}
			else
			{
				if (corrupted && saved_checksum)
				{
					*corrupted = true;
				}

				error(_error_silent, "checksum failed on persistent storage");
			}
		}
		else
		{
			match_vassert(THIS_FILE, 267, false, csprintf(temporary, "couldn't read header from persistent storage (#%d)", GetLastError()));
			delete_persistent_storage();
		}

		CloseHandle(handle);
	}

	return success;
}

void game_state_write_to_persistent_storage(void *buffer, unsigned long *header_checksum, unsigned long header_size, unsigned long buffer_size)
{
	HANDLE handle = game_state_open_persistent_storage(NULL);

	if (handle != INVALID_HANDLE_VALUE)
	{
		unsigned long bytes_written;
		byte saved_header[2048];

		*header_checksum = 0;

		{
			unsigned long checksum;

			crc_new(&checksum);
			crc_checksum_buffer(&checksum, buffer, k_game_state_file_size);
			*header_checksum = checksum;
		}

		match_assert(THIS_FILE, 302, header_size<sizeof(saved_header));
		csmemcpy(saved_header, buffer, header_size);
		csmemset(buffer, 0, header_size);

		if (SetFilePointer(handle, 0, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER
			&& WriteFile(handle, buffer, buffer_size, &bytes_written, NULL)
			&& bytes_written == buffer_size
			&& SetFilePointer(handle, 0, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER
			&& WriteFile(handle, saved_header, header_size, &bytes_written, NULL)
			&& bytes_written == header_size)
		{
		}
		else
		{
			match_vassert(THIS_FILE, 320, false, csprintf(temporary, "failed to write to persistent storage (#%d)", GetLastError()));
			delete_persistent_storage();
		}

		csmemcpy(buffer, saved_header, header_size);
		CloseHandle(handle);
	}
}

void game_state_read_from_persistent_storage(void *buffer, unsigned long buffer_size)
{
	HANDLE handle = game_state_open_persistent_storage(NULL);

	if (handle != INVALID_HANDLE_VALUE)
	{
		unsigned long bytes_read;

		if (SetFilePointer(handle, 0, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER
			&& ReadFile(handle, buffer, buffer_size, &bytes_read, NULL)
			&& bytes_read == buffer_size)
		{
		}
		else
		{
			match_vassert(THIS_FILE, 352, false, csprintf(temporary, "failed to read from persistent storage (#%d)", GetLastError()));
			delete_persistent_storage();
		}

		CloseHandle(handle);
	}
}

char const *game_state_get_persistent_storage_filename(void)
{
	return GAME_STATE_PERSISTENT_STORAGE_FILENAME;
}

void game_state_create_persistent_storage(char const *name)
{
	HANDLE handle = game_state_open_persistent_storage(GAME_STATE_DEFAULT_DIRECTORY);

	if (handle != INVALID_HANDLE_VALUE)
	{
		CloseHandle(handle);
	}
}

static void delete_persistent_storage(void)
{
	char path[256];

	if (game_state_get_persistent_storage_path(path))
	{
		DeleteFile(path);
	}
}

static bool game_state_get_persistent_storage_path(char *path)
{
	char controller_index = user_interface_controller_get_controller_for_campaign_player(0);

	if (controller_index != k_no_controller && user_interface_controller_get_player_profile_directory(controller_index, path))
	{
		return true;
	}

	return false;
}

static HANDLE game_state_open_persistent_storage(char const *directory)
{
	HANDLE handle = INVALID_HANDLE_VALUE;
	bool success = false;
	char path[256];

	if (directory || game_state_get_persistent_storage_path(path))
	{
		if (directory)
		{
			strcpy(path, directory);
		}
		else
		{
			game_state_get_persistent_storage_path(path);
		}
		strcat(path, GAME_STATE_PERSISTENT_STORAGE_FILENAME);

		handle = CreateFile(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL);
		if (handle != INVALID_HANDLE_VALUE)
		{
			if (GetFileSize(handle, NULL) == k_game_state_temporary_storage_file_size)
			{
				success = true;
			}
			else
			{
				byte empty_header[16384];
				unsigned long bytes_written;

				csmemset(empty_header, 0, sizeof(empty_header));

				if (WriteFile(handle, empty_header, sizeof(empty_header), &bytes_written, NULL)
					&& bytes_written == sizeof(empty_header)
					&& SetFilePointer(handle, k_game_state_temporary_storage_file_size, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER
					&& SetEndOfFile(handle))
				{
					success = true;
				}
				else
				{
					match_vassert(THIS_FILE, 462, false, csprintf(temporary, "couldn't resize persistent storage \"%s\"", path));
					delete_persistent_storage();
				}
			}
		}
		else
		{
			match_vassert(THIS_FILE, 469, false, csprintf(temporary, "couldn't open or create persistent storage \"%s\"", path));
		}
	}

	if (!success)
	{
		if (handle != INVALID_HANDLE_VALUE)
		{
			CloseHandle(handle);
		}
		handle = INVALID_HANDLE_VALUE;
	}

	return handle;
}
