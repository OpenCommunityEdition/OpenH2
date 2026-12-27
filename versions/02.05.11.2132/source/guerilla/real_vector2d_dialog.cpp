/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/real_vector2d_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(real_vector2d_dialog, field_dialog_named_with_units)

BEGIN_MESSAGE_MAP(real_vector2d_dialog, field_dialog_named_with_units)
	ON_EN_CHANGE(IDC_REAL_VECTOR2D_I, SetModifiedFlag)
	ON_EN_CHANGE(IDC_REAL_VECTOR2D_J, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

real_vector2d_dialog::real_vector2d_dialog()
{
}

BOOL real_vector2d_dialog::create(CWnd* parent, field_information* new_field_info)
{
	return field_dialog_named_with_units::create(parent, IDD, new_field_info, _field_real_vector2d);
}

void real_vector2d_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named_with_units::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_REAL_VECTOR2D_I, m_i_edit);
	DDX_Control(data_exchange, IDC_REAL_VECTOR2D_J, m_j_edit);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		TolerantDDX_Text(data_exchange, IDC_REAL_VECTOR2D_I, ((real_vector2d*)field_info->address)->i);
		TolerantDDX_Text(data_exchange, IDC_REAL_VECTOR2D_J, ((real_vector2d*)field_info->address)->j);
	}
}
