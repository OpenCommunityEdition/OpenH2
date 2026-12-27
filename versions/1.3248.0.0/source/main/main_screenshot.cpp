#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/targa_file.h"
#include "bitmaps/tiff_file.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_render.h"
#include "main/main_screenshot.h"
#include "math/integer_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/rasterizer_dynamic_reflect.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "tag_files/files.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\main_screenshot.cpp"

enum
{
	k_maximum_screenshot_size = 32,
	k_maximum_screenshot_downsample_shift = 5,

	k_screenshot_cubemap_size = 256,
	k_screenshot_cubemap_tile_count_x = 4,
	k_screenshot_cubemap_tile_count_y = 3,

	k_screenshot_filename_size = 256
};

/* ---------- types */

struct s_screenshot_globals
{
	bool in_progress;
	bool disable_hud;
	bool take_screenshot;
	bool take_screenshot_with_depth;
	bool save_screenshot_as_tga;
	bool save_camera_to_file;
	bool capture_cubemap;
	bool jittered;
	long size_multiple;

	/* The screen is made smaller by this power of two, for sizes below one. */
	long downsample_shift;

	char filename[k_screenshot_filename_size];
	bitmap_data *bloom_bitmap;
};

struct s_movie_globals
{
	bool in_progress;
	long recording_start_tick;
	long recording_stop_tick;
	long recording_frame_index;
	long recording_frame_mod_index;
	long recording_frame_mod_count;
	real recording_dt;
	bool distributed_recording;
};

/* ---------- globals */

static s_screenshot_globals screenshot_globals;
static s_movie_globals movie_globals;

/* ---------- code */

/* The faces lie in a cross of four by three tiles; the other tiles have no face. */

void screenshot_single(char const *name)
{
	screenshot_multiple(1, name);
	screenshot_globals.jittered = false;
}

/* for the key F11, see main_render.cpp; the name is ours */
void screenshot_player(char const *name)
{
	screenshot_multiple(2, name);
	screenshot_globals.jittered = true;
}

void screenshot_single_webmap(char const *name)
{
	screenshot_globals.take_screenshot_with_depth = true;
	screenshot_globals.save_camera_to_file = true;
	screenshot_globals.save_screenshot_as_tga = true;
	screenshot_multiple(1, name);
}

void screenshot_jittered(short size_multiple, char const *name)
{
	screenshot_multiple(size_multiple, name);
	screenshot_globals.jittered = true;
}

void screenshot_multiple(short screen_size_multiple, char const *name)
{
	screenshot_globals.downsample_shift = PIN(-screen_size_multiple, 0, k_maximum_screenshot_downsample_shift);
	screen_size_multiple = PIN(screen_size_multiple, 1, k_maximum_screenshot_size);
	screenshot_globals.jittered = false;
	screenshot_globals.take_screenshot = true;
	screenshot_globals.size_multiple = screen_size_multiple;
	csstrnzcpy(screenshot_globals.filename, name, sizeof(screenshot_globals.filename));
}

void screenshot_cubemap(char const *name)
{
	screenshot_globals.take_screenshot = true;
	screenshot_globals.capture_cubemap = true;
	screenshot_globals.disable_hud = true;
	screenshot_globals.jittered = false;
	csstrnzcpy(screenshot_globals.filename, name, sizeof(screenshot_globals.filename));
}

bool screenshot_multiple_page_in_progress(void)
{
	return screenshot_globals.in_progress && screenshot_globals.size_multiple > 1;
}

real screenshot_mipmap_lod_bias(void)
{
	return screenshot_globals.in_progress && screenshot_globals.jittered ? (real)-(screenshot_globals.size_multiple - 1) : 0.0f;
}

void movie_record_distributed(short frame_rate, long seconds_to_record, short movie_screen_size_multiple, long mod_count, long mod_index)
{
	movie_record(frame_rate, seconds_to_record, movie_screen_size_multiple);
	movie_globals.recording_frame_mod_count = MAX(mod_count, 1);
	movie_globals.recording_frame_mod_index = PIN(mod_index, 0, movie_globals.recording_frame_mod_count);
	movie_globals.distributed_recording = true;
}

void movie_record(short frame_rate, long seconds_to_record, short size_multiple)
{
	match_assert(THIS_FILE, 896, !movie_globals.in_progress);

	movie_globals.in_progress = true;
	directory_create_or_delete_contents("movie");
	movie_globals.recording_frame_index = 0;
	movie_globals.recording_dt = frame_rate == 0 ? game_tick_length() : 1.0f / (real)frame_rate;
	movie_globals.recording_start_tick = game_time_get();
	movie_globals.recording_stop_tick = game_time_get() + game_seconds_to_ticks_round((real)seconds_to_record);
	movie_globals.distributed_recording = false;
	screenshot_globals.downsample_shift = PIN(-size_multiple, 0, k_maximum_screenshot_downsample_shift);
	size_multiple = PIN(size_multiple, 1, k_maximum_screenshot_size);
	screenshot_globals.size_multiple = size_multiple;
	screenshot_globals.jittered = true;
	game_time_set_speed(1.0f);
	console_close();
}

bool movie_recording(void)
{
	return movie_globals.in_progress;
}

real movie_recording_timestep(void)
{
	return movie_recording() ? movie_globals.recording_dt : 0.0f;
}
