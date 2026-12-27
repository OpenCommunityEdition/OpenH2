/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"
#include "guerilla/GridCtrl.h"
#include "guerilla/InPlaceEditList.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/fixed_map.h"
#include "guerilla/number_text_validators.h"
#include "guerilla/tag_information.h"
#include "guerilla/text_list_grid_field_editor.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "text_list_grid_field_editor.cpp"

enum
{
	MAXIMUM_FIELD_STRING_LENGTH = 256
};

/* ---------- globals */

/* the type of the single numbers that a compound field consists of */
static fixed_map<long, long>::value_type compound_to_single_field_map_values[] =
{
	{ _field_point2d, _field_short_integer },
	{ _field_rectangle2d, _field_short_integer },
	{ _field_real_point2d, _field_real },
	{ _field_real_point3d, _field_real },
	{ _field_real_vector2d, _field_real },
	{ _field_real_vector3d, _field_real },
	{ _field_real_quaternion, _field_real },
	{ _field_real_euler_angles2d, _field_angle },
	{ _field_real_euler_angles3d, _field_angle },
	{ _field_real_plane2d, _field_real },
	{ _field_short_integer_bounds, _field_short_integer },
	{ _field_angle_bounds, _field_angle },
	{ _field_real_bounds, _field_real },
	{ _field_real_fraction_bounds, _field_real_fraction },
	{ _field_real_rgb_color, _field_real_fraction },
	{ _field_real_argb_color, _field_real_fraction },
	{ _field_real_hsv_color, _field_real_fraction },
	{ _field_real_ahsv_color, _field_real_fraction },
	{ NONE, NONE }
};

fixed_map<long, long> compound_to_single_field_map(compound_to_single_field_map_values, 0, NONE);

/* ---------- code */

bool text_list_field_editor::active() const
{
	return m_active;
}

void text_list_field_editor::end_editing(bool cancel)
{
	m_active = false;
}

void split_string(const char* string, char delimiter, CStringArray& strings)
{
	match_assert(THIS_FILE, 61, delimiter);

	while (string)
	{
		const char* next = strchr(string, delimiter);

		if (next)
		{
			match_assert(THIS_FILE, 68, *next==delimiter);

			CString new_text;
			long length = next - string;

			csstrnzcpy(new_text.GetBuffer(length + 1), string, length + 1);
			new_text.ReleaseBuffer(length);
			strings.Add(new_text);
			next++;
		}
		else
		{
			strings.Add(string);
		}

		string = next;
	}
}

void text_list_field_editor::start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* field_info, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, unsigned int character)
{
	if (field_info->address)
	{
		m_active = true;
		temporary[0] = 0;

		CRect rc(rectangle);
		CStringArray string_list;
		CStringArray headers;
		const char* header_string = NULL;

		switch (field_info->field->type)
		{
		case _field_point2d:
		case _field_real_point2d:
			header_string = "x: \ny: ";
			break;
		case _field_rectangle2d:
			header_string = "t: \nl: \nb: \nr: ";
			break;
		case _field_real_point3d:
			header_string = "x: \ny: \nz: ";
			break;
		case _field_real_vector2d:
			header_string = "i: \nj: ";
			break;
		case _field_real_vector3d:
			header_string = "i: \nj: \nk: ";
			break;
		case _field_real_quaternion:
			header_string = "i: \nj: \nk: \nw: ";
			break;
		case _field_real_euler_angles2d:
			header_string = "y: \np: ";
			break;
		case _field_real_euler_angles3d:
			header_string = "y: \np: \nr: ";
			break;
		case _field_real_plane2d:
			header_string = "i: \nj: \nd: ";
			break;
		case _field_real_plane3d:
			header_string = "i: \nj: \nk: \nd: ";
			break;
		case _field_short_integer_bounds:
		case _field_angle_bounds:
		case _field_real_bounds:
		case _field_real_fraction_bounds:
			header_string = "low: \nhigh: ";
			break;
		case _field_real_rgb_color:
			header_string = "r: \ng: \nb: ";
			break;
		case _field_real_argb_color:
			header_string = "a: \nr: \ng: \nb: ";
			break;
		case _field_real_hsv_color:
			header_string = "h: \ns: \nv: ";
			break;
		case _field_real_ahsv_color:
			header_string = "a: \nh: \ns: \nv: ";
			break;
		default:
			match_unreachable(THIS_FILE, 247);
			break;
		}

		match_assert(THIS_FILE, 252, header_string);
		split_string(header_string, '\n', headers);

		char field_text[MAXIMUM_FIELD_STRING_LENGTH];

		field_text[MAXIMUM_FIELD_STRING_LENGTH - 1] = 0;

		format_field_name(ui_state->get_tag_index_from_column(column - grid->GetFixedColumnCount()), field_info->field, field_info->address, offset_pointer(field_info->address, -field_info->parent_element_offset()), field_text, MAXIMUM_FIELD_STRING_LENGTH, false, '\n');
		split_string(field_text, '\n', string_list);
		match_assert(THIS_FILE, 267, headers.GetSize()==string_list.GetSize());

		CTextValidator* validator = get_text_validator(compound_to_single_field_map.get(field_info->field->type));

		match_assert(THIS_FILE, 271, validator);
		new CInPlaceEditList(grid, rc, LBS_NOTIFY | LBS_SORT, IDC_INPLACE_CONTROL, row, column, headers, string_list, character, ',', validator);
	}
}
