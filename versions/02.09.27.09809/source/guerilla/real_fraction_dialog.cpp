/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/real_fraction_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "tag_files/tag_groups.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(real_fraction_dialog, field_dialog_named_with_units)

BEGIN_MESSAGE_MAP(real_fraction_dialog, field_dialog_named_with_units)
	ON_EN_CHANGE(IDC_REAL_FRACTION, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

real_fraction_dialog::real_fraction_dialog()
{
}

int real_fraction_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named_with_units::create(parent, real_fraction_dialog::IDD, field_info, _field_real_fraction);
}

void real_fraction_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named_with_units::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_REAL_FRACTION, m_edit);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		TolerantDDX_Text(data_exchange, IDC_REAL_FRACTION, *(real*)field_info->address);

		if (data_exchange->m_bSaveAndValidate)
		{
			real* value = (real*)field_info->address;

			if (!IN_RANGE(*value, 0.0f, 1.0f))
			{
				*(real*)field_info->address = PIN(*value, 0.0f, 1.0f);
				data_exchange->m_bSaveAndValidate = FALSE;
				TolerantDDX_Text(data_exchange, IDC_REAL_FRACTION, *(real*)field_info->address);
				data_exchange->m_bSaveAndValidate = TRUE;
			}
		}
	}
}
