/* ---------- headers */

#include "stdafx.h"
#include "guerilla/bitmap_view_doc.h"
#include "cseries/cseries.h"
#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_tags.h"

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

bitmap_view_doc::bitmap_view_doc()
{
}

bitmap_view_doc::~bitmap_view_doc()
{
	for (int bitmap_index = 0; bitmap_index < bitmaps[0].GetSize(); bitmap_index++)
	{
		for (int plate_index = 0; plate_index < NUMBER_OF_BITMAP_VIEW_PLATES; plate_index++)
		{
			DeleteObject(bitmaps[plate_index][bitmap_index]);
		}
	}
}

BOOL bitmap_view_doc::OnOpenDocument(LPCTSTR path_name)
{
	bitmap_group* group = (bitmap_group*)tag_get(BITMAP_GROUP_TAG, tag_loaded(BITMAP_GROUP_TAG, path_name));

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

				bitmaps[plate_index][bitmap_index] = CreateDIBSection(dc, (BITMAPINFO*)&information, DIB_RGB_COLORS, &bits, NULL, 0);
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

	return TRUE;
}

void bitmap_view_doc::Serialize(CArchive& archive)
{
}
