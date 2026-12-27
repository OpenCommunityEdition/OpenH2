/* ---------- headers */

#include "stdafx.h"
#include "guerilla/real_euler_angles3d_dialog.h"
#include "guerilla/angle_conversions.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(real_euler_angles3d_dialog, field_dialog_named)

BEGIN_MESSAGE_MAP(real_euler_angles3d_dialog, field_dialog)
	ON_EN_CHANGE(IDC_YAW, SetModifiedFlag)
	ON_EN_CHANGE(IDC_PITCH, SetModifiedFlag)
	ON_EN_CHANGE(IDC_ROLL, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

real_euler_angles3d_dialog::real_euler_angles3d_dialog()
{
}

void real_euler_angles3d_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);

	DDX_Control(data_exchange, IDC_YAW, m_yaw_edit);
	DDX_Control(data_exchange, IDC_PITCH, m_pitch_edit);
	DDX_Control(data_exchange, IDC_ROLL, m_roll_edit);

	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		real yaw = radians_to_degrees(((real_euler_angles3d*)field_info->address)->yaw);
		real pitch = radians_to_degrees(((real_euler_angles3d*)field_info->address)->pitch);
		real roll = radians_to_degrees(((real_euler_angles3d*)field_info->address)->roll);

		TolerantDDX_Text(data_exchange, IDC_YAW, yaw);
		TolerantDDX_Text(data_exchange, IDC_PITCH, pitch);
		TolerantDDX_Text(data_exchange, IDC_ROLL, roll);

		((real_euler_angles3d*)field_info->address)->yaw = degrees_to_radians(yaw);
		((real_euler_angles3d*)field_info->address)->pitch = degrees_to_radians(pitch);
		((real_euler_angles3d*)field_info->address)->roll = degrees_to_radians(roll);
	}
}

int real_euler_angles3d_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named::create(parent, IDD, field_info, _field_real_euler_angles3d);
}
