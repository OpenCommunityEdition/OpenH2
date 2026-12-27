/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "guerilla/string_id_dialog.h"
#include "guerilla/tag_information.h"

/* ---------- constants */

enum
{
	MAXIMUM_STRING_ID_LENGTH = 127
};

/* ---------- message map */

IMPLEMENT_DYNCREATE(string_id_dialog, field_dialog_named)

BEGIN_MESSAGE_MAP(string_id_dialog, field_dialog_named)
	ON_EN_CHANGE(IDC_STRING_EDIT, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

string_id_dialog::string_id_dialog()
{
}

int string_id_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named::create(parent, string_id_dialog::IDD, field_info, _field_string_id);
}

void string_id_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_STRING_EDIT, m_string_edit);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		CString string;

		string_id_get_string(*static_cast<string_id*>(field_info->address), string.GetBuffer(MAXIMUM_STRING_ID_LENGTH + 1));
		string.ReleaseBuffer();
		DDX_Text(data_exchange, IDC_STRING_EDIT, string);
		DDV_MaxChars(data_exchange, string, MAXIMUM_STRING_ID_LENGTH);
		*static_cast<string_id*>(field_info->address) = string_id_new(string);
	}
}
