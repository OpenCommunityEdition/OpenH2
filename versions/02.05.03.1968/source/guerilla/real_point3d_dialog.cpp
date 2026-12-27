/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/real_point3d_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(real_point3d_dialog, field_dialog_named)

BEGIN_MESSAGE_MAP(real_point3d_dialog, field_dialog)
	ON_EN_CHANGE(IDC_X, SetModifiedFlag)
	ON_EN_CHANGE(IDC_Y, SetModifiedFlag)
	ON_EN_CHANGE(IDC_Z, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

real_point3d_dialog::real_point3d_dialog()
{
}

int real_point3d_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named::create(parent, IDD, field_info, _field_real_point3d);
}

void real_point3d_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_X, m_x_edit);
	DDX_Control(data_exchange, IDC_Y, m_y_edit);
	DDX_Control(data_exchange, IDC_Z, m_z_edit);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		TolerantDDX_Text(data_exchange, IDC_X, ((real_point3d*)field_info->address)->x);
		TolerantDDX_Text(data_exchange, IDC_Y, ((real_point3d*)field_info->address)->y);
		TolerantDDX_Text(data_exchange, IDC_Z, ((real_point3d*)field_info->address)->z);
	}
}
