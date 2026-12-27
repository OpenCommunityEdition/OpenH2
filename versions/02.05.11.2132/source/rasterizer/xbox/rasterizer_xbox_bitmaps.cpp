/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

#include <xtl.h>
#include <xgraphics.h>

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_bitmaps.cpp"

/* ---------- prototypes */

void rasterizer_palette_delete(void *hardware_palette);

static void rasterizer_bitmap_2d_changed(bitmap_data *bitmap);
static void rasterizer_bitmap_3d_changed(bitmap_data *bitmap);
static void rasterizer_bitmap_cm_changed(bitmap_data *bitmap);
static void rasterizer_get_bitmap_type_from_texture_format(long texture_format, bool bump, long *bitmap_format, bool *bitmap_linear);

/* ---------- code */

bool rasterizer_bitmap_new(bitmap_data *bitmap)
{
	bool success= true;

	match_assert(THIS_FILE, 28, bitmap);
	match_assert(THIS_FILE, 29, TEST_FLAG(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit));

	bitmap->hardware_format= NULL;
	bitmap->mipmap_count= rasterizer_xbox_bitmap_get_max_mipmap_count(bitmap);

	if (global_d3d_device)
	{
		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			success= rasterizer_allocate_texture(bitmap->width, bitmap->height, bitmap->mipmap_count, 0, bitmap->format, false, &bitmap->hardware_format);
			break;
		case _bitmap_type_cube_map:
			success= rasterizer_allocate_cube_texture(bitmap->width, bitmap->mipmap_count, 0, bitmap->format, &bitmap->hardware_format);
			break;
		case _bitmap_type_3d:
			success= rasterizer_allocate_volume_texture(bitmap->width, bitmap->height, bitmap->depth, bitmap->mipmap_count, 0, bitmap->format, &bitmap->hardware_format);
			break;
		default:
			match_unreachable(THIS_FILE, 67);
		}
	}

	if (success)
	{
		match_assert(THIS_FILE, 73, bitmap->hardware_format != NULL);
	}
	else
	{
		match_assert(THIS_FILE, 77, bitmap->hardware_format == NULL);
		error(_error_silent, "### ERROR failed to create bitmap hardware format");
	}

	return success;
}

unsigned long rasterizer_bitmap_format_to_hardware_format(short format, word flags, bool linear)
{
	static D3DFORMAT const table[2][NUMBER_OF_BITMAP_FORMATS]=
	{
		{
			D3DFMT_A8,
			D3DFMT_L8,
			D3DFMT_AL8,
			D3DFMT_A8L8,
			D3DFMT_UNKNOWN,
			D3DFMT_UNKNOWN,
			D3DFMT_R5G6B5,
			D3DFMT_UNKNOWN,
			D3DFMT_A1R5G5B5,
			D3DFMT_A4R4G4B4,
			D3DFMT_X8R8G8B8,
			D3DFMT_A8R8G8B8,
			D3DFMT_UNKNOWN,
			D3DFMT_UNKNOWN,
			D3DFMT_DXT1,
			D3DFMT_DXT3,
			D3DFMT_DXT5,
			D3DFMT_P8,
			D3DFMT_P8
		},
		{
			D3DFMT_LIN_A8,
			D3DFMT_LIN_L8,
			D3DFMT_LIN_AL8,
			D3DFMT_LIN_A8L8,
			D3DFMT_UNKNOWN,
			D3DFMT_UNKNOWN,
			D3DFMT_LIN_R5G6B5,
			D3DFMT_UNKNOWN,
			D3DFMT_LIN_A1R5G5B5,
			D3DFMT_LIN_A4R4G4B4,
			D3DFMT_LIN_X8R8G8B8,
			D3DFMT_LIN_A8R8G8B8,
			D3DFMT_UNKNOWN,
			D3DFMT_UNKNOWN,
			D3DFMT_UNKNOWN,
			D3DFMT_UNKNOWN,
			D3DFMT_UNKNOWN,
			D3DFMT_UNKNOWN,
			D3DFMT_UNKNOWN
		}
	};
	unsigned long hardware_format;

	match_assert(THIS_FILE, 139, table[false][NUMBER_OF_BITMAP_FORMATS-1]!=0 && table[true][NUMBER_OF_BITMAP_FORMATS-1]!=0);
	match_assert(THIS_FILE, 140, format>=0 && format<NUMBER_OF_BITMAP_FORMATS);

	hardware_format= table[linear][format];
	if (TEST_FLAG(flags, _bitmap_format_v16u16_bit) && (format == _bitmap_format_x8r8g8b8 || format == _bitmap_format_a8r8g8b8))
	{
		hardware_format= linear ? D3DFMT_LIN_V16U16 : D3DFMT_V16U16;
	}

	return hardware_format;
}

void rasterizer_bitmap_changed(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 157, bitmap);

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
		rasterizer_bitmap_cm_changed(bitmap);
		break;
	default:
		match_vassert(THIS_FILE, 173, false, "### ERROR unsupported bitmap type");
	}

	rasterizer_profile_lock_end();
}

static void rasterizer_bitmap_2d_changed(bitmap_data *bitmap)
{
	bool success= true;

	match_assert(THIS_FILE, 186, bitmap);

	if (global_d3d_device && bitmap->base_address && bitmap->hardware_format)
	{
		short mipmap_index;

		for (mipmap_index= 0; success && mipmap_index<=bitmap->mipmap_count; mipmap_index++)
		{
			D3DLOCKED_RECT d3d_locked_rect;

			RASTERIZER_XBOX_CALL(202, IDirect3DTexture8_LockRect((IDirect3DTexture8*)bitmap->hardware_format, mipmap_index, &d3d_locked_rect, NULL, D3DLOCK_NOOVERWRITE));

			if (success && d3d_locked_rect.pBits)
			{
				void *source= bitmap_mipmap_address(bitmap, mipmap_index);
				void *destination= d3d_locked_rect.pBits;
				short width= bitmap_mipmap_get_width(bitmap, mipmap_index);
				short height= bitmap_mipmap_get_height(bitmap, mipmap_index);

				if (TEST_FLAG(bitmap->flags, _bitmap_compressed_bit))
				{
					csmemcpy(destination, source, bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index));
				}
				else
				{
					switch (bitmap_format_get_bits_per_pixel(bitmap->format) / CHAR_BITS)
					{
					case 1:
						rasterizer_xbox_bitmap_swizzle2d_byte(destination, source, width, height);
						break;
					case 2:
						rasterizer_xbox_bitmap_swizzle2d_word(destination, source, width, height);
						break;
					case 4:
						rasterizer_xbox_bitmap_swizzle2d_long(destination, source, width, height);
						break;
					default:
						match_vassert(THIS_FILE, 222, false, "### ERROR uncompressed bitmap format does not have 1,2 or 4 bytes per pixel");
					}
				}

				RASTERIZER_XBOX_CALL(225, IDirect3DTexture8_UnlockRect((IDirect3DTexture8*)bitmap->hardware_format, mipmap_index));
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
	bool success= true;

	match_assert(THIS_FILE, 248, bitmap);

	if (global_d3d_device && bitmap->base_address && bitmap->hardware_format)
	{
		short mipmap_index;

		for (mipmap_index= 0; success && mipmap_index<=bitmap->mipmap_count; mipmap_index++)
		{
			D3DLOCKED_BOX d3d_locked_box;

			RASTERIZER_XBOX_CALL(264, IDirect3DVolumeTexture8_LockBox((IDirect3DVolumeTexture8*)bitmap->hardware_format, mipmap_index, &d3d_locked_box, NULL, D3DLOCK_NOOVERWRITE));

			if (success && d3d_locked_box.pBits)
			{
				byte *src= (byte *)bitmap_mipmap_address(bitmap, mipmap_index);
				byte *dst= (byte *)d3d_locked_box.pBits;
				short width= bitmap_mipmap_get_width(bitmap, mipmap_index);
				short height= bitmap_mipmap_get_height(bitmap, mipmap_index);
				short depth= bitmap_mipmap_get_depth(bitmap, mipmap_index);

				if (TEST_FLAG(bitmap->flags, _bitmap_compressed_bit))
				{
					short slice_index;

					for (slice_index= 0; slice_index<depth; slice_index++)
					{
						long slice_size= bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index) / depth;

						csmemcpy(dst, src, slice_size);
						src+= slice_size;
						dst+= d3d_locked_box.SlicePitch;
					}
				}
				else
				{
					switch (bitmap_format_get_bits_per_pixel(bitmap->format) / CHAR_BITS)
					{
					case 1:
						rasterizer_xbox_bitmap_swizzle3d_byte(dst, src, width, height, depth);
						break;
					case 2:
						rasterizer_xbox_bitmap_swizzle3d_word(dst, src, width, height, depth);
						break;
					case 4:
						rasterizer_xbox_bitmap_swizzle3d_long(dst, src, width, height, depth);
						break;
					default:
						match_vassert(THIS_FILE, 294, false, "### ERROR uncompressed bitmap format does not have 1,2 or 4 bytes per pixel");
					}
				}

				RASTERIZER_XBOX_CALL(298, IDirect3DVolumeTexture8_UnlockBox((IDirect3DVolumeTexture8*)bitmap->hardware_format, mipmap_index));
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

static void rasterizer_bitmap_cm_changed(bitmap_data *bitmap)
{
	bool success= true;

	match_assert(THIS_FILE, 321, bitmap);

	if (global_d3d_device && bitmap->base_address && bitmap->hardware_format)
	{
		static long const face_mapping_table[k_cube_map_faces_count]=
		{
			D3DCUBEMAP_FACE_POSITIVE_X,
			D3DCUBEMAP_FACE_POSITIVE_Y,
			D3DCUBEMAP_FACE_NEGATIVE_X,
			D3DCUBEMAP_FACE_NEGATIVE_Y,
			D3DCUBEMAP_FACE_POSITIVE_Z,
			D3DCUBEMAP_FACE_NEGATIVE_Z
		};
		short mipmap_index;

		for (mipmap_index= 0; success && mipmap_index<=bitmap->mipmap_count; mipmap_index++)
		{
			short face_index;

			for (face_index= 0; success && face_index<k_cube_map_faces_count; face_index++)
			{
				D3DLOCKED_RECT d3d_locked_rect;

				RASTERIZER_XBOX_CALL(344, IDirect3DCubeTexture8_LockRect((IDirect3DCubeTexture8*)bitmap->hardware_format, (D3DCUBEMAP_FACES)face_mapping_table[face_index], mipmap_index, &d3d_locked_rect, NULL, D3DLOCK_NOOVERWRITE));

				if (success && d3d_locked_rect.pBits)
				{
					void *source= bitmap_cube_map_address(bitmap, 0, 0, face_index, mipmap_index);
					void *destination= d3d_locked_rect.pBits;
					short width= bitmap_mipmap_get_width(bitmap, mipmap_index);
					short height= bitmap_mipmap_get_height(bitmap, mipmap_index);

					if (TEST_FLAG(bitmap->flags, _bitmap_compressed_bit))
					{
						csmemcpy(destination, source, bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index) / k_cube_map_faces_count);
					}
					else
					{
						switch (bitmap_format_get_bits_per_pixel(bitmap->format) / CHAR_BITS)
						{
						case 1:
							rasterizer_xbox_bitmap_swizzle2d_byte(destination, source, width, height);
							break;
						case 2:
							rasterizer_xbox_bitmap_swizzle2d_word(destination, source, width, height);
							break;
						case 4:
							rasterizer_xbox_bitmap_swizzle2d_long(destination, source, width, height);
							break;
						default:
							match_vassert(THIS_FILE, 364, false, "### ERROR uncompressed bitmap format does not have 1,2 or 4 bytes per pixel");
						}
					}

					RASTERIZER_XBOX_CALL(368, IDirect3DCubeTexture8_UnlockRect((IDirect3DCubeTexture8*)bitmap->hardware_format, (D3DCUBEMAP_FACES)face_mapping_table[face_index], mipmap_index));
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

	match_assert(THIS_FILE, 392, global_d3d_device);

	success= success && rasterizer_allocate_texture(4, 4, 0, 0, _bitmap_format_a4r4g4b4, false, &rasterizer_globals.default_2d_bitmap_hardware_format);
	success= success && rasterizer_allocate_volume_texture(4, 4, 4, 0, 0, _bitmap_format_a4r4g4b4, &rasterizer_globals.default_3d_bitmap_hardware_format);
	success= success && rasterizer_allocate_cube_texture(4, 0, 0, _bitmap_format_a4r4g4b4, &rasterizer_globals.default_cm_bitmap_hardware_format);

	if (success && rasterizer_globals.default_2d_bitmap_hardware_format && rasterizer_globals.default_3d_bitmap_hardware_format && rasterizer_globals.default_cm_bitmap_hardware_format)
	{
		word pixel_colors[2]= { 0x0f00, 0xf0f0 };
		D3DLOCKED_RECT d3d_locked_rect;
		D3DLOCKED_BOX d3d_locked_box;
		short pixel_index;
		short face_index;

		RASTERIZER_XBOX_CALL(433, IDirect3DTexture8_LockRect((IDirect3DTexture8*)rasterizer_globals.default_2d_bitmap_hardware_format, 0, &d3d_locked_rect, NULL, 0));
		for (pixel_index= 0; pixel_index<16; pixel_index++)
		{
			((word *)d3d_locked_rect.pBits)[pixel_index]= pixel_colors[pixel_index & 1];
		}
		RASTERIZER_XBOX_CALL(435, IDirect3DTexture8_UnlockRect((IDirect3DTexture8*)rasterizer_globals.default_2d_bitmap_hardware_format, 0));

		RASTERIZER_XBOX_CALL(441, IDirect3DVolumeTexture8_LockBox((IDirect3DVolumeTexture8*)rasterizer_globals.default_3d_bitmap_hardware_format, 0, &d3d_locked_box, NULL, 0));
		for (pixel_index= 0; pixel_index<64; pixel_index++)
		{
			((word *)d3d_locked_box.pBits)[pixel_index]= pixel_colors[pixel_index & 1];
		}
		RASTERIZER_XBOX_CALL(443, IDirect3DVolumeTexture8_UnlockBox((IDirect3DVolumeTexture8*)rasterizer_globals.default_3d_bitmap_hardware_format, 0));

		for (face_index= 0; face_index<k_cube_map_faces_count; face_index++)
		{
			RASTERIZER_XBOX_CALL(452, IDirect3DCubeTexture8_LockRect((IDirect3DCubeTexture8*)rasterizer_globals.default_cm_bitmap_hardware_format, (D3DCUBEMAP_FACES)face_index, 0, &d3d_locked_rect, NULL, 0));
			for (pixel_index= 0; pixel_index<16; pixel_index++)
			{
				((word *)d3d_locked_rect.pBits)[pixel_index]= pixel_colors[pixel_index & 1];
			}
			RASTERIZER_XBOX_CALL(454, IDirect3DCubeTexture8_UnlockRect((IDirect3DCubeTexture8*)rasterizer_globals.default_cm_bitmap_hardware_format, (D3DCUBEMAP_FACES)face_index, 0));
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

	if (rasterizer_globals.default_3d_bitmap_hardware_format)
	{
		rasterizer_deallocate_texture(rasterizer_globals.default_3d_bitmap_hardware_format);
		rasterizer_globals.default_3d_bitmap_hardware_format= NULL;
	}

	if (rasterizer_globals.default_cm_bitmap_hardware_format)
	{
		rasterizer_deallocate_texture(rasterizer_globals.default_cm_bitmap_hardware_format);
		rasterizer_globals.default_cm_bitmap_hardware_format= NULL;
	}
}

void rasterizer_bitmap_delete(bitmap_data *bitmap)
{
	texture_cache_bitmap_delete(bitmap);

	if (bitmap && bitmap->hardware_format)
	{
		rasterizer_deallocate_texture(bitmap->hardware_format);
		bitmap->hardware_format= NULL;
	}
}

bool rasterizer_build_fake_bitmap_from_texture(void const *void_texture, bitmap_data *bitmap)
{
	bool success= true;
	D3DTexture *source_texture= (D3DTexture *)void_texture;
	D3DSURFACE_DESC desc;
	long format;
	bool bitmap_linear;

	match_assert(THIS_FILE, 607, void_texture);
	match_assert(THIS_FILE, 608, bitmap);

	source_texture->GetLevelDesc(0, &desc);
	csmemset(bitmap, 0, sizeof(bitmap_data));
	bitmap->signature= BITMAP_SIGNATURE;
	bitmap->width= (short)desc.Width;
	bitmap->height= (short)desc.Height;
	bitmap->depth= 1;
	bitmap->type= _bitmap_type_2d;

	rasterizer_get_bitmap_type_from_texture_format(desc.Format, false, &format, &bitmap_linear);
	if (format == NONE)
	{
		success= false;
	}
	else
	{
		D3DLOCKED_RECT d3d_locked_rect;

		bitmap->format= (short)format;
		if (!bitmap_linear)
		{
			bitmap->flags|= FLAG(_bitmap_has_power_of_two_dimensions_bit);
		}
		else
		{
			bitmap->flags|= FLAG(_bitmap_linear_bit);
		}

		if (bitmap->format >= k_bitmap_first_compressed_format && bitmap->format <= k_bitmap_last_compressed_format)
		{
			bitmap->flags|= FLAG(_bitmap_compressed_bit);
		}

		if (bitmap->format == _bitmap_format_p8)
		{
			bitmap->flags|= FLAG(_bitmap_palettized_bit);
		}

		bitmap->mipmap_count= 1;
		source_texture->LockRect(0, &d3d_locked_rect, NULL, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE);
		bitmap->base_address= d3d_locked_rect.pBits;
		bitmap->pixels_size[_texture_size_standard]= (bitmap_format_get_bits_per_pixel(bitmap->format) * bitmap->width * bitmap->height) / CHAR_BITS;
	}

	return success;
}

bool rasterizer_palette_new(long palette_type, unsigned long const *palette_data, void **hardware_palette)
{
	bool success= true;
	IDirect3DPalette8 *d3d_palette= NULL;

	success= rasterizer_allocate_palette(palette_type, (void **)&d3d_palette);
	if (!success)
	{
		error(_error_silent, "### ERROR failed to create palette hardware format");
	}
	else
	{
		if (palette_data)
		{
			D3DCOLOR *palette_data_pointer= NULL;

			RASTERIZER_XBOX_CALL(524, IDirect3DPalette8_Lock(d3d_palette, &palette_data_pointer, 0));
			if (palette_data_pointer)
			{
				csmemcpy(palette_data_pointer, palette_data, rasterizer_palette_type_get_data_size(palette_type));
				RASTERIZER_XBOX_CALL(526, IDirect3DPalette8_Unlock(d3d_palette));
			}
		}
	}

	*hardware_palette= d3d_palette;

	return success;
}

void rasterizer_palette_delete(void *hardware_palette)
{
	if (hardware_palette)
	{
		rasterizer_deallocate_palette(hardware_palette);
	}
}

static void rasterizer_get_bitmap_type_from_texture_format(long texture_format, bool bump, long *bitmap_format, bool *bitmap_linear)
{
	match_assert(THIS_FILE, 709, bitmap_format);
	match_assert(THIS_FILE, 710, bitmap_linear);

	*bitmap_linear= false;
	switch (texture_format)
	{
	case D3DFMT_LIN_A1R5G5B5:
	case D3DFMT_LIN_A4R4G4B4:
	case D3DFMT_LIN_A8:
	case D3DFMT_LIN_A8B8G8R8:
	case D3DFMT_LIN_A8R8G8B8:
	case D3DFMT_LIN_B8G8R8A8:
	case D3DFMT_LIN_G8B8:
	case D3DFMT_LIN_R4G4B4A4:
	case D3DFMT_LIN_R5G5B5A1:
	case D3DFMT_LIN_R5G6B5:
	case D3DFMT_LIN_R6G5B5:
	case D3DFMT_LIN_R8B8:
	case D3DFMT_LIN_R8G8B8A8:
	case D3DFMT_LIN_X1R5G5B5:
	case D3DFMT_LIN_X8R8G8B8:
	case D3DFMT_LIN_A8L8:
	case D3DFMT_LIN_AL8:
	case D3DFMT_LIN_L16:
	case D3DFMT_LIN_L8:
		*bitmap_linear= true;
		break;
	}

	*bitmap_format= NONE;
	switch (texture_format)
	{
	case D3DFMT_A8:
		*bitmap_format= _bitmap_format_a8;
		break;
	case D3DFMT_L8:
		*bitmap_format= _bitmap_format_y8;
		break;
	case D3DFMT_AL8:
		*bitmap_format= _bitmap_format_ay8;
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
	case D3DFMT_DXT3:
		*bitmap_format= _bitmap_format_dxt3;
		break;
	case D3DFMT_DXT5:
		*bitmap_format= _bitmap_format_dxt5;
		break;
	case D3DFMT_P8:
		if (bump)
		{
			*bitmap_format= _bitmap_format_p8_bump;
		}
		else
		{
			*bitmap_format= _bitmap_format_p8;
		}
		break;
	}
}
