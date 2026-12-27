#include "mcc/vista.h"

#include "cseries/cseries.h"
#undef memcpy
#undef memset
#include "rasterizer_dx11_context.h"
#include "cache/texture_cache.h"
#include "bitmaps/bitmaps.h"
#include "cseries/debug_memory.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_bitmaps.cpp"

long cache_file_round_up_read_size(long size);
void rasterizer_bitmap_2d_changed(bitmap_data *bitmap);
void rasterizer_bitmap_3d_changed(bitmap_data *bitmap);
void rasterizer_bitmap_cube_map_changed(bitmap_data *bitmap);
char const *bitmap_format_get_short_string(long format);
void **rasterizer_get_device_address(void);
bool rasterizer_allocate_texture(long width, long height, long mipmap_count, long usage, long format, bool linear, void **out_hardware_format);
bool rasterizer_allocate_volume_texture(long width, long height, long depth, long mipmap_count, long usage, long format, void **out_hardware_format);
bool rasterizer_allocate_cube_texture(long width, long mipmap_count, long usage, long format, void **out_hardware_format);
extern long rasterizer_current_bitmap_offset;

void rasterizer_bitmap_free_pixels(bitmap_data *bitmap)
{
	if (TEST_BIT(bitmap->flags, _bitmap_explicit_pixel_data_size_bit))
	{
		match_assert(THIS_FILE, 1492, false);
	}
	else
	{
		match_free(THIS_FILE, 1346, bitmap->base_address);
	}
	bitmap->base_address = NULL;
}

void rasterizer_bitmap_delete(bitmap_data *bitmap)
{
	if (bitmap && bitmap->hardware_format)
	{
		rasterizer_deallocate_texture(bitmap->hardware_format);
		bitmap->hardware_format = NULL;
	}
}

long rasterizer_bitmap_get_pixel_offset(bitmap_data const *bitmap, long mipmap_index, long x, long y)
{
	match_assert(THIS_FILE, 1498, false);
	return 0;
}

struct s_rasterizer_bitmap_hardware_format
{
	unsigned long format;
	unsigned long unknown4;
};

extern long rasterizer_use_alternate_formats;
extern s_rasterizer_bitmap_hardware_format rasterizer_bitmap_formats[k_bitmap_format_count];
extern s_rasterizer_bitmap_hardware_format rasterizer_alternate_bitmap_formats[k_bitmap_format_count];
extern s_rasterizer_bitmap_hardware_format rasterizer_native_bitmap_formats[k_bitmap_format_count];

enum { k_dxgi_format_r16g16_snorm = 37 };

unsigned long rasterizer_bitmap_format_to_hardware_format(short format, word flags, bool linear)
{
	match_assert(THIS_FILE, 281, format>=0 && format<k_bitmap_format_count);

	unsigned long result;
	if (rasterizer_use_alternate_formats && !linear)
		result = rasterizer_alternate_bitmap_formats[format].format;
	else
		result = rasterizer_bitmap_formats[format].format;

	if (TEST_BIT(flags, _bitmap_format_v16u16_bit) && (format == _bitmap_format_x8r8g8b8 || format == _bitmap_format_a8r8g8b8))
		result = k_dxgi_format_r16g16_snorm;
	return result;
}

unsigned long rasterizer_bitmap_format_to_native_hardware_format(short format, word flags)
{
	match_assert(THIS_FILE, 311, format>=0 && format<k_bitmap_format_count);

	unsigned long result = rasterizer_native_bitmap_formats[format].format;
	if (TEST_BIT(flags, _bitmap_format_v16u16_bit) && (format == _bitmap_format_x8r8g8b8 || format == _bitmap_format_a8r8g8b8))
		result = k_dxgi_format_r16g16_snorm;
	return result;
}

bool rasterizer_bitmap_allocate_pixels(bitmap_data *bitmap, long size)
{
	if (TEST_BIT(bitmap->flags, _bitmap_explicit_pixel_data_size_bit))
	{
		match_unreachable(THIS_FILE, 1487);
	}
	else
	{
		bitmap->base_address = match_malloc(THIS_FILE, 1332, cache_file_round_up_read_size(size));
	}
	return bitmap->base_address != NULL;
}

void rasterizer_bitmap_changed(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 469, bitmap);

	rasterizer_profile_lock_begin(_rasterizer_lock_texture);
	switch (bitmap->type)
	{
	case _bitmap_type_2d:
		rasterizer_bitmap_2d_changed(bitmap);
		break;
	case _bitmap_type_3d:
		rasterizer_bitmap_3d_changed(bitmap);
		break;
	case _bitmap_type_cube_map:
		rasterizer_bitmap_cube_map_changed(bitmap);
		break;
	default:
		match_vassert(THIS_FILE, 485, false, "### ERROR unsupported bitmap type");
		break;
	}
	rasterizer_profile_lock_end();
}

bool rasterizer_bitmap_new(bitmap_data *bitmap)
{
	bool success = true;
	match_assert(THIS_FILE, 203, bitmap);
	bitmap->hardware_format = NULL;
	bitmap->mipmap_count = rasterizer_xbox_bitmap_get_max_mipmap_count(bitmap);

	if (*rasterizer_get_device_address())
	{
		rasterizer_current_bitmap_offset = bitmap->cache_pixels_offset[0];
		void *hardware_format = bitmap->hardware_format;
		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			success = rasterizer_allocate_texture(bitmap->width, bitmap->height, bitmap->mipmap_count,
				_rasterizer_texture_usage_default, (long)bitmap->format, TEST_BIT(bitmap->flags, _bitmap_linear_bit), &hardware_format);
			break;
		case _bitmap_type_3d:
			success = rasterizer_allocate_volume_texture(bitmap->width, bitmap->height, bitmap->depth,
				bitmap->mipmap_count, _rasterizer_texture_usage_default, (long)bitmap->format, &hardware_format);
			break;
		case _bitmap_type_cube_map:
			success = rasterizer_allocate_cube_texture(bitmap->width, bitmap->mipmap_count,
				_rasterizer_texture_usage_default, (long)bitmap->format, &hardware_format);
			break;
		default:
			match_unreachable(THIS_FILE, 246);
			break;
		}

		rasterizer_current_bitmap_offset = NONE;
		bitmap->hardware_format = hardware_format;
		if (success)
		{
			match_assert(THIS_FILE, 254, bitmap->hardware_format != NULL);
		}
		else
		{
			match_assert(THIS_FILE, 258, bitmap->hardware_format == NULL);
			error(_error_silent, "### ERROR failed to create bitmap %s hardware format: %s",
				bitmap_type_get_string(bitmap->type), bitmap_format_get_short_string(bitmap->format));
		}
	}

	return success;
}

bool rasterizer_allocate_palette(void **hardware_palette);

bool rasterizer_palette_new(long palette_type, unsigned long const *palette_data, void **hardware_palette)
{
	bool success= true;

	success= rasterizer_allocate_palette(hardware_palette);
	if (success)
	{
		memcpy(*hardware_palette, palette_data, rasterizer_palette_type_get_data_size(palette_type));
	}

	return success;
}

bool rasterizer_default_bitmaps_initialize(void)
{
	rasterizer_get_d3d_device();
	return true;
}

void rasterizer_palette_delete(void *hardware_palette)
{
	if (hardware_palette)
		rasterizer_deallocate_palette(hardware_palette);
}

bool rasterizer_release_fake_bitmap(void *void_texture, bitmap_data *bitmap)
{
	ID3D11ShaderResourceView *source_texture = (ID3D11ShaderResourceView *)void_texture;
	ID3D11Resource *resource = NULL;
	if (source_texture)
		source_texture->GetResource(&resource);
	rasterizer_get_context()->Unmap(resource, 0);
	bitmap->base_address = NULL;
	return true;
}

void *rasterizer_texture_lock(bitmap_data *bitmap, e_rasterizer_texture_lock lock_type, long *pitch)
{
	void *pixels = NULL;
	ID3D11ShaderResourceView *texture = (ID3D11ShaderResourceView *)texture_cache_bitmap_high_resolution_load(bitmap);
	if (texture)
	{
		ID3D11Resource *resource = NULL;
		texture->GetResource(&resource);
		D3D11_MAPPED_SUBRESOURCE d3d_locked_rect;
		DWORD flags = 0;
		HRESULT result = rasterizer_get_context()->Map(resource, 0, D3D11_MAP_WRITE, flags, &d3d_locked_rect);
		if (result < 0)
			rasterizer_dx11_error(result, "global_d3d_device->Map(resource, 0, D3D11_MAP_WRITE, flags, &d3d_locked_rect)");
		else
		{
			*pitch = d3d_locked_rect.RowPitch;
			pixels = d3d_locked_rect.pData;
		}

		if (resource)
			resource->Release();
	}
	return pixels;
}

void rasterizer_texture_unlock(bitmap_data *bitmap)
{
	ID3D11ShaderResourceView *texture = (ID3D11ShaderResourceView *)texture_cache_bitmap_high_resolution_load(bitmap);
	if (texture)
	{
		ID3D11Resource *resource = NULL;
		texture->GetResource(&resource);
		rasterizer_get_context()->Unmap(resource, 0);
		if (resource)
			resource->Release();
	}
}
