#include "tag_files/files.h"
#include "saved_games/game_state_procs.h"
#include "memory/crc.h"
#include "memory/memory_pool.h"
#include "cseries/cseries.h"
#include "saved_games/game_state_reference.h"
#include "saved_games/game_state_allocation.h"
#include "saved_games/game_state.h"

void *c_gamestate_allocation::allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	return game_state_malloc(name, type, size);
}

void c_gamestate_allocation::deallocate(void *pointer, char const *file, long line)
{
}

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\game_state.cpp"

enum { k_game_state_size = 0x3FE000, k_game_state_cpu_size = k_game_state_size };

struct s_game_state_globals
{
	bool initialized;
	bool locked;
	byte unknown2[0x3270-2];
	byte *base_address;
	long cpu_allocation_size;
	dword allocation_size_checksum;
};

extern s_game_state_globals game_state_globals;

typedef struct _iobuf FILE;
extern "C" int fprintf(FILE *, char const *, ...);
extern "C" __declspec(dllimport) int fopen_s(FILE **, char const *, char const *);
extern "C" __declspec(dllimport) int fflush(FILE *);
extern FILE *game_state_allocation_stream;

void determinism_debug_register_consumer(char const *consumer_name, void *address, long size);

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

void *s_game_state_reference::get() const
{
	return handle ? game_state_globals.base_address + handle : NULL;
}

void s_game_state_reference::set(void const *pointer)
{
	if (pointer)
	{
		handle = static_cast<byte const *>(pointer) - game_state_globals.base_address;
		match_assert(THIS_FILE, 250, handle > 0 && handle < k_game_state_size);
	}
	else
	{
		handle = 0;
	}
}

static void game_state_allocation_record(char const *name, char const *type, long size)
{
	if (!game_state_allocation_stream)
	{
		c_report_directory directory;
		fopen_s(&game_state_allocation_stream, directory.get_path("gamestate.txt"), "w");
	}
	if (game_state_allocation_stream)
	{
		fprintf(game_state_allocation_stream, "%s;%s;%d\n", name ? name : "null", type ? type : "null", size);
		fflush(game_state_allocation_stream);
	}
}

static void game_state_record_allocation_size(long allocation_size)
{
	match_assert(THIS_FILE, 260, !game_state_globals.locked);
	if (!game_state_globals.locked)
	{
		long size = allocation_size;
		crc_checksum_buffer(&game_state_globals.allocation_size_checksum, &size, sizeof(size));
	}
}

void *game_state_malloc(char const *name, char const *type, size_t unaligned_size)
{
	long size = (unaligned_size + 3) & ~3;
	match_assert(THIS_FILE, 458, !game_state_globals.locked);
	match_assert(THIS_FILE, 461, game_state_globals.cpu_allocation_size+size<=k_game_state_cpu_size);

	game_state_allocation_record(name, type, size);
	void *address = game_state_globals.base_address + game_state_globals.cpu_allocation_size;
	game_state_globals.cpu_allocation_size += size;
	game_state_record_allocation_size(size);
	determinism_debug_register_consumer(name, address, size);
	return address;
}

void *game_state_malloc_aligned(char const *name, char const *type, size_t in_size, long alignment_bits)
{
	match_display_assert(THIS_FILE, 486, alignment_bits > 2, "trying to align by hand on boundries of 4 bytes or less is unnessesary", true);
	match_display_assert(THIS_FILE, 487, alignment_bits < 6, "trying to align by hand on boundries greater than 32bytes is silly", true);

	size_t request_size = in_size + (size_t(1) << alignment_bits);
	match_assert(THIS_FILE, 492, request_size >= in_size);
	void *address = game_state_malloc(name, type, request_size);
	size_t mask = long((size_t(1) << alignment_bits) - 1);
	return (void *)(((size_t)address + mask) & ~mask);
}

s_memory_pool *game_state_memory_pool_new(char const *name, size_t size)
{
	long allocation_size = memory_pool_allocation_size((dword)size);
	s_memory_pool *pool = (s_memory_pool *)game_state_malloc(name, "memory pool", allocation_size);
	memory_pool_initialize(pool, name, size, NULL);
	return pool;
}

void const *game_state_get_buffer_address(long *buffer_size)
{
	match_assert(THIS_FILE, 1089, buffer_size);
	*buffer_size = k_game_state_size;
	return game_state_globals.base_address;
}

bool game_is_server(void);
bool game_is_distributed(void);
void console_printf(char const *, ...);
void game_state_upload_to_debug_server(char const *name);
void bug_notify_core_creation(char const *name, bool success);

template<long k_maximum_count>
class c_static_string
{
public:
	c_static_string()
	{
		m_string[0] = '\0';
	}

	char const *print(char const *format, ...);

	char const *get_string() const
	{
		return m_string;
	}

private:
	char m_string[k_maximum_count];
};

void game_state_get_core_file_reference(char const *core_name, s_file_reference *file)
{
	c_static_string<1024> filename;

	match_assert(THIS_FILE, 1442, core_name);
	match_assert(THIS_FILE, 1443, file);

	if (string_is_absolute_path(core_name))
	{
		filename.print("%s.bin", core_name);
	}
	else
	{
		filename.print("core\\%s.bin", core_name);
	}
	file_reference_create_from_path(file, filename.get_string(), false);
}

__declspec(noinline) bool game_state_write_core(char const *name, void *buffer, unsigned long buffer_size)
{
	bool success = false;
	s_file_reference core_file;
	unsigned long file_error_code;

	game_state_get_core_file_reference(name, &core_file);
	file_create_parent_directories_if_not_present(&core_file);
	if (!file_exists(&core_file))
	{
		file_create(&core_file);
	}
	if (file_open(&core_file, FLAG(_permission_write_bit), &file_error_code))
	{
		success = file_write(&core_file, buffer_size, buffer);
		file_close(&core_file);
	}

	return success;
}

bool game_state_read_core(char const *name, void *buffer, unsigned long buffer_size)
{
	bool success = false;
	s_file_reference core_file;
	unsigned long file_error_code;

	game_state_get_core_file_reference(name, &core_file);
	if (file_open(&core_file, FLAG(_permission_read_bit), &file_error_code))
	{
		success = file_read(&core_file, buffer_size, false, buffer);
		file_close(&core_file);
	}

	return success;
}

void game_state_save_core(char const *name)
{
	unsigned long gamestate_proc_flags = 0;
	bool core_creation_success = false;

	if (!game_is_server() && !game_is_distributed())
	{
		gamestate_proc_flags = FLAG(_doesnt_effect_location_after_death_bit) | FLAG(_dont_cancel_pending_game_save_bit) | FLAG(_dont_rebuild_havok_bit);
	}

	game_state_call_before_save_procs(gamestate_proc_flags);
	core_creation_success = game_state_write_core(name, game_state_globals.base_address, k_game_state_size);
	if (core_creation_success)
	{
		console_printf("saved '%s'", name);
		game_state_upload_to_debug_server(name);
	}
	else
	{
		console_printf("error writing '%s'", name);
	}
	bug_notify_core_creation(name, core_creation_success);
	game_state_call_after_save_procs(gamestate_proc_flags);
}

void game_state_dispose_from_old_map(void)
{
}

void game_state_dispose_from_old_structure_bsp(void)
{
}
