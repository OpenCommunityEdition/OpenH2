#ifndef __INPUT_DX9_MOUSE_CURSOR_H__
#define __INPUT_DX9_MOUSE_CURSOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_cursor_bitmaps = 4
};

/* ---------- forward declarations */

struct IDirect3DSurface9;
struct IDirect3DTexture9;

/* ---------- types */

struct mouse_cursor_definition
{
	tag_block mouse_cursor_bitmaps;                 /* tag_reference */
	real frame_rate;
};

/* ---------- classes */

/* The mouse pointer of Direct3D, each of its bitmaps may be an animation. The names of the class and its members are ours. */
class c_dx9_mouse_cursor
{
public:
	c_dx9_mouse_cursor() :
		m_bitmap_index(0),
		m_frame_rate(0.0f),
		m_definition(NULL)
	{
		csmemset(m_bitmaps, 0, sizeof(m_bitmaps));
	}

	~c_dx9_mouse_cursor()
	{
		dispose_bitmaps();
	}

	void show(bool visible);
	void set_bitmap(long bitmap_index);
	void update(long bitmap_index, real dt);
	void set_definition(mouse_cursor_definition *cursor_definition);

private:
	void dispose_bitmaps();

	struct s_cursor_bitmap
	{
		IDirect3DTexture9 **textures;
		IDirect3DSurface9 **surfaces;
		long hotspot_x;
		long hotspot_y;
		real frame_time;
		short frame_index;
		short frame_count;
	};

	long m_bitmap_index;
	s_cursor_bitmap m_bitmaps[k_maximum_cursor_bitmaps];
	real m_frame_rate;
	mouse_cursor_definition *m_definition;
};

#endif // __INPUT_DX9_MOUSE_CURSOR_H__
