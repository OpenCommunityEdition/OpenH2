/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#ifndef TAG_BUILD
#include "cache/cache_files_windows.h"
#endif
#include "cache/wdp.h"
#ifndef TAG_BUILD
#include "rasterizer/rasterizer_swizzle.h"
#endif
#include "zlib/zlib.h"

#include <stdio.h>
#include <windows.h>
#ifndef TAG_BUILD
/* a rest of the Windows Imaging Component, which the file was first written for */
#include <atlbase.h>
#include <atlcom.h>
#endif

/* ---------- constants */

#define THIS_FILE "..\\cache\\wdp.cpp"

/* ---------- code */

long wdp_initialize(void)
{
	return S_OK;
}

void wdp_dispose(void)
{
}

long wdp_set_encoder_options(char color_compression_quality, char alpha_compression_quality, char overlap, char color_subsampling)
{
	return S_OK;
}

long wdp_compress_bitmap(bitmap_data *bitmap, long buffer_size, void *buffer, long *compressed_size)
{
	HRESULT hr = S_OK;
	long pixel_data_size;
	real percentage;

	*compressed_size = 0;

	pixel_data_size = bitmap_get_pixel_data_size(bitmap);
	if (pixel_data_size > buffer_size)
	{
		hr = E_FAIL;
		goto finished;
	}

	/* the errors of zlib are negative, too */
	hr = compress2((Bytef *)buffer, (uLongf *)&buffer_size, (Bytef const *)bitmap->base_address, pixel_data_size, Z_BEST_COMPRESSION);
	*compressed_size = buffer_size;

	percentage = buffer_size * 100.0f / pixel_data_size;
	printf(" %.2f%% %s %i %i \n", percentage, tag_get_name(bitmap->tag_index), buffer_size, pixel_data_size);

finished:
	match_assert(THIS_FILE, 61, SUCCEEDED(hr));

	return hr;
}

/* c_map_repository::decompress_thumbnail is the only caller; the names of the parameters are ours. */
long wdp_decompress_bitmap(bitmap_data *bitmap, bool allocate_pixels)
{
#ifdef TAG_BUILD
	return E_FAIL;
#else
	/* with allocate_pixels the caller keeps the compressed ones */
	HRESULT hr = S_OK;
	long compressed_size = bitmap->pixels_size[0];
	long pixel_data_size = rasterizer_xbox_bitmap_get_pixel_data_size(bitmap);
	void *compressed_pixels = bitmap->base_address;
	unsigned long uncompressed_size;

	bitmap->pixels_size[0] = pixel_data_size;
	bitmap->base_address = new byte[cache_file_round_up_read_size(bitmap->pixels_size[0])];
	if (bitmap->base_address)
	{
		uncompressed_size = bitmap->pixels_size[0];
		uncompress((Bytef *)bitmap->base_address, &uncompressed_size, (Bytef const *)compressed_pixels, compressed_size);
	}

	bitmap->pixels_size[1] = compressed_size;

	if (!allocate_pixels)
	{
		delete[] (byte *)compressed_pixels;
	}

	return hr;
#endif
}
