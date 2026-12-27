#ifndef __DEBUG_MEMORY_H__
#define __DEBUG_MEMORY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries_system_memory.h"

/* ---------- macros */

/* THIS_FILE is the one of the file that uses it. */
#ifdef _XBOX
#define DEBUG_XBOX_MEMORY_CONSUMER(name, line) \
	do \
	{ \
		debug_xbox_memory_consumer(name, THIS_FILE, line); \
	} while (0)
#else
#define DEBUG_XBOX_MEMORY_CONSUMER(name, line) ((void)0)
#endif

#define match_malloc(file, line, size) debug_malloc(size, false, file, line, NULL, NULL, NULL)
#define match_realloc(file, line, pointer, size) debug_realloc(pointer, size, false, file, line, NULL, NULL, NULL)
#define match_free(file, line, pointer) debug_free(pointer, file, line)

// The heap functions of the C library, for headers that are not ours. Their declarations have to come before.
#ifdef _INC_MALLOC
#define malloc(size) match_malloc(__FILE__, __LINE__, size)
#define free(pointer) match_free(__FILE__, __LINE__, pointer)
#endif

// Release versions don't track memory: every block comes straight from the system.
#ifndef DEBUG
#define debug_malloc(size, alignment_bits, file, line, type, subtype, name) system_malloc(size)
#define debug_realloc(pointer, size, alignment_bits, file, line, type, subtype, name) system_realloc(pointer, size)
#define debug_free(pointer, file, line) system_free(pointer)
#define debug_get_used_memory_size(pointer, file, line) system_get_used_memory_size(pointer)
#define debug_track_nonheap_alloc(resource, size, memory_type, file, line, type, subtype, name) ((void)0)
#define debug_track_nonheap_free(resource, file, line) ((void)0)
#define debug_begin_tracking_nonheap_allocation(initial_memory) ((void)0)
#define debug_end_tracking_nonheap_allocation(initial_memory, resource, file, line, type, subtype, name) ((void)0)
#define debug_check_memory(file, line) ((void)0)
#define debug_memory_manager_initialize() ((void)0)
#define debug_memory_manager_dispose() ((void)0)
#define debug_memory_free_for_exit() ((void)0)
#define debug_dump_out_of_memory(file, line) ((void)0)
#define debug_dump_memory_for_file(file) ((void)0)
#define debug_memory_get_tracked_sizes(current_heap_size, current_nonheap_size) ((void)0)
#define debug_dump_memory() ((void)0)
#define debug_dump_memory_by_file() ((void)0)
#define check_memory_status(status, string) ((void)0)
#define XMemAlloc_Internal(size, allocation_attributes) XMemAllocDefault(size, allocation_attributes)
#define XMemFree_Internal(pointer, allocation_attributes) XMemFreeDefault(pointer, allocation_attributes)
#define XMemSize_Internal(pointer, allocation_attributes) XMemSizeDefault(pointer, allocation_attributes)
#define debug_xbox_memory_consumer(consumer, file, line) ((void)0)
#define system_debug_memory(place) ((void)0)
#define xbox_memory_consumer_end() ((void)0)
#endif

/* ---------- constants */

/* The second one is never freed by its owner: the block is dropped at exit. */
enum debug_memory_type
{
	_debug_memory_type_normal = 0,
	_debug_memory_type_free_on_exit
};

/* ---------- forward declarations */

struct s_system_memory_information;

/* ---------- types */

struct memory_status
{
	unsigned long minimum_free;
	unsigned long maximum_free;
};

/* ---------- prototypes */

#ifdef DEBUG
void debug_memory_manager_initialize(void);
void debug_memory_manager_dispose(void);
bool debug_pointer_valid(void *pointer);
unsigned int debug_get_used_memory_size(void *pointer, char const *source_file, long source_line);
void *debug_realloc(void *old_user_pointer, unsigned int new_size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
void debug_track_nonheap_alloc(void const *nonheap_resource, unsigned int size, debug_memory_type memory_type, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
void debug_track_nonheap_free(void const *nonheap_resource, char const *source_file, long source_line);
void debug_begin_tracking_nonheap_allocation(s_system_memory_information *initial_memory);
void debug_end_tracking_nonheap_allocation(s_system_memory_information const *initial_memory, void const *nonheap_resource, char const *source_file, long source_line, char const *tracking_type, char const *tracking_subtype, char const *tracking_name);
void debug_check_memory(char const *source_file, long source_line);
void debug_memory_free_for_exit(void);
void debug_dump_memory(void);
void debug_dump_out_of_memory(char const *source_file, long source_line);
void debug_dump_memory_for_file(char const *source_file_substring);
void debug_dump_memory_by_file(void);
void debug_memory_get_tracked_sizes(long *current_heap_size, long *current_nonheap_size);
void check_memory_status(memory_status *status, char const *string);
void system_debug_memory(char const *place);
void debug_xbox_memory_consumer(char const *consumer, char const *source_file, long source_line);
void *XMemAlloc_Internal(unsigned long size, unsigned long allocation_attributes);
void XMemFree_Internal(void *pointer, unsigned long allocation_attributes);
unsigned long XMemSize_Internal(void *pointer, unsigned long allocation_attributes);
void *debug_malloc(unsigned int size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
void debug_free(void *pointer, char const *source_file, long source_line);
void xbox_memory_consumer_end(void);

// Only the Xbox tells how much its libraries take.
#ifndef _XBOX
#define xbox_memory_consumer_end() ((void)0)
#endif
#endif

#endif // __DEBUG_MEMORY_H__
