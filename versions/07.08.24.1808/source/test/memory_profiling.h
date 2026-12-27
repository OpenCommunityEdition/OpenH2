#ifndef __MEMORY_PROFILING_H__
#define __MEMORY_PROFILING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void test_memory_allocators(long allocation_count, short min_size, short max_size, short deallocation_percentage, long random_seed);
void test_memory_allocators_dump_to_file(long allocation_count, short min_size, short max_size, short deallocation_percentage, long random_seed, char const *file_name);

#endif // __MEMORY_PROFILING_H__
