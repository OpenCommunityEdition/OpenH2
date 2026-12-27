/* ---------- headers */

#include "stdafx.h"
#include "guerilla/enum_dialog.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

static inline const enum_definition* get_enum_definition(const field_information* field_info);

/* ---------- message map */

BEGIN_MESSAGE_MAP(enum_dialog, field_dialog)
	ON_CBN_SELENDOK(IDC_ENUM, OnEnumSelectionOK)
END_MESSAGE_MAP()

/* ---------- code */

IMPLEMENT_DYNCREATE(enum_dialog, field_dialog_named)

enum_dialog::enum_dialog()
{
}

BOOL enum_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named::create(parent, enum_dialog::IDD, field_info, field_info->field->type);
}

void enum_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_ENUM, m_enum);
	CheckEnablement(data_exchange);

	if (!data_exchange->m_bSaveAndValidate)
	{
		m_enum.EnableWindow(field_info->address && get_enum_definition(field_info)->count > 0 && can_be_modified());

		if (field_info->address && get_enum_definition(field_info)->count > 0)
		{
			int item_count = m_enum.GetCount();

			if (get_enum_definition(field_info)->count != item_count)
			{
				for (int index = 0; index < get_enum_definition(field_info)->count; index++)
				{
					const char* string = get_enum_definition(field_info)->strings[index];

					m_enum.AddString(string ? string : "");
				}
			}

			m_enum.SetCurSel(tag_field_get_enum(field_info->field, field_info->address));
		}
		else if (m_enum.GetCurSel() != CB_ERR)
		{
			m_enum.SetCurSel(-1);
		}
	}
}

void enum_dialog::OnEnumSelectionOK()
{
	if (field_info->address)
	{
		long selection = m_enum.GetCurSel();

		if (tag_field_get_enum(field_info->field, field_info->address) != selection)
		{
			tag_field_set_enum(field_info->field, field_info->address, selection);
			update(FALSE);
			SetModifiedFlag();
		}
	}
}

/* ---------- private code */

static inline const enum_definition* get_enum_definition(const field_information* field_info)
{
	return static_cast<const enum_definition*>(field_info->field->definition);
}
