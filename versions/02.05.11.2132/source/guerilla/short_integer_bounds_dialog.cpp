/* ---------- headers */

#include "stdafx.h"
#include "guerilla/short_integer_bounds_dialog.h"
#include "guerilla/resource.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(short_integer_bounds_dialog, field_dialog_named_with_units)

BEGIN_MESSAGE_MAP(short_integer_bounds_dialog, field_dialog_named_with_units)
	ON_EN_CHANGE(IDC_SHORT_INTEGER_LOWER_BOUND, SetModifiedFlag)
	ON_EN_CHANGE(IDC_SHORT_INTEGER_UPPER_BOUND, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void short_integer_bounds_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named_with_units::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_SHORT_INTEGER_LOWER_BOUND, m_lower);
	DDX_Control(data_exchange, IDC_SHORT_INTEGER_UPPER_BOUND, m_upper);
	CheckEnablement(data_exchange);
	if (field_info->address)
	{
		TolerantDDX_Text(data_exchange, IDC_SHORT_INTEGER_LOWER_BOUND, ((short*)field_info->address)[0]);
		TolerantDDX_Text(data_exchange, IDC_SHORT_INTEGER_UPPER_BOUND, ((short*)field_info->address)[1]);
	}
}

int short_integer_bounds_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named_with_units::create(parent, IDD_SHORT_INTEGER_BOUNDS, field_info, _field_short_integer_bounds);
}

short_integer_bounds_dialog::short_integer_bounds_dialog()
{
}
