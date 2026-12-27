/* ---------- headers */

#include "stdafx.h"
#include "guerilla/hud_interface_view_doc.h"
#include "guerilla/guerilla_application.h"
#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "interface/unit_hud_interface_definition.h"
#include "interface/weapon_hud_interface_definition.h"
#include "tag_files/tag_groups.h"

/* ---------- structures */

struct hud_interface_bitmap_info
{
	BITMAPINFOHEADER header;
	DWORD red_mask;
	DWORD green_mask;
	DWORD blue_mask;
};

/* ---------- globals */

hud_interface_view_doc *hud_interface_view_doc::global_doc = NULL;

/* ---------- message map */

IMPLEMENT_DYNCREATE(hud_interface_view_doc, CDocument)

BEGIN_MESSAGE_MAP(hud_interface_view_doc, CDocument)
END_MESSAGE_MAP()

/* ---------- code */

void extract_bitmap_to_hud_splat(hud_interface_splat& splat, long bitmap_group_index)
{
	bitmap_group *group = bitmap_group_get(bitmap_group_index);
	bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, 0, bitmap_data);
	bitmap_data *debug_plate = extract_build_debug_plate(bitmap, false, true, false, 0);
	hud_interface_bitmap_info bmi;
	void *bits;
	HDC dc;

	bmi.header.biSize = sizeof(bmi.header);
	bmi.header.biWidth = debug_plate->width;
	bmi.header.biHeight = -(debug_plate->height * debug_plate->depth);
	bmi.header.biPlanes = 1;
	bmi.header.biBitCount = 32;
	bmi.header.biCompression = BI_BITFIELDS;
	bmi.header.biSizeImage = 0;
	bmi.header.biXPelsPerMeter = 0;
	bmi.header.biYPelsPerMeter = 0;
	bmi.header.biClrUsed = 0;
	bmi.header.biClrImportant = 0;
	bmi.red_mask = 0x00ff0000;
	bmi.green_mask = 0x0000ff00;
	bmi.blue_mask = 0x000000ff;

	dc = GetDC(NULL);
	bits = NULL;
	splat.bitmap = CreateDIBSection(dc, (BITMAPINFO *)&bmi, DIB_RGB_COLORS, &bits, NULL, 0);
	splat.registration_point = CPoint(bitmap->registration_point.x, bitmap->registration_point.y);
	ReleaseDC(NULL, dc);

	if (bits)
	{
		csmemcpy(bits, debug_plate->base_address, bitmap_get_pixel_data_size(debug_plate));
	}

	bitmap_delete(debug_plate);
}

hud_interface_view_doc::hud_interface_view_doc()
{
	global_doc = this;
}

hud_interface_view_doc::~hud_interface_view_doc()
{
	for (long hud_interface = 0; hud_interface < NUMBER_OF_HUD_INTERFACES; hud_interface++)
	{
		for (long splat_index = 0; splat_index < splats[hud_interface].GetSize(); splat_index++)
		{
			DeleteObject(splats[hud_interface][splat_index].bitmap);
		}
	}

	global_doc = NULL;
}

BOOL hud_interface_view_doc::OnOpenDocument(LPCTSTR path)
{
	CString name;
	tag_group const *tag_group;
	long tag_index;
	BOOL result;

	path_to_name_and_group(path, name, &tag_group);
	tag_index = tag_load(tag_group->group_tag, name, 0);
	result = tag_index != NONE;

	if (tag_index)
	{
		hud_interface_splat splat;
		long number_bitmap_index;

		number_definition = (hud_number_definition *)tag_get(HUD_NUMBER_DEFINITION_TAG, tag_load(HUD_NUMBER_DEFINITION_TAG, "ui\\hud\\counter", 0));
		resolve_tag_reference(&number_definition->number_bitmap);
		number_bitmap_index = number_definition->number_bitmap.index;

		switch (tag_group->group_tag)
		{
			case WEAPON_HUD_INTERFACE_TAG:
			{
				splats[_hud_interface_weapon].RemoveAll();
				break;
			}

			case UNIT_HUD_INTERFACE_TAG:
			{
				unit_hud_interface_definition *unit_hud;

				splats[_hud_interface_unit].RemoveAll();
				unit_hud = unit_hud_interface_definition_get(tag_index);
				absolute_placements[_hud_interface_unit] = unit_hud->absolute_placement;

				resolve_tag_reference(&unit_hud->shield_meter.meter.meter_bitmap);
				if (unit_hud->shield_meter.meter.meter_bitmap.index != NONE)
				{
					splat.placement = &unit_hud->shield_meter.meter.placement;
					splat.number = NULL;
					extract_bitmap_to_hud_splat(splat, unit_hud->shield_meter.meter.meter_bitmap.index);
					splats[_hud_interface_unit].Add(splat);
				}

				resolve_tag_reference(&unit_hud->shield_meter.background.interface_bitmap);
				if (unit_hud->shield_meter.background.interface_bitmap.index != NONE)
				{
					splat.placement = &unit_hud->shield_meter.background.placement;
					splat.number = NULL;
					extract_bitmap_to_hud_splat(splat, unit_hud->shield_meter.background.interface_bitmap.index);
					splats[_hud_interface_unit].Add(splat);
				}

				resolve_tag_reference(&unit_hud->health_meter.meter.meter_bitmap);
				if (unit_hud->health_meter.meter.meter_bitmap.index != NONE)
				{
					splat.placement = &unit_hud->health_meter.meter.placement;
					splat.number = NULL;
					extract_bitmap_to_hud_splat(splat, unit_hud->health_meter.meter.meter_bitmap.index);
					splats[_hud_interface_unit].Add(splat);
				}

				resolve_tag_reference(&unit_hud->health_meter.background.interface_bitmap);
				if (unit_hud->health_meter.background.interface_bitmap.index != NONE)
				{
					splat.placement = &unit_hud->health_meter.background.placement;
					splat.number = NULL;
					extract_bitmap_to_hud_splat(splat, unit_hud->health_meter.background.interface_bitmap.index);
					splats[_hud_interface_unit].Add(splat);
				}
				break;
			}

			case GRENADE_HUD_INTERFACE_TAG:
			{
				grenade_hud_interface_definition *grenade_hud;

				splats[_hud_interface_grenade].RemoveAll();
				grenade_hud = grenade_hud_interface_definition_get(tag_index);
				absolute_placements[_hud_interface_grenade] = grenade_hud->absolute_placement;

				resolve_tag_reference(&grenade_hud->background.interface_bitmap);
				if (grenade_hud->background.interface_bitmap.index != NONE)
				{
					splat.placement = &grenade_hud->background.placement;
					splat.number = NULL;
					extract_bitmap_to_hud_splat(splat, grenade_hud->background.interface_bitmap.index);
					splats[_hud_interface_grenade].Add(splat);
				}

				resolve_tag_reference(&grenade_hud->grenade_count_panel.background.interface_bitmap);
				if (grenade_hud->grenade_count_panel.background.interface_bitmap.index != NONE)
				{
					splat.placement = &grenade_hud->grenade_count_panel.background.placement;
					splat.number = NULL;
					extract_bitmap_to_hud_splat(splat, grenade_hud->grenade_count_panel.background.interface_bitmap.index);
					splats[_hud_interface_grenade].Add(splat);
				}

				if (number_bitmap_index != NONE && grenade_hud->grenade_count_panel.numbers.digits)
				{
					splat.placement = &grenade_hud->grenade_count_panel.numbers.placement;
					splat.number = &grenade_hud->grenade_count_panel.numbers;
					extract_bitmap_to_hud_splat(splat, number_bitmap_index);
					splats[_hud_interface_grenade].Add(splat);
				}
				break;
			}
		}
	}

	return result;
}

void hud_interface_view_doc::Serialize(CArchive& archive)
{
}
