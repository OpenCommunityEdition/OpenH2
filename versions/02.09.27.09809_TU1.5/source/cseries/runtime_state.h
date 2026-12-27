#ifndef __RUNTIME_STATE_H__
#define __RUNTIME_STATE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_runtime_state_size = 0x23000
};

/* ---------- forward declarations */

struct s_data_array;
struct s_memory_pool;

/* ---------- prototypes */

void runtime_state_shell_initialize(void);
void runtime_state_shell_dispose(void);
void runtime_state_initialize(void);
void runtime_state_dispose(void);
void runtime_state_initialize_for_new_map(void);
void runtime_state_dispose_from_old_map(void);
void *runtime_state_malloc(char const *name, char const *type, long size);
void *runtime_state_malloc_aligned(char const *name, char const *type, long size, long alignment_bits);
s_data_array *runtime_state_data_new(char const *name, long maximum_count, long size);
s_memory_pool *runtime_state_memory_pool_new(char const *name, long size);
void const *runtime_state_get_buffer_address(long *buffer_size);
void *runtime_state_allocate_buffer(long size);
void runtime_state_free_buffer(void *buffer);

#endif // __RUNTIME_STATE_H__
