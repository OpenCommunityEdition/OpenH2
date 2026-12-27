/* ---------- headers */

#include "stdafx.h"
#include "guerilla/remote_command_command_dialog.h"

#include "hs/hs_remote.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(c_remote_command_command_dialog, c_remote_command_field_dialog)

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
		button->SetWindowText(m_field->get_name());
	}

	return c_remote_command_field_dialog::size_recursive(view, position);
}
