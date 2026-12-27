/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/string_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_string_context_menu.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_string_editor.h"

/* ---------- constants */

#undef THIS_FILE
static char THIS_FILE[] = ".\\string_dialog.cpp";

/* ---------- prototypes */

static c_string_editor_definition* get_string_editor(tag_field const* field);

/* ---------- message map */

#define new match_debug_new(23)
IMPLEMENT_DYNCREATE(string_dialog, field_dialog_named)
#undef new

BEGIN_MESSAGE_MAP(string_dialog, field_dialog)
	ON_WM_RBUTTONDOWN()
	ON_EN_CHANGE(IDC_STRING_EDIT, SetModifiedFlag)
	ON_CBN_SELENDOK(IDC_STRING_EDIT, SetModifiedFlag)
	ON_WM_CTLCOLOR()
END_MESSAGE_MAP()

/* ---------- code */

string_dialog::string_dialog()
{
}

int string_dialog::create(CWnd* parent, field_information* field_info)
{
	bool has_string_list = field_info->field->definition && field_info->field->id != TAG_STRING_EDITOR_ID;
	int result = field_dialog_named::create(parent, has_string_list ? IDD_STRING_LIST : string_dialog::IDD, field_info, field_info->field->type);

	if (result && has_string_list)
	{
		CComboBox* combo_box = static_cast<CComboBox*>(GetDlgItem(IDC_STRING_EDIT));

		if (combo_box)
		{
			const enum_definition* string_list = static_cast<const enum_definition*>(field_info->field->definition);

			for (int index = 0; index < string_list->count; index++)
			{
				combo_box->AddString(c_string_converter(string_list->strings[index]).get_wide());
			}
		}
	}

	return result;
}

void string_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_STRING_EDIT, m_edit);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		c_string_editor_definition* string_editor = get_string_editor(field_info->field);

		if (string_editor)
		{
			string_editor->initialize(field_info->tag_info->tag_index);
		}

		long maximum_length = tag_field_max_string_size(field_info->field);
		CStringA tempA;
		CString temp;

		tag_field_get_string(field_info->field, field_info->address, tempA.GetBuffer(maximum_length + 1), maximum_length + 1);
		tempA.ReleaseBuffer();
		temp = tempA;

		bool was_valid = string_editor ? string_editor->string_exists(temp) : true;

		DDX_Text(data_exchange, IDC_STRING_EDIT, temp);
		DDV_MaxChars(data_exchange, temp, maximum_length);
		tempA = temp;
		tag_field_set_string(field_info->field, field_info->address, tempA);

		bool is_valid = string_editor ? string_editor->string_exists(temp) : true;

		if (was_valid != is_valid)
		{
			m_edit.Invalidate();
		}
	}
}

void string_dialog::OnRButtonDown(UINT flags, CPoint position)
{
	if (field_info->address && can_be_modified())
	{
		c_string_editor_definition* string_editor = get_string_editor(field_info->field);

		if (string_editor)
		{
			c_string_context_menu string_menu(field_info->tag_info->tag_index, this, position, string_editor);

			string_menu.track();

			CString selected_text = string_menu.get_string();

			if (!selected_text.IsEmpty())
			{
				tag_field_set_string(field_info->field, field_info->address, c_string_converter(selected_text).get_utf8());
				update(FALSE);
				SetModifiedFlag();
			}
		}
	}
}

/* a string that the editor does not know is red */
HBRUSH string_dialog::OnCtlColor(CDC* dc, CWnd* window, UINT control_type)
{
	HBRUSH result = CWnd::OnCtlColor(dc, window, control_type);

	if (field_info->address)
	{
		c_string_editor_definition* string_editor = get_string_editor(field_info->field);

		if (string_editor)
		{
			string_editor->initialize(field_info->tag_info->tag_index);

			long maximum_length = tag_field_max_string_size(field_info->field);
			CStringA temp;

			tag_field_get_string(field_info->field, field_info->address, temp.GetBuffer(maximum_length + 1), maximum_length + 1);
			temp.ReleaseBuffer();

			if (window->GetDlgCtrlID() == IDC_STRING_EDIT && !string_editor->string_exists(CString(temp)))
			{
				dc->SetTextColor(RGB(255, 0, 0));
			}
		}
	}

	return result;
}

/* ---------- private code */

static c_string_editor_definition* get_string_editor(tag_field const* field)
{
	return field->definition && field->id == TAG_STRING_EDITOR_ID ? static_cast<c_string_editor_definition*>(const_cast<void*>(field->definition)) : NULL;
}
