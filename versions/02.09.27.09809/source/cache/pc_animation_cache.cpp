/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/animation_cache.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\cache\\pc_animation_cache.cpp"

/* ---------- globals */

long maximum_incoming_animation_blocks = 8;
s_animation_cache_debug_options_definition animation_cache_debug_options = { false };
bool g_animation_cache_generate_log = false;
bool g_animation_cache_list_delays = false;

/* ---------- code */

/* The tools have every animation in memory: there is nothing to cache. */
void animation_cache_new(void)
{
}

void animation_cache_memory_initialize(e_map_memory_configuration memory_configuration)
{
}

void animation_cache_memory_dispose(void)
{
}

void animation_cache_delete(void)
{
}

void animation_cache_open(void)
{
}

void animation_cache_close(void)
{
}

bool animation_cache_in_use(void)
{
	return false;
}

bool animation_cache_unavailable(void)
{
	return false;
}

void animation_cache_idle(void)
{
}

void animation_cache_flush(void)
{
}

void animation_cache_block_new(s_animation_block_info *animation_block_info)
{
	csmemset(animation_block_info, 0, sizeof(*animation_block_info));
	animation_block_info->runtime_cache_block_index = 0;
}

void animation_cache_block_delete(s_animation_block_info *animation_block_info)
{
	animation_block_info->runtime_cache_block_index = 0;
}

void *animation_cache_retrieve_data(s_animation_block_info *block_info, string_id animation_name)
{
	match_vassert(THIS_FILE, 114, false, "unreachable");

	return NULL;
}

void animation_cache_preload_data(s_animation_block_info *block_info, bool important)
{
}

void animation_cache_debug_render(void)
{
}

void animation_cache_stats_reset(void)
{
}

void animation_cache_prepare_for_tag_reload(void)
{
}

bool animation_cache_recover_from_tag_reload(void)
{
	return true;
}

void animation_cache_log_event(char const *format, ...)
{
}
