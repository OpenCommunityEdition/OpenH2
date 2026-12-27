/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include <stdio.h> /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "architect/h2alang/h2alang.h"
#include "bitmaps/bitmap_drawing.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/s3tc/s3tc.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"

/* ---------- constants */

#define THIS_FILE "..\\bitmaps\\bitmap_utilities.cpp"

enum
{
	MAXIMUM_FILTER_SIZE = 10
};

/* How the slope of a height map is measured. */
enum
{
	_height_map_filter_central_difference = 3,
	_height_map_filter_sobel
};

/* Of the headers of Direct3D 9, which are not set up. */
enum
{

	k_d3dx_filter_none = 1
};

static D3DDEVTYPE const k_d3d_device_type_null_reference = (D3DDEVTYPE)4;

/* ---------- prototypes */

extern "C"
{
	HRESULT WINAPI D3DXCreateTexture(IDirect3DDevice9 *device, UINT width, UINT height, UINT mipmap_levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9 **texture);
	HRESULT WINAPI D3DXLoadSurfaceFromMemory(IDirect3DSurface9 *dest, PALETTEENTRY const *dest_palette, RECT const *dest_rect, void const *source, D3DFORMAT source_format, UINT source_pitch, PALETTEENTRY const *source_palette, RECT const *source_rect, DWORD filter, D3DCOLOR color_key);
}

static long bitmap_mipmap_get_compressed_row_pitch(bitmap_data const *bitmap, short mipmap_index);
static bitmap_data *bitmap_2d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);
static bitmap_data *bitmap_3d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);
static bitmap_data *bitmap_cm_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);
static void bitmap_2d_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
static void bitmap_3d_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
static void bitmap_cm_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
static void bitmap_2d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_3d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_cm_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_2d_alpha_bleed(bitmap_data *bitmap, short passes);
static void bitmap_3d_alpha_bleed(bitmap_data *bitmap, short passes);
static void bitmap_cm_alpha_bleed(bitmap_data *bitmap, short passes);
static void bitmap_2d_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes);
static void bitmap_3d_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes);
static void bitmap_cm_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes);
static void bitmap_2d_vector_map(bitmap_data *bitmap);
static void bitmap_3d_vector_map(bitmap_data *bitmap);
static void bitmap_cm_vector_map(bitmap_data *bitmap);
static void bitmap_2d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
static void bitmap_3d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
static void bitmap_cm_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
static void bitmap_2d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);
static void bitmap_3d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);
static void bitmap_cm_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);

/* ---------- globals */

static IDirect3D9 *g_hack_private_d3d = NULL;
static IDirect3DDevice9 *g_hack_private_device = NULL;

/* ---------- code */

void bitmap_fill(bitmap_data *bitmap, unsigned long fill_color)
{
	pixel32 *pixel = (pixel32 *)bitmap_2d_address(bitmap, 0, 0, 0);
	long pixel_count = bitmap_get_pixel_count(bitmap);

	while (pixel_count-- > 0)
	{
		*pixel = fill_color;
		pixel++;
	}
}

void bitmap_fill_level(bitmap_data *bitmap, short mipmap_index, unsigned long fill_color)
{
	pixel32 *pixel = (pixel32 *)bitmap_2d_address(bitmap, 0, 0, mipmap_index);
	long pixel_count = bitmap_mipmap_get_pixel_count(bitmap, mipmap_index);

	while (pixel_count-- > 0)
	{
		*pixel = fill_color;
		pixel++;
	}
}

void bitmap_fill_pixel16_level(bitmap_data *bitmap, short mipmap_index, word fill_color)
{
	word *pixel = (word *)bitmap_2d_address(bitmap, 0, 0, mipmap_index);
	long pixel_count = bitmap_mipmap_get_pixel_count(bitmap, mipmap_index);

	while (pixel_count-- > 0)
	{
		*pixel = fill_color;
		pixel++;
	}
}

void bitmap_alpha_to_rgb(bitmap_data *bitmap)
{
	pixel32 *pixel = (pixel32 *)bitmap_2d_address(bitmap, 0, 0, 0);
	long pixel_count = bitmap_get_pixel_count(bitmap);

	while (pixel_count-- > 0)
	{
		pixel32 alpha = PIXEL32_ALPHA(*pixel);

		*pixel = PIXEL32_FROM_ARGB(alpha, alpha, alpha, alpha);
		pixel++;
	}
}

bitmap_data *bitmap_clone(bitmap_data const *source_bitmap)
{
	bitmap_data *cloned_bitmap = NULL;

	match_assert(THIS_FILE, 181, source_bitmap);
	match_assert(THIS_FILE, 182, source_bitmap->base_address);

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		cloned_bitmap = bitmap_2d_new(
			source_bitmap->width,
			source_bitmap->height,
			source_bitmap->mipmap_count,
			source_bitmap->format,
			0);
		break;
	case _bitmap_type_3d:
		cloned_bitmap = bitmap_3d_new(
			source_bitmap->width,
			source_bitmap->height,
			source_bitmap->depth,
			source_bitmap->mipmap_count,
			source_bitmap->format,
			0);
		break;
	case _bitmap_type_cube_map:
		cloned_bitmap = bitmap_cube_map_new(
			source_bitmap->width,
			source_bitmap->mipmap_count,
			source_bitmap->format,
			0);
		break;
	default:
		match_vassert(THIS_FILE, 212, false, "### ERROR unsupported bitmap type");
		match_unreachable(THIS_FILE, 213);
	}

	if (cloned_bitmap && cloned_bitmap->base_address)
	{
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, 0);
		void *dest_pixels = bitmap_mipmap_address(cloned_bitmap, 0);
		long pixel_data_size = bitmap_get_pixel_data_size(source_bitmap);

		match_assert(THIS_FILE, 223, bitmap_get_pixel_data_size(cloned_bitmap)==pixel_data_size);

		csmemcpy(dest_pixels, source_pixels, pixel_data_size);
		cloned_bitmap->flags = source_bitmap->flags;
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	return cloned_bitmap;
}

bitmap_data *bitmap_clone_sub_mipmap_chain(bitmap_data const *source_bitmap, long starting_source_level, long dest_level_count)
{
	bitmap_data *cloned_bitmap = NULL;
	short width;
	short height;
	short depth;

	match_assert(THIS_FILE, 252, source_bitmap);
	match_assert(THIS_FILE, 253, source_bitmap->base_address);
	match_assert(THIS_FILE, 254, starting_source_level <= source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 255, (starting_source_level+dest_level_count) <= source_bitmap->mipmap_count);

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		width = bitmap_mipmap_get_width(source_bitmap, (short)starting_source_level);
		height = bitmap_mipmap_get_height(source_bitmap, (short)starting_source_level);
		cloned_bitmap = bitmap_2d_new(width, height, (short)dest_level_count, source_bitmap->format, 0);
		break;
	case _bitmap_type_3d:
		width = bitmap_mipmap_get_width(source_bitmap, (short)starting_source_level);
		height = bitmap_mipmap_get_height(source_bitmap, (short)starting_source_level);
		depth = bitmap_mipmap_get_depth(source_bitmap, (short)starting_source_level);
		cloned_bitmap = bitmap_3d_new(width, height, depth, (short)dest_level_count, source_bitmap->format, 0);
		break;
	case _bitmap_type_cube_map:
		width = bitmap_mipmap_get_width(source_bitmap, (short)starting_source_level);
		cloned_bitmap = bitmap_cube_map_new(width, (short)dest_level_count, source_bitmap->format, 0);
		break;
	default:
		match_vassert(THIS_FILE, 293, false, "### ERROR unsupported bitmap type");
		match_unreachable(THIS_FILE, 294);
	}

	if (cloned_bitmap && cloned_bitmap->base_address)
	{
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, (short)starting_source_level);
		void *dest_pixels = bitmap_mipmap_address(cloned_bitmap, 0);
		long pixel_data_size = bitmap_get_pixel_data_size(cloned_bitmap);

		csmemcpy(dest_pixels, source_pixels, pixel_data_size);
		cloned_bitmap->flags = source_bitmap->flags;
		SET_BIT(cloned_bitmap->flags, _bitmap_free_on_delete_bit, true);
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	return cloned_bitmap;
}

bitmap_data *bitmap_extract_mipmap(bitmap_data const *source_bitmap, short mipmap_index)
{
	bitmap_data *cloned_bitmap = NULL;

	match_assert(THIS_FILE, 329, source_bitmap);
	match_assert(THIS_FILE, 330, source_bitmap->base_address);

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		cloned_bitmap = bitmap_2d_new(
			bitmap_mipmap_get_width(source_bitmap, mipmap_index),
			bitmap_mipmap_get_height(source_bitmap, mipmap_index),
			0,
			source_bitmap->format,
			0);
		break;
	case _bitmap_type_3d:
		cloned_bitmap = bitmap_3d_new(
			bitmap_mipmap_get_width(source_bitmap, mipmap_index),
			bitmap_mipmap_get_height(source_bitmap, mipmap_index),
			bitmap_mipmap_get_depth(source_bitmap, mipmap_index),
			0,
			source_bitmap->format,
			0);
		break;
	case _bitmap_type_cube_map:
		cloned_bitmap = bitmap_cube_map_new(
			bitmap_mipmap_get_width(source_bitmap, mipmap_index),
			0,
			source_bitmap->format,
			0);
		break;
	default:
		match_vassert(THIS_FILE, 360, false, "### ERROR unsupported bitmap type");
		match_unreachable(THIS_FILE, 361);
	}

	if (cloned_bitmap && cloned_bitmap->base_address)
	{
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, mipmap_index);
		void *dest_pixels = bitmap_mipmap_address(cloned_bitmap, 0);
		long pixel_data_size = bitmap_mipmap_get_pixel_data_size(source_bitmap, mipmap_index);
		long cloned_pixel_data_size = bitmap_mipmap_get_pixel_data_size(cloned_bitmap, 0);

		match_assert(THIS_FILE, 374, cloned_pixel_data_size==pixel_data_size);

		csmemcpy(dest_pixels, source_pixels, pixel_data_size);
		cloned_bitmap->flags = source_bitmap->flags;
		cloned_bitmap->flags |= FLAG(_bitmap_free_on_delete_bit);
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	return cloned_bitmap;
}

bitmap_data *bitmap_expand(bitmap_data const *source_bitmap, real source_offset_x, real source_offset_y, real source_size_x, real source_size_y, short destination_size_x, short destination_size_y)
{
	bitmap_data *destination_bitmap = NULL;

	match_assert(THIS_FILE, 471, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 472, source_bitmap->type==_bitmap_type_2d);

	match_assert(THIS_FILE, 474, source_size_x>1);
	match_assert(THIS_FILE, 475, source_size_y>1);
	match_assert(THIS_FILE, 476, destination_size_x>1);
	match_assert(THIS_FILE, 477, destination_size_y>1);
	match_assert(THIS_FILE, 478, source_offset_x>=0 && source_offset_x + source_size_x<=source_bitmap->width);
	match_assert(THIS_FILE, 479, source_offset_y>=0 && source_offset_y + source_size_y<=source_bitmap->height);

	if (true)
	{
		long y;
		long x;

		destination_bitmap = bitmap_2d_new(destination_size_x, destination_size_y, 0, _bitmap_format_a8r8g8b8, 0);

		for (y = 0; y < destination_size_y; y++)
		{
			for (x = 0; x < destination_size_x; x++)
			{
				real source_x = ((source_size_x - 1.0f) * x) / ((real)(destination_size_x - 1)) + source_offset_x;
				real source_y = ((source_size_y - 1.0f) * y) / ((real)(destination_size_y - 1)) + source_offset_y;
				long x_index = (long)floor(source_x);
				long y_index = (long)floor(source_y);
				real tx = source_x - x_index;
				real ty = source_y - y_index;

				x_index = PIN(x_index, 0, source_bitmap->width - 1);
				y_index = PIN(y_index, 0, source_bitmap->height - 1);

				pixel32 src00;
				pixel32 src10;
				pixel32 src01;
				pixel32 src11;

				src00 = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)x_index, (short)y_index, 0);
				src01 = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)x_index, (short)MIN(y_index + 1, source_bitmap->height - 1), 0);
				src10 = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)MIN(x_index + 1, source_bitmap->width - 1), (short)y_index, 0);
				src11 = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)MIN(x_index + 1, source_bitmap->width - 1), (short)MIN(y_index + 1, source_bitmap->height - 1), 0);

				real r_top = PIXEL32_RED(src00) * (1.0f - tx) + PIXEL32_RED(src10) * tx;
				real r_bot = PIXEL32_RED(src01) * (1.0f - tx) + PIXEL32_RED(src11) * tx;
				real r_final = (1.0f - ty) * r_top + r_bot * ty;
				real g_top = PIXEL32_GREEN(src00) * (1.0f - tx) + PIXEL32_GREEN(src10) * tx;
				real g_bot = PIXEL32_GREEN(src01) * (1.0f - tx) + PIXEL32_GREEN(src11) * tx;
				real g_final = (1.0f - ty) * g_top + g_bot * ty;
				real b_top = PIXEL32_BLUE(src00) * (1.0f - tx) + PIXEL32_BLUE(src10) * tx;
				real b_bot = PIXEL32_BLUE(src01) * (1.0f - tx) + PIXEL32_BLUE(src11) * tx;
				real b_final = (1.0f - ty) * b_top + b_bot * ty;
				real a_top = PIXEL32_ALPHA(src00) * (1.0f - tx) + PIXEL32_ALPHA(src10) * tx;
				real a_bot = PIXEL32_ALPHA(src01) * (1.0f - tx) + PIXEL32_ALPHA(src11) * tx;
				real a_final = (1.0f - ty) * a_top + a_bot * ty;

				long r = PIN((long)floor(r_final), 0, PIXEL32_COMPONENT_MASK);
				long g = PIN((long)floor(g_final), 0, PIXEL32_COMPONENT_MASK);
				long b = PIN((long)floor(b_final), 0, PIXEL32_COMPONENT_MASK);
				long a = PIN((long)floor(a_final), 0, PIXEL32_COMPONENT_MASK);

				*(pixel32 *)bitmap_2d_address(destination_bitmap, (short)x, (short)y, 0) = PIXEL32_FROM_ARGB(a, r, g, b);
			}
		}
	}

	/* The old filter, which only works for whole scales. */
	if (false)
	{
		short scale_x = (short)(destination_size_x / source_size_x);
		short scale_y = (short)(destination_size_y / source_size_y);

		destination_bitmap = bitmap_2d_new(destination_size_x, destination_size_y, 0, _bitmap_format_a8r8g8b8, 0);

		if (destination_bitmap && destination_bitmap->base_address)
		{
			short y;
			short x;

			for (y = (short)source_offset_y; y < source_offset_y + source_size_y; y++)
			{
				for (x = (short)source_offset_x; x < source_offset_x + source_size_x; x++)
				{
					real one_over_scale_x = 1.0f / (scale_x - (x == source_bitmap->width - 1));
					real one_over_scale_y = 1.0f / (scale_y - (y == source_bitmap->height - 1));
					pixel32 src00;
				pixel32 src10;
				pixel32 src01;
				pixel32 src11;
					short weight_y;
					short weight_x;

				src00 = *(pixel32 *)bitmap_2d_address(source_bitmap, x, y, 0);
					src10 = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)MIN(x + 1, source_bitmap->width - 1), y, 0);
					src01 = *(pixel32 *)bitmap_2d_address(source_bitmap, x, (short)MIN(y + 1, source_bitmap->height - 1), 0);
					src11 = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)MIN(x + 1, source_bitmap->width - 1), (short)MIN(y + 1, source_bitmap->height - 1), 0);

					for (weight_y = 0; weight_y < scale_y; weight_y++)
					{
						for (weight_x = 0; weight_x < scale_x; weight_x++)
						{
							real r0 = (PIXEL32_RED(src10) * weight_x + PIXEL32_RED(src00) * (scale_x - weight_x - 1)) * one_over_scale_x;
							real r1 = (PIXEL32_RED(src11) * weight_x + PIXEL32_RED(src01) * (scale_x - weight_x - 1)) * one_over_scale_x;
							real g0 = (PIXEL32_GREEN(src10) * weight_x + PIXEL32_GREEN(src00) * (scale_x - weight_x - 1)) * one_over_scale_x;
							real g1 = (PIXEL32_GREEN(src11) * weight_x + PIXEL32_GREEN(src01) * (scale_x - weight_x - 1)) * one_over_scale_x;
							real b0 = (PIXEL32_BLUE(src10) * weight_x + PIXEL32_BLUE(src00) * (scale_x - weight_x - 1)) * one_over_scale_x;
							real b1 = (PIXEL32_BLUE(src11) * weight_x + PIXEL32_BLUE(src01) * (scale_x - weight_x - 1)) * one_over_scale_x;
							real a0 = (PIXEL32_ALPHA(src10) * weight_x + PIXEL32_ALPHA(src00) * (scale_x - weight_x - 1)) * one_over_scale_x;
							real a1 = (PIXEL32_ALPHA(src11) * weight_x + PIXEL32_ALPHA(src01) * (scale_x - weight_x - 1)) * one_over_scale_x;

							long r = PIN((long)floor((weight_y * r1 + (scale_y - weight_y - 1) * r0) * one_over_scale_y + 0.5f), 0, PIXEL32_COMPONENT_MASK);
							long g = PIN((long)floor((weight_y * g1 + (scale_y - weight_y - 1) * g0) * one_over_scale_y + 0.5f), 0, PIXEL32_COMPONENT_MASK);
							long b = PIN((long)floor((weight_y * b1 + (scale_y - weight_y - 1) * b0) * one_over_scale_y + 0.5f), 0, PIXEL32_COMPONENT_MASK);
							long a = PIN((long)floor((weight_y * a1 + (scale_y - weight_y - 1) * a0) * one_over_scale_y + 0.5f), 0, PIXEL32_COMPONENT_MASK);

							*(pixel32 *)bitmap_2d_address(
								destination_bitmap,
								(short)((x - source_offset_x) * scale_x + weight_x),
								(short)((y - source_offset_y) * scale_y + weight_y),
								0) = PIXEL32_FROM_ARGB(a, r, g, b);
						}
					}
				}
			}
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2382).c_str());
#else
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
		}
	}

	return destination_bitmap;
}

void bitmap_add(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap)
{
	long y;
	long x;

	match_assert(THIS_FILE, 624, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 625, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 626, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 627, destination_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 628, source_bitmap->width==destination_bitmap->width);
	match_assert(THIS_FILE, 629, source_bitmap->height==destination_bitmap->height);

	for (y = 0; y < source_bitmap->height; y++)
	{
		for (x = 0; x < source_bitmap->width; x++)
		{
			pixel32 source = *(pixel32 *)bitmap_2d_address(source_bitmap, x, y, 0);
			pixel32 destination = *(pixel32 *)bitmap_2d_address(destination_bitmap, x, y, 0);
			pixel32 result = PIXEL32_FROM_ARGB(
				PIN(PIXEL32_ALPHA(source) + PIXEL32_ALPHA(destination), 0, PIXEL32_COMPONENT_MASK),
				PIN(PIXEL32_RED(source) + PIXEL32_RED(destination), 0, PIXEL32_COMPONENT_MASK),
				PIN(PIXEL32_GREEN(source) + PIXEL32_GREEN(destination), 0, PIXEL32_COMPONENT_MASK),
				PIN(PIXEL32_BLUE(source) + PIXEL32_BLUE(destination), 0, PIXEL32_COMPONENT_MASK));

			*(pixel32 *)bitmap_2d_address(destination_bitmap, x, y, 0) = result;
		}
	}
}

void bitmap_convert_signed_components(bitmap_data *bitmap)
{
	pixel32 *pixels = (pixel32 *)bitmap_mipmap_address(bitmap, 0);
	long pixel_count = bitmap_get_pixel_count(bitmap);
	long pixel_index;

	match_assert(THIS_FILE, 662, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 663, bitmap->type==_bitmap_type_2d);

	for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
	{
		long a = PIXEL32_ALPHA(pixels[pixel_index]);
		long r = PIXEL32_RED(pixels[pixel_index]);
		long g = PIXEL32_GREEN(pixels[pixel_index]);
		long b = PIXEL32_BLUE(pixels[pixel_index]);

		r ^= (r & 0x80) ? 0x7f : 0;
		g ^= (g & 0x80) ? 0x7f : 0;
		b ^= (b & 0x80) ? 0x7f : 0;

		pixels[pixel_index] = PIXEL32_FROM_ARGB(a, r, g, b);
	}
}

bitmap_data *bitmap_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components)
{
	bitmap_data *result = NULL;

	match_assert(THIS_FILE, 694, bitmap_verify(source_bitmap, TRUE));

	if (scale <= 1)
	{
		result = bitmap_clone(source_bitmap);
	}
	else
	{
		switch (source_bitmap->type)
		{
		case _bitmap_type_2d:
			result = bitmap_2d_shrink(source_bitmap, scale, alpha_bias, gamma, ignore_zero_alpha, signed_components);
			break;
		case _bitmap_type_3d:
			result = bitmap_3d_shrink(source_bitmap, scale, alpha_bias, gamma, ignore_zero_alpha, signed_components);
			break;
		case _bitmap_type_cube_map:
			result = bitmap_cm_shrink(source_bitmap, scale, alpha_bias, gamma, ignore_zero_alpha, signed_components);
			break;
		default:
			match_vassert(THIS_FILE, 712, false, "### ERROR unupported bitmap type");
			break;
		}
	}

	return result;
}

static bitmap_data *bitmap_2d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components)
{
	bitmap_data *destination_bitmap = NULL;
	short destination_x;
	short destination_y;
	short scale_x;
	short scale_y;

	match_assert(THIS_FILE, 732, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 733, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 734, scale>1);
	match_assert(THIS_FILE, 735, gamma>0.0f);

	scale_x = MIN(scale, source_bitmap->width);
	scale_y = MIN(scale, source_bitmap->height);
	destination_x = source_bitmap->width / scale_x;
#ifdef TAG_BUILD
	destination_y = source_bitmap->height / scale_y;
#else
	long const height = source_bitmap->height / scale_y;
	destination_y = (short)height;
#endif

	destination_bitmap = bitmap_2d_new(destination_x, destination_y, 0, _bitmap_format_a8r8g8b8, 0);

	if (destination_bitmap && destination_bitmap->base_address)
	{
		real inverse_gamma = 1.0f / gamma;
		short shrunk_y;
		short shrunk_x;

		for (shrunk_y = 0; shrunk_y < destination_y; shrunk_y++)
		{
			for (shrunk_x = 0; shrunk_x < destination_x; shrunk_x++)
			{
				long used_pixel_count = 0;
				short local_y;

				if (!signed_components)
				{
					real alpha = 0.0f;
					real red = 0.0f;
					real green = 0.0f;
					real blue = 0.0f;
					pixel32 *destination_address = (pixel32 *)bitmap_2d_address(destination_bitmap, shrunk_x, shrunk_y, 0);

					for (local_y = 0; local_y < scale_y; local_y++)
					{
						for (short local_x = 0; local_x < scale_x; local_x++)
						{
							pixel32 pixel = *(pixel32 *)bitmap_2d_address(source_bitmap, shrunk_x * scale_x + local_x, shrunk_y * scale_y + local_y, 0);

							if (PIXEL32_ALPHA(pixel) || !ignore_zero_alpha)
							{
								alpha += PIXEL32_ALPHA(pixel);
								red += power(PIXEL32_RED(pixel), inverse_gamma);
								green += power(PIXEL32_GREEN(pixel), inverse_gamma);
								blue += power(PIXEL32_BLUE(pixel), inverse_gamma);
								used_pixel_count++;
							}
						}
					}

					if (used_pixel_count)
					{
						*destination_address = PIXEL32_FROM_ARGB(
							PIN(((long)alpha + used_pixel_count / 2) / used_pixel_count + alpha_bias, 0, PIXEL32_COMPONENT_MASK),
							(long)power(red / used_pixel_count, gamma),
							(long)power(green / used_pixel_count, gamma),
							(long)power(blue / used_pixel_count, gamma));
					}
					else
					{
						*destination_address = 0;
					}
				}
				else
				{
					struct signed_pixel32
					{
						char blue;
						char green;
						char red;
						char alpha;
					};

					real average[4];
					signed_pixel32 *destination_address = (signed_pixel32 *)bitmap_2d_address(destination_bitmap, shrunk_x, shrunk_y, 0);

					average[0] = 0.0f;
					average[1] = 0.0f;
					average[2] = 0.0f;
					average[3] = 0.0f;

					for (local_y = 0; local_y < scale_y; local_y++)
					{
						for (short local_x = 0; local_x < scale_x; local_x++)
						{
							signed_pixel32 pixel = *(signed_pixel32 *)bitmap_2d_address(source_bitmap, shrunk_x * scale_x + local_x, shrunk_y * scale_y + local_y, 0);

							if (PIXEL32_ALPHA(*(pixel32 *)&pixel) || !ignore_zero_alpha)
							{
								average[0] += pixel.blue;
								average[1] += pixel.green;
								average[2] += pixel.red;
								average[3] += pixel.alpha;
								used_pixel_count++;
							}
						}
					}

					if (used_pixel_count)
					{
						destination_address->blue = PIN((long)((average[0] + used_pixel_count / 2) / used_pixel_count), -SCHAR_MAX, SCHAR_MAX);
						destination_address->green = PIN((long)((average[1] + used_pixel_count / 2) / used_pixel_count), -SCHAR_MAX, SCHAR_MAX);
						destination_address->red = PIN((long)((average[2] + used_pixel_count / 2) / used_pixel_count), -SCHAR_MAX, SCHAR_MAX);
						destination_address->alpha = PIN((long)((average[3] + used_pixel_count / 2) / used_pixel_count), -SCHAR_MAX, SCHAR_MAX);
					}
					else
					{
						destination_address->blue = 0;
						destination_address->green = 0;
						destination_address->red = 0;
						destination_address->alpha = 0;
					}
				}
			}
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	return destination_bitmap;
}

static bitmap_data *bitmap_3d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components)
{
	bitmap_data *destination_bitmap = NULL;
	short destination_x;
	short destination_y;
	short destination_z;
	short scale_x;
	short scale_y;
	short scale_z;

	match_assert(THIS_FILE, 899, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 900, source_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 901, scale>1);
	match_assert(THIS_FILE, 902, gamma>0.0f);

	scale_x = MIN(scale, source_bitmap->width);
	scale_y = MIN(scale, source_bitmap->height);
	scale_z = MIN(scale, source_bitmap->depth);
	destination_x = source_bitmap->width / scale_x;
	destination_y = source_bitmap->height / scale_y;
	destination_z = source_bitmap->depth / scale_z;

	destination_bitmap = bitmap_3d_new(destination_x, destination_y, destination_z, 0, _bitmap_format_a8r8g8b8, 0);

	if (destination_bitmap && destination_bitmap->base_address)
	{
		real inverse_gamma = 1.0f / gamma;
		short shrunk_z;
		short shrunk_y;
		short shrunk_x;

		for (shrunk_z = 0; shrunk_z < destination_z; shrunk_z++)
		{
			for (shrunk_y = 0; shrunk_y < destination_y; shrunk_y++)
			{
				for (shrunk_x = 0; shrunk_x < destination_x; shrunk_x++)
				{
					if (!signed_components)
					{
						real alpha = 0.0f;
						real red = 0.0f;
						real green = 0.0f;
						real blue = 0.0f;
						long used_pixel_count = 0;
						short local_z;
						pixel32 *destination_address = (pixel32 *)bitmap_3d_address(destination_bitmap, shrunk_x, shrunk_y, shrunk_z, 0);

						for (local_z = 0; local_z < scale_z; local_z++)
						{
							for (short local_y = 0; local_y < scale_y; local_y++)
							{
								for (short local_x = 0; local_x < scale_x; local_x++)
								{
									pixel32 pixel = *(pixel32 *)bitmap_3d_address(
										source_bitmap,
										shrunk_x * scale_x + local_x,
										shrunk_y * scale_y + local_y,
										shrunk_z * scale_z + local_z,
										0);

									if (PIXEL32_ALPHA(pixel) || !ignore_zero_alpha)
									{
										alpha += PIXEL32_ALPHA(pixel);
										red += power(PIXEL32_RED(pixel), inverse_gamma);
										green += power(PIXEL32_GREEN(pixel), inverse_gamma);
										blue += power(PIXEL32_BLUE(pixel), inverse_gamma);
										used_pixel_count++;
									}
								}
							}
						}

						if (used_pixel_count)
						{
							*destination_address = PIXEL32_FROM_ARGB(
								PIN(((long)alpha + used_pixel_count / 2) / used_pixel_count + alpha_bias, 0, PIXEL32_COMPONENT_MASK),
								(long)power(red / used_pixel_count, gamma),
								(long)power(green / used_pixel_count, gamma),
								(long)power(blue / used_pixel_count, gamma));
						}
						else
						{
							*destination_address = 0;
						}
					}
					else
					{
						struct signed_pixel32
						{
							char blue;
							char green;
							char red;
							char alpha;
						};

						real average[4];
						long used_pixel_count = 0;
						short local_z;
						signed_pixel32 *destination_address = (signed_pixel32 *)bitmap_3d_address(destination_bitmap, shrunk_x, shrunk_y, shrunk_z, 0);

						average[0] = 0.0f;
						average[1] = 0.0f;
						average[2] = 0.0f;
						average[3] = 0.0f;

						for (local_z = 0; local_z < scale_z; local_z++)
						{
							for (short local_y = 0; local_y < scale_y; local_y++)
							{
								for (short local_x = 0; local_x < scale_x; local_x++)
								{
									signed_pixel32 pixel = *(signed_pixel32 *)bitmap_3d_address(
										source_bitmap,
										shrunk_x * scale_x + local_x,
										shrunk_y * scale_y + local_y,
										shrunk_z * scale_z + local_z,
										0);

									if (PIXEL32_ALPHA(*(pixel32 *)&pixel) || !ignore_zero_alpha)
									{
										average[0] += pixel.blue;
										average[1] += pixel.green;
										average[2] += pixel.red;
										average[3] += pixel.alpha;
										used_pixel_count++;
									}
								}
							}
						}

						if (used_pixel_count)
						{
							destination_address->blue = PIN((long)((average[0] + used_pixel_count / 2) / used_pixel_count), -SCHAR_MAX, SCHAR_MAX);
							destination_address->green = PIN((long)((average[1] + used_pixel_count / 2) / used_pixel_count), -SCHAR_MAX, SCHAR_MAX);
							destination_address->red = PIN((long)((average[2] + used_pixel_count / 2) / used_pixel_count), -SCHAR_MAX, SCHAR_MAX);
							destination_address->alpha = PIN((long)((average[3] + used_pixel_count / 2) / used_pixel_count), -SCHAR_MAX, SCHAR_MAX);
						}
						else
						{
							destination_address->blue = 0;
							destination_address->green = 0;
							destination_address->red = 0;
							destination_address->alpha = 0;
						}
					}
				}
			}
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	return destination_bitmap;
}

static bitmap_data *bitmap_cm_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components)
{
	bitmap_data *destination_bitmap = NULL;

	match_assert(THIS_FILE, 1079, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 1080, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1081, scale>1);

	destination_bitmap = bitmap_cube_map_new(source_bitmap->width / MIN(scale, source_bitmap->width), 0, _bitmap_format_a8r8g8b8, 0);

	if (destination_bitmap && destination_bitmap->base_address)
	{
		bitmap_data *face_bitmap = NULL;

		face_bitmap = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, _bitmap_format_a8r8g8b8, 0);

		if (face_bitmap && face_bitmap->base_address)
		{
			for (short face_index = 0; face_index < k_faces_per_cube_count; face_index++)
			{
				bitmap_data *shrunk_bitmap = NULL;

				bitmap_cube_map_face_extract(source_bitmap, 0, face_index, face_bitmap);
				shrunk_bitmap = bitmap_2d_shrink(face_bitmap, scale, alpha_bias, gamma, ignore_zero_alpha, signed_components);

				if (shrunk_bitmap && shrunk_bitmap->base_address)
				{
					bitmap_cube_map_face_insert(shrunk_bitmap, destination_bitmap, 0, face_index);
				}

				bitmap_delete(shrunk_bitmap);
			}
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2382).c_str());
#else
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
		}

		bitmap_delete(face_bitmap);
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	return destination_bitmap;
}

void bitmap_fade(bitmap_data *bitmap, unsigned long fade_color, real fade_amount, bool signed_components)
{
	match_assert(THIS_FILE, 1148, bitmap_verify(bitmap, TRUE));

	if (fade_amount > 0.0f)
	{
		long fade = (unsigned long)floor(PIN(fade_amount, 0.0f, 1.0f)*256.0f + 0.5f);
		long inverse_fade = 256 - fade;
		long pixel_count = bitmap_get_pixel_count(bitmap);
		long pixel_index;

		if (!signed_components)
		{
			pixel32 *pixels = (pixel32 *)bitmap_mipmap_address(bitmap, 0);

			/* Fade to the average color of the bitmap instead of the one passed in. */
			{
				long sum_alpha = 0;
				long sum_red = 0;
				long sum_green = 0;
				long sum_blue = 0;

				for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
				{
					pixel32 pixel = pixels[pixel_index];

					sum_alpha += PIXEL32_ALPHA(pixel);
					sum_red += PIXEL32_RED(pixel);
					sum_green += PIXEL32_GREEN(pixel);
					sum_blue += PIXEL32_BLUE(pixel);
				}

				fade_color = PIXEL32_FROM_ARGB(
					(sum_alpha + pixel_count/2)/pixel_count,
					(sum_red + pixel_count/2)/pixel_count,
					(sum_green + pixel_count/2)/pixel_count,
					(sum_blue + pixel_count/2)/pixel_count);
			}

			long fade_alpha = PIXEL32_ALPHA(fade_color)*fade;
			long fade_red = PIXEL32_RED(fade_color)*fade;
			long fade_green = PIXEL32_GREEN(fade_color)*fade;
			unsigned long fade_blue = PIXEL32_BLUE(fade_color)*fade;

			for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
			{
				pixel32 pixel = pixels[pixel_index];

				pixel = PIXEL32_FROM_ARGB(
					(PIXEL32_ALPHA(pixel)*inverse_fade + fade_alpha + PIXEL32_ONE_HALF)>>8,
					(PIXEL32_RED(pixel)*inverse_fade + fade_red + PIXEL32_ONE_HALF)>>8,
					(PIXEL32_GREEN(pixel)*inverse_fade + fade_green + PIXEL32_ONE_HALF)>>8,
					(PIXEL32_BLUE(pixel)*inverse_fade + fade_blue + PIXEL32_ONE_HALF)>>8);
				pixels[pixel_index] = pixel;
			}
		}
		else
		{
			char *components = (char *)bitmap_mipmap_address(bitmap, 0);

			for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
			{
				components[0] = (char)(components[0]*(1.0f - fade_amount));
				components[1] = (char)(components[1]*(1.0f - fade_amount));
				components[2] = (char)(components[2]*(1.0f - fade_amount));
				components[3] = (char)(components[3]*(1.0f - fade_amount));
				components += 4;
			}
		}
	}
}

void bitmap_smooth(bitmap_data *bitmap, real filter_size)
{
	/* an original bug: a filter has 2*size + 1 coefficients, so from a size of 5 on this is too short and is read past its end */
	static short filter_coefficients[MAXIMUM_FILTER_SIZE];
	short integer_filter_size = (short)floor(filter_size);

	match_assert(THIS_FILE, 1231, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1232, filter_size<=(real)MAXIMUM_FILTER_SIZE);

	if (integer_filter_size > 0.0f)
	{
		short i;

		csmemset(filter_coefficients, 0, sizeof(filter_coefficients));

		for (i = 2*integer_filter_size; i >= 0; i--)
		{
			short j;

			for (j = MAXIMUM_FILTER_SIZE - 1; j > 0; j--)
			{
				filter_coefficients[j] += filter_coefficients[j - 1];
			}

			filter_coefficients[0] = 1;
		}

		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			bitmap_2d_smooth(bitmap, integer_filter_size, filter_coefficients);
			break;
		case _bitmap_type_3d:
			bitmap_3d_smooth(bitmap, integer_filter_size, filter_coefficients);
			break;
		case _bitmap_type_cube_map:
			bitmap_cm_smooth(bitmap, integer_filter_size, filter_coefficients);
			break;
		default:
			match_vassert(THIS_FILE, 1269, false, "### ERROR unsupported bitmap type");
		}
	}
}

static void bitmap_2d_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients)
{
	match_assert(THIS_FILE, 1281, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1282, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1283, filter_coefficients);

	if (bitmap->width >= filter_size && bitmap->height >= filter_size)
	{
		long bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
		pixel32 *pixels = (pixel32 *)bitmap_mipmap_address(bitmap, 0);
		pixel32 *buffer = (pixel32 *)match_malloc(THIS_FILE, 1294, bitmap_data_size);

		if (buffer)
		{
			short pixel_y;
			short pixel_x;

			for (pixel_y = 0; pixel_y < bitmap->height; pixel_y++)
			{
				for (pixel_x = 0; pixel_x < bitmap->width; pixel_x++)
				{
					long alpha = 0;
					long red = 0;
					long green = 0;
					long blue = 0;
					short i;

					for (i = -filter_size; i <= filter_size; i++)
					{
						short x = (pixel_x + i + bitmap->width)%bitmap->width;
						pixel32 pixel = pixels[x + pixel_y*bitmap->width];
						long coefficient = filter_coefficients[i + filter_size];

						alpha += PIXEL32_ALPHA(pixel)*coefficient;
						red += PIXEL32_RED(pixel)*coefficient;
						green += PIXEL32_GREEN(pixel)*coefficient;
						blue += PIXEL32_BLUE(pixel)*coefficient;
					}

					buffer[pixel_x + pixel_y*bitmap->width] = PIXEL32_FROM_ARGB(
						ROUNDED_SHIFT_RIGHT(alpha, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(red, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(green, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(blue, 2*filter_size));
				}
			}

			{
				pixel32 *swap = pixels;

				pixels = buffer;
				buffer = swap;
			}

			for (pixel_y = 0; pixel_y < bitmap->height; pixel_y++)
			{
				for (pixel_x = 0; pixel_x < bitmap->width; pixel_x++)
				{
					long alpha = 0;
					long red = 0;
					long green = 0;
					long blue = 0;
					short i;

					for (i = -filter_size; i <= filter_size; i++)
					{
						short y = (pixel_y + i + bitmap->height)%bitmap->height;
						pixel32 pixel = pixels[pixel_x + y*bitmap->width];
						long coefficient = filter_coefficients[i + filter_size];

						alpha += PIXEL32_ALPHA(pixel)*coefficient;
						red += PIXEL32_RED(pixel)*coefficient;
						green += PIXEL32_GREEN(pixel)*coefficient;
						blue += PIXEL32_BLUE(pixel)*coefficient;
					}

					buffer[pixel_x + pixel_y*bitmap->width] = PIXEL32_FROM_ARGB(
						ROUNDED_SHIFT_RIGHT(alpha, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(red, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(green, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(blue, 2*filter_size));
				}
			}

			match_free(THIS_FILE, 1366, pixels);
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2384).c_str());
#else
			error(_error_silent, "### ERROR failed to allocate temporary buffer");
#endif
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2385).c_str());
#else
		error(_error_silent, "### WARNING tried to smooth a bitmap with a filter which is too large");
#endif
	}
}

static void bitmap_3d_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients)
{
	match_assert(THIS_FILE, 1394, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1395, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1396, filter_coefficients);

	if (bitmap->width >= filter_size && bitmap->height >= filter_size && bitmap->depth >= filter_size)
	{
		long bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
		pixel32 *pixels = (pixel32 *)bitmap_mipmap_address(bitmap, 0);
		pixel32 *buffer = (pixel32 *)match_malloc(THIS_FILE, 1407, bitmap_data_size);

		if (buffer)
		{
			short voxel_z;
			short voxel_y;
			short voxel_x;

			for (voxel_z = 0; voxel_z < bitmap->depth; voxel_z++)
			{
				for (voxel_y = 0; voxel_y < bitmap->height; voxel_y++)
				{
					for (voxel_x = 0; voxel_x < bitmap->width; voxel_x++)
					{
						long alpha = 0;
						long red = 0;
						long green = 0;
						long blue = 0;
						short i;

						for (i = -filter_size; i <= filter_size; i++)
						{
							short x = (voxel_x + i + bitmap->width)%bitmap->width;
							pixel32 pixel = pixels[x + bitmap->width*(voxel_y + bitmap->height*voxel_z)];
							long coefficient = filter_coefficients[i + filter_size];

							alpha += PIXEL32_ALPHA(pixel)*coefficient;
							red += PIXEL32_RED(pixel)*coefficient;
							green += PIXEL32_GREEN(pixel)*coefficient;
							blue += PIXEL32_BLUE(pixel)*coefficient;
						}

						buffer[voxel_x + bitmap->width*(voxel_y + bitmap->height*voxel_z)] = PIXEL32_FROM_ARGB(
							ROUNDED_SHIFT_RIGHT(alpha, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(red, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(green, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(blue, 2*filter_size));
					}
				}
			}

			{
				pixel32 *swap = pixels;

				pixels = buffer;
				buffer = swap;
			}

			for (voxel_z = 0; voxel_z < bitmap->depth; voxel_z++)
			{
				for (voxel_y = 0; voxel_y < bitmap->height; voxel_y++)
				{
					for (voxel_x = 0; voxel_x < bitmap->width; voxel_x++)
					{
						long alpha = 0;
						long red = 0;
						long green = 0;
						long blue = 0;
						short i;

						for (i = -filter_size; i <= filter_size; i++)
						{
							short y = (voxel_y + i + bitmap->height)%bitmap->height;
							pixel32 pixel = pixels[voxel_x + bitmap->width*(y + bitmap->height*voxel_z)];
							long coefficient = filter_coefficients[i + filter_size];

							alpha += PIXEL32_ALPHA(pixel)*coefficient;
							red += PIXEL32_RED(pixel)*coefficient;
							green += PIXEL32_GREEN(pixel)*coefficient;
							blue += PIXEL32_BLUE(pixel)*coefficient;
						}

						buffer[voxel_x + bitmap->width*(voxel_y + bitmap->height*voxel_z)] = PIXEL32_FROM_ARGB(
							ROUNDED_SHIFT_RIGHT(alpha, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(red, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(green, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(blue, 2*filter_size));
					}
				}
			}

			{
				pixel32 *swap = pixels;

				pixels = buffer;
				buffer = swap;
			}

			for (voxel_z = 0; voxel_z < bitmap->depth; voxel_z++)
			{
				for (voxel_y = 0; voxel_y < bitmap->height; voxel_y++)
				{
					for (voxel_x = 0; voxel_x < bitmap->width; voxel_x++)
					{
						long alpha = 0;
						long red = 0;
						long green = 0;
						long blue = 0;
						short i;

						for (i = -filter_size; i <= filter_size; i++)
						{
							short z = (voxel_z + i + bitmap->depth)%bitmap->depth;
							pixel32 pixel = pixels[voxel_x + bitmap->width*(voxel_y + bitmap->height*z)];
							long coefficient = filter_coefficients[i + filter_size];

							alpha += PIXEL32_ALPHA(pixel)*coefficient;
							red += PIXEL32_RED(pixel)*coefficient;
							green += PIXEL32_GREEN(pixel)*coefficient;
							blue += PIXEL32_BLUE(pixel)*coefficient;
						}

						buffer[voxel_x + bitmap->width*(voxel_y + bitmap->height*voxel_z)] = PIXEL32_FROM_ARGB(
							ROUNDED_SHIFT_RIGHT(alpha, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(red, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(green, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(blue, 2*filter_size));
					}
				}
			}

			csmemcpy(pixels, buffer, bitmap_data_size);
			match_free(THIS_FILE, 1526, buffer);
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2384).c_str());
#else
			error(_error_silent, "### ERROR failed to allocate temporary buffer");
#endif
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2385).c_str());
#else
		error(_error_silent, "### WARNING tried to smooth a bitmap with a filter which is too large");
#endif
	}
}

static void bitmap_cm_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients)
{
	match_assert(THIS_FILE, 1554, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1555, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1556, filter_coefficients);

#ifdef TAG_BUILD
	error(_error_silent, c_string_resource(2386).c_str());
#else
	error(_error_silent, "### WARNING tried to smooth a cube map");
#endif
}

void bitmap_sharpen(bitmap_data *bitmap, real sharpen_amount)
{
	static short positive_table[PIXEL32_MAXIMUM_COMPONENT];
	static short negative_table[PIXEL32_MAXIMUM_COMPONENT];

	match_assert(THIS_FILE, 1571, bitmap_verify(bitmap, TRUE));

	if (sharpen_amount > 0.0f)
	{
		short percent = PIN((short)(100.0f*sharpen_amount), 0, 100);
		short normalizer = FLOOR(100 - percent, 1);
		short i;

		for (i = 0; i < PIXEL32_MAXIMUM_COMPONENT; i++)
		{
			positive_table[i] = (100*i)/normalizer;
			negative_table[i] = (percent*i/8)/normalizer;
		}

		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			bitmap_2d_sharpen(bitmap, sharpen_amount, positive_table, negative_table);
			break;
		case _bitmap_type_3d:
			bitmap_3d_sharpen(bitmap, sharpen_amount, positive_table, negative_table);
			break;
		case _bitmap_type_cube_map:
			bitmap_cm_sharpen(bitmap, sharpen_amount, positive_table, negative_table);
			break;
		default:
			match_vassert(THIS_FILE, 1601, false, "### ERROR unsupported bitmap type");
		}
	}
}

static void bitmap_2d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 1614, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1615, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1616, positive_table);
	match_assert(THIS_FILE, 1617, negative_table);

	if (bitmap->width >= 3 && bitmap->height >= 3)
	{
		long bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
		pixel32 *buffer = (pixel32 *)match_malloc(THIS_FILE, 1626, bitmap_data_size);

		if (buffer)
		{
			short y;

			for (y = 0; y < bitmap->height; y++)
			{
				short previous_y_index = (y > 0) ? y - 1 : bitmap->height - 1;
				short next_y_index = (y < bitmap->height - 1) ? y + 1 : 0;
				byte const *previous_row = (byte const *)bitmap_2d_address(bitmap, 0, previous_y_index, 0);
				byte const *center_row = (byte const *)bitmap_2d_address(bitmap, 0, y, 0);
				byte const *next_row = (byte const *)bitmap_2d_address(bitmap, 0, next_y_index, 0);
				byte *dest_row = (byte *)(buffer + y*bitmap->width);
				short stop_index;
				short i;

				for (i = 0, stop_index = sizeof(pixel32); i < stop_index; i++)
				{
					short wrapped_i = i + sizeof(pixel32)*bitmap->width;

					dest_row[i] = (byte)PIN(-negative_table[previous_row[wrapped_i - 4]]
						- negative_table[previous_row[i]]
						- negative_table[previous_row[i + 4]]
						- negative_table[center_row[wrapped_i - 4]]
						+ positive_table[center_row[i]]
						- negative_table[center_row[i + 4]]
						- negative_table[next_row[wrapped_i - 4]]
						- negative_table[next_row[i]]
						- negative_table[next_row[i + 4]], 0, PIXEL32_COMPONENT_MASK);
				}

				for (stop_index += sizeof(pixel32)*(bitmap->width - 2); i < stop_index; i++)
				{
					dest_row[i] = (byte)PIN(-negative_table[previous_row[i - 4]]
						- negative_table[previous_row[i]]
						- negative_table[previous_row[i + 4]]
						- negative_table[center_row[i - 4]]
						+ positive_table[center_row[i]]
						- negative_table[center_row[i + 4]]
						- negative_table[next_row[i - 4]]
						- negative_table[next_row[i]]
						- negative_table[next_row[i + 4]], 0, PIXEL32_COMPONENT_MASK);
				}

				for (stop_index += sizeof(pixel32); i < stop_index; i++)
				{
					short wrapped_i = i - sizeof(pixel32)*bitmap->width;

					dest_row[i] = (byte)PIN(-negative_table[previous_row[i - 4]]
						- negative_table[previous_row[i]]
						- negative_table[previous_row[wrapped_i + 4]]
						- negative_table[center_row[i - 4]]
						+ positive_table[center_row[i]]
						- negative_table[center_row[wrapped_i + 4]]
						- negative_table[next_row[i - 4]]
						- negative_table[next_row[i]]
						- negative_table[next_row[wrapped_i + 4]], 0, PIXEL32_COMPONENT_MASK);
				}
			}

			csmemcpy(bitmap_mipmap_address(bitmap, 0), buffer, bitmap_data_size);
			match_free(THIS_FILE, 1683, buffer);
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2384).c_str());
#else
			error(_error_silent, "### ERROR failed to allocate temporary buffer");
#endif
		}
	}
}

static void bitmap_3d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 1704, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1705, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1706, positive_table);
	match_assert(THIS_FILE, 1707, negative_table);

#ifdef TAG_BUILD
	error(_error_silent, c_string_resource(2387).c_str());
#else
	error(_error_silent, "### WARNING tried to sharpen a 3d bitmap");
#endif
}

static void bitmap_cm_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 1724, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1725, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1726, positive_table);
	match_assert(THIS_FILE, 1727, negative_table);

#ifdef TAG_BUILD
	error(_error_silent, c_string_resource(2388).c_str());
#else
	error(_error_silent, "### WARNING tried to sharpen a cube map");
#endif
}

void bitmap_alpha_bleed(bitmap_data *bitmap, short passes)
{
	match_assert(THIS_FILE, 1742, bitmap_verify(bitmap, TRUE));

	if (passes > 0)
	{
		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			bitmap_2d_alpha_bleed(bitmap, passes);
			break;
		case _bitmap_type_3d:
			bitmap_3d_alpha_bleed(bitmap, passes);
			break;
		case _bitmap_type_cube_map:
			bitmap_cm_alpha_bleed(bitmap, passes);
			break;
		default:
			match_vassert(THIS_FILE, 1756, false, "### ERROR unsupported bitmap type");
		}
	}
}

static void bitmap_2d_alpha_bleed(bitmap_data *bitmap, short passes)
{
	long bitmap_data_size;
	pixel32 *buffer;

	match_assert(THIS_FILE, 1769, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1770, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1771, passes>0);

	bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
	buffer = (pixel32 *)match_malloc(THIS_FILE, 1774, bitmap_data_size);

	if (buffer)
	{
		short pass;

		for (pass = 0; pass < passes; pass++)
		{
			short y;

			for (y = 0; y < bitmap->height; y++)
			{
				pixel32 const *source = (pixel32 const *)bitmap_2d_address(bitmap, 0, y, 0);
				pixel32 *destination = buffer + y*bitmap->width;
				short x;

				for (x = 0; x < bitmap->width; x++)
				{
					pixel32 pixel = source[x];

					if (!PIXEL32_ALPHA(pixel))
					{
						bool found = false;
						short dy;

						for (dy = -1; !found && dy <= 1; dy++)
						{
							short dx;

							for (dx = -1; !found && dx <= 1; dx++)
							{
								short neighbor_x = x + dx;
								short neighbor_y = y + dy;

								if (neighbor_x >= 0 && neighbor_y >= 0 && neighbor_x < bitmap->width && neighbor_y < bitmap->height)
								{
									pixel32 neighbor = *(pixel32 *)bitmap_2d_address(bitmap, neighbor_x, neighbor_y, 0);

									if (neighbor)
									{
										pixel = PIXEL32_RGB_BITS(neighbor);
										found = true;
									}
								}
							}
						}
					}

					destination[x] = pixel;
				}
			}

			csmemcpy(bitmap_mipmap_address(bitmap, 0), buffer, bitmap_data_size);
		}

		match_free(THIS_FILE, 1838, buffer);
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2384).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary buffer");
#endif
	}
}

static void bitmap_3d_alpha_bleed(bitmap_data *bitmap, short passes)
{
	bitmap_data *slice_bitmap = NULL;

	match_assert(THIS_FILE, 1858, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1859, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1860, passes>0);

	slice_bitmap = bitmap_2d_new(bitmap->width, bitmap->height, 0, bitmap->format, 0);

	if (slice_bitmap && slice_bitmap->base_address)
	{
		short slice_index;

		for (slice_index = 0; slice_index < bitmap->depth; slice_index++)
		{
			bitmap_3d_slice_extract(bitmap, 0, slice_index, slice_bitmap);
			bitmap_2d_alpha_bleed(slice_bitmap, passes);
			bitmap_3d_slice_insert(slice_bitmap, bitmap, 0, slice_index);
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	bitmap_delete(slice_bitmap);
}

static void bitmap_cm_alpha_bleed(bitmap_data *bitmap, short passes)
{
	match_assert(THIS_FILE, 1910, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1911, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1912, passes>0);

#ifdef TAG_BUILD
	error(_error_silent, c_string_resource(2389).c_str());
#else
	error(_error_silent, "### WARNING tried to alpha-bleed a cube map (skipping)");
#endif
}

void bitmap_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes)
{
	match_assert(THIS_FILE, 1931, bitmap_verify(bitmap, TRUE));

	if (bump_height > 0.0f)
	{
		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			bitmap_2d_height_map(bitmap, use_sharp_filter, clamp, bump_height, usage, swap_axes);
			break;
		case _bitmap_type_3d:
			bitmap_3d_height_map(bitmap, use_sharp_filter, clamp, bump_height, usage, swap_axes);
			break;
		case _bitmap_type_cube_map:
			bitmap_cm_height_map(bitmap, use_sharp_filter, clamp, bump_height, usage, swap_axes);
			break;
		default:
			match_vassert(THIS_FILE, 1945, false, "### ERROR unsupported bitmap type");
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2390).c_str());
#else
		error(_error_silent, "### WARNING importing special-effect bump map with zero-height");
#endif
	}
}

static void bitmap_2d_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes)
{
	long pixel_data_size;
	pixel32 *buffer;

	match_assert(THIS_FILE, 1970, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1971, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1972, bump_height>0.0f);

	pixel_data_size = bitmap_get_pixel_data_size(bitmap);
	buffer = (pixel32 *)match_malloc(THIS_FILE, 1975, pixel_data_size);

	if (buffer)
	{
		real scale = bitmap->height * bump_height / 255.0f;
		short y;

		for (y = 0; y < bitmap->height; y++)
		{
			short x;

			for (x = 0; x < bitmap->width; x++)
			{
				long row;
				long column;
				long cols[3];
				long rows[3];
				real z[3][3];
				real_vector3d normal;
				long filter_index;

				filter_index = use_sharp_filter ? _height_map_filter_central_difference : _height_map_filter_sobel;

				cols[0] = x == 0 ? (clamp ? 0 : bitmap->width - 1) : x - 1;
				cols[1] = x;
				cols[2] = x == bitmap->width - 1 ? (clamp ? bitmap->width - 1 : 0) : x + 1;

				rows[0] = y == 0 ? (clamp ? 0 : bitmap->height - 1) : y - 1;
				rows[1] = y;
				rows[2] = y == bitmap->height - 1 ? (clamp ? bitmap->height - 1 : 0) : y + 1;

				for (row = 0; row <= 2; row++)
				{
					for (column = 0; column <= 2; column++)
					{
						pixel32 pixel = *(pixel32 *)bitmap_2d_address(bitmap, (short)cols[column], (short)rows[row], 0);

						z[row][column] = PIXEL32_RED(pixel) * scale;
					}
				}

				switch (filter_index)
				{
				case _height_map_filter_central_difference:
				{
					real dx = -1.0f * z[1][0] + 1.0f * z[1][2];
					real dy = -1.0f * z[0][1] + 1.0f * z[2][1];

					normal.i = -dx / 2.0f;
					normal.j = -dy / 2.0f;
					normal.k = 1.0f;
					break;
				}
				case _height_map_filter_sobel:
				{
					real dx = -1.0f * z[0][0] + 1.0f * z[0][2]
						+ -2.0f * z[1][0] + 2.0f * z[1][2]
						+ -1.0f * z[2][0] + 1.0f * z[2][2];
					real dy = -1.0f * z[0][0] + 1.0f * z[2][0]
						+ -2.0f * z[0][1] + 2.0f * z[2][1]
						+ -1.0f * z[0][2] + 1.0f * z[2][2];

					normal.i = -dx / 8.0f;
					normal.j = -dy / 8.0f;
					normal.k = 1.0f;
					break;
				}
				default:
					match_unreachable(THIS_FILE, 2176);
				}

				{
					pixel32 output_alpha = PIXEL32_ALPHA(*(pixel32 *)bitmap_2d_address(bitmap, x, y, 0));
					pixel32 pixel_green = PIXEL32_GREEN(*(pixel32 *)bitmap_2d_address(bitmap, x, y, 0));
					pixel32 output_red;
					pixel32 output_green;
					pixel32 output_blue;
					pixel32 packed_color = 0;

					normalize3d(&normal);

					output_alpha = PIXEL32_ALPHA(*(pixel32 *)bitmap_2d_address(bitmap, x, y, 0));
					output_red = PIN(real_to_long_round(((normal.i + 1.0f) / 2.0f) * 255.0f + 0.5f), 0, 255);
					output_green = PIN(real_to_long_round(((normal.j + 1.0f) / 2.0f) * 255.0f + 0.5f), 0, 255);
					output_blue = PIN(real_to_long_round(((normal.k + 1.0f) / 2.0f) * 255.0f + 0.5f), 0, 255);

					if (swap_axes)
					{
						pixel32 temp = output_red;

						output_red = output_green;
						output_green = temp;
					}

					switch (usage)
					{
					case _bitmap_group_usage_height_map_blue_255:
						packed_color = PIXEL32_FROM_ARGB(output_alpha, output_red, output_green, 255);
						break;
					case _bitmap_group_usage_height_map_a8l8:
						packed_color = PIXEL32_FROM_ARGB(output_green, output_red, output_red, output_red);
						break;
					case _bitmap_group_usage_height_map_g8b8:
						packed_color = PIXEL32_FROM_ARGB(255, 0, output_green, output_red);
						break;
					case _bitmap_group_usage_height_map_g8b8_with_alpha:
						packed_color = PIXEL32_FROM_ARGB(output_alpha, pixel_green, output_green, output_red);
						break;
					default:
						packed_color = PIXEL32_FROM_ARGB(output_alpha, output_red, output_green, output_blue);
						break;
					}

					buffer[x + y * bitmap->width] = packed_color;
				}
			}
		}

		csmemcpy(bitmap_mipmap_address(bitmap, 0), buffer, pixel_data_size);
		match_free(THIS_FILE, 2230, buffer);
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2384).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary buffer");
#endif
	}
}

static void bitmap_3d_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes)
{
	bitmap_data *slice_bitmap = NULL;

	match_assert(THIS_FILE, 2254, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 2255, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 2256, bump_height>0.0f);

	slice_bitmap = bitmap_2d_new(bitmap->width, bitmap->height, 0, bitmap->format, 0);

	if (slice_bitmap && slice_bitmap->base_address)
	{
		short slice_index;

		for (slice_index = 0; slice_index < bitmap->depth; slice_index++)
		{
			bitmap_3d_slice_extract(bitmap, 0, slice_index, slice_bitmap);
			bitmap_2d_height_map(slice_bitmap, use_sharp_filter, clamp, bump_height, usage, swap_axes);
			bitmap_3d_slice_insert(slice_bitmap, bitmap, 0, slice_index);
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	bitmap_delete(slice_bitmap);
}

static void bitmap_cm_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes)
{
	match_assert(THIS_FILE, 2314, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 2315, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 2316, bump_height>0.0f);

#ifdef TAG_BUILD
	error(_error_silent, c_string_resource(2391).c_str());
#else
	error(_error_silent, "### WARNING tried to use a cube map as a height map");
#endif
}

void bitmap_vector_map(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 2330, bitmap_verify(bitmap, TRUE));

	switch (bitmap->type)
	{
	case _bitmap_type_2d:
		bitmap_2d_vector_map(bitmap);
		break;
	case _bitmap_type_3d:
		bitmap_3d_vector_map(bitmap);
		break;
	case _bitmap_type_cube_map:
		bitmap_cm_vector_map(bitmap);
		break;
	default:
		match_vassert(THIS_FILE, 2344, false, "### ERROR unsupported bitmap type");
	}
}

static void bitmap_2d_vector_map(bitmap_data *bitmap)
{
	long pixel_data_size;
	pixel32 *buffer;

	match_assert(THIS_FILE, 2356, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 2357, bitmap->type==_bitmap_type_2d);

	pixel_data_size = bitmap_get_pixel_data_size(bitmap);
	buffer = (pixel32 *)match_malloc(THIS_FILE, 2360, pixel_data_size);

	if (buffer)
	{
		short y;

		for (y = 0; y < bitmap->height; y++)
		{
			short x;

			for (x = 0; x < bitmap->width; x++)
			{
				pixel32 pixel = *(pixel32 *)bitmap_2d_address(bitmap, x, y, 0);
				real_vector3d normal;

				set_real_vector3d(
					&normal,
					PIXEL32_RED(pixel) / 127.5f - 1.0f,
					PIXEL32_GREEN(pixel) / 127.5f - 1.0f,
					PIXEL32_BLUE(pixel) / 127.5f - 1.0f);
				normalize3d(&normal);

				buffer[x + y * bitmap->width] = PIXEL32_FROM_ARGB(
					PIXEL32_ALPHA(pixel),
					real_to_long_round((1.0f + normal.i) * 127.5f + 0.5f),
					real_to_long_round((1.0f + normal.j) * 127.5f + 0.5f),
					real_to_long_round((1.0f + normal.k) * 127.5f + 0.5f));
			}
		}

		csmemcpy(bitmap_mipmap_address(bitmap, 0), buffer, pixel_data_size);
		match_free(THIS_FILE, 2393, buffer);
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2384).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary buffer");
#endif
	}
}

static void bitmap_3d_vector_map(bitmap_data *bitmap)
{
	bitmap_data *slice_bitmap = NULL;

	match_assert(THIS_FILE, 2412, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 2413, bitmap->type==_bitmap_type_3d);

	slice_bitmap = bitmap_2d_new(bitmap->width, bitmap->height, 0, bitmap->format, 0);

	if (slice_bitmap && slice_bitmap->base_address)
	{
		short slice_index;

		for (slice_index = 0; slice_index < bitmap->depth; slice_index++)
		{
			bitmap_3d_slice_extract(bitmap, 0, slice_index, slice_bitmap);
			bitmap_2d_vector_map(slice_bitmap);
			bitmap_3d_slice_insert(slice_bitmap, bitmap, 0, slice_index);
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	bitmap_delete(slice_bitmap);
}

static void bitmap_cm_vector_map(bitmap_data *bitmap)
{
	bitmap_data *face_bitmap = NULL;

	match_assert(THIS_FILE, 2463, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 2464, bitmap->type==_bitmap_type_cube_map);

	face_bitmap = bitmap_2d_new(bitmap->width, bitmap->height, 0, bitmap->format, 0);

	if (face_bitmap && face_bitmap->base_address)
	{
		short face_index;

		for (face_index = 0; face_index < k_faces_per_cube_count; face_index++)
		{
			bitmap_cube_map_face_extract(bitmap, 0, face_index, face_bitmap);
			bitmap_2d_vector_map(face_bitmap);
			bitmap_cube_map_face_insert(face_bitmap, bitmap, 0, face_index);
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	bitmap_delete(face_bitmap);
}

void bitmap_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	match_assert(THIS_FILE, 2559, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 2561, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 2562, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2563, MAX(1, destination_bitmap->width >>destination_mipmap_index)==source_bitmap->width);
	match_assert(THIS_FILE, 2564, MAX(1, destination_bitmap->height>>destination_mipmap_index)==source_bitmap->height);
	match_assert(THIS_FILE, 2565, MAX(1, destination_bitmap->depth >>destination_mipmap_index)==source_bitmap->depth);
	match_assert(THIS_FILE, 2566, TEST_BIT(destination_bitmap->flags, _bitmap_compressed_bit));

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		bitmap_2d_compress_to_mipmap(source_bitmap, destination_bitmap, destination_mipmap_index, transparent_color);
		break;
	case _bitmap_type_3d:
		bitmap_3d_compress_to_mipmap(source_bitmap, destination_bitmap, destination_mipmap_index, transparent_color);
		break;
	case _bitmap_type_cube_map:
		bitmap_cm_compress_to_mipmap(source_bitmap, destination_bitmap, destination_mipmap_index, transparent_color);
		break;
	default:
		match_vassert(THIS_FILE, 2582, false, "### ERROR unsupported bitmap type");
	}

	return;
}

static void bitmap_2d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	match_assert(THIS_FILE, 2594, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 2595, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 2597, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 2598, destination_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 2599, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2600, MAX(1, destination_bitmap->width >>destination_mipmap_index)== source_bitmap->width);
	match_assert(THIS_FILE, 2601, MAX(1, destination_bitmap->height>>destination_mipmap_index)== source_bitmap->height);
	match_assert(THIS_FILE, 2602, MAX(1, destination_bitmap->depth >>destination_mipmap_index)== source_bitmap->depth);
	match_assert(THIS_FILE, 2603, TEST_BIT(destination_bitmap->flags, _bitmap_compressed_bit));

	{
		HRESULT hr;

		/* The compression is done by D3DX, which needs a device of its own. */
		if (!g_hack_private_d3d)
		{
			g_hack_private_d3d = Direct3DCreate9(D3D9_SDK_VERSION);
			match_assert(THIS_FILE, 2639, g_hack_private_d3d);

			bool success = true;
			D3DDISPLAYMODE mode;

			do
			{
				RASTERIZER_DX9_CALL_STRING(g_hack_private_d3d->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, &mode), "GetAdapterDisplayMode");
			}
			while (0);

			D3DPRESENT_PARAMETERS9 params;

			csmemset(&params, 0, sizeof(params));
			params.BackBufferWidth = 1;
			params.BackBufferHeight = 1;
			params.BackBufferFormat = mode.Format;
			params.BackBufferCount = 1;
			params.SwapEffect = D3DSWAPEFFECT_COPY;
			params.Windowed = TRUE;

			do
			{
				RASTERIZER_DX9_CALL_STRING(g_hack_private_d3d->CreateDevice(D3DADAPTER_DEFAULT, k_d3d_device_type_null_reference, GetConsoleWindow(), D3DCREATE_HARDWARE_VERTEXPROCESSING, &params, &g_hack_private_device), "CreateDevice");
			}
			while (0);
			match_assert(THIS_FILE, 2664, g_hack_private_device);
		}

		D3DFORMAT d3d_format;

		switch (destination_bitmap->format)
		{
		case _bitmap_format_dxt1:
			d3d_format = D3DFMT_DXT1;
			break;
		case _bitmap_format_dxt3:
			d3d_format = D3DFMT_DXT3;
			break;
		case _bitmap_format_dxt5:
			d3d_format = D3DFMT_DXT5;
			break;
		default:
			match_vassert(THIS_FILE, 2679, false, "### ERROR unsupported compressed bitmap format");
		}

		match_vassert(THIS_FILE, 2682, source_bitmap->format==_bitmap_format_a8r8g8b8, "### ERROR source bitmap is not A8R8G8B8");

		IDirect3DTexture9 *pTexture = NULL;
		IDirect3DSurface9 *pSurface = NULL;

		hr = D3DXCreateTexture(
			g_hack_private_device,
			MAX(1, destination_bitmap->width >> destination_mipmap_index),
			MAX(1, destination_bitmap->height >> destination_mipmap_index),
			1,
			0,
			d3d_format,
			D3DPOOL_SYSTEMMEM,
			&pTexture);
		match_assert(THIS_FILE, 2697, SUCCEEDED(hr));
		match_assert(THIS_FILE, 2698, pTexture);

#ifdef TAG_BUILD
		if (!pTexture)
		{
			error(_error_silent, c_string_resource(5209).c_str());
			return;
		}
#endif

		hr = pTexture->GetSurfaceLevel(0, &pSurface);
		match_assert(THIS_FILE, 2709, SUCCEEDED(hr));
		match_assert(THIS_FILE, 2710, pSurface);

		RECT source_rect;

		source_rect.top = 0;
		source_rect.bottom = source_bitmap->height;
		source_rect.left = 0;
		source_rect.right = source_bitmap->width;

		hr = D3DXLoadSurfaceFromMemory(
			pSurface,
			NULL,
			NULL,
			bitmap_mipmap_address(source_bitmap, 0),
			D3DFMT_A8R8G8B8,
			bitmap_mipmap_get_row_pitch(source_bitmap, 0),
			NULL,
			&source_rect,
			k_d3dx_filter_none,
			0xff000000);
		match_assert(THIS_FILE, 2731, SUCCEEDED(hr));

		D3DLOCKED_RECT rect;
		void *destination = bitmap_mipmap_address(destination_bitmap, destination_mipmap_index);
		long row_pitch = bitmap_mipmap_get_compressed_row_pitch(destination_bitmap, destination_mipmap_index);

		hr = pSurface->LockRect(&rect, NULL, D3DLOCK_READONLY);
		match_assert(THIS_FILE, 2739, SUCCEEDED(hr));
		match_assert(THIS_FILE, 2741, rect.Pitch >= row_pitch);

		long row_count = MAX(1, destination_bitmap->height >> destination_mipmap_index);

		if (row_count & (k_compressed_block_dimension - 1))
		{
			row_count += k_compressed_block_dimension - 1;
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2393).c_str());
#else
			error(_error_silent, "### WARNING compressed bitmap height not multiple of 4");
#endif
		}

		row_count /= k_compressed_block_dimension;

		for (long row = 0; row < row_count; row++)
		{
			void *source_row = offset_pointer(rect.pBits, rect.Pitch * row);
			void *destination_row = offset_pointer(destination, row_pitch * row);

			csmemcpy(destination_row, source_row, row_pitch);
		}

		pSurface->UnlockRect();
		pSurface->Release();
		pTexture->Release();
	}

	return;
}

/* The name is ours. */
static long bitmap_mipmap_get_compressed_row_pitch(bitmap_data const *bitmap, short mipmap_index)
{
	long bytes_per_block;
	long column_count;

	switch (bitmap->format)
	{
	case _bitmap_format_dxt1:
		bytes_per_block = sizeof(HaloS3TC::S3TCBlockRGB);
		break;
	case _bitmap_format_dxt3:
	case _bitmap_format_dxt5:
		bytes_per_block = sizeof(HaloS3TC::S3TCBlockAlpha4);
		break;
	default:
		match_vassert(THIS_FILE, 2527, false, "### ERROR attempt to compress to unknown compressed format");
	}

	column_count = bitmap->width >> mipmap_index;

	if (column_count & (k_compressed_block_dimension - 1))
	{
		column_count += k_compressed_block_dimension - 1;
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2392).c_str());
#else
		error(_error_silent, "### WARNING compressed bitmap width not multiple of 4");
#endif
	}

	column_count /= k_compressed_block_dimension;

	return column_count * bytes_per_block;
}

static void bitmap_3d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	bitmap_data *slice_uncompressed = NULL;
	bitmap_data *slice_compressed = NULL;

	match_assert(THIS_FILE, 2784, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 2785, source_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 2787, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 2788, destination_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 2789, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2790, MAX(1, destination_bitmap->width >>destination_mipmap_index)== source_bitmap->width);
	match_assert(THIS_FILE, 2791, MAX(1, destination_bitmap->height>>destination_mipmap_index)== source_bitmap->height);
	match_assert(THIS_FILE, 2792, MAX(1, destination_bitmap->depth >>destination_mipmap_index)== source_bitmap->depth);
	match_assert(THIS_FILE, 2793, TEST_BIT(destination_bitmap->flags, _bitmap_compressed_bit));

	slice_uncompressed = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, source_bitmap->format, 0);
	slice_compressed = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, destination_bitmap->format, 0);

	if (slice_uncompressed && slice_uncompressed->base_address)
	{
		if (slice_compressed && slice_compressed->base_address)
		{
			short slice_index;

			for (slice_index = 0; slice_index < source_bitmap->depth; slice_index++)
			{
				bitmap_3d_slice_extract(source_bitmap, 0, slice_index, slice_uncompressed);
				bitmap_2d_compress_to_mipmap(slice_uncompressed, slice_compressed, 0, transparent_color);
				bitmap_3d_slice_insert(slice_compressed, destination_bitmap, destination_mipmap_index, slice_index);
			}
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2382).c_str());
#else
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	bitmap_delete(slice_uncompressed);
	bitmap_delete(slice_compressed);

	return;
}

static void bitmap_cm_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	bitmap_data *face_uncompressed = NULL;
	bitmap_data *face_compressed = NULL;

	match_assert(THIS_FILE, 2869, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 2870, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 2872, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 2873, destination_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 2874, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2875, MAX(1, destination_bitmap->width >>destination_mipmap_index)== source_bitmap->width);
	match_assert(THIS_FILE, 2876, MAX(1, destination_bitmap->height>>destination_mipmap_index)== source_bitmap->height);
	match_assert(THIS_FILE, 2877, MAX(1, destination_bitmap->depth >>destination_mipmap_index)== source_bitmap->depth);
	match_assert(THIS_FILE, 2878, TEST_BIT(destination_bitmap->flags, _bitmap_compressed_bit));

	face_uncompressed = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, source_bitmap->format, 0);
	face_compressed = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, destination_bitmap->format, 0);

	if (face_uncompressed && face_uncompressed->base_address)
	{
		if (face_compressed && face_compressed->base_address)
		{
			short face_index;

			for (face_index = 0; face_index < k_faces_per_cube_count; face_index++)
			{
				bitmap_cube_map_face_extract(source_bitmap, 0, face_index, face_uncompressed);
				bitmap_2d_compress_to_mipmap(face_uncompressed, face_compressed, 0, transparent_color);
				bitmap_cube_map_face_insert(face_compressed, destination_bitmap, destination_mipmap_index, face_index);
			}
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2382).c_str());
#else
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	bitmap_delete(face_uncompressed);
	bitmap_delete(face_compressed);

	return;
}

void bitmap_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index)
{
	match_assert(THIS_FILE, 2955, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 2956, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2957, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 2958, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
	match_assert(THIS_FILE, 2959, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 2960, TEST_BIT(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 2962, bitmap_verify(destination_bitmap, TRUE));

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		bitmap_2d_uncompress_from_mipmap(source_bitmap, destination_bitmap, source_mipmap_index);
		break;
	case _bitmap_type_3d:
		bitmap_3d_uncompress_from_mipmap(source_bitmap, destination_bitmap, source_mipmap_index);
		break;
	case _bitmap_type_cube_map:
		bitmap_cm_uncompress_from_mipmap(source_bitmap, destination_bitmap, source_mipmap_index);
		break;
	default:
		match_vassert(THIS_FILE, 2976, false, "### ERROR unsupported bitmap type");
	}

	return;
}

static void bitmap_2d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index)
{
	byte *source;
	short y;
	short h;

	match_assert(THIS_FILE, 2987, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 2988, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 2989, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2990, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 2991, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
#ifndef TAG_BUILD
	/* This local is optimized away, but it fixes the order of two register loads after the block. */
	long depth = source_bitmap->depth;
#endif
	match_assert(THIS_FILE, 2992, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 2993, TEST_BIT(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 2995, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 2996, destination_bitmap->type==_bitmap_type_2d);

	source = (byte *)bitmap_mipmap_address(source_bitmap, source_mipmap_index);
	h = bitmap_mipmap_get_height(source_bitmap, source_mipmap_index);

	for (y = 0; y < h; y += k_compressed_block_dimension)
	{
		short x;
		short w = bitmap_mipmap_get_width(source_bitmap, source_mipmap_index);

		for (x = 0; x < w; x += k_compressed_block_dimension)
		{
			HaloS3TC::S3TC_COLOR dst_block[k_compressed_block_pixel_count];
			short dy;
			short color_index = 0;
			short dx;

			switch (source_bitmap->format)
			{
			case _bitmap_format_dxt1:
				HaloS3TC::DecodeBlockRGB((HaloS3TC::S3TCBlockRGB *)source, dst_block);
				source += sizeof(HaloS3TC::S3TCBlockRGB);
				break;
			case _bitmap_format_dxt3:
				HaloS3TC::DecodeBlockAlpha4((HaloS3TC::S3TCBlockAlpha4 *)source, dst_block);
				source += sizeof(HaloS3TC::S3TCBlockAlpha4);
				break;
			case _bitmap_format_dxt5:
				HaloS3TC::DecodeBlockAlpha3((HaloS3TC::S3TCBlockAlpha3 *)source, dst_block);
				source += sizeof(HaloS3TC::S3TCBlockAlpha3);
				break;
			default:
				match_vassert(THIS_FILE, 3025, false, "### ERROR unsupported bitmap format");
			}

			for (dy = 0; dy < k_compressed_block_dimension; dy++)
			{
				for (dx = 0; dx < k_compressed_block_dimension; dx++)
				{
					if (dx + x < destination_bitmap->width && dy + y < destination_bitmap->height)
					{
						pixel32 *destination = (pixel32 *)bitmap_2d_address(destination_bitmap, x + dx, y + dy, 0);

						/* only right when no pixel of the block was left out before */
						*destination = *(pixel32 *)&dst_block[color_index++];
					}
				}
			}
		}
	}

	return;
}

static void bitmap_3d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index)
{
	bitmap_data *slice_compressed = NULL;
	bitmap_data *slice_uncompressed = NULL;

	match_assert(THIS_FILE, 3061, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 3062, source_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 3063, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 3064, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 3065, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
	match_assert(THIS_FILE, 3066, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 3067, TEST_BIT(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 3069, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 3070, destination_bitmap->type==_bitmap_type_3d);

	slice_compressed = bitmap_2d_new(destination_bitmap->width, destination_bitmap->height, 0, source_bitmap->format, 0);
	slice_uncompressed = bitmap_2d_new(destination_bitmap->width, destination_bitmap->height, 0, destination_bitmap->format, 0);

	if (slice_compressed && slice_compressed->base_address)
	{
		if (slice_uncompressed && slice_uncompressed->base_address)
		{
			short slice_index;

			for (slice_index = 0; slice_index < source_bitmap->depth; slice_index++)
			{
				bitmap_3d_slice_extract(source_bitmap, source_mipmap_index, slice_index, slice_compressed);
				bitmap_2d_uncompress_from_mipmap(slice_compressed, slice_uncompressed, 0);
				bitmap_3d_slice_insert(slice_uncompressed, destination_bitmap, 0, slice_index);
			}
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2382).c_str());
#else
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	bitmap_delete(slice_compressed);
	bitmap_delete(slice_uncompressed);

	return;
}

static void bitmap_cm_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index)
{
	bitmap_data *face_compressed = NULL;
	bitmap_data *face_uncompressed = NULL;

	match_assert(THIS_FILE, 3144, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 3145, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 3146, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 3147, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 3148, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
	match_assert(THIS_FILE, 3149, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 3150, TEST_BIT(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 3152, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 3153, destination_bitmap->type==_bitmap_type_cube_map);

	face_compressed = bitmap_2d_new(destination_bitmap->width, destination_bitmap->height, 0, source_bitmap->format, 0);
	face_uncompressed = bitmap_2d_new(destination_bitmap->width, destination_bitmap->height, 0, destination_bitmap->format, 0);

	if (face_compressed && face_compressed->base_address)
	{
		if (face_uncompressed && face_uncompressed->base_address)
		{
			short face_index;

			for (face_index = 0; face_index < k_faces_per_cube_count; face_index++)
			{
				bitmap_cube_map_face_extract(source_bitmap, source_mipmap_index, face_index, face_compressed);
				bitmap_2d_uncompress_from_mipmap(face_compressed, face_uncompressed, 0);
				bitmap_cube_map_face_insert(face_uncompressed, destination_bitmap, 0, face_index);
			}
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2382).c_str());
#else
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	bitmap_delete(face_compressed);
	bitmap_delete(face_uncompressed);

	return;
}
