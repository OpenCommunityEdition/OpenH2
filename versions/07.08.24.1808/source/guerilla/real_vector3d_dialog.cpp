/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/real_vector3d_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\real_vector3d_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(16)
IMPLEMENT_DYNCREATE(real_vector3d_dialog, field_dialog_named_with_units)
#undef new

real_vector3d_dialog::real_vector3d_dialog()
{
}

BEGIN_MESSAGE_MAP(real_vector3d_dialog, field_dialog_named_with_units)
	ON_EN_CHANGE(IDC_REAL_VECTOR3D_I, SetModifiedFlag)
	ON_EN_CHANGE(IDC_REAL_VECTOR3D_J, SetModifiedFlag)
	ON_EN_CHANGE(IDC_REAL_VECTOR3D_K, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void real_vector3d_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named_with_units::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_REAL_VECTOR3D_I, m_i_edit);
	DDX_Control(data_exchange, IDC_REAL_VECTOR3D_J, m_j_edit);
	DDX_Control(data_exchange, IDC_REAL_VECTOR3D_K, m_k_edit);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		TolerantDDX_Text(data_exchange, IDC_REAL_VECTOR3D_I, ((real_vector3d*)field_info->address)->i);
		TolerantDDX_Text(data_exchange, IDC_REAL_VECTOR3D_J, ((real_vector3d*)field_info->address)->j);
		TolerantDDX_Text(data_exchange, IDC_REAL_VECTOR3D_K, ((real_vector3d*)field_info->address)->k);
	}
}

BOOL real_vector3d_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named_with_units::create(parent, IDD, field_info, _field_real_vector3d);
}
