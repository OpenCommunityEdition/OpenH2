/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/bitmap_view_doc.h"
#include "cseries/cseries.h"
#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_tags.h"
#include "tool/tags_interface.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\bitmap_view_doc.cpp";

#define SOURCE_FILE ".\\bitmap_view_doc.cpp"

/* ---------- structures */

struct bitmap_view_dib_information
{
	BITMAPINFOHEADER header;
	DWORD channel_masks[3];
};

/* ---------- code */

bool c_bitmap_doc_plate::load(wchar_t const *name)
{
	bitmaps[0].RemoveAll();
	bitmaps[1].RemoveAll();
	bitmap_bits[0].RemoveAll();
	bitmap_bits[1].RemoveAll();

	bool success = false;
	char bitmap_path_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, name, NONE, bitmap_path_char, sizeof(bitmap_path_char), NULL, NULL))
	{
		match_assert(SOURCE_FILE, 36, false);
	}

	long tag_index = tag_load(BITMAP_GROUP_TAG, bitmap_path_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_orphan_bit));

	if (tag_index != NONE)
	{
		struct bitmap_group* bitmap_group = (struct bitmap_group*)tag_get(BITMAP_GROUP_TAG, tag_index);

		bitmaps[0].SetSize(bitmap_group->bitmaps.count);
		bitmaps[1].SetSize(bitmap_group->bitmaps.count);
		bitmap_bits[0].SetSize(bitmap_group->bitmaps.count);
		bitmap_bits[1].SetSize(bitmap_group->bitmaps.count);

		for (int bitmap_index = 0; bitmap_index < bitmap_group->bitmaps.count; bitmap_index++)
		{
			for (int plate_index = 0; plate_index < NUMBER_OF_BITMAP_VIEW_PLATES; plate_index++)
			{
				bitmap_data* bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(SOURCE_FILE, 54, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
				bitmap_data* plate = extract_build_debug_plate(bitmap, plate_index != 0, true, true, bitmap_group->flags);
				bitmap_view_dib_information bmi;

				bmi.header.biSize = sizeof(BITMAPINFOHEADER);
				bmi.header.biWidth = plate->width;
				bmi.header.biHeight = -plate->height * plate->depth;
				bmi.header.biPlanes = 1;
				bmi.header.biBitCount = 32;
				bmi.header.biCompression = BI_BITFIELDS;
				bmi.header.biSizeImage = 0;
				bmi.header.biXPelsPerMeter = 0;
				bmi.header.biYPelsPerMeter = 0;
				bmi.header.biClrUsed = 0;
				bmi.header.biClrImportant = 0;
				bmi.channel_masks[0] = 0xff0000;
				bmi.channel_masks[1] = 0xff00;
				bmi.channel_masks[2] = 0xff;

				HDC dc = GetDC(NULL);
				void* bits = NULL;

				bitmaps[plate_index][bitmap_index].Attach(CreateDIBSection(dc, (BITMAPINFO*)&bmi, DIB_RGB_COLORS, &bits, NULL, 0));
				ReleaseDC(NULL, dc);

				if (bits)
				{
					csmemcpy(bits, plate->base_address, bitmap_get_pixel_data_size(plate));
				}

				bitmap_bits[plate_index][bitmap_index] = bits;
				bitmap_delete(plate);
			}
		}

		tag_unload(tag_index);
		success = true;
	}

	return success;
}

/* ---------- message map */

#define new match_debug_new(106)
IMPLEMENT_DYNCREATE(bitmap_view_doc, CDocument)
#undef new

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

BEGIN_MESSAGE_MAP(bitmap_view_doc, CDocument)
END_MESSAGE_MAP()

void bitmap_view_doc::AssertValid() const
{
	CDocument::AssertValid();
}

void bitmap_view_doc::Dump(CDumpContext& dump_context) const
{
	CDocument::Dump(dump_context);
}

void bitmap_view_doc::Serialize(CArchive& archive)
{
	if (archive.IsStoring())
	{
	}
	else
	{
	}
}

bool bitmap_view_doc::add_tag(unsigned long group_tag, wchar_t const *name)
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
	BOOL success = add_tag(BITMAP_GROUP_TAG, c_string_converter(path_name).get_wide());

	return success;
}

void bitmap_view_doc::tag_changed(void *user_data, long tag_index, long message)
{
	if (message == 1)
	{
		((bitmap_view_doc*)user_data)->reload_tag(tag_index);
	}
}

void bitmap_view_doc::reload_tag(long tag_index)
{
	for (int plate_index = 0; plate_index < tag_indices.GetSize(); plate_index++)
	{
		long plate_tag_index = tag_indices[plate_index];

		if (plate_tag_index == tag_index)
		{
			wchar_t name_wide[260];

			if (!MultiByteToWideChar(CP_UTF8, 0, tag_get_name(plate_tag_index), NONE, name_wide, NUMBEROF(name_wide)))
			{
				match_assert(SOURCE_FILE, 214, false);
			}

			plates[plate_index].load(name_wide);
		}
	}

	maximum_bitmap_count = 0;

	for (int plate_index2 = 0; plate_index2 < tag_indices.GetSize(); plate_index2++)
	{
		maximum_bitmap_count = max(maximum_bitmap_count, plates[plate_index2].bitmaps[0].GetSize());
	}

	UpdateAllViews(NULL);
}
