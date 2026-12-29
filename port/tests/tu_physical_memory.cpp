/* ---------- headers */

#include "physical_memory_checks.h"
#include "xbox/system_pages.h"
#include "cseries/cseries_system_memory.h"
#ifndef _WIN32
#include <sys/mman.h>
#endif
#include "tu_memset.inc"
#include "tu_memcpy.inc"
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

static void check_released(byte *base)
{
#ifdef _WIN32
	MEMORY_BASIC_INFORMATION info;
	CHECK(VirtualQuery(base, &info, sizeof(info)) == sizeof(info));
	CHECK(info.State == MEM_FREE);
#else
	byte state;
	CHECK(mincore(base, k_page, &state) == -1 && errno == ENOMEM);
#endif
}

static void check_array_pages(void)
{
	byte *data = (byte *)system_malloc(3 * k_page);
	CHECK(data && !XQueryMemoryProtect(data));
	data[k_page] = 31;
	CHECK(system_pages_protect(data + k_page, k_page, false));
	check_host_read_only(data + k_page);
	CHECK(system_get_used_memory_size(data) == 3 * k_page);
	CHECK(!system_pages_protect(data + 1, k_page, true));
	CHECK(!system_pages_protect(data, k_page - 1, true));
	CHECK(!system_pages_protect(data + 2 * k_page, 2 * k_page, true));
#ifdef DEBUG
	CHECK(!system_pages_protect(data - k_page, k_page, true));
	CHECK(!system_pages_protect(data + 3 * k_page, k_page, true));
	check_host_read_only(data - k_page);
	check_host_read_only(data + 3 * k_page);
#endif
	CHECK(system_pages_protect(data + k_page, k_page, true));
	CHECK(data[k_page] == 31);
	data[k_page] = 32;
	system_free(data);
	CHECK(!system_pages_protect(data, k_page, false));
}

static void check_system_pages(void)
{
	static unsigned int const sizes[] = { 1, k_page - 1, k_page, k_page + 1, 3 * k_page };
	CHECK(system_memory_get_alignment_bits() == 12);
	system_heap_validate();

	byte *other = (byte *)system_malloc(1);
	CHECK(other);
	*other = 13;
	for (unsigned int size : sizes)
	{
		unsigned int rounded = (size + k_page - 1) & ~(k_page - 1);
		byte *p = (byte *)system_malloc(size);
		CHECK(p && !((unsigned int)p & (k_page - 1)));
		CHECK(system_get_used_memory_size(p) == rounded);
		/* debug_get_used_memory_size passes the aligned header inside the first page. */
		CHECK(system_get_used_memory_size(p + 16) == rounded);
		CHECK(!*p && !p[rounded - 1]);
#ifdef DEBUG
		check_host_read_only(p - 1);
		check_host_read_only(p + rounded);
#endif
		*p = 29;
		p[size - 1] = 29;
		CHECK(!system_realloc(p, UINT_MAX) && *p == 29 && p[size - 1] == 29);
		byte *q = (byte *)system_realloc(p, size);
		CHECK(q && *q == 29 && q[size - 1] == 29);
#ifdef DEBUG
		CHECK(q != p);
#else
		CHECK((q == p) == (size == rounded));
#endif
		if (q != p)
			check_released(p);
		byte *grown = (byte *)system_realloc(q, rounded + k_page);
		CHECK(grown && grown != q && *grown == 29 && grown[size - 1] == 29);
		check_released(q);
		CHECK(system_get_used_memory_size(grown) == rounded + k_page && !grown[rounded]);
		byte *small = (byte *)system_realloc(grown, 1);
		CHECK(small && small != grown && *small == 29 && system_get_used_memory_size(small) == k_page);
		check_released(grown);
		CHECK(!system_realloc(small, 0));
		check_released(small);
		CHECK(*other == 13 && system_get_used_memory_size(other) == k_page);
	}
	system_free(other);
	check_released(other);
}

static void check_physical_allocations(byte *first)
{
	/* TU XMemAllocDefault asks for 32-byte alignment for 0xa5821234. */
	byte *sound = (byte *)XPhysicalAlloc(17, 0xffffffff, 32, PAGE_READWRITE);
	CHECK(sound && !((unsigned long)sound & 31) && XPhysicalSize(sound) == k_page);
	CHECK(!*sound);
	*sound = 37;
	byte *other = (byte *)XPhysicalAlloc(k_page + 1, 0xffffffff, 32768, PAGE_READONLY);
	CHECK(other && !((unsigned long)other & 32767) && XPhysicalSize(other) == 2 * k_page);
	check_read_only(other);
	check_read_only(other + k_page);
	CHECK(XPhysicalProtect(other + k_page, 1, PAGE_READWRITE | PAGE_NOCACHE));
	CHECK(XQueryMemoryProtect(other + k_page) == (PAGE_READWRITE | PAGE_NOCACHE));
	other[k_page] = 29;
	CHECK(!XPhysicalProtect(other + k_page, k_page + 1, PAGE_READONLY));
	CHECK(!XPhysicalFree(other + k_page));
	CHECK(!XPhysicalAlloc(1, 0xffffffff, 3, PAGE_READWRITE));
	CHECK(!XPhysicalAlloc(ULONG_MAX, 0xffffffff, 16, PAGE_READWRITE));
	CHECK(!XPhysicalAlloc(ULONG_MAX - k_page + 1, 0xffffffff, 32768, PAGE_READWRITE));
	CHECK(!XPhysicalAlloc(k_page, 0x61000, 0, PAGE_READWRITE));
	CHECK(*sound == 37 && XPhysicalFree(sound));
	CHECK(!XPhysicalSize(sound) && !XQueryMemoryProtect(sound));
	check_released(sound);
	CHECK(other[k_page] == 29);
	check_read_only(other);
	CHECK(XPhysicalFree(other));
	check_released(other);
	check_read_only(first);
	CHECK(XPhysicalSize(first) == k_size);
}

static void check_startup(void)
{
	physical_memory_initialize();
	byte *first = (byte *)physical_memory_map_physical_address(0x61000);
	CHECK(first == (byte *)k_base && physical_memory_get_remaining() == k_size);
	check_system_pages();
	check_array_pages();
	check_physical_allocations(first);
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
	byte *other = (byte *)XPhysicalAlloc(k_page, 0xffffffff, 16, PAGE_READWRITE | PAGE_WRITECOMBINE);
	CHECK(other);
	*other = 51;
	check_startup();
	check_startup();
	CHECK(*other == 51 && XQueryMemoryProtect(other) == (PAGE_READWRITE | PAGE_WRITECOMBINE));
	CHECK(XPhysicalFree(other));
	check_released(other);
	puts("Verified TU system and physical pages, stage rollback and restart");
	return 0;
}
