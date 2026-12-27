/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/data_dialog.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "tag_files/files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\data_dialog.cpp"

/* ---------- globals */

static CFont g_text_font;

/* ---------- message map */

IMPLEMENT_DYNCREATE(data_dialog, field_dialog_named)

BEGIN_MESSAGE_MAP(data_dialog, field_dialog)
	ON_EN_CHANGE(IDC_DATA_TEXT, SetModifiedFlag)
	ON_BN_CLICKED(IDC_DATA_OPEN_AS_TEXT, OnOpenAsText)
END_MESSAGE_MAP()

/* ---------- code */

data_dialog::data_dialog() :
	m_is_text(true),
	m_text(NULL)
{
}

data_dialog::~data_dialog()
{
	if (m_text)
	{
		match_free(THIS_FILE, 40, m_text);
	}
}

int data_dialog::create(CWnd* parent, field_information* field)
{
	return field_dialog_named::create(parent, data_dialog::IDD, field, _field_data);
}

void data_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_DATA_SIZE, m_size_edit);

	m_is_text = TEST_FLAG(static_cast<tag_data_definition const*>(field_info->field->definition)->flags, _tag_data_is_text_bit);
	if (m_is_text)
	{
		DDX_Control(data_exchange, IDC_DATA_TEXT, m_text_edit);
		DDX_Control(data_exchange, IDC_DATA_OPEN_AS_TEXT, m_open_button);

		if (!m_text)
		{
			if (!g_text_font.GetSafeHandle())
			{
				g_text_font.CreateFont(-11, 0, 0, 0, FW_NORMAL, 0, 0, 0, 0, 0, 0, 0, FF_MODERN | MONO_FONT, "");
			}
			m_text_edit.SetFont(&g_text_font);

			long maximum_size = static_cast<tag_data_definition const*>(field_info->field->definition)->maximum_size;

			m_text = static_cast<char*>(match_malloc(THIS_FILE, 86, maximum_size));
			m_text_edit.SetLimitText(maximum_size - 1);
		}
	}

	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		if (m_is_text)
		{
			CEdit* edit = static_cast<CEdit*>(GetDlgItem(IDC_DATA_TEXT));

			edit->EnableWindow(TRUE);
			edit->SetReadOnly(!can_be_modified());

			if (!data_exchange->m_bSaveAndValidate && m_text)
			{
				if (static_cast<tag_data*>(field_info->address)->size)
				{
					lstrcpyn(m_text, static_cast<char*>(static_cast<tag_data*>(field_info->address)->address), static_cast<tag_data*>(field_info->address)->size);
					m_text[MIN(static_cast<tag_data*>(field_info->address)->size, static_cast<tag_data_definition const*>(field_info->field->definition)->maximum_size - 1)] = 0;
				}
				else
				{
					m_text[0] = 0;
				}
			}

			DDX_Text(data_exchange, IDC_DATA_TEXT, m_text, static_cast<tag_data*>(field_info->address)->definition->maximum_size);

			if (data_exchange->m_bSaveAndValidate && can_be_modified())
			{
				long data_size = lstrlen(m_text) + 1;

				if (tag_data_resize(static_cast<tag_data*>(field_info->address), data_size))
				{
					lstrcpyn(static_cast<char*>(static_cast<tag_data*>(field_info->address)->address), m_text, static_cast<tag_data*>(field_info->address)->size);
				}
				else
				{
					match_vassert(THIS_FILE, 128, false, "error: couldn't resize tag data");
				}
			}

			m_open_button.EnableWindow(TRUE);
		}

		long size = static_cast<tag_data*>(field_info->address)->size;
		BOOL save_and_validate = data_exchange->m_bSaveAndValidate;

		data_exchange->m_bSaveAndValidate = FALSE;
		TolerantDDX_Text(data_exchange, IDC_DATA_SIZE, size);
		data_exchange->m_bSaveAndValidate = save_and_validate;
	}
}

BOOL data_dialog::OnInitDialog()
{
	field_dialog_named::OnInitDialog();

	if (!m_is_text)
	{
		CRect dialog_bounds;
		CRect size_bounds;

		GetWindowRect(&dialog_bounds);
		m_size_edit.GetWindowRect(&size_bounds);

		CSize edit_size = size_bounds.Size();
		CSize dialog_size = dialog_bounds.Size();
		long border = 2 * (size_bounds.top - dialog_bounds.top);

		SetWindowPos(NULL, 0, 0, dialog_size.cx, edit_size.cy + border, SWP_NOMOVE | SWP_NOZORDER | SWP_SHOWWINDOW);
	}
	else
	{
		m_text_edit.ShowWindow(SW_SHOW);
		m_open_button.ShowWindow(SW_SHOW);
	}

	return TRUE;
}

void data_dialog::OnOpenAsText()
{
	if (m_is_text)
	{
		s_file_reference temp_directory_reference;
		s_file_reference text_file;
		char text_file_path[256];
		unsigned long error_code;

		file_reference_create_from_path(&temp_directory_reference, "you_can_delete_me\\haha.txt", false);
		file_create_parent_directories_if_not_present(&temp_directory_reference);

		if (file_reference_create_temporary_from_path(&text_file, "you_can_delete_me"))
		{
			file_delete(&text_file);
			file_reference_get_fullpath(&text_file, text_file_path);
			csstrnzcat(text_file_path, ".txt", sizeof(text_file_path));
			file_reference_create_from_path(&text_file, text_file_path, false);

			if (file_create(&text_file) &&
				file_open(&text_file, FLAG(_permission_write_bit), &error_code) &&
				file_write(&text_file, strlen(m_text), m_text) &&
				file_close(&text_file))
			{
				ShellExecute(*this, "open", text_file_path, NULL, NULL, SW_SHOWNORMAL);
			}
		}
	}
}
