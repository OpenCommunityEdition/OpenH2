/* ---------- headers */

#include "stdafx.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"
#include "guerilla/tag_information.h"

/* ---------- constants */

enum
{
	MAXIMUM_FIELD_NAME_LENGTH = 64
};

/* ---------- message map */

IMPLEMENT_DYNAMIC(field_dialog_named, field_dialog)

/* ---------- code */

field_dialog_named::field_dialog_named()
{
}

void field_dialog_named::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog::DoDataExchange(data_exchange);
	if (!m_created)
	{
		DDX_Control(data_exchange, IDC_FIELD_NAME, m_name);
	}
}

int field_dialog_named::create(CWnd* parent, UINT template_id, field_information* field_info, short field_type)
{
	int result = field_dialog::create(parent, template_id, field_info, field_type);

	if (result && field_info->field->name)
	{
		wchar_t parsed_field_name[MAXIMUM_FIELD_NAME_LENGTH + 1];

		this->field_info->get_visible_name(parsed_field_name, MAXIMUM_FIELD_NAME_LENGTH);
		m_name.SetWindowText(parsed_field_name);
	}
	return result;
}
