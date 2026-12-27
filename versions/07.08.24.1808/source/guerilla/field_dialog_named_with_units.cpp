/* ---------- headers */

#include "stdafx.h"
#include "guerilla/field_dialog_named_with_units.h"
#include "guerilla/resource.h"
#include "guerilla/tag_information.h"

/* ---------- constants */

enum
{
	MAXIMUM_UNITS_LENGTH = 64
};

/* ---------- message map */

IMPLEMENT_DYNAMIC(field_dialog_named_with_units, field_dialog_named)

/* ---------- code */

field_dialog_named_with_units::field_dialog_named_with_units()
{
}

void field_dialog_named_with_units::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);

	if (!m_created)
	{
		DDX_Control(data_exchange, IDC_FIELD_UNITS, m_units);
	}
}

int field_dialog_named_with_units::create(CWnd* parent, UINT template_id, field_information* field_info, short field_type)
{
	int result = field_dialog_named::create(parent, template_id, field_info, field_type);

	if (result && field_info->field->name)
	{
		wchar_t parsed_field_units[MAXIMUM_UNITS_LENGTH + 1];

		this->field_info->get_units(parsed_field_units, MAXIMUM_UNITS_LENGTH);

		if (wcslen(parsed_field_units))
		{
			m_units.SetWindowText(parsed_field_units);
		}
		else
		{
			wchar_t local_temporary[1];

			if (!m_units.GetWindowText(local_temporary, 1))
			{
				m_units.DestroyWindow();
			}
		}
	}

	return result;
}
