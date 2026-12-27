#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/tiff_file.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#ifndef TAG_BUILD
#include "interface/new_hud.h"
#endif
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "shaders/shader_definitions.h"
#include "tag_files/files.h"
#include "text/draw_string.h"
#include "text/font_cache.h"
#include "text/font_group.h"
#include "text/host_font.h"
#include "text/unicode.h"
#undef memset

/* ---------- constants */

enum
{
	k_hardware_character_count = 1024,
	k_hardware_character_cache_bitmap_width = 512,
	k_hardware_character_cache_bitmap_height = 512,
	k_maximum_utf32_string_length = 8192
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_text.cpp"

/* the game draws text for the size of its window */
#ifdef TAG_BUILD
#define DEFAULT_TEXT_SCALE 1.0f
#else
#define DEFAULT_TEXT_SCALE new_hud_screen_scale
#endif

/* ---------- types */

struct s_hardware_character
{
	e_character_data_index character_data_index;
	short x0;
	short y0;
#ifdef DEBUG
	short x1;
	short y1;
#endif
};

struct s_hardware_character_cache_globals
{
	bool initialized;
	short read_index;
	short write_index;
	short x0;
	short y0;
	short maximum_character_height;
	bitmap_data *bitmap;
	c_static_array<s_hardware_character, k_hardware_character_count> hardware_character_data;
};

/* ---------- prototypes */

void rasterizer_draw_utf32_string(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, utf32 const *string, bool use_shader);
void rasterizer_draw_utf32_string(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, utf32 const *string, real_rgb_color const *color, bool use_shader);
void rasterizer_draw_utf32_string_scaled(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, utf32 const *string, real scale, real_rgb_color const *color, real_rgb_color const *shadow_color, bool use_shader);
void rasterizer_non_blocking_draw_wchar_string_lite(rectangle2d const *bounds, wchar_t const *string);
void rasterizer_non_blocking_draw_wchar_string_scaled(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, wchar_t const *string, real scale, real_rgb_color const *color, real_rgb_color const *shadow_color);
void dump_live_font(void);

static __inline void lock_rasterizer_text_data(void);
static __inline void unlock_rasterizer_text_data(void);
static void rasterizer_draw_character(s_parse_string_state *parse_state, e_font_id font, utf32 character, unsigned long color, unsigned long shadow_color, real screen_x, real screen_y, real bitmap_xoffset, real bitmap_yoffset, real bitmap_width, real bitmap_height, real scale, draw_character_permutation_proc permutation_proc, void *permutation_context);
static void rasterizer_draw_character_internal(s_hardware_character *hardware_character, long font_texture_index, real_point2d origin, unsigned long color, long x, long y, long dx, long dy, real scale, draw_character_permutation_proc permutation_proc, void *permutation_context);
static void cache_hardware_format_character(e_character_data_index character_data_index);
#ifdef DEBUG
static void verify_hardware_character(long hardware_character_index);
s_hardware_character *hardware_character_get(long hardware_character_index);
#else
#define verify_hardware_character(hardware_character_index) ((void)0)
#endif

/* ---------- globals */

static s_hardware_character_cache_globals hardware_character_cache_globals;
static short magic_number = 12;

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);

class c_font_profile_scope
{
public:
	explicit c_font_profile_scope(wchar_t const *name) { profile_enter(name); }
	~c_font_profile_scope() { profile_exit(); }
};

/* ---------- code */

static __inline void lock_rasterizer_text_data(void)
{
}

static __inline void unlock_rasterizer_text_data(void)
{
}

bitmap_data *rasterizer_text_cache_get_bitmap(void)
{
	return hardware_character_cache_globals.initialized ? hardware_character_cache_globals.bitmap : NULL;
}

void rasterizer_draw_string(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, char const *string)
{
	rasterizer_draw_string(bounds, clip_bounds, cursor, height_adjust, string, NULL);
}

void rasterizer_draw_string(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, char const *string, real_rgb_color const *color)
{
	utf32 utf32_string[k_maximum_utf32_string_length];

	ascii_string_to_utf32_string(string, utf32_string, NUMBEROF(utf32_string));
	rasterizer_draw_utf32_string(bounds, clip_bounds, cursor, height_adjust, utf32_string, color, false);
}

void rasterizer_draw_utf32_string(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, utf32 const *string, bool use_shader)
{
	rasterizer_draw_utf32_string_scaled(bounds, clip_bounds, cursor, height_adjust, string, 1.0f, NULL, NULL, use_shader);
}

void rasterizer_draw_utf32_string(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, utf32 const *string, real_rgb_color const *color, bool use_shader)
{
	rasterizer_draw_utf32_string_scaled(bounds, clip_bounds, cursor, height_adjust, string, DEFAULT_TEXT_SCALE, color, NULL, use_shader);
}

void rasterizer_draw_utf32_string_scaled(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, utf32 const *string, real scale, real_rgb_color const *color, real_rgb_color const *shadow_color, bool use_shader)
{
	if (async_usable())
	{
		bool success = true;

		lock_rasterizer_text_data();
		if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary)
		{
			rasterizer_dynamic_screen_geometry_parameters parameters;
			bitmap_data *bitmap;
			rectangle2d adjusted_bounds;
			rectangle2d adjusted_clip;

			magic_number++;
			match_assert(THIS_FILE, 304, string);

			bitmap = rasterizer_text_cache_get_bitmap();
			if (bitmap && string[0].character != _unicode_end_of_string)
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

				if (!clip_bounds)
				{
					adjusted_clip = render.camera.viewport_bounds;
					offset_rectangle2d(&adjusted_clip, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
				}
				else
				{
					set_rectangle2d(&adjusted_clip,
						MAX(0, clip_bounds->x0),
						MAX(0, clip_bounds->y0),
						MIN(render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0, clip_bounds->x1),
						MIN(render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0, clip_bounds->y1));
				}

				memset(&parameters, 0, sizeof(parameters));
				bool enabled = false;
				s_text_game_engine *engine = static_cast<s_text_game_engine *>(shell_get_game_engine());
				if (engine && engine->get_setting(6, &enabled, 0) && enabled)
				{
					parameters.map_texture_scale[0].i = 1.0f / 1024;
					parameters.map_texture_scale[0].j = 1.0f / 1024;
				}
				else if (TEST_BIT(bitmap->flags, _bitmap_linear_bit))
				{
					parameters.map_texture_scale[0].i = 1.0f;
					parameters.map_texture_scale[0].j = 1.0f;
				}
				else
				{
					parameters.map_texture_scale[0].i = 1.0f / bitmap->width;
					parameters.map_texture_scale[0].j = 1.0f / bitmap->height;
				}
				parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
				parameters.framebuffer_blend_function = _shader_framebuffer_blend_function_alpha_blend;
				parameters.map[0] = bitmap;
				parameters.use_shader = use_shader;
				if (color)
				{
					parameters.map_tint[0][0] = color;
				}
				if (shadow_color)
				{
					parameters.map_tint[0][1] = shadow_color;
				}

				rasterizer_text_begin(&parameters);
				draw_utf32_string(rasterizer_draw_character, &adjusted_bounds, cursor, &adjusted_clip, height_adjust, scale, string);
				rasterizer_text_end();
			}
		}

		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_draw_utf32_string failed");
		}
		unlock_rasterizer_text_data();
	}
}

static void rasterizer_draw_character(s_parse_string_state *parse_state, e_font_id font, utf32 character, unsigned long color, unsigned long shadow_color, real screen_x, real screen_y, real bitmap_xoffset, real bitmap_yoffset, real bitmap_width, real bitmap_height, real scale, draw_character_permutation_proc permutation_proc, void *permutation_context)
{
	s_hardware_character local_character;
	s_hardware_character *hardware_character = NULL;
	s_host_font_character metrics;
	long font_texture_index = NONE;

	if (font_get_host_character((wchar_t)character.character, &metrics, draw_string_get_scale()))
	{
		hardware_character = &local_character;
		local_character.x0 = metrics.bitmap_x;
		local_character.y0 = metrics.bitmap_y;
		font_texture_index = metrics.texture_index;
	}
	else
	{
		e_character_data_index character_data_index = font_cache_get_character_data_index(font, character);
		if (character_data_index == _character_data_index_none)
		{
			font_cache_character_load(font, character);
			character_data_index = font_cache_get_character_data_index(font, character);
		}

		if (character_data_index != _character_data_index_none)
		{
			cache_hardware_format_character(character_data_index);
			long hardware_character_index = character_data_get_hardware_block_index(character_data_index);
			if (hardware_character_index != NONE)
			{
				hardware_character = &hardware_character_cache_globals.hardware_character_data[hardware_character_index];
			}
		}
	}

	if (hardware_character)
	{
		real shadow_offset_x = scale;
		real shadow_offset_y = scale;
		bool shadow = (shadow_color >> 24) > 0;

		for (;;)
		{
			real_point2d origin;

			origin.x = screen_x + (shadow ? shadow_offset_x : 0.0f);
			origin.y = screen_y + (shadow ? shadow_offset_y : 0.0f);
			rasterizer_draw_character_internal(hardware_character, font_texture_index, origin, shadow ? shadow_color : color, (long)bitmap_xoffset, (long)bitmap_yoffset, (long)bitmap_width, (long)bitmap_height, scale, permutation_proc, permutation_context);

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

static void rasterizer_draw_character_internal(s_hardware_character *hardware_character, long font_texture_index, real_point2d origin, unsigned long color, long x, long y, long dx, long dy, real scale, draw_character_permutation_proc permutation_proc, void *permutation_context)
{
	short cache_bitmap_x0 = hardware_character->x0;
	short cache_bitmap_y0 = hardware_character->y0;
	dynamic_screen_vertex vertices[6];

	cache_bitmap_x0 += x;
	cache_bitmap_y0 += y;
	vertices[0].color = vertices[1].color = vertices[2].color = vertices[3].color = vertices[4].color = vertices[5].color = color;
	vertices[0].position.x = vertices[2].position.x = vertices[3].position.x = origin.x;
	vertices[1].position.x = vertices[4].position.x = vertices[5].position.x = origin.x + dx * scale;
	vertices[0].position.y = vertices[1].position.y = vertices[4].position.y = origin.y;
	vertices[2].position.y = vertices[3].position.y = vertices[5].position.y = origin.y + dy * scale;
	vertices[0].texcoord.u = vertices[2].texcoord.u = vertices[3].texcoord.u = cache_bitmap_x0;
	vertices[1].texcoord.u = vertices[4].texcoord.u = vertices[5].texcoord.u = cache_bitmap_x0 + dx;
	vertices[0].texcoord.v = vertices[1].texcoord.v = vertices[4].texcoord.v = cache_bitmap_y0;
	vertices[2].texcoord.v = vertices[3].texcoord.v = vertices[5].texcoord.v = cache_bitmap_y0 + dy;

	if (!permutation_proc || permutation_proc(vertices, permutation_context))
	{
		rasterizer_text_draw_character(vertices, font_texture_index);
	}
}

void rasterizer_text_flush_hardware_character(long hardware_character_index)
{
	if (hardware_character_index != NONE)
	{
		s_hardware_character *hardware_character = &hardware_character_cache_globals.hardware_character_data[hardware_character_index];

		if (hardware_character->character_data_index != _character_data_index_none)
		{
			match_assert(THIS_FILE, 575, character_data_get_hardware_block_index(hardware_character->character_data_index) == hardware_character_index);

			character_data_set_hardware_block_index(hardware_character->character_data_index, NONE);
		}
		hardware_character->character_data_index = _character_data_index_none;
	}
}

#ifdef DEBUG
static void verify_hardware_character(long hardware_character_index)
{
	if (hardware_character_index != NONE)
	{
		s_hardware_character *hardware_character = hardware_character_get(hardware_character_index);

		if (hardware_character->character_data_index != _character_data_index_none)
		{
			for (long test_character_index = 0; test_character_index < hardware_character_cache_globals.hardware_character_data.get_count(); test_character_index++)
			{
				s_hardware_character *test_character = hardware_character_get(test_character_index);

				if (hardware_character->character_data_index != _character_data_index_none && hardware_character_index != test_character_index)
				{
					/* Characters that lie apart on either axis do not overlap. */
					if (test_character->x0 > hardware_character->x1)
					{
					}
					else if (test_character->x1 < hardware_character->x0)
					{
					}
					else if (test_character->y0 > hardware_character->y1)
					{
					}
					else if (test_character->y1 < hardware_character->y0)
					{
					}
					else
					{
						match_assert(THIS_FILE, 593, "two font characters overlapped");
					}
				}
			}
		}
	}
}
#endif // DEBUG

static void cache_hardware_format_character(e_character_data_index character_data_index)
{
	bool cached = false;
	long hardware_character_index = character_data_get_hardware_block_index(character_data_index);

	match_assert(THIS_FILE, 641, hardware_character_cache_globals.initialized);

	verify_hardware_character(hardware_character_index);

	if (hardware_character_index != NONE)
	{
		cached = true;
	}

	if (!cached)
	{
		s_font_character const *font_character = character_data_get_character(character_data_index);
		bool characters_flushed = false;

		match_assert(THIS_FILE, 656, font_character);
		match_assert(THIS_FILE, 657, font_character->bitmap_width<=k_hardware_character_cache_bitmap_width);
		match_assert(THIS_FILE, 658, font_character->bitmap_height<=k_hardware_character_cache_bitmap_height);

		if (hardware_character_cache_globals.x0 + font_character->bitmap_width > k_hardware_character_cache_bitmap_width)
		{
			hardware_character_cache_globals.x0 = 1;
			hardware_character_cache_globals.y0 += hardware_character_cache_globals.maximum_character_height;
			hardware_character_cache_globals.maximum_character_height = 0;
		}

		if (hardware_character_cache_globals.y0 + font_character->bitmap_height > k_hardware_character_cache_bitmap_height)
		{
			hardware_character_cache_globals.y0 = 1;
			hardware_character_cache_globals.x0 = hardware_character_cache_globals.y0;
			hardware_character_cache_globals.maximum_character_height = 0;

			for (; hardware_character_cache_globals.read_index != hardware_character_cache_globals.write_index; hardware_character_cache_globals.read_index = (hardware_character_cache_globals.read_index + 1) & (k_hardware_character_count - 1))
			{
				s_hardware_character *read_character = &hardware_character_cache_globals.hardware_character_data[hardware_character_cache_globals.read_index];

				if (read_character->y0 > 0)
				{
					characters_flushed = true;
					rasterizer_text_flush_hardware_character(hardware_character_cache_globals.read_index);
				}
				else
				{
					break;
				}
			}
		}

		if (font_character->bitmap_height + 1 > hardware_character_cache_globals.maximum_character_height)
		{
			long y0 = hardware_character_cache_globals.y0 + hardware_character_cache_globals.maximum_character_height;
			long y1 = hardware_character_cache_globals.y0 + font_character->bitmap_height;

			for (; hardware_character_cache_globals.read_index != hardware_character_cache_globals.write_index; hardware_character_cache_globals.read_index = (hardware_character_cache_globals.read_index + 1) & (k_hardware_character_count - 1))
			{
				s_hardware_character *read_character = &hardware_character_cache_globals.hardware_character_data[hardware_character_cache_globals.read_index];

				if (read_character->y0 >= y0 && read_character->y0 < y1)
				{
					characters_flushed = true;
					rasterizer_text_flush_hardware_character(hardware_character_cache_globals.read_index);
				}
				else
				{
					break;
				}
			}
			hardware_character_cache_globals.maximum_character_height = font_character->bitmap_height + 1;
		}

		{
			short next_write_index = (hardware_character_cache_globals.write_index + 1) & (k_hardware_character_count - 1);

			if (next_write_index == hardware_character_cache_globals.read_index)
			{
				characters_flushed = true;
				rasterizer_text_flush_hardware_character(hardware_character_cache_globals.read_index);
				hardware_character_cache_globals.read_index = (hardware_character_cache_globals.read_index + 1) & (k_hardware_character_count - 1);
			}
		}

		{
			s_hardware_character *hardware_character = &hardware_character_cache_globals.hardware_character_data[hardware_character_cache_globals.write_index];
			c_static_array<word, k_font_character_maximum_bitmap_width * k_font_character_maximum_bitmap_height> buffer;
			bool pixels_read = false;

			character_data_set_hardware_block_index(character_data_index, hardware_character_cache_globals.write_index);
			hardware_character->character_data_index = character_data_index;
			hardware_character->x0 = hardware_character_cache_globals.x0;
			hardware_character->y0 = hardware_character_cache_globals.y0;
#ifdef DEBUG
			hardware_character->x1 = hardware_character->x0 + font_character->bitmap_width - 1;
			hardware_character->y1 = hardware_character->y0 + font_character->bitmap_height - 1;
#endif

			pixels_read = font_cache_get_pixels(character_data_index, &buffer);
			match_vassert(THIS_FILE, 744, pixels_read, "failed to read character pixels from font pixels file");

			{
				c_font_profile_scope profile(L"font_cache_changed_rect");
				long pitch;
				void *base_address = NULL;
				word const *source = buffer.get_elements();

				if (characters_flushed)
				{
					rasterizer_text_draw_and_flush();
				}

				base_address = bitmap_2d_address(hardware_character_cache_globals.bitmap, 0, 0, 0);
				pitch = hardware_character_cache_globals.bitmap->width * sizeof(pixel32);
				if (base_address)
				{
					rectangle2d dirty_rect;
					long source_index = 0;

					dirty_rect.x0 = MAX(hardware_character->x0 - 1, 0);
					dirty_rect.y0 = MAX(hardware_character->y0 - 1, 0);
					dirty_rect.x1 = MIN(hardware_character->x0 + font_character->bitmap_width + 1, hardware_character_cache_globals.bitmap->width - 1);
					dirty_rect.y1 = MIN(hardware_character->y0 + font_character->bitmap_height + 1, hardware_character_cache_globals.bitmap->height - 1);

					for (long y = dirty_rect.y0; y < dirty_rect.y1; y++)
					{
						for (long x = dirty_rect.x0; x < dirty_rect.x1; x++)
						{
							pixel32 *destination = (pixel32 *)base_address;

							destination = (pixel32 *)offset_pointer(destination, pitch * y);
							destination = (pixel32 *)offset_pointer(destination, x * sizeof(pixel32));
							*destination = 0x00ffffff;
						}
					}

					source_index = 0;
					for (long y = 0; y < font_character->bitmap_height; y++)
					{
						pixel32 *destination = (pixel32 *)base_address;

						destination = (pixel32 *)offset_pointer(destination, (hardware_character->y0 + y) * pitch);
						destination += hardware_character->x0;
						for (long x = 0; x < font_character->bitmap_width; x++)
						{
							word pixel = source[source_index + x];
							// Expand each 4-bit ARGB channel to 8 bits.
							destination[x] = ((pixel << 16) & 0xf0000000u) | ((pixel << 12) & 0x0ff00000u)
								| ((pixel << 8) & 0x000ff000u) | ((pixel << 4) & 0x00000ff0u)
								| (pixel & 0xfu);
						}
						source_index += font_character->bitmap_width;
					}

					rasterizer_bitmap_2d_changed_rect(hardware_character_cache_globals.bitmap, &dirty_rect, true);
				}
			}

			hardware_character_cache_globals.x0 += font_character->bitmap_width + 1;
			verify_hardware_character(hardware_character_cache_globals.write_index);
			hardware_character_cache_globals.write_index = (hardware_character_cache_globals.write_index + 1) & (k_hardware_character_count - 1);
		}
	}
}

void rasterizer_draw_string_lite(rectangle2d const *bounds, char const *string)
{
	rasterizer_draw_string(bounds, NULL, NULL, 0, string);
}

void rasterizer_non_blocking_draw_wchar_string_lite(rectangle2d const *bounds, wchar_t const *string)
{
	if (precache_wchar_string(string))
	{
		rasterizer_draw_wchar_string_lite(bounds, string);
	}
}

void rasterizer_non_blocking_draw_wchar_string_scaled(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, wchar_t const *string, real scale, real_rgb_color const *color, real_rgb_color const *shadow_color)
{
	if (precache_wchar_string(string))
	{
		rasterizer_draw_wchar_string_scaled(bounds, clip_bounds, cursor, height_adjust, string, scale, color, shadow_color);
	}
}

void rasterizer_draw_wchar_string_lite(rectangle2d const *bounds, wchar_t const *string)
{
	rasterizer_draw_wchar_string_scaled(bounds, NULL, NULL, 0, string, DEFAULT_TEXT_SCALE, NULL, NULL);
}

void rasterizer_draw_wchar_string_scaled(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, wchar_t const *string, real scale, real_rgb_color const *color, real_rgb_color const *shadow_color)
{
	utf32 utf32_string[k_maximum_utf32_string_length];

	wchar_string_to_utf32_string(string, utf32_string, NUMBEROF(utf32_string));
	rasterizer_draw_utf32_string_scaled(bounds, clip_bounds, cursor, height_adjust, utf32_string, scale, color, shadow_color, false);
}

#ifdef DEBUG
s_hardware_character *hardware_character_get(long hardware_character_index)
{
	s_hardware_character *hardware_character = &hardware_character_cache_globals.hardware_character_data[hardware_character_index];

	return hardware_character;
}
#endif

void rasterizer_draw_wchar_string_shader(rectangle2d const *bounds, wchar_t const *string, real scale)
{
	utf32 utf32_string[k_maximum_utf32_string_length];

	wchar_string_to_utf32_string(string, utf32_string, NUMBEROF(utf32_string));
	rasterizer_draw_utf32_string_scaled(bounds, NULL, NULL, 0, utf32_string, scale, NULL, NULL, true);
}

bool rasterizer_text_cache_is_initialized(void)
{
	return hardware_character_cache_globals.initialized;
}

bool rasterizer_text_cache_initialize(void)
{
	bool success = true;
	bitmap_data *bitmap;
	word bitmap_flags = 0;

	match_assert(THIS_FILE, 142, !hardware_character_cache_globals.initialized);

	bitmap = bitmap_2d_new(k_hardware_character_cache_bitmap_width, k_hardware_character_cache_bitmap_height, 0, _bitmap_format_a8r8g8b8, bitmap_flags);
	if (bitmap)
	{
		memset(&hardware_character_cache_globals, 0, sizeof(hardware_character_cache_globals));
		if (rasterizer_bitmap_new(bitmap))
		{
			hardware_character_cache_globals.bitmap = bitmap;
			hardware_character_cache_globals.initialized = true;
			hardware_character_cache_globals.x0 = 1;
			hardware_character_cache_globals.y0 = 1;

			void *base_address = bitmap_2d_address(hardware_character_cache_globals.bitmap, 0, 0, 0);
			memset(base_address, 0, bitmap_get_pixel_data_size(hardware_character_cache_globals.bitmap));
			rectangle2d dirty_rect;
			dirty_rect.x0 = dirty_rect.y0 = 0;
			dirty_rect.x1 = hardware_character_cache_globals.bitmap->width - 1;
			dirty_rect.y1 = hardware_character_cache_globals.bitmap->height - 1;
			rasterizer_bitmap_2d_changed_rect(hardware_character_cache_globals.bitmap, &dirty_rect, true);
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

	for (long hardware_character_index = 0; hardware_character_index < hardware_character_cache_globals.hardware_character_data.get_count(); hardware_character_index++)
	{
		s_hardware_character *hardware_character = &hardware_character_cache_globals.hardware_character_data[hardware_character_index];

		memset(hardware_character, 0, sizeof(s_hardware_character));
		hardware_character->character_data_index = _character_data_index_none;
	}

	return success;
}

void rasterizer_text_cache_flush(void)
{
	lock_rasterizer_text_data();
	if (hardware_character_cache_globals.initialized)
	{
		for (long character_index = 0; character_index < k_hardware_character_count; character_index++)
		{
			if (hardware_character_cache_globals.hardware_character_data[character_index].character_data_index != _character_data_index_none)
			{
				rasterizer_text_flush_hardware_character(character_index);
			}
		}
	}
	unlock_rasterizer_text_data();
}

void rasterizer_text_cache_dispose(void)
{
	lock_rasterizer_text_data();
	if (hardware_character_cache_globals.initialized)
	{
		rasterizer_text_cache_flush();
		bitmap_delete(hardware_character_cache_globals.bitmap);
		hardware_character_cache_globals.initialized = false;
	}
	unlock_rasterizer_text_data();
}
