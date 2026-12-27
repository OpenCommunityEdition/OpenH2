/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/tag_dialog.h"
#include "guerilla/resource.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#undef THIS_FILE
static char THIS_FILE[] = ".\\tag_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(16)
IMPLEMENT_DYNCREATE(tag_dialog, field_dialog_named)
#undef new

BEGIN_MESSAGE_MAP(tag_dialog, field_dialog)
	ON_EN_CHANGE(IDC_TAG_EDIT, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

tag_dialog::tag_dialog()
{
}

void tag_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_TAG_EDIT, m_edit);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		CString temp;
		short i;

		for (i = 0; i < sizeof(unsigned long); i++)
		{
			temp += ((char*)field_info->address)[sizeof(unsigned long) - 1 - i];
		}

		DDX_Text(data_exchange, IDC_TAG_EDIT, temp);
		DDV_MaxChars(data_exchange, temp, sizeof(unsigned long));

		for (i = 0; i < temp.GetLength(); i++)
		{
			((char*)field_info->address)[sizeof(unsigned long) - 1 - i] = temp.GetAt(i);
		}

		for (i = temp.GetLength(); i < sizeof(unsigned long); i++)
		{
			((char*)field_info->address)[sizeof(unsigned long) - 1 - i] = 0;
		}
	}
	else if (!data_exchange->m_bSaveAndValidate)
	{
		m_edit.SetWindowText(_T(""));
	}
}

BOOL tag_dialog::create(CWnd* parent, field_information* field)
{
	return field_dialog_named::create(parent, IDD_TAG, field, _field_tag);
}
