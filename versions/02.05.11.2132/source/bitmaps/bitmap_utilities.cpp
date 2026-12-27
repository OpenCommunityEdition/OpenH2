/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/s3tc/s3tc.h"
#ifndef _XBOX
#include "bitmaps/xgraphics_win32.h"
#endif
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\bitmaps\\bitmap_utilities.cpp"

enum
{
	MAXIMUM_FILTER_SIZE = 10,
	FIXED_ONE = 65536
};

static real const one_over_unsigned_short_max = 1.0f / UNSIGNED_SHORT_MAX;

/* How the slope of a height map is measured. */
enum
{
	_height_map_filter_central_difference = 3,
	_height_map_filter_sobel
};

/* ---------- macros */

#define FAST_FLOOR(x) ((real)(long)(x) > (x) ? (long)(x) - 1 : (long)(x))

/* ---------- prototypes */

static bitmap_data *bitmap_2d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, bool ignore_zero_alpha);
static bitmap_data *bitmap_3d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, bool ignore_zero_alpha);
static bitmap_data *bitmap_cm_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, bool ignore_zero_alpha);
static void bitmap_2d_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
static void bitmap_3d_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
static void bitmap_cm_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
static void bitmap_2d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_3d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_cm_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_2d_alpha_bleed(bitmap_data *bitmap, short passes);
static void bitmap_3d_alpha_bleed(bitmap_data *bitmap, short passes);
static void bitmap_cm_alpha_bleed(bitmap_data *bitmap, short passes);
static void bitmap_2d_height_map(bitmap_data *bitmap, bool use_sharp_filter, real bump_height);
static void bitmap_3d_height_map(bitmap_data *bitmap, bool use_sharp_filter, real bump_height);
static void bitmap_cm_height_map(bitmap_data *bitmap, bool use_sharp_filter, real bump_height);
static void bitmap_2d_vector_map(bitmap_data *bitmap);
static void bitmap_3d_vector_map(bitmap_data *bitmap);
static void bitmap_cm_vector_map(bitmap_data *bitmap);
static void bitmap_2d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
static void bitmap_3d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
static void bitmap_cm_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
static void bitmap_2d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);
static void bitmap_3d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);
static void bitmap_cm_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);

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

	match_assert(THIS_FILE, 150, source_bitmap);
	match_assert(THIS_FILE, 151, source_bitmap->base_address);

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		cloned_bitmap = bitmap_2d_new(
			source_bitmap->width,
			source_bitmap->height,
			source_bitmap->mipmap_count,
			source_bitmap->format);
		break;
	case _bitmap_type_3d:
		cloned_bitmap = bitmap_3d_new(
			source_bitmap->width,
			source_bitmap->height,
			source_bitmap->depth,
			source_bitmap->mipmap_count,
			source_bitmap->format);
		break;
	case _bitmap_type_cube_map:
		cloned_bitmap = bitmap_cube_map_new(
			source_bitmap->width,
			source_bitmap->mipmap_count,
			source_bitmap->format);
		break;
	default:
		match_vassert(THIS_FILE, 178, false, "### ERROR unsupported bitmap type");
		match_unreachable(THIS_FILE, 179);
	}

	if (cloned_bitmap && cloned_bitmap->base_address)
	{
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, 0);
		void *dest_pixels = bitmap_mipmap_address(cloned_bitmap, 0);
		long pixel_data_size = bitmap_get_pixel_data_size(source_bitmap);

		match_assert(THIS_FILE, 189, bitmap_get_pixel_data_size(cloned_bitmap)==pixel_data_size);

		csmemcpy(dest_pixels, source_pixels, pixel_data_size);
		cloned_bitmap->flags = source_bitmap->flags;
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	return cloned_bitmap;
}

bitmap_data *bitmap_clone_sub_mipmap_chain(bitmap_data const *source_bitmap, long starting_source_level, long dest_level_count)
{
	bitmap_data *cloned_bitmap = NULL;
	short width;
	short height;
	short depth;

	match_assert(THIS_FILE, 214, source_bitmap);
	match_assert(THIS_FILE, 215, source_bitmap->base_address);
	match_assert(THIS_FILE, 216, starting_source_level <= source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 217, (starting_source_level+dest_level_count) <= source_bitmap->mipmap_count);

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		width = bitmap_mipmap_get_width(source_bitmap, (short)starting_source_level);
		height = bitmap_mipmap_get_height(source_bitmap, (short)starting_source_level);
		cloned_bitmap = bitmap_2d_new(width, height, (short)dest_level_count, source_bitmap->format);
		break;
	case _bitmap_type_3d:
		width = bitmap_mipmap_get_width(source_bitmap, (short)starting_source_level);
		height = bitmap_mipmap_get_height(source_bitmap, (short)starting_source_level);
		depth = bitmap_mipmap_get_depth(source_bitmap, (short)starting_source_level);
		cloned_bitmap = bitmap_3d_new(width, height, depth, (short)dest_level_count, source_bitmap->format);
		break;
	case _bitmap_type_cube_map:
		width = bitmap_mipmap_get_width(source_bitmap, (short)starting_source_level);
		cloned_bitmap = bitmap_cube_map_new(width, (short)dest_level_count, source_bitmap->format);
		break;
	default:
		match_vassert(THIS_FILE, 252, false, "### ERROR unsupported bitmap type");
		match_unreachable(THIS_FILE, 253);
	}

	if (cloned_bitmap && cloned_bitmap->base_address)
	{
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, (short)starting_source_level);
		void *dest_pixels = bitmap_mipmap_address(cloned_bitmap, 0);
		long pixel_data_size = bitmap_get_pixel_data_size(cloned_bitmap);

		csmemcpy(dest_pixels, source_pixels, pixel_data_size);
		cloned_bitmap->flags = source_bitmap->flags;
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	SET_FLAG(cloned_bitmap->flags, _bitmap_free_on_delete_bit, true);

	return cloned_bitmap;
}

bitmap_data *bitmap_extract_mipmap(bitmap_data const *source_bitmap, short mipmap_index)
{
	bitmap_data *cloned_bitmap = NULL;

	match_assert(THIS_FILE, 284, source_bitmap);
	match_assert(THIS_FILE, 285, source_bitmap->base_address);

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		cloned_bitmap = bitmap_2d_new(
			bitmap_mipmap_get_width(source_bitmap, mipmap_index),
			bitmap_mipmap_get_height(source_bitmap, mipmap_index),
			0,
			source_bitmap->format);
		break;
	case _bitmap_type_3d:
		cloned_bitmap = bitmap_3d_new(
			bitmap_mipmap_get_width(source_bitmap, mipmap_index),
			bitmap_mipmap_get_height(source_bitmap, mipmap_index),
			bitmap_mipmap_get_depth(source_bitmap, mipmap_index),
			0,
			source_bitmap->format);
		break;
	case _bitmap_type_cube_map:
		cloned_bitmap = bitmap_cube_map_new(
			bitmap_mipmap_get_width(source_bitmap, mipmap_index),
			0,
			source_bitmap->format);
		break;
	default:
		match_vassert(THIS_FILE, 312, false, "### ERROR unsupported bitmap type");
		match_unreachable(THIS_FILE, 313);
	}

	if (cloned_bitmap && cloned_bitmap->base_address)
	{
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, mipmap_index);
		void *dest_pixels = bitmap_mipmap_address(cloned_bitmap, 0);
		long pixel_data_size = bitmap_mipmap_get_pixel_data_size(source_bitmap, mipmap_index);
		long cloned_pixel_data_size = bitmap_mipmap_get_pixel_data_size(cloned_bitmap, 0);

		match_assert(THIS_FILE, 324, cloned_pixel_data_size==pixel_data_size);

		csmemcpy(dest_pixels, source_pixels, pixel_data_size);
		cloned_bitmap->flags = source_bitmap->flags;
		cloned_bitmap->flags |= FLAG(_bitmap_free_on_delete_bit);
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	return cloned_bitmap;
}

bitmap_data *bitmap_expand(bitmap_data const *source_bitmap, real source_offset_x, real source_offset_y, real source_size_x, real source_size_y, short destination_size_x, short destination_size_y)
{
	bitmap_data *destination_bitmap = NULL;

	match_assert(THIS_FILE, 413, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 414, source_bitmap->type==_bitmap_type_2d);

	match_assert(THIS_FILE, 416, source_size_x>1);
	match_assert(THIS_FILE, 417, source_size_y>1);
	match_assert(THIS_FILE, 418, destination_size_x>1);
	match_assert(THIS_FILE, 419, destination_size_y>1);
	match_assert(THIS_FILE, 420, source_offset_x>=0 && source_offset_x + source_size_x<=source_bitmap->width);
	match_assert(THIS_FILE, 421, source_offset_y>=0 && source_offset_y + source_size_y<=source_bitmap->height);

	if (true)
	{
		long y;
		long x;

		destination_bitmap = bitmap_2d_new(destination_size_x, destination_size_y, 0, _bitmap_format_a8r8g8b8);

		for (y = 0; y < destination_size_y; y++)
		{
			for (x = 0; x < destination_size_x; x++)
			{
				real source_x = (source_size_x - 1.0f) * x / ((real)(destination_size_x - 1)) + source_offset_x;
				real source_y = (source_size_y - 1.0f) * y / ((real)(destination_size_y - 1)) + source_offset_y;
				long x_index = (long)floor(source_x);
				long y_index = (long)floor(source_y);
				real tx = source_x - x_index;
				real ty = source_y - y_index;

				x_index = PIN(x_index, 0, source_bitmap->width - 1);
				y_index = PIN(y_index, 0, source_bitmap->height - 1);

				pixel32 src00 = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)x_index, (short)y_index, 0);
				pixel32 src01 = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)x_index, (short)MIN(y_index + 1, source_bitmap->height - 1), 0);
				pixel32 src10 = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)MIN(x_index + 1, source_bitmap->width - 1), (short)y_index, 0);
				pixel32 src11 = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)MIN(x_index + 1, source_bitmap->width - 1), (short)MIN(y_index + 1, source_bitmap->height - 1), 0);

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

		destination_bitmap = bitmap_2d_new(destination_size_x, destination_size_y, 0, _bitmap_format_a8r8g8b8);

		if (destination_bitmap && destination_bitmap->base_address)
		{
			short y;
			short x;

			for (y = (short)source_offset_y; y < source_offset_y + source_size_y; y++)
			{
				for (x = (short)source_offset_x; x < source_offset_x + source_size_x; x++)
				{
					short weight_x;
					short weight_y;
					real one_over_scale_x = 1.0f / (scale_x - (x == source_bitmap->width - 1));
					real one_over_scale_y = 1.0f / (scale_y - (y == source_bitmap->height - 1));
					pixel32 src00 = *(pixel32 *)bitmap_2d_address(source_bitmap, x, y, 0);
					pixel32 src10 = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)MIN(x + 1, source_bitmap->width - 1), y, 0);
					pixel32 src01 = *(pixel32 *)bitmap_2d_address(source_bitmap, x, (short)MIN(y + 1, source_bitmap->height - 1), 0);
					pixel32 src11 = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)MIN(x + 1, source_bitmap->width - 1), (short)MIN(y + 1, source_bitmap->height - 1), 0);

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
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
		}
	}

	return destination_bitmap;
}

void bitmap_add(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap)
{
	long y;
	long x;

	match_assert(THIS_FILE, 562, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 563, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 564, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 565, destination_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 566, source_bitmap->width==destination_bitmap->width);
	match_assert(THIS_FILE, 567, source_bitmap->height==destination_bitmap->height);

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

bitmap_data *bitmap_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, bool ignore_zero_alpha)
{
	bitmap_data *result = NULL;

	match_assert(THIS_FILE, 599, bitmap_verify(source_bitmap, TRUE));

	if (scale <= 1)
	{
		result = bitmap_clone(source_bitmap);
	}
	else
	{
		switch (source_bitmap->type)
		{
		case _bitmap_type_2d:
			result = bitmap_2d_shrink(source_bitmap, scale, alpha_bias, ignore_zero_alpha);
			break;
		case _bitmap_type_3d:
			result = bitmap_3d_shrink(source_bitmap, scale, alpha_bias, ignore_zero_alpha);
			break;
		case _bitmap_type_cube_map:
			result = bitmap_cm_shrink(source_bitmap, scale, alpha_bias, ignore_zero_alpha);
			break;
		default:
			match_vassert(THIS_FILE, 617, false, "### ERROR unupported bitmap type");
			break;
		}
	}

	return result;
}

static bitmap_data *bitmap_2d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, bool ignore_zero_alpha)
{
	bitmap_data *destination_bitmap = NULL;
	short scale_x;
	short scale_y;
	short destination_x;
	short destination_y;

	match_assert(THIS_FILE, 635, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 636, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 637, scale>1);

	scale_x = MIN(scale, source_bitmap->width);
	scale_y = MIN(scale, source_bitmap->height);
	destination_x = source_bitmap->width / scale_x;
	destination_y = source_bitmap->height / scale_y;

	destination_bitmap = bitmap_2d_new(destination_x, destination_y, 0, _bitmap_format_a8r8g8b8);

	if (destination_bitmap && destination_bitmap->base_address)
	{
		short shrunk_x;
		short shrunk_y;

		for (shrunk_y = 0; shrunk_y < destination_y; shrunk_y++)
		{
			for (shrunk_x = 0; shrunk_x < destination_x; shrunk_x++)
			{
				long alpha = 0;
				long red = 0;
				long green = 0;
				long blue = 0;
				long used_pixel_count = 0;
				short dy;
				pixel32 *destination_address = (pixel32 *)bitmap_2d_address(destination_bitmap, shrunk_x, shrunk_y, 0);

				for (dy = 0; dy < scale_y; dy++)
				{
					for (short dx = 0; dx < scale_x; dx++)
					{
						pixel32 pixel = *(pixel32 *)bitmap_2d_address(source_bitmap, shrunk_x * scale_x + dx, shrunk_y * scale_y + dy, 0);

						if (PIXEL32_ALPHA(pixel) || !ignore_zero_alpha)
						{
							alpha += PIXEL32_ALPHA(pixel);
							red += PIXEL32_RED(pixel);
							green += PIXEL32_GREEN(pixel);
							blue += PIXEL32_BLUE(pixel);
							used_pixel_count++;
						}
					}
				}

				if (used_pixel_count)
				{
					*destination_address = PIXEL32_FROM_ARGB(
						PIN((alpha + used_pixel_count / 2) / used_pixel_count + alpha_bias, 0, PIXEL32_COMPONENT_MASK),
						(red + used_pixel_count / 2) / used_pixel_count,
						(green + used_pixel_count / 2) / used_pixel_count,
						(blue + used_pixel_count / 2) / used_pixel_count);
				}
				else
				{
					*destination_address = 0;
				}
			}
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	return destination_bitmap;
}

static bitmap_data *bitmap_3d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, bool ignore_zero_alpha)
{
	bitmap_data *destination_bitmap = NULL;
	short scale_x;
	short scale_y;
	short scale_z;
	short destination_x;
	short destination_y;
	short destination_z;

	match_assert(THIS_FILE, 723, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 724, source_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 725, scale>1);

	scale_x = MIN(scale, source_bitmap->width);
	scale_y = MIN(scale, source_bitmap->height);
	scale_z = MIN(scale, source_bitmap->depth);
	destination_x = source_bitmap->width / scale_x;
	destination_y = source_bitmap->height / scale_y;
	destination_z = source_bitmap->depth / scale_z;

	destination_bitmap = bitmap_3d_new(destination_x, destination_y, destination_z, 0, _bitmap_format_a8r8g8b8);

	if (destination_bitmap && destination_bitmap->base_address)
	{
		short shrunk_x;
		short shrunk_y;
		short shrunk_z;

		for (shrunk_z = 0; shrunk_z < destination_z; shrunk_z++)
		{
			for (shrunk_y = 0; shrunk_y < destination_y; shrunk_y++)
			{
				for (shrunk_x = 0; shrunk_x < destination_x; shrunk_x++)
				{
					short local_z;
					long alpha = 0;
					long red = 0;
					long green = 0;
					long blue = 0;
					long used_pixel_count = 0;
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
									red += PIXEL32_RED(pixel);
									green += PIXEL32_GREEN(pixel);
									blue += PIXEL32_BLUE(pixel);
									used_pixel_count++;
								}
							}
						}
					}

					if (used_pixel_count)
					{
						*destination_address = PIXEL32_FROM_ARGB(
							PIN((alpha + used_pixel_count / 2) / used_pixel_count + alpha_bias, 0, PIXEL32_COMPONENT_MASK),
							(red + used_pixel_count / 2) / used_pixel_count,
							(green + used_pixel_count / 2) / used_pixel_count,
							(blue + used_pixel_count / 2) / used_pixel_count);
					}
					else
					{
						*destination_address = 0;
					}
				}
			}
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	return destination_bitmap;
}

static bitmap_data *bitmap_cm_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, bool ignore_zero_alpha)
{
	bitmap_data *destination_bitmap = NULL;

	match_assert(THIS_FILE, 817, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 818, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 819, scale>1);

	destination_bitmap = bitmap_cube_map_new(source_bitmap->width / MIN(scale, source_bitmap->width), 0, _bitmap_format_a8r8g8b8);

	if (destination_bitmap && destination_bitmap->base_address)
	{
		bitmap_data *face_bitmap = NULL;

		face_bitmap = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, _bitmap_format_a8r8g8b8);

		if (face_bitmap && face_bitmap->base_address)
		{
			for (short face_index = 0; face_index < k_faces_per_cube_count; face_index++)
			{
				bitmap_data *shrunk_bitmap = NULL;

				bitmap_cube_map_face_extract(source_bitmap, 0, face_index, face_bitmap);
				shrunk_bitmap = bitmap_2d_shrink(face_bitmap, scale, alpha_bias, ignore_zero_alpha);

				if (shrunk_bitmap && shrunk_bitmap->base_address)
				{
					bitmap_cube_map_face_insert(shrunk_bitmap, destination_bitmap, 0, face_index);
				}

				bitmap_delete(shrunk_bitmap);
			}
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
		}

		bitmap_delete(face_bitmap);
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	return destination_bitmap;
}

void bitmap_fade(bitmap_data *bitmap, unsigned long fade_color, real fade_amount)
{
	match_assert(THIS_FILE, 875, bitmap_verify(bitmap, TRUE));

	if (fade_amount > 0.0f)
	{
		long fade = (long)floor(PIN(fade_amount, 0.0f, 1.0f)*256.0f + 0.5f);
		long inverse_fade = 256 - fade;
		long fade_alpha = PIXEL32_ALPHA(fade_color)*fade;
		long fade_red = PIXEL32_RED(fade_color)*fade;
		long fade_green = PIXEL32_GREEN(fade_color)*fade;
		long fade_blue = PIXEL32_BLUE(fade_color)*fade;
		pixel32 *base_address = (pixel32 *)bitmap_mipmap_address(bitmap, 0);
		long pixel_count = bitmap_get_pixel_count(bitmap);
		long pixel_index;

		for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
		{
			pixel32 pixel = base_address[pixel_index];

			pixel = PIXEL32_FROM_ARGB(
				(PIXEL32_ALPHA(pixel)*inverse_fade + fade_alpha + PIXEL32_ONE_HALF)>>8,
				(PIXEL32_RED(pixel)*inverse_fade + fade_red + PIXEL32_ONE_HALF)>>8,
				(PIXEL32_GREEN(pixel)*inverse_fade + fade_green + PIXEL32_ONE_HALF)>>8,
				(PIXEL32_BLUE(pixel)*inverse_fade + fade_blue + PIXEL32_ONE_HALF)>>8);
			base_address[pixel_index] = pixel;
		}
	}
}

void bitmap_smooth(bitmap_data *bitmap, real filter_size)
{
	/* an original bug: a filter has 2*size + 1 coefficients, so from a size of 5 on this is too short and is read past its end */
	static short filter_coefficients[MAXIMUM_FILTER_SIZE];
	short integer_filter_size = (short)floor(filter_size);

	match_assert(THIS_FILE, 916, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 917, filter_size<=(real)MAXIMUM_FILTER_SIZE);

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
			match_vassert(THIS_FILE, 954, false, "### ERROR unsupported bitmap type");
		}
	}
}

static void bitmap_2d_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients)
{
	match_assert(THIS_FILE, 966, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 967, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 968, filter_coefficients);

	if (bitmap->width >= filter_size && bitmap->height >= filter_size)
	{
		long bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
		pixel32 *pixels = (pixel32 *)bitmap_mipmap_address(bitmap, 0);
		pixel32 *buffer = (pixel32 *)match_malloc(THIS_FILE, 979, bitmap_data_size);

		if (buffer)
		{
			short pixel_x;
			short pixel_y;

			for (pixel_y = 0; pixel_y < bitmap->height; pixel_y++)
			{
				for (pixel_x = 0; pixel_x < bitmap->width; pixel_x++)
				{
					short i;
					long alpha = 0;
					long red = 0;
					long green = 0;
					long blue = 0;

					for (i = -filter_size; i <= filter_size; i++)
					{
						short x = (pixel_x + i + bitmap->width)%bitmap->width;
						pixel32 pixel = pixels[x + pixel_y*bitmap->width];
						long coefficient = filter_coefficients[i + filter_size];

						alpha += coefficient*PIXEL32_ALPHA(pixel);
						red += coefficient*PIXEL32_RED(pixel);
						green += coefficient*PIXEL32_GREEN(pixel);
						blue += coefficient*PIXEL32_BLUE(pixel);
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
					short i;
					long alpha = 0;
					long red = 0;
					long green = 0;
					long blue = 0;

					for (i = -filter_size; i <= filter_size; i++)
					{
						short y = (pixel_y + i + bitmap->height)%bitmap->height;
						pixel32 pixel = pixels[pixel_x + y*bitmap->width];
						long coefficient = filter_coefficients[i + filter_size];

						alpha += coefficient*PIXEL32_ALPHA(pixel);
						red += coefficient*PIXEL32_RED(pixel);
						green += coefficient*PIXEL32_GREEN(pixel);
						blue += coefficient*PIXEL32_BLUE(pixel);
					}

					buffer[pixel_x + pixel_y*bitmap->width] = PIXEL32_FROM_ARGB(
						ROUNDED_SHIFT_RIGHT(alpha, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(red, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(green, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(blue, 2*filter_size));
				}
			}

			match_free(THIS_FILE, 1051, pixels);
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate temporary buffer");
		}
	}
	else
	{
		error(_error_silent, "### WARNING tried to smooth a bitmap with a filter which is too large");
	}
}

static void bitmap_3d_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients)
{
	match_assert(THIS_FILE, 1071, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1072, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1073, filter_coefficients);

	if (bitmap->width >= filter_size && bitmap->height >= filter_size && bitmap->depth >= filter_size)
	{
		long bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
		pixel32 *pixels = (pixel32 *)bitmap_mipmap_address(bitmap, 0);
		pixel32 *buffer = (pixel32 *)match_malloc(THIS_FILE, 1084, bitmap_data_size);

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
						short i;
						long alpha = 0;
						long red = 0;
						long green = 0;
						long blue = 0;

						for (i = -filter_size; i <= filter_size; i++)
						{
							short x = (voxel_x + i + bitmap->width)%bitmap->width;
							pixel32 pixel = pixels[x + bitmap->width*(voxel_y + bitmap->height*voxel_z)];
							long coefficient = filter_coefficients[i + filter_size];

							alpha += coefficient*PIXEL32_ALPHA(pixel);
							red += coefficient*PIXEL32_RED(pixel);
							green += coefficient*PIXEL32_GREEN(pixel);
							blue += coefficient*PIXEL32_BLUE(pixel);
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
						short i;
						long alpha = 0;
						long red = 0;
						long green = 0;
						long blue = 0;

						for (i = -filter_size; i <= filter_size; i++)
						{
							short y = (voxel_y + i + bitmap->height)%bitmap->height;
							pixel32 pixel = pixels[voxel_x + bitmap->width*(y + bitmap->height*voxel_z)];
							long coefficient = filter_coefficients[i + filter_size];

							alpha += coefficient*PIXEL32_ALPHA(pixel);
							red += coefficient*PIXEL32_RED(pixel);
							green += coefficient*PIXEL32_GREEN(pixel);
							blue += coefficient*PIXEL32_BLUE(pixel);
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
						short i;
						long alpha = 0;
						long red = 0;
						long green = 0;
						long blue = 0;

						for (i = -filter_size; i <= filter_size; i++)
						{
							short z = (voxel_z + i + bitmap->depth)%bitmap->depth;
							pixel32 pixel = pixels[voxel_x + bitmap->width*(voxel_y + bitmap->height*z)];
							long coefficient = filter_coefficients[i + filter_size];

							alpha += coefficient*PIXEL32_ALPHA(pixel);
							red += coefficient*PIXEL32_RED(pixel);
							green += coefficient*PIXEL32_GREEN(pixel);
							blue += coefficient*PIXEL32_BLUE(pixel);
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
			match_free(THIS_FILE, 1203, buffer);
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate temporary buffer");
		}
	}
	else
	{
		error(_error_silent, "### WARNING tried to smooth a bitmap with a filter which is too large");
	}
}

static void bitmap_cm_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients)
{
	match_assert(THIS_FILE, 1223, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1224, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1225, filter_coefficients);

	error(_error_silent, "### WARNING tried to smooth a cube map");
}

void bitmap_sharpen(bitmap_data *bitmap, real sharpen_amount)
{
	static short positive_table[PIXEL32_MAXIMUM_COMPONENT];
	static short negative_table[PIXEL32_MAXIMUM_COMPONENT];

	match_assert(THIS_FILE, 1236, bitmap_verify(bitmap, TRUE));

	if (sharpen_amount > 0.0f)
	{
		short i;
		short percent = PIN((short)(100.0f*sharpen_amount), 0, 100);
		short normalizer = FLOOR(100 - percent, 1);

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
			match_vassert(THIS_FILE, 1266, false, "### ERROR unsupported bitmap type");
		}
	}
}

static void bitmap_2d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 1279, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1280, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1281, positive_table);
	match_assert(THIS_FILE, 1282, negative_table);

	if (bitmap->width >= 3 && bitmap->height >= 3)
	{
		long bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
		pixel32 *buffer = (pixel32 *)match_malloc(THIS_FILE, 1291, bitmap_data_size);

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

				for (i = 0, stop_index = 4; i < stop_index; i++)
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

				for (stop_index += 4*bitmap->width - 8; i < stop_index; i++)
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
			match_free(THIS_FILE, 1348, buffer);
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate temporary buffer");
		}
	}
}

static void bitmap_3d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 1365, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1366, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1367, positive_table);
	match_assert(THIS_FILE, 1368, negative_table);

	error(_error_silent, "### WARNING tried to sharpen a 3d bitmap");
}

static void bitmap_cm_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 1381, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1382, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1383, positive_table);
	match_assert(THIS_FILE, 1384, negative_table);

	error(_error_silent, "### WARNING tried to sharpen a cube map");
}

void bitmap_alpha_bleed(bitmap_data *bitmap, short passes)
{
	match_assert(THIS_FILE, 1395, bitmap_verify(bitmap, TRUE));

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
			match_vassert(THIS_FILE, 1409, false, "### ERROR unsupported bitmap type");
		}
	}
}

static void bitmap_2d_alpha_bleed(bitmap_data *bitmap, short passes)
{
	long bitmap_data_size;
	pixel32 *buffer;

	match_assert(THIS_FILE, 1422, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1423, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1424, passes>0);

	bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
	buffer = (pixel32 *)match_malloc(THIS_FILE, 1427, bitmap_data_size);

	if (buffer)
	{
		short pass;

		for (pass = 0; pass < passes; pass++)
		{
			short y;

			for (y = 0; y < bitmap->height; y++)
			{
				short x;
				pixel32 const *source = (pixel32 const *)bitmap_2d_address(bitmap, 0, y, 0);
				pixel32 *destination = buffer + y*bitmap->width;

				for (x = 0; x < bitmap->width; x++)
				{
					pixel32 pixel = source[x];

					if (!PIXEL32_ALPHA(pixel))
					{
						short dy;
						bool found = false;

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

		match_free(THIS_FILE, 1491, buffer);
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary buffer");
	}
}

static void bitmap_3d_alpha_bleed(bitmap_data *bitmap, short passes)
{
	bitmap_data *slice_bitmap = NULL;

	match_assert(THIS_FILE, 1507, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1508, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1509, passes>0);

	slice_bitmap = bitmap_2d_new(bitmap->width, bitmap->height, 0, bitmap->format);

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
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(slice_bitmap);
}

static void bitmap_cm_alpha_bleed(bitmap_data *bitmap, short passes)
{
	match_assert(THIS_FILE, 1554, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1555, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1556, passes>0);

	error(_error_silent, "### WARNING tried to alpha-bleed a cube map (skipping)");
}

void bitmap_height_map(bitmap_data *bitmap, bool use_sharp_filter, real bump_height)
{
	match_assert(THIS_FILE, 1568, bitmap_verify(bitmap, TRUE));

	if (bump_height > 0.0f)
	{
		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			bitmap_2d_height_map(bitmap, use_sharp_filter, bump_height);
			break;
		case _bitmap_type_3d:
			bitmap_3d_height_map(bitmap, use_sharp_filter, bump_height);
			break;
		case _bitmap_type_cube_map:
			bitmap_cm_height_map(bitmap, use_sharp_filter, bump_height);
			break;
		default:
			match_vassert(THIS_FILE, 1582, false, "### ERROR unsupported bitmap type");
		}
	}
	else
	{
		error(_error_silent, "### WARNING importing special-effect bump map with zero-height");
	}
}

static void bitmap_2d_height_map(bitmap_data *bitmap, bool use_sharp_filter, real bump_height)
{
	long pixel_data_size;
	pixel32 *buffer;

	match_assert(THIS_FILE, 1600, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1601, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1602, bump_height>0.0f);

	pixel_data_size = bitmap_get_pixel_data_size(bitmap);
	buffer = (pixel32 *)match_malloc(THIS_FILE, 1605, pixel_data_size);

	if (buffer)
	{
		short y;
		real scale = bitmap->height * bump_height / 255.0f;

		for (y = 0; y < bitmap->height; y++)
		{
			short x;

			for (x = 0; x < bitmap->width; x++)
			{
				long filter_index = use_sharp_filter ? _height_map_filter_central_difference : _height_map_filter_sobel;
				long cols[3] =
				{
					x == 0 ? bitmap->width - 1 : x - 1,
					x,
					x == bitmap->width - 1 ? 0 : x + 1
				};
				long sample_y[3] =
				{
					y == 0 ? bitmap->height - 1 : y - 1,
					y,
					y == bitmap->height - 1 ? 0 : y + 1
				};
				real z[3][3];
				real_vector3d normal;
				long row;

				for (row = 0; row <= 2; row++)
				{
					long column;

					for (column = 0; column <= 2; column++)
					{
						pixel32 pixel = *(pixel32 *)bitmap_2d_address(bitmap, (short)cols[column], (short)sample_y[row], 0);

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
					match_unreachable(THIS_FILE, 1806);
				}

				{
					long alpha = PIXEL32_ALPHA(*(pixel32 *)bitmap_2d_address(bitmap, x, y, 0));
					long red;
					long green;
					long blue;

					normalize3d(&normal);

					alpha = PIXEL32_ALPHA(*(pixel32 *)bitmap_2d_address(bitmap, x, y, 0));
					red = real_to_long_round(((normal.i + 1.0f) / 2) * 255 + 0.5f);
					green = real_to_long_round(((normal.j + 1.0f) / 2) * 255 + 0.5f);
					blue = real_to_long_round(((normal.k + 1.0f) / 2) * 255 + 0.5f);

					buffer[x + y * bitmap->width] = PIXEL32_FROM_ARGB(
						PIN(alpha, 0, 255),
						PIN(red, 0, 255),
						PIN(green, 0, 255),
						PIN(blue, 0, 255));
				}
			}
		}

		csmemcpy(bitmap_mipmap_address(bitmap, 0), buffer, pixel_data_size);
		match_free(THIS_FILE, 1835, buffer);
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary buffer");
	}
}

static void bitmap_3d_height_map(bitmap_data *bitmap, bool use_sharp_filter, real bump_height)
{
	bitmap_data *slice_bitmap = NULL;

	match_assert(THIS_FILE, 1852, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1853, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1854, bump_height>0.0f);

	slice_bitmap = bitmap_2d_new(bitmap->width, bitmap->height, 0, bitmap->format);

	if (slice_bitmap && slice_bitmap->base_address)
	{
		short slice_index;

		for (slice_index = 0; slice_index < bitmap->depth; slice_index++)
		{
			bitmap_3d_slice_extract(bitmap, 0, slice_index, slice_bitmap);
			bitmap_2d_height_map(slice_bitmap, use_sharp_filter, bump_height);
			bitmap_3d_slice_insert(slice_bitmap, bitmap, 0, slice_index);
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(slice_bitmap);
}

static void bitmap_cm_height_map(bitmap_data *bitmap, bool use_sharp_filter, real bump_height)
{
	match_assert(THIS_FILE, 1901, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1902, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1903, bump_height>0.0f);

	error(_error_silent, "### WARNING tried to use a cube map as a height map");
}

void bitmap_vector_map(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 1913, bitmap_verify(bitmap, TRUE));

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
		match_vassert(THIS_FILE, 1927, false, "### ERROR unsupported bitmap type");
	}
}

static void bitmap_2d_vector_map(bitmap_data *bitmap)
{
	long pixel_data_size;
	pixel32 *buffer;

	match_assert(THIS_FILE, 1939, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1940, bitmap->type==_bitmap_type_2d);

	pixel_data_size = bitmap_get_pixel_data_size(bitmap);
	buffer = (pixel32 *)match_malloc(THIS_FILE, 1943, pixel_data_size);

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
		match_free(THIS_FILE, 1976, buffer);
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary buffer");
	}
}

static void bitmap_3d_vector_map(bitmap_data *bitmap)
{
	bitmap_data *slice_bitmap = NULL;

	match_assert(THIS_FILE, 1991, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1992, bitmap->type==_bitmap_type_3d);

	slice_bitmap = bitmap_2d_new(bitmap->width, bitmap->height, 0, bitmap->format);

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
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(slice_bitmap);
}

static void bitmap_cm_vector_map(bitmap_data *bitmap)
{
	bitmap_data *face_bitmap = NULL;

	match_assert(THIS_FILE, 2037, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 2038, bitmap->type==_bitmap_type_cube_map);

	face_bitmap = bitmap_2d_new(bitmap->width, bitmap->height, 0, bitmap->format);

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
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(face_bitmap);
}

void bitmap_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	match_assert(THIS_FILE, 2089, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 2091, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 2092, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2093, MAX(1, destination_bitmap->width >>destination_mipmap_index)==source_bitmap->width);
	match_assert(THIS_FILE, 2094, MAX(1, destination_bitmap->height>>destination_mipmap_index)==source_bitmap->height);
	match_assert(THIS_FILE, 2095, MAX(1, destination_bitmap->depth >>destination_mipmap_index)==source_bitmap->depth);
	match_assert(THIS_FILE, 2096, TEST_FLAG(destination_bitmap->flags, _bitmap_compressed_bit));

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
		match_vassert(THIS_FILE, 2112, false, "### ERROR unsupported bitmap type");
	}

	return;
}

static void bitmap_2d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	match_assert(THIS_FILE, 2124, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 2125, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 2127, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 2128, destination_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 2129, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2130, MAX(1, destination_bitmap->width >>destination_mipmap_index)== source_bitmap->width);
	match_assert(THIS_FILE, 2131, MAX(1, destination_bitmap->height>>destination_mipmap_index)== source_bitmap->height);
	match_assert(THIS_FILE, 2132, MAX(1, destination_bitmap->depth >>destination_mipmap_index)== source_bitmap->depth);
	match_assert(THIS_FILE, 2133, TEST_FLAG(destination_bitmap->flags, _bitmap_compressed_bit));

#ifdef _XBOX
	match_halt(THIS_FILE, 2163);
#else
	long compressed_format;
	long block_size;

	switch (destination_bitmap->format)
	{
	case _bitmap_format_dxt1:
		compressed_format = _xbox_d3dfmt_dxt1;
		block_size = sizeof(HaloS3TC::S3TCBlockRGB);
		break;
	case _bitmap_format_dxt3:
		compressed_format = _xbox_d3dfmt_dxt3;
		block_size = sizeof(HaloS3TC::S3TCBlockAlpha4);
		break;
	case _bitmap_format_dxt5:
		compressed_format = _xbox_d3dfmt_dxt5;
		block_size = sizeof(HaloS3TC::S3TCBlockAlpha3);
		break;
	default:
		match_vassert(THIS_FILE, 2146, false, "### ERROR unsupported compressed bitmap format");
	}

	long height = MAX(1, destination_bitmap->height >> destination_mipmap_index);
	long width = MAX(1, destination_bitmap->width >> destination_mipmap_index);

	XGCompressRect(
		bitmap_mipmap_address(destination_bitmap, destination_mipmap_index),
		compressed_format,
		bitmap_mipmap_get_width(destination_bitmap, destination_mipmap_index) * block_size / k_compressed_block_dimension,
		width,
		height,
		bitmap_mipmap_address(source_bitmap, 0),
		_xbox_d3dfmt_lin_a8r8g8b8,
		bitmap_mipmap_get_row_pitch(source_bitmap, 0),
		0.0f,
		0);
#endif

	return;
}

static void bitmap_3d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	bitmap_data *slice_uncompressed = NULL;
	bitmap_data *slice_compressed = NULL;

	match_assert(THIS_FILE, 2179, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 2180, source_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 2182, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 2183, destination_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 2184, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2185, MAX(1, destination_bitmap->width >>destination_mipmap_index)== source_bitmap->width);
	match_assert(THIS_FILE, 2186, MAX(1, destination_bitmap->height>>destination_mipmap_index)== source_bitmap->height);
	match_assert(THIS_FILE, 2187, MAX(1, destination_bitmap->depth >>destination_mipmap_index)== source_bitmap->depth);
	match_assert(THIS_FILE, 2188, TEST_FLAG(destination_bitmap->flags, _bitmap_compressed_bit));

	slice_uncompressed = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, source_bitmap->format);
	slice_compressed = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, destination_bitmap->format);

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
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(slice_uncompressed);
	bitmap_delete(slice_compressed);

	return;
}

static void bitmap_cm_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	bitmap_data *face_uncompressed = NULL;
	bitmap_data *face_compressed = NULL;

	match_assert(THIS_FILE, 2254, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 2255, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 2257, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 2258, destination_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 2259, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2260, MAX(1, destination_bitmap->width >>destination_mipmap_index)== source_bitmap->width);
	match_assert(THIS_FILE, 2261, MAX(1, destination_bitmap->height>>destination_mipmap_index)== source_bitmap->height);
	match_assert(THIS_FILE, 2262, MAX(1, destination_bitmap->depth >>destination_mipmap_index)== source_bitmap->depth);
	match_assert(THIS_FILE, 2263, TEST_FLAG(destination_bitmap->flags, _bitmap_compressed_bit));

	face_uncompressed = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, source_bitmap->format);
	face_compressed = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, destination_bitmap->format);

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
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(face_uncompressed);
	bitmap_delete(face_compressed);

	return;
}

void bitmap_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index)
{
	match_assert(THIS_FILE, 2330, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 2331, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2332, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 2333, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
	match_assert(THIS_FILE, 2334, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 2335, TEST_FLAG(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 2337, bitmap_verify(destination_bitmap, TRUE));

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
		match_vassert(THIS_FILE, 2351, false, "### ERROR unsupported bitmap type");
	}

	return;
}

static void bitmap_2d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index)
{
	byte *source;
	short h;
	short y;

	match_assert(THIS_FILE, 2362, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 2363, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 2364, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2365, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 2366, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
	match_assert(THIS_FILE, 2367, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 2368, TEST_FLAG(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 2370, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 2371, destination_bitmap->type==_bitmap_type_2d);

	source = (byte *)bitmap_mipmap_address(source_bitmap, source_mipmap_index);
	h = bitmap_mipmap_get_height(source_bitmap, source_mipmap_index);

	for (y = 0; y < h; y += k_compressed_block_dimension)
	{
		short x;
		short w = bitmap_mipmap_get_width(source_bitmap, source_mipmap_index);

		for (x = 0; x < w; x += k_compressed_block_dimension)
		{
			HaloS3TC::S3TC_COLOR dst_block[k_compressed_block_pixel_count];
			short dx;
			short dy;
			short color_index = 0;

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
				match_vassert(THIS_FILE, 2400, false, "### ERROR unsupported bitmap format");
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

	match_assert(THIS_FILE, 2436, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 2437, source_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 2438, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2439, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 2440, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
	match_assert(THIS_FILE, 2441, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 2442, TEST_FLAG(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 2444, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 2445, destination_bitmap->type==_bitmap_type_3d);

	slice_compressed = bitmap_2d_new(destination_bitmap->width, destination_bitmap->height, 0, source_bitmap->format);
	slice_uncompressed = bitmap_2d_new(destination_bitmap->width, destination_bitmap->height, 0, destination_bitmap->format);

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
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(slice_compressed);
	bitmap_delete(slice_uncompressed);

	return;
}

static void bitmap_cm_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index)
{
	bitmap_data *face_compressed = NULL;
	bitmap_data *face_uncompressed = NULL;

	match_assert(THIS_FILE, 2509, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 2510, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 2511, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2512, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 2513, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
	match_assert(THIS_FILE, 2514, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 2515, TEST_FLAG(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 2517, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 2518, destination_bitmap->type==_bitmap_type_cube_map);

	face_compressed = bitmap_2d_new(destination_bitmap->width, destination_bitmap->height, 0, source_bitmap->format);
	face_uncompressed = bitmap_2d_new(destination_bitmap->width, destination_bitmap->height, 0, destination_bitmap->format);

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
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(face_compressed);
	bitmap_delete(face_uncompressed);

	return;
}

real real_rgb_color_brightness(real_rgb_color const *color)
{
	return 0.299f * color->red + 0.587f * color->green + 0.114f * color->blue;
}

hsv_color *rgb_color_to_hsv_color(rgb_color const *rgb, hsv_color *hsv)
{
	real r = (real)rgb->red / UNSIGNED_SHORT_MAX;
	real g = (real)rgb->green / UNSIGNED_SHORT_MAX;
	real b = (real)rgb->blue / UNSIGNED_SHORT_MAX;
	real maximum = MAX(r, MAX(g, b));
	real minimum = MIN(r, MIN(g, b));
	real difference = maximum - minimum;
	real h, s, v;

	match_assert(THIS_FILE, 2597, rgb);
	match_assert(THIS_FILE, 2598, hsv);
	match_assert(THIS_FILE, 2599, rgb!=(rgb_color *)hsv);

	v = maximum;
	s = maximum == 0.0f ? 0.0f : difference / maximum;

	if (s == 0.0f)
	{
		h = 0.0f;
	}
	else
	{
		if (r == maximum)
		{
			h = (g - b) / difference + 0.0f;
		}
		else if (g == maximum)
		{
			h = (b - r) / difference + 2.0f;
		}
		else
		{
			h = (r - g) / difference + 4.0f;
		}

		h *= 1.0f / 6.0f;
		if (h < 0.0f)
		{
			h += 1.0f;
		}
	}

	hsv->hue = (unsigned short)(h * FIXED_ONE);
	hsv->saturation = (unsigned short)(s * UNSIGNED_SHORT_MAX);
	hsv->value = (unsigned short)(v * UNSIGNED_SHORT_MAX);

	return hsv;
}

rgb_color *hsv_color_to_rgb_color(hsv_color const *hsv, rgb_color *rgb)
{
	real r, g, b;
	real h, s, v;

	match_assert(THIS_FILE, 2645, rgb);
	match_assert(THIS_FILE, 2646, hsv);
	match_assert(THIS_FILE, 2647, rgb!=(rgb_color *)hsv);
	match_assert(THIS_FILE, 2648, hsv->hue < FIXED_ONE);

	h = 6.0f * ((real)hsv->hue / FIXED_ONE);
	s = (real)hsv->saturation / UNSIGNED_SHORT_MAX;
	v = (real)hsv->value / UNSIGNED_SHORT_MAX;

	if (s == 0.0f)
	{
		r = g = b = v;
	}
	else
	{
		long i = FAST_FLOOR(h);
		real f = h - i;
		real p = (1.0f - s) * v;
		real q = (1.0f - s * f) * v;
		real t = (1.0f - (1.0f - f) * s) * v;

		switch (i)
		{
		case 0: r = v; g = t; b = p; break;
		case 1: r = q; g = v; b = p; break;
		case 2: r = p; g = v; b = t; break;
		case 3: r = p; g = q; b = v; break;
		case 4: r = t; g = p; b = v; break;
		default: match_unreachable(THIS_FILE, 2676);
		case 5: r = v; g = p; b = q; break;
		}
	}

	rgb->red = (unsigned short)(r * UNSIGNED_SHORT_MAX);
	rgb->green = (unsigned short)(g * UNSIGNED_SHORT_MAX);
	rgb->blue = (unsigned short)(b * UNSIGNED_SHORT_MAX);

	return rgb;
}

real_hsv_color *real_rgb_color_to_real_hsv_color(real_rgb_color const *rgb, real_hsv_color *hsv)
{
	real maximum = MAX(rgb->red, MAX(rgb->green, rgb->blue));
	real minimum = MIN(rgb->red, MIN(rgb->green, rgb->blue));
	real difference = maximum - minimum;

	match_assert(THIS_FILE, 2696, rgb);
	match_assert(THIS_FILE, 2697, hsv);
	match_assert(THIS_FILE, 2698, rgb!=(real_rgb_color *)hsv);

	hsv->value = maximum;
	hsv->saturation = maximum == 0.0f ? 0.0f : difference / maximum;

	if (hsv->saturation == 0.0f)
	{
		hsv->hue = 0.0f;
	}
	else
	{
		if (rgb->red == maximum)
		{
			hsv->hue = (rgb->green - rgb->blue) / difference + 0.0f;
		}
		else if (rgb->green == maximum)
		{
			hsv->hue = (rgb->blue - rgb->red) / difference + 2.0f;
		}
		else
		{
			hsv->hue = (rgb->red - rgb->green) / difference + 4.0f;
		}

		hsv->hue /= 6.0f;
		if (hsv->hue < 0.0f)
		{
			hsv->hue += 1.0f;
		}
	}

	return hsv;
}

real_rgb_color *real_hsv_color_to_real_rgb_color(real_hsv_color const *hsv, real_rgb_color *rgb)
{
	real hue = 6.0f * hsv->hue;

	match_assert(THIS_FILE, 2742, rgb);
	match_assert(THIS_FILE, 2743, hsv);
	match_assert(THIS_FILE, 2744, rgb!=(real_rgb_color *)hsv);

	if (hsv->saturation == 0.0f)
	{
		rgb->red = rgb->green = rgb->blue = hsv->value;
	}
	else
	{
		long i = FAST_FLOOR(hue);
		real f = hue - i;
		real p = (1.0f - hsv->saturation) * hsv->value;
		real q = (1.0f - hsv->saturation * f) * hsv->value;
		real t = (1.0f - (1.0f - f) * hsv->saturation) * hsv->value;

		switch (i)
		{
		case 0: rgb->red = hsv->value; rgb->green = t; rgb->blue = p; break;
		case 1: rgb->red = q; rgb->green = hsv->value; rgb->blue = p; break;
		case 2: rgb->red = p; rgb->green = hsv->value; rgb->blue = t; break;
		case 3: rgb->red = p; rgb->green = q; rgb->blue = hsv->value; break;
		case 4: rgb->red = t; rgb->green = p; rgb->blue = hsv->value; break;
		default: match_unreachable(THIS_FILE, 2767);
		case 5: rgb->red = hsv->value; rgb->green = p; rgb->blue = q; break;
		}
	}

	return rgb;
}

real_argb_color *argb_color_to_real_argb_color(argb_color const *argb, real_argb_color *real_argb)
{
	real_argb->alpha = argb->alpha * one_over_unsigned_short_max;
	real_argb->red = argb->red * one_over_unsigned_short_max;
	real_argb->green = argb->green * one_over_unsigned_short_max;
	real_argb->blue = argb->blue * one_over_unsigned_short_max;

	return real_argb;
}

real_rgb_color *rgb_color_to_real_rgb_color(rgb_color const *rgb, real_rgb_color *real_rgb)
{
	real_rgb->red = rgb->red * one_over_unsigned_short_max;
	real_rgb->green = rgb->green * one_over_unsigned_short_max;
	real_rgb->blue = rgb->blue * one_over_unsigned_short_max;

	return real_rgb;
}

real_argb_color *pixel32_to_real_argb_color(unsigned long pixel, real_argb_color *color)
{
	real const one_over_255 = 1.0f / UNSIGNED_CHAR_MAX;

	color->alpha = (pixel >> 24) * one_over_255;
	color->red = ((pixel >> 16) & 0xFF) * one_over_255;
	color->green = ((pixel >> 8) & 0xFF) * one_over_255;
	color->blue = (pixel & 0xFF) * one_over_255;

	return color;
}

real_rgb_color *pixel32_to_real_rgb_color(unsigned long pixel, real_rgb_color *color)
{
	real const one_over_255 = 1.0f / UNSIGNED_CHAR_MAX;

	color->red = ((pixel >> 16) & 0xFF) * one_over_255;
	color->green = ((pixel >> 8) & 0xFF) * one_over_255;
	color->blue = (pixel & 0xFF) * one_over_255;

	return color;
}

real_rgb_color *rgb_colors_interpolate(real_rgb_color *rgb_result, unsigned long flags, real_rgb_color const *rgb_lower_bound, real_rgb_color const *rgb_upper_bound, real u)
{
	real one_minus_u = 1.0f - u;

	match_assert_valid_real_rgb_color(THIS_FILE, 2834, rgb_lower_bound);
	match_assert_valid_real_rgb_color(THIS_FILE, 2835, rgb_upper_bound);

	if (TEST_FLAG(flags, _rgb_colors_interpolate_in_hsv_space_bit))
	{
		real_hsv_color hsv_lower_bound;
		real_hsv_color hsv_upper_bound;
		real_hsv_color hsv_result;

		real_rgb_color_to_real_hsv_color(rgb_lower_bound, &hsv_lower_bound);
		real_rgb_color_to_real_hsv_color(rgb_upper_bound, &hsv_upper_bound);

		if ((fabs(hsv_lower_bound.hue - hsv_upper_bound.hue) > 0.5f) != TEST_FLAG(flags, _rgb_colors_interpolate_along_farthest_hue_path_bit))
		{
			if (hsv_lower_bound.hue < hsv_upper_bound.hue)
			{
				hsv_lower_bound.hue += 1.0f;
			}
			else
			{
				hsv_upper_bound.hue += 1.0f;
			}
		}

		hsv_result.hue = one_minus_u * hsv_lower_bound.hue + u * hsv_upper_bound.hue;
		if (hsv_result.hue > 1.0f)
		{
			hsv_result.hue -= 1.0f;
		}
		hsv_result.saturation = one_minus_u * hsv_lower_bound.saturation + u * hsv_upper_bound.saturation;
		hsv_result.value = one_minus_u * hsv_lower_bound.value + u * hsv_upper_bound.value;

		real_hsv_color_to_real_rgb_color(&hsv_result, rgb_result);
	}
	else
	{
		rgb_result->red = one_minus_u * rgb_lower_bound->red + u * rgb_upper_bound->red;
		rgb_result->green = one_minus_u * rgb_lower_bound->green + u * rgb_upper_bound->green;
		rgb_result->blue = one_minus_u * rgb_lower_bound->blue + u * rgb_upper_bound->blue;
	}

	match_assert_valid_real_rgb_color(THIS_FILE, 2870, rgb_result);

	return rgb_result;
}

real_rgb_color *rgb_colors_interpolate_and_scale(real_rgb_color *rgb_result, unsigned long flags, real_argb_color const *argb_lower_bound, real_argb_color const *argb_upper_bound, real_rgb_color const *rgb_scale, real u)
{
	rgb_colors_interpolate(rgb_result, flags, &argb_lower_bound->rgb, &argb_upper_bound->rgb, u);

	if (rgb_scale)
	{
		match_assert_valid_real_rgb_color(THIS_FILE, 2887, rgb_scale);

		if (argb_lower_bound->alpha > _real_epsilon || argb_upper_bound->alpha > _real_epsilon)
		{
			real alpha = (1.0f - u) * argb_lower_bound->alpha + u * argb_upper_bound->alpha;
			real one_minus_alpha = 1.0f - alpha;

			rgb_result->red = one_minus_alpha * rgb_scale->red + alpha * rgb_result->red;
			rgb_result->green = one_minus_alpha * rgb_scale->green + alpha * rgb_result->green;
			rgb_result->blue = one_minus_alpha * rgb_scale->blue + alpha * rgb_result->blue;
		}
		else
		{
			rgb_result->red = rgb_scale->red * rgb_result->red;
			rgb_result->green = rgb_scale->green * rgb_result->green;
			rgb_result->blue = rgb_scale->blue * rgb_result->blue;
		}
	}

	match_assert_valid_real_rgb_color(THIS_FILE, 2907, rgb_result);

	return rgb_result;
}
