/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/real_bounds_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/color_math.h"
#include "tag_files/tag_field_values.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\real_bounds_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(16)
IMPLEMENT_DYNCREATE(real_bounds_dialog, field_dialog)
#undef new

real_bounds_dialog::real_bounds_dialog()
{
}

BEGIN_MESSAGE_MAP(real_bounds_dialog, field_dialog_named_with_units)
	ON_EN_CHANGE(IDC_REAL_LOWER_BOUND, SetModifiedFlag)
	ON_EN_CHANGE(IDC_REAL_UPPER_BOUND, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void real_bounds_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named_with_units::DoDataExchange(data_exchange);

	DDX_Control(data_exchange, IDC_REAL_LOWER_BOUND, m_lower_bound);
	DDX_Control(data_exchange, IDC_REAL_UPPER_BOUND, m_upper_bound);

	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		real lower_bound_value = tag_field_get_real(field_info->field, field_info->address, 0);
		real upper_bound_value = tag_field_get_real(field_info->field, field_info->address, 1);

		TolerantDDX_Text(data_exchange, IDC_REAL_LOWER_BOUND, lower_bound_value);
		TolerantDDX_Text(data_exchange, IDC_REAL_UPPER_BOUND, upper_bound_value);

		if (data_exchange->m_bSaveAndValidate)
		{
			tag_field_set_real(field_info->field, field_info->address, 0, lower_bound_value);
			tag_field_set_real(field_info->field, field_info->address, 1, upper_bound_value);
		}
	}
}

int real_bounds_dialog::create(CWnd* parent, field_information* field_info)
{
	BOOL result = field_dialog_named_with_units::create(parent, IDD, field_info, _field_real_bounds);

	if (result)
	{
		GetDlgItem(IDC_BOUNDS_TO_LABEL)->SetWindowText(c_string_resource(3).c_str());
	}

	return result;
}
