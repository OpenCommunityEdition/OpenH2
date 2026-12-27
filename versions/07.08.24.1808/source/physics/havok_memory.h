#ifndef __HAVOK_MEMORY_H__
#define __HAVOK_MEMORY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_memory_allocator_type
{
	_memory_allocator_type_none = 0,
#ifdef TAG_BUILD
	_memory_allocator_type_system,
#endif
	_memory_allocator_type_startup,
	_memory_allocator_type_runtime,

	k_memory_allocator_type_count
};

/* ---------- types */

struct s_runtime_pool_memory_usage
{
	struct s_bucket_stats
	{
		long bucket_size;
		long expected_elements;
		long total_elements;
		long elements_in_use;
	};

	long runtime_memory;
	long total_pages;
	long pages_in_use;
	long page_size;
	long current_page_free_bytes;
	real memory_usage_fraction;
	s_bucket_stats buckets[16];
	long debug_memory_size;
	long bucket_count;
};

struct s_startup_pool_memory_usage
{
	long memory_total;
	long memory_in_use;
	long allocation_count;
	long debug_memory_size;
};

struct s_overflow_pool_memory_usage
{
	long memory_total;
	long memory_in_use;
	long allocation_count;
	long debug_memory_size;
};

struct s_2nd_overflow_pool_memory_usage
{
	long memory_total;
	long memory_in_use;
	long maximum_allocations;
	long allocation_count;
	long debug_memory_size;
};

struct s_havok_memory_usage
{
	s_runtime_pool_memory_usage runtime_pool_memory_usage;
	s_startup_pool_memory_usage startup_pool_memory_usage;
	s_overflow_pool_memory_usage overflow_pool_memory_usage;
	s_2nd_overflow_pool_memory_usage second_overflow_pool_memory_usage;
};

/* ---------- prototypes */

void havok_memory_garbage_collect();
void havok_memory_update_initialize();
void havok_memory_update_dispose();
bool is_havok_update_memory_initialized();
void havok_set_active_memory_allocator(e_memory_allocator_type memory_allocator);
e_memory_allocator_type havok_get_active_memory_allocator();
bool havok_memory_allocator_is_initialized();
void havok_memory_initialize();
#ifdef TAG_BUILD
void havok_memory_temporary_initialize_system_allocator();
void havok_memory_temporary_dispose_system_allocator();
#endif
void havok_memory_dispose();
void havok_memory_initialize_global_allocations();
void havok_memory_dispose_global_allocations();
unsigned int havok_get_maximum_memory_allocated();
void havok_compute_memory_in_use(s_havok_memory_usage *havok_memory_usage);
unsigned long havok_get_overflow_memory_usage();

/* ---------- globals */

extern bool g_havok_memory_always_system;

#endif // __HAVOK_MEMORY_H__
