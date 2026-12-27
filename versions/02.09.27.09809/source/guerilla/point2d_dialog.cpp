/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/point2d_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/integer_math.h"
#include "tag_files/tag_groups.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(point2d_dialog, field_dialog_named)

BEGIN_MESSAGE_MAP(point2d_dialog, field_dialog_named)
	ON_EN_CHANGE(IDC_POINT2D_X, SetModifiedFlag)
	ON_EN_CHANGE(IDC_POINT2D_Y, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

point2d_dialog::point2d_dialog()
{
}

int point2d_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named::create(parent, IDD, field_info, _field_point2d);
}

void point2d_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_POINT2D_X, m_x_edit);
	DDX_Control(data_exchange, IDC_POINT2D_Y, m_y_edit);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		TolerantDDX_Text(data_exchange, IDC_POINT2D_X, ((point2d*)field_info->address)->x);
		TolerantDDX_Text(data_exchange, IDC_POINT2D_Y, ((point2d*)field_info->address)->y);
	}
}
