/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_file_dynamic.h"

/* ---------- globals */

__int64 g_dynamic_cache_add_resource_timer;

/* ---------- public code */

void dynamic_cache_file_initialize(void)
{
}

void dynamic_cache_file_dispose(void)
{
}

bool dynamic_cache_file_open(void)
{
	return false;
}

bool dynamic_cache_file_is_open(void)
{
	return false;
}

e_add_resource_result dynamic_cache_file_add_resource(void const *data, long size, long *offset)
{
	return _add_resource_failed;
}

long dynamic_cache_file_read(long offset, long size, void *buffer, bool *done, e_async_priority priority)
{
	return NONE;
}

void *dynamic_cache_file_get_scratch_space(long size)
{
	return NULL;
}

void dynamic_cache_file_close(void)
{
}

__int64 dynamic_cache_file_get_blocking_write_time(void)
{
	return 0;
}

__int64 dynamic_cache_file_get_blocking_write_frequency(void)
{
	return 1;
}
