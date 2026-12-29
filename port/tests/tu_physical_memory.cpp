/* ---------- headers */

#include "physical_memory_checks.h"
#include "tu_memset.inc"
#undef THIS_FILE

/* ---------- globals */

bool g_catch_exceptions = true;
#ifdef DEBUG
static bool expect_collision;

/* ---------- code */

/* Catch the TU fatal path at system_exit so the test can check the occupant. */
bool is_debugger_present(void)
{
	return false;
}

void display_assert(char const *, char const *, long line, bool fatal)
{
	CHECK(expect_collision && fatal && line == 173);
	expect_collision = false;
}

void system_exit(int code)
{
	CHECK(code == NONE && !expect_collision);
	throw code;
}

static void check_occupied_range(void)
{
	byte *occupied = (byte *)(k_base + 16 * k_page);
	CHECK(physical_pages_allocate(occupied, k_page, true));
	*occupied = 37;
	expect_collision = true;
	try
	{
		physical_memory_initialize();
		CHECK(false);
	}
	catch (int code)
	{
		CHECK(code == NONE);
	}
	CHECK(!XQueryMemoryProtect(occupied) && *occupied == 37);
	CHECK(physical_pages_free(occupied, k_page));
}

#endif

void error(e_error_priority, char const *, ...)
{
	CHECK(false);
}

static void check_level(byte *first, byte *end)
{
	physical_memory_stage_push(_memory_stage_level_initialize);
	long remaining = physical_memory_get_remaining();
	byte *tags = (byte *)_physical_memory_malloc(_memory_stage_level_initialize, "tag cache",
		k_page + 1, FLAG(_physical_memory_fixed_address_bit) | FLAG(_physical_memory_minidump_bit), __FILE__, __LINE__);
	byte *texture = (byte *)_physical_memory_malloc(_memory_stage_level_initialize, "texture cache",
		k_page, FLAG(_physical_memory_write_combine_bit), __FILE__, __LINE__);
	CHECK(tags == first && texture == end - k_page);
	CHECK(physical_memory_get_remaining() == remaining - 3 * k_page);
	CHECK(physical_memory_range_writable(tags, 2 * k_page));
	CHECK(XQueryMemoryProtect(texture) == (PAGE_READWRITE | PAGE_WRITECOMBINE));
#ifdef DEBUG
	CHECK(*(dword *)tags == 0xbeefbabe && ((dword *)(tags + 2 * k_page))[-1] == 0xbeefbabe);
	CHECK(*(dword *)texture == 0xbeefbabe);
#endif
	check_read_only(tags + 2 * k_page);
	check_read_only(texture - 1);

	unsigned long size;
	CHECK(physical_memory_get_minidump_count() == 1);
	CHECK(physical_memory_get_minidump_block(0, &size) == tags && size == k_page + 1);
	physical_memory_stage_push(_memory_stage_in_level);
	tags[k_page] = 17;
	texture[0] = 29;
	physical_memory_stage_pop(_memory_stage_in_level);
	CHECK(tags[k_page] == 17 && texture[0] == 29);

	physical_memory_free(texture);
	physical_memory_free(tags);
	check_read_only(texture);
	check_read_only(tags);
	check_read_only(tags + 2 * k_page - 1);
	CHECK(!physical_memory_get_minidump_count());
	CHECK(physical_memory_get_remaining() == remaining - 3 * k_page);
	physical_memory_stage_pop(_memory_stage_level_initialize);
	CHECK(physical_memory_get_remaining() == remaining);
}

static void check_startup(void)
{
	physical_memory_initialize();
	byte *first = (byte *)physical_memory_map_physical_address(0x61000);
	CHECK(first == (byte *)k_base && physical_memory_get_remaining() == k_size);
	check_read_only(first);
	check_read_only(first + k_size - 1);
	CHECK(!physical_memory_range_writable(first, 1));
	physical_memory_stage_push(_memory_stage_game_initialize);
	physical_memory_stage_push(_memory_stage_map_configuration);
	check_level(first, first + k_size);
	check_level(first, first + k_size);
	physical_memory_stage_pop(_memory_stage_map_configuration);
	physical_memory_stage_pop(_memory_stage_game_initialize);
	physical_memory_dispose();
	CHECK(!physical_memory_get_remaining() && !XQueryMemoryProtect(first));
}

int main(void)
{
#ifdef DEBUG
	check_occupied_range();
#endif
	check_startup();
	check_startup();
	puts("Verified TU physical pages, stage rollback and restart");
	return 0;
}
