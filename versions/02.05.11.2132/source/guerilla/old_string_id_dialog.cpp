/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "guerilla/old_string_id_dialog.h"
#include "guerilla/tag_information.h"

/* ---------- constants */

enum
{
	MAXIMUM_OLD_STRING_ID_LENGTH = 27,
	OLD_STRING_ID_BUFFER_SIZE = 128
};

/* ---------- message map */

IMPLEMENT_DYNCREATE(old_string_id_dialog, field_dialog_named)

BEGIN_MESSAGE_MAP(old_string_id_dialog, field_dialog)
	ON_EN_CHANGE(IDC_STRING_EDIT, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

old_string_id_dialog::old_string_id_dialog()
{
}

int old_string_id_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named::create(parent, old_string_id_dialog::IDD, field_info, _field_old_string_id);
}

void old_string_id_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_STRING_EDIT, m_edit);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		CString string;

		tag_field_get_string(field_info->field, field_info->address, string.GetBuffer(OLD_STRING_ID_BUFFER_SIZE), OLD_STRING_ID_BUFFER_SIZE, true);
		string.ReleaseBuffer();
		DDX_Text(data_exchange, IDC_STRING_EDIT, string);
		DDV_MaxChars(data_exchange, string, MAXIMUM_OLD_STRING_ID_LENGTH);
		tag_field_set_string(field_info->field, field_info->address, string, true);
	}
}
