/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/xbox/rasterizer_xbox_bink.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"

#include <xtl.h>

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_bink.cpp"

/* ---------- public code */

void const *rasterizer_bink_allocate_frame(long width, long height, long format, void *texture_header_memory, long texture_header_memory_size, void *(*allocator)(unsigned long size, unsigned long alignment), unsigned long *out_frame_memory_size, void const **out_frame_memory_address)
{
	unsigned long frame_memory_size= rasterizer_xbox_bitmap_size_get_pixel_data_size((short)width, (short)height, 1, _bitmap_type_2d, (short)format, true, 0);
	IDirect3DBaseTexture8 *frame_texture;
	void *frame_memory;

	match_assert(THIS_FILE, 35, texture_header_memory);
	match_assert(THIS_FILE, 36, texture_header_memory_size>=sizeof(IDirect3DBaseTexture8));

	frame_texture= (IDirect3DBaseTexture8 *)texture_header_memory;

	match_assert(THIS_FILE, 40, allocator);

	frame_memory= allocator(frame_memory_size, D3DTEXTURE_ALIGNMENT);
	if (frame_texture && frame_memory)
	{
		unsigned long hardware_format= rasterizer_bitmap_format_to_hardware_format((short)format, 0, true);

		frame_texture->Common= D3DCOMMON_TYPE_TEXTURE | 1;
		frame_texture->Data= 0;
		frame_texture->Lock= 0;
		frame_texture->Size= (width - 1) | ((height - 1) << D3DSIZE_HEIGHT_SHIFT) | ((width * sizeof(unsigned long) / D3DTEXTURE_PITCH_ALIGNMENT - 1) << D3DSIZE_PITCH_SHIFT);
		frame_texture->Format= (hardware_format << D3DFORMAT_FORMAT_SHIFT) | (D3DFORMAT_DMACHANNEL_A | D3DFORMAT_BORDERSOURCE_COLOR | (2 << D3DFORMAT_DIMENSION_SHIFT)) | (1 << D3DFORMAT_MIPMAP_SHIFT);
		IDirect3DBaseTexture8_Register(frame_texture, frame_memory);
	}
	else
	{
		error(_error_silent, "rasterizer_bink_allocate_frame: failed to allocate memory!");
		frame_texture= NULL;
		frame_memory= NULL;
	}

	match_assert(THIS_FILE, 75, out_frame_memory_size);
	match_assert(THIS_FILE, 76, out_frame_memory_address);

	*out_frame_memory_size= frame_memory_size;
	*out_frame_memory_address= frame_memory;

	return frame_texture;
}

void rasterizer_bink_deallocate_frame(void const *frame_texture)
{
}

void *rasterizer_bink_lock_frame(void const *frame_texture, long *out_pitch_bytes)
{
	void *locked_bits= NULL;
	bool success= true;

	match_assert(THIS_FILE, 96, frame_texture);
	match_assert(THIS_FILE, 97, out_pitch_bytes);

	rasterizer_profile_lock_begin(_rasterizer_lock_bink);
	{
		D3DLOCKED_RECT d3d_locked_rect;

		RASTERIZER_XBOX_CALL_STRING(108, IDirect3DTexture8_LockRect((IDirect3DTexture8 *)frame_texture, 0, &d3d_locked_rect, NULL, 0),
			"IDirect3DTexture8_LockRect( (IDirect3DTexture8*)frame_texture, 0, &d3d_locked_rect, NULL, 0)");

		if (success)
		{
			locked_bits= d3d_locked_rect.pBits;
			*out_pitch_bytes= d3d_locked_rect.Pitch;
		}
	}
	rasterizer_profile_lock_end();

	return locked_bits;
}

void rasterizer_bink_unlock_frame(void const *frame_texture)
{
	bool success= true;

	match_assert(THIS_FILE, 127, frame_texture);

	RASTERIZER_XBOX_CALL(128, IDirect3DTexture8_UnlockRect((IDirect3DTexture8 *)frame_texture, 0));
}
