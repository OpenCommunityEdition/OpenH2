/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\cache\\pc_geometry_cache.cpp"

/* ---------- globals */

geometry_cache_debug_options_definition geometry_cache_debug_options;
bool debug_geometry_cache;

/* ---------- code */

void geometry_cache_new(void)
{
}

void geometry_cache_delete(void)
{
}

void geometry_cache_open(void)
{
}

void geometry_cache_close(void)
{
}

bool geometry_cache_in_use(void)
{
	return false;
}

void geometry_cache_idle(void)
{
}

bool _geometry_cache_block_query(geometry_block_info *block_info, long flags)
{
	return true;
}

void geometry_cache_block_new(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 71, block_info);

	block_info->runtime_cache_block_index = NONE;
}

void geometry_cache_block_delete(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 82, block_info);

	block_info->runtime_cache_block_index = NONE;
}

void geometry_cache_flush(void)
{
}

void geometry_cache_debug_render(void)
{
}

void geometry_cache_predict(geometry_block_info *block_info)
{
}
