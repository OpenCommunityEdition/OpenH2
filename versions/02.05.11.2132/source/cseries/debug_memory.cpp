/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "memory/crc.h"

#include "cseries/cseries_platform.h"
#include <limits.h>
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

	k_maximum_pointer_size = 0x10000000,
	k_maximum_alignment_bits = 8,
	k_maximum_files_with_pointers = 512,
	k_maximum_string_space_size = 1024,

	k_emergency_reserve_size = 0x20000,

	k_memory_status_warning_difference = 0x4000,
	k_maximum_free_for_exit_milliseconds = 1000,

	k_allocated_memory_fill = 0xCD,
	k_freed_memory_fill = 0xDD
};

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\cseries\\debug_memory.cpp"

/* A block that is not on the heap has no data between its header and its trailer. */
#define get_trailer_from_header(header) ((s_pointer_trailer *)offset_pointer((header) + 1, (header)->nonheap_resource ? 0 : (header)->size))

#define BEGIN_TRACKING_NONHEAP_ALLOCATION(initial_memory) \
	do \
	{ \
		debug_begin_tracking_nonheap_allocation(initial_memory); \
	} while (0)

#define END_TRACKING_NONHEAP_ALLOCATION(initial_memory, nonheap_resource, line, type, subtype, name) \
	do \
	{ \
		debug_end_tracking_nonheap_allocation(initial_memory, nonheap_resource, THIS_FILE, line, type, subtype, name); \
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
	char const *tracking_type;
	char const *tracking_subtype;
	char const *tracking_name;
	void const *nonheap_resource;
	bool free_on_exit;
	unsigned long unused[2];
	unsigned long checksum;
};

/* The strings of the header follow it. */
struct s_pointer_trailer
{
	unsigned long signature;
	unsigned long trailing_string_space;
};

struct s_debug_memory_globals
{
	unsigned long header_signature;
	long current_heap_size;
	long current_nonheap_size;
	long largest_heap_size;
	long largest_nonheap_size;
	unsigned long trailing_string_space;
	s_pointer_header *header_queue;
	s_pointer_header *valid_header_range_bottom;
	s_pointer_header *valid_header_range_top;
	long identifier;
	bool heap_dumped;
	long debug_allocation_identifier;
	long debug_free_identifier;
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

static void debug_memory_free_emergancy_reserve(void);
static void check_debug_memory_globals(char const *source_file, long source_line);
static void debug_alloc_failed(unsigned int size, unsigned int old_size, bool nonheap, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
static void debug_initialize_memory(void *pointer, long fill, unsigned int size);
static void check_header(s_pointer_header *header, char const *source_file, long source_line);
static void check_pointer(void *pointer, char const *source_file, long source_line);
static void build_header_and_trailer(void *pointer, unsigned int size, long offset, char const *source_file, long source_line, char const *type, char const *subtype, char const *name, void const *nonheap_resource, bool free_on_exit, unsigned int trailing_string_space);
static unsigned int calculate_trailing_string_space(char const *type, char const *subtype, char const *name);
static void write_trailing_strings(s_pointer_header *header, char *destination);
static char const *strip_source_directory(char const *source_file);
static void queue_header(s_pointer_header *header);
static void dequeue_header(s_pointer_header *header, char const *source_file, long source_line);
static unsigned long checksum_header(s_pointer_header *header);
static s_pointer_header *find_header_for_nonheap_resource(void const *nonheap_resource);
static void debug_dump_memory_erase_file(void);
static int compare_files_by_total_size(void const *elem0, void const *elem1);
#ifdef _XBOX
static char const *xbox_allocator_type(unsigned long allocator_id, unsigned long object_type);
#endif

/* ---------- globals */

void *g_emergancy_memory_reserve = NULL;

static s_debug_memory_globals debug_memory_globals =
{
	DEBUG_MEMORY_GLOBALS_SIGNATURE,
	0,
	0,
	0,
	0,
	0,
	NULL,
	NULL,
	NULL,
	0,
	false,
	NONE,
	NONE,
	DEBUG_MEMORY_GLOBALS_SIGNATURE
};

s_xbox_memory_globals xbox_memory_globals = { "", "", 0 };

#ifdef DEBUG
/* ---------- code */

void debug_memory_manager_initialize(void)
{
	g_emergancy_memory_reserve = system_malloc(k_emergency_reserve_size);
}

void debug_memory_manager_dispose(void)
{
	debug_memory_free_emergancy_reserve();
}

static void debug_memory_free_emergancy_reserve(void)
{
	if (g_emergancy_memory_reserve)
	{
		system_free(g_emergancy_memory_reserve);
		g_emergancy_memory_reserve = NULL;
	}
}

void *debug_malloc(unsigned int size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	void *new_user_pointer = NULL;

	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	match_assert(THIS_FILE, 345, size>0 && size<k_maximum_pointer_size);
	match_assert(THIS_FILE, 346, alignment_bits>=0 && alignment_bits<k_maximum_alignment_bits);

	unsigned int alignment = 1 << alignment_bits;
	unsigned int trailing_string_space = calculate_trailing_string_space(type, subtype, name);
	unsigned int system_size = (alignment - 1) + sizeof(s_pointer_header) + size + sizeof(s_pointer_trailer) + trailing_string_space;
	void *new_system_pointer = system_malloc(system_size);

	if (new_system_pointer)
	{
		unsigned int system_address = address_from_pointer(new_system_pointer);
		unsigned int user_address = (system_address + sizeof(s_pointer_header) + (alignment - 1)) & ~(alignment - 1);
		unsigned int header_address = user_address - sizeof(s_pointer_header);
		long offset = header_address - system_address;

		match_assert(THIS_FILE, 360, (user_address&(alignment-1))==0);
		match_assert(THIS_FILE, 361, system_address<=user_address-sizeof(s_pointer_header));
		match_assert(THIS_FILE, 362, user_address+size+sizeof(s_pointer_trailer)+trailing_string_space<=system_address+system_size);

		new_user_pointer = pointer_from_address(user_address);
		debug_initialize_memory(new_user_pointer, k_allocated_memory_fill, size);
		build_header_and_trailer(new_user_pointer, size, offset, source_file, source_line, type, subtype, name, NULL, false, trailing_string_space);
		debug_memory_globals.current_heap_size += size;

		if (debug_memory_globals.largest_heap_size < debug_memory_globals.current_heap_size)
		{
			debug_memory_globals.largest_heap_size = debug_memory_globals.current_heap_size;
		}

		debug_memory_globals.trailing_string_space += trailing_string_space;
	}
	else
	{
		debug_alloc_failed(size, 0, false, source_file, source_line, type, subtype, name);
	}

	return new_user_pointer;
}

static void check_debug_memory_globals(char const *source_file, long source_line)
{
	match_vassert(THIS_FILE, 229, debug_memory_globals.header_signature == DEBUG_MEMORY_GLOBALS_SIGNATURE && debug_memory_globals.trailer_signature == DEBUG_MEMORY_GLOBALS_SIGNATURE,
		csprintf("Debug memory manager is uninitialized or corrupted. (%s:%d)", (char *)source_file, source_line));
}

static void debug_alloc_failed(unsigned int size, unsigned int old_size, bool nonheap, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	debug_memory_free_emergancy_reserve();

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
		error(_error_delayed, "### OUT OF MEMORY: %s line %d failed to allocate a nonheap tracking block: type= '%s', subtype= '%s', name= '%s'", source_file, source_line, type, subtype, name);
	}
	else if (old_size == 0)
	{
		error(_error_delayed, "### OUT OF MEMORY: %s line %d failed to allocate %d bytes: type= '%s', subtype= '%s', name= '%s'", source_file, source_line, size, type, subtype, name);
	}
	else
	{
		error(_error_delayed, "### OUT OF MEMORY: %s line %d failed to reallocate %d -> %d bytes: type= '%s', subtype= '%s', name= '%s'", source_file, source_line, old_size, size, type, subtype, name);
	}

	debug_dump_out_of_memory(source_file, source_line);
#ifdef _XBOX
	match_vassert(THIS_FILE, 325, false, "out of memory: heap_dump.txt created");
#endif
}

void debug_free(void *pointer, char const *source_file, long source_line)
{
	s_pointer_header *header = (s_pointer_header *)pointer - 1;
	s_pointer_trailer *trailer = get_trailer_from_header(header);

	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	check_header(header, source_file, source_line);
	check_pointer(pointer, source_file, source_line);
	debug_memory_globals.current_heap_size -= header->size;
	debug_memory_globals.trailing_string_space -= trailer->trailing_string_space;
	dequeue_header(header, source_file, source_line);
	debug_initialize_memory(pointer, k_freed_memory_fill, header->size);
	system_free(offset_pointer(header, -header->offset));
}

static void debug_initialize_memory(void *pointer, long fill, unsigned int size)
{
	csmemset(pointer, fill, size);
}

static void check_header(s_pointer_header *header, char const *source_file, long source_line)
{
	char const *failure = NULL;

	match_vassert(THIS_FILE, 244, debug_memory_globals.header_queue,
		csprintf(temporary, "Attempted an operation with pointer at 0x%x when no pointers have been allocated. (%s:%d)", header + 1, source_file, source_line));
	match_vassert(THIS_FILE, 249, header >= debug_memory_globals.valid_header_range_bottom && header <= debug_memory_globals.valid_header_range_top,
		csprintf(temporary, "Attempted an operation with pointer at 0x%x, outside of the valid pointer range. (%s:%d)", header + 1, source_file, source_line));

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

	match_vassert(THIS_FILE, 267, !failure,
		csprintf(temporary, "Invalid pointer: %s header: 0x%x signature: 0x%x size: 0x%x (accessed by %s:%d)", failure, header, header->signature, header->size, source_file, source_line));
}

static void check_pointer(void *pointer, char const *source_file, long source_line)
{
	s_pointer_header *header = (s_pointer_header *)pointer - 1;
	s_pointer_trailer *trailer = get_trailer_from_header(header);

	match_vassert(THIS_FILE, 283, trailer->signature == POINTER_TRAILER_SIGNATURE,
		csprintf(temporary, "Pointer allocated at %s, %d has overrun the end of its buffer. (Size: %d) (%s:%d)", header->source_file, header->source_line, header->size, source_file, source_line));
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
	match_assert(THIS_FILE, 494, system_get_used_memory_size(header)>=header->offset+sizeof(s_pointer_header)+header->size+sizeof(s_pointer_trailer)+get_trailer_from_header(header)->trailing_string_space);

	return header->size;
}

void *debug_realloc(void *old_user_pointer, unsigned int new_size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	void *new_user_pointer = NULL;

	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	match_assert(THIS_FILE, 514, new_size>=0 && new_size<k_maximum_pointer_size);
	match_assert(THIS_FILE, 515, alignment_bits>=0 && alignment_bits<k_maximum_alignment_bits);

	if (new_size > 0)
	{
		if (old_user_pointer)
		{
			s_pointer_header *old_header = (s_pointer_header *)old_user_pointer - 1;
			s_pointer_trailer *old_trailer = get_trailer_from_header(old_header);

			check_header(old_header, source_file, source_line);
			check_pointer(old_user_pointer, source_file, source_line);

			unsigned int old_size = old_header->size;
			long old_offset = old_header->offset;

			// the block keeps the description of its first allocation
			char string_space[k_maximum_string_space_size];

			write_trailing_strings(old_header, string_space);

			unsigned int old_string_space = old_trailer->trailing_string_space;

			source_file = old_header->source_file;
			source_line = old_header->source_line;
			type = old_header->tracking_type;
			subtype = old_header->tracking_subtype;
			name = old_header->tracking_name;

			void *old_system_pointer = offset_pointer(old_header, -old_header->offset);

			debug_memory_globals.trailing_string_space -= old_string_space;
			dequeue_header(old_header, source_file, source_line);

			unsigned int alignment = 1 << alignment_bits;
			unsigned int trailing_string_space = calculate_trailing_string_space(type, subtype, name);
			unsigned int new_system_size = (alignment - 1) + sizeof(s_pointer_header) + new_size + sizeof(s_pointer_trailer) + trailing_string_space;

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

				match_assert(THIS_FILE, 609, (new_user_address&(alignment-1))==0);
				match_assert(THIS_FILE, 610, new_system_address<=new_user_address-sizeof(s_pointer_header));
				match_assert(THIS_FILE, 611, new_user_address+new_size+sizeof(s_pointer_trailer)+trailing_string_space<=new_system_address+new_system_size);

				new_user_pointer = pointer_from_address(new_user_address);

				if (new_offset != old_offset)
				{
					unsigned int data_address = new_system_address + old_offset + sizeof(s_pointer_header);
					unsigned int data_size = MIN(new_size, old_size);

					match_assert(THIS_FILE, 623, new_system_address<=data_address-sizeof(s_pointer_header));
					match_assert(THIS_FILE, 624, data_address+data_size<=new_system_address+new_system_size);

					csmemmove(new_user_pointer, pointer_from_address(data_address), data_size);
				}

				if (new_size > old_size)
				{
					debug_initialize_memory(offset_pointer(new_user_pointer, old_size), k_allocated_memory_fill, new_size - old_size);
				}

				build_header_and_trailer(new_user_pointer, new_size, new_offset, source_file, source_line, type, subtype, name, NULL, false, trailing_string_space);
				debug_memory_globals.current_heap_size += new_size - old_size;

				if (debug_memory_globals.largest_heap_size < debug_memory_globals.current_heap_size)
				{
					debug_memory_globals.largest_heap_size = debug_memory_globals.current_heap_size;
				}

				debug_memory_globals.trailing_string_space += trailing_string_space;
			}
			else
			{
				// the old block is still there: put it back the way it was
				if (old_user_pointer != offset_pointer(old_system_pointer, old_offset + sizeof(s_pointer_header)))
				{
					csmemmove(old_user_pointer, offset_pointer(old_system_pointer, old_offset + sizeof(s_pointer_header)), old_size);
					old_offset = pointer_difference(old_system_pointer, old_user_pointer) - sizeof(s_pointer_header);
				}

				build_header_and_trailer(old_user_pointer, old_size, old_offset, source_file, source_line, type, subtype, name, NULL, false, trailing_string_space);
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
	match_assert(THIS_FILE, 696, size>=0 && size<k_maximum_pointer_size);

	unsigned int trailing_string_space = calculate_trailing_string_space(type, subtype, name);
	s_pointer_header *header = (s_pointer_header *)system_malloc(sizeof(s_pointer_header) + sizeof(s_pointer_trailer) + trailing_string_space);

	if (header)
	{
		bool free_on_exit = memory_type == _debug_memory_type_free_on_exit;

		if (nonheap_resource == NULL)
		{
			nonheap_resource = (void const *)NONE;
		}

		build_header_and_trailer(header + 1, size, 0, source_file, source_line, type, subtype, name, nonheap_resource, free_on_exit, trailing_string_space);
		debug_memory_globals.current_nonheap_size += size;

		if (debug_memory_globals.largest_nonheap_size < debug_memory_globals.current_nonheap_size)
		{
			debug_memory_globals.largest_nonheap_size = debug_memory_globals.current_nonheap_size;
		}

		debug_memory_globals.trailing_string_space += trailing_string_space;
	}
	else
	{
		debug_alloc_failed(0, 0, true, source_file, source_line, type, subtype, name);
	}
}

void debug_track_nonheap_free(void const *nonheap_resource, char const *source_file, long source_line)
{
	match_assert(THIS_FILE, 739, nonheap_resource);

	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);

	s_pointer_header *header = find_header_for_nonheap_resource(nonheap_resource);

	if (header)
	{
		s_pointer_trailer *trailer = get_trailer_from_header(header);

		check_header(header, source_file, source_line);
		check_pointer(header + 1, source_file, source_line);
		match_assert(THIS_FILE, 752, debug_memory_globals.current_nonheap_size >= header->size);
		debug_memory_globals.current_nonheap_size -= header->size;
		debug_memory_globals.trailing_string_space -= trailer->trailing_string_space;
		dequeue_header(header, source_file, source_line);
	}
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
		match_warn(THIS_FILE, 797, nonheap_resource != NULL);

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

static void build_header_and_trailer(void *pointer, unsigned int size, long offset, char const *source_file, long source_line, char const *type, char const *subtype, char const *name, void const *nonheap_resource, bool free_on_exit, unsigned int trailing_string_space)
{
	s_pointer_header *header = (s_pointer_header *)pointer - 1;

	header->signature = POINTER_HEADER_SIGNATURE;
	header->size = size;
	header->offset = offset;
	header->identifier = debug_memory_globals.identifier++;
	header->source_file = source_file;
	header->source_line = source_line;
	header->tracking_type = type;
	header->tracking_subtype = subtype;
	header->tracking_name = name;
	header->nonheap_resource = nonheap_resource;
	header->free_on_exit = free_on_exit;

	s_pointer_trailer *trailer = get_trailer_from_header(header);

	trailer->signature = POINTER_TRAILER_SIGNATURE;
	trailer->trailing_string_space = trailing_string_space;
	write_trailing_strings(header, (char *)(get_trailer_from_header(header) + 1));
	queue_header(header);
}

static unsigned int calculate_trailing_string_space(char const *type, char const *subtype, char const *name)
{
	unsigned int string_space = 0;

	if (type)
	{
		string_space += strlen(type) + 1;
	}

	if (subtype)
	{
		string_space += strlen(subtype) + 1;
	}

	if (name)
	{
		string_space += strlen(name) + 1;
	}

	match_assert(THIS_FILE, 880, string_space<=k_maximum_string_space_size);

	return string_space;
}

/* Afterwards the header points to the copies. */
static void write_trailing_strings(s_pointer_header *header, char *destination)
{
	s_pointer_trailer *trailer = get_trailer_from_header(header);
	unsigned int offset = 0;

	match_assert(THIS_FILE, 892, trailer->trailing_string_space == calculate_trailing_string_space(header->tracking_type, header->tracking_subtype, header->tracking_name));

	if (header->tracking_type)
	{
		unsigned int size = strlen(header->tracking_type) + 1;

		match_assert(THIS_FILE, 899, size + offset <= trailer->trailing_string_space);
		strcpy(destination + offset, header->tracking_type);
		header->tracking_type = destination + offset;
		offset += size;
	}

	if (header->tracking_subtype)
	{
		unsigned int size = strlen(header->tracking_subtype) + 1;

		match_assert(THIS_FILE, 910, size + offset <= trailer->trailing_string_space);
		strcpy(destination + offset, header->tracking_subtype);
		header->tracking_subtype = destination + offset;
		offset += size;
	}

	if (header->tracking_name)
	{
		unsigned int size = strlen(header->tracking_name) + 1;

		match_assert(THIS_FILE, 921, size + offset <= trailer->trailing_string_space);
		strcpy(destination + offset, header->tracking_name);
		header->tracking_name = destination + offset;
		offset += size;
	}

	match_assert(THIS_FILE, 927, offset == trailer->trailing_string_space);
}

static void queue_header(s_pointer_header *header)
{
	if (header->identifier == debug_memory_globals.debug_allocation_identifier)
	{
		match_vwarn(THIS_FILE, 937, false, "hit debug allocation");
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
		match_vwarn(THIS_FILE, 976, false, "hit debug free");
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

		match_assert(THIS_FILE, 991, previous);
		previous->next = header->next;
		previous->checksum = checksum_header(previous);

		if (previous->next)
		{
			previous->next->previous = previous;
			previous->next->checksum = checksum_header(previous->next);
		}
	}

	header->signature = POINTER_FREED_SIGNATURE;
}

static unsigned long checksum_header(s_pointer_header *header)
{
	unsigned long checksum;

	crc_new(&checksum);
	crc_checksum_buffer(&checksum, header, offsetof(s_pointer_header, checksum));

	return checksum;
}

static s_pointer_header *find_header_for_nonheap_resource(void const *nonheap_resource)
{
	s_pointer_header *result = NULL;

	match_assert(THIS_FILE, 1028, nonheap_resource != NULL);

	for (s_pointer_header *header = debug_memory_globals.header_queue; header; header = header->next)
	{
		if (header->nonheap_resource == nonheap_resource)
		{
			result = header;
			break;
		}
	}

	return result;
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
	bool found = true;
	unsigned long start_time = system_milliseconds();

	while (found)
	{
		found = false;

		for (s_pointer_header *header = debug_memory_globals.header_queue; header && !found; header = header->next)
		{
			if (header->free_on_exit)
			{
				if (header->nonheap_resource)
				{
					debug_track_nonheap_free(header->nonheap_resource, THIS_FILE, 1083);
					found = true;
				}
				else
				{
					match_vassert(THIS_FILE, 1088, false, "untested");
					debug_free(header + 1, THIS_FILE, 1089);
				}
			}
		}
	}

	match_vwarn(THIS_FILE, 1095, system_milliseconds() - start_time < k_maximum_free_for_exit_milliseconds, "this algorithm is foolishly slow");
}

void debug_dump_memory(void)
{
	debug_dump_memory_for_file(NULL);
}

void debug_dump_out_of_memory(char const *source_file, long source_line)
{
	if (!debug_memory_globals.heap_dumped)
	{
		debug_memory_globals.heap_dumped = true;
		error(_error_delayed, "first memory alloc just failed, dumping heap usage (currently %d bytes) to %s...", debug_memory_globals.current_heap_size + debug_memory_globals.current_nonheap_size, HEAP_DUMP_FILENAME);
		debug_dump_memory_erase_file();
		debug_dump_memory_by_file();
		debug_dump_memory_for_file(NULL);
	}
}

void debug_dump_memory_for_file(char const *source_file_substring)
{
	FILE *dump_file = NULL;
	s_pointer_header *header = debug_memory_globals.header_queue;
	long total = 0;

	debug_check_memory(THIS_FILE, 1138);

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
				dump_file = fopen(HEAP_DUMP_FILENAME, "a+b");

				if (!dump_file)
				{
					break;
				}

				fprintf(dump_file, "%-55s %5s %8s       %-35s %40s  %10s\r\n", "file", "line", "size", "type/subtype", "name", "id");
			}

			if (!header->tracking_type)
			{
				strcpy(typebuf, "");
			}
			else if (!header->tracking_subtype)
			{
				csstrnzcpy(typebuf, header->tracking_type, sizeof(typebuf));
			}
			else
			{
				_snprintf(typebuf, sizeof(typebuf), "%s/%s", header->tracking_type, header->tracking_subtype);
			}

			fprintf(dump_file, "%-55s %5d %8d bytes %-35s %40s %c%10d\r\n", header->source_file, header->source_line, header->size, typebuf, !header->tracking_name ? "" : header->tracking_name, !header->nonheap_resource ? 'h' : 'n', header->identifier);

			if (source_file_substring)
			{
				char buffer[2048];

				_snprintf(buffer, sizeof(buffer), "%s(%d): %d bytes %s %s %c%d\r\n", header->source_file, header->source_line, header->size, typebuf, !header->tracking_name ? "" : header->tracking_name, !header->nonheap_resource ? 'h' : 'n', header->identifier);
				OutputDebugStringA(buffer);
			}

			total += header->size;
		}

		header = header->previous;
	}

	if (dump_file)
	{
		char buffer[2048];

		_snprintf(buffer, sizeof(buffer), "\r\nTotal Allocated: %d bytes\r\n\r\n", total);
		fputs(buffer, dump_file);
		fclose(dump_file);
		OutputDebugStringA(buffer);
	}
}

static void debug_dump_memory_erase_file(void)
{
	FILE *dump_file = fopen(HEAP_DUMP_FILENAME, "w");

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

	debug_check_memory(THIS_FILE, 1238);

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
			match_assert(THIS_FILE, 1254, file_count<k_maximum_files_with_pointers);
			csmemset(&files[file_count++], 0, sizeof(files[0]));
			files[file_index].name = header->source_file;
			files[file_index].minimum_size = LONG_MAX;
			files[file_index].maximum_size = 0;
		}

		match_assert(THIS_FILE, 1262, file_index<file_count);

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

	match_assert(THIS_FILE, 1300, heap_size==debug_memory_globals.current_heap_size);
	match_assert(THIS_FILE, 1301, nonheap_size==debug_memory_globals.current_nonheap_size);

	if (file_count)
	{
		FILE *dump_file = fopen(HEAP_DUMP_FILENAME, "a+b");
		s_system_memory_information memory;
		short file_index;

		if (dump_file)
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

void system_debug_memory(char const *place)
{
	static __int64 initial_time = NONE;
	static FILE *stream = NULL;
	static s_system_memory_information start_memory;
	bool write_to_file = false;

	if (initial_time == NONE)
	{
		initial_time = profile_get_time();
		BEGIN_TRACKING_NONHEAP_ALLOCATION(&start_memory);
	}

	if (!stream && write_to_file)
	{
		stream = fopen(MEMORY_USAGE_FILENAME, "w");
	}

	if (stream && write_to_file)
	{
		s_system_memory_information status;
		char buffer[512];

		system_memory_information_get(&status);
		sprintf(buffer, "%7.3fM %8.2fms %s\n", status.free / 1048576.0f, profile_time_to_msec(initial_time, profile_get_time()), place);
		fputs(buffer, stream);
		fflush(stream);
		OutputDebugStringA(buffer);
	}

	END_TRACKING_NONHEAP_ALLOCATION(&start_memory, place, 1429, "system debug memory", place, NULL);
	BEGIN_TRACKING_NONHEAP_ALLOCATION(&start_memory);
}

void debug_xbox_memory_consumer(char const *consumer, char const *source_file, long source_line)
{
	xbox_memory_globals.consumer = consumer;
	xbox_memory_globals.source_file = source_file;
	xbox_memory_globals.source_line = source_line;
}

#ifdef _XBOX
void *XMemAlloc_Internal(unsigned long size, unsigned long allocation_attributes)
{
	XALLOC_ATTRIBUTES attributes = *(XALLOC_ATTRIBUTES *)&allocation_attributes;
	char const *type = xbox_allocator_type(attributes.dwAllocatorId, attributes.dwObjectType);
	void *pointer = XMemAllocDefault(size, allocation_attributes);

	if (pointer)
	{
		debug_track_nonheap_alloc(pointer, size, _debug_memory_type_normal, xbox_memory_globals.source_file, xbox_memory_globals.source_line, type, xbox_memory_globals.consumer, "");
	}

	return pointer;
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
	debug_track_nonheap_free(pointer, xbox_memory_globals.source_file, xbox_memory_globals.source_line);
}

unsigned long XMemSize_Internal(void *pointer, unsigned long allocation_attributes)
{
	unsigned long size = XMemSizeDefault(pointer, allocation_attributes);

	return size;
}
#endif
#endif
