/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/real_plane3d_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\real_plane3d_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(18)
IMPLEMENT_DYNCREATE(real_plane3d_dialog, field_dialog_named)
#undef new

real_plane3d_dialog::real_plane3d_dialog()
{
}

BEGIN_MESSAGE_MAP(real_plane3d_dialog, field_dialog)
	ON_EN_CHANGE(IDC_I, SetModifiedFlag)
	ON_EN_CHANGE(IDC_J, SetModifiedFlag)
	ON_EN_CHANGE(IDC_K, SetModifiedFlag)
	ON_EN_CHANGE(IDC_D, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void real_plane3d_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_I, m_i_edit);
	DDX_Control(data_exchange, IDC_J, m_j_edit);
	DDX_Control(data_exchange, IDC_K, m_k_edit);
	DDX_Control(data_exchange, IDC_D, m_d_edit);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		TolerantDDX_Text(data_exchange, IDC_I, ((real_plane3d*)field_info->address)->n.i);
		TolerantDDX_Text(data_exchange, IDC_J, ((real_plane3d*)field_info->address)->n.j);
		TolerantDDX_Text(data_exchange, IDC_K, ((real_plane3d*)field_info->address)->n.k);
		TolerantDDX_Text(data_exchange, IDC_D, ((real_plane3d*)field_info->address)->d);
	}
}

void real_plane3d_dialog::postprocess()
{
	field_dialog_named::postprocess();

	if (field_info->address)
	{
		normalize3d(&((real_plane3d*)field_info->address)->n);
	}
}

int real_plane3d_dialog::create(CWnd* parent, field_information* field_info)
{
	BOOL result = field_dialog_named::create(parent, IDD, field_info, _field_real_plane3d);

	if (result)
	{
		GetDlgItem(IDC_I_LABEL)->SetWindowText(c_string_resource(17).c_str());
		GetDlgItem(IDC_J_LABEL)->SetWindowText(c_string_resource(18).c_str());
		GetDlgItem(IDC_K_LABEL)->SetWindowText(c_string_resource(19).c_str());
		GetDlgItem(IDC_D_LABEL)->SetWindowText(c_string_resource(20).c_str());
	}

	return result;
}
