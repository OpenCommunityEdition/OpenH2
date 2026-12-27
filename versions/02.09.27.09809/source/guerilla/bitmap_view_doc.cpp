/* ---------- headers */

#include "stdafx.h"
#include "guerilla/bitmap_view_doc.h"
#include "cseries/cseries.h"
#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_tags.h"
#include "tool/tags_interface.h"

/* ---------- structures */

struct bitmap_view_dib_information
{
	BITMAPINFOHEADER header;
	DWORD channel_masks[3];
};

/* ---------- message map */

IMPLEMENT_DYNCREATE(bitmap_view_doc, CDocument)

BEGIN_MESSAGE_MAP(bitmap_view_doc, CDocument)
END_MESSAGE_MAP()

/* ---------- code */

bool c_bitmap_doc_plate::load(char const *name)
{
	bool success; // the original does not set it when the tag cannot be loaded

	bitmaps[0].RemoveAll();
	bitmaps[1].RemoveAll();
	bitmap_bits[0].RemoveAll();
	bitmap_bits[1].RemoveAll();

	long tag_index = tag_load(BITMAP_GROUP_TAG, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_orphan_bit));

	if (tag_index != NONE)
	{
		bitmap_group* group = (bitmap_group*)tag_get(BITMAP_GROUP_TAG, tag_index);

		bitmaps[0].SetSize(group->bitmaps.count);
		bitmaps[1].SetSize(group->bitmaps.count);
		bitmap_bits[0].SetSize(group->bitmaps.count);
		bitmap_bits[1].SetSize(group->bitmaps.count);

		for (int bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
		{
			for (int plate_index = 0; plate_index < NUMBER_OF_BITMAP_VIEW_PLATES; plate_index++)
			{
				bitmap_data* bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);
				bitmap_data* plate = extract_build_debug_plate(bitmap, plate_index != 0, true, true, group->flags);

				{
					long width = plate->width;
					long height = plate->depth * plate->height;
					bitmap_view_dib_information information =
					{
						{ sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_BITFIELDS, 0, 0, 0, 0, 0 },
						{ 0xff0000, 0xff00, 0xff }
					};
					HDC dc = GetDC(NULL);
					void* bits = NULL;

					bitmaps[plate_index][bitmap_index].Attach(CreateDIBSection(dc, (BITMAPINFO*)&information, DIB_RGB_COLORS, &bits, NULL, 0));
					ReleaseDC(NULL, dc);

					if (bits)
					{
						csmemcpy(bits, plate->base_address, bitmap_get_pixel_data_size(plate));
					}

					bitmap_bits[plate_index][bitmap_index] = bits;
				}

				bitmap_delete(plate);
			}
		}

		tag_unload(tag_index);
		success = true;
	}

	return success;
}

bitmap_view_doc::bitmap_view_doc()
{
	maximum_bitmap_count = 0;
}

bitmap_view_doc::~bitmap_view_doc()
{
	for (int plate_index = 0; plate_index < tag_indices.GetSize(); plate_index++)
	{
		tags_interface::tag_remove_notify_callback(tag_indices[plate_index], tag_changed, this);
		tags_interface::tag_close_weak(tag_indices[plate_index]);
	}
}

void bitmap_view_doc::reload_tag(long tag_index)
{
	int plate_index;

	for (plate_index = 0; plate_index < tag_indices.GetSize(); plate_index++)
	{
		long plate_tag_index = tag_indices[plate_index];

		if (plate_tag_index == tag_index)
		{
			plates[plate_index].load(tag_get_name(plate_tag_index));
		}
	}

	maximum_bitmap_count = 0;
	for (plate_index = 0; plate_index < tag_indices.GetSize(); plate_index++)
	{
		maximum_bitmap_count = max(maximum_bitmap_count, plates[plate_index].bitmaps[0].GetSize());
	}

	UpdateAllViews(NULL);
}

void bitmap_view_doc::tag_changed(void *user_data, long tag_index, long message)
{
	if (message == 1)
	{
		((bitmap_view_doc*)user_data)->reload_tag(tag_index);
	}
}

bool bitmap_view_doc::add_tag(unsigned long group_tag, char const *name)
{
	int plate_index = plates.GetSize();

	plates.SetSize(plate_index + 1);
	tag_indices.SetSize(plate_index + 1);
	tag_indices[plate_index] = tags_interface::tag_open_weak(BITMAP_GROUP_TAG, name);
	tags_interface::tag_add_notify_callback(tag_indices[plate_index], tag_changed, this);

	bool success = plates[plate_index].load(name);

	if (success)
	{
		maximum_bitmap_count = max(maximum_bitmap_count, plates[plate_index].bitmaps[0].GetSize());
	}

	return success;
}

BOOL bitmap_view_doc::OnOpenDocument(LPCTSTR path_name)
{
	return add_tag(BITMAP_GROUP_TAG, path_name);
}
