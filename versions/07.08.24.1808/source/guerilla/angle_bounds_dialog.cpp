/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/angle_bounds_dialog.h"
#include "guerilla/angle_conversions.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- message map */

#undef THIS_FILE
static char THIS_FILE[] = ".\\angle_bounds_dialog.cpp";

#define new match_debug_new(19)
IMPLEMENT_DYNCREATE(angle_bounds_dialog, field_dialog_named_with_units)
#undef new

BEGIN_MESSAGE_MAP(angle_bounds_dialog, field_dialog_named_with_units)
	ON_EN_CHANGE(IDC_ANGLE_LOWER_BOUND, SetModifiedFlag)
	ON_EN_CHANGE(IDC_ANGLE_UPPER_BOUND, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

angle_bounds_dialog::angle_bounds_dialog()
{
}

void angle_bounds_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named_with_units::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_ANGLE_LOWER_BOUND, m_lower_bound);
	DDX_Control(data_exchange, IDC_ANGLE_UPPER_BOUND, m_upper_bound);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		real degrees_lower = radians_to_degrees(((real*)field_info->address)[0]);
		real degrees_upper = radians_to_degrees(((real*)field_info->address)[1]);

		TolerantDDX_Text(data_exchange, IDC_ANGLE_LOWER_BOUND, degrees_lower);
		TolerantDDX_Text(data_exchange, IDC_ANGLE_UPPER_BOUND, degrees_upper);

		((real*)field_info->address)[0] = degrees_to_radians(degrees_lower);
		((real*)field_info->address)[1] = degrees_to_radians(degrees_upper);
	}
}

BOOL angle_bounds_dialog::create(CWnd* parent, field_information* field_info)
{
	BOOL result = field_dialog_named_with_units::create(parent, IDD, field_info, _field_angle_bounds);

	if (result)
	{
		GetDlgItem(IDC_BOUNDS_TO_LABEL)->SetWindowText(c_string_resource(3).c_str());
	}

	return result;
}
