#ifndef __CACHE_FILE_DYNAMIC_H__
#define __CACHE_FILE_DYNAMIC_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"

/* ---------- constants */

enum e_add_resource_result
{
	_add_resource_failed = 0,
	_add_resource_succeeded
};

/* ---------- prototypes */

bool dynamic_cache_file_open(void);
bool dynamic_cache_file_is_open(void);
e_add_resource_result dynamic_cache_file_add_resource(void const *data, long size, long *offset);
long dynamic_cache_file_read(long offset, long size, void *buffer, bool *done, e_async_priority priority);
void *dynamic_cache_file_get_scratch_space(long size);
void dynamic_cache_file_close(void);
__int64 dynamic_cache_file_get_blocking_write_time(void);
__int64 dynamic_cache_file_get_blocking_write_frequency(void);
void dynamic_cache_file_initialize(void);
void dynamic_cache_file_dispose(void);

#endif // __CACHE_FILE_DYNAMIC_H__
