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

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\xbox\\rasterizer_xbox_bitmaps.cpp"

/* ---------- prototypes */

void rasterizer_palette_delete(void *hardware_palette);
static void rasterizer_get_bitmap_type_from_texture_format(long texture_format, bool bump, long *bitmap_format, bool *bitmap_linear);

static void rasterizer_bitmap_2d_changed(bitmap_data *bitmap);
static void rasterizer_bitmap_3d_changed(bitmap_data *bitmap);
static void rasterizer_bitmap_cm_changed(bitmap_data *bitmap);

/* ---------- inline code */

inline unsigned long align_down(unsigned long value, long alignment_bits)
{
	return value & (NONE << alignment_bits);
}

/* ---------- code */

bool rasterizer_bitmap_new(bitmap_data *bitmap)
{
	bool success= true;

	match_assert(THIS_FILE, 31, bitmap);
	match_assert(THIS_FILE, 32, TEST_BIT(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit));

	bitmap->hardware_format= NULL;
	bitmap->mipmap_count= rasterizer_xbox_bitmap_get_max_mipmap_count(bitmap);

	if (global_d3d_device)
	{
		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			success= rasterizer_allocate_texture(bitmap->width, bitmap->height, bitmap->mipmap_count, 0, bitmap->format, TEST_BIT(bitmap->flags, _bitmap_linear_bit), &bitmap->hardware_format);
			break;
		case _bitmap_type_cube_map:
			success= rasterizer_allocate_cube_texture(bitmap->width, bitmap->mipmap_count, 0, bitmap->format, &bitmap->hardware_format);
			break;
		case _bitmap_type_3d:
			success= rasterizer_allocate_volume_texture(bitmap->width, bitmap->height, bitmap->depth, bitmap->mipmap_count, 0, bitmap->format, &bitmap->hardware_format);
			break;
		default:
			match_unreachable(THIS_FILE, 70);
		}
	}

	if (success)
	{
		match_assert(THIS_FILE, 76, bitmap->hardware_format != NULL);
	}
	else
	{
		match_assert(THIS_FILE, 80, bitmap->hardware_format == NULL);
		error(_error_silent, "### ERROR failed to create bitmap hardware format");
	}

	return success;
}

unsigned long rasterizer_bitmap_format_to_hardware_format(short format, word flags, bool linear)
{
	static D3DFORMAT const table[2][k_bitmap_format_count]=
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
			D3DFMT_P8,
			D3DFMT_UNKNOWN,
			D3DFMT_UNKNOWN,
			D3DFMT_UNKNOWN,
			D3DFMT_V8U8,
			D3DFMT_G8B8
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
			D3DFMT_UNKNOWN,
			D3DFMT_UNKNOWN,
			D3DFMT_UNKNOWN,
			D3DFMT_UNKNOWN,
			D3DFMT_LIN_V8U8,
			D3DFMT_LIN_G8B8
		}
	};
	unsigned long hardware_format;

	match_assert(THIS_FILE, 152, table[false][k_bitmap_format_count-1]!=0 && table[true][k_bitmap_format_count-1]!=0);
	match_assert(THIS_FILE, 153, format>=0 && format<k_bitmap_format_count);

	hardware_format= table[linear][format];
	if (TEST_BIT(flags, _bitmap_format_v16u16_bit) && (format == _bitmap_format_x8r8g8b8 || format == _bitmap_format_a8r8g8b8))
	{
		hardware_format= linear ? D3DFMT_LIN_V16U16 : D3DFMT_V16U16;
	}

	return hardware_format;
}

void rasterizer_bitmap_2d_changed_rect(bitmap_data *bitmap, rectangle2d const *rect, bool wait_until_idle)
{
	bool success= true;

	match_assert(THIS_FILE, 174, bitmap);
	match_assert(THIS_FILE, 175, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 176, bitmap->mipmap_count==0);

	long bytes_per_pixel= bitmap_format_get_bits_per_pixel(bitmap->format) / CHAR_BITS;
	RECT dest_rect;
	D3DLOCKED_RECT d3d_locked_rect;

	switch (bytes_per_pixel)
	{
	case 1:
	case 2:
		dest_rect.left= align_down(rect->x0, 3);
		dest_rect.top= align_down(rect->y0, 3);
		dest_rect.right= align_up(rect->x1, 3);
		dest_rect.bottom= align_up(rect->y1, 3);
		break;
	case 4:
		dest_rect.left= align_down(rect->x0, 3);
		dest_rect.top= align_down(rect->y0, 2);
		dest_rect.right= align_up(rect->x1, 3);
		dest_rect.bottom= align_up(rect->y1, 2);
		break;
	default:
		match_vassert(THIS_FILE, 203, false, "### ERROR uncompressed bitmap format does not have 1,2 or 4 bytes per pixel");
	}

	RASTERIZER_XBOX_CALL(213, IDirect3DTexture8_LockRect((IDirect3DTexture8*)bitmap->hardware_format, 0, &d3d_locked_rect, &dest_rect, wait_until_idle ? 0 : D3DLOCK_NOOVERWRITE));

	if (success && d3d_locked_rect.pBits)
	{
		long width= bitmap_mipmap_get_width(bitmap, 0);
		long height= bitmap_mipmap_get_height(bitmap, 0);
		long pitch= bitmap_mipmap_get_row_pitch(bitmap, 0);
		void *source= bitmap_mipmap_address(bitmap, 0);
		byte *dest= (byte *)d3d_locked_rect.pBits - dest_rect.left * bytes_per_pixel - dest_rect.top * pitch;

		XGSwizzleRect(source, pitch, &dest_rect, dest, width, height, (POINT *)&dest_rect, bytes_per_pixel);

		RASTERIZER_XBOX_CALL(234, IDirect3DTexture8_UnlockRect((IDirect3DTexture8*)bitmap->hardware_format, 0));
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to change bitmap hardware format");
	}
}

void rasterizer_bitmap_changed(bitmap_data *bitmap)
{
#ifdef OPENH2_NATIVE
	/* port: volume and cube uploads can call the swizzle writers directly. */
	if (!bitmap || (bitmap->type != _bitmap_type_2d && !rasterizer_xbox_bitmap_valid(bitmap)))
		return;
#endif
	match_assert(THIS_FILE, 248, bitmap);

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
		match_vassert(THIS_FILE, 264, false, "### ERROR unsupported bitmap type");
	}

	rasterizer_profile_lock_end();
}

static void rasterizer_bitmap_2d_changed(bitmap_data *bitmap)
{
	bool success= true;

	match_assert(THIS_FILE, 277, bitmap);

	if (global_d3d_device && bitmap->base_address && bitmap->hardware_format)
	{
		short mipmap_index;

		for (mipmap_index= 0; success && mipmap_index<=bitmap->mipmap_count; mipmap_index++)
		{
			D3DLOCKED_RECT d3d_locked_rect;

			RASTERIZER_XBOX_CALL(293, IDirect3DTexture8_LockRect((IDirect3DTexture8*)bitmap->hardware_format, mipmap_index, &d3d_locked_rect, NULL, D3DLOCK_NOOVERWRITE));

			if (success && d3d_locked_rect.pBits)
			{
				void *source= bitmap_mipmap_address(bitmap, mipmap_index);
				void *destination= d3d_locked_rect.pBits;
				short width= bitmap_mipmap_get_width(bitmap, mipmap_index);
				short height= bitmap_mipmap_get_height(bitmap, mipmap_index);

				if (TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
				{
					csmemcpy(destination, source, bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index));
				}
				else
				{
					switch (bitmap_format_get_bits_per_pixel(bitmap->format) / CHAR_BITS)
					{
					case 1:
					case 2:
					case 4:
						XGSwizzleRect(source, 0, NULL, destination, width, height, NULL, bitmap_format_get_bits_per_pixel(bitmap->format) / CHAR_BITS);
						break;
					default:
						match_vassert(THIS_FILE, 316, false, "### ERROR uncompressed bitmap format does not have 1,2 or 4 bytes per pixel");
					}
				}

				RASTERIZER_XBOX_CALL(319, IDirect3DTexture8_UnlockRect((IDirect3DTexture8*)bitmap->hardware_format, mipmap_index));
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

	match_assert(THIS_FILE, 342, bitmap);

	if (global_d3d_device && bitmap->base_address && bitmap->hardware_format)
	{
		short mipmap_index;

		for (mipmap_index= 0; success && mipmap_index<=bitmap->mipmap_count; mipmap_index++)
		{
			D3DLOCKED_BOX d3d_locked_box;

			RASTERIZER_XBOX_CALL(358, IDirect3DVolumeTexture8_LockBox((IDirect3DVolumeTexture8*)bitmap->hardware_format, mipmap_index, &d3d_locked_box, NULL, D3DLOCK_NOOVERWRITE));

			if (success && d3d_locked_box.pBits)
			{
				byte *src= (byte *)bitmap_mipmap_address(bitmap, mipmap_index);
				byte *dst= (byte *)d3d_locked_box.pBits;
				short width= bitmap_mipmap_get_width(bitmap, mipmap_index);
				short height= bitmap_mipmap_get_height(bitmap, mipmap_index);
				short depth= bitmap_mipmap_get_depth(bitmap, mipmap_index);

				if (TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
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
						match_vassert(THIS_FILE, 388, false, "### ERROR uncompressed bitmap format does not have 1,2 or 4 bytes per pixel");
					}
				}

				RASTERIZER_XBOX_CALL(392, IDirect3DVolumeTexture8_UnlockBox((IDirect3DVolumeTexture8*)bitmap->hardware_format, mipmap_index));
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

	match_assert(THIS_FILE, 415, bitmap);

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

				RASTERIZER_XBOX_CALL(438, IDirect3DCubeTexture8_LockRect((IDirect3DCubeTexture8*)bitmap->hardware_format, (D3DCUBEMAP_FACES)face_mapping_table[face_index], mipmap_index, &d3d_locked_rect, NULL, D3DLOCK_NOOVERWRITE));

				if (success && d3d_locked_rect.pBits)
				{
					void *source= bitmap_cube_map_address(bitmap, 0, 0, face_index, mipmap_index);
					void *destination= d3d_locked_rect.pBits;
					short width= bitmap_mipmap_get_width(bitmap, mipmap_index);
					short height= bitmap_mipmap_get_height(bitmap, mipmap_index);

					if (TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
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
							match_vassert(THIS_FILE, 458, false, "### ERROR uncompressed bitmap format does not have 1,2 or 4 bytes per pixel");
						}
					}

					RASTERIZER_XBOX_CALL(462, IDirect3DCubeTexture8_UnlockRect((IDirect3DCubeTexture8*)bitmap->hardware_format, (D3DCUBEMAP_FACES)face_mapping_table[face_index], mipmap_index));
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

	match_assert(THIS_FILE, 486, global_d3d_device);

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

		RASTERIZER_XBOX_CALL(527, IDirect3DTexture8_LockRect((IDirect3DTexture8*)rasterizer_globals.default_2d_bitmap_hardware_format, 0, &d3d_locked_rect, NULL, 0));
		for (pixel_index= 0; pixel_index<16; pixel_index++)
		{
			((word *)d3d_locked_rect.pBits)[pixel_index]= pixel_colors[pixel_index & 1];
		}
		RASTERIZER_XBOX_CALL(529, IDirect3DTexture8_UnlockRect((IDirect3DTexture8*)rasterizer_globals.default_2d_bitmap_hardware_format, 0));

		RASTERIZER_XBOX_CALL(535, IDirect3DVolumeTexture8_LockBox((IDirect3DVolumeTexture8*)rasterizer_globals.default_3d_bitmap_hardware_format, 0, &d3d_locked_box, NULL, 0));
		for (pixel_index= 0; pixel_index<64; pixel_index++)
		{
			((word *)d3d_locked_box.pBits)[pixel_index]= pixel_colors[pixel_index & 1];
		}
		RASTERIZER_XBOX_CALL(537, IDirect3DVolumeTexture8_UnlockBox((IDirect3DVolumeTexture8*)rasterizer_globals.default_3d_bitmap_hardware_format, 0));

		for (face_index= 0; face_index<k_cube_map_faces_count; face_index++)
		{
			RASTERIZER_XBOX_CALL(546, IDirect3DCubeTexture8_LockRect((IDirect3DCubeTexture8*)rasterizer_globals.default_cm_bitmap_hardware_format, (D3DCUBEMAP_FACES)face_index, 0, &d3d_locked_rect, NULL, 0));
			for (pixel_index= 0; pixel_index<16; pixel_index++)
			{
				((word *)d3d_locked_rect.pBits)[pixel_index]= pixel_colors[pixel_index & 1];
			}
			RASTERIZER_XBOX_CALL(548, IDirect3DCubeTexture8_UnlockRect((IDirect3DCubeTexture8*)rasterizer_globals.default_cm_bitmap_hardware_format, (D3DCUBEMAP_FACES)face_index, 0));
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
		bitmap->pixels_size[_texture_size_standard]= bitmap_get_pixel_data_size(bitmap);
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

	if (success && palette_data)
	{
		D3DCOLOR *palette_data_pointer= NULL;

		RASTERIZER_XBOX_CALL(683, IDirect3DPalette8_Lock(d3d_palette, &palette_data_pointer, 0));
		if (palette_data_pointer)
		{
			csmemcpy(palette_data_pointer, palette_data, rasterizer_palette_type_get_data_size(palette_type));
		}
		RASTERIZER_XBOX_CALL(685, IDirect3DPalette8_Unlock(d3d_palette));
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

void *rasterizer_texture_lock(bitmap_data *bitmap, e_rasterizer_texture_lock lock_type, long *pitch)
{
	void *pixels= NULL;
	D3DTexture *texture= (D3DTexture *)texture_cache_bitmap_high_resolution_load(bitmap);

	if (texture)
	{
		bool success= true;
		DWORD flags= 0;
		D3DLOCKED_RECT d3d_locked_rect;

		if (lock_type == _rasterizer_texture_lock_no_overwrite)
		{
			flags|= D3DLOCK_NOOVERWRITE;
		}

		RASTERIZER_XBOX_CALL(812, texture->LockRect(0, &d3d_locked_rect, NULL, flags));
		if (success)
		{
			*pitch= d3d_locked_rect.Pitch;
			pixels= d3d_locked_rect.pBits;
		}
	}

	return pixels;
}

void rasterizer_texture_unlock(bitmap_data *bitmap)
{
	D3DTexture *texture= (D3DTexture *)texture_cache_bitmap_high_resolution_load(bitmap);

	if (texture)
	{
		bool success= true;

		RASTERIZER_XBOX_CALL(833, texture->UnlockRect(0));
	}
}
