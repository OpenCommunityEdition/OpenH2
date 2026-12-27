/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"

#ifdef _XBOX

#include "bink/bink_sdk.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "hs/hs.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/attract_mode.h"
#include "interface/interface.h"
#include "main/loading.h"
#include "main/main.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_bink.h"
#include "shaders/shader_definitions.h"
#include "sound/sound_dsound_xbox.h"
#include "text/draw_string.h"

/* ---------- constants */

enum
{
	k_maximum_bink_pointer_blocks = 16,
	k_bink_memory_pool_size = 4 * MEG,
	k_bink_memory_pool_extra_size = 16 * MEG,
	k_bink_texture_header_size = 32,
	k_bink_surface_type_count = 7,

	/* In kilobytes. */
	k_bink_stolen_memory_tolerance = 32
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\source\\bink\\bink_playback.cpp"

/* ---------- types */

struct _bink_globals
{
	bool initialized;
	bool temporary_throttle_set;
	bool time_to_decompress_next_frame;
	bool map_load_complete;
	bool movie_finished;
	unsigned long playback_flags;
	HBINK bink;
	short bink_frame_width;
	short bink_frame_height;
	long surface_type;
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
static void bink_get_memory_available(char const *message, bool reset);
static void bink_playback_terminate(void);
static void bink_texture_cache_terminate(void *user_data, void *base_address);
static void bink_free_texture_cache(void);
static void *bink_alloc_permanent(unsigned long size_in_bytes, unsigned long alignment_in_bytes);
static bool is_all_bink_memory_free(void);
static void *RADLINK bink_alloc(unsigned int size_in_bytes);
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
bool debug_bink;
static long bink_pointer_count;
static bitmap_data bink_bitmap;

/* ---------- code */

void bink_playback_initialize(void)
{
	csmemset(&bink_globals, 0, sizeof(bink_globals));
	BinkSetMemory(bink_alloc, bink_free);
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

void bink_playback_prepare_for_game_state_load(long game_state_flags)
{
	bink_playback_terminate();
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
			if (!TEST_FLAG(bink_globals.playback_flags, _bink_playback_mask_loading_times_bit) || bink_globals.map_load_complete)
			{
				stop_playback = bink_query_analog_controller_buttons();
			}
		}

		if (stop_playback || bink_globals.movie_finished)
		{
			bink_playback_stop();
		}

		if ((!bink_globals.bink || bink_globals.bink->FrameNum == bink_globals.bink->Frames) &&
			!TEST_FLAG(bink_globals.playback_flags, _bink_playback_loop_bit))
		{
			bink_globals.movie_finished = true;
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

void bink_notify_load_masking_complete(void)
{
	input_abstraction_reset_controller_detection_timer();
	input_update();
	bink_globals.map_load_complete = true;
}

void bink_playback_start(char const *full_pathname, unsigned long flags)
{
	long supported_surface_types[k_bink_surface_type_count] =
	{
		BINKSURFACE32,
		BINKSURFACE32A,
		BINKSURFACE555,
		BINKSURFACE565,
		BINKSURFACE5551,
		BINKSURFACE4444
	};
	long bitmap_formats[k_bink_surface_type_count] =
	{
		_bitmap_format_x8r8g8b8,
		_bitmap_format_a8r8g8b8,
		NONE,
		_bitmap_format_r5g6b5,
		_bitmap_format_a1r5g5b5,
		_bitmap_format_a4r4g4b4
	};

	bink_get_memory_available("entering bink code...", true);

	if (bink_globals.initialized && (main_loading_is_idle() || TEST_FLAG(flags, _bink_playback_mask_loading_times_bit)))
	{
		long const surface_type_index = 0;
		IDirectSound *dsound;

		match_vassert(THIS_FILE, 386, !bink_globals.bink, "there is already a bink movie being played");

		bink_globals.movie_finished = false;
		bink_globals.map_load_complete = TEST_FLAG(flags, _bink_playback_starting_before_a_map_load_bit) ? false : main_loading_is_idle();

		bink_globals.memory_pool_size = TEST_FLAG(flags, _bink_playback_mask_loading_times_bit) ? k_bink_memory_pool_size + k_bink_memory_pool_extra_size : k_bink_memory_pool_size;
		match_assert(THIS_FILE, 396, 0 == (bink_globals.memory_pool_size % k_physical_memory_page_size));
		bink_globals.memory_pool_offset = 0;
		bink_globals.memory_pool_base = NULL;
		bink_globals.memory_pool_base = texture_cache_malloc(bink_globals.memory_pool_size, _texture_cache_allocation_more_reliable, THIS_FILE, 394, NULL, NULL, bink_texture_cache_terminate);

		if (bink_globals.memory_pool_base)
		{
			bool success;

			XPhysicalProtect(bink_globals.memory_pool_base, bink_globals.memory_pool_size, PAGE_READONLY);

			bink_get_memory_available("begin BinkOpen", false);
			dsound = dsound_get();
			success = false;
			if (dsound)
			{
				bink_get_memory_available("begin BinkSoundUseDirectSound", false);
				if (BinkSoundUseDirectSound(dsound))
				{
					success = true;
				}
				bink_get_memory_available("end BinkSoundUseDirectSound", false);
			}
			if (!success)
			{
				error(_error_silent, "BINK: no DirectSound for bink");
			}

			if (TEST_FLAG(flags, _bink_playback_mask_loading_times_bit))
			{
				bink_globals.bink = BinkOpen(full_pathname, BINKNOTHREADEDIO | BINKPRELOADALL);
			}
			else
			{
				bink_globals.bink = BinkOpen(full_pathname, 0);
			}
			bink_get_memory_available("end BinkOpen", false);

			if (bink_globals.bink)
			{
				if (platform_sound_surround_sound_enabled())
				{
					unsigned long mix_bins[] = { DSMIXBIN_FRONT_LEFT, DSMIXBIN_FRONT_RIGHT, DSMIXBIN_BACK_LEFT, DSMIXBIN_BACK_RIGHT };
					long volumes[] = { 32768, 32768, 21618, 21618 };

					BinkSetMixBins(bink_globals.bink, 0, mix_bins, NUMBEROF(mix_bins));
					BinkSetMixBinVolumes(bink_globals.bink, 0, mix_bins, volumes, NUMBEROF(mix_bins));
				}
				else
				{
					unsigned long mix_bins[2];
					long volumes[2];

					mix_bins[0] = DSMIXBIN_FRONT_LEFT;
					volumes[0] = 32768;
					mix_bins[1] = DSMIXBIN_FRONT_RIGHT;
					volumes[1] = 32768;
					BinkSetMixBins(bink_globals.bink, 0, mix_bins, NUMBEROF(mix_bins));
					BinkSetMixBinVolumes(bink_globals.bink, 0, mix_bins, volumes, NUMBEROF(mix_bins));
				}

				bink_globals.bink_frame_width = (short)bink_globals.bink->Width;
				bink_globals.bink_frame_height = (short)bink_globals.bink->Height;
				bink_globals.surface_type = supported_surface_types[surface_type_index];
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
						match_assert(THIS_FILE, 507, frame_memory_size);
						match_assert(THIS_FILE, 508, frame_memory);

						bink_get_memory_available("begin XPhysicalProtect", false);
						XPhysicalProtect((void *)frame_memory, frame_memory_size, PAGE_READWRITE | PAGE_WRITECOMBINE);
						bink_get_memory_available("end XPhysicalProtect", false);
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

					bink_bitmap.signature = k_bitmap_signature;
					bink_bitmap.width = bink_globals.bink_frame_width;
					bink_bitmap.height = bink_globals.bink_frame_height;
					bink_bitmap.depth = 1;
					bink_bitmap.type = _bitmap_type_2d;
					bink_bitmap.format = (short)bitmap_formats[surface_type_index];
					bink_bitmap.flags = FLAG(_bitmap_linear_bit);
					bink_bitmap.pixels_size[0] = bitmap_format_get_bits_per_pixel(bink_bitmap.format) * bink_bitmap.width * bink_bitmap.height / CHAR_BITS;
					bink_bitmap.tag_index = NONE;
					bink_bitmap.cache_block_index[0] = NONE;
					bink_bitmap.hardware_format = (void *)bink_globals.texture;
					bink_bitmap.base_address = (void *)NONE;
					bink_globals.screen_geometry_parameters.map[0] = &bink_bitmap;

					bink_globals.playback_flags = flags;
					if (TEST_FLAG(bink_globals.playback_flags, _bink_playback_prevent_events_to_ui_bit))
					{
						bink_get_memory_available("begin event_manager", false);
						bink_get_memory_available("end event_manager", false);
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
					error(_error_silent, "BINK: failed to allocate video frame");
					bink_free_texture_cache();
				}
			}
			else
			{
				error(_error_delayed, "BINK: failed to open bink file '%s'", full_pathname);
				bink_free_texture_cache();
			}
		}
		else
		{
			error(_error_silent, "BINK: failed to steal %d bytes from the texture cache", bink_globals.memory_pool_size);
			bink_free_texture_cache();
		}
	}
}

/* The message says where in the code this is, for a debugger. */
static void bink_get_memory_available(char const *message, bool reset)
{
	MEMORYSTATUS status;

	csmemset(&status, 0, sizeof(status));
	status.dwLength = sizeof(status);
	GlobalMemoryStatus(&status);

	if (reset)
	{
		bink_memory_available = status.dwAvailPhys >> 10;
	}

	if (bink_memory_available - (long)status.dwAvailPhys / 1024 > k_bink_stolen_memory_tolerance)
	{
		match_vwarn(THIS_FILE, 189, (long)status.dwAvailPhys / 1024 == bink_memory_available,
			csnzprintf(temporary, sizeof(temporary), "### bink just stole %dkb", bink_memory_available - (long)status.dwAvailPhys / 1024));
	}

	bink_memory_available = status.dwAvailPhys >> 10;
}

bool bink_playback_in_progress(void)
{
	return bink_globals.bink != NULL;
}

long bink_playback_time_left_hs_ticks(void)
{
	long hs_ticks_left = 0;

	if (bink_globals.bink)
	{
		long frames_left = bink_globals.bink->Frames - bink_globals.bink->FrameNum;
		long total_play_time_milliseconds = 1000 * bink_globals.bink->Frames * bink_globals.bink->FrameRateDiv / bink_globals.bink->FrameRate;
		long milliseconds_left = total_play_time_milliseconds * frames_left / MAX(bink_globals.bink->Frames, 1);

		hs_ticks_left = hs_seconds_to_ticks(milliseconds_left / 1000.0f);
		hs_ticks_left = MAX(hs_ticks_left, 0);
	}

	return hs_ticks_left;
}

static void bink_playback_terminate(void)
{
	if (bink_globals.initialized)
	{
		if (bink_globals.bink)
		{
			BinkClose(bink_globals.bink);
			bink_globals.bink = NULL;
		}

		bink_free_texture_cache();

		if (bink_globals.temporary_throttle_set)
		{
			bink_globals.temporary_throttle_set = false;
			main_time_remove_temporary_throttle();
		}
	}
}

void bink_playback_stop(void)
{
	if (bink_globals.initialized)
	{
		if (TEST_FLAG(bink_globals.playback_flags, _bink_playback_prevent_events_to_ui_bit))
		{
			/* The event manager used to be told here to stop suppressing events. */
		}

		bink_playback_terminate();

		if (TEST_FLAG(bink_globals.playback_flags, _bink_playback_return_to_main_menu_when_finished_bit))
		{
			main_menu_launch();
		}

		bink_globals.playback_flags = 0;
		attract_mode_reset_timer();
	}
}

void bink_playback_stop_due_to_input_device_change(void)
{
	if (bink_globals.initialized &&
		!TEST_FLAG(bink_globals.playback_flags, _bink_playback_mask_loading_times_bit) &&
		!TEST_FLAG(bink_globals.playback_flags, _bink_playback_outro_bit))
	{
		bink_playback_stop();
	}
}

/* The texture cache wants its memory back. */
static void bink_texture_cache_terminate(void *user_data, void *base_address)
{
	bink_playback_terminate();
}

static void bink_free_texture_cache(void)
{
	if (bink_globals.initialized && bink_globals.memory_pool_base)
	{
		match_vassert(THIS_FILE, 646, is_all_bink_memory_free(), "we released the texture cache but we still had memory allocated");
		texture_cache_free(bink_globals.memory_pool_base, THIS_FILE, 648);
		bink_globals.texture = bink_globals.memory_pool_base = NULL;
		bink_globals.memory_pool_size = 0;
	}
}

static void *bink_alloc_permanent(unsigned long size_in_bytes, unsigned long alignment_in_bytes)
{
	char *pointer = (char *)bink_globals.memory_pool_base + bink_globals.memory_pool_size - size_in_bytes;

	if (alignment_in_bytes && ((unsigned long)pointer & (alignment_in_bytes - 1)))
	{
		match_assert(THIS_FILE, 716, alignment_in_bytes>0 && (alignment_in_bytes&(alignment_in_bytes-1))==0);
		size_in_bytes += (alignment_in_bytes - (unsigned long)pointer) & (alignment_in_bytes - 1);
		pointer -= (alignment_in_bytes - (unsigned long)pointer) & (alignment_in_bytes - 1);
	}

	match_assert(THIS_FILE, 722, size_in_bytes>0);
	match_assert(THIS_FILE, 723, bink_globals.memory_pool_size>=size_in_bytes);
	match_assert(THIS_FILE, 724, bink_globals.memory_pool_base);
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

static void *RADLINK bink_alloc(unsigned int size_in_bytes)
{
	char *pointer = NULL;
	bool fail_to_allocate;

	bink_get_memory_available("begin bink_alloc", false);

	if (bink_pointer_count > 0 && !bink_pointer_list[0])
	{
		match_vassert(THIS_FILE, 715, is_all_bink_memory_free(), "### FATAL_ERROR bink just confused the hell out of me (1)");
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
		match_vassert(THIS_FILE, 739, false, "bink memory allocation should not fail");
		error(_error_log, "BINK: ALLOCATION FAILED");
	}
	else
	{
		pointer = (char *)bink_globals.memory_pool_base + bink_globals.memory_pool_offset;
		bink_globals.memory_pool_offset += size_in_bytes;
		XPhysicalProtect(pointer, size_in_bytes, PAGE_READWRITE);
		match_vassert(THIS_FILE, 755, bink_globals.memory_pool_offset <= bink_globals.memory_pool_size,
			csnzprintf(temporary, sizeof(temporary), "### FATAL_ERROR bink needs more memory (requested %d bytes over the %d-byte limit)",
				bink_globals.memory_pool_offset - bink_globals.memory_pool_size, bink_globals.memory_pool_size));
		match_vassert(THIS_FILE, 756, bink_pointer_count < k_maximum_bink_pointer_blocks, "### FATAL_ERROR bink needs more pointer blocks");
		bink_pointer_list[bink_pointer_count++] = pointer;

		bink_get_memory_available("end bink_alloc", false);

		{
			long guard_bytes = 3 * k_physical_memory_page_size;

			match_assert(THIS_FILE, 821, bink_globals.memory_pool_offset < bink_globals.memory_pool_size);
			bink_globals.memory_pool_offset += guard_bytes;
			bink_globals.memory_pool_offset = MIN(bink_globals.memory_pool_offset, bink_globals.memory_pool_size);
		}
	}

	return pointer;
}

static void RADLINK bink_free(void *pointer)
{
	long pointer_index;

	bink_get_memory_available("begin bink_free", false);

	for (pointer_index = 0; pointer_index < bink_pointer_count; pointer_index++)
	{
		if (bink_pointer_list[pointer_index] == pointer)
		{
			bink_pointer_list[pointer_index] = NULL;
			break;
		}
	}
	match_vassert(THIS_FILE, 847, pointer_index < bink_pointer_count, "### FATAL_ERROR bink just confused the hell out of me (2)");

	bink_get_memory_available("end bink_free", false);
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

		rasterizer_text_begin(&bink_globals.screen_geometry_parameters);
		rasterizer_text_draw_character(vertices);
		rasterizer_text_end();
	}

	if (debug_bink)
	{
		c_static_string<4096> bink_string;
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
		bink_string.print("FramesTime=|t%.02f|nFrameVideoDecompTime=|t%.02f|nFrameAudioDecompTime=|t%.02f|nFrameReadTime=|t%.02f|nFrameIdleReadTime=|t%.02f|nFrameThreadReadTime=|t%.02f|nFramesBlitTime=|t%.02f|n|nFrames=|t%d",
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
		interface_set_bitmap_text_draw_mode(_terminal_font, _text_style_plain, _text_justification_left, 0, 5, 0);
		draw_string_set_color(global_real_argb_green);
		draw_string_set_tab_stops(tab_stops, tab_stop_count);
		rasterizer_draw_string(&bounds, NULL, &cursor, height_adjust, bink_string.get_string());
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

		bink_string.print("SkippedFrames=|t%d (%d)|nSkippedBlits=|t%d|n",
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
	e_gamepad_button buttons[] =
	{
		_gamepad_analog_button_a,
		_gamepad_analog_button_b,
		_gamepad_analog_button_x,
		_gamepad_analog_button_y,
		_gamepad_analog_button_black,
		_gamepad_analog_button_white,
		_gamepad_analog_button_left_trigger,
		_gamepad_analog_button_right_trigger,
		_gamepad_binary_button_start,
		_gamepad_binary_button_back
	};

	for (long button_index = 0; button_index < NUMBEROF(buttons); button_index++)
	{
		if (input_any_controller_button_down(buttons[button_index]))
		{
			button_down = true;
			break;
		}
	}

	return button_down;
}

void play_credits_movie(void)
{
	c_static_string<256> fullpath;

	if (attract_mode_get_built_in_movie_path(_bink_outro_movie, &fullpath))
	{
		bink_playback_start(fullpath, FLAG(_bink_playback_prevent_events_to_ui_bit) | FLAG(_bink_playback_dont_render_ui_bit) | FLAG(_bink_playback_outro_bit));
	}
}

void play_bink_movie(char const *name)
{
	c_static_string<256> fullpath;

	if (attract_mode_get_movie_path(name, &fullpath))
	{
		bink_playback_start(fullpath, FLAG(_bink_playback_button_click_stops_movie_bit) | FLAG(_bink_playback_prevent_events_to_ui_bit) | FLAG(_bink_playback_dont_render_ui_bit));
	}
}

#else // !_XBOX

/* the programs for Windows play no movies */

/* ---------- globals */

bool debug_bink;

/* ---------- public code */

void bink_playback_initialize(void)
{
}

void bink_playback_dispose(void)
{
}

void bink_playback_prepare_for_game_state_load(long game_state_flags)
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

long bink_playback_time_left_hs_ticks(void)
{
	return 0;
}

void bink_playback_stop(void)
{
}

void bink_notify_load_masking_complete(void)
{
}

void play_credits_movie(void)
{
}

void play_bink_movie(char const *name)
{
}

void bink_playback_stop_due_to_input_device_change(void)
{
}

#endif // !_XBOX
