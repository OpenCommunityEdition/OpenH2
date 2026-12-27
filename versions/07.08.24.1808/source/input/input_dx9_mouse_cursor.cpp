/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "input/input_dx9_mouse_cursor.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "tag_files/tag_files.h"

#ifdef TAG_BUILD
#include <new>
#endif

/* ---------- constants */

#define THIS_FILE "..\\input\\input_dx9_mouse_cursor.cpp"

/* ---------- prototypes */

/* of the library d3dx9, for which there is no header here */
extern "C"
{
	HRESULT WINAPI D3DXCreateTexture(IDirect3DDevice9 *device, UINT width, UINT height, UINT mip_levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9 **texture);
	HRESULT WINAPI D3DXLoadSurfaceFromMemory(IDirect3DSurface9 *destination, PALETTEENTRY const *destination_palette, RECT const *destination_rect, void const *source, D3DFORMAT source_format, UINT source_pitch, PALETTEENTRY const *source_palette, RECT const *source_rect, DWORD filter, D3DCOLOR color_key);
}

/* ---------- public code */

void c_dx9_mouse_cursor::show(bool visible)
{
	SetCursor(NULL);
	global_d3d_device->ShowCursor(visible);
}

void c_dx9_mouse_cursor::set_bitmap(long bitmap_index)
{
	match_assert(THIS_FILE, 20, bitmap_index<k_maximum_cursor_bitmaps);

	if (!m_bitmaps || !m_bitmaps[bitmap_index].surfaces)
	{
		return;
	}

	short frame_index = m_bitmaps[bitmap_index].frame_index;

	global_d3d_device->SetCursorProperties(m_bitmaps[bitmap_index].hotspot_x, m_bitmaps[bitmap_index].hotspot_y, m_bitmaps[bitmap_index].surfaces[frame_index]);
	m_bitmap_index = bitmap_index;
}

void c_dx9_mouse_cursor::update(long bitmap_index, real dt)
{
	m_bitmaps[bitmap_index].frame_time += dt * m_frame_rate;

	short frame_index = (short)m_bitmaps[bitmap_index].frame_time;

	if (frame_index >= m_bitmaps[bitmap_index].frame_count)
	{
		frame_index = 0;
		m_bitmaps[bitmap_index].frame_time = 0.0f;
	}

	m_bitmaps[bitmap_index].frame_index = frame_index;
}

void c_dx9_mouse_cursor::dispose_bitmaps()
{
	for (long bitmap_index = 0; bitmap_index < k_maximum_cursor_bitmaps; bitmap_index++)
	{
		if (m_bitmaps[bitmap_index].surfaces && m_bitmaps[bitmap_index].textures)
		{
			for (long frame_index = 0; frame_index < m_bitmaps[bitmap_index].frame_count; frame_index++)
			{
				if (m_bitmaps[bitmap_index].surfaces[frame_index])
				{
					m_bitmaps[bitmap_index].surfaces[frame_index]->Release();
					m_bitmaps[bitmap_index].surfaces[frame_index] = NULL;
				}

				if (m_bitmaps[bitmap_index].textures[frame_index])
				{
					m_bitmaps[bitmap_index].textures[frame_index]->Release();
					m_bitmaps[bitmap_index].textures[frame_index] = NULL;
				}
			}

			delete[] m_bitmaps[bitmap_index].surfaces;
			m_bitmaps[bitmap_index].surfaces = NULL;
			delete[] m_bitmaps[bitmap_index].textures;
			m_bitmaps[bitmap_index].textures = NULL;
		}
	}
}

void c_dx9_mouse_cursor::set_definition(mouse_cursor_definition *cursor_definition)
{
	if (!cursor_definition)
	{
		m_frame_rate = 0.0f;
		csmemset(m_bitmaps, 0, sizeof(m_bitmaps));
		return;
	}

	if (cursor_definition == m_definition)
	{
		return;
	}

	match_assert(THIS_FILE, 105, cursor_definition->mouse_cursor_bitmaps.count <= k_maximum_cursor_bitmaps);

	dispose_bitmaps();
	m_frame_rate = cursor_definition->frame_rate;
	m_definition = cursor_definition;

	for (long cursor_index = 0; cursor_index < cursor_definition->mouse_cursor_bitmaps.count; cursor_index++)
	{
		match_assert(THIS_FILE, 119, cursor_index<k_maximum_cursor_bitmaps);

		tag_reference *cursor_bitmap = TAG_BLOCK_GET_ELEMENT(&cursor_definition->mouse_cursor_bitmaps, cursor_index, struct tag_reference);

		if (cursor_bitmap->index != NONE)
		{
			bitmap_group *local_bitmap_group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, cursor_bitmap->index);

			if (local_bitmap_group)
			{
				long frame_count = local_bitmap_group->bitmaps.count;

				m_bitmaps[cursor_index].frame_count = (short)frame_count;
				m_bitmaps[cursor_index].frame_time = 0.0f;
				m_bitmaps[cursor_index].frame_index = 0;
				m_bitmaps[cursor_index].hotspot_x = 0;
				m_bitmaps[cursor_index].hotspot_y = 0;
				m_bitmaps[cursor_index].textures = new IDirect3DTexture9 *[frame_count];
				m_bitmaps[cursor_index].surfaces = new IDirect3DSurface9 *[frame_count];

				for (long frame_index = 0; frame_index < frame_count; frame_index++)
				{
					bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 146, local_bitmap_group)->bitmaps, frame_index, bitmap_data);

					if (bitmap)
					{
						HRESULT hr;
						IDirect3DTexture9 *pTexture = NULL;
						IDirect3DSurface9 *pSurface = NULL;
						RECT source_rect;

#ifndef TAG_BUILD
						/* only the game does this; what for is not known */
						bitmap->base_address = NULL;
						bitmap->hardware_format = NULL;
						bitmap->usage = _bitmap_cache_usage_environment_lightmap;
#endif

						/* the name of this flag is not in the program */
						SET_FLAG(bitmap->more_flags, 1, false);
						texture_cache_bitmap_load(bitmap, 0.0f);

						hr = D3DXCreateTexture(global_d3d_device, bitmap->width, bitmap->height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &pTexture);
						match_assert(THIS_FILE, 180, SUCCEEDED(hr));
						match_assert(THIS_FILE, 181, pTexture);

						hr = pTexture->GetSurfaceLevel(0, &pSurface);
						match_assert(THIS_FILE, 186, SUCCEEDED(hr));

						source_rect.top = 0;
						source_rect.bottom = bitmap->height;
						source_rect.left = 0;
						source_rect.right = bitmap->width;

						hr = D3DXLoadSurfaceFromMemory(
							pSurface,
							NULL,
							NULL,
							bitmap_mipmap_address(bitmap, 0),
							D3DFMT_A8R8G8B8,
							bitmap_mipmap_get_row_pitch(bitmap, 0),
							NULL,
							&source_rect,
							1,
							0xff000000);
						match_assert(THIS_FILE, 208, SUCCEEDED(hr));

						m_bitmaps[cursor_index].textures[frame_index] = pTexture;
						m_bitmaps[cursor_index].surfaces[frame_index] = pSurface;
					}
				}
			}
		}
	}
}
