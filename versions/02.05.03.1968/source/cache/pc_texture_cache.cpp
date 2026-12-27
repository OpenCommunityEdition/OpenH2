/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "cseries/debug_memory.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\cache\\pc_texture_cache.cpp"

/* ---------- globals */

texture_cache_debug_options_definition texture_cache_debug_options = { false };
bool debug_texture_cache = false;

/* ---------- code */

/* The tools have the pixels of every bitmap in memory: there is nothing to cache. */
void *_texture_cache_bitmap_get_hardware_format(bitmap_data *bitmap, long flags, real lod_bias)
{
	match_assert(THIS_FILE, 25, bitmap && bitmap->signature==BITMAP_SIGNATURE);

	return bitmap->hardware_format;
}

void texture_cache_debug_render(void)
{
}

void texture_cache_open(void)
{
}

void texture_cache_close(void)
{
}

void texture_cache_idle(void)
{
}

void texture_cache_flush(void)
{
}

void *texture_cache_malloc(long size)
{
	return match_malloc(THIS_FILE, 62, size);
}

void texture_cache_free(void *pointer)
{
	match_free(THIS_FILE, 69, pointer);
}
