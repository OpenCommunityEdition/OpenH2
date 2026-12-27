/* ---------- headers */

#include "stdafx.h"
#include "guerilla/remote_command_bool_dialog.h"
#include "guerilla/tag_remote_command_view.h"
#include "hs/hs_remote.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(c_remote_command_bool_dialog, c_remote_command_field_dialog)

BEGIN_MESSAGE_MAP(c_remote_command_bool_dialog, CDialog)
	ON_BN_CLICKED(IDC_REMOTE_COMMAND_BOOL, on_change)
END_MESSAGE_MAP()

/* ---------- code */

bool c_remote_command_bool_dialog::create(tag_remote_command_view* view, c_hs_remote_command_field* field)
{
	m_value = false;
	return c_remote_command_field_dialog::create(view, IDD, field);
}

bool c_remote_command_bool_dialog::size_recursive(tag_remote_command_view* view, CPoint* position)
{
	CWnd* check_box = GetDlgItem(IDC_REMOTE_COMMAND_BOOL);

	if (check_box)
	{
		check_box->SetWindowText(m_field->get_name());
	}

	return c_remote_command_field_dialog::size_recursive(view, position);
}

void c_remote_command_bool_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	c_remote_command_field_dialog::DoDataExchange(data_exchange);

	int check_value = m_value ? BST_CHECKED : BST_UNCHECKED;

	DDX_Check(data_exchange, IDC_REMOTE_COMMAND_BOOL, check_value);

	if (data_exchange->m_bSaveAndValidate)
	{
		bool value = check_value == BST_CHECKED;
		bool active = m_view->commands_active();

		if (m_field->set_value(active, _hs_remote_type_bool, &value))
		{
			m_value = check_value == BST_CHECKED;
		}
		else
		{
			BOOL save_and_validate = data_exchange->m_bSaveAndValidate;

			data_exchange->m_bSaveAndValidate = FALSE;
			check_value = m_value ? BST_CHECKED : BST_UNCHECKED;
			DDX_Check(data_exchange, IDC_REMOTE_COMMAND_BOOL, check_value);
			data_exchange->m_bSaveAndValidate = save_and_validate;
		}
	}
}
