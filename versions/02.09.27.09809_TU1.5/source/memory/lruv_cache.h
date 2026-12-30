#ifndef __LRUV_CACHE_H__
#define __LRUV_CACHE_H__
#pragma once

/* ---------- constants */

enum e_hole_algorithm
{
	_lruv_hole_algorithm_age = 0,
	_lruv_hole_algorithm_fragmentation,
	_lruv_hole_algorithm_blend,
	k_number_of_lruv_hole_algorithms
};

enum
{
	_lruv_cache_page_usage_allocated_bit = 0,
	_lruv_cache_page_usage_used_this_frame_bit,
	_lruv_cache_page_usage_old_bit,
	_lruv_cache_page_usage_locked_bit,
	k_lruv_cache_page_usage_flags_built_in_count,

	_lruv_cache_page_custom1_bit = k_lruv_cache_page_usage_flags_built_in_count,
	_lruv_cache_page_custom2_bit,
	_lruv_cache_page_custom3_bit,
	_lruv_cache_page_custom4_bit,
	k_lruv_cache_page_usage_flags_count
};

/* ---------- macros */

#ifndef DEBUG
// Release versions leave out where the allocation was made, in the calls as in the function itself.
#define lruv_new(name, page_count, page_size_bits, maximum_block_count, delete_block, locked_block, usage, file, line, allocation) lruv_new(name, page_count, page_size_bits, maximum_block_count, delete_block, locked_block, usage, allocation)
#define lruv_delete(cache, file, line) lruv_delete(cache)
#endif

/* Compiled out, but every cache still goes through them after lruv_new and around lruv_delete. */
#define lruv_debug_register(cache) do {} while (0)
#define lruv_debug_unregister(cache) do {} while (0)

/* ---------- types */

class c_allocation_base;
class c_persist_stream;
union real_rgb_color;
#ifdef OPENH2_NATIVE
/* port: the cache dump passes the host C library's stream to the scenario writer. */
#include <stdio.h>
#else
struct _iobuf;
#endif
struct s_data_array;
struct s_lruv_cache;

typedef void (*lruv_delete_block_proc)(long block_index);
typedef bool (*lruv_locked_block_proc)(long block_index);
typedef unsigned char (*lruv_usage_block_proc)(long block_index);
#ifdef OPENH2_NATIVE
/* port: match the host stream returned by fopen. */
typedef void (*lruv_header_proc)(FILE *file);
#else
typedef void (*lruv_header_proc)(_iobuf *file);
#endif
typedef char const *(*lruv_name_block_proc)(char *buffer, long buffer_size, long block_index);
typedef real_rgb_color const *(*lruv_page_usage_color_proc)(long row, unsigned char page_usage);
typedef void (*lruv_page_list_get_string_proc)(char *buffer, long buffer_size, long block_index);

/* ---------- prototypes */

s_lruv_cache *lruv_new(char const *name, long page_count, long page_size_bits, long maximum_block_count, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc, lruv_usage_block_proc usage_block_proc, char const *file, long line, c_allocation_base *allocation);
long lruv_allocation_size(long maximum_block_count);
void lruv_initialize(s_lruv_cache *cache, char const *name, long page_count, long page_size_bits, long maximum_block_count, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc, lruv_usage_block_proc usage_block_proc, c_allocation_base *allocation);
void lruv_set_hole_algorithm(s_lruv_cache *cache, e_hole_algorithm algorithm);
void lruv_update_function_pointers(s_lruv_cache *cache, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc);
void lruv_delete(s_lruv_cache *cache, char const *source_file, long source_line);
void lruv_idle(s_lruv_cache *cache);
long lruv_persist_compact_size(s_lruv_cache const *cache);
bool lruv_persist(s_lruv_cache const *cache, c_persist_stream *persist_stream);
bool lruv_restore(s_lruv_cache *cache, c_persist_stream *persist_stream, bool allow_resize);
long lruv_get_age(s_lruv_cache *cache);
void lruv_flush(s_lruv_cache *cache);
bool lruv_verify_slave_data_array(s_lruv_cache const *cache, s_data_array const *slave_data);
long lruv_block_new(s_lruv_cache *cache, long size, long minimum_age);
void lruv_block_delete(s_lruv_cache *cache, long block_index);
void lruv_block_touch(s_lruv_cache *cache, long block_index);
long lruv_block_get_age(s_lruv_cache *cache, long block_index);
void lruv_block_set_age(s_lruv_cache *cache, long block_index, long age);
unsigned long lruv_block_get_address(s_lruv_cache *cache, long block_index);
bool lruv_block_touched(s_lruv_cache *cache, long block_index);
void lruv_cache_get_page_usage(s_lruv_cache *cache, unsigned char *page_usage);
void lruv_resize(s_lruv_cache *cache, long new_page_count);
long lruv_get_page_count(s_lruv_cache *cache);
bool lruv_has_locked_proc(s_lruv_cache const *cache);
void lruv_debug_to_file(char const *path, char const *failed_allocation_name, long failed_allocation_size, s_lruv_cache *cache, lruv_header_proc header_proc, lruv_name_block_proc name_block_proc);
long lruv_get_locked_pages(s_lruv_cache *cache, long minimum_age);
void lruv_render_page_usage(s_lruv_cache *cache, char const *header, lruv_page_usage_color_proc callback, long row_count, long y_start);
bool sort_render_page_list_compare(long inA, long inB, void const *compare_data);
void lruv_render_page_list(s_lruv_cache *cache, char const *header, lruv_page_list_get_string_proc callback);

/* ---------- globals */

extern bool lruv_lirp_enabled;

#endif // __LRUV_CACHE_H__
