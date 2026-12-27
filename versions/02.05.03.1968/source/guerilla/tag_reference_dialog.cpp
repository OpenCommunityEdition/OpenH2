/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/tag_reference_dialog.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_document.h"
#include "guerilla/tag_import_definitions.h"
#include "guerilla/tag_import_options_dialog.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "toolbox/file_parser.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

enum
{
	MAXIMUM_GROUPS_PER_TAG_REFERENCE_DIALOG = 128,
	MAXIMUM_TAG_REFERENCE_TEXT_LENGTH = 520
};

/* ---------- message map */

BEGIN_MESSAGE_MAP(c_tag_reference_edit, FieldCEdit)
	ON_MESSAGE(WM_COPY, OnCopy)
	ON_WM_CHAR()
	ON_MESSAGE(WM_PASTE, OnPaste)
END_MESSAGE_MAP()

IMPLEMENT_DYNCREATE(tag_reference_dialog, field_dialog_named)

BEGIN_MESSAGE_MAP(tag_reference_dialog, field_dialog_named)
	ON_CBN_SELENDOK(IDC_TAG_REFERENCE_GROUP, OnGroupSelectionOK)
	ON_BN_CLICKED(IDC_TAG_REFERENCE_BROWSE, OnBrowse)
	ON_BN_CLICKED(IDC_TAG_REFERENCE_OPEN, OnOpen)
	ON_WM_CTLCOLOR()
	ON_BN_CLICKED(IDC_TAG_REFERENCE_CLEAR, OnTagReferenceClear)
	ON_NOTIFY_EX_RANGE(TTN_NEEDTEXTA, 0, 0xffff, OnToolTipNotify)
	ON_EN_CHANGE(IDC_TAG_REFERENCE, SetModifiedFlag)
	ON_BN_CLICKED(IDC_TAG_REFERENCE_IMPORT, OnBnClickedTagReferenceImport)
END_MESSAGE_MAP()

/* ---------- code */

static inline bool tag_reference_exists(const tag_reference* reference)
{
	return reference && tag_file_exists(reference->group_tag, reference->name);
}

tag_reference_dialog::tag_reference_dialog() :
	m_reference(this)
{
}

int tag_reference_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named::create(parent, tag_reference_dialog::IDD, field_info, _field_tag_reference);
}

void tag_reference_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	const tag_group* groups[MAXIMUM_GROUPS_PER_TAG_REFERENCE_DIALOG];

	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_TAG_REFERENCE_CLEAR, m_clear);
	DDX_Control(data_exchange, IDC_TAG_REFERENCE, m_reference);
	DDX_Control(data_exchange, IDC_TAG_REFERENCE_BROWSE, m_browse);
	DDX_Control(data_exchange, IDC_TAG_REFERENCE_OPEN, m_open);
	DDX_Control(data_exchange, IDC_TAG_REFERENCE_IMPORT, m_import);

	if (!m_created)
	{
		m_reference.SetReadOnly(TRUE);
		EnableToolTips(TRUE);
	}

	CheckEnablement(data_exchange);

	if (data_exchange->m_bSaveAndValidate)
	{
		if (field_info->address)
		{
			if (m_group.m_hWnd)
			{
				short group_index = m_group.GetCurSel();

				((tag_reference*)field_info->address)->group_tag = group_index != NONE ? m_group.GetItemData(group_index) : NONE;
			}
			else
			{
				build_groups(MAXIMUM_GROUPS_PER_TAG_REFERENCE_DIALOG, groups);
				((tag_reference*)field_info->address)->group_tag = tag_group_get(((tag_reference*)field_info->address)->group_tag) ? ((tag_reference*)field_info->address)->group_tag : NONE;
			}
		}
	}
	else
	{
		build_groups(MAXIMUM_GROUPS_PER_TAG_REFERENCE_DIALOG, groups);

		if (field_info->address && !tag_group_get(((tag_reference*)field_info->address)->group_tag))
		{
			((tag_reference*)field_info->address)->group_tag = NONE;
		}
	}

	bool tag_exists = field_info->address && tag_file_exists(((tag_reference*)field_info->address)->group_tag, ((tag_reference*)field_info->address)->name);

	if (field_info->address)
	{
		CString name(tag_name_strip_path(((tag_reference*)field_info->address)->name));
		const tag_group* group = tag_group_get(((tag_reference*)field_info->address)->group_tag);

		bool show_group = group && ((tag_reference*)field_info->address)->name_length > 0;

		if (show_group)
		{
			name += ".";
			name += group->name;
		}

		DDX_Text(data_exchange, IDC_TAG_REFERENCE, name);
		DDV_MaxChars(data_exchange, name, MAXIMUM_TAG_REFERENCE_TOOL_TIP_LENGTH);
		m_clear.EnableWindow(field_info->address && can_be_modified() && name.GetLength() > 0);

		if (group)
		{
			_snprintf(m_tool_tip_text, MAXIMUM_TAG_REFERENCE_TOOL_TIP_LENGTH, "%s.%s", ((tag_reference*)field_info->address)->name, group->name);
		}
		else
		{
			_snprintf(m_tool_tip_text, MAXIMUM_TAG_REFERENCE_TOOL_TIP_LENGTH, "%s", ((tag_reference*)field_info->address)->name);
		}

		m_tool_tip_text[MAXIMUM_TAG_REFERENCE_TOOL_TIP_LENGTH] = '\0';
	}

	bool can_open = field_info->address && tag_file_exists(((tag_reference*)field_info->address)->group_tag, ((tag_reference*)field_info->address)->name);

	m_open.EnableWindow(can_open);
	m_import.EnableWindow(can_open && tag_has_import_class(((tag_reference*)field_info->address)->group_tag));
	Invalidate(FALSE);

	if (tag_exists == !tag_reference_exists((tag_reference*)field_info->address) || !data_exchange->m_bSaveAndValidate)
	{
		HWND hwnd;

		GetDlgItem(IDC_TAG_REFERENCE, &hwnd);
		::InvalidateRect(hwnd, NULL, FALSE);
	}
}

short tag_reference_dialog::build_groups(short maximum_group_count, const tag_group** const groups)
{
	short group_count = 0;

	if (((const tag_reference_definition*)field_info->field->definition)->group_tag != NONE)
	{
		const tag_group* group = tag_group_get(((const tag_reference_definition*)field_info->field->definition)->group_tag);

		if (group)
		{
			if (group_count < maximum_group_count)
			{
				groups[group_count++] = group;
			}

			for (short child_index = 0; child_index < group->child_count; child_index++)
			{
				const tag_group* child_group = tag_group_get(group->child_tags[child_index]);

				if (child_group && group_count < maximum_group_count)
				{
					groups[group_count++] = child_group;
				}
			}
		}
	}
	else if (((const tag_reference_definition*)field_info->field->definition)->group_tags && ((const tag_reference_definition*)field_info->field->definition)->group_tags[0] != NONE)
	{
		for (short tag_index = 0; ((const tag_reference_definition*)field_info->field->definition)->group_tags[tag_index] != NONE; tag_index++)
		{
			const tag_group* group = tag_group_get(((const tag_reference_definition*)field_info->field->definition)->group_tags[tag_index]);

			if (group)
			{
				if (group_count < maximum_group_count)
				{
					groups[group_count++] = group;
				}

				for (short child_index = 0; child_index < group->child_count; child_index++)
				{
					const tag_group* child_group = tag_group_get(group->child_tags[child_index]);

					if (child_group && group_count < maximum_group_count)
					{
						groups[group_count++] = child_group;
					}
				}
			}
		}
	}
	else
	{
		for (const tag_group* group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
		{
			if (group_count < maximum_group_count)
			{
				groups[group_count++] = group;
			}
		}
	}

	return group_count;
}

void tag_reference_dialog::OnGroupSelectionOK()
{
	short group_index = m_group.GetCurSel();
	unsigned long group_tag = group_index != NONE ? m_group.GetItemData(group_index) : NONE;

	if (group_tag != ((tag_reference*)field_info->address)->group_tag)
	{
		update(TRUE);
		SetModifiedFlag();
	}
}

void tag_reference_dialog::OnBrowse()
{
	CString filter;

	update(TRUE);

	{
		const tag_group* groups[MAXIMUM_GROUPS_PER_TAG_REFERENCE_DIALOG];
		short group_count = build_groups(MAXIMUM_GROUPS_PER_TAG_REFERENCE_DIALOG, groups);

		filter += "tags";

		for (short group_index = 0; group_index < group_count; group_index++)
		{
			filter += group_index == 0 ? "|" : ";";
			filter += "*.";
			filter += groups[group_index]->name;
		}

		filter += "||";
	}

	{
	CString path = path_from_name_and_group(((tag_reference*)field_info->address)->name, tag_group_get(((tag_reference*)field_info->address)->group_tag));
	CFileDialog file_box(TRUE, NULL, path, OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY, filter);

	if (!((tag_reference*)field_info->address)->name_length)
	{
		file_box.GetOFN().lpstrInitialDir = path_get_default_directory();
		file_box.GetOFN().lpstrFile = (char*)_alloca(256);
		file_box.GetOFN().lpstrFile[0] = '\0';
		file_box.GetOFN().nMaxFile = 255;
	}

	if (file_box.DoModal() == IDOK)
	{
		CString name;
		const tag_group* group;

		m_reference.SetWindowText("");

		if (path_to_name_and_group(file_box.GetPathName(), name, &group))
		{
			m_reference.SetWindowText(tag_name_strip_path(name));

			if (m_group.m_hWnd)
			{
				m_group.SelectString(NONE, group->name);
			}

			tag_reference_set((tag_reference*)field_info->address, group->group_tag, name);
			m_clear.EnableWindow(TRUE);
		}

		update(TRUE);
		SetModifiedFlag();
	}
	}
}

void tag_reference_dialog::OnOpen()
{
	tag_document::import_hack = 0;
	AfxGetApp()->OpenDocumentFile(path_from_name_and_group(((tag_reference*)field_info->address)->name, tag_group_get(((tag_reference*)field_info->address)->group_tag)));
}

HBRUSH tag_reference_dialog::OnCtlColor(CDC* dc, CWnd* window, UINT control_color)
{
	HBRUSH brush = field_dialog_named::OnCtlColor(dc, window, control_color);

	if (window->GetDlgCtrlID() == IDC_TAG_REFERENCE)
	{
		if (!field_info->address || !tag_file_exists(((tag_reference*)field_info->address)->group_tag, ((tag_reference*)field_info->address)->name))
		{
			dc->SetTextColor(RGB(255, 0, 0));
		}
	}

	return brush;
}

void tag_reference_dialog::OnTagReferenceClear()
{
	tag_reference_set((tag_reference*)field_info->address, NONE, "");
	update(FALSE);
	SetModifiedFlag();
	m_clear.EnableWindow(FALSE);
}

BOOL tag_reference_dialog::OnToolTipNotify(UINT id, NMHDR* header, LRESULT* result)
{
	TOOLTIPTEXTA* tool_tip_text = (TOOLTIPTEXTA*)header;
	UINT control_id = header->idFrom;

	if (tool_tip_text->uFlags & TTF_IDISHWND)
	{
		control_id = ::GetDlgCtrlID((HWND)control_id);
	}

	if (control_id == IDC_TAG_REFERENCE && field_info->address && ((tag_reference*)field_info->address)->name_length > 0)
	{
		tool_tip_text->lpszText = m_tool_tip_text;
	}

	return TRUE;
}

void tag_reference_dialog::on_reference_copy()
{
	if (field_info->address)
	{
		CString copied_text;

		field_info->to_string(copied_text.GetBuffer(MAXIMUM_TAG_REFERENCE_TEXT_LENGTH), MAXIMUM_TAG_REFERENCE_TEXT_LENGTH, ',', NULL, true);
		copied_text.ReleaseBuffer();
		copy_text_to_clipboard(copied_text);
	}
}

void tag_reference_dialog::on_reference_paste()
{
	if (field_info->address && can_be_modified())
	{
		c_auto_tag_reference temp_reference;

		tag_reference_set(&temp_reference, ((tag_reference*)field_info->address)->group_tag, ((tag_reference*)field_info->address)->name);

		CString pasted_text = get_text_from_clipboard();
		safe_file_parser parser(pasted_text.GetBuffer(pasted_text.GetLength() + 1));

		parser.advance_line();

		try
		{
			field_info->parse(&parser, &temp_reference);
			tag_reference_set((tag_reference*)field_info->address, temp_reference.group_tag, temp_reference.name);
		}
		catch (...)
		{
		}

		pasted_text.ReleaseBuffer();
	}
}

CString tag_reference_dialog::get_reference_string()
{
	return field_info->address ? tag_name_strip_path(((tag_reference*)field_info->address)->name) : "";
}

LRESULT c_tag_reference_edit::OnCopy(WPARAM wparam, LPARAM lparam)
{
	m_dialog->on_reference_copy();

	return 0;
}

LRESULT c_tag_reference_edit::OnPaste(WPARAM wparam, LPARAM lparam)
{
	m_dialog->on_reference_paste();

	return 0;
}

void c_tag_reference_edit::OnChar(UINT character, UINT repeat_count, UINT flags)
{
	SetReadOnly(FALSE);

	CString blah;

	GetWindowText(blah);
	Default();
	SetWindowText(m_dialog->get_reference_string());
	SetReadOnly(TRUE);
}

void tag_reference_dialog::OnBnClickedTagReferenceImport()
{
	if (field_info->address && tag_file_exists(((tag_reference*)field_info->address)->group_tag, ((tag_reference*)field_info->address)->name) && tag_has_import_class(((tag_reference*)field_info->address)->group_tag))
	{
		tag_import_options_dialog dlg(((tag_reference*)field_info->address)->group_tag, ((tag_reference*)field_info->address)->name);

		dlg.DoModal();
	}
}
