/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "guerilla/tag_field_control_helpers.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\tag_field_control_helpers.cpp"

/* ---------- code */

void tag_field_fill_combo_box(CComboBox* combo_box, const enum_definition* definition)
{
	match_assert(THIS_FILE, 10, definition->strings!=NULL);

	combo_box->ResetContent();
	for (short index = 0; index < definition->count; index++)
	{
		int item = combo_box->AddString(definition->strings[index] ? c_string_resource(definition->strings[index]).c_str() : L"");

		combo_box->SetItemData(item, index);
	}
}

void tag_field_fill_combo_box_filtered(CComboBox* combo_box, const enum_definition* definition, const unsigned long* valid_enumerations)
{
	match_assert(THIS_FILE, 27, definition->strings!=NULL);

	combo_box->ResetContent();
	for (short index = 0; index < definition->count; index++)
	{
		if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 32, valid_enumerations), index))
		{
			int item = combo_box->AddString(definition->strings[index] ? c_string_resource(definition->strings[index]).c_str() : L"");

			if (item != CB_ERR)
			{
				combo_box->SetItemData(item, index);
			}
		}
	}
}

long tag_field_combo_get_enum_value(CComboBox* combo_box)
{
	long value = NONE;
	int item = combo_box->GetCurSel();

	if (item != CB_ERR)
	{
		value = combo_box->GetItemData(item);
	}

	return value;
}

void tag_field_combo_set_enum_value(CComboBox* combo_box, long value)
{
	int count = combo_box->GetCount();

	for (int item = 0; item < count; item++)
	{
		if (combo_box->GetItemData(item) == value)
		{
			combo_box->SetCurSel(item);
			break;
		}
	}
}
