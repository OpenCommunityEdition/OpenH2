/* ---------- headers */

#include "stdafx.h"
#include "math/color_math.h"
#include "guerilla/real_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "tag_files/tag_field_values.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\real_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(14)
IMPLEMENT_DYNCREATE(real_dialog, field_dialog)
#undef new

real_dialog::real_dialog()
{
}

BEGIN_MESSAGE_MAP(real_dialog, field_dialog)
	ON_EN_CHANGE(IDC_REAL, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void real_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named_with_units::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_REAL, m_edit);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		real value = tag_field_get_real(field_info->field, field_info->address, 0);

		TolerantDDX_Text(data_exchange, IDC_REAL, value);
		if (data_exchange->m_bSaveAndValidate)
		{
			tag_field_set_real(field_info->field, field_info->address, 0, value);
		}
	}
}

int real_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named_with_units::create(parent, real_dialog::IDD, field_info, _field_real);
}
