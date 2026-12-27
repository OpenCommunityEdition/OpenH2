/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/flags_dialog.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_group_editing.h"

/* ---------- constants */

enum
{
	MAXIMUM_VISIBLE_FLAGS = 16,
	MAXIMUM_FLAG_NAME_LENGTH = 64,
	MAXIMUM_FLAG_HELP_LENGTH = 256
};

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\flags_dialog.cpp";

// the bits of _field_long_flags, _field_word_flags and _field_byte_flags
static const short maximum_flag_counts[] = {32, 16, 8};

/* ---------- message map */

#define new match_debug_new(18)
IMPLEMENT_DYNCREATE(flags_dialog, field_dialog_named)
#undef new

BEGIN_MESSAGE_MAP(flags_dialog, field_dialog)
	ON_CLBN_CHKCHANGE(IDC_FLAGS_LIST, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

bool flags_dialog::can_flag_be_modified(long flag_index)
{
	return IN_RANGE(flag_index, 0, ((flags_definition const*)field_info->field->definition)->count - 1) &&
		field_info->address &&
		can_be_modified() &&
		can_field_name_be_modified(c_string_resource(((flags_definition const*)field_info->field->definition)->strings[flag_index]).c_str());
}

void flags_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);

	DDX_Control(data_exchange, IDC_FLAGS_LIST, m_flags_list);

	CheckEnablement(data_exchange);

	if (!data_exchange->m_bSaveAndValidate)
	{
		match_afx_assert(THIS_FILE, 58, field_info->field->definition);
		m_flags_list.EnableWindow(TRUE);

		for (short flag_index = 0; flag_index < ((flags_definition const*)field_info->field->definition)->count; flag_index++)
		{
			m_flags_list.Enable(flag_index, can_flag_be_modified(flag_index));

			if (!field_info->address)
			{
				m_flags_list.SetCheck(flag_index, 0);
			}
		}
	}

	if (field_info->address)
	{
		match_afx_assert(THIS_FILE, 74, field_info->field->definition);

		unsigned long flags = tag_field_get_flags(field_info->field, field_info->address);

		for (short flag_index = 0; flag_index < ((flags_definition const*)field_info->field->definition)->count; flag_index++)
		{
			int checked = TEST_FLAG(flags, flag_index);

			if (data_exchange->m_bSaveAndValidate)
			{
				checked = m_flags_list.GetCheck(flag_index);

				if (can_flag_be_modified(flag_index))
				{
					SET_FLAG(flags, flag_index, checked);
				}
			}
			else
			{
				m_flags_list.SetCheck(flag_index, checked);
			}
		}

		if (data_exchange->m_bSaveAndValidate)
		{
			tag_field_set_flags(field_info->field, field_info->address, flags);
		}
	}
}

flags_dialog::flags_dialog()
{
}

int flags_dialog::create(CWnd* parent, field_information* field_info)
{
	int result = 0;

	match_afx_assert(THIS_FILE, 151, field_info->field->type >= _field_long_flags && field_info->field->type <= _field_byte_flags);

	if (field_dialog_named::create(parent, IDD, field_info, field_info->field->type))
	{
		CRect row_rect;

		m_flags_list.GetWindowRect(row_rect);
		m_flags_list.ScreenToClient(row_rect);

		row_rect.top += 2;
		row_rect.bottom += 2;

		int height = row_rect.Height() - 4;

		match_afx_assert(THIS_FILE, 164, this->field_info->field->definition);
		match_afx_assert(THIS_FILE, 165, !((flags_definition const*)this->field_info->field->definition)->count || ((flags_definition const*)this->field_info->field->definition)->strings);
		match_afx_assert(THIS_FILE, 166, ((flags_definition const*)this->field_info->field->definition)->count <= maximum_flag_counts[field_info->field->type - _field_long_flags]);

		for (short flag_index = 0; flag_index < ((flags_definition const*)this->field_info->field->definition)->count; flag_index++)
		{
			wchar_t parsed_string[MAXIMUM_FLAG_NAME_LENGTH + 1];
			wchar_t help[MAXIMUM_FLAG_HELP_LENGTH + 1];

			field_information::unpack_name_field(parsed_string, ((flags_definition const*)this->field_info->field->definition)->strings[flag_index], MAXIMUM_FLAG_NAME_LENGTH, NONE);
			m_flags_list.InsertString(flag_index, parsed_string);

			help[MAXIMUM_FLAG_HELP_LENGTH] = L'\0';
			field_information::unpack_name_field(help, ((flags_definition const*)this->field_info->field->definition)->strings[flag_index], MAXIMUM_FLAG_HELP_LENGTH, '#');
			match_afx_assert(THIS_FILE, 179, help[MAXIMUM_FLAG_HELP_LENGTH] == L'\0');
			m_tool_tip->AddTool(&m_flags_list, help, row_rect, 1);

			row_rect.top += height;
			row_rect.bottom += height;
		}

		UpdateData(FALSE);
		result = 1;
	}

	return result;
}

BOOL flags_dialog::OnInitDialog()
{
	field_dialog::OnInitDialog();

	match_afx_assert(THIS_FILE, 198, field_info->field->definition);

	CRect dialog_bounds;
	CRect listbox_bounds;
	int visible_flag_count = PIN(((flags_definition const*)field_info->field->definition)->count, 0, MAXIMUM_VISIBLE_FLAGS);

	m_flags_list.GetWindowRect(listbox_bounds);
	ScreenToClient(listbox_bounds);

	int height = listbox_bounds.Height() - 4;

	listbox_bounds.bottom = listbox_bounds.top + (visible_flag_count ? visible_flag_count * height + 4 : 0);
	m_flags_list.MoveWindow(listbox_bounds);

	GetWindowRect(dialog_bounds);
	dialog_bounds.bottom += (visible_flag_count - 1) * height;
	MoveWindow(dialog_bounds, FALSE);

	return TRUE;
}
