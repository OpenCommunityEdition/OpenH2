/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/angle_conversions.h"
#include "guerilla/angle_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(angle_dialog, field_dialog_named_with_units)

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
		real radians = *(real*)field_info->address;
		real degrees = radians_to_degrees(radians);

		TolerantDDX_Text(data_exchange, IDC_ANGLE, degrees);
		*(real*)field_info->address = degrees_to_radians(degrees);
	}
}

BOOL angle_dialog::create(CWnd* parent, field_information* field)
{
	return field_dialog_named_with_units::create(parent, IDD, field, _field_angle);
}

angle_dialog::angle_dialog()
{
}
