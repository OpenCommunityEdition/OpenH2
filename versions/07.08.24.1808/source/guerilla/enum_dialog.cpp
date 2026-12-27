/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/enum_dialog.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_groups.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\enum_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(19)
IMPLEMENT_DYNCREATE(enum_dialog, field_dialog_named)
#undef new

enum_dialog::enum_dialog()
{
}

BEGIN_MESSAGE_MAP(enum_dialog, field_dialog)
	ON_CBN_SELENDOK(IDC_ENUM, OnEnumSelectionOK)
END_MESSAGE_MAP()

/* ---------- code */

void enum_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_ENUM, m_enum);
	CheckEnablement(data_exchange);

	if (!data_exchange->m_bSaveAndValidate)
	{
		match_afx_assert(THIS_FILE, 49, field_info->field->definition);

		m_enum.EnableWindow(field_info->address && m_items.get_count() > 0 && can_be_modified());

		if (field_info->address && m_items.get_count() > 0)
		{
			if (m_items.get_count() != m_enum.GetCount())
			{
				for (int index = 0; index < m_items.get_count(); index++)
				{
					m_enum.AddString(c_string_resource((long)m_items.get_name(index)).c_str() ? c_string_resource((long)m_items.get_name(index)).c_str() : _T(""));
				}
			}

			long value = tag_field_get_enum(field_info->field, field_info->address);

			m_enum.SetCurSel(field_info->address ? m_items.get_item_index(tag_field_get_enum(field_info->field, field_info->address)) : NONE);
		}
		else if (m_enum.GetCurSel() != CB_ERR)
		{
			m_enum.SetCurSel(-1);
		}
	}
}

BOOL enum_dialog::create(CWnd* parent, field_information* field_info)
{
	const enum_definition* definition = static_cast<const enum_definition*>(field_info->field->definition);

	m_items.set_definition(definition);

	return field_dialog_named::create(parent, enum_dialog::IDD, field_info, field_info->field->type);
}

void enum_dialog::OnEnumSelectionOK()
{
	if (field_info->address)
	{
		long selection = m_items.get_value(m_enum.GetCurSel());
		long value = tag_field_get_enum(field_info->field, field_info->address);

		if (value != selection)
		{
			tag_field_set_enum(field_info->field, field_info->address, selection);
			update(FALSE);
			SetModifiedFlag();
		}
	}
}
