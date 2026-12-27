/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/real_point2d_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\real_point2d_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(19)
IMPLEMENT_DYNCREATE(real_point2d_dialog, field_dialog_named)
#undef new

real_point2d_dialog::real_point2d_dialog()
{
}

BEGIN_MESSAGE_MAP(real_point2d_dialog, field_dialog_named)
	ON_EN_CHANGE(IDC_REAL_POINT2D_X, SetModifiedFlag)
	ON_EN_CHANGE(IDC_REAL_POINT2D_Y, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void real_point2d_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_REAL_POINT2D_X, m_x_edit);
	DDX_Control(data_exchange, IDC_REAL_POINT2D_Y, m_y_edit);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		TolerantDDX_Text(data_exchange, IDC_REAL_POINT2D_X, ((real_point2d*)field_info->address)->x);
		TolerantDDX_Text(data_exchange, IDC_REAL_POINT2D_Y, ((real_point2d*)field_info->address)->y);
	}
}

int real_point2d_dialog::create(CWnd* parent, field_information* field_info)
{
	BOOL result = field_dialog_named::create(parent, IDD, field_info, _field_real_point2d);

	if (result)
	{
		GetDlgItem(IDC_X_LABEL)->SetWindowText(c_string_resource(4).c_str());
		GetDlgItem(IDC_Y_LABEL)->SetWindowText(c_string_resource(5).c_str());
	}

	return result;
}
