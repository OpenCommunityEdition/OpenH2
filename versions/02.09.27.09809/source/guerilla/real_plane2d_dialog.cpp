/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/real_plane2d_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(real_plane2d_dialog, field_dialog_named)

BEGIN_MESSAGE_MAP(real_plane2d_dialog, field_dialog_named)
	ON_EN_CHANGE(IDC_PLANE2D_I, SetModifiedFlag)
	ON_EN_CHANGE(IDC_PLANE2D_J, SetModifiedFlag)
	ON_EN_CHANGE(IDC_PLANE2D_D, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void real_plane2d_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_PLANE2D_I, m_i_edit);
	DDX_Control(data_exchange, IDC_PLANE2D_J, m_j_edit);
	DDX_Control(data_exchange, IDC_PLANE2D_D, m_d_edit);
	CheckEnablement(data_exchange);
	if (field_info->address)
	{
		TolerantDDX_Text(data_exchange, IDC_PLANE2D_I, ((real_plane2d*)field_info->address)->n.i);
		TolerantDDX_Text(data_exchange, IDC_PLANE2D_J, ((real_plane2d*)field_info->address)->n.j);
		TolerantDDX_Text(data_exchange, IDC_PLANE2D_D, ((real_plane2d*)field_info->address)->d);
	}
}

void real_plane2d_dialog::postprocess()
{
	field_dialog_named::postprocess();
	if (field_info->address)
	{
		normalize2d(&((real_plane2d*)field_info->address)->n);
	}
}

BOOL real_plane2d_dialog::create(CWnd* parent, field_information* field)
{
	return field_dialog_named::create(parent, IDD, field, _field_real_plane2d);
}

real_plane2d_dialog::real_plane2d_dialog()
{
}
