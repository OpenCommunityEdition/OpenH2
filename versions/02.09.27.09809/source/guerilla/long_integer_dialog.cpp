/* ---------- headers */

#include "stdafx.h"
#include "guerilla/long_integer_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "tag_files/tag_groups.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(long_integer_dialog, field_dialog_named_with_units)

BEGIN_MESSAGE_MAP(long_integer_dialog, field_dialog_named_with_units)
	ON_EN_CHANGE(IDC_LONG_INTEGER, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

long_integer_dialog::long_integer_dialog()
{
}

void long_integer_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named_with_units::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_LONG_INTEGER, m_long_integer);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		TolerantDDX_Text(data_exchange, IDC_LONG_INTEGER, *(long*)field_info->address);
	}
}

BOOL long_integer_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named_with_units::create(parent, IDD, field_info, field_info->field->type);
}
