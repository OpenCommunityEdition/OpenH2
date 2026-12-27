#define CSERIES_ASSERT_ACTION_LOOP
#include "cseries/debug_memory.h"
#include "cseries/cseries_system_memory.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_errors.h"
#include "cseries/allocation.h"
#include "memory/crc.h"
#include "memory/constant_pool.h"
#include "memory/hashtable.h"
#include "tag_files/files.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\debug_memory.cpp"
#define HEAP_DUMP_FILENAME "heap_dump.txt"
#define strcmp strcmp_debug
#define strlen strlen_debug
#define offset_pointer(pointer, offset) ((byte *)(pointer) + (offset))
#define match_warn(file, line, expression) match_display_assert(file, line, expression, #expression, false)

struct CRITICAL_SECTION
{
	void *DebugInfo;
	long LockCount;
	long RecursionCount;
	void *OwningThread;
	void *LockSemaphore;
	size_t SpinCount;
};

struct FILE;

extern "C"
{
	int atexit(void (*function)());
	char const *strstr(char const *, char const *);
	__declspec(dllimport) int fopen_s(FILE **, char const *, char const *);
	__declspec(dllimport) int fclose(FILE *);
	__declspec(dllimport) void __stdcall InitializeCriticalSection(CRITICAL_SECTION *);
	__declspec(dllimport) void __stdcall EnterCriticalSection(CRITICAL_SECTION *);
	__declspec(dllimport) void __stdcall LeaveCriticalSection(CRITICAL_SECTION *);
}

bool is_string_literal(char const *string);
unsigned long string_hash_table_hash_function(void const *key);

// The two directory buffers and the method names are inferred from the path helpers.
class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

enum
{
	DEBUG_MEMORY_GLOBALS_SIGNATURE = 'SAFT',
	POINTER_HEADER_SIGNATURE = '--->',
	POINTER_TRAILER_SIGNATURE = '<---',
	POINTER_FREED_SIGNATURE = '<BAD',
	k_maximum_nonheap_resources = 0x3000,
	k_nonheap_table_bucket_count = 2 * k_maximum_nonheap_resources,
	k_maximum_constant_string_count = 0x4000,
	k_maximum_constant_string_size = 0x20000,
	k_maximum_pointer_size = 0x60000000,
	k_maximum_alignment_bits = 12,
	k_allocated_memory_fill = 0xCD,
	k_freed_memory_fill = 0xDD
};

struct s_pointer_header
{
	unsigned long signature;
	long identifier;
	s_pointer_header *next;
	s_pointer_header *previous;
	size_t size;
	size_t offset;
	char const *source_file;
	long source_line;
	char const *type;
	char const *subtype;
	char const *name;
	void const *nonheap_resource;
	unsigned long free_on_exit : 1;
	unsigned long checksum;
};
static_assert(sizeof(s_pointer_header) == 0x60, "allocation header size");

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
	s_pointer_header *released_headers;
	s_pointer_header *valid_header_range_bottom;
	s_pointer_header *valid_header_range_top;
	long identifier;
	bool heap_dumped;
	bool initialized_for_exit;
	bool freed_for_exit;
	bool disposed;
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
	long minimum_size;
	long maximum_size;
};

s_debug_memory_globals debug_memory_globals =
{
	DEBUG_MEMORY_GLOBALS_SIGNATURE,
	0, 0, 0, 0,
	NULL, NULL, NULL, NULL,
	0,
	false, false, false, false,
	NONE, NONE,
	DEBUG_MEMORY_GLOBALS_SIGNATURE
};

static s_constant_pool *g_debug_memory_constant_strings;
static CRITICAL_SECTION g_debug_memory_critical_section;
static c_hash_table<s_pointer_header *, void> g_nonheap_table;

class c_debug_memory_internals_allocation : public c_allocation_base
{
public:
	virtual void *allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void deallocate(void *pointer, char const *file, long line);
};

c_debug_memory_internals_allocation g_debug_memory_allocation;

void *c_debug_memory_internals_allocation::allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	void *pointer = system_malloc(size, file, line);
	if (pointer)
	{
		debug_track_nonheap_alloc(pointer, size, _debug_memory_type_free_on_exit, file, line, type, subtype, name);
	}
	return pointer;
}

void c_debug_memory_internals_allocation::deallocate(void *pointer, char const *file, long line)
{
	system_free(pointer);
}

void debug_memory_initialize_critical_section(void)
{
	static bool initialized = false;

	if (!initialized)
	{
		InitializeCriticalSection(&g_debug_memory_critical_section);
		initialized = true;
	}
}

unsigned long nonheap_hash_function(void const *key)
{
	return (unsigned long)(size_t)key;
}

bool nonheap_compare_function(void const *key1, void const *key2)
{
	bool equal = key1 == key2;

	return equal;
}

void debug_memory_manager_initialize(void)
{
	g_nonheap_table.create("nonheap table", k_nonheap_table_bucket_count, k_maximum_nonheap_resources, nonheap_hash_function, nonheap_compare_function, THIS_FILE, 302, &g_debug_memory_allocation);
	g_debug_memory_constant_strings = constant_pool_new("debug memory strings", k_maximum_constant_string_count, k_maximum_constant_string_size, constant_pool_string_size_function, string_hash_table_hash_function, NULL, string_hash_table_compare_function, NULL, &g_debug_memory_allocation);
	match_vassert(THIS_FILE, 315, g_debug_memory_constant_strings, "failed to create debug memory constant string pool");
}

static void check_debug_memory_globals(char const *source_file, long source_line)
{
	match_vassert(THIS_FILE, 359, debug_memory_globals.header_signature == DEBUG_MEMORY_GLOBALS_SIGNATURE && debug_memory_globals.trailer_signature == DEBUG_MEMORY_GLOBALS_SIGNATURE,
		csnzprintf(temporary, sizeof(temporary), "Debug memory manager is uninitialized or corrupted. (%s:%d)", source_file, source_line));
}

void debug_memory_manager_dispose(void)
{
	check_debug_memory_globals(THIS_FILE, 323);
	for (s_pointer_header *header = debug_memory_globals.released_headers; header;)
	{
		s_pointer_header *next = header->next;
		system_free(header);
		header = next;
	}
	if (g_debug_memory_constant_strings)
	{
		constant_pool_dispose(g_debug_memory_constant_strings);
		g_debug_memory_constant_strings = NULL;
	}
	g_nonheap_table.dispose(THIS_FILE, 344);
	debug_memory_globals.disposed = true;
}

static unsigned long checksum_header(s_pointer_header *header)
{
	unsigned long checksum;

	crc_new(&checksum);
	crc_checksum_buffer(&checksum, header, sizeof(s_pointer_header) - sizeof(header->checksum));

	return checksum;
}

static void check_header(s_pointer_header *header, char const *source_file, long source_line)
{
	char const *failure = NULL;

	match_vassert(THIS_FILE, 375, debug_memory_globals.header_queue,
		csnzprintf(temporary, sizeof(temporary), "Attempted an operation with pointer at 0x%p when no pointers have been allocated. (%s:%d)", header + 1, source_file, source_line));
	match_vassert(THIS_FILE, 380, header >= debug_memory_globals.valid_header_range_bottom && header <= debug_memory_globals.valid_header_range_top,
		csnzprintf(temporary, sizeof(temporary), "Attempted an operation with pointer at 0x%p, outside of the valid pointer range. (%s:%d)", header + 1, source_file, source_line));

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

	match_vassert(THIS_FILE, 398, !failure,
		csnzprintf(temporary, sizeof(temporary), "Invalid pointer: %s header: 0x%p signature: 0x%x size: 0x%x (accessed by %s:%d)", failure, header, header->signature, (unsigned long)header->size, source_file, source_line));
}

static void _assert_return(void *pointer, char const *source_file, long source_line)
{
	s_pointer_header *header = (s_pointer_header *)pointer - 1;
	s_pointer_trailer *trailer = (s_pointer_trailer *)offset_pointer(pointer, header->nonheap_resource ? 0 : header->size);
	match_vassert(THIS_FILE, 417, trailer->signature == POINTER_TRAILER_SIGNATURE,
		csnzprintf(temporary, sizeof(temporary), "Pointer allocated at %s, %d has overrun the end of its buffer. (Size: %d) (%s:%d)", header->source_file, header->source_line, header->size, source_file, source_line));
}

char const *build_constant_string(char const *string)
{
	char const *result = NULL;

	if (is_string_literal(string))
	{
		result = string;
	}
	else if (g_debug_memory_constant_strings && string)
	{
		static bool warned = false;

		result = (char const *)constant_pool_add(g_debug_memory_constant_strings, string);

		if (result)
		{
			match_assert(THIS_FILE, 480, strcmp(string, result)==0);
		}
		else if (!warned)
		{
			match_vwarn(THIS_FILE, 488, false, "debug constant string pool is out of memory! (increase k_maximum_constant_string_size)");
			warned = true;
		}
	}

	if (string && !result)
	{
		result = "<???>";
	}
	return result;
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

static void *get_system_pointer_from_header_const(s_pointer_header const *header)
{
	return (byte *)header - header->offset;
}

size_t debug_get_used_memory_size(void *pointer, char const *source_file, long source_line)
{
	s_pointer_header *header = (s_pointer_header *)pointer - 1;

	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	check_header(header, source_file, source_line);
	_assert_return(pointer, source_file, source_line);
	match_assert(THIS_FILE, 838, system_get_used_memory_size(get_system_pointer_from_header_const(header))>=header->offset+sizeof(s_pointer_header)+header->size+sizeof(s_pointer_trailer));

	return header->size;
}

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
	match_assert(THIS_FILE, 1210, minidump_stream);
}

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
		match_warn(THIS_FILE, 1264, nonheap_resource != NULL);

		if (nonheap_resource)
		{
			debug_track_nonheap_alloc(nonheap_resource, physical_delta, _debug_memory_type_free_on_exit, source_file, source_line, tracking_type, tracking_subtype, tracking_name);
		}
	}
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

static void queue_header(s_pointer_header *header)
{
	debug_memory_initialize_for_exit();

	if (header->identifier == debug_memory_globals.debug_allocation_identifier)
	{
		match_vwarn(THIS_FILE, 1357, false, "hit debug allocation");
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

void build_header_and_trailer(void *pointer, size_t size, long offset, char const *source_file, long source_line, char const *type, char const *subtype, char const *name, void const *nonheap_resource, bool free_on_exit)
{
	s_pointer_header *header = (s_pointer_header *)pointer - 1;

	csmemset(header, 0, sizeof(*header));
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

static void dequeue_header(s_pointer_header *header, char const *source_file, long source_line)
{
	if (header->identifier == debug_memory_globals.debug_free_identifier && is_debugger_present())
	{
		match_vwarn(THIS_FILE, 1397, false, "hit debug free");
	}

	match_vassert(THIS_FILE, 1406, !debug_memory_globals.disposed, "memory is being freed after the manager was disposed");

	if (header->nonheap_resource && !header->free_on_exit)
	{
		bool success = g_nonheap_table.remove(header->nonheap_resource);

		match_assert(THIS_FILE, 1442, success);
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

		match_assert(THIS_FILE, 1460, previous);
		previous->next = header->next;
		previous->checksum = checksum_header(previous);

		if (previous->next)
		{
			previous->next->previous = previous;
			previous->next->checksum = checksum_header(previous->next);
		}
	}

	header->signature = POINTER_FREED_SIGNATURE;
	header->checksum = checksum_header(header);
}

__declspec(noinline) void debug_free(void *pointer, char const *source_file, long source_line)
{
	if (pointer)
	{
		debug_memory_initialize_critical_section();
		EnterCriticalSection(&g_debug_memory_critical_section);

		s_pointer_header *header = (s_pointer_header *)pointer - 1;

		source_file = strip_source_directory(source_file);
		check_debug_memory_globals(source_file, source_line);
		check_header(header, source_file, source_line);
		_assert_return(pointer, source_file, source_line);
		debug_memory_globals.current_heap_size -= header->size;
		dequeue_header(header, source_file, source_line);
		csmemset(pointer, k_freed_memory_fill, header->size);
		system_free(offset_pointer(header, -header->offset));
		LeaveCriticalSection(&g_debug_memory_critical_section);
	}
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

void debug_dump_memory_erase_file(void)
{
	FILE *dump_file;
	c_report_directory directory;

	if (fopen_s(&dump_file, directory.get_path(HEAP_DUMP_FILENAME), "w") == 0)
	{
		fclose(dump_file);
	}
}

void debug_dump_memory(void)
{
	debug_dump_memory_erase_file();
	debug_dump_memory_by_file();
	debug_dump_memory_for_file(NULL);
}

int compare_files_by_total_size(void const *elem0, void const *elem1)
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

long upload_heap_dump_start(long maximum_file_count, s_file_reference *out_file_list)
{
	long file_count = 0;

	match_assert(THIS_FILE, 2104, out_file_list);
	match_assert(THIS_FILE, 2105, maximum_file_count > 0);

	if (debug_memory_globals.heap_dumped)
	{
		c_report_directory directory;
		file_reference_create_from_path(&out_file_list[file_count], directory.get_path(HEAP_DUMP_FILENAME), false);
		file_count++;
	}

	return file_count;
}

void debug_dump_out_of_memory(char const *source_file, long source_line)
{
	c_report_directory directory;
	error(_error_log, "dumping heap usage (currently %d bytes) to %s...", debug_memory_globals.current_heap_size + debug_memory_globals.current_nonheap_size, directory.get_path(HEAP_DUMP_FILENAME));
	debug_dump_memory_erase_file();
	debug_dump_memory_by_file();
	debug_dump_memory_for_file(NULL);
}

// The getter names and the second queue name are inferred from the disposal loop.
s_pointer_header *get_released_headers()
{
	return debug_memory_globals.released_headers;
}

s_pointer_header *get_allocated_headers()
{
	return debug_memory_globals.header_queue;
}

char const *get_debug_memory_string(char const *string)
{
	char const *result = NULL;
	if (g_debug_memory_constant_strings)
	{
		result = string;
	}
	else if (is_string_literal(string))
	{
		result = string;
	}
	return result;
}

template bool c_hash_table<s_pointer_header *, void>::created();
template bool c_hash_table<s_pointer_header *, void>::remove(void const *key);
template void const *c_hash_table<s_pointer_header *, void>::find(void const *key, s_pointer_header **data);

void check_nonheap_header(s_pointer_header *header)
{
	if (header->nonheap_resource)
	{
		if (g_nonheap_table.created() && header->nonheap_resource != (void *)NONE)
		{
			s_pointer_header *found_header = NULL;
			void const *found_nonheap_resource = g_nonheap_table.find(header->nonheap_resource, &found_header);
			if (found_nonheap_resource)
			{
				match_assert(THIS_FILE, 440, found_header==header);
				match_assert(THIS_FILE, 441, found_nonheap_resource==header->nonheap_resource);
			}
			else
			{
				match_vassert(THIS_FILE, 449, header->free_on_exit, "nonheap resources not in the hash table must be implicitly-free-on-exit");
			}
		}
		else
		{
			match_vassert(THIS_FILE, 455, header->free_on_exit, "nonheap resources not in the hash table must be implicitly-free-on-exit");
		}
	}
}

void debug_alloc_failed(size_t size, size_t old_size, bool nonheap, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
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
		error(_error_log, "### OUT OF MEMORY: %s line %d failed to allocate %d bytes: type= '%s', subtype= '%s', name= '%s'", source_file, source_line, (long)size, type, subtype, name);
	}
	else
	{
		error(_error_log, "### OUT OF MEMORY: %s line %d failed to reallocate %d -> %d bytes: type= '%s', subtype= '%s', name= '%s'", source_file, source_line, (long)old_size, (long)size, type, subtype, name);
	}

	if (!debug_memory_globals.heap_dumped)
	{
		debug_memory_globals.heap_dumped = true;
		debug_dump_out_of_memory(source_file, source_line);
	}
}

extern "C"
{
	__declspec(dllimport) int QueryPerformanceCounter(__int64 *);
	__declspec(dllimport) int QueryPerformanceFrequency(__int64 *);
	__declspec(dllimport) int fputs(char const *, FILE *);
	__declspec(dllimport) int fflush(FILE *);
	__declspec(dllimport) void OutputDebugStringA(char const *);
}

void system_debug_memory_internal(char const *place, char const *source_file, long source_line)
{
	static __int64 initial_time = NONE;
	static FILE *stream = NULL;
	static s_system_memory_information start_memory;
	bool write_to_file = true;

	if (initial_time == NONE)
	{
		QueryPerformanceCounter(&initial_time);
		debug_begin_tracking_nonheap_allocation(&start_memory);
	}

	if (!stream && write_to_file)
	{
		c_report_directory directory;
		fopen_s(&stream, directory.get_path("memusage.txt"), "w");
	}

	if (stream && write_to_file)
	{
		char buffer[512];
		s_system_memory_information status;

		system_memory_information_get(&status);
		__int64 time;
		__int64 frequency;
		QueryPerformanceCounter(&time);
		QueryPerformanceFrequency(&frequency);
		float elapsed = (float)((time - initial_time) * 1000 / (double)frequency);
		csnzprintf(buffer, sizeof(buffer), "%7.3fM %8.2fms %s\n", status.free / 1048576.0f, elapsed, place);
		fputs(buffer, stream);
		fflush(stream);
		OutputDebugStringA(buffer);
	}

	debug_end_tracking_nonheap_allocation(&start_memory, place, source_file, source_line, "system debug memory", place, NULL);
	debug_begin_tracking_nonheap_allocation(&start_memory);
}

struct s_xbox_memory_globals
{
	char const *consumer;
	char const *source_file;
	long source_line;
};

s_xbox_memory_globals xbox_memory_globals = { "", "", 0 };

void debug_xbox_memory_consumer(char const *consumer, char const *source_file, long source_line)
{
	xbox_memory_globals.consumer = consumer;
	xbox_memory_globals.source_file = source_file;
	xbox_memory_globals.source_line = source_line;
}

template bool c_hash_table<s_pointer_header *, void>::add(void const *key, s_pointer_header *const *data);

void *debug_malloc(size_t size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	void *new_user_pointer = NULL;

	debug_memory_initialize_critical_section();
	EnterCriticalSection(&g_debug_memory_critical_section);

	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	match_assert(THIS_FILE, 668, size>0 && size<k_maximum_pointer_size);
	match_assert(THIS_FILE, 669, alignment_bits>=0 && alignment_bits<=k_maximum_alignment_bits);

	type = build_constant_string(type);
	subtype = build_constant_string(subtype);
	name = build_constant_string(name);

	size_t alignment = (size_t)1 << alignment_bits;
	size_t system_size = (alignment - 1) + size + sizeof(s_pointer_header) + sizeof(s_pointer_trailer);
	void *new_system_pointer = system_malloc(system_size, source_file, source_line);

	if (new_system_pointer)
	{
		size_t system_address = (size_t)new_system_pointer;
		size_t user_address = (system_address + sizeof(s_pointer_header) + (alignment - 1)) & ~(alignment - 1);
		size_t header_address = user_address - sizeof(s_pointer_header);
		size_t offset = header_address - system_address;

		match_assert(THIS_FILE, 688, (user_address&(alignment-1))==0);
		match_assert(THIS_FILE, 689, system_address<=user_address-sizeof(s_pointer_header));
		match_assert(THIS_FILE, 690, user_address+size+sizeof(s_pointer_trailer)<=system_address+system_size);

		debug_memory_globals.current_heap_size += size;

		if (debug_memory_globals.largest_heap_size < debug_memory_globals.current_heap_size)
		{
			debug_memory_globals.largest_heap_size = debug_memory_globals.current_heap_size;
		}

		new_user_pointer = (void *)user_address;
		csmemset(new_user_pointer, k_allocated_memory_fill, size);
		build_header_and_trailer(new_user_pointer, size, offset, source_file, source_line, type, subtype, name, NULL, false);
	}
	else
	{
		debug_alloc_failed(size, 0, false, source_file, source_line, type, subtype, name);
	}

	LeaveCriticalSection(&g_debug_memory_critical_section);

	return new_user_pointer;
}

void debug_track_nonheap_alloc(void const *nonheap_resource, size_t size, debug_memory_type memory_type, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	match_assert(THIS_FILE, 1052, size>=0 && size<k_maximum_pointer_size);

	type = build_constant_string(type);
	subtype = build_constant_string(subtype);
	name = build_constant_string(name);

	s_pointer_header *header = (s_pointer_header *)system_malloc(sizeof(s_pointer_header) + sizeof(s_pointer_trailer), "debug_track_nonheap_alloc", 0);

	if (header)
	{
		bool free_on_exit = memory_type == _debug_memory_type_free_on_exit;
		if (!g_nonheap_table.created())
		{
			free_on_exit = true;
		}

		if (nonheap_resource == NULL)
		{
			nonheap_resource = (void const *)NONE;
		}

		build_header_and_trailer(header + 1, size, 0, source_file, source_line, type, subtype, name, nonheap_resource, free_on_exit);

		if (!free_on_exit)
		{
			s_pointer_header *old_header = NULL;
			void const *old_resource = g_nonheap_table.find(nonheap_resource, &old_header);

			match_vwarn(THIS_FILE, 1087, old_resource == NULL, "unexpectedly found a duplicate nonheap resource");

			if (old_resource == NULL)
			{
				if (!g_nonheap_table.add(nonheap_resource, &header))
				{
					static bool show_warning = true;

					if (show_warning)
					{
						match_vwarn(THIS_FILE, 1097, false, "the debug memory nonheap hash table is full, increase k_maximum_nonheap_resources");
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

static void force_release_header(s_pointer_header *header, char const *source_file, long source_line)
{
	match_assert(THIS_FILE, 1530, header);
	check_header(header, source_file, source_line);
	_assert_return(header + 1, source_file, source_line);
	check_nonheap_header(header);

	if (header->nonheap_resource)
	{
		if (debug_memory_globals.current_nonheap_size >= header->size)
		{
			debug_memory_globals.current_nonheap_size -= header->size;
		}
		else
		{
			debug_memory_globals.current_nonheap_size = 0;
			error(_error_log, "system:debug_memory: nonheap size underflow in force_release_header, someone probably tracked a nonheap resource address twice");
		}
	}
	else
	{
		if (debug_memory_globals.current_heap_size >= header->size)
		{
			debug_memory_globals.current_heap_size -= header->size;
		}
		else
		{
			debug_memory_globals.current_heap_size = 0;
			error(_error_log, "system:debug_memory: heap size underflow in force_release_header, something is badly wrong");
		}
	}

	dequeue_header(header, source_file, source_line);
	system_free(header);
}

void debug_memory_free_for_exit(void)
{
	s_pointer_header *header = debug_memory_globals.header_queue;

	while (header)
	{
		s_pointer_header *next = header->next;
		if (header->free_on_exit)
		{
			match_assert(THIS_FILE, 1602, header->nonheap_resource!=NULL);
			force_release_header(header, THIS_FILE, 1603);
		}
		header = next;
	}

	debug_memory_globals.freed_for_exit = true;
}

void const *const k_unspecified_nonheap_resource = (void const *)NONE;

static s_pointer_header *find_nonheap_header(void const *nonheap_resource)
{
	match_assert(THIS_FILE, 1494, nonheap_resource!=NULL);
	match_assert(THIS_FILE, 1495, nonheap_resource!=k_unspecified_nonheap_resource);

	s_pointer_header *header = debug_memory_globals.header_queue;
	while (header)
	{
		if (header->nonheap_resource == nonheap_resource)
		{
			break;
		}
		header = header->next;
	}
	return header;
}

void debug_track_nonheap_free(void const *nonheap_resource, char const *source_file, long source_line)
{
	source_file = strip_source_directory(source_file);
	s_pointer_header *header = NULL;

	match_assert(THIS_FILE, 1129, nonheap_resource!=NULL);
	match_assert(THIS_FILE, 1130, nonheap_resource!=k_unspecified_nonheap_resource);
	check_debug_memory_globals(source_file, source_line);

	if (g_nonheap_table.created())
	{
		void const *old_nonheap_resource = g_nonheap_table.find(nonheap_resource, &header);
		if (old_nonheap_resource)
		{
			match_assert(THIS_FILE, 1141, header != NULL);
			match_assert(THIS_FILE, 1142, header->nonheap_resource==nonheap_resource);
		}
	}
	if (header)
	{
		force_release_header(header, source_file, source_line);
	}
	else
	{
		s_pointer_header *found_header = find_nonheap_header(nonheap_resource);
		if (found_header)
		{
			match_vassert(THIS_FILE, 1169, found_header->free_on_exit, "nonheap resource must be implicitly-free-on-exit");
		}
		else
		{
			error(_error_log, "memory:debug_memory: tracked free of unknown nonheap resource@%p (mismatched free?) at %s(%d)", nonheap_resource, source_file, source_line);
		}
	}
}

void *debug_realloc(void *old_user_pointer, size_t new_size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	void *new_user_pointer = NULL;

	debug_memory_initialize_critical_section();
	EnterCriticalSection(&g_debug_memory_critical_section);

	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	match_assert(THIS_FILE, 872, new_size>=0 && new_size<k_maximum_pointer_size);
	match_assert(THIS_FILE, 873, alignment_bits>=0 && alignment_bits<=k_maximum_alignment_bits);

	type = build_constant_string(type);
	subtype = build_constant_string(subtype);
	name = build_constant_string(name);

	if (new_size > 0)
	{
		if (old_user_pointer)
		{
			size_t old_size;
			long old_offset;
			void *old_system_pointer;
			size_t alignment;
			size_t new_system_size;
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

			alignment = (size_t)1 << alignment_bits;
			new_system_size = (alignment - 1) + new_size + sizeof(s_pointer_header) + sizeof(s_pointer_trailer);

			/* an original bug: the second test is the wrong way round, so the data is not moved down when the smaller block cuts it off */
			if (alignment < old_offset && old_offset + old_size < (alignment - 1) + new_size)
			{
				memmove(offset_pointer(old_system_pointer, sizeof(s_pointer_header) + alignment - 1), old_user_pointer, old_size);
				old_offset = alignment - 1;
			}

			new_system_pointer = system_realloc(old_system_pointer, new_system_size, source_file, source_line);

			if (new_system_pointer)
			{
				size_t new_system_address = (size_t)new_system_pointer;
				size_t new_user_address = (new_system_address + sizeof(s_pointer_header) + (alignment - 1)) & ~(alignment - 1);
				size_t new_header_address = new_user_address - sizeof(s_pointer_header);
				long new_offset = new_header_address - new_system_address;

				match_assert(THIS_FILE, 961, (new_user_address&(alignment-1))==0);
				match_assert(THIS_FILE, 962, new_system_address<=new_user_address-sizeof(s_pointer_header));
				match_assert(THIS_FILE, 963, new_user_address+new_size+sizeof(s_pointer_trailer)<=new_system_address+new_system_size);

				new_user_pointer = (void *)new_user_address;

				if (new_offset != old_offset)
				{
					size_t data_address = new_system_address + old_offset + sizeof(s_pointer_header);
					size_t data_size = MIN(new_size, old_size);

					match_assert(THIS_FILE, 975, new_system_address<=data_address-sizeof(s_pointer_header));
					match_assert(THIS_FILE, 976, data_address+data_size<=new_system_address+new_system_size);

					memmove(new_user_pointer, (void *)data_address, data_size);
				}

				if (new_size > old_size)
				{
					csmemset(offset_pointer(new_user_pointer, old_size), k_allocated_memory_fill, new_size - old_size);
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
					memmove(old_user_pointer, offset_pointer(old_system_pointer, old_offset + sizeof(s_pointer_header)), old_size);
					old_offset = (byte *)old_user_pointer - (byte *)old_system_pointer - sizeof(s_pointer_header);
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

	LeaveCriticalSection(&g_debug_memory_critical_section);

	return new_user_pointer;
}

extern "C"
{
	int fprintf(FILE *, char const *, ...);
	int fprintf_s(FILE *, char const *, ...);
	__declspec(dllimport) void qsort(void *, size_t, size_t, int (*)(void const *, void const *));
}

long const k_maximum_files_with_pointers = 512;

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

	debug_check_memory(THIS_FILE, 1823);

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
			match_assert(THIS_FILE, 1839, file_count<k_maximum_files_with_pointers);
			csmemset(&files[file_count++], 0, sizeof(files[0]));
			files[file_index].name = header->source_file;
			files[file_index].minimum_size = 0x7FFFFFFF;
			files[file_index].maximum_size = 0;
		}

		match_assert(THIS_FILE, 1847, file_index<file_count);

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

	match_assert(THIS_FILE, 1885, heap_size==debug_memory_globals.current_heap_size);
	match_assert(THIS_FILE, 1886, nonheap_size==debug_memory_globals.current_nonheap_size);

	if (file_count)
	{
		short file_index;
		FILE *dump_file;
		s_system_memory_information memory;

		c_report_directory directory;
		if (fopen_s(&dump_file, directory.get_path(HEAP_DUMP_FILENAME), "a+b") == 0)
		{
			qsort(files, file_count, sizeof(files[0]), compare_files_by_total_size);
			fprintf(dump_file, "%-55s %12s %12s %6s %12s %6s %8s %8s %10s\r\n", "file", "bytes", "heap size", "blocks", "nonheap size", "blocks", "min", "max", "avg");

			for (file_index = 0; file_index < file_count; file_index++)
			{
				fprintf(dump_file, "%-55s %12d %12d %6d %12d %6d %8d %8d %10.1f\r\n", files[file_index].name, files[file_index].total_size, files[file_index].heap_size, files[file_index].heap_count, files[file_index].nonheap_size, files[file_index].nonheap_count, files[file_index].minimum_size, files[file_index].maximum_size, (float)files[file_index].total_size / files[file_index].total_count);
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

void debug_dump_memory_for_file(char const *source_file_substring)
{
	FILE *dump_file = NULL;
	s_pointer_header *header = debug_memory_globals.header_queue;
	size_t total = 0;
	size_t total_free_on_exit = 0;

	debug_check_memory(THIS_FILE, 1681);

	if (header)
	{
		match_vassert(THIS_FILE, 1685, g_debug_memory_constant_strings, "trying to dump memory after constant strings have been disposed!");

		// start with the oldest
		while (header && header->next)
		{
			header = header->next;
		}

		while (header)
		{
			if (!source_file_substring || strstr(get_debug_memory_string(header->source_file), source_file_substring))
			{
				char typebuf[256];

				if (!dump_file)
				{
					OutputDebugStringA("\r\n### MEMORY LEAKS DETECTED ###. Check root folder for heap_dump.txt!\r\n");
					c_report_directory directory;
					fopen_s(&dump_file, directory.get_path(HEAP_DUMP_FILENAME), "a+b");

					if (!dump_file)
					{
						break;
					}

					char timestamp[256];
					csmemset(timestamp, 0, sizeof(timestamp));
					system_get_date_and_time(timestamp, sizeof(timestamp), false);
					fprintf_s(dump_file, "TIMESTAMP: %s\r\n", timestamp);
					fprintf_s(dump_file, "%-55s %5s %8s       %-35s %40s  %10s %6s\r\n", "file", "line", "size", "type/subtype", "name", "id", "ATEXIT");
				}

				if (!get_debug_memory_string(header->type))
				{
					csstrnzcpy(typebuf, "", sizeof(typebuf));
				}
				else if (!get_debug_memory_string(header->subtype))
				{
					csstrnzcpy(typebuf, header->type, sizeof(typebuf));
				}
				else
				{
					csnzprintf(typebuf, sizeof(typebuf), "%s/%s", get_debug_memory_string(header->type), get_debug_memory_string(header->subtype));
				}

				fprintf_s(dump_file, "%-55s %5d %8d bytes %-35s %40s %c%10d %6s\r\n", get_debug_memory_string(header->source_file), header->source_line, (long)header->size, typebuf, !get_debug_memory_string(header->name) ? "" : get_debug_memory_string(header->name), !header->nonheap_resource ? 'h' : 'n', header->identifier, header->free_on_exit ? "@EXIT" : "");

				if (source_file_substring)
				{
					char buffer[2048];

					csnzprintf(buffer, sizeof(buffer), "%s(%d): %d bytes %s %s %c%d %s\r\n", get_debug_memory_string(header->source_file), header->source_line, (long)header->size, typebuf, !get_debug_memory_string(header->name) ? "" : get_debug_memory_string(header->name), !header->nonheap_resource ? 'h' : 'n', header->identifier, header->free_on_exit ? "@EXIT" : "");
					OutputDebugStringA(buffer);
				}

				total += header->size;
				if (header->free_on_exit)
				{
					total_free_on_exit += header->size;
				}
			}

			header = header->previous;
		}
	}

	if (dump_file)
	{
		char buffer[2048];

		csnzprintf(buffer, sizeof(buffer), "\r\nTotal Allocated: %zu bytes (Total to free ATEXIT %zu)\r\n\r\n", total, total_free_on_exit);
		fputs(buffer, dump_file);
		fclose(dump_file);
		OutputDebugStringA(buffer);
	}
}
