/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/real_plane3d_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(real_plane3d_dialog, field_dialog_named)

BEGIN_MESSAGE_MAP(real_plane3d_dialog, field_dialog)
	ON_EN_CHANGE(IDC_I, SetModifiedFlag)
	ON_EN_CHANGE(IDC_J, SetModifiedFlag)
	ON_EN_CHANGE(IDC_K, SetModifiedFlag)
	ON_EN_CHANGE(IDC_D, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

real_plane3d_dialog::real_plane3d_dialog()
{
}

int real_plane3d_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named::create(parent, IDD, field_info, _field_real_plane3d);
}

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
