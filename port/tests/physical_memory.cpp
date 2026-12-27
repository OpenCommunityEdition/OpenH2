/* ---------- headers */

#include "cache/physical_memory_map.h"
#include "cseries/cseries_errors.h"
#include "xbox/physical_memory.h"
#include "xbox/physical_pages.h"

#include <stdio.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <errno.h>
#include <unistd.h>
#endif

#include "memory_callers.inc"

/* ---------- constants */

enum
{
	k_base = 0x80061000,
	k_size = 0x30e4000,
	k_page = k_physical_memory_page_size
};

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- globals */

static long errors;

/* Only the fields read by the isolated offline map configuration caller. */
struct game_options
{
	long game_mode;
	char game_simulation;
	bool campaign_is_cooperative;
};

static struct
{
	e_map_memory_configuration map_memory_configuration;
} main_game_globals;

static c_physical_memory_allocation allocation(_memory_stage_map_configuration, "map");
static byte *map;
static long map_initializations;

/* ---------- code */

/* Count rejected calls without linking the Xbox reporting subsystem. */
void error(e_error_priority, char const *, ...)
{
	errors++;
}

static bool online_connection_established(void)
{
	return false;
}

static void map_initialize(e_map_memory_configuration configuration)
{
	CHECK(!map && configuration == main_game_globals.map_memory_configuration);
	map = (byte *)allocation.allocate(k_page - 1);
	CHECK(map);
	map_initializations++;
}

static void map_dispose(void)
{
	CHECK(map);
	allocation.deallocate(map);
	map = NULL;
}

static s_map_memory_configuration_procs const map_memory_configuration_procs[] =
{
	{ map_dispose, map_initialize }
};

#include "map_configuration.inc"

static void check_read_only(byte *address)
{
	CHECK(XQueryMemoryProtect(address) == PAGE_READONLY);
#ifdef _WIN32
	MEMORY_BASIC_INFORMATION info;
	CHECK(VirtualQuery(address, &info, sizeof(info)) == sizeof(info));
	CHECK(info.State == MEM_COMMIT && info.Protect == PAGE_READONLY);
#else
	/* Let the kernel attempt the write without delivering a signal. */
	int descriptors[2];
	CHECK(pipe(descriptors) == 0);
	CHECK(write(descriptors[1], "x", 1) == 1);
	CHECK(read(descriptors[0], address, 1) == -1 && errno == EFAULT);
	close(descriptors[0]);
	close(descriptors[1]);
#endif
}

static void check_occupied_range(void)
{
	byte *occupied = (byte *)(k_base + 16 * k_page);
	CHECK(physical_pages_allocate(occupied, k_page));
	*occupied = 37;
	physical_memory_initialize();
	CHECK(errors == 1 && !physical_memory_get_remaining());
	CHECK(!physical_memory_map_physical_address(0x61000));
	physical_memory_dispose();
	CHECK(*occupied == 37);
	CHECK(physical_pages_free(occupied, k_page));
	errors = 0;
}

static void check_level(byte *first, byte *end)
{
	physical_memory_stage_push(_memory_stage_level_initialize);
	long remaining = physical_memory_get_remaining();
	byte *tags = (byte *)_physical_memory_malloc(_memory_stage_level_initialize, "tag cache",
		k_page + 1, FLAG(_physical_memory_fixed_address_bit), THIS_FILE, __LINE__);
	byte *texture = (byte *)_physical_memory_malloc(_memory_stage_level_initialize, "texture cache",
		k_page, FLAG(_physical_memory_write_combine_bit), THIS_FILE, __LINE__);
	CHECK(tags == first && texture == end - k_page);
	CHECK(physical_memory_get_remaining() == remaining - 3 * k_page);
	CHECK(XQueryMemoryProtect(texture) == (PAGE_READWRITE | PAGE_WRITECOMBINE));
	CHECK(physical_memory_range_writable(tags, 2 * k_page));
	tags[k_page] = 17;
	texture[0] = 29;

	physical_memory_stage_push(_memory_stage_in_level);
	physical_memory_stage_push(k_memory_stage_count);
	physical_memory_free(texture);
	physical_memory_stage_pop(_memory_stage_level_initialize);
	CHECK(errors == 3 && texture[0] == 29);
	errors = 0;
	CHECK(!_physical_memory_malloc(_memory_stage_level_initialize, "wrong stage", 1, 0, THIS_FILE, __LINE__));
	physical_memory_stage_pop(_memory_stage_in_level);
	physical_memory_stage_pop(_memory_stage_level_initialize);
	CHECK(errors == 2 && physical_memory_get_remaining() == remaining - 3 * k_page);
	errors = 0;

	CHECK(XPhysicalProtect(tags + k_page, 1, PAGE_READONLY));
	CHECK(!physical_memory_range_writable(tags + k_page - 1, 2));
	CHECK(physical_memory_range_writable(tags, k_page));
	CHECK(tags[k_page] == 17);
	physical_memory_free(tags);
	check_read_only(tags);
	check_read_only(tags + 2 * k_page - 1);
	physical_memory_free(texture);
	physical_memory_free(texture);
	CHECK(errors == 1);
	errors = 0;
	CHECK(physical_memory_get_remaining() == remaining - 3 * k_page);
	physical_memory_stage_pop(_memory_stage_level_initialize);
	CHECK(physical_memory_get_remaining() == remaining);
	CHECK(physical_memory_range_writable(first + 2 * k_page, k_page));
	check_read_only(texture);
}

static void check_capacity(void)
{
	physical_memory_stage_push(_memory_stage_map_configuration);
	long remaining = physical_memory_get_remaining();
	CHECK(!_physical_memory_malloc(_memory_stage_map_configuration, "overflow", LONG_MAX, 0, THIS_FILE, __LINE__));
	CHECK(!_physical_memory_malloc(_memory_stage_map_configuration, "zero", 0, 0, THIS_FILE, __LINE__));
	CHECK(!_physical_memory_malloc(_memory_stage_map_configuration, "negative", -1, 0, THIS_FILE, __LINE__));
	CHECK(!_physical_memory_malloc(_memory_stage_map_configuration, "large", remaining + 1, 0, THIS_FILE, __LINE__));
	CHECK(physical_memory_get_remaining() == remaining);
	/* The parent game state occupies the first of 64 journal entries. */
	void *blocks[63];
	for (unsigned long index = 0; index < NUMBEROF(blocks); index++)
	{
		blocks[index] = _physical_memory_malloc(_memory_stage_map_configuration, "page", 1, 0, THIS_FILE, __LINE__);
		CHECK(blocks[index]);
	}
	CHECK(!_physical_memory_malloc(_memory_stage_map_configuration, "journal full", 1, 0, THIS_FILE, __LINE__));
	CHECK(physical_memory_get_remaining() == remaining - (long)NUMBEROF(blocks) * k_page);
	for (void *block : blocks)
		physical_memory_free(block);
	void *last = _physical_memory_malloc(_memory_stage_map_configuration, "remaining",
		physical_memory_get_remaining(), 0, THIS_FILE, __LINE__);
	CHECK(last == (void *)k_base && !physical_memory_get_remaining());
	CHECK(!_physical_memory_malloc(_memory_stage_map_configuration, "full", 1, 0, THIS_FILE, __LINE__));
	physical_memory_free(last);
	physical_memory_stage_pop(_memory_stage_map_configuration);
	CHECK(physical_memory_get_remaining() == remaining);
}

static void check_startup(void)
{
	physical_memory_initialize();
	CHECK(physical_memory_get_remaining() == k_size);
	byte *first = (byte *)physical_memory_map_physical_address(0x61000);
	CHECK(first == (void *)k_base && XQueryMemoryProtect(first) == PAGE_READWRITE);
	CHECK(physical_memory_map_physical_address(0x61000 + k_size - 1) == first + k_size - 1);
	CHECK(!physical_memory_map_physical_address(0x60fff));
	CHECK(!physical_memory_map_physical_address(0x61000 + k_size));
	CHECK(!physical_memory_map_physical_address(k_base));
	CHECK(!XPhysicalProtect(first + k_size - 1, 2, PAGE_READONLY));
	CHECK(!XPhysicalProtect(first, ULONG_MAX, PAGE_READONLY));
	CHECK(!XPhysicalProtect(first, k_page, 0));
	CHECK(!XPhysicalFree(first + k_page));
	CHECK(!physical_memory_range_writable(first, LONG_MAX));
	CHECK(*first == 0);
	*first = 71;
	physical_memory_initialize();
	physical_memory_stage_pop(_memory_stage_initial);
	physical_memory_stage_push(_memory_stage_map_configuration);
	CHECK(errors == 3 && *first == 71);
	errors = 0;

	physical_memory_stage_push(_memory_stage_game_initialize);
	byte *state = (byte *)game_state_allocate_buffer(k_game_state_cpu_size, k_game_state_gpu_size);
	CHECK(state == first + k_size - k_game_state_file_size);
	game_state_set_buffer_protection(state, k_game_state_cpu_size, k_game_state_gpu_size);
	CHECK(XQueryMemoryProtect(state + k_game_state_cpu_size - 1) == PAGE_READWRITE);
	CHECK(XQueryMemoryProtect(state + k_game_state_cpu_size) == (PAGE_READWRITE | PAGE_WRITECOMBINE));
	state[0] = 42;
	CHECK(*(byte *)physical_memory_map_physical_address((unsigned long)state & 0x7fffffff) == 42);

	map_initializations = 0;
	main_game_configure_map_memory(NULL);
	CHECK(main_game_globals.map_memory_configuration == _map_memory_configuration_multiplayer);
	main_game_configure_map_memory(NULL);
	CHECK(map_initializations == 1);
	unsigned long size;
	CHECK(map == state - k_page && physical_memory_get_minidump_count() == 1);
	CHECK(physical_memory_get_minidump_block(0, &size) == map && size == k_page - 1);
	map[0] = 63;
	check_level(first, map);
	check_level(first, map);
	CHECK(map[0] == 63 && state[0] == 42);
	game_options campaign = { _game_mode_campaign, _game_simulation_local, false };
	main_game_configure_map_memory(&campaign);
	CHECK(main_game_globals.map_memory_configuration == _map_memory_configuration_campaign);
	CHECK(map_initializations == 2 && map == state - k_page && physical_memory_get_minidump_count() == 1);
	map_dispose();
	main_game_globals.map_memory_configuration = _map_memory_configuration_none;
	CHECK(!physical_memory_get_minidump_count());
	physical_memory_stage_pop(_memory_stage_map_configuration);
	check_capacity();
	CHECK(state[0] == 42);
	game_state_free_buffer();
	physical_memory_stage_pop(_memory_stage_game_initialize);
	CHECK(physical_memory_get_remaining() == k_size);
	physical_memory_dispose();
	CHECK(!physical_memory_get_remaining() && !XQueryMemoryProtect(first));
	CHECK(!physical_memory_map_physical_address(0x61000));
	CHECK(!errors);
}

int main(void)
{
	check_occupied_range();
	check_startup();
	check_startup();
	puts("Verified sep27 physical memory, game state, stage rollback and restart");
	return 0;
}
