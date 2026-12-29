/* ---------- headers */

#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "main/main.h"
#include "xbox/tu_system.h"

#include <stdarg.h>
#include <stdio.h>
#include "tu_memset.inc"
#include "tu_memcpy.inc"
#include "tu_strings.inc"
#include "tu_system.inc"

/* ---------- constants */

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- globals */

bool g_catch_exceptions = true;
static int halts;

/* ---------- code */

void main_halt_and_catch_fire(void)
{
	halts++;
}

#ifdef DEBUG
void display_assert(char const *, char const *, long, bool)
{
	CHECK(false);
}

void debug_memory_get_tracked_sizes(long *heap, long *nonheap)
{
	*heap = 133;
	*nonheap = 199;
}
#endif

static void check_allocations(void)
{
	void *tracked = system_malloc_tracked(17, __FILE__, __LINE__, "test", NULL, NULL);
	CHECK(tracked && system_get_used_memory_size(tracked) == k_physical_memory_page_size);
	system_free_tracked(tracked, __FILE__, __LINE__);

	CHECK(!system_malloc_aligned(1, -1));
	CHECK(!system_malloc_aligned(1, LONG_BITS - 1));
	static long const alignments[] = { 4, 12, 13, 14 };
	for (long bits : alignments)
	{
		unsigned int alignment = 1U << bits;
		unsigned int header = MAX(alignment, (unsigned int)k_physical_memory_page_size);
		byte *p = (byte *)system_malloc_aligned(4097, bits);
		CHECK(p && !((unsigned int)p & (alignment - 1)));
		CHECK(system_get_used_memory_size_aligned(p) == header + 8192);
		p[0] = 29;
		p[4096] = 37;
		CHECK(!system_realloc_aligned(p, UINT_MAX, bits) && p[0] == 29 && p[4096] == 37);
		byte *q = (byte *)system_realloc_aligned(p, 8193, bits);
		CHECK(q && !((unsigned int)q & (alignment - 1)));
		CHECK(q[0] == 29 && q[4096] == 37);
		CHECK(system_get_used_memory_size_aligned(q) == header + 12288);
		system_free_aligned(q);
	}
}

void check_threads(void);

int main(void)
{
	check_threads();
	check_threads();
	puts("Verified TU thread identity, locking, events and semaphore counts across restart");
	check_allocations();
	char text[64];
	system_get_user_name(text, sizeof(text));
	CHECK(!strcmp(text, "xbox"));
	system_get_date_and_time(text, sizeof(text), false);
	CHECK(strlen(text) == 21 && text[2] == '.' && text[5] == '.' && text[8] == ' ' &&
		text[11] == ':' && text[14] == ':' && text[17] == '.');
	system_get_date_and_time(text, sizeof(text), true);
	CHECK(strlen(text) == 13 && text[6] == '_');
	CHECK(system_seconds() > 0);
	unsigned long start = system_milliseconds();
	system_sleep(0);
	system_sleep(1);
	CHECK(system_milliseconds() - start < 0x80000000UL);

	s_system_memory_information info;
	system_memory_information_get(&info);
	CHECK(info.total > 0 && info.free >= 0 && info.free <= info.total);
#ifdef DEBUG
	CHECK(info.tracked_heap_size == 133 && info.tracked_nonheap_size == 199);
#else
	CHECK(!info.tracked_heap_size && !info.tracked_nonheap_size);
#endif
	system_exit(EXIT_SUCCESS);
	CHECK(halts == 1);
	system_exit(NONE);
	CHECK(halts == 2);
	puts("Verified TU aligned allocations, system information and exit dispatch");
	return 0;
}
