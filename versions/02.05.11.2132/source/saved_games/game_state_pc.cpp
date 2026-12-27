/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"
#include "cseries/debug_memory.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_pc.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\saved_games\\game_state_pc.cpp"

/* ---------- types */

struct s_pc_game_state_globals
{
	bool buffer_allocated;
	void *buffer;
	long buffer_size;
};

/* ---------- globals */

static s_pc_game_state_globals pc_game_state_globals;

/* ---------- code */

void *game_state_allocate_buffer(long cpu_size, long gpu_size)
{
	void *result;

	match_assert(THIS_FILE, 30, !pc_game_state_globals.buffer_allocated);

	match_assert(THIS_FILE, 32, cpu_size>0);
	match_assert(THIS_FILE, 33, gpu_size>0);

	result = match_malloc(THIS_FILE, 35, cpu_size + gpu_size);
	match_assert(THIS_FILE, 36, result);

	pc_game_state_globals.buffer_allocated = true;
	pc_game_state_globals.buffer = result;
	pc_game_state_globals.buffer_size = cpu_size + gpu_size;

	return result;
}

void game_state_protect_buffer(void *buffer, long cpu_size, long gpu_size)
{
	unsigned long old_protection;

	VirtualProtect(buffer, cpu_size + gpu_size, PAGE_READWRITE, &old_protection);
}

void game_state_free_buffer(void)
{
	match_assert(THIS_FILE, 61, pc_game_state_globals.buffer_allocated);

	game_state_reset_mapping();
	match_free(THIS_FILE, 65, pc_game_state_globals.buffer);
	pc_game_state_globals.buffer_allocated = false;
}

/* games are not saved on a PC */

void game_state_create_or_open_file(void)
{
}

void game_state_close_file(void)
{
}

unsigned char game_state_write_to_file(void)
{
	return false;
}

unsigned char game_state_read_from_file(void)
{
	return false;
}

unsigned char game_state_read_header_from_persistent_storage(void *header, unsigned long header_size)
{
	return false;
}

void game_state_write_to_persistent_storage(void *buffer, unsigned long header_size, unsigned long buffer_size)
{
}

void game_state_read_from_persistent_storage(void *buffer, unsigned long buffer_size)
{
}
