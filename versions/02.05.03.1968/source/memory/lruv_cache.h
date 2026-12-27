#ifndef __LRUV_CACHE_H__
#define __LRUV_CACHE_H__
#pragma once

/* ---------- constants */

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

/* ---------- types */

struct _iobuf;
struct lruv_cache;

typedef void *(*lruv_allocate_proc)(char const *name, char const *type, long size);
typedef void (*lruv_delete_block_proc)(long block_index);
typedef bool (*lruv_locked_block_proc)(long block_index);
typedef unsigned char (*lruv_usage_block_proc)(long block_index);
typedef void (*lruv_header_proc)(_iobuf *file);
typedef char const *(*lruv_name_block_proc)(char *buffer, long block_index);

/* ---------- prototypes */

lruv_cache *lruv_new(char const *name, long page_count, long page_size_bits, long maximum_block_count, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc, lruv_usage_block_proc usage_block_proc);
lruv_cache *lruv_new_with_allocator(lruv_allocate_proc allocate_proc, char const *name, long page_count, long page_size_bits, long maximum_block_count, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc, lruv_usage_block_proc usage_block_proc);
long lruv_allocation_size(long maximum_block_count);
void lruv_initialize(lruv_cache *cache, char const *name, long page_count, long page_size_bits, long maximum_block_count, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc, lruv_usage_block_proc usage_block_proc);
void lruv_update_function_pointers(lruv_cache *cache, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc);
void lruv_delete(lruv_cache *cache);
void lruv_idle(lruv_cache *cache);
void lruv_flush(lruv_cache *cache);
long lruv_block_new(lruv_cache *cache, long size, long minimum_age);
void lruv_block_delete(lruv_cache *cache, long block_index);
void lruv_block_touch(lruv_cache *cache, long block_index);
long lruv_block_get_age(lruv_cache *cache, long block_index);
unsigned long lruv_block_get_address(lruv_cache *cache, long block_index);
bool lruv_block_touched(lruv_cache *cache, long block_index);
void lruv_cache_get_page_usage(lruv_cache *cache, unsigned char *page_usage);
void lruv_resize(lruv_cache *cache, long new_page_count);
long lruv_get_page_count(lruv_cache *cache);
bool lruv_has_locked_proc(lruv_cache const *cache);
void lruv_debug_to_file(char const *path, char const *failed_allocation_name, long failed_allocation_size, lruv_cache *cache, lruv_header_proc header_proc, lruv_name_block_proc name_block_proc);

#endif // __LRUV_CACHE_H__
