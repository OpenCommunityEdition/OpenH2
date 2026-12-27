/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/runtime_state.h"
#include "main/console.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "memory/memory_pool.h"
#include "shell/shell.h"
#include "tag_files/files.h"

/* ---------- constants */

#define RUNTIME_STATE_DEFAULT_CORE_NAME "runtime_state"
#define RUNTIME_STATE_FATAL_ERROR_CORE_NAME "fatal_error_runtime_state"
#ifdef _XBOX
#define RUNTIME_STATE_CORE_DIRECTORY "d:\\core\\"
#else
#define RUNTIME_STATE_CORE_DIRECTORY "core\\"
#endif

enum
{
	k_runtime_state_build_string_length = 32
};

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\cseries\\runtime_state.cpp"

/* ---------- types */

struct s_runtime_state_globals
{
	bool initialized;
	bool locked;
	bool fatal_error_core_saved;
	void *base_address;
	long allocated_size;
	unsigned long size_checksum;
};

struct s_runtime_state_core_header
{
	void *base_address;
	long allocated_size;
	unsigned long size_checksum;
	unsigned long unused[5];
	char build[k_runtime_state_build_string_length];
};

/* ---------- prototypes */

static void runtime_state_save_on_fatal_error(void);
static void runtime_state_get_core_file_reference(char const *core_name, file_reference *file);

/* ---------- globals */

s_runtime_state_globals g_runtime_state_globals;

/* ---------- public code */

void runtime_state_initialize(void)
{
	if (!g_runtime_state_globals.initialized)
	{
		g_runtime_state_globals.base_address = runtime_state_allocate_buffer(k_runtime_state_size);
		match_assert(THIS_FILE, 60, g_runtime_state_globals.base_address);
		debug_track_nonheap_alloc(g_runtime_state_globals.base_address, k_runtime_state_size, _debug_memory_type_normal, THIS_FILE, 61, "runtime state buffer", "", NULL);
		g_runtime_state_globals.allocated_size = 0;
		g_runtime_state_globals.initialized = true;
		errors_add_fatal_error_callback(runtime_state_save_on_fatal_error);
	}
}

void runtime_state_dispose(void)
{
	if (g_runtime_state_globals.initialized)
	{
		debug_track_nonheap_free(g_runtime_state_globals.base_address, THIS_FILE, 77);
		runtime_state_free_buffer(g_runtime_state_globals.base_address);
		csmemset(&g_runtime_state_globals, 0, sizeof(g_runtime_state_globals));
	}
}

void runtime_state_initialize_for_new_map(void)
{
	g_runtime_state_globals.locked = true;
}

void runtime_state_dispose_from_old_map(void)
{
}

void *runtime_state_malloc(char const *name, char const *type, long size)
{
	void *result;

	match_assert(THIS_FILE, 107, !(size&3));
	match_assert(THIS_FILE, 110, !g_runtime_state_globals.locked);
	match_assert(THIS_FILE, 113, g_runtime_state_globals.allocated_size+size<=k_runtime_state_size);

	result = offset_pointer(g_runtime_state_globals.base_address, g_runtime_state_globals.allocated_size);
	g_runtime_state_globals.allocated_size += size;
	crc_checksum_buffer(&g_runtime_state_globals.size_checksum, &size, sizeof(size));

	return result;
}

s_data_array *runtime_state_data_new(char const *name, long maximum_count, long size)
{
	long allocation_size = data_allocation_size(maximum_count, size);
	s_data_array *data = (s_data_array *)runtime_state_malloc(name, "data array", allocation_size);

	data_initialize(data, name, maximum_count, size);

	return data;
}

memory_pool *runtime_state_memory_pool_new(char const *name, long size)
{
	long allocation_size = memory_pool_allocation_size(size);
	memory_pool *pool = (memory_pool *)runtime_state_malloc(name, "memory pool", allocation_size);

	memory_pool_initialize(pool, name, size);

	return pool;
}

static void runtime_state_save_on_fatal_error(void)
{
	if (!g_runtime_state_globals.fatal_error_core_saved)
	{
		runtime_state_save_core(RUNTIME_STATE_FATAL_ERROR_CORE_NAME);
		g_runtime_state_globals.fatal_error_core_saved = true;
	}
}

void runtime_state_save_default(void)
{
	runtime_state_save_core(RUNTIME_STATE_DEFAULT_CORE_NAME);
}

void runtime_state_load_default(void)
{
	runtime_state_load_core(RUNTIME_STATE_DEFAULT_CORE_NAME);
}

void runtime_state_save_core(char const *core_name)
{
	file_reference file;
	unsigned long file_open_error;

	runtime_state_get_core_file_reference(core_name, &file);
	file_create_parent_directories_if_not_present(&file);

	if (!file_exists(&file))
	{
		file_create(&file);
	}

	if (file_open(&file, FLAG(_permission_write_bit), &file_open_error))
	{
		s_runtime_state_core_header header;

		header.base_address = g_runtime_state_globals.base_address;
		header.allocated_size = g_runtime_state_globals.allocated_size;
		header.size_checksum = g_runtime_state_globals.size_checksum;
		csstrnzcpy(header.build, BUILD_STRING, sizeof(header.build));
		file_write(&file, sizeof(header), &header);
		file_write(&file, g_runtime_state_globals.allocated_size, g_runtime_state_globals.base_address);
		file_close(&file);
		console_printf("saved '%s'", core_name);
	}
}

static void runtime_state_get_core_file_reference(char const *core_name, file_reference *file)
{
	char path[1024];

	match_assert(THIS_FILE, 159, core_name);
	match_assert(THIS_FILE, 160, file);

	csnzprintf(path, sizeof(path), RUNTIME_STATE_CORE_DIRECTORY "%s.prs", core_name);
	file_reference_create_from_path(file, path, false);
}

void runtime_state_load_core(char const *core_name)
{
	file_reference file;
	unsigned long file_open_error;
	bool loaded = false;

	runtime_state_get_core_file_reference(core_name, &file);

	if (file_open(&file, FLAG(_permission_read_bit), &file_open_error))
	{
		s_runtime_state_core_header header;

		loaded = file_read(&file, sizeof(header), false, &header);
		if (loaded)
		{
			if (header.base_address != g_runtime_state_globals.base_address
				|| header.allocated_size != g_runtime_state_globals.allocated_size
				|| header.size_checksum != g_runtime_state_globals.size_checksum
				|| strncmp(header.build, BUILD_STRING, sizeof(header.build)) != 0)
			{
				match_vwarn(THIS_FILE, 250, false, "runtime state does not match executable");
			}

			file_read(&file, g_runtime_state_globals.allocated_size, false, g_runtime_state_globals.base_address);
		}

		file_close(&file);
	}

	if (loaded)
	{
		debug_break();
	}
	else
	{
		error(_error_silent, "could not load runtime state file '%s.%s'", core_name, ".prs");
	}
}

bool runtime_state_upload_init(file_reference *file)
{
	runtime_state_get_core_file_reference(RUNTIME_STATE_FATAL_ERROR_CORE_NAME, file);

	return true;
}

bool runtime_state_upload_query(file_reference *file)
{
	runtime_state_get_core_file_reference(RUNTIME_STATE_FATAL_ERROR_CORE_NAME, file);

	return true;
}

void runtime_state_upload_complete(void)
{
}
