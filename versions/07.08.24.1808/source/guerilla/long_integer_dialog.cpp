/* ---------- headers */

#include "stdafx.h"
#include "guerilla/long_integer_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "tag_files/tag_groups.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\long_integer_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(14)
IMPLEMENT_DYNCREATE(long_integer_dialog, field_dialog_named_with_units)
#undef new

long_integer_dialog::long_integer_dialog()
{
}

BEGIN_MESSAGE_MAP(long_integer_dialog, field_dialog_named_with_units)
	ON_EN_CHANGE(IDC_LONG_INTEGER, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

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
