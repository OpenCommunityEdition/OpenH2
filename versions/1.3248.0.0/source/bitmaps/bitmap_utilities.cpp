#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\bitmaps\\bitmap_utilities.cpp"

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
bitmap_data *bitmap_2d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);
bitmap_data *bitmap_3d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);
static bitmap_data *bitmap_cm_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);
void bitmap_2d_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
void bitmap_3d_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
static void bitmap_cm_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
void bitmap_2d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_3d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_cm_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
void bitmap_2d_alpha_bleed(bitmap_data *bitmap, short passes);
static void bitmap_3d_alpha_bleed(bitmap_data *bitmap, short passes);
static void bitmap_cm_alpha_bleed(bitmap_data *bitmap, short passes);
void bitmap_2d_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes);
__declspec(noinline) void bitmap_3d_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes);
static void bitmap_cm_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes);
void bitmap_2d_vector_map(bitmap_data *bitmap);
static void bitmap_3d_vector_map(bitmap_data *bitmap);
static void bitmap_cm_vector_map(bitmap_data *bitmap);
void bitmap_2d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
void bitmap_3d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
void bitmap_cm_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
static void bitmap_2d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);
void bitmap_3d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);
void bitmap_cm_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);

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

	match_assert(THIS_FILE, 168, source_bitmap);
	match_assert(THIS_FILE, 169, source_bitmap->base_address);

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
		match_vassert(THIS_FILE, 199, false, "### ERROR unsupported bitmap type");
		match_unreachable(THIS_FILE, 200);
	}

	if (cloned_bitmap && cloned_bitmap->base_address)
	{
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, 0);
		void *dest_pixels = bitmap_mipmap_address(cloned_bitmap, 0);
		long pixel_data_size = bitmap_get_pixel_data_size(source_bitmap);

		match_assert(THIS_FILE, 210, bitmap_get_pixel_data_size(cloned_bitmap)==pixel_data_size);

		memcpy(dest_pixels, source_pixels, pixel_data_size);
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

	match_assert(THIS_FILE, 235, source_bitmap);
	match_assert(THIS_FILE, 236, source_bitmap->base_address);
	match_assert(THIS_FILE, 237, starting_source_level <= source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 238, (starting_source_level+dest_level_count) <= source_bitmap->mipmap_count);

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
		match_vassert(THIS_FILE, 276, false, "### ERROR unsupported bitmap type");
		match_unreachable(THIS_FILE, 277);
	}

	if (cloned_bitmap && cloned_bitmap->base_address)
	{
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, (short)starting_source_level);
		void *dest_pixels = bitmap_mipmap_address(cloned_bitmap, 0);
		long pixel_data_size = bitmap_get_pixel_data_size(cloned_bitmap);

		memcpy(dest_pixels, source_pixels, pixel_data_size);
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

	match_assert(THIS_FILE, 308, source_bitmap);
	match_assert(THIS_FILE, 309, source_bitmap->base_address);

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
		match_vassert(THIS_FILE, 339, false, "### ERROR unsupported bitmap type");
		match_unreachable(THIS_FILE, 340);
	}

	if (cloned_bitmap && cloned_bitmap->base_address)
	{
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, mipmap_index);
		void *dest_pixels = bitmap_mipmap_address(cloned_bitmap, 0);
		long pixel_data_size = bitmap_mipmap_get_pixel_data_size(source_bitmap, mipmap_index);
		long cloned_pixel_data_size = bitmap_mipmap_get_pixel_data_size(cloned_bitmap, 0);

		match_assert(THIS_FILE, 351, cloned_pixel_data_size==pixel_data_size);

		memcpy(dest_pixels, source_pixels, pixel_data_size);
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

void bitmap_add(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap)
{
	long y;
	long x;

	match_assert(THIS_FILE, 590, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 591, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 592, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 593, destination_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 594, source_bitmap->width==destination_bitmap->width);
	match_assert(THIS_FILE, 595, source_bitmap->height==destination_bitmap->height);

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

	match_assert(THIS_FILE, 628, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 629, bitmap->type==_bitmap_type_2d);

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

	match_assert(THIS_FILE, 660, bitmap_verify(source_bitmap, TRUE));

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
			match_vassert(THIS_FILE, 678, false, "### ERROR unupported bitmap type");
			break;
		}
	}

	return result;
}

bitmap_data *bitmap_2d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);

bitmap_data *bitmap_3d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);

static bitmap_data *bitmap_cm_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components)
{
	bitmap_data *destination_bitmap = NULL;

	match_assert(THIS_FILE, 1037, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 1038, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1039, scale>1);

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

void bitmap_sharpen(bitmap_data *bitmap, real sharpen_amount)
{
	static short positive_table[PIXEL32_MAXIMUM_COMPONENT];
	static short negative_table[PIXEL32_MAXIMUM_COMPONENT];

	match_assert(THIS_FILE, 1501, bitmap_verify(bitmap, TRUE));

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
			match_vassert(THIS_FILE, 1531, false, "### ERROR unsupported bitmap type");
		}
	}
}

void bitmap_2d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);

static void bitmap_3d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 1630, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1631, bitmap->type==_bitmap_type_3d);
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
	match_assert(THIS_FILE, 1646, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1647, bitmap->type==_bitmap_type_cube_map);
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
	match_assert(THIS_FILE, 1660, bitmap_verify(bitmap, TRUE));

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
			match_vassert(THIS_FILE, 1674, false, "### ERROR unsupported bitmap type");
		}
	}
}

void bitmap_2d_alpha_bleed(bitmap_data *bitmap, short passes);

static void bitmap_3d_alpha_bleed(bitmap_data *bitmap, short passes)
{
	bitmap_data *slice_bitmap = NULL;

	match_assert(THIS_FILE, 1772, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1773, bitmap->type==_bitmap_type_3d);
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
	match_assert(THIS_FILE, 1820, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1821, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1912, passes>0);

#ifdef TAG_BUILD
	error(_error_silent, c_string_resource(2389).c_str());
#else
	error(_error_silent, "### WARNING tried to alpha-bleed a cube map (skipping)");
#endif
}

void bitmap_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	match_assert(THIS_FILE, 2435, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 2437, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 2438, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2439, MAX(1, destination_bitmap->width >>destination_mipmap_index)==source_bitmap->width);
	match_assert(THIS_FILE, 2440, MAX(1, destination_bitmap->height>>destination_mipmap_index)==source_bitmap->height);
	match_assert(THIS_FILE, 2441, MAX(1, destination_bitmap->depth >>destination_mipmap_index)==source_bitmap->depth);
	match_assert(THIS_FILE, 2442, TEST_BIT(destination_bitmap->flags, _bitmap_compressed_bit));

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
		match_vassert(THIS_FILE, 2458, false, "### ERROR unsupported bitmap type");
	}

	return;
}

void bitmap_2d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);

/* The name is ours. */

void bitmap_3d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);

void bitmap_cm_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);

void bitmap_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index)
{
	match_assert(THIS_FILE, 2719, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 2720, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2721, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 2722, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
	match_assert(THIS_FILE, 2723, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 2724, TEST_BIT(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 2726, bitmap_verify(destination_bitmap, TRUE));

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
		match_vassert(THIS_FILE, 2740, false, "### ERROR unsupported bitmap type");
	}

	return;
}

static void bitmap_2d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index)
{
	byte *source;
	short y;
	short h;

	match_assert(THIS_FILE, 2751, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 2752, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 2753, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2754, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 2755, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
#ifndef TAG_BUILD
	/* This local is optimized away, but it fixes the order of two register loads after the block. */
	long depth = source_bitmap->depth;
#endif
	match_assert(THIS_FILE, 2756, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 2757, TEST_BIT(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 2759, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 2760, destination_bitmap->type==_bitmap_type_2d);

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
				match_vassert(THIS_FILE, 2789, false, "### ERROR unsupported bitmap format");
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

void bitmap_3d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);

void bitmap_cm_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);

void bitmap_fade(bitmap_data *bitmap, unsigned long fade_color, real fade_amount, bool signed_components)
{
	match_assert(THIS_FILE, 1098, bitmap_verify(bitmap, TRUE));

	if (fade_amount > 0.0f)
	{
		long fade = (unsigned long)floorf(PIN(fade_amount, 0.0f, 1.0f)*256.0f + 0.5f);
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

void bitmap_3d_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients)
{
	match_assert(THIS_FILE, 1336, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1337, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1338, filter_coefficients);

	if (bitmap->width >= filter_size && bitmap->height >= filter_size && bitmap->depth >= filter_size)
	{
		long bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
		pixel32 *pixels = (pixel32 *)bitmap_mipmap_address(bitmap, 0);
		pixel32 *buffer = (pixel32 *)match_malloc(THIS_FILE, 1349, bitmap_data_size);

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

			memcpy(pixels, buffer, bitmap_data_size);
			match_free(THIS_FILE, 1468, buffer);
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

void bitmap_2d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 1544, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1545, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1546, positive_table);
	match_assert(THIS_FILE, 1547, negative_table);

	if (bitmap->width >= 3 && bitmap->height >= 3)
	{
		long bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
		pixel32 *buffer = (pixel32 *)match_malloc(THIS_FILE, 1556, bitmap_data_size);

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

			memcpy(bitmap_mipmap_address(bitmap, 0), buffer, bitmap_data_size);
			match_free(THIS_FILE, 1613, buffer);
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

void bitmap_2d_alpha_bleed(bitmap_data *bitmap, short passes)
{
	long bitmap_data_size;
	pixel32 *buffer;

	match_assert(THIS_FILE, 1687, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1688, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1689, passes>0);

	bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
	buffer = (pixel32 *)match_malloc(THIS_FILE, 1692, bitmap_data_size);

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

			memcpy(bitmap_mipmap_address(bitmap, 0), buffer, bitmap_data_size);
		}

		match_free(THIS_FILE, 1756, buffer);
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

void bitmap_smooth(bitmap_data *bitmap, real filter_size)
{
	/* an original bug: a filter has 2*size + 1 coefficients, so from a size of 5 on this is too short and is read past its end */
	static short filter_coefficients[MAXIMUM_FILTER_SIZE];
	short integer_filter_size = (short)floorf(filter_size);

	match_assert(THIS_FILE, 1181, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1182, filter_size<=(real)MAXIMUM_FILTER_SIZE);

	if (integer_filter_size > 0.0f)
	{
		short i;

		memset(filter_coefficients, 0, sizeof(filter_coefficients));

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
			match_vassert(THIS_FILE, 1219, false, "### ERROR unsupported bitmap type");
		}
	}
}

void bitmap_2d_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients)
{
	match_assert(THIS_FILE, 1231, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1232, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1233, filter_coefficients);

	if (bitmap->width >= filter_size && bitmap->height >= filter_size)
	{
		long bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
		pixel32 *pixels = (pixel32 *)bitmap_mipmap_address(bitmap, 0);
		pixel32 *buffer = (pixel32 *)match_malloc(THIS_FILE, 1244, bitmap_data_size);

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

			match_free(THIS_FILE, 1316, pixels);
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
	match_assert(THIS_FILE, 1488, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1489, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1490, filter_coefficients);

#ifdef TAG_BUILD
	error(_error_silent, c_string_resource(2386).c_str());
#else
	error(_error_silent, "### WARNING tried to smooth a cube map");
#endif
}

void bitmap_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes)
{
	match_assert(THIS_FILE, 1837, bitmap_verify(bitmap, TRUE));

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
			match_vassert(THIS_FILE, 1851, false, "### ERROR unsupported bitmap type");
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

void bitmap_2d_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes)
{
	long pixel_data_size;
	pixel32 *buffer;

	match_assert(THIS_FILE, 1872, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1873, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1874, bump_height>0.0f);

	pixel_data_size = bitmap_get_pixel_data_size(bitmap);
	buffer = (pixel32 *)match_malloc(THIS_FILE, 1877, pixel_data_size);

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
					match_unreachable(THIS_FILE, 2078);
				}

				{
					pixel32 output_alpha = PIXEL32_ALPHA(*(pixel32 *)bitmap_2d_address(bitmap, x, y, 0));
					pixel32 pixel_green = PIXEL32_GREEN(*(pixel32 *)bitmap_2d_address(bitmap, x, y, 0));
					pixel32 output_red;
					pixel32 output_green;
					pixel32 output_blue;
					long packed_color = 0;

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
						packed_color = (output_green << 8) | output_red | PIXEL32_ALPHA_MASK;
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

		memcpy(bitmap_mipmap_address(bitmap, 0), buffer, pixel_data_size);
		match_free(THIS_FILE, 2132, buffer);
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

void bitmap_3d_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes)
{
	bitmap_data *slice_bitmap = NULL;

	match_assert(THIS_FILE, 2152, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 2153, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 2154, bump_height>0.0f);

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
	match_assert(THIS_FILE, 2208, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 2209, bitmap->type==_bitmap_type_cube_map);

#ifdef TAG_BUILD
	error(_error_silent, c_string_resource(2391).c_str());
#else
	error(_error_silent, "### WARNING tried to use a cube map as a height map");
#endif
}

void bitmap_2d_vector_map(bitmap_data *bitmap)
{
	long pixel_data_size;
	pixel32 *buffer;

	match_assert(THIS_FILE, 2246, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 2247, bitmap->type==_bitmap_type_2d);

	pixel_data_size = bitmap_get_pixel_data_size(bitmap);
	buffer = (pixel32 *)match_malloc(THIS_FILE, 2250, pixel_data_size);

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

		memcpy(bitmap_mipmap_address(bitmap, 0), buffer, pixel_data_size);
		match_free(THIS_FILE, 2283, buffer);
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

void bitmap_2d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	match_assert(THIS_FILE, 2470, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 2471, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 2473, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 2474, destination_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 2475, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2476, MAX(1, destination_bitmap->width >>destination_mipmap_index)== source_bitmap->width);
	match_assert(THIS_FILE, 2477, MAX(1, destination_bitmap->height>>destination_mipmap_index)== source_bitmap->height);
	match_assert(THIS_FILE, 2478, MAX(1, destination_bitmap->depth >>destination_mipmap_index)== source_bitmap->depth);
	match_assert(THIS_FILE, 2479, TEST_BIT(destination_bitmap->flags, _bitmap_compressed_bit));
}
