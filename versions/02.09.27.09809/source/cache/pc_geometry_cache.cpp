/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\cache\\pc_geometry_cache.cpp"

/* ---------- globals */

geometry_cache_debug_options_definition geometry_cache_debug_options = { false, false, false, false, false, false, false };

/* ---------- code */

/* The tools have the geometry of every model in memory: there is nothing to cache. */
void geometry_cache_new(void)
{
}

void geometry_cache_delete(void)
{
}

void geometry_cache_memory_initialize(e_map_memory_configuration memory_configuration)
{
}

void geometry_cache_memory_dispose(void)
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

void geometry_cache_block_for_one_frame(e_geometry_block_type block_type)
{
}

void geometry_cache_update_for_render(void)
{
}

void geometry_cache_idle(void)
{
}

void geometry_cache_clear_structure_block_pending_count(void)
{
}

long geometry_cache_get_structure_block_pending_count(void)
{
	return 0;
}

bool _geometry_cache_block_query(geometry_block_info *block_info, long flags)
{
	return true;
}

void geometry_cache_block_new(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 108, block_info);

	block_info->runtime_cache_block_index = NONE;
}

void geometry_cache_block_delete(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 119, block_info);

	block_info->runtime_cache_block_index = NONE;
}

void geometry_cache_set_blocking(bool blocking)
{
}

void geometry_cache_flush(void)
{
}

void geometry_cache_flush_tag(long owner_tag_index)
{
}

void geometry_cache_list_print_string(char *buffer, long buffer_size, long block_index)
{
}

void geometry_cache_debug_render(void)
{
}

bool geometry_cache_predict(geometry_block_info *block_info)
{
	return true;
}

bool geometry_cache_is_blocking(void)
{
	return false;
}

long geometry_cache_get_locked_size(void)
{
	return 0;
}
