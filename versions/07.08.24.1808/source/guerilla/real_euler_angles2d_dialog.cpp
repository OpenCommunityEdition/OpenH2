/* ---------- headers */

#include "stdafx.h"
#include "guerilla/angle_conversions.h"
#include "guerilla/real_euler_angles2d_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\real_euler_angles2d_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(16)
IMPLEMENT_DYNCREATE(real_euler_angles2d_dialog, field_dialog_named)
#undef new

real_euler_angles2d_dialog::real_euler_angles2d_dialog()
{
}

BEGIN_MESSAGE_MAP(real_euler_angles2d_dialog, field_dialog)
	ON_EN_CHANGE(IDC_REAL_EULER_ANGLES2D_YAW, SetModifiedFlag)
	ON_EN_CHANGE(IDC_REAL_EULER_ANGLES2D_PITCH, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void real_euler_angles2d_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);

	DDX_Control(data_exchange, IDC_REAL_EULER_ANGLES2D_YAW, m_yaw_edit);
	DDX_Control(data_exchange, IDC_REAL_EULER_ANGLES2D_PITCH, m_pitch_edit);

	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		real yaw = radians_to_degrees(((real_euler_angles2d*)field_info->address)->yaw);
		real pitch = radians_to_degrees(((real_euler_angles2d*)field_info->address)->pitch);

		TolerantDDX_Text(data_exchange, IDC_REAL_EULER_ANGLES2D_YAW, yaw);
		TolerantDDX_Text(data_exchange, IDC_REAL_EULER_ANGLES2D_PITCH, pitch);

		((real_euler_angles2d*)field_info->address)->yaw = degrees_to_radians(yaw);
		((real_euler_angles2d*)field_info->address)->pitch = degrees_to_radians(pitch);
	}
}

int real_euler_angles2d_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named::create(parent, IDD, field_info, _field_real_euler_angles2d);
}
