/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/tiff_file.h"
#include "game/game_time.h"
#include "main/console.h"
#include "main/main_screenshot.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "tag_files/files.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\main\\main_screenshot.cpp"

#ifdef _XBOX
#define MOVIE_FRAME_FILE_NAME_FORMAT "d:\\movie\\frame%06d.tif"
#else
#define MOVIE_FRAME_FILE_NAME_FORMAT "movie\\frame%06d.tif"
#endif

enum
{
	k_maximum_screenshot_size = 32,
	k_screenshot_filename_size = 256,

	k_movie_frame_width = 640,
	k_movie_frame_height = 480
};

/* ---------- types */

struct s_screenshot_globals
{
	bool in_progress;
	bool take_screenshot;
	long size_multiple;
	char filename[k_screenshot_filename_size];
	bitmap_data *bloom_bitmap;
};

struct s_movie_globals
{
	bitmap_data *movie;
	long recording_start_tick;
	long recording_stop_tick;
	long recording_frame_index;
	real recording_dt;
};

/* ---------- prototypes */

static bool screenshot_bloom_begin(long screen_width, long screen_height, render_window *window);
static void screenshot_bloom_composite(long tile_x, long tile_y, bitmap_data *screenshot_bitmap);
static void screenshot_bloom_end(void);

/* ---------- globals */

static s_screenshot_globals screenshot_globals;
static s_movie_globals movie_globals;

/* ---------- code */

bool screenshot_render(render_window *window)
{
	bool success = true;

	if (screenshot_globals.take_screenshot || movie_recording())
	{
		long width;
		long height;
		bitmap_data *bitmap;

		screenshot_globals.in_progress = true;

		width = rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
		height = rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;
		bitmap = bitmap_2d_new((short)width, (short)height, 0, _bitmap_format_x8r8g8b8);

		if (bitmap && bitmap->base_address)
		{
			void *output_handle = NULL;
			char filename[512];
			file_reference file_reference;
			bool with_bloom;

			console_clear();
			console_close();

			with_bloom = screenshot_bloom_begin(bitmap->width, bitmap->height, window);

			if (movie_recording())
			{
				_snprintf(filename, sizeof(filename), MOVIE_FRAME_FILE_NAME_FORMAT, movie_globals.recording_frame_index++);
			}
			else
			{
				sprintf(filename, "%s.tif", screenshot_globals.filename);
			}

			file_reference_create_from_path(&file_reference, filename, false);
			file_create_parent_directories_if_not_present(&file_reference);

			tiff_export_begin_tiled(
				&file_reference,
				bitmap->width * screenshot_globals.size_multiple,
				bitmap->height * screenshot_globals.size_multiple,
				bitmap->width,
				bitmap->height,
				&output_handle);

			for (long tile_y = 0; tile_y < screenshot_globals.size_multiple; tile_y++)
			{
				for (long tile_x = 0; tile_x < screenshot_globals.size_multiple; tile_x++)
				{
					long frame_type = _render_frame_screenshot;

					if (screenshot_globals.size_multiple > 1)
					{
						real tile_size = 1.0f / (real)screenshot_globals.size_multiple;
						long x_index = tile_x;
						long y_index = screenshot_globals.size_multiple - 1 - tile_y;

						window->render_camera.enlarge_view = true;
						window->render_camera.enlarge_size = tile_size;
						window->render_camera.enlarge_center.x = (real)(2 * x_index + 1) * tile_size - 1.0f;
						window->render_camera.enlarge_center.y = (real)(2 * y_index + 1) * tile_size - 1.0f;
						window->rasterizer_camera = window->render_camera;

						frame_type = with_bloom ? _render_frame_screenshot_page_no_bloom : _render_frame_screenshot_page;
					}

					render_frame(frame_type, 1, 1, window, 0.0f);
					render_frame_present(bitmap);

					if (with_bloom)
					{
						screenshot_bloom_composite(tile_x, tile_y, bitmap);
					}

					tiff_export_add_tile(output_handle, bitmap, tile_x * bitmap->width, tile_y * bitmap->height);
				}
			}

			window->render_camera.enlarge_view = false;
			window->rasterizer_camera.enlarge_view = false;

			tiff_export_end_tiled(output_handle);
			bitmap_delete(bitmap);

			if (with_bloom)
			{
				screenshot_bloom_end();
			}

			if (movie_recording())
			{
				if (movie_globals.recording_stop_tick <= game_time_get())
				{
					movie_stop();
				}
				else
				{
					success = false;
				}
			}
		}

		screenshot_globals.in_progress = false;
		screenshot_globals.take_screenshot = false;
	}

	return success;
}

static bool screenshot_bloom_begin(long screen_width, long screen_height, render_window *window)
{
	bool success = false;

	match_assert(THIS_FILE, 80, screenshot_globals.bloom_bitmap == NULL);

	if (rasterizer_get_bloom_enabled() && screenshot_globals.size_multiple > 1)
	{
		screenshot_globals.bloom_bitmap = bitmap_2d_new((short)screen_width, (short)screen_height, 0, _bitmap_format_x8r8g8b8);
		if (screenshot_globals.bloom_bitmap && screenshot_globals.bloom_bitmap->base_address)
		{
			render_frame(_render_frame_screenshot_page_bloom, 1, 1, window, 0.0f);
			render_frame_present(screenshot_globals.bloom_bitmap);
			success = true;
		}
	}

	return success;
}

static void screenshot_bloom_composite(long tile_x, long tile_y, bitmap_data *screenshot_bitmap)
{
	long width;
	long height;
	bitmap_data *expanded_bitmap;

	match_assert(THIS_FILE, 108, screenshot_globals.bloom_bitmap);

	width = screenshot_globals.bloom_bitmap->width;
	height = screenshot_globals.bloom_bitmap->height;

	match_assert(THIS_FILE, 112, screenshot_bitmap->width==width);
	match_assert(THIS_FILE, 113, screenshot_bitmap->height==height);

	/* The bitmap utilities only take bitmaps with alpha. */
	if (screenshot_globals.bloom_bitmap->format == _bitmap_format_x8r8g8b8)
	{
		screenshot_globals.bloom_bitmap->format = _bitmap_format_a8r8g8b8;
	}
	if (screenshot_bitmap->format == _bitmap_format_x8r8g8b8)
	{
		screenshot_bitmap->format = _bitmap_format_a8r8g8b8;
	}

	expanded_bitmap = bitmap_expand(
		screenshot_globals.bloom_bitmap,
		(real)tile_x * (real)width / (real)screenshot_globals.size_multiple,
		(real)tile_y * (real)height / (real)screenshot_globals.size_multiple,
		(real)width / (real)screenshot_globals.size_multiple,
		(real)height / (real)screenshot_globals.size_multiple,
		(short)width,
		(short)height);
	if (expanded_bitmap && expanded_bitmap->base_address)
	{
		bitmap_add(expanded_bitmap, screenshot_bitmap);
		bitmap_delete(expanded_bitmap);
	}

	if (screenshot_globals.bloom_bitmap->format == _bitmap_format_a8r8g8b8)
	{
		screenshot_globals.bloom_bitmap->format = _bitmap_format_x8r8g8b8;
	}
	if (screenshot_bitmap->format == _bitmap_format_a8r8g8b8)
	{
		screenshot_bitmap->format = _bitmap_format_x8r8g8b8;
	}
}

static void screenshot_bloom_end(void)
{
	match_assert(THIS_FILE, 158, screenshot_globals.bloom_bitmap);

	bitmap_delete(screenshot_globals.bloom_bitmap);
	screenshot_globals.bloom_bitmap = NULL;
}

void screenshot_single(char const *name)
{
	screenshot_multiple(1, name);
}

void screenshot_multiple(short screen_size_multiple, char const *name)
{
	screen_size_multiple = PIN(screen_size_multiple, 1, k_maximum_screenshot_size);
	screenshot_globals.take_screenshot = true;
	screenshot_globals.size_multiple = screen_size_multiple;
	csstrnzcpy(screenshot_globals.filename, name, sizeof(screenshot_globals.filename));
}

bool screenshot_in_progress(void)
{
	return screenshot_globals.in_progress;
}

bool screenshot_multiple_page_in_progress(void)
{
	return screenshot_globals.in_progress && screenshot_globals.size_multiple > 1;
}

void movie_record(short frame_rate, long seconds_to_record, short size_multiple)
{
	match_assert(THIS_FILE, 344, movie_globals.movie==NULL);

	movie_globals.movie = bitmap_2d_new(size_multiple * k_movie_frame_width, size_multiple * k_movie_frame_height, 0, _bitmap_format_x8r8g8b8);

	if (movie_globals.movie)
	{
		directory_create_or_delete_contents("movie");
		movie_globals.recording_frame_index = 0;
		movie_globals.recording_dt = frame_rate == 0 ? 1.0f / TICKS_PER_SECOND : 1.0f / (real)frame_rate;
		movie_globals.recording_stop_tick = game_time_get() + seconds_to_record * TICKS_PER_SECOND;
		screenshot_globals.size_multiple = size_multiple;
		game_time_set_speed(1.0f);
		console_close();
	}
}

void movie_stop(void)
{
	if (movie_globals.movie)
	{
		bitmap_delete(movie_globals.movie);
		movie_globals.movie = NULL;
	}
}

bool movie_recording(void)
{
	return movie_globals.movie != NULL;
}

real movie_recording_timestep(void)
{
	return movie_recording() ? movie_globals.recording_dt : 0.0f;
}
