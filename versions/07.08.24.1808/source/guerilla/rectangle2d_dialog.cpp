/* ---------- headers */

#include "stdafx.h"
#include "guerilla/rectangle2d_dialog.h"

#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/integer_math.h"
#include "tag_files/tag_groups.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\rectangle2d_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(16)
IMPLEMENT_DYNCREATE(rectangle2d_dialog, field_dialog_named)
#undef new

rectangle2d_dialog::rectangle2d_dialog()
{
}

BEGIN_MESSAGE_MAP(rectangle2d_dialog, field_dialog_named)
	ON_EN_CHANGE(IDC_RECTANGLE2D_Y0, SetModifiedFlag)
	ON_EN_CHANGE(IDC_RECTANGLE2D_X0, SetModifiedFlag)
	ON_EN_CHANGE(IDC_RECTANGLE2D_Y1, SetModifiedFlag)
	ON_EN_CHANGE(IDC_RECTANGLE2D_X1, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void rectangle2d_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_RECTANGLE2D_Y0, m_y0_edit);
	DDX_Control(data_exchange, IDC_RECTANGLE2D_X0, m_x0_edit);
	DDX_Control(data_exchange, IDC_RECTANGLE2D_Y1, m_y1_edit);
	DDX_Control(data_exchange, IDC_RECTANGLE2D_X1, m_x1_edit);
	CheckEnablement(data_exchange);
	if (field_info->address)
	{
		TolerantDDX_Text(data_exchange, IDC_RECTANGLE2D_Y0, ((rectangle2d*)field_info->address)->y0);
		TolerantDDX_Text(data_exchange, IDC_RECTANGLE2D_X0, ((rectangle2d*)field_info->address)->x0);
		TolerantDDX_Text(data_exchange, IDC_RECTANGLE2D_Y1, ((rectangle2d*)field_info->address)->y1);
		TolerantDDX_Text(data_exchange, IDC_RECTANGLE2D_X1, ((rectangle2d*)field_info->address)->x1);
	}
}

BOOL rectangle2d_dialog::create(CWnd* parent, field_information* field)
{
	return field_dialog_named::create(parent, IDD, field, _field_rectangle2d);
}
