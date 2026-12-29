/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "cseries/cseries_errors.h"

#ifdef OPENH2_NATIVE
/* port: use the native page services for the fixed physical reservation. */
#include "xbox/physical_memory.h"
#include <stdio.h>
#else
#include <xtl.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\cache\\physical_memory_map.cpp"

enum
{
	k_physical_memory_base_address = 0x80061000,
	k_physical_memory_allocation_mask = 0x7fffffff,
	k_physical_memory_cached_address_bit = 0x80000000,
	k_physical_memory_total_size = 0x30e4000,
	k_maximum_physical_allocations = 64
};

/* ---------- types */

struct s_physical_memory_journal_entry
{
	memory_stage stage;
	char const *name;
	long size;
	unsigned long flags;
	char const *file;
	long line;
	void *address;
};

struct s_physical_memory_globals
{
	memory_stage current_stage;
	long low_address;
	long hi_address;
	long low_stage_address[k_memory_stage_count];
	long hi_stage_address[k_memory_stage_count];
	s_physical_memory_journal_entry journal[k_maximum_physical_allocations];
};

/* ---------- prototypes */

static void physical_memory_mark_free_as_read_only(void);
static void memory_set_4byte(void *ptr, long value, long length);

/* ---------- globals */

s_physical_memory_globals physical_memory_globals;
static unsigned int g_extra_physical_memory_size;
bool debug_physical_memory;

/* ---------- code */

static void memory_set_4byte(void *ptr, long value, long length)
{
	long count = length / 4;
	long *long_ptr = (long *)ptr;

	match_assert(THIS_FILE, 76, (length % 4) == 0);

	for (long index = 0; index < count; index++)
	{
		long_ptr[index] = value;
	}
}

static void physical_memory_mark_free_as_read_only(void)
{
	long start_address = physical_memory_globals.low_stage_address[physical_memory_globals.current_stage];
	long end_address = physical_memory_globals.hi_stage_address[physical_memory_globals.current_stage];
	long size = end_address - start_address;

	match_assert(THIS_FILE, 94, size == physical_memory_round_up_allocation_size(size));
	XPhysicalProtect((void *)(start_address | k_physical_memory_cached_address_bit), size, PAGE_READONLY);
}

void physical_memory_initialize(void)
{
	long size = k_physical_memory_total_size;

	csmemset(&physical_memory_globals, 0, sizeof(physical_memory_globals));
	physical_memory_globals.current_stage = _memory_stage_initial;
	physical_memory_globals.low_address = k_physical_memory_base_address & k_physical_memory_allocation_mask;
	physical_memory_globals.hi_address = physical_memory_globals.low_address + size;
	physical_memory_globals.low_stage_address[physical_memory_globals.current_stage] = physical_memory_globals.low_address;
	physical_memory_globals.hi_stage_address[physical_memory_globals.current_stage] = physical_memory_globals.hi_address;

	void *initial_physical_allocation = XPhysicalAlloc(size, k_physical_memory_base_address & k_physical_memory_allocation_mask, 0, PAGE_READONLY);
	match_vassert(THIS_FILE, 173, initial_physical_allocation != NULL, "initial physical allocation failed");
#ifdef OPENH2_NATIVE
	/* port: the shell cannot start without the reservation, even with assertions disabled. */
	if (!initial_physical_allocation)
	{
		fputs("OpenH2: initial physical allocation failed\n", stderr);
		exit(EXIT_FAILURE);
	}
#endif
}

void physical_memory_dispose(void)
{
	csmemset(&physical_memory_globals, 0, sizeof(physical_memory_globals));
	XPhysicalFree((void *)k_physical_memory_base_address);
}

void physical_memory_stage_push(memory_stage stage)
{
	memory_stage new_stage = (memory_stage)(physical_memory_globals.current_stage + 1);

	match_assert(THIS_FILE, 191, stage == new_stage);

	physical_memory_globals.low_stage_address[physical_memory_globals.current_stage + 1] = physical_memory_globals.low_stage_address[physical_memory_globals.current_stage];
	physical_memory_globals.hi_stage_address[physical_memory_globals.current_stage + 1] = physical_memory_globals.hi_stage_address[physical_memory_globals.current_stage];
	physical_memory_globals.current_stage = new_stage;

	match_assert(THIS_FILE, 201, (physical_memory_globals.low_stage_address[new_stage]&k_physical_memory_page_mask)==0);
	match_assert(THIS_FILE, 202, (physical_memory_globals.hi_stage_address[new_stage]&k_physical_memory_page_mask)==0);
}

void physical_memory_stage_pop(memory_stage stage)
{
	match_assert(THIS_FILE, 209, stage == physical_memory_globals.current_stage);
	match_assert(THIS_FILE, 210, stage != _memory_stage_initial);

	bool physical_memory_was_not_released = false;

	for (s_physical_memory_journal_entry *journal = physical_memory_get_next_journal_entry(stage, NULL);
		journal != NULL;
		journal = physical_memory_get_next_journal_entry(stage, journal))
	{
		error(_error_silent, "physical memory %s %s %d length %d allocated", journal->name, journal->file, journal->line, journal->size);
		physical_memory_was_not_released = true;
	}

	match_vassert(THIS_FILE, 223, !physical_memory_was_not_released, "failed to free physical memory before physical_memory_stage_pop");

	physical_memory_globals.current_stage = (memory_stage)(physical_memory_globals.current_stage - 1);
	physical_memory_mark_free_as_read_only();
}

void *_physical_memory_malloc(memory_stage stage, char const *name, long size, unsigned long flags, char const *file, long line)
{
	match_assert(THIS_FILE, 236, stage != _memory_stage_initial);
	match_assert(THIS_FILE, 237, stage == physical_memory_globals.current_stage);

	void *result = NULL;
	memory_stage current_stage = physical_memory_globals.current_stage;
	long rounded_size = physical_memory_round_up_allocation_size(size);
	long current_address_low = physical_memory_globals.low_stage_address[current_stage];
	long current_address_hi = physical_memory_globals.hi_stage_address[current_stage];

	if (TEST_BIT(flags, _physical_memory_fixed_address_bit))
	{
		long new_address_low = current_address_low + rounded_size;

		if (new_address_low <= current_address_hi)
		{
			physical_memory_globals.low_stage_address[current_stage] = new_address_low;
			result = (void *)current_address_low;
		}
	}
	else
	{
		long new_address_hi = current_address_hi - rounded_size;

		if (new_address_hi >= current_address_low)
		{
			physical_memory_globals.hi_stage_address[current_stage] = new_address_hi;
			result = (void *)new_address_hi;
		}
	}

	match_assert(THIS_FILE, 267, (((long)result)&k_physical_memory_page_mask)==0);

	if (result != NULL)
	{
		result = (void *)((unsigned long)result | k_physical_memory_cached_address_bit);
	}

	if (result != NULL)
	{
		unsigned long protection = PAGE_READWRITE;

		if (TEST_BIT(flags, _physical_memory_write_combine_bit))
		{
			protection |= PAGE_WRITECOMBINE;
		}

		XPhysicalProtect(result, rounded_size, protection);
	}

	if (result != NULL)
	{
		s_physical_memory_journal_entry *journal_entry = physical_memory_get_free_journal_entry();

#ifdef DEBUG
		memory_set_4byte(result, 0xbeefbabe, rounded_size);
#endif
		match_vassert(THIS_FILE, 296, journal_entry != NULL, "exceeded k_maximum_physical_allocations");

		journal_entry->address = result;
		journal_entry->file = file;
		journal_entry->flags = flags;
		journal_entry->line = line;
		journal_entry->name = name;
		journal_entry->size = size;
		journal_entry->stage = stage;
	}

	if (result != NULL)
	{
		match_assert(THIS_FILE, 310, physical_memory_range_writable(result, size));
	}

	match_assert(THIS_FILE, 313, result != NULL);

	if (debug_physical_memory)
	{
		error(_error_delayed, "physical_memory_malloc %s %ld%s at 0x%08X, remaining: %ld",
			name,
			size,
			TEST_BIT(flags, _physical_memory_fixed_address_bit) ? " (fixed)" : "",
			result,
			physical_memory_get_remaining());
	}

	return result;
}

void physical_memory_free(void *base_address)
{
	s_physical_memory_journal_entry *journal_entry = physical_memory_get_journal_entry(base_address);

	match_assert(THIS_FILE, 332, journal_entry->stage == physical_memory_globals.current_stage);
	XPhysicalProtect(journal_entry->address, journal_entry->size, PAGE_READONLY);
	physical_memory_free_journal_entry(journal_entry);
}

void *physical_memory_map_physical_address(unsigned long physical_address)
{
	match_assert(THIS_FILE, 345, (physical_address & k_physical_memory_allocation_mask)==physical_address);

	return (void *)(physical_address | k_physical_memory_cached_address_bit);
}

long physical_memory_get_remaining(void)
{
	memory_stage current_stage = physical_memory_globals.current_stage;
	long hi_stage_address = physical_memory_globals.hi_stage_address[current_stage];
	long low_stage_address = physical_memory_globals.low_stage_address[current_stage];
	long result = hi_stage_address - low_stage_address;

	return result;
}

bool physical_memory_range_writable(void *base, long length)
{
	bool writable = true;
	long rounded_up_length = physical_memory_round_up_allocation_size(length);
	long page_count = rounded_up_length / k_physical_memory_page_size;

	for (long page_index = 0; page_index < page_count; page_index++)
	{
		void *query_address = (byte *)base + page_index * k_physical_memory_page_size;
		unsigned long protection = XQueryMemoryProtect(query_address);

		writable = writable && (protection & PAGE_READWRITE);

		if (!writable)
		{
			long break_here = 0;
		}
	}

	return writable;
}

long physical_memory_get_minidump_count(void)
{
	long count = 0;

	for (long index = 0; index < NUMBEROF(physical_memory_globals.journal); index++)
	{
		s_physical_memory_journal_entry const *journal_entry = &physical_memory_globals.journal[index];

		if (TEST_BIT(journal_entry->flags, _physical_memory_minidump_bit))
		{
			count++;
		}
	}

	return count;
}

void *physical_memory_get_minidump_block(long desired_index, unsigned long *size)
{
	long count = 0;
	void *result = NULL;

	for (long index = 0; index < NUMBEROF(physical_memory_globals.journal); index++)
	{
		s_physical_memory_journal_entry *journal_entry = &physical_memory_globals.journal[index];

		if (TEST_BIT(journal_entry->flags, _physical_memory_minidump_bit))
		{
			if (count == desired_index)
			{
				result = journal_entry->address;

				if (size != NULL)
				{
					*size = journal_entry->size;
				}

				break;
			}

			count++;
		}
	}

	return result;
}

s_physical_memory_journal_entry *physical_memory_get_free_journal_entry(void)
{
	s_physical_memory_journal_entry *result = physical_memory_get_journal_entry(NULL);

	return result;
}

s_physical_memory_journal_entry *physical_memory_get_journal_entry(void *ptr)
{
	s_physical_memory_journal_entry *result = NULL;
	long count = NUMBEROF(physical_memory_globals.journal);

	for (long index = 0; index < count; index++)
	{
		if (physical_memory_globals.journal[index].address == ptr)
		{
			result = &physical_memory_globals.journal[index];
			break;
		}
	}

	return result;
}

void physical_memory_free_journal_entry(s_physical_memory_journal_entry *journal_entry)
{
	csmemset(journal_entry, 0, sizeof(s_physical_memory_journal_entry));
}

s_physical_memory_journal_entry *physical_memory_get_next_journal_entry(memory_stage stage, s_physical_memory_journal_entry const *journal_entry)
{
	s_physical_memory_journal_entry *result = NULL;
	long count = NUMBEROF(physical_memory_globals.journal);

	for (long index = 0; index < count; index++)
	{
		s_physical_memory_journal_entry *current = &physical_memory_globals.journal[index];

		if (current > journal_entry && current->address != NULL && current->stage == stage)
		{
			result = current;
			break;
		}
	}

	return result;
}

unsigned int get_extra_physical_memory_size(void)
{
	return g_extra_physical_memory_size;
}
