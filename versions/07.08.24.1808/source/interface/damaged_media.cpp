/*
DAMAGED_MEDIA.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "input/input.h"
#include "interface/marketing_and_strategic_business_development.h"
#include "main/console.h"
#include "main/main.h"
#include "math/integer_math.h"
#include "memory/data_compress.h"
#ifdef _XBOX
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#endif

/* ---------- constants */

#define THIS_FILE "..\\interface\\damaged_media.cpp"

enum
{
#ifdef _XBOX
	k_damaged_media_malloc_line = 87,
	k_damaged_media_free_line = 218,
#else
	k_damaged_media_malloc_line = 87,
	k_damaged_media_free_line = 222,
#endif
	k_damaged_media_pixel_intensity_scale = 85
};

/* ---------- types */

struct s_damaged_media_bitmap
{
	long width;
	long height;
	unsigned long uncompressed_size;
	unsigned long compressed_size;
	byte const *compressed_data;
};

/* ---------- prototypes */

static bool damaged_media_get_language_bitmap(e_language language, s_damaged_media_bitmap *out_damaged_media_bitmap);
static void damaged_media_free_texture_memory(void *ptr, void *user_data);

/* ---------- globals */

static byte const k_damaged_media_bitmap_english[] =
{
#include "generated/damaged_media_english.inl"
};

static byte const k_damaged_media_bitmap_japanese[] =
{
#include "generated/damaged_media_japanese.inl"
};

static byte const k_damaged_media_bitmap_german[] =
{
#include "generated/damaged_media_german.inl"
};

static byte const k_damaged_media_bitmap_french[] =
{
#include "generated/damaged_media_french.inl"
};

static byte const k_damaged_media_bitmap_spanish[] =
{
#include "generated/damaged_media_spanish.inl"
};

static byte const k_damaged_media_bitmap_italian[] =
{
#include "generated/damaged_media_italian.inl"
};

static byte const k_damaged_media_bitmap_korean[] =
{
#include "generated/damaged_media_korean.inl"
};

static byte const k_damaged_media_bitmap_traditional_chinese[] =
{
#include "generated/damaged_media_traditional_chinese.inl"
};

static long const k_damaged_media_bitmap_widths[k_language_count] =
{
	262, 262, 262, 262, 262, 262, 262, 262, 262
};

static long const k_damaged_media_bitmap_heights[k_language_count] =
{
	132, 132, 132, 132, 132, 132, 132, 132, 132
};

static unsigned long const k_damaged_media_bitmap_uncompressed_sizes[k_language_count] =
{
	34584, 34584, 34584, 34584, 34584, 34584, 34584, 34584, 34584
};

static unsigned long const k_damaged_media_bitmap_compressed_sizes[k_language_count] =
{
	1341, 2708, 1262, 1439, 1189, 1109, 1927, 2385, 1341
};

byte const *g_damaged_bitmap_compressed_datas[k_language_count] =
{
	k_damaged_media_bitmap_english,
	k_damaged_media_bitmap_japanese,
	k_damaged_media_bitmap_german,
	k_damaged_media_bitmap_french,
	k_damaged_media_bitmap_spanish,
	k_damaged_media_bitmap_italian,
	k_damaged_media_bitmap_korean,
	k_damaged_media_bitmap_traditional_chinese,
	k_damaged_media_bitmap_english
};

static e_language g_damaged_media_bitmap_language = _language_invalid;
static bool g_damaged_media_error_occurred = false;
static byte *g_damaged_media_bitmap_pixel_data = NULL;

/* ---------- public code */

void damaged_media_halt_and_display_error(void)
{
	error(_error_silent, "displaying fatal media error");
	g_damaged_media_error_occurred = true;
	main_halt_and_display_errors();
}

void damaged_media_update(void)
{
	if (g_damaged_media_error_occurred)
	{
		static e_language current_language = get_current_language();

		if (g_damaged_media_bitmap_pixel_data && g_damaged_media_bitmap_language != current_language)
		{
			damaged_media_free_texture_memory(g_damaged_media_bitmap_pixel_data, NULL);
		}

		g_damaged_media_bitmap_language = current_language;

		if (!g_damaged_media_bitmap_pixel_data)
		{
			s_damaged_media_bitmap damaged_media_bitmap;

			if (damaged_media_get_language_bitmap(g_damaged_media_bitmap_language, &damaged_media_bitmap))
			{
				unsigned long const scratch_size = k_data_decompression_scratch_size;

				match_assert(THIS_FILE, 78, damaged_media_bitmap.uncompressed_size+scratch_size >= damaged_media_bitmap.uncompressed_size);

				while (!g_damaged_media_bitmap_pixel_data)
				{
					g_damaged_media_bitmap_pixel_data = (byte *)texture_cache_malloc(
						damaged_media_bitmap.uncompressed_size + scratch_size,
						_texture_cache_allocation_most_reliable,
						THIS_FILE,
						k_damaged_media_malloc_line,
						NULL,
						NULL,
						damaged_media_free_texture_memory);
				}

				void *scratch_buffer = g_damaged_media_bitmap_pixel_data + damaged_media_bitmap.uncompressed_size;
				unsigned long decompressed_size;
				if (runtime_data_decompress(
					damaged_media_bitmap.compressed_data,
					damaged_media_bitmap.compressed_size,
					g_damaged_media_bitmap_pixel_data,
					&decompressed_size,
					damaged_media_bitmap.uncompressed_size,
					scratch_size,
					scratch_buffer))
				{
				}
				else
				{
					damaged_media_free_texture_memory(g_damaged_media_bitmap_pixel_data, NULL);
				}
			}
		}

		bool launch_dashboard = false;
		e_gamepad_button const k_buttons[] =
		{
			_gamepad_analog_button_a,
			_gamepad_binary_button_start
		};

		for (unsigned long i = 0; i < NUMBEROF(k_buttons); i++)
		{
			if (input_any_controller_button_down(k_buttons[i]))
			{
				launch_dashboard = true;
			}
		}

		if (launch_dashboard)
		{
#ifdef _XBOX
			xbox_dashboard_launch(_dashboard_launch_main_menu);
#endif
		}
	}
}

void damaged_media_render(void)
{
	if (g_damaged_media_error_occurred)
	{
#ifdef _XBOX
		s_damaged_media_bitmap damaged_media_bitmap;

		if (g_damaged_media_bitmap_pixel_data &&
			damaged_media_get_language_bitmap(g_damaged_media_bitmap_language, &damaged_media_bitmap))
		{
			rectangle2d bounds;

			bounds.x0 = (short)((640 - damaged_media_bitmap.width) / 2);
			bounds.x1 = (short)(bounds.x0 + damaged_media_bitmap.width);
			bounds.y0 = (short)((480 - damaged_media_bitmap.height) / 2);
			bounds.y1 = (short)(bounds.y0 + damaged_media_bitmap.height);
			rasterizer_set_dirty_message(&bounds, g_damaged_media_bitmap_pixel_data, k_damaged_media_pixel_intensity_scale);
		}
		else
		{
			rectangle2d empty_bounds = {};

			rasterizer_set_dirty_message(&empty_bounds, NULL, k_damaged_media_pixel_intensity_scale);
		}
#else
		status_printf("1 ");
		status_printf("2 ");
		status_printf("3 ");
		status_printf("4 ");
		status_printf("5 ");
		status_printf("6 ");
		status_printf("7 PLACEHOLDER YOUR DISK IS DIRTY OR DAMAGED");
		status_printf("8 PRESS A TO BOOT TO THE DASH");
		status_printf("8 ");
		status_printf("9 ");
#endif
	}
}

void damaged_media_clear_error(void)
{
	g_damaged_media_error_occurred = false;
	if (g_damaged_media_bitmap_pixel_data)
	{
		damaged_media_free_texture_memory(g_damaged_media_bitmap_pixel_data, NULL);
	}
}

/* ---------- private code */

static bool damaged_media_get_language_bitmap(e_language language, s_damaged_media_bitmap *out_damaged_media_bitmap)
{
	match_assert(THIS_FILE, 194, out_damaged_media_bitmap);

	if (language != NONE && IN_RANGE(language, 0, k_language_count - 1))
	{
		out_damaged_media_bitmap->width = k_damaged_media_bitmap_widths[language];
		out_damaged_media_bitmap->height = k_damaged_media_bitmap_heights[language];
		out_damaged_media_bitmap->uncompressed_size = k_damaged_media_bitmap_uncompressed_sizes[language];
		out_damaged_media_bitmap->compressed_size = k_damaged_media_bitmap_compressed_sizes[language];
		out_damaged_media_bitmap->compressed_data = g_damaged_bitmap_compressed_datas[language];
	}

	return language != NONE && IN_RANGE(language, 0, k_language_count - 1);
}

static void damaged_media_free_texture_memory(void *ptr, void *user_data)
{
	match_assert(THIS_FILE, 213, ptr==g_damaged_media_bitmap_pixel_data);

	if (ptr == g_damaged_media_bitmap_pixel_data)
	{
#ifdef _XBOX
		rectangle2d empty_bounds = {};

		rasterizer_set_dirty_message(&empty_bounds, NULL, k_damaged_media_pixel_intensity_scale);
#endif
		texture_cache_free(
			g_damaged_media_bitmap_pixel_data,
			THIS_FILE,
			k_damaged_media_free_line);
		g_damaged_media_bitmap_pixel_data = NULL;
		g_damaged_media_bitmap_language = _language_invalid;
	}
}
