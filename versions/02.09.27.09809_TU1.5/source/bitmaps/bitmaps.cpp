/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_palettes.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/s3tc/s3tc.h"
#include "cache/cache_file_dynamic.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#ifdef OPENH2_NATIVE
/* port: TU addresses pixels with signed long bit offsets. */
#include <limits.h>
#include <stdexcept>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\bitmaps\\bitmaps.cpp"

enum
{
	_mip_level_test_color_alpha = 0,
	_mip_level_test_color_red,
	_mip_level_test_color_green,
	_mip_level_test_color_blue,
	k_mip_level_test_color_component_count,

	k_mip_level_test_color_count = 22
};

/* Pixels of the floating point formats are scaled by this before they are clamped. */
#define FLOATING_POINT_PIXEL_SCALE 100.0f

/* ---------- macros */

/* What is missing to the next multiple of the size of a compressed block. */
#define BITMAP_BLOCK_PADDING(size) \
	((k_compressed_block_dimension - ((size) & (k_compressed_block_dimension - 1))) & (k_compressed_block_dimension - 1))

/* The components keep their eight bits: with fewer in the pixel, they run into each other. */
#define MIP_LEVEL_TEST_COLOR_ARGB(level, alpha_shift, red_shift, green_shift) \
	((k_mip_level_test_colors[level][_mip_level_test_color_alpha] << (alpha_shift)) \
	| (k_mip_level_test_colors[level][_mip_level_test_color_red] << (red_shift)) \
	| (k_mip_level_test_colors[level][_mip_level_test_color_green] << (green_shift)) \
	| k_mip_level_test_colors[level][_mip_level_test_color_blue])

/* The upper byte is only ever 0 or 1: the original has a logical and. */
#define MIP_LEVEL_TEST_COLOR_TWO_BYTES(level, component) \
	(((k_mip_level_test_colors[level][component] && 0xFF) << 8) \
	| (k_mip_level_test_colors[level][component] & 0xFF))

/* ---------- prototypes */

inline real half_to_real(unsigned short y);
static bool bitmap_format_type_valid_width(short format, short type, short width);
static bool bitmap_format_type_valid_height(short format, short type, short height);
static bool bitmap_format_type_valid_depth(short format, short type, short depth);
static unsigned long bitmap_get_pixel_internal(void const *base_address, long pixels_size, byte *mipmap_address, short x, short y, short mipmap_width, short mipmap_height, short format, word flags);
static void bitmap_downsample(bitmap_data *bitmap, long downsample_count);
static bool bitmap_write_test_miplevels_to_buffer(bitmap_data *bitmap, long mipmap_index, long buffer_size, void *buffer, long *pixels_size);

/* ---------- globals */

/* What the mipmaps are filled with when _bitmap_mipmap_debug_level_bit is set. */
static word const k_mip_level_test_colors[k_mip_level_test_color_count][k_mip_level_test_color_component_count] =
{
	{ 255, 255, 0, 0 },
	{ 255, 255, 128, 0 },
	{ 255, 255, 255, 0 },
	{ 255, 128, 255, 128 },
	{ 255, 0, 255, 0 },
	{ 255, 0, 255, 1 },
	{ 255, 0, 0, 1 },
	{ 255, 128, 128, 1 },
	{ 255, 0, 0, 0 },
	{ 255, 128, 128, 128 },
	{ 255, 255, 255, 1 },
	{ 255, 255, 0, 0 },
	{ 255, 255, 128, 0 },
	{ 255, 255, 255, 0 },
	{ 255, 128, 255, 128 },
	{ 255, 0, 255, 0 },
	{ 255, 0, 255, 1 },
	{ 255, 0, 0, 1 },
	{ 255, 128, 128, 1 },
	{ 255, 0, 0, 0 },
	{ 255, 128, 128, 128 },
	{ 255, 255, 255, 1 }
};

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
		match_assert(THIS_FILE, 86, type>=0 && type<k_bitmap_type_count);
		match_assert(THIS_FILE, 87, bitmap_type_string_table[k_bitmap_type_count]==NULL);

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
		match_assert(THIS_FILE, 132, format>=0 && format<k_bitmap_format_count);
		match_assert(THIS_FILE, 133, bitmap_format_string_table[k_bitmap_format_count]==NULL);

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
		match_assert(THIS_FILE, 177, format>=0 && format<k_bitmap_format_count);
		match_assert(THIS_FILE, 178, bitmap_format_bits_per_pixel_table[format]!=0);
		match_assert(THIS_FILE, 179, bitmap_format_bits_per_pixel_table[k_bitmap_format_count]==NONE);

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

#ifdef OPENH2_NATIVE
/* port: the constructor still owns the descriptor if sizing or allocation fails. */
static void bitmap_new_pixels(bitmap_data *bitmap, long line)
{
	try
	{
		long size = bitmap_get_pixel_data_size(bitmap);
		bitmap->base_address = match_malloc(THIS_FILE, line, size);
		if (!bitmap->base_address)
			throw std::runtime_error("Bitmap allocation failed");
	}
	catch (...)
	{
		match_free(THIS_FILE, line, bitmap);
		throw;
	}
}
#endif

bitmap_data *bitmap_2d_new(short width, short height, short mipmap_count_excluding_highest, short format, word flags)
{
	match_assert(THIS_FILE, 213, bitmap_format_type_valid_width (format, _bitmap_type_2d, width));
	match_assert(THIS_FILE, 214, bitmap_format_type_valid_height(format, _bitmap_type_2d, height));

	bitmap_data *bitmap = (bitmap_data *)match_malloc(THIS_FILE, 216, sizeof(bitmap_data));

	if (bitmap)
	{
		csmemset(bitmap, 0, sizeof(bitmap_data));
		bitmap->signature = BITMAP_SIGNATURE;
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
#ifdef OPENH2_NATIVE
			/* port: size the complete image before allocating. */
			bitmap_new_pixels(bitmap, 249);
#else
			bitmap->base_address = match_malloc(THIS_FILE, 249, bitmap_get_pixel_data_size(bitmap));
#endif
		}

		if (bitmap->base_address || TEST_BIT(flags, _bitmap_preallocated_bit))
		{
			match_assert(THIS_FILE, 254, bitmap_verify(bitmap, FALSE));
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate bitmap->base_address");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate bitmap");
	}

	return bitmap;
}

bitmap_data *bitmap_3d_new(short width, short height, short depth, short mipmap_count_excluding_highest, short format, word flags)
{
	match_assert(THIS_FILE, 279, bitmap_format_type_valid_width (format, _bitmap_type_3d, width));
	match_assert(THIS_FILE, 280, bitmap_format_type_valid_height(format, _bitmap_type_3d, height));
#ifdef OPENH2_NATIVE
	/* port: preserve the depth when storing it in the descriptor. */
	if (depth < 1 || depth > CHAR_MAX)
		throw std::runtime_error("Invalid bitmap depth");
#endif
	match_assert(THIS_FILE, 281, bitmap_format_type_valid_depth (format, _bitmap_type_3d, depth));

	bitmap_data *bitmap = (bitmap_data *)match_malloc(THIS_FILE, 283, sizeof(bitmap_data));

	if (bitmap)
	{
		csmemset(bitmap, 0, sizeof(bitmap_data));
		bitmap->signature = BITMAP_SIGNATURE;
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

#ifdef OPENH2_NATIVE
		/* port: size the complete image before allocating. */
		bitmap_new_pixels(bitmap, 312);
#else
		bitmap->base_address = match_malloc(THIS_FILE, 312, bitmap_get_pixel_data_size(bitmap));
#endif

		if (bitmap->base_address)
		{
			match_assert(THIS_FILE, 316, bitmap_verify(bitmap, FALSE));
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate bitmap->base_address");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate bitmap");
	}

	return bitmap;
}

bitmap_data *bitmap_cube_map_new(short width, short mipmap_count_excluding_highest, short format, word flags)
{
	match_assert(THIS_FILE, 339, bitmap_format_type_valid_width(format, _bitmap_type_cube_map, width));
	match_assert(THIS_FILE, 340, (width&(width-1))==0);

	bitmap_data *bitmap = (bitmap_data *)match_malloc(THIS_FILE, 342, sizeof(bitmap_data));

	if (bitmap)
	{
		csmemset(bitmap, 0, sizeof(bitmap_data));
		bitmap->signature = BITMAP_SIGNATURE;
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

#ifdef OPENH2_NATIVE
		/* port: size the complete image before allocating. */
		bitmap_new_pixels(bitmap, 372);
#else
		bitmap->base_address = match_malloc(THIS_FILE, 372, bitmap_get_pixel_data_size(bitmap));
#endif

		if (bitmap->base_address)
		{
			match_assert(THIS_FILE, 376, bitmap_verify(bitmap, FALSE));
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate bitmap->base_address");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate bitmap");
	}

	return bitmap;
}

void bitmap_rebuild(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 394, bitmap);

	if (!bitmap->hardware_format)
	{
		rasterizer_bitmap_new(bitmap);
	}

	rasterizer_bitmap_changed(bitmap);

	match_assert(THIS_FILE, 407, bitmap_verify(bitmap, FALSE));
}

void bitmap_changed(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 415, bitmap);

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
				match_free(THIS_FILE, 433, bitmap->base_address);
			}

			match_free(THIS_FILE, 436, bitmap);
		}
	}
}

void *bitmap_2d_address(bitmap_data const *bitmap, short x, short y, short mipmap_index)
{
	short width, height;
	short min_wh;
	long bits_per_pixel;
	short mipmap_index_counter;
	long address = 0;

	match_assert(THIS_FILE, 455, bitmap);
	match_assert(THIS_FILE, 456, bitmap->base_address);
	match_assert(THIS_FILE, 457, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 458, x>=0 && x<bitmap->width);
	match_assert(THIS_FILE, 459, y>=0 && y<bitmap->height);
	match_assert(THIS_FILE, 460, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	match_assert(THIS_FILE, 461, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit) || (x==0 && y==0));
	match_assert(THIS_FILE, 462, !TEST_BIT(bitmap->flags, _bitmap_swizzled_bit) || (x==0 && y==0));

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
	short width, height, depth;
	short min_wh;
	long bits_per_pixel;
	short mipmap_index_counter;
	long address = 0;

	match_assert(THIS_FILE, 493, bitmap);
	match_assert(THIS_FILE, 494, bitmap->base_address);
	match_assert(THIS_FILE, 495, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 496, x>=0 && x<bitmap->width);
	match_assert(THIS_FILE, 497, y>=0 && y<bitmap->height);
	match_assert(THIS_FILE, 498, z>=0 && z<bitmap->depth);
	match_assert(THIS_FILE, 499, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	match_assert(THIS_FILE, 500, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit) || (x==0 && y==0 && z==0));
	match_assert(THIS_FILE, 501, !TEST_BIT(bitmap->flags, _bitmap_swizzled_bit) || (x==0 && y==0 && z==0));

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
	short min_wh;
	long bits_per_pixel;
	short mipmap_index_counter;
	long address = 0;

	match_assert(THIS_FILE, 534, bitmap);
	match_assert(THIS_FILE, 535, bitmap->base_address);
	match_assert(THIS_FILE, 536, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 537, x>=0 && x<bitmap->width);
	match_assert(THIS_FILE, 538, y>=0 && y<bitmap->height);
	match_assert(THIS_FILE, 539, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	match_assert(THIS_FILE, 540, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit) || (x==0 && y==0));
	match_assert(THIS_FILE, 541, !TEST_BIT(bitmap->flags, _bitmap_swizzled_bit) || (x==0 && y==0));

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

	match_assert(THIS_FILE, 563, bitmap);
	match_assert(THIS_FILE, 564, bitmap->base_address);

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
		match_unreachable(THIS_FILE, 578);
	}

	return address;
}

unsigned long bitmap_format_to_a8r8g8b8(short format, void const *mipmap_address, long pixel_index)
{
	unsigned long result;
	word scratch16;
	byte scratch8;

	match_assert(THIS_FILE, 593, mipmap_address);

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
		match_vassert(THIS_FILE, 692, false, "### ERROR unsupported bitmap format");
	}

	return result;
}

/* The exponent is in the low bits, below the mantissa: this is not the usual layout. */
inline real half_to_real(unsigned short y)
{
	long const k_mantissa_mask = 0x7fe0;
	long const k_exponent_mask = 0x1f;
	long const k_exponent_offset = 15;

	long in_sign = (y & 0x8000) >> 15;
	long in_mantissa = (y & k_mantissa_mask) >> 5;
	long in_exponent = (y & k_exponent_mask) - k_exponent_offset;

	long out_sign = in_sign;
	long out_mantissa = in_mantissa << 13;
	long out_exponent = in_exponent + 127;

	long result = (out_sign << 31) | (out_exponent << 23) | out_mantissa;

	return *(real *)&result;
}

unsigned long bitmap_2d_get_pixel(bitmap_data const *bitmap, real_point2d const *point, real lod)
{
	unsigned long pixel;

	match_assert(THIS_FILE, 805, bitmap);
	match_assert(THIS_FILE, 806, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 807, !TEST_BIT(bitmap->flags, _bitmap_linear_bit));
	match_assert(THIS_FILE, 808, point);
	match_assert(THIS_FILE, 809, lod>=0.0f && lod<=1.0f);
	match_assert_valid_real_point2d(THIS_FILE, 810, point);

	if (bitmap->base_address)
	{
		short width;
		short height;
		short mipmap_index;
		void *mipmap_address;
		short x;
		short y;

		if (lod < 1.0f && bitmap->mipmap_count > 0)
		{
			mipmap_index = (short)real_to_long_round((1.0f - lod) * bitmap->mipmap_count);
			match_assert(THIS_FILE, 820, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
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
				match_vwarn(THIS_FILE, 738, block_address >= base_address,
					csnzprintf(temporary, sizeof(temporary), "bitmap_get_pixel_internal tried to access compressed block @ -%d bytes from address start (w=%d, h=%d, x=%d, y=%d)",
						(byte const *)base_address - block_address, mipmap_width, mipmap_height, original_x, original_y));
				match_vwarn(THIS_FILE, 745, block_address < (byte const *)base_address + pixels_size,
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
			match_vassert(THIS_FILE, 767, false, "### ERROR unsupported bitmap format");
		}
	}
	else
	{
		long pixel_index;

		if (TEST_BIT(flags, _bitmap_swizzled_bit))
		{
			long result[2];

			match_assert(THIS_FILE, 781, x>=0 && x<4096);
			match_assert(THIS_FILE, 782, y>=0 && y<4096);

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
		match_unreachable(THIS_FILE, 923);
	}
}

unsigned long bitmap_cube_map_get_pixel(bitmap_data const *bitmap, real_vector3d const *vector, real lod)
{
	long major_axis = projection_from_vector3d(vector);
	unsigned long sample_color;
	long major_axis_sign = vector->n[major_axis] < 0.0f;
	long face_index;
	short width;
	short height;
	short mipmap_index;
	real_vector2d sample;

	if (lod < 1.0f && bitmap->mipmap_count > 0)
	{
		mipmap_index = (short)real_to_long_round((1.0f - lod) * bitmap->mipmap_count);
		match_assert(THIS_FILE, 955, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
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
		match_unreachable(THIS_FILE, 981);
	}

	switch (face_index)
	{
	case _cube_map_positive_x:
		set_real_vector2d(&sample, 0.0f - vector->k / vector->i, -vector->j / vector->i);
		break;
	case _cube_map_negative_x:
		set_real_vector2d(&sample, vector->i / vector->j, vector->k / vector->j);
		break;
	case _cube_map_positive_y:
		set_real_vector2d(&sample, vector->k / (0.0f - vector->i), vector->j / vector->i);
		break;
	case _cube_map_negative_y:
		set_real_vector2d(&sample, vector->i / (0.0f - vector->j), (0.0f - vector->k) / (0.0f - vector->j));
		break;
	case _cube_map_positive_z:
		set_real_vector2d(&sample, vector->i / vector->k, -vector->j / vector->k);
		break;
	case _cube_map_negative_z:
		set_real_vector2d(&sample, (0.0f - vector->i) / (0.0f - vector->k), vector->j / (0.0f - vector->k));
		break;
	default:
		match_unreachable(THIS_FILE, 1012);
	}

	sample.i = width * PIN((sample.i + 1.0f) * 0.5f, 0.0f, 1.0f);
	sample.j = height * PIN((sample.j + 1.0f) * 0.5f, 0.0f, 1.0f);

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
	void const *src_address;
	long pixel_data_size;
	void *dst_address;

	match_assert(THIS_FILE, 1051, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 1052, source_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1053, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1054, source_slice_index>=0 && source_slice_index<source_bitmap->depth);
	match_assert(THIS_FILE, 1055, MAX(1, source_bitmap->width >>source_mipmap_index)==slice_bitmap->width);
	match_assert(THIS_FILE, 1056, MAX(1, source_bitmap->height>>source_mipmap_index)==slice_bitmap->height);
	match_assert(THIS_FILE, 1057, !TEST_BIT(source_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 1059, bitmap_verify(slice_bitmap, FALSE));
	match_assert(THIS_FILE, 1060, slice_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 1061, slice_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1062, slice_bitmap->format==source_bitmap->format);
	match_assert(THIS_FILE, 1063, !TEST_BIT(slice_bitmap->flags, _bitmap_swizzled_bit));

	pixel_data_size = bitmap_get_pixel_data_size(slice_bitmap);
	src_address = bitmap_3d_address(source_bitmap, 0, 0, source_slice_index, source_mipmap_index);
	dst_address = bitmap_mipmap_address(slice_bitmap, 0);
	csmemcpy(dst_address, src_address, pixel_data_size);
}

void bitmap_3d_slice_insert(bitmap_data const *slice_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, short destination_slice_index)
{
	void const *src_address;
	long pixel_data_size;
	void *dst_address;

	match_assert(THIS_FILE, 1086, bitmap_verify(slice_bitmap, FALSE));
	match_assert(THIS_FILE, 1087, slice_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 1088, slice_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1089, slice_bitmap->format==destination_bitmap->format);
	match_assert(THIS_FILE, 1090, !TEST_BIT(slice_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 1092, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 1093, destination_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1094, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1095, destination_slice_index>=0 && destination_slice_index<destination_bitmap->depth);
	match_assert(THIS_FILE, 1096, MAX(1, destination_bitmap->width >>destination_mipmap_index)==slice_bitmap->width);
	match_assert(THIS_FILE, 1097, MAX(1, destination_bitmap->height>>destination_mipmap_index)==slice_bitmap->height);
	match_assert(THIS_FILE, 1098, !TEST_BIT(destination_bitmap->flags, _bitmap_swizzled_bit));

	pixel_data_size = bitmap_get_pixel_data_size(slice_bitmap);
	dst_address = bitmap_3d_address(destination_bitmap, 0, 0, destination_slice_index, destination_mipmap_index);
	src_address = bitmap_mipmap_address(slice_bitmap, 0);
	csmemcpy(dst_address, src_address, pixel_data_size);
}

void bitmap_cube_map_face_extract(bitmap_data const *source_bitmap, short source_mipmap_index, short source_face_index, bitmap_data *face_bitmap)
{
	void const *src_address;
	long pixel_data_size;
	void *dst_address;

	match_assert(THIS_FILE, 1121, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 1122, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1123, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1124, source_face_index>=0 && source_face_index<k_faces_per_cube_count);
	match_assert(THIS_FILE, 1125, MAX(1, source_bitmap->width >>source_mipmap_index)==face_bitmap->width);
	match_assert(THIS_FILE, 1126, MAX(1, source_bitmap->height>>source_mipmap_index)==face_bitmap->height);
	match_assert(THIS_FILE, 1127, !TEST_BIT(source_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 1129, bitmap_verify(face_bitmap, FALSE));
	match_assert(THIS_FILE, 1130, face_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 1131, face_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1132, face_bitmap->format==source_bitmap->format);
	match_assert(THIS_FILE, 1133, !TEST_BIT(face_bitmap->flags, _bitmap_swizzled_bit));

	pixel_data_size = bitmap_get_pixel_data_size(face_bitmap);
	src_address = bitmap_cube_map_address(source_bitmap, 0, 0, source_face_index, source_mipmap_index);
	dst_address = bitmap_mipmap_address(face_bitmap, 0);
	csmemcpy(dst_address, src_address, pixel_data_size);
}

void bitmap_cube_map_face_insert(bitmap_data const *face_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, short destination_face_index)
{
	void const *src_address;
	long pixel_data_size;
	void *dst_address;

	match_assert(THIS_FILE, 1156, bitmap_verify(face_bitmap, FALSE));
	match_assert(THIS_FILE, 1157, face_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 1158, face_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1159, face_bitmap->format==destination_bitmap->format);
	match_assert(THIS_FILE, 1160, !TEST_BIT(face_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 1162, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 1163, destination_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1164, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1165, destination_face_index>=0 && destination_face_index<k_faces_per_cube_count);
	match_assert(THIS_FILE, 1166, MAX(1, destination_bitmap->width >>destination_mipmap_index)==face_bitmap->width);
	match_assert(THIS_FILE, 1167, MAX(1, destination_bitmap->height>>destination_mipmap_index)==face_bitmap->height);
	match_assert(THIS_FILE, 1168, !TEST_BIT(destination_bitmap->flags, _bitmap_swizzled_bit));

	pixel_data_size = bitmap_get_pixel_data_size(face_bitmap);
	dst_address = bitmap_cube_map_address(destination_bitmap, 0, 0, destination_face_index, destination_mipmap_index);
	src_address = bitmap_mipmap_address(face_bitmap, 0);
	csmemcpy(dst_address, src_address, pixel_data_size);
}

short bitmap_get_max_mipmap_count(bitmap_data const *bitmap)
{
	short mipmap_count = 0;

	match_assert(THIS_FILE, 1184, bitmap_verify(bitmap, FALSE));

	if (TEST_BIT(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit))
	{
		mipmap_count = floor_log2(MAX(bitmap->width, MAX(bitmap->height, bitmap->depth)));
	}

	return mipmap_count;
}

long bitmap_get_pixel_count(bitmap_data const *bitmap)
{
	long pixel_count = 0;

#ifdef OPENH2_NATIVE
	/* port: check the descriptor before any mip shift or format lookup. */
	if (!bitmap || !bitmap_verify(bitmap, false) ||
		(bitmap->type == _bitmap_type_cube_map && bitmap->height != bitmap->width) ||
		bitmap_format_is_compressed(bitmap->format) != TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
		throw std::runtime_error("Invalid bitmap dimensions");
	long bits = bitmap_format_get_bits_per_pixel(bitmap->format);
	if (bits <= 0)
		throw std::runtime_error("Invalid bitmap format");
#else
	match_assert(THIS_FILE, 1200, bitmap_verify(bitmap, FALSE));
#endif

	for (short mipmap_index = 0; mipmap_index <= bitmap->mipmap_count; mipmap_index++)
	{
#ifdef OPENH2_NATIVE
		/* port: all levels share one signed bit offset in the address helpers. */
		long count = bitmap_mipmap_get_pixel_count(bitmap, mipmap_index);
		if (count > LONG_MAX / bits - pixel_count)
			throw std::runtime_error("Bitmap pixel data too large");
		pixel_count += count;
#else
		pixel_count += bitmap_mipmap_get_pixel_count(bitmap, mipmap_index);
#endif
	}

	return pixel_count;
}

long bitmap_get_pixel_data_size(bitmap_data const *bitmap)
{
	long texel_count;
	long pixel_data_size;
	short pixel_size;
	bool dxt_compressed = false;

	switch (bitmap->format)
	{
	case _bitmap_format_dxt1:
	case _bitmap_format_dxt3:
	case _bitmap_format_dxt5:
		dxt_compressed = true;
		break;
	}

	match_assert(THIS_FILE, 1227, bitmap_verify(bitmap, FALSE));

	texel_count = bitmap_get_pixel_count(bitmap);
	pixel_size = bitmap_format_get_bits_per_pixel(bitmap->format);

	match_assert(THIS_FILE, 1234, !dxt_compressed || (bitmap_mipmap_get_width(bitmap, bitmap->mipmap_count) >= 1));
	match_assert(THIS_FILE, 1235, !dxt_compressed || (bitmap_mipmap_get_height(bitmap, bitmap->mipmap_count) >= 1));

	pixel_data_size = texel_count * pixel_size / CHAR_BITS;

	return pixel_data_size;
}

short bitmap_mipmap_get_width(bitmap_data const *bitmap, short mipmap_index)
{
	short physical_width;

	match_assert(THIS_FILE, 1249, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1250, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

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

	match_assert(THIS_FILE, 1268, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1269, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	physical_height = MAX(bitmap->height >> mipmap_index, 1);

	if (TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
	{
		physical_height += BITMAP_BLOCK_PADDING(physical_height);
	}

	return physical_height;
}

short bitmap_mipmap_get_depth(bitmap_data const *bitmap, short mipmap_index)
{
	match_assert(THIS_FILE, 1285, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1286, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	return MAX(bitmap->depth >> mipmap_index, 1);
}

long bitmap_mipmap_get_pixel_count(bitmap_data const *bitmap, short mipmap_index)
{
	short width, height, depth;
	long mipmap_pixel_count = 0;

	match_assert(THIS_FILE, 1297, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1298, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	width = bitmap_mipmap_get_width(bitmap, mipmap_index);
	height = bitmap_mipmap_get_height(bitmap, mipmap_index);
	depth = bitmap_mipmap_get_depth(bitmap, mipmap_index);
#ifdef OPENH2_NATIVE
	/* port: include every face before multiplying in the TU count type. */
	long faces = bitmap->type == _bitmap_type_cube_map ? k_faces_per_cube_count : 1;
	if (depth <= 0 || width <= 0 || height <= 0 || width * height > LONG_MAX / faces / depth)
		throw std::runtime_error("Invalid bitmap mipmap size");
#endif
	mipmap_pixel_count = width * height * depth;

	if (bitmap->type == _bitmap_type_cube_map)
	{
		mipmap_pixel_count *= k_faces_per_cube_count;
	}

	return mipmap_pixel_count;
}

long bitmap_mipmap_get_pixel_data_size(bitmap_data const *bitmap, short mipmap_index)
{
	long pixel_count;
	short pixel_size;
	long pixel_data_size = 0;

	match_assert(THIS_FILE, 1321, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1322, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	pixel_count = bitmap_mipmap_get_pixel_count(bitmap, mipmap_index);
	pixel_size = bitmap_format_get_bits_per_pixel(bitmap->format);
	pixel_data_size = pixel_count * pixel_size / CHAR_BITS;

	return pixel_data_size;
}

long bitmap_mipmap_get_row_pitch(bitmap_data const *bitmap, short mipmap_index)
{
	short row_width;
	short pixel_size;
	long row_pitch = 0;

	match_assert(THIS_FILE, 1339, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1340, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	match_assert(THIS_FILE, 1341, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 1342, !TEST_BIT(bitmap->flags, _bitmap_swizzled_bit));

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
	short pixel_bits;
	short mipmap_row_pitch;

	if (bitmap_format_is_compressed(bitmap_format))
	{
		mipmap_width += BITMAP_BLOCK_PADDING(mipmap_width);
		mipmap_height += BITMAP_BLOCK_PADDING(mipmap_height);
	}

	pixel_bits = bitmap_format_get_bits_per_pixel(bitmap_format);
	mipmap_row_pitch = mipmap_width * pixel_bits / CHAR_BITS;

	if (row_byte_alignment > 0)
	{
		match_assert(THIS_FILE, 1384, !bitmap_format_is_compressed(bitmap_format));
		match_assert(THIS_FILE, 1385, (row_byte_alignment&(row_byte_alignment-1))==0);

		mipmap_row_pitch = (mipmap_row_pitch + row_byte_alignment - 1) & ~(row_byte_alignment - 1);
	}

	return mipmap_row_pitch * mipmap_height * mipmap_depth;
}

long bitmap_size_get_total_pixel_size(short width, short height, short depth, short bitmap_format, short row_byte_alignment, short mipmap_count)
{
	short mipmap_index;
	long pixel_size = 0;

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

	match_assert(THIS_FILE, 1425, bitmap);

	if (bitmap->signature != BITMAP_SIGNATURE
		|| !VALID_BITS(bitmap->flags, k_bitmap_flag_count)
		|| !(bitmap->type >= 0 && bitmap->type < k_bitmap_type_count)
		|| !(bitmap->format >= 0 && bitmap->format < k_bitmap_format_count)
		|| !bitmap_format_type_valid_width(bitmap->format, bitmap->type, bitmap->width)
		|| !bitmap_format_type_valid_height(bitmap->format, bitmap->type, bitmap->height)
		|| !bitmap_format_type_valid_depth(bitmap->format, bitmap->type, bitmap->depth)
		|| bitmap->mipmap_count < 0
		|| bitmap->mipmap_count > floor_log2(MAX(bitmap->width, MAX(bitmap->height, bitmap->depth))))
	{
		error(_error_silent, "### ERROR bitmap @%p (#%dx#%d) appears to be invalid", bitmap, bitmap->width, bitmap->height);
		success = false;
	}

	if (TEST_BIT(bitmap->flags, _bitmap_linear_bit)
		&& (bitmap->mipmap_count != 0 || bitmap_format_is_compressed(bitmap->format)))
	{
		error(_error_silent, "### ERROR linear bitmap @%p (#%dx#%d) appears to be invalid", bitmap, bitmap->width, bitmap->height);
		success = false;
	}

	if (success && import)
	{
		if (bitmap->format != _bitmap_format_a8r8g8b8
			|| !bitmap->base_address
			|| bitmap->mipmap_count != 0
			|| TEST_BIT(bitmap->flags, _bitmap_compressed_bit)
			|| TEST_BIT(bitmap->flags, _bitmap_palettized_bit)
			|| TEST_BIT(bitmap->flags, _bitmap_swizzled_bit))
		{
			error(_error_silent, "### ERROR bitmap @%p (#%dx#%d) appears to be invalid for import", bitmap, bitmap->width, bitmap->height);
			success = false;
		}
	}

	return success;
}

e_add_resource_result bitmap_write_to_cache(bitmap_data *bitmap, void *context, void *scratch_space, long scratch_space_size, e_add_resource_result (*write_function)(void *context, void const *data, long size, long *offset))
{
	/* The smallest goes first. */
	static e_texture_size const texture_size_write_order[k_texture_size_count] =
	{
		_texture_size_low,
		_texture_size_medium,
		_texture_size_standard
	};

	bool success = true;
	e_add_resource_result result = _add_resource_succeeded;

	match_assert(THIS_FILE, 1483, bitmap);
	match_assert(THIS_FILE, 1484, scratch_space);
	match_assert(THIS_FILE, 1485, scratch_space_size>0);
	match_assert(THIS_FILE, 1486, write_function);

	for (long index = 0; success && index < k_texture_size_count; index++)
	{
		e_texture_size texture_size = texture_size_write_order[index];
		long mipmap_index = (long)texture_size_get_mipmap_offset(texture_size);
		long pixels_offset = NONE;
		long postprocessed_size = 0;

		if (TEST_BIT(bitmap->flags, _bitmap_mipmap_debug_level_bit))
		{
			success = success && bitmap_write_test_miplevels_to_buffer(bitmap, mipmap_index, scratch_space_size, scratch_space, &postprocessed_size);
		}
		else
		{
			success = success && bitmap_write_pixels_to_buffer(bitmap, mipmap_index, scratch_space_size, scratch_space, &postprocessed_size);
		}

		if (postprocessed_size > 0)
		{
			result = write_function(context, scratch_space, postprocessed_size, &pixels_offset);
			success = success && result != _add_resource_failed;
		}

		if (success)
		{
			bitmap->pixels_offset[texture_size] = pixels_offset;
			bitmap->pixels_size[texture_size] = postprocessed_size;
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
	long postprocessed_size = 0;

	/* A bitmap without that many mipmaps does not have this size. */
	if (bitmap->mipmap_count > mipmap_index || mipmap_index == 0)
	{
		bool swizzled = false;
		bitmap_data local_bitmap = *bitmap;
		long preprocessed_size;

		if (mipmap_index > 0)
		{
			bitmap_downsample(&local_bitmap, mipmap_index);
		}

		preprocessed_size = bitmap_get_pixel_data_size(&local_bitmap);
		success = preprocessed_size <= buffer_size;

		if (!success)
		{
			error(_error_silent, "bitmap_write_pixels_to_buffer: bitmap to large");
		}
		else
		{
			csmemcpy(buffer, local_bitmap.base_address, preprocessed_size);
			local_bitmap.base_address = buffer;
			postprocessed_size = rasterizer_xbox_bitmap_get_pixel_data_size(&local_bitmap);
			match_assert(THIS_FILE, 1578, postprocessed_size<=buffer_size);

#ifdef OPENH2_NATIVE
			/* port: the cache writer publishes any positive output size. */
			success = postprocessed_size > 0 && postprocessed_size <= buffer_size &&
				rasterizer_xbox_bitmap_rebuild_hardware_format(&local_bitmap, _texture_size_standard, &swizzled);
			if (!success)
				postprocessed_size = 0;
#else
			rasterizer_xbox_bitmap_rebuild_hardware_format(&local_bitmap, _texture_size_standard, &swizzled);
#endif

			if (swizzled)
			{
				SET_BIT(bitmap->flags, _bitmap_swizzled_bit, true);
				SET_BIT(bitmap->flags, _bitmap_swizzled_in_cache_bit, true);
			}
		}
	}

	*pixels_size = postprocessed_size;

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

static void bitmap_downsample(bitmap_data *bitmap, long downsample_count)
{
	match_assert(THIS_FILE, 1626, downsample_count>0);

	bitmap->base_address = bitmap_mipmap_address(bitmap, (short)downsample_count);
	bitmap->width >>= downsample_count;
	bitmap->height >>= downsample_count;

	if (bitmap->type == _bitmap_type_3d)
	{
		bitmap->depth >>= downsample_count;
	}

	bitmap->mipmap_count -= downsample_count;
}

static bool bitmap_write_test_miplevels_to_buffer(bitmap_data *bitmap, long mipmap_index, long buffer_size, void *buffer, long *pixels_size)
{
	bool success = false;

	if (bitmap->type != _bitmap_type_2d)
	{
		error(_error_silent, "### ERROR attempt to write MIPmap test bitmap for non-2D bitmap");
	}
	else if (bitmap->mipmap_count < 1)
	{
		error(_error_silent, "### ERROR attempt to write MIPmap test bitmap for bitmap with no miplevels");
	}
	else
	{
		unsigned long transparent_color = 0;

		for (short level = 0; level <= bitmap->mipmap_count; level++)
		{
			unsigned long color = MIP_LEVEL_TEST_COLOR_ARGB(level, 24, 16, 8);

			if (TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
			{
				bitmap_data *level_bitmap = bitmap_2d_new(MAX(bitmap->width >> level, 1), MAX(bitmap->height >> level, 1), 0, _bitmap_format_a8r8g8b8, 0);

				bitmap_fill_level(level_bitmap, 0, color);
				bitmap_compress_to_mipmap(level_bitmap, bitmap, level, &transparent_color);
				bitmap_delete(level_bitmap);
			}
			else
			{
				word pixel16;
				unsigned long pixel32;

				switch (bitmap->format)
				{
				case _bitmap_format_r5g6b5:
					pixel16 = (k_mip_level_test_colors[level][_mip_level_test_color_red] << 11)
						| (k_mip_level_test_colors[level][_mip_level_test_color_green] << 5)
						| k_mip_level_test_colors[level][_mip_level_test_color_blue];
					bitmap_fill_pixel16_level(bitmap, level, pixel16);
					break;
				case _bitmap_format_a1r5g5b5:
					pixel16 = MIP_LEVEL_TEST_COLOR_ARGB(level, 15, 10, 5);
					bitmap_fill_pixel16_level(bitmap, level, pixel16);
					break;
				case _bitmap_format_a4r4g4b4:
					pixel16 = MIP_LEVEL_TEST_COLOR_ARGB(level, 12, 8, 4);
					bitmap_fill_pixel16_level(bitmap, level, pixel16);
					break;
				case _bitmap_format_x8r8g8b8:
				case _bitmap_format_a8r8g8b8:
					pixel32 = MIP_LEVEL_TEST_COLOR_ARGB(level, 24, 16, 8);
					bitmap_fill_level(bitmap, level, pixel32);
					break;
				/* an original bug: these two formats have 16 bits, but bitmap_fill_level writes 32 for every pixel, past the end of the level */
				case _bitmap_format_v8u8:
					pixel16 = MIP_LEVEL_TEST_COLOR_TWO_BYTES(level, _mip_level_test_color_red);
					bitmap_fill_level(bitmap, level, pixel16);
					break;
				case _bitmap_format_g8b8:
					pixel16 = MIP_LEVEL_TEST_COLOR_TWO_BYTES(level, _mip_level_test_color_green);
					bitmap_fill_level(bitmap, level, pixel16);
					break;
				}
			}
		}

		success = bitmap_write_pixels_to_buffer(bitmap, mipmap_index, buffer_size, buffer, pixels_size);
	}

	return success;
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
