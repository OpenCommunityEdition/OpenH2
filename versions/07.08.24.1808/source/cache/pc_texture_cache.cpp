/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#ifndef TAG_BUILD
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#endif
#include "cache/texture_cache.h"
#ifndef TAG_BUILD
#include "cache/wdp.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#endif
#include "cseries/debug_memory.h"
#include "main/console.h"
#ifndef TAG_BUILD
#include "memory/data.h"
#endif
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/dx9/rasterizer_dx9_main.h"
#include "rasterizer/rasterizer_globals.h"
#ifndef TAG_BUILD
#include "shell/shell.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#endif

/* ---------- constants */

#define THIS_FILE "..\\cache\\pc_texture_cache.cpp"

/* The lines of texture_cache_status_lines, those of 2004. */
enum
{
	_texture_cache_status_size = 0,
	_texture_cache_status_locked,
	_texture_cache_status_savings,
	_texture_cache_status_low_detail,
	_texture_cache_status_stab,
	_texture_cache_status_block,
	_texture_cache_status_lod_bias,
	_texture_cache_status_efficiency,
	_texture_cache_status_predicted,
	k_texture_cache_status_line_count
};

enum
{
	k_maximum_created_texture_count = 10000,
#ifndef TAG_BUILD
	k_maximum_predicted_texture_count = 200,
	k_maximum_preloading_texture_count = 128,
	k_texture_cache_block_frame_count = 3,
#endif

	/* bits of bitmap_data::more_flags, the names are guesses */
#ifndef TAG_BUILD
	_bitmap_data_created_bit = 1,
#endif
	_bitmap_data_reload_bit = 2,

	/* a texture that was not used in so many frames is loaded into video memory again before it is drawn */
	k_texture_preload_frame_count = 60
};

/* ---------- types */

/* the last parameter of _texture_cache_bitmap_get_hardware_format, which the tools do not use */
#ifdef TAG_BUILD
typedef long t_out_failed;
#else
typedef bool *t_out_failed;
#endif

#ifndef TAG_BUILD

struct s_texture_predict_datum :
	s_datum_header
{
	bitmap_data *bitmap;
};

/* Assertions name predicted_textures, created_textures and created_texture_count. */
struct s_pc_texture_cache_globals
{
	s_data_array *predicted_textures;
	long unused[2];
	long blocking_frame_count;
	e_texture_cache_block_type blocking_block_type;
	bool closed;
	bool unused_flag;
	bool never_block;
	long unused2[8];
	bitmap_data *created_textures[k_maximum_created_texture_count];
	unsigned long created_texture_count;
};

#endif

/* ---------- globals */

texture_cache_debug_options_definition texture_cache_debug_options = { false };
bool debug_texture_cache = false;

/* Nothing uses these two any more. */
s_status_line texture_cache_status_lines[k_texture_cache_status_line_count];
s_status_line texture_usage_status_lines[k_bitmap_cache_usage_count];

#ifdef TAG_BUILD
/* Whoever fills them is not in this file; the names are ours. */
bitmap_data *g_created_textures[k_maximum_created_texture_count];
unsigned long g_created_texture_count;
#else
long g_texture_cache_lruv_age;

static s_pc_texture_cache_globals pc_texture_cache_globals;

/* the names that the maps of the tools have */
#define g_created_textures pc_texture_cache_globals.created_textures
#define g_created_texture_count pc_texture_cache_globals.created_texture_count
#endif

/* ---------- code */

/* The tools have the pixels of every bitmap in memory: there is nothing to cache. */

void *texture_cache_bitmap_load(bitmap_data *bitmap, real lod_bias)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_load_bit), lod_bias, NULL);
}

void *texture_cache_bitmap_precache(bitmap_data *bitmap, real lod_bias, t_out_failed out_failed)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_load_bit), lod_bias, out_failed);
}

void *texture_cache_bitmap_loaded(bitmap_data *bitmap, real lod_bias, t_out_failed out_failed)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, 0, lod_bias, out_failed);
}

void *texture_cache_bitmap_high_resolution_load(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_load_bit) | FLAG(_texture_cache_high_resolution_only_bit), 0.0f, NULL);
}

void *texture_cache_bitmap_high_resolution_precache(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_load_bit) | FLAG(_texture_cache_high_resolution_only_bit), 0.0f, NULL);
}

void *texture_cache_bitmap_high_resolution_important_precache(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_load_bit), 0.0f, NULL);
}

void *texture_cache_bitmap_high_resolution_loaded(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_high_resolution_only_bit), 0.0f, NULL);
}

void texture_cache_new(void)
{
#ifndef TAG_BUILD
	g_created_texture_count = 0;

	pc_texture_cache_globals.predicted_textures = data_new("pc predicted texture", k_maximum_predicted_texture_count, sizeof(s_texture_predict_datum), 0, THIS_FILE, 224, g_normal_allocation);
	match_assert(THIS_FILE, 225, pc_texture_cache_globals.predicted_textures);

	status_lines_initialize(texture_cache_status_lines, &texture_cache_debug_options.status, k_texture_cache_status_line_count);
	status_lines_initialize(texture_usage_status_lines, &texture_cache_debug_options.usage, k_bitmap_cache_usage_count);
#endif
}

void texture_cache_delete(void)
{
#ifndef TAG_BUILD
	if (pc_texture_cache_globals.predicted_textures)
	{
		data_dispose(pc_texture_cache_globals.predicted_textures, THIS_FILE, 259);
		pc_texture_cache_globals.predicted_textures = NULL;
	}
#endif
}

void *_texture_cache_bitmap_get_hardware_format(bitmap_data *bitmap, long flags, real lod_bias, t_out_failed out_failed)
{
	match_assert(THIS_FILE, 298, bitmap);

	void *hardware_format = NULL;

#ifndef TAG_BUILD
	if (out_failed)
	{
		*out_failed = false;
	}

	if (!bitmap->hardware_format)
	{
		if (!bitmap->base_address)
		{
			if (TEST_BIT(bitmap->more_flags, _bitmap_data_created_bit) && !TEST_BIT(bitmap->more_flags, _bitmap_data_reload_bit))
			{
				error(_error_log, "FATAL ERROR:  texture create failed on this graphics card!!! tell johnket these numbers:  %i %i %i %i",
					bitmap->tag_index, bitmap->width, bitmap->height, bitmap->mipmap_count, bitmap->format);
				match_assert(THIS_FILE, 316, 0);

				if (out_failed)
				{
					*out_failed = true;
				}
			}

			bitmap->base_address = new byte[cache_file_round_up_read_size(bitmap->pixels_size[0])];

			if (!TEST_BIT(bitmap->more_flags, _bitmap_data_created_bit))
			{
				SET_BIT(bitmap->more_flags, _bitmap_data_created_bit, true);

				match_assert(THIS_FILE, 328, pc_texture_cache_globals.created_texture_count < _countof(pc_texture_cache_globals.created_textures));
				g_created_textures[g_created_texture_count] = bitmap;
				g_created_texture_count++;

				bitmap->frame_indices.last_used = NONE;
				bitmap->frame_indices.hardware_format_created = NONE;
				bitmap->load_state = new s_bitmap_load_state[1];
			}

			csmemset(bitmap->load_state, 0, sizeof(*bitmap->load_state));
		}

		if (TEST_BIT(flags, _texture_cache_load_bit) && !TEST_BIT(flags, _texture_cache_block_bit))
		{
			s_bitmap_load_state *load_state = bitmap->load_state;

			if (load_state->task_id == 0)
			{
				bitmap->load_state->task_id = cache_file_read(
					bitmap->tag_index,
					bitmap->cache_pixels_offset[0],
					cache_file_round_up_read_size(bitmap->pixels_size[0]),
					bitmap->base_address,
					&load_state->done,
					_async_category_cache_file_texture,
					_async_priority_background_loading);
			}
		}
		else if (bitmap->load_state->task_id == 0)
		{
			bool bSuccess = cache_file_blocking_read(
				bitmap->tag_index,
				bitmap->cache_pixels_offset[0],
				cache_file_round_up_read_size(bitmap->pixels_size[0]),
				bitmap->base_address);

			match_assert(THIS_FILE, 362, bSuccess);
			bitmap->load_state->done = true;
		}
		else
		{
			async_task_change_priority(bitmap->load_state->task_id, _async_priority_blocking_render);
			async_yield_until_done_attributed(&bitmap->load_state->done, true, _yield_for_texture_cache);
		}

		if (async_test_completion_flag((void *)&bitmap->load_state->done))
		{
			if (wdp_decompress_bitmap(bitmap, false) != 0)
			{
				if (out_failed)
				{
					*out_failed = true;
				}
			}
			else
			{
				bitmap_rebuild(bitmap);

				/* the lightmaps are read by the game, too */
				if (bitmap->usage != _bitmap_cache_usage_environment_lightmap)
				{
					delete[] (byte *)bitmap->base_address;
					bitmap->base_address = NULL;
				}

				csmemset(bitmap->load_state, 0, sizeof(*bitmap->load_state));
			}
		}
	}

#endif
	hardware_format = bitmap->hardware_format;
	if (hardware_format)
	{
		if (bitmap->frame_indices.last_used == NONE || bitmap->frame_indices.last_used - rasterizer_globals.frame_index > k_texture_preload_frame_count)
		{
			if (TEST_BIT(flags, _texture_cache_load_bit))
			{
				rasterizer_preload_texture_later(bitmap);
			}
		}
	}

	return hardware_format;
}

#ifndef TAG_BUILD
/* Nothing calls it: the name is ours. */
bool texture_cache_enable_predictions(void)
{
	data_make_valid(pc_texture_cache_globals.predicted_textures);

	return true;
}

#endif
void texture_cache_debug_render(void)
{
}

bool texture_cache_open_pregame(void)
{
#ifndef TAG_BUILD
	data_make_valid(pc_texture_cache_globals.predicted_textures);

	return true;
#else
	return true;
#endif
}

void texture_cache_close_pregame(void)
{
#ifndef TAG_BUILD
	texture_cache_close();
#endif
}

bool texture_cache_open(void)
{
#ifndef TAG_BUILD
	pc_texture_cache_globals.never_block = false;
	pc_texture_cache_globals.closed = false;
	pc_texture_cache_globals.blocking_frame_count = 0;
	g_texture_cache_lruv_age = 4;
	data_make_valid(pc_texture_cache_globals.predicted_textures);

	return true;
#else
	return true;
#endif
}

/* The name is that of main_game.cpp, a guess: called with 0, 1, ... until the result is false. */
#ifdef TAG_BUILD
bool texture_cache_preload(long index, bool *error)
{
	bool result = false;

	*error = false;

	return result;
}
#else
/* Loads the bitmaps of the map, k_maximum_preloading_texture_count at a time. */
bool texture_cache_preload(long index, bool *error)
{
	static long last_index = NONE;
	static long bitmap_index;
	static bitmap_group *group;
	static tag_iterator iterator;
	static bitmap_data *preloading_textures[k_maximum_preloading_texture_count];

	bool result;

	*error = false;

	if (is_dedicated_server())
	{
		return false;
	}

	result = true;

	if (index == 0)
	{
		long tag_index;

		csmemset(preloading_textures, 0, sizeof(preloading_textures));
		csmemset(&iterator, 0, sizeof(iterator));
		tag_iterator_new(&iterator, BITMAP_GROUP_TAG);
		tag_index = tag_iterator_next(&iterator);

		if (tag_index == NONE)
		{
			match_assert(THIS_FILE, 523, tag_index != NONE);
			result = false;
		}
		else
		{
			group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, tag_index);
			bitmap_index = 0;
		}

		last_index = NONE;
	}

	if (result)
	{
		long free_index;
		bool failed;

		match_assert(THIS_FILE, 540, index == last_index + 1);
		last_index = index;
		free_index = 0;

		for (long texture_index = 0; texture_index < k_maximum_preloading_texture_count; texture_index++)
		{
			if (preloading_textures[texture_index])
			{
				if (texture_cache_bitmap_loaded(preloading_textures[texture_index], 0.0f, &failed))
				{
					preloading_textures[texture_index] = NULL;
					free_index = texture_index;
					break;
				}
				else if (failed)
				{
					*error = true;
				}
			}
			else
			{
				free_index = texture_index;
			}
		}

		if (free_index && group)
		{
			if (bitmap_index >= group->bitmaps.count)
			{
				long tag_index = tag_iterator_next(&iterator);

				if (tag_index == NONE)
				{
					/* there is no bitmap left: wait for those that are still loading */
					result = false;

					for (long texture_index = 0; texture_index < k_maximum_preloading_texture_count; texture_index++)
					{
						if (preloading_textures[texture_index])
						{
							if (texture_cache_bitmap_loaded(preloading_textures[texture_index], 0.0f, &failed))
							{
								preloading_textures[texture_index] = NULL;
							}
							else
							{
								result = true;
							}
						}
					}

					return result;
				}

				group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, tag_index);
				bitmap_index = 0;
			}

			bitmap_group *current_group = group;

			match_assert(THIS_FILE, 597, current_group);

			preloading_textures[free_index] = TAG_BLOCK_GET_ELEMENT(&current_group->bitmaps, bitmap_index, bitmap_data);
			bitmap_index++;
			texture_cache_bitmap_precache(preloading_textures[free_index], 0.0f, error);
		}
	}

	return result;
}
#endif

void texture_cache_close(void)
{
#ifndef TAG_BUILD
	c_data_iterator<s_texture_predict_datum> iterator;

	pc_texture_cache_globals.closed = true;

	if (pc_texture_cache_globals.predicted_textures->valid)
	{
		iterator.begin(pc_texture_cache_globals.predicted_textures);
		while (iterator.next())
		{
			s_texture_predict_datum *predict_datum = iterator.get_datum();

			match_assert(THIS_FILE, 636, predict_datum->bitmap!=NULL);
			match_assert(THIS_FILE, 637, TEST_BIT(predict_datum->bitmap->flags, _bitmap_predicted_bit));

			SET_BIT(predict_datum->bitmap->flags, _bitmap_predicted_bit, false);
			datum_delete(pc_texture_cache_globals.predicted_textures, iterator.get_index());
		}
	}

	for (unsigned long texture_index = 0; texture_index < g_created_texture_count; texture_index++)
	{
		bitmap_data *bitmap = g_created_textures[texture_index];

		if (bitmap)
		{
			if (bitmap->hardware_format)
			{
				rasterizer_deallocate_texture(bitmap->hardware_format);
			}

			if (bitmap->base_address)
			{
				delete[] (byte *)bitmap->base_address;
			}

			if (bitmap->load_state)
			{
				delete[] bitmap->load_state;
			}

			bitmap->load_state = NULL;
			bitmap->hardware_format = NULL;
			bitmap->base_address = NULL;
			bitmap->frame_indices.hardware_format_created = NONE;
			bitmap->frame_indices.last_used = NONE;
			g_created_textures[texture_index] = NULL;
		}
	}

	g_created_texture_count = 0;
	data_make_invalid(pc_texture_cache_globals.predicted_textures);
#endif
}

void texture_cache_block_for_one_frame(e_texture_cache_block_type block_type)
{
#ifndef TAG_BUILD
	pc_texture_cache_globals.blocking_frame_count = k_texture_cache_block_frame_count;
	pc_texture_cache_globals.blocking_block_type = block_type;
#endif
}

bool texture_cache_predict(bitmap_data *bitmap)
{
	return (bool)texture_cache_bitmap_precache(bitmap, 0.0f);
}

void texture_cache_get_created_textures(bitmap_data ***textures, unsigned long *count)
{
	*textures = g_created_textures;
	*count = g_created_texture_count;
}

#ifndef TAG_BUILD
/* The name is that of the geometry cache's: nothing calls this one. */
void texture_cache_set_blocking(bool blocking)
{
	pc_texture_cache_globals.never_block = !blocking;
}

#endif
/* The program shows no names for the functions without content and without callers here: they are those of 2004 in its order. */
void texture_cache_update_for_render(void)
{
}

void texture_cache_idle(void)
{
}

void texture_cache_flush(void)
{
	for (unsigned long texture_index = 0; texture_index < g_created_texture_count; texture_index++)
	{
		bitmap_data *bitmap = g_created_textures[texture_index];

		if (bitmap->hardware_format)
		{
			if (bitmap->hardware_format)
			{
				((IUnknown *)bitmap->hardware_format)->Release();
				bitmap->hardware_format = NULL;
			}
			bitmap->hardware_format = NULL;

			SET_BIT(bitmap->more_flags, _bitmap_data_reload_bit, true);
			bitmap->pixels_size[0] = bitmap->pixels_size[1];
			texture_cache_bitmap_load(bitmap, 0.0f);
		}
	}

	rasterizer_preload_created_textures();
}

bool texture_cache_is_blocking(void)
{
#ifndef TAG_BUILD
	return true;
#else
	return false;
#endif
}

void texture_cache_test_malloc(void)
{
}

void *texture_cache_malloc(long size, e_texture_cache_allocation allocation_speed, char const *source_file, long source_line, void *user_data, void (*idle_proc)(void *, void *), void (*termination_proc)(void *, void *))
{
	void *pointer = match_malloc(THIS_FILE, 900, size);

	return pointer;
}

void texture_cache_free(void *pointer, char const *source_file, long source_line)
{
	match_free(THIS_FILE, 920, pointer);
}

bool texture_cache_bitmap_new(long tag_index, bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 935, !TEST_BIT(bitmap->flags, _bitmap_cached_bit));
	match_assert(THIS_FILE, 936, bitmap->base_address);

	bitmap_rebuild(bitmap);

	return true;
}

void texture_cache_bitmap_delete(bitmap_data *bitmap)
{
}

void texture_cache_bitmap_reset(long tag_index, bitmap_data *bitmap)
{
#ifndef TAG_BUILD
	for (e_texture_size texture_size = k_texture_size_first; texture_size < k_texture_size_count; texture_size++)
	{
		bitmap->cache_block_index[texture_size] = NONE;
		bitmap->cache_base_address[texture_size] = NULL;
	}

	bitmap->tag_index = tag_index;
#endif
}

void texture_cache_bitmap_downsample(long tag_index, bitmap_data *bitmap)
{
}

bool texture_cache_bitmap_permanently_lock(bitmap_data *bitmap)
{
	bool result = true;

	texture_cache_bitmap_high_resolution_load(bitmap);

	return result;
}

void texture_cache_list_print_string(char *buffer, long buffer_size, long block_index)
{
}
