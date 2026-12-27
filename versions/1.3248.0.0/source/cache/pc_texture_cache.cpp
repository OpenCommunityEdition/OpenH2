#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\pc_texture_cache.cpp"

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

void *_texture_cache_bitmap_get_hardware_format(bitmap_data *bitmap, long flags, real lod_bias, t_out_failed out_failed);

#ifndef TAG_BUILD
/* Nothing calls it: the name is ours. */
bool texture_cache_enable_predictions(void)
{
	data_make_valid(pc_texture_cache_globals.predicted_textures);

	return true;
}

#endif

bool texture_cache_open_pregame(void)
{
#ifndef TAG_BUILD
	data_make_valid(pc_texture_cache_globals.predicted_textures);

	return true;
#else
	return true;
#endif
}

/* The name is that of main_game.cpp, a guess: called with 0, 1, ... until the result is false. */
#ifdef TAG_BUILD
#else
/* Loads the bitmaps of the map, k_maximum_preloading_texture_count at a time. */
#endif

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

#endif
/* The program shows no names for the functions without content and without callers here: they are those of 2004 in its order. */

bool texture_cache_bitmap_permanently_lock(bitmap_data *bitmap)
{
	bool result = true;

	texture_cache_bitmap_high_resolution_load(bitmap);

	return result;
}
