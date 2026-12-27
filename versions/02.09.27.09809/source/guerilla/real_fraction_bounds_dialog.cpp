/* ---------- headers */

#include "stdafx.h"
#include "guerilla/real_fraction_bounds_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "tag_files/tag_groups.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(real_fraction_bounds_dialog, field_dialog_named_with_units)

BEGIN_MESSAGE_MAP(real_fraction_bounds_dialog, field_dialog)
	ON_EN_CHANGE(IDC_REAL_FRACTION_LOWER_BOUND, SetModifiedFlag)
	ON_EN_CHANGE(IDC_REAL_FRACTION_UPPER_BOUND, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void real_fraction_bounds_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named_with_units::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_REAL_FRACTION_LOWER_BOUND, m_lower_bound);
	DDX_Control(data_exchange, IDC_REAL_FRACTION_UPPER_BOUND, m_upper_bound);
	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		TolerantDDX_Text(data_exchange, IDC_REAL_FRACTION_LOWER_BOUND, ((real*)field_info->address)[0]);
		TolerantDDX_Text(data_exchange, IDC_REAL_FRACTION_UPPER_BOUND, ((real*)field_info->address)[1]);

		if (data_exchange->m_bSaveAndValidate)
		{
			real* bounds = (real*)field_info->address;

			if (PIN(bounds[0], 0.0f, 1.0f) != bounds[0])
			{
				((real*)field_info->address)[0] = PIN(bounds[0], 0.0f, 1.0f);
				data_exchange->m_bSaveAndValidate = FALSE;
				TolerantDDX_Text(data_exchange, IDC_REAL_FRACTION_LOWER_BOUND, ((real*)field_info->address)[0]);
				data_exchange->m_bSaveAndValidate = TRUE;
			}

			bounds = (real*)field_info->address;

			if (PIN(bounds[1], 0.0f, 1.0f) != bounds[1])
			{
				((real*)field_info->address)[1] = PIN(bounds[1], 0.0f, 1.0f);
				data_exchange->m_bSaveAndValidate = FALSE;
				TolerantDDX_Text(data_exchange, IDC_REAL_FRACTION_UPPER_BOUND, ((real*)field_info->address)[1]);
				data_exchange->m_bSaveAndValidate = TRUE;
			}
		}
	}
}

BOOL real_fraction_bounds_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named_with_units::create(parent, IDD, field_info, _field_real_fraction_bounds);
}

real_fraction_bounds_dialog::real_fraction_bounds_dialog()
{
}
