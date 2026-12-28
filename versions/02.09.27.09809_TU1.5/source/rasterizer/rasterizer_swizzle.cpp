/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer_swizzle.h"

#include <stddef.h>
#ifdef OPENH2_NATIVE
/* port: reject unsupported swizzle dimensions before writing pixels. */
#include <limits.h>
#include <stdexcept>
#endif
#include <xtl.h>

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\rasterizer_swizzle.cpp"

/* ---------- types */

/* Rebuilding writes the hardware pixels through the caller's copied bitmap descriptor. */
typedef char t_swizzle_bitmap_layout[
	sizeof(bitmap_data) == 0x74 &&
	offsetof(bitmap_data, base_address) == 0x54 ? 1 : -1];

/* ---------- prototypes */

bool rasterizer_xbox_bitmap_valid(bitmap_data const *bitmap);
bool rasterizer_xbox_bitmap_swizzle(bitmap_data const *bitmap);
void bitmap_swizzle_vector3d(short dim_x, short dim_y, short dim_z, short x, short y, short z, long *const result);

static void compute_swizzle_masks(short width, short height, short depth);

/* ---------- globals */

static unsigned long ax;
static unsigned long ay;
static unsigned long az;

/* ---------- public code */

void bitmap_swizzle_vector2d(
	short dim_x,
	short dim_y,
	short x,
	short y,
	long *const result)
{
	static word const swizzle_table[64]=
	{
		0x0000, 0x0001, 0x0004, 0x0005, 0x0010, 0x0011, 0x0014, 0x0015,
		0x0040, 0x0041, 0x0044, 0x0045, 0x0050, 0x0051, 0x0054, 0x0055,
		0x0100, 0x0101, 0x0104, 0x0105, 0x0110, 0x0111, 0x0114, 0x0115,
		0x0140, 0x0141, 0x0144, 0x0145, 0x0150, 0x0151, 0x0154, 0x0155,
		0x0400, 0x0401, 0x0404, 0x0405, 0x0410, 0x0411, 0x0414, 0x0415,
		0x0440, 0x0441, 0x0444, 0x0445, 0x0450, 0x0451, 0x0454, 0x0455,
		0x0500, 0x0501, 0x0504, 0x0505, 0x0510, 0x0511, 0x0514, 0x0515,
		0x0540, 0x0541, 0x0544, 0x0545, 0x0550, 0x0551, 0x0554, 0x0555
	};
	short x_log= floor_log2(dim_x);
	short y_log= floor_log2(dim_y);
	short min_log= MIN(x_log, y_log);
	short mask= (1<<min_log)-1;
	long result_x;
	long result_y;

	if (mask<=63)
	{
		result_x= swizzle_table[x&mask];
		result_y= swizzle_table[y&mask]<<1;
	}
	else
	{
		long upper_mask= mask>>6;

		match_assert(THIS_FILE, 90, upper_mask<=63);
		result_x= swizzle_table[x&63] | (swizzle_table[(x>>6)&upper_mask]<<12);
		result_y= (swizzle_table[y&63]<<1) | (swizzle_table[(y>>6)&upper_mask]<<13);
	}

	if (x_log>min_log)
	{
		result_x|= (x>>min_log)<<(min_log*2);
	}
	else if (y_log>min_log)
	{
		result_y|= (y>>min_log)<<(min_log*2);
	}

	result[0]= result_x;
	result[1]= result_y;
}

void bitmap_swizzle_vector3d(
	short dim_x,
	short dim_y,
	short dim_z,
	short x,
	short y,
	short z,
	long *const result)
{
	long result_x= 0;
	long result_y= 0;
	long result_z= 0;
	short previous_bit;
	short current_bit= 0;
	short i= 1;

	do
	{
		previous_bit= current_bit;
		if (i<dim_x)
		{
			result_x|= (x&1)<<current_bit;
			x>>= 1;
			current_bit++;
		}

		if (i<dim_y)
		{
			result_y|= (y&1)<<current_bit;
			y>>= 1;
			current_bit++;
		}

		if (i<dim_z)
		{
			result_z|= (z&1)<<current_bit;
			z>>= 1;
			current_bit++;
		}
		i<<= 1;
	}
	while (previous_bit!=current_bit);

	result[0]= result_x;
	result[1]= result_y;
	result[2]= result_z;
}

#ifdef OPENH2_NATIVE
/* port: the TU masks interleave whole coordinate bits, including in direct uploads. */
static bool swizzle_dimensions_valid(long width, long height, long depth)
{
	return width > 0 && height > 0 && depth > 0 &&
		!(width & (width - 1)) && !(height & (height - 1)) && !(depth & (depth - 1)) &&
		width <= LONG_MAX / (long)sizeof(unsigned long) / height / depth;
}
#endif

void rasterizer_xbox_bitmap_swizzle2d_byte(
	void *dst,
	void const *src,
	short width,
	short height)
{
	long offset= 0;
	unsigned long sx= 0;
	unsigned long sy= 0;
	short x;
	short y;

	match_assert(THIS_FILE, 151, dst);
	match_assert(THIS_FILE, 152, src);

	compute_swizzle_masks(width, height, 1);
	for (y= 0; y<height; y++)
	{
		for (x= 0; x<width; x++)
		{
			((byte *)dst)[sx | sy]= ((byte const *)src)[offset];
			offset++;
			sx= (sx-ax)&ax;
		}
		sy= (sy-ay)&ay;
	}
}

void rasterizer_xbox_bitmap_swizzle2d_word(
	void *dst,
	void const *src,
	short width,
	short height)
{
	long offset= 0;
	unsigned long sx= 0;
	unsigned long sy= 0;
	short x;
	short y;

	match_assert(THIS_FILE, 180, dst);
	match_assert(THIS_FILE, 181, src);

	compute_swizzle_masks(width, height, 1);
	for (y= 0; y<height; y++)
	{
		for (x= 0; x<width; x++)
		{
			((word *)dst)[sx | sy]= ((word const *)src)[offset];
			offset++;
			sx= (sx-ax)&ax;
		}
		sy= (sy-ay)&ay;
	}
}

void rasterizer_xbox_bitmap_swizzle2d_long(
	void *dst,
	void const *src,
	short width,
	short height)
{
	long offset= 0;
	unsigned long sx= 0;
	unsigned long sy= 0;
	short x;
	short y;

	match_assert(THIS_FILE, 209, dst);
	match_assert(THIS_FILE, 210, src);

	compute_swizzle_masks(width, height, 1);
	for (y= 0; y<height; y++)
	{
		for (x= 0; x<width; x++)
		{
			((unsigned long *)dst)[sx | sy]= ((unsigned long const *)src)[offset];
			offset++;
			sx= (sx-ax)&ax;
		}
		sy= (sy-ay)&ay;
	}
}

void rasterizer_xbox_bitmap_swizzle3d_byte(
	void *dst,
	void const *src,
	short width,
	short height,
	short depth)
{
	long offset= 0;
	unsigned long sx= 0;
	unsigned long sy= 0;
	unsigned long sz= 0;
	short x;
	short y;
	short z;

	match_assert(THIS_FILE, 239, dst);
	match_assert(THIS_FILE, 240, src);

	compute_swizzle_masks(width, height, depth);
	for (z= 0; z<depth; z++)
	{
		for (y= 0; y<height; y++)
		{
			for (x= 0; x<width; x++)
			{
				((byte *)dst)[sx | sy | sz]= ((byte const *)src)[offset];
				offset++;
				sx= (sx-ax)&ax;
			}
			sy= (sy-ay)&ay;
		}
		sz= (sz-az)&az;
	}
}

void rasterizer_xbox_bitmap_swizzle3d_word(
	void *dst,
	void const *src,
	short width,
	short height,
	short depth)
{
	long offset= 0;
	unsigned long sx= 0;
	unsigned long sy= 0;
	unsigned long sz= 0;
	short x;
	short y;
	short z;

	match_assert(THIS_FILE, 274, dst);
	match_assert(THIS_FILE, 275, src);

	compute_swizzle_masks(width, height, depth);
	for (z= 0; z<depth; z++)
	{
		for (y= 0; y<height; y++)
		{
			for (x= 0; x<width; x++)
			{
				((word *)dst)[sx | sy | sz]= ((word const *)src)[offset];
				offset++;
				sx= (sx-ax)&ax;
			}
			sy= (sy-ay)&ay;
		}
		sz= (sz-az)&az;
	}
}

void rasterizer_xbox_bitmap_swizzle3d_long(
	void *dst,
	void const *src,
	short width,
	short height,
	short depth)
{
	long offset= 0;
	unsigned long sx= 0;
	unsigned long sy= 0;
	unsigned long sz= 0;
	short x;
	short y;
	short z;

	match_assert(THIS_FILE, 309, dst);
	match_assert(THIS_FILE, 310, src);

	compute_swizzle_masks(width, height, depth);
	for (z= 0; z<depth; z++)
	{
		for (y= 0; y<height; y++)
		{
			for (x= 0; x<width; x++)
			{
				((unsigned long *)dst)[sx | sy | sz]= ((unsigned long const *)src)[offset];
				offset++;
				sx= (sx-ax)&ax;
			}
			sy= (sy-ay)&ay;
		}
		sz= (sz-az)&az;
	}
}

bool rasterizer_xbox_bitmap_valid(
	bitmap_data const *bitmap)
{
	bool valid= true;

#ifdef OPENH2_NATIVE
	/* port: validate size and actual dimensions independently of the stored flags. */
	if (!bitmap || !bitmap_verify(bitmap, false) || bitmap_get_pixel_data_size(bitmap) <= 0)
		return false;
	if (!TEST_BIT(bitmap->flags, _bitmap_compressed_bit) &&
		(bitmap->type != _bitmap_type_2d || !TEST_BIT(bitmap->flags, _bitmap_linear_bit)) &&
		!swizzle_dimensions_valid(bitmap->width, bitmap->height, bitmap->depth))
		return false;
#endif
	match_assert(THIS_FILE, 340, bitmap);

	if (!TEST_BIT(bitmap->flags, _bitmap_compressed_bit) && !TEST_BIT(bitmap->flags, _bitmap_linear_bit))
	{
		if (TEST_BIT(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit))
		{
			short bytes_per_pixel= bitmap_format_get_bits_per_pixel(bitmap->format)/CHAR_BITS;

			valid= bytes_per_pixel==1 || bytes_per_pixel==2 || bytes_per_pixel==4;
		}
		else
		{
			valid= false;
		}
	}

	if (TEST_BIT(bitmap->flags, _bitmap_compressed_bit) && (bitmap->width<4 || bitmap->height<4))
	{
		valid= false;
	}

	return valid;
}

bool rasterizer_xbox_bitmap_swizzle(
	bitmap_data const *bitmap)
{
	bool swizzled= false;
	short mipmap_index;

#ifdef OPENH2_NATIVE
	/* port: reject unsupported layouts before allocating the first temporary level. */
	if (!rasterizer_xbox_bitmap_valid(bitmap) || !bitmap->base_address)
		return false;
#endif
	match_assert(THIS_FILE, 379, bitmap);
	match_assert(THIS_FILE, 380, bitmap->base_address);

	if (!TEST_BIT(bitmap->flags, _bitmap_compressed_bit) && !TEST_BIT(bitmap->flags, _bitmap_linear_bit))
	{
		match_assert(THIS_FILE, 387, TEST_BIT(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit));

		for (mipmap_index= 0; mipmap_index<=bitmap->mipmap_count; mipmap_index++)
		{
			long size= bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index);
			void *source_pixels= bitmap_mipmap_address(bitmap, mipmap_index);
			void *temporary_buffer= match_malloc(THIS_FILE, 393, size);
			short width= bitmap_mipmap_get_width(bitmap, mipmap_index);
			short height= bitmap_mipmap_get_height(bitmap, mipmap_index);
			short depth= bitmap_mipmap_get_depth(bitmap, mipmap_index);

			if (temporary_buffer)
			{
				short bytes_per_pixel= bitmap_format_get_bits_per_pixel(bitmap->format)/CHAR_BITS;

				compute_swizzle_masks(width, height, depth);
				switch (bitmap->type)
				{
				case _bitmap_type_2d:
					switch (bytes_per_pixel)
					{
					case 1:
						rasterizer_xbox_bitmap_swizzle2d_byte(temporary_buffer, source_pixels, width, height);
						break;
					case 2:
						rasterizer_xbox_bitmap_swizzle2d_word(temporary_buffer, source_pixels, width, height);
						break;
					case 4:
						rasterizer_xbox_bitmap_swizzle2d_long(temporary_buffer, source_pixels, width, height);
						break;
					default:
						if (rasterizer_xbox_bitmap_valid(bitmap))
						{
							match_vassert(THIS_FILE, 423, false, g_temporary_string.print("### ERROR rasterizer_xbox_bitmap_valid and rasterizer_xbox_swizzle disagree on valid bitmap formats (bytes per pixel==%d)", bytes_per_pixel));
						}
						else
						{
							match_vassert(THIS_FILE, 427, false, g_temporary_string.print("### ERROR unsupported bitmap format (bytes per pixel==%d)", bytes_per_pixel));
						}
					}
					break;
				case _bitmap_type_3d:
					switch (bytes_per_pixel)
					{
					case 1:
						rasterizer_xbox_bitmap_swizzle3d_byte(temporary_buffer, source_pixels, width, height, depth);
						break;
					case 2:
						rasterizer_xbox_bitmap_swizzle3d_word(temporary_buffer, source_pixels, width, height, depth);
						break;
					case 4:
						rasterizer_xbox_bitmap_swizzle3d_long(temporary_buffer, source_pixels, width, height, depth);
						break;
					default:
						if (rasterizer_xbox_bitmap_valid(bitmap))
						{
							match_vassert(THIS_FILE, 450, false, g_temporary_string.print("### ERROR rasterizer_xbox_bitmap_valid and rasterizer_xbox_swizzle disagree on valid bitmap formats (bytes per pixel==%d)", bytes_per_pixel));
						}
						else
						{
							match_vassert(THIS_FILE, 454, false, g_temporary_string.print("### ERROR unsupported bitmap format (bytes per pixel==%d)", bytes_per_pixel));
						}
					}
					break;
				case _bitmap_type_cube_map:
				{
					char *face_source= (char *)source_pixels;
					char *face_buffer= (char *)temporary_buffer;
					short face_index;

					for (face_index= 0; face_index<k_cube_map_faces_count; face_index++)
					{
						switch (bytes_per_pixel)
						{
						case 1:
							rasterizer_xbox_bitmap_swizzle2d_byte(face_buffer, face_source, width, height);
							break;
						case 2:
							rasterizer_xbox_bitmap_swizzle2d_word(face_buffer, face_source, width, height);
							break;
						case 4:
							rasterizer_xbox_bitmap_swizzle2d_long(face_buffer, face_source, width, height);
							break;
						default:
							if (rasterizer_xbox_bitmap_valid(bitmap))
							{
								match_vassert(THIS_FILE, 483, false, g_temporary_string.print("### ERROR rasterizer_xbox_bitmap_valid and rasterizer_xbox_swizzle disagree on valid bitmap formats (bytes per pixel==%d)", bytes_per_pixel));
							}
							else
							{
								match_vassert(THIS_FILE, 487, false, g_temporary_string.print("### ERROR unsupported bitmap format (bytes per pixel==%d)", bytes_per_pixel));
							}
						}
						face_buffer+= size/k_cube_map_faces_count;
						face_source+= size/k_cube_map_faces_count;
					}
					break;
				}
				default:
					match_vassert(THIS_FILE, 499, false, "### ERROR unsupported bitmap type");
				}

				csmemcpy(source_pixels, temporary_buffer, size);
				match_free(THIS_FILE, 503, temporary_buffer);
			}
			else
			{
				error(_error_silent, "### ERROR failed to allocate temporary buffer for swizzling");
#ifdef OPENH2_NATIVE
				/* port: stop before publishing a partially converted image. */
				return false;
#endif
			}
		}
		swizzled= true;
	}

	return swizzled;
}

short rasterizer_xbox_bitmap_get_max_mipmap_count(
	bitmap_data const *bitmap)
{
	match_assert(THIS_FILE, 520, bitmap_verify(bitmap, false));

	return rasterizer_xbox_bitmap_size_get_max_mipmap_count(bitmap->width, bitmap->height, bitmap->depth, bitmap->format, TEST_BIT(bitmap->flags, _bitmap_linear_bit), bitmap->mipmap_count);
}

short rasterizer_xbox_bitmap_get_low_detail_max_mipmap_count(
	bitmap_data const *bitmap)
{
	match_assert(THIS_FILE, 534, bitmap_verify(bitmap, false));
	match_assert(THIS_FILE, 535, !bitmap->low_detail_format.initialized);

	return rasterizer_xbox_bitmap_size_get_max_mipmap_count(bitmap->low_detail_format.width, bitmap->low_detail_format.height, bitmap->low_detail_format.depth, bitmap->low_detail_format.format, TEST_BIT(bitmap->flags, _bitmap_linear_bit), 0);
}

short rasterizer_xbox_bitmap_size_get_max_mipmap_count(
	short width,
	short height,
	short depth,
	short bitmap_format,
	bool linear,
	short mipmap_count)
{
	short max_mipmap_count= 0;

	if (!(width&(width-1)) && !(height&(height-1)) && !(depth&(depth-1)))
	{
		if (linear)
		{
			max_mipmap_count= 0;
		}
		else if (bitmap_format_is_compressed(bitmap_format))
		{
			max_mipmap_count= floor_log2(MAX(width/4, MAX(height/4, depth)));
		}
		else
		{
			max_mipmap_count= floor_log2(MAX(width, MAX(height, depth)));
		}
	}

	return MIN(mipmap_count, max_mipmap_count);
}

long rasterizer_xbox_bitmap_size_get_pixel_data_size(
	short width,
	short height,
	short depth,
	short type,
	short bitmap_format,
	bool linear,
	short mipmap_count)
{
	short row_byte_alignment= 0;
	long size;

	mipmap_count= rasterizer_xbox_bitmap_size_get_max_mipmap_count(width, height, depth, bitmap_format, linear, mipmap_count);
	if (linear)
	{
		match_assert(THIS_FILE, 613, mipmap_count==0);
		match_assert(THIS_FILE, 614, !bitmap_format_is_compressed(bitmap_format));

		row_byte_alignment= D3DTEXTURE_PITCH_ALIGNMENT;
	}

	size= bitmap_size_get_total_pixel_size(width, height, depth, bitmap_format, row_byte_alignment, mipmap_count);

	match_assert(THIS_FILE, 629, (D3DTEXTURE_ALIGNMENT&(D3DTEXTURE_ALIGNMENT-1))==0);
	match_assert(THIS_FILE, 630, D3DTEXTURE_ALIGNMENT==D3DTEXTURE_CUBEFACE_ALIGNMENT);

	size+= (D3DTEXTURE_ALIGNMENT-size)&(D3DTEXTURE_ALIGNMENT-1);
	if (type==_bitmap_type_cube_map)
	{
		size*= k_cube_map_faces_count;
	}

	return size;
}

long rasterizer_xbox_bitmap_get_pixel_data_size(
	bitmap_data const *bitmap)
{
	return rasterizer_xbox_bitmap_size_get_pixel_data_size(bitmap->width, bitmap->height, bitmap->depth, bitmap->type, bitmap->format, TEST_BIT(bitmap->flags, _bitmap_linear_bit), bitmap->mipmap_count);
}

bool rasterizer_xbox_bitmap_rebuild_hardware_format(
	bitmap_data *hardware_bitmap,
	e_texture_size texture_size,
	bool *swizzled)
{
	static short const face_mapping_inverse_table[k_cube_map_faces_count]= { 0, 2, 1, 3, 4, 5 };
	bitmap_data const *bitmap= hardware_bitmap;
	bool success= true;
#ifdef OPENH2_NATIVE
	/* port: a failed layout check must also stop the outer rebuild. */
	if (!rasterizer_xbox_bitmap_valid(bitmap) || !bitmap->base_address)
	{
		*swizzled= false;
		return false;
	}
#endif
	long size= rasterizer_xbox_bitmap_get_pixel_data_size(bitmap);
	long offset= 0;
	char *buffer= NULL;
	short face_count;
	short face_index;

	*swizzled= false;
	face_count= bitmap->type==_bitmap_type_cube_map ? k_cube_map_faces_count : 1;

	match_assert(THIS_FILE, 672, bitmap);
	match_assert(THIS_FILE, 673, bitmap->base_address);

	buffer= (char *)match_malloc(THIS_FILE, 676, size);
	if (buffer)
	{
		csmemset(buffer, 0, size);
		*swizzled= rasterizer_xbox_bitmap_swizzle(hardware_bitmap);
#ifdef OPENH2_NATIVE
		/* port: linear and compressed data need no swizzle. */
		if (!*swizzled && !TEST_BIT(bitmap->flags, _bitmap_linear_bit) && !TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
		{
			match_free(THIS_FILE, 756, buffer);
			return false;
		}
#endif
		for (face_index= 0; face_index<face_count; face_index++)
		{
			short mipmap_count= rasterizer_xbox_bitmap_get_max_mipmap_count(bitmap);
			short mipmap_index;

			for (mipmap_index= 0; mipmap_index<=mipmap_count; mipmap_index++)
			{
				char *mipmap_address= (char *)bitmap_mipmap_address(bitmap, mipmap_index);
				long mipmap_size= bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index);
				short adjusted_face_index= face_mapping_inverse_table[face_index];

				if (bitmap->type==_bitmap_type_cube_map)
				{
					mipmap_size/= k_cube_map_faces_count;
				}

				if (TEST_BIT(bitmap->flags, _bitmap_linear_bit))
				{
					long row_pitch;
					long row_padding;
					short row;

					match_assert(THIS_FILE, 715, face_index==0 && adjusted_face_index==0);
					match_assert(THIS_FILE, 716, mipmap_index==0);
					match_assert(THIS_FILE, 717, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit));
					match_assert(THIS_FILE, 718, (D3DTEXTURE_PITCH_ALIGNMENT&(D3DTEXTURE_PITCH_ALIGNMENT-1))==0);

					row_pitch= bitmap_mipmap_get_row_pitch(bitmap, mipmap_index);
					row_padding= (D3DTEXTURE_PITCH_ALIGNMENT-row_pitch)&(D3DTEXTURE_PITCH_ALIGNMENT-1);
					for (row= 0; row<bitmap->height; row++)
					{
						csmemcpy(buffer+offset, mipmap_address, row_pitch);
						offset+= row_pitch;
						csmemset(buffer+offset, 0, row_padding);
						mipmap_address+= row_pitch;
						offset+= row_padding;
					}
				}
				else
				{
					csmemcpy(buffer+offset, mipmap_address+adjusted_face_index*mipmap_size, mipmap_size);
					offset+= mipmap_size;
				}
			}

			{
				long padding= (D3DTEXTURE_ALIGNMENT-offset)&(D3DTEXTURE_ALIGNMENT-1);

				match_assert(THIS_FILE, 744, (D3DTEXTURE_ALIGNMENT&(D3DTEXTURE_ALIGNMENT-1))==0);
				match_assert(THIS_FILE, 745, D3DTEXTURE_ALIGNMENT==D3DTEXTURE_CUBEFACE_ALIGNMENT);

				csmemset(buffer+offset, 0, padding);
				offset+= padding;
			}
		}

		match_assert(THIS_FILE, 752, offset==size);

		csmemcpy(bitmap->base_address, buffer, size);
		match_free(THIS_FILE, 756, buffer);
	}
	else
	{
		error(_error_silent, "### ERROR rasterizer_xbox_bitmap_rebuild_hardware_format failed (out of memory)");
		success= false;
	}

	return success;
}

/* ---------- private code */

static void compute_swizzle_masks(
	short width,
	short height,
	short depth)
{
	unsigned long i= 1;
	unsigned long j= 1;
	unsigned long k;

#ifdef OPENH2_NATIVE
	/* port: direct calls to the six pixel writers also use these masks. */
	if (!swizzle_dimensions_valid(width, height, depth))
		throw std::runtime_error("Invalid bitmap swizzle dimensions");
#endif
	ax= ay= az= 0;
	do
	{
		k= 0;
		if (i<(unsigned long)width)
		{
			ax|= j;
			j<<= 1;
			k= j;
		}

		if (i<(unsigned long)height)
		{
			ay|= j;
			j<<= 1;
			k= j;
		}

		if (i<(unsigned long)depth)
		{
			az|= j;
			j<<= 1;
			k= j;
		}
		i<<= 1;
	}
	while (k);
}
