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

#define THIS_FILE "..\\main\\main_screenshot.cpp"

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

/* ---------- prototypes */

static bool screenshot_bloom_begin(long screen_width, long screen_height, render_window *window);
static void screenshot_bloom_composite(long tile_x, long tile_y, bitmap_data *screenshot_bitmap);
static void screenshot_bloom_end(void);
static void screenshot_get_cubemap_orientation(long tile_x, long tile_y, long *face_index, long *rotation, bool *mirror_x, bool *mirror_y);
static void screenshot_get_cubemap_matrix(long rotation, long *offset, long *x_row, long *y_row, long screen_height, long screen_width);
static void screenshot_idle(void);
static bool movie_record_this_frame(void);

/* ---------- globals */

static s_screenshot_globals screenshot_globals;
static s_movie_globals movie_globals;

/* ---------- code */

void dump_camera_to_file(char const *name, render_camera const *camera)
{
	char filename[512];
	FILE *file = NULL;

	csnzprintf(filename, sizeof(filename), "d:\\%s_camera.txt", name);
	if (fopen_s(&file, filename, "w") == 0)
	{
		real_rectangle2d frustum_bounds;
		render_projection projection;

		render_camera_build_viewport_frustum_bounds(camera, &frustum_bounds);
		render_camera_build_projection(camera, &frustum_bounds, &projection);
		fwrite(camera, sizeof(*camera), 1, file);
		fwrite(&frustum_bounds, sizeof(frustum_bounds), 1, file);
		fwrite(&projection, sizeof(projection), 1, file);
		fclose(file);
	}
}

bool screenshot_render(render_window *window)
{
	bool finished = true;

	match_assert(THIS_FILE, 309, window);

	bool success = true;

	RASTERIZER_DX9_CALL(global_d3d_device->CreateRenderTarget(rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0, rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0, true, &global_d3d_surface_screenshot, NULL));

	if (!success)
	{
		error(_error_silent, "### Failed to create offscreen screenshot surface");
		return false;
	}

	if (screenshot_globals.take_screenshot || movie_recording())
	{
		if (!movie_recording() || movie_record_this_frame())
		{
			render_window original_window = *window;
			bitmap_data *screenshot_bitmap;
			bitmap_data *screenshot_depth_bitmap = NULL;
			bitmap_data *result_bitmap;
			long screen_width;
			long screen_height;
			long_point2d tile_count;
			long screen_size_divisor;
			bool tiled;
			bool bitmaps_valid;

			tiled = true;
			screen_size_divisor = 1 << screenshot_globals.downsample_shift;
			screenshot_globals.in_progress = true;

			if (screenshot_globals.capture_cubemap)
			{
				screen_width = k_screenshot_cubemap_size;
				screen_height = k_screenshot_cubemap_size;
				tile_count.x = k_screenshot_cubemap_tile_count_x;
				tile_count.y = k_screenshot_cubemap_tile_count_y;
				tiled = true;
				screenshot_bitmap = bitmap_2d_new((short)screen_width, (short)screen_height, 0, _bitmap_format_x8r8g8b8, 0);
				result_bitmap = bitmap_2d_new((short)screen_width, (short)screen_height, 0, _bitmap_format_x8r8g8b8, 0);
			}
			else
			{
				screen_width = rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
				screen_height = rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;
				screen_width /= screen_size_divisor;
				screen_height /= screen_size_divisor;
				tile_count.x = screenshot_globals.size_multiple;
				tile_count.y = screenshot_globals.size_multiple;
				screenshot_bitmap = bitmap_2d_new((short)screen_width, (short)screen_height, 0, _bitmap_format_x8r8g8b8, 0);

				if (screenshot_globals.take_screenshot_with_depth)
				{
					match_assert(THIS_FILE, 378, screenshot_globals.take_screenshot);
					screenshot_depth_bitmap = bitmap_2d_new((short)screen_width, (short)screen_height, 0, _bitmap_format_a8r8g8b8, 0);
				}

				if (screenshot_globals.jittered)
				{
					tiled = false;
					result_bitmap = bitmap_2d_new(
						(short)(screen_width * screenshot_globals.size_multiple),
						(short)(screen_height * screenshot_globals.size_multiple),
						0,
						_bitmap_format_x8r8g8b8,
						0);
				}
				else
				{
					tiled = screenshot_globals.size_multiple > 1;
					if (tiled)
					{
						result_bitmap = bitmap_2d_new((short)screen_width, (short)screen_height, 0, _bitmap_format_x8r8g8b8, 0);
					}
					else
					{
						result_bitmap = screenshot_bitmap;
					}
				}
			}

			bitmaps_valid = screenshot_bitmap && screenshot_bitmap->base_address &&
				result_bitmap && result_bitmap->base_address &&
				(!screenshot_globals.take_screenshot_with_depth || screenshot_depth_bitmap);

			if (bitmaps_valid)
			{
				void *handle = NULL;
				char filename[512];
				char depth_filename[512];
				s_file_reference file;
				s_file_reference depth_file;
				bool has_bloom;

				console_clear();
				console_close();
				geometry_cache_block_for_one_frame(_geometry_block_type_screenshot);
				texture_cache_block_for_one_frame(_texture_cache_block_type_screenshot);

				has_bloom = screenshot_bloom_begin(screenshot_bitmap->width, screenshot_bitmap->height, window);

				if (movie_recording())
				{
#ifdef _XBOX
					csnzprintf(filename, sizeof(filename), "d:\\movie\\frame%06d.tif", movie_globals.recording_frame_index);
#else
					csnzprintf(filename, sizeof(filename), "movie\\frame%06d.tif", movie_globals.recording_frame_index);
#endif
				}
				else if (screenshot_globals.save_screenshot_as_tga)
				{
					csnzprintf(filename, sizeof(filename), "%s.tga", screenshot_globals.filename);
					csnzprintf(depth_filename, sizeof(depth_filename), "%s_depth.tga", screenshot_globals.filename);
				}
				else
				{
					csnzprintf(filename, sizeof(filename), "%s.tif", screenshot_globals.filename);
					csnzprintf(depth_filename, sizeof(depth_filename), "%s_depth.tif", screenshot_globals.filename);
				}

				file_reference_create_from_path(&file, filename, false);
				file_create_parent_directories_if_not_present(&file);

				if (screenshot_globals.take_screenshot_with_depth)
				{
					file_reference_create_from_path(&depth_file, depth_filename, false);
					file_create_parent_directories_if_not_present(&depth_file);
				}

				if (tiled && !screenshot_globals.save_screenshot_as_tga)
				{
					tiff_export_begin_tiled(
						&file,
						screenshot_bitmap->width * tile_count.x,
						screenshot_bitmap->height * tile_count.y,
						screenshot_bitmap->width,
						screenshot_bitmap->height,
						&handle);
				}

				match_assert(THIS_FILE, 472, screenshot_globals.capture_cubemap ? tiled : true);

				for (long tile_y = 0; tile_y < tile_count.y; tile_y++)
				{
					for (long tile_x = 0; tile_x < tile_count.x; tile_x++)
					{
						bitmap_data *export_bitmap = screenshot_bitmap;
						long frame_type = _render_frame_screenshot;
						bool render_tile = true;
						bool mirror_x = false;
						bool mirror_y = false;
						long rotation_angle = 0;

						if (screenshot_globals.capture_cubemap)
						{
							real_point3d position = window->render_camera.position;
							long face_index = NONE;

							screenshot_get_cubemap_orientation(tile_x, tile_y, &face_index, &rotation_angle, &mirror_x, &mirror_y);
							if (face_index != NONE)
							{
								rasterizer_dynamic_reflect_begin_face(face_index, k_screenshot_cubemap_size, &position, &window->rasterizer_camera);
								window->render_camera = window->rasterizer_camera;
							}
							else
							{
								render_tile = false;
							}

							frame_type = _render_frame_screenshot_page_no_bloom;
						}
						else if (screenshot_globals.size_multiple > 1)
						{
							if (tiled)
							{
								real tile_size = 1.0f / (real)screenshot_globals.size_multiple;
								long x_index = tile_x;
								long y_index = screenshot_globals.size_multiple - 1 - tile_y;

								window->rasterizer_camera.enlarge_view = true;
								window->rasterizer_camera.enlarge_size = tile_size;
								window->rasterizer_camera.enlarge_center.x = (real)(2 * x_index + 1) * tile_size - 1.0f;
								window->rasterizer_camera.enlarge_center.y = (real)(2 * y_index + 1) * tile_size - 1.0f;
							}
							else
							{
								window->rasterizer_camera.jitter_view = true;
								window->rasterizer_camera.jitter_offset.i = 1.0f / screenshot_globals.size_multiple * tile_x;
								window->rasterizer_camera.jitter_offset.j = 1.0f / screenshot_globals.size_multiple * tile_y;
							}

							frame_type = has_bloom ? _render_frame_screenshot_page_no_bloom : _render_frame_screenshot;
						}

						if (!tiled)
						{
							window->render_camera = window->rasterizer_camera;
						}

						if (screen_size_divisor > 1)
						{
							window->render_camera.viewport_bounds.x0 /= screen_size_divisor;
							window->render_camera.viewport_bounds.x1 /= screen_size_divisor;
							window->render_camera.viewport_bounds.y0 /= screen_size_divisor;
							window->render_camera.viewport_bounds.y1 /= screen_size_divisor;
							window->render_camera.window_bounds.x0 /= screen_size_divisor;
							window->render_camera.window_bounds.x1 /= screen_size_divisor;
							window->render_camera.window_bounds.y0 /= screen_size_divisor;
							window->render_camera.window_bounds.y1 /= screen_size_divisor;
							window->rasterizer_camera.viewport_bounds.x0 /= screen_size_divisor;
							window->rasterizer_camera.viewport_bounds.x1 /= screen_size_divisor;
							window->rasterizer_camera.viewport_bounds.y0 /= screen_size_divisor;
							window->rasterizer_camera.viewport_bounds.y1 /= screen_size_divisor;
							window->rasterizer_camera.window_bounds.x0 /= screen_size_divisor;
							window->rasterizer_camera.window_bounds.x1 /= screen_size_divisor;
							window->rasterizer_camera.window_bounds.y0 /= screen_size_divisor;
							window->rasterizer_camera.window_bounds.y1 /= screen_size_divisor;
						}

						screenshot_idle();

						if (render_tile)
						{
							render_frame(frame_type, 1, 1, 0, window);
							render_frame_present(screenshot_bitmap);
							if (screenshot_globals.take_screenshot_with_depth)
							{
								render_frame_present_depth_buffer(screenshot_depth_bitmap);
							}
							if (screenshot_globals.save_camera_to_file)
							{
								dump_camera_to_file(screenshot_globals.filename, &window->render_camera);
							}
						}
						else
						{
							bitmap_fill(screenshot_bitmap, 0);
						}

						if (has_bloom && tiled && !screenshot_globals.capture_cubemap)
						{
							screenshot_idle();
							screenshot_bloom_composite(tile_x, tile_y, screenshot_bitmap);
						}

						if (screenshot_globals.capture_cubemap)
						{
							long x_row[2];
							long y_row[2];
							long offset[2];
							long x;
							long y;

							match_assert(THIS_FILE, 610, screen_width==screen_height);

							screenshot_get_cubemap_matrix(rotation_angle, offset, x_row, y_row, screen_height, screen_width);

							for (y = 0; y < screen_height; y++)
							{
								for (x = 0; x < screen_width; x++)
								{
									long rotated_x = x * x_row[0] + offset[0] + y * x_row[1];
									long rotated_y = x * y_row[0] + offset[1] + y * y_row[1];
									pixel32 *source;
									pixel32 *destination;

									match_assert(THIS_FILE, 624, rotated_x>=0 && rotated_x<screen_width);
									match_assert(THIS_FILE, 625, rotated_y>=0 && rotated_y<screen_height);

									if (mirror_x)
									{
										rotated_x = screen_width - rotated_x - 1;
									}
									if (mirror_y)
									{
										rotated_y = screen_height - rotated_y - 1;
									}

									source = (pixel32 *)bitmap_2d_address(screenshot_bitmap, (short)x, (short)y, 0);
									destination = (pixel32 *)bitmap_2d_address(result_bitmap, (short)rotated_x, (short)rotated_y, 0);
									*destination = *source;
								}
							}

							export_bitmap = result_bitmap;
						}

						if (tiled)
						{
							if (!screenshot_globals.save_screenshot_as_tga)
							{
								screenshot_idle();
								tiff_export_add_tile(handle, export_bitmap, screenshot_bitmap->width * tile_x, screenshot_bitmap->height * tile_y);
							}
						}
						else if (result_bitmap != screenshot_bitmap)
						{
							for (long y = 0; y < screen_height; y++)
							{
								for (long x = 0; x < screen_width; x++)
								{
									pixel32 *source = (pixel32 *)bitmap_2d_address(screenshot_bitmap, (short)x, (short)y, 0);
									pixel32 *destination = (pixel32 *)bitmap_2d_address(
										result_bitmap,
										(short)(x * screenshot_globals.size_multiple + tile_x),
										(short)(y * screenshot_globals.size_multiple + tile_y),
										0);

									*destination = *source;
								}
							}
						}

						*window = original_window;
						screenshot_idle();
					}
				}

				if (!screenshot_globals.save_screenshot_as_tga)
				{
					if (tiled)
					{
						tiff_export_end_tiled(handle);
					}
					else
					{
						tiff_export_raw(&file, result_bitmap);
					}
				}
				else
				{
					targa_export(&file, screenshot_bitmap);
				}

				if (screenshot_globals.take_screenshot_with_depth)
				{
					targa_export(&depth_file, screenshot_depth_bitmap);
				}

				if (result_bitmap != screenshot_bitmap)
				{
					bitmap_delete(result_bitmap);
				}
				bitmap_delete(screenshot_bitmap);
				if (screenshot_globals.take_screenshot_with_depth)
				{
					bitmap_delete(screenshot_depth_bitmap);
				}

				if (has_bloom)
				{
					screenshot_bloom_end();
				}
			}
		}

		if (movie_recording())
		{
			movie_globals.recording_frame_index++;
			if (movie_globals.recording_stop_tick <= game_time_get())
			{
				movie_stop();
			}
			else
			{
				finished = false;
			}
		}

		screenshot_globals.in_progress = false;
		screenshot_globals.take_screenshot = false;
		screenshot_globals.take_screenshot_with_depth = false;
		screenshot_globals.save_screenshot_as_tga = false;
		screenshot_globals.save_camera_to_file = false;
		screenshot_globals.capture_cubemap = false;
		screenshot_globals.disable_hud = false;
	}

	if (global_d3d_surface_screenshot)
	{
		global_d3d_surface_screenshot->Release();
		global_d3d_surface_screenshot = NULL;
	}

	return finished;
}

static bool screenshot_bloom_begin(long screen_width, long screen_height, render_window *window)
{
	bool success = false;

	match_assert(THIS_FILE, 96, screenshot_globals.bloom_bitmap == NULL);

	if (screenshot_globals.size_multiple > 1 && !screenshot_globals.jittered)
	{
		screenshot_globals.bloom_bitmap = bitmap_2d_new((short)screen_width, (short)screen_height, 0, _bitmap_format_x8r8g8b8, 0);
		if (screenshot_globals.bloom_bitmap && screenshot_globals.bloom_bitmap->base_address)
		{
			render_frame(_render_frame_screenshot_page_bloom, 1, 1, 0, window);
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

	match_assert(THIS_FILE, 125, screenshot_globals.bloom_bitmap);

	width = screenshot_globals.bloom_bitmap->width;
	height = screenshot_globals.bloom_bitmap->height;

	match_assert(THIS_FILE, 129, screenshot_bitmap->width==width);
	match_assert(THIS_FILE, 130, screenshot_bitmap->height==height);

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
	match_assert(THIS_FILE, 175, screenshot_globals.bloom_bitmap);

	bitmap_delete(screenshot_globals.bloom_bitmap);
	screenshot_globals.bloom_bitmap = NULL;
}

/* The faces lie in a cross of four by three tiles; the other tiles have no face. */
static void screenshot_get_cubemap_orientation(long tile_x, long tile_y, long *face_index, long *rotation, bool *mirror_x, bool *mirror_y)
{
	*mirror_x = true;

	if (tile_x == 0 && tile_y == 1)
	{
		*face_index = 0;
		*rotation = 90;
	}
	else if (tile_x == 2 && tile_y == 1)
	{
		*face_index = 1;
		*rotation = -90;
	}
	else if (tile_x == 1 && tile_y == 1)
	{
		*face_index = 2;
		*rotation = 0;
	}
	else if (tile_x == 3 && tile_y == 1)
	{
		*face_index = 3;
		*rotation = 0;
	}
	else if (tile_x == 0 && tile_y == 0)
	{
		*mirror_y = true;
		*mirror_x = false;
		*face_index = 4;
		*rotation = -90;
	}
	else if (tile_x == 0 && tile_y == 2)
	{
		*mirror_y = true;
		*mirror_x = false;
		*face_index = 5;
		*rotation = -90;
	}
}

static void screenshot_get_cubemap_matrix(long rotation, long *offset, long *x_row, long *y_row, long screen_height, long screen_width)
{
	if (rotation == 0)
	{
		offset[0] = 0;
		offset[1] = 0;
		x_row[0] = 1;
		x_row[1] = 0;
		y_row[0] = 0;
		y_row[1] = 1;
	}
	else if (rotation == 90)
	{
		offset[0] = 0;
		offset[1] = screen_width - 1;
		x_row[0] = 0;
		x_row[1] = 1;
		y_row[0] = -1;
		y_row[1] = 0;
	}
	else if (rotation == -90)
	{
		offset[0] = screen_height - 1;
		offset[1] = 0;
		x_row[0] = 0;
		x_row[1] = -1;
		y_row[0] = 1;
		y_row[1] = 0;
	}
	else if (rotation == 180)
	{
		offset[0] = screen_width - 1;
		offset[1] = screen_height - 1;
		x_row[0] = -1;
		x_row[1] = 0;
		y_row[0] = 0;
		y_row[1] = -1;
	}
	else
	{
		match_unreachable(THIS_FILE, 271);
	}
}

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

bool screenshot_in_progress(void)
{
	return screenshot_globals.in_progress;
}

bool screenshot_disable_hud(void)
{
	return screenshot_globals.in_progress && screenshot_globals.disable_hud;
}

bool screenshot_multiple_page_in_progress(void)
{
	return screenshot_globals.in_progress && screenshot_globals.size_multiple > 1;
}

real screenshot_mipmap_lod_bias(void)
{
	return screenshot_globals.in_progress && screenshot_globals.jittered ? (real)-(screenshot_globals.size_multiple - 1) : 0.0f;
}

static void screenshot_idle(void)
{
	main_loop_pregame(_main_pregame_frame_none, NULL);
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
	match_assert(THIS_FILE, 877, !movie_globals.in_progress);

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

void movie_stop(void)
{
	movie_globals.in_progress = false;
}

bool movie_recording(void)
{
	return movie_globals.in_progress;
}

static bool movie_record_this_frame(void)
{
	return movie_recording() &&
		(!movie_globals.distributed_recording ||
		movie_globals.recording_frame_index % movie_globals.recording_frame_mod_count == movie_globals.recording_frame_mod_index);
}

real movie_recording_timestep(void)
{
	return movie_recording() ? movie_globals.recording_dt : 0.0f;
}
