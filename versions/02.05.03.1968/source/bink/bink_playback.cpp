/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"

/* ---------- globals */

bool debug_bink;

#ifdef _XBOX

#include "bink/bink_sdk.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files_windows.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/attract_mode.h"
#include "interface/interface.h"
#include "main/main.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_bink.h"
#include "shaders/shader_definitions.h"
#include "sound/sound_dsound_xbox.h"
#include "text/draw_string.h"
#include <stdio.h>

/* ---------- constants */

enum
{
	k_maximum_bink_pointer_blocks = 16,
	k_bink_memory_pool_size = 4 * MEG,
	k_bink_memory_pool_extra_size = 12 * MEG,
	k_bink_io_buffer_size = 12 * MEG,
	k_bink_texture_header_size = 32
};

/* The size of a pixel of a surface type, in bytes, and whether it has alpha. */
#define k_bink_surface_pixel_size_mask 0x000000FF
#define k_bink_surface_has_alpha 0x80000000

/* ---------- macros */

#define CPU_PAGE_SIZE k_physical_memory_page_size
#define THIS_FILE "\\prophets\\source\\bink\\bink_playback.cpp"

/* ---------- types */

struct _bink_globals
{
	bool initialized;
	bool temporary_throttle_set;
	bool time_to_decompress_next_frame;
	unsigned long playback_flags;
	HBINK bink;
	short bink_frame_width;
	short bink_frame_height;
	bool has_alpha;
	long surface_type_index;
	long surface_type;
	long bytes_per_pixel;
	void const *texture;
	byte texture_header[k_bink_texture_header_size];

	struct _debug_info
	{
		long previous_skipped_frames;
		long previous_skipped_blits;
		long previous_desired_frame_index;
		long desired_frame_index;
		long display_skipped_frames;
		long display_skipped_blits;
		long display_frames;
	} debug_info;

	rasterizer_dynamic_screen_geometry_parameters screen_geometry_parameters;
	void *memory_pool_base;
	long memory_pool_offset;
	long memory_pool_size;
};

/* ---------- prototypes */

static void bink_playback_update_internal(bool render_time_update);
static void bink_get_memory_available(char const *message);
static void bink_free_texture_cache(void);
static void *bink_alloc_permanent(unsigned long size_in_bytes, unsigned long alignment_in_bytes);
static bool is_all_bink_memory_free(void);
static void *RADLINK bink_alloc(unsigned long size_in_bytes);
static void RADLINK bink_free(void *pointer);
static void bink_decompress_audio_frame(void);
static void bink_decompress_video_frame(void);
static void bink_draw_frame(void);
static bool bink_query_analog_controller_buttons(void);

/* ---------- globals */

/* In kilobytes. */
static long bink_memory_available = NONE;

static void *bink_pointer_list[k_maximum_bink_pointer_blocks];
_bink_globals bink_globals;
static long bink_pointer_count;
static bitmap_data bink_bitmap;

/* ---------- code */

void bink_playback_initialize(void)
{
	csmemset(&bink_globals, 0, sizeof(bink_globals));
	RADSetMemory(bink_alloc, bink_free);
	bink_globals.initialized = true;
}

void bink_playback_dispose(void)
{
	if (bink_globals.initialized)
	{
		bink_playback_stop();
		csmemset(&bink_globals, 0, sizeof(bink_globals));
	}
}

bool bink_playback_active(void)
{
	return bink_globals.bink && bink_globals.initialized;
}

bool bink_playback_ui_rendering_inhibited(void)
{
	return bink_globals.initialized && TEST_FLAG(bink_globals.playback_flags, _bink_playback_dont_render_ui_bit);
}

void bink_playback_update(void)
{
	bink_playback_update_internal(false);
}

static void bink_playback_update_internal(bool render_time_update)
{
	if (bink_globals.initialized && bink_globals.bink)
	{
		bool stop_playback;

		if (main_time_is_throttled())
		{
			if (!render_time_update)
			{
				bink_globals.time_to_decompress_next_frame = !BinkWait(bink_globals.bink);
			}
		}
		else if (render_time_update)
		{
			while (BinkWait(bink_globals.bink))
			{
			}

			bink_globals.time_to_decompress_next_frame = true;
		}

		stop_playback = false;
		if (TEST_FLAG(bink_globals.playback_flags, _bink_playback_button_click_stops_movie_bit))
		{
			bool filesystem_check_active = false;

			if (TEST_FLAG(bink_globals.playback_flags, _bink_playback_dont_allow_skipping_if_filesystem_check_thread_is_active_bit) && filesystem_check_active)
			{
				/* The movie hides the check. */
			}
			else
			{
				stop_playback = bink_query_analog_controller_buttons();
			}
		}

		if (stop_playback ||
			((!bink_globals.bink || bink_globals.bink->FrameNum == bink_globals.bink->Frames - 1) &&
			!TEST_FLAG(bink_globals.playback_flags, _bink_playback_loop_bit)))
		{
			bink_playback_stop();
		}
	}
}

void bink_playback_render(void)
{
	if (bink_globals.initialized && bink_globals.bink)
	{
		if (main_time_is_throttled())
		{
			bink_globals.time_to_decompress_next_frame = true;
		}

		if (bink_globals.time_to_decompress_next_frame)
		{
			bink_decompress_audio_frame();
			bink_decompress_video_frame();
			bink_globals.time_to_decompress_next_frame = false;
		}

		bink_draw_frame();
		bink_globals.debug_info.desired_frame_index++;
		bink_playback_update_internal(true);
	}
}

void bink_playback_start(char const *full_pathname, unsigned long flags)
{
	long supported_surface_types[] =
	{
		BINKSURFACE32,
		BINKSURFACE32A,
		BINKSURFACE555,
		BINKSURFACE565,
		BINKSURFACE5551,
		BINKSURFACE4444
	};
	unsigned long surface_type_sizes[] =
	{
		4,
		4 | k_bink_surface_has_alpha,
		2,
		2,
		2 | k_bink_surface_has_alpha,
		2 | k_bink_surface_has_alpha
	};
	long bitmap_formats[] =
	{
		_bitmap_format_x8r8g8b8,
		_bitmap_format_a8r8g8b8,
		NONE,
		_bitmap_format_r5g6b5,
		_bitmap_format_a1r5g5b5,
		_bitmap_format_a4r4g4b4
	};

	bink_get_memory_available("entering bink code...");

	if (bink_globals.initialized && !cache_files_copy_in_progress(NULL))
	{
		long const surface_type_index = 0;

		match_vassert(THIS_FILE, 399, !bink_globals.bink, "there is already a bink movie being played");

		bink_globals.memory_pool_size = k_bink_memory_pool_size + (TEST_FLAG(flags, _bink_playback_eat_up_memory_like_a_goddamn_beaver_bit) ? k_bink_memory_pool_extra_size : 0);
		match_assert(THIS_FILE, 406, 0 == (bink_globals.memory_pool_size % CPU_PAGE_SIZE));
		bink_globals.memory_pool_offset = 0;
		bink_globals.memory_pool_base = texture_cache_malloc(bink_globals.memory_pool_size);

		if (bink_globals.memory_pool_base)
		{
			void *dsound;
			bool success;

			XPhysicalProtect(bink_globals.memory_pool_base, bink_globals.memory_pool_size, PAGE_READONLY);

			bink_get_memory_available("begin BinkOpen");
			dsound = dsound_get();
			success = false;
			if (dsound)
			{
				bink_get_memory_available("begin BinkSoundUseDirectSound");
				if (BinkSoundUseDirectSound(dsound))
				{
					success = true;
				}
				bink_get_memory_available("end BinkSoundUseDirectSound");
			}
			if (!success)
			{
				error(_error_silent, "### ERROR no DirectSound for bink");
			}

			if (TEST_FLAG(flags, _bink_playback_eat_up_memory_like_a_goddamn_beaver_bit))
			{
				BinkSetIOSize(k_bink_io_buffer_size);
				bink_globals.bink = BinkOpen(full_pathname, BINKIOSIZE);
			}
			else
			{
				bink_globals.bink = BinkOpen(full_pathname, 0);
			}
			bink_get_memory_available("end BinkOpen");

			if (bink_globals.bink)
			{
				bink_globals.bink_frame_width = (short)bink_globals.bink->Width;
				bink_globals.bink_frame_height = (short)bink_globals.bink->Height;
				bink_globals.surface_type_index = surface_type_index;
				bink_globals.surface_type = supported_surface_types[surface_type_index];
				bink_globals.bytes_per_pixel = surface_type_sizes[surface_type_index] & k_bink_surface_pixel_size_mask;
				bink_globals.has_alpha = TEST_MASK(surface_type_sizes[surface_type_index], k_bink_surface_has_alpha) ? true : false;
				{
					unsigned long frame_memory_size;
					void const *frame_memory;

					bink_globals.texture = rasterizer_bink_allocate_frame(
						bink_globals.bink_frame_width,
						bink_globals.bink_frame_height,
						bitmap_formats[surface_type_index],
						bink_globals.texture_header,
						sizeof(bink_globals.texture_header),
						bink_alloc_permanent,
						&frame_memory_size,
						&frame_memory);

					if (bink_globals.texture)
					{
						match_assert(THIS_FILE, 480, frame_memory_size);
						match_assert(THIS_FILE, 481, frame_memory);

						bink_get_memory_available("begin XPhysicalProtect");
						XPhysicalProtect((void *)frame_memory, frame_memory_size, PAGE_READWRITE | PAGE_WRITECOMBINE);
						bink_get_memory_available("end XPhysicalProtect");
					}
				}

				if (bink_globals.texture)
				{
					csmemset(&bink_globals.screen_geometry_parameters, 0, sizeof(bink_globals.screen_geometry_parameters));
					bink_globals.screen_geometry_parameters.map_texture_scale[0].i = 1.0f;
					bink_globals.screen_geometry_parameters.map_texture_scale[0].j = 1.0f;
					bink_globals.screen_geometry_parameters.map_scale[0].i = 1.0f;
					bink_globals.screen_geometry_parameters.map_scale[0].j = 1.0f;
					bink_globals.screen_geometry_parameters.meter_parameters = NULL;
					bink_globals.screen_geometry_parameters.point_sampled = false;
					bink_globals.screen_geometry_parameters.framebuffer_blend_function = _shader_framebuffer_blend_function_alpha_multiply_add;

					bink_bitmap.signature = BITMAP_SIGNATURE;
					bink_bitmap.width = bink_globals.bink_frame_width;
					bink_bitmap.height = bink_globals.bink_frame_height;
					bink_bitmap.depth = 1;
					bink_bitmap.type = _bitmap_type_2d;
					bink_bitmap.format = (short)bitmap_formats[surface_type_index];
					bink_bitmap.flags = FLAG(_bitmap_linear_bit);
					bink_bitmap.pixels_size[0] = bitmap_format_get_bits_per_pixel(bink_bitmap.format) * bink_bitmap.width * bink_bitmap.height / 8;
					bink_bitmap.tag_index = NONE;
					bink_bitmap.cache_block_index[0] = NONE;
					bink_bitmap.hardware_format = (void *)bink_globals.texture;
					bink_bitmap.base_address = (void *)NONE;
					bink_globals.screen_geometry_parameters.map[0] = &bink_bitmap;

					bink_globals.playback_flags = flags;
					if (TEST_FLAG(bink_globals.playback_flags, _bink_playback_prevent_events_to_ui_bit))
					{
						bink_get_memory_available("begin event_manager");
						bink_get_memory_available("end event_manager");
					}

					bink_decompress_audio_frame();
					bink_decompress_video_frame();
					bink_globals.debug_info.previous_skipped_frames = 0;
					bink_globals.debug_info.previous_skipped_blits = 0;
					bink_globals.debug_info.previous_desired_frame_index = 0;
					bink_globals.debug_info.desired_frame_index = 0;
					bink_globals.debug_info.display_skipped_frames = 0;
					bink_globals.debug_info.display_skipped_blits = 0;
					bink_globals.debug_info.display_frames = 0;
					bink_globals.temporary_throttle_set = true;
					main_time_set_temporary_throttle(false);
				}
				else
				{
					error(_error_silent, "### ERROR bink failed to allocate video frame");
					bink_free_texture_cache();
				}
			}
			else
			{
				error(_error_silent, "### ERROR failed to open bink file '%s'", full_pathname);
				bink_free_texture_cache();
			}
		}
		else
		{
			error(_error_silent, "### ERROR bink failed to steal %d bytes from the texture cache", bink_globals.memory_pool_size);
			bink_free_texture_cache();
		}
	}
}

/* The message says where in the code this is, for a debugger. */
static void bink_get_memory_available(char const *message)
{
	MEMORYSTATUS status;

	csmemset(&status, 0, sizeof(status));
	status.dwLength = sizeof(status);
	GlobalMemoryStatus(&status);

	if (bink_memory_available == NONE)
	{
		bink_memory_available = status.dwAvailPhys >> 10;
	}

	bink_memory_available = status.dwAvailPhys >> 10;
}

bool bink_playback_in_progress(void)
{
	return bink_globals.bink != NULL;
}

void bink_playback_stop(void)
{
	if (bink_globals.initialized)
	{
		if (TEST_FLAG(bink_globals.playback_flags, _bink_playback_prevent_events_to_ui_bit))
		{
			/* The event manager used to be told here to stop suppressing events. */
		}

		if (bink_globals.bink)
		{
			BinkClose(bink_globals.bink);
			bink_globals.bink = NULL;
		}

		bink_free_texture_cache();

		if (TEST_FLAG(bink_globals.playback_flags, _bink_playback_return_to_main_menu_when_finished_bit))
		{
			main_menu_launch();
		}

		if (bink_globals.temporary_throttle_set)
		{
			bink_globals.temporary_throttle_set = false;
			main_time_remove_temporary_throttle();
		}

		bink_globals.playback_flags = 0;
		attract_mode_reset_timer();
	}
}

static void bink_free_texture_cache(void)
{
	if (bink_globals.initialized && bink_globals.memory_pool_base)
	{
		match_vassert(THIS_FILE, 626, is_all_bink_memory_free(), "we released the texture cache but we still had memory allocated");
		texture_cache_free(bink_globals.memory_pool_base);
		bink_globals.texture = bink_globals.memory_pool_base = NULL;
		bink_globals.memory_pool_size = 0;
	}
}

static void *bink_alloc_permanent(unsigned long size_in_bytes, unsigned long alignment_in_bytes)
{
	char *pointer = (char *)bink_globals.memory_pool_base + bink_globals.memory_pool_size - size_in_bytes;

	if (alignment_in_bytes && ((unsigned long)pointer & (alignment_in_bytes - 1)))
	{
		match_assert(THIS_FILE, 651, alignment_in_bytes>0 && (alignment_in_bytes&(alignment_in_bytes-1))==0);
		size_in_bytes += (alignment_in_bytes - (unsigned long)pointer) & (alignment_in_bytes - 1);
		pointer -= (alignment_in_bytes - (unsigned long)pointer) & (alignment_in_bytes - 1);
	}

	match_assert(THIS_FILE, 657, size_in_bytes>0);
	match_assert(THIS_FILE, 658, bink_globals.memory_pool_size>=size_in_bytes);
	match_assert(THIS_FILE, 659, bink_globals.memory_pool_base);
	bink_globals.memory_pool_size -= size_in_bytes;

	return pointer;
}

static bool is_all_bink_memory_free(void)
{
	bool all_bink_memory_is_free = true;
	short pointer_index = 0;

	for (pointer_index = 0; pointer_index < bink_pointer_count; pointer_index++)
	{
		if (bink_pointer_list[pointer_index])
		{
			all_bink_memory_is_free = false;
		}
	}

	return all_bink_memory_is_free;
}

static void *RADLINK bink_alloc(unsigned long size_in_bytes)
{
	char *pointer = NULL;
	bool fail_to_allocate;

	bink_get_memory_available("begin bink_alloc");

	if (bink_pointer_count > 0 && !bink_pointer_list[0])
	{
		match_vassert(THIS_FILE, 695, is_all_bink_memory_free(), "### FATAL_ERROR bink just confused the hell out of me (1)");
		if (is_all_bink_memory_free())
		{
			bink_pointer_count = 0;
			bink_globals.memory_pool_offset = 0;
		}
	}

	fail_to_allocate = false;
	fail_to_allocate = fail_to_allocate || bink_globals.memory_pool_offset + size_in_bytes > bink_globals.memory_pool_size;
	fail_to_allocate = fail_to_allocate || bink_pointer_count >= k_maximum_bink_pointer_blocks;
	fail_to_allocate = fail_to_allocate || !bink_globals.memory_pool_base;
	if (fail_to_allocate)
	{
		match_assert(THIS_FILE, 719, !"bink memory allocation should not fail");
		__asm { int 3 }
	}
	else
	{
		pointer = (char *)bink_globals.memory_pool_base + bink_globals.memory_pool_offset;
		bink_globals.memory_pool_offset += size_in_bytes;
		XPhysicalProtect(pointer, size_in_bytes, PAGE_READWRITE);
		match_vassert(THIS_FILE, 746, bink_globals.memory_pool_offset <= bink_globals.memory_pool_size,
			csprintf(temporary, "### FATAL_ERROR bink needs more memory (requested %d bytes over the %d-byte limit)",
				bink_globals.memory_pool_offset - bink_globals.memory_pool_size, bink_globals.memory_pool_size));
		match_vassert(THIS_FILE, 747, bink_pointer_count < k_maximum_bink_pointer_blocks, "### FATAL_ERROR bink needs more pointer blocks");
		bink_pointer_list[bink_pointer_count++] = pointer;

		bink_get_memory_available("end bink_alloc");

		{
			long guard_bytes = 3 * k_physical_memory_page_size;

			match_assert(THIS_FILE, 759, bink_globals.memory_pool_offset < bink_globals.memory_pool_size);
			bink_globals.memory_pool_offset += guard_bytes;
			bink_globals.memory_pool_offset = MIN(bink_globals.memory_pool_offset, bink_globals.memory_pool_size);
		}
	}

	return pointer;
}

static void RADLINK bink_free(void *pointer)
{
	long pointer_index;

	bink_get_memory_available("begin bink_free");

	for (pointer_index = 0; pointer_index < bink_pointer_count; pointer_index++)
	{
		if (bink_pointer_list[pointer_index] == pointer)
		{
			bink_pointer_list[pointer_index] = NULL;
			break;
		}
	}
	match_vassert(THIS_FILE, 785, pointer_index < bink_pointer_count, "### FATAL_ERROR bink just confused the hell out of me (2)");

	bink_get_memory_available("end bink_free");
}

static void bink_decompress_audio_frame(void)
{
}

static void bink_decompress_video_frame(void)
{
	void *frame_buffer;
	long buffer_pitch;

	BinkDoFrame(bink_globals.bink);
	BinkNextFrame(bink_globals.bink);

	frame_buffer = rasterizer_bink_lock_frame(bink_globals.texture, &buffer_pitch);
	if (frame_buffer)
	{
		BinkCopyToBuffer(bink_globals.bink, frame_buffer, buffer_pitch, bink_globals.bink_frame_height, 0, 0, bink_globals.surface_type | BINKCOPYALL);
	}

	rasterizer_bink_unlock_frame(bink_globals.texture);
}

static void bink_draw_frame(void)
{
	{
		rectangle2d bounds;
		dynamic_screen_vertex vertices[4];
		short vertex_index;

		rasterizer_get_screen_bounds(&bounds);
		if (!TEST_FLAG(bink_globals.playback_flags, _bink_playback_full_screen_bit))
		{
			short width = bounds.x1 - bounds.x0;
			short height = bounds.y1 - bounds.y0;

			bounds.x0 = (width - bink_globals.bink_frame_width) / 2;
			bounds.x1 = (width + bink_globals.bink_frame_width) / 2;
			bounds.y0 = (height - bink_globals.bink_frame_height) / 2;
			bounds.y1 = (height + bink_globals.bink_frame_height) / 2;
		}

		for (vertex_index = 0; vertex_index < 4; vertex_index++)
		{
			real u = ((vertex_index + 1) & 2) ? (real)bink_globals.bink_frame_width : 0.0f;
			real v = vertex_index > 1 ? (real)bink_globals.bink_frame_height : 0.0f;
			real x = ((vertex_index + 1) & 2) ? (real)bounds.x1 : (real)bounds.x0;
			real y = vertex_index > 1 ? (real)bounds.y1 : (real)bounds.y0;

			vertices[vertex_index].position.x = x;
			vertices[vertex_index].position.y = y;
			vertices[vertex_index].texcoord.u = u;
			vertices[vertex_index].texcoord.v = v;
			vertices[vertex_index].color = 0xFFFFFFFF;
		}

		rasterizer_psuedo_dynamic_screen_quad_draw(&bink_globals.screen_geometry_parameters, vertices);
	}

	if (debug_bink)
	{
		char bink_string[4096];
		BINKREALTIME lies;
		short tab_stops[6] = { 250, 0, 0, 0, 0, 0 };
		short tab_stop_count = 1;
		point2d cursor = { 0, 0 };
		short height_adjust = -4;
		short vertical_offset = -1;
		real scale = 1.0f;
		rectangle2d bounds;

		BinkGetRealtime(bink_globals.bink, &lies, 0);
		scale = 1.0f / lies.Frames;
		sprintf(bink_string, "FramesTime=|t%.02f|nFrameVideoDecompTime=|t%.02f|nFrameAudioDecompTime=|t%.02f|nFrameReadTime=|t%.02f|nFrameIdleReadTime=|t%.02f|nFrameThreadReadTime=|t%.02f|nFramesBlitTime=|t%.02f|n|nFrames=|t%d",
			lies.FramesTime * scale,
			lies.FramesVideoDecompTime * scale,
			lies.FramesAudioDecompTime * scale,
			lies.FramesReadTime * scale,
			lies.FramesIdleReadTime * scale,
			lies.FramesThreadReadTime * scale,
			lies.FramesBlitTime * scale,
			lies.Frames);
		rasterizer_get_frame_bounds(&bounds);
		offset_rectangle2d(&bounds, 0, 32);
		interface_set_bitmap_text_draw_mode(_terminal_font, NONE, _text_justification_left, 0, 5, 0);
		draw_string_set_color(global_real_argb_green);
		draw_string_set_tab_stops(tab_stops, tab_stop_count);
		rasterizer_draw_string(&bounds, NULL, &cursor, height_adjust, bink_string);
		bounds.y0 = cursor.y + vertical_offset + 32;

		if (bink_globals.debug_info.desired_frame_index - bink_globals.debug_info.previous_desired_frame_index >= 29)
		{
			BINKSUMMARY summary;

			BinkGetSummary(bink_globals.bink, &summary);
			bink_globals.debug_info.display_skipped_frames = summary.SkippedFrames - bink_globals.debug_info.previous_skipped_frames;
			bink_globals.debug_info.display_skipped_blits = summary.SkippedBlits - bink_globals.debug_info.previous_skipped_blits;
			bink_globals.debug_info.display_frames = bink_globals.debug_info.desired_frame_index - bink_globals.debug_info.previous_desired_frame_index;
			bink_globals.debug_info.previous_skipped_frames = summary.SkippedFrames;
			bink_globals.debug_info.previous_skipped_blits = summary.SkippedBlits;
			bink_globals.debug_info.previous_desired_frame_index = bink_globals.debug_info.desired_frame_index;
		}

		sprintf(bink_string, "SkippedFrames=|t%d (%d)|nSkippedBlits=|t%d|n",
			bink_globals.debug_info.display_skipped_frames,
			bink_globals.debug_info.display_frames,
			bink_globals.debug_info.display_skipped_blits);
		draw_string_set_color(global_real_argb_red);
		rasterizer_draw_string(&bounds, NULL, &cursor, height_adjust, bink_string);
	}
}

static bool bink_query_analog_controller_buttons(void)
{
	bool button_down = false;
	char gamepad_index;

	for (gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		gamepad_state const *state = input_get_gamepad_state(gamepad_index);

		if (state)
		{
			if (state->button_frames[_gamepad_binary_button_start] == 1)
			{
				button_down = true;
			}
			else if (state->button_frames[_gamepad_binary_button_back] == 1)
			{
				button_down = true;
			}
			else
			{
				short button_index;

				for (button_index = 0; button_index < NUMBER_OF_GAMEPAD_ANALOG_BUTTONS; button_index++)
				{
					if (state->button_frames[button_index] == 1)
					{
						button_down = true;
						break;
					}
				}
			}
		}

		if (button_down)
		{
			break;
		}
	}

	return button_down;
}

void play_bink_movie(char const *name)
{
	char full_path[256];

	sprintf(full_path, "d:\\bink\\%s.bik", name);
	bink_playback_start(full_path, FLAG(_bink_playback_prevent_events_to_ui_bit) | FLAG(_bink_playback_dont_render_ui_bit) | FLAG(_bink_playback_return_to_main_menu_when_finished_bit));
}

#else

/* ---------- code */

void bink_playback_initialize(void)
{
}

void bink_playback_dispose(void)
{
}

bool bink_playback_active(void)
{
	return false;
}

bool bink_playback_ui_rendering_inhibited(void)
{
	return false;
}

void bink_playback_update(void)
{
}

void bink_playback_render(void)
{
}

void bink_playback_start(char const *full_pathname, unsigned long flags)
{
}

bool bink_playback_in_progress(void)
{
	return false;
}

void bink_playback_stop(void)
{
}

void play_bink_movie(char const *name)
{
}

#endif
