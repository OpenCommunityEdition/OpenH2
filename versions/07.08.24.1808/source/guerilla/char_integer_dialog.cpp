/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/char_integer_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "tag_files/tag_groups.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\char_integer_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(17)
IMPLEMENT_DYNCREATE(char_integer_dialog, field_dialog_named_with_units)
#undef new

char_integer_dialog::char_integer_dialog()
{
}

BEGIN_MESSAGE_MAP(char_integer_dialog, field_dialog_named_with_units)
	ON_EN_CHANGE(IDC_CHAR_INTEGER, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void char_integer_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named_with_units::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_CHAR_INTEGER, m_value);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		short temp = *static_cast<char*>(field_info->address);

		TolerantDDX_Text(data_exchange, IDC_CHAR_INTEGER, temp);

		if (PIN(temp, SCHAR_MIN, SCHAR_MAX) != temp)
		{
			if (data_exchange->m_bSaveAndValidate)
			{
				// show the old value again
				BOOL save_and_validate = data_exchange->m_bSaveAndValidate;
				DWORD selection = m_value.GetSel();

				data_exchange->m_bSaveAndValidate = FALSE;
				temp = *static_cast<char*>(field_info->address);
				TolerantDDX_Text(data_exchange, IDC_CHAR_INTEGER, temp);
				m_value.SetSel(selection);
				data_exchange->m_bSaveAndValidate = save_and_validate;
			}
		}

		*static_cast<char*>(field_info->address) = static_cast<char>(temp);
	}
}

BOOL char_integer_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named_with_units::create(parent, IDD, field_info, field_info->field->type);
}
