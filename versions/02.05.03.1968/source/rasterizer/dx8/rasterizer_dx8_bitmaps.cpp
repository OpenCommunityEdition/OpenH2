/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_errors.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\dx8\\rasterizer_dx8_bitmaps.cpp"

/* ---------- prototypes */

static void rasterizer_bitmap_2d_changed(bitmap_data *bitmap);
static void rasterizer_bitmap_3d_changed(bitmap_data *bitmap);
static void rasterizer_bitmap_cm_changed(bitmap_data *bitmap);

/* ---------- public code */

bool rasterizer_bitmap_new(bitmap_data *bitmap)
{
	bool success= true;
	bool unsupported_bitmap= false;

	match_assert(THIS_FILE, 27, bitmap);

	bitmap->hardware_format= NULL;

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
				match_unreachable(THIS_FILE, 67);
			}
		}
	}

	if (global_d3d_device)
	{
		if (success)
		{
			match_assert(THIS_FILE, 76, unsupported_bitmap || bitmap->hardware_format!=NULL);
		}
		else
		{
			match_assert(THIS_FILE, 80, bitmap->hardware_format == NULL);
			error(_error_silent, "### ERROR failed to create bitmap hardware format");
		}
	}

	return success;
}

void rasterizer_bitmap_changed(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 91, bitmap);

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
		match_vassert(THIS_FILE, 105, false, "### ERROR unsupported bitmap type");
	}
}

static void rasterizer_bitmap_2d_changed(bitmap_data *bitmap)
{
	bool success= true;

	match_assert(THIS_FILE, 116, bitmap);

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
					match_assert(THIS_FILE, 145, d3d_locked_rect.Pitch*CHAR_BITS==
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

	match_assert(THIS_FILE, 193, bitmap);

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

		for (mipmap_index= 0; success && mipmap_index<=bitmap->mipmap_count; mipmap_index++)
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
						match_assert(THIS_FILE, 229, d3d_locked_rect.Pitch*CHAR_BITS==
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

	match_assert(THIS_FILE, 273, global_d3d_device);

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
	static unsigned long const table[NUMBER_OF_BITMAP_FORMATS]=
	{
		NONE,
		NONE,
		NONE,
		NONE,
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
		D3DFMT_DXT3,
		D3DFMT_DXT5,
		NONE,
		NONE
	};
	bool linear_textures_supported= false;
	unsigned long hardware_format;

	if (global_d3d_device)
	{
		D3DCAPS8 caps;

		IDirect3DDevice8_GetDeviceCaps(global_d3d_device, &caps);
		linear_textures_supported= (caps.TextureCaps & D3DPTEXTURECAPS_NONPOW2CONDITIONAL) != 0;
	}

	match_assert(THIS_FILE, 385, format>=0 && format<NUMBER_OF_BITMAP_FORMATS);

	if (linear && !linear_textures_supported)
	{
		hardware_format= NONE;
	}
	else
	{
		hardware_format= table[format];
	}

	if (TEST_FLAG(flags, _bitmap_format_v16u16_bit) && (format == _bitmap_format_x8r8g8b8 || format == _bitmap_format_a8r8g8b8))
	{
		hardware_format= linear ? NONE : D3DFMT_V16U16;
	}

	return hardware_format;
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
	match_vassert(THIS_FILE, 424, false, "### palettes are not supported under dx8");

	return false;
}

void rasterizer_palette_delete(void *hardware_palette)
{
	match_vassert(THIS_FILE, 432, false, "### palettes are not supported under dx8");
}
