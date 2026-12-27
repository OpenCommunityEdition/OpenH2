/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmaps.h"
#include "sapien/ide_frame.h"
#include "sapien/editor.h"
#include "interface/terminal.h"
#include "math/color_math.h"
#include "scenario/scenario.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_groups.h"

#include <map>
#include <vector>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\ide_calculate_baggage.cpp"

/* ---------- types */

typedef std::pair<tag_field *, tag_field *> field_pair;

/* ---------- globals */

static std::map<char const *, std::map<field_pair, long> > field_sizes;
static std::vector<char const *> visited_tags;
static std::map<CString, long> bloat_sizes;
static std::map<CString, long> total_sizes;

/* ---------- code */

/* The texts behind the numbers of string resources are those of 2004: h2alang.dll, which has them in 2007, is not at hand. */

/* Nothing calls this one, so its name is a guess. That it belongs to this file, too: it lies directly in front of the operator below. */
HBITMAP create_bitmap_from_debug_plate(bitmap_data const *bitmap)
{
	bitmap_data *plate = extract_build_debug_plate(bitmap, false, false, false, 0);
	HBITMAP result = NULL;

	struct
	{
		BITMAPINFOHEADER header;
		DWORD masks[3];
	} bmi;

	bmi.header.biSize = sizeof(bmi.header);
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
	bmi.masks[0] = 0xFF0000;
	bmi.masks[1] = 0xFF00;
	bmi.masks[2] = 0xFF;

	HDC dc = ::GetDC(NULL);
	void *bits = NULL;

	result = ::CreateDIBSection(dc, (BITMAPINFO *)&bmi, DIB_RGB_COLORS, &bits, NULL, 0);
	::ReleaseDC(NULL, dc);
	if (bits)
	{
		/* biSizeImage is still zero */
		memcpy_s(bits, bmi.header.biSizeImage, plate->base_address, bitmap_get_pixel_data_size(plate));
	}
	bitmap_delete(plate);

	return result;
}

bool operator<(field_pair const &a, field_pair const &b)
{
	return a.first < b.first || (a.first == b.first && a.second < b.second);
}

/* returns the bytes that are padding */
static long calculate_baggage(char const *name, char const *field_name, long count, tag_field const *fields, void const *address)
{
	match_line_base(48);

	long baggage = 0;
	tag_field_scan_state state;

	tag_field_scan_state_new(&state, fields, address);
	tag_field_scan_state_add_field_type(&state, _field_tag_reference);
	tag_field_scan_state_add_field_type(&state, _field_block);
	tag_field_scan_state_add_field_type(&state, _field_data);
	tag_field_scan_state_add_field_type(&state, _field_pad);

	while (tag_field_scan(&state))
	{
		switch (state.field->type)
		{
		case _field_tag_reference:
		{
			tag_reference *reference = (tag_reference *)state.address;

			if (reference && reference->index != NONE)
			{
				unsigned int index;

				for (index = 0; index < visited_tags.size(); index++)
				{
					if (strcmp(reference->name, visited_tags[index]) == 0)
					{
						break;
					}
				}

				if (index >= visited_tags.size())
				{
					resolve_tag_reference(reference);
					visited_tags.push_back(reference->name);

					tag_group *group = tag_group_get(reference->group_tag);

					if (reference->index == NONE)
					{
						break;
					}

					void *tag = tag_get(reference->group_tag, reference->index);

					baggage += calculate_baggage(tag_group_get(reference->group_tag)->name, "", 1, group->header_block_definition->current_field_set->field_ptr, tag);
				}
			}
			break;
		}

		case _field_block:
		{
			tag_block *block = (tag_block *)state.address;

			if (block && block->count)
			{

				baggage += calculate_baggage(name, block->definition->name, block->count, block->definition->current_field_set->field_ptr, tag_block_get_element(block, 0));

				CString key;

				key.Format(L"%s::%s", c_string_converter(name).get_wide(), c_string_converter(block->definition->name).get_wide());
				total_sizes[key] += tag_block_size(block);
			}
			break;
		}

		case _field_data:
		{
			tag_data *data = (tag_data *)state.address;
			CString key;

			key.Format(L"%s::%s", c_string_converter(name).get_wide(), c_string_converter(data->definition->name).get_wide());
			total_sizes[key] += data->size;
			break;
		}

		case _field_pad:
		{
			CString key;

			key.Format(L"%s::%s", c_string_converter(name).get_wide(), c_string_converter(field_name).get_wide());
			bloat_sizes[key] += state.size * count;
			baggage += state.size * count;
			break;
		}

		default:
			match_vassert(THIS_FILE, __LINE__Var + 76, FALSE, "unreachable");
		}
	}

	return baggage;
}

LRESULT CMainFrame::OnCalculateBaggage(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	long baggage;

	visited_tags.clear();
	baggage = calculate_baggage(tag_group_get('scnr')->name, "", 1, tag_group_get('scnr')->header_block_definition->current_field_set->field_ptr, global_scenario_get());

	CString str;
	CString block_str;

	str.Format(c_string_resource(0x13b1).c_str(), baggage); // aggregate bloat: %d

	for (std::map<CString, long>::iterator iter = bloat_sizes.begin(); iter != bloat_sizes.end(); ++iter)
	{
		CString new_str;

		new_str.Format(c_string_resource(0x13b2).c_str(), c_string_converter(iter->first).get_wide(), iter->second); // %s bloat: %d
		str += new_str;
	}

	for (std::map<CString, long>::iterator iter = total_sizes.begin(); iter != total_sizes.end(); ++iter)
	{
		CString new_str;

		new_str.Format(c_string_resource(0x13b3).c_str(), c_string_converter(iter->first).get_wide(), iter->second); // %s total size: %d
		block_str += new_str;
	}

	FILE *output = NULL;

	if (fopen_s(&output, "baggage.txt", "a+t ccs=UTF-8") == 0 && output)
	{
		fwprintf(output, c_string_resource(0x13b4).c_str(), c_string_converter(editor_globals.options.scenario_path).get_wide()); // ==scenario file %s==
		fwprintf(output, L"%s\n\n", str.GetString());
		fwprintf(output, c_string_resource(0x13b5).c_str()); // ==block sizes==
		fwprintf(output, L"%s\n", block_str.GetString());
		fclose(output);
	}
	terminal_printf(global_real_argb_white, c_string_resource(0x1016).c_str()); // Bloat dumped to baggage.txt

	return 0;
}
