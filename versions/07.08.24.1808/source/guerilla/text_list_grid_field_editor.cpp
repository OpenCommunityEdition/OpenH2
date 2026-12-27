/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "tag_files/tag_groups.h"
#include "guerilla/GridCtrl.h"
#include "guerilla/InPlaceEditList.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/edit_grid_visual_state.h"
#include "guerilla/fixed_map.h"
#include "guerilla/number_text_validators.h"
#include "guerilla/tag_information.h"
#include "guerilla/text_list_grid_field_editor.h"

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\text_list_grid_field_editor.cpp";

#define SOURCE_FILE ".\\text_list_grid_field_editor.cpp"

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

/* ---------- types */

// Nothing in the program uses this class. It lies in front of this file's functions, probably from a file of its own; all its names but those of the locals are made up.
class CValidatedEdit : public CEdit
{
public:
	virtual bool IsValidText(CString text) = 0;

protected:
	afx_msg LRESULT OnChangeText(WPARAM wParam, LPARAM lParam);

	DECLARE_MESSAGE_MAP()
};

/* ---------- code */

BEGIN_MESSAGE_MAP(CValidatedEdit, CEdit)
	ON_MESSAGE(WM_CHAR, OnChangeText)
	ON_MESSAGE(WM_PASTE, OnChangeText)
END_MESSAGE_MAP()

LRESULT CValidatedEdit::OnChangeText(WPARAM wParam, LPARAM lParam)
{
	int start_sel;
	int end_sel;
	CString old_text;

	GetWindowText(old_text);
	GetSel(start_sel, end_sel);
	Default();

	CString new_text;

	GetWindowText(new_text);
	if (!IsValidText(new_text))
	{
		SetWindowText(old_text);
		SetSel(start_sel, end_sel);
	}

	return 0;
}

bool text_list_field_editor::active() const
{
	return m_active;
}

void text_list_field_editor::end_editing(bool cancel)
{
	m_active = false;
}

void split_string(const TCHAR* string, TCHAR delimiter, CStringArray& strings)
{
	match_assert(SOURCE_FILE, 71, delimiter);

	while (string)
	{
		const TCHAR* next = _tcschr(string, delimiter);

		if (next)
		{
			match_assert(SOURCE_FILE, 78, *next==delimiter);

			CString new_text;
			long length = next - string;

			TCHAR* buffer = new_text.GetBuffer(length + 1);

			csstrnzcpy(buffer, string, length + 1);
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
		CString header_string(_T(""));
		long string_id = 0;
		const TCHAR delimiter = '\n';

		switch (field_info->field->type)
		{
		case _field_point2d:
			string_id = 566;
			break;
		case _field_rectangle2d:
			string_id = 567;
			break;
		case _field_real_point2d:
			string_id = 568;
			break;
		case _field_real_point3d:
			string_id = 569;
			break;
		case _field_real_vector2d:
			string_id = 570;
			break;
		case _field_real_vector3d:
			string_id = 571;
			break;
		case _field_real_quaternion:
			string_id = 572;
			break;
		case _field_real_euler_angles2d:
			string_id = 573;
			break;
		case _field_real_euler_angles3d:
			string_id = 574;
			break;
		case _field_real_plane2d:
			string_id = 575;
			break;
		case _field_real_plane3d:
			string_id = 576;
			break;
		case _field_short_integer_bounds:
		case _field_angle_bounds:
		case _field_real_bounds:
		case _field_real_fraction_bounds:
			string_id = 577;
			break;
		case _field_real_rgb_color:
			string_id = 578;
			break;
		case _field_real_argb_color:
			string_id = 579;
			break;
		case _field_real_hsv_color:
			string_id = 580;
			break;
		case _field_real_ahsv_color:
			string_id = 581;
			break;
		default:
			match_unreachable(SOURCE_FILE, 214);
			break;
		}

		header_string = c_string_resource(string_id).c_str();
		match_assert(SOURCE_FILE, 220, header_string);
		split_string(header_string, delimiter, headers);

		{
			CString field_text;

			ui_state->format_cell_data(visual_state->physical_row_to_logical_row(row), visual_state->physical_column_to_logical_column(column), field_text, false, field_info->address, delimiter);
			split_string(field_text, delimiter, string_list);
			match_assert(SOURCE_FILE, 235, headers.GetSize()==string_list.GetSize());
		}

		// the original converts the type here: tag_field::type is no `long` in 2007, probably an enumeration
		CTextValidator* validator = get_text_validator(compound_to_single_field_map.get(static_cast<unsigned long>(field_info->field->type)));

		match_assert(SOURCE_FILE, 239, validator);
		match_debug_new(241) CInPlaceEditList(grid, rc, LBS_NOTIFY | LBS_SORT, IDC_INPLACE_CONTROL, row, column, headers, string_list, character, ',', validator);
	}
}
