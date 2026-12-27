/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/real_point3d_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\real_point3d_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(18)
IMPLEMENT_DYNCREATE(real_point3d_dialog, field_dialog_named)
#undef new

real_point3d_dialog::real_point3d_dialog()
{
}

BEGIN_MESSAGE_MAP(real_point3d_dialog, field_dialog)
	ON_EN_CHANGE(IDC_X, SetModifiedFlag)
	ON_EN_CHANGE(IDC_Y, SetModifiedFlag)
	ON_EN_CHANGE(IDC_Z, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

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

int real_point3d_dialog::create(CWnd* parent, field_information* field_info)
{
	BOOL result = field_dialog_named::create(parent, IDD, field_info, _field_real_point3d);

	if (result)
	{
		GetDlgItem(IDC_X_LABEL)->SetWindowText(c_string_resource(4).c_str());
		GetDlgItem(IDC_Y_LABEL)->SetWindowText(c_string_resource(5).c_str());
		GetDlgItem(IDC_Z_LABEL)->SetWindowText(c_string_resource(6).c_str());
	}

	return result;
}
