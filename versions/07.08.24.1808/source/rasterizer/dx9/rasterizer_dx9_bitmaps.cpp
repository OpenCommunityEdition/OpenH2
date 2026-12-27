/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/dx9/d3dx9_interfaces.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"

/* ---------- macros */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_bitmaps.cpp"

#define RASTERIZER_DX9_DEVICE_CALL(name, call) \
	do \
	{ \
		do \
		{ \
			RASTERIZER_DX9_CALL_STRING(global_d3d_device->call, name); \
		} while (0); \
	} while (0)

#define D3DX_FILTER_LINEAR 3

/* ---------- structures */

/* of Direct3D 9 */
struct IDirect3DVolume9 : public IUnknown
{
	STDMETHOD(GetDevice)(IDirect3DDevice9 **device)= 0;
	STDMETHOD(SetPrivateData)(REFGUID guid, void const *data, DWORD size, DWORD flags)= 0;
	STDMETHOD(GetPrivateData)(REFGUID guid, void *data, DWORD *size)= 0;
	STDMETHOD(FreePrivateData)(REFGUID guid)= 0;
	STDMETHOD(GetContainer)(REFIID riid, void **container)= 0;
	STDMETHOD(GetDesc)(D3DVOLUME_DESC9 *desc)= 0;
	STDMETHOD(LockBox)(D3DLOCKED_BOX *locked_box, D3DBOX const *box, DWORD flags)= 0;
	STDMETHOD(UnlockBox)(void)= 0;
};

struct s_bitmap_hardware_format
{
	unsigned long hardware_format;
	long unused; // always 0 and never read
};

/* ---------- prototypes */

/* of D3DX 9 */
extern "C"
{
	HRESULT WINAPI D3DXLoadSurfaceFromMemory(IDirect3DSurface9 *dest, PALETTEENTRY const *dest_palette, RECT const *dest_rect, void const *source, D3DFORMAT source_format, UINT source_pitch, PALETTEENTRY const *source_palette, RECT const *source_rect, DWORD filter, D3DCOLOR color_key);
	HRESULT WINAPI D3DXLoadVolumeFromMemory(IDirect3DVolume9 *dest, PALETTEENTRY const *dest_palette, D3DBOX const *dest_box, void const *source, D3DFORMAT source_format, UINT source_row_pitch, UINT source_slice_pitch, PALETTEENTRY const *source_palette, D3DBOX const *source_box, DWORD filter, D3DCOLOR color_key);
}

static void rasterizer_bitmap_2d_changed(bitmap_data *bitmap);
static void rasterizer_bitmap_3d_changed(bitmap_data *bitmap);
static void rasterizer_bitmap_cm_changed(bitmap_data *bitmap);
static void rasterizer_get_bitmap_type_from_texture_format(long texture_format, bool bump, long *bitmap_format, bool *bitmap_linear);
unsigned long rasterizer_bitmap_format_to_storage_format(short format, word flags, bool linear);
void rasterizer_palette_delete(void *hardware_palette);

/* ---------- globals */

static s_bitmap_hardware_format bitmap_hardware_formats[k_bitmap_format_count]=
{
	{ (unsigned long)D3DFMT_A8 },
	{ (unsigned long)D3DFMT_L8 },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_A8L8 },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_R5G6B5 },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_A1R5G5B5 },
	{ (unsigned long)D3DFMT_A4R4G4B4 },
	{ (unsigned long)D3DFMT_X8R8G8B8 },
	{ (unsigned long)D3DFMT_A8R8G8B8 },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_DXT1 },
	{ (unsigned long)D3DFMT_DXT3 },
	{ (unsigned long)D3DFMT_DXT5 },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_V8U8 },
	{ (unsigned long)NONE }
};

static s_bitmap_hardware_format bitmap_low_quality_hardware_formats[k_bitmap_format_count]=
{
	{ (unsigned long)D3DFMT_A8 },
	{ (unsigned long)D3DFMT_L8 },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_A8L8 },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_DXT1 },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_DXT1 },
	{ (unsigned long)D3DFMT_A4R4G4B4 },
	{ (unsigned long)D3DFMT_R5G6B5 },
	{ (unsigned long)D3DFMT_DXT5 },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_DXT1 },
	{ (unsigned long)D3DFMT_DXT3 },
	{ (unsigned long)D3DFMT_DXT5 },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_V8U8 },
	{ (unsigned long)NONE }
};

/* what the pixels of a bitmap tag are, which the device may not know: palettes are still there */
static s_bitmap_hardware_format bitmap_storage_formats[k_bitmap_format_count]=
{
	{ (unsigned long)D3DFMT_A8 },
	{ (unsigned long)D3DFMT_L8 },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_A8L8 },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_R5G6B5 },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_A1R5G5B5 },
	{ (unsigned long)D3DFMT_A4R4G4B4 },
	{ (unsigned long)D3DFMT_X8R8G8B8 },
	{ (unsigned long)D3DFMT_A8R8G8B8 },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_DXT1 },
	{ (unsigned long)D3DFMT_DXT3 },
	{ (unsigned long)D3DFMT_DXT5 },
	{ (unsigned long)D3DFMT_P8 },
	{ (unsigned long)D3DFMT_P8 },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)NONE },
	{ (unsigned long)D3DFMT_V8U8 },
	{ (unsigned long)NONE }
};

/* ---------- inline code */

inline void rasterizer_default_bitmaps_nothing(IDirect3D9 *d3d)
{
	/* the name is made up: the function is empty */
}

inline unsigned long align_down(unsigned long value, long alignment_bits)
{
	return value & (NONE << alignment_bits);
}

/* ---------- code */

bool rasterizer_bitmap_new(bitmap_data *bitmap)
{
	bool success= true;

	match_assert(THIS_FILE, 128, bitmap);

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
			match_unreachable(THIS_FILE, 169);
		}

		if (success)
		{
			match_assert(THIS_FILE, 174, bitmap->hardware_format != NULL);
		}
		else
		{
			match_assert(THIS_FILE, 178, bitmap->hardware_format == NULL);
			error(_error_silent, "### ERROR failed to create bitmap hardware format");
		}
	}

	return success;
}

unsigned long rasterizer_bitmap_format_to_hardware_format(short format, word flags, bool linear)
{
	unsigned long hardware_format;

	match_assert(THIS_FILE, 200, format>=0 && format<k_bitmap_format_count);

	if (g_low_quality_bitmaps && !linear)
	{
		hardware_format= bitmap_low_quality_hardware_formats[format].hardware_format;
	}
	else
	{
		hardware_format= bitmap_hardware_formats[format].hardware_format;
	}
	if (TEST_BIT(flags, _bitmap_format_v16u16_bit) && (format == _bitmap_format_x8r8g8b8 || format == _bitmap_format_a8r8g8b8))
	{
		hardware_format= D3DFMT_V16U16;
	}

	return hardware_format;
}

/* The name is a guess after the message "### ERROR loading from storage format". */
unsigned long rasterizer_bitmap_format_to_storage_format(short format, word flags, bool linear)
{
	unsigned long storage_format;

	match_assert(THIS_FILE, 230, format>=0 && format<k_bitmap_format_count);

	storage_format= bitmap_storage_formats[format].hardware_format;
	if (TEST_BIT(flags, _bitmap_format_v16u16_bit) && (format == _bitmap_format_x8r8g8b8 || format == _bitmap_format_a8r8g8b8))
	{
		storage_format= D3DFMT_V16U16;
	}

	return storage_format;
}

void rasterizer_bitmap_2d_changed_rect(bitmap_data *bitmap, rectangle2d const *rect, bool wait_until_idle)
{
	bool success= true;

	match_assert(THIS_FILE, 251, bitmap);
	match_assert(THIS_FILE, 252, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 253, bitmap->mipmap_count==0);

	long bytes_per_pixel= bitmap_format_get_bits_per_pixel(bitmap->format) / CHAR_BITS;
	RECT dest_rect;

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
		match_vassert(THIS_FILE, 280, false, "### ERROR uncompressed bitmap format does not have 1,2 or 4 bytes per pixel");
	}

	IDirect3DSurface9 *pSysMemSurface= NULL;
	IDirect3DSurface9 *hwSurface= NULL;
	long width= dest_rect.right - dest_rect.left;
	long height= dest_rect.bottom - dest_rect.top;
	D3DSURFACE_DESC9 TopLevelDesc;
	HRESULT result= ((IDirect3DTexture9 *)bitmap->hardware_format)->GetLevelDesc(0, &TopLevelDesc);

	RASTERIZER_DX9_CALL_STRING(((IDirect3DTexture9 *)bitmap->hardware_format)->GetSurfaceLevel(0, &hwSurface), "IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9*)bitmap->hardware_format, 0, &hwSurface)");

	D3DLOCKED_RECT d3d_locked_rect;

	if (TopLevelDesc.Pool == D3DPOOL_DEFAULT)
	{
		RASTERIZER_DX9_DEVICE_CALL("CreateOffscreenPlainSurface", CreateOffscreenPlainSurface(width, height, (D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(bitmap->format, 0, false), D3DPOOL_SYSTEMMEM, &pSysMemSurface, NULL));
		RASTERIZER_DX9_CALL_STRING(pSysMemSurface->LockRect(&d3d_locked_rect, NULL, 0), "IDirect3DSurface9_LockRect(pSysMemSurface, &d3d_locked_rect, NULL, 0)");
	}
	else
	{
		RASTERIZER_DX9_CALL_STRING(hwSurface->LockRect(&d3d_locked_rect, &dest_rect, 0), "IDirect3DSurface9_LockRect(hwSurface, &d3d_locked_rect, &dest_rect, 0)");
	}

	if (success && d3d_locked_rect.pBits)
	{
		long bitmap_width= bitmap_mipmap_get_width(bitmap, 0);
		long bitmap_height= bitmap_mipmap_get_height(bitmap, 0);
		long pitch= bitmap_mipmap_get_row_pitch(bitmap, 0);
		void *source= bitmap_mipmap_address(bitmap, 0);

		source= offset_pointer(source, dest_rect.top * pitch + dest_rect.left * bytes_per_pixel);

		void *dest= d3d_locked_rect.pBits;

		for (long row= 0; row < height; row++)
		{
			csmemcpy(dest, source, width * bytes_per_pixel);
			source= offset_pointer(source, pitch);
			dest= offset_pointer(dest, d3d_locked_rect.Pitch);
		}

		if (TopLevelDesc.Pool == D3DPOOL_DEFAULT)
		{
			RASTERIZER_DX9_CALL_STRING(pSysMemSurface->UnlockRect(), "IDirect3DSurface9_UnlockRect(pSysMemSurface)");
		}
		else
		{
			RASTERIZER_DX9_CALL_STRING(hwSurface->UnlockRect(), "IDirect3DSurface9_UnlockRect(hwSurface)");
		}
	}

	if (TopLevelDesc.Pool == D3DPOOL_DEFAULT)
	{
		RASTERIZER_DX9_DEVICE_CALL("UpdateSurface", UpdateSurface(pSysMemSurface, NULL, hwSurface, (POINT *)&dest_rect));
	}

	if (pSysMemSurface)
	{
		pSysMemSurface->Release();
		pSysMemSurface= NULL;
	}
	if (hwSurface)
	{
		hwSurface->Release();
		hwSurface= NULL;
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to change bitmap hardware format");
	}
}

void rasterizer_bitmap_changed(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 368, bitmap);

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
		match_vassert(THIS_FILE, 384, false, "### ERROR unsupported bitmap type");
	}

	rasterizer_profile_lock_end();
}

static void rasterizer_bitmap_2d_changed(bitmap_data *bitmap)
{
	bool success= true;

	match_assert(THIS_FILE, 517, bitmap);

	HRESULT result= S_OK;

	if (global_d3d_device && bitmap->base_address && bitmap->hardware_format)
	{
		short mipmap_index;
		D3DSURFACE_DESC9 TopLevelDesc;
		IDirect3DTexture9 *pSysMemTexture;

		result= ((IDirect3DTexture9 *)bitmap->hardware_format)->GetLevelDesc(0, &TopLevelDesc);
		bool formats_match= (unsigned long)TopLevelDesc.Format == rasterizer_bitmap_format_to_storage_format(bitmap->format, 0, false);

		if (TopLevelDesc.Pool == D3DPOOL_DEFAULT)
		{
			RASTERIZER_DX9_DEVICE_CALL("CreateTexture", CreateTexture(bitmap->width, bitmap->height, bitmap->mipmap_count + 1, 0, (D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(bitmap->format, 0, false), D3DPOOL_SYSTEMMEM, &pSysMemTexture, NULL));
		}
		else
		{
			pSysMemTexture= (IDirect3DTexture9 *)bitmap->hardware_format;
		}

		long bytes_per_block= 1;
		long block_width= 4;

		switch (bitmap->format)
		{
		case _bitmap_format_dxt1:
			bytes_per_block= 8;
			break;
		case _bitmap_format_dxt3:
			bytes_per_block= 16;
			break;
		case _bitmap_format_dxt5:
			bytes_per_block= 16;
			break;
		default:
			bytes_per_block= bitmap_format_get_bits_per_pixel(bitmap->format) / CHAR_BITS;
			block_width= 1;
		}

		for (mipmap_index= 0; success && mipmap_index <= bitmap->mipmap_count; mipmap_index++)
		{
			result= S_OK;
			IDirect3DSurface9 *pSurfaceLevel= NULL;

			result= pSysMemTexture->GetSurfaceLevel(mipmap_index, &pSurfaceLevel);
			if (FAILED(result))
			{
				success= false;
			}

			RECT mipDimensions;

			mipDimensions.left= mipDimensions.top= 0;
			mipDimensions.right= bitmap_mipmap_get_width(bitmap, mipmap_index);
			mipDimensions.bottom= bitmap_mipmap_get_height(bitmap, mipmap_index);

			if (formats_match)
			{
				D3DLOCKED_RECT theRect;

				result= pSurfaceLevel->LockRect(&theRect, NULL, D3DLOCK_NOSYSLOCK);
				csmemcpy(theRect.pBits, bitmap_mipmap_address(bitmap, mipmap_index), bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index));
				result= pSurfaceLevel->UnlockRect();
			}
			else
			{
				result= D3DXLoadSurfaceFromMemory(pSurfaceLevel, NULL, NULL, bitmap_mipmap_address(bitmap, mipmap_index), (D3DFORMAT)rasterizer_bitmap_format_to_storage_format(bitmap->format, 0, false), bitmap_mipmap_get_width(bitmap, mipmap_index) / block_width * bytes_per_block, NULL, &mipDimensions, D3DX_FILTER_LINEAR, 0);
			}
			if (FAILED(result))
			{
				success= false;
			}

			if (pSurfaceLevel)
			{
				pSurfaceLevel->Release();
				pSurfaceLevel= NULL;
			}

			if (!success)
			{
				error(_error_silent, "### ERROR loading from storage format");
			}
		}

		if (TopLevelDesc.Pool == D3DPOOL_DEFAULT)
		{
			RASTERIZER_DX9_DEVICE_CALL("UpdateTexture", UpdateTexture(pSysMemTexture, (IDirect3DBaseTexture9 *)bitmap->hardware_format));
			if (pSysMemTexture)
			{
				pSysMemTexture->Release();
				pSysMemTexture= NULL;
			}
		}

		((IDirect3DTexture9 *)bitmap->hardware_format)->AddDirtyRect(NULL);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to change bitmap hardware format");
	}
}

static void rasterizer_bitmap_3d_changed(bitmap_data *bitmap)
{
	bool success= true;

	match_assert(THIS_FILE, 620, bitmap);

	if (global_d3d_device && bitmap->base_address && bitmap->hardware_format)
	{
		short mipmap_index;
		IDirect3DVolumeTexture9 *pSysMemTexture;
		D3DVOLUME_DESC9 TopLevelDesc;
		HRESULT result= ((IDirect3DVolumeTexture9 *)bitmap->hardware_format)->GetLevelDesc(0, &TopLevelDesc);
		bool formats_match= (unsigned long)TopLevelDesc.Format == rasterizer_bitmap_format_to_storage_format(bitmap->format, 0, false);

		if (TopLevelDesc.Pool == D3DPOOL_DEFAULT)
		{
			RASTERIZER_DX9_DEVICE_CALL("CreateVolumeTexture", CreateVolumeTexture(bitmap->width, bitmap->height, bitmap->depth, bitmap->mipmap_count + 1, 0, (D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(bitmap->format, 0, false), D3DPOOL_SYSTEMMEM, &pSysMemTexture, NULL));
		}
		else
		{
			pSysMemTexture= (IDirect3DVolumeTexture9 *)bitmap->hardware_format;
		}

		long bytes_per_block= 1;
		long block_width= 4;

		switch (bitmap->format)
		{
		case _bitmap_format_dxt1:
			bytes_per_block= 8;
			break;
		case _bitmap_format_dxt3:
			bytes_per_block= 16;
			break;
		case _bitmap_format_dxt5:
			bytes_per_block= 16;
			break;
		default:
			bytes_per_block= bitmap_format_get_bits_per_pixel(bitmap->format) / CHAR_BITS;
			block_width= 1;
		}

		for (mipmap_index= 0; success && mipmap_index <= bitmap->mipmap_count; mipmap_index++)
		{
			result= S_OK;
			IDirect3DVolume9 *pSurfaceLevel= NULL;

			result= pSysMemTexture->GetVolumeLevel(mipmap_index, &pSurfaceLevel);
			if (FAILED(result))
			{
				success= false;
			}

			D3DBOX mipDimensions;

			mipDimensions.Left= mipDimensions.Top= mipDimensions.Front= 0;
			mipDimensions.Right= bitmap_mipmap_get_width(bitmap, mipmap_index);
			mipDimensions.Bottom= bitmap_mipmap_get_height(bitmap, mipmap_index);
			mipDimensions.Back= bitmap_mipmap_get_depth(bitmap, mipmap_index);

			if (formats_match)
			{
				D3DLOCKED_BOX theBox;

				result= pSurfaceLevel->LockBox(&theBox, NULL, D3DLOCK_NOSYSLOCK);
				csmemcpy(theBox.pBits, bitmap_mipmap_address(bitmap, mipmap_index), bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index));
				result= pSurfaceLevel->UnlockBox();
			}
			else
			{
				result= D3DXLoadVolumeFromMemory(pSurfaceLevel, NULL, NULL, bitmap_mipmap_address(bitmap, mipmap_index), (D3DFORMAT)rasterizer_bitmap_format_to_storage_format(bitmap->format, 0, false), bitmap_mipmap_get_width(bitmap, mipmap_index) / block_width * bytes_per_block, (bitmap_mipmap_get_width(bitmap, mipmap_index) / block_width) * (bitmap_mipmap_get_height(bitmap, mipmap_index) / block_width) * bytes_per_block, NULL, &mipDimensions, D3DX_FILTER_LINEAR, 0);
			}
			if (FAILED(result))
			{
				success= false;
			}

			if (pSurfaceLevel)
			{
				pSurfaceLevel->Release();
				pSurfaceLevel= NULL;
			}

			if (!success)
			{
				error(_error_silent, "### ERROR loading from storage format");
			}
		}

		if (TopLevelDesc.Pool == D3DPOOL_DEFAULT)
		{
			RASTERIZER_DX9_DEVICE_CALL("UpdateTexture", UpdateTexture(pSysMemTexture, (IDirect3DBaseTexture9 *)bitmap->hardware_format));
			if (pSysMemTexture)
			{
				pSysMemTexture->Release();
				pSysMemTexture= NULL;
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

	match_assert(THIS_FILE, 724, bitmap);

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
		IDirect3DCubeTexture9 *pSysMemTexture;
		D3DSURFACE_DESC9 TopLevelDesc;
		HRESULT result= ((IDirect3DCubeTexture9 *)bitmap->hardware_format)->GetLevelDesc(0, &TopLevelDesc);
		bool formats_match= rasterizer_bitmap_format_to_hardware_format(bitmap->format, 0, false) == rasterizer_bitmap_format_to_storage_format(bitmap->format, 0, false);

		if (TopLevelDesc.Pool == D3DPOOL_DEFAULT)
		{
			RASTERIZER_DX9_DEVICE_CALL("CreateCubeTexture", CreateCubeTexture(bitmap->width, bitmap->mipmap_count + 1, 0, (D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(bitmap->format, 0, false), D3DPOOL_SYSTEMMEM, &pSysMemTexture, NULL));
		}
		else
		{
			pSysMemTexture= (IDirect3DCubeTexture9 *)bitmap->hardware_format;
		}

		long bytes_per_block= 1;
		long block_width= 4;

		switch (bitmap->format)
		{
		case _bitmap_format_dxt1:
			bytes_per_block= 8;
			break;
		case _bitmap_format_dxt3:
			bytes_per_block= 16;
			break;
		case _bitmap_format_dxt5:
			bytes_per_block= 16;
			break;
		default:
			bytes_per_block= bitmap_format_get_bits_per_pixel(bitmap->format) / CHAR_BITS;
			block_width= 1;
		}

		for (mipmap_index= 0; success && mipmap_index <= bitmap->mipmap_count; mipmap_index++)
		{
			short face_index;

			for (face_index= 0; success && face_index < k_cube_map_faces_count; face_index++)
			{
				IDirect3DSurface9 *pSurfaceLevel= NULL;

				result= pSysMemTexture->GetCubeMapSurface((D3DCUBEMAP_FACES)face_mapping_table[face_index], mipmap_index, &pSurfaceLevel);
				if (FAILED(result))
				{
					success= false;
				}

				RECT mipDimensions;

				mipDimensions.left= mipDimensions.top= 0;
				mipDimensions.right= bitmap_mipmap_get_width(bitmap, mipmap_index);
				mipDimensions.bottom= bitmap_mipmap_get_width(bitmap, mipmap_index);

				if (formats_match)
				{
					D3DLOCKED_RECT theRect;

					result= pSurfaceLevel->LockRect(&theRect, NULL, D3DLOCK_NOSYSLOCK);
					csmemcpy(theRect.pBits, bitmap_cube_map_address(bitmap, 0, 0, face_index, mipmap_index), bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index) / k_cube_map_faces_count);
					result= pSurfaceLevel->UnlockRect();
				}
				else
				{
					result= D3DXLoadSurfaceFromMemory(pSurfaceLevel, NULL, NULL, bitmap_cube_map_address(bitmap, 0, 0, face_index, mipmap_index), (D3DFORMAT)rasterizer_bitmap_format_to_storage_format(bitmap->format, 0, false), bitmap_mipmap_get_width(bitmap, mipmap_index) / block_width * bytes_per_block, NULL, &mipDimensions, D3DX_FILTER_LINEAR, 0);
				}
				if (FAILED(result))
				{
					success= false;
				}

				if (pSurfaceLevel)
				{
					pSurfaceLevel->Release();
					pSurfaceLevel= NULL;
				}

				if (!success)
				{
					error(_error_silent, "### ERROR loading from storage format");
				}
			}
		}

		if (TopLevelDesc.Pool == D3DPOOL_DEFAULT)
		{
			RASTERIZER_DX9_DEVICE_CALL("UpdateTexture", UpdateTexture(pSysMemTexture, (IDirect3DBaseTexture9 *)bitmap->hardware_format));
			if (pSysMemTexture)
			{
				pSysMemTexture->Release();
				pSysMemTexture= NULL;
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

	match_assert(THIS_FILE, 831, global_d3d_device);

	IDirect3D9 *d3d;

	RASTERIZER_DX9_CALL(global_d3d_device->GetDirect3D(&d3d));
	if (success)
	{
		rasterizer_default_bitmaps_nothing(d3d);
		if (d3d)
		{
			d3d->Release();
			d3d= NULL;
		}
	}

	return success;
}

void rasterizer_default_bitmaps_dispose(void)
{
}

void rasterizer_bitmap_delete(bitmap_data *bitmap)
{
	if (bitmap && bitmap->hardware_format)
	{
		rasterizer_deallocate_texture(bitmap->hardware_format);
		bitmap->hardware_format= NULL;
	}
}

bool rasterizer_build_fake_bitmap_from_texture(void const *void_texture, bitmap_data *bitmap)
{
	bool success= true;
	IDirect3DTexture9 *source_texture= (IDirect3DTexture9 *)void_texture;
	D3DSURFACE_DESC9 desc;
	long format;
	bool is_linear;

	match_assert(THIS_FILE, 873, void_texture);
	match_assert(THIS_FILE, 874, bitmap);

	source_texture->GetLevelDesc(0, &desc);
	csmemset(bitmap, 0, sizeof(bitmap_data));
	bitmap->signature= k_bitmap_signature;
	bitmap->width= (short)desc.Width;
	bitmap->height= (short)desc.Height;
	bitmap->depth= 1;
	bitmap->type= _bitmap_type_2d;

	rasterizer_get_bitmap_type_from_texture_format(desc.Format, false, &format, &is_linear);
	if (format == NONE)
	{
		success= false;
	}
	else
	{
		D3DLOCKED_RECT rect;

		bitmap->format= (short)format;
		if (!is_linear)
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
		source_texture->LockRect(0, &rect, NULL, D3DLOCK_READONLY);
		bitmap->base_address= rect.pBits;
		bitmap->pixels_size[_texture_size_standard]= bitmap_get_pixel_data_size(bitmap);
	}

	return success;
}

/* New in 2007: the texture stays locked as long as the bitmap is used. The name is made up. */
bool rasterizer_release_fake_bitmap(void *void_texture, bitmap_data *bitmap)
{
	IDirect3DTexture9 *source_texture= (IDirect3DTexture9 *)void_texture;

	source_texture->UnlockRect(0);
	bitmap->base_address= NULL;

	return true;
}

bool rasterizer_palette_new(long palette_type, unsigned long const *palette_data, void **hardware_palette)
{
	bool success= true;

	success= rasterizer_allocate_palette(hardware_palette);
	if (success)
	{
		csmemcpy(*hardware_palette, palette_data, rasterizer_palette_type_get_data_size(palette_type));
	}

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
	match_assert(THIS_FILE, 979, bitmap_format);
	match_assert(THIS_FILE, 980, bitmap_linear);

	*bitmap_linear= true;
	if (texture_format == D3DFMT_DXT1 || texture_format == D3DFMT_DXT2 || texture_format == D3DFMT_DXT4)
	{
		*bitmap_linear= false;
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
	}
}

void *rasterizer_texture_lock(bitmap_data *bitmap, e_rasterizer_texture_lock lock_type, long *pitch)
{
	void *pixels= NULL;
	IDirect3DTexture9 *texture= (IDirect3DTexture9 *)texture_cache_bitmap_high_resolution_load(bitmap);

	if (texture)
	{
		bool success= true;
		D3DLOCKED_RECT d3d_locked_rect;
		DWORD flags= 0;

		RASTERIZER_DX9_CALL(texture->LockRect(0, &d3d_locked_rect, NULL, flags));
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
	IDirect3DTexture9 *texture= (IDirect3DTexture9 *)texture_cache_bitmap_high_resolution_load(bitmap);

	if (texture)
	{
		bool success= true;

		RASTERIZER_DX9_CALL(texture->UnlockRect(0));
	}
}
