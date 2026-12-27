/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/angle_conversions.h"
#include "guerilla/angle_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

#include <float.h>

/* ---------- message map */

#undef THIS_FILE
static char THIS_FILE[] = ".\\angle_dialog.cpp";

#define new match_debug_new(15)
IMPLEMENT_DYNCREATE(angle_dialog, field_dialog_named_with_units)
#undef new

BEGIN_MESSAGE_MAP(angle_dialog, field_dialog_named_with_units)
	ON_EN_CHANGE(IDC_ANGLE, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void angle_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named_with_units::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_ANGLE, m_angle_edit);
	CheckEnablement(data_exchange);
	if (field_info->address)
	{
		real degrees;

		__try
		{
			degrees = radians_to_degrees(*(real*)field_info->address);
		}
		__except (GetExceptionCode() == EXCEPTION_FLT_OVERFLOW)
		{
			_clearfp();
			degrees = 0.0f;
		}

		TolerantDDX_Text(data_exchange, IDC_ANGLE, degrees);

		__try
		{
			*(real*)field_info->address = degrees_to_radians(degrees);
		}
		__except (GetExceptionCode() == EXCEPTION_FLT_OVERFLOW)
		{
			_clearfp();
			*(real*)field_info->address = 0.0f;
		}
	}
}

BOOL angle_dialog::create(CWnd* parent, field_information* field)
{
	return field_dialog_named_with_units::create(parent, IDD, field, _field_angle);
}

angle_dialog::angle_dialog()
{
}
