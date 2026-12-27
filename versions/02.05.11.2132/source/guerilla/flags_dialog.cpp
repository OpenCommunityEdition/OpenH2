/* ---------- headers */

#include "stdafx.h"
#include "guerilla/flags_dialog.h"
#include "guerilla/tag_information.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "flags_dialog.cpp"

enum
{
	MAXIMUM_VISIBLE_FLAGS = 16,
	MAXIMUM_FLAG_NAME_LENGTH = 64,
	MAXIMUM_FLAG_HELP_LENGTH = 256
};

/* ---------- message map */

IMPLEMENT_DYNCREATE(flags_dialog, field_dialog_named)

BEGIN_MESSAGE_MAP(flags_dialog, field_dialog)
	ON_CLBN_CHKCHANGE(IDC_FLAGS_LIST, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void flags_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);

	DDX_Control(data_exchange, IDC_FLAGS_LIST, m_flags_list);

	CheckEnablement(data_exchange);

	if (!data_exchange->m_bSaveAndValidate)
	{
		m_flags_list.EnableWindow(TRUE);

		for (short flag_index = 0; flag_index < ((flags_definition const*)field_info->field->definition)->count; flag_index++)
		{
			m_flags_list.Enable(flag_index, field_info->address && can_field_name_be_modified(((flags_definition const*)field_info->field->definition)->strings[flag_index]));

			if (!field_info->address)
			{
				m_flags_list.SetCheck(flag_index, 0);
			}
		}
	}

	if (field_info->address)
	{
		for (short flag_index = 0; flag_index < ((flags_definition const*)field_info->field->definition)->count; flag_index++)
		{
			long value;

			switch (field_info->field->type)
			{
			case _field_long_flags:
				value = TEST_FLAG(*(unsigned long*)field_info->address, flag_index);
				break;
			case _field_word_flags:
				value = TEST_FLAG(*(unsigned short*)field_info->address, flag_index);
				break;
			case _field_byte_flags:
				value = TEST_FLAG(*(unsigned char*)field_info->address, flag_index);
				break;
			default:
				match_halt(THIS_FILE, 79);
				break;
			}

			if (data_exchange->m_bSaveAndValidate)
			{
				value = m_flags_list.GetCheck(flag_index);
			}
			else
			{
				m_flags_list.SetCheck(flag_index, value);
			}

			if (can_field_name_be_modified(((flags_definition const*)field_info->field->definition)->strings[flag_index]))
			{
				switch (field_info->field->type)
				{
				case _field_long_flags:
					value = SET_FLAG(*(unsigned long*)field_info->address, flag_index, value);
					break;
				case _field_word_flags:
					value = SET_FLAG(*(unsigned short*)field_info->address, flag_index, value);
					break;
				case _field_byte_flags:
					value = SET_FLAG(*(unsigned char*)field_info->address, flag_index, value);
					break;
				default:
					match_halt(THIS_FILE, 105);
					break;
				}
			}
		}
	}
}

flags_dialog::flags_dialog()
{
}

int flags_dialog::create(CWnd* parent, field_information* field_info)
{
	int result = 0;

	if (field_dialog_named::create(parent, IDD, field_info, field_info->field->type))
	{
		CRect row_rect;

		m_flags_list.GetWindowRect(&row_rect);
		m_flags_list.ScreenToClient(&row_rect);

		row_rect.top += 2;
		row_rect.bottom += 2;

		short height = row_rect.Height() - 4;

		for (short flag_index = 0; flag_index < ((flags_definition const*)this->field_info->field->definition)->count; flag_index++)
		{
			char parsed_string[MAXIMUM_FLAG_NAME_LENGTH + 1];
			char help[MAXIMUM_FLAG_HELP_LENGTH + 1];

			field_info->unpack_name_field(parsed_string, ((flags_definition const*)this->field_info->field->definition)->strings[flag_index], MAXIMUM_FLAG_NAME_LENGTH, NONE);
			m_flag_can_be_modified[flag_index] = can_field_name_be_modified(((flags_definition const*)this->field_info->field->definition)->strings[flag_index]);
			m_flags_list.InsertString(flag_index, parsed_string);

			help[MAXIMUM_FLAG_HELP_LENGTH] = '\0';
			this->field_info->unpack_name_field(help, ((flags_definition const*)this->field_info->field->definition)->strings[flag_index], MAXIMUM_FLAG_HELP_LENGTH, '#');
			m_tool_tip->AddTool(&m_flags_list, help, &row_rect, 1);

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
	CRect listbox_bounds;
	CRect dialog_bounds;

	field_dialog::OnInitDialog();

	short visible_flag_count = PIN(((flags_definition const*)field_info->field->definition)->count, 0, MAXIMUM_VISIBLE_FLAGS);

	m_flags_list.GetWindowRect(&listbox_bounds);
	ScreenToClient(&listbox_bounds);

	short height = listbox_bounds.Height() - 4;

	listbox_bounds.bottom = listbox_bounds.top + (visible_flag_count ? visible_flag_count * height + 4 : 0);
	m_flags_list.MoveWindow(&listbox_bounds);

	GetWindowRect(&dialog_bounds);
	dialog_bounds.bottom += (visible_flag_count - 1) * height;
	MoveWindow(&dialog_bounds, FALSE);

	return TRUE;
}
