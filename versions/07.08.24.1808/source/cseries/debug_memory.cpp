/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/architect_directories.h"
#include "cache/physical_memory_map.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_system_memory.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/upload_debug.h"
#include "main/console.h"
#ifndef TAG_BUILD
/* only for the number of its declarations, as in cseries.cpp */
#include "memory/array.h"
#endif
#include "memory/constant_pool.h"
#include "memory/crc.h"
#include "memory/hashtable.h"
#include "tag_files/files.h"

#include "cseries/system_headers.h"
#ifndef _XBOX
#include <psapi.h>
#endif
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#ifdef _XBOX
#define HEAP_DUMP_FILENAME "d:\\heap_dump.txt"
#define MEMORY_USAGE_FILENAME "d:\\memusage.txt"
#else
#define HEAP_DUMP_FILENAME "heap_dump.txt"
#define MEMORY_USAGE_FILENAME "memusage.txt"
#endif

enum
{
	DEBUG_MEMORY_GLOBALS_SIGNATURE = 'SAFT',
	POINTER_HEADER_SIGNATURE = '--->',
	POINTER_TRAILER_SIGNATURE = '<---',
	POINTER_FREED_SIGNATURE = '<BAD',

	k_maximum_pointer_size = 0x60000000,
	k_maximum_alignment_bits = 12,
	k_maximum_files_with_pointers = 512,

	k_maximum_nonheap_resources = 0x3000,
	k_nonheap_table_bucket_count = 2 * k_maximum_nonheap_resources,
	k_maximum_constant_string_count = 0x4000,
#ifdef TAG_BUILD
	k_maximum_constant_string_size = 0x100000,
#else
	k_maximum_constant_string_size = 0x20000,
#endif
	k_emergency_reserve_size = 0x80000,

	/* the names of the two are ours */
	k_large_allocation_size = 6 * MEG,
	k_memory_spike_size = 100 * MEG,
	k_debug_memory_line_count = 9,

	k_allocated_memory_fill = 0xCD,
	k_freed_memory_fill = 0xDD
};

/* ---------- macros */

#define THIS_FILE "..\\cseries\\debug_memory.cpp"

#define BEGIN_TRACKING_NONHEAP_ALLOCATION(information) \
	do \
	{ \
		debug_begin_tracking_nonheap_allocation(information); \
	} while (0)

/* the tools write the file to a directory of its own for every user */
#ifndef TAG_BUILD
#define heap_dump_get_path() HEAP_DUMP_FILENAME
#endif

/* ---------- types */

struct s_pointer_header
{
	unsigned long signature;
	s_pointer_header *next;
	s_pointer_header *previous;
	unsigned int size;
	long offset;
	long identifier;
	char const *source_file;
	long source_line;
	char const *type;
	char const *subtype;
	char const *name;
	void const *nonheap_resource;
	bool free_on_exit;
	unsigned long unused[2];
	unsigned long checksum;
};

struct s_pointer_trailer
{
	unsigned long signature;
};

struct s_debug_memory_globals
{
	unsigned long header_signature;
	long current_heap_size;
	long current_nonheap_size;
	long largest_heap_size;
	long largest_nonheap_size;
	s_pointer_header *header_queue;
	s_pointer_header *valid_header_range_bottom;
	s_pointer_header *valid_header_range_top;
	long identifier;
	bool heap_dumped;
	bool initialized_for_exit;
	long debug_allocation_identifier;
	long debug_free_identifier;
	void *emergency_reserve;
	unsigned long trailer_signature;
};

struct s_debug_source_file_data
{
	char const *name;
	long total_count;
	long total_size;
	long heap_count;
	long heap_size;
	long nonheap_count;
	long nonheap_size;
	unsigned long minimum_size;
	unsigned long maximum_size;
};

struct s_xbox_memory_globals
{
	char const *consumer;
	char const *source_file;
	long source_line;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
static void debug_memory_initialize_critical_section(void);
static char const *heap_dump_get_path(void);
static void debug_check_memory_spike(unsigned int size, char const *source_file, long source_line);
#endif
static void debug_memory_free_emergency_reserve(void);
static void check_debug_memory_globals(char const *source_file, long source_line);
static char const *build_constant_string(char const *string);
static void debug_alloc_failed(unsigned int size, unsigned int old_size, bool nonheap, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
static void debug_initialize_memory(void *pointer, long fill, unsigned int size);
static void check_header(s_pointer_header *header, char const *source_file, long source_line);
static void _assert_return(void *pointer, char const *source_file, long source_line);
static void debug_track_nonheap_free_header(s_pointer_header *header, char const *source_file, long source_line);
static char const *strip_source_directory(char const *source_file);
static void build_header_and_trailer(void *pointer, unsigned int size, long offset, char const *source_file, long source_line, char const *type, char const *subtype, char const *name, void const *nonheap_resource, bool free_on_exit);
static void queue_header(s_pointer_header *header);
static void dequeue_header(s_pointer_header *header, char const *source_file, long source_line);
static unsigned long checksum_header(s_pointer_header *header);
static void debug_dump_memory_erase_file(void);
static int compare_files_by_total_size(void const *elem0, void const *elem1);
#ifdef _XBOX
static bool xbox_allocator_in_main_thread(void);
static char const *xbox_allocator_type(unsigned long allocator_id, unsigned long object_type);
#endif

/* ---------- globals */

s_debug_memory_globals debug_memory_globals =
{
	DEBUG_MEMORY_GLOBALS_SIGNATURE,
	0,
	0,
	0,
	0,
	NULL,
	NULL,
	NULL,
	0,
	false,
	false,
	NONE,
	NONE,
	NULL,
	DEBUG_MEMORY_GLOBALS_SIGNATURE
};

/* cache/pc_geometry_cache.cpp fills the lines; the names of these two are ours */
bool debug_memory_display_lines = false;
static bool g_debug_memory_report_spikes = true;

static s_constant_pool *g_debug_memory_constant_strings = NULL;
#ifndef _XBOX
static CRITICAL_SECTION g_debug_memory_critical_section;
#endif
s_status_line debug_memory_lines[k_debug_memory_line_count];
static c_hash_table<s_pointer_header *, void> g_nonheap_table;

s_xbox_memory_globals xbox_memory_globals = { "", "", 0 };

#ifdef _XBOX
static unsigned long g_main_thread_id = GetCurrentThreadId();
#endif

/* ---------- code */

#ifdef TAG_BUILD

/* The program shows no names for this function and the seven others here that 2004 does not have: they are ours. */
void debug_memory_report_spikes(void)
{
	g_debug_memory_report_spikes = true;
}

void debug_memory_ignore_spikes(void)
{
	g_debug_memory_report_spikes = false;
}

static void debug_memory_initialize_critical_section(void)
{
	static bool initialized = false;

	if (!initialized)
	{
		InitializeCriticalSection(&g_debug_memory_critical_section);
		initialized = true;
	}
}

static char const *heap_dump_get_path(void)
{
	static char path[MAX_PATH];

	/* an original bug: the directory is a wide string, %s takes it for a narrow one */
	sprintf_s(path, sizeof(path), "%s\\%s", architect_personal_directory(), HEAP_DUMP_FILENAME);

	return path;
}

#endif

unsigned long nonheap_hash_function(void const *key)
{
	return (unsigned long)key;
}

bool nonheap_compare_function(void const *key1, void const *key2)
{
	bool equal = key1 == key2;

	return equal;
}

void debug_memory_manager_initialize(void)
{
	debug_memory_globals.emergency_reserve = system_malloc(k_emergency_reserve_size);
	g_nonheap_table.create("nonheap table", k_nonheap_table_bucket_count, k_maximum_nonheap_resources, nonheap_hash_function, nonheap_compare_function, THIS_FILE, 238, g_system_allocation);
	g_debug_memory_constant_strings = constant_pool_new("debug memory strings", k_maximum_constant_string_count, k_maximum_constant_string_size, constant_pool_string_size_function, string_hash_table_hash_function, NULL, string_hash_table_compare_function, NULL, g_system_allocation);
	match_vassert(THIS_FILE, 250, g_debug_memory_constant_strings, "failed to create debug memory constant string pool");
}

void debug_memory_manager_dispose(void)
{
	constant_pool_dispose(g_debug_memory_constant_strings);
	debug_memory_free_emergency_reserve();
}

static void debug_memory_free_emergency_reserve(void)
{
	if (debug_memory_globals.emergency_reserve)
	{
		system_free(debug_memory_globals.emergency_reserve);
		debug_memory_globals.emergency_reserve = NULL;
	}
}

#ifdef TAG_BUILD

static void debug_check_memory_spike(unsigned int size, char const *source_file, long source_line)
{
	static bool memory_spike = false;

	if (size > k_large_allocation_size)
	{
		error(_error_silent, "LARGE ALLOCATION: Allocating %x bytes from (%s:%d)", size, source_file ? source_file : "NULL", source_line);
	}

	if (!memory_spike)
	{
		HANDLE process = GetCurrentProcess();
		PROCESS_MEMORY_COUNTERS pmc;

		if (!GetProcessMemoryInfo(process, &pmc, sizeof(pmc)))
		{
			memory_spike = true;
		}
		else if (pmc.WorkingSetSize + size >= k_memory_spike_size)
		{
			memory_spike = true;
		}

		if (debug_memory_globals.current_heap_size + size >= k_memory_spike_size)
		{
			memory_spike = true;
		}

		if (memory_spike)
		{
			char const *unit = NULL;
			real amount = 0.0f;

			if (size > MEG)
			{
				unit = "MB";
				amount = size / 1048576.0;
			}
			else if (size > 1024)
			{
				unit = "KB";
				amount = size / 1024.0;
			}
			else
			{
				unit = "bytes";
				amount = (real)size;
			}

			error(_error_silent, "MEMORY SPIKE! Allocating %.2f %s from (%s:%d)", amount, unit, source_file ? source_file : "NULL", source_line);
		}
	}
	else
	{
		HANDLE process = GetCurrentProcess();
		PROCESS_MEMORY_COUNTERS pmc;

		if (!GetProcessMemoryInfo(process, &pmc, sizeof(pmc)))
		{
			memory_spike = true;
		}
		else if (pmc.WorkingSetSize + size < k_memory_spike_size && debug_memory_globals.current_heap_size + size < k_memory_spike_size)
		{
			memory_spike = false;
		}

		if (!memory_spike)
		{
			error(_error_silent, "MEMORY SPIKE finished: Allocating %x bytes from (%s:%d)", size, source_file ? source_file : "NULL", source_line);
			memory_spike = false;
		}
	}
}

#endif

void *debug_malloc(unsigned int size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	void *new_user_pointer = NULL;

#ifdef TAG_BUILD
	debug_memory_initialize_critical_section();
	EnterCriticalSection(&g_debug_memory_critical_section);

	if (g_debug_memory_report_spikes)
	{
		debug_check_memory_spike(size, source_file, source_line);
	}

#endif
	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	match_assert(THIS_FILE, 528, size>0 && size<k_maximum_pointer_size);
	match_assert(THIS_FILE, 529, alignment_bits>=0 && alignment_bits<=k_maximum_alignment_bits);

	type = build_constant_string(type);
	subtype = build_constant_string(subtype);
	name = build_constant_string(name);

	unsigned int alignment = 1 << alignment_bits;
	unsigned int system_size = (alignment - 1) + size + sizeof(s_pointer_header) + sizeof(s_pointer_trailer);
	void *new_system_pointer = system_malloc(system_size);

	if (new_system_pointer)
	{
		unsigned int system_address = address_from_pointer(new_system_pointer);
		unsigned int user_address = (system_address + sizeof(s_pointer_header) + (alignment - 1)) & ~(alignment - 1);
		unsigned int header_address = user_address - sizeof(s_pointer_header);
		long offset = header_address - system_address;

		match_assert(THIS_FILE, 548, (user_address&(alignment-1))==0);
		match_assert(THIS_FILE, 549, system_address<=user_address-sizeof(s_pointer_header));
		match_assert(THIS_FILE, 550, user_address+size+sizeof(s_pointer_trailer)<=system_address+system_size);

		debug_memory_globals.current_heap_size += size;

		if (debug_memory_globals.largest_heap_size < debug_memory_globals.current_heap_size)
		{
			debug_memory_globals.largest_heap_size = debug_memory_globals.current_heap_size;
		}

		new_user_pointer = pointer_from_address(user_address);
		debug_initialize_memory(new_user_pointer, k_allocated_memory_fill, size);
		build_header_and_trailer(new_user_pointer, size, offset, source_file, source_line, type, subtype, name, NULL, false);
	}
	else
	{
		debug_alloc_failed(size, 0, false, source_file, source_line, type, subtype, name);
	}

#ifdef TAG_BUILD
	LeaveCriticalSection(&g_debug_memory_critical_section);
#endif

	return new_user_pointer;
}

static void check_debug_memory_globals(char const *source_file, long source_line)
{
	match_vassert(THIS_FILE, 273, debug_memory_globals.header_signature == DEBUG_MEMORY_GLOBALS_SIGNATURE && debug_memory_globals.trailer_signature == DEBUG_MEMORY_GLOBALS_SIGNATURE,
		csnzprintf(temporary, sizeof(temporary), "Debug memory manager is uninitialized or corrupted. (%s:%d)", source_file, source_line));
}

static char const *build_constant_string(char const *string)
{
	char const *result = NULL;

	if (g_debug_memory_constant_strings && string)
	{
		static bool warned = false;

		result = (char const *)constant_pool_add(g_debug_memory_constant_strings, string);

		if (result)
		{
			match_assert(THIS_FILE, 347, stricmp(string, result)==0);
		}
		else if (!warned)
		{
			match_vwarn(THIS_FILE, 355, false, "debug constant string pool is out of memory! (increase k_maximum_constant_string_size)");
			warned = true;
		}
	}

	return result;
}

static void debug_alloc_failed(unsigned int size, unsigned int old_size, bool nonheap, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	debug_memory_free_emergency_reserve();

	if (!type)
	{
		type = "<unknown>";
	}

	if (!subtype)
	{
		subtype = "<unknown>";
	}

	if (!name)
	{
		name = "<unknown>";
	}

	if (nonheap)
	{
		error(_error_log, "### OUT OF MEMORY: %s line %d failed to allocate a nonheap tracking block: type= '%s', subtype= '%s', name= '%s'", source_file, source_line, type, subtype, name);
	}
	else if (old_size == 0)
	{
		error(_error_log, "### OUT OF MEMORY: %s line %d failed to allocate %d bytes: type= '%s', subtype= '%s', name= '%s'", source_file, source_line, size, type, subtype, name);
	}
	else
	{
		error(_error_log, "### OUT OF MEMORY: %s line %d failed to reallocate %d -> %d bytes: type= '%s', subtype= '%s', name= '%s'", source_file, source_line, old_size, size, type, subtype, name);
	}

	if (!debug_memory_globals.heap_dumped)
	{
		debug_memory_globals.heap_dumped = true;
		debug_dump_out_of_memory(source_file, source_line);
	}
}

static void debug_initialize_memory(void *pointer, long fill, unsigned int size)
{
	csmemset(pointer, fill, size);
}

void debug_free(void *pointer, char const *source_file, long source_line)
{
	if (pointer)
	{
#ifdef TAG_BUILD
		debug_memory_initialize_critical_section();
		EnterCriticalSection(&g_debug_memory_critical_section);

#endif
		s_pointer_header *header = (s_pointer_header *)pointer - 1;

		source_file = strip_source_directory(source_file);
		check_debug_memory_globals(source_file, source_line);
		check_header(header, source_file, source_line);
		_assert_return(pointer, source_file, source_line);
		debug_memory_globals.current_heap_size -= header->size;
		dequeue_header(header, source_file, source_line);
		debug_initialize_memory(pointer, k_freed_memory_fill, header->size);
		system_free(offset_pointer(header, -header->offset));
	}

#ifdef TAG_BUILD
	/* an original bug: this also leaves the section when there was no pointer and it was not entered */
	LeaveCriticalSection(&g_debug_memory_critical_section);
#endif
}

static void check_header(s_pointer_header *header, char const *source_file, long source_line)
{
	char const *failure = NULL;

	match_vassert(THIS_FILE, 288, debug_memory_globals.header_queue,
		csnzprintf(temporary, sizeof(temporary), "Attempted an operation with pointer at 0x%x when no pointers have been allocated. (%s:%d)", header + 1, source_file, source_line));
	match_vassert(THIS_FILE, 293, header >= debug_memory_globals.valid_header_range_bottom && header <= debug_memory_globals.valid_header_range_top,
		csnzprintf(temporary, sizeof(temporary), "Attempted an operation with pointer at 0x%x, outside of the valid pointer range. (%s:%d)", header + 1, source_file, source_line));

	if (header->signature == POINTER_FREED_SIGNATURE)
	{
		failure = "Pointer has been disposed.";
	}
	else if (header->signature != POINTER_HEADER_SIGNATURE)
	{
		failure = "Signature is incorrect.";
	}
	else if (checksum_header(header) != header->checksum)
	{
		failure = "Checksum is incorrect.";
	}

	match_vassert(THIS_FILE, 311, !failure,
		csnzprintf(temporary, sizeof(temporary), "Invalid pointer: %s header: 0x%x signature: 0x%x size: 0x%x (accessed by %s:%d)", failure, header, header->signature, header->size, source_file, source_line));
}

static void _assert_return(void *pointer, char const *source_file, long source_line)
{
	/* 2004 looked at the trailer here */
}

bool debug_pointer_valid(void *pointer)
{
	s_pointer_header *header = (s_pointer_header *)pointer - 1;
	bool valid = false;

	if (debug_memory_globals.header_queue &&
		header >= debug_memory_globals.valid_header_range_bottom &&
		header <= debug_memory_globals.valid_header_range_top &&
		header->signature == POINTER_HEADER_SIGNATURE)
	{
		valid = true;
	}

	return valid;
}

unsigned int debug_get_used_memory_size(void *pointer, char const *source_file, long source_line)
{
	s_pointer_header *header = (s_pointer_header *)pointer - 1;

	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	check_header(header, source_file, source_line);
	_assert_return(pointer, source_file, source_line);
	match_assert(THIS_FILE, 696, system_get_used_memory_size(header)>=header->offset+sizeof(s_pointer_header)+header->size+sizeof(s_pointer_trailer));

	return header->size;
}

void *debug_realloc(void *old_user_pointer, unsigned int new_size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	void *new_user_pointer = NULL;

#ifdef TAG_BUILD
	if (g_debug_memory_report_spikes)
	{
		debug_check_memory_spike(new_size, source_file, source_line);
	}

	debug_memory_initialize_critical_section();
	EnterCriticalSection(&g_debug_memory_critical_section);

#endif
	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	match_assert(THIS_FILE, 730, new_size>=0 && new_size<k_maximum_pointer_size);
	match_assert(THIS_FILE, 731, alignment_bits>=0 && alignment_bits<=k_maximum_alignment_bits);

	type = build_constant_string(type);
	subtype = build_constant_string(subtype);
	name = build_constant_string(name);

	if (new_size > 0)
	{
		if (old_user_pointer)
		{
			unsigned int old_size;
			long old_offset;
			void *old_system_pointer;
			unsigned int alignment;
			unsigned int new_system_size;
			void *new_system_pointer;
			s_pointer_header *old_header = (s_pointer_header *)old_user_pointer - 1;

			check_header(old_header, source_file, source_line);
			_assert_return(old_user_pointer, source_file, source_line);

			old_size = old_header->size;
			old_offset = old_header->offset;

			// the block keeps the description of its first allocation
			source_file = old_header->source_file;
			source_line = old_header->source_line;
			type = old_header->type;
			subtype = old_header->subtype;
			name = old_header->name;

			old_system_pointer = offset_pointer(old_header, -old_header->offset);

			dequeue_header(old_header, source_file, source_line);

			alignment = 1 << alignment_bits;
			new_system_size = (alignment - 1) + new_size + sizeof(s_pointer_header) + sizeof(s_pointer_trailer);

			/* an original bug: the second test is the wrong way round, so the data is not moved down when the smaller block cuts it off */
			if (alignment < old_offset && old_offset + old_size < (alignment - 1) + new_size)
			{
				csmemmove(offset_pointer(old_system_pointer, sizeof(s_pointer_header) + alignment - 1), old_user_pointer, old_size);
				old_offset = alignment - 1;
			}

			new_system_pointer = system_realloc(old_system_pointer, new_system_size);

			if (new_system_pointer)
			{
				unsigned int new_system_address = address_from_pointer(new_system_pointer);
				unsigned int new_user_address = (new_system_address + sizeof(s_pointer_header) + (alignment - 1)) & ~(alignment - 1);
				unsigned int new_header_address = new_user_address - sizeof(s_pointer_header);
				long new_offset = new_header_address - new_system_address;

				match_assert(THIS_FILE, 819, (new_user_address&(alignment-1))==0);
				match_assert(THIS_FILE, 820, new_system_address<=new_user_address-sizeof(s_pointer_header));
				match_assert(THIS_FILE, 821, new_user_address+new_size+sizeof(s_pointer_trailer)<=new_system_address+new_system_size);

				new_user_pointer = pointer_from_address(new_user_address);

				if (new_offset != old_offset)
				{
					unsigned int data_address = new_system_address + old_offset + sizeof(s_pointer_header);
					unsigned int data_size = MIN(new_size, old_size);

					match_assert(THIS_FILE, 833, new_system_address<=data_address-sizeof(s_pointer_header));
					match_assert(THIS_FILE, 834, data_address+data_size<=new_system_address+new_system_size);

					csmemmove(new_user_pointer, pointer_from_address(data_address), data_size);
				}

				if (new_size > old_size)
				{
					debug_initialize_memory(offset_pointer(new_user_pointer, old_size), k_allocated_memory_fill, new_size - old_size);
				}

				build_header_and_trailer(new_user_pointer, new_size, new_offset, source_file, source_line, type, subtype, name, NULL, false);
				debug_memory_globals.current_heap_size += new_size - old_size;

				if (debug_memory_globals.largest_heap_size < debug_memory_globals.current_heap_size)
				{
					debug_memory_globals.largest_heap_size = debug_memory_globals.current_heap_size;
				}
			}
			else
			{
				// the old block is still there: put it back the way it was
				if (old_user_pointer != offset_pointer(old_system_pointer, old_offset + sizeof(s_pointer_header)))
				{
					csmemmove(old_user_pointer, offset_pointer(old_system_pointer, old_offset + sizeof(s_pointer_header)), old_size);
					old_offset = pointer_difference(old_system_pointer, old_user_pointer) - sizeof(s_pointer_header);
				}

				build_header_and_trailer(old_user_pointer, old_size, old_offset, source_file, source_line, type, subtype, name, NULL, false);
				debug_alloc_failed(new_size, old_size, false, source_file, source_line, type, subtype, name);
			}
		}
		else
		{
			new_user_pointer = debug_malloc(new_size, alignment_bits, source_file, source_line, type, subtype, name);
		}
	}
	else if (old_user_pointer)
	{
		debug_free(old_user_pointer, source_file, source_line);
	}

#ifdef TAG_BUILD
	LeaveCriticalSection(&g_debug_memory_critical_section);
#endif

	return new_user_pointer;
}

void debug_track_nonheap_alloc(void const *nonheap_resource, unsigned int size, debug_memory_type memory_type, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	match_assert(THIS_FILE, 910, size>=0 && size<k_maximum_pointer_size);

	type = build_constant_string(type);
	subtype = build_constant_string(subtype);
	name = build_constant_string(name);

	s_pointer_header *header = (s_pointer_header *)system_malloc(sizeof(s_pointer_header) + sizeof(s_pointer_trailer));

	if (header)
	{
		bool free_on_exit = memory_type == _debug_memory_type_free_on_exit || !g_nonheap_table.created();

		if (nonheap_resource == NULL)
		{
			nonheap_resource = (void const *)NONE;
		}

		build_header_and_trailer(header + 1, size, 0, source_file, source_line, type, subtype, name, nonheap_resource, free_on_exit);

		if (!free_on_exit)
		{
			s_pointer_header *old_header = NULL;
			void const *old_resource = g_nonheap_table.find(nonheap_resource, &old_header);

			match_vwarn(THIS_FILE, 937, old_resource == NULL, "unexpectedly found a duplicate nonheap resource");

			if (old_resource == NULL)
			{
				if (!g_nonheap_table.add(nonheap_resource, &header))
				{
					static bool show_warning = true;

					if (show_warning)
					{
						match_vwarn(THIS_FILE, 947, false, "the debug memory nonheap hash table is full, increase k_maximum_nonheap_resources");
						show_warning = false;
					}
				}
			}
		}

		debug_memory_globals.current_nonheap_size += size;

		if (debug_memory_globals.largest_nonheap_size < debug_memory_globals.current_nonheap_size)
		{
			debug_memory_globals.largest_nonheap_size = debug_memory_globals.current_nonheap_size;
		}
	}
	else
	{
		debug_alloc_failed(0, 0, true, source_file, source_line, type, subtype, name);
	}
}

void debug_track_nonheap_free(void const *nonheap_resource, char const *source_file, long source_line)
{
	s_pointer_header *header = NULL;

	match_assert(THIS_FILE, 978, nonheap_resource);

	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);

	if (nonheap_resource == NULL)
	{
		nonheap_resource = (void const *)NONE;
	}

	if (g_nonheap_table.created())
	{
		void const *old_nonheap_resource = g_nonheap_table.find(nonheap_resource, &header);

		if (old_nonheap_resource)
		{
			match_assert(THIS_FILE, 995, header != NULL);
		}
	}

	if (header)
	{
		debug_track_nonheap_free_header(header, source_file, source_line);
	}
}

static void debug_track_nonheap_free_header(s_pointer_header *header, char const *source_file, long source_line)
{
	match_assert(THIS_FILE, 1017, header);
	check_header(header, source_file, source_line);
	_assert_return(header + 1, source_file, source_line);
	match_assert(THIS_FILE, 1020, debug_memory_globals.current_nonheap_size >= header->size);
	debug_memory_globals.current_nonheap_size -= header->size;
	dequeue_header(header, source_file, source_line);
	system_free(header);
}

#ifndef _XBOX

long debug_memory_get_minidump_block_count(void)
{
	s_pointer_header *header = debug_memory_globals.header_queue;
	long memory_block_count = 0;

	while (header)
	{
		if (!header->nonheap_resource)
		{
			memory_block_count++;
		}

		header = header->next;
	}

	return memory_block_count;
}

void debug_memory_write_to_minidump_stream(c_minidump_stream *minidump_stream)
{
	s_pointer_header *header = debug_memory_globals.header_queue;

	match_assert(THIS_FILE, 1055, minidump_stream);

	while (header)
	{
		if (!header->nonheap_resource)
		{
			long block_size = header->size + sizeof(s_pointer_header) + sizeof(s_pointer_trailer);

			minidump_stream->write_memory_block_to_stream(header, block_size);
		}

		header = header->next;
	}
}

#endif

void debug_begin_tracking_nonheap_allocation(s_system_memory_information *initial_memory)
{
	system_memory_information_get(initial_memory);
}

void debug_end_tracking_nonheap_allocation(s_system_memory_information const *initial_memory, void const *nonheap_resource, char const *source_file, long source_line, char const *tracking_type, char const *tracking_subtype, char const *tracking_name)
{
	s_system_memory_information end_memory;

	system_memory_information_get(&end_memory);

	long physical_delta = initial_memory->free - end_memory.free;
	long tracked_heap_allocations = end_memory.tracked_heap_size - initial_memory->tracked_heap_size;
	long tracked_nonheap_allocations = end_memory.tracked_nonheap_size - initial_memory->tracked_nonheap_size;

	// what is already tracked does not count
	physical_delta -= tracked_heap_allocations;
	physical_delta -= tracked_nonheap_allocations;

	if (physical_delta > 0)
	{
		match_warn(THIS_FILE, 1109, nonheap_resource != NULL);

		if (nonheap_resource)
		{
			debug_track_nonheap_alloc(nonheap_resource, physical_delta, _debug_memory_type_free_on_exit, source_file, source_line, tracking_type, tracking_subtype, tracking_name);
		}
	}
}

static char const *strip_source_directory(char const *source_file)
{
	if (source_file)
	{
		char const *separator = strstr(source_file, "source\\");

		if (separator)
		{
			source_file = separator + strlen("source\\");
		}
	}

	return source_file;
}

static void build_header_and_trailer(void *pointer, unsigned int size, long offset, char const *source_file, long source_line, char const *type, char const *subtype, char const *name, void const *nonheap_resource, bool free_on_exit)
{
	s_pointer_header *header = (s_pointer_header *)pointer - 1;

	header->signature = POINTER_HEADER_SIGNATURE;
	header->size = size;
	header->offset = offset;
	header->identifier = debug_memory_globals.identifier++;
	header->source_file = source_file;
	header->source_line = source_line;
	header->type = type;
	header->subtype = subtype;
	header->name = name;
	header->nonheap_resource = nonheap_resource;
	header->free_on_exit = free_on_exit;

	s_pointer_trailer *trailer = (s_pointer_trailer *)offset_pointer(header + 1, header->nonheap_resource ? 0 : header->size);

	trailer->signature = POINTER_TRAILER_SIGNATURE;
	queue_header(header);
}

static void queue_header(s_pointer_header *header)
{
	debug_memory_initialize_for_exit();

	if (header->identifier == debug_memory_globals.debug_allocation_identifier)
	{
		match_vwarn(THIS_FILE, 1186, false, "hit debug allocation");
	}

	if (!debug_memory_globals.header_queue || header < debug_memory_globals.valid_header_range_bottom)
	{
		debug_memory_globals.valid_header_range_bottom = header;
	}

	if (!debug_memory_globals.header_queue || header > debug_memory_globals.valid_header_range_top)
	{
		debug_memory_globals.valid_header_range_top = header;
	}

	header->next = debug_memory_globals.header_queue;

	if (header->next)
	{
		header->next->previous = header;
		header->next->checksum = checksum_header(header->next);
	}

	header->previous = NULL;
	debug_memory_globals.header_queue = header;
	header->checksum = checksum_header(header);
}

static void dequeue_header(s_pointer_header *header, char const *source_file, long source_line)
{
	if (header->identifier == debug_memory_globals.debug_free_identifier)
	{
		match_vwarn(THIS_FILE, 1225, false, "hit debug free");
	}

	if (header == debug_memory_globals.header_queue)
	{
		debug_memory_globals.header_queue = header->next;

		if (debug_memory_globals.header_queue)
		{
			debug_memory_globals.header_queue->previous = NULL;
			debug_memory_globals.header_queue->checksum = checksum_header(debug_memory_globals.header_queue);
		}
	}
	else
	{
		s_pointer_header *previous = header->previous;

		match_assert(THIS_FILE, 1240, previous);
		previous->next = header->next;
		previous->checksum = checksum_header(previous);

		if (previous->next)
		{
			previous->next->previous = previous;
			previous->next->checksum = checksum_header(previous->next);
		}
	}

	header->signature = POINTER_FREED_SIGNATURE;

	if (header->nonheap_resource && !header->free_on_exit)
	{
		bool success = g_nonheap_table.remove(header->nonheap_resource);

		match_assert(THIS_FILE, 1259, success);
	}
}

static unsigned long checksum_header(s_pointer_header *header)
{
	unsigned long checksum;

	crc_new(&checksum);
	crc_checksum_buffer(&checksum, header, offsetof(s_pointer_header, checksum));

	return checksum;
}

void debug_check_memory(char const *source_file, long source_line)
{
	check_debug_memory_globals(source_file, source_line);

	for (s_pointer_header *header = debug_memory_globals.header_queue; header; header = header->next)
	{
		check_header(header, source_file, source_line);
		_assert_return(header + 1, source_file, source_line);
	}
}

void debug_memory_free_for_exit(void)
{
	s_pointer_header *header = debug_memory_globals.header_queue;

	while (header)
	{
		s_pointer_header *next = header->next;

		if (header->free_on_exit)
		{
			if (header->nonheap_resource)
			{
				debug_track_nonheap_free_header(header, THIS_FILE, 1311);
			}
			else
			{
				match_vassert(THIS_FILE, 1315, false, "untested");
				debug_free(header + 1, THIS_FILE, 1316);
			}
		}

		header = next;
	}
}

void debug_dump_memory(void)
{
	debug_dump_memory_for_file(NULL);
}

void debug_memory_initialize_for_exit(void)
{
	if (!debug_memory_globals.initialized_for_exit)
	{
		debug_memory_globals.initialized_for_exit = true;
		atexit(debug_memory_manager_dispose);
		atexit(debug_dump_memory);
	}
}

void debug_dump_out_of_memory(char const *source_file, long source_line)
{
	error(_error_log, "dumping heap usage (currently %d bytes) to %s...", debug_memory_globals.current_heap_size + debug_memory_globals.current_nonheap_size, heap_dump_get_path());
	debug_dump_memory_erase_file();
	debug_dump_memory_by_file();
	debug_dump_memory_for_file(NULL);
}

void debug_dump_memory_for_file(char const *source_file_substring)
{
	FILE *dump_file = NULL;
	s_pointer_header *header = debug_memory_globals.header_queue;
	long total = 0;

	debug_check_memory(THIS_FILE, 1388);

	if (header)
	{
		match_vassert(THIS_FILE, 1392, g_debug_memory_constant_strings, "trying to dump memory after constant strings have been disposed!");

		// start with the oldest
		while (header && header->next)
		{
			header = header->next;
		}

		while (header)
		{
			if (!source_file_substring || strstr(header->source_file, source_file_substring))
			{
				char typebuf[256];

				if (!dump_file)
				{
					OutputDebugStringA("\r\n### MEMORY LEAKS DETECTED ###. Check root folder for heap_dump.txt!\r\n");
					fopen_s(&dump_file, heap_dump_get_path(), "a+b");

					if (!dump_file)
					{
						break;
					}

					fprintf(dump_file, "%-55s %5s %8s       %-35s %40s  %10s\r\n", "file", "line", "size", "type/subtype", "name", "id");
				}

				if (!header->type)
				{
					csstrnzcpy(typebuf, "", sizeof(typebuf));
				}
				else if (!header->subtype)
				{
					csstrnzcpy(typebuf, header->type, sizeof(typebuf));
				}
				else
				{
					csnzprintf(typebuf, sizeof(typebuf), "%s/%s", header->type, header->subtype);
				}

				fprintf(dump_file, "%-55s %5d %8d bytes %-35s %40s %c%10d\r\n", header->source_file, header->source_line, header->size, typebuf, !header->name ? "" : header->name, !header->nonheap_resource ? 'h' : 'n', header->identifier);

				if (source_file_substring)
				{
					char buffer[2048];

					csnzprintf(buffer, sizeof(buffer), "%s(%d): %d bytes %s %s %c%d\r\n", header->source_file, header->source_line, header->size, typebuf, !header->name ? "" : header->name, !header->nonheap_resource ? 'h' : 'n', header->identifier);
					OutputDebugStringA(buffer);
				}

				total += header->size;
			}

			header = header->previous;
		}
	}

	if (dump_file)
	{
		char buffer[2048];

		csnzprintf(buffer, sizeof(buffer), "\r\nTotal Allocated: %d bytes\r\n\r\n", total);
		fputs(buffer, dump_file);
		fclose(dump_file);
		OutputDebugStringA(buffer);
	}
}

static void debug_dump_memory_erase_file(void)
{
	FILE *dump_file;

	if (fopen_s(&dump_file, heap_dump_get_path(), "w") == 0)
	{
		fclose(dump_file);
	}
}

void debug_dump_memory_by_file(void)
{
	s_debug_source_file_data files[k_maximum_files_with_pointers];
	short file_count = 0;
	long total_count = 0;
	long total_size = 0;
	long heap_count = 0;
	long heap_size = 0;
	long nonheap_count = 0;
	long nonheap_size = 0;
	s_pointer_header *header = debug_memory_globals.header_queue;

	debug_check_memory(THIS_FILE, 1501);

	while (header)
	{
		short file_index;

		for (file_index = 0; file_index < file_count; file_index++)
		{
			if (header->source_file == files[file_index].name)
			{
				break;
			}
		}

		if (file_index == file_count)
		{
			match_assert(THIS_FILE, 1517, file_count<k_maximum_files_with_pointers);
			csmemset(&files[file_count++], 0, sizeof(files[0]));
			files[file_index].name = header->source_file;
			files[file_index].minimum_size = LONG_MAX;
			files[file_index].maximum_size = 0;
		}

		match_assert(THIS_FILE, 1525, file_index<file_count);

		total_count++;
		total_size += header->size;
		files[file_index].total_count++;
		files[file_index].total_size += header->size;

		if (!header->nonheap_resource)
		{
			heap_count++;
			heap_size += header->size;
			files[file_index].heap_count++;
			files[file_index].heap_size += header->size;
		}
		else
		{
			nonheap_count++;
			nonheap_size += header->size;
			files[file_index].nonheap_count++;
			files[file_index].nonheap_size += header->size;
		}

		if (header->size < files[file_index].minimum_size)
		{
			files[file_index].minimum_size = header->size;
		}

		if (header->size > files[file_index].maximum_size)
		{
			files[file_index].maximum_size = header->size;
		}

		header = header->next;
	}

	match_assert(THIS_FILE, 1563, heap_size==debug_memory_globals.current_heap_size);
	match_assert(THIS_FILE, 1564, nonheap_size==debug_memory_globals.current_nonheap_size);

	if (file_count)
	{
		short file_index;
		FILE *dump_file;
		s_system_memory_information memory;

		if (fopen_s(&dump_file, heap_dump_get_path(), "a+b") == 0)
		{
			qsort(files, file_count, sizeof(files[0]), compare_files_by_total_size);
			fprintf(dump_file, "%-55s %12s %12s %6s %12s %6s %8s %8s %10s\r\n", "file", "bytes", "heap size", "blocks", "nonheap size", "blocks", "min", "max", "avg");

			for (file_index = 0; file_index < file_count; file_index++)
			{
				fprintf(dump_file, "%-55s %12d %12d %6d %12d %6d %8d %8d %10.1f\r\n", files[file_index].name, files[file_index].total_size, files[file_index].heap_size, files[file_index].heap_count, files[file_index].nonheap_size, files[file_index].nonheap_count, files[file_index].minimum_size, files[file_index].maximum_size, (real)files[file_index].total_size / files[file_index].total_count);
			}

			system_memory_information_get(&memory);
			fprintf(dump_file, "\r\n");
			fprintf(dump_file, "largest sizes: heap %d bytes, nonheap %d bytes\r\n", debug_memory_globals.largest_heap_size, debug_memory_globals.largest_nonheap_size);
			fprintf(dump_file, "current sizes: %d bytes (heap %d in %d blocks, nonheap %d in %d blocks)\r\n", total_size, heap_size, heap_count, nonheap_size, nonheap_count);
			fprintf(dump_file, "physical usage: %d bytes (%d bytes free, %d bytes total)\r\n", memory.total - memory.free, memory.free, memory.total);
			fprintf(dump_file, "\r\n");
			fclose(dump_file);
		}
	}
}

static int compare_files_by_total_size(void const *elem0, void const *elem1)
{
	s_debug_source_file_data const *row0 = (s_debug_source_file_data const *)elem0;
	s_debug_source_file_data const *row1 = (s_debug_source_file_data const *)elem1;

	return row1->total_size - row0->total_size;
}

void debug_memory_get_tracked_sizes(long *current_heap_size, long *current_nonheap_size)
{
	if (current_heap_size)
	{
		*current_heap_size = debug_memory_globals.current_heap_size;
	}

	if (current_nonheap_size)
	{
		*current_nonheap_size = debug_memory_globals.current_nonheap_size;
	}
}

void system_debug_memory_internal(char const *place, char const *source_file, long source_line)
{
	static __int64 initial_time = NONE;
	static FILE *stream = NULL;
	static s_system_memory_information start_memory;
	bool write_to_file = true;

	if (initial_time == NONE)
	{
		initial_time = profile_get_time();
		BEGIN_TRACKING_NONHEAP_ALLOCATION(&start_memory);
	}

	if (!stream && write_to_file)
	{
#ifdef TAG_BUILD
		char stream_path[MAX_PATH];

		/* an original bug: the directory is a wide string */
		sprintf_s(stream_path, sizeof(stream_path), "%s\\%s", architect_personal_directory(), MEMORY_USAGE_FILENAME);
		fopen_s(&stream, stream_path, "w");
#else
		fopen_s(&stream, MEMORY_USAGE_FILENAME, "w");
#endif
	}

	if (stream && write_to_file)
	{
		char buffer[512];
		s_system_memory_information status;

		system_memory_information_get(&status);
		csnzprintf(buffer, sizeof(buffer), "%7.3fM %8.2fms %s\n", status.free / 1048576.0f, profile_time_to_msec(initial_time, profile_get_time()), place);
		fputs(buffer, stream);
		fflush(stream);
		OutputDebugStringA(buffer);
	}

	debug_end_tracking_nonheap_allocation(&start_memory, place, source_file, source_line, "system debug memory", place, NULL);
	BEGIN_TRACKING_NONHEAP_ALLOCATION(&start_memory);
}

void debug_xbox_memory_consumer(char const *consumer, char const *source_file, long source_line)
{
	xbox_memory_globals.consumer = consumer;
	xbox_memory_globals.source_file = source_file;
	xbox_memory_globals.source_line = source_line;
}

long upload_heap_dump_start(long maximum_file_count, s_file_reference *out_file_list)
{
	long file_count = 0;

	match_assert(THIS_FILE, 1749, out_file_list);
	match_assert(THIS_FILE, 1750, maximum_file_count > 0);

	if (debug_memory_globals.heap_dumped)
	{
		file_reference_create_from_path(&out_file_list[file_count], heap_dump_get_path(), false);
		file_count++;
	}

	return file_count;
}

void upload_heap_dump_complete(void)
{
}

#ifdef _XBOX

void *XMemAlloc_Internal(unsigned long size, unsigned long allocation_attributes)
{
	XALLOC_ATTRIBUTES attributes = *(XALLOC_ATTRIBUTES *)&allocation_attributes;
	char const *type = xbox_allocator_type(attributes.dwAllocatorId, attributes.dwObjectType);
	void *pointer = XMemAllocDefault(size, allocation_attributes);

	if (pointer && xbox_allocator_in_main_thread())
	{
		debug_track_nonheap_alloc(pointer, size, _debug_memory_type_normal, xbox_memory_globals.source_file, xbox_memory_globals.source_line, type, xbox_memory_globals.consumer, "");
	}

	return pointer;
}

static bool xbox_allocator_in_main_thread(void)
{
	return g_main_thread_id == 0 || g_main_thread_id == GetCurrentThreadId();
}

static char const *xbox_allocator_type(unsigned long allocator_id, unsigned long object_type)
{
	char const *type = "<unknown xmemory-alloc>";

	switch (allocator_id)
	{
	case eXALLOCAllocatorId_D3D8:
		type = "D3D8";
		break;

	case eXALLOCAllocatorId_D3DX8:
		type = "D3DX8";
		break;

	case eXALLOCAllocatorId_DSOUND:
		type = "DSOUND";
		break;

	case eXALLOCAllocatorId_XAPI:
		type = "XAPI";
		break;

	case eXALLOCAllocatorId_XACT:
		type = "XACT";
		break;

	case eXALLOCAllocatorId_XBOXKERNEL:
		type = "XBOXKERNEL";
		break;

	case eXALLOCAllocatorId_XBDM:
		type = "XBDM";
		break;

	case eXALLOCAllocatorId_XGRAPHICS:
		type = "XGRAPHICS";
		break;

	case eXALLOCAllocatorId_XONLINE:
		type = "XONLINE";
		break;

	case eXALLOCAllocatorId_XVOICE:
		type = "XVOICE";
		break;

	case eXALLOCAllocatorId_XHV:
		type = "XHV";
		break;

	case eXALLOCAllocatorId_USB:
		type = "USB";
		break;

	case eXALLOCAllocatorId_XMV:
		type = "XMV";
		break;

	case eXALLOCAllocatorId_SHADERCOMPILER:
		type = "shader compiler";
		break;
	}

	return type;
}

void XMemFree_Internal(void *pointer, unsigned long allocation_attributes)
{
	XMemFreeDefault(pointer, allocation_attributes);

	if (xbox_allocator_in_main_thread())
	{
		debug_track_nonheap_free(pointer, xbox_memory_globals.source_file, xbox_memory_globals.source_line);
	}
}

unsigned long XMemSize_Internal(void *pointer, unsigned long allocation_attributes)
{
	unsigned long size = XMemSizeDefault(pointer, allocation_attributes);

	return size;
}

#endif
