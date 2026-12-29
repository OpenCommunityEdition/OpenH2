/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_system_memory.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "main/main.h"
#include "memory/static_arrays.h"

#ifdef OPENH2_NATIVE
/* port: use desktop system services without the Xbox debug monitor. */
#include "xbox/tu_system.h"
#else
#include <xtl.h>
#include <xbdm.h>
#endif
#include <time.h>

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\cseries\\cseries_windows.cpp"

/* ---------- types */

/* Sits right before the memory that system_malloc_aligned returns. */
struct s_aligned_allocation_header
{
	unsigned int size;
	long offset;
};

enum
{
	k_header_size = sizeof(s_aligned_allocation_header)
};

/* ---------- prototypes */

inline void *system_pointer_from_aligned_pointer(void *aligned_pointer);

/* ---------- globals */

static bool g_set_always_a_debugger_present;
static bool g_set_never_a_debugger_present;

/* ---------- public code */

#ifdef DEBUG
void display_debug_string(char const *string)
{
	if (is_debugger_present())
	{
		c_static_string<4096> debug_string;

		debug_string.set(string);
		debug_string.append("\n");
#ifdef OPENH2_NATIVE
		/* port: send the TU message to the local debugger. */
		system_output_debug_string(debug_string.get_string());
#else
		OutputDebugString(debug_string.get_string());
#endif
	}
}

void handle_fatal_error(unsigned long exception_code, char const *exception_string)
{
}
#endif

void system_exit(int code)
{
	main_halt_and_catch_fire();
}

void system_unique_identifier_get(system_unique_identifier *identifier)
{
	match_halt(THIS_FILE, 205);
}

bool system_unique_identifiers_equal(system_unique_identifier const *identifier1, system_unique_identifier const *identifier2)
{
	system_unique_identifier default_identifier;

	csmemset(&default_identifier, 0, sizeof(default_identifier));

	return csmemcmp(identifier1, &default_identifier, sizeof(default_identifier)) != 0
		&& csmemcmp(identifier1, identifier2, sizeof(*identifier1)) == 0;
}

unsigned long system_milliseconds(void)
{
#ifdef OPENH2_NATIVE
	/* port: keep the wrapping millisecond counter. */
	return system_tick_count();
#else
	return GetTickCount();
#endif
}

unsigned long system_seconds(void)
{
	return time(NULL);
}

void system_get_user_name(char *name, short size)
{
	strncpy_debug(name, "xbox", size);
}

void system_get_date_and_time(char *string, short max_length, bool filename_format)
{
#ifdef OPENH2_NATIVE
	/* port: use the host clock with the original TU formats. */
	s_system_local_time st;
	system_get_local_time(&st);
#else
	SYSTEMTIME st;

	GetLocalTime(&st);
#endif
	if (filename_format)
	{
		csnzprintf(string, max_length, "%02d%02d%02d_%02d%02d%02d",
			st.wMonth, st.wDay, st.wYear % 100, st.wHour, st.wMinute, st.wSecond);
	}
	else
	{
		csnzprintf(string, max_length, "%02d.%02d.%02d %02d:%02d:%02d.%03d",
			st.wMonth, st.wDay, st.wYear % 100, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
	}
}

void *system_malloc_tracked(unsigned int size, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	void *result = system_malloc(size);

	return result;
}

void system_free_tracked(void *pointer, char const *source_file, long source_line)
{
	system_free(pointer);
}

#ifdef OPENH2_NATIVE
/* port: the request and its alignment must fit in one x86 allocation. */
static bool system_aligned_size_valid(unsigned int size, long alignment_bits)
{
	return alignment_bits >= 0 && alignment_bits < LONG_BITS - 1 &&
		size <= UINT_MAX - MAX(1U << alignment_bits, (unsigned int)k_physical_memory_page_size);
}
#endif

void *system_malloc_aligned(unsigned int size, long alignment_bits)
{
#ifdef OPENH2_NATIVE
	/* port: check before computing the alignment or adding it to the request. */
	if (!system_aligned_size_valid(size, alignment_bits))
		return NULL;
#endif
	unsigned long const k_system_malloc_alignment_bits = system_memory_get_alignment_bits();
	unsigned long const k_system_malloc_alignment = 1 << k_system_malloc_alignment_bits;
	unsigned long const k_system_malloc_alignment_mask = k_system_malloc_alignment - 1;
	void *aligned_pointer = NULL;

	match_assert(THIS_FILE, 391, k_system_malloc_alignment>=k_header_size);
	match_assert(THIS_FILE, 392, size>0);

	{
		long alignment = MAX(k_system_malloc_alignment, (unsigned long)(1 << alignment_bits));
		unsigned int system_size = alignment + size;
		void *system_pointer = system_malloc(system_size);

		if (system_pointer)
		{
			unsigned int system_address = address_from_pointer(system_pointer);
			unsigned int aligned_address = (system_address + alignment) & ~(alignment - 1);
			long offset = aligned_address - system_address;

			match_assert(THIS_FILE, 405, (system_address&k_system_malloc_alignment_mask)==0);
			match_assert(THIS_FILE, 406, (aligned_address&(alignment-1))==0);
			match_assert(THIS_FILE, 407, system_address<=aligned_address-k_header_size);
			match_assert(THIS_FILE, 408, aligned_address+size<=system_address+system_size);

			aligned_pointer = pointer_from_address(aligned_address);
			((s_aligned_allocation_header *)aligned_pointer)[-1].size = size;
			((s_aligned_allocation_header *)aligned_pointer)[-1].offset = offset;
		}
	}

	return aligned_pointer;
}

void system_free_aligned(void *aligned_pointer)
{
	match_assert(THIS_FILE, 422, aligned_pointer);

	system_free(system_pointer_from_aligned_pointer(aligned_pointer));
}

inline void *system_pointer_from_aligned_pointer(void *aligned_pointer)
{
	return pointer_from_address(address_from_pointer(aligned_pointer) - ((s_aligned_allocation_header *)aligned_pointer)[-1].offset);
}

void *system_realloc_aligned(void *old_aligned_pointer, unsigned int new_size, long alignment_bits)
{
	void *new_aligned_pointer = NULL;

	match_assert(THIS_FILE, 437, new_size>=0);

	if (new_size > 0)
	{
		unsigned long const k_system_malloc_alignment_bits = system_memory_get_alignment_bits();
		unsigned long const k_system_malloc_alignment = 1 << k_system_malloc_alignment_bits;
		unsigned long const k_system_malloc_alignment_mask = k_system_malloc_alignment - 1;

#ifdef OPENH2_NATIVE
		/* port: leave the original allocation intact if the request cannot fit. */
		if (!system_aligned_size_valid(new_size, alignment_bits))
			return NULL;
#endif
		if (old_aligned_pointer)
		{
			unsigned int old_size = ((s_aligned_allocation_header *)old_aligned_pointer)[-1].size;
			long old_offset = ((s_aligned_allocation_header *)old_aligned_pointer)[-1].offset;
			void *old_system_pointer = system_pointer_from_aligned_pointer(old_aligned_pointer);
			long alignment = MAX(k_system_malloc_alignment, (unsigned long)(1 << alignment_bits));
			unsigned int new_system_size = alignment + new_size;
			void *new_system_pointer;

			/* an original bug: the second test is the wrong way round, so the data is not moved down when the smaller block cuts it off */
			if (alignment < old_offset && old_offset + old_size < alignment + new_size)
			{
				csmemmove(offset_pointer(old_system_pointer, alignment), old_aligned_pointer, old_size);
				old_offset = alignment;
			}

			new_system_pointer = system_realloc(old_system_pointer, new_system_size);
			if (new_system_pointer)
			{
				unsigned int new_system_address = address_from_pointer(new_system_pointer);
				unsigned int new_aligned_address = (new_system_address + alignment) & ~(alignment - 1);
				long new_offset = new_aligned_address - new_system_address;

				match_assert(THIS_FILE, 480, (new_system_address&k_system_malloc_alignment_mask)==0);
				match_assert(THIS_FILE, 481, (new_aligned_address&(alignment-1))==0);
				match_assert(THIS_FILE, 482, new_system_address<=new_aligned_address-k_header_size);
				match_assert(THIS_FILE, 483, new_aligned_address+new_size<=new_system_address+new_system_size);

				new_aligned_pointer = pointer_from_address(new_aligned_address);

				if (new_offset != old_offset)
				{
					unsigned int data_address = new_system_address + old_offset;
					unsigned int data_size = MIN(new_size, old_size);

					match_assert(THIS_FILE, 493, new_system_address<=data_address-k_header_size);
					match_assert(THIS_FILE, 494, data_address+data_size<=new_system_address+new_system_size);

					csmemmove(new_aligned_pointer, pointer_from_address(data_address), data_size);
				}

				((s_aligned_allocation_header *)new_aligned_pointer)[-1].size = new_size;
				((s_aligned_allocation_header *)new_aligned_pointer)[-1].offset = new_offset;
			}
			else if (old_aligned_pointer != offset_pointer(old_system_pointer, old_offset))
			{
				/* The old memory is still there: undo the move. */
				csmemmove(old_aligned_pointer, offset_pointer(old_system_pointer, old_offset), old_size);
				((s_aligned_allocation_header *)old_aligned_pointer)[-1].size = old_size;
				((s_aligned_allocation_header *)old_aligned_pointer)[-1].offset = pointer_difference(old_system_pointer, old_aligned_pointer);
			}
		}
		else
		{
			new_aligned_pointer = system_malloc_aligned(new_size, alignment_bits);
		}
	}
	else if (old_aligned_pointer)
	{
		system_free_aligned(old_aligned_pointer);
	}

	return new_aligned_pointer;
}

unsigned int system_get_used_memory_size_aligned(void *aligned_pointer)
{
	return system_get_used_memory_size(system_pointer_from_aligned_pointer(aligned_pointer));
}

void system_memory_information_get(s_system_memory_information *information)
{
#ifdef OPENH2_NATIVE
	/* port: fit desktop byte counts into the signed TU fields. */
	csmemset(information, 0, sizeof(*information));
	system_memory_status(&information->free, &information->total);
#else
	MEMORYSTATUS status;

	csmemset(&status, 0, sizeof(status));
	status.dwLength = sizeof(status);
	GlobalMemoryStatus(&status);

	csmemset(information, 0, sizeof(*information));
	information->free = status.dwAvailPhys;
	information->total = status.dwTotalPhys;
#endif
	debug_memory_get_tracked_sizes(&information->tracked_heap_size, &information->tracked_nonheap_size);
}

void system_show_wait_cursor(void)
{
}

void system_alert(char const *error_message)
{
}

#ifdef DEBUG
bool is_debugger_present(void)
{
	bool debugger_present = false;

#ifdef OPENH2_NATIVE
	/* port: retain the TU overrides for a local debugger. */
	if (!g_set_never_a_debugger_present && (g_set_always_a_debugger_present || system_debugger_present()))
#else
	if (!g_set_never_a_debugger_present && (g_set_always_a_debugger_present || DmIsDebuggerPresent()))
#endif
	{
		debugger_present = true;
	}

	return debugger_present;
}
#endif
