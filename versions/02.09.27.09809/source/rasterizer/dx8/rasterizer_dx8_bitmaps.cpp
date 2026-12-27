/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_platform.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_errors.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\dx8\\rasterizer_dx8_bitmaps.cpp"

/* ---------- prototypes */

static void rasterizer_bitmap_2d_changed(bitmap_data *bitmap);
static void rasterizer_bitmap_3d_changed(bitmap_data *bitmap);
static void rasterizer_bitmap_cm_changed(bitmap_data *bitmap);
static void rasterizer_hardware_format_to_bitmap_format(D3DFORMAT hardware_format, long *bitmap_format, bool *bitmap_linear, bool palettized_bump);

/* ---------- public code */

bool rasterizer_bitmap_new(bitmap_data *bitmap)
{
	bool success= true;
	bool unsupported_bitmap= false;

	match_assert(THIS_FILE, 30, bitmap);

	bitmap->hardware_format= NULL;
	if (get_runtime_platform_type()==_runtime_platform_not_xbox)
	{
		SET_FLAG(bitmap->flags, _bitmap_swizzled_bit, false);
	}

	if (global_d3d_device)
	{
		if (rasterizer_bitmap_format_to_hardware_format(bitmap->format, 0, TEST_FLAG(bitmap->flags, _bitmap_linear_bit))==NONE)
		{
			unsupported_bitmap= true;
		}
		else
		{
			switch (bitmap->type)
			{
			case _bitmap_type_2d:
				success= rasterizer_allocate_texture(bitmap->width, bitmap->height, bitmap->mipmap_count, 0, bitmap->format, TEST_FLAG(bitmap->flags, _bitmap_linear_bit), &bitmap->hardware_format);
				break;
			case _bitmap_type_3d:
				unsupported_bitmap= true;
				break;
			case _bitmap_type_cube_map:
				success= rasterizer_allocate_cube_texture(bitmap->width, bitmap->mipmap_count, 0, bitmap->format, &bitmap->hardware_format);
				break;
			default:
				match_unreachable(THIS_FILE, 74);
			}
		}
	}

	if (global_d3d_device)
	{
		if (success)
		{
			match_assert(THIS_FILE, 83, unsupported_bitmap || bitmap->hardware_format!=NULL);
		}
		else
		{
			match_assert(THIS_FILE, 87, bitmap->hardware_format == NULL);
			error(_error_silent, "### ERROR failed to create bitmap hardware format");
		}
	}

	return success;
}

void rasterizer_bitmap_2d_changed_rect(bitmap_data *bitmap, rectangle2d const *rect, bool wait_until_idle)
{
	bool success= true;
	D3DLOCKED_RECT d3d_locked_rect;
	RECT dest_rect;

	match_assert(THIS_FILE, 102, bitmap);
	match_assert(THIS_FILE, 103, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 104, bitmap->mipmap_count==0);

	dest_rect.left= rect->x0;
	dest_rect.top= rect->y0;
	dest_rect.right= rect->x1;
	dest_rect.bottom= rect->y1;
	RASTERIZER_DX8_CALL(IDirect3DTexture8_LockRect((IDirect3DTexture8*)bitmap->hardware_format, 0, &d3d_locked_rect, &dest_rect, 0));
	if (success && d3d_locked_rect.pBits)
	{
		byte *source= (byte *)bitmap_2d_address(bitmap, rect->x0, rect->y0, 0);
		byte *destination= (byte *)d3d_locked_rect.pBits;
		long row_pitch= bitmap_mipmap_get_row_pitch(bitmap, 0);
		long copy_size= bitmap_format_get_bits_per_pixel(bitmap->format) * (rect->x1 - rect->x0) / CHAR_BITS;
		long row;
		long row_count= rect->y1 - rect->y0;

		for (row= 0; row<row_count; row++)
		{
			csmemcpy(destination, source, copy_size);
			destination+= d3d_locked_rect.Pitch;
			source+= row_pitch;
		}
		RASTERIZER_DX8_CALL(IDirect3DTexture8_UnlockRect((IDirect3DTexture8*)bitmap->hardware_format, 0));
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to change bitmap hardware format");
	}
}

void rasterizer_bitmap_changed(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 151, bitmap);

	switch (bitmap->type)
	{
	case _bitmap_type_2d:
		rasterizer_bitmap_2d_changed(bitmap);
		break;
	case _bitmap_type_3d:
		rasterizer_bitmap_3d_changed(bitmap);
		break;
	case _bitmap_type_cube_map:
		rasterizer_bitmap_cm_changed(bitmap);
		break;
	default:
		match_vassert(THIS_FILE, 165, false, "### ERROR unsupported bitmap type");
	}
}

static void rasterizer_bitmap_2d_changed(bitmap_data *bitmap)
{
	bool success= true;

	match_assert(THIS_FILE, 176, bitmap);

	if (global_d3d_device && bitmap->base_address && bitmap->hardware_format)
	{
		short mipmap_index;

		for (mipmap_index= 0; success && mipmap_index<=bitmap->mipmap_count; mipmap_index++)
		{
			D3DLOCKED_RECT d3d_locked_rect;

			RASTERIZER_DX8_CALL(IDirect3DTexture8_LockRect((IDirect3DTexture8*)bitmap->hardware_format, mipmap_index, &d3d_locked_rect, NULL, 0));

			if (success && d3d_locked_rect.pBits)
			{
				byte *source= (byte *)bitmap_mipmap_address(bitmap, mipmap_index);
				byte *destination= (byte *)d3d_locked_rect.pBits;

				if (TEST_FLAG(bitmap->flags, _bitmap_compressed_bit))
				{
					match_assert(THIS_FILE, 205, d3d_locked_rect.Pitch*CHAR_BITS==
						bitmap_format_get_bits_per_pixel(bitmap->format)*
						bitmap_mipmap_get_width(bitmap, mipmap_index)*4);

					csmemcpy(destination, source, bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index));
				}
				else
				{
					short height= bitmap_mipmap_get_height(bitmap, mipmap_index);
					long row_pitch= bitmap_mipmap_get_row_pitch(bitmap, mipmap_index);
					short row;

					for (row= 0; row<height; row++)
					{
						csmemcpy(destination, source, row_pitch);
						destination+= d3d_locked_rect.Pitch;
						source+= row_pitch;
					}
				}

				RASTERIZER_DX8_CALL(IDirect3DTexture8_UnlockRect((IDirect3DTexture8*)bitmap->hardware_format, mipmap_index));
			}
			else
			{
				error(_error_silent, "### ERROR failed to lock surface");
				success= false;
			}
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to change bitmap hardware format");
	}
}

static void rasterizer_bitmap_3d_changed(bitmap_data *bitmap)
{
}

static void rasterizer_bitmap_cm_changed(bitmap_data *bitmap)
{
	bool success= true;

	match_assert(THIS_FILE, 253, bitmap);

	if (global_d3d_device && bitmap->base_address && bitmap->hardware_format)
	{
		static short const face_mapping_table[k_cube_map_faces_count]=
		{
			D3DCUBEMAP_FACE_POSITIVE_X,
			D3DCUBEMAP_FACE_POSITIVE_Y,
			D3DCUBEMAP_FACE_NEGATIVE_X,
			D3DCUBEMAP_FACE_NEGATIVE_Y,
			D3DCUBEMAP_FACE_POSITIVE_Z,
			D3DCUBEMAP_FACE_NEGATIVE_Z
		};
		short mipmap_index;
		short mipmap_count= bitmap->mipmap_count;

		if (!(global_d3d_caps.TextureCaps & D3DPTEXTURECAPS_MIPCUBEMAP))
		{
			mipmap_count= 0;
		}

		for (mipmap_index= 0; success && mipmap_index<=mipmap_count; mipmap_index++)
		{
			short face_index;

			for (face_index= 0; success && face_index<k_cube_map_faces_count; face_index++)
			{
				D3DLOCKED_RECT d3d_locked_rect;

				RASTERIZER_DX8_CALL(IDirect3DCubeTexture8_LockRect((IDirect3DCubeTexture8*)bitmap->hardware_format, (D3DCUBEMAP_FACES)face_mapping_table[face_index], mipmap_index, &d3d_locked_rect, NULL, 0));

				if (success && d3d_locked_rect.pBits)
				{
					byte *source= (byte *)bitmap_cube_map_address(bitmap, 0, 0, face_index, mipmap_index);
					byte *destination= (byte *)d3d_locked_rect.pBits;

					if (TEST_FLAG(bitmap->flags, _bitmap_compressed_bit))
					{
						match_assert(THIS_FILE, 294, d3d_locked_rect.Pitch*CHAR_BITS==
							bitmap_format_get_bits_per_pixel(bitmap->format)*
							bitmap_mipmap_get_width(bitmap, mipmap_index)*4);

						csmemcpy(destination, source, bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index) / k_cube_map_faces_count);
					}
					else
					{
						short height= bitmap_mipmap_get_height(bitmap, mipmap_index);
						long row_pitch= bitmap_mipmap_get_row_pitch(bitmap, mipmap_index);
						short row;

						for (row= 0; row<height; row++)
						{
							csmemcpy(destination, source, row_pitch);
							destination+= d3d_locked_rect.Pitch;
							source+= row_pitch;
						}
					}

					RASTERIZER_DX8_CALL(IDirect3DCubeTexture8_UnlockRect((IDirect3DCubeTexture8*)bitmap->hardware_format, (D3DCUBEMAP_FACES)face_mapping_table[face_index], mipmap_index));
				}
				else
				{
					error(_error_silent, "### ERROR failed to lock surface");
					success= false;
				}
			}
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to change bitmap hardware format");
	}
}

bool rasterizer_default_bitmaps_initialize(void)
{
	bool success= true;

	match_assert(THIS_FILE, 338, global_d3d_device);

	success= success && rasterizer_allocate_texture(4, 4, 0, 0, _bitmap_format_a4r4g4b4, false, &rasterizer_globals.default_2d_bitmap_hardware_format);
	success= success && rasterizer_allocate_cube_texture(4, 0, 0, _bitmap_format_a4r4g4b4, &rasterizer_globals.default_cm_bitmap_hardware_format);

	if (success && rasterizer_globals.default_2d_bitmap_hardware_format && rasterizer_globals.default_cm_bitmap_hardware_format)
	{
		word pixel_colors[2]= { 0x0f00, 0xf0f0 };
		D3DLOCKED_RECT d3d_locked_rect;
		short pixel_index;
		short face_index;

		RASTERIZER_DX8_CALL(IDirect3DTexture8_LockRect((IDirect3DTexture8*)rasterizer_globals.default_2d_bitmap_hardware_format, 0, &d3d_locked_rect, NULL, 0));
		for (pixel_index= 0; pixel_index<16; pixel_index++)
		{
			((word *)d3d_locked_rect.pBits)[pixel_index]= pixel_colors[pixel_index & 1];
		}
		RASTERIZER_DX8_CALL(IDirect3DTexture8_UnlockRect((IDirect3DTexture8*)rasterizer_globals.default_2d_bitmap_hardware_format, 0));

		for (face_index= 0; face_index<k_cube_map_faces_count; face_index++)
		{
			RASTERIZER_DX8_CALL(IDirect3DCubeTexture8_LockRect((IDirect3DCubeTexture8*)rasterizer_globals.default_cm_bitmap_hardware_format, (D3DCUBEMAP_FACES)face_index, 0, &d3d_locked_rect, NULL, 0));
			for (pixel_index= 0; pixel_index<16; pixel_index++)
			{
				((word *)d3d_locked_rect.pBits)[pixel_index]= pixel_colors[pixel_index & 1];
			}
			RASTERIZER_DX8_CALL(IDirect3DCubeTexture8_UnlockRect((IDirect3DCubeTexture8*)rasterizer_globals.default_cm_bitmap_hardware_format, (D3DCUBEMAP_FACES)face_index, 0));
		}
	}
	else
	{
		success= false;
	}

	return success;
}

void rasterizer_default_bitmaps_dispose(void)
{
	if (rasterizer_globals.default_2d_bitmap_hardware_format)
	{
		rasterizer_deallocate_texture(rasterizer_globals.default_2d_bitmap_hardware_format);
		rasterizer_globals.default_2d_bitmap_hardware_format= NULL;
	}

	if (rasterizer_globals.default_cm_bitmap_hardware_format)
	{
		rasterizer_deallocate_texture(rasterizer_globals.default_cm_bitmap_hardware_format);
		rasterizer_globals.default_cm_bitmap_hardware_format= NULL;
	}
}

unsigned long rasterizer_bitmap_format_to_hardware_format(short format, word flags, bool linear)
{
	static unsigned long const table[k_bitmap_format_count]=
	{
		D3DFMT_A8,
		D3DFMT_L8,
		D3DFMT_L8,
		D3DFMT_A8L8,
		NONE,
		NONE,
		D3DFMT_R5G6B5,
		NONE,
		D3DFMT_A1R5G5B5,
		D3DFMT_A4R4G4B4,
		D3DFMT_X8R8G8B8,
		D3DFMT_A8R8G8B8,
		NONE,
		NONE,
		D3DFMT_DXT1,
		D3DFMT_DXT2,
		D3DFMT_DXT4,
		D3DFMT_P8,
		D3DFMT_P8,
		NONE,
		NONE,
		NONE,
		D3DFMT_V8U8,
		NONE
	};
	bool linear_textures_supported= false;
	bool format_supported= false;
	unsigned long hardware_format;

	if (global_d3d_device)
	{
		D3DCAPS8 caps;

		IDirect3DDevice8_GetDeviceCaps(global_d3d_device, &caps);
		linear_textures_supported= (caps.TextureCaps & D3DPTEXTURECAPS_NONPOW2CONDITIONAL) != 0;
		if (global_d3d_object && table[format]!=NONE)
		{
			D3DDISPLAYMODE d3d_display_mode;

			IDirect3D8_GetAdapterDisplayMode(global_d3d_object, caps.AdapterOrdinal, &d3d_display_mode);
			format_supported= SUCCEEDED(IDirect3D8_CheckDeviceFormat(global_d3d_object, caps.AdapterOrdinal, caps.DeviceType, d3d_display_mode.Format, 0, D3DRTYPE_TEXTURE, (D3DFORMAT)table[format]));
		}
	}

	match_assert(THIS_FILE, 470, format>=0 && format<k_bitmap_format_count);

	if (format_supported && (!linear || linear_textures_supported))
	{
		hardware_format= table[format];
	}
	else
	{
		hardware_format= NONE;
	}

	if (TEST_FLAG(flags, _bitmap_format_v16u16_bit) && (format == _bitmap_format_x8r8g8b8 || format == _bitmap_format_a8r8g8b8))
	{
		hardware_format= linear ? NONE : D3DFMT_V16U16;
	}

	return hardware_format;
}

bool rasterizer_build_fake_bitmap_from_texture(void const *void_texture, bitmap_data *bitmap)
{
	bool success= true;
	IDirect3DTexture8 *texture= (IDirect3DTexture8 *)void_texture;
	D3DSURFACE_DESC desc;
	long format;
	bool is_linear;

	match_assert(THIS_FILE, 514, texture);
	match_assert(THIS_FILE, 515, bitmap);

	IDirect3DTexture8_GetLevelDesc(texture, 0, &desc);
	csmemset(bitmap, 0, sizeof(*bitmap));
	bitmap->signature= k_bitmap_signature;
	bitmap->width= (short)desc.Width;
	bitmap->height= (short)desc.Height;
	bitmap->depth= 1;
	bitmap->type= _bitmap_type_2d;
	rasterizer_hardware_format_to_bitmap_format(desc.Format, &format, &is_linear, false);
	if (format==NONE)
	{
		success= false;
	}
	else
	{
		D3DLOCKED_RECT rect;

		bitmap->format= (short)format;
		if (!is_linear)
		{
			SET_FLAG(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit, true);
		}
		else
		{
			SET_FLAG(bitmap->flags, _bitmap_linear_bit, true);
		}
		if (bitmap->format>=_bitmap_format_dxt1 && bitmap->format<=_bitmap_format_dxt5)
		{
			SET_FLAG(bitmap->flags, _bitmap_compressed_bit, true);
		}
		if (bitmap->format==_bitmap_format_p8)
		{
			SET_FLAG(bitmap->flags, _bitmap_palettized_bit, true);
		}
		bitmap->mipmap_count= 1;
		IDirect3DTexture8_LockRect(texture, 0, &rect, NULL, D3DLOCK_READONLY);
		bitmap->base_address= rect.pBits;
		IDirect3DTexture8_UnlockRect(texture, 0);
		bitmap->pixels_size[0]= bitmap->width * bitmap->height * bitmap_format_get_bits_per_pixel(bitmap->format) / CHAR_BITS;
	}

	return success;
}

void rasterizer_bitmap_delete(bitmap_data *bitmap)
{
	if (bitmap && bitmap->hardware_format)
	{
		rasterizer_deallocate_texture(bitmap->hardware_format);
		bitmap->hardware_format= NULL;
	}
}

bool rasterizer_palette_new(long palette_type, unsigned long const *palette_data, void **hardware_palette)
{
	match_vassert(THIS_FILE, 574, false, "### palettes are not supported under dx8");

	return false;
}

void rasterizer_palette_delete(void *hardware_palette)
{
	match_vassert(THIS_FILE, 582, false, "### palettes are not supported under dx8");
}

static void rasterizer_hardware_format_to_bitmap_format(D3DFORMAT hardware_format, long *bitmap_format, bool *bitmap_linear, bool palettized_bump)
{
	match_assert(THIS_FILE, 593, bitmap_format);
	match_assert(THIS_FILE, 594, bitmap_linear);

	*bitmap_linear= false;
	*bitmap_format= NONE;
	switch (hardware_format)
	{
	case D3DFMT_A8:
		*bitmap_format= _bitmap_format_a8;
		break;
	case D3DFMT_L8:
		*bitmap_format= _bitmap_format_y8;
		break;
	case D3DFMT_A8L8:
		*bitmap_format= _bitmap_format_a8y8;
		break;
	case D3DFMT_R5G6B5:
		*bitmap_format= _bitmap_format_r5g6b5;
		break;
	case D3DFMT_A1R5G5B5:
		*bitmap_format= _bitmap_format_a1r5g5b5;
		break;
	case D3DFMT_A4R4G4B4:
		*bitmap_format= _bitmap_format_a4r4g4b4;
		break;
	case D3DFMT_X8R8G8B8:
		*bitmap_format= _bitmap_format_x8r8g8b8;
		break;
	case D3DFMT_A8R8G8B8:
		*bitmap_format= _bitmap_format_a8r8g8b8;
		break;
	case D3DFMT_DXT1:
		*bitmap_format= _bitmap_format_dxt1;
		break;
	case D3DFMT_DXT2:
		*bitmap_format= _bitmap_format_dxt3;
		break;
	case D3DFMT_DXT4:
		*bitmap_format= _bitmap_format_dxt5;
		break;
	case D3DFMT_P8:
		*bitmap_format= palettized_bump ? _bitmap_format_p8_bump : _bitmap_format_p8;
		break;
	case D3DFMT_V8U8:
		*bitmap_format= _bitmap_format_v8u8;
		break;
	}
}

void *rasterizer_texture_lock(bitmap_data *bitmap, e_rasterizer_texture_lock lock_type, long *pitch)
{
	bool success= true;
	void *data= NULL;
	IDirect3DTexture8 *texture= (IDirect3DTexture8 *)texture_cache_bitmap_high_resolution_load(bitmap);

	if (texture)
	{
		D3DLOCKED_RECT d3d_locked_rect;

		RASTERIZER_DX8_CALL(texture->LockRect(0, &d3d_locked_rect, NULL, 0));
		if (success)
		{
			*pitch= d3d_locked_rect.Pitch;
			data= d3d_locked_rect.pBits;
		}
	}

	return data;
}

void rasterizer_texture_unlock(bitmap_data *bitmap)
{
	bool success= true;
	IDirect3DTexture8 *texture= (IDirect3DTexture8 *)texture_cache_bitmap_high_resolution_load(bitmap);

	if (texture)
	{
		RASTERIZER_DX8_CALL(texture->UnlockRect(0));
	}
}
