/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "shaders/shader_definitions.h"
#include "text/draw_string.h"
#include "text/font_group.h"

/* ---------- constants */

enum
{
	MAXIMUM_HARDWARE_CHARACTERS = 256,
	MAXIMUM_HARDWARE_CHARACTER_MASK = MAXIMUM_HARDWARE_CHARACTERS - 1,
	HARDWARE_CHARACTER_CACHE_BITMAP_WIDTH = 128,
	HARDWARE_CHARACTER_CACHE_BITMAP_HEIGHT = 128,
	k_maximum_unicode_string_length = 2048,
	k_maximum_character_pixels_size = 8192
};

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_text.cpp"

/* ---------- types */

struct hardware_character
{
	font_hardware_hook *character;
	short x0;
	short y0;
};

struct hardware_character_cache_globals
{
	bool initialized;
	short read_index;
	short write_index;
	short x0;
	short y0;
	short maximum_character_height;
	bitmap_data *bitmap;
	hardware_character characters[MAXIMUM_HARDWARE_CHARACTERS];
};

/* ---------- prototypes */

static __inline void lock_rasterizer_text_data(void);
static __inline void unlock_rasterizer_text_data(void);
static void rasterizer_draw_character(parse_string_state *parse_state, font_header *font_header, font_character *font_character, unsigned long color, unsigned long shadow_color, short x0, short y0, short x, short y, short dx, short dy, real scale);
static void rasterizer_draw_character_internal(font_hardware_hook *hardware_hook, real_point2d origin, unsigned long color, long x, long y, long dx, long dy, real scale);
static bitmap_data *hardware_character_cache_get_bitmap(void);
static void hardware_character_cache_get_origin(short hardware_character_index, short *x0, short *y0);
static void flush_hardware_character(hardware_character *hardware_character);
static void cache_hardware_format_character(font_header *font_header, font_character *font_character);

/* ---------- globals */

static hardware_character_cache_globals hardware_character_cache;
static short magic_number = 12;

/* ---------- code */

static __inline void lock_rasterizer_text_data(void)
{
}

static __inline void unlock_rasterizer_text_data(void)
{
}

bool rasterizer_text_cache_initialize(void)
{
	bool success = true;
	bitmap_data *bitmap;

	match_assert(THIS_FILE, 118, !hardware_character_cache.initialized);

	bitmap = bitmap_2d_new(HARDWARE_CHARACTER_CACHE_BITMAP_WIDTH, HARDWARE_CHARACTER_CACHE_BITMAP_HEIGHT, 0, _bitmap_format_a4r4g4b4);
	if (bitmap)
	{
		csmemset(&hardware_character_cache, 0, sizeof(hardware_character_cache));
		if (rasterizer_bitmap_new(bitmap))
		{
			hardware_character_cache.bitmap = bitmap;
			hardware_character_cache.initialized = true;
		}
		else
		{
			error(_error_silent, "### ERROR failed to initialize hardware text cache");
			success = false;
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to initialize hardware text cache");
		success = false;
	}
	unlock_rasterizer_text_data();

	return success;
}

void rasterizer_draw_string(rectangle2d const *bounds, rectangle2d const *clip, point2d *cursor_reference, short height_adjust, char const *string)
{
	rasterizer_draw_string(bounds, clip, cursor_reference, height_adjust, string, NULL);
}

void rasterizer_draw_string(rectangle2d const *bounds, rectangle2d const *clip, point2d *cursor_reference, short height_adjust, char const *string, real_rgb_color const *color)
{
	wchar_t unicode_string[k_maximum_unicode_string_length];

	string_to_unicode_string(string, unicode_string, NUMBEROF(unicode_string));
	rasterizer_draw_unicode_string(bounds, clip, cursor_reference, height_adjust, unicode_string, color);
}

void rasterizer_draw_unicode_string(rectangle2d const *bounds, rectangle2d const *clip, point2d *cursor_reference, short height_adjust, wchar_t const *string)
{
	rasterizer_draw_unicode_string_scaled(bounds, clip, cursor_reference, height_adjust, string, 1.0f, NULL, NULL);
}

void rasterizer_draw_unicode_string(rectangle2d const *bounds, rectangle2d const *clip, point2d *cursor_reference, short height_adjust, wchar_t const *string, real_rgb_color const *color)
{
	rasterizer_draw_unicode_string_scaled(bounds, clip, cursor_reference, height_adjust, string, 1.0f, color, NULL);
}

void rasterizer_draw_unicode_string_scaled(rectangle2d const *bounds, rectangle2d const *clip, point2d *cursor_reference, short height_adjust, wchar_t const *string, real scale, real_rgb_color const *color, real_rgb_color const *shadow_color)
{
	bool success = true;

	lock_rasterizer_text_data();
	if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary)
	{
		rasterizer_dynamic_screen_geometry_parameters parameters;
		rectangle2d adjusted_bounds;
		rectangle2d clipped_bounds;
		bitmap_data *bitmap;

		magic_number++;
		match_assert(THIS_FILE, 226, string);

		bitmap = hardware_character_cache_get_bitmap();
		if (bitmap && string[0])
		{
			if (!bounds)
			{
				adjusted_bounds = render.camera.window_bounds;
				offset_rectangle2d(&adjusted_bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
			}
			else
			{
				adjusted_bounds = *bounds;
			}

			if (!clip)
			{
				clipped_bounds = render.camera.viewport_bounds;
				offset_rectangle2d(&clipped_bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
			}
			else
			{
				set_rectangle2d(&clipped_bounds,
					FLOOR(clip->x0, 0),
					FLOOR(clip->y0, 0),
					MIN(render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0, clip->x1),
					MIN(render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0, clip->y1));
			}

			csmemset(&parameters, 0, sizeof(parameters));
			parameters.map_texture_scale[0].i = 1.0f / bitmap->width;
			parameters.map_texture_scale[0].j = 1.0f / bitmap->height;
			parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
			parameters.meter_parameters = NULL;
			parameters.point_sampled = false;
			parameters.framebuffer_blend_function = _shader_framebuffer_blend_function_alpha_blend;
			parameters.map[0] = bitmap;
			if (color)
			{
				parameters.map_tint[0][0] = color;
			}
			if (shadow_color)
			{
				parameters.map_tint[0][1] = shadow_color;
			}

			rasterizer_text_begin(&parameters);
			draw_unicode_string(rasterizer_draw_character, &adjusted_bounds, cursor_reference, &clipped_bounds, height_adjust, scale, string);
			rasterizer_text_end();
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_draw_unicode_string failed");
	}
	unlock_rasterizer_text_data();
}

void rasterizer_text_cache_flush(void)
{
	lock_rasterizer_text_data();
	if (hardware_character_cache.initialized)
	{
		short hardware_character_index;

		for (hardware_character_index = 0; hardware_character_index < MAXIMUM_HARDWARE_CHARACTERS; hardware_character_index++)
		{
			if (hardware_character_cache.characters[hardware_character_index].character)
			{
				hardware_character_cache.characters[hardware_character_index].character->hardware_character_index = NONE;
			}
			hardware_character_cache.characters[hardware_character_index].character = NULL;
		}
	}
	unlock_rasterizer_text_data();
}

void rasterizer_text_cache_dispose(void)
{
	lock_rasterizer_text_data();
	if (hardware_character_cache.initialized)
	{
		rasterizer_text_cache_flush();
		bitmap_delete(hardware_character_cache.bitmap);
		hardware_character_cache.initialized = false;
	}
	unlock_rasterizer_text_data();
}

/* ---------- private code */

static void rasterizer_draw_character(parse_string_state *parse_state, font_header *font_header, font_character *font_character, unsigned long color, unsigned long shadow_color, short x0, short y0, short x, short y, short dx, short dy, real scale)
{
	font_hardware_hook *hardware_hook = font_character_get_hardware_hook(font_character);

	cache_hardware_format_character(font_header, font_character);
	if (hardware_hook->hardware_character_index != NONE)
	{
		real shadow_offset_x = scale;
		real shadow_offset_y = scale;
		bool shadow = (shadow_color >> 24) > 0;

		for (;;)
		{
			real_point2d origin;

			origin.x = x0 + (shadow ? shadow_offset_x : 0.0f);
			origin.y = y0 + (shadow ? shadow_offset_y : 0.0f);
			rasterizer_draw_character_internal(hardware_hook, origin, shadow ? shadow_color : color, x, y, dx, dy, scale);

			if (shadow)
			{
				shadow = false;
			}
			else
			{
				break;
			}
		}
	}
}

static void rasterizer_draw_character_internal(font_hardware_hook *hardware_hook, real_point2d origin, unsigned long color, long x, long y, long dx, long dy, real scale)
{
	short cache_bitmap_x0;
	short cache_bitmap_y0;
	dynamic_screen_vertex vertices[4];

	hardware_character_cache_get_origin((short)hardware_hook->hardware_character_index, &cache_bitmap_x0, &cache_bitmap_y0);
	cache_bitmap_x0 += x;
	cache_bitmap_y0 += y;
	vertices[0].color = vertices[1].color = vertices[2].color = vertices[3].color = color;
	vertices[0].position.x = vertices[3].position.x = origin.x;
	vertices[1].position.x = vertices[2].position.x = origin.x + dx * scale;
	vertices[0].position.y = vertices[1].position.y = origin.y;
	vertices[2].position.y = vertices[3].position.y = origin.y + dy * scale;
	vertices[0].texcoord.u = vertices[3].texcoord.u = cache_bitmap_x0;
	vertices[1].texcoord.u = vertices[2].texcoord.u = cache_bitmap_x0 + dx;
	vertices[0].texcoord.v = vertices[1].texcoord.v = cache_bitmap_y0;
	vertices[2].texcoord.v = vertices[3].texcoord.v = cache_bitmap_y0 + dy;
	rasterizer_text_draw_character(vertices);
}

static bitmap_data *hardware_character_cache_get_bitmap(void)
{
	return hardware_character_cache.initialized ? hardware_character_cache.bitmap : NULL;
}

static void hardware_character_cache_get_origin(short hardware_character_index, short *x0, short *y0)
{
	hardware_character *hardware_character = &hardware_character_cache.characters[hardware_character_index];

	match_assert(THIS_FILE, 441, hardware_character_cache.initialized);
	match_assert(THIS_FILE, 442, hardware_character_index>=0 && hardware_character_index<MAXIMUM_HARDWARE_CHARACTERS);
	match_assert(THIS_FILE, 443, x0 && y0);

	*x0 = hardware_character->x0;
	*y0 = hardware_character->y0;
}

static void flush_hardware_character(hardware_character *hardware_character)
{
	match_assert(THIS_FILE, 454, hardware_character);

	if (hardware_character->character)
	{
		hardware_character->character->hardware_character_index = NONE;
		hardware_character->character = NULL;
	}
}

static void cache_hardware_format_character(font_header *font_header, font_character *font_character)
{
	font_hardware_hook *hardware_hook = font_character_get_hardware_hook(font_character);
	bool cached = false;

	match_assert(THIS_FILE, 479, hardware_character_cache.initialized);

	if (hardware_hook->hardware_character_index != NONE)
	{
		match_assert(THIS_FILE, 483, hardware_hook->hardware_character_index>=0 && hardware_hook->hardware_character_index<MAXIMUM_HARDWARE_CHARACTERS);
		match_assert(THIS_FILE, 484, hardware_hook==hardware_character_cache.characters[hardware_hook->hardware_character_index].character);
		cached = true;
	}

	if (!cached)
	{
		match_assert(THIS_FILE, 491, font_character->bitmap_width<=HARDWARE_CHARACTER_CACHE_BITMAP_WIDTH);
		match_assert(THIS_FILE, 492, font_character->bitmap_height<=HARDWARE_CHARACTER_CACHE_BITMAP_HEIGHT);

		if (hardware_character_cache.x0 + font_character->bitmap_width > HARDWARE_CHARACTER_CACHE_BITMAP_WIDTH)
		{
			hardware_character_cache.x0 = 0;
			hardware_character_cache.y0 += hardware_character_cache.maximum_character_height;
			hardware_character_cache.maximum_character_height = 0;
		}

		if (hardware_character_cache.y0 + font_character->bitmap_height > HARDWARE_CHARACTER_CACHE_BITMAP_HEIGHT)
		{
			hardware_character_cache.y0 = 0;
			hardware_character_cache.x0 = hardware_character_cache.y0;
			hardware_character_cache.maximum_character_height = 0;

			for (; hardware_character_cache.read_index != hardware_character_cache.write_index; hardware_character_cache.read_index = (hardware_character_cache.read_index + 1) & MAXIMUM_HARDWARE_CHARACTER_MASK)
			{
				hardware_character *read_character = &hardware_character_cache.characters[hardware_character_cache.read_index];

				if (read_character->y0 > 0)
				{
					flush_hardware_character(read_character);
				}
				else
				{
					break;
				}
			}
		}

		if (font_character->bitmap_height > hardware_character_cache.maximum_character_height)
		{
			short y0 = hardware_character_cache.y0 + hardware_character_cache.maximum_character_height;
			short y1 = hardware_character_cache.y0 + font_character->bitmap_height;

			for (; hardware_character_cache.read_index != hardware_character_cache.write_index; hardware_character_cache.read_index = (hardware_character_cache.read_index + 1) & MAXIMUM_HARDWARE_CHARACTER_MASK)
			{
				hardware_character *read_character = &hardware_character_cache.characters[hardware_character_cache.read_index];

				if (read_character->y0 >= y0 && read_character->y0 < y1)
				{
					flush_hardware_character(read_character);
				}
				else
				{
					break;
				}
			}
			hardware_character_cache.maximum_character_height = font_character->bitmap_height;
		}

		{
			short next_write_index = (hardware_character_cache.write_index + 1) & MAXIMUM_HARDWARE_CHARACTER_MASK;

			if (next_write_index == hardware_character_cache.read_index)
			{
				hardware_character *read_character = &hardware_character_cache.characters[hardware_character_cache.read_index];

				flush_hardware_character(read_character);
				hardware_character_cache.read_index = (hardware_character_cache.read_index + 1) & MAXIMUM_HARDWARE_CHARACTER_MASK;
			}
		}

		{
			hardware_character *hardware_character = &hardware_character_cache.characters[hardware_character_cache.write_index];
			char character_buffer[k_maximum_character_pixels_size] = { 0 };
			long buffer_size;
			byte *pixels;
			short y;

			hardware_hook->hardware_character_index = hardware_character_cache.write_index;
			hardware_character->character = hardware_hook;
			hardware_character->x0 = hardware_character_cache.x0;
			hardware_character->y0 = hardware_character_cache.y0;

			buffer_size = sizeof(character_buffer);
			font_get_character_pixels(font_header, font_character, character_buffer, &buffer_size);
			match_vassert(THIS_FILE, 578, buffer_size>0, "failed to read character pixels from font pixels file");

			pixels = (byte *)character_buffer;
			for (y = 0; y < font_character->bitmap_height; y++)
			{
				word *destination = (word *)bitmap_2d_address(hardware_character_cache.bitmap, hardware_character->x0, (short)(hardware_character->y0 + y), 0);
				short x;

				for (x = 0; x < font_character->bitmap_width; x++)
				{
					*destination++ = (*pixels++ << 8) | 0x0fff;
				}
			}

			rasterizer_bitmap_changed(hardware_character_cache.bitmap);
			hardware_character_cache.x0 += font_character->bitmap_width;
			hardware_character_cache.write_index = (hardware_character_cache.write_index + 1) & MAXIMUM_HARDWARE_CHARACTER_MASK;
		}
	}
}
