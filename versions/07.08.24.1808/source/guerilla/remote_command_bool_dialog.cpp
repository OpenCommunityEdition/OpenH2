/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/remote_command_bool_dialog.h"
#include "guerilla/tag_remote_command_view.h"
#include "hs/hs_remote.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\remote_command_bool_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(17)
IMPLEMENT_DYNCREATE(c_remote_command_bool_dialog, c_remote_command_field_dialog)
#undef new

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
		check_box->SetWindowText(c_string_converter(m_field->get_name()).get_wide());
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
		if (m_field->set_bool(m_view->commands_active(), check_value == BST_CHECKED))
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
