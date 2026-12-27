/* ---------- headers */

#include "stdafx.h"
#include "guerilla/remote_command_string_dialog.h"
#include "guerilla/tag_remote_command_view.h"
#include "hs/hs_remote.h"

/* ---------- constants */

enum
{
	MAXIMUM_REMOTE_STRING_LENGTH = 261
};

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\remote_command_string_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(14)
IMPLEMENT_DYNCREATE(c_remote_command_string_dialog, c_remote_command_field_dialog)
#undef new

BEGIN_MESSAGE_MAP(c_remote_command_string_dialog, c_remote_command_field_dialog)
	ON_EN_CHANGE(IDC_REMOTE_COMMAND_STRING, on_change)
END_MESSAGE_MAP()

/* ---------- code */

void c_remote_command_string_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	c_remote_command_field_dialog::DoDataExchange(data_exchange);

	if (data_exchange->m_bSaveAndValidate)
	{
		CStringA temp_value = m_value;

		DDX_Text(data_exchange, IDC_REMOTE_COMMAND_STRING, CString(temp_value));

		if (m_field->set_string(m_view->commands_active(), temp_value))
		{
			m_value = temp_value;
		}
		else
		{
			BOOL save_and_validate = data_exchange->m_bSaveAndValidate;

			data_exchange->m_bSaveAndValidate = FALSE;
			DDX_Text(data_exchange, IDC_REMOTE_COMMAND_STRING, CString(m_value));
			data_exchange->m_bSaveAndValidate = save_and_validate;
		}
	}
	else
	{
		m_field->get_string(m_value.GetBuffer(MAXIMUM_REMOTE_STRING_LENGTH), MAXIMUM_REMOTE_STRING_LENGTH);
		m_value.ReleaseBuffer();

		CString temp_value(m_value);

		DDX_Text(data_exchange, IDC_REMOTE_COMMAND_STRING, temp_value);
	}
}

bool c_remote_command_string_dialog::create(tag_remote_command_view* view, c_hs_remote_command_field* field)
{
	m_value = "";

	return c_remote_command_field_dialog::create(view, IDD, field);
}
