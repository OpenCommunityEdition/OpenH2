/* ---------- headers */

#ifdef OPENH2_NATIVE
/* port: compile the tracker itself without changing the Release callers. */
#define OPENH2_DEBUG_MEMORY_IMPLEMENTATION
#endif

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_system_memory.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "memory/constant_pool.h"
#include "memory/crc.h"
#include "memory/hashtable.h"
#include "tag_files/files.h"

#ifdef OPENH2_NATIVE
/* port: use host thread identities and local diagnostics. */
#include "xbox/tu_shell.h"
#include "xbox/tu_system.h"
#include "xbox/memory_dump.h"
#include <stdexcept>
#define GetCurrentThreadId system_thread_id
#define OutputDebugStringA system_output_debug_string
#else
#include <xtl.h>
#endif
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#ifdef OPENH2_NATIVE
/* port: the private utility directory owns the dump. */
#define HEAP_DUMP_FILENAME "heap_dump.txt"
#else
#define HEAP_DUMP_FILENAME "d:\\heap_dump.txt"
#define MEMORY_USAGE_FILENAME "d:\\memusage.txt"
#endif

enum
{
	DEBUG_MEMORY_GLOBALS_SIGNATURE = 'SAFT',
	POINTER_HEADER_SIGNATURE = '--->',
	POINTER_TRAILER_SIGNATURE = '<---',
	POINTER_FREED_SIGNATURE = '<BAD',

	k_maximum_pointer_size = 0x20000000,
	k_maximum_alignment_bits = 12,
	k_maximum_files_with_pointers = 512,

	k_maximum_nonheap_resources = 0x3000,
	k_nonheap_table_bucket_count = 2 * k_maximum_nonheap_resources,
	k_maximum_constant_string_count = 0x4000,
	k_maximum_constant_string_size = 0x20000,
	k_emergency_reserve_size = 0x80000,

	k_memory_status_warning_difference = 0x4000,

	k_allocated_memory_fill = 0xCD,
	k_freed_memory_fill = 0xDD
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\cseries\\debug_memory.cpp"

#define BEGIN_TRACKING_NONHEAP_ALLOCATION(information) \
	do \
	{ \
		debug_begin_tracking_nonheap_allocation(information); \
	} while (0)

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

static void debug_memory_free_emergency_reserve(void);
static void check_debug_memory_globals(char const *source_file, long source_line);
static char const *build_constant_string(char const *string);
static void debug_alloc_failed(unsigned int size, unsigned int old_size, bool nonheap, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
static void debug_initialize_memory(void *pointer, long fill, unsigned int size);
static void check_header(s_pointer_header *header, char const *source_file, long source_line);
static void check_pointer(void *pointer, char const *source_file, long source_line);
static void debug_track_nonheap_free_header(s_pointer_header *header, char const *source_file, long source_line);
static char const *strip_source_directory(char const *source_file);
static void build_header_and_trailer(void *pointer, unsigned int size, long offset, char const *source_file, long source_line, char const *type, char const *subtype, char const *name, void const *nonheap_resource, bool free_on_exit);
static void queue_header(s_pointer_header *header);
static void dequeue_header(s_pointer_header *header, char const *source_file, long source_line);
static unsigned long checksum_header(s_pointer_header *header);
static void debug_dump_memory_erase_file(void);
static int compare_files_by_total_size(void const *elem0, void const *elem1);
static bool xbox_allocator_in_main_thread(void);
static char const *xbox_allocator_type(unsigned long allocator_id, unsigned long object_type);

/* ---------- globals */

#ifdef OPENH2_NATIVE
/* port: a returning launch needs the same initial state as a new process. */
static s_debug_memory_globals const k_initial_debug_memory_globals =
#else
static s_debug_memory_globals debug_memory_globals =
#endif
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

#ifdef OPENH2_NATIVE
/* port: the first sample belongs to the current launch. */
static s_debug_memory_globals debug_memory_globals = k_initial_debug_memory_globals;
static __int64 initial_time = NONE;
#endif

static s_constant_pool *g_debug_memory_constant_strings = NULL;
static c_hash_table<s_pointer_header *, void> g_nonheap_table;

s_xbox_memory_globals xbox_memory_globals = { "", "", 0 };

static unsigned long g_main_thread_id = GetCurrentThreadId();

/* ---------- code */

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
	g_nonheap_table.create("nonheap table", k_nonheap_table_bucket_count, k_maximum_nonheap_resources, nonheap_hash_function, nonheap_compare_function, THIS_FILE, 285, g_system_allocation);
	g_debug_memory_constant_strings = constant_pool_new("debug memory strings", k_maximum_constant_string_count, k_maximum_constant_string_size, constant_pool_string_size_function, string_hash_table_hash_function, NULL, string_hash_table_compare_function, NULL, g_system_allocation);
	match_vassert(THIS_FILE, 297, g_debug_memory_constant_strings, "failed to create debug memory constant string pool");
}

void debug_memory_manager_dispose(void)
{
#ifdef OPENH2_NATIVE
	/* port: a rejected or interrupted shell can skip cseries_dispose.
	   Live clients still need the strings and the resource table. */
	debug_memory_free_for_exit();
	if (debug_memory_globals.header_queue)
		throw std::logic_error("debug memory still has live clients");
#endif
	constant_pool_dispose(g_debug_memory_constant_strings);
#ifdef OPENH2_NATIVE
	/* port: the desktop process can start the manager again before static destruction. */
	g_debug_memory_constant_strings = NULL;
	if (g_nonheap_table.created())
		g_nonheap_table.dispose(THIS_FILE, __LINE__);
#endif
	debug_memory_free_emergency_reserve();
#ifdef OPENH2_NATIVE
	/* port: clear the diagnostic counters and consumer after the last free. */
	debug_memory_globals = k_initial_debug_memory_globals;
	xbox_memory_consumer_end();
	initial_time = NONE;
#endif
}

static void debug_memory_free_emergency_reserve(void)
{
	if (debug_memory_globals.emergency_reserve)
	{
		system_free(debug_memory_globals.emergency_reserve);
		debug_memory_globals.emergency_reserve = NULL;
	}
}

void *debug_malloc(unsigned int size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	void *new_user_pointer = NULL;

	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	match_assert(THIS_FILE, 480, size>0 && size<k_maximum_pointer_size);
	match_assert(THIS_FILE, 481, alignment_bits>=0 && alignment_bits<=k_maximum_alignment_bits);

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

		match_assert(THIS_FILE, 500, (user_address&(alignment-1))==0);
		match_assert(THIS_FILE, 501, system_address<=user_address-sizeof(s_pointer_header));
		match_assert(THIS_FILE, 502, user_address+size+sizeof(s_pointer_trailer)<=system_address+system_size);

		new_user_pointer = pointer_from_address(user_address);
		debug_initialize_memory(new_user_pointer, k_allocated_memory_fill, size);
		build_header_and_trailer(new_user_pointer, size, offset, source_file, source_line, type, subtype, name, NULL, false);
		debug_memory_globals.current_heap_size += size;

		if (debug_memory_globals.largest_heap_size < debug_memory_globals.current_heap_size)
		{
			debug_memory_globals.largest_heap_size = debug_memory_globals.current_heap_size;
		}
	}
	else
	{
		debug_alloc_failed(size, 0, false, source_file, source_line, type, subtype, name);
	}

	return new_user_pointer;
}

static void check_debug_memory_globals(char const *source_file, long source_line)
{
	match_vassert(THIS_FILE, 320, debug_memory_globals.header_signature == DEBUG_MEMORY_GLOBALS_SIGNATURE && debug_memory_globals.trailer_signature == DEBUG_MEMORY_GLOBALS_SIGNATURE,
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
			match_assert(THIS_FILE, 390, stricmp(string, result)==0);
		}
		else if (!warned)
		{
			match_vwarn(THIS_FILE, 398, false, "debug constant string pool is out of memory! (increase k_maximum_constant_string_size)");
			warned = true;
		}
	}

	return result;
}

static void debug_alloc_failed(unsigned int size, unsigned int old_size, bool nonheap, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	debug_memory_free_emergency_reserve();

	if (get_extra_physical_memory_size())
	{
		error(_error_log, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
		error(_error_log, "!!!!!!!!!!!!!!!YOU REQUESTED EXTRA MEMORY!!!!!!!!!!!!");
		error(_error_log, "!!!!!!!!!!!!!!!AND THEN RAN OUT OF MEMORY!!!!!!!!!!!!");
		error(_error_log, "!!!!!!!!!!!!IF IT HURTS, THEN STOP DOING IT!!!!!!!!!!");
		error(_error_log, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
	}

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
		match_vassert(THIS_FILE, 459, false, "out of memory: heap_dump.txt created");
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
		s_pointer_header *header = (s_pointer_header *)pointer - 1;

		source_file = strip_source_directory(source_file);
		check_debug_memory_globals(source_file, source_line);
		check_header(header, source_file, source_line);
		check_pointer(pointer, source_file, source_line);
		debug_memory_globals.current_heap_size -= header->size;
		dequeue_header(header, source_file, source_line);
		debug_initialize_memory(pointer, k_freed_memory_fill, header->size);
		system_free(offset_pointer(header, -header->offset));
	}
}

static void check_header(s_pointer_header *header, char const *source_file, long source_line)
{
	char const *failure = NULL;

	match_vassert(THIS_FILE, 335, debug_memory_globals.header_queue,
		csnzprintf(temporary, sizeof(temporary), "Attempted an operation with pointer at 0x%x when no pointers have been allocated. (%s:%d)", header + 1, source_file, source_line));
	match_vassert(THIS_FILE, 340, header >= debug_memory_globals.valid_header_range_bottom && header <= debug_memory_globals.valid_header_range_top,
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

	match_vassert(THIS_FILE, 358, !failure,
		csnzprintf(temporary, sizeof(temporary), "Invalid pointer: %s header: 0x%x signature: 0x%x size: 0x%x (accessed by %s:%d)", failure, header, header->signature, header->size, source_file, source_line));
}

static void check_pointer(void *pointer, char const *source_file, long source_line)
{
	s_pointer_header *header = (s_pointer_header *)pointer - 1;
	s_pointer_trailer *trailer = (s_pointer_trailer *)offset_pointer(header + 1, header->nonheap_resource ? 0 : header->size);

	match_vassert(THIS_FILE, 374, trailer->signature == POINTER_TRAILER_SIGNATURE,
		csnzprintf(temporary, sizeof(temporary), "Pointer allocated at %s, %d has overrun the end of its buffer. (Size: %d) (%s:%d)", header->source_file, header->source_line, header->size, source_file, source_line));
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
	check_pointer(pointer, source_file, source_line);
	match_assert(THIS_FILE, 633, system_get_used_memory_size(header)>=header->offset+sizeof(s_pointer_header)+header->size+sizeof(s_pointer_trailer));

	return header->size;
}

void *debug_realloc(void *old_user_pointer, unsigned int new_size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	void *new_user_pointer = NULL;

	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	match_assert(THIS_FILE, 653, new_size>=0 && new_size<k_maximum_pointer_size);
	match_assert(THIS_FILE, 654, alignment_bits>=0 && alignment_bits<=k_maximum_alignment_bits);

	type = build_constant_string(type);
	subtype = build_constant_string(subtype);
	name = build_constant_string(name);

	if (new_size > 0)
	{
		if (old_user_pointer)
		{
			s_pointer_header *old_header = (s_pointer_header *)old_user_pointer - 1;

			check_header(old_header, source_file, source_line);
			check_pointer(old_user_pointer, source_file, source_line);

			unsigned int old_size = old_header->size;
			long old_offset = old_header->offset;

			// the block keeps the description of its first allocation
			source_file = old_header->source_file;
			source_line = old_header->source_line;
			type = old_header->type;
			subtype = old_header->subtype;
			name = old_header->name;

			void *old_system_pointer = offset_pointer(old_header, -old_header->offset);

			dequeue_header(old_header, source_file, source_line);

			unsigned int alignment = 1 << alignment_bits;
			unsigned int new_system_size = (alignment - 1) + new_size + sizeof(s_pointer_header) + sizeof(s_pointer_trailer);

			/* an original bug: the second test is the wrong way round, so the data is not moved down when the smaller block cuts it off */
			if (alignment < old_offset && old_offset + old_size < (alignment - 1) + new_size)
			{
				csmemmove(offset_pointer(old_system_pointer, sizeof(s_pointer_header) + alignment - 1), old_user_pointer, old_size);
				old_offset = alignment - 1;
			}

			void *new_system_pointer = system_realloc(old_system_pointer, new_system_size);

			if (new_system_pointer)
			{
				unsigned int new_system_address = address_from_pointer(new_system_pointer);
				unsigned int new_user_address = (new_system_address + sizeof(s_pointer_header) + (alignment - 1)) & ~(alignment - 1);
				unsigned int new_header_address = new_user_address - sizeof(s_pointer_header);
				long new_offset = new_header_address - new_system_address;

				match_assert(THIS_FILE, 742, (new_user_address&(alignment-1))==0);
				match_assert(THIS_FILE, 743, new_system_address<=new_user_address-sizeof(s_pointer_header));
				match_assert(THIS_FILE, 744, new_user_address+new_size+sizeof(s_pointer_trailer)<=new_system_address+new_system_size);

				new_user_pointer = pointer_from_address(new_user_address);

				if (new_offset != old_offset)
				{
					unsigned int data_address = new_system_address + old_offset + sizeof(s_pointer_header);
					unsigned int data_size = MIN(new_size, old_size);

					match_assert(THIS_FILE, 756, new_system_address<=data_address-sizeof(s_pointer_header));
					match_assert(THIS_FILE, 757, data_address+data_size<=new_system_address+new_system_size);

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

	return new_user_pointer;
}

void debug_track_nonheap_alloc(void const *nonheap_resource, unsigned int size, debug_memory_type memory_type, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	match_assert(THIS_FILE, 828, size>=0 && size<k_maximum_pointer_size);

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

			match_vwarn(THIS_FILE, 855, old_resource == NULL, "unexpectedly found a duplicate nonheap resource");

			if (old_resource == NULL)
			{
				if (!g_nonheap_table.add(nonheap_resource, &header))
				{
					static bool show_warning = true;

					if (show_warning)
					{
						match_vwarn(THIS_FILE, 865, false, "the debug memory nonheap hash table is full, increase k_maximum_nonheap_resources");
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

	match_assert(THIS_FILE, 896, nonheap_resource);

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
			match_assert(THIS_FILE, 913, header != NULL);
		}
	}

	if (header)
	{
		debug_track_nonheap_free_header(header, source_file, source_line);
	}
}

static void debug_track_nonheap_free_header(s_pointer_header *header, char const *source_file, long source_line)
{
	match_assert(THIS_FILE, 935, header);
	check_header(header, source_file, source_line);
	check_pointer(header + 1, source_file, source_line);
	match_assert(THIS_FILE, 938, debug_memory_globals.current_nonheap_size >= header->size);
	debug_memory_globals.current_nonheap_size -= header->size;
	dequeue_header(header, source_file, source_line);
	system_free(header);
}

void debug_begin_tracking_nonheap_allocation(s_system_memory_information *initial_memory)
{
	system_memory_information_get(initial_memory);
}

void debug_end_tracking_nonheap_allocation(s_system_memory_information const *initial_memory, void const *nonheap_resource, char const *source_file, long source_line, char const *tracking_type, char const *tracking_subtype, char const *tracking_name)
{
	s_system_memory_information information;

	system_memory_information_get(&information);

	long physical_delta = initial_memory->free - information.free;
	long tracked_heap_allocations = information.tracked_heap_size - initial_memory->tracked_heap_size;
	long tracked_nonheap_allocations = information.tracked_nonheap_size - initial_memory->tracked_nonheap_size;

	// what is already tracked does not count
	physical_delta -= tracked_heap_allocations;
	physical_delta -= tracked_nonheap_allocations;

	if (physical_delta > 0)
	{
		match_warn(THIS_FILE, 1027, nonheap_resource != NULL);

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
		match_vwarn(THIS_FILE, 1104, false, "hit debug allocation");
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
		match_vwarn(THIS_FILE, 1143, false, "hit debug free");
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

		match_assert(THIS_FILE, 1158, previous);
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

		match_assert(THIS_FILE, 1177, success);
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
		check_pointer(header + 1, source_file, source_line);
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
				debug_track_nonheap_free_header(header, THIS_FILE, 1229);
			}
			else
			{
				match_vassert(THIS_FILE, 1233, false, "untested");
				debug_free(header + 1, THIS_FILE, 1234);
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
	}
}

void debug_dump_out_of_memory(char const *source_file, long source_line)
{
	error(_error_log, "dumping heap usage (currently %d bytes) to %s...", debug_memory_globals.current_heap_size + debug_memory_globals.current_nonheap_size, HEAP_DUMP_FILENAME);
	debug_dump_memory_erase_file();
	debug_dump_memory_by_file();
	debug_dump_memory_for_file(NULL);
}

void debug_dump_memory_for_file(char const *source_file_substring)
{
	FILE *dump_file = NULL;
	s_pointer_header *header = debug_memory_globals.header_queue;
	long total = 0;

	debug_check_memory(THIS_FILE, 1302);

	if (header)
	{
		match_vassert(THIS_FILE, 1306, g_debug_memory_constant_strings, "trying to dump memory after constant strings have been disposed!");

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
#ifdef OPENH2_NATIVE
					/* port: append only to the private heap dump. */
					dump_file = utility_heap_dump_open(true);
					if (dump_file)
						system_output_debug_string("Writing memory report to the utility directory.\n");
#else
					OutputDebugStringA("\r\n### MEMORY LEAKS DETECTED ###. Check root folder for heap_dump.txt!\r\n");
					dump_file = fopen(HEAP_DUMP_FILENAME, "a+b");
#endif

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

#ifdef OPENH2_NATIVE
				/* port: match the desktop variadic argument types. */
				fprintf(dump_file, "%-55s %5ld %8u bytes %-35s %40s %c%10ld\r\n",
#else
				fprintf(dump_file, "%-55s %5d %8d bytes %-35s %40s %c%10d\r\n",
#endif
					header->source_file, header->source_line, header->size, typebuf, !header->name ? "" : header->name, !header->nonheap_resource ? 'h' : 'n', header->identifier);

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
#ifdef OPENH2_NATIVE
	/* port: start a fresh report in the utility directory. */
	FILE *dump_file = utility_heap_dump_open(false);
#else
	FILE *dump_file = fopen(HEAP_DUMP_FILENAME, "w");
#endif

	if (dump_file)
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

	debug_check_memory(THIS_FILE, 1407);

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
			match_assert(THIS_FILE, 1423, file_count<k_maximum_files_with_pointers);
			csmemset(&files[file_count++], 0, sizeof(files[0]));
			files[file_index].name = header->source_file;
			files[file_index].minimum_size = LONG_MAX;
			files[file_index].maximum_size = 0;
		}

		match_assert(THIS_FILE, 1431, file_index<file_count);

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

	match_assert(THIS_FILE, 1469, heap_size==debug_memory_globals.current_heap_size);
	match_assert(THIS_FILE, 1470, nonheap_size==debug_memory_globals.current_nonheap_size);

	if (file_count)
	{
#ifdef OPENH2_NATIVE
		/* port: keep the summary with the individual allocations. */
		FILE *dump_file = utility_heap_dump_open(true);
#else
		FILE *dump_file = fopen(HEAP_DUMP_FILENAME, "a+b");
#endif
		s_system_memory_information memory;
		short file_index;

		if (dump_file)
		{
			qsort(files, file_count, sizeof(files[0]), compare_files_by_total_size);
			fprintf(dump_file, "%-55s %12s %12s %6s %12s %6s %8s %8s %10s\r\n", "file", "bytes", "heap size", "blocks", "nonheap size", "blocks", "min", "max", "avg");

			for (file_index = 0; file_index < file_count; file_index++)
			{
#ifdef OPENH2_NATIVE
				/* port: match the desktop variadic argument types. */
				fprintf(dump_file, "%-55s %12ld %12ld %6ld %12ld %6ld %8lu %8lu %10.1f\r\n",
#else
				fprintf(dump_file, "%-55s %12d %12d %6d %12d %6d %8d %8d %10.1f\r\n",
#endif
					files[file_index].name, files[file_index].total_size, files[file_index].heap_size, files[file_index].heap_count, files[file_index].nonheap_size, files[file_index].nonheap_count, files[file_index].minimum_size, files[file_index].maximum_size, (real)files[file_index].total_size / files[file_index].total_count);
			}

			system_memory_information_get(&memory);
			fprintf(dump_file, "\r\n");
#ifdef OPENH2_NATIVE
			/* port: match the desktop variadic argument types. */
			fprintf(dump_file, "largest sizes: heap %ld bytes, nonheap %ld bytes\r\n",
#else
			fprintf(dump_file, "largest sizes: heap %d bytes, nonheap %d bytes\r\n",
#endif
				debug_memory_globals.largest_heap_size, debug_memory_globals.largest_nonheap_size);
#ifdef OPENH2_NATIVE
			/* port: match the desktop variadic argument types. */
			fprintf(dump_file, "current sizes: %ld bytes (heap %ld in %ld blocks, nonheap %ld in %ld blocks)\r\n",
#else
			fprintf(dump_file, "current sizes: %d bytes (heap %d in %d blocks, nonheap %d in %d blocks)\r\n",
#endif
				total_size, heap_size, heap_count, nonheap_size, nonheap_count);
#ifdef OPENH2_NATIVE
			/* port: match the desktop variadic argument types. */
			fprintf(dump_file, "physical usage: %ld bytes (%ld bytes free, %ld bytes total)\r\n",
#else
			fprintf(dump_file, "physical usage: %d bytes (%d bytes free, %d bytes total)\r\n",
#endif
				memory.total - memory.free, memory.free, memory.total);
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

void check_memory_status(memory_status *status, char const *string)
{
	s_system_memory_information information;

	system_memory_information_get(&information);
	status->minimum_free = MIN(information.free, status->minimum_free);
	status->maximum_free = MAX(information.free, status->maximum_free);

	if (status->maximum_free - status->minimum_free > k_memory_status_warning_difference)
	{
		error(_error_silent, "memory check failed at %s, difference between min and max memory free is %d", string, status->maximum_free - status->minimum_free);
	}
}

void system_debug_memory_internal(char const *place, char const *source_file, long source_line)
{
#ifndef OPENH2_NATIVE
	/* port: desktop disposal resets the first sample before another launch. */
	static __int64 initial_time = NONE;
#endif
	static FILE *stream = NULL;
	static s_system_memory_information start_memory;
	bool write_to_file = false;

	if (initial_time == NONE)
	{
		initial_time = profile_get_time();
		BEGIN_TRACKING_NONHEAP_ALLOCATION(&start_memory);
	}

#ifndef OPENH2_NATIVE
	/* port: TU leaves this optional DVD log disabled. */
	if (!stream && write_to_file)
	{
		stream = fopen(MEMORY_USAGE_FILENAME, "w");
	}
#endif

	if (stream && write_to_file)
	{
		s_system_memory_information status;
		char buffer[512];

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

	match_assert(THIS_FILE, 1643, out_file_list);
	match_assert(THIS_FILE, 1644, maximum_file_count > 0);

#ifndef OPENH2_NATIVE
	/* port: never offer local diagnostics for upload. */
	if (debug_memory_globals.heap_dumped)
	{
		file_reference_create_from_path(&out_file_list[file_count], HEAP_DUMP_FILENAME, false);
		file_count++;
	}
#endif

	return file_count;
}

void upload_heap_dump_complete(void)
{
}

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
