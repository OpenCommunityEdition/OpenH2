#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "input/input_dx9_mouse_cursor.h"
#include "tag_files/tag_files.h"

#undef memset
extern "C" void *memset(void *, int, size_t);

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\input\\input_dx9_mouse_cursor.cpp"

void c_dx9_mouse_cursor::show(bool visible)
{
}

void c_dx9_mouse_cursor::set_bitmap(long bitmap_index)
{
	m_bitmap_index = bitmap_index;
}

void c_dx9_mouse_cursor::dispose_bitmaps()
{
}

void c_dx9_mouse_cursor::set_definition(mouse_cursor_definition *cursor_definition)
{
	if (!cursor_definition)
	{
		m_frame_rate = 0.0f;
		memset(m_bitmaps, 0, sizeof(m_bitmaps));
		return;
	}

	if (cursor_definition == m_definition)
	{
		return;
	}

	match_assert(THIS_FILE, 58, cursor_definition->mouse_cursor_bitmaps.count <= k_maximum_cursor_bitmaps);

	dispose_bitmaps();
	m_frame_rate = cursor_definition->frame_rate;
	m_definition = cursor_definition;

	for (long cursor_index = 0; cursor_index < cursor_definition->mouse_cursor_bitmaps.count; cursor_index++)
	{
		match_assert(THIS_FILE, 72, cursor_index<k_maximum_cursor_bitmaps);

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
			}
		}
	}
}
