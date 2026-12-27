/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_palettes.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/s3tc/s3tc.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/track_memory.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\bitmaps\\bitmaps.cpp"

/* ---------- macros */

#define PROJECT_ONTO_CUBE_MAP_FACE(sample, u, v, depth) set_real_vector2d(sample, (real)(u) / (real)(depth), (real)(v) / (real)(depth))

/* What is missing to the next multiple of the size of a compressed block. */
#define BITMAP_BLOCK_PADDING(size) \
	((k_compressed_block_dimension - ((size) & (k_compressed_block_dimension - 1))) & (k_compressed_block_dimension - 1))

/* ---------- prototypes */

static bool bitmap_format_type_valid_width(short format, short type, short width);
static bool bitmap_format_type_valid_height(short format, short type, short height);
static bool bitmap_format_type_valid_depth(short format, short type, short depth);
static unsigned long bitmap_get_pixel_internal(void const *base_address, long pixels_size, byte *mipmap_address, short x, short y, short mipmap_width, short mipmap_height, short format, word flags);

/* ---------- globals */

static char const *bitmap_format_string_table[NUMBER_OF_BITMAP_FORMATS + 1] =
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
	NULL
};

static char const bitmap_format_bits_per_pixel_table[NUMBER_OF_BITMAP_FORMATS + 1] =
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
	NONE
};

/* ---------- code */

char const *bitmap_type_get_string(short type)
{
	static char const *bitmap_type_string_table[NUMBER_OF_BITMAP_TYPES + 1] =
	{
		"2d texture",
		"3d texture",
		"cube map",
		NULL
	};

	match_assert(THIS_FILE, 43, type>=0 && type<NUMBER_OF_BITMAP_TYPES);
	match_assert(THIS_FILE, 44, bitmap_type_string_table[NUMBER_OF_BITMAP_TYPES]==NULL);

	return bitmap_type_string_table[type];
}

char const *bitmap_format_get_string(short format)
{
	match_assert(THIS_FILE, 76, format>=0 && format<NUMBER_OF_BITMAP_FORMATS);
	match_assert(THIS_FILE, 77, bitmap_format_string_table[NUMBER_OF_BITMAP_FORMATS]==NULL);

	return bitmap_format_string_table[format];
}

short bitmap_format_get_bits_per_pixel(short format)
{
	match_assert(THIS_FILE, 109, format>=0 && format<NUMBER_OF_BITMAP_FORMATS);
	match_assert(THIS_FILE, 110, bitmap_format_bits_per_pixel_table[format]!=0);
	match_assert(THIS_FILE, 111, bitmap_format_bits_per_pixel_table[NUMBER_OF_BITMAP_FORMATS]==NONE);

	return bitmap_format_bits_per_pixel_table[format];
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

bitmap_data *bitmap_2d_new(short width, short height, short mipmap_count, short format)
{
	match_assert(THIS_FILE, 141, bitmap_format_type_valid_width (format, _bitmap_type_2d, width));
	match_assert(THIS_FILE, 142, bitmap_format_type_valid_height(format, _bitmap_type_2d, height));

	bitmap_data *bitmap = (bitmap_data *)match_malloc(THIS_FILE, 144, sizeof(bitmap_data));

	if (bitmap)
	{
		csmemset(bitmap, 0, sizeof(bitmap_data));
		bitmap->signature = BITMAP_SIGNATURE;
		bitmap->width = width;
		bitmap->height = height;
		bitmap->depth = 1;
		bitmap->type = _bitmap_type_2d;
		bitmap->format = format;
		bitmap->flags = FLAG(_bitmap_free_on_delete_bit);
		bitmap->mipmap_count = mipmap_count;

		if ((width & (width - 1)) == 0 && (height & (height - 1)) == 0)
		{
			SET_FLAG(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit, true);
		}

		if (format >= k_bitmap_first_compressed_format && format <= k_bitmap_last_compressed_format)
		{
			SET_FLAG(bitmap->flags, _bitmap_compressed_bit, true);
		}

		if (format == _bitmap_format_p8_bump)
		{
			SET_FLAG(bitmap->flags, _bitmap_palettized_bit, true);
		}

		bitmap->base_address = match_malloc(THIS_FILE, 173, bitmap_get_pixel_data_size(bitmap));

		if (bitmap->base_address)
		{
			match_assert(THIS_FILE, 177, bitmap_verify(bitmap, FALSE));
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

bitmap_data *bitmap_3d_new(short width, short height, short depth, short mipmap_count, short format)
{
	match_assert(THIS_FILE, 201, bitmap_format_type_valid_width (format, _bitmap_type_3d, width));
	match_assert(THIS_FILE, 202, bitmap_format_type_valid_height(format, _bitmap_type_3d, height));
	match_assert(THIS_FILE, 203, bitmap_format_type_valid_depth (format, _bitmap_type_3d, depth));

	bitmap_data *bitmap = (bitmap_data *)match_malloc(THIS_FILE, 205, sizeof(bitmap_data));

	if (bitmap)
	{
		csmemset(bitmap, 0, sizeof(bitmap_data));
		bitmap->signature = BITMAP_SIGNATURE;
		bitmap->width = width;
		bitmap->height = height;
		bitmap->depth = depth;
		bitmap->type = _bitmap_type_3d;
		bitmap->format = format;
		bitmap->flags = FLAG(_bitmap_free_on_delete_bit);
		bitmap->mipmap_count = mipmap_count;

		if ((width & (width - 1)) == 0 && (height & (height - 1)) == 0 && (depth & (depth - 1)) == 0)
		{
			SET_FLAG(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit, true);
		}

		if (format >= k_bitmap_first_compressed_format && format <= k_bitmap_last_compressed_format)
		{
			SET_FLAG(bitmap->flags, _bitmap_compressed_bit, true);
		}

		if (format == _bitmap_format_p8_bump)
		{
			SET_FLAG(bitmap->flags, _bitmap_palettized_bit, true);
		}

		bitmap->base_address = match_malloc(THIS_FILE, 234, bitmap_get_pixel_data_size(bitmap));

		if (bitmap->base_address)
		{
			match_assert(THIS_FILE, 238, bitmap_verify(bitmap, FALSE));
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

bitmap_data *bitmap_cube_map_new(short width, short mipmap_count, short format)
{
	match_assert(THIS_FILE, 260, bitmap_format_type_valid_width(format, _bitmap_type_cube_map, width));
	match_assert(THIS_FILE, 261, (width&(width-1))==0);

	bitmap_data *bitmap = (bitmap_data *)match_malloc(THIS_FILE, 263, sizeof(bitmap_data));

	if (bitmap)
	{
		csmemset(bitmap, 0, sizeof(bitmap_data));
		bitmap->signature = BITMAP_SIGNATURE;
		bitmap->width = width;
		bitmap->height = width;
		bitmap->depth = 1;
		bitmap->type = _bitmap_type_cube_map;
		bitmap->format = format;
		bitmap->flags = FLAG(_bitmap_free_on_delete_bit);
		bitmap->mipmap_count = mipmap_count;
		bitmap->hardware_format = NULL;

		SET_FLAG(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit, true);

		if (format >= k_bitmap_first_compressed_format && format <= k_bitmap_last_compressed_format)
		{
			SET_FLAG(bitmap->flags, _bitmap_compressed_bit, true);
		}

		if (format == _bitmap_format_p8_bump)
		{
			SET_FLAG(bitmap->flags, _bitmap_palettized_bit, true);
		}

		bitmap->base_address = match_malloc(THIS_FILE, 293, bitmap_get_pixel_data_size(bitmap));

		if (bitmap->base_address)
		{
			match_assert(THIS_FILE, 297, bitmap_verify(bitmap, FALSE));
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
	match_assert(THIS_FILE, 315, bitmap);

	if (!bitmap->hardware_format)
	{
		rasterizer_bitmap_new(bitmap);
	}

	rasterizer_bitmap_changed(bitmap);

	match_assert(THIS_FILE, 328, bitmap_verify(bitmap, FALSE));
}

void bitmap_changed(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 336, bitmap);

	rasterizer_bitmap_changed(bitmap);
}

void bitmap_delete(bitmap_data *bitmap)
{
	if (bitmap)
	{
		rasterizer_bitmap_delete(bitmap);

		if (TEST_FLAG(bitmap->flags, _bitmap_free_on_delete_bit))
		{
			if (bitmap->base_address)
			{
				match_free(THIS_FILE, 354, bitmap->base_address);
			}

			match_free(THIS_FILE, 357, bitmap);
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

	match_assert(THIS_FILE, 376, bitmap);
	match_assert(THIS_FILE, 377, bitmap->base_address);
	match_assert(THIS_FILE, 378, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 379, x>=0 && x<bitmap->width);
	match_assert(THIS_FILE, 380, y>=0 && y<bitmap->height);
	match_assert(THIS_FILE, 381, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	match_assert(THIS_FILE, 382, !TEST_FLAG(bitmap->flags, _bitmap_compressed_bit) || (x==0 && y==0));
	match_assert(THIS_FILE, 383, !TEST_FLAG(bitmap->flags, _bitmap_swizzled_bit) || (x==0 && y==0));

	width = bitmap->width;
	height = bitmap->height;
	min_wh = TEST_FLAG(bitmap->flags, _bitmap_compressed_bit) ? k_compressed_block_dimension : 1;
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

	match_assert(THIS_FILE, 414, bitmap);
	match_assert(THIS_FILE, 415, bitmap->base_address);
	match_assert(THIS_FILE, 416, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 417, x>=0 && x<bitmap->width);
	match_assert(THIS_FILE, 418, y>=0 && y<bitmap->height);
	match_assert(THIS_FILE, 419, z>=0 && z<bitmap->depth);
	match_assert(THIS_FILE, 420, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	match_assert(THIS_FILE, 421, !TEST_FLAG(bitmap->flags, _bitmap_compressed_bit) || (x==0 && y==0 && z==0));
	match_assert(THIS_FILE, 422, !TEST_FLAG(bitmap->flags, _bitmap_swizzled_bit) || (x==0 && y==0 && z==0));

	width = bitmap->width;
	height = bitmap->height;
	depth = bitmap->depth;
	min_wh = TEST_FLAG(bitmap->flags, _bitmap_compressed_bit) ? k_compressed_block_dimension : 1;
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

	match_assert(THIS_FILE, 455, bitmap);
	match_assert(THIS_FILE, 456, bitmap->base_address);
	match_assert(THIS_FILE, 457, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 458, x>=0 && x<bitmap->width);
	match_assert(THIS_FILE, 459, y>=0 && y<bitmap->height);
	match_assert(THIS_FILE, 460, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	match_assert(THIS_FILE, 461, !TEST_FLAG(bitmap->flags, _bitmap_compressed_bit) || (x==0 && y==0));
	match_assert(THIS_FILE, 462, !TEST_FLAG(bitmap->flags, _bitmap_swizzled_bit) || (x==0 && y==0));

	width = bitmap->width;
	min_wh = TEST_FLAG(bitmap->flags, _bitmap_compressed_bit) ? k_compressed_block_dimension : 1;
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

	match_assert(THIS_FILE, 484, bitmap);
	match_assert(THIS_FILE, 485, bitmap->base_address);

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
		match_vassert(THIS_FILE, 499, false, "### ERROR unsupported bitmap type");
	}

	return address;
}

unsigned long bitmap_format_to_a8r8g8b8(short format, void const *mipmap_address, long pixel_index)
{
	unsigned long result;
	word scratch16;
	byte scratch8;

	match_assert(THIS_FILE, 514, mipmap_address);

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
	default:
		match_vassert(THIS_FILE, 559, false, "### ERROR unsupported bitmap format");
	}

	return result;
}

unsigned long bitmap_2d_get_pixel(bitmap_data const *bitmap, real_point2d const *point, real lod)
{
	unsigned long pixel;

	match_assert(THIS_FILE, 653, bitmap);
	match_assert(THIS_FILE, 654, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 655, !TEST_FLAG(bitmap->flags, _bitmap_linear_bit));
	match_assert(THIS_FILE, 656, point);
	match_assert(THIS_FILE, 657, lod>=0.0f && lod<=1.0f);
	match_assert_valid_real_point2d(THIS_FILE, 658, point);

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
			match_assert(THIS_FILE, 668, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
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

	if (TEST_FLAG(flags, _bitmap_compressed_bit))
	{
		short block_size = (k_compressed_block_pixel_count * bitmap_format_get_bits_per_pixel(format)) / CHAR_BITS;
		short block_x = x / k_compressed_block_dimension;
		short block_y = y / k_compressed_block_dimension;
		short original_x = x;
		short original_y = y;
		byte *block_address = mipmap_address + (block_x + block_y * mipmap_width / k_compressed_block_dimension) * block_size;

		x &= k_compressed_block_dimension - 1;
		y &= k_compressed_block_dimension - 1;

		match_vassert(THIS_FILE, 598, block_address >= base_address,
			csprintf(temporary, "bitmap_get_pixel_internal tried to access compressed block @ -%d bytes from address start (w=%d, h=%d, x=%d, y=%d)",
				(byte const *)base_address - block_address, mipmap_width, mipmap_height, original_x, original_y));
		match_vassert(THIS_FILE, 605, block_address < (byte const *)base_address + pixels_size,
			csprintf(temporary, "bitmap_get_pixel_internal tried to access compressed block @ -%d bytes from address end (w=%d, h=%d, x=%d, y=%d)",
				block_address - (byte const *)base_address - pixels_size, mipmap_width, mipmap_height, original_x, original_y));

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
			match_vassert(THIS_FILE, 619, false, "### ERROR unsupported bitmap format");
		}
	}
	else
	{
		long pixel_index;

		if (TEST_FLAG(flags, _bitmap_swizzled_bit))
		{
			long result[2];

			match_assert(THIS_FILE, 629, x>=0 && x<4096);
			match_assert(THIS_FILE, 630, y>=0 && y<4096);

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

unsigned long bitmap_cube_map_get_pixel(bitmap_data const *bitmap, real_vector3d const *vector)
{
	long major_axis = projection_from_vector3d(vector);
	unsigned long sample_color;
	long major_axis_sign = vector->n[major_axis] < 0.0f;
	long face_index;
	real_vector2d sample;

	switch (major_axis)
	{
	case _x:
		face_index = major_axis_sign ? _cube_map_positive_y : _cube_map_positive_x;
		break;
	case _y:
		face_index = major_axis_sign ? _cube_map_negative_x : _cube_map_negative_y;
		break;
	case _z:
		face_index = major_axis_sign ? _cube_map_negative_z : _cube_map_positive_z;
		break;
	default:
		match_unreachable(THIS_FILE, 744);
	}

	switch (face_index)
	{
	case _cube_map_positive_x:
		PROJECT_ONTO_CUBE_MAP_FACE(&sample, -vector->k, vector->j, vector->i);
		break;
	case _cube_map_negative_x:
		PROJECT_ONTO_CUBE_MAP_FACE(&sample, vector->i, vector->k, -vector->j);
		break;
	case _cube_map_positive_y:
		PROJECT_ONTO_CUBE_MAP_FACE(&sample, vector->k, vector->j, -vector->i);
		break;
	case _cube_map_negative_y:
		PROJECT_ONTO_CUBE_MAP_FACE(&sample, vector->i, -vector->k, vector->j);
		break;
	case _cube_map_positive_z:
		PROJECT_ONTO_CUBE_MAP_FACE(&sample, vector->i, vector->j, vector->k);
		break;
	case _cube_map_negative_z:
		PROJECT_ONTO_CUBE_MAP_FACE(&sample, -vector->i, vector->j, -vector->k);
		break;
	default:
		match_unreachable(THIS_FILE, 775);
	}

	sample.i = bitmap->width * (sample.i * 0.5f + 0.5f);
	sample.j = bitmap->height * (sample.j * 0.5f + 0.5f);

	{
		long cubemap_face_size = bitmap_format_get_bits_per_pixel(bitmap->format) * bitmap->width * bitmap->height / CHAR_BITS;

		sample_color = bitmap_get_pixel_internal(bitmap->base_address, bitmap->pixels_size[_texture_size_standard],
			(byte *)bitmap->base_address + face_index * cubemap_face_size, (short)sample.i, (short)sample.j, bitmap->width, bitmap->height,
			bitmap->format, bitmap->flags);
	}

	return sample_color;
}

void bitmap_3d_slice_extract(bitmap_data const *source_bitmap, short source_mipmap_index, short source_slice_index, bitmap_data *slice_bitmap)
{
	void const *src_address;
	long pixel_data_size;
	void *dst_address;

	match_assert(THIS_FILE, 813, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 814, source_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 815, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 816, source_slice_index>=0 && source_slice_index<source_bitmap->depth);
	match_assert(THIS_FILE, 817, MAX(1, source_bitmap->width >>source_mipmap_index)==slice_bitmap->width);
	match_assert(THIS_FILE, 818, MAX(1, source_bitmap->height>>source_mipmap_index)==slice_bitmap->height);
	match_assert(THIS_FILE, 819, !TEST_FLAG(source_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 821, bitmap_verify(slice_bitmap, FALSE));
	match_assert(THIS_FILE, 822, slice_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 823, slice_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 824, slice_bitmap->format==source_bitmap->format);
	match_assert(THIS_FILE, 825, !TEST_FLAG(slice_bitmap->flags, _bitmap_swizzled_bit));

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

	match_assert(THIS_FILE, 848, bitmap_verify(slice_bitmap, FALSE));
	match_assert(THIS_FILE, 849, slice_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 850, slice_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 851, slice_bitmap->format==destination_bitmap->format);
	match_assert(THIS_FILE, 852, !TEST_FLAG(slice_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 854, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 855, destination_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 856, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 857, destination_slice_index>=0 && destination_slice_index<destination_bitmap->depth);
	match_assert(THIS_FILE, 858, MAX(1, destination_bitmap->width >>destination_mipmap_index)==slice_bitmap->width);
	match_assert(THIS_FILE, 859, MAX(1, destination_bitmap->height>>destination_mipmap_index)==slice_bitmap->height);
	match_assert(THIS_FILE, 860, !TEST_FLAG(destination_bitmap->flags, _bitmap_swizzled_bit));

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

	match_assert(THIS_FILE, 883, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 884, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 885, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 886, source_face_index>=0 && source_face_index<k_faces_per_cube_count);
	match_assert(THIS_FILE, 887, MAX(1, source_bitmap->width >>source_mipmap_index)==face_bitmap->width);
	match_assert(THIS_FILE, 888, MAX(1, source_bitmap->height>>source_mipmap_index)==face_bitmap->height);
	match_assert(THIS_FILE, 889, !TEST_FLAG(source_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 891, bitmap_verify(face_bitmap, FALSE));
	match_assert(THIS_FILE, 892, face_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 893, face_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 894, face_bitmap->format==source_bitmap->format);
	match_assert(THIS_FILE, 895, !TEST_FLAG(face_bitmap->flags, _bitmap_swizzled_bit));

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

	match_assert(THIS_FILE, 918, bitmap_verify(face_bitmap, FALSE));
	match_assert(THIS_FILE, 919, face_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 920, face_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 921, face_bitmap->format==destination_bitmap->format);
	match_assert(THIS_FILE, 922, !TEST_FLAG(face_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 924, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 925, destination_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 926, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 927, destination_face_index>=0 && destination_face_index<k_faces_per_cube_count);
	match_assert(THIS_FILE, 928, MAX(1, destination_bitmap->width >>destination_mipmap_index)==face_bitmap->width);
	match_assert(THIS_FILE, 929, MAX(1, destination_bitmap->height>>destination_mipmap_index)==face_bitmap->height);
	match_assert(THIS_FILE, 930, !TEST_FLAG(destination_bitmap->flags, _bitmap_swizzled_bit));

	pixel_data_size = bitmap_get_pixel_data_size(face_bitmap);
	dst_address = bitmap_cube_map_address(destination_bitmap, 0, 0, destination_face_index, destination_mipmap_index);
	src_address = bitmap_mipmap_address(face_bitmap, 0);
	csmemcpy(dst_address, src_address, pixel_data_size);
}

short bitmap_get_max_mipmap_count(bitmap_data const *bitmap)
{
	short mipmap_count = 0;

	match_assert(THIS_FILE, 946, bitmap_verify(bitmap, FALSE));

	if (TEST_FLAG(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit))
	{
		mipmap_count = floor_log2(MAX(bitmap->width, MAX(bitmap->height, bitmap->depth)));
	}

	return mipmap_count;
}

long bitmap_get_pixel_count(bitmap_data const *bitmap)
{
	long pixel_count = 0;

	match_assert(THIS_FILE, 962, bitmap_verify(bitmap, FALSE));

	for (short mipmap_index = 0; mipmap_index <= bitmap->mipmap_count; mipmap_index++)
	{
		pixel_count += bitmap_mipmap_get_pixel_count(bitmap, mipmap_index);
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

	match_assert(THIS_FILE, 989, bitmap_verify(bitmap, FALSE));

	texel_count = bitmap_get_pixel_count(bitmap);
	pixel_size = bitmap_format_get_bits_per_pixel(bitmap->format);

	match_assert(THIS_FILE, 995, !dxt_compressed || (bitmap_mipmap_get_width(bitmap, bitmap->mipmap_count) >= 4));
	match_assert(THIS_FILE, 996, !dxt_compressed || (bitmap_mipmap_get_height(bitmap, bitmap->mipmap_count) >= 4));

	pixel_data_size = texel_count * pixel_size / CHAR_BITS;

	return pixel_data_size;
}

short bitmap_mipmap_get_width(bitmap_data const *bitmap, short mipmap_index)
{
	short physical_width;

	match_assert(THIS_FILE, 1010, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1011, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	physical_width = MAX(bitmap->width >> mipmap_index, 1);

	if (TEST_FLAG(bitmap->flags, _bitmap_compressed_bit))
	{
		physical_width += BITMAP_BLOCK_PADDING(physical_width);
	}

	return physical_width;
}

short bitmap_mipmap_get_height(bitmap_data const *bitmap, short mipmap_index)
{
	short physical_height;

	match_assert(THIS_FILE, 1029, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1030, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	physical_height = MAX(bitmap->height >> mipmap_index, 1);

	if (TEST_FLAG(bitmap->flags, _bitmap_compressed_bit))
	{
		physical_height += BITMAP_BLOCK_PADDING(physical_height);
	}

	return physical_height;
}

short bitmap_mipmap_get_depth(bitmap_data const *bitmap, short mipmap_index)
{
	match_assert(THIS_FILE, 1046, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1047, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	return MAX(bitmap->depth >> mipmap_index, 1);
}

long bitmap_mipmap_get_pixel_count(bitmap_data const *bitmap, short mipmap_index)
{
	short width, height, depth;
	long mipmap_pixel_count = 0;

	match_assert(THIS_FILE, 1058, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1059, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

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
	long pixel_count;
	short pixel_size;
	long pixel_data_size = 0;

	match_assert(THIS_FILE, 1082, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1083, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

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

	match_assert(THIS_FILE, 1100, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1101, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	match_assert(THIS_FILE, 1102, !TEST_FLAG(bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 1103, !TEST_FLAG(bitmap->flags, _bitmap_swizzled_bit));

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
		match_assert(THIS_FILE, 1145, !bitmap_format_is_compressed(bitmap_format));
		match_assert(THIS_FILE, 1146, (row_byte_alignment&(row_byte_alignment-1))==0);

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

	match_assert(THIS_FILE, 1186, bitmap);

	if (bitmap->signature != BITMAP_SIGNATURE
		|| (bitmap->flags & ~MASK(k_bitmap_flag_count))
		|| !(bitmap->type >= 0 && bitmap->type < NUMBER_OF_BITMAP_TYPES)
		|| !(bitmap->format >= 0 && bitmap->format < NUMBER_OF_BITMAP_FORMATS)
		|| !bitmap_format_type_valid_width(bitmap->format, bitmap->type, bitmap->width)
		|| !bitmap_format_type_valid_height(bitmap->format, bitmap->type, bitmap->height)
		|| !bitmap_format_type_valid_depth(bitmap->format, bitmap->type, bitmap->depth)
		|| bitmap->mipmap_count < 0
		|| bitmap->mipmap_count > floor_log2(MAX(bitmap->width, MAX(bitmap->height, bitmap->depth))))
	{
		error(_error_silent, "### ERROR bitmap @%p (#%dx#%d) appears to be invalid", bitmap, bitmap->width, bitmap->height);
		success = false;
	}

	if (success && import)
	{
		if (bitmap->format != _bitmap_format_a8r8g8b8
			|| !bitmap->base_address
			|| bitmap->mipmap_count != 0
			|| TEST_FLAG(bitmap->flags, _bitmap_compressed_bit)
			|| TEST_FLAG(bitmap->flags, _bitmap_palettized_bit)
			|| TEST_FLAG(bitmap->flags, _bitmap_swizzled_bit))
		{
			error(_error_silent, "### ERROR bitmap @%p (#%dx#%d) appears to be invalid for import", bitmap, bitmap->width, bitmap->height);
			success = false;
		}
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
