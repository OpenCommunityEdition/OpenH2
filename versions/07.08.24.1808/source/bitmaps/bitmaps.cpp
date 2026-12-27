/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_palettes.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/half_to_real.h"
#include "bitmaps/s3tc/s3tc.h"
#include "cache/cache_file_dynamic.h"
#include "cache/wdp.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"

/* ---------- constants */

#define THIS_FILE "..\\bitmaps\\bitmaps.cpp"

/* Pixels of the floating point formats are scaled by this before they are clamped. */
#define FLOATING_POINT_PIXEL_SCALE 100.0f

/* bitmap_2d_new returns NULL (and loses the structure) when the pixels need more than this. The name is ours. */
#define k_maximum_bitmap_2d_pixel_data_size (100 * 1024 * 1024)

/* ---------- macros */

/* What is missing to the next multiple of the size of a compressed block. */
#define BITMAP_BLOCK_PADDING(size) \
	((k_compressed_block_dimension - ((size) & (k_compressed_block_dimension - 1))) & (k_compressed_block_dimension - 1))

/* ---------- prototypes */

static bool bitmap_format_type_valid_width(short format, short type, short width);
static bool bitmap_format_type_valid_height(short format, short type, short height);
static bool bitmap_format_type_valid_depth(short format, short type, short depth);
static unsigned long bitmap_get_pixel_internal(void const *base_address, long pixels_size, byte *mipmap_address, short x, short y, short mipmap_width, short mipmap_height, short format, word flags);

/* ---------- globals */

/* Not 0 at the lowest of the three render quality levels. The name is ours. */
extern long g_low_quality_bitmaps;

/* ---------- code */

char const *bitmap_type_get_string(short type)
{
	static char const *bitmap_type_string_table[k_bitmap_type_count + 1] =
	{
		"2D",
		"3D",
		"CUBE MAP",
		NULL
	};
	static char const *none_string = "<NONE>";
	char const *result = none_string;

	if (type != NONE)
	{
		match_assert(THIS_FILE, 92, type>=0 && type<k_bitmap_type_count);
		match_assert(THIS_FILE, 93, bitmap_type_string_table[k_bitmap_type_count]==NULL);

		result = bitmap_type_string_table[type];
	}

	return result;
}

char const *bitmap_format_get_string(short format)
{
	static char const *bitmap_format_string_table[k_bitmap_format_count + 1] =
	{
		"alpha",
		"intensity",
		"combined alpha-intensity",
		"separate alpha-intensity",
		"",
		"",
		"high-color",
		"r6g5b5",
		"high-color with 1-bit alpha",
		"high-color with alpha",
		"true-color",
		"true-color with alpha",
		"",
		"",
		"compressed with color-key transparency",
		"compressed with explicit alpha",
		"compressed with interpolated alpha",
		"palettized bump map",
		"palettized",
		"32 bit float ARGB",
		"32 bit float RGB",
		"16 bit float RGB",
		"v8u8",
		"g8b8",
		NULL
	};
	static char const *none_string = "<NONE>";
	char const *output_string = none_string;

	if (format != NONE)
	{
		match_assert(THIS_FILE, 138, format>=0 && format<k_bitmap_format_count);
		match_assert(THIS_FILE, 139, bitmap_format_string_table[k_bitmap_format_count]==NULL);

		output_string = bitmap_format_string_table[format];
	}

	return output_string;
}

short bitmap_format_get_bits_per_pixel(short format)
{
	static short const bitmap_format_bits_per_pixel_table[k_bitmap_format_count + 1] =
	{
		8, // a8
		8, // y8
		8, // ay8
		16, // a8y8
		0, // unused1
		0, // unused2
		16, // r5g6b5
		0, // unused3
		16, // a1r5g5b5
		16, // a4r4g4b4
		32, // x8r8g8b8
		32, // a8r8g8b8
		0, // unused4
		0, // unused5
		4, // dxt1
		8, // dxt3
		8, // dxt5
		8, // p8_bump
		8, // p8
		128, // argbfp32
		96, // rgbfp32
		48, // rgbfp16
		16, // v8u8
		16, // g8b8
		NONE
	};
	long result = 0;

	if (format != NONE)
	{
		match_assert(THIS_FILE, 183, format>=0 && format<k_bitmap_format_count);
		match_assert(THIS_FILE, 184, bitmap_format_bits_per_pixel_table[format]!=0);
		match_assert(THIS_FILE, 185, bitmap_format_bits_per_pixel_table[k_bitmap_format_count]==NONE);

		result = bitmap_format_bits_per_pixel_table[format];
	}

	return (short)result;
}

bool bitmap_format_is_compressed(short format)
{
	bool compressed = false;

	switch (format)
	{
	case _bitmap_format_dxt1:
	case _bitmap_format_dxt3:
	case _bitmap_format_dxt5:
		compressed = true;
		break;
	}

	return compressed;
}

bitmap_data *bitmap_2d_new(short width, short height, short mipmap_count_excluding_highest, short format, word flags)
{
#ifdef TAG_BUILD
	if (!bitmap_format_type_valid_width(format, _bitmap_type_2d, width))
	{
		return NULL;
	}

	if (!bitmap_format_type_valid_height(format, _bitmap_type_2d, height))
	{
		return NULL;
	}
#else
	match_assert(THIS_FILE, 220, bitmap_format_type_valid_width (format, _bitmap_type_2d, width));
	match_assert(THIS_FILE, 221, bitmap_format_type_valid_height(format, _bitmap_type_2d, height));
#endif

	bitmap_data *bitmap = (bitmap_data *)match_malloc(THIS_FILE, 229, sizeof(bitmap_data));

	if (bitmap)
	{
		csmemset(bitmap, 0, sizeof(bitmap_data));
		bitmap->signature = k_bitmap_signature;
		bitmap->width = width;
		bitmap->height = height;
		bitmap->depth = 1;
		bitmap->type = _bitmap_type_2d;
		bitmap->format = format;
		bitmap->flags = flags | FLAG(_bitmap_free_on_delete_bit);
		bitmap->mipmap_count = mipmap_count_excluding_highest;

		if ((width & (width - 1)) == 0 && (height & (height - 1)) == 0)
		{
			SET_BIT(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit, true);
		}

		if (format >= k_bitmap_first_compressed_format && format <= k_bitmap_last_compressed_format)
		{
			SET_BIT(bitmap->flags, _bitmap_compressed_bit, true);
		}

		if (format == _bitmap_format_p8_bump)
		{
			SET_BIT(bitmap->flags, _bitmap_palettized_bit, true);
		}

		bitmap->base_address = NULL;

		if (!TEST_BIT(flags, _bitmap_preallocated_bit))
		{
#ifdef TAG_BUILD
			unsigned long pixel_data_size = bitmap_get_pixel_data_size(bitmap);

			if (pixel_data_size > k_maximum_bitmap_2d_pixel_data_size)
			{
				return NULL;
			}

			bitmap->base_address = match_malloc(THIS_FILE, 268, pixel_data_size);
#else
			bitmap->base_address = match_malloc(THIS_FILE, 263, bitmap_get_pixel_data_size(bitmap));
#endif
		}

		if (bitmap->base_address || TEST_BIT(flags, _bitmap_preallocated_bit))
		{
			match_assert(THIS_FILE, 275, bitmap_verify(bitmap, FALSE));
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2295).c_str());
#else
			error(_error_silent, "### ERROR failed to allocate bitmap->base_address");
#endif
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2296).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate bitmap");
#endif
	}

	return bitmap;
}

bitmap_data *bitmap_3d_new(short width, short height, short depth, short mipmap_count_excluding_highest, short format, word flags)
{
	match_assert(THIS_FILE, 308, bitmap_format_type_valid_width (format, _bitmap_type_3d, width));
	match_assert(THIS_FILE, 309, bitmap_format_type_valid_height(format, _bitmap_type_3d, height));
	match_assert(THIS_FILE, 310, bitmap_format_type_valid_depth (format, _bitmap_type_3d, depth));

	bitmap_data *bitmap = (bitmap_data *)match_malloc(THIS_FILE, 312, sizeof(bitmap_data));

	if (bitmap)
	{
		csmemset(bitmap, 0, sizeof(bitmap_data));
		bitmap->signature = k_bitmap_signature;
		bitmap->width = width;
		bitmap->height = height;
		bitmap->depth = (char)depth;
		bitmap->type = _bitmap_type_3d;
		bitmap->format = format;
		bitmap->flags = flags | FLAG(_bitmap_free_on_delete_bit);
		bitmap->mipmap_count = mipmap_count_excluding_highest;

		if ((width & (width - 1)) == 0 && (height & (height - 1)) == 0 && (depth & (depth - 1)) == 0)
		{
			SET_BIT(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit, true);
		}

		if (format >= k_bitmap_first_compressed_format && format <= k_bitmap_last_compressed_format)
		{
			SET_BIT(bitmap->flags, _bitmap_compressed_bit, true);
		}

		if (format == _bitmap_format_p8_bump)
		{
			SET_BIT(bitmap->flags, _bitmap_palettized_bit, true);
		}

		bitmap->base_address = match_malloc(THIS_FILE, 341, bitmap_get_pixel_data_size(bitmap));

		if (bitmap->base_address)
		{
			match_assert(THIS_FILE, 345, bitmap_verify(bitmap, FALSE));
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2295).c_str());
#else
			error(_error_silent, "### ERROR failed to allocate bitmap->base_address");
#endif
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2296).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate bitmap");
#endif
	}

	return bitmap;
}

bitmap_data *bitmap_cube_map_new(short width, short mipmap_count_excluding_highest, short format, word flags)
{
	match_assert(THIS_FILE, 376, bitmap_format_type_valid_width(format, _bitmap_type_cube_map, width));
	match_assert(THIS_FILE, 377, (width&(width-1))==0);

	bitmap_data *bitmap = (bitmap_data *)match_malloc(THIS_FILE, 379, sizeof(bitmap_data));

	if (bitmap)
	{
		csmemset(bitmap, 0, sizeof(bitmap_data));
		bitmap->signature = k_bitmap_signature;
		bitmap->width = width;
		bitmap->height = width;
		bitmap->depth = 1;
		bitmap->type = _bitmap_type_cube_map;
		bitmap->format = format;
		bitmap->flags = flags | FLAG(_bitmap_free_on_delete_bit);
		bitmap->mipmap_count = mipmap_count_excluding_highest;
		bitmap->hardware_format = NULL;

		SET_BIT(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit, true);

		if (format >= k_bitmap_first_compressed_format && format <= k_bitmap_last_compressed_format)
		{
			SET_BIT(bitmap->flags, _bitmap_compressed_bit, true);
		}

		if (format == _bitmap_format_p8_bump)
		{
			SET_BIT(bitmap->flags, _bitmap_palettized_bit, true);
		}

		bitmap->base_address = match_malloc(THIS_FILE, 409, bitmap_get_pixel_data_size(bitmap));

		if (bitmap->base_address)
		{
			match_assert(THIS_FILE, 413, bitmap_verify(bitmap, FALSE));
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2295).c_str());
#else
			error(_error_silent, "### ERROR failed to allocate bitmap->base_address");
#endif
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2296).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate bitmap");
#endif
	}

	return bitmap;
}

void bitmap_rebuild(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 443, bitmap);

	bool skipped_highest_mipmap = false;
	long highest_mipmap_size = bitmap_mipmap_get_pixel_data_size(bitmap, 0);
	long width = bitmap->width;
	long height = bitmap->height;
	long mipmap_count = bitmap->mipmap_count;

	if (g_low_quality_bitmaps
		&& bitmap->format != _bitmap_format_a4r4g4b4
		&& bitmap->height > 16
		&& bitmap->width > 16
		&& bitmap->mipmap_count > 0)
	{
		skipped_highest_mipmap = true;
		bitmap->base_address = (byte *)bitmap->base_address + highest_mipmap_size;

		if (bitmap->mipmap_count)
		{
			bitmap->mipmap_count--;
		}

		bitmap->height /= 2;

		if (!bitmap->height)
		{
			bitmap->height = 1;
		}

		bitmap->width /= 2;

		if (!bitmap->width)
		{
			bitmap->width = 1;
		}

		bitmap->depth /= 2;

		if (!bitmap->depth)
		{
			bitmap->depth = 1;
		}
	}

	if (!bitmap->hardware_format)
	{
		rasterizer_bitmap_new(bitmap);
		bitmap->frame_indices.hardware_format_created = rasterizer_globals.frame_index;
	}

	rasterizer_bitmap_changed(bitmap);

	/* The depth is not restored. */
	if (skipped_highest_mipmap)
	{
		bitmap->mipmap_count++;
		bitmap->width = (short)width;
		bitmap->height = (short)height;
		bitmap->mipmap_count = (short)mipmap_count;
		bitmap->base_address = (byte *)bitmap->base_address - highest_mipmap_size;
	}

	match_assert(THIS_FILE, 485, bitmap_verify(bitmap, FALSE));
}

void bitmap_changed(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 493, bitmap);

	rasterizer_bitmap_changed(bitmap);
}

void bitmap_delete(bitmap_data *bitmap)
{
	if (bitmap)
	{
		rasterizer_bitmap_delete(bitmap);

		if (TEST_BIT(bitmap->flags, _bitmap_free_on_delete_bit))
		{
			if (bitmap->base_address)
			{
				match_free(THIS_FILE, 511, bitmap->base_address);
			}

			match_free(THIS_FILE, 514, bitmap);
		}
	}
}

void *bitmap_2d_address(bitmap_data const *bitmap, short x, short y, short mipmap_index)
{
	short width;
	short height;
	long address = 0;
	long bits_per_pixel;
	short mipmap_index_counter;
	short min_wh;

	match_assert(THIS_FILE, 533, bitmap);
	match_assert(THIS_FILE, 534, bitmap->base_address);
	match_assert(THIS_FILE, 535, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 536, x>=0 && x<bitmap->width);
	match_assert(THIS_FILE, 537, y>=0 && y<bitmap->height);
	match_assert(THIS_FILE, 538, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	match_assert(THIS_FILE, 539, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit) || (x==0 && y==0));
	match_assert(THIS_FILE, 540, !TEST_BIT(bitmap->flags, _bitmap_swizzled_bit) || (x==0 && y==0));

	width = bitmap->width;
	height = bitmap->height;
	min_wh = TEST_BIT(bitmap->flags, _bitmap_compressed_bit) ? k_compressed_block_dimension : 1;
	bits_per_pixel = bitmap_format_get_bits_per_pixel(bitmap->format);

	for (mipmap_index_counter = 0; mipmap_index_counter < mipmap_index; mipmap_index_counter++)
	{
		address += width * height;
		width = MAX(min_wh, width >> 1);
		height = MAX(min_wh, height >> 1);
	}

	return (byte *)bitmap->base_address + (address + x + y * width) * bits_per_pixel / CHAR_BITS;
}

void *bitmap_3d_address(bitmap_data const *bitmap, short x, short y, short z, short mipmap_index)
{
	short width;
	short height;
	short depth;
	long address = 0;
	long bits_per_pixel;
	short mipmap_index_counter;
	short min_wh;

	match_assert(THIS_FILE, 571, bitmap);
	match_assert(THIS_FILE, 572, bitmap->base_address);
	match_assert(THIS_FILE, 573, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 574, x>=0 && x<bitmap->width);
	match_assert(THIS_FILE, 575, y>=0 && y<bitmap->height);
	match_assert(THIS_FILE, 576, z>=0 && z<bitmap->depth);
	match_assert(THIS_FILE, 577, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	match_assert(THIS_FILE, 578, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit) || (x==0 && y==0 && z==0));
	match_assert(THIS_FILE, 579, !TEST_BIT(bitmap->flags, _bitmap_swizzled_bit) || (x==0 && y==0 && z==0));

	width = bitmap->width;
	height = bitmap->height;
	depth = bitmap->depth;
	min_wh = TEST_BIT(bitmap->flags, _bitmap_compressed_bit) ? k_compressed_block_dimension : 1;
	bits_per_pixel = bitmap_format_get_bits_per_pixel(bitmap->format);

	for (mipmap_index_counter = 0; mipmap_index_counter < mipmap_index; mipmap_index_counter++)
	{
		address += width * height * depth;
		width = MAX(min_wh, width >> 1);
		height = MAX(min_wh, height >> 1);
		depth = FLOOR(depth >> 1, 1);
	}

	return (byte *)bitmap->base_address + (address + x + y * width + z * width * height) * bits_per_pixel / CHAR_BITS;
}

void *bitmap_cube_map_address(bitmap_data const *bitmap, short x, short y, short face_index, short mipmap_index)
{
	short width;
	long address = 0;
	long bits_per_pixel;
	short mipmap_index_counter;
	short min_wh;

	match_assert(THIS_FILE, 612, bitmap);
	match_assert(THIS_FILE, 613, bitmap->base_address);
	match_assert(THIS_FILE, 614, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 615, x>=0 && x<bitmap->width);
	match_assert(THIS_FILE, 616, y>=0 && y<bitmap->height);
	match_assert(THIS_FILE, 617, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	match_assert(THIS_FILE, 618, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit) || (x==0 && y==0));
	match_assert(THIS_FILE, 619, !TEST_BIT(bitmap->flags, _bitmap_swizzled_bit) || (x==0 && y==0));

	width = bitmap->width;
	min_wh = TEST_BIT(bitmap->flags, _bitmap_compressed_bit) ? k_compressed_block_dimension : 1;
	bits_per_pixel = bitmap_format_get_bits_per_pixel(bitmap->format);

	for (mipmap_index_counter = 0; mipmap_index_counter < mipmap_index; mipmap_index_counter++)
	{
		address += k_faces_per_cube_count * width * width;
		width = MAX(min_wh, width >> 1);
	}

	return (byte *)bitmap->base_address + (address + x + y * width + face_index * width * width) * bits_per_pixel / CHAR_BITS;
}

void *bitmap_mipmap_address(bitmap_data const *bitmap, short mipmap_index)
{
	void *address;

	match_assert(THIS_FILE, 641, bitmap);
	match_assert(THIS_FILE, 642, bitmap->base_address);

	switch (bitmap->type)
	{
	case _bitmap_type_2d:
		address = bitmap_2d_address(bitmap, 0, 0, mipmap_index);
		break;
	case _bitmap_type_3d:
		address = bitmap_3d_address(bitmap, 0, 0, 0, mipmap_index);
		break;
	case _bitmap_type_cube_map:
		address = bitmap_cube_map_address(bitmap, 0, 0, 0, mipmap_index);
		break;
	default:
		match_unreachable(THIS_FILE, 656);
	}

	return address;
}

unsigned long bitmap_format_to_a8r8g8b8(short format, void const *mipmap_address, long pixel_index)
{
	byte scratch8;
	word scratch16;
	unsigned long result;

	match_assert(THIS_FILE, 671, mipmap_address);

	switch (format)
	{
	case _bitmap_format_r5g6b5:
		result = PIXEL16_565_TO_PIXEL32(((word const *)mipmap_address)[pixel_index]);
		break;
	case _bitmap_format_a1r5g5b5:
		result = PIXEL16_1555_TO_PIXEL32(((word const *)mipmap_address)[pixel_index]);
		break;
	case _bitmap_format_a4r4g4b4:
		result = PIXEL16_4444_TO_PIXEL32(((word const *)mipmap_address)[pixel_index]);
		break;
	case _bitmap_format_x8r8g8b8:
		result = ((unsigned long const *)mipmap_address)[pixel_index];
		break;
	case _bitmap_format_a8r8g8b8:
		result = ((unsigned long const *)mipmap_address)[pixel_index];
		break;
	case _bitmap_format_a8:
		result = PIXEL32_FROM_ARGB(((byte const *)mipmap_address)[pixel_index], 0, 0, 0);
		break;
	case _bitmap_format_y8:
		scratch8 = ((byte const *)mipmap_address)[pixel_index];
		result = PIXEL32_FROM_ARGB(0xff, scratch8, scratch8, scratch8);
		break;
	case _bitmap_format_ay8:
		scratch8 = ((byte const *)mipmap_address)[pixel_index];
		result = PIXEL32_FROM_ARGB(scratch8, scratch8, scratch8, scratch8);
		break;
	case _bitmap_format_a8y8:
		scratch16 = ((word const *)mipmap_address)[pixel_index];
		scratch8 = scratch16 & 0xff;
		result = PIXEL32_FROM_ARGB(PIXEL16_A8Y8_ALPHA(scratch16), scratch8, scratch8, scratch8);
		break;
	case _bitmap_format_p8_bump:
		result = global_vector_palette[((byte const *)mipmap_address)[pixel_index]];
		break;
	case _bitmap_format_p8:
		result = ((byte const *)mipmap_address)[pixel_index];
		break;
	case _bitmap_format_argbfp32:
	{
		real_argb_color color = ((real_argb_color const *)mipmap_address)[pixel_index];

		color.alpha = PIN(color.alpha * FLOATING_POINT_PIXEL_SCALE, 0.0f, 1.0f);
		color.red = PIN(color.red * FLOATING_POINT_PIXEL_SCALE, 0.0f, 1.0f);
		color.green = PIN(color.green * FLOATING_POINT_PIXEL_SCALE, 0.0f, 1.0f);
		color.blue = PIN(color.blue * FLOATING_POINT_PIXEL_SCALE, 0.0f, 1.0f);
		result = real_argb_color_to_pixel32(&color);
		break;
	}
	case _bitmap_format_rgbfp32:
	{
		real_rgb_color color = ((real_rgb_color const *)mipmap_address)[pixel_index];

		color.red = PIN(color.red * FLOATING_POINT_PIXEL_SCALE, 0.0f, 1.0f);
		color.green = PIN(color.green * FLOATING_POINT_PIXEL_SCALE, 0.0f, 1.0f);
		color.blue = PIN(color.blue * FLOATING_POINT_PIXEL_SCALE, 0.0f, 1.0f);
		result = real_rgb_color_to_pixel32(&color);
		break;
	}
	case _bitmap_format_rgbfp16:
	{
		rgb_color color = ((rgb_color const *)mipmap_address)[pixel_index];
		real_argb_color fp_color;

		fp_color.alpha = 1.0f;
		fp_color.red = PIN(half_to_real(color.red) * FLOATING_POINT_PIXEL_SCALE, 0.0f, 1.0f);
		fp_color.green = PIN(half_to_real(color.green) * FLOATING_POINT_PIXEL_SCALE, 0.0f, 1.0f);
		fp_color.blue = PIN(half_to_real(color.blue) * FLOATING_POINT_PIXEL_SCALE, 0.0f, 1.0f);
		result = real_argb_color_to_pixel32(&fp_color);
		break;
	}
	case _bitmap_format_v8u8:
	{
		word pixel = ((word const *)mipmap_address)[pixel_index];

		result = PIXEL32_FROM_ARGB(0xff, pixel & 0xff, (pixel >> 8) & 0xff, 0);
		break;
	}
	case _bitmap_format_g8b8:
	{
		word pixel = ((word const *)mipmap_address)[pixel_index];

		result = PIXEL32_FROM_ARGB(0xff, 0, (pixel >> 8) & 0xff, pixel & 0xff);
		break;
	}
	default:
		result = 0;
		match_vassert(THIS_FILE, 770, false, "### ERROR unsupported bitmap format");
	}

	return result;
}

unsigned long bitmap_2d_get_pixel(bitmap_data const *bitmap, real_point2d const *point, real lod)
{
	unsigned long pixel;

	match_assert(THIS_FILE, 886, bitmap);
	match_assert(THIS_FILE, 887, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 889, point);
	match_assert(THIS_FILE, 890, lod>=0.0f && lod<=1.0f);
	match_assert_valid_real_point2d(THIS_FILE, 891, point);

	if (bitmap->base_address)
	{
		short x;
		short y;
		short mipmap_index;
		short width;
		short height;
		void *mipmap_address;

		if (lod < 1.0f && bitmap->mipmap_count > 0)
		{
			mipmap_index = (short)real_to_long_round((1.0f - lod) * bitmap->mipmap_count);
			match_assert(THIS_FILE, 901, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
		}
		else
		{
			mipmap_index = 0;
		}

		width = bitmap_mipmap_get_width(bitmap, mipmap_index);
		height = bitmap_mipmap_get_height(bitmap, mipmap_index);

		if ((width & (width - 1)) == 0)
		{
			x = (short)(real_to_long_round(width * point->x - 0.5f) & (width - 1));
		}
		else
		{
			x = (short)((real_to_long_round(width * point->x - 0.5f) % width + width) % width);
		}

		if ((height & (height - 1)) == 0)
		{
			y = (short)(real_to_long_round(height * point->y - 0.5f) & (height - 1));
		}
		else
		{
			y = (short)((real_to_long_round(height * point->y - 0.5f) % height + height) % height);
		}

		mipmap_address = bitmap_mipmap_address(bitmap, mipmap_index);
		pixel = bitmap_get_pixel_internal(bitmap->base_address, bitmap->pixels_size[_texture_size_standard],
			(byte *)mipmap_address, x, y, width, height, bitmap->format, bitmap->flags);
	}
	else
	{
		pixel = (unsigned long)NONE;
	}

	return pixel;
}

static unsigned long bitmap_get_pixel_internal(void const *base_address, long pixels_size, byte *mipmap_address, short x, short y, short mipmap_width, short mipmap_height, short format, word flags)
{
	unsigned long pixel;

	if (TEST_BIT(flags, _bitmap_compressed_bit))
	{
		static bool warned = false;
		short block_size = (k_compressed_block_pixel_count * bitmap_format_get_bits_per_pixel(format)) / CHAR_BITS;
		short block_x = x / k_compressed_block_dimension;
		short block_y = y / k_compressed_block_dimension;
		short original_x = x;
		short original_y = y;
		byte *block_address = mipmap_address + (block_x + block_y * mipmap_width / k_compressed_block_dimension) * block_size;

		x &= k_compressed_block_dimension - 1;
		y &= k_compressed_block_dimension - 1;

		if (block_address < base_address || block_address >= (byte const *)base_address + pixels_size)
		{
			if (!warned)
			{
				match_vwarn(THIS_FILE, 819, block_address >= base_address,
					csnzprintf(temporary, sizeof(temporary), "bitmap_get_pixel_internal tried to access compressed block @ -%d bytes from address start (w=%d, h=%d, x=%d, y=%d)",
						(byte const *)base_address - block_address, mipmap_width, mipmap_height, original_x, original_y));
				match_vwarn(THIS_FILE, 826, block_address < (byte const *)base_address + pixels_size,
					csnzprintf(temporary, sizeof(temporary), "bitmap_get_pixel_internal tried to access compressed block @ -%d bytes from address end (w=%d, h=%d, x=%d, y=%d)",
						block_address - (byte const *)base_address - pixels_size, mipmap_width, mipmap_height, original_x, original_y));
				warned = true;
			}

			block_address = (byte *)base_address;
			x = y = 0;
		}

		switch (format)
		{
		case _bitmap_format_dxt1:
			HaloS3TC::DecodeBlockRGB__single_pixel((HaloS3TC::S3TCBlockRGB const *)block_address, (HaloS3TC::S3TC_COLOR *)&pixel, x, y);
			break;
		case _bitmap_format_dxt3:
			HaloS3TC::DecodeBlockAlpha4__single_pixel((HaloS3TC::S3TCBlockAlpha4 const *)block_address, (HaloS3TC::S3TC_COLOR *)&pixel, x, y);
			break;
		case _bitmap_format_dxt5:
			HaloS3TC::DecodeBlockAlpha3__single_pixel((HaloS3TC::S3TCBlockAlpha3 const *)block_address, (HaloS3TC::S3TC_COLOR *)&pixel, x, y);
			break;
		default:
			pixel = 0;
			match_vassert(THIS_FILE, 848, false, "### ERROR unsupported bitmap format");
		}
	}
	else
	{
		long pixel_index;

		if (TEST_BIT(flags, _bitmap_swizzled_by_tool_bit))
		{
			long result[2];

			match_assert(THIS_FILE, 862, x>=0 && x<4096);
			match_assert(THIS_FILE, 863, y>=0 && y<4096);

			bitmap_swizzle_vector2d(mipmap_width, mipmap_height, x, y, result);
			pixel_index = result[0] | result[1];
		}
		else
		{
			pixel_index = x + y * mipmap_width;
		}

		pixel = bitmap_format_to_a8r8g8b8(format, mipmap_address, pixel_index);
	}

	return pixel;
}

void bitmap_cube_map_get_vector(bitmap_data const *bitmap, long face_index, long x, long y, real_vector3d *vector)
{
	real sample_x = (real)x / (real)bitmap->width + 0.5f;
	real sample_y = (real)y / (real)bitmap->height + 0.5f;

	sample_x = sample_x * 2.0f - 1.0f;
	sample_y = sample_y * 2.0f - 1.0f;

	switch (face_index)
	{
	case _cube_map_positive_x:
		vector->i = 1.0f;
		vector->k = -sample_x;
		vector->j = sample_y;
		break;
	case _cube_map_negative_x:
		vector->j = -1.0f;
		vector->i = sample_x;
		vector->k = sample_y;
		break;
	case _cube_map_positive_y:
		vector->i = -1.0f;
		vector->k = sample_x;
		vector->j = sample_y;
		break;
	case _cube_map_negative_y:
		vector->j = 1.0f;
		vector->i = sample_x;
		vector->k = -sample_y;
		break;
	case _cube_map_positive_z:
		vector->k = 1.0f;
		vector->i = sample_x;
		vector->j = sample_y;
		break;
	case _cube_map_negative_z:
		vector->k = -1.0f;
		vector->i = -sample_x;
		vector->j = sample_y;
		break;
	default:
		match_unreachable(THIS_FILE, 1004);
	}
}

unsigned long bitmap_cube_map_get_pixel(bitmap_data const *bitmap, real_vector3d const *vector, real lod)
{
	long major_axis = projection_from_vector3d(vector);
	long major_axis_sign = vector->n[major_axis] < 0.0f;
	long face_index;
	real_vector2d sample;
	unsigned long sample_color;
	short mipmap_index;
	short width;
	short height;

	if (lod < 1.0f && bitmap->mipmap_count > 0)
	{
		mipmap_index = (short)real_to_long_round((1.0f - lod) * bitmap->mipmap_count);
		match_assert(THIS_FILE, 1036, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	}
	else
	{
		mipmap_index = 0;
	}

	width = bitmap_mipmap_get_width(bitmap, mipmap_index);
	height = bitmap_mipmap_get_height(bitmap, mipmap_index);

	switch (major_axis)
	{
	case _x:
		face_index = major_axis_sign ? _cube_map_positive_y : _cube_map_positive_x;
		break;
	case _y:
		face_index = major_axis_sign ? _cube_map_negative_y : _cube_map_negative_x;
		break;
	case _z:
		face_index = major_axis_sign ? _cube_map_negative_z : _cube_map_positive_z;
		break;
	default:
		match_unreachable(THIS_FILE, 1062);
	}

	switch (face_index)
	{
	case _cube_map_positive_x:
		set_real_vector2d(&sample, -(vector->k) / vector->i, -(vector->j) / vector->i);
		break;
	case _cube_map_negative_x:
		set_real_vector2d(&sample, vector->i / (vector->j), (vector->k) / vector->j);
		break;
	case _cube_map_positive_y:
		set_real_vector2d(&sample, (vector->k) / (-vector->i), vector->j / vector->i);
		break;
	case _cube_map_negative_y:
		set_real_vector2d(&sample, vector->i / (-vector->j), (-vector->k) / (-vector->j));
		break;
	case _cube_map_positive_z:
		set_real_vector2d(&sample, vector->i / (vector->k), -(vector->j) / vector->k);
		break;
	case _cube_map_negative_z:
		set_real_vector2d(&sample, (-vector->i) / (-vector->k), (vector->j) / (-vector->k));
		break;
	default:
		match_unreachable(THIS_FILE, 1093);
	}

	sample.i = width * PIN(sample.i * 0.5f + 0.5f, 0.0f, 1.0f);
	sample.j = height * PIN(sample.j * 0.5f + 0.5f, 0.0f, 1.0f);

	{
		long cubemap_face_size = bitmap_format_get_bits_per_pixel(bitmap->format) * width * height / CHAR_BITS;
		void *mipmap_address = bitmap_mipmap_address(bitmap, mipmap_index);

		sample_color = bitmap_get_pixel_internal(bitmap->base_address, bitmap->pixels_size[_texture_size_standard],
			(byte *)mipmap_address + face_index * cubemap_face_size, (short)sample.i, (short)sample.j, width, height,
			bitmap->format, bitmap->flags);
	}

	return sample_color;
}

void bitmap_3d_slice_extract(bitmap_data const *source_bitmap, short source_mipmap_index, short source_slice_index, bitmap_data *slice_bitmap)
{
	long pixel_data_size;
	void const *src_address;
	void *dst_address;

	match_assert(THIS_FILE, 1132, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 1133, source_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1134, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1135, source_slice_index>=0 && source_slice_index<source_bitmap->depth);
	match_assert(THIS_FILE, 1136, MAX(1, source_bitmap->width >>source_mipmap_index)==slice_bitmap->width);
	match_assert(THIS_FILE, 1137, MAX(1, source_bitmap->height>>source_mipmap_index)==slice_bitmap->height);
	match_assert(THIS_FILE, 1138, !TEST_BIT(source_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 1140, bitmap_verify(slice_bitmap, FALSE));
	match_assert(THIS_FILE, 1141, slice_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 1142, slice_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1143, slice_bitmap->format==source_bitmap->format);
	match_assert(THIS_FILE, 1144, !TEST_BIT(slice_bitmap->flags, _bitmap_swizzled_bit));

	pixel_data_size = bitmap_get_pixel_data_size(slice_bitmap);
	src_address = bitmap_3d_address(source_bitmap, 0, 0, source_slice_index, source_mipmap_index);
	dst_address = bitmap_mipmap_address(slice_bitmap, 0);
	csmemcpy(dst_address, src_address, pixel_data_size);
}

void bitmap_3d_slice_insert(bitmap_data const *slice_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, short destination_slice_index)
{
	long pixel_data_size;
	void const *src_address;
	void *dst_address;

	match_assert(THIS_FILE, 1167, bitmap_verify(slice_bitmap, FALSE));
	match_assert(THIS_FILE, 1168, slice_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 1169, slice_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1170, slice_bitmap->format==destination_bitmap->format);
	match_assert(THIS_FILE, 1171, !TEST_BIT(slice_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 1173, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 1174, destination_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1175, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1176, destination_slice_index>=0 && destination_slice_index<destination_bitmap->depth);
	match_assert(THIS_FILE, 1177, MAX(1, destination_bitmap->width >>destination_mipmap_index)==slice_bitmap->width);
	match_assert(THIS_FILE, 1178, MAX(1, destination_bitmap->height>>destination_mipmap_index)==slice_bitmap->height);
	match_assert(THIS_FILE, 1179, !TEST_BIT(destination_bitmap->flags, _bitmap_swizzled_bit));

	pixel_data_size = bitmap_get_pixel_data_size(slice_bitmap);
	dst_address = bitmap_3d_address(destination_bitmap, 0, 0, destination_slice_index, destination_mipmap_index);
	src_address = bitmap_mipmap_address(slice_bitmap, 0);
	csmemcpy(dst_address, src_address, pixel_data_size);
}

void bitmap_cube_map_face_extract(bitmap_data const *source_bitmap, short source_mipmap_index, short source_face_index, bitmap_data *face_bitmap)
{
	long pixel_data_size;
	void const *src_address;
	void *dst_address;

	match_assert(THIS_FILE, 1202, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 1203, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1204, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1205, source_face_index>=0 && source_face_index<k_faces_per_cube_count);
	match_assert(THIS_FILE, 1206, MAX(1, source_bitmap->width >>source_mipmap_index)==face_bitmap->width);
	match_assert(THIS_FILE, 1207, MAX(1, source_bitmap->height>>source_mipmap_index)==face_bitmap->height);
	match_assert(THIS_FILE, 1208, !TEST_BIT(source_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 1210, bitmap_verify(face_bitmap, FALSE));
	match_assert(THIS_FILE, 1211, face_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 1212, face_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1213, face_bitmap->format==source_bitmap->format);
	match_assert(THIS_FILE, 1214, !TEST_BIT(face_bitmap->flags, _bitmap_swizzled_bit));

	pixel_data_size = bitmap_get_pixel_data_size(face_bitmap);
	src_address = bitmap_cube_map_address(source_bitmap, 0, 0, source_face_index, source_mipmap_index);
	dst_address = bitmap_mipmap_address(face_bitmap, 0);
	csmemcpy(dst_address, src_address, pixel_data_size);
}

void bitmap_cube_map_face_insert(bitmap_data const *face_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, short destination_face_index)
{
	long pixel_data_size;
	void const *src_address;
	void *dst_address;

	match_assert(THIS_FILE, 1237, bitmap_verify(face_bitmap, FALSE));
	match_assert(THIS_FILE, 1238, face_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 1239, face_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1240, face_bitmap->format==destination_bitmap->format);
	match_assert(THIS_FILE, 1241, !TEST_BIT(face_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 1243, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 1244, destination_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1245, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1246, destination_face_index>=0 && destination_face_index<k_faces_per_cube_count);
	match_assert(THIS_FILE, 1247, MAX(1, destination_bitmap->width >>destination_mipmap_index)==face_bitmap->width);
	match_assert(THIS_FILE, 1248, MAX(1, destination_bitmap->height>>destination_mipmap_index)==face_bitmap->height);
	match_assert(THIS_FILE, 1249, !TEST_BIT(destination_bitmap->flags, _bitmap_swizzled_bit));

	pixel_data_size = bitmap_get_pixel_data_size(face_bitmap);
	dst_address = bitmap_cube_map_address(destination_bitmap, 0, 0, destination_face_index, destination_mipmap_index);
	src_address = bitmap_mipmap_address(face_bitmap, 0);
	csmemcpy(dst_address, src_address, pixel_data_size);
}

short bitmap_get_max_mipmap_count(bitmap_data const *bitmap)
{
	short mipmap_count = 0;

	match_assert(THIS_FILE, 1265, bitmap_verify(bitmap, FALSE));

	if (TEST_BIT(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit))
	{
		mipmap_count = floor_log2(MAX(bitmap->width, MAX(bitmap->height, bitmap->depth)));
	}

	return mipmap_count;
}

long bitmap_get_pixel_count(bitmap_data const *bitmap)
{
	long pixel_count = 0;

	match_assert(THIS_FILE, 1281, bitmap_verify(bitmap, FALSE));

	for (short mipmap_index = 0; mipmap_index <= bitmap->mipmap_count; mipmap_index++)
	{
		pixel_count += bitmap_mipmap_get_pixel_count(bitmap, mipmap_index);
	}

	return pixel_count;
}

long bitmap_get_pixel_data_size(bitmap_data const *bitmap)
{
	bool dxt_compressed = false;
	long pixel_data_size;
	long texel_count;
	short pixel_size;

	switch (bitmap->format)
	{
	case _bitmap_format_dxt1:
	case _bitmap_format_dxt3:
	case _bitmap_format_dxt5:
		dxt_compressed = true;
		break;
	}

	match_assert(THIS_FILE, 1308, bitmap_verify(bitmap, FALSE));

	texel_count = bitmap_get_pixel_count(bitmap);
	pixel_size = bitmap_format_get_bits_per_pixel(bitmap->format);

	match_assert(THIS_FILE, 1315, !dxt_compressed || (bitmap_mipmap_get_width(bitmap, bitmap->mipmap_count) >= 1));
	match_assert(THIS_FILE, 1316, !dxt_compressed || (bitmap_mipmap_get_height(bitmap, bitmap->mipmap_count) >= 1));

	pixel_data_size = texel_count * pixel_size / CHAR_BITS;

	return pixel_data_size;
}

short bitmap_mipmap_get_width(bitmap_data const *bitmap, short mipmap_index)
{
	short physical_width;

	match_assert(THIS_FILE, 1330, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1331, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	physical_width = MAX(bitmap->width >> mipmap_index, 1);

	if (TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
	{
		physical_width += BITMAP_BLOCK_PADDING(physical_width);
	}

	return physical_width;
}

short bitmap_mipmap_get_height(bitmap_data const *bitmap, short mipmap_index)
{
	short physical_height;

	match_assert(THIS_FILE, 1349, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1350, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	physical_height = MAX(bitmap->height >> mipmap_index, 1);

	if (TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
	{
		physical_height += BITMAP_BLOCK_PADDING(physical_height);
	}

	return physical_height;
}

short bitmap_mipmap_get_depth(bitmap_data const *bitmap, short mipmap_index)
{
	match_assert(THIS_FILE, 1366, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1367, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	return MAX(bitmap->depth >> mipmap_index, 1);
}

long bitmap_mipmap_get_pixel_count(bitmap_data const *bitmap, short mipmap_index)
{
	long mipmap_pixel_count = 0;
	short width;
	short height;
	short depth;

	match_assert(THIS_FILE, 1378, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1379, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	width = bitmap_mipmap_get_width(bitmap, mipmap_index);
	height = bitmap_mipmap_get_height(bitmap, mipmap_index);
	depth = bitmap_mipmap_get_depth(bitmap, mipmap_index);
	mipmap_pixel_count = width * height * depth;

	if (bitmap->type == _bitmap_type_cube_map)
	{
		mipmap_pixel_count *= k_faces_per_cube_count;
	}

	return mipmap_pixel_count;
}

long bitmap_mipmap_get_pixel_data_size(bitmap_data const *bitmap, short mipmap_index)
{
	long pixel_data_size = 0;
	long pixel_count;
	short pixel_size;

	match_assert(THIS_FILE, 1402, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1403, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	pixel_count = bitmap_mipmap_get_pixel_count(bitmap, mipmap_index);
	pixel_size = bitmap_format_get_bits_per_pixel(bitmap->format);
	pixel_data_size = pixel_count * pixel_size / CHAR_BITS;

	return pixel_data_size;
}

long bitmap_mipmap_get_row_pitch(bitmap_data const *bitmap, short mipmap_index)
{
	long row_pitch = 0;
	short row_width;
	short pixel_size;

	match_assert(THIS_FILE, 1420, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1421, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	row_width = bitmap_mipmap_get_width(bitmap, mipmap_index);
	pixel_size = bitmap_format_get_bits_per_pixel(bitmap->format);
	row_pitch = row_width * pixel_size / CHAR_BITS;

	return row_pitch;
}

long bitmap_size_get_mipmap_pixel_size(short width, short height, short depth, short bitmap_format, short row_byte_alignment, short mipmap_index)
{
	short mipmap_width = MAX(width >> mipmap_index, 1);
	short mipmap_height = MAX(height >> mipmap_index, 1);
	short mipmap_depth = MAX(depth >> mipmap_index, 1);
	short mipmap_row_pitch;
	short pixel_bits;

	if (bitmap_format_is_compressed(bitmap_format))
	{
		mipmap_width += BITMAP_BLOCK_PADDING(mipmap_width);
		mipmap_height += BITMAP_BLOCK_PADDING(mipmap_height);
	}

	pixel_bits = bitmap_format_get_bits_per_pixel(bitmap_format);
	mipmap_row_pitch = mipmap_width * pixel_bits / CHAR_BITS;

	if (row_byte_alignment > 0)
	{
		match_assert(THIS_FILE, 1465, !bitmap_format_is_compressed(bitmap_format));
		match_assert(THIS_FILE, 1466, (row_byte_alignment&(row_byte_alignment-1))==0);

		mipmap_row_pitch = (mipmap_row_pitch + row_byte_alignment - 1) & ~(row_byte_alignment - 1);
	}

	return mipmap_row_pitch * mipmap_height * mipmap_depth;
}

long bitmap_size_get_total_pixel_size(short width, short height, short depth, short bitmap_format, short row_byte_alignment, short mipmap_count)
{
	long pixel_size = 0;
	short mipmap_index;

	for (mipmap_index = 0; mipmap_index <= mipmap_count; mipmap_index++)
	{
		pixel_size += bitmap_size_get_mipmap_pixel_size(width, height, depth, bitmap_format, row_byte_alignment, mipmap_index);
	}

	return pixel_size;
}

void bitmap_byte_swap_pixels(bitmap_data *bitmap)
{
	return;
}

bool bitmap_verify(bitmap_data const *bitmap, bool import)
{
	bool success = true;

	match_assert(THIS_FILE, 1506, bitmap);

	if (bitmap->signature != k_bitmap_signature)
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2297).c_str(), bitmap);
#else
		error(_error_silent, "### ERROR bitmap @%p invalid signature", bitmap);
#endif
		success = false;
	}

	if (!VALID_BITS(bitmap->flags, k_bitmap_flag_count))
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2298).c_str(), bitmap);
#else
		error(_error_silent, "### ERROR bitmap @%p invalid flags", bitmap);
#endif
		success = false;
	}

	if (!(bitmap->type >= 0 && bitmap->type < k_bitmap_type_count))
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2299).c_str(), bitmap, bitmap->type);
#else
		error(_error_silent, "### ERROR bitmap @%p type %d out of range", bitmap, bitmap->type);
#endif
		success = false;
	}

	if (!bitmap_format_type_valid_width(bitmap->format, bitmap->type, bitmap->width))
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2300).c_str(), bitmap, bitmap->width);
#else
		error(_error_silent, "### ERROR bitmap @%p invalid width %d", bitmap, bitmap->width);
#endif
		success = false;
	}

	if (!bitmap_format_type_valid_height(bitmap->format, bitmap->type, bitmap->height))
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2301).c_str(), bitmap, bitmap->height);
#else
		error(_error_silent, "### ERROR bitmap @%p invalid height %d", bitmap, bitmap->height);
#endif
		success = false;
	}

	if (!bitmap_format_type_valid_depth(bitmap->format, bitmap->type, bitmap->depth))
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2301).c_str(), bitmap, bitmap->depth);
#else
		error(_error_silent, "### ERROR bitmap @%p invalid height %d", bitmap, bitmap->depth);
#endif
		success = false;
	}

	if (bitmap->mipmap_count < 0
		|| bitmap->mipmap_count > floor_log2(MAX(bitmap->width, MAX(bitmap->height, bitmap->depth))))
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2302).c_str(), bitmap, bitmap->mipmap_count);
#else
		error(_error_silent, "### ERROR bitmap @%p invalid mipmap count %d", bitmap, bitmap->mipmap_count);
#endif
		success = false;
	}

	if (TEST_BIT(bitmap->flags, _bitmap_linear_bit))
	{
		if (bitmap->mipmap_count != 0 && bitmap->mipmap_count != 1)
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2303).c_str(), bitmap, bitmap->width, bitmap->height);
#else
			error(_error_silent, "### ERROR linear bitmap @%p (#%dx#%d) should not have mip levels", bitmap, bitmap->width, bitmap->height);
#endif
			success = false;
		}

		if (bitmap_format_is_compressed(bitmap->format))
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2304).c_str(), bitmap, bitmap->width, bitmap->height);
#else
			error(_error_silent, "### ERROR linear bitmap @%p (#%dx#%d) should not be compressed", bitmap, bitmap->width, bitmap->height);
#endif
			success = false;
		}
	}

	if (success && import)
	{
		if (bitmap->format != _bitmap_format_a8r8g8b8)
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2305).c_str(), bitmap, bitmap->width, bitmap->height);
#else
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should be A8R8G8B8", bitmap, bitmap->width, bitmap->height);
#endif
			success = false;
		}

		if (!bitmap->base_address)
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2306).c_str(), bitmap, bitmap->width, bitmap->height);
#else
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) has no pixels", bitmap, bitmap->width, bitmap->height);
#endif
			success = false;
		}

		if (bitmap->mipmap_count != 0)
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2307).c_str(), bitmap, bitmap->width, bitmap->height);
#else
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should have mipmap_count == 0", bitmap, bitmap->width, bitmap->height);
#endif
			success = false;
		}

		if (TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2308).c_str(), bitmap, bitmap->width, bitmap->height);
#else
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should not have _bitmap_compressed_bit set", bitmap, bitmap->width, bitmap->height);
#endif
			success = false;
		}

		if (TEST_BIT(bitmap->flags, _bitmap_palettized_bit))
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2309).c_str(), bitmap, bitmap->width, bitmap->height);
#else
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should not have _bitmap_palettized_bit set", bitmap, bitmap->width, bitmap->height);
#endif
			success = false;
		}

		if (TEST_BIT(bitmap->flags, _bitmap_swizzled_bit))
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2310).c_str(), bitmap, bitmap->width, bitmap->height);
#else
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should not have _bitmap_swizzled_bit set", bitmap, bitmap->width, bitmap->height);
#endif
			success = false;
		}
	}

	return success;
}

e_add_resource_result bitmap_write_to_cache(bitmap_data *bitmap, void *context, void *scratch_space, long scratch_space_size, e_add_resource_result (*write_function)(void *context, void const *data, long size, long *offset))
{
	bool success = true;
	e_add_resource_result result = _add_resource_succeeded;

	match_assert(THIS_FILE, 1677, bitmap);
	match_assert(THIS_FILE, 1678, scratch_space);
	match_assert(THIS_FILE, 1679, scratch_space_size>0);
	match_assert(THIS_FILE, 1680, write_function);

	bitmap->cache_pixels_offset[_texture_size_medium] = 0;
	bitmap->pixels_size[_texture_size_medium] = 0;
	bitmap->cache_block_index[_texture_size_medium] = NONE;
	bitmap->cache_base_address[_texture_size_medium] = NULL;
	bitmap->cache_pixels_offset[_texture_size_low] = 0;
	bitmap->pixels_size[_texture_size_low] = 0;
	bitmap->cache_block_index[_texture_size_low] = NONE;
	bitmap->cache_base_address[_texture_size_low] = NULL;

	{
		e_texture_size texture_size = _texture_size_standard;
		long mipmap_index = (long)texture_size_get_mipmap_offset(texture_size);
		long offset = NONE;
		long size = 0;

		success = success && bitmap_write_pixels_to_buffer(bitmap, mipmap_index, scratch_space_size, scratch_space, &size);

		if (size > 0)
		{
			result = write_function(context, scratch_space, size, &offset);
			success = success && result != _add_resource_failed;
		}

		if (success)
		{
			bitmap->cache_pixels_offset[texture_size] = offset;
			bitmap->pixels_size[texture_size] = size;
			bitmap->cache_block_index[texture_size] = NONE;
			bitmap->cache_base_address[texture_size] = NULL;
		}
	}

	if (!success)
	{
		result = _add_resource_failed;
	}

	return result;
}

bool bitmap_write_pixels_to_buffer(bitmap_data *bitmap, long mipmap_index, long buffer_size, void *buffer, long *pixels_size)
{
	bool success = true;
	long result = wdp_compress_bitmap(bitmap, buffer_size, buffer, pixels_size);

	if (result < 0)
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2311).c_str(), result);
#else
		error(_error_silent, "bitmap_write_pixels_to_buffer: error %x during wdp_compress", result);
#endif
		success = false;
	}

	return success;
}

static bool bitmap_format_type_valid_width(short format, short type, short width)
{
	return width > 0 && width <= k_maximum_bitmap_width;
}

static bool bitmap_format_type_valid_height(short format, short type, short height)
{
	return height > 0 && height <= k_maximum_bitmap_height;
}

static bool bitmap_format_type_valid_depth(short format, short type, short depth)
{
	return depth > 0 && depth <= k_maximum_bitmap_depth && (depth == 1 || type == _bitmap_type_3d);
}

char const *bitmap_cache_usage_get_string(e_bitmap_cache_usage usage)
{
	char const *result = "";
	char const *table[k_bitmap_cache_usage_count] =
	{
		"default",
		"environment",
		"environment_bump",
		"environment_lightmap",
		"scenery",
		"scenery_bump",
		"weapon",
		"weapon_bump",
		"vehicle",
		"vehicle_bump",
		"biped",
		"biped_bump",
		"object",
		"object_bump",
		"effect",
		"hud",
		"ui",
		"sky",
		"first_person",
		"rasterizer"
	};

	if (usage >= 0 && usage < k_bitmap_cache_usage_count)
	{
		result = table[usage];
	}

	return result;
}
