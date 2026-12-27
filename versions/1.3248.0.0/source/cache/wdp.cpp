/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/wdp.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\wdp.cpp"

#define S_OK ((HRESULT)0L)
#define E_FAIL ((HRESULT)0x80004005L)
#define E_OUTOFMEMORY ((HRESULT)0x8007000EL)
#define SUCCEEDED(hr) (((HRESULT)(hr)) >= 0)
#define FAILED(hr) (((HRESULT)(hr)) < 0)

enum
{
	k_wdp_compression_block_size = 0x40000
};

enum e_texture_size
{
	_texture_size_standard = 0,
	_texture_size_medium,
	_texture_size_low,
	k_texture_size_count
};

/* ---------- types */

typedef long HRESULT;
typedef unsigned char byte;

struct bitmap_data
{
	unsigned char unknown_00[0x1C];
	long tag_index;
	unsigned char unknown_20[0x30];
	long pixels_size[k_texture_size_count];
	unsigned char unknown_5c[0x24];
	void *base_address;
	unsigned char unknown_88[0x20];
};

static_assert(sizeof(bitmap_data) == 0xA8, "bitmap_data");

/* ---------- prototypes */

extern "C" void *memcpy(void *dst, void const *src, unsigned __int64 size);
extern "C" long uncompress_block(void const *src, unsigned long src_len, void *dst, unsigned long dst_len);

void debug_free(void *pointer, char const *source_file, long source_line);
long bitmap_get_pixel_data_size(bitmap_data const *bitmap);
char const *cache_file_tag_get_name(long tag_index);
long rasterizer_xbox_bitmap_get_pixel_data_size(bitmap_data const *bitmap);
bool rasterizer_dx11_allocate_bitmap_pixels(bitmap_data *bitmap, long size);
void rasterizer_dx11_free_bitmap_pixels(bitmap_data *bitmap);

/* ---------- helpers */

#define match_free(file, line, pointer) debug_free(pointer, file, line)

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
	bitmap_get_pixel_data_size(bitmap);
	cache_file_tag_get_name(bitmap->tag_index);
	return E_FAIL;
}

long wdp_decompress_bitmap(bitmap_data *bitmap, bool allocate_pixels)
{
	HRESULT hr = S_OK;
	long compressed_size = bitmap->pixels_size[_texture_size_standard];
	long pixel_data_size = rasterizer_xbox_bitmap_get_pixel_data_size(bitmap);
	void *compressed_pixels = bitmap->base_address;

	bitmap->pixels_size[_texture_size_standard] = pixel_data_size;
	if (!rasterizer_dx11_allocate_bitmap_pixels(bitmap, pixel_data_size))
	{
		hr = E_OUTOFMEMORY;
	}
	else
	{
		long block_count = *(long *)compressed_pixels;
		long out_ofs = 0;
		long total_size = bitmap->pixels_size[_texture_size_standard];
		long in_ofs = (block_count + 1) * (long)sizeof(long);

		if (block_count > 0)
		{
			long *block_sizes = (long *)compressed_pixels + 1;

			for (long block_index = 0; block_index < block_count; block_index++, block_sizes++)
			{
				byte *out_ptr = (byte *)bitmap->base_address + out_ofs;
				byte *in_ptr = (byte *)compressed_pixels + in_ofs;

				if (*block_sizes > 0)
				{
					long out_size = (block_index == block_count - 1) ?
						(total_size - out_ofs) :
						k_wdp_compression_block_size;

					uncompress_block(in_ptr, *block_sizes, out_ptr, out_size);
					out_ofs += out_size;
					in_ofs += *block_sizes;
				}
				else
				{
					memcpy(out_ptr, in_ptr, -*block_sizes);
					out_ofs -= *block_sizes;
					in_ofs -= *block_sizes;
				}
			}
		}

		match_assert(THIS_FILE, 179, out_ofs == bitmap->pixels_size[_texture_size_standard]);
	}

	bitmap->pixels_size[_texture_size_medium] = compressed_size;

	if (SUCCEEDED(hr))
	{
		if (!allocate_pixels)
		{
			match_free(THIS_FILE, 187, compressed_pixels);
		}
	}
	else
	{
		rasterizer_dx11_free_bitmap_pixels(bitmap);
		bitmap->base_address = compressed_pixels;
		bitmap->pixels_size[_texture_size_standard] = compressed_size;
	}

	return hr;
}
