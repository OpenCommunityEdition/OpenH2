#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer_swizzle.h"

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_swizzle.cpp"

/* the Xbox SDK defines these */
#ifndef _XBOX
#define D3DTEXTURE_ALIGNMENT 128
#define D3DTEXTURE_CUBEFACE_ALIGNMENT 128
#define D3DTEXTURE_PITCH_ALIGNMENT 64
#endif

/* ---------- prototypes */

short bitmap_format_get_bits_per_pixel(long format);
bool bitmap_format_is_compressed(long format);

bool rasterizer_xbox_bitmap_valid(bitmap_data const *bitmap);
bool rasterizer_xbox_bitmap_swizzle(bitmap_data const *bitmap);
void bitmap_swizzle_vector3d(short dim_x, short dim_y, short dim_z, short x, short y, short z, long *const result);

void compute_swizzle_masks(short width, short height, short depth);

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

short rasterizer_xbox_bitmap_get_max_mipmap_count(
	bitmap_data const *bitmap)
{
	match_assert(THIS_FILE, 520, bitmap_verify(bitmap, false));

	return rasterizer_xbox_bitmap_size_get_max_mipmap_count(bitmap->width, bitmap->height, bitmap->depth, bitmap->format, TEST_BIT(bitmap->flags, _bitmap_linear_bit), bitmap->mipmap_count);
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
		else if (bitmap_format_is_compressed((long)bitmap_format))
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
	size= bitmap_size_get_total_pixel_size(width, height, depth, bitmap_format, row_byte_alignment, mipmap_count);

	match_assert(THIS_FILE, 605, (D3DTEXTURE_ALIGNMENT&(D3DTEXTURE_ALIGNMENT-1))==0);
	match_assert(THIS_FILE, 606, D3DTEXTURE_ALIGNMENT==D3DTEXTURE_CUBEFACE_ALIGNMENT);

	if (type==_bitmap_type_cube_map)
	{
		size*= k_cube_map_faces_count;
	}

	return size;
}

/* ---------- private code */

void compute_swizzle_masks(
	short width,
	short height,
	short depth)
{
	unsigned long i= 1;
	unsigned long j= 1;
	unsigned long k;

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

void rasterizer_xbox_bitmap_swizzle2d_byte(
	void *dst,
	void const *src,
	short width,
	short height)
{
	unsigned long offset= 0;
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
			((byte *)dst)[sx | sy]= ((byte const *)src)[offset++];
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
	unsigned long offset= 0;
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
			((word *)dst)[sx | sy]= ((word const *)src)[offset++];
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
	unsigned long offset= 0;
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
			((unsigned long *)dst)[sx | sy]= ((unsigned long const *)src)[offset++];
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
	unsigned long offset= 0;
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
				((byte *)dst)[sx | sy | sz]= ((byte const *)src)[offset++];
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
	unsigned long offset= 0;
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
				((word *)dst)[sx | sy | sz]= ((word const *)src)[offset++];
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
	unsigned long offset= 0;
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
				((unsigned long *)dst)[sx | sy | sz]= ((unsigned long const *)src)[offset++];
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

	match_assert(THIS_FILE, 340, bitmap);

	if (!TEST_BIT(bitmap->flags, _bitmap_compressed_bit) && !TEST_BIT(bitmap->flags, _bitmap_linear_bit))
	{
		if (TEST_BIT(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit))
		{
			short bytes_per_pixel= bitmap_format_get_bits_per_pixel((long)bitmap->format)/CHAR_BITS;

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

long rasterizer_xbox_bitmap_get_pixel_data_size(
	bitmap_data const *bitmap)
{
	if (TEST_BIT(bitmap->flags, _bitmap_explicit_pixel_data_size_bit))
		return bitmap->explicit_pixel_data_size;

	return rasterizer_xbox_bitmap_size_get_pixel_data_size(bitmap->width, bitmap->height, bitmap->depth, bitmap->type, bitmap->format, TEST_BIT(bitmap->flags, _bitmap_linear_bit), bitmap->mipmap_count);
}
