/* ---------- headers */

#include "stdafx.h"
#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/ansi_string.h"
#include "guerilla/string_conversion.h"
#include "guerilla/tag_reference_dialog.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_document.h"
#include "guerilla/tag_import_classes.h"
#include "guerilla/tag_import_options_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_utilities.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "toolbox/file_parser.h"
#include "toolbox/tag_helpers.h"

#include <shlwapi.h>

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\tag_reference_dialog.cpp";

enum
{
	MAXIMUM_TAG_REFERENCE_TEXT_LENGTH = 520
};

/* ---------- code */

BEGIN_MESSAGE_MAP(c_tag_reference_edit, FieldCEdit)
	ON_MESSAGE(WM_COPY, OnCopy)
	ON_WM_CHAR()
	ON_MESSAGE(WM_PASTE, OnPaste)
END_MESSAGE_MAP()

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
	FieldCEdit::OnChar(character, repeat_count, flags);
	PathSetDlgItemPath(*GetParent(), IDC_TAG_REFERENCE, m_dialog->get_reference_string());
	SetReadOnly(TRUE);
}

static inline bool tag_reference_exists(const tag_reference* reference)
{
	return reference && tag_file_exists(reference->group_tag, reference->name);
}

static inline bool tag_reference_has_name(const tag_reference* reference)
{
	return reference && reference->name_length;
}

#define new match_debug_new(89)
IMPLEMENT_DYNCREATE(tag_reference_dialog, field_dialog_named)
#undef new

tag_reference_dialog::tag_reference_dialog() :
	m_reference(this)
{
}

BEGIN_MESSAGE_MAP(tag_reference_dialog, field_dialog)
	ON_BN_CLICKED(IDC_TAG_REFERENCE_BROWSE, OnBrowse)
	ON_BN_CLICKED(IDC_TAG_REFERENCE_OPEN, OnOpen)
	ON_WM_CTLCOLOR()
	ON_BN_CLICKED(IDC_TAG_REFERENCE_CLEAR, OnTagReferenceClear)
	ON_NOTIFY_EX_RANGE(TTN_NEEDTEXT, 0, 0xffff, OnToolTipNotify)
	ON_BN_CLICKED(IDC_TAG_REFERENCE_IMPORT, OnBnClickedTagReferenceImport)
END_MESSAGE_MAP()

void tag_reference_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_TAG_REFERENCE_CLEAR, m_clear);
	DDX_Control(data_exchange, IDC_TAG_REFERENCE, m_reference);
	DDX_Control(data_exchange, IDC_TAG_REFERENCE_BROWSE, m_browse);
	DDX_Control(data_exchange, IDC_TAG_REFERENCE_OPEN, m_open);
	DDX_Control(data_exchange, IDC_TAG_REFERENCE_IMPORT, m_import);

	if (!m_created)
	{
		EnableToolTips(TRUE);
	}

	CheckEnablement(data_exchange);

	if (data_exchange->m_bSaveAndValidate)
	{
	}
	else
	{
		match_afx_assert(THIS_FILE, 137, field_info->field->definition);

		const short maximum_group_count = 128;
		const tag_group* groups[maximum_group_count];
		short group_count = build_groups(maximum_group_count, groups);

		if (field_info->address)
		{
			const tag_group* group = tag_group_get(((tag_reference*)field_info->address)->group_tag);

			if (!group)
			{
				((tag_reference*)field_info->address)->group_tag = NONE;
			}
		}
	}

	bool existed = tag_reference_exists((tag_reference*)field_info->address);

	if (field_info->address)
	{
		const tag_group* group = tag_group_get(((tag_reference*)field_info->address)->group_tag);

		m_clear.EnableWindow(field_info->address && can_be_modified() && tag_reference_has_name((tag_reference*)field_info->address));

		if (tag_reference_has_name((tag_reference*)field_info->address))
		{
			if (group)
			{
				csnzprintf(m_path_text, sizeof(m_path_text), "%s.%s", ((tag_reference*)field_info->address)->name, group->name);
			}
			else
			{
				csnzprintf(m_path_text, sizeof(m_path_text), "%s", ((tag_reference*)field_info->address)->name);
			}

			m_path_text[MAXIMUM_TAG_REFERENCE_PATH_LENGTH - 1] = '\0';
		}
		else
		{
			m_path_text[0] = '\0';
		}

		PathSetDlgItemPathA(*this, IDC_TAG_REFERENCE, m_path_text);
	}
	else
	{
		PathSetDlgItemPath(*this, IDC_TAG_REFERENCE, _T(""));
	}

	bool can_open = tag_reference_exists((tag_reference*)field_info->address);

	m_open.EnableWindow(can_open);
	m_import.EnableWindow(can_open && tag_has_import_class(((tag_reference*)field_info->address)->group_tag));
	InvalidateRect(NULL, FALSE);

	if (existed == !tag_reference_exists((tag_reference*)field_info->address) || !data_exchange->m_bSaveAndValidate)
	{
		HWND hwnd;

		GetDlgItem(IDC_TAG_REFERENCE, &hwnd);
		::InvalidateRect(hwnd, NULL, FALSE);
	}
}

int tag_reference_dialog::create(CWnd* parent, field_information* field_info)
{
	int result = field_dialog_named::create(parent, tag_reference_dialog::IDD, field_info, _field_tag_reference);

	if (result)
	{
		GetDlgItem(IDC_TAG_REFERENCE_OPEN)->SetWindowText(c_string_resource(28).c_str());
		GetDlgItem(IDC_TAG_REFERENCE_IMPORT)->SetWindowText(c_string_resource(29).c_str());
		GetDlgItem(IDC_TAG_REFERENCE_CLEAR)->SetWindowText(c_string_resource(30).c_str());
	}

	return result;
}

void tag_reference_dialog::OnBrowse()
{
	CString filter;

	update(TRUE);
	architect_set_override_directory(field_info->tag_info->root_directory);

	CString path;

	path = path_from_name_and_group(((tag_reference*)field_info->address)->name, tag_group_get(((tag_reference*)field_info->address)->group_tag));

	/* a file of a group that cannot be here is not offered */
	bool clear_path = true;
	const short maximum_group_count = 128;
	const tag_group* groups[maximum_group_count];
	short group_count = build_groups(maximum_group_count, groups);

	filter += "tags";

	for (short group_index = 0; group_index < group_count; group_index++)
	{
		filter += group_index == 0 ? "|" : ";";
		filter += "*.";
		filter += groups[group_index]->name;

		if (path.Find(CString(".") + groups[group_index]->name) >= 0)
		{
			clear_path = false;
		}
	}

	filter += "||";

	if (clear_path)
	{
		path = _T("");
	}

	{
		CFileDialog file_box(TRUE, NULL, path, OFN_ENABLESIZING | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY, filter);
		CString default_path = get_root_directory() + CString(_T("\\")) + path_get_default_directory(tag_reference_definition_get_group_tag((const tag_reference_definition*)field_info->field->definition));
		wchar_t* file_name = NULL;

		if (path.IsEmpty())
		{
			file_box.GetOFN().lpstrInitialDir = default_path;
			file_name = match_debug_new(271) wchar_t[256];
			file_box.GetOFN().lpstrFile = file_name;
			file_box.GetOFN().lpstrFile[0] = 0;
			file_box.GetOFN().nMaxFile = 255;
		}

		PathRemoveFileSpec(path.GetBuffer());
		path.ReleaseBuffer();
		file_box.GetOFN().lpstrInitialDir = path.GetBuffer();
		path.ReleaseBuffer();

		if (file_box.DoModal() == IDOK)
		{
			CString name;
			const tag_group* group;
			c_ansi_string path_name_downmixed(file_box.GetPathName());

			if (path_name_downmixed.failed())
			{
				update(FALSE);
				if (file_name)
				{
					delete file_name;
				}

				return;
			}

			if (path_to_name_and_group(file_box.GetPathName(), name, &group))
			{
				c_ansi_string name_downmixed(name);

				if (name_downmixed.failed())
				{
					tag_reference_set((tag_reference*)field_info->address, group->group_tag, "");

					return;
				}

				tag_reference_set((tag_reference*)field_info->address, group->group_tag, name_downmixed.c_str());
			}

			SetModifiedFlag();
		}

		update(FALSE);
		if (file_name)
		{
			delete file_name;
		}
	}
}

void tag_reference_dialog::OnTagReferenceClear()
{
	tag_reference_set((tag_reference*)field_info->address, NONE, "");
	update(FALSE);
	SetModifiedFlag();
	m_clear.EnableWindow(FALSE);
}

short tag_reference_dialog::build_groups(short maximum_group_count, const tag_group** const groups)
{
	short group_count = 0;

	match_afx_assert(THIS_FILE, 336, field_info->field->definition);

	if (((const tag_reference_definition*)field_info->field->definition)->group_tag != NONE)
	{
		const tag_group* group = tag_group_get(((const tag_reference_definition*)field_info->field->definition)->group_tag);

		if (group)
		{
			match_afx_assert(THIS_FILE, 346, group_count < maximum_group_count);
			if (group_count < maximum_group_count)
			{
				groups[group_count++] = group;
			}

			for (short child_index = 0; child_index < group->child_count; child_index++)
			{
				const tag_group* child_group = tag_group_get(group->child_tags[child_index]);

				if (child_group && !child_group->child_count)
				{
					match_afx_assert(THIS_FILE, 356, group_count < maximum_group_count);
					if (group_count < maximum_group_count)
					{
						groups[group_count++] = child_group;
					}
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
				match_afx_assert(THIS_FILE, 374, group_count < maximum_group_count);
				if (group_count < maximum_group_count)
				{
					groups[group_count++] = group;
				}

				for (short child_index = 0; child_index < group->child_count; child_index++)
				{
					const tag_group* child_group = tag_group_get(group->child_tags[child_index]);

					if (child_group && !child_group->child_count)
					{
						match_afx_assert(THIS_FILE, 384, group_count < maximum_group_count);
						if (group_count < maximum_group_count)
						{
							groups[group_count++] = child_group;
						}
					}
				}
			}
		}
	}
	else
	{
		for (const tag_group* group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
		{
			if (!group->child_count)
			{
				match_afx_assert(THIS_FILE, 399, group_count < maximum_group_count);
				if (group_count < maximum_group_count)
				{
					groups[group_count++] = group;
				}
			}
		}
	}

	return group_count;
}

void tag_reference_dialog::OnOpen()
{
	match_afx_assert(THIS_FILE, 410, field_info->address);

	tag_document::import_hack = 0;
	AfxGetApp()->OpenDocumentFile(path_from_name_and_group(((tag_reference*)field_info->address)->name, tag_group_get(((tag_reference*)field_info->address)->group_tag)));
}

HBRUSH tag_reference_dialog::OnCtlColor(CDC* dc, CWnd* window, UINT control_color)
{
	HBRUSH brush = field_dialog_named::OnCtlColor(dc, window, control_color);

	if (window->GetDlgCtrlID() == IDC_TAG_REFERENCE)
	{
		if (!tag_reference_exists((tag_reference*)field_info->address))
		{
			dc->SetTextColor(RGB(255, 0, 0));
		}
	}

	return brush;
}

BOOL tag_reference_dialog::OnToolTipNotify(UINT id, NMHDR* header, LRESULT* result)
{
	TOOLTIPTEXTA* tool_tip_text = (TOOLTIPTEXTA*)header;
	UINT control_id = tool_tip_text->hdr.idFrom;

	if (tool_tip_text->uFlags & TTF_IDISHWND)
	{
		control_id = ::GetDlgCtrlID((HWND)control_id);
	}

	if (control_id == IDC_TAG_REFERENCE && field_info->address && ((tag_reference*)field_info->address)->name_length > 0)
	{
		tool_tip_text->lpszText = m_path_text;
	}

	return TRUE;
}

void tag_reference_dialog::OnBnClickedTagReferenceImport()
{
	if (tag_reference_exists((tag_reference*)field_info->address) && tag_has_import_class(((tag_reference*)field_info->address)->group_tag))
	{
		tag_import_options_dialog dlg(((tag_reference*)field_info->address)->group_tag, ((tag_reference*)field_info->address)->name);

		dlg.DoModal();
	}
}

void tag_reference_dialog::on_reference_copy()
{
	if (field_info->address)
	{
		CAtlString copied_text;

		field_info->to_string(copied_text.GetBuffer(MAXIMUM_TAG_REFERENCE_TEXT_LENGTH), MAXIMUM_TAG_REFERENCE_TEXT_LENGTH, ',', NULL, true);
		copied_text.ReleaseBuffer();
		copy_text_to_clipboard(CString(copied_text));
	}
}

void tag_reference_dialog::on_reference_paste()
{
	if (field_info->address && can_be_modified())
	{
		c_auto_tag_reference temp_reference;

		tag_reference_set(&temp_reference, ((tag_reference*)field_info->address)->group_tag, ((tag_reference*)field_info->address)->name);

		CAtlString pasted_text(get_text_from_clipboard());
		long size = pasted_text.GetLength() + 1;
		CAtlStringA ansi_pasted_text;

		if (!convert_string(pasted_text, ansi_pasted_text))
		{
			return;
		}

		safe_file_parser parser(ansi_pasted_text.GetBuffer(size), size, "\r\n");

		parser.advance_line();

		try
		{
			field_info->parse(&parser, &temp_reference);
			tag_reference_set((tag_reference*)field_info->address, temp_reference.group_tag, temp_reference.name);
			SetModifiedFlag();
		}
		catch (...)
		{
		}

		update(FALSE);
		ansi_pasted_text.ReleaseBuffer();
	}
}

CString tag_reference_dialog::get_reference_string()
{
	if (field_info->address)
	{
		return m_path_text;
	}
	else
	{
		return _T("");
	}
}

void tag_reference_dialog::enable_control(CWnd* window)
{
	if (window->GetDlgCtrlID() != IDC_TAG_REFERENCE)
	{
		field_dialog_named::enable_control(window);
	}
}
