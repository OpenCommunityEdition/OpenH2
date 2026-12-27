/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/long_string_dialog.h"
#include "guerilla/tag_information.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(long_string_dialog, field_dialog_named)

BEGIN_MESSAGE_MAP(long_string_dialog, field_dialog_named)
	ON_EN_CHANGE(IDC_STRING_EDIT, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

long_string_dialog::long_string_dialog()
{
}

int long_string_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named::create(parent, IDD, field_info, _field_long_string);
}

void long_string_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_STRING_EDIT, m_edit);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		CString text((char const*)field_info->address);

		DDX_Text(data_exchange, IDC_STRING_EDIT, text);
		DDV_MaxChars(data_exchange, text, 255);
		strcpy((char*)field_info->address, text);
	}
}
