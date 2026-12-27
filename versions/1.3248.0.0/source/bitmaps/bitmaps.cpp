#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\bitmaps\\bitmaps.cpp"

/* Pixels of the floating point formats are scaled by this before they are clamped. */
#define FLOATING_POINT_PIXEL_SCALE 100.0f

/* bitmap_2d_new returns NULL (and loses the structure) when the pixels need more than this. The name is ours. */
#define k_maximum_bitmap_2d_pixel_data_size (100 * 1024 * 1024)

/* ---------- macros */

/* What is missing to the next multiple of the size of a compressed block. */
#define BITMAP_BLOCK_PADDING(size) \
	((k_compressed_block_dimension - ((size) & (k_compressed_block_dimension - 1))) & (k_compressed_block_dimension - 1))

/* ---------- prototypes */

void rasterizer_bitmap_free_pixels(bitmap_data *bitmap);
long rasterizer_bitmap_get_pixel_offset(bitmap_data const *bitmap, long mipmap_index, long x, long y);

static bool bitmap_format_type_valid_width(short format, short type, short width);
static bool bitmap_format_type_valid_height(short format, short type, short height);
bool bitmap_format_type_valid_depth(short format, short type, short depth);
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

char const *bitmap_format_get_string(long format)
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

short bitmap_format_get_bits_per_pixel(long format)
{
	static short const bitmap_format_bits_per_pixel_table[k_bitmap_format_count + 1] =
	{
		8, // a8
		8, // y8
		8, // ay8
		16, // a8y8
		4, // format 4
		4, // format 5
		16, // r5g6b5
		0, // unused3
		16, // a1r5g5b5
		16, // a4r4g4b4
		32, // x8r8g8b8
		32, // a8r8g8b8
		1, // format 12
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
		match_assert(THIS_FILE, 229, format>=0 && format<k_bitmap_format_count);
		match_assert(THIS_FILE, 230, bitmap_format_bits_per_pixel_table[format]!=0);
		match_assert(THIS_FILE, 231, bitmap_format_bits_per_pixel_table[k_bitmap_format_count]==NONE);

		result = bitmap_format_bits_per_pixel_table[format];
	}

	return (short)result;
}

bool bitmap_format_is_compressed(long format)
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

void *bitmap_3d_address(bitmap_data const *bitmap, short x, short y, short z, short mipmap_index);

void *bitmap_cube_map_address(bitmap_data const *bitmap, short x, short y, short face_index, short mipmap_index)
{
	short width;
	long address = 0;
	long bits_per_pixel;
	short mipmap_index_counter;
	short min_wh;

	match_assert(THIS_FILE, 677, bitmap);
	match_assert(THIS_FILE, 678, bitmap->base_address);
	match_assert(THIS_FILE, 679, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 680, x>=0 && x<bitmap->width);
	match_assert(THIS_FILE, 681, y>=0 && y<bitmap->height);
	match_assert(THIS_FILE, 682, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	match_assert(THIS_FILE, 683, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit) || (x==0 && y==0));
	match_assert(THIS_FILE, 684, !TEST_BIT(bitmap->flags, _bitmap_swizzled_bit) || (x==0 && y==0));

	width = bitmap->width;
	min_wh = TEST_BIT(bitmap->flags, _bitmap_compressed_bit) ? k_compressed_block_dimension : 1;
	bits_per_pixel = bitmap_format_get_bits_per_pixel((long)bitmap->format);

	for (mipmap_index_counter = 0; mipmap_index_counter < mipmap_index; mipmap_index_counter++)
	{
		address += k_faces_per_cube_count * width * width;
		width = MAX(min_wh, width >> 1);
	}

	return (byte *)bitmap->base_address + (address + x + y * width + face_index * width * width) * bits_per_pixel / CHAR_BITS;
}

void *bitmap_mipmap_address(bitmap_data const *bitmap, short mipmap_index);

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
		match_unreachable(THIS_FILE, 1114);
	}
}

void bitmap_3d_slice_extract(bitmap_data const *source_bitmap, short source_mipmap_index, short source_slice_index, bitmap_data *slice_bitmap)
{
	long pixel_data_size;
	void const *src_address;
	void *dst_address;

	match_assert(THIS_FILE, 1242, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 1243, source_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1244, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1245, source_slice_index>=0 && source_slice_index<source_bitmap->depth);
	match_assert(THIS_FILE, 1246, MAX(1, source_bitmap->width >>source_mipmap_index)==slice_bitmap->width);
	match_assert(THIS_FILE, 1247, MAX(1, source_bitmap->height>>source_mipmap_index)==slice_bitmap->height);
	match_assert(THIS_FILE, 1248, !TEST_BIT(source_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 1250, bitmap_verify(slice_bitmap, FALSE));
	match_assert(THIS_FILE, 1251, slice_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 1252, slice_bitmap->type==_bitmap_type_2d);
	match_vassert(THIS_FILE, 1253, source_bitmap->format==slice_bitmap->format, "slice_bitmap->format==source_bitmap->format");
	match_assert(THIS_FILE, 1254, !TEST_BIT(slice_bitmap->flags, _bitmap_swizzled_bit));

	pixel_data_size = bitmap_get_pixel_data_size(slice_bitmap);
	src_address = bitmap_3d_address(source_bitmap, 0, 0, source_slice_index, source_mipmap_index);
	dst_address = bitmap_mipmap_address(slice_bitmap, 0);
	memcpy(dst_address, src_address, pixel_data_size);
}

void bitmap_3d_slice_insert(bitmap_data const *slice_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, short destination_slice_index)
{
	long pixel_data_size;
	void const *src_address;
	void *dst_address;

	match_assert(THIS_FILE, 1277, bitmap_verify(slice_bitmap, FALSE));
	match_assert(THIS_FILE, 1278, slice_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 1279, slice_bitmap->type==_bitmap_type_2d);
	match_vassert(THIS_FILE, 1280, destination_bitmap->format==slice_bitmap->format, "slice_bitmap->format==destination_bitmap->format");
	match_assert(THIS_FILE, 1281, !TEST_BIT(slice_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 1283, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 1284, destination_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1285, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1286, destination_slice_index>=0 && destination_slice_index<destination_bitmap->depth);
	match_assert(THIS_FILE, 1287, MAX(1, destination_bitmap->width >>destination_mipmap_index)==slice_bitmap->width);
	match_assert(THIS_FILE, 1288, MAX(1, destination_bitmap->height>>destination_mipmap_index)==slice_bitmap->height);
	match_assert(THIS_FILE, 1289, !TEST_BIT(destination_bitmap->flags, _bitmap_swizzled_bit));

	pixel_data_size = bitmap_get_pixel_data_size(slice_bitmap);
	dst_address = bitmap_3d_address(destination_bitmap, 0, 0, destination_slice_index, destination_mipmap_index);
	src_address = bitmap_mipmap_address(slice_bitmap, 0);
	memcpy(dst_address, src_address, pixel_data_size);
}

void bitmap_cube_map_face_extract(bitmap_data const *source_bitmap, short source_mipmap_index, short source_face_index, bitmap_data *face_bitmap)
{
	long pixel_data_size;
	void const *src_address;
	void *dst_address;

	match_assert(THIS_FILE, 1312, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 1313, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1314, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1315, source_face_index>=0 && source_face_index<k_faces_per_cube_count);
	match_assert(THIS_FILE, 1316, MAX(1, source_bitmap->width >>source_mipmap_index)==face_bitmap->width);
	match_assert(THIS_FILE, 1317, MAX(1, source_bitmap->height>>source_mipmap_index)==face_bitmap->height);
	match_assert(THIS_FILE, 1318, !TEST_BIT(source_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 1320, bitmap_verify(face_bitmap, FALSE));
	match_assert(THIS_FILE, 1321, face_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 1322, face_bitmap->type==_bitmap_type_2d);
	match_vassert(THIS_FILE, 1323, source_bitmap->format==face_bitmap->format, "face_bitmap->format==source_bitmap->format");
	match_assert(THIS_FILE, 1324, !TEST_BIT(face_bitmap->flags, _bitmap_swizzled_bit));

	pixel_data_size = bitmap_get_pixel_data_size(face_bitmap);
	src_address = bitmap_cube_map_address(source_bitmap, 0, 0, source_face_index, source_mipmap_index);
	dst_address = bitmap_mipmap_address(face_bitmap, 0);
	memcpy(dst_address, src_address, pixel_data_size);
}

void bitmap_cube_map_face_insert(bitmap_data const *face_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, short destination_face_index)
{
	long pixel_data_size;
	void const *src_address;
	void *dst_address;

	match_assert(THIS_FILE, 1347, bitmap_verify(face_bitmap, FALSE));
	match_assert(THIS_FILE, 1348, face_bitmap->mipmap_count==0);
	match_assert(THIS_FILE, 1349, face_bitmap->type==_bitmap_type_2d);
	match_vassert(THIS_FILE, 1350, destination_bitmap->format==face_bitmap->format, "face_bitmap->format==destination_bitmap->format");
	match_assert(THIS_FILE, 1351, !TEST_BIT(face_bitmap->flags, _bitmap_swizzled_bit));

	match_assert(THIS_FILE, 1353, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 1354, destination_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1355, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1356, destination_face_index>=0 && destination_face_index<k_faces_per_cube_count);
	match_assert(THIS_FILE, 1357, MAX(1, destination_bitmap->width >>destination_mipmap_index)==face_bitmap->width);
	match_assert(THIS_FILE, 1358, MAX(1, destination_bitmap->height>>destination_mipmap_index)==face_bitmap->height);
	match_assert(THIS_FILE, 1359, !TEST_BIT(destination_bitmap->flags, _bitmap_swizzled_bit));

	pixel_data_size = bitmap_get_pixel_data_size(face_bitmap);
	dst_address = bitmap_cube_map_address(destination_bitmap, 0, 0, destination_face_index, destination_mipmap_index);
	src_address = bitmap_mipmap_address(face_bitmap, 0);
	memcpy(dst_address, src_address, pixel_data_size);
}

short bitmap_get_max_mipmap_count(bitmap_data const *bitmap)
{
	short mipmap_count = 0;

	match_assert(THIS_FILE, 1375, bitmap_verify(bitmap, FALSE));

	if (TEST_BIT(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit))
	{
		mipmap_count = floor_log2(MAX(bitmap->width, MAX(bitmap->height, bitmap->depth)));
	}

	return mipmap_count;
}

long bitmap_get_pixel_count(bitmap_data const *bitmap)
{
	long pixel_count = 0;

	match_assert(THIS_FILE, 1391, bitmap_verify(bitmap, FALSE));

	for (short mipmap_index = 0; mipmap_index <= bitmap->mipmap_count; mipmap_index++)
	{
		pixel_count += bitmap_mipmap_get_pixel_count(bitmap, mipmap_index);
	}

	return pixel_count;
}

long bitmap_get_pixel_data_size(bitmap_data const *bitmap)
{
	if (TEST_BIT(bitmap->flags, _bitmap_explicit_pixel_data_size_bit))
		return bitmap->explicit_pixel_data_size;

	bool dxt_compressed = false;
	long pixel_data_size;
	unsigned long texel_count;
	unsigned long pixel_size;

	switch (bitmap->format)
	{
	case _bitmap_format_dxt1:
	case _bitmap_format_dxt3:
	case _bitmap_format_dxt5:
		dxt_compressed = true;
		break;
	}

	match_assert(THIS_FILE, 1422, bitmap_verify(bitmap, FALSE));

	texel_count = bitmap_get_pixel_count(bitmap);
	pixel_size = bitmap_format_get_bits_per_pixel((long)bitmap->format);

	match_assert(THIS_FILE, 1429, !dxt_compressed || (bitmap_mipmap_get_width(bitmap, bitmap->mipmap_count) >= 1));
	match_assert(THIS_FILE, 1430, !dxt_compressed || (bitmap_mipmap_get_height(bitmap, bitmap->mipmap_count) >= 1));

	pixel_data_size = texel_count * pixel_size / CHAR_BITS;

	return pixel_data_size;
}

short bitmap_mipmap_get_width(bitmap_data const *bitmap, short mipmap_index)
{
	short physical_width;

	match_assert(THIS_FILE, 1444, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1445, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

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

	match_assert(THIS_FILE, 1463, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1464, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	physical_height = MAX(bitmap->height >> mipmap_index, 1);

	if (TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
	{
		physical_height += BITMAP_BLOCK_PADDING(physical_height);
	}

	return physical_height;
}

short bitmap_mipmap_get_depth(bitmap_data const *bitmap, short mipmap_index)
{
	match_assert(THIS_FILE, 1480, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1481, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	return MAX(bitmap->depth >> mipmap_index, 1);
}

long bitmap_mipmap_get_pixel_count(bitmap_data const *bitmap, short mipmap_index)
{
	long mipmap_pixel_count = 0;
	short width;
	short height;
	short depth;

	match_assert(THIS_FILE, 1492, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1493, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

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

	match_assert(THIS_FILE, 1516, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1517, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	pixel_count = bitmap_mipmap_get_pixel_count(bitmap, mipmap_index);
	pixel_size = bitmap_format_get_bits_per_pixel((long)bitmap->format);
	pixel_data_size = pixel_count * pixel_size / CHAR_BITS;

	return pixel_data_size;
}

long bitmap_mipmap_get_row_pitch(bitmap_data const *bitmap, short mipmap_index)
{
	long row_pitch = 0;
	short row_width;
	short pixel_size;

	match_assert(THIS_FILE, 1534, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1535, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	row_width = bitmap_mipmap_get_width(bitmap, mipmap_index);
	pixel_size = bitmap_format_get_bits_per_pixel((long)bitmap->format);
	row_pitch = row_width * pixel_size / CHAR_BITS;

	return row_pitch;
}

bool bitmap_verify(bitmap_data const *bitmap, bool import)
{
	bool success = true;

	match_assert(THIS_FILE, 1620, bitmap);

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

		if (bitmap_format_is_compressed((long)bitmap->format))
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

static bool bitmap_format_type_valid_width(short format, short type, short width)
{
	return width > 0 && width <= k_maximum_bitmap_width;
}

static bool bitmap_format_type_valid_height(short format, short type, short height)
{
	return height > 0 && height <= k_maximum_bitmap_height;
}

bool bitmap_format_type_valid_depth(short format, short type, short depth)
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

bitmap_data *bitmap_cube_map_new(short width, short mipmap_count_excluding_highest, short format, word flags)
{
	match_assert(THIS_FILE, 424, bitmap_format_type_valid_width(format, _bitmap_type_cube_map, width));
	match_assert(THIS_FILE, 425, (width&(width-1))==0);

	bitmap_data *bitmap = (bitmap_data *)match_malloc(THIS_FILE, 427, sizeof(bitmap_data));

	if (bitmap)
	{
		memset(bitmap, 0, sizeof(bitmap_data));
		bitmap->signature = k_bitmap_signature;
		bitmap->width = width;
		bitmap->height = width;
		bitmap->depth = 1;
		bitmap->type = _bitmap_type_cube_map;
		bitmap->format = format;
		bitmap->mipmap_count = mipmap_count_excluding_highest;
		bitmap->cache_pixels_offset[0] = NONE;
		bitmap->hardware_format = NULL;

		bitmap->flags = flags | FLAG(_bitmap_free_on_delete_bit) | FLAG(_bitmap_has_power_of_two_dimensions_bit);

		if (format >= k_bitmap_first_compressed_format && format <= k_bitmap_last_compressed_format)
		{
			SET_BIT(bitmap->flags, _bitmap_compressed_bit, true);
		}

		if (format == _bitmap_format_p8_bump)
		{
			SET_BIT(bitmap->flags, _bitmap_palettized_bit, true);
		}

		bitmap->base_address = match_malloc(THIS_FILE, 458, bitmap_get_pixel_data_size(bitmap));

		if (bitmap->base_address)
		{
			match_assert(THIS_FILE, 462, bitmap_verify(bitmap, FALSE));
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

void bitmap_delete(bitmap_data *bitmap)
{
	if (bitmap)
	{
		rasterizer_bitmap_delete(bitmap);

		if (TEST_BIT(bitmap->flags, _bitmap_free_on_delete_bit))
		{
			if (bitmap->base_address)
			{
				rasterizer_bitmap_free_pixels(bitmap);
			}

			match_free(THIS_FILE, 575, bitmap);
		}
	}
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

	match_assert(THIS_FILE, 636, bitmap);
	match_assert(THIS_FILE, 637, bitmap->base_address);
	match_assert(THIS_FILE, 638, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 639, x>=0 && x<bitmap->width);
	match_assert(THIS_FILE, 640, y>=0 && y<bitmap->height);
	match_assert(THIS_FILE, 641, z>=0 && z<bitmap->depth);
	match_assert(THIS_FILE, 642, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	match_assert(THIS_FILE, 643, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit) || (x==0 && y==0 && z==0));
	match_assert(THIS_FILE, 644, !TEST_BIT(bitmap->flags, _bitmap_swizzled_bit) || (x==0 && y==0 && z==0));

	width = bitmap->width;
	height = bitmap->height;
	depth = bitmap->depth;
	min_wh = TEST_BIT(bitmap->flags, _bitmap_compressed_bit) ? k_compressed_block_dimension : 1;
	bits_per_pixel = bitmap_format_get_bits_per_pixel((long)bitmap->format);

	for (mipmap_index_counter = 0; mipmap_index_counter < mipmap_index; mipmap_index_counter++)
	{
		address += width * height * depth;
		width = MAX(min_wh, width >> 1);
		height = MAX(min_wh, height >> 1);
		depth = MAX(1, depth >> 1);
	}

	return (byte *)bitmap->base_address + (address + x + y * width + z * width * height) * bits_per_pixel / CHAR_BITS;
}

void *bitmap_mipmap_address(bitmap_data const *bitmap, short mipmap_index)
{
	void *address = NULL;

	match_assert(THIS_FILE, 706, bitmap);
	match_assert(THIS_FILE, 707, bitmap->base_address);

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
		match_unreachable(THIS_FILE, 721);
	}

	return address;
}

char const *bitmap_format_get_short_string(long format)
{
	static char const *bitmap_format_string_table[k_bitmap_format_count + 1] =
	{
		"a8",
		"y8",
		"ay8",
		"a8y8",
		"unused1",
		"unused2",
		"r5g6b5",
		"unused3",
		"a1r5g5b5",
		"a4r4g4b4",
		"x8r8g8b8",
		"a8r8g8b8",
		"unused4",
		"unused5",
		"dxt1",
		"dxt3",
		"dxt5",
		"p8_bump",
		"p8",
		"argbfp32",
		"rgbfp32",
		"rgbfp16",
		"v8u8",
		"g8b8",
		NULL
	};
	static char const *none_string = "<NONE>";
	char const *output_string = none_string;

	if (format != NONE)
	{
		match_assert(THIS_FILE, 184, format>=0 && format<k_bitmap_format_count);
		match_assert(THIS_FILE, 185, bitmap_format_string_table[k_bitmap_format_count]==NULL);

		output_string = bitmap_format_string_table[format];
	}

	return output_string;
}

void *bitmap_2d_address(bitmap_data const *bitmap, short x, short y, short mipmap_index)
{
	short width;
	short height;
	long address = 0;
	long bits_per_pixel;
	short mipmap_index_counter;
	short min_wh;

	match_assert(THIS_FILE, 594, bitmap);
	match_assert(THIS_FILE, 595, bitmap->base_address);
	match_assert(THIS_FILE, 596, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 597, x>=0 && x<bitmap->width);
	match_assert(THIS_FILE, 598, y>=0 && y<bitmap->height);
	match_assert(THIS_FILE, 599, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);
	match_assert(THIS_FILE, 600, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit) || (x==0 && y==0));
	match_assert(THIS_FILE, 601, !TEST_BIT(bitmap->flags, _bitmap_swizzled_bit) || (x==0 && y==0));

	if (TEST_BIT(bitmap->flags, _bitmap_explicit_pixel_data_size_bit))
		return (byte *)bitmap->base_address + rasterizer_bitmap_get_pixel_offset(bitmap, mipmap_index, x, y);

	width = bitmap->width;
	height = bitmap->height;
	min_wh = TEST_BIT(bitmap->flags, _bitmap_compressed_bit) ? k_compressed_block_dimension : 1;
	bits_per_pixel = bitmap_format_get_bits_per_pixel((long)bitmap->format);

	for (mipmap_index_counter = 0; mipmap_index_counter < mipmap_index; mipmap_index_counter++)
	{
		address += width * height;
		width = MAX(min_wh, width >> 1);
		height = MAX(min_wh, height >> 1);
	}

	return (byte *)bitmap->base_address + (address + x + y * width) * bits_per_pixel / CHAR_BITS;
}

long bitmap_size_get_mipmap_pixel_size(short width, short height, short depth, short bitmap_format, short row_byte_alignment, short mipmap_index)
{
	short mipmap_width = MAX(width >> mipmap_index, 1);
	short mipmap_height = MAX(height >> mipmap_index, 1);
	short mipmap_depth = MAX(depth >> mipmap_index, 1);
	short mipmap_row_pitch;
	short pixel_bits;

	if (bitmap_format_is_compressed((long)bitmap_format))
	{
		mipmap_width += BITMAP_BLOCK_PADDING(mipmap_width);
		mipmap_height += BITMAP_BLOCK_PADDING(mipmap_height);
	}

	pixel_bits = bitmap_format_get_bits_per_pixel((long)bitmap_format);
	mipmap_row_pitch = mipmap_width * pixel_bits / CHAR_BITS;

	if (row_byte_alignment > 0)
	{
		match_vassert(THIS_FILE, 1579, !bitmap_format_is_compressed((long)bitmap_format), "!bitmap_format_is_compressed((e_bitmap_format)bitmap_format)");
		match_assert(THIS_FILE, 1580, (row_byte_alignment&(row_byte_alignment-1))==0);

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
