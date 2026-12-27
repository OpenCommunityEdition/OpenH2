#pragma once

#include "cseries/cseries.h"

struct s_file_reference;
struct s_system_memory_information;
class c_minidump_stream;

enum debug_memory_type
{
	_debug_memory_type_normal,
	_debug_memory_type_free_on_exit
};

unsigned long nonheap_hash_function(void const *key);
bool nonheap_compare_function(void const *key1, void const *key2);
void debug_memory_manager_initialize(void);
void debug_memory_manager_dispose(void);
void *debug_malloc(size_t size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
void debug_free(void *pointer, char const *source_file, long source_line);
bool debug_pointer_valid(void *pointer);
size_t debug_get_used_memory_size(void *pointer, char const *source_file, long source_line);
void *debug_realloc(void *old_user_pointer, size_t new_size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
void debug_track_nonheap_alloc(void const *nonheap_resource, size_t size, debug_memory_type memory_type, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
void debug_track_nonheap_free(void const *nonheap_resource, char const *source_file, long source_line);
long debug_memory_get_minidump_block_count(void);
void debug_memory_write_to_minidump_stream(c_minidump_stream *minidump_stream);
void debug_begin_tracking_nonheap_allocation(s_system_memory_information *initial_memory);
void debug_end_tracking_nonheap_allocation(s_system_memory_information const *initial_memory, void const *nonheap_resource, char const *source_file, long source_line, char const *tracking_type, char const *tracking_subtype, char const *tracking_name);
void debug_check_memory(char const *source_file, long source_line);
void debug_memory_free_for_exit(void);
void debug_dump_memory(void);
void debug_memory_initialize_for_exit(void);
void debug_dump_out_of_memory(char const *source_file, long source_line);
void debug_dump_memory_for_file(char const *source_file_substring);
void debug_dump_memory_by_file(void);
void debug_memory_get_tracked_sizes(long *current_heap_size, long *current_nonheap_size);
void system_debug_memory_internal(char const *place, char const *source_file, long source_line);
long upload_heap_dump_start(long maximum_file_count, s_file_reference *out_file_list);
void debug_xbox_memory_consumer(char const *consumer, char const *source_file, long source_line);
