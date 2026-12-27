/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/real_quaternion_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(real_quaternion_dialog, field_dialog)

BEGIN_MESSAGE_MAP(real_quaternion_dialog, field_dialog)
	ON_EN_CHANGE(IDC_REAL_QUATERNION_I, SetModifiedFlag)
	ON_EN_CHANGE(IDC_REAL_QUATERNION_J, SetModifiedFlag)
	ON_EN_CHANGE(IDC_REAL_QUATERNION_K, SetModifiedFlag)
	ON_EN_CHANGE(IDC_REAL_QUATERNION_W, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

real_quaternion_dialog::real_quaternion_dialog()
{
}

int real_quaternion_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named::create(parent, IDD, field_info, _field_real_quaternion);
}

void real_quaternion_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_REAL_QUATERNION_I, m_i_edit);
	DDX_Control(data_exchange, IDC_REAL_QUATERNION_J, m_j_edit);
	DDX_Control(data_exchange, IDC_REAL_QUATERNION_K, m_k_edit);
	DDX_Control(data_exchange, IDC_REAL_QUATERNION_W, m_w_edit);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		TolerantDDX_Text(data_exchange, IDC_REAL_QUATERNION_I, ((real_quaternion*)field_info->address)->v.i);
		TolerantDDX_Text(data_exchange, IDC_REAL_QUATERNION_J, ((real_quaternion*)field_info->address)->v.j);
		TolerantDDX_Text(data_exchange, IDC_REAL_QUATERNION_K, ((real_quaternion*)field_info->address)->v.k);
		TolerantDDX_Text(data_exchange, IDC_REAL_QUATERNION_W, ((real_quaternion*)field_info->address)->w);
	}
}
