/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/remote_command_command_dialog.h"

#include "hs/hs_remote.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\remote_command_command_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(17)
IMPLEMENT_DYNCREATE(c_remote_command_command_dialog, c_remote_command_field_dialog)
#undef new

BEGIN_MESSAGE_MAP(c_remote_command_command_dialog, c_remote_command_field_dialog)
	ON_BN_CLICKED(IDC_REMOTE_COMMAND_COMMAND, on_change)
END_MESSAGE_MAP()

/* ---------- code */

bool c_remote_command_command_dialog::create(tag_remote_command_view* view, c_hs_remote_command_field* field)
{
	return c_remote_command_field_dialog::create(view, c_remote_command_command_dialog::IDD, field);
}

bool c_remote_command_command_dialog::size_recursive(tag_remote_command_view* view, CPoint* position)
{
	CWnd* button = GetDlgItem(IDC_REMOTE_COMMAND_COMMAND);

	if (button)
	{
		button->SetWindowText(c_string_converter(m_field->get_name()).get_wide());
	}

	return c_remote_command_field_dialog::size_recursive(view, position);
}
