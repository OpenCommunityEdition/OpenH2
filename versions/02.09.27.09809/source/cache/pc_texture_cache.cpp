/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "cseries/debug_memory.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\cache\\pc_texture_cache.cpp"

/* ---------- globals */

texture_cache_debug_options_definition texture_cache_debug_options = { false };
bool debug_texture_cache = false;

/* ---------- code */

/* The tools have the pixels of every bitmap in memory: there is nothing to cache. */
void *_texture_cache_bitmap_get_hardware_format(bitmap_data *bitmap, long flags, real lod_bias)
{
	match_assert(THIS_FILE, 25, bitmap && bitmap->signature==k_bitmap_signature);

	return bitmap->hardware_format;
}

void texture_cache_debug_render(void)
{
}

void texture_cache_open_pregame(void)
{
}

void texture_cache_close_pregame(void)
{
}

void texture_cache_open(void)
{
}

void texture_cache_close(void)
{
}

void texture_cache_block_for_one_frame(e_texture_cache_block_type block_type)
{
}

void texture_cache_update_for_render(void)
{
}

void texture_cache_idle(void)
{
}

void texture_cache_enable_game_texture(bool enable)
{
}

void texture_cache_flush(void)
{
}

bool texture_cache_predict(bitmap_data *bitmap)
{
	return true;
}

void texture_cache_test_malloc(void)
{
}

void *texture_cache_malloc(long size, e_texture_cache_allocation allocation_speed, char const *source_file, long source_line, void *user_data, void (*idle_proc)(void *, void *), void (*termination_proc)(void *, void *))
{
	return match_malloc(THIS_FILE, 113, size);
}

void texture_cache_free(void *pointer, char const *source_file, long source_line)
{
	match_free(THIS_FILE, 127, pointer);
}

bool texture_cache_bitmap_new(long tag_index, bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 137, !TEST_BIT(bitmap->flags, _bitmap_cached_bit));
	match_assert(THIS_FILE, 138, bitmap->base_address);

	bitmap_rebuild(bitmap);

	return true;
}

void texture_cache_bitmap_delete(bitmap_data *bitmap)
{
}

void texture_cache_bitmap_reset(long tag_index, bitmap_data *bitmap)
{
}

void texture_cache_bitmap_downsample(long tag_index, bitmap_data *bitmap)
{
}

bool texture_cache_bitmap_permanently_lock(bitmap_data *bitmap)
{
	return true;
}

void texture_cache_list_print_string(char *buffer, long buffer_size, long block_index)
{
}

bool texture_cache_is_blocking(void)
{
	return false;
}

long texture_cache_get_locked_size(void)
{
	return 0;
}
